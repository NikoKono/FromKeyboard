// =====================================================================
// C_ConversationScene.cpp
// 会話シーン（プロローグ・リザルト後の会話など、会話をする場面の土台）
// どの台本・背景を使うか、トランジションを入れるかは config（C_ConversationConfig）で決める
// （プロローグ：C_PrologueScene、リザルト後の会話：C_ResultTalkScene が設定する）
// セリフをタイプライター表示し、セリフの感情に合わせて表情・エフェクト・カメラ・声・動きを演出する
//
// ■ 全体の処理の流れ
//
// 【起動時】Init()
//   1. 背景・メッセージウィンドウ・キャラクター（スライム）を作る
//   2. 演出の設定ファイルを読み込む（声とアニメーション / 感情エフェクト / カメラ / 表情 / 感情の曲線）
//   3. セリフ（config.scriptPath の台本。プロローグなら save/prologue.txt）を読み込み、1 つ目のセリフを表示する（ShowCurrentLine）
//
// 【セリフを表示するとき】ShowCurrentLine()
//   セリフの感情（種類と程度）を、話者の「感情の曲線」に通して数値に変え、次の演出をまとめて切り替える
//     表情（話者アイコン）                 … UpdateSpeakerFace()
//     感情エフェクト（!! や湯気など）       … UpdateEmotionEffect()
//     カメラのぶれ                         … UpdateCameraShake()
//     文字全体の色・動き、声、アニメーション … ApplyLineEmotion() → ApplyVoiceAndAnimation()
//     1 文字ごとの色・動き（範囲の装飾）     … BuildRichLines()
//   最後にタイプライター演出を最初からやり直す
//
// 【毎フレーム】Update()
//   1. F1 でデバッグモードを切り替える
//   2. Enter で文字送りを飛ばす／次のセリフへ進む（最後のセリフの次は OnConversationEnd。初期状態ではセレクトシーンへ）
//   3. デバッグモード中は ImGui の画面を作り、メッセージウィンドウの文字をなぞって範囲を選ぶ
//   4. タイプライター演出を進める（UpdateTypewriter）
//   5. カメラのぶれ・キャラクターのアニメーションを進める
//
// 【描画】Draw()
//   背景 → プレビュー文字 → ゲームオブジェクト（メッセージウィンドウ・キャラクター）
//   → 感情エフェクト → （デバッグ時）なぞった範囲のハイライト
//
// ■ 感情の数値の流れ
//   1 つのセリフに複数の感情を割合で設定できる（例：悔しさ 50%、怒り 40%、悩み 10%。C_EmotionMix）
//   下の流れを感情ごとに計算し、気分・色・動き・声の速さ・カメラのぶれは割合で混ぜる
//   エフェクトの画像・アニメーションは 1 つしか選べないため、主な感情（一番割合が大きい感情）で決める
//
//   セリフの程度（0 = つらい出来事 〜 1 = うれしい出来事）
//     ↓ 話者 × 感情の種類の曲線を読み取る（C_EmotionPersonality::ToMood）
//   気分（0 〜 1）
//     ↓ 前向きな感情は「気分」、後ろ向きな感情は「1 - 気分」（ToEffectIntensity）
//   効果の強さ（0 〜 1） … 文字の動き・色の強さ、声とアニメーションを切り替えるかどうか
//     ↓ 曲線の最低値〜最大値を 0 〜 1 に広げる（ToNormalizedMood / ToNormalizedEffect）
//   置き換えた値（0 〜 1）… 表情テクスチャ、感情エフェクト、カメラのぶれ
//
// ■ 役割ごとの主な関数
//   セリフの読み書き       LoadDialogueFromFile / SaveDialogueToFile
//                          （セリフ本文の中の範囲の装飾タグは、このすぐ下の static 関数で読み書きする）
//   表情                   InitMoodFaces / SelectMoodFace / UpdateSpeakerFace
//   感情エフェクト         UpdateEmotionEffect
//   カメラ                 UpdateCameraShake
//   文字の色・動き         ApplyLineEmotion / BuildRichLines
//   声・アニメーション     ApplyVoiceAndAnimation
//   タイプライター演出     UpdateTypewriter / FinishTypewriter
//   なぞった範囲の編集     GetSelectionRange / LoadRangeEditFromSelection / ApplyRangeDecoration
//   デバッグ画面（ImGui）  DrawEditorLayout（C_ConversationEditor.cpp。画面の端にパネルを並べ、各 Draw〇〇Section を呼ぶ）/ DrawRangeEditSection
//
// ■ 保存ファイル（save/ フォルダ）
//   prologue.txt         セリフ・話者・セリフ全体の感情・範囲の装飾
//   emotion_curves.txt   話者 × 感情の種類ごとの曲線
//   voice_animation.txt  感情ごとの声の速さ・アニメーション、素材ごとの基本の速さ
//   emotion_effects.txt  感情エフェクトの位置・大きさ・発生ルール
//   camera_effects.txt   カメラのぶれの設定
//
// ※ ソースファイルはすべて UTF-8 で、Debug / Release とも /utf-8 でコンパイルしている（2026-11-06 に統一）
//    ImGui に表示する文字列は日本語にしている（保存結果のメッセージ "Saved (...)" などだけは、以前 Debug 構成で日本語が壊れていた名残で英語のまま）
// =====================================================================
#include "C_ConversationScene.h"        // このファイルで中身を書くクラスの宣言
#include "C_GameTime.h"                 // 1 フレームの時間
#include "C_SelectScene.h"              // 会話が終わったあとの行き先（初期状態）
#include "C_SceneManager.h"             // シーンの切り替え
#include "C_TextParser.h"               // [br] で行に分ける（SplitByBrTag）など
#include "input.h"                      // キー・マウスの入力
#include "Application.h"                // 画面の幅・高さ
#include "sound.h"                      // BGM・効果音
#include "system/imgui/imgui.h"         // デバッグ画面（ImGui）
#include "C_TextEncodingHelper.h"       // フォント名の一覧（g_FontNames）・UTF-8 の変換
#include "C_MessageWindow.h"            // メッセージウィンドウ
#include "C_DebugGraphLegend.h"         // 曲線グラフの色と凡例
#include "Camera.h"                     // カメラ（ぶれを入れる）
#include "C_EditorView.h"               // デバッグ画面のエディタ（ゲームの絵を ImGui の中に表示する・マウスの位置）

#include <fstream>          // ファイルの読み書き
#include <filesystem>       // フォルダの中のファイルを探す（Live2D のモーション）
#include <algorithm>        // std::clamp / std::replace など
#include <sstream>          // std::istringstream（1 行の値を読む）
#include <map>              // std::map

// =====================================================================
// セリフ本文の中の「範囲の装飾タグ」の読み書き
//
// 書式：{属性,属性,...}装飾する文字{/}
// ｜e=感情名:程度   （例）e=HAPPY:0.80   感情を付ける
// ｜c=赤:緑:青      （例）c=255:80:80    色を付ける（0 〜 255）
// ｜s=大きさ        （例）s=40           文字の大きさを変える
// ｜m=種類:強さ:速さ（例）m=SHAKE:6.0:4.0 文字を揺らす（種類は SHAKE = 震える / WAVE = 波打つ / BLINK = 点滅）
// ｜r               この範囲ではセリフ全体の感情（自動）をリセットし、手動の設定だけを使う
// 　　　　　　　　　（付けない場合は、手動の設定と自動の感情を足して平均した値になる）
// （例）あっ！{e=IMPATIENCE:0.20,c=255:80:80}ようやく{/}会えた！
//
// 文字の番号は [br] を除いた通し番号（C_TextRenderer の文字の並びと同じ）
// 範囲どうしの入れ子・重なりは使わない
// =====================================================================

// 揺れの種類の名前（保存用。番号は C_TextChar::motion と同じ：1 = 震える、2 = 波打つ、3 = 点滅）
static const char* const MOTION_TYPE_NAMES[] = { "NONE", "SHAKE", "WAVE", "BLINK" };
// ツール（ImGui）に表示する名前（台本のタグと見比べられるよう、英語の名前も付けている。保存には使わない）
static const char* const MOTION_TYPE_LABELS[] = { "なし (NONE)", "震える (SHAKE)", "波打つ (WAVE)", "点滅 (BLINK)" };
static const int MOTION_TYPE_COUNT = 4;     // 揺れの種類の数（NONE も含む）

// =====================================================================
// UTF-8 の 1 文字のバイト数（先頭のバイトの上のビットで分かる）
// =====================================================================
static int Utf8CharLength(unsigned char lead)
{
    // 0xxxxxxx なら 1 バイト
    if ((lead & 0x80) == 0x00) return 1;
    // 110xxxxx なら 2 バイト
    if ((lead & 0xE0) == 0xC0) return 2;
    // 1110xxxx なら 3 バイト（日本語の多く）
    if ((lead & 0xF0) == 0xE0) return 3;
    // 11110xxx なら 4 バイト
    if ((lead & 0xF8) == 0xF0) return 4;
    return 1;       // どれでもなければ 1 バイトとして進める（壊れた文字で止まらないように）
}

// =====================================================================
// 範囲の装飾タグの中身（"e=HAPPY:0.80,c=255:0:0"）を読み取る
// 書かれていない項目は「付けない」にする
// =====================================================================
static void ParseDecorationAttributes(const std::string& attributes, C_TextDecoration& outDeco)
{
    outDeco.hasColor = false;       // まず全部「付けない」にする
    outDeco.hasSize = false;        // 同上
    outDeco.hasMotion = false;      // 同上
    outDeco.hasEmotion = false;     // 同上
    outDeco.resetAuto = false;      // 同上

    std::istringstream list(attributes);    // 属性の並びを読むためのストリーム
    std::string item;                       // カンマで区切った 1 つ分
    // カンマで区切って 1 つずつ
    while (std::getline(list, item, ','))
    {
        // r：この範囲ではセリフ全体の感情（自動）をリセットする
        if (item == "r")
        {
            outDeco.resetAuto = true;       // リセットする
            continue;                       // 次へ
        }

        size_t equal = item.find('=');      // '=' の位置
        // '=' が無ければ
        if (equal == std::string::npos)
        {
            continue;       // 知らない書き方なので飛ばす
        }

        std::string key = item.substr(0, equal);                // '=' より前（e / c / s / m）
        std::string value = item.substr(equal + 1);             // '=' より後ろ
        std::replace(value.begin(), value.end(), ':', ' ');     // ':' を空白にする（>> で 1 つずつ読めるように）
        std::istringstream values(value);                       // 値を読むためのストリーム

        // 感情なら
        if (key == "e")
        {
            std::string emotionName;    // 感情名
            float intensity = 0.0f;     // 程度
            EmotionType emotion;        // 変換した感情の種類
            // 両方読めて、知っている感情名なら
            if (values >> emotionName >> intensity && StringToEmotionType(emotionName, emotion))
            {
                outDeco.hasEmotion = true;                                          // 感情を付ける
                outDeco.emotion.emotion = emotion;                                  // 種類
                outDeco.emotion.intensity = std::clamp(intensity, 0.0f, 1.0f);      // 程度（0～1 に収める）
            }
        }
        // 色なら
        else if (key == "c")
        {
            int r, g, b;    // 0～255 の色
            // 3 つとも読めたら
            if (values >> r >> g >> b)
            {
                outDeco.hasColor = true;                            // 色を付ける
                outDeco.colorR = std::clamp(r, 0, 255) / 255.0f;    // 0～1 にする
                outDeco.colorG = std::clamp(g, 0, 255) / 255.0f;    // 同上
                outDeco.colorB = std::clamp(b, 0, 255) / 255.0f;    // 同上
            }
        }
        // 大きさなら
        else if (key == "s")
        {
            int size;       // 文字の大きさ
            // 読めたら
            if (values >> size)
            {
                outDeco.hasSize = true;                         // 大きさを変える
                outDeco.fontSize = std::clamp(size, 8, 128);    // 8 ～ 128 に収める
            }
        }
        // 揺れなら
        else if (key == "m")
        {
            // 揺れ：種類の名前、強さ、速さ
            std::string typeName;
            float strength = 0.0f, speed = 0.0f;
            // 3 つとも読めたら
            if (values >> typeName >> strength >> speed)
            {
                // 種類の名前を 1 つずつ（0 番の NONE は飛ばす）
                for (int type = 1; type < MOTION_TYPE_COUNT; type++)
                {
                    // 同じ名前なら
                    if (typeName == MOTION_TYPE_NAMES[type])
                    {
                        outDeco.hasMotion = true;                                       // 揺れを付ける
                        outDeco.motionType = type;                                      // 種類の番号
                        outDeco.motionStrength = std::clamp(strength, 0.0f, 100.0f);    // 強さ（0 ～ 100）
                        outDeco.motionSpeed = std::clamp(speed, 0.0f, 50.0f);           // 速さ（0 ～ 50）
                    }
                }
            }
        }
    }
}

// =====================================================================
// 範囲の装飾タグの中身を作る（付けている項目だけを、カンマで区切って並べる）
// =====================================================================
static std::string MakeDecorationAttributes(const C_TextDecoration& deco)
{
    std::string result;     // 作った文字
    char buf[64];           // 1 項目を作る場所

    // add：1 項目を加える関数（2 つ目からは前にカンマを付ける。ラムダ式）
    auto add = [&](const char* text)
    {
        // もう何か入っていれば
        if (!result.empty())
        {
            result += ",";      // カンマで区切る
        }
        result += text;     // 加える
    };

    // 感情を付けていれば
    if (deco.hasEmotion)
    {
        sprintf_s(buf, "e=%s:%.2f", EmotionTypeToString(deco.emotion.emotion), deco.emotion.intensity);     // "e=感情名:程度"
        add(buf);                                                                                           // 加える
    }
    // 色を付けていれば
    if (deco.hasColor)
    {
        sprintf_s(buf, "c=%d:%d:%d", (int)(deco.colorR * 255.0f + 0.5f), (int)(deco.colorG * 255.0f + 0.5f), (int)(deco.colorB * 255.0f + 0.5f));       // "c=赤:緑:青"（+ 0.5 で四捨五入）
        add(buf);                                                                                                                                       // 加える
    }
    // 大きさを変えていれば
    if (deco.hasSize)
    {
        sprintf_s(buf, "s=%d", deco.fontSize);      // "s=大きさ"
        add(buf);                                   // 加える
    }
    // 揺れを付けていて、種類の番号が正しければ
    if (deco.hasMotion && deco.motionType > 0 && deco.motionType < MOTION_TYPE_COUNT)
    {
        sprintf_s(buf, "m=%s:%.1f:%.1f", MOTION_TYPE_NAMES[deco.motionType], deco.motionStrength, deco.motionSpeed);    // "m=種類:強さ:速さ"
        add(buf);                                                                                                       // 加える
    }
    // 自動の感情をリセットするなら
    if (deco.resetAuto)
    {
        add("r");       // "r"
    }

    return result;      // 作った文字を返す
}

// =====================================================================
// セリフ本文から範囲の装飾タグを取り除き、装飾の一覧として取り出す
// raw：ファイルに書かれた本文　outText：タグを除いた本文　outDecos：取り出した装飾の一覧
// =====================================================================
void ParseInlineDecorations(const std::string& raw, std::string& outText, std::vector<C_TextDecoration>& outDecos)     // ゲーム中のセリフ（C_GameDialogue）からも使うので static にしない（宣言は C_TextDecoration.h）
{
    outText.clear();        // 空から作る
    outDecos.clear();       // 同上

    int charIndex = 0;              // [br] を除いた文字の番号
    bool isOpen = false;            // 範囲の途中か
    C_TextDecoration current;       // 読み取り中の範囲

    size_t i = 0;       // 今読んでいる位置（バイト）
    // 本文の最後まで
    while (i < raw.size())
    {
        // 範囲の終わり
        if (raw.compare(i, 3, "{/}") == 0)
        {
            // 範囲の途中で、1 文字以上あれば
            if (isOpen && charIndex > current.startIndex)
            {
                current.length = charIndex - current.startIndex;    // 何文字分か
                outDecos.push_back(current);                        // 一覧に加える
            }
            isOpen = false;     // 範囲を閉じる
            i += 3;             // "{/}" の次へ
            continue;           // 次へ
        }

        // 範囲の始まり
        if (raw[i] == '{')
        {
            size_t close = raw.find('}', i);    // 閉じる '}' の位置
            // '}' があれば
            if (close != std::string::npos)
            {
                current = C_TextDecoration();                                               // 初期値から読み直す
                ParseDecorationAttributes(raw.substr(i + 1, close - i - 1), current);       // { と } の間を読む
                current.startIndex = charIndex;                                             // ここから始まる
                isOpen = true;                                                              // 範囲の途中にする
                i = close + 1;                                                              // '}' の次へ
                continue;                                                                   // 次へ
            }
        }

        // 改行タグは本文に残すが、文字の番号には数えない
        if (raw.compare(i, 4, "[br]") == 0)
        {
            outText += "[br]";      // 本文に残す
            i += 4;                 // "[br]" の次へ
            continue;               // 次へ
        }

        // 通常の文字
        int length = Utf8CharLength((unsigned char)raw[i]);     // この文字のバイト数
        outText += raw.substr(i, length);                       // 本文に加える
        charIndex++;                                            // 文字の番号を進める（何バイトの文字でも 1 つ。Utf8ToWideChars・文字の描画と同じ数え方）
        i += length;                                            // 次の文字へ
    }

    // 閉じ忘れた範囲は、本文の最後までとする
    if (isOpen && charIndex > current.startIndex)
    {
        current.length = charIndex - current.startIndex;    // 最後までの文字数
        outDecos.push_back(current);                        // 一覧に加える
    }
}

// =====================================================================
// セリフ本文に範囲の装飾タグを書き込んだ文字列を作る（ParseInlineDecorations の逆）
// =====================================================================
static std::string BuildInlineText(const std::string& text, const std::vector<C_TextDecoration>& decos)
{
    std::string result;                         // 作った文字列
    int charIndex = 0;                          // [br] を除いた文字の番号
    const C_TextDecoration* open = nullptr;     // 書き込み中の範囲

    size_t i = 0;       // 今読んでいる位置（バイト）
    // 本文の最後まで
    while (i < text.size())
    {
        // 改行タグなら
        if (text.compare(i, 4, "[br]") == 0)
        {
            result += "[br]";       // そのまま書く
            i += 4;                 // "[br]" の次へ
            continue;               // 次へ
        }

        int length = Utf8CharLength((unsigned char)text[i]);    // この文字のバイト数

        // この文字から始まる範囲があれば、開始タグを書く
        if (open == nullptr)
        {
            // 装飾を 1 つずつ
            for (const auto& deco : decos)
            {
                // この文字から始まる範囲なら
                if (deco.startIndex == charIndex && deco.length > 0)
                {
                    result += "{" + MakeDecorationAttributes(deco) + "}";       // 開始タグ
                    open = &deco;                                               // 書き込み中にする
                    break;                                                      // 探すのをやめる
                }
            }
        }

        result += text.substr(i, length);       // 文字を書く
        charIndex++;                            // 文字の番号を進める（何バイトの文字でも 1 つ）
        i += length;                            // 次の文字へ

        // この文字で終わる範囲なら、終了タグを書く
        if (open != nullptr && charIndex > open->EndIndex())
        {
            result += "{/}";    // 終了タグ
            open = nullptr;     // 書き込み中の範囲は無し
        }
    }

    // 最後まで閉じていない範囲があれば
    if (open != nullptr)
    {
        result += "{/}";    // 終了タグを書く
    }

    return result;      // 作った文字列を返す
}

// =====================================================================
// セリフ本文を、文字の番号ごとの文字列に分ける（[br] は含めない。何バイトの文字でも番号は 1 つ）
// 文字の番号で引くと、その文字が取り出せるようにする
// =====================================================================
static std::vector<std::string> SplitIntoIndexedChars(const std::string& text)
{
    std::vector<std::string> result;    // 文字の番号ごとの文字列

    size_t i = 0;       // 今読んでいる位置（バイト）
    // 本文の最後まで
    while (i < text.size())
    {
        // 改行タグなら
        if (text.compare(i, 4, "[br]") == 0)
        {
            i += 4;         // 番号には数えないので飛ばす
            continue;       // 次へ
        }

        int length = Utf8CharLength((unsigned char)text[i]);    // この文字のバイト数
        result.push_back(text.substr(i, length));               // 1 文字分を加える
        i += length;                                            // 次の文字へ
    }

    return result;      // 返す
}

// =====================================================================
// プロローグのセリフテキストを読み込む
// 一行 = 一つのセリフとして lines に格納する
//
// 一行の書式：[話者][感情:程度]セリフ本文
// （例）[CORE][HAPPY:0.58]あっ！{e=IMPATIENCE:0.20}ようやく{/}会えた！
//
// 一行ごとの読み取りの流れ
//   1. 先頭の [話者] を読み取り、話者を決める（保存のため、タグはそのまま残す）
//   2. その直後の [感情:程度] があれば、セリフ全体の感情として読み取る
//   3. 本文の中の範囲の装飾タグ {...}文字{/} を取り出し、装飾の一覧にする
//   4. 残った本文（[br] の改行タグは残る）をセリフ本文とする
// =====================================================================
void C_ConversationScene::LoadDialogueFromFile()
{
    lines.clear();      // セリフ一覧を空にする

    std::ifstream ifs(config.scriptPath);       // 台本（セリフのファイル）を読み込む

    // もしテキストファイルが見つからない場合
    if (!ifs)
    {
        OutputDebugStringA("プロローグのテキストファイルが見つかりません\n");       // エラー出力を出す
        return;                                                                     // 終了
    }

    std::string line;       // 読んだ 1 行

    // ファイルの終わりまで、一行ずつ取り出した文章を line に入れる
    while (std::getline(ifs, line))
    {
        // 目印で会話を書き分けている台本なら（例：リザルト後の会話の STAGE1-1）
        if (!config.scriptTag.empty())
        {
            std::string body;       // 目印を外したセリフ

            // この会話の目印の行でなければ（コメント・ほかのステージの行）
            if (!MatchScriptTag(line, config.scriptTag, body))
            {
                continue;       // 読まない
            }
            line = body;        // 目印を外して、ふつうの 1 行として読む
        }

        // もし line が空の場合(空行の場合)
        if (line.empty())
        {
            continue;       // セリフにしないで次の行へ
        }

        C_DialogueLine dialogueLine;                    // このセリフ
        dialogueLine.speaker = SpeakerType::CORE;       // 話者タグが無ければコアにする
        dialogueLine.text = line;                       // まずは 1 行全部を本文にしておく

        // ---------- 1. 先頭の [話者] を読み取る ----------
        if (!line.empty() && line[0] == '[')
        {
            size_t closePos = line.find(']');       // 閉じる ']' の位置

            // ']' があれば
            if (closePos != std::string::npos)
            {
                std::string speakerName = line.substr(1, closePos - 1);     // [ と ] の間（話者名）

                // コアなら
                if (speakerName == "CORE")
                {
                    dialogueLine.speaker = SpeakerType::CORE;       // コア
                }

                // プレイヤーなら
                else if (speakerName == "PLAYER")
                {
                    dialogueLine.speaker = SpeakerType::PLAYER;     // プレイヤー
                }

                // 保存時に書き戻せるよう、話者タグはそのまま残しておく
                dialogueLine.speakerTag = line.substr(0, closePos + 1);

                // 話者タグの部分を取り除いた残りの文字列だけをセリフ本文とする
                dialogueLine.text = line.substr(closePos + 1);
            }
        }

        // ---------- 2. 話者タグの直後に感情タグがあれば読み込む ----------
        // 書式：[感情の種類:程度]　(例) [HAPPY:0.50]
        // 　　　複数の感情を割合で混ぜる場合：[感情=割合,感情=割合:程度]　(例) [FRUSTRATED=50,ANGRY=40,WORRIED=10:0.30]
        const std::string& body = dialogueLine.text;
        // 本文が '[' で始まっていれば
        if (!body.empty() && body[0] == '[')
        {
            size_t closePos = body.find(']');       // 閉じる ']' の位置

            // 中身が感情タグとして読み取れた場合だけ取り除く（[br] などは感情タグとして読み取れないのでそのまま）
            if (closePos != std::string::npos && ParseEmotionTag(body.substr(1, closePos - 1), dialogueLine.mix))
            {
                // 感情タグを取り除いた残りをセリフ本文とする
                dialogueLine.text = body.substr(closePos + 1);
            }
        }
        dialogueLine.SyncEmotionFromMix();      // 主な感情と程度を mix から作る

        // ---------- 3・4. 本文の中の範囲の装飾タグ（{...}文字{/}）を取り出し、残りを本文にする ----------
        std::string plainText;
        ParseInlineDecorations(dialogueLine.text, plainText, dialogueLine.decorations);     // タグを取り除いた本文と、装飾の一覧
        dialogueLine.text = plainText;                                                      // タグを取り除いた本文にする

        lines.push_back(dialogueLine);      // セリフ一覧に加える
    }
}

// =====================================================================
// セリフ一覧をプロローグテキストファイルへ書き出す
// 一行の書式：[話者][感情:程度]セリフ本文（感情が無い行は感情タグを書かない）
// セリフ本文には、範囲の装飾を {...}文字{/} の形で書き込む
// =====================================================================
bool C_ConversationScene::SaveDialogueToFile()
{
    // ---------- 1. この会話のセリフを、1 行ずつの文字にする ----------
    std::vector<std::string> myLines;       // この会話のセリフ（1 行ずつ）

    // セリフを 1 つずつ
    for (const C_DialogueLine& line : lines)
    {
        std::string text = line.speakerTag;     // 話者タグ（読み込んだときのまま）

        // 感情が設定されている場合のみ感情タグを書き込む（感情が 1 つなら [HAPPY:0.58]、複数なら [A=50,B=40:0.30]）
        if (line.hasEmotion)
        {
            text += "[" + MakeEmotionTag(line.mix) + "]";
        }

        text += BuildInlineText(line.text, line.decorations);      // セリフ本文（範囲の装飾があればタグを書き込む）

        // 目印で書き分けている台本なら
        if (!config.scriptTag.empty())
        {
            text = config.scriptTag + " : " + text;     // 先頭に目印を付ける（例：STAGE1-1 : [CORE]…）
        }
        myLines.push_back(text);        // 一覧に加える
    }

    // ---------- 2. 書き出す行を決める ----------
    std::vector<std::string> outLines;      // ファイルに書く行

    // 目印で書き分けていなければ
    if (config.scriptTag.empty())
    {
        outLines = myLines;     // この会話だけを書く（ファイル全体が 1 つの会話）
    }
    // 目印で書き分けていれば
    else
    {
        // 今のファイルを読み、ほかの会話・コメントの行はそのまま残す
        // この会話の行は、最初に出てきた場所に、新しいセリフをまとめて入れる
        std::ifstream ifs(config.scriptPath);       // 今のファイル
        std::string raw;                            // 読んだ 1 行
        bool inserted = false;                      // この会話のセリフをもう入れたか

        // 1 行ずつ
        while (std::getline(ifs, raw))
        {
            std::string body;       // 使わない（目印の行かを調べるだけ）

            // この会話の行なら
            if (MatchScriptTag(raw, config.scriptTag, body))
            {
                // まだ入れていなければ（最初に出てきた場所）
                if (!inserted)
                {
                    outLines.insert(outLines.end(), myLines.begin(), myLines.end());   // 新しいセリフをまとめて入れる
                    inserted = true;                                                    // 2 回入れない
                }
                continue;       // 古い行は書かない
            }

            // 行の終わりの \r（Windows の改行）は外しておく（書くときに \n だけにそろえる）
            if (!raw.empty() && raw.back() == '\r')
            {
                raw.pop_back();
            }
            outLines.push_back(raw);        // ほかの行はそのまま残す
        }

        // ファイルにこの会話がまだ無ければ
        if (!inserted)
        {
            outLines.push_back("");                                                 // 1 行あけて
            outLines.insert(outLines.end(), myLines.begin(), myLines.end());       // 最後に足す
        }
    }

    // ---------- 3. 書き出す ----------
    std::ofstream ofs(config.scriptPath);       // 書き込み用に開く（前の中身は消える）

    // もし書き込み用にファイルが開けなかった場合
    if (!ofs)
    {
        OutputDebugStringA("会話の台本ファイルに書き込めません\n");     // 出力ウィンドウに知らせる
        return false;                                                   // 保存できなかった
    }

    // 1 行ずつ
    for (size_t i = 0; i < outLines.size(); i++)
    {
        ofs << outLines[i];

        // 元のファイルに合わせて、最後の行の後ろには改行を入れない
        if (i + 1 < outLines.size())
        {
            ofs << "\n";    // 改行
        }
    }

    return true;    // 保存できた
}

