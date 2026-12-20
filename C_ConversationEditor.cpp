// =====================================================================
// C_ConversationScene のデバッグ画面（エディタ）
// Unity のように、画面の端に ImGui のパネルを並べる（F1 でデバッグモードにすると、すぐこの配置になる）
//
// ┌──────────┬───────────────────┬──────────┐
// │ 編集項目 │ ゲーム ｜ プレビュー │          │
// │（タイル）│（ゲームの絵を縮小）   │ パラメータ │
// ├──────────┴───────────────────┤（選んだ   │
// │ パーツ ｜ アニメーション（Live2D）     │  編集項目）│
// └──────────────────────────────┴──────────┘
//
// ｜ゲーム画面   ：実際にゲームに表示されているもの（文字をなぞって範囲を選ぶのも、ここで行う）
// ｜プレビュー画面：選んだ感情の演出だけを試す（何も映っていない方眼の上でカメラのぶれを見る・エフェクトの出方を見るなど）
// ｜パラメータ   ：左上で選んだ編集項目（カメラ・文字・感情・エフェクト）の設定
// ｜下のパネル   ：Live2D のパラメータとレイヤー（パーツ）、モーションと場面への保存（アニメーション）
// =====================================================================
#include "C_ConversationScene.h"        // このファイルで中身を書くクラスの宣言
#include "C_EditorView.h"               // パネル・タブ・タイル・キャンバスの表示
#include "C_TextEncodingHelper.h"       // フォント名の一覧（g_FontNames）
#include "Renderer.h"                   // プレビュー用のキャンバス（BeginOffscreen）
#include "Camera.h"                     // g_Camera（プレビュー画面だけのカメラのずれ）
#include "system/imgui/imgui.h"         // ImGui

#include <algorithm>        // std::min
#include <cmath>            // std::floor

// 名前の無い namespace：この中のものは、このファイルの中だけで使える
namespace
{
    // ---------- 編集項目のアイコン（タイルの枠の内側に、ImGui の図形で描く） ----------

    // カメラ：黒い本体・フィルムの 2 つの丸・横のレンズ
    void DrawCameraIcon(ImDrawList* draw, const ImVec2& min, const ImVec2& max)
    {
        const ImU32 body = IM_COL32(40, 40, 40, 255);       // 本体の色（黒に近い灰色）
        float w = max.x - min.x;                            // 描ける幅
        float h = max.y - min.y;                            // 描ける高さ
        float r = w * 0.15f;                                // フィルムの丸の半径

        draw->AddCircleFilled(ImVec2(min.x + w * 0.45f, min.y + h * 0.28f), r, body);       // 左のフィルムの丸
        draw->AddCircleFilled(ImVec2(min.x + w * 0.75f, min.y + h * 0.28f), r, body);       // 右のフィルムの丸
        draw->AddRectFilled(ImVec2(min.x + w * 0.30f, min.y + h * 0.42f), ImVec2(min.x + w * 0.95f, min.y + h * 0.85f), body);     // 本体
        draw->AddTriangle(ImVec2(min.x + w * 0.05f, min.y + h * 0.50f), ImVec2(min.x + w * 0.28f, min.y + h * 0.64f),
                          ImVec2(min.x + w * 0.05f, min.y + h * 0.78f), body, w * 0.03f);                                       // 横のレンズ（三角の線）
    }

    // 文字：色の違う「アイウ」
    void DrawTextIcon(ImDrawList* draw, const ImVec2& min, const ImVec2& max)
    {
        float w = max.x - min.x;                                    // 描ける幅
        float size = w * 0.42f;                                     // 1 文字の大きさ
        float y = min.y + (max.y - min.y - size) * 0.5f;            // 縦の真ん中
        const char* chars[3] = { "ア", "イ", "ウ" };                // 描く文字
        const ImU32 colors[3] = { IM_COL32(60, 190, 230, 255), IM_COL32(140, 110, 230, 255), IM_COL32(240, 90, 140, 255) };     // 水色・紫・ピンク
        // 1 文字ずつ
        for (int i = 0; i < 3; i++)
        {
            C_EditorView::DrawBigText(draw, size, ImVec2(min.x + w * 0.02f + w * 0.32f * i, y + (i == 1 ? size * 0.12f : 0.0f)), colors[i], chars[i]);     // 少しずらして並べる（イだけ下げる）
        }
    }

