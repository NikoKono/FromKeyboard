#pragma once                        // このヘッダーを 1 回だけ読み込む
#include "system/imgui/imgui.h"     // ImU32・IM_COL32（ImGui の色）

// ================================================================================================================================================
// 個性の曲線グラフで使う色と、その凡例（デバッグ用）
// グラフの描画と凡例の両方でここの色を使うことで、色と説明が必ず一致するようにしている
// ================================================================================================================================================
namespace GraphColor
{
	constexpr ImU32 BACKGROUND   = IM_COL32( 30,  30,  35, 255);    // 背景（IM_COL32：赤・緑・青・透明度を 0～255 で）
	constexpr ImU32 GRID         = IM_COL32( 70,  70,  80, 255);    // 目盛り
	constexpr ImU32 BASELINE     = IM_COL32(110, 110, 110, 255);    // 基準線 y = x
	constexpr ImU32 AVERAGE      = IM_COL32(255, 200,  80, 200);    // 平均値
	constexpr ImU32 CURVE        = IM_COL32(100, 200, 255, 255);    // 感情の曲線
	constexpr ImU32 POINT        = IM_COL32(100, 200, 255, 255);    // 中間地点
	constexpr ImU32 POINT_ACTIVE = IM_COL32(255, 255, 255, 255);    // 選択中の中間地点
	constexpr ImU32 CURRENT_LINE = IM_COL32(255, 120, 120, 255);    // 現在のセリフ
	constexpr ImU32 PROBE        = IM_COL32(200, 130, 255, 255);    // Probe で指定した位置
}

// 凡例 1 項目分
struct C_GraphLegendItem
{
	const char* name;           // 色の名前（プルダウンに表示）
	ImU32 color;                // 色
	const char* description;    // 説明（補足として表示）
};

// 凡例の一覧を返す（outCount に項目数が入る）
const C_GraphLegendItem* GetPersonalityGraphLegend(int& outCount);
