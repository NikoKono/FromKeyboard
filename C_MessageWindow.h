#pragma once                        // このヘッダーを 1 回だけ読み込む
#include "C_GameObject.h"           // 親クラス（位置・回転・大きさ・色と、描く画像 renderer を持つ）
#include "C_TextRenderer.h"         // セリフの文字を画像にして描くクラス
#include "Texture2D.h"              // 画像（メッセージウィンドウの枠・話者アイコン）
#include "C_WindowTextMoves.h"      // 文字の動き（揺れ・跳ねなど）
#include <map>                      // std::map（話者の種類 → アイコン画像 の表）
#include <string>                   // std::string

// ==================================================================================================================================================
// SpeakerType列挙型
// メッセージウィンドウでしゃべるキャラクターの種類
// 今後、新しいキャラクターが増えたらここに追加していく
// =================================================================================================================================================
enum class SpeakerType
{
	NONE,       // 話者なし（アイコンを出さない）
	CORE,       // コア
	PLAYER,     // プレイヤー
};

// スライムの顔のレパートリーを増やしてみる（今はどこからも使われていない）
enum class SlimeTexType
{
	NORMAL,         // 真顔（原画）
	LOW_HAPPY,      // すこし嬉しい
	HAPPY,          // そこそこ嬉しい
	SAD,            // 悲しい
};

// ==================================================================================================================================================
// C_MessageWindowクラス
// メッセージウィンドウ、セリフテキスト、話者アイコンの３つを管理するクラス
// ほかのシーンでも呼び出せるようにするため
// =================================================================================================================================================
class C_MessageWindow :public C_GameObject
{
	private:
		//DirectX::SimpleMath::Vector3 dialogueBasePos = { 0,-250,0 };	// dialogueText の揺れる前の基準位置
		//C_WindowTextMoves textMoves;		// メッセージウィンドウはテキストの動きを持っている

		Texture2D* windowTex = nullptr;             // テクスチャ：メッセージウィンドウ（シーンから受け取るだけ。解放はシーン側で行う）
		C_GameObject* speakerIcon = nullptr;        // ゲームオブジェクト：話者アイコン（アイコンごとに明るさや位置を調整したいためテクスチャ型ではない）
		C_TextRenderer* dialogueText = nullptr;     // 表示テキスト（このクラスで作り、Uninit で解放する）

		bool displayFlg = true;     // 表示するか否か（false なら Draw で何も描かない）

		// セリフテキストの左上を置く位置
		// メッセージウィンドウの左上を (0,0) として、x は右方向、y は下方向へのピクセル数
		// 文字数が変わってもこの位置から書き始められる（左揃え）
		DirectX::SimpleMath::Vector2 textAnchor = { 200.0f, 40.0f };

		// 話者ごとのアイコンテクスチャをあらかじめ登録しておく辞書（話者の種類 → アイコン画像）
		std::map<SpeakerType, Texture2D*> speakerIconTextures;

	public:
		void Init()override;        // 初期化（override：親クラスの同じ名前の関数を、この中身に置き換える）
		void Update()override;      // 更新（今は何もしない）
		void Draw()override;        // 描画（ウィンドウ → アイコン → セリフの順に描く）
		void Uninit()override;      // 終了（アイコンとセリフの部品を解放する）

		void SetWindowTexture(Texture2D* tex);      // メッセージウィンドウの画像を指定する

		// 話者アイコンのテクスチャをあらかじめ登録しておく
		void RegisterSpeakerIcon(SpeakerType type, Texture2D* iconTex);

		// 登録済みのアイコンの中から指定した話者のものに切り替える
		void SetSpeaker(SpeakerType type);

		// 話者アイコンのテクスチャを直接差し替える（気分による表情の変化など）
		// テクスチャの解放は呼び出し側のシーンで行うこと
		void SetSpeakerIconTexture(Texture2D* tex) { if (speakerIcon != nullptr) speakerIcon->renderer = tex; }

		void SetDialogueText(const std::string& text);                      // セリフを普通の文字（装飾なし）で指定する
		void SetDialogueRichText(const std::vector<C_TextChar>& chars);     // セリフを 1 文字ごとの情報付きで渡す（ただし絵は前に SetDialogueRichLines で渡した行から作られる。C_TextRenderer::SetRichText を参照）
		void SetTextColor(float r, float g, float b);                       // 文字の色を変え、今のセリフで作り直す
		void SetFontName(const std::string& name);                          // フォントを変える（次にセリフを指定したときに反映される）
		void SetFontSize(int fontSize);                                     // 文字の大きさを変える（次に SetDialogueText で指定したセリフに反映される。行ごとの指定では 1 文字ごとの大きさが使われる）

		void SetDisplay(bool flg);                      // 表示する / 隠す
		bool IsDisplay()const { return displayFlg; }    // 表示しているか

		std::vector<C_TextChar> GetDialogueRichChars()const;    // 今のセリフの 1 文字ごとの情報（セリフの部品が無ければ空）

		C_WindowTextMoves& GetTextMoves() { return dialogueText->GetTextMoves(); }      // 外側からStart系の関数を呼べるようにする

		// セリフテキストの描画クラス（マウスでなぞった位置の文字を調べるときに使う）
		C_TextRenderer* GetDialogueRenderer()const { return dialogueText; }

		void SetDialogueRichLines(const std::vector<std::vector<C_TextChar>>& lines);       // セリフを行ごと（[br] で区切った行）に、1 文字ごとの情報付きで指定する

		void SetDialogueVisibleCharCount(int lineIndex,int charInLine);     // タイプライター演出：lineIndex 行目の、先頭から charInLine 文字までを見せる（lineIndex が -1 なら全文）
		int GetDialogueCharCountInLine(int lineIndex)const;                 // その行の文字数（無い行なら 0）
		int GetDialogueLineCount()const;                                    // セリフの行数

		// セリフテキストの左上を置く位置を指定する（ウィンドウ左上からの右・下方向のピクセル数）
		void SetDialogueTextAnchor(float x, float y) { textAnchor = { x, y }; }
		DirectX::SimpleMath::Vector2 GetDialogueTextAnchor()const { return textAnchor; }    // セリフテキストの左上を置く位置を取得する
};