// =====================================================================
// 台本の 1 行が「目印 : セリフ」の形で、目印が tag と同じなら true を返し、セリフの部分を outBody に入れる
// （例）"STAGE1-1 : [CORE]やったね！" と "STAGE1-1" → true、outBody は "[CORE]やったね！"
// 　　　"STAGE1-10 : …" と "STAGE1-1" → false（目印のすぐ後が : でないので、別の目印）
// 　　　"# コメント" → false
// =====================================================================
bool C_ConversationScene::MatchScriptTag(const std::string& raw, const std::string& tag, std::string& outBody)
{
    std::string line = raw;     // 読んだ行（書き換えるので写す）

    // 先頭に BOM（UTF-8 の印。メモ帳で保存すると付くことがある）があれば外す
    if (line.compare(0, 3, "\xEF\xBB\xBF") == 0)
    {
        line.erase(0, 3);
    }
    // 行の終わりに \r（Windows の改行）があれば外す
    if (!line.empty() && line.back() == '\r')
    {
        line.pop_back();
    }

    // 目印で始まっていなければ
    if (tag.empty() || line.compare(0, tag.size(), tag) != 0)
    {
        return false;       // この会話の行ではない
    }

    size_t pos = tag.size();        // 目印のすぐ後
    // 空白を飛ばす
    while (pos < line.size() && line[pos] == ' ')
    {
        pos++;
    }
    // 次が : でなければ（STAGE1-10 のような、別の目印）
    if (pos >= line.size() || line[pos] != ':')
    {
        return false;       // この会話の行ではない
    }
    pos++;      // : を飛ばす

    // : の後の空白を飛ばす
    while (pos < line.size() && line[pos] == ' ')
    {
        pos++;
    }

    outBody = line.substr(pos);     // 残りがセリフ
    return true;
}

// =====================================================================
// 話者タグから話者名を取り出す（"[CORE]" → "CORE"）
// =====================================================================
std::string C_ConversationScene::GetSpeakerName(const C_DialogueLine& line)
{
    // [ と ] の 2 文字も無ければ
    if (line.speakerTag.size() < 2)
    {
        return "";      // 話者名は無し
    }

    return line.speakerTag.substr(1, line.speakerTag.size() - 2);       // 最初と最後の 1 文字（[ と ]）を除く
}

// =====================================================================
// 気分に合わせた表情テクスチャを読み込む
// 気分（感情の曲線から読み取った値）が低い順に並べる
// =====================================================================
void C_ConversationScene::InitMoodFaces()
{
    // 気分の下限、表情の名前、テクスチャのパス
    // パスが nullptr の表情は、通常のアイコン（m_coreIconTex）を使う
    struct FaceDef { float minMood; const char* name; const char* path; };
    const FaceDef defs[] =
    {
        { 0.00f, "驚き",     "assets/texture/Prologue/Slime_Surprised.png" },               // 大きなショック
        { 0.15f, "落ち込み", "assets/texture/Prologue/Slime_Stinking Eyes.png" },           // 落ち込み
        { 0.30f, "困り",       "assets/texture/Prologue/Slime_Trouble.png" },               // 困り
        { 0.45f, "通常",        nullptr },                                                  // 通常
        { 0.60f, "微笑み",         "assets/texture/Prologue/Slime_Smile.png" },             // 微笑み
        { 0.75f, "得意げ",         "assets/texture/Prologue/Slime_Boast.png" },             // 得意げ
        { 0.90f, "目を輝かせる",          "assets/texture/Prologue/Slime_Hope.png" },       // 目を輝かせる
    };

    m_coreMoodFaces.clear();    // 前の一覧を消す

    // 表情を 1 つずつ
    for (const auto& def : defs)
    {
        C_MoodFace face;                // この表情
        face.minMood = def.minMood;     // この表情になる最低の気分
        face.name = def.name;           // 名前

        // 画像のパスがあれば
        if (def.path != nullptr)
        {
            face.tex = new Texture2D();         // 画像を作る
            face.tex->SetTexture(def.path);     // 読み込むファイル
            face.tex->Init();                   // 読み込む
        }
        // パスが無ければ
        else
        {
            face.tex = m_coreIconTex;       // 通常の表情は既存のアイコンを使う（解放は別で行う）
        }

        m_coreMoodFaces.push_back(face);    // 一覧に加える
    }
}

// =====================================================================
// 表情テクスチャを解放する
// =====================================================================
void C_ConversationScene::UninitMoodFaces()
{
    // 表情を 1 つずつ
    for (auto& face : m_coreMoodFaces)
    {
        // 通常のアイコンはここで読み込んだものではないため解放しない
        if (face.tex != nullptr && face.tex != m_coreIconTex)
        {
            face.tex->Uninit();     // GPU のデータを解放する
            delete face.tex;        // 画像のオブジェクトを解放する
        }
        face.tex = nullptr;     // 解放したものを指さないように
    }

    m_coreMoodFaces.clear();    // 一覧を空にする
}

// =====================================================================
// 気分に合った表情を選ぶ（気分の下限を満たす中で一番上の表情）
// =====================================================================
Texture2D* C_ConversationScene::SelectMoodFace(float mood)
{
    Texture2D* result = m_coreIconTex;      // 当てはまらなければ通常のアイコン
    currentFaceName = "通常";               // ImGui に出す名前

    // 表情を低い順に 1 つずつ（最後に当てはまったものが残る）
    for (const auto& face : m_coreMoodFaces)
    {
        // 気分がこの表情の下限以上なら
        if (mood >= face.minMood)
        {
            result = face.tex;              // この表情にする
            currentFaceName = face.name;    // 名前
        }
    }

    return result;      // 選んだ表情
}

// =====================================================================
// セリフの気分に合わせて話者アイコンを切り替える
// 感情が設定されていないセリフは通常の表情にする
// =====================================================================
void C_ConversationScene::UpdateSpeakerFace(const C_DialogueLine& line)
{
    // 表情があるのはコアのみ
    if (line.speaker != SpeakerType::CORE)
    {
        currentFaceName = "-";      // ImGui には「-」と出す
        return;                     // アイコンは変えない
    }

    Texture2D* faceTex = m_coreIconTex;     // まずは通常のアイコン
    currentFaceName = "通常";               // ImGui に出す名前

    // 感情があって、話者タグが CORE なら
    if (line.hasEmotion && GetSpeakerName(line) == "CORE")
    {
        // 感情の曲線の最低値〜最大値の間で 0 〜 1 に置き換えた気分で表情を選ぶ
        // （曲線の最低値なら一番低い表情、最大値なら一番高い表情になる）
        // 複数の感情を混ぜている場合は、感情ごとに置き換えた気分を割合で重み付けして平均する
        float mood = BlendNormalizedMood(line.mix, "CORE", personality);
        faceTex = SelectMoodFace(mood);     // 気分に合った表情
    }

    m_mesWin->SetSpeakerIconTexture(faceTex);       // メッセージウィンドウのアイコンを差し替える
}

// =====================================================================
// ImGui：セリフごとの感情設定（感情の種類・程度、気分・効果・表情などの確認）
// =====================================================================
void C_ConversationScene::DrawLineEmotionSection()
{
    // デバッグモード中は Enter で進めないため、ボタンでセリフを切り替える
    if (ImGui::Button("< 前のセリフ") && currentLine > 0)
    {
        currentLine--;          // 1 つ前のセリフ
        ShowCurrentLine();      // 表示し直す
    }
    ImGui::SameLine();      // 次の部品を同じ行に並べる
    // 「次のセリフ」を押して、まだ後ろにセリフがあれば
    if (ImGui::Button("次のセリフ >") && currentLine < (int)lines.size() - 1)
    {
        currentLine++;          // 1 つ後ろのセリフ
        ShowCurrentLine();      // 表示し直す
    }

    // 今のセリフの番号が正しければ
    if (currentLine >= 0 && currentLine < (int)lines.size())
    {
        C_DialogueLine& editLine = lines[currentLine];      // 編集するセリフ（& なので一覧の中を直接書き換える）

        ImGui::Text("話者 : %s", editLine.speakerTag.c_str());      // 話者タグ
        ImGui::TextWrapped("%s", editLine.text.c_str());            // セリフ本文（ウィンドウの幅で折り返す）

        bool emotionChanged = false;            // このフレームで感情を変えたか
        C_EmotionMix& mix = editLine.mix;       // このセリフの感情

        // 感情を設定するかどうか（オフならタグを書き込まず、通常表示）
        bool useEmotion = editLine.hasEmotion;
        // チェックを切り替えたら
        if (ImGui::Checkbox("感情を付ける", &useEmotion))
        {
            // オンにして、まだ感情が無ければ
            if (useEmotion && mix.Empty())
            {
                mix.parts.clear();                                      // 空にしてから
                mix.parts.push_back({ EmotionType::HAPPY, 100.0f });    // 最初は 1 つの感情 100% から始める
            }
            // オフにしたら
            else if (!useEmotion)
            {
                mix.parts.clear();      // 感情を消す
            }
            emotionChanged = true;      // 変えた
        }

        // 感情を付けるなら
        if (useEmotion)
        {
            // ---------- 感情の割合（複数の感情を混ぜる） ----------
            // 割合の合計は 100 でなくてもよい（合計に対する割合として扱う）
            ImGui::Text("感情の組み合わせ（割合）");

            int removeIndex = -1;       // 消す感情の番号（ループの中では消さず、あとで消す）
            // 感情を 1 つずつ
            for (int i = 0; i < (int)mix.parts.size(); i++)
            {
                C_EmotionPart& part = mix.parts[i];     // この感情
                ImGui::PushID(i);                       // 同じ名前の部品を区別するため、番号を付ける

                // 感情の種類
                int typeIndex = static_cast<int>(part.type);
                ImGui::SetNextItemWidth(130.0f);    // 次の部品の幅
                // 種類を選び直したら
                if (ImGui::Combo("##MixType", &typeIndex, GetEmotionTypeLabels(), EMOTION_TYPE_COUNT))
                {
                    part.type = static_cast<EmotionType>(typeIndex);    // 種類を変える
                    emotionChanged = true;                              // 変えた
                }

                // 割合
                ImGui::SameLine();
                ImGui::SetNextItemWidth(150.0f);    // 次の部品の幅
                // 割合を動かしたら
                if (ImGui::SliderFloat("##MixPercent", &part.percent, 0.0f, 100.0f, "%.0f"))
                {
                    emotionChanged = true;      // 変えた
                }

                // 合計に対する実際の割合
                ImGui::SameLine();
                ImGui::Text("= %3.0f %%", mix.Weight(i) * 100.0f);      // %% は % を 1 つ表示する

                // 削除（最後の 1 つは消さない。感情をなくす場合は「感情を付ける」を外す）
                if (mix.parts.size() > 1)
                {
                    ImGui::SameLine();
                    // x を押したら
                    if (ImGui::SmallButton("x"))
                    {
                        removeIndex = i;    // あとで消す
                    }
                }

                ImGui::PopID();     // PushID を戻す
            }

            // 消す感情があれば
            if (removeIndex >= 0)
            {
                mix.parts.erase(mix.parts.begin() + removeIndex);       // 消す
                emotionChanged = true;                                  // 変えた
            }

            // 感情を追加する（まだ入っていない感情を、割合 20 で追加する）
            if ((int)mix.parts.size() < EMOTION_TYPE_COUNT && ImGui::SmallButton("+ 感情を追加"))
            {
                // 感情の種類を 1 つずつ
                for (int t = 0; t < EMOTION_TYPE_COUNT; t++)
                {
                    // まだ入っていなければ
                    if (!mix.Contains(static_cast<EmotionType>(t)))
                    {
                        mix.parts.push_back({ static_cast<EmotionType>(t), 20.0f });    // 割合 20 で加える
                        break;                                                          // 1 つだけ
                    }
                }
                emotionChanged = true;      // 変えた
            }
            ImGui::SameLine();

            // 合計が 100 になるように割合をそろえる（見た目を整えるだけで、混ざり方は変わらない）
            if (ImGui::SmallButton("合計を 100 にそろえる"))
            {
                float total = mix.TotalPercent();       // 今の合計
                // 合計が 0 より大きければ
                if (total > 0.0f)
                {
                    // 感情を 1 つずつ
                    for (auto& part : mix.parts)
                    {
                        part.percent = part.percent * 100.0f / total;       // 合計に対する割合 × 100
                    }
                }
                emotionChanged = true;      // 変えた
            }
            ImGui::SameLine();
            ImGui::TextDisabled("合計 %.0f", mix.TotalPercent());       // 薄い文字で合計を出す

            // ---------- 感情の程度（0 = つらい出来事 〜 1 = うれしい出来事。全部の感情で共通） ----------
            if (ImGui::SliderFloat("セリフの程度", &mix.value, 0.0f, 1.0f, "%.2f"))
            {
                emotionChanged = true;      // 変えた
            }
            ImGui::TextDisabled("0 = つらい出来事 〜 1 = うれしい出来事");

            // ---------- 結果（混ぜた気分と、感情ごとの内訳） ----------
            const std::string editSpeaker = GetSpeakerName(editLine);
            ImGui::Text("主な感情 : %s  ／  気分 : %.2f  ／  表情用の気分 : %.2f",
                GetEmotionTypeLabels()[mix.Dominant()],
                BlendMood(mix, editSpeaker, personality),
                BlendNormalizedMood(mix, editSpeaker, personality));

            // 感情を 1 つずつ（内訳）
            for (int i = 0; i < (int)mix.parts.size(); i++)
            {
                CharaEmotions single = mix.Single(i);       // この感情（程度付き）
                ImGui::TextDisabled("  %s  %3.0f%%  気分 %.2f  効果の強さ %.2f（0〜1 に換算 %.2f、%s）",
                    GetEmotionTypeLabels()[single.emotion], mix.Weight(i) * 100.0f,
                    personality.ToMood(editSpeaker, single),
                    personality.ToEffectIntensity(editSpeaker, single),
                    personality.ToNormalizedEffect(editSpeaker, single),
                    IsPositiveEmotion(single.emotion) ? "前向き" : "後ろ向き");
            }
        }

        // ---------- 実際の感情（セリフに書かれた感情 + 前のセリフからの余韻） ----------
        // 表情・エフェクト・カメラ・文字の色と動き・声は、この感情で決まる
        {
            const C_DialogueLine effective = MakeEffectiveLine(currentLine);    // 余韻を足したセリフ
            const std::string effectiveSpeaker = GetSpeakerName(effective);     // 話者名

            // 実際の感情が無ければ
            if (!effective.hasEmotion)
            {
                ImGui::TextDisabled("実際の感情 : なし");
            }
            // あれば
            else
            {
                ImGui::Text("実際の感情（余韻込み） : 主な感情 %s  ／  表情用の気分 %.2f",
                    GetEmotionTypeLabels()[effective.mix.Dominant()],
                    BlendNormalizedMood(effective.mix, effectiveSpeaker, personality));

                // 感情を 1 つずつ（内訳）
                for (int i = 0; i < (int)effective.mix.parts.size(); i++)
                {
                    // セリフに書かれていない感情は、前のセリフからの余韻
                    EmotionType type = effective.mix.parts[i].type;
                    bool written = editLine.mix.Contains(type);     // 台本に書かれている感情か
                    ImGui::TextDisabled("  %s  %3.0f%%  程度 %.2f  %s",
                        GetEmotionTypeLabels()[type], effective.mix.Weight(i) * 100.0f, effective.mix.PartValue(i),
                        written ? "（台本 + 余韻）" : "（余韻）");
                }
            }
        }

        // 現在の表情（気分に合わせて切り替わる話者アイコン）
        ImGui::Text("表情 : %s", currentFaceName.c_str());

        // 感情に合わせた会話SEの再生速度と、キャラクターのアニメーション
        ImGui::Text("会話SEの速さ : x%.2f", currentVoiceSpeed);
        // キャラクターがいれば
        if (testSpeaker != nullptr)
        {
            ImGui::Text("アニメーション : %s (x%.2f)", testSpeaker->GetCurrentAnimation().c_str(), testSpeaker->GetCurrentAnimationSpeed());    // 再生中のアニメーション名と速度倍率
        }

        // 変更があればすぐにメッセージウィンドウへ反映する
        // スライダー操作中に毎回文字送りや会話SEがやり直されないよう、タイプライター演出はそのまま
        if (emotionChanged)
        {
            editLine.SyncEmotionFromMix();      // 主な感情と程度を mix から作り直す
            isEmotionDirty = true;              // 保存していない変更あり
            emotionSaveMessage.clear();         // 前の保存結果を消す
            ShowCurrentLine(false);             // 演出を切り替える（false：タイプライター演出はやり直さない）
        }
    }

    // 全セリフの感情をテキストファイルに保存する
    if (ImGui::Button("感情を台本に保存"))
    {
        // 保存できたら
        if (SaveDialogueToFile())
        {
            isEmotionDirty = false;                                         // 保存していない変更は無し
            emotionSaveMessage = "Saved (" + config.scriptPath + ")";       // 保存した台本の名前を出す
        }
        // 保存できなかったら
        else
        {
            emotionSaveMessage = "Save failed";     // 失敗を知らせる
        }
    }

    // 保存していない変更があれば（保存結果のメッセージは英語、ほかの表示は日本語にしている）
    if (isEmotionDirty)
    {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "（保存していない変更あり）");       // オレンジ色で知らせる
    }
    // 保存結果のメッセージがあれば
    else if (!emotionSaveMessage.empty())
    {
        ImGui::SameLine();
        ImGui::Text("%s", emotionSaveMessage.c_str());      // 保存結果
    }
}

// =====================================================================
// セリフの感情に合わせてキャラクターのエフェクトを切り替える
// 感情の種類ごとのルール（有効・表示するエフェクト・しきい値）で、発生させる場面かどうかを判定する
// 感情の程度には、感情の曲線から求めた「効果の強さ」を使う
// （どの感情でも「値が大きいほど強い感情」になり、キャラクターごとの感じ方も反映される）
// キャラクター（スライム）はコアなので、コアのセリフのときだけ表示する
// =====================================================================
void C_ConversationScene::UpdateEmotionEffect(const C_DialogueLine& line, bool newLine)
{
    // 位置合わせのプレビュー中は、編集中のエフェクトを出し続ける
    if (isEffectPreview)
    {
        auto& effects = emotionEffect.GetEffects();     // エフェクトの一覧
        // 編集中の番号が正しければ
        if (effectEditIndex >= 0 && effectEditIndex < (int)effects.size())
        {
            emotionEffect.Show(effects[effectEditIndex].name);      // そのエフェクトだけを出す（再生中なら続ける）
        }
        return;     // セリフの感情では切り替えない
    }

    // 感情があって、コアのセリフなら
    if (line.hasEmotion && GetSpeakerName(line) == "CORE")
    {
        // 効果の強さは、感情の曲線の最低値〜最大値の間で 0 〜 1 に置き換えた値で判定する
        // （感情を混ぜたときは、割合が一番大きい主な感情 line.emotion のエフェクトだけを出す）
        float effectIntensity = personality.ToNormalizedEffect(GetSpeakerName(line), line.emotion);
        emotionEffect.ShowForEmotion(line.emotion.emotion, effectIntensity, newLine);   // ルールに合えば出す（重ね掛けもする）、合わなければ止める
    }
    // それ以外なら
    else
    {
        emotionEffect.Hide();       // 非表示にする
    }
}

// =====================================================================
// セリフの感情に合わせてカメラをぶらす
// 感情の程度には、表情・感情エフェクトと同じく、感情の曲線の最低値〜最大値の間で 0 〜 1 に置き換えた効果の強さを使う
// 話者に関係なく、セリフの感情で決める
// =====================================================================
void C_ConversationScene::UpdateCameraShake(const C_DialogueLine& line)
{
    // 感情が無ければ
    if (!line.hasEmotion)
    {
        cameraShake.Stop();     // ぶれを止める
        return;                 // 終わり
    }

    // 複数の感情を混ぜている場合は、感情ごとのぶれ幅を割合で重み付けして足し合わせる
    // ぶれの速さ・続く時間は、一番ぶれ幅に効いている感情の設定を使う
    float amplitude, frequency, duration;
    GetBlendedCameraShake(line, amplitude, frequency, duration);    // ぶれ幅・速さ・続く時間を求める

    // ぶれ幅があれば
    if (amplitude > 0.0f)
    {
        cameraShake.Start(amplitude, frequency, duration);      // ぶらし始める
    }
    // ぶれ幅が無ければ
    else
    {
        cameraShake.Stop();     // ぶれを止める
    }
}

// =====================================================================
// そのセリフの実際の感情（セリフに書かれた感情 + 前のセリフからの余韻）
// 話者ごとに、最初のセリフから順番に余韻を計算していく
//   1. その話者の前のセリフまでの実際の感情を、残りやすさで弱めて余韻にする（怒り → 不機嫌 などに置き換わる）
//   2. このセリフに書かれた感情（合計 100%）に余韻を足し、このセリフの実際の感情とする
//   3. それを、その話者の次のセリフの計算に使う
// 余韻は話者ごとに別々なので、コアの怒りがプレイヤーのセリフに移ることはない
// =====================================================================
C_EmotionMix C_ConversationScene::ComputeEffectiveMix(int lineIndex)
{
    std::map<std::string, C_EmotionMix> stateBySpeaker;     // 話者ごとの、直前のセリフの実際の感情
    C_EmotionMix effective;                                 // 今計算しているセリフの実際の感情

    // 最初のセリフから lineIndex 番目まで
    for (int i = 0; i <= lineIndex && i < (int)lines.size(); i++)
    {
        const std::string speaker = GetSpeakerName(lines[i]);       // このセリフの話者

        // 1. 前のセリフまでの感情から余韻を作る（余韻をオフにしている場合は空）
        C_EmotionMix residue = emotionResidue.Carry(stateBySpeaker[speaker]);

        // 2. このセリフに書かれた感情に余韻を足す
        effective = C_EmotionResidue::Combine(lines[i].mix, residue);

        // 3. 次のセリフの計算に使う
        stateBySpeaker[speaker] = effective;
    }

    return effective;       // lineIndex 番目のセリフの実際の感情
}

// =====================================================================
// 実際の感情に置き換えたセリフ（表情・エフェクト・カメラ・文字の色と動き・声は、これを使う）
// =====================================================================
C_DialogueLine C_ConversationScene::MakeEffectiveLine(int lineIndex)
{
    C_DialogueLine result = lines[lineIndex];       // セリフを写す（元の一覧は変えない）
    result.mix = ComputeEffectiveMix(lineIndex);    // 感情を実際の感情に置き換える
    result.SyncEmotionFromMix();                    // 主な感情と程度を作り直す
    return result;                                  // 置き換えたセリフ
}

// =====================================================================
// ImGui：感情の余韻の設定
// 感情ごとに、残りやすさ（次のセリフに何割残るか）と、余韻になったときの感情を決める
// =====================================================================
void C_ConversationScene::DrawEmotionResidueSection()
{
    bool changed = false;       // このフレームで設定を変えたか

    changed |= ImGui::Checkbox("感情の余韻を使う（次のセリフに感情が残る）", &emotionResidue.Enabled());        // |= ：どれか 1 つでも変えたら true のまま残る
    ImGui::SetNextItemWidth(160.0f);                                                                            // 次の部品の幅
    changed |= ImGui::SliderFloat("これ未満は消す", &emotionResidue.DropPercent(), 0.0f, 50.0f, "%.0f %%");     // 消す割合
    ImGui::TextDisabled("残りやすさ：次のセリフにどれだけ残るか ／ 余韻の感情：残ったときに何の感情になるか");

    // 感情を 1 つずつ
    for (int i = 0; i < EMOTION_TYPE_COUNT; i++)
    {
        EmotionType emotion = static_cast<EmotionType>(i);      // この感情
        C_ResidueSetting& s = emotionResidue.Get(emotion);      // この感情の設定（& なので直接書き換える）

        // ほかのセクションの同じ名前の入力欄と ID がぶつからないよう、別の番号にする
        ImGui::PushID(2000 + i);

        ImGui::Text("%-10s", GetEmotionTypeLabels()[i]);    // 感情の名前（%-10s：左ぞろえで 10 文字分）
        ImGui::SameLine();
        ImGui::SetNextItemWidth(120.0f);                                                    // 次の部品の幅
        changed |= ImGui::SliderFloat("残りやすさ", &s.persistence, 0.0f, 1.0f, "%.2f");    // 残りやすさ
        ImGui::SameLine();

        int lingerIndex = static_cast<int>(s.lingerAs);     // 余韻の感情の番号
        ImGui::SetNextItemWidth(120.0f);                    // 次の部品の幅
        // 余韻の感情を選び直したら
        if (ImGui::Combo("余韻の感情", &lingerIndex, GetEmotionTypeLabels(), EMOTION_TYPE_COUNT))
        {
            s.lingerAs = static_cast<EmotionType>(lingerIndex);     // 余韻の感情を変える
            changed = true;                                         // 変えた
        }

        ImGui::PopID();     // PushID を戻す
    }

    // 変更したら、今のセリフにすぐ反映する（余韻の量が変わるため）
    if (changed)
    {
        isResidueDirty = true;          // 保存していない変更あり
        residueSaveMessage.clear();     // 前の保存結果を消す
        ShowCurrentLine(false);         // 演出を切り替える（タイプライター演出はやり直さない）
    }

    // 保存
    if (ImGui::Button("余韻の設定を保存"))
    {
        // 保存できたら
        if (emotionResidue.SaveToFile("save/emotion_residue.txt"))
        {
            isResidueDirty = false;                                     // 保存していない変更は無し
            residueSaveMessage = "Saved (save/emotion_residue.txt)";    // 保存結果
        }
        // 保存できなかったら
        else
        {
            residueSaveMessage = "Save failed";     // 失敗を知らせる
        }
    }

    // 保存していない変更があれば
    if (isResidueDirty)
    {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "（保存していない変更あり）");       // オレンジ色で知らせる
    }
    // 保存結果のメッセージがあれば
    else if (!residueSaveMessage.empty())
    {
        ImGui::SameLine();
        ImGui::Text("%s", residueSaveMessage.c_str());      // 保存結果
    }
}