    // 顔を 1 つ描く（mood：0 = にっこり　1 = 笑い　2 = 怒り　3 = 悲しみ）
    void DrawFace(ImDrawList* draw, const ImVec2& center, float r, ImU32 color, int mood)
    {
        const ImU32 line = IM_COL32(60, 40, 30, 255);       // 目と口の色（こげ茶）
        float t = r * 0.10f;                                // 線の太さ

        draw->AddCircleFilled(center, r, color);                                                            // 顔
        draw->AddCircleFilled(ImVec2(center.x - r * 0.45f, center.y + r * 0.15f), r * 0.16f, IM_COL32(255, 130, 140, 160));     // 左のほっぺ
        draw->AddCircleFilled(ImVec2(center.x + r * 0.45f, center.y + r * 0.15f), r * 0.16f, IM_COL32(255, 130, 140, 160));     // 右のほっぺ

        // 表情で目と口を描き分ける
        switch (mood)
        {
            // にっこり：点の目と、下に開いた口
            case 0:
                draw->AddCircleFilled(ImVec2(center.x - r * 0.32f, center.y - r * 0.22f), r * 0.10f, line);       // 左目
                draw->AddCircleFilled(ImVec2(center.x + r * 0.32f, center.y - r * 0.22f), r * 0.10f, line);       // 右目
                draw->PathArcTo(ImVec2(center.x, center.y + r * 0.05f), r * 0.45f, 0.2f, 2.94f);                  // 口（下側の弧）
                draw->PathStroke(line, 0, t);                                                                       // 線にする
                break;

            // 笑い：弧の目と、下に開いた口
            case 1:
                draw->PathArcTo(ImVec2(center.x - r * 0.32f, center.y - r * 0.12f), r * 0.18f, 3.5f, 5.9f);       // 左目（上側の弧）
                draw->PathStroke(line, 0, t);                                                                       // 線にする
                draw->PathArcTo(ImVec2(center.x + r * 0.32f, center.y - r * 0.12f), r * 0.18f, 3.5f, 5.9f);       // 右目
                draw->PathStroke(line, 0, t);                                                                       // 線にする
                draw->PathArcTo(ImVec2(center.x, center.y + r * 0.10f), r * 0.40f, 0.3f, 2.84f);                  // 口
                draw->PathStroke(line, 0, t);                                                                       // 線にする
                break;

            // 怒り：つり上がった眉と、への字の口
            case 2:
                draw->AddLine(ImVec2(center.x - r * 0.55f, center.y - r * 0.45f), ImVec2(center.x - r * 0.15f, center.y - r * 0.25f), line, t);     // 左の眉
                draw->AddLine(ImVec2(center.x + r * 0.55f, center.y - r * 0.45f), ImVec2(center.x + r * 0.15f, center.y - r * 0.25f), line, t);     // 右の眉
                draw->AddCircleFilled(ImVec2(center.x - r * 0.32f, center.y - r * 0.08f), r * 0.09f, line);       // 左目
                draw->AddCircleFilled(ImVec2(center.x + r * 0.32f, center.y - r * 0.08f), r * 0.09f, line);       // 右目
                draw->PathArcTo(ImVec2(center.x, center.y + r * 0.65f), r * 0.35f, 3.6f, 5.8f);                   // 口（上側の弧）
                draw->PathStroke(line, 0, t);                                                                       // 線にする
                break;

            // 悲しみ：下がった眉と、への字の口
            default:
                draw->AddLine(ImVec2(center.x - r * 0.55f, center.y - r * 0.25f), ImVec2(center.x - r * 0.15f, center.y - r * 0.45f), line, t);     // 左の眉
                draw->AddLine(ImVec2(center.x + r * 0.55f, center.y - r * 0.25f), ImVec2(center.x + r * 0.15f, center.y - r * 0.45f), line, t);     // 右の眉
                draw->AddCircleFilled(ImVec2(center.x - r * 0.32f, center.y - r * 0.08f), r * 0.09f, line);       // 左目
                draw->AddCircleFilled(ImVec2(center.x + r * 0.32f, center.y - r * 0.08f), r * 0.09f, line);       // 右目
                draw->PathArcTo(ImVec2(center.x, center.y + r * 0.62f), r * 0.32f, 3.7f, 5.7f);                   // 口
                draw->PathStroke(line, 0, t);                                                                       // 線にする
                break;
        }
    }

    // 感情：4 つの顔（にっこり・笑い・怒り・悲しみ）
    void DrawEmotionIcon(ImDrawList* draw, const ImVec2& min, const ImVec2& max)
    {
        float w = max.x - min.x;                    // 描ける幅
        float h = max.y - min.y;                    // 描ける高さ
        float r = std::min(w, h) * 0.24f;           // 顔の半径
        DrawFace(draw, ImVec2(min.x + w * 0.27f, min.y + h * 0.27f), r, IM_COL32(250, 210, 40, 255), 0);      // 左上：にっこり（黄色）
        DrawFace(draw, ImVec2(min.x + w * 0.73f, min.y + h * 0.27f), r, IM_COL32(250, 210, 40, 255), 1);      // 右上：笑い（黄色）
        DrawFace(draw, ImVec2(min.x + w * 0.27f, min.y + h * 0.73f), r, IM_COL32(240, 150, 110, 255), 2);     // 左下：怒り（だいだい色）
        DrawFace(draw, ImVec2(min.x + w * 0.73f, min.y + h * 0.73f), r, IM_COL32(90, 160, 230, 255), 3);      // 右下：悲しみ（青）
    }

    // エフェクト：赤い「!!」
    void DrawEffectIcon(ImDrawList* draw, const ImVec2& min, const ImVec2& max)
    {
        float h = max.y - min.y;                                                    // 描ける高さ
        float size = h * 1.05f;                                                     // 文字の大きさ（枠いっぱい）
        ImVec2 dim = C_EditorView::CalcBigTextSize(size, "!!");                     // 文字の大きさ
        ImVec2 pos = ImVec2((min.x + max.x - dim.x) * 0.5f, (min.y + max.y - dim.y) * 0.5f);     // 真ん中
        C_EditorView::DrawBigText(draw, size, pos, IM_COL32(230, 20, 30, 255), "!!");           // 赤で描く
    }

    // タブの幅（文字の幅に、左右の余白を足す）
    float TabWidth(const char* label, float height)
    {
        return C_EditorView::CalcBigTextSize(height * 0.62f, label).x + height * 1.2f;
    }
}

