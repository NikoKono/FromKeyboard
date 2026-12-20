#pragma once                        // このヘッダーを 1 回だけ読み込む
#include "C_GameObject.h"           // 親クラス（位置・回転・大きさ・色を持つ）
#include "Texture2D.h"              // 画像（作った文字の絵を GPU に送って描く）
#include "C_TextChar.h"             // 1 文字分の情報（文字・色・大きさ・動き）
#include "C_WindowTextMoves.h"      // セリフ全体の動き（揺れ・フェードなど）

#include <string>       // std::string / std::wstring
#include <Windows.h>    // GDI（Windows の、文字を絵に描く機能）

// ================================================================
// C_TextRenderer
// テキスト文字列を実行時にGDIでビットマップとして生成し、テクスチャとして表示
//
// 処理の流れ
//   1. SetRichTextLines() で 1 文字ごとの情報（色・大きさ・動き）を受け取る
//   2. GenerateRichTextTexture() で、全部の文字を 1 枚のテクスチャに描き込む
//      同時に、1 文字ずつのテクスチャ内の位置（charBoundsLines）を記録する
//   3. Draw() で、状況に合わせて次のどれかの方法で描画する
//      ｜個別に動く文字がある           … DrawPerChar()：1 文字ずつ切り出して、文字ごとにずらして描く
//      ｜タイプライター演出の途中        … 行ごとに、表示してよい文字の右端までを切り出して描く
//      ｜それ以外（全文を表示）         … テクスチャ 1 枚をそのまま描く
//
// 文字の番号は、[br] で区切った行をまたいだ通し番号（0 から）
// GetCharIndexAtWorld() / GetCharRectWorld() で、マウスの位置と文字を対応させる（なぞって範囲を選ぶときに使う）
// ================================================================
class C_TextRenderer :public C_GameObject
{
	private:
		int width = 800;                    // ビットマップの幅サイズ（文字の絵を作るたびに、文字の大きさに合わせて決め直す）
		int height = 100;                   // ビットマップの高さサイズ（同上）
		Texture2D* textTex = nullptr;       // 文字テクスチャ（このクラスで作り、Uninit で解放する）
		std::string currentText;            // SetText で受け取った文字列（Regenerate で作り直すときに使う）
		int fontSize = 32;                  // デフォルトのフォントサイズ（SetText で使う大きさ）
		bool displayFlg = true;             // 表示のOnOff
		bool useRichText = false;           // SetText(通常)とSetRichText・SetRichTextLines(装飾)のどちらを最後に使ったか

		std::wstring fontName = L"游ゴシック";      // フォント名を保持（GDI はワイド文字列で受け取る）

		int textColorR = 0;     // 文字の色を調整するための変数（0～255。SetText で使う色）
		int textColorG = 0;     // 緑
		int textColorB = 0;     // 青

		std::vector<std::vector < C_TextChar >> richLines;      // 行ごとに分けた装飾済み文字データ（SetRichTextLines で受け取る。絵を作るときはこちらを使う）
		std::vector<C_TextChar> richChars;                      // 一文字ごとに色・サイズなど装飾情報を持たせたデータ（SetRichText で受け取る）

		void GenerateTextTexture(const std::string& text);      // GDIでテキストをビットマップ化し、Texture2Dに焼きこむ（全部の文字が同じ色・大きさ）
		void GenerateRichTextTexture();                         // 文字の装飾（richLines から、1 文字ごとの色・大きさで 1 枚のテクスチャに描き込む）
		std::wstring ConvertToWide(const std::string& str);     // マルチバイト文字列 → ワイド文字列の変換ヘルパー

		DirectX::SimpleMath::Vector3 baseMovePos = { 0,0,0 };       // 動かす前の基準の位置（今はどこからも使われていない）
		C_WindowTextMoves textMoves;                                // セリフ全体の動き（Draw で毎フレーム、ずらす量を計算する）