// =====================================================================
// セリフの感情（割合で混ぜたもの）から、カメラのぶれ幅・速さ・続く時間を求める
// =====================================================================
void C_ConversationScene::GetBlendedCameraShake(const C_DialogueLine& line, float& outAmplitude, float& outFrequency, float& outDuration)
{
    outAmplitude = 0.0f;        // ぶれ幅（0 から足していく）
    outFrequency = 30.0f;       // 速さ（効いている感情が無いときの値）
    outDuration = 1.0f;         // 続く時間（同上）

    const std::string speaker = GetSpeakerName(line);       // 話者名
    float bestContribution = 0.0f;                          // これまでで一番ぶれ幅に効いている量

    // 感情を 1 つずつ
    for (int i = 0; i < (int)line.mix.parts.size(); i++)
    {
        CharaEmotions single = line.mix.Single(i);      // この感情（程度付き）

        // この感情だけのときのぶれ幅に、割合を掛けて足す
        float strength = personality.ToNormalizedEffect(speaker, single);
        float contribution = cameraShake.GetAmplitudeFor(single.emotion, strength) * line.mix.Weight(i);    // この感情のぶれ幅 × 割合
        outAmplitude += contribution;                                                                       // 足す

        // 一番ぶれ幅に効いている感情の、速さと続く時間を使う
        if (contribution > bestContribution)
        {
            bestContribution = contribution;                                    // 一番を更新する
            const C_CameraShakeSetting& s = cameraShake.Get(single.emotion);    // この感情のぶれの設定
            outFrequency = s.frequency;                                         // 速さ
            outDuration = s.duration;                                           // 続く時間
        }
    }
}

// =====================================================================
// ImGui：カメラ演出の設定
// 感情の種類ごとに、ぶらし始める程度（Min）・ぶれ幅（Amp）・速さ（Speed）・続く時間（Time）を決める
// =====================================================================
void C_ConversationScene::DrawCameraEffectSection()
{
    bool changed = false;       // このフレームで設定を変えたか

    ImGui::TextDisabled("強さが「最小」から揺れ始め、強さ 1.0 で「揺れ幅」になる");
    ImGui::TextDisabled("速さ：1 秒に何回位置を変えるか ／ 時間：0 なら次のセリフまで揺れる");

    // 感情を 1 つずつ
    for (int i = 0; i < EMOTION_TYPE_COUNT; i++)
    {
        EmotionType emotion = static_cast<EmotionType>(i);      // この感情
        C_CameraShakeSetting& s = cameraShake.Get(emotion);     // この感情のぶれの設定（& なので直接書き換える）

        // 感情エフェクトの欄の「Min」などと ID がぶつからないよう、別の番号にする
        ImGui::PushID(1000 + i);

        // 有効・無効と、感情の名前
        if (ImGui::Checkbox("##Enabled", &s.enabled))
        {
            changed = true;     // 変えた
        }
        ImGui::SameLine();
        ImGui::Text("%-10s", GetEmotionTypeLabels()[i]);    // 感情の名前（左ぞろえで 10 文字分）

        // 有効なら
        if (s.enabled)
        {
            ImGui::SameLine();
            // 「試す」を押したら
            if (ImGui::SmallButton("試す"))
            {
                // 程度 1.0 のときのぶれを試す
                cameraShake.Start(s.amplitude, s.frequency, s.duration > 0.0f ? s.duration : 1.0f);
            }

            ImGui::Indent();                                                            // 右に字下げする
            ImGui::SetNextItemWidth(120.0f);                                            // 次の部品の幅
            changed |= ImGui::SliderFloat("最小", &s.threshold, 0.0f, 1.0f, "%.2f");    // 揺れ始める強さ
            ImGui::SameLine();
            ImGui::SetNextItemWidth(120.0f);                                                    // 次の部品の幅
            changed |= ImGui::SliderFloat("揺れ幅", &s.amplitude, 0.0f, 60.0f, "%.0f px");      // 強さ 1.0 のときの揺れ幅
            ImGui::SetNextItemWidth(120.0f);                                                    // 次の部品の幅
            changed |= ImGui::SliderFloat("速さ", &s.frequency, 1.0f, 60.0f, "%.0f 回/秒");     // 1 秒に何回位置を変えるか
            ImGui::SameLine();
            ImGui::SetNextItemWidth(120.0f);                                                // 次の部品の幅
            changed |= ImGui::SliderFloat("時間", &s.duration, 0.0f, 5.0f, "%.1f 秒");      // 続く時間（0 なら次のセリフまで）
            ImGui::Unindent();                                                              // 字下げを戻す
        }

        ImGui::PopID();     // PushID を戻す
    }

    // 変えたら
    if (changed)
    {
        isCameraDirty = true;           // 保存していない変更あり
        cameraSaveMessage.clear();      // 前の保存結果を消す
    }

    // 今のセリフでのぶれ
    if (currentLine >= 0 && currentLine < (int)lines.size())
    {
        const C_DialogueLine current = MakeEffectiveLine(currentLine);      // 前のセリフからの余韻を足した実際の感情
        // 感情があれば
        if (current.hasEmotion)
        {
            // 割合で混ぜたぶれ幅（主な感情の名前と強さも表示する）
            float amp, freq, dur;
            GetBlendedCameraShake(current, amp, freq, dur);                                                 // 混ぜたぶれ幅・速さ・時間
            float strength = personality.ToNormalizedEffect(GetSpeakerName(current), current.emotion);      // 主な感情の強さ
            ImGui::Text("今のセリフ : 主な感情 %s  強さ %.2f  ->  揺れ %.1f px（混ぜた結果）", GetEmotionTypeLabels()[current.emotion.emotion], strength, amp);
        }
        // 感情が無ければ
        else
        {
            ImGui::TextDisabled("今のセリフ : 感情なし（揺れない）");
        }
    }

    ImGui::Text("今 : %s (%.1f px)", cameraShake.IsActive() ? "揺れている" : "止まっている", cameraShake.GetCurrentAmplitude());    // 今揺れているか、今の揺れ幅

    // 今のセリフの設定でもう一度ぶらす・止める（セリフの表示と同じく、前のセリフからの余韻を足した感情で揺らす）
    if (ImGui::Button("今のセリフでもう一度揺らす") && currentLine >= 0 && currentLine < (int)lines.size())
    {
        UpdateCameraShake(MakeEffectiveLine(currentLine));  // 揺らし直す
    }
    ImGui::SameLine();
    // 「揺れを止める」を押したら
    if (ImGui::Button("揺れを止める"))
    {
        cameraShake.Stop();     // 止める
    }

    // 保存
    if (ImGui::Button("カメラ演出を保存"))
    {
        // 保存できたら
        if (cameraShake.SaveToFile("save/camera_effects.txt"))
        {
            isCameraDirty = false;                                      // 保存していない変更は無し
            cameraSaveMessage = "Saved (save/camera_effects.txt)";      // 保存結果
        }
        // 保存できなかったら
        else
        {
            cameraSaveMessage = "Save failed";      // 失敗を知らせる
        }
    }

    // 保存していない変更があれば
    if (isCameraDirty)
    {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "（保存していない変更あり）");       // オレンジ色で知らせる
    }
    // 保存結果のメッセージがあれば
    else if (!cameraSaveMessage.empty())
    {
        ImGui::SameLine();
        ImGui::Text("%s", cameraSaveMessage.c_str());       // 保存結果
    }
}

// =====================================================================
// ImGui：感情エフェクト（Live2D）の設定
// ｜エフェクト：エフェクトごとのモーション・表示するパーツ・終わり方・待つか・位置と大きさ
// ｜出す条件（感情ごと）：感情の種類ごとに、出すエフェクト（複数なら重ね掛け）と、出す程度のしきい値
// =====================================================================
void C_ConversationScene::DrawEmotionEffectSection()
{
    // モデルを読み込めていなければ
    if (!emotionEffect.IsLoaded())
    {
        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "エフェクトのモデルを読み込めていません");     // 赤色で知らせる
        ImGui::TextWrapped("%s", emotionEffect.GetLastError().c_str());                                     // 理由
        return;                                                                                             // 何も出さない
    }

    auto& effects = emotionEffect.GetEffects();     // エフェクトの一覧（& なので直接書き換える）
    bool changed = false;                           // 出すエフェクトが変わる操作をしたか

    const std::string current = emotionEffect.GetCurrentName();                                 // 再生中のエフェクト
    ImGui::Text("再生中 : %s", current.empty() ? "（なし）" : current.c_str());                // 今再生しているエフェクト
    ImGui::SameLine();
    // 最初から再生し直すボタンを押したら
    if (ImGui::SmallButton("最初から"))
    {
        emotionEffect.Restart();        // 再生中のものを最初から
    }

    // ---------- エフェクトの一覧（選ぶ・増やす・消す・名前を変える） ----------
    ImGui::SeparatorText("エフェクト");

    const auto& motionNames = emotionEffect.GetMotionNames();       // モーションの名前の一覧
    // エフェクトが 1 つも無ければ
    if (effects.empty())
    {
        ImGui::TextDisabled("エフェクトがありません。下のボタンで追加してください");
    }
    // あれば
    else
    {
        // 編集中の番号が範囲の外なら
        if (effectEditIndex < 0 || effectEditIndex >= (int)effects.size())
        {
            effectEditIndex = 0;    // 最初のエフェクトにする
        }

        std::vector<const char*> effectNames;       // プルダウンに出す名前の一覧
        // エフェクトを 1 つずつ
        for (const auto& def : effects)
        {
            effectNames.push_back(def.name.c_str());    // 名前を加える
        }
        // エフェクトを選び直したら
        if (ImGui::Combo("エフェクト", &effectEditIndex, effectNames.data(), (int)effectNames.size()))
        {
            changed = true;                     // プレビュー中なら出すエフェクトも切り替える
            effectNameBuffer[0] = '\0';         // 名前の入力欄は、選んだエフェクトの名前で入れ直す
        }
    }

    // 追加：選んでいるエフェクトと同じモーションで、新しいエフェクトを作る（モーションが無ければ最初のモーション）
    if (ImGui::Button("追加") && !motionNames.empty())
    {
        std::string motion = (!effects.empty()) ? effects[effectEditIndex].motion : motionNames.front();   // 元にするモーション
        effectEditIndex = emotionEffect.AddEffect(motion);      // 加えて、それを編集する
        effectNameBuffer[0] = '\0';                             // 名前の入力欄を入れ直す
        isEffectDirty = true;                                   // 保存していない変更あり
        changed = true;                                         // 変えた
    }
    // エフェクトがあれば
    if (!effects.empty())
    {
        ImGui::SameLine();
        // 削除ボタンを押したら
        if (ImGui::Button("削除"))
        {
            emotionEffect.RemoveEffect(effectEditIndex);                    // 消す（ルールからも外す）
            effectEditIndex = std::max(0, effectEditIndex - 1);             // 1 つ前を選ぶ
            effectNameBuffer[0] = '\0';                                     // 名前の入力欄を入れ直す
            isEffectDirty = true;                                           // 保存していない変更あり
            changed = true;                                                 // 変えた
        }
    }

    // エフェクトが無ければ、ここから下のエフェクトの設定は出さない
    if (!effects.empty())
    {
        C_EmotionEffect::C_EffectDef& def = effects[effectEditIndex];      // 編集中のエフェクト

        // 名前（Enter で決める。空・ほかと同じ名前なら変えない）
        // 入力欄が空なら
        if (effectNameBuffer[0] == '\0')
        {
            strncpy_s(effectNameBuffer, def.name.c_str(), _TRUNCATE);       // 今の名前を入れる
        }
        // Enter で決めたら
        if (ImGui::InputText("名前", effectNameBuffer, sizeof(effectNameBuffer), ImGuiInputTextFlags_EnterReturnsTrue))
        {
            emotionEffect.RenameEffect(effectEditIndex, effectNameBuffer);      // 名前を変える（ルールの名前も合わせる）
            strncpy_s(effectNameBuffer, def.name.c_str(), _TRUNCATE);          // 変えられなかったときのために、今の名前を入れ直す
            isEffectDirty = true;                                               // 保存していない変更あり
        }

        // 位置合わせ用：セリフの感情に関係なく、選んだエフェクトを出し続ける
        if (ImGui::Checkbox("プレビュー（このエフェクトを出し続ける）", &isEffectPreview))
        {
            changed = true;     // 変えた
            // プレビューをやめたら
            if (!isEffectPreview)
            {
                emotionEffect.Hide();       // いったん止める（下で今のセリフの感情に合わせて出し直す）
            }
        }

        // ---------- モーション ----------
        int motionIndex = 0;        // 選んでいるモーションの番号
        // モーションを 1 つずつ
        for (int i = 0; i < (int)motionNames.size(); i++)
        {
            // 同じ名前なら
            if (motionNames[i] == def.motion)
            {
                motionIndex = i;    // それを選んでいる
            }
        }
        std::vector<const char*> motionLabels;      // プルダウンに出す名前
        // モーションを 1 つずつ
        for (const auto& name : motionNames)
        {
            motionLabels.push_back(name.c_str());       // 加える
        }
        // モーションを選び直したら
        if (!motionLabels.empty() && ImGui::Combo("モーション", &motionIndex, motionLabels.data(), (int)motionLabels.size()))
        {
            def.motion = motionNames[motionIndex];      // 変える
            emotionEffect.Restart();                    // 新しい動きを最初から見られるようにする
            isEffectDirty = true;                       // 保存していない変更あり
        }
        ImGui::TextDisabled("最後のキーフレーム %.2f 秒 / ファイルの長さ %.2f 秒",
            emotionEffect.GetAutoEndTime(def.motion), emotionEffect.GetMotionDuration(def.motion));

        // ---------- 表示するパーツ ----------
        ImGui::Text("表示するパーツ");
        const auto& partNames = emotionEffect.GetPartNames();      // パーツの表示名の一覧
        // パーツを 1 つずつ
        for (int i = 0; i < (int)partNames.size(); i++)
        {
            auto it = std::find(def.parts.begin(), def.parts.end(), partNames[i]);     // 表示するパーツに入っているか
            bool on = (it != def.parts.end());                                          // チェックの状態
            ImGui::SameLine();
            // チェックを切り替えたら
            if (ImGui::Checkbox(partNames[i].c_str(), &on))
            {
                // 付けたら
                if (on)
                {
                    def.parts.push_back(partNames[i]);      // 加える
                }
                // 外したら
                else
                {
                    def.parts.erase(it);        // 取り除く
                }
                isEffectDirty = true;           // 保存していない変更あり
            }
        }

        // ---------- 終わり方 ----------
        int endType = static_cast<int>(def.endType);        // 終わり方の番号（Once = 0、Loop = 1、Hold = 2）
        bool endChanged = false;                            // 終わり方を変えたか
        endChanged |= ImGui::RadioButton("1 回で消える", &endType, 0);      // |=：どれか 1 つでも変えたら true のまま
        ImGui::SameLine();
        endChanged |= ImGui::RadioButton("繰り返す", &endType, 1);
        ImGui::SameLine();
        endChanged |= ImGui::RadioButton("最後で止まる", &endType, 2);
        // 変えたら
        if (endChanged)
        {
            def.endType = static_cast<C_EmotionEffect::EndType>(endType);      // 変える
            emotionEffect.Restart();                                            // 最初から見られるようにする
            isEffectDirty = true;                                               // 保存していない変更あり
        }
        // 繰り返すなら
        if (def.endType == C_EmotionEffect::EndType::Loop)
        {
            ImGui::SetNextItemWidth(120.0f);        // 次の部品の幅
            // 回数を変えたら
            if (ImGui::InputInt("繰り返す回数", &def.loopCount))
            {
                def.loopCount = std::max(def.loopCount, 0);     // マイナスにしない
                isEffectDirty = true;                           // 保存していない変更あり
            }
            ImGui::SameLine();
            ImGui::TextDisabled(def.loopCount == 0 ? "（0 = 感情が続く間）" : "（回数分繰り返して消える）");
        }
        // 最後で止まるなら
        else if (def.endType == C_EmotionEffect::EndType::Hold)
        {
            ImGui::TextDisabled("次のセリフに進んだときに消える");
        }

        // ---------- 終わりの時刻と、セリフを待つか ----------
        ImGui::SetNextItemWidth(120.0f);        // 次の部品の幅
        // 終わりの時刻を変えたら
        if (ImGui::DragFloat("終わりの時刻", &def.endTime, 0.01f, 0.0f, 30.0f, def.endTime <= 0.0f ? "自動" : "%.2f 秒"))
        {
            def.endTime = std::max(def.endTime, 0.0f);      // マイナスにしない
            isEffectDirty = true;                           // 保存していない変更あり
        }
        ImGui::SameLine();
        ImGui::TextDisabled("（0 = 最後のキーフレーム → %.2f 秒）", emotionEffect.GetEndTime(def));

        // 待つかを変えたら
        if (ImGui::Checkbox("終わるまでセリフを待つ", &def.waitForEnd))
        {
            isEffectDirty = true;       // 保存していない変更あり
        }
        // 終わりが無いのに待つ設定なら
        if (def.waitForEnd && def.IsEndless())
        {
            ImGui::SameLine();
            ImGui::TextDisabled("（感情が続く間のものは待ちません）");
        }

        // ---------- 位置と大きさ ----------
        float offset[2] = { def.shiftX, def.shiftY };      // ImGui に渡すための、今のずれ
        // ずれを動かしたら
        if (ImGui::DragFloat2("ずれ (x, y)", offset, 1.0f, -1000.0f, 1000.0f, "%.0f"))
        {
            def.shiftX = offset[0];     // 横のずれ
            def.shiftY = offset[1];     // 縦のずれ
            isEffectDirty = true;       // 保存していない変更あり
        }
        // 大きさを動かしたら
        if (ImGui::DragFloat("大きさ", &def.size, 1.0f, 1.0f, 3000.0f, "%.0f"))
        {
            isEffectDirty = true;       // 保存していない変更あり
        }
        ImGui::TextDisabled("ずれ：キャラクターの中心から（右・上がプラス）　大きさ：モデルのキャンバスの高さ（ピクセル）");

        // ---------- 再生の速さ ----------
        ImGui::SetNextItemWidth(120.0f);        // 次の部品の幅
        // 速さを動かしたら
        if (ImGui::DragFloat("再生の速さ", &def.speed, 0.01f, 0.1f, 10.0f, "x %.2f", ImGuiSliderFlags_AlwaysClamp))
        {
            isEffectDirty = true;       // 保存していない変更あり
        }
        ImGui::SameLine();
        // 1 倍に戻すボタンを押したら
        if (ImGui::SmallButton("1 倍に戻す"))
        {
            def.speed = 1.0f;           // 戻す
            isEffectDirty = true;       // 保存していない変更あり
        }
        // 実際の長さ（ゲームは 2 倍速が基準で、さらに F3 の「アニメーション」の倍率が掛かる）
        // 1 秒あたりに進むモーションの時間 = (AnimDelta ÷ RealDelta) × 速さ
        const float realDelta = std::max(C_GameTime::RealDelta( ), 0.0001f);                              // 実際の 1 フレームの時間（0 で割らないように）
        const float playRate = C_GameTime::AnimDelta( ) / realDelta * def.speed;                           // 実際の 1 秒で進むモーションの時間
        ImGui::TextDisabled("1 = キャラクターの Live2D と同じ速さ　ゲームでの長さ %.2f 秒（F3 の倍率込み）",
            emotionEffect.GetEndTime(def) / std::max(playRate, 0.0001f));
    }

    // ---------- 感情の種類ごとの、出すエフェクトと条件 ----------
    // 有効（チェック）・出すエフェクト（複数なら重ねて出す）・感情の程度のしきい値（ツールでは「最小」）
    // 「有効」かつ「エフェクトが 1 つ以上」かつ「効果の強さ >= 最小」のときだけ出す
    ImGui::SeparatorText("出す条件（感情ごと）");
    ImGui::TextDisabled("出る条件：有効・エフェクトが 1 つ以上・効果の強さが「最小」以上（複数選ぶと重ねて出す）");

    // 感情を 1 つずつ
    for (int i = 0; i < EMOTION_TYPE_COUNT; i++)
    {
        EmotionType emotion = static_cast<EmotionType>(i);                          // この感情
        C_EmotionEffect::C_EmotionRule& rule = emotionEffect.GetRule(emotion);      // この感情のルール（& なので直接書き換える）

        ImGui::PushID(i);       // 同じ名前の部品を区別するため、番号を付ける

        // 有効・無効
        if (ImGui::Checkbox("##Enabled", &rule.enabled))
        {
            isEffectDirty = true;       // 保存していない変更あり
            changed = true;             // 変えた
        }
        ImGui::SameLine();
        ImGui::Text("%-10s", GetEmotionTypeLabels()[i]);    // 感情の名前

        // 出すエフェクト（プルダウンの中で、チェックを付けたものを重ねて出す）
        std::string preview;        // プルダウンに出す文字（選んだエフェクトの名前をつないだもの）
        // 選んだエフェクトを 1 つずつ
        for (const auto& name : rule.effects)
        {
            preview += (preview.empty() ? "" : " + ") + name;       // つなぐ
        }
        ImGui::SameLine();
        ImGui::SetNextItemWidth(220.0f);        // 次の部品の幅
        // プルダウンを開いたら
        if (ImGui::BeginCombo("##Effects", preview.empty() ? "なし" : preview.c_str()))
        {
            // エフェクトを 1 つずつ
            for (const auto& def : effects)
            {
                auto it = std::find(rule.effects.begin(), rule.effects.end(), def.name);   // 選んでいるか
                bool selected = (it != rule.effects.end());                                 // 選んでいる状態
                // 押したら（選んでも閉じずに、続けて選べるようにする）
                if (ImGui::Selectable(def.name.c_str(), selected, ImGuiSelectableFlags_DontClosePopups))
                {
                    // 選んでいたら
                    if (selected)
                    {
                        rule.effects.erase(it);                 // 外す
                    }
                    // 選んでいなければ
                    else
                    {
                        rule.effects.push_back(def.name);       // 加える
                    }
                    isEffectDirty = true;       // 保存していない変更あり
                    changed = true;             // 変えた
                }
            }
            ImGui::EndCombo();
        }

        // 感情の程度のしきい値
        ImGui::SameLine();
        ImGui::SetNextItemWidth(120.0f);    // 次の部品の幅
        // しきい値を動かしたら
        if (ImGui::SliderFloat("最小", &rule.threshold, 0.0f, 1.0f, "%.2f"))
        {
            isEffectDirty = true;       // 保存していない変更あり
            changed = true;             // 変えた
        }

        ImGui::PopID();     // PushID を戻す
    }

    // 今のセリフで、エフェクトを出す場面かどうか
    if (currentLine >= 0 && currentLine < (int)lines.size())
    {
        const C_DialogueLine currentLineData = MakeEffectiveLine(currentLine);     // 前のセリフからの余韻を足した実際の感情

        // 感情が無いか、コアのセリフでなければ
        if (!currentLineData.hasEmotion || GetSpeakerName(currentLineData) != "CORE")
        {
            ImGui::TextDisabled("今のセリフ : エフェクトなし（感情が無いか、話者がコアではない）");
        }
        // それ以外なら
        else
        {
            float strength = personality.ToNormalizedEffect(GetSpeakerName(currentLineData), currentLineData.emotion);     // 主な感情の強さ
            bool show = emotionEffect.ShouldShow(currentLineData.emotion.emotion, strength);                                // 出す場面か
            const C_EmotionEffect::C_EmotionRule& rule = emotionEffect.GetRule(currentLineData.emotion.emotion);            // 主な感情のルール

            ImGui::Text("今のセリフ : %s  強さ %.2f / 最小 %.2f  ->", GetEmotionTypeLabels()[currentLineData.emotion.emotion], strength, rule.threshold);
            ImGui::SameLine();
            // 出す場面なら
            if (show)
            {
                ImGui::TextColored(ImVec4(0.4f, 1.0f, 0.4f, 1.0f), "表示");     // 緑色
            }
            // 出さない場面なら
            else
            {
                ImGui::TextColored(ImVec4(0.7f, 0.7f, 0.7f, 1.0f), "非表示");       // 灰色
            }
        }
    }

    // 出すエフェクトが変わる操作をしたら、今のセリフに反映する（セリフの表示と同じく、余韻を足した感情で判定する。再生中のものは続ける）
    if (changed && currentLine >= 0 && currentLine < (int)lines.size())
    {
        UpdateEmotionEffect(MakeEffectiveLine(currentLine));        // 余韻を足した感情でエフェクトを決め直す
    }

    // 保存
    if (ImGui::Button("エフェクトの設定を保存"))
    {
        // 保存できたら
        if (emotionEffect.SaveToFile("save/emotion_effects.txt"))
        {
            isEffectDirty = false;                                      // 保存していない変更は無し
            effectSaveMessage = "Saved (save/emotion_effects.txt)";     // 保存結果
        }
        // 保存できなかったら
        else
        {
            effectSaveMessage = "Save failed";      // 失敗を知らせる
        }
    }

    // 保存していない変更があれば
    if (isEffectDirty)
    {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "（保存していない変更あり）");       // オレンジ色で知らせる
    }
    // 保存結果のメッセージがあれば
    else if (!effectSaveMessage.empty())
    {
        ImGui::SameLine();
        ImGui::Text("%s", effectSaveMessage.c_str());       // 保存結果
    }
}

// =====================================================================
// Live2D のキャラクター
// =====================================================================
// 名前の無い namespace：この中のものは、このファイルの中だけで使える
namespace
{
    const char* LIVE2D_BLINK_SAVE_PATH = "save/live2d_blink.txt";           // 自動まばたきの設定（すべての会話シーンで共通）
    const char* LIVE2D_SHARED_POSE_PATH = "save/live2d_poses.txt";          // 感情ごとのポーズ（すべての会話シーンで共通）
    const char* LIVE2D_LOOP_SAVE_PATH = "save/live2d_motion_loops.txt";     // モーションの繰り返す部分（すべての会話シーンで共通）
    const char* LIVE2D_LAYER_SAVE_PATH = "save/live2d_layers.txt";          // レイヤーの基本の表示（すべての会話シーンで共通）
}