// =====================================================================
// パネルを 4 つ並べる（デバッグモード中、毎フレーム Update から呼ぶ）
// 画面の大きさに合わせて、割合で場所と大きさを決める（1920 × 1080 で 図の配置になる）
// =====================================================================
void C_ConversationScene::DrawEditorLayout()
{
    ImVec2 display = ImGui::GetIO().DisplaySize;        // 画面の大きさ
    float leftW = std::floor(display.x * 0.25f);        // 左（編集項目）の幅
    float rightW = std::floor(display.x * 0.276f);      // 右（パラメータ）の幅
    float centerW = display.x - leftW - rightW;         // 真ん中（ゲーム画面）の幅
    float topH = std::floor(display.y * 0.5f);          // 上の段の高さ

    DrawEditorItemPanel(ImVec2(0.0f, 0.0f), ImVec2(leftW, topH));                               // 左上：編集項目
    DrawEditorViewPanel(ImVec2(leftW, 0.0f), ImVec2(centerW, topH));                            // 中央上：ゲーム画面 / プレビュー画面
    DrawEditorParameterPanel(ImVec2(leftW + centerW, 0.0f), ImVec2(rightW, display.y));         // 右：パラメータ（上から下まで）
    DrawEditorLive2DPanel(ImVec2(0.0f, topH), ImVec2(leftW + centerW, display.y - topH));       // 下：Live2D
}

// =====================================================================
// 編集項目を選ぶ
// カメラのぶれを見るときは、何も映っていない方眼だけのほうが分かりやすいので、キャラクターを映さない
// =====================================================================
void C_ConversationScene::SelectEditorItem(EditorItem item)
{
    editorItem = item;                                      // 選ぶ
    previewShowCharacter = (item != EditorItem::Camera);    // カメラ以外はキャラクターを映す
}

// =====================================================================
// 左上：編集項目のタイル（2 × 2）
// 押したタイルが、右のパラメータに出す内容になる
// =====================================================================
void C_ConversationScene::DrawEditorItemPanel(const ImVec2& pos, const ImVec2& size)
{
    float headerH = 80.0f * C_EditorView::GetScale();       // 見出しの板の高さ

    // パネルを始められたら
    if (C_EditorView::BeginPanel("##EditorItems", pos, size))
    {
        C_EditorView::Header("編集項目", headerH);       // 見出し

        // タイル 1 つ分の情報
        struct TileInfo
        {
            const char* label;                                                      // 名前
            EditorItem item;                                                        // 選んだときの編集項目
            void (*icon)(ImDrawList*, const ImVec2&, const ImVec2&);                // アイコンを描く関数
        };
        const TileInfo tiles[4] =
        {
            { "カメラ",     EditorItem::Camera,  DrawCameraIcon  },     // 左上
            { "文字",       EditorItem::Text,    DrawTextIcon    },     // 右上
            { "感情",       EditorItem::Emotion, DrawEmotionIcon },     // 左下
            { "エフェクト", EditorItem::Effect,  DrawEffectIcon  },     // 右下
        };

        float cellW = size.x * 0.5f;                        // 1 マスの幅
        float cellH = (size.y - headerH) * 0.5f;            // 1 マスの高さ
        float pad = 12.0f * C_EditorView::GetScale();       // マスの内側の余白
        // タイルを 1 つずつ
        for (int i = 0; i < 4; i++)
        {
            int col = i % 2;        // 横の何番目か
            int row = i / 2;        // 縦の何番目か
            ImGui::SetCursorPos(ImVec2(col * cellW + pad, headerH + row * cellH + pad));        // マスの左上
            // 押したら
            if (C_EditorView::Tile(tiles[i].label, editorItem == tiles[i].item, ImVec2(cellW - pad * 2.0f, cellH - pad * 2.0f), tiles[i].icon))
            {
                SelectEditorItem(tiles[i].item);        // その編集項目にする
            }
        }
    }
    C_EditorView::EndPanel();       // パネルを終わる（始められなくても必ず呼ぶ）
}

