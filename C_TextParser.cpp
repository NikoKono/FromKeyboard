#include "C_TextParser.h"               // このファイルで中身を書く関数の宣言
#include "C_TextEncodingHelper.h"       // UTF-8 の文字列を 1 文字ずつのワイド文字に分ける（Utf8ToWideChars）
#include <sstream>                      // std::istringstream（色の "R,G,B" を区切る）

// =======================================================================
// タグを解析しながら、C_TextChar の配列を組み立てる
// [color=R,G,B]（0～255）～[/color] で色を、[size=N]～[/size] で大きさを変える
// 閉じるタグで、開くタグの前の状態に戻す（入れ子にできる）
// =======================================================================

std::vector<C_TextChar> ParseTaggedText(const std::string& taggedText, int defaultFontSize)
{
    std::vector<C_TextChar> result;     // 結果

    // 現在適用中の色・サイズ(タグに遭遇するたびに変化する)
    float currentR = 1.0f, currentG = 1.0f, currentB = 1.0f;
    int currentSize = defaultFontSize;

    // 色・サイズを、タグに入れる前の状態に戻すためのスタック
    std::vector<std::tuple<float, float, float, int>>stateStack;

    size_t i = 0;       // 今読んでいる位置（バイト）
    // 文字列の最後まで
    while (i < taggedText.size())
    {
        // タグの始まりなら
        if (taggedText[i] == '[')
        {
            // タグの終わりを探す
            size_t closePos = taggedText.find(']', i);
            // 閉じる ] が無ければ
            if (closePos == std::string::npos)
            {
                break;      // 不正なタグ（ここで読むのをやめる）
            }

            std::string tag = taggedText.substr(i + 1, closePos - i - 1);       // [ と ] の間の文字

            // 色を変えるタグなら
            if (tag.substr(0, 6) == "color=")
            {
                // 現在の状態を退避
                stateStack.push_back({ currentR,currentG,currentB ,currentSize });

                // 値を解析
                std::string colorStr = tag.substr(6);       // "R,G,B" の部分
                std::istringstream iss(colorStr);           // 文字列から読むためのストリーム
                std::string token;                          // 区切った 1 つ分
                int rgb[3] = { 255,255,255 };               // 読めなかった色は 255
                int idx = 0;                                // 何番目の色か
                // , で区切って 3 つまで読む
                while (std::getline(iss, token, ',') && idx < 3)
                {
                    // 数字にできなければ例外が出るので、try で受け止める
                    try
                    {
                        rgb[idx] = std::stoi(token);    // 数字にする
                    }
                    // 数字にできなかったら（"abc" や大きすぎる数字）
                    catch (...)
                    {
                        // 何もしない（その色は 255 のまま）
                    }
                    idx++;      // 次の色へ
                }

                currentR = rgb[0] / 255.0f;     // 0～1 にする
                currentG = rgb[1] / 255.0f;     // 同上
                currentB = rgb[2] / 255.0f;     // 同上
            }

            // 色を戻すタグなら
            else if (tag == "/color")
            {
                // 退避した状態があれば
                if (!stateStack.empty())
                {
                    auto [r, g, b, s] = stateStack.back();          // 最後に退避した状態（構造化束縛：4 つをまとめて受け取る）
                    stateStack.pop_back();                          // 取り出す
                    currentR = r; currentG = g; currentB = b;       // 色だけ戻す
                }
            }

            // 大きさを変えるタグなら
            else if (tag.substr(0, 5) == "size=")
            {
                stateStack.push_back({ currentR,currentG,currentB,currentSize });       // 現在の状態を退避（読めなくても退避する。[/size] で正しく戻すため）

                // 数字にできなければ例外が出るので、try で受け止める
                try
                {
                    int size = std::stoi(tag.substr(5));    // = のあとの数字
                    // 1 以上なら
                    if (size > 0)
                    {
                        currentSize = size;     // その大きさにする
                    }
                }
                // 数字にできなかったら（"abc" や大きすぎる数字）
                catch (...)
                {
                    // 何もしない（大きさは今のまま）
                }
            }

            // 大きさを戻すタグなら
            else if (tag == "/size")
            {
                // 退避した状態があれば
                if (!stateStack.empty())
                {
                    auto [r, g, b, s] = stateStack.back();      // 最後に退避した状態
                    stateStack.pop_back();                      // 取り出す
                    currentSize = s;                            // 大きさだけ戻す
                }
            }

            i = closePos + 1;       // ] の次から読む（知らないタグは読み飛ばす）
            continue;               // 次へ
        }

        // タグではない通常の文字
        unsigned char c = taggedText[i];    // 1 バイト目
        int charLen = 1;                    // この文字が何バイトか
        // 1 バイト目の上のビットで、UTF-8 の 1 文字が何バイトかが分かる
        if ((c & 0x80) == 0x00)  charLen = 1;
        // 110xxxxx なら 2 バイト
        else if ((c & 0xE0) == 0xC0)  charLen = 2;
        // 1110xxxx なら 3 バイト（日本語の多く）
        else if ((c & 0xF0) == 0xE0)  charLen = 3;
        // 11110xxx なら 4 バイト
        else if ((c & 0xF8) == 0xF0)  charLen = 4;

        std::string oneChar = taggedText.substr(i, charLen);    // 1 文字分のバイト

        // UTF-8 の一文字を、wchar_t に変換する
        int wsize = MultiByteToWideChar(CP_UTF8, 0, oneChar.c_str(), (int)oneChar.size(), NULL, 0);     // 変換後の文字数を先に調べる
        std::wstring wch(wsize, 0);                                                                     // その数の箱
        MultiByteToWideChar(CP_UTF8, 0, oneChar.c_str(), (int)oneChar.size(), &wch[0], wsize);          // 変換する

        // 変換できたら
        if (!wch.empty())
        {
            C_TextChar tc(wch[0], currentR, currentG, currentB, currentSize);       // 今の色・大きさの文字
            result.push_back(tc);                                                   // 結果に加える
        }

        i += charLen;       // 次の文字へ
    }

    return result;      // 結果を返す
}