// =====================================================================
// Live2D の準備（Init から呼ぶ）
// モデルを読み込み、まばたきに使うパラメータ・モーション・ポーズの表・繰り返しの表・レイヤーの表示を用意する
// 読み込めたら、コマ割りアニメーションのスライムの絵を隠して Live2D で表示する
// =====================================================================
void C_ConversationScene::InitLive2D()
{
    useLive2D = false;      // 読み込めるまでは、Live2D で表示しない
    // model3.json のパスが空なら
    if (config.live2DModelPath.empty())
    {
        return;     // Live2D を使わない会話シーン
    }

    // 読み込めなければ
    if (!live2D.Load(config.live2DModelPath))
    {
        // 読み込めなければ、今までどおりコマ割りアニメーションのスライムを表示する
        return;
    }

    live2DEyeL = live2D.FindParameter("ParamEyeLOpen");     // 左目の開閉のパラメータの番号（まばたきに使う。無ければ -1）
    live2DEyeR = live2D.FindParameter("ParamEyeROpen");     // 右目の開閉のパラメータの番号
    live2DBlink.Load(LIVE2D_BLINK_SAVE_PATH);               // まばたきの設定を読む（無ければ初期値のまま）

    // ---------- モーション：model3.json と同じフォルダの *.motion3.json をすべて読み込む ----------
    live2DMotions.clear();                      // モーションの一覧を空にする
    std::vector<std::string> motionPaths;       // 見つけた motion3.json のパスの一覧
    std::error_code ec;                         // フォルダが無いときなどの失敗を受け取る（渡しておくと、失敗しても止まらずに空の一覧になる）
    // model3.json があるフォルダの中のファイルを 1 つずつ（directory_iterator：フォルダの中身を順にたどる）
    for (const auto& entry : std::filesystem::directory_iterator(std::filesystem::path(config.live2DModelPath).parent_path(), ec))
    {
        const std::string file = entry.path().filename().string();      // ファイル名
        const std::string ext = ".motion3.json";                        // 探す終わりの文字
        // 普通のファイルで、名前が .motion3.json で終わっていれば（compare：最後の ext の長さ分を比べ、同じなら 0）
        if (entry.is_regular_file() && file.size() > ext.size() && file.compare(file.size() - ext.size(), ext.size(), ext) == 0)
        {
            motionPaths.push_back(entry.path().string());       // 一覧に加える
        }
    }
    std::sort(motionPaths.begin(), motionPaths.end());      // 名前の順に並べる（フォルダをたどる順は決まっていないため。ツールのプルダウンの順にもなる）
    // パスを 1 つずつ
    for (const auto& path : motionPaths)
    {
        C_Live2DMotion motion;      // 読み込むモーション
        // 読み込めたら
        if (motion.Load(path))
        {
            motion.Bind(live2D);                            // 曲線の ID を、このモデルのパラメータ・パーツの番号に直す
            live2DMotions.push_back(std::move(motion));     // 一覧に加える（std::move：中の曲線をコピーせずに移す）
        }
    }

    // ---------- ポーズの表：台本のファイル名に _live2d を付けたファイル（例：save/prologue_live2d.txt） ----------
    std::filesystem::path posePath(config.scriptPath);                      // 台本のパス（例：save/prologue.txt）
    // 目印で書き分けている台本は、目印ごとに分ける（セリフの番号は会話ごとに 0 から数えるので、1 つにすると番号がぶつかる。例：save/result_talk_STAGE1-1_live2d.txt）
    std::string poseStem = posePath.stem().string();                        // 拡張子を除いた名前（prologue）
    // 目印があれば
    if (!config.scriptTag.empty())
    {
        poseStem += "_" + config.scriptTag;     // 目印を付ける
    }
    posePath.replace_filename(poseStem + "_live2d.txt");                    // ファイル名だけ置き換える
    live2DPosePath = posePath.generic_string();                             // 文字列にして覚える（generic_string：区切りを / にする）

    // 感情ごと（全会話シーンで共通）→ セリフ専用（この台本だけ）の順に読む
    live2DPoses.SetDefaults();                      // まだ保存していなければ、初期の割り当てを使う
    live2DPoses.Load(LIVE2D_SHARED_POSE_PATH);      // 共通ファイル（感情なし・感情ごと）
    live2DPoses.lines.clear();                      // 共通ファイルにはセリフ専用を書かないが、念のため
    live2DPoses.Load(live2DPosePath);               // 台本ごとのファイル（セリフ専用）

    // 繰り返す部分と 1 回だけの部分の分け方（保存していなければ、目と泡だけを繰り返す）
    live2DLoops.Load(LIVE2D_LOOP_SAVE_PATH);

    // レイヤーの基本の表示（保存していなければ、すべて表示）
    live2DLayers.Load(LIVE2D_LAYER_SAVE_PATH);

    // 会話が始まるまでは「感情なし」のポーズ
    live2DTestMode = false;                                     // ツールのテストはしていない
    live2DActivePose = live2DPoses.neutral;                     // 感情なしのポーズを使う
    live2DPoseSource = C_Live2DPoseTable::Source::Neutral;      // 選んだのは感情なし
    live2DMotionIndex = -2;                                     // 必ず最初から再生されるように、ありえない番号にしておく（-1 は「再生しない」なので使えない）
    StartLive2DMotion(live2DActivePose.motion, true);           // そのポーズのモーションを最初から再生する

    useLive2D = true;       // Live2D で表示する
    // スライムがいれば
    if (testSpeaker != nullptr)
    {
        testSpeaker->SetVisible(false);     // スライムの絵は隠す（位置・アニメーションの更新はそのまま）
    }
}

// =====================================================================
// 名前からモーションの番号を探す（無ければ -1）
// =====================================================================
int C_ConversationScene::FindLive2DMotion(const std::string& name) const
{
    // モーションを 1 つずつ
    for (int i = 0; i < static_cast<int>(live2DMotions.size()); i++)
    {
        // 名前が同じなら
        if (live2DMotions[i].GetName() == name)
        {
            return i;       // その番号
        }
    }
    return -1;      // 見つからない（名前が空のときも -1 = 再生しない）
}

// =====================================================================
// モーションを切り替える（同じモーションのままなら、restart のときだけ最初からやり直す）
// =====================================================================
void C_ConversationScene::StartLive2DMotion(const std::string& name, bool restart)
{
    int index = FindLive2DMotion(name);     // 再生するモーションの番号
    // 今と同じモーションで、やり直さないなら
    if (index == live2DMotionIndex && !restart)
    {
        return;     // 同じモーションは途中から続ける（セリフが変わるたびに頭に戻ると不自然なため）
    }
    live2DMotionIndex = index;      // 再生するモーション
    live2DMotionTime = 0.0f;        // 繰り返す部分を最初から
    live2DOnceTime = 0.0f;          // 1 回だけの部分を最初から
    live2DMotionPlaying = true;     // 一時停止していても再生する
}

// =====================================================================
// 今のセリフに合うポーズを選ぶ（ShowCurrentLine から呼ぶ）
// コアのセリフで感情があれば、主な感情のポーズ。そのセリフ専用のポーズがあれば、そちらが優先
// effective：感情の余韻なども混ぜた、実際に使うセリフ　newLine：新しいセリフになったときは true
// =====================================================================
void C_ConversationScene::ApplyLive2DPoseForLine(const C_DialogueLine& effective, bool newLine)
{
    // モデルが無ければ
    if (!live2D.IsLoaded())
    {
        return;     // 何もしない
    }

    live2DPoseUsesEmotion = effective.hasEmotion && GetSpeakerName(effective) == "CORE";                                    // 感情ごとのポーズを使うか（感情があるコアのセリフだけ）
    live2DPoseEmotion = effective.emotion.emotion;                                                                          // 主な感情
    live2DActivePose = live2DPoses.Resolve(currentLine, live2DPoseUsesEmotion, live2DPoseEmotion, &live2DPoseSource);       // ポーズを選ぶ（どれを選んだかは live2DPoseSource に入る。ツールの表示と保存先に使う）

    // ツールでテスト中は、テストしているポーズのまま
    if (!live2DTestMode)
    {
        StartLive2DMotion(live2DActivePose.motion, false);      // 選んだポーズのモーションにする（同じモーションなら途中から続ける）
    }

    // 新しいセリフでは、同じモーションのままでも 1 回だけの部分（体の大きな動きなど）をもう一度再生する
    // （繰り返す部分は途中から続けるので、まばたきなどが途切れない）
    if (newLine)
    {
        live2DOnceTime = 0.0f;      // 1 回だけの部分を最初から
    }
}

// =====================================================================
// Live2D の更新（毎フレーム呼ぶ）
// モーション・ポーズの調整・まばたきの値をパラメータに入れ、頂点を計算し直す
// 順番：初期の姿勢 → 1. モーション → 2. ポーズの調整 → 3. まばたき → 4. レイヤーの表示 → 頂点の計算
// =====================================================================
void C_ConversationScene::UpdateLive2D()
{
    // モデルが無ければ
    if (!live2D.IsLoaded())
    {
        return;     // 何もしない
    }

    const float delta = C_GameTime::AnimDelta( );           // 1 フレームの時間（アニメーションの速さの倍率を掛けたもの）
    const C_Live2DPose& pose = GetRunningLive2DPose();      // 今動かすポーズ（テスト中ならツールで編集中のもの）

    // 毎フレーム初期の姿勢から計算し直す（加算の調整やまばたきが、前のフレームの値に重ならないように）
    live2D.ResetParameters();

    // ---------- 1. モーション ----------
    // 再生するモーションがあれば（番号が一覧の範囲内なら）
    if (live2DMotionIndex >= 0 && live2DMotionIndex < static_cast<int>(live2DMotions.size()))
    {
        const C_Live2DMotion& motion = live2DMotions[live2DMotionIndex];    // 再生中のモーション
        // 一時停止していなければ
        if (live2DMotionPlaying)
        {
            live2DMotionTime += delta * pose.speed;                                                     // 繰り返す部分の時刻を進める（ポーズの速さを掛ける）
            live2DOnceTime = std::min(live2DOnceTime + delta * pose.speed, motion.GetDuration());       // 1 回だけの部分の時刻を進める（最後まで行ったら止まる）
        }

        // 繰り返す部分は live2DMotionTime、1 回だけの部分は live2DOnceTime で値を決める
        // （Editor でループしない設定にして書き出したモーションは、全部を 1 回だけにする）
        std::vector<std::string> loopIds;       // 繰り返すパラメータの ID（空なら全部 1 回だけ）
        // Editor でループする設定なら
        if (motion.IsLoop())
        {
            loopIds = live2DLoops.GetLoopIds(motion.GetName(), motion.GetParameterCurveIds());      // 表から、このモーションで繰り返す ID を取り出す
        }
        motion.ApplySplit(live2D, live2DMotionTime, live2DOnceTime, loopIds);       // モーションの値をパラメータに入れる
    }

    // ---------- 2. ポーズの調整（モーションの上から） ----------
    pose.ApplyAdjusts(live2D);

    // ---------- 3. まばたき ----------
    // モーションや調整で決まった目の開き具合に掛けるので、目を細めたままでもまばたきできる
    float eyeOpen = live2DBlink.Update(delta);                                      // まばたきの時間を進め、目の開き具合（0〜1）を受け取る
    live2D.SetParameter(live2DEyeL, live2D.GetParameter(live2DEyeL) * eyeOpen);     // 左目（番号が -1 なら SetParameter は何もしない）
    live2D.SetParameter(live2DEyeR, live2D.GetParameter(live2DEyeR) * eyeOpen);     // 右目

    // ---------- 4. レイヤーの表示：基本の表示 → ポーズの上書き ----------
    live2DLayers.Apply(live2D);     // すべて表示してから、基本で隠すものを隠す
    pose.ApplyLayers(live2D);       // このポーズのときだけの表示 / 非表示

    // ツールでマウスを乗せているレイヤーを目立たせる（このフレームのツールで決まった分。次のフレームでまた決め直す）
    // パーツにマウスを乗せていれば
    if (live2DHoverPart >= 0)
    {
        live2D.SetHighlightPart(live2DHoverPart);       // そのパーツの中のメッシュすべてを目立たせる
    }
    // そうでなければ
    else
    {
        live2D.SetHighlightDrawable(live2DHoverDrawable);       // そのメッシュを目立たせる（-1 なら解除）
    }
    live2DHoverDrawable = -1;       // 次のフレームのツールで決め直すので戻す
    live2DHoverPart = -1;           // 同じく戻す

    live2D.Update();    // パラメータから頂点を計算して、頂点バッファに入れる
}

// =====================================================================
// デバッグ画面：表示の切り替えと、まばたきの調整
// =====================================================================
void C_ConversationScene::DrawLive2DSection()
{
    // Live2D と、コマ割りアニメーションのスライムを切り替える
    // （チェックが切り替わり、スライムがいれば。Checkbox は押された瞬間に true を返す）
    if (ImGui::Checkbox("Live2D で表示する", &useLive2D) && testSpeaker != nullptr)
    {
        testSpeaker->SetVisible(!useLive2D);    // Live2D で表示するならスライムを隠し、しないなら見せる
    }
    ImGui::SameLine();                                                                              // 次の部品を同じ行に並べる
    ImGui::TextDisabled("（オフ = コマ割りアニメーション）");                                       // 薄い文字の説明
    ImGui::TextDisabled("パラメータは「パーツ」タブで調整");                                       // 薄い文字の説明

    ImGui::SeparatorText("自動まばたき");               // 見出し付きの区切り線
    ImGui::Checkbox("有効", &live2DBlink.enabled);      // まばたきするか（チェックで直接書き換わる）
    ImGui::SameLine();                                  // 同じ行に並べる
    // ボタンが押されたら
    if (ImGui::Button("今すぐまばたき"))
    {
        live2DBlink.BlinkNow();     // すぐにまばたきする
    }
    ImGui::SameLine();                                                              // 同じ行に並べる
    ImGui::ProgressBar(live2DBlink.GetEyeOpen(), ImVec2(120, 0), "目の開き");       // 今の目の開き具合を棒で見せる（幅 120、高さ 0 = 標準）

    ImGui::DragFloatRange2("間隔（秒）", &live2DBlink.intervalMin, &live2DBlink.intervalMax, 0.05f, 0.2f, 20.0f, "最小 %.2f", "最大 %.2f");     // 間隔の最小と最大を 1 行で調整する（ドラッグ 1 ピクセルで 0.05、0.2〜20 秒）
    ImGui::DragFloat("閉じる時間", &live2DBlink.closeTime, 0.005f, 0.01f, 1.0f, "%.3f 秒");                                                     // 閉じるのにかかる時間
    ImGui::DragFloat("閉じている時間", &live2DBlink.closedTime, 0.005f, 0.0f, 1.0f, "%.3f 秒");                                                 // 閉じたままの時間
    ImGui::DragFloat("開く時間", &live2DBlink.openTime, 0.005f, 0.01f, 1.0f, "%.3f 秒");                                                        // 開くのにかかる時間
    ImGui::SliderFloat("2 回続けてまばたきする確率", &live2DBlink.doubleChance, 0.0f, 1.0f, "%.2f");                                            // 続けてもう 1 回の確率

    // ボタンが押されたら
    if (ImGui::Button("まばたきの設定を保存"))
    {
        live2DBlink.Save(LIVE2D_BLINK_SAVE_PATH);       // ファイルに保存する
    }

    // 目のパラメータが見つからなければ
    if (live2DEyeL < 0 || live2DEyeR < 0)
    {
        ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.4f, 1.0f), "モデルに ParamEyeLOpen / ParamEyeROpen がありません");      // 赤っぽい文字で知らせる（まばたきしても目が動かない）
    }
}

// =====================================================================
// Live2D Animation ウィンドウ
// ｜今の場面   ：今のセリフで選ばれたポーズ（セリフ専用 / 感情 / 感情なし）
// ｜アニメーション：プルダウンからいつでもモーションを選んで試す
// ｜パラメータ ：目・口などを、モーションの上から調整する（名前は cdi3.json の表示名）
// ｜場面に保存 ：調整したポーズを「このセリフ専用」「感情ごと」「感情なし」のどれかに保存する
// 何かを触るとテスト中になり、セリフを進めてもそのポーズのまま。「会話の動きに戻す」で元に戻る
// =====================================================================

// =====================================================================
// 保存先のポーズを取り出す（live2DSaveTarget：0 = このセリフ専用、1 = 感情ごと、2 = 感情なし）
// このセリフ専用がまだ無いとき、create が true なら新しく作り、false なら nullptr を返す
// =====================================================================
C_Live2DPose* C_ConversationScene::GetLive2DSaveTargetPose(bool create)
{
    // 保存先で分ける
    switch (live2DSaveTarget)
    {
        // このセリフ専用（case の中で変数を作るので { } で囲む）
        case 0:
        {
            // セリフが選ばれていなければ
            if (currentLine < 0)
            {
                return nullptr;     // 保存先が無い
            }
            auto it = live2DPoses.lines.find(currentLine);      // このセリフ専用のポーズを探す
            // あれば
            if (it != live2DPoses.lines.end())
            {
                return &it->second;     // そのポーズ
            }
            return create ? &live2DPoses.lines[currentLine] : nullptr;      // 作るなら map の [ ] で新しく作る、作らないなら nullptr
        }
        // 感情ごと
        case 1:
            return &live2DPoses.emotions[std::clamp(live2DSaveEmotion, 0, EMOTION_TYPE_COUNT - 1)];     // 選んでいる感情のポーズ（番号は範囲に収める）
        // 感情なし
        default:
            return &live2DPoses.neutral;    // 感情なしのポーズ
    }
}

// =====================================================================
// テストを始める（もうテスト中なら何もしない）
// 今のセリフで選ばれたポーズを編集用に写し、保存先を、そのポーズが選ばれた場所に合わせる
// =====================================================================
void C_ConversationScene::BeginLive2DTest()
{
    // もうテスト中なら
    if (live2DTestMode)
    {
        return;     // 編集中のポーズをそのまま使う
    }
    live2DTestMode = true;                  // テスト中にする
    live2DEditPose = live2DActivePose;      // 今のポーズを編集用に写す

    // 保存先は、今のポーズが選ばれた場所に合わせておく
    switch (live2DPoseSource)
    {
        // セリフ専用なら
        case C_Live2DPoseTable::Source::Line:
            live2DSaveTarget = 0;       // このセリフ専用
            break;
        // 感情ごとなら
        case C_Live2DPoseTable::Source::Emotion:
            live2DSaveTarget = 1;                                       // 感情ごと
            live2DSaveEmotion = static_cast<int>(live2DPoseEmotion);    // その感情
            break;
        // 感情なしなら
        default:
            live2DSaveTarget = 2;       // 感情なし
            break;
    }
}

