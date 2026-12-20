#include "C_EditorView.h"       // このファイルで中身を書くクラスの宣言
#include "Renderer.h"           // 画面外のキャンバス（BeginOffscreen など）・ブレンドの切り替え
#include "Camera.h"             // g_Camera（マウスのワールド座標に、カメラのずれを足す）

#include <algorithm>            // std::min

// ---------- 色（0 〜 1 の RGBA） ----------
const ImVec4 C_EditorView::COLOR_PANEL      = ImVec4(0.50f, 0.50f, 0.50f, 1.00f);       // 灰色
const ImVec4 C_EditorView::COLOR_PLATE      = ImVec4(0.06f, 0.15f, 0.26f, 1.00f);       // 濃い藍色（見出し・タブの板）
const ImVec4 C_EditorView::COLOR_ITEM       = ImVec4(0.09f, 0.37f, 0.51f, 1.00f);       // 藍色（項目）
const ImVec4 C_EditorView::COLOR_ITEM_HOVER = ImVec4(0.16f, 0.48f, 0.65f, 1.00f);       // 明るい藍色（マウスを乗せた項目）
const ImVec4 C_EditorView::COLOR_SELECTED   = ImVec4(1.00f, 0.95f, 0.00f, 1.00f);       // 黄色（選択中）
const ImVec4 C_EditorView::COLOR_UNSELECTED = ImVec4(0.62f, 0.62f, 0.62f, 1.00f);       // 灰色（選択していない）
const ImVec4 C_EditorView::COLOR_TEXT       = ImVec4(0.90f, 0.90f, 0.90f, 1.00f);       // 明るい灰色（ふつうの文字）

// 見出し用の大きなフォントに入れる文字
const char* C_EditorView::HEADER_GLYPHS = "編集項目ゲームプレビューパラメータパーツアニメーションカメラ文字感情エフェクトアイウのぶれ!！0123456789";

bool    C_EditorView::active = false;               // 最初はエディタを出さない
ImFont* C_EditorView::headerFont = nullptr;         // 見出し用のフォントは Application が設定する
bool    C_EditorView::gameViewValid = false;        // ゲーム画面はまだ表示していない
bool    C_EditorView::gameViewHovered = false;      // マウスは乗っていない
ImVec2  C_EditorView::gameViewMin = ImVec2(0, 0);   // ゲーム画面の左上
ImVec2  C_EditorView::gameViewMax = ImVec2(0, 0);   // ゲーム画面の右下

