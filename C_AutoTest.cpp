#include "C_AutoTest.h"     // このクラスの宣言
#include <sstream>          // std::istringstream（1 行を言葉に分ける）
#include <algorithm>        // std::transform（大文字にそろえる）
#include <cctype>           // toupper

namespace
{
	const char * LOG_PATH = "autotest/log.txt";     // ログの置き場所

	// 名前と仮想キーコードの対応表（1 文字のキー・F キーは、表を使わずに ParseKeyName で計算する）
	struct KeyName
	{
		const char * name;      // 手順ファイルに書く名前（VK_ を外した名前）
		int vk;                 // 仮想キーコード
	};
	const KeyName KEY_NAMES[] = {
		{ "RETURN",VK_RETURN },{ "ESCAPE",VK_ESCAPE },{ "SPACE",VK_SPACE },{ "BACK",VK_BACK },{ "TAB",VK_TAB },
		{ "LEFT",VK_LEFT },{ "RIGHT",VK_RIGHT },{ "UP",VK_UP },{ "DOWN",VK_DOWN },
		{ "SHIFT",VK_SHIFT },{ "LSHIFT",VK_LSHIFT },{ "RSHIFT",VK_RSHIFT },{ "CONTROL",VK_CONTROL },
		{ "OEM_COMMA",VK_OEM_COMMA },{ "OEM_PERIOD",VK_OEM_PERIOD },{ "OEM_PLUS",VK_OEM_PLUS },{ "OEM_3",VK_OEM_3 },
		{ "OEM_5",VK_OEM_5 },{ "YEN",VK_OEM_5 },    // ¥ キー（アイテムのバーを開く）
	};

	// 大文字にそろえる（手順ファイルでは return と書いても RETURN と同じにする）
	std::string ToUpper( std::string s )
	{
		std::transform( s.begin( ),s.end( ),s.begin( ),[](unsigned char c){ return static_cast<char>(toupper( c )); } );    // 1 文字ずつ大文字に
		return s;
	}
}

// =============================================================================================================================================
// 手順ファイルを読んで始める
// 1 行ずつ命令にして commands にためる。書き間違いがあれば、その行をログに書いて始めない（途中で止まるより、最初に分かるほうがよい）
// =============================================================================================================================================
bool C_AutoTest::Start( const std::wstring & path )
{
	CreateDirectoryA( "autotest",nullptr );     // ログを書くフォルダ（もうあれば何もしない）
	logFile.open( LOG_PATH );                   // ログを開く（前のログは消える）

	std::ifstream ifs( path );      // 手順ファイル（wstring のまま渡すと、日本語のフォルダ名でも開ける）
	// 開けなければ
	if(!ifs)
	{
		WriteLog( "エラー：手順ファイルを開けない" );
		Finish( "手順ファイルが無い" );
		return false;
	}

	commands.clear( );      // 前の命令を消す
	std::string line;       // 読んだ 1 行
	int lineNumber = 0;     // 何行目か
	bool hasError = false;  // 書き間違いがあったか

	// 1 行ずつ読む
	while(std::getline( ifs,line ))
	{
		lineNumber++;           // 行の番号を進める
		Command cmd;            // この行の命令
		std::string error;      // 書き間違いの説明

		// 命令にできたら
		if(ParseLine( line,lineNumber,cmd,error ))
		{
			commands.push_back( cmd );      // ためる
		}
		// 書き間違いがあれば（コメント・空の行は error が空なので、ここには来ない）
		else if(!error.empty( ))
		{
			WriteLog( "エラー：" + std::to_string( lineNumber ) + " 行目：" + error );
			hasError = true;    // 全部の行を調べてから止める（間違いをまとめて知らせる）
		}
	}

	// 書き間違いがあれば
	if(hasError)
	{
		Finish( "手順ファイルに書き間違いがある" );
		return false;
	}

	// 状態を最初に戻す
	running = true;
	finished = false;
	nextIndex = 0;
	waitFrames = 0;
	frameCount = 0;
	memset( keyState,0,sizeof( keyState ) );    // どのキーも押していない
	releaseNextFrame.clear( );
	shotRequest.clear( );       // 保存する画面の頼みは無い

	WriteLog( "開始：命令 " + std::to_string( commands.size( ) ) + " 個" );
	return true;
}