// =====================================================================
// Live2D のアニメーションのタブを描く（デバッグ画面の下のパネルの「アニメーション」）
// 今の場面 → アニメーション → 場面に保存 → 割り当て一覧 の順に並べる
// =====================================================================
void C_ConversationScene::DrawLive2DAnimationTab()
{
    // モデルが無ければ
    if (!live2D.IsLoaded())
    {
        return;     // 何も出さない（呼ぶ側で「モデルがありません」と出す）
    }

    const ImVec4 warnColor(1.0f, 0.5f, 0.4f, 1.0f);                                 // 注意の文字の色（赤っぽい）
    const ImVec4 testColor(1.0f, 0.85f, 0.3f, 1.0f);                                // テスト中の文字の色（黄色っぽい）
    const char* const* emotionNames = GetEmotionTypeLabels();                       // 感情の表示名の一覧（「楽しい (HAPPY)」など）
    const bool hasLine = currentLine >= 0 && currentLine < (int)lines.size();       // 今のセリフがあるか（(int)：size_t を int に変換する）

    // ---------- 今の場面 ----------
    ImGui::SeparatorText("今の場面");                                       // 見出し付きの区切り線
    ImGui::Text("セリフ %d / %d", currentLine + 1, (int)lines.size());      // 何番目のセリフか（1 から数えて表示する）
    // セリフがあれば
    if (hasLine)
    {
        ImGui::SameLine();      // 同じ行に並べる
        // 「< 前」が押されたら
        if (ImGui::SmallButton("< 前"))
        {
            // 最初のセリフでなければ
            if (currentLine > 0)
            {
                currentLine--;          // 1 つ前のセリフへ
                ShowCurrentLine();      // そのセリフを表示する（ポーズも選び直す）
            }
        }
        ImGui::SameLine();      // 同じ行に並べる
        // 「次 >」が押されたら
        if (ImGui::SmallButton("次 >"))
        {
            // 最後のセリフでなければ
            if (currentLine < (int)lines.size() - 1)
            {
                currentLine++;          // 1 つ後のセリフへ
                ShowCurrentLine();      // そのセリフを表示する
            }
        }
        ImGui::TextWrapped("%s %s", lines[currentLine].speakerTag.c_str(), lines[currentLine].text.c_str());    // 話者とセリフを、幅に合わせて折り返して表示する
    }

    std::string sourceText;     // 選ばれたポーズがどこのものか（表示用）
    // 選ばれた場所で分ける
    switch (live2DPoseSource)
    {
        case C_Live2DPoseTable::Source::Line:    sourceText = "このセリフ専用"; break;                                                                      // セリフ専用
        case C_Live2DPoseTable::Source::Emotion: sourceText = std::string("感情 ") + GetEmotionTypeLabels()[static_cast<int>(live2DPoseEmotion)]; break;    // 感情ごと（感情の表示名を付ける）
        default:                                 sourceText = "感情なし"; break;                                                                            // 感情なし
    }
    // 選ばれたポーズと、そのモーションの名前を表示する（モーションが空なら「モーションなし」）
    ImGui::Text("会話で選ばれるポーズ：%s（%s）", sourceText.c_str(),
        live2DActivePose.motion.empty() ? "モーションなし" : live2DActivePose.motion.c_str());

    // テスト中なら
    if (live2DTestMode)
    {
        ImGui::TextColored(testColor, "テスト中（セリフを進めても、このポーズのまま）");    // 黄色っぽい文字で知らせる
        // 「会話の動きに戻す」が押されたら
        if (ImGui::Button("会話の動きに戻す"))
        {
            live2DTestMode = false;                                 // テストをやめる
            StartLive2DMotion(live2DActivePose.motion, true);       // 会話で選ばれたポーズのモーションを最初から
        }
    }
    // テスト中でなければ
    else
    {
        // 「このポーズを編集する」が押されたら
        if (ImGui::Button("このポーズを編集する"))
        {
            BeginLive2DTest();      // テストを始める
        }
        ImGui::SameLine();                                                  // 同じ行に並べる
        ImGui::TextDisabled("（下の項目を触っても、テストが始まる）");      // 薄い文字の説明
    }

    // ---------- アニメーション ----------
    ImGui::SeparatorText("アニメーション");     // 見出し付きの区切り線
    // （{ } で囲んで、中で作った running・preview をこの中だけで使う）
    {
        const C_Live2DPose& running = GetRunningLive2DPose();                                               // 今動かしているポーズ
        const char* preview = running.motion.empty() ? "(なし：まばたきだけ)" : running.motion.c_str();     // プルダウンに表示する、今のモーションの名前
        // プルダウンが開いていれば（BeginCombo が true のあいだは、中の項目を並べて EndCombo で閉じる）
        if (ImGui::BeginCombo("モーション", preview))
        {
            // 「なし」が選ばれたら（2 つ目の引数：今選ばれているものに印を付けるか）
            if (ImGui::Selectable("(なし：まばたきだけ)", running.motion.empty()))
            {
                BeginLive2DTest();                  // テストを始める
                live2DEditPose.motion.clear();      // モーションを空にする
                StartLive2DMotion("", true);        // 再生をやめる（"" は見つからないので -1 になる）
            }
            // モーションを 1 つずつ
            for (const auto& motion : live2DMotions)
            {
                // そのモーションが選ばれたら
                if (ImGui::Selectable(motion.GetName().c_str(), motion.GetName() == running.motion))
                {
                    BeginLive2DTest();                              // テストを始める
                    live2DEditPose.motion = motion.GetName();       // 編集中のポーズのモーションにする
                    StartLive2DMotion(motion.GetName(), true);      // 最初から再生する
                }
            }
            ImGui::EndCombo();      // プルダウンを閉じる
        }

        // モーションの名前があるのに、ファイルが見つからなければ
        if (!running.motion.empty() && live2DMotionIndex < 0)
        {
            ImGui::TextColored(warnColor, "%s.motion3.json が見つかりません", running.motion.c_str());      // 赤っぽい文字で知らせる
        }
    }

    // 再生するモーションがあれば
    if (live2DMotionIndex >= 0 && live2DMotionIndex < static_cast<int>(live2DMotions.size()))
    {
        const C_Live2DMotion& motion = live2DMotions[live2DMotionIndex];    // 再生中のモーション

        // ボタンが押されたら（再生中なら「一時停止」、止まっていれば「再生」と表示する）
        if (ImGui::Button(live2DMotionPlaying ? "一時停止" : "再生"))
        {
            live2DMotionPlaying = !live2DMotionPlaying;     // 再生 / 一時停止を切り替える
        }
        ImGui::SameLine();      // 同じ行に並べる
        // 「最初から」が押されたら
        if (ImGui::Button("最初から"))
        {
            StartLive2DMotion(motion.GetName(), true);      // 同じモーションを最初からやり直す
        }
        ImGui::SameLine();      // 同じ行に並べる
        // 「1 回の部分をもう一度」が押されたら
        if (ImGui::Button("1 回の部分をもう一度"))
        {
            live2DOnceTime = 0.0f;      // 新しいセリフになったときと同じ（繰り返す部分はそのまま続く）
        }
        ImGui::SameLine();                                          // 同じ行に並べる
        ImGui::TextDisabled("%.2f 秒", motion.GetDuration());       // モーションの長さ

        // 再生位置（一時停止してドラッグすると、その時点の姿勢を確かめられる。繰り返す部分・1 回の部分の両方を動かす）
        float duration = std::max(motion.GetDuration(), 0.001f);    // 長さ（0 で割らないように、最低 0.001 秒）
        float shown = fmodf(live2DMotionTime, duration);            // 表示する再生位置（繰り返す部分の時刻を長さで割った余り）
        // スライダーを動かしたら
        if (ImGui::SliderFloat("再生位置", &shown, 0.0f, duration, "%.3f 秒"))
        {
            live2DMotionTime = shown;       // 繰り返す部分の時刻
            live2DOnceTime = shown;         // 1 回だけの部分の時刻
        }
        // 1 回だけの部分の進み具合を棒で見せる（幅 -1 = 横いっぱい。最後まで行っていれば「止まっている」と表示）
        ImGui::ProgressBar(live2DOnceTime / duration, ImVec2(-1, 0),
            live2DOnceTime >= motion.GetDuration() ? "1 回の部分：再生し終わって止まっている" : "1 回の部分：再生中");

        // ---------- 繰り返す部分と 1 回だけの部分 ----------
        // 折りたためる項目が開いていれば（DefaultOpen：最初は開いておく。開いているあいだは最後に TreePop を呼ぶ）
        if (ImGui::TreeNodeEx("繰り返す部分 / 1 回だけの部分", ImGuiTreeNodeFlags_DefaultOpen))
        {
            // Editor でループしない設定なら
            if (!motion.IsLoop())
            {
                ImGui::TextColored(warnColor, "Editor でループしない設定で書き出されているので、すべて 1 回だけ再生します");    // 赤っぽい文字で知らせる
            }
            ImGui::TextDisabled("チェック = 繰り返す（まばたき・泡など）");                             // 薄い文字の説明
            ImGui::TextDisabled("外す = 1 回だけ再生して最後の形で止まる（体の大きな動きなど）");       // 薄い文字の説明
            ImGui::TextDisabled("1 回だけの部分は、新しいセリフになるともう一度再生する");              // 薄い文字の説明

            const std::vector<std::string> curveIds = motion.GetParameterCurveIds();    // このモーションが動かすパラメータの ID の一覧
            // ID を 1 つずつ
            for (const auto& id : curveIds)
            {
                bool loop = live2DLoops.IsLoop(motion.GetName(), id, curveIds);                                                             // 今、繰り返す設定か
                int paramIndex = live2D.FindParameter(id.c_str());                                                                          // パラメータの番号（表示名を出すため）
                std::string label = std::string(paramIndex >= 0 ? live2D.GetParameterName(paramIndex) : id.c_str()) + "##loop_" + id;       // チェックの名前（## より後は表示されず、項目を区別するためだけに使われる）
                // チェックが切り替わったら
                if (ImGui::Checkbox(label.c_str(), &loop))
                {
                    live2DLoops.SetLoop(motion.GetName(), id, loop, curveIds);      // 表に入れる（保存は下のボタン）
                }
                // 直前の部品（チェック）にマウスが乗っていれば
                if (ImGui::IsItemHovered())
                {
                    ImGui::SetTooltip("%s", id.c_str());    // ID を小さな窓で見せる
                }
            }

            // 「繰り返しの設定を保存」が押されたら
            if (ImGui::Button("繰り返しの設定を保存"))
            {
                // 保存できたかどうかで、知らせる文を変える
                live2DToolMessage = live2DLoops.Save(LIVE2D_LOOP_SAVE_PATH)
                    ? std::string("保存しました：") + LIVE2D_LOOP_SAVE_PATH
                    : std::string("保存できませんでした：") + LIVE2D_LOOP_SAVE_PATH;
            }
            ImGui::SameLine();                                              // 同じ行に並べる
            ImGui::TextDisabled("（モーションごと・全会話シーン共通）");    // 薄い文字の説明
            ImGui::TreePop();                                               // 折りたためる項目を閉じる
        }

        // モデルに無いパラメータがあれば
        if (!motion.GetMissingIds().empty())
        {
            ImGui::TextColored(warnColor, "モデルに無いパラメータ（moc3 を書き出し直してください）：");     // 赤っぽい文字で知らせる
            // 無い ID を 1 つずつ
            for (const auto& id : motion.GetMissingIds())
            {
                ImGui::BulletText("%s", id.c_str());    // 頭に点を付けて表示する
            }
        }
    }

    // 再生の速さ（{ } の中だけで speed を使う）
    {
        float speed = GetRunningLive2DPose().speed;     // 今の速さ
        // スライダーを動かしたら
        if (ImGui::SliderFloat("速さ", &speed, 0.1f, 3.0f, "x%.2f"))
        {
            BeginLive2DTest();                  // テストを始める
            live2DEditPose.speed = speed;       // 編集中のポーズの速さにする
        }
    }

    // ---------- 場面に保存 ----------
    ImGui::SeparatorText("場面に保存");     // 見出し付きの区切り線
    // （{ } の中だけで lineLabel などを使う）
    {
        std::string lineLabel = "このセリフ専用（セリフ " + std::to_string(currentLine + 1) + "）";     // 1 つ目の選択肢の名前（std::to_string：数を文字列にする）
        ImGui::RadioButton(lineLabel.c_str(), &live2DSaveTarget, 0);                                    // 選ぶと live2DSaveTarget が 0 になる
        ImGui::RadioButton("感情ごと", &live2DSaveTarget, 1);                                           // 選ぶと 1 になる
        ImGui::SameLine();                                                                              // 同じ行に並べる
        ImGui::SetNextItemWidth(140.0f);                                                                // 次の部品（プルダウン）の幅
        // 感情が選ばれたら
        if (ImGui::Combo("##saveEmotion", &live2DSaveEmotion, emotionNames, EMOTION_TYPE_COUNT))
        {
            live2DSaveTarget = 1;       // 保存先を「感情ごと」にする
        }
        ImGui::RadioButton("感情なし（感情が無いセリフ・コア以外の話者）", &live2DSaveTarget, 2);       // 選ぶと 2 になる
        // 保存先のファイルを薄い文字で表示する（セリフ専用なら台本ごとのファイル、それ以外は共通のファイル）
        ImGui::TextDisabled(live2DSaveTarget == 0
            ? "保存先：この会話シーンの台本だけ（%s）"
            : "保存先：すべての会話シーンで共通（%s）",
            live2DSaveTarget == 0 ? live2DPosePath.c_str() : LIVE2D_SHARED_POSE_PATH);

        // 「保存」が押されたら
        if (ImGui::Button("保存"))
        {
            BeginLive2DTest();                                          // テストしていなければ、今のポーズをそのまま保存する
            C_Live2DPose* target = GetLive2DSaveTargetPose(true);       // 保存先のポーズ（セリフ専用が無ければ作る）
            // 保存先があれば
            if (target != nullptr)
            {
                *target = live2DEditPose;       // 編集中のポーズを、表の保存先に写す

                // セリフ専用はこの台本のファイルへ、感情ごと・感情なしはすべての会話シーンで共通のファイルへ
                const std::string savePath = (live2DSaveTarget == 0) ? live2DPosePath : std::string(LIVE2D_SHARED_POSE_PATH);       // 保存するファイル
                const bool saved = (live2DSaveTarget == 0) ? live2DPoses.SaveLines(savePath) : live2DPoses.SaveShared(savePath);    // 保存する（できたら true）
                // 保存できたら
                if (saved)
                {
                    live2DToolMessage = "保存しました：" + savePath;    // 知らせる文
                    // 保存したので会話の動きに戻し、今のセリフのポーズを選び直す
                    live2DTestMode = false;                                 // テストをやめる
                    ShowCurrentLine(false);                                 // 今のセリフを表示し直す（false：文字送りはやり直さない。ポーズは選び直す）
                    StartLive2DMotion(live2DActivePose.motion, true);       // 選び直したポーズのモーションを最初から
                }
                // できなければ
                else
                {
                    live2DToolMessage = "保存できませんでした：" + savePath;    // 知らせる文
                }
            }
        }
        ImGui::SameLine();      // 同じ行に並べる
        // 「保存先の内容を読み込む」が押されたら
        if (ImGui::Button("保存先の内容を読み込む"))
        {
            C_Live2DPose* target = GetLive2DSaveTargetPose(false);      // 保存先のポーズ（セリフ専用が無ければ作らずに nullptr）
            // あれば
            if (target != nullptr)
            {
                int keepTarget = live2DSaveTarget;                  // 選んでいる保存先を取っておく（BeginLive2DTest が保存先を変えてしまうため）
                BeginLive2DTest();                                  // テストを始める
                live2DSaveTarget = keepTarget;                      // 保存先を戻す
                live2DEditPose = *target;                           // 保存先のポーズを編集用に写す
                StartLive2DMotion(live2DEditPose.motion, true);     // そのモーションを最初から
                live2DToolMessage.clear();                          // 知らせる文を消す
            }
            // 無ければ（セリフ専用がまだ無いとき）
            else
            {
                live2DToolMessage = "このセリフ専用のポーズはまだありません";       // 知らせる文
            }
        }

        // 保存先がセリフ専用で、このセリフ専用のポーズがあれば（count：map にそのキーがいくつあるか。0 か 1）
        if (live2DSaveTarget == 0 && live2DPoses.lines.count(currentLine) > 0)
        {
            // 「このセリフ専用のポーズを消す」が押されたら
            if (ImGui::Button("このセリフ専用のポーズを消す"))
            {
                live2DPoses.lines.erase(currentLine);                                                               // 表から消す
                live2DPoses.SaveLines(live2DPosePath);                                                              // すぐにファイルにも保存する
                live2DToolMessage = "セリフ " + std::to_string(currentLine + 1) + " の専用ポーズを消しました";      // 知らせる文
                live2DTestMode = false;                                                                             // テストをやめる
                ShowCurrentLine(false);                                                                             // ポーズを選び直す（感情ごと・感情なしになる）
                StartLive2DMotion(live2DActivePose.motion, true);                                                   // そのモーションを最初から
            }
        }

        // 知らせる文があれば
        if (!live2DToolMessage.empty())
        {
            ImGui::TextWrapped("%s", live2DToolMessage.c_str());    // 幅に合わせて折り返して表示する
        }
    }

    // ---------- 割り当て一覧 ----------
    // 折りたためる項目が開いていれば（閉じているのが初め。開いているあいだは最後に TreePop を呼ぶ）
    if (ImGui::TreeNode("割り当て一覧"))
    {
        // ポーズを 1 行の文にするラムダ式（例：「Happy_Jump x1.50  調整 2 個」）
        auto poseText = [](const C_Live2DPose& pose)
        {
            std::string s = pose.motion.empty() ? "(なし)" : pose.motion;       // モーションの名前
            // 速さが 1 倍でなければ
            if (pose.speed != 1.0f)
            {
                char buf[32];                                           // 文字を入れる場所
                snprintf(buf, sizeof(buf), " x%.2f", pose.speed);       // 「 x1.50」の形にする（snprintf：書式どおりに buf へ書く。大きさを超えない）
                s += buf;                                               // 後ろに付ける
            }
            // 調整があれば
            if (!pose.adjusts.empty())
            {
                s += "  調整 " + std::to_string(pose.adjusts.size()) + " 個";       // 調整の数を付ける
            }
            return s;       // できた文
        };

        ImGui::Text("感情なし：%s", poseText(live2DPoses.neutral).c_str());     // 感情なしのポーズ
        // 感情を 1 つずつ
        for (int i = 0; i < EMOTION_TYPE_COUNT; i++)
        {
            ImGui::Text("%-10s：%s", emotionNames[i], poseText(live2DPoses.emotions[i]).c_str());       // その感情のポーズ（%-10s：10 文字分の幅で左にそろえる）
        }

        ImGui::Separator();     // 区切り線
        // セリフ専用が 1 つも無ければ
        if (live2DPoses.lines.empty())
        {
            ImGui::TextDisabled("セリフ専用のポーズはまだありません");      // 薄い文字で知らせる
        }
        int jumpTo = -1;    // 「移動」で選んだセリフ（-1 なら移動しない）
        // セリフ専用のポーズを 1 つずつ
        for (const auto& pair : live2DPoses.lines)
        {
            ImGui::PushID(pair.first);      // 行ごとに番号を付ける（同じ「移動」ボタンを区別するため）
            // 「移動」が押されたら
            if (ImGui::SmallButton("移動"))
            {
                jumpTo = pair.first;    // そのセリフへ移動する（ボタンを並べ終わってから、下でまとめて移動する）
            }
            ImGui::SameLine();                                                              // 同じ行に並べる
            ImGui::Text("セリフ %d：%s", pair.first + 1, poseText(pair.second).c_str());    // セリフの番号とポーズ
            ImGui::PopID();                                                                 // 行の番号を終わる
        }
        // 移動するセリフが選ばれていて、範囲内なら
        if (jumpTo >= 0 && jumpTo < (int)lines.size())
        {
            currentLine = jumpTo;       // そのセリフにする
            ShowCurrentLine();          // そのセリフを表示する
        }
        ImGui::TreePop();       // 折りたためる項目を閉じる
    }
}

// =====================================================================
// Live2D のパーツのタブを描く（デバッグ画面の下のパネルの「パーツ」）
// パラメータの調整 → レイヤーの表示 の順に並べる
// =====================================================================
void C_ConversationScene::DrawLive2DPartsTab()
{
    // モデルが無ければ
    if (!live2D.IsLoaded())
    {
        return;     // 何も出さない（呼ぶ側で「モデルがありません」と出す）
    }

    // ---------- パラメータの調整 ----------
    ImGui::SeparatorText("パラメータの調整");                                   // 見出し付きの区切り線
    ImGui::TextDisabled("チェックしたものだけ、モーションの上から調整する");    // 薄い文字の説明
    ImGui::TextDisabled("固定：その値にする ／ 加算：モーションの値に足す");    // 薄い文字の説明
    static bool showAllParams = false;                                          // 形の付いていないパラメータも表示するか（static：関数を抜けても値が残る）
    ImGui::Checkbox("形の付いていないパラメータも表示", &showAllParams);        // チェックで切り替える

    // （{ } の中だけで running・modeNames を使う）
    {
        const C_Live2DPose& running = GetRunningLive2DPose();       // 今動かしているポーズ
        const char* modeNames[] = { "固定", "加算" };               // プルダウンの項目（0 = 固定、1 = 加算）

        // パラメータを 1 つずつ（1 行に チェック・固定 / 加算・スライダー を並べる）
        for (int i = 0; i < live2D.GetParameterCount(); i++)
        {
            const std::string id = live2D.GetParameterId(i);                // パラメータの ID
            const C_Live2DParamAdjust* adjust = running.FindAdjust(id);     // このパラメータの調整（無ければ nullptr）
            // 形が付いておらず、すべて表示する設定でもなく、調整もしていなければ
            if (live2D.GetParameterKeyCount(i) == 0 && !showAllParams && adjust == nullptr)
            {
                continue;       // 動かしても見た目が変わらないパラメータは隠す
            }

            ImGui::PushID(i);                                   // この行の部品に番号を付ける（行ごとに同じ名前 ##on などを使っても区別できるように。PopID まで）
            const float minV = live2D.GetParameterMin(i);       // 最小値
            const float maxV = live2D.GetParameterMax(i);       // 最大値

            bool enabled = (adjust != nullptr);     // 調整しているか
            // チェックが切り替わったら（"##on"：名前を表示しないチェック）
            if (ImGui::Checkbox("##on", &enabled))
            {
                BeginLive2DTest();      // テストを始める
                // チェックを入れたなら
                if (enabled)
                {
                    // 今の見た目の値から始める
                    live2DEditPose.adjusts.push_back({ id, false, live2D.GetParameter(i) });    // 固定の調整を加える（値は今の値）
                }
                // 外したなら
                else
                {
                    live2DEditPose.RemoveAdjust(id);    // 調整を消す
                }
            }
            // チェックにマウスが乗っていれば
            if (ImGui::IsItemHovered())
            {
                ImGui::SetTooltip("%s", id.c_str());    // ID を小さな窓で見せる
            }

            ImGui::SameLine();                  // 同じ行に並べる
            ImGui::SetNextItemWidth(60.0f);     // 次の部品（プルダウン）の幅
            // 調整していれば
            if (adjust != nullptr)
            {
                int mode = adjust->additive ? 1 : 0;    // 今の種類（1 = 加算、0 = 固定）
                // プルダウンで種類が選ばれたら
                if (ImGui::Combo("##mode", &mode, modeNames, 2))
                {
                    BeginLive2DTest();                                              // テストを始める
                    C_Live2DParamAdjust* edit = live2DEditPose.FindAdjust(id);      // 編集中のポーズの調整（adjust は running のものなので、書き換えるのはこちら）
                    // 調整があって、種類が変わったなら
                    if (edit != nullptr && edit->additive != (mode == 1))
                    {
                        edit->additive = (mode == 1);                                       // 種類を変える
                        edit->value = edit->additive ? 0.0f : live2D.GetParameter(i);       // 加算なら 0（見た目が変わらない）、固定なら今の値から始める
                    }
                }
            }
            // 調整していなければ
            else
            {
                ImGui::BeginDisabled();                             // ここから EndDisabled までの部品は、薄く表示して触れなくする
                int dummy = 0;                                      // 表示するだけの値
                ImGui::Combo("##mode", &dummy, modeNames, 2);       // 触れないプルダウン（行の並びをそろえるため）
                ImGui::EndDisabled();                               // 触れなくするのを終わる
            }

            ImGui::SameLine();                  // 同じ行に並べる
            ImGui::SetNextItemWidth(170.0f);    // 次の部品（スライダー）の幅
            // 調整していれば
            if (adjust != nullptr)
            {
                float value = adjust->value;        // 調整の値
                const float range = maxV - minV;    // パラメータの幅
                // 加算なら -幅〜+幅、固定なら 最小〜最大 のスライダーにする（動かしたら changed が true）
                bool changed = adjust->additive
                    ? ImGui::SliderFloat(live2D.GetParameterName(i), &value, -range, range, "%+.2f")
                    : ImGui::SliderFloat(live2D.GetParameterName(i), &value, minV, maxV, "%.2f");
                // 動かしたら
                if (changed)
                {
                    BeginLive2DTest();                                              // テストを始める
                    C_Live2DParamAdjust* edit = live2DEditPose.FindAdjust(id);      // 編集中のポーズの調整
                    // あれば
                    if (edit != nullptr)
                    {
                        edit->value = value;    // 値を入れる
                    }
                }
            }
            // 調整していなければ
            else
            {
                // 調整していないパラメータは、今の値（モーション・まばたきの結果）を表示するだけ
                float value = live2D.GetParameter(i);                                           // 今の値
                ImGui::BeginDisabled();                                                         // 触れなくする
                ImGui::SliderFloat(live2D.GetParameterName(i), &value, minV, maxV, "%.2f");     // 表示するだけのスライダー
                ImGui::EndDisabled();                                                           // 触れなくするのを終わる
            }

            // 形が付いていないパラメータなら
            if (live2D.GetParameterKeyCount(i) == 0)
            {
                ImGui::SameLine();                  // 同じ行に並べる
                ImGui::TextDisabled("(形なし)");    // 動かしても見た目が変わらないことを知らせる
            }
            ImGui::PopID();     // この行の番号を終わる
        }

        // 調整があって、「調整をすべて外す」が押されたら
        if (!running.adjusts.empty() && ImGui::Button("調整をすべて外す"))
        {
            BeginLive2DTest();                  // テストを始める
            live2DEditPose.adjusts.clear();     // 調整を空にする
        }
    }

    // ---------- レイヤーの表示 ----------
    ImGui::SeparatorText("レイヤーの表示");                                                                     // 見出し付きの区切り線
    ImGui::TextDisabled("基本：すべての会話シーンで共通。使わないものはチェックを外して隠す");                  // 薄い文字の説明
    ImGui::TextDisabled("このポーズ：基本の表示を、このポーズのときだけ変える（場面に保存で一緒に保存）");      // 薄い文字の説明
    ImGui::TextDisabled("項目にマウスを乗せると、そのレイヤーだけが濃く表示される");                            // 薄い文字の説明
    // 3 列の表を始められたら（SizingFixedFit：列の幅を中身に合わせる、RowBg：行ごとに背景の色を変える）
    if (ImGui::BeginTable("layers", 3, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_RowBg))
    {
        ImGui::TableSetupColumn("基本");                                            // 1 列目の見出し
        ImGui::TableSetupColumn("このポーズ");                                      // 2 列目の見出し
        ImGui::TableSetupColumn("レイヤー", ImGuiTableColumnFlags_WidthStretch);    // 3 列目の見出し（残りの幅いっぱいに広げる）
        ImGui::TableHeadersRow();                                                   // 見出しの行を出す

        // パーツと、その中のメッシュ
        for (int p = 0; p < live2D.GetPartCount(); p++)
        {
            // 親のパーツがある（中のパーツ）なら
            if (live2D.GetPartParent(p) >= 0)
            {
                continue;       // 中のパーツは、親のパーツの下にまとめて出す（今のモデルは 1 段だけ）
            }
            std::string partLabel = std::string("[パーツ] ") + live2D.GetPartName(p) + "  (" + live2D.GetPartId(p) + ")";       // 「[パーツ] 表示名  (ID)」
            DrawLive2DLayerRow(partLabel.c_str(), live2D.GetPartId(p), -1, p);                                                  // パーツの行（メッシュの番号は -1）

            // メッシュを 1 枚ずつ
            for (int d = 0; d < live2D.GetDrawableCount(); d++)
            {
                // このパーツに直接入っていれば
                if (live2D.GetDrawableParentPart(d) == p)
                {
                    std::string label = std::string("　　") + live2D.GetDrawableId(d);      // 全角の空白で字下げして、パーツの中だと分かるようにする
                    DrawLive2DLayerRow(label.c_str(), live2D.GetDrawableId(d), d, -1);      // メッシュの行（パーツの番号は -1）
                }
            }
        }

        // パーツに入っていないメッシュ
        for (int d = 0; d < live2D.GetDrawableCount(); d++)
        {
            // どのパーツにも入っていなければ
            if (live2D.GetDrawableParentPart(d) < 0)
            {
                DrawLive2DLayerRow(live2D.GetDrawableId(d), live2D.GetDrawableId(d), d, -1);    // メッシュの行
            }
        }
        ImGui::EndTable();      // 表を終わる
    }
    // 「基本の表示を保存」が押されたら
    if (ImGui::Button("基本の表示を保存"))
    {
        // 保存できたかどうかで、知らせる文を変える
        live2DToolMessage = live2DLayers.Save(LIVE2D_LAYER_SAVE_PATH)
            ? std::string("保存しました：") + LIVE2D_LAYER_SAVE_PATH
            : std::string("保存できませんでした：") + LIVE2D_LAYER_SAVE_PATH;
    }
    ImGui::SameLine();                              // 同じ行に並べる
    ImGui::TextDisabled("（全会話シーン共通）");    // 薄い文字の説明
}

// =====================================================================
// ImGui：会話SEの再生速度とキャラクターのアニメーションの設定
// ｜Sprite Sheets：素材ごとの基本の速さ（1 コマの秒数）
// ｜Per Emotion  ：感情ごとの声の速さ・アニメーション・アニメーションの速度倍率
// 感情の曲線とは切り離しているため、ここで決めた値がそのまま使われる
// =====================================================================
void C_ConversationScene::DrawVoiceAnimationSection()
{
    // キャラクターがいなければ
    if (testSpeaker == nullptr)
    {
        return;     // 何も出さない
    }

    bool changed = false;                                                           // このフレームで設定を変えたか
    const std::vector<std::string> animNames = testSpeaker->GetAnimationNames();    // 登録済みのアニメーション名の一覧

    // ---------- 素材ごとの基本の速さ ----------
    ImGui::SeparatorText("スプライトシート（基本の速さ）");
    ImGui::TextDisabled("素材ごとの、1 コマの秒数");

    // アニメーションを 1 つずつ
    for (const auto& name : animNames)
    {
        ImGui::PushID(name.c_str());    // 同じ名前の部品を区別するため、アニメーション名を付ける

        float interval = testSpeaker->GetBaseInterval(name);    // 今の基本の 1 コマの秒数
        ImGui::SetNextItemWidth(160.0f);                        // 次の部品の幅
        // 秒数を動かしたら
        if (ImGui::SliderFloat("##Interval", &interval, 0.02f, 0.5f, "%.3f 秒"))
        {
            testSpeaker->SetBaseInterval(name, interval);                   // キャラクターに反映する（再生中ならすぐ速さが変わる）
            voiceAnimSettings.GetAnimationIntervals()[name] = interval;     // 保存する設定にも入れる
            changed = true;                                                 // 変えた
        }
        ImGui::SameLine();
        ImGui::Text("%s (%.1f コマ/秒)", name.c_str(), 1.0f / interval);    // 名前と、1 秒に何コマ進むか
        ImGui::SameLine();
        // 「再生」を押したら
        if (ImGui::SmallButton("再生"))
        {
            testSpeaker->ForcePlayAnimation(name, 1.0f);    // 等速ですぐに再生する
        }

        ImGui::PopID();     // PushID を戻す
    }

    // ---------- 感情ごとの設定 ----------
    ImGui::SeparatorText("感情ごと");

    // 0 = 感情なし、1 以降 = 各感情
    std::vector<const char*> settingNames = { "感情なし (NONE)" };
    // 感情を 1 つずつ
    for (int i = 0; i < EMOTION_TYPE_COUNT; i++)
    {
        settingNames.push_back(GetEmotionTypeLabels()[i]);      // 感情の表示名を加える
    }
    // 編集中の番号が範囲の外なら
    if (voiceAnimEditIndex < 0 || voiceAnimEditIndex >= (int)settingNames.size())
    {
        voiceAnimEditIndex = 0;     // 感情なしにする
    }
    ImGui::Combo("設定する感情", &voiceAnimEditIndex, settingNames.data(), (int)settingNames.size());       // 編集する設定を選ぶ

    C_VoiceAnimSetting& setting = (voiceAnimEditIndex == 0)
        ? voiceAnimSettings.GetNeutral()
        : voiceAnimSettings.Get(static_cast<EmotionType>(voiceAnimEditIndex - 1));

    // 会話SEの再生速度
    if (ImGui::SliderFloat("会話SEの速さ", &setting.voiceSpeed, 0.25f, 2.0f, "x%.2f"))
    {
        changed = true;     // 変えた
    }
    ImGui::SameLine();
    // 「声を試す」を押したら
    if (ImGui::SmallButton("声を試す"))
    {
        g_Sound.SetPlaybackSpeed(SOUND_LABEL_SE018, setting.voiceSpeed);    // 会話SEの速さを変える
        g_Sound.Play(SOUND_LABEL_SE018);                                    // 鳴らす
    }

    // 再生するアニメーション
    int animIndex = 0;                          // 選んでいるアニメーションの番号
    std::vector<const char*> animNamePtrs;      // プルダウンに出す名前の一覧
    // アニメーションを 1 つずつ
    for (int i = 0; i < (int)animNames.size(); i++)
    {
        animNamePtrs.push_back(animNames[i].c_str());       // 名前を加える
        // 設定のアニメーションと同じ名前なら
        if (animNames[i] == setting.animation)
        {
            animIndex = i;      // それを選んでいることにする
        }
    }
    // アニメーションがあって、選び直したら
    if (!animNamePtrs.empty() && ImGui::Combo("アニメーション", &animIndex, animNamePtrs.data(), (int)animNamePtrs.size()))
    {
        setting.animation = animNames[animIndex];       // アニメーション名を変える
        changed = true;                                 // 変えた
    }

    // アニメーションの速度倍率
    if (ImGui::SliderFloat("アニメーションの速さ", &setting.animSpeed, 0.1f, 3.0f, "x%.2f"))
    {
        changed = true;     // 変えた
    }
    ImGui::SameLine();
    // 「アニメーションを試す」を押したら
    if (ImGui::SmallButton("アニメーションを試す"))
    {
        testSpeaker->ForcePlayAnimation(setting.animation, setting.animSpeed);      // その速さですぐに再生する
    }

    float baseInterval = testSpeaker->GetBaseInterval(setting.animation);       // そのアニメーションの基本の 1 コマの秒数
    // 登録されているアニメーションなら（登録されていなければ 0）
    if (baseInterval > 0.0f)
    {
        ImGui::TextDisabled("結果 : %.1f コマ/秒（基本 %.3f 秒 / x%.2f）", setting.animSpeed / baseInterval, baseInterval, setting.animSpeed);      // 速度倍率 ÷ 1 コマの秒数 = 1 秒に何コマ
    }

    // 変更があれば、今のセリフにすぐ反映する
    if (changed)
    {
        isVoiceAnimDirty = true;            // 保存していない変更あり
        voiceAnimSaveMessage.clear();       // 前の保存結果を消す
        ShowCurrentLine(false);             // 演出を切り替える（タイプライター演出はやり直さない）
    }

    // 保存
    if (ImGui::Button("声とアニメーションを保存"))
    {
        // 基本の速さは、ファイルで指定されていない素材も含めて全部書き出す
        for (const auto& name : animNames)
        {
            voiceAnimSettings.GetAnimationIntervals()[name] = testSpeaker->GetBaseInterval(name);
        }

        // 保存できたら
        if (voiceAnimSettings.SaveToFile("save/voice_animation.txt"))
        {
            isVoiceAnimDirty = false;                                       // 保存していない変更は無し
            voiceAnimSaveMessage = "Saved (save/voice_animation.txt)";      // 保存結果
        }
        // 保存できなかったら
        else
        {
            voiceAnimSaveMessage = "Save failed";       // 失敗を知らせる
        }
    }

    // 保存していない変更があれば
    if (isVoiceAnimDirty)
    {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "（保存していない変更あり）");       // オレンジ色で知らせる
    }
    // 保存結果のメッセージがあれば
    else if (!voiceAnimSaveMessage.empty())
    {
        ImGui::SameLine();
        ImGui::Text("%s", voiceAnimSaveMessage.c_str());    // 保存結果
    }
}