// =====================================================================
// 中央上：ゲーム画面 / プレビュー画面
// ｜ゲーム    ：ゲームの絵（Application がゲーム画面のキャンバスに描いたもの）を縮小して表示する
// ｜プレビュー：プレビュー画面のキャンバス（DrawPreviewView）を表示し、下に試す感情を選ぶ欄を出す
// =====================================================================
void C_ConversationScene::DrawEditorViewPanel(const ImVec2& pos, const ImVec2& size)
{
    float scale = C_EditorView::GetScale();     // 画面の大きさの倍率
    float tabH = 80.0f * scale;                 // タブの高さ
    float pad = 6.0f * scale;                   // 画像のまわりの余白

    // パネルを始められたら
    if (C_EditorView::BeginPanel("##EditorView", pos, size))
    {
        // ---------- タブ ----------
        // 「ゲーム」を押したら
        if (C_EditorView::Tab("ゲーム", !editorShowPreview, ImVec2(TabWidth("ゲーム", tabH) * 1.6f, tabH)))
        {
            editorShowPreview = false;      // ゲーム画面にする
        }
        ImGui::SameLine(0.0f, 0.0f);        // すき間なく横に並べる
        // 「プレビュー」を押したら
        if (C_EditorView::Tab("プレビュー", editorShowPreview, ImVec2(TabWidth("プレビュー", tabH), tabH)))
        {
            editorShowPreview = true;       // プレビュー画面にする
        }

        // ---------- 画像 ----------
        float controlsH = editorShowPreview ? ImGui::GetFrameHeightWithSpacing() * 2.0f + pad : 0.0f;    // 下の操作欄の高さ（プレビューのときだけ。2 行）
        ImGui::SetCursorPos(ImVec2(pad, tabH + pad));                                               // タブの下から
        ImVec2 area = ImVec2(size.x - pad * 2.0f, size.y - tabH - pad * 2.0f - controlsH);          // 画像を表示できる大きさ
        ImVec2 imageMin, imageMax;                                                                  // 実際に表示した場所
        bool hovered = C_EditorView::Canvas(editorShowPreview ? 1 : 0, area, imageMin, imageMax);   // 16:9 のまま、いっぱいに表示する

        // ゲーム画面なら
        if (!editorShowPreview)
        {
            C_EditorView::SetGameViewRect(imageMin, imageMax, hovered);     // 文字をなぞるときに、マウスの位置をゲームの座標にするため覚える
        }
        // プレビュー画面なら
        else
        {
            // ---------- 試す感情を選ぶ欄（1 行目：感情・程度・キャラクター　2 行目：ボタン） ----------
            ImGui::SetCursorPosX(pad);                                                                          // 左の余白
            ImGui::SetNextItemWidth(220.0f * scale);                                                            // 次の部品の幅
            ImGui::Combo("##PreviewEmotion", &previewEmotionIndex, GetEmotionTypeLabels(), EMOTION_TYPE_COUNT); // 感情の種類
            ImGui::SameLine();
            ImGui::SetNextItemWidth(200.0f * scale);                                                            // 次の部品の幅
            ImGui::SliderFloat("##PreviewValue", &previewEmotionValue, 0.0f, 1.0f, "程度 %.2f");                // 感情の程度
            ImGui::SameLine();
            ImGui::Checkbox("キャラクター", &previewShowCharacter);                                             // キャラクターを映すか

            ImGui::SetCursorPosX(pad);      // 2 行目も左の余白から
            // 「再生」を押したら
            if (ImGui::Button("再生"))
            {
                // 選んだ感情だけのセリフ（コアのセリフとして試す）を作る
                C_DialogueLine line;
                line.speaker = SpeakerType::CORE;                                       // 話者はコア
                line.speakerTag = "[CORE]";                                             // 話者名（曲線・エフェクトの判定に使う）
                C_EmotionPart part;                                                     // 感情 1 つ分
                part.type = static_cast<EmotionType>(previewEmotionIndex);              // 選んだ感情
                part.percent = 100.0f;                                                  // 100%
                line.mix.parts.push_back(part);                                         // 加える
                line.mix.value = previewEmotionValue;                                   // 選んだ程度
                line.SyncEmotionFromMix();                                              // 主な感情と程度を作る
                PlayPreview(line);                                                      // そのセリフの感情で試す
            }
            ImGui::SameLine();
            // 「今のセリフで再生」を押して、今のセリフがあれば
            if (ImGui::Button("今のセリフで再生") && currentLine >= 0 && currentLine < (int)lines.size())
            {
                PlayPreview(MakeEffectiveLine(currentLine));        // 今のセリフの実際の感情（余韻を足したもの）で試す
            }
            ImGui::SameLine();
            // 「止める」を押したら
            if (ImGui::Button("止める"))
            {
                C_DialogueLine none;        // 感情の無いセリフ
                PlayPreview(none);          // ぶれもエフェクトも止める
            }
        }
    }
    C_EditorView::EndPanel();       // パネルを終わる
}