// =============================================================================================================================================
// 1 行を命令にする
// 命令にできたら true。コメント・空の行は false（error は空のまま）。書き間違いは false で、error に説明を入れる
// =============================================================================================================================================
bool C_AutoTest::ParseLine( const std::string & line,int lineNumber,Command & out,std::string & error )
{
	std::string body = line.substr( 0,line.find( '#' ) );   // # から後ろはコメントなので外す
	body.erase( body.find_last_not_of( " \t\r" ) + 1 );     // 後ろの空白を消す（コメントの前の空白が、ログに残らないように）
	std::istringstream iss( body );                         // 言葉に分ける
	std::string word;                                       // 1 つ目の言葉（命令の名前）

	// 言葉が無ければ（空の行・コメントだけの行）
	if(!(iss >> word))
	{
		return false;       // 命令ではない（エラーでもない）
	}

	out.lineNumber = lineNumber;    // 何行目か
	out.text = body;                // ログに書く元の行
	out.value = 0;                  // 使わない命令もあるので 0 にしておく
	word = ToUpper( word );         // 大文字にそろえる

	// wait なら
	if(word == "WAIT")
	{
		// フレーム数が読めないか、0 以下なら
		if(!(iss >> out.value) || out.value <= 0)
		{
			error = "wait の後ろには 1 以上のフレーム数を書く";
			return false;
		}
		out.type = CommandType::WAIT;
		return true;
	}

	// press・hold・release なら（どれもキーの名前を 1 つ受け取る）
	if(word == "PRESS" || word == "HOLD" || word == "RELEASE")
	{
		std::string keyName;        // キーの名前
		// 名前が無ければ
		if(!(iss >> keyName))
		{
			error = word + " の後ろにキーの名前が無い";
			return false;
		}

		out.value = ParseKeyName( keyName );    // 仮想キーコードにする
		// 知らない名前なら
		if(out.value < 0)
		{
			error = "知らないキーの名前：" + keyName;
			return false;
		}

		// 命令の種類を決める
		if(word == "PRESS")
		{
			out.type = CommandType::PRESS;
		}
		// hold なら
		else if(word == "HOLD")
		{
			out.type = CommandType::HOLD;
		}
		// release なら
		else
		{
			out.type = CommandType::RELEASE;
		}
		return true;
	}

	// log なら
	if(word == "LOG")
	{
		std::getline( iss,out.text );   // 残りを全部、ログに書く文字にする
		out.type = CommandType::LOG;
		return true;
	}

	// shot なら
	if(word == "SHOT")
	{
		std::string name;       // ファイルの名前（.png は付けない）
		// 名前が無ければ
		if(!(iss >> name))
		{
			error = "shot の後ろにファイルの名前が無い";
			return false;
		}
		// 1 文字ずつ
		for(unsigned char ch : name)
		{
			// 英数字・_・- 以外なら（/ や .. で autotest の外に書けないように。日本語も、文字コードで困らないように外す）
			if(!isalnum( ch ) && ch != '_' && ch != '-')
			{
				error = "shot の名前に使えない文字がある（英数字・_・- だけ）：" + name;
				return false;
			}
		}
		out.text = "autotest/" + name + ".png";     // 保存する場所
		out.type = CommandType::SHOT;
		return true;
	}

	// quit なら
	if(word == "QUIT")
	{
		out.type = CommandType::QUIT;
		return true;
	}

	error = "知らない命令：" + word;     // どれでもない
	return false;
}

// =============================================================================================================================================
// キーの名前を仮想キーコードにする（知らない名前なら -1）
// ｜A〜Z・0〜9 の 1 文字 … 文字そのものが仮想キーコード（'A' は 0x41 = VK_A）
// ｜F1〜F12           … VK_F1 から順番に並んでいる
// ｜それ以外          … KEY_NAMES の表から探す
// =============================================================================================================================================
int C_AutoTest::ParseKeyName( const std::string & name )
{
	std::string upper = ToUpper( name );    // 大文字にそろえる

	// 1 文字で、A〜Z か 0〜9 なら
	if(upper.size( ) == 1 && (isupper( static_cast<unsigned char>(upper[0]) ) || isdigit( static_cast<unsigned char>(upper[0]) )))
	{
		return upper[0];        // 文字そのもの
	}

	// F で始まり、後ろが数字なら（F1〜F12）
	if(upper.size( ) >= 2 && upper[0] == 'F' && isdigit( static_cast<unsigned char>(upper[1]) ))
	{
		int n = atoi( upper.c_str( ) + 1 );     // F の後ろの数
		// 1〜12 なら
		if(n >= 1 && n <= 12)
		{
			return VK_F1 + n - 1;   // VK_F1 から n - 1 個後ろ
		}
	}

	// 表の数だけ
	for(const KeyName & k : KEY_NAMES)
	{
		// 名前が同じなら
		if(upper == k.name)
		{
			return k.vk;        // 見つかった
		}
	}

	return -1;      // 知らない名前
}