// =================================================================
// ImGui の色・角の丸み・枠線をエディタ用にする
// 基本は灰色の塗りつぶし、項目（入力欄・ボタン・見出し）は藍色、チェックや動かしている部品は黄色
// =================================================================
void C_EditorView::ApplyTheme()
{
    ImGuiStyle& style = ImGui::GetStyle();      // ImGui の見た目の設定（& なので直接書き換える）

    // ---------- 形 ----------
    style.WindowRounding = 0.0f;        // ウィンドウの角を丸めない
    style.ChildRounding = 0.0f;         // 子の領域の角も丸めない
    style.FrameRounding = 0.0f;         // 入力欄・ボタンの角も丸めない
    style.GrabRounding = 0.0f;          // スライダーのつまみの角も丸めない
    style.TabRounding = 0.0f;           // タブの角も丸めない
    style.WindowBorderSize = 2.0f;      // ウィンドウの枠線の太さ（パネルの区切りを見えるようにする）
    style.WindowPadding = ImVec2(10.0f, 10.0f);     // ウィンドウの内側の余白
    style.ItemSpacing = ImVec2(8.0f, 6.0f);         // 部品どうしの間隔

    // ---------- 色 ----------
    ImVec4* c = style.Colors;                                           // 色の一覧
    const ImVec4 itemActive = ImVec4(0.22f, 0.56f, 0.75f, 1.00f);       // 押している項目（さらに明るい藍色）

    c[ImGuiCol_Text]                 = COLOR_TEXT;                                  // 文字
    c[ImGuiCol_TextDisabled]         = ImVec4(0.75f, 0.75f, 0.75f, 1.00f);          // 薄い文字（説明）
    c[ImGuiCol_WindowBg]             = COLOR_PANEL;                                 // ウィンドウの塗りつぶし
    c[ImGuiCol_ChildBg]              = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);              // 子の領域は透明（ウィンドウの灰色が見える）
    c[ImGuiCol_PopupBg]              = ImVec4(0.38f, 0.38f, 0.38f, 0.98f);          // プルダウンなどの塗りつぶし（少し暗い灰色）
    c[ImGuiCol_Border]               = ImVec4(0.92f, 0.92f, 0.92f, 1.00f);          // 枠線（白に近い色）
    c[ImGuiCol_FrameBg]              = COLOR_ITEM;                                  // 入力欄
    c[ImGuiCol_FrameBgHovered]       = COLOR_ITEM_HOVER;                            // マウスを乗せた入力欄
    c[ImGuiCol_FrameBgActive]        = itemActive;                                  // 操作中の入力欄
    c[ImGuiCol_TitleBg]              = COLOR_PLATE;                                 // タイトルバー
    c[ImGuiCol_TitleBgActive]        = COLOR_PLATE;                                 // 選択中のタイトルバー
    c[ImGuiCol_TitleBgCollapsed]     = COLOR_PLATE;                                 // たたんだタイトルバー
    c[ImGuiCol_ScrollbarBg]          = ImVec4(0.42f, 0.42f, 0.42f, 1.00f);          // スクロールバーの溝
    c[ImGuiCol_ScrollbarGrab]        = COLOR_PLATE;                                 // スクロールバーのつまみ
    c[ImGuiCol_ScrollbarGrabHovered] = COLOR_ITEM;                                  // マウスを乗せたつまみ
    c[ImGuiCol_ScrollbarGrabActive]  = COLOR_ITEM_HOVER;                            // 動かしているつまみ
    c[ImGuiCol_CheckMark]            = COLOR_SELECTED;                              // チェックの印（選択中なので黄色）
    c[ImGuiCol_SliderGrab]           = ImVec4(0.10f, 0.63f, 0.85f, 1.00f);          // スライダーのつまみ（水色）
    c[ImGuiCol_SliderGrabActive]     = COLOR_SELECTED;                              // 動かしているつまみ（黄色）
    c[ImGuiCol_Button]               = COLOR_ITEM;                                  // ボタン
    c[ImGuiCol_ButtonHovered]        = COLOR_ITEM_HOVER;                            // マウスを乗せたボタン
    c[ImGuiCol_ButtonActive]         = itemActive;                                  // 押しているボタン
    c[ImGuiCol_Header]               = COLOR_ITEM;                                  // 見出し・選んだ項目
    c[ImGuiCol_HeaderHovered]        = COLOR_ITEM_HOVER;                            // マウスを乗せた見出し
    c[ImGuiCol_HeaderActive]         = itemActive;                                  // 押している見出し
    c[ImGuiCol_Separator]            = ImVec4(0.80f, 0.80f, 0.80f, 1.00f);          // 区切りの線
    c[ImGuiCol_Tab]                  = COLOR_PLATE;                                 // タブ
    c[ImGuiCol_TabHovered]           = COLOR_ITEM_HOVER;                            // マウスを乗せたタブ
    c[ImGuiCol_TabSelected]          = COLOR_ITEM;                                  // 選んでいるタブ
    c[ImGuiCol_TableHeaderBg]        = COLOR_PLATE;                                 // 表の見出しの行
    c[ImGuiCol_TableRowBg]           = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);              // 表の行（透明）
    c[ImGuiCol_TableRowBgAlt]        = ImVec4(0.0f, 0.0f, 0.0f, 0.08f);             // 表の 1 行おきの行（少し暗く）
    c[ImGuiCol_TextSelectedBg]       = ImVec4(1.00f, 0.95f, 0.00f, 0.35f);          // 選択した文字の背景（薄い黄色）
}