// =====================================================================
// 右：選んだ編集項目のパラメータ
// ｜カメラ    ：感情ごとのカメラのぶれ                                    … DrawCameraEffectSection
// ｜文字      ：台本・プレビュー文字・感情のテスト・範囲の装飾             … DrawTextToolSection
// ｜感情      ：セリフの感情・余韻・曲線・グラフの見方・声とアニメーション
// ｜エフェクト：感情エフェクトの位置・大きさ・発生ルール                   … DrawEmotionEffectSection
// どの設定も、値を変えたら今のセリフにすぐ反映し、「〇〇を保存」を押したときだけファイルに保存する
// =====================================================================
void C_ConversationScene::DrawEditorParameterPanel(const ImVec2& pos, const ImVec2& size)
{
    float scale = C_EditorView::GetScale();     // 画面の大きさの倍率
    float headerH = 80.0f * scale;              // 見出しの板の高さ

    // パネルを始められたら
    if (C_EditorView::BeginPanel("##EditorParams", pos, size))
    {
        C_EditorView::Header("パラメータ", headerH);        // 見出し

        // 選んでいる編集項目の名前
        const char* title = "";
        switch (editorItem)
        {
            case EditorItem::Camera:  title = "カメラのぶれ";     break;
            case EditorItem::Text:    title = "文字";             break;
            case EditorItem::Emotion: title = "感情";             break;
            case EditorItem::Effect:  title = "感情エフェクト";   break;
        }

        // ---------- 中身（パネルの高さを超えたら、この中だけスクロールする） ----------
        ImGui::SetCursorPos(ImVec2(0.0f, headerH));                                                         // 見出しの下から
        ImGui::BeginChild("##ParamScroll", ImVec2(size.x, size.y - headerH), ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_HorizontalScrollbar);     // 余白付きの、縦横にスクロールできる領域（横に長い設定もはみ出さずに見られる）

        // 編集項目の名前を、大きめの文字で出す
        float titleSize = 34.0f * scale;                                                                    // 文字の大きさ
        ImVec2 titlePos = ImGui::GetCursorScreenPos();                                                      // 書き出し位置
        C_EditorView::DrawBigText(ImGui::GetWindowDrawList(), titleSize, titlePos, IM_COL32(255, 255, 255, 255), title);     // 白で描く
        ImGui::Dummy(ImVec2(0.0f, titleSize + 6.0f * scale));                                               // 文字の分だけ下げる

        // 選んでいる編集項目で分ける
        switch (editorItem)
        {
            // カメラ
            case EditorItem::Camera:
                DrawCameraEffectSection();      // 感情ごとのカメラのぶれ
                break;

            // 文字
            case EditorItem::Text:
                DrawTextToolSection();          // 台本・プレビュー文字・感情のテスト・範囲の装飾
                break;

            // 感情（見出しを押すと、たたんだり開いたりできる）
            case EditorItem::Emotion:
                // 「セリフの感情」の見出しが開いていれば（DefaultOpen：最初は開いている）
                if (ImGui::CollapsingHeader("セリフの感情", ImGuiTreeNodeFlags_DefaultOpen))
                {
                    DrawLineEmotionSection();           // セリフごとの感情の設定
                }
                // 「感情の余韻」の見出しが開いていれば
                if (ImGui::CollapsingHeader("感情の余韻", ImGuiTreeNodeFlags_DefaultOpen))
                {
                    DrawEmotionResidueSection();        // 余韻の設定
                }
                // 「感情の曲線」の見出しが開いていれば
                if (ImGui::CollapsingHeader("感情の曲線", ImGuiTreeNodeFlags_DefaultOpen))
                {
                    DrawPersonalityCurveSection();      // 曲線の編集
                }
                // 「グラフの見方」の見出しが開いていれば
                if (ImGui::CollapsingHeader("グラフの見方"))
                {
                    DrawGraphLegendSection();           // グラフの色の説明
                }
                // 「声とアニメーション」の見出しが開いていれば
                if (ImGui::CollapsingHeader("声とアニメーション"))
                {
                    DrawVoiceAnimationSection();        // 声の速さとアニメーションの設定
                }
                break;

            // エフェクト
            case EditorItem::Effect:
                DrawEmotionEffectSection();     // 感情エフェクトの位置・大きさ・発生ルール
                break;
        }

        ImGui::EndChild();      // スクロールできる領域を終わる
    }
    C_EditorView::EndPanel();       // パネルを終わる
}

// =====================================================================
// 下：Live2D のパーツ / アニメーション
// ｜パーツ        ：パラメータの調整・レイヤーの表示                              … DrawLive2DPartsTab
// ｜アニメーション：今の場面・モーションのテスト・場面への保存・表示とまばたき     … DrawLive2DAnimationTab / DrawLive2DSection
// =====================================================================
void C_ConversationScene::DrawEditorLive2DPanel(const ImVec2& pos, const ImVec2& size)
{
    float tabH = 80.0f * C_EditorView::GetScale();      // タブの高さ

    // パネルを始められたら
    if (C_EditorView::BeginPanel("##EditorLive2D", pos, size))
    {
        // ---------- タブ ----------
        // 「パーツ」を押したら
        if (C_EditorView::Tab("パーツ", editorShowLive2DParts, ImVec2(TabWidth("パーツ", tabH), tabH)))
        {
            editorShowLive2DParts = true;       // パーツにする
        }
        ImGui::SameLine(0.0f, 0.0f);            // すき間なく横に並べる
        // 「アニメーション」を押したら
        if (C_EditorView::Tab("アニメーション", !editorShowLive2DParts, ImVec2(TabWidth("アニメーション", tabH), tabH)))
        {
            editorShowLive2DParts = false;      // アニメーションにする
        }

        // ---------- 中身（この中だけスクロールする） ----------
        ImGui::SetCursorPos(ImVec2(0.0f, tabH));                                                                    // タブの下から
        ImGui::BeginChild("##Live2DScroll", ImVec2(size.x, size.y - tabH), ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_HorizontalScrollbar);  // 余白付きの、縦横にスクロールできる領域

        // モデルを読み込めていなければ
        if (!live2D.IsLoaded())
        {
            ImGui::TextDisabled("Live2D のモデルが読み込まれていません");      // 知らせるだけ
        }
        // パーツなら
        else if (editorShowLive2DParts)
        {
            DrawLive2DPartsTab();       // パラメータの調整・レイヤーの表示
        }
        // アニメーションなら
        else
        {
            DrawLive2DAnimationTab();                   // 今の場面・モーションのテスト・場面への保存
            ImGui::SeparatorText("表示・まばたき");     // 見出し付きの区切り線
            DrawLive2DSection();                        // Live2D で表示するか・自動まばたき
        }

        ImGui::EndChild();      // スクロールできる領域を終わる
    }
    C_EditorView::EndPanel();       // パネルを終わる
}