// =============================================================================================================================================
// 毎フレーム、Input::Update の前に呼ぶ
// ｜前のフレームで press したキーを離す
// ｜待っている途中なら、待ちを 1 つ減らして終わる
// ｜待っていなければ、命令を順に実行する。press・wait・shot は 1 フレームを使うので、そこでこのフレームは終わる
// ｜（hold・release・log は時間を使わないので、続けて次の命令へ進む）
// =============================================================================================================================================
void C_AutoTest::Update( )
{
	// 自動テスト中でないか、もう終わっていれば
	if(!running || finished)
	{
		return;     // 何もしない
	}

	frameCount++;   // フレームを数える

	// 前のフレームで press したキーの数だけ
	for(int vk : releaseNextFrame)
	{
		keyState[vk] = 0;       // 離す
	}
	releaseNextFrame.clear( );  // 離し終えた

	// 待っている途中なら
	if(waitFrames > 0)
	{
		waitFrames--;   // 待ちを 1 つ減らす
		return;         // このフレームはここまで
	}

	// 命令が残っている間
	while(nextIndex < commands.size( ))
	{
		const Command & cmd = commands[nextIndex];      // 次の命令
		nextIndex++;                                    // 番号を進める

		// 命令の種類で分ける
		switch(cmd.type)
		{
			// 待つなら
			case CommandType::WAIT:
				waitFrames = cmd.value - 1;     // このフレームも 1 フレーム目として数える
				return;                         // このフレームはここまで

			// 1 フレームだけ押すなら
			case CommandType::PRESS:
				keyState[cmd.value] = 0x80;             // 押す（GetKeyboardState と同じく、押していれば 0x80）
				releaseNextFrame.push_back( cmd.value );    // 次のフレームで離す
				WriteLog( cmd.text );                   // 実行したことを書く
				return;                                 // このフレームはここまで（同じフレームに 2 つ押すと、どちらが先か分からなくなる）

			// 押したままにするなら
			case CommandType::HOLD:
				keyState[cmd.value] = 0x80;     // 押す
				WriteLog( cmd.text );           // 実行したことを書く
				break;                          // 時間を使わないので、次の命令へ

			// 離すなら
			case CommandType::RELEASE:
				keyState[cmd.value] = 0;        // 離す
				WriteLog( cmd.text );           // 実行したことを書く
				break;                          // 次の命令へ

			// ログに書くなら
			case CommandType::LOG:
				WriteLog( "log:" + cmd.text );  // 書く
				break;                          // 次の命令へ

			// 画面を保存するなら
			case CommandType::SHOT:
				shotRequest = cmd.text;         // このフレームを描き終えたら、Application が保存する
				return;                         // このフレームはここまで（続けて press すると、押した後の画面が撮れてしまう）

			// 閉じるなら
			case CommandType::QUIT:
				Finish( "quit" );               // 終える
				return;
		}
	}

	Finish( "最後の行まで実行した" );    // 命令が無くなった
}

// =============================================================================================================================================
// 手順を終える（Application が IsFinished を見て、ゲームを閉じる）
// =============================================================================================================================================
void C_AutoTest::Finish( const std::string & reason )
{
	finished = true;                        // 終わった
	WriteLog( "終了：" + reason );          // 理由を書く
}

// =============================================================================================================================================
// ゲームを閉じ終わったときに呼ぶ（ログを閉じる）
// running は false に戻さない（このあと保存されることがあっても、止めたままにするため）
// =============================================================================================================================================
void C_AutoTest::End( )
{
	// ログを開いていれば
	if(logFile.is_open( ))
	{
		logFile.close( );   // 閉じる
	}
}

// =============================================================================================================================================
// 画面を保存する頼みがあれば、ファイル名を path に入れて true を返す
// 1 回取ると頼みは消える（同じ画面を 2 回保存しないように）
// =============================================================================================================================================
bool C_AutoTest::TakeShotRequest( std::string & path )
{
	// 頼みが無ければ
	if(shotRequest.empty( ))
	{
		return false;
	}
	path = shotRequest;     // 渡す
	shotRequest.clear( );   // 消す
	return true;
}

// =============================================================================================================================================
// 画面を保存できたかをログに書く
// =============================================================================================================================================
void C_AutoTest::ReportShot( const std::string & path,bool ok )
{
	// 保存できたら
	if(ok)
	{
		WriteLog( "撮影：" + path );
	}
	// できなければ
	else
	{
		WriteLog( "エラー：撮影できない：" + path );
	}
}

// =============================================================================================================================================
// 自動テスト中なら、保存しないことをログに書いて true を返す
// 保存する関数の最初で if(C_AutoTest::SkipSave( "save/〜.txt" )) return; のように使う
// ログに残すので、「どの保存を止めたか」を後で確かめられる
// =============================================================================================================================================
bool C_AutoTest::SkipSave( const char * path )
{
	// 自動テスト中でなければ
	if(!running)
	{
		return false;       // ふつうに保存してよい
	}
	WriteLog( std::string( "保存しない：" ) + path );     // 止めたことを書く
	return true;
}

// =============================================================================================================================================
// ログに「[フレーム数] 文字」を書く
// すぐにファイルへ書き出す（ゲームが途中で落ちても、どこまで進んだかが残るように）
// =============================================================================================================================================
void C_AutoTest::WriteLog( const std::string & text )
{
	// ログを開いていなければ
	if(!logFile.is_open( ))
	{
		return;     // 書かない
	}
	logFile << "[" << frameCount << "] " << text << std::endl;     // std::endl でファイルへすぐ書き出す
}