// =======================================================================
// 文字列を 1 文字ずつにして、範囲の装飾の色・大きさを当てはめる
// 装飾が重なっている文字は、一覧の後ろにある装飾を使う
// =======================================================================
std::vector<C_TextChar> ApplyDecorationsToText(
    const std::string& text,
    const std::vector<C_TextDecoration>& decorations,
    int defaultFontSize,
    float defaultR,float defaultG,float defaultB)
{
    std::vector<C_TextChar> result;     // 結果

    std::vector<wchar_t> wideChars = Utf8ToWideChars(text);     // 1 文字ずつに分ける

    // 文字を 1 つずつ
    for (int i = 0; i < (int)wideChars.size(); i++)
    {
        float r = defaultR, g = defaultG, b = defaultB;     // まずは装飾が無いときの色
        int size = defaultFontSize;                         // まずは装飾が無いときの大きさ

        // 装飾を後ろから 1 つずつ（後ろのものを優先するため）
        for (auto it = decorations.rbegin(); it != decorations.rend(); ++it)
        {
            // この文字がその装飾の範囲に入っていれば
            if (i >= it->startIndex && i < it->startIndex + it->length)
            {
                // 指定されている項目だけを上書きする
                if (it->hasColor)
                {
                    r = it->colorR;     // 赤
                    g = it->colorG;     // 緑
                    b = it->colorB;     // 青
                }
                // 大きさを指定していれば
                if (it->hasSize)
                {
                    size = it->fontSize;    // 大きさ
                }
                break;      // 一番後ろの 1 つだけを使う
            }
        }

        result.push_back(C_TextChar(wideChars[i],r,g,b,size));      // 結果に加える
    }

    return result;      // 結果を返す
}

// =======================================================================
// [br] で区切って、行ごとの文字列にする（[br] が無ければ 1 行）
// =======================================================================
std::vector<std::string> SplitByBrTag(const std::string& text)
{
    std::vector<std::string> result;    // 行の一覧
    std::string remaining = text;       // まだ区切っていない残り
    const std::string tag = "[br]";     // 区切りのタグ

    size_t pos;     // 見つかった [br] の位置
    // 残りに [br] があるあいだ
    while ((pos = remaining.find(tag)) != std::string::npos)
    {
        result.push_back(remaining.substr(0, pos));             // [br] の前までを 1 行にする
        remaining = remaining.substr(pos + tag.length());       // [br] の後ろを残りにする
    }
    result.push_back(remaining);    // 最後の行

    return result;      // 行の一覧を返す
}