// =====================================================================
// ImGui：グラフの凡例
// 色のプルダウンで選んだ線・点の説明を、補足として下に表示する
// =====================================================================
void C_ConversationScene::DrawGraphLegendSection()
{
    int itemCount = 0;                                                          // 凡例の項目数（下で入る）
    const C_GraphLegendItem* items = GetPersonalityGraphLegend(itemCount);      // 凡例の一覧

    // 選んでいる番号が範囲の外なら
    if (selectedLegendIndex < 0 || selectedLegendIndex >= itemCount)
    {
        selectedLegendIndex = 0;    // 最初の項目にする
    }

    const C_GraphLegendItem& selected = items[selectedLegendIndex];                                             // 選んでいる項目
    const ImGuiColorEditFlags swatchFlags = ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoDragDrop;     // 色見本は、説明の吹き出しもドラッグも出さない

    // 色のプルダウン（各項目の左に色見本を表示する）
    ImGui::ColorButton("##LegendSelectedColor", ImGui::ColorConvertU32ToFloat4(selected.color), swatchFlags, ImVec2(18, 18));
    ImGui::SameLine();
    // プルダウンが開いていれば
    if (ImGui::BeginCombo("色", selected.name))
    {
        // 項目を 1 つずつ
        for (int i = 0; i < itemCount; i++)
        {
            ImGui::PushID(i);                                                                                                       // 同じ名前の部品を区別するため、番号を付ける
            ImGui::ColorButton("##LegendColor", ImGui::ColorConvertU32ToFloat4(items[i].color), swatchFlags, ImVec2(14, 14));       // 色見本
            ImGui::SameLine();
            // その項目を選んだら
            if (ImGui::Selectable(items[i].name, i == selectedLegendIndex))
            {
                selectedLegendIndex = i;    // 選ぶ
            }
            ImGui::PopID();     // PushID を戻す
        }
        ImGui::EndCombo();      // プルダウンを閉じる
    }

    // 選んだ色の説明（補足）
    ImGui::Spacing();
    ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(selected.color), "%s", selected.name);    // その色で名前を出す
    ImGui::TextWrapped("%s", selected.description);                                             // 説明（ウィンドウの幅で折り返す）
}

// =====================================================================
// ImGui：感情の曲線エディタ（話者 × 感情の種類ごとに 1 本）
// 横軸：セリフに設定した程度（0 = つらい出来事 〜 1 = うれしい出来事）
// 縦軸：気分（0 〜 1）
// セリフの感情の種類に合わせて曲線を選び、セリフの程度の位置の値を気分として使う
// =====================================================================
void C_ConversationScene::DrawPersonalityCurveSection()
{
    static const char* speakerNames[] = { "CORE", "PLAYER" };                           // 曲線の設定に使う名前
    static const char* speakerLabels[] = { "コア (CORE)", "プレイヤー (PLAYER)" };      // ツールに表示する名前

    // 編集する話者を選ぶ（切り替えたらドラッグを解除する）
    if (ImGui::Combo("話者", &curveSpeakerIndex, speakerLabels, IM_ARRAYSIZE(speakerLabels)))
    {
        draggingPointIndex = -1;    // ドラッグをやめる
    }

    // 編集する感情を選ぶ
    if (curveTargetIndex < 0 || curveTargetIndex >= EMOTION_TYPE_COUNT)
    {
        curveTargetIndex = 0;       // 範囲の外なら最初の感情にする
    }
    // 感情を選び直したら（##Curve：表示は「感情」のまま、ほかの「感情」と区別する）
    if (ImGui::Combo("感情##Curve", &curveTargetIndex, GetEmotionTypeLabels(), EMOTION_TYPE_COUNT))
    {
        draggingPointIndex = -1;    // ドラッグをやめる
    }

    // 選択中のセリフの話者・感情の曲線に切り替える
    if (currentLine >= 0 && currentLine < (int)lines.size() && lines[currentLine].hasEmotion)
    {
        // 「今のセリフの曲線を編集」を押したら
        if (ImGui::SmallButton("今のセリフの曲線を編集"))
        {
            const C_DialogueLine& current = lines[currentLine];     // 今のセリフ（台本に書かれた感情）
            // 話者を 1 人ずつ
            for (int i = 0; i < IM_ARRAYSIZE(speakerNames); i++)
            {
                // 今のセリフの話者なら
                if (GetSpeakerName(current) == speakerNames[i])
                {
                    curveSpeakerIndex = i;      // その話者にする
                }
            }
            curveTargetIndex = static_cast<int>(current.emotion.emotion);       // 主な感情にする
            draggingPointIndex = -1;                                            // ドラッグをやめる
        }
    }

    const std::string speakerName = speakerNames[curveSpeakerIndex];                    // 編集中の話者名
    const EmotionType targetEmotion = static_cast<EmotionType>(curveTargetIndex);       // 編集中の感情
    C_EmotionCurve& curve = personality.GetCurve(speakerName, targetEmotion);           // 編集する曲線（無ければ y = x で作られる）

    bool curveChanged = false;      // このフレームで曲線を変えたか

    // ---------- グラフの描画領域 ----------
    const ImVec2 canvasSize(320.0f, 220.0f);                                                                                    // グラフの大きさ（ピクセル）
    const ImVec2 origin = ImGui::GetCursorScreenPos();                                                                          // グラフの左上の画面座標
    ImGui::InvisibleButton("CurveCanvas", canvasSize, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);    // 見えないボタンでグラフの場所を取り、クリックを受け取る
    const bool canvasHovered = ImGui::IsItemHovered();                                                                          // マウスがグラフの上にあるか

    ImDrawList* drawList = ImGui::GetWindowDrawList();      // このウィンドウに線や点を描く道具

    // 曲線の座標(0〜1) → 画面座標（y は上が 1 なので、1 - y で上下を逆にする）
    auto toScreen = [&](float x, float y)
    {
        return ImVec2(origin.x + x * canvasSize.x, origin.y + (1.0f - y) * canvasSize.y);
    };

    // 背景と目盛り
    drawList->AddRectFilled(origin, ImVec2(origin.x + canvasSize.x, origin.y + canvasSize.y), GraphColor::BACKGROUND);
    // 0.25 刻みの目盛りを 3 本ずつ
    for (int i = 1; i < 4; i++)
    {
        float t = i * 0.25f;                                                            // 0.25 / 0.5 / 0.75
        drawList->AddLine(toScreen(t, 0.0f), toScreen(t, 1.0f), GraphColor::GRID);      // 縦の線
        drawList->AddLine(toScreen(0.0f, t), toScreen(1.0f, t), GraphColor::GRID);      // 横の線
    }

    // 基準となる直線 y = x（セリフの程度がそのまま気分になる）
    drawList->AddLine(toScreen(0.0f, 0.0f), toScreen(1.0f, 1.0f), GraphColor::BASELINE);

    // 平均値の横線
    float average = curve.GetAverage();
    drawList->AddLine(toScreen(0.0f, average), toScreen(1.0f, average), GraphColor::AVERAGE);

    // 感情の曲線
    const int lineSamples = 100;                            // 100 本の短い線でつなぐ
    ImVec2 prev = toScreen(0.0f, curve.Evaluate(0.0f));     // 1 つ前の点
    // 左から右へ
    for (int i = 1; i <= lineSamples; i++)
    {
        float x = (float)i / (float)lineSamples;                    // 横の位置（0～1）
        ImVec2 next = toScreen(x, curve.Evaluate(x));               // 次の点
        drawList->AddLine(prev, next, GraphColor::CURVE, 2.0f);     // 太さ 2 の線で結ぶ
        prev = next;                                                // 次の線の始まりにする
    }

    // 現在のセリフが同じ話者で、混ぜている感情の中に編集中の感情があれば、セリフの程度(x)とこの曲線の気分(y)を表示する
    if (currentLine >= 0 && currentLine < (int)lines.size())
    {
        const C_DialogueLine current = MakeEffectiveLine(currentLine);      // 前のセリフからの余韻を足した実際の感情
        // 感情があって、同じ話者で、編集中の感情が入っていれば
        if (current.hasEmotion && GetSpeakerName(current) == speakerName && current.mix.Contains(targetEmotion))
        {
            // 編集中の感情の程度（余韻の場合は、前のセリフから持ち越した程度）
            CharaEmotions single = { targetEmotion, current.mix.value };
            // 感情を 1 つずつ
            for (int i = 0; i < (int)current.mix.parts.size(); i++)
            {
                // 編集中の感情なら
                if (current.mix.parts[i].type == targetEmotion)
                {
                    single.intensity = current.mix.PartValue(i);    // その感情の程度
                }
            }
            float input = single.intensity;                                                                 // 横の位置（セリフの程度）
            float mood = personality.ToMood(speakerName, single);                                           // 縦の位置（気分）
            drawList->AddLine(toScreen(input, 0.0f), toScreen(input, mood), GraphColor::CURRENT_LINE);      // 下から曲線までの縦の線
            drawList->AddLine(toScreen(0.0f, mood), toScreen(input, mood), GraphColor::CURRENT_LINE);       // 左から曲線までの横の線
            drawList->AddCircleFilled(toScreen(input, mood), 4.0f, GraphColor::CURRENT_LINE);               // 曲線の上の点
        }
    }

    // ---------- 中間地点の操作 ----------
    const ImVec2 mouse = ImGui::GetIO().MousePos;       // マウスの画面座標
    const auto& points = curve.GetPoints();             // 中間地点の一覧

    // マウスが重なっている中間地点を探す
    int hoverIndex = -1;
    // 中間地点を 1 つずつ
    for (int i = 0; i < (int)points.size(); i++)
    {
        ImVec2 p = toScreen(points[i].x, points[i].y);      // その点の画面座標
        float dx = mouse.x - p.x;                           // 横の距離
        float dy = mouse.y - p.y;                           // 縦の距離
        // マウスとの距離が 8 ピクセル以内なら（2 乗どうしで比べると √ がいらない）
        if (dx * dx + dy * dy <= 8.0f * 8.0f)
        {
            hoverIndex = i;     // その点
            break;              // 探すのをやめる
        }
    }

    // マウス位置を曲線の座標(0〜1)に変換
    float mouseX = std::clamp((mouse.x - origin.x) / canvasSize.x, 0.0f, 1.0f);
    float mouseY = std::clamp(1.0f - (mouse.y - origin.y) / canvasSize.y, 0.0f, 1.0f);

    // マウスがグラフの上にあれば
    if (canvasHovered)
    {
        // 何もない場所をダブルクリック：中間地点を追加
        if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && hoverIndex < 0)
        {
            draggingPointIndex = curve.AddPoint(mouseX, mouseY);    // 追加して、そのままドラッグする
            curveChanged = true;                                    // 変えた
        }
        // 中間地点を左クリック：ドラッグ開始
        else if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && hoverIndex >= 0)
        {
            draggingPointIndex = hoverIndex;    // その点をドラッグする
        }

        // 中間地点を右クリック：削除（両端は削除できない）
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Right) && hoverIndex >= 0)
        {
            curve.RemovePoint(hoverIndex);      // 消す
            draggingPointIndex = -1;            // ドラッグをやめる
            curveChanged = true;                // 変えた
        }
    }

    // ドラッグ中は中間地点をマウスに合わせて動かす
    if (draggingPointIndex >= 0)
    {
        // 左ボタンを押しているあいだ
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
        {
            curve.MovePoint(draggingPointIndex, mouseX, mouseY);    // マウスの位置へ動かす（両端は縦だけ）
            curveChanged = true;                                    // 変えた
        }
        // 離したら
        else
        {
            draggingPointIndex = -1;    // ドラッグをやめる
        }
    }

    // 中間地点を描画（ドラッグ中・マウスが重なっている点は明るくする）
    for (int i = 0; i < (int)points.size(); i++)
    {
        bool highlight = (i == draggingPointIndex || i == hoverIndex);      // 明るくする点か
        drawList->AddCircleFilled(toScreen(points[i].x, points[i].y), highlight ? 6.0f : 4.5f,
            highlight ? GraphColor::POINT_ACTIVE : GraphColor::POINT);
    }

    // ---------- 情報表示 ----------
    ImGui::Text("%s / %s  気分の平均 : %.2f", speakerName.c_str(), GetEmotionTypeLabels()[curveTargetIndex], average);

    // 曲線の最低値〜最大値（表情テクスチャと感情エフェクトは、この範囲を 0 〜 1 に広げて選ぶ）
    float rangeMin, rangeMax;
    personality.GetMoodRange(speakerName, targetEmotion, rangeMin, rangeMax);       // 最低値と最大値
    ImGui::Text("範囲 : %.2f 〜 %.2f（表情・エフェクトはこの範囲を 0〜1 として使う）", rangeMin, rangeMax);
    ImGui::TextDisabled("横：セリフの程度（つらい 〜 うれしい出来事）  縦：気分");
    ImGui::TextDisabled("ダブルクリック：点を追加 ／ ドラッグ：動かす ／ 右クリック：消す");

    // 曲線の中の好きな地点で、気分と効果の強さを確認する
    static float probeValue = 0.4f;                                                         // static：関数を抜けても値が残る（次のフレームも同じ位置）
    ImGui::SliderFloat("試しに見る位置", &probeValue, 0.0f, 1.0f, "%.2f");                  // 見る位置を選ぶ
    float probeMood = curve.Evaluate(probeValue);                                           // その位置の気分
    float probeEffect = IsPositiveEmotion(targetEmotion) ? probeMood : 1.0f - probeMood;    // 効果の強さ
    ImGui::Text("気分 %.2f -> %s の効果の強さ %.2f（%s）", probeMood, GetEmotionTypeLabels()[curveTargetIndex], probeEffect,
        IsPositiveEmotion(targetEmotion) ? "前向き：気分そのまま" : "後ろ向き：1 - 気分");
    drawList->AddCircle(toScreen(probeValue, probeMood), 6.0f, GraphColor::PROBE, 0, 1.5f);     // グラフにその位置の円を描く

    // ---------- プリセット ----------
    if (ImGui::Button("明るい"))
    {
        // 0.4 の時点でかなり高い：少しうれしい出来事で大きく喜び、相当つらい出来事でないと落ち込まない
        curve.SetPoints({ { 0.0f, 0.0f }, { 0.2f, 0.55f }, { 0.4f, 0.9f }, { 0.5f, 1.0f }, { 1.0f, 1.0f } });
        curveChanged = true;    // 変えた
    }
    ImGui::SameLine();
    // 「ふつう」を押したら
    if (ImGui::Button("ふつう"))
    {
        curve.Reset();          // 直線 y = x に戻す
        curveChanged = true;    // 変えた
    }
    ImGui::SameLine();
    // 「落ち着き」を押したら
    if (ImGui::Button("落ち着き"))
    {
        // 真ん中に寄せる：大きく喜びも落ち込みもしない
        curve.SetPoints({ { 0.0f, 0.25f }, { 0.5f, 0.5f }, { 1.0f, 0.75f } });
        curveChanged = true;    // 変えた
    }
    ImGui::SameLine();
    // 「暗い」を押したら
    if (ImGui::Button("暗い"))
    {
        // 全体的に低い：落ち込みやすく、かなりうれしい出来事でないと喜ばない
        curve.SetPoints({ { 0.0f, 0.0f }, { 0.5f, 0.1f }, { 0.8f, 0.4f }, { 1.0f, 0.7f } });
        curveChanged = true;    // 変えた
    }

    // 変更があればすぐにメッセージウィンドウへ反映する
    if (curveChanged)
    {
        isCurveDirty = true;            // 保存していない変更あり
        curveSaveMessage.clear();       // 前の保存結果を消す
        ShowCurrentLine(false);         // 演出を切り替える（タイプライター演出はやり直さない）
    }

    // 全キャラクターの曲線をファイルへ保存する
    if (ImGui::Button("曲線を保存"))
    {
        // 保存できたら
        if (personality.SaveToFile("save/emotion_curves.txt"))
        {
            isCurveDirty = false;                                       // 保存していない変更は無し
            curveSaveMessage = "Saved (save/emotion_curves.txt)";       // 保存結果
        }
        // 保存できなかったら
        else
        {
            curveSaveMessage = "Save failed";       // 失敗を知らせる
        }
    }

    // 保存していない変更があれば
    if (isCurveDirty)
    {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "（保存していない変更あり）");       // オレンジ色で知らせる
    }
    // 保存結果のメッセージがあれば
    else if (!curveSaveMessage.empty())
    {
        ImGui::SameLine();
        ImGui::Text("%s", curveSaveMessage.c_str());    // 保存結果
    }
}

// =====================================================================
// セリフ全体の感情（自動）を、文字全体の動き・声・アニメーションに反映し、
// そのセリフで使う文字色を返す（返した色は BuildRichLines で 1 文字ごとの色の元になる）
//
// 処理の流れ
//   1. 感情が無ければ、動きを止めて通常の色・「感情なし」の声とアニメーションにする
//   2. 感情ごとに、話者の感情の曲線を通した効果の強さから色と動きを求め、割合で混ぜる
//      （色は割合で混ぜ、動きは震える・波打つ・フェードを割合を掛けて足し合わせる）
//   3. 声の速さは感情ごとの速さを割合で平均し、アニメーションは主な感情（一番割合が大きい感情）で決める
//      主な感情の効果の強さが EMOTION_ANIMATION_THRESHOLD 未満なら、アニメーションは「感情なし」にする
// =====================================================================
void C_ConversationScene::ApplyLineEmotion(const C_DialogueLine& line, float& outR, float& outG, float& outB)
{
    // ---------- 1. 感情が設定されていない場合は動きを止め、通常の文字色と「感情なし」の声・アニメーションにする ----------
    if (!line.hasEmotion)
    {
        m_mesWin->GetTextMoves().Stop();                                    // 文字全体の動きを止める
        outR = previewColor[0];                                             // 通常の文字色（赤）
        outG = previewColor[1];                                             // 緑
        outB = previewColor[2];                                             // 青
        ApplyVoiceAndAnimation(line, voiceAnimSettings.GetNeutral());       // 感情なしの声とアニメーション
        return;                                                             // 終わり
    }

    const std::string speaker = GetSpeakerName(line);       // 話者名（曲線を選ぶのに使う）

    // ---------- 2. 感情ごとの色と動きを、割合で混ぜる ----------
    // （各感情：セリフの程度 → その感情の曲線から読み取った気分 → 効果の強さ → 色と動き）
    C_BlendedExpression blended = BlendExpression(line.mix, speaker, personality, emotionTable);
    ApplyBlendedMotion(m_mesWin->GetTextMoves(), blended);      // 混ぜた動きを文字全体の動きにする

    outR = blended.colorR;      // 混ぜた文字色（赤）
    outG = blended.colorG;      // 緑
    outB = blended.colorB;      // 青

    // ---------- 3. 声とアニメーションを切り替える ----------
    // 声・アニメーションは、デバッグ画面で設定した感情ごとの値をそのまま使う（感情の曲線による速度の変化はさせない）
    // 声の速さ：感情ごとの速さを割合で平均する（効果が弱く表に出ない感情は「感情なし」の速さとして数える）
    // アニメーション：1 つしか再生できないので、主な感情で決める（効果が弱ければ「感情なし」）
    C_VoiceAnimSetting setting = voiceAnimSettings.GetNeutral();
    // 主な感情の効果の強さが、しきい値以上なら
    if (personality.ToEffectIntensity(speaker, line.emotion) >= EMOTION_ANIMATION_THRESHOLD)
    {
        setting = voiceAnimSettings.Get(line.emotion.emotion);      // 主な感情の設定にする
    }
    setting.voiceSpeed = BlendVoiceSpeed(line.mix, speaker, personality, voiceAnimSettings, EMOTION_ANIMATION_THRESHOLD);       // 声の速さだけは、割合で平均したものにする

    ApplyVoiceAndAnimation(line, setting);      // 声とアニメーションを切り替える
}

// =====================================================================
// 感情に合わせて、会話SEの再生速度とキャラクターのアニメーションを変える
// キャラクター（スライム）のアニメーションはコアのセリフのときだけ変え、
// それ以外の話者のセリフでは「感情なし」のアニメーションに戻す
// =====================================================================
void C_ConversationScene::ApplyVoiceAndAnimation(const C_DialogueLine& line, const C_VoiceAnimSetting& setting)
{
    currentVoiceSpeed = setting.voiceSpeed;                             // 今の声の速さ（文字送りで鳴らすときに使う）
    g_Sound.SetPlaybackSpeed(SOUND_LABEL_SE018, setting.voiceSpeed);    // 会話SEの速さを変える

    // キャラクターがいなければ
    if (testSpeaker == nullptr)
    {
        return;     // アニメーションは変えない
    }

    const C_VoiceAnimSetting& animSetting = (GetSpeakerName(line) == "CORE") ? setting : voiceAnimSettings.GetNeutral();    // コアならこの設定、ほかの話者なら感情なし
    testSpeaker->PlayAnimation(animSetting.animation, animSetting.animSpeed);                                               // アニメーションを再生する（同じなら速さだけ変わる）
}

// =====================================================================
// 会話が終わったあとの行き先（初期状態はセレクトシーン）
// 会話シーンを使う側で書き換えられる（virtual）
// =====================================================================
void C_ConversationScene::OnConversationEnd()
{
    g_SceneManager.ChangeScene(new C_SelectScene);      // シーンを切り替える
}

// =====================================================================
// 会話を始める
// 開始トランジションがある場合は、明るくなりきってから呼ぶ
// （それまではウィンドウ・話者アイコン・セリフを出さず、背景とキャラクターだけを見せる）
// =====================================================================
void C_ConversationScene::StartTalking()
{
    phase = ConversationPhase::Talking;     // 会話中にする
    m_mesWin->SetDisplay(true);             // メッセージウィンドウを表示する
    ShowCurrentLine();                      // 1 つ目のセリフを表示し、感情に合わせた演出を始める
}

// =====================================================================
// 会話を終える
// 終了トランジションがある場合は、暗くしていき、暗くなりきったら Update から OnConversationEnd を呼ぶ
// =====================================================================
void C_ConversationScene::EndConversation()
{
    // 会話SEが鳴り続けないように止める
    g_Sound.Stop(SOUND_LABEL_SE018);

    // 終了トランジションを入れるなら
    if (config.useTransitionOut)
    {
        phase = ConversationPhase::TransitionOut;           // 終了トランジション中にする
        transition.StartFadeOut(config.transitionTime);     // 暗くしていく
        return;                                             // 行き先へは、暗くなりきってから
    }

    OnConversationEnd();    // すぐに行き先へ
}

// =====================================================================
// 現在のセリフ（lines[currentLine]）を画面に反映する
// セリフの感情に合わせた演出は、すべてここからまとめて切り替える
//
// 感情は、セリフに書かれた感情に前のセリフからの余韻を足した「実際の感情」（MakeEffectiveLine）を使う
//
// 処理の流れ
//   1. 話者アイコンとメッセージウィンドウを表示する
//   2. 感情に合わせて、表情・感情エフェクト・カメラのぶれを切り替える
//   3. 感情に合わせて、文字全体の色・動き・声・アニメーションを決める
//   4. 範囲の装飾も含めた 1 文字ごとの見た目を作り、メッセージウィンドウに渡す
//   5. 新しいセリフなら、選択範囲を解除してタイプライター演出を最初から始める
//
// restartTypewriter
//   true ：新しいセリフを表示する（Enter で進んだとき、Prev / Next ボタンなど）
//   false：同じセリフのまま見た目だけ作り直す（デバッグ画面で値を変えたとき）
//          文字送り・会話SE・カメラのぶれは、やり直さない
// =====================================================================
void C_ConversationScene::ShowCurrentLine(bool restartTypewriter)
{
    // セリフの番号が範囲内のときだけ表示する（範囲外なら何もしない）
    if (currentLine >= 0 && currentLine < (int)lines.size())
    {
        const C_DialogueLine& current = lines[currentLine];     // 表示するセリフ

        // 演出に使うセリフ：セリフに書かれた感情に、前のセリフからの感情の余韻を足した「実際の感情」に置き換えたもの
        // （感情の余韻をオフにしている場合は、セリフに書かれた感情のまま）
        const C_DialogueLine effective = MakeEffectiveLine(currentLine);

        // ---------- 1. 話者アイコンとメッセージウィンドウを表示する ----------
        m_mesWin->SetSpeaker(current.speaker);      // 話者のアイコンにする
        m_mesWin->SetDisplay(true);                 // メッセージウィンドウを表示する

        // ---------- 2. 感情に合わせて、表情・感情エフェクト・カメラのぶれを切り替える ----------
        // 気分に合わせて話者アイコンの表情を切り替える
        UpdateSpeakerFace(effective);

        // 感情の種類と程度に合わせてキャラクターのエフェクトを切り替える（新しいセリフなら最初から出し直す）
        UpdateEmotionEffect(effective, restartTypewriter);

        // 感情（とセリフ専用の設定）に合わせて、Live2D のキャラクターの動きを切り替える
        ApplyLive2DPoseForLine(effective, restartTypewriter);       // ポーズを選び直す（新しいセリフなら 1 回だけの部分も最初から。デバッグ画面で値を変えただけなら続きから）

        // 新しいセリフを表示したときだけ、感情の程度に合わせてカメラをぶらす
        // （デバッグ画面で値を変えるたびにぶれがやり直されないようにする）
        if (restartTypewriter)
        {
            UpdateCameraShake(effective);
        }

        // ---------- 3. 感情に合わせて、文字全体の色・動き・声・アニメーションを決める ----------
        // 文字全体の動きはメッセージウィンドウに直接設定され、文字色はここで受け取る
        float textR, textG, textB;
        ApplyLineEmotion(effective, textR, textG, textB);

        // ---------- 4. 1 文字ごとの見た目を作り、メッセージウィンドウに渡す ----------
        // セリフの文字と、そのセリフの範囲の装飾（色・大きさ・感情）から 1 文字ごとの情報を作る
        std::vector<std::vector<C_TextChar>> richLines = BuildRichLines(effective, textR, textG, textB);

        m_mesWin->SetDialogueRichLines(richLines);      // 1 枚の文字の画像にする

        // ---------- 5. 新しいセリフなら、選択範囲を解除してタイプライター演出を最初から始める ----------
        if (restartTypewriter)
        {
            // 別のセリフに切り替わったので、なぞった範囲の選択を解除する
            selectStartCharIndex = -1;
            selectEndCharIndex = -1;
            isSelectingText = false;

            // タイプライター演出を最初からやり直す
            // 0文字表示の状態から始めることで、切り替わった瞬間に全文が見えないようにする
            typewriterTimer = 0.0f;
            typewriterCharInLine = 0;
            typewriterLineIndex = 0;
            isTypewriterFinished = false;
            talkSeCharCounter = 0;                                                                  // 最初の一文字目で会話SEが鳴るようにする
            m_mesWin->SetDialogueVisibleCharCount(typewriterLineIndex, typewriterCharInLine);       // 0 行目の 0 文字目まで（何も見えない）
        }

        // デバッグ用のプレビュー文字にも同じ見た目を渡す（複数行に対応）
        if (previewText != nullptr)
        {
            previewText->SetRichTextLines(richLines);
        }
    }
}

