#pragma once                        // このヘッダーを 1 回だけ読み込む
#include "C_TextChar.h"             // 1 文字分の情報
#include "C_TextDecoration.h"       // 範囲の装飾

#include <string>       // std::string
#include <vector>       // std::vector

// タグ付きテキストを解析してC_TextCharの配列に変換する（[color=R,G,B]～[/color]、[size=N]～[/size]）
std::vector<C_TextChar> ParseTaggedText(const std::string& taggedText, int defaultFontSize);
// 文字列を 1 文字ずつにして、範囲の装飾の色・大きさを当てはめる（装飾が重なったら、後ろにあるものを使う）
std::vector<C_TextChar> ApplyDecorationsToText(
	const std::string& text,                                        // 文字列（UTF-8）
	const std::vector<C_TextDecoration>& decorations,               // 範囲の装飾の一覧
	int defaultFontSize,                                            // 装飾が無い文字の大きさ
	float defaultR, float defaultG, float defaultB);                // 装飾が無い文字の色
std::vector<std::string> SplitByBrTag(const std::string& text);     // [br] で区切って、行ごとの文字列にする