// =====================================================================
// そのセリフの感情で、プレビュー画面のカメラのぶれとエフェクトを始める
// ゲームと同じ計算（GetBlendedCameraShake・感情の曲線・エフェクトの発生ルール）を使い、結果だけをプレビュー画面に出す
// 感情の無いセリフを渡すと、ぶれもエフェクトも止める
// =====================================================================
void C_ConversationScene::PlayPreview(const C_DialogueLine& line)
{
    // ---------- カメラのぶれ ----------
    // C_CameraShake は、ぶらし始め・止めるときにゲームのカメラのずれを書き換えるので、前後でゲームのずれを守る
    DirectX::SimpleMath::Vector3 gameOffset = g_Camera.GetOffset2D();       // ゲームのカメラのずれ
    float amplitude = 0.0f, frequency = 0.0f, duration = 0.0f;              // ぶれ幅・速さ・続く時間
    // 感情があれば
    if (line.hasEmotion)
    {
        GetBlendedCameraShake(line, amplitude, frequency, duration);        // ゲームと同じ計算で求める
    }
    // ぶれ幅があれば
    if (amplitude > 0.0f)
    {
        previewShake.Start(amplitude, frequency, duration);     // ぶらし始める
    }
    // 無ければ
    else
    {
        previewShake.Stop();                    // 止める
        previewCameraOffset = { 0, 0, 0 };      // プレビュー画面のずれも無し
    }
    g_Camera.SetOffset2D(gameOffset);       // ゲームのずれに戻す

    // ---------- エフェクト ----------
    // ゲームと同じく、感情のあるコアのセリフのときだけ、発生ルールに合えば出す
    previewEffectName.clear();      // まずは出さない
    // 感情があって、コアのセリフなら
    if (line.hasEmotion && GetSpeakerName(line) == "CORE")
    {
        float effect = personality.ToNormalizedEffect(GetSpeakerName(line), line.emotion);      // 効果の強さ（0 〜 1）
        // 発生ルールに合えば
        if (emotionEffect.ShouldShow(line.emotion.emotion, effect))
        {
            std::string name = emotionEffect.GetEffectForEmotion(line.emotion.emotion);         // その感情のエフェクト名
            // 「なし」でなければ
            if (name != "None")
            {
                previewEffectName = name;       // 出す
            }
        }
    }
}

// =====================================================================
// プレビュー画面のぶれを進める（毎フレーム、ゲームのカメラより先に呼ぶ）
// C_CameraShake はゲームのカメラのずれに書き込むので、一時的にプレビューのずれに差し替えて進め、結果だけを受け取る
// =====================================================================
void C_ConversationScene::UpdatePreviewShake(float deltaTime)
{
    DirectX::SimpleMath::Vector3 gameOffset = g_Camera.GetOffset2D();       // ゲームのカメラのずれ（あとで戻す）
    g_Camera.SetOffset2D(previewCameraOffset);                              // プレビューのずれに差し替える
    previewShake.Update(deltaTime);                                         // 進める（ぶれていれば、ずれが書き換わる）
    previewCameraOffset = previewShake.IsActive() ? g_Camera.GetOffset2D() : DirectX::SimpleMath::Vector3(0, 0, 0);     // 結果を受け取る（止まっていれば 0）
    g_Camera.SetOffset2D(gameOffset);                                       // ゲームのずれに戻す
}

// =====================================================================
// プレビュー画面を、プレビュー用のキャンバス（1 番）に描く（Draw の最後に呼ぶ）
// 描く順番：方眼の背景 → キャラクター（映すときだけ）→ エフェクト → プレビュー文字
// カメラはプレビュー画面だけのずれ（previewCameraOffset）にして描くので、何も映っていなくても方眼でぶれが見える
// =====================================================================
void C_ConversationScene::DrawPreviewView()
{
    const float clearColor[4] = { 0.16f, 0.16f, 0.18f, 1.0f };     // 背景の色（暗い灰色）
    Renderer::BeginOffscreen(1, clearColor);                        // プレビュー用のキャンバスに描き始める

    DirectX::SimpleMath::Vector3 gameOffset = g_Camera.GetOffset2D();       // ゲームのカメラのずれ（あとで戻す）
    g_Camera.SetOffset2D(previewCameraOffset);                              // プレビュー画面のずれにする

    // ---------- 方眼の背景（ぶれが分かるように、少し広めに描く） ----------
    // 白い画像があれば
    if (previewWhiteTex != nullptr)
    {
        const float halfW = 800.0f;         // 方眼の横の半分（画面は 640）
        const float halfH = 480.0f;         // 方眼の縦の半分（画面は 360）
        const float step = 80.0f;           // マス目の大きさ
        // 縦の線を 1 本ずつ
        for (float x = -halfW; x <= halfW; x += step)
        {
            bool center = (x == 0.0f);                                                                          // 真ん中の線か
            previewWhiteTex->Draw({ x, 0.0f, 5.0f }, { 0, 0, 0 }, { center ? 3.0f : 1.5f, halfH * 2.0f, 1.0f },
                center ? DirectX::SimpleMath::Color(0.55f, 0.55f, 0.60f, 1.0f) : DirectX::SimpleMath::Color(0.30f, 0.30f, 0.34f, 1.0f));     // 真ん中だけ太く明るく
        }
        // 横の線を 1 本ずつ
        for (float y = -halfH; y <= halfH; y += step)
        {
            bool center = (y == 0.0f);                                                                          // 真ん中の線か
            previewWhiteTex->Draw({ 0.0f, y, 5.0f }, { 0, 0, 0 }, { halfW * 2.0f, center ? 3.0f : 1.5f, 1.0f },
                center ? DirectX::SimpleMath::Color(0.55f, 0.55f, 0.60f, 1.0f) : DirectX::SimpleMath::Color(0.30f, 0.30f, 0.34f, 1.0f));     // 真ん中だけ太く明るく
        }
    }

    // ---------- キャラクター（映すときだけ。ゲームと同じ位置） ----------
    // 映すなら
    if (previewShowCharacter && testSpeaker != nullptr)
    {
        // Live2D で表示しているなら
        if (useLive2D)
        {
            live2D.Draw(testSpeaker->pos, config.live2DHeight);     // Live2D のキャラクター
        }
        // していなければ
        else
        {
            testSpeaker->Draw();        // コマ割りアニメーションのスライム
        }
    }

    // ---------- エフェクト ----------
    // 出すエフェクトがあれば
    // （Live2D のエフェクトは再生中の時間を持つので、プレビュー画面にもゲームで再生中のものをそのまま重ねる）
    if (testSpeaker != nullptr && !previewEffectName.empty())
    {
        emotionEffect.Draw(testSpeaker->pos);       // キャラクターの位置を基準に描く
    }

    // ---------- プレビュー文字（「文字」のパラメータでプレビューをオンにしたとき） ----------
    // プレビュー文字があれば
    if (previewText != nullptr)
    {
        previewText->Draw();        // 描く（隠しているときは中で何もしない）
    }

    g_Camera.SetOffset2D(gameOffset);       // ゲームのずれに戻す
    Renderer::EndOffscreen();               // ゲーム画面のキャンバスに戻す
}