// =====================================================================
// タイプライター演出を一文字ずつ進める
// 行の最後まで表示したら次の行へ、全行表示したら終了
// =====================================================================
void C_ConversationScene::UpdateTypewriter()
{
    // もしすでに全文表示済みの場合は何もしない
    if (isTypewriterFinished || m_mesWin == nullptr)
    {
        return;
    }

    // 「終わるまで待つ」感情エフェクトが再生中なら、文字を出し始めずに待つ（Enter で全文表示にすれば待たずに進める）
    if (emotionEffect.IsWaiting())
    {
        return;
    }

    typewriterTimer += C_GameTime::TextDelta( );    // 文字送り用の 1 フレームの時間を足す

    // 一文字分の時間がまだ経っていなければ終了
    if (typewriterTimer < typewriterInterval)
    {
        return;
    }

    typewriterTimer = 0.0f;     // 次の 1 文字の時間を 0 から数える

    int lineCount = m_mesWin->GetDialogueLineCount();       // セリフの行数

    // 今の行をすべて表示し終えている場合は、文字が残っている次の行へ進む
    while (typewriterLineIndex < lineCount &&
        typewriterCharInLine >= m_mesWin->GetDialogueCharCountInLine(typewriterLineIndex))
    {
        typewriterLineIndex++;          // 次の行へ
        typewriterCharInLine = 0;       // その行の 0 文字目から
    }

    // もし全行を表示し終えた場合
    if (typewriterLineIndex >= lineCount)
    {
        FinishTypewriter();     // 全文表示にする
        return;                 // 終わり
    }

    // 一文字進めて反映する
    typewriterCharInLine++;
    m_mesWin->SetDialogueVisibleCharCount(typewriterLineIndex, typewriterCharInLine);

    // 表示速度に合わせて会話SEを鳴らす
    // talkSeCharInterval 文字ごとに頭から再生し直すことで、喋っているような区切りを出す
    if (talkSeCharInterval <= 1 || talkSeCharCounter % talkSeCharInterval == 0)
    {
        // デバッグ画面の試聴で速度が変わっていても、今のセリフの速度で鳴らす
        g_Sound.SetPlaybackSpeed(SOUND_LABEL_SE018, currentVoiceSpeed);
        g_Sound.Play(SOUND_LABEL_SE018);    // SE:会話を流す
    }
    talkSeCharCounter++;    // 鳴らしてからの文字数を数える
}

// =====================================================================
// タイプライター演出を飛ばして全文を表示する
// =====================================================================
void C_ConversationScene::FinishTypewriter()
{
    isTypewriterFinished = true;    // 全文を表示し終えた

    g_Sound.Stop(SOUND_LABEL_SE018);    // セリフの最後まで表示したので会話SEを止める

    // メッセージウィンドウがあれば
    if (m_mesWin != nullptr)
    {
        m_mesWin->SetDialogueVisibleCharCount(-1, -1);      // -1 で表示制限なし（全文表示）
    }
}

// =====================================================================
// セリフの文字と範囲の装飾から、1 文字ごとの見た目・動きの情報を作る
//
// 自動：セリフ全体の感情による色（baseR, baseG, baseB）と動き（メッセージウィンドウ全体の動き）
// 手動：範囲の装飾（Range Edit）で付けた色・揺れ・感情・大きさ
// 　　　範囲の感情の程度は、話者の感情の曲線を通した効果の強さを使う
// 　　　色・揺れを直接指定した場合は、範囲の感情の色・揺れより指定したものを優先する
//
// 手動と自動の優先度
// ｜範囲の設定が無い文字　　　　　　：自動だけ
// ｜範囲の設定がある文字（基本）　　：手動と自動を足して平均した値（両方が設定している項目だけ）
// 　　色　：手動の色と、セリフ全体の感情の色の平均（セリフに感情が無ければ手動の色のまま）
// 　　動き：手動の動きと、セリフ全体の動きを半分ずつ（どちらかしか無ければその動きのまま）
// ｜範囲でリセットした文字　　　　　：手動だけ（自動の色・動きは使わない）
// 大きさは手動でしか変えないため、指定した値をそのまま使う
// =====================================================================
std::vector<std::vector<C_TextChar>> C_ConversationScene::BuildRichLines(const C_DialogueLine& line, float baseR, float baseG, float baseB)
{
    std::vector<std::vector<C_TextChar>> richLines;             // 行ごとの、1 文字ごとの情報（返す値）
    const std::string speakerName = GetSpeakerName(line);       // 話者名（曲線を選ぶのに使う）

    // セリフ全体の感情（自動）が、色・動きを決めているか
    bool autoHasColor = line.hasEmotion;
    bool autoHasMotion = false;
    // セリフに感情があれば
    if (line.hasEmotion)
    {
        // 割合で混ぜた動きに、どれか 1 つでも強さがあれば「自動の動きあり」
        autoHasMotion = BlendExpression(line.mix, speakerName, personality, emotionTable).HasMotion();
    }

    int globalIndex = 0;    // [br] を除いた文字の通し番号

    // [br] で区切った行を 1 行ずつ
    for (const auto& lineText : SplitByBrTag(line.text))
    {
        std::vector<C_TextChar> richChars;      // この行の文字

        // この行の文字を 1 つずつ
        for (wchar_t ch : Utf8ToWideChars(lineText))
        {
            C_TextChar tc(ch, baseR, baseG, baseB, previewFontsize);    // まずは自動の色と、通常の大きさ

            // この文字を含む範囲の装飾を探す
            for (const auto& deco : line.decorations)
            {
                // この文字が範囲の外なら
                if (globalIndex < deco.startIndex || globalIndex > deco.EndIndex())
                {
                    continue;       // 次の装飾へ
                }

                // ---------- 手動の色と動き ----------
                bool manualHasColor = false;
                float manualR = 0.0f, manualG = 0.0f, manualB = 0.0f;
                bool manualHasMotion = false;

                // 範囲に感情を付けていれば
                if (deco.hasEmotion)
                {
                    CharaEmotions expressed = deco.emotion;                                             // 範囲の感情
                    expressed.intensity = personality.ToEffectIntensity(speakerName, deco.emotion);     // 程度を、曲線を通した効果の強さに置き換える
                    EmotionExpressionPreset expr = emotionTable.Resolve(expressed);                     // その感情の色と動き

                    manualHasColor = true;      // 手動の色あり
                    manualR = expr.colorR;      // 感情の色（赤）
                    manualG = expr.colorG;      // 緑
                    manualB = expr.colorB;      // 青

                    tc.motion = static_cast<int>(expr.motion);              // 動きの種類（MotionType と同じ番号）
                    tc.motionStrength = expr.baseStrength;                  // 強さ
                    tc.motionSpeed = expr.baseSpeed;                        // 速さ
                    manualHasMotion = (expr.motion != MotionType::NONE);    // 動きがあるか
                }

                // 直接指定した揺れは、範囲の感情の揺れより優先する
                if (deco.hasMotion)
                {
                    tc.motion = deco.motionType;                    // 揺れの種類
                    tc.motionStrength = deco.motionStrength;        // 強さ
                    tc.motionSpeed = deco.motionSpeed;              // 速さ
                    manualHasMotion = (deco.motionType != 0);       // 動きがあるか
                }

                // 指定した色は、範囲の感情の色より優先する
                if (deco.hasColor)
                {
                    manualHasColor = true;      // 手動の色あり
                    manualR = deco.colorR;      // 指定した色（赤）
                    manualG = deco.colorG;      // 緑
                    manualB = deco.colorB;      // 青
                }

                // ---------- 色：手動と自動の優先度 ----------
                if (manualHasColor)
                {
                    // リセットしていなくて、自動の色もあれば
                    if (!deco.resetAuto && autoHasColor)
                    {
                        // 足して平均する
                        tc.colorR = (manualR + baseR) * 0.5f;
                        tc.colorG = (manualG + baseG) * 0.5f;
                        tc.colorB = (manualB + baseB) * 0.5f;
                    }
                    // それ以外なら
                    else
                    {
                        // リセットした、またはセリフに感情が無い：手動の色だけ
                        tc.colorR = manualR;
                        tc.colorG = manualG;
                        tc.colorB = manualB;
                    }
                }
                // 手動の色が無く、リセットしていれば
                else if (deco.resetAuto)
                {
                    // 手動の色が無いままリセットした：自動の感情の色を使わず、通常の文字色にする
                    tc.colorR = previewColor[0];
                    tc.colorG = previewColor[1];
                    tc.colorB = previewColor[2];
                }

                // ---------- 動き：手動と自動の優先度 ----------
                if (deco.resetAuto)
                {
                    // 自動の動きをリセットし、手動の動きだけにする
                    tc.autoMotionWeight = 0.0f;
                    tc.manualMotionWeight = 1.0f;
                }
                // 手動の動きも自動の動きもあれば
                else if (manualHasMotion && autoHasMotion)
                {
                    // 足して平均する（半分ずつ）
                    tc.autoMotionWeight = 0.5f;
                    tc.manualMotionWeight = 0.5f;
                }
                // どちらかしか無い場合はその動きのまま（初期値の 1.0 / 1.0）

                // ---------- 大きさ ----------
                if (deco.hasSize)
                {
                    tc.fontSize = deco.fontSize;    // 指定した大きさ
                }
                break;      // 範囲は重ならないので、1 つ見つかったら終わり
            }

            richChars.push_back(tc);    // この行に加える
            globalIndex++;              // 次の文字の番号
        }

        richLines.push_back(richChars);     // 行の一覧に加える
    }

    return richLines;       // 返す
}

// =====================================================================
// 選択範囲（小さい順）を返す
// =====================================================================
bool C_ConversationScene::GetSelectionRange(int& outStart, int& outEnd)const
{
    // どちらかがまだ決まっていなければ（選択なし）
    if (selectStartCharIndex < 0 || selectEndCharIndex < 0)
    {
        return false;       // 選択なし
    }

    outStart = std::min(selectStartCharIndex, selectEndCharIndex);      // 小さいほうが始まり（右から左へなぞっても正しくなる）
    outEnd = std::max(selectStartCharIndex, selectEndCharIndex);        // 大きいほうが終わり
    return true;                                                        // 選択あり
}

// =====================================================================
// 選択範囲の先頭にある装飾を、入力中の値に読み込む
// （すでに装飾されている部分を選んだときに、今の設定から編集できるようにする）
// =====================================================================
void C_ConversationScene::LoadRangeEditFromSelection()
{
    int start, end;     // 選択範囲
    // 選択が無いか、セリフの番号が範囲の外なら
    if (!GetSelectionRange(start, end) || currentLine < 0 || currentLine >= (int)lines.size())
    {
        return;     // 何もしない
    }

    // このセリフの装飾を 1 つずつ
    for (const auto& deco : lines[currentLine].decorations)
    {
        // 選択の先頭がこの装飾の中なら
        if (start >= deco.startIndex && start <= deco.EndIndex())
        {
            rangeUseColor = deco.hasColor;      // 色を付けるか
            // 色を付けていれば
            if (deco.hasColor)
            {
                rangeColor[0] = deco.colorR;    // 赤
                rangeColor[1] = deco.colorG;    // 緑
                rangeColor[2] = deco.colorB;    // 青
            }

            rangeUseSize = deco.hasSize;    // 大きさを変えるか
            // 大きさを変えていれば
            if (deco.hasSize)
            {
                rangeSize = deco.fontSize;      // 大きさ
            }

            rangeUseEmotion = deco.hasEmotion;      // 感情を付けるか
            // 感情を付けていれば
            if (deco.hasEmotion)
            {
                rangeEmotionIndex = static_cast<int>(deco.emotion.emotion);     // 感情の種類
                rangeEmotionValue = deco.emotion.intensity;                     // 程度
            }

            rangeUseMotion = deco.hasMotion;    // 揺れを付けるか
            // 揺れを付けていれば
            if (deco.hasMotion)
            {
                rangeMotionType = deco.motionType;              // 種類
                rangeMotionStrength = deco.motionStrength;      // 強さ
                rangeMotionSpeed = deco.motionSpeed;            // 速さ
            }

            rangeResetAuto = deco.resetAuto;    // 自動の感情をリセットするか
            return;                             // 1 つだけ読み込んで終わり
        }
    }
}

// =====================================================================
// 範囲の装飾を置き換える
// 指定した範囲と重なっている装飾は、重なっていない部分だけを残す（前後に分かれることもある）
// newDeco が nullptr なら、範囲の装飾を外すだけ
// =====================================================================
void C_ConversationScene::ApplyRangeDecoration(int start, int end, const C_TextDecoration* newDeco)
{
    // セリフの番号が範囲の外なら
    if (currentLine < 0 || currentLine >= (int)lines.size())
    {
        return;     // 何もしない
    }

    std::vector<C_TextDecoration>& decos = lines[currentLine].decorations;      // このセリフの装飾（& なので直接書き換える）
    std::vector<C_TextDecoration> result;                                       // 置き換えたあとの装飾

    // 今の装飾を 1 つずつ
    for (const auto& deco : decos)
    {
        int decoStart = deco.startIndex;    // この装飾の最初の文字
        int decoEnd = deco.EndIndex();      // この装飾の最後の文字

        // 重なっていなければそのまま残す
        if (decoEnd < start || decoStart > end)
        {
            result.push_back(deco);
            continue;
        }

        // 範囲より前に出ている部分
        if (decoStart < start)
        {
            C_TextDecoration left = deco;       // 前の部分
            left.length = start - decoStart;    // 範囲の手前まで
            result.push_back(left);             // 残す
        }

        // 範囲より後ろに出ている部分
        if (decoEnd > end)
        {
            C_TextDecoration right = deco;      // 後ろの部分
            right.startIndex = end + 1;         // 範囲の次から
            right.length = decoEnd - end;       // 元の最後まで
            result.push_back(right);            // 残す
        }
    }

    // 新しい装飾（何も付けない設定なら追加しない。リセットだけの範囲は「その部分だけ自動の感情を消す」意味があるので残す）
    if (newDeco != nullptr && (newDeco->hasColor || newDeco->hasSize || newDeco->hasMotion || newDeco->hasEmotion || newDeco->resetAuto))
    {
        C_TextDecoration deco = *newDeco;       // 新しい装飾を写す
        deco.startIndex = start;                // 範囲の始まり
        deco.length = end - start + 1;          // 範囲の文字数（両端を含む）
        result.push_back(deco);                 // 加える
    }

    // 開始位置の順に並べる
    std::sort(result.begin(), result.end(),
        [](const C_TextDecoration& a, const C_TextDecoration& b) { return a.startIndex < b.startIndex; });

    decos = result;     // このセリフの装飾を置き換える

    isEmotionDirty = true;          // 保存していない変更あり
    emotionSaveMessage.clear();     // 前の保存結果を消す
    ShowCurrentLine(false);         // 見た目を作り直す（タイプライター演出はやり直さない）
}

// =====================================================================
// 入力中の値から、範囲に付ける装飾を作る（範囲の位置は ApplyRangeDecoration で決める）
// =====================================================================
C_TextDecoration C_ConversationScene::MakeRangeDecoration()const
{
    C_TextDecoration deco;      // 作る装飾

    deco.hasColor = rangeUseColor;      // 色を付けるか
    deco.colorR = rangeColor[0];        // 赤
    deco.colorG = rangeColor[1];        // 緑
    deco.colorB = rangeColor[2];        // 青

    deco.hasSize = rangeUseSize;    // 大きさを変えるか
    deco.fontSize = rangeSize;      // 大きさ

    deco.hasMotion = rangeUseMotion;                // 揺れを付けるか
    deco.motionType = rangeMotionType;              // 種類
    deco.motionStrength = rangeMotionStrength;      // 強さ
    deco.motionSpeed = rangeMotionSpeed;            // 速さ

    deco.hasEmotion = rangeUseEmotion;                                      // 感情を付けるか
    deco.emotion.emotion = static_cast<EmotionType>(rangeEmotionIndex);     // 種類
    deco.emotion.intensity = rangeEmotionValue;                             // 程度

    deco.resetAuto = rangeResetAuto;    // 自動の感情をリセットするか
    return deco;                        // 作った装飾
}

// =====================================================================
// ImGui：なぞった範囲の編集
// メッセージウィンドウの文字をドラッグで選び、その部分だけに色・大きさ・感情を付ける
// 感情を付けた部分は、その感情の動きと色になる（表情・エフェクトはセリフ全体の感情のまま）
// =====================================================================
void C_ConversationScene::DrawRangeEditSection()
{
    ImGui::SeparatorText("範囲の装飾（メッセージウィンドウの文字をドラッグして選ぶ）");

    // セリフの番号が範囲の外なら
    if (currentLine < 0 || currentLine >= (int)lines.size())
    {
        return;     // 何も出さない
    }

    C_DialogueLine& line = lines[currentLine];                                  // 編集するセリフ（& なので直接書き換える）
    const std::vector<std::string> chars = SplitIntoIndexedChars(line.text);    // 文字の番号ごとの文字列

    // 文字の番号の範囲から、その部分の文字列を作る
    auto makeText = [&](int start, int end)
    {
        std::string text;       // 作る文字列
        // start から end まで（範囲の外は飛ばす）
        for (int i = std::max(start, 0); i <= end && i < (int)chars.size(); i++)
        {
            text += chars[i];       // その文字を加える
        }
        return text;    // 作った文字列
    };

    int start, end;     // 選択範囲
    // 選択範囲があれば
    if (GetSelectionRange(start, end))
    {
        ImGui::Text("選択中 : %d 〜 %d 文字目（%d 文字）", start, end, end - start + 1);    // 選択範囲の番号と文字数
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1.0f, 0.9f, 0.3f, 1.0f), "\"%s\"", makeText(start, end).c_str());     // 選んだ文字を黄色で出す

        // 入力欄を操作したかどうか（Live のときは、操作するたびに選択範囲へ反映する）
        bool edited = false;

        // ---------- 色 ----------
        edited |= ImGui::Checkbox("色##Range", &rangeUseColor);     // 色を付けるか
        // 色を付けるなら
        if (rangeUseColor)
        {
            ImGui::SameLine();
            edited |= ImGui::ColorEdit3("##RangeColor", rangeColor, ImGuiColorEditFlags_NoInputs);      // 色を選ぶ（数字の入力欄は出さない）
        }

        // ---------- 大きさ ----------
        edited |= ImGui::Checkbox("大きさ##Range", &rangeUseSize);      // 大きさを変えるか
        // 大きさを変えるなら
        if (rangeUseSize)
        {
            ImGui::SameLine();
            ImGui::SetNextItemWidth(160.0f);                                    // 次の部品の幅
            edited |= ImGui::SliderInt("##RangeSize", &rangeSize, 8, 128);      // 大きさ（8 ～ 128）
            ImGui::SameLine();
            ImGui::TextDisabled("（通常 %d）", previewFontsize);    // 通常の大きさ
        }

        // ---------- 揺れ（感情とは別に、動きを直接指定する） ----------
        edited |= ImGui::Checkbox("動き##Range", &rangeUseMotion);      // 揺れを付けるか
        // 揺れを付けるなら
        if (rangeUseMotion)
        {
            // 種類（MOTION_TYPE_NAMES の 1 番目から：震える / 波打つ / 点滅）
            int typeIndex = std::clamp(rangeMotionType, 1, MOTION_TYPE_COUNT - 1) - 1;
            ImGui::SameLine();
            ImGui::SetNextItemWidth(100.0f);    // 次の部品の幅
            // 種類を選び直したら（&MOTION_TYPE_LABELS[1]：「なし」を除いた 1 番目からの一覧）
            if (ImGui::Combo("##RangeMotionType", &typeIndex, &MOTION_TYPE_LABELS[1], MOTION_TYPE_COUNT - 1))
            {
                rangeMotionType = typeIndex + 1;    // 一覧の番号 + 1 が種類の番号
                edited = true;                      // 変えた
            }

            // 強さ（点滅は位置を動かさないので使わない）
            if (rangeMotionType != 3)
            {
                ImGui::SameLine();
                ImGui::SetNextItemWidth(110.0f);                                                                // 次の部品の幅
                edited |= ImGui::SliderFloat("強さ##Range", &rangeMotionStrength, 0.0f, 30.0f, "%.1f px");      // 強さ（ピクセル）
            }

            // 速さ
            ImGui::SameLine();
            ImGui::SetNextItemWidth(110.0f);                                                        // 次の部品の幅
            edited |= ImGui::SliderFloat("速さ##Range", &rangeMotionSpeed, 0.1f, 15.0f, "%.1f");    // 速さ
        }

        // ---------- 感情 ----------
        edited |= ImGui::Checkbox("感情##Range", &rangeUseEmotion);     // 感情を付けるか
        // 感情を付けるなら
        if (rangeUseEmotion)
        {
            ImGui::SameLine();
            ImGui::SetNextItemWidth(130.0f);                                                                                // 次の部品の幅
            edited |= ImGui::Combo("##RangeEmotion", &rangeEmotionIndex, GetEmotionTypeLabels(), EMOTION_TYPE_COUNT);       // 感情の種類
            ImGui::SameLine();
            ImGui::SetNextItemWidth(130.0f);                                                        // 次の部品の幅
            edited |= ImGui::SliderFloat("程度##Range", &rangeEmotionValue, 0.0f, 1.0f, "%.2f");    // 程度
            ImGui::TextDisabled("程度：0 = つらい出来事 〜 1 = うれしい出来事（話者の曲線を通して読む）");
            // 動きか色も直接決めていれば
            if (rangeUseMotion || rangeUseColor)
            {
                ImGui::TextDisabled("上で直接決めた動き・色は、感情による動き・色より優先される");
            }
        }

        // ---------- セリフ全体の感情（自動）との優先度 ----------
        edited |= ImGui::Checkbox("この範囲ではセリフの感情を使わない（手動の設定だけ）##Range", &rangeResetAuto);
        // リセットするなら
        if (rangeResetAuto)
        {
            ImGui::TextDisabled("優先：手動の設定だけ（セリフの感情の色・動きは使わない）");
        }
        // リセットしないなら
        else
        {
            ImGui::TextDisabled("優先：手動の設定とセリフの感情の平均（両方に設定がある項目だけ）");
        }

        // ---------- 選択範囲に付ける・外す ----------
        // Live：値を動かすたびに、選択範囲へすぐ反映する（見ながら細かく調整できる）
        ImGui::Checkbox("すぐ反映##Range", &rangeLiveApply);
        ImGui::SameLine();
        // 「選択範囲に適用」を押したか、すぐ反映で値を動かしたら
        if (ImGui::Button("選択範囲に適用") || (rangeLiveApply && edited))
        {
            C_TextDecoration deco = MakeRangeDecoration();      // 入力中の値から装飾を作る
            ApplyRangeDecoration(start, end, &deco);            // 選択範囲を置き換える
        }
        ImGui::SameLine();
        // 「選択範囲の装飾を外す」を押したら
        if (ImGui::Button("選択範囲の装飾を外す"))
        {
            ApplyRangeDecoration(start, end, nullptr);      // 外すだけ
        }
        ImGui::SameLine();
        // 「選択を解除」を押したら
        if (ImGui::Button("選択を解除"))
        {
            selectStartCharIndex = -1;      // 選択なし
            selectEndCharIndex = -1;        // 同上
        }
    }
    // 選択範囲が無ければ
    else
    {
        ImGui::TextDisabled("メッセージウィンドウの文字をドラッグすると、範囲を選べます");
    }

    // このセリフの範囲の装飾の一覧
    ImGui::Text("このセリフの装飾 : %d 個", (int)line.decorations.size());

    int removeIndex = -1;       // 消す装飾の番号（ループの中では消さず、あとで消す）
    // 装飾を 1 つずつ
    for (int i = 0; i < (int)line.decorations.size(); i++)
    {
        const C_TextDecoration& deco = line.decorations[i];     // この装飾
        ImGui::PushID(i);                                       // 同じ名前の部品を区別するため、番号を付ける

        // 付いている内容の要約
        std::string summary;
        // 感情を付けていれば
        if (deco.hasEmotion)
        {
            char buf[64];                                                                                                           // 文字を作る場所
            sprintf_s(buf, "%s %.2f ", GetEmotionTypeLabels()[static_cast<int>(deco.emotion.emotion)], deco.emotion.intensity);     // 感情の名前と程度
            summary += buf;                                                                                                         // 加える
        }
        // 色を付けていれば
        if (deco.hasColor)
        {
            summary += "color ";    // 色あり
        }
        // 大きさを変えていれば
        if (deco.hasSize)
        {
            summary += "size " + std::to_string(deco.fontSize) + " ";       // 大きさ
        }
        // 揺れを付けていて、種類の番号が正しければ
        if (deco.hasMotion && deco.motionType > 0 && deco.motionType < MOTION_TYPE_COUNT)
        {
            summary += std::string(MOTION_TYPE_LABELS[deco.motionType]) + " ";      // 揺れの種類
        }
        summary += deco.resetAuto ? "[手動の設定だけ]" : "[手動と感情の平均]";      // 自動の感情との優先度

        // 「選択」を押したら
        if (ImGui::SmallButton("選択"))
        {
            selectStartCharIndex = deco.startIndex;     // この装飾の範囲を選ぶ
            selectEndCharIndex = deco.EndIndex();       // 同上
            LoadRangeEditFromSelection();               // この装飾の値を入力欄に読み込む
        }
        ImGui::SameLine();
        // 「削除」を押したら
        if (ImGui::SmallButton("削除"))
        {
            removeIndex = i;    // あとで消す
        }
        ImGui::SameLine();
        ImGui::Text("%d-%d \"%s\" : %s", deco.startIndex, deco.EndIndex(),
            makeText(deco.startIndex, deco.EndIndex()).c_str(), summary.c_str());

        ImGui::PopID();     // PushID を戻す
    }

    // 消す装飾があれば
    if (removeIndex >= 0)
    {
        line.decorations.erase(line.decorations.begin() + removeIndex);     // 消す
        isEmotionDirty = true;                                              // 保存していない変更あり
        emotionSaveMessage.clear();                                         // 前の保存結果を消す
        ShowCurrentLine(false);                                             // 見た目を作り直す
    }

    // 装飾があって、「すべて消す」を押したら
    if (!line.decorations.empty() && ImGui::Button("このセリフの装飾をすべて消す"))
    {
        line.decorations.clear();       // 全部消す
        isEmotionDirty = true;          // 保存していない変更あり
        emotionSaveMessage.clear();     // 前の保存結果を消す
        ShowCurrentLine(false);         // 見た目を作り直す
    }

    ImGui::TextDisabled("保存は編集項目「感情」の「感情を台本に保存」で行います");
}