// =================================================================
// 見出し用の大きなフォントを覚える
// =================================================================
void C_EditorView::SetHeaderFont(ImFont* font)
{
    headerFont = font;      // 覚える（nullptr ならふつうのフォントで描く）
}

// =================================================================
// エディタを出す・やめる
// =================================================================
void C_EditorView::SetActive(bool isActive)
{
    active = isActive;      // 覚える
    // やめるなら
    if (!active)
    {
        gameViewValid = false;          // ゲーム画面の位置も無しにする
        gameViewHovered = false;        // 同上
    }
}

// =================================================================
// エディタを出しているか
// =================================================================
bool C_EditorView::IsActive()
{
    return active;
}

// =================================================================
// フレームの最初（ImGui の画面を作る前）に呼ぶ
// キャンバスはここで用意する。ImGui は作った画像を描画のときまで覚えているので、
// 画面を作ったあとにキャンバスを作り直すと、消えた画像を描こうとしてしまうため
// =================================================================
void C_EditorView::BeginFrame()
{
    gameViewValid = false;          // このフレームのゲーム画面の位置は、パネルを並べたときに決まる
    gameViewHovered = false;        // 同上

    // エディタを出していれば
    if (active)
    {
        // キャンバスを 1 つずつ
        for (int i = 0; i < Renderer::OFFSCREEN_COUNT; i++)
        {
            Renderer::PrepareOffscreen(i);      // 画面と同じ大きさで用意する（同じ大きさならそのまま）
        }
    }
}

// =================================================================
// ゲームの描画を、ゲーム画面のキャンバス（0 番）に描くようにする
// =================================================================
void C_EditorView::BeginGameDraw()
{
    const float black[4] = { 0.0f, 0.0f, 0.0f, 1.0f };      // 黒（ゲームの背景が無いところ）
    Renderer::BeginOffscreen(0, black);                     // 0 番のキャンバスに描き始める
}

// =================================================================
// 描き込み先を画面に戻し、画面を灰色で塗る（このあと ImGui のパネルを描く）
// =================================================================
void C_EditorView::EndGameDraw()
{
    Renderer::EndOffscreen();                                                           // 画面に戻す
    const float gray[4] = { COLOR_PANEL.x, COLOR_PANEL.y, COLOR_PANEL.z, 1.0f };        // パネルと同じ灰色
    Renderer::ClearScreen(gray);                                                        // 画面を塗りつぶす
}

// =================================================================
// 画面の高さ 1080 を 1 としたときの倍率
// =================================================================
float C_EditorView::GetScale()
{
    float height = ImGui::GetIO().DisplaySize.y;        // 今の画面の高さ
    return (height > 0.0f) ? height / 1080.0f : 1.0f;   // 1080 に対する割合
}

// =================================================================
// パネルを始める（画面の端に固定する。動かせない・大きさを変えられない・タイトルバーなし）
// =================================================================
bool C_EditorView::BeginPanel(const char* id, const ImVec2& pos, const ImVec2& size)
{
    ImGui::SetNextWindowPos(pos);           // 毎フレーム同じ場所に置く
    ImGui::SetNextWindowSize(size);         // 毎フレーム同じ大きさにする
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                             ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings |
                             ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollbar |
                             ImGuiWindowFlags_NoScrollWithMouse;                                     // 固定したパネル（スクロールは中の子の領域で行う）
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));       // 見出しの板を端までくっつけるため、余白を 0 にする
    bool opened = ImGui::Begin(id, nullptr, flags);                             // ウィンドウを始める
    ImGui::PopStyleVar();                                                       // 余白を戻す
    return opened;                                                              // 中身を描くか
}

// =================================================================
// パネルを終わる
// =================================================================
void C_EditorView::EndPanel()
{
    ImGui::End();
}

