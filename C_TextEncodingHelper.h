#pragma once                // このヘッダーを 1 回だけ読み込む
#include <string>           // std::string
#include <vector>           // std::vector
#include <Windows.h>        // MultiByteToWideChar などの文字コードの変換

// UTF-8の文字列を、1文字ずつのwchar_t配列に変換する
std::vector<wchar_t> Utf8ToWideChars(const std::string& utf8Text);

// =================================================================
// C_FontNames クラス
// ImGui のフォント選びで使う、フォント名の一覧（save/font_names.txt から読む）
// =================================================================
class C_FontNames
{
	private:
		std::vector<std::string>names;      // フォント名の一覧（ファイルの 1 行 = 1 つ）

	public:
		void Load(const std::string& filepath);     // ファイルから読み込む（空の行は飛ばす）
		const char* Get(int index) const;           // index 番目の名前（範囲の外なら "Unknown"）
		int Count() const;                          // 名前の数

		std::vector<std::string> GetInstalledJapaneseFontNames();       // システムにインストールされている、日本語フォント名の一覧を取得
};

extern C_FontNames g_FontNames;     // どこからでも使える 1 つだけのフォント名の一覧（本体は .cpp にある）