// =====================================================================
// 初期化
//
// 処理の流れ
//   1. 感情の表現の対応表（感情の種類 → 文字の動き・色）を用意する
//   2. 背景・デバッグ用の文字・話者アイコン・メッセージウィンドウを作る
//   3. キャラクター（スライム）を作り、アニメーションを登録する（Live2D のモデルがあれば読み込む）
//   4. 演出の設定を初期値にしてから、保存ファイルの値で上書きする
//      （声とアニメーション → 感情エフェクト → カメラ → 表情 → 感情の曲線 → 感情の余韻）
//   5. セリフを読み込む
//   6. 会話を始める（開始トランジションがあれば、明るくなりきってから 1 つ目のセリフを表示する）
//   ※ 4 の設定は 5 の ShowCurrentLine() で使うため、必ずセリフの表示より先に読み込む
// =====================================================================
void C_ConversationScene::Init()
{
    // ---------- 1. 感情の表現の対応表を用意する ----------
    emotionTable.Init();

    // ---------- 2. 背景・デバッグ用の文字・話者アイコン・メッセージウィンドウを作る ----------
    // 背景テクスチャを生成 → テクスチャ指定 → 初期化
    bgTex = new Texture2D();
    bgTex->SetTexture(config.backgroundPath.c_str());       // 背景は会話ごとの設定（config）で決める
    bgTex->Init();                                          // 読み込む

    // プレビューテキストを生成 → 位置決め → 初期化 → 表示状態
    // 位置はのちに ImGui で設定できるようにする
    previewText = new C_TextRenderer();
    previewText->pos = { 0,100,0 };     // 画面の中心から 100 上
    previewText->Init();                // 初期化
    previewText->SetDisplay(false);     // 最初は隠す

    // デバッグモードで、なぞった範囲・装飾済みの範囲を文字の上に重ねて表示するテクスチャ
    // 生成 → テクスチャ指定 → 初期化
    highlightTex = new Texture2D();
    highlightTex->SetTexture("assets/texture/Title/OptionSelectpng.png");
    highlightTex->Init();

    // デバッグ画面のプレビュー画面で、背景と方眼を描く白い画像（1 ピクセル。描くときの色で塗り分ける）
    const unsigned char white[4] = { 255, 255, 255, 255 };      // 白（RGBA）
    previewWhiteTex = new Texture2D();                          // 生成
    previewWhiteTex->SetTextureFromPixels(white, 1, 1);         // 1 × 1 の白い画像にする
    previewWhiteTex->Init();                                    // 描く準備


    // 話者アイコン
    // 生成 → テクスチャ指定 → 初期化
    m_coreIconTex = new Texture2D();                            // コアのアイコン（通常の表情）
    m_coreIconTex->SetTexture("assets/texture/Slime.png");      // 読み込むファイル
    m_coreIconTex->Init();                                      // 読み込む

    m_playerTex = new Texture2D();                                          // プレイヤーのアイコン
    m_playerTex->SetTexture("assets/texture/Prologue/Icon_Normal.png");     // 読み込むファイル
    m_playerTex->Init();                                                    // 読み込む

    // メッセージウィンドウ
    // 生成 → テクスチャ指定 → 初期化
    m_messageWinTex = new Texture2D();
    m_messageWinTex->SetTexture("assets/texture/Game/MessageWindow.png");
    m_messageWinTex->Init();

    // メッセージウィンドウシステム
    // 生成 → テクスチャ指定 → 話者アイコンテクスチャ設定 → 初期化 → 話者設定
    m_mesWin = AddObject<C_MessageWindow>();                            // objects に加える（Draw は Scene::Draw から呼ばれる）
    m_mesWin->SetWindowTexture(m_messageWinTex);                        // 枠の画像
    m_mesWin->RegisterSpeakerIcon(SpeakerType::CORE, m_coreIconTex);    // コアのアイコンを登録
    m_mesWin->RegisterSpeakerIcon(SpeakerType::PLAYER,m_playerTex);     // プレイヤーのアイコンを登録
    m_mesWin->Init();                                                   // 初期化（アイコンとセリフの部品を作る）
    m_mesWin->SetSpeaker(SpeakerType::CORE);                            // 最初はコアのアイコン

    // ---------- 3. キャラクター（スライム）を作り、アニメーションを登録する ----------
    // 最初に貼るテクスチャ（アニメーションの再生が始まると、アニメーションのテクスチャに切り替わる）
    m_SpeakerTex = new Texture2D();
    m_SpeakerTex->SetTexture("assets/texture/Slime.png");
    m_SpeakerTex->Init();

    testSpeaker = AddObject<C_Speaker>();               // objects に加える
    testSpeaker->SetSpeakerTexture(m_SpeakerTex);       // 仮の見た目
    testSpeaker->Init();                                // 初期化
    testSpeaker->pos = { 0, 20, 0 };                    // 画面の中心から 20 上

    // キャラクターのアニメーション（スプライトシートはすべて横一列）
    // 名前、パス、横のコマ数、縦のコマ数、1コマの 横/縦、1コマの秒数、1回だけ再生するか、再生後に移るアニメーション
    testSpeaker->RegisterAnimation("Start", "assets/animation/Slime_start.png",  8, 1, 534.0f / 507.0f, 0.12f, true, "Idle");       // 登場（顔ができあがる）
    testSpeaker->RegisterAnimation("Idle",  "assets/animation/Slime_Suarch.png", 8, 1, 520.0f / 494.0f, 0.12f);                     // 待機（その場で揺れる）
    testSpeaker->RegisterAnimation("Happy", "assets/animation/Slime_Happy.png",  8, 1, 520.0f / 494.0f, 0.10f);                     // 喜び（笑顔で弾む）
    testSpeaker->RegisterAnimation("Move",  "assets/animation/Slime_move.png",   4, 1, 40.0f / 38.0f,   0.10f);                     // せわしなく動く
    testSpeaker->PlayAnimation("Start");                                                                                            // 最初は登場アニメーションを 1 回再生し、そのあと待機へ

    // Live2D のモデルが指定されていれば読み込み、スライムの代わりに表示する
    InitLive2D();       // モデル・モーション・ポーズの表などを読み込む（スライムを作ったあとに呼ぶ。読み込めたらスライムの絵を隠すため）

    // ---------- 4. 演出の設定を初期値にしてから、保存ファイルの値で上書きする ----------
    // 会話SEの再生速度・アニメーションの設定を読み込み、素材ごとの基本の速さをキャラクターに反映する
    voiceAnimSettings.InitDefaults();
    voiceAnimSettings.LoadFromFile("save/voice_animation.txt");
    // 素材ごとの基本の速さを 1 つずつ
    for (const auto& pair : voiceAnimSettings.GetAnimationIntervals())
    {
        testSpeaker->SetBaseInterval(pair.first, pair.second);      // キャラクターに反映する
    }

    // 感情エフェクト（Live2D）
    // すべてのエフェクトが入ったモデルと、同じフォルダのモーションを読み込む（スライムのモーションは自動で除く）
    emotionEffect.Init("assets/animation/Live2D/AllEffect.model3.json", "assets/animation/Live2D");
    // エフェクトの設定・感情ごとのルールを保存ファイルから読み込む
    emotionEffect.LoadFromFile("save/emotion_effects.txt");
    // 保存ファイルにエフェクトが無ければ（初めて・以前の画像のエフェクトの書式）、モーションごとに初期のエフェクトを作る
    emotionEffect.MakeDefaultEffects();

    // カメラ演出（感情の程度に合わせてカメラをぶらす）
    // 前のシーンのカメラのずれが残らないよう、最初に 0 に戻す
    g_Camera.SetOffset2D({ 0, 0, 0 });
    cameraShake.InitDefaults();                             // 初期値
    cameraShake.LoadFromFile("save/camera_effects.txt");    // 保存ファイルで上書きする

    InitMoodFaces();                                        // 気分に合わせた表情テクスチャを読み込む
    personality.LoadFromFile("save/emotion_curves.txt");    // 話者 × 感情の種類ごとの曲線をロード

    // 感情の余韻（前のセリフの感情が次のセリフにも残る）の設定
    emotionResidue.InitDefaults();
    emotionResidue.LoadFromFile("save/emotion_residue.txt");

    // ---------- 5. セリフを読み込む ----------
    LoadDialogueFromFile();     // 台本のファイルをロード
    currentLine = 0;            // 最初のセリフから表示する

    // ---------- 6. 会話を始める ----------
    // 開始トランジションがある場合：真っ暗な状態から明るくしていき、明るくなりきったら会話を始める
    // （それまでは背景とキャラクターだけを見せ、ウィンドウ・話者アイコン・セリフは出さない）
    transition.Init();
    // 開始トランジションを入れるなら
    if (config.useTransitionIn)
    {
        phase = ConversationPhase::TransitionIn;            // 開始トランジション中にする
        m_mesWin->SetDisplay(false);                        // メッセージウィンドウを隠す
        transition.StartFadeIn(config.transitionTime);      // 真っ暗から明るくしていく
    }
    // 入れないなら
    else
    {
        StartTalking();     // 1 つ目のセリフを表示する
    }

    //std::vector<C_TextChar> testRich;   //
}

// =====================================================================
// 更新処理（毎フレーム）
//
// 処理の流れ
//   0. トランジションを進める（明るくなりきったら会話を始め、暗くなりきったら次のシーンへ）
//   1. F1 キーでデバッグモードを切り替える
//   2. Enter キーで文字送りを飛ばす／次のセリフへ進む（デバッグモード中は無効）
//   3. デバッグモード中だけ
//      3-1. エディタの画面を作る（画面の端に、編集項目・ゲーム画面 / プレビュー画面・パラメータ・Live2D のパネルを並べる）
//      3-2. メッセージウィンドウの文字をマウスでなぞって、範囲を選ぶ
//   4. タイプライター演出を進める
//   5. カメラのぶれ・キャラクターのアニメーションを進める
// =====================================================================
void C_ConversationScene::Update()
{
    // ---------- 0. トランジションを進める ----------
    transition.Update(C_GameTime::Delta( ));

    // 開始トランジションが終わった（明るくなりきった）ら、会話を始める
    if (phase == ConversationPhase::TransitionIn && transition.IsFinished())
    {
        StartTalking();
    }

    // 終了トランジションが終わった（暗くなりきった）ら、次のシーンへ
    if (phase == ConversationPhase::TransitionOut && transition.IsFinished())
    {
        OnConversationEnd();
        return;     // シーンが切り替わったので、以降の処理は行わない
    }

    // ---------- 1. F1 キーでデバッグモードを切り替える ----------
    // もし F1 キーが入力された場合
    if (Input::GetKeyTrigger(VK_F1))
    {
        // デバッグモードを切り替える
        isDebugMode = !isDebugMode;

        // もしデバッグモードがオフの状態の場合
        if (!isDebugMode)
        {
            // プレビューテキストを表示しない
            showPreview = false;

            // エフェクトの位置合わせ用プレビューも終了し、今のセリフの感情に合わせた表示に戻す
            if (isEffectPreview)
            {
                isEffectPreview = false;    // プレビューをやめる
                // セリフの番号が正しければ
                if (currentLine >= 0 && currentLine < (int)lines.size())
                {
                    UpdateEmotionEffect(MakeEffectiveLine(currentLine));    // 今のセリフの感情（余韻を足したもの）でエフェクトを決め直す
                }
            }

            // もしプレビューテキストが作られている場合
            if (previewText != nullptr)
            {
                // プレビューテキストを隠す
                previewText->SetDisplay(false);
            }
        }
    }

    // ---------- 2. Enter キーで文字送りを飛ばす／次のセリフへ進む ----------
    // もしデバッグモードがオフの状態かつ、会話中（トランジション中ではない）かつ、
    // Enter キーが入力された場合
    if (Input::GetKeyTrigger(VK_RETURN) && isDebugMode == false && phase == ConversationPhase::Talking)
    {
        // もしまだ文字送りの途中の場合は、全文を表示するだけで次へは進まない
        // （return はしない。このフレームもカメラのぶれ・キャラクター・Live2D を止めずに進める。
        //   全文表示にしたので、4 のタイプライター演出は何もしない）
        if (!isTypewriterFinished)
        {
            FinishTypewriter();     // 全文を表示する
        }
        // 全文を表示し終えている場合は、次のセリフへ進む
        else
        {
            // 文章を次の文章へ
            currentLine++;

            // もし文章が文章総数以上まで進んだ場合
            if (currentLine >= (int)lines.size())
            {
                // 会話を終える（終了トランジションがあれば暗くしてから、次のシーンへ）
                currentLine = (int)lines.size() - 1;    // 最後のセリフのままにする
                EndConversation();                      // 会話を終える
                return;                                 // 終了
            }

            // 現在の内容をテキスト描画に反映する
            ShowCurrentLine();
        }
    }

    // ---------- 3. デバッグモード中だけの処理 ----------
    // デバッグモードの間は、ゲームの絵を ImGui の中のゲーム画面に表示する（Application が見て、描き込み先を切り替える）
    C_EditorView::SetActive(isDebugMode);

    // もしデバッグモードがオンの状態の場合
    if (isDebugMode)
    {
        // ---------- 3-1. エディタの画面を作る ----------
        // 画面の端に ImGui のパネルを並べる（編集項目・ゲーム画面 / プレビュー画面・パラメータ・Live2D のパーツ / アニメーション）
        DrawEditorLayout();

        // ---------- 3-2. メッセージウィンドウの文字をマウスでなぞって、範囲を選ぶ ----------
        // 流れ：クリックした文字から選び始める → 押している間はマウスのある文字まで広げる → 離したら選択を確定
        // 選んだ範囲は DrawRangeEditSection（編集項目「文字」のパラメータの「範囲の装飾」）で編集する
        // ゲームの絵は ImGui の中のゲーム画面に縮小して表示しているので、マウスの位置はゲーム画面の中の割合から求める

        // メッセージウィンドウの文字をなぞって、範囲を選択する
        C_TextRenderer* dialogue = (m_mesWin != nullptr) ? m_mesWin->GetDialogueRenderer() : nullptr;

        // マウスがゲーム画面の上にあって、左クリックした瞬間なら
        DirectX::SimpleMath::Vector2 mousePos;      // マウスの位置（ワールド座標）
        if (C_EditorView::IsGameViewHovered() && dialogue != nullptr && Input::GetKeyTrigger(VK_LBUTTON) && C_EditorView::GetGameMouseWorldPos(mousePos))
        {
            int charIndex = dialogue->GetCharIndexAtWorld(mousePos.x, mousePos.y);      // その位置の文字の番号（無ければ -1）

            // 文字の上でクリックしたら、なぞり始める
            if (charIndex >= 0)
            {
                // 文字送りの途中なら全文を表示してから選ぶ
                if (!isTypewriterFinished)
                {
                    FinishTypewriter();
                }

                isSelectingText = true;                 // なぞっている最中にする
                selectStartCharIndex = charIndex;       // なぞり始めた文字
                selectEndCharIndex = charIndex;         // 今は 1 文字だけ
                LoadRangeEditFromSelection();           // そこに装飾があれば入力欄に読み込む
            }
        }

        // なぞっている間は、マウスのある文字までを選択範囲にする
        // （ゲーム画面の外にマウスが出たら、広げるのを止めて待つ）
        if (isSelectingText && dialogue != nullptr && Input::GetKeyPress(VK_LBUTTON) && C_EditorView::GetGameMouseWorldPos(mousePos))
        {
            int charIndex = dialogue->GetCharIndexAtWorld(mousePos.x, mousePos.y);      // その位置の文字の番号

            // 文字の上なら
            if (charIndex >= 0)
            {
                selectEndCharIndex = charIndex;     // そこまで広げる
            }
        }

        // 離す判定は、マウスがゲーム画面の外にあっても確実に検知できるよう、場所を問わずに行う
        if (Input::GetKeyRelease(VK_LBUTTON))
        {
            isSelectingText = false;    // なぞるのをやめる（選択範囲は残る）
        }
    }

    // ---------- 4. タイプライター演出を進める（会話中だけ） ----------
    // 決まった間隔ごとに 1 文字ずつ表示し、文字数に合わせて会話SEを鳴らす
    if (phase == ConversationPhase::Talking)
    {
        UpdateTypewriter();
    }

    // ---------- 5. カメラのぶれ・キャラクターのアニメーションを進める ----------
    UpdatePreviewShake(C_GameTime::Delta( ));       // プレビュー画面のぶれを進める（ゲームのカメラより先に。ゲームのずれを上書きしないため）
    cameraShake.Update(C_GameTime::Delta( ));       // カメラのずれを更新する（ぶれていなければ何もしない）

    testSpeaker->Update();      // キャラクターのアニメーションのコマを進める
    UpdateLive2D();             // Live2D のキャラクターを進める（モーション・ポーズの調整・まばたき・レイヤーを当てて、頂点を計算し直す）

    // ---------- 6. 感情エフェクトを進める ----------
    emotionEffect.Update(C_GameTime::AnimDelta( ));     // 時間を進め、終わったエフェクトを消す（キャラクターの Live2D と同じ、アニメーションの速さの倍率を掛けた時間）
    // 位置合わせのプレビュー中なら
    if (isEffectPreview && currentLine >= 0 && currentLine < (int)lines.size())
    {
        UpdateEmotionEffect(lines[currentLine]);    // 編集中のエフェクトを出し続ける（消えたらまた最初から出す）
    }
}

// =====================================================================
// 描画
// 後から描いたものほど手前に表示されるため、奥から順に描く
//
// 描く順番
//   1. 背景
//   2. （デバッグ用のプレビュー文字は、ゲームには出ないのでプレビュー画面に描く → 7）
//   3. シーン内のゲームオブジェクト（メッセージウィンドウ・キャラクター）
//   4. 感情エフェクト（キャラクターの上に重ねる）
//   5. デバッグモード中だけ：なぞった範囲・装飾済みの範囲のハイライト（文字の上に重ねる）
//   6. トランジション（画面全体を暗くする黒い板。すべての上に重ねる）
//   7. デバッグモード中だけ：プレビュー画面を、プレビュー用のキャンバスに描く
// =====================================================================
void C_ConversationScene::Draw()
{
    // ゲーム画面の幅と高さを取得
    float w = static_cast<float>(Application::GetWidth());
    float h = static_cast<float>(Application::GetHeight());

    // ---------- 1. 背景 ----------
    bgTex->Draw({ 0,0,0 } ,{ 0, 0, 0 } ,{ w, h, 1 } ,{ 1, 1, 1, 1 });       // 画面の中心に、画面いっぱいの大きさで描く

    // ---------- 3. シーン内のゲームオブジェクト（メッセージウィンドウ・キャラクター） ----------
    // メッセージウィンドウの Draw の中で、セリフの文字の位置（テキストの左上 = Text Anchor）も決まる
    Scene::Draw();

    // Live2D のキャラクター（コマ割りアニメーションのスライムの代わり。位置は同じ）
    // Live2D で表示する設定で、スライムがいれば（位置をスライムから借りるため）
    if (useLive2D && testSpeaker != nullptr)
    {
        live2D.Draw(testSpeaker->pos, config.live2DHeight);     // スライムの位置に、キャンバスの高さを live2DHeight ピクセルにして描く
    }

    // ---------- 4. 感情エフェクト ----------
    // キャラクターの位置を基準に、キャラクターの上に重ねて描画する
    if (testSpeaker != nullptr)
    {
        emotionEffect.Draw(testSpeaker->pos);
    }

    // ---------- 5. デバッグモード：なぞった範囲と、装飾済みの範囲を文字の上に重ねて表示する ----------
    // 文字の位置は 3 で決まるため、必ずメッセージウィンドウを描いた後に描く
    C_TextRenderer* dialogue = (m_mesWin != nullptr) ? m_mesWin->GetDialogueRenderer() : nullptr;
    // デバッグモードで、描くものがそろっていれば
    if (isDebugMode && highlightTex != nullptr && dialogue != nullptr && currentLine >= 0 && currentLine < (int)lines.size())
    {
        highlightTex->SetUV(0.0f, 0.0f, 1.0f, 1.0f);    // 画像全体を使う

        // 範囲の文字ごとに、半透明の四角を重ねる
        auto drawRange = [&](int start, int end, const DirectX::SimpleMath::Color& color)
        {
            // 範囲の文字を 1 つずつ
            for (int i = start; i <= end; i++)
            {
                DirectX::SimpleMath::Vector3 center, size;      // その文字の中心と大きさ
                // 文字の位置が分かれば
                if (dialogue->GetCharRectWorld(i, center, size))
                {
                    center.z -= 2.0f;                                           // 文字より手前に描く
                    highlightTex->Draw(center, { 0, 0, 0 }, size, color);       // 文字と同じ大きさの四角
                }
            }
        };

        // 装飾済みの範囲（薄い水色）
        for (const auto& deco : lines[currentLine].decorations)
        {
            drawRange(deco.startIndex, deco.EndIndex(), { 0.3f, 0.9f, 1.0f, 0.18f });
        }

        // なぞって選択中の範囲（半透明の黄色）
        int start, end;
        // 選択範囲があれば
        if (GetSelectionRange(start, end))
        {
            drawRange(start, end, { 1.0f, 1.0f, 0.0f, 0.4f });
        }
    }

    // ---------- 6. トランジション（すべての上に黒い板を重ねる） ----------
    transition.Draw();

    // ---------- 7. プレビュー画面（デバッグモード中だけ） ----------
    // エディタを出していれば
    if (C_EditorView::IsActive())
    {
        DrawPreviewView();      // プレビュー用のキャンバスに描く（描いたあと、ゲーム画面のキャンバスに戻る）
    }
}

// =====================================================================
// 終了処理
// 次のシーンに音やカメラのずれが残らないように戻してから、このシーンで作ったテクスチャを解放する
// ※ AddObject で作ったゲームオブジェクト（メッセージウィンドウ・キャラクター）は、Scene のデストラクタで削除される
// =====================================================================
void C_ConversationScene::Uninit()
{
    // シーンを抜けるときに会話SEが鳴り続けないように止める
    g_Sound.Stop(SOUND_LABEL_SE018);
    g_Sound.SetPlaybackSpeed(SOUND_LABEL_SE018, 1.0f);      // 他のシーンで鳴らしたときに速度が残らないよう等速に戻す

    // 表情テクスチャを解放する
    UninitMoodFaces();

    // トランジションの板を解放する
    transition.Uninit();

    // 感情エフェクトの画像を解放する
    emotionEffect.Uninit();

    // Live2D のモデルを解放する
    live2D.Release();       // モデルのメモリ・画像・バッファを解放する
    useLive2D = false;      // Live2D で表示しないことにする

    // カメラのぶれを止め、次のシーンにずれが残らないようにする
    cameraShake.Stop();

    // デバッグ画面のエディタをやめる（次のシーンのゲームの絵を、ふつうに画面へ描くため）
    C_EditorView::SetActive(false);

    // プレビュー画面の白い画像が残っている場合
    if (previewWhiteTex)
    {
        previewWhiteTex->Uninit();      // 終了処理
        delete previewWhiteTex;         // テクスチャ削除
        previewWhiteTex = nullptr;      // 2 回解放しないように
    }

    // もし背景テクスチャが残っている場合
    if (bgTex)
    {
        // 解放処理
        bgTex->Uninit();    // 終了処理（GPU のデータを解放する）
        delete bgTex;       // テクスチャ削除
        bgTex = nullptr;    // 2 回解放しないように
    }

    // もしプレビューテキストが残っている場合
    if (previewText)
    {
        // 解放処理
        previewText->Uninit();      // 終了処理（文字の画像を解放する）
        delete previewText;         // テキスト削除
        previewText = nullptr;      // 2 回解放しないように
    }


    // もしハイライトのテクスチャが残っている場合
    if (highlightTex)
    {
        // 解放処理
        highlightTex->Uninit();     // 終了処理
        delete highlightTex;        // テクスチャ削除
        highlightTex = nullptr;     // 2 回解放しないように
    }


    // キャラクターの仮の見た目の画像が残っている場合
    if (m_SpeakerTex)
    {
        m_SpeakerTex->Uninit();     // 終了処理
        delete m_SpeakerTex;        // テクスチャ削除
        m_SpeakerTex = nullptr;     // 2 回解放しないように
    }

    // プレイヤーのアイコンの画像が残っている場合
    if (m_playerTex)
    {
        m_playerTex->Uninit();      // 終了処理
        delete m_playerTex;         // テクスチャ削除
        m_playerTex = nullptr;      // 2 回解放しないように
    }

    // コアのアイコンの画像が残っている場合
    // （表情テクスチャの通常の表情もこの画像を指しているが、UninitMoodFaces では解放しないので、ここで 1 回だけ解放する）
    if (m_coreIconTex)
    {
        m_coreIconTex->Uninit();    // 終了処理
        delete m_coreIconTex;       // テクスチャ削除
        m_coreIconTex = nullptr;    // 2 回解放しないように
    }

    // メッセージウィンドウの枠の画像が残っている場合
    // （メッセージウィンドウは画像を借りているだけで、解放はしない）
    if (m_messageWinTex)
    {
        m_messageWinTex->Uninit();  // 終了処理
        delete m_messageWinTex;     // テクスチャ削除
        m_messageWinTex = nullptr;  // 2 回解放しないように
    }
}


// =====================================================================
// Live2D Animation ウィンドウ：レイヤー 1 行分
// 基本の表示（チェック）/ このポーズでの上書き（基本どおり・表示・非表示）/ 名前
// drawable か part のどちらかに番号を入れる（マウスを乗せたときに目立たせるため。使わないほうは -1）
// =====================================================================
void C_ConversationScene::DrawLive2DLayerRow(const char* label, const std::string& id, int drawable, int part)
{
    ImGui::PushID(id.c_str());      // この行の部品に ID を付ける（どの行も同じ名前 ##base などを使うので、区別するため。PopID まで）
    ImGui::TableNextRow();          // 表の次の行へ
    bool hovered = false;           // この行のどこかにマウスが乗っているか

    // ---------- 基本 ----------
    ImGui::TableNextColumn();                   // 1 列目へ
    bool shown = !live2DLayers.IsHidden(id);    // 基本で表示しているか
    // チェックが切り替わったら
    if (ImGui::Checkbox("##base", &shown))
    {
        live2DLayers.SetHidden(id, !shown);     // 基本の表示を変える（保存は「基本の表示を保存」ボタン）
    }
    hovered |= ImGui::IsItemHovered();      // チェックにマウスが乗っていれば true にする（|=：どれか 1 つでも true なら true のまま）

    // ---------- このポーズ ----------
    ImGui::TableNextColumn();                                                       // 2 列目へ
    const C_Live2DLayerOverride* over = GetRunningLive2DPose().FindLayer(id);       // 今のポーズでの上書き（無ければ nullptr）
    int mode = (over == nullptr) ? 0 : (over->visible ? 1 : 2);                     // 0 = 基本どおり、1 = 表示、2 = 非表示
    const char* modeNames[] = { "基本どおり", "表示", "非表示" };                   // プルダウンの項目
    ImGui::SetNextItemWidth(120.0f);                                                // 次の部品（プルダウン）の幅
    // プルダウンで選ばれたら
    if (ImGui::Combo("##pose", &mode, modeNames, 3))
    {
        BeginLive2DTest();      // テストを始める
        // 基本どおりなら
        if (mode == 0)
        {
            live2DEditPose.RemoveLayer(id);     // 上書きを消す
        }
        // 表示か非表示なら
        else
        {
            live2DEditPose.SetLayer(id, mode == 1);     // 上書きを設定する（1 なら表示）
        }
    }
    hovered |= ImGui::IsItemHovered();      // プルダウンにマウスが乗っていれば true にする

    // ---------- 名前（実際に今描いているかも表示） ----------
    ImGui::TableNextColumn();       // 3 列目へ
    bool drawn = true;              // 今描いているか（パーツの行は常に通常の文字で出す）
    // メッシュの行なら
    if (drawable >= 0)
    {
        drawn = !live2D.IsDrawableHidden(drawable);     // 基本の表示とポーズの上書きを当てた結果、隠れていなければ描いている
    }
    // 描いていれば
    if (drawn)
    {
        ImGui::TextUnformatted(label);      // 名前をそのまま出す（TextUnformatted：% を書式として読まない）
    }
    // 描いていなければ
    else
    {
        ImGui::TextDisabled("%s（非表示）", label);     // 薄い文字で「非表示」と付けて出す
    }
    hovered |= ImGui::IsItemHovered();      // 名前にマウスが乗っていれば true にする

    // この行にマウスが乗っていれば
    if (hovered)
    {
        live2DHoverDrawable = drawable;     // 次の UpdateLive2D で、このメッシュを目立たせる
        live2DHoverPart = part;             // 次の UpdateLive2D で、このパーツを目立たせる
    }
    ImGui::PopID();     // この行の ID を終わる
}