// =================================================================
// 大きなフォントで文字を描く
// =================================================================
void C_EditorView::DrawBigText(ImDrawList* draw, float size, const ImVec2& pos, ImU32 color, const char* text)
{
    ImFont* font = (headerFont != nullptr) ? headerFont : ImGui::GetFont();     // 大きなフォントが無ければ、ふつうのフォント
    draw->AddText(font, size, pos, color, text);                                // その大きさで描く
}

// =================================================================
// 大きなフォントで描いたときの文字の大きさ
// =================================================================
ImVec2 C_EditorView::CalcBigTextSize(float size, const char* text)
{
    ImFont* font = (headerFont != nullptr) ? headerFont : ImGui::GetFont();     // 描くときと同じフォント
    return font->CalcTextSizeA(size, FLT_MAX, 0.0f, text);                      // 折り返さずに測る
}

// =================================================================
// パネルの幅いっぱいの見出しの板（濃い藍色の板に、黄色の大きな文字を真ん中に描く）
// =================================================================
void C_EditorView::Header(const char* label, float height)
{
    ImDrawList* draw = ImGui::GetWindowDrawList();                      // このウィンドウに描く
    ImVec2 min = ImGui::GetCursorScreenPos();                           // 板の左上（今の書き出し位置）
    ImVec2 max = ImVec2(min.x + ImGui::GetContentRegionAvail().x, min.y + height);     // 板の右下（幅いっぱい）

    draw->AddRectFilled(min, max, ImGui::GetColorU32(COLOR_PLATE));                     // 板
    draw->AddRect(min, max, ImGui::GetColorU32(ImGuiCol_Border), 0.0f, 0, 2.0f);        // 板の枠線

    float textSize = height * 0.62f;                                                    // 文字の大きさ（板の高さに合わせる）
    ImVec2 size = CalcBigTextSize(textSize, label);                                     // 文字の大きさ
    ImVec2 pos = ImVec2((min.x + max.x - size.x) * 0.5f, (min.y + max.y - size.y) * 0.5f);     // 真ん中
    DrawBigText(draw, textSize, pos, ImGui::GetColorU32(COLOR_SELECTED), label);       // 黄色で描く

    ImGui::Dummy(ImVec2(max.x - min.x, height));        // 板の分だけ書き出し位置を下げる
}

// =================================================================
// タブの板（選択中は黄色、それ以外は灰色の文字。押したら true）
// =================================================================
bool C_EditorView::Tab(const char* label, bool selected, const ImVec2& size)
{
    ImDrawList* draw = ImGui::GetWindowDrawList();          // このウィンドウに描く
    ImVec2 min = ImGui::GetCursorScreenPos();               // 板の左上
    bool pressed = ImGui::InvisibleButton(label, size);     // 見えないボタン（押した・乗せたを調べる）
    bool hovered = ImGui::IsItemHovered();                  // マウスが乗っているか
    ImVec2 max = ImVec2(min.x + size.x, min.y + size.y);    // 板の右下

    draw->AddRectFilled(min, max, ImGui::GetColorU32(hovered && !selected ? COLOR_ITEM : COLOR_PLATE));     // 板（乗せていれば藍色）
    draw->AddRect(min, max, ImGui::GetColorU32(ImGuiCol_Border), 0.0f, 0, 2.0f);                           // 枠線

    float textSize = size.y * 0.62f;                                                                        // 文字の大きさ
    ImVec2 textDim = CalcBigTextSize(textSize, label);                                                      // 文字の大きさ
    ImVec2 pos = ImVec2((min.x + max.x - textDim.x) * 0.5f, (min.y + max.y - textDim.y) * 0.5f);            // 真ん中
    DrawBigText(draw, textSize, pos, ImGui::GetColorU32(selected ? COLOR_SELECTED : COLOR_UNSELECTED), label);     // 選択中は黄色、それ以外は灰色

    return pressed;     // 押したか
}