// =====================================================================
// 右のパラメータ「文字」：台本・プレビュー文字・感情のテスト・ゲームに反映・範囲の装飾
// （以前の「会話シーンのデバッグ」「感情のテスト」ウィンドウの中身）
// =====================================================================
void C_ConversationScene::DrawTextToolSection()
{
    // ---------- 台本 ----------
    ImGui::SeparatorText("台本");
    // 押すとテキストファイルを再度読み込む
    if (ImGui::Button("台本を読み込み直す"))
    {
        // セリフファイルを読み込む（未保存の感情の変更は破棄される）
        LoadDialogueFromFile();
        isEmotionDirty = false;         // 保存していない変更は無し（読み込み直したので）
        emotionSaveMessage.clear();     // 前の保存結果を消す

        // 現在の行数が読み込みなおした後の範囲を超えている場合
        if (currentLine >= (int)lines.size())
        {
            // 現在の文章 = 文章の総数から 1 を引いた最後の行番号に合わせる
            currentLine = (int)lines.size() - 1;

            // 現在の行数が0未満の場合
            if (currentLine < 0)
            {
                // 現在の行数を0に設定
                currentLine = 0;
            }
        }

        // 現在の内容をテキスト描画に反映する
        ShowCurrentLine();
    }

    // ImGui：テキスト：現在の行
    // 0から始まるため+1して読みやすくしている
    // 現在行数 / 文章総数((例)1/10)
    ImGui::Text("今のセリフ：%d/%d", currentLine + 1, (int)lines.size());

    // セリフテキストの書き出し位置（ウィンドウ左上からの右・下方向のピクセル数）
    DirectX::SimpleMath::Vector2 anchor = m_mesWin->GetDialogueTextAnchor();
    float anchorValues[2] = { anchor.x, anchor.y };     // ImGui に渡すための、今の位置
    // 位置を動かしたら
    if (ImGui::DragFloat2("文字の書き出し位置", anchorValues, 1.0f, 0.0f, 1000.0f))
    {
        m_mesWin->SetDialogueTextAnchor(anchorValues[0], anchorValues[1]);      // メッセージウィンドウに戻す
    }

    // ---------- プレビュー文字 ----------
    ImGui::SeparatorText("プレビュー文字（プレビュー画面に表示する）");

    // もしプレビューチェックボックスにチェックが入った場合
    if (ImGui::Checkbox("プレビュー", &showPreview))
    {
        // オンにしたら
        if (showPreview)
        {
            // !!
            // ここに処理を書く
            // プレビューテキストは実際に表示されているウィンドウメッセージテキストから情報を引き継いでから表示させる
            //previewText->SetFontColor()
            auto currentRichChars = m_mesWin->GetDialogueRichChars();       // メッセージウィンドウの文字の情報
            previewText->SetRichText(currentRichChars);                     // プレビューに渡す（C_TextRenderer::SetRichText のとおり、絵は前に渡した行から作られる）
                editorShowPreview = true;                                       // 中央の画面をプレビュー画面に切り替えて見せる

        }

        // プレビューテキストの表示を切り替える
        previewText->SetDisplay(showPreview);
    }

    // ImGui：テキスト：この設定はまだゲーム側に適用されていないことを指す注意書き
    ImGui::Text("-- プレビューの設定（まだゲームには反映されていない） --");

    // フォント選択プルダウン (プレビューのみ)
    // 候補は日本語Windowsに標準で入っている代表的なフォント
    static std::vector<const char*> fontNamePtrs;

    // もしフォント選択プルダウンが空の状態の場合
    if (fontNamePtrs.empty())
    {
        // 取得しているフォント数分繰り返す
        for (int i = 0; i < g_FontNames.Count(); i++)
        {
            // プルダウンに取得したフォントデータを追加
            fontNamePtrs.push_back(g_FontNames.Get(i));
        }
    }

    // フォント選択プルダウン (プレビューのみ)
    // Combo は毎フレーム呼んで描画するが、選択が変更されたフレームだけ true を返す
    //
    // ラベル名、選択結果書き込み変数、選択肢配列、選択肢の数
    // Font,結果を書き込む,フォント総数の先頭メモリ、フォント総数のメモリサイズ
    if (ImGui::Combo("フォント", &selectedFontIndex, fontNamePtrs.data(), (int)fontNamePtrs.size()))
    {
        // プレビューテキストのフォントを変える
        previewText->SetFontName(g_FontNames.Get(selectedFontIndex));

        // プレビューテキストのフォントを変えた後に今のテキストで作り直すための再生成処理
        previewText->Regenerate();
    }

    // フォントサイズ調整 (プレビューのみ)
    if (ImGui::SliderInt("文字の大きさ", &previewFontsize, 8, 128))
    {
        // プレビューテキストのフォントサイズを指定
        previewText->SetFontSize(previewFontsize);

        // プレビューテキストのフォントを変えた後に今のテキストで作り直すための再生成処理
        previewText->Regenerate();
    }

    // 文字色調整
    if (ImGui::ColorEdit3("文字の色", previewColor))
    {
        // プレビューテキストのフォントカラーを指定
        previewText->SetFontColor(previewColor[0], previewColor[1], previewColor[2]);

        // プレビューテキストのフォントを変えた後に今のテキストで作り直すための再生成処理
        previewText->Regenerate();
    }


    // ---------- 感情のテスト（プレビュー文字だけに反映する試し用の欄） ----------
    ImGui::SeparatorText("感情のテスト（プレビュー文字だけ）");
    static int emotionIndex = 0;                                                // プルダウンで今選択されている項目番号
    const char* emotionNames[] = { "楽しい (HAPPY)","焦り (IMPATIENCE)" };      // 文字型の配列でプルダウン項目を設定

    // もし感情の切り替わりがプルダウンで起こった場合
    if (ImGui::Combo("感情", &emotionIndex, emotionNames, IM_ARRAYSIZE(emotionNames)))
    {
        // 感情のタイプをどちらかに切り替える
        testEmotion.emotion = (emotionIndex == 0) ? EmotionType::HAPPY : EmotionType::IMPATIENCE;
    }

    // スライダーで感情の強度を直接操作する
    // 値が変化したその瞬間だけ以下の変換処理が起こる
    if (ImGui::SliderFloat("程度", &testEmotion.intensity, 0.0f, 1.0f))
    {
        // スライダーを動かした瞬間に変換して適用する
        // 指定した感情によって文字の動きを取得
        EmotionExpressionPreset expr = emotionTable.Resolve(testEmotion);

        // 文字の動きの種類名により動きを指定
        switch (expr.motion)
        {
            // 感情タイプが震えるの場合
            case MotionType::SHAKE:
                previewText->GetTextMoves().StartShake(expr.baseStrength, expr.baseSpeed);
                break;

                // 感情タイプが波打ちの場合
            case MotionType::WAVE:
                previewText->GetTextMoves().StartWave(expr.baseStrength, expr.baseSpeed);
                break;

                // 感情タイプがフェードの場合
            case MotionType::FADE:
                previewText->GetTextMoves().StartFade(expr.baseStrength, expr.baseSpeed);
                break;

                // それ以外の場合は動きを止める
            default:
                previewText->GetTextMoves().Stop();
                break;
        }

        // プレビュー文字の色を感情により変更する
        previewText->SetFontColor(expr.colorR, expr.colorG, expr.colorB);
        previewText->Regenerate();      // 今の文字で作り直す
    }

    // ---------- ゲームに反映 ----------
    ImGui::SeparatorText("ゲームに反映");

    // 適用ボタン
    if (ImGui::Button("ゲームに反映"))
    {
        // ★動きも、previewTextから、m_mesWinへ、コピーする（上の「感情のテスト」で選んだ感情の動きと色）
        EmotionExpressionPreset expr = emotionTable.Resolve(testEmotion);

        // 動きの種類で分ける
        switch (expr.motion)
        {
            // 動きが「震える」の場合
            case MotionType::SHAKE:
                m_mesWin->GetTextMoves().StartShake(expr.baseStrength, expr.baseSpeed);     // メッセージウィンドウのテキストの動きを取得し、初期値の程度と速さを指定して動かす
                break;

                // 動きが「波打つ」の場合
            case MotionType::WAVE:
                m_mesWin->GetTextMoves().StartWave(expr.baseStrength, expr.baseSpeed);      // メッセージウィンドウのテキストの動きを取得し、初期値の程度と速さを指定して動かす
                break;

                // 動きが「消える」の場合
            case MotionType::FADE:
                m_mesWin->GetTextMoves().StartFade(expr.baseStrength, expr.baseSpeed);      // メッセージウィンドウのテキストの動きを取得し、初期値の程度と速さを指定して動かす
                break;

            // それ以外の場合
            default:
                m_mesWin->GetTextMoves().Stop();    // 動きを止める
                break;
        }

        // 色、フォント、大きさを適用させる
        m_mesWin->SetTextColor(expr.colorR, expr.colorG, expr.colorB);      // 色を変えて作り直す
        m_mesWin->SetFontName(g_FontNames.Get(selectedFontIndex));          // フォント（次に作り直すときに使われる）
        m_mesWin->SetFontSize(previewFontsize);                             // 大きさ（同上）
    }



    // ImGui：なぞった範囲の編集（色・大きさ・感情）
    DrawRangeEditSection();
}