		int visibleLineIndex = -1;      // 今何行目まで表示するか（-1 なら制限なしで全文表示）
		int visibleCharInLine = -1;     // その行の中で先頭から何文字まで見せるか（文字数）

	public:
		// 一文字がテクスチャ内でどのXピクセル範囲を占めているかを保持
		struct CharBounds
		{
			int startX;     // この文字の描画開始X座標（テクスチャの左端から右へのピクセル数）
			int endX;       // この文字の描画終了X座標（次の文字の開始X座標と同じ）
		};

	private:
		std::vector<std::vector<CharBounds>> charBoundsLines;       // 行ごとの、1 文字ずつのテクスチャ内のX範囲（GenerateRichTextTexture で記録する）

		bool hasCharMotion = false;     // 個別に動く文字（範囲に感情を付けた文字）があるか
		float charMotionTime = 0.0f;    // 文字ごとの動きの経過時間

		// 1 文字ずつ描画する（個別に動く文字があるときに使う。タイプライター演出の表示範囲にも対応）
		void DrawPerChar(const DirectX::SimpleMath::Vector3& offset);

	public:
		// ワールド座標の位置にある文字の通し番号を返す（[br] を除いたセリフ全体での番号。無ければ -1）
		// 行の右端より右なら、その行の最後の文字とする（なぞるときに選びやすくするため）
		int GetCharIndexAtWorld(float worldX, float worldY)const;

		// 通し番号の文字のワールド座標での中心と大きさを返す（無ければ false）
		bool GetCharRectWorld(int globalIndex, DirectX::SimpleMath::Vector3& outCenter, DirectX::SimpleMath::Vector3& outSize)const;

		bool GetCharBoundsWorldX(int charIndex, float& outStartX, float& outEndX)const;     // 指定した文字番号の文字が、ワールド座標でどのX範囲にあるかを返す（無ければ false）

		void Init()override;        // 初期化（override：親クラスの同じ名前の関数を、この中身に置き換える）
		void Update()override;      // 更新（今は何もしない）
		void Draw()override;        // 描画
		void Uninit()override;      // 終了（文字テクスチャを解放する）

		void SetText(const std::string& text);                                          // 普通の文字列（全部同じ色・大きさ）で文字の絵を作る
		void SetRichText(const std::vector<C_TextChar>& chars);                         // 1 文字ごとの情報を受け取る（ただし絵は richLines から作られる。.cpp を参照）
		void SetRichTextLines(const std::vector<std::vector<C_TextChar>>& lines);       // 行ごとの、1 文字ごとの情報で文字の絵を作る
		void SetFontSize(int size);                                                     // フォントサイズ変更（作り直しはしない）
		void SetFontName(const std::string& name);                                      // フォント変更（作り直しはしない）
		void Regenerate();                                                              // フォントを変えた後に今のテキストで作り直すための再生成処理
		void SetFontColor(float r, float g, float b);                                   // 文字の色を設定する（0～1。作り直しはしない）
		void SetDisplay(bool flg) { displayFlg = flg; }                                 // 表示するかどうか
		int GetCharIndexAtX(float localX)const;                                         // 指定したテクスチャ内ローカルX座標が、何文字目に該当するかを返す（行は見ないので、最初に当たった行の文字になる）
		int GetCharCount()const;                                                        // 文章内の文字数カウント（全部の行の合計）

		// 文字情報を取得
		std::vector<C_TextChar> GetRichChars()const;
		C_WindowTextMoves& GetTextMoves() { return textMoves; }     // セリフ全体の動き（外側から Start 系の関数を呼ぶ）

		void SetVisibleCharCount(int lineIndex,int charInLine);     // タイプライター演出：lineIndex 行目の、先頭から charInLine 文字までを見せる（lineIndex が -1 なら全文）
		int GetCharCountInLine(int lineIndex)const;                 // その行の文字数（無い行なら 0）
		int GetLineCount()const;                                    // 文章の行数
};