// =================================================================
// 編集項目のタイル
// 黄色の枠の中にアイコンを描き、枠の下に名前の板を重ねる（選択中の名前は黄色、それ以外は灰色）
// =================================================================
bool C_EditorView::Tile(const char* label, bool selected, const ImVec2& size, void (*drawIcon)(ImDrawList* draw, const ImVec2& min, const ImVec2& max))
{
    ImDrawList* draw = ImGui::GetWindowDrawList();          // このウィンドウに描く
    ImVec2 min = ImGui::GetCursorScreenPos();               // タイルの左上
    bool pressed = ImGui::InvisibleButton(label, size);     // 見えないボタン
    bool hovered = ImGui::IsItemHovered();                  // マウスが乗っているか

    float labelH = size.y * 0.24f;                                          // 名前の板の高さ
    ImVec2 frameMin = ImVec2(min.x + size.x * 0.10f, min.y);                // 枠の左上（左右に少し余白）
    ImVec2 frameMax = ImVec2(min.x + size.x * 0.90f, min.y + size.y - labelH * 0.55f);     // 枠の右下（名前の板が半分重なる）

    // マウスが乗っていれば
    if (hovered)
    {
        draw->AddRectFilled(frameMin, frameMax, IM_COL32(255, 255, 255, 30));      // 少し明るくする
    }
    // アイコンを描く関数があれば
    if (drawIcon != nullptr)
    {
        float pad = (frameMax.x - frameMin.x) * 0.10f;                                                          // 枠の内側の余白
        drawIcon(draw, ImVec2(frameMin.x + pad, frameMin.y + pad), ImVec2(frameMax.x - pad, frameMax.y - pad));     // 枠の内側に描く
    }
    draw->AddRect(frameMin, frameMax, ImGui::GetColorU32(COLOR_SELECTED), 0.0f, 0, 4.0f);      // 黄色の枠

    // 名前の板（枠の下側に重ねる）
    float textSize = labelH * 0.78f;                                                            // 文字の大きさ
    ImVec2 textDim = CalcBigTextSize(textSize, label);                                          // 文字の大きさ
    float plateW = textDim.x + labelH * 0.6f;                                                   // 板の幅（文字の幅 + 余白）
    ImVec2 plateMin = ImVec2(min.x + (size.x - plateW) * 0.5f, min.y + size.y - labelH);        // 板の左上（真ん中寄せ）
    ImVec2 plateMax = ImVec2(plateMin.x + plateW, min.y + size.y);                              // 板の右下
    draw->AddRectFilled(plateMin, plateMax, ImGui::GetColorU32(COLOR_PLATE));                   // 板
    ImVec2 pos = ImVec2(plateMin.x + (plateW - textDim.x) * 0.5f, plateMin.y + (labelH - textDim.y) * 0.5f);      // 文字の位置（真ん中）
    DrawBigText(draw, textSize, pos, ImGui::GetColorU32(selected ? COLOR_SELECTED : COLOR_UNSELECTED), label);    // 選択中は黄色、それ以外は灰色

    return pressed;     // 押したか
}

// 画像を描く前に、半透明の合成を切る（キャンバスの透明度で、絵が透けて見えないようにする）
static void SetOpaqueBlend(const ImDrawList*, const ImDrawCmd*)
{
    Renderer::SetBlendState(BS_NONE);       // 合成しない（そのままの色で描く）
}

