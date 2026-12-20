#pragma once                    // このヘッダーを 1 回だけ読み込む
#include <Windows.h>            // BYTE
#include <string>               // std::string・std::wstring
#include <vector>               // std::vector（命令の一覧）
#include <fstream>              // std::ofstream（ログ）

// =============================================================================================================================================
// C_AutoTest
// 自動テスト（Debug ビルドだけ）。手順ファイルに書いた操作を、ゲームが自分で 1 フレームずつ再生する
//
// 使い方
// ｜DX22_01_plane.exe --autotest autotest/手順.txt で起動する
// ｜ウィンドウは最小化で開き、手前に出さない（ほかの作業のじゃまをしない）。音も消す
// ｜save/ のファイル・imgui.ini は書き換えない（テストで遊んだ記録が、本当のセーブや設定に混ざらないように）
// ｜手順の最後まで来たら、ゲームを自動で閉じる。実行したことは autotest/log.txt に書く
//
// 手順ファイルの書き方（1 行に 1 つ。# から後ろはコメント。空の行は飛ばす）
// ｜wait 60        … 60 フレーム待つ（約 1 秒。PC が重くても、毎回同じフレームで同じことが起きる）
// ｜press RETURN   … キーを 1 フレームだけ押して、次のフレームで離す（GetKeyTrigger が 1 回だけ true になる）
// ｜hold LEFT      … キーを押したままにする（release まで）
// ｜release LEFT   … 押したままのキーを離す
// ｜log テキスト    … ログに文字を書く（どこまで進んだかの目印）
// ｜shot 名前       … そのフレームの画面を autotest/名前.png に保存する（名前は英数字・_・- だけ。同じ名前なら上書き。1 フレームを使う）
// ｜quit           … ゲームを閉じる（書かなくても、最後の行まで来たら閉じる）
// キーの名前は、コードの VK_ を外した名前（RETURN・LEFT・F1・A・0 など）。¥ キーは YEN とも書ける
//
// このクラスのやること
// ｜手順ファイルを読み、待ち時間を数え、「押したことにしたキー」の表を作る
// ｜Input は、自動テスト中は本物のキーボードの代わりにこの表を読む（あなたが別の作業でキーを打っても混ざらない）
//
// やらないこと
// ｜ゲームの中身を知ること（シーンやプレイヤーには触らない。キーを押すだけ）
// ｜ウィンドウを開くこと・音を消すこと（Application が IsRunning を見て行う）
// ｜保存を止めること（保存する側が SkipSave を呼んで、自分で止める。このクラスは「止めた」とログに書くだけ）
// =============================================================================================================================================
class C_AutoTest
{
	private:
	// 命令の種類
	enum class CommandType
	{
		WAIT,       // 待つ
		PRESS,      // 1 フレームだけ押す
		HOLD,       // 押したままにする
		RELEASE,    // 離す
		LOG,        // ログに書く
		SHOT,       // 画面を保存する
		QUIT,       // 閉じる
	};

	// 命令 1 つ分
	struct Command
	{
		CommandType type;       // 種類
		int value;              // wait ならフレーム数、press・hold・release なら仮想キーコード
		std::string text;       // log の文字・ログに書くための元の行
		int lineNumber;         // 手順ファイルの何行目か（エラーのときに出す）
	};

	inline static bool running = false;             // 自動テスト中か
	inline static bool finished = false;            // 手順が終わったか（Application がゲームを閉じる）
	inline static std::vector<Command> commands;    // 手順ファイルから読んだ命令
	inline static size_t nextIndex = 0;             // 次に実行する命令の番号
	inline static int waitFrames = 0;               // 残りの待ちフレーム数
	inline static int frameCount = 0;               // 自動テストを始めてからのフレーム数（ログに書く）
	inline static BYTE keyState[256] = {};          // 押したことにしたキーの表（GetKeyboardState と同じ形。押していれば 0x80）
	inline static std::vector<int> releaseNextFrame;    // 次のフレームで離すキー（press で押したもの）
	inline static std::ofstream logFile;            // ログ（autotest/log.txt）
	inline static std::string shotRequest;          // このフレームを描き終えたら保存する画面のファイル名（無ければ空）

	static bool ParseLine( const std::string & line,int lineNumber,Command & out,std::string & error );   // 1 行を命令にする（命令でない行・エラーなら false）
	static int ParseKeyName( const std::string & name );    // キーの名前を仮想キーコードにする（知らない名前なら -1）
	static void WriteLog( const std::string & text );       // ログに「[フレーム数] 文字」を書く
	static void Finish( const std::string & reason );       // 手順を終える（理由をログに書く）

	public:
	static bool Start( const std::wstring & path );     // 手順ファイルを読んで始める（読めなければ false。ログにも理由を書く）
	static void Update( );                              // 毎フレーム、Input::Update の前に呼ぶ（命令を進めて、キーの表を作る）
	static void End( );                                 // ゲームを閉じるときに呼ぶ（ログを閉じる）

	static bool TakeShotRequest( std::string & path );          // 画面を保存する頼みがあれば、ファイル名を入れて true（1 回取ると消える）
	static void ReportShot( const std::string & path,bool ok ); // 画面を保存できたかをログに書く
	static bool SkipSave( const char * path );          // 自動テスト中なら、保存しないことをログに書いて true（保存する関数の最初で呼ぶ）

	static bool IsRunning( ) { return running; }                // 自動テスト中か（手順が終わっても、ゲームを閉じ終わるまで true）
	static bool IsFinished( ) { return finished; }              // 手順が終わったか（ゲームを閉じる合図）
	static const BYTE * GetKeyState( ) { return keyState; }     // 押したことにしたキーの表（Input が本物の代わりに読む）
};
