#pragma once                        // このヘッダーを 1 回だけ読み込む
#include "system/imgui/imgui.h"     // ImGui（パネル・タブ・画像の表示）
#include <SimpleMath.h>             // Vector2（マウスのワールド座標）

// =================================================================
// C_EditorView
// デバッグ画面を、Unity のように「画面の端に ImGui を並べたエディタ」の見た目にするための共通の部品
//
// ｜ゲームの絵は、いったん画面外のキャンバス（Renderer の Offscreen）に描き、
// 　ImGui の中に縮小した画像として表示する（ゲームの描画の処理は変えずに済む）
// ｜プレビュー画面も別のキャンバスに描き、テストプレイ用に使う
// ｜色：基本は灰色の塗りつぶし、項目は藍色、文字は選択中なら黄色・選択していなければ灰色
//
// 使い方
//   1. Application：フレームの最初に BeginFrame、ゲームを描く前後で BeginGameDraw / EndGameDraw
//   2. シーン：デバッグ画面を出している間、毎フレーム SetActive(true) にして、パネルを並べる
// =================================================================
class C_EditorView
{
	public:
		// ---------- 色 ----------
		static const ImVec4 COLOR_PANEL;			// パネルの塗りつぶし（灰色）
		static const ImVec4 COLOR_PLATE;			// 見出し・タブの板（濃い藍色）
		static const ImVec4 COLOR_ITEM;				// 項目（藍色）
		static const ImVec4 COLOR_ITEM_HOVER;		// マウスを乗せた項目（明るい藍色）
		static const ImVec4 COLOR_SELECTED;			// 選択中の文字・枠（黄色）
		static const ImVec4 COLOR_UNSELECTED;		// 選択していない文字（灰色）
		static const ImVec4 COLOR_TEXT;				// ふつうの文字（明るい灰色）

		// 見出し用の大きなフォントに入れる文字（見出し・タブ・編集項目の名前に使う文字だけにして、フォントの画像を小さくする）
		static const char* HEADER_GLYPHS;

		// ---------- 準備 ----------
		static void ApplyTheme();						// ImGui の色・角の丸み・枠線をエディタ用にする（ImGui の初期化のあとに 1 回呼ぶ）
		static void SetHeaderFont(ImFont* font);		// 見出し用の大きなフォントを覚える（無ければ nullptr でもよい）

		// ---------- エディタを出しているか ----------
		static void SetActive(bool active);		// エディタを出す・やめる（シーンが毎フレーム設定する）
		static bool IsActive();					// 出しているか

		// ---------- Application から呼ぶ ----------
		static void BeginFrame();		// フレームの最初：キャンバスを用意し、前のフレームのゲーム画面の位置を消す
		static void BeginGameDraw();	// ゲームの描画を、ゲーム画面のキャンバスに描くようにする
		static void EndGameDraw();		// 描き込み先を画面に戻し、画面を灰色で塗る（このあと ImGui を描く）

		// ---------- パネル（画面の端に固定したウィンドウ） ----------
		static float GetScale();										// 画面の高さ 1080 を 1 としたときの倍率（文字や板の大きさに掛ける）
		static bool BeginPanel(const char* id, const ImVec2& pos, const ImVec2& size);		// パネルを始める（動かせない・大きさを変えられない）
		static void EndPanel();											// パネルを終わる
		static void Header(const char* label, float height);			// パネルの幅いっぱいの見出しの板（黄色の大きな文字）
		static bool Tab(const char* label, bool selected, const ImVec2& size);		// タブの板（選択中は黄色、それ以外は灰色の文字。押したら true）

		// 編集項目のタイル（黄色の枠の中にアイコン、下に名前の板。押したら true）
		// drawIcon：アイコンを描く関数（描く場所の左上・右下を受け取る）
		static bool Tile(const char* label, bool selected, const ImVec2& size, void (*drawIcon)(ImDrawList* draw, const ImVec2& min, const ImVec2& max));

		// キャンバスの画像を、16:9 のまま area の中いっぱいに表示する（戻り値：マウスが画像の上にあるか）
		// outMin / outMax：実際に表示した画像の左上・右下（画面の座標）
		static bool Canvas(int index, const ImVec2& area, ImVec2& outMin, ImVec2& outMax);

		// 大きなフォントで文字を描く（見出し用。フォントが無ければふつうのフォント）
		static void DrawBigText(ImDrawList* draw, float size, const ImVec2& pos, ImU32 color, const char* text);
		static ImVec2 CalcBigTextSize(float size, const char* text);		// その大きさで描いたときの文字の大きさ

		// ---------- ゲーム画面のマウス ----------
		static void SetGameViewRect(const ImVec2& min, const ImVec2& max, bool hovered);		// ゲーム画面を表示した場所と、マウスが乗っているか
		static bool IsGameViewHovered();													// マウスがゲーム画面の上にあるか
		static bool GetGameMouseWorldPos(DirectX::SimpleMath::Vector2& out);				// マウスの位置を、ゲームのワールド座標にする（ゲーム画面の外なら false）

	private:
		static bool active;					// エディタを出しているか
		static ImFont* headerFont;			// 見出し用の大きなフォント
		static bool gameViewValid;			// このフレームでゲーム画面を表示したか
		static bool gameViewHovered;		// マウスがゲーム画面の上にあるか
		static ImVec2 gameViewMin;			// ゲーム画面の左上（画面の座標）
		static ImVec2 gameViewMax;			// ゲーム画面の右下（画面の座標）
};