// =================================================================
// キャンバスの画像を、16:9 のまま area の中いっぱいに、真ん中に表示する
// 戻り値：マウスが画像の上にあるか
// =================================================================
bool C_EditorView::Canvas(int index, const ImVec2& area, ImVec2& outMin, ImVec2& outMax)
{
    ImVec2 start = ImGui::GetCursorScreenPos();         // 表示できる場所の左上
    float width = area.x;                               // まず横幅いっぱいにしてみる
    float height = width * 9.0f / 16.0f;                // 16:9 の高さ
    // 高さが入りきらなければ
    if (height > area.y)
    {
        height = area.y;                    // 高さいっぱいにして
        width = height * 16.0f / 9.0f;      // 横幅を合わせる
    }

    outMin = ImVec2(start.x + (area.x - width) * 0.5f, start.y + (area.y - height) * 0.5f);     // 真ん中に置いたときの左上
    outMax = ImVec2(outMin.x + width, outMin.y + height);                                       // 右下

    ImGui::SetCursorScreenPos(outMin);                                      // 画像の場所に移る
    ImGui::InvisibleButton("##canvas", ImVec2(width, height));              // 見えないボタン（マウスを調べる。クリックしてもウィンドウが動かないようにする）
    bool hovered = ImGui::IsItemHovered();                                  // マウスが乗っているか

    ImDrawList* draw = ImGui::GetWindowDrawList();                          // このウィンドウに描く
    ID3D11ShaderResourceView* srv = Renderer::GetOffscreenSRV(index);       // キャンバスの画像
    // 画像があれば
    if (srv != nullptr)
    {
        draw->AddCallback(SetOpaqueBlend, nullptr);                         // 合成を切ってから
        draw->AddImage((ImTextureID)srv, outMin, outMax);                   // 画像を描き
        draw->AddCallback(ImDrawCallback_ResetRenderState, nullptr);        // ImGui の描き方に戻す
    }
    // まだ無ければ（エディタを出した最初のフレーム）
    else
    {
        draw->AddRectFilled(outMin, outMax, IM_COL32(0, 0, 0, 255));        // 黒く塗っておく
    }
    draw->AddRect(outMin, outMax, IM_COL32(0, 0, 0, 255), 0.0f, 0, 2.0f);  // 黒い枠

    ImGui::SetCursorScreenPos(ImVec2(start.x, start.y + area.y));       // 書き出し位置を、表示できる場所の下へ
    ImGui::Dummy(ImVec2(0.0f, 0.0f));                                   // 位置を確定する
    return hovered;                                                     // マウスが乗っているか
}

// =================================================================
// ゲーム画面を表示した場所と、マウスが乗っているかを覚える
// =================================================================
void C_EditorView::SetGameViewRect(const ImVec2& min, const ImVec2& max, bool hovered)
{
    gameViewMin = min;              // 左上
    gameViewMax = max;              // 右下
    gameViewHovered = hovered;      // マウスが乗っているか
    gameViewValid = true;           // このフレームで表示した
}

// =================================================================
// マウスがゲーム画面の上にあるか
// =================================================================
bool C_EditorView::IsGameViewHovered()
{
    return gameViewValid && gameViewHovered;
}

// =================================================================
// マウスの位置を、ゲームのワールド座標にする（Input::GetMouseWorldPos のゲーム画面版）
// ゲーム画面の中での割合を、基準の解像度（1280 × 720）に当てはめ、カメラのずれを足す
// =================================================================
bool C_EditorView::GetGameMouseWorldPos(DirectX::SimpleMath::Vector2& out)
{
    // このフレームでゲーム画面を表示していなければ
    if (!gameViewValid)
    {
        return false;       // 求められない
    }

    ImVec2 mouse = ImGui::GetIO().MousePos;                                         // マウスの位置（ウィンドウの中の座標）
    float ratioX = (mouse.x - gameViewMin.x) / (gameViewMax.x - gameViewMin.x);     // ゲーム画面の中での横の割合（0 〜 1）
    float ratioY = (mouse.y - gameViewMin.y) / (gameViewMax.y - gameViewMin.y);     // 縦の割合（0 〜 1）
    // ゲーム画面の外なら
    if (ratioX < 0.0f || ratioX > 1.0f || ratioY < 0.0f || ratioY > 1.0f)
    {
        return false;       // 求められない
    }

    const float baseWidth = 1280.0f;        // カメラと同じ基準の横幅
    const float baseHeight = 720.0f;        // 基準の高さ
    DirectX::SimpleMath::Vector3 camOffset = g_Camera.GetOffset2D();        // カメラのずれ

    out.x = ratioX * baseWidth - baseWidth * 0.5f + camOffset.x;        // 左端が -640、右端が 640
    out.y = baseHeight * 0.5f - ratioY * baseHeight + camOffset.y;      // 上端が 360、下端が -360
    return true;                                                        // 求められた
}
