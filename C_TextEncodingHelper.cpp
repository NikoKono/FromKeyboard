#include "C_TextEncodingHelper.h"       // このファイルで中身を書く関数・クラスの宣言

#include <fstream>      // std::ifstream（フォント名のファイルを読む）

C_FontNames g_FontNames;    // フォント名の一覧の本体（.h の extern はこれを指す）

// =================================================================
// UTF-8の文字列を、1文字ずつのwchar_t配列に変換する
// UTF-8 は 1 文字が 1 ～ 4 バイトなので、先頭のバイトを見て 1 文字分ずつ切り出して変換する
// =================================================================
std::vector<wchar_t> Utf8ToWideChars(const std::string& utf8Text)
{
	std::vector<wchar_t> result;    // 結果

	size_t i = 0;       // 今読んでいる位置（バイト）
	// 文字列の最後まで
	while (i < utf8Text.size())
	{
		unsigned char c = utf8Text[i];      // 1 バイト目
		int charLen = 1;                    // この文字が何バイトか

		// 0xxxxxxx なら 1 バイト
		if ((c & 0x80) == 0x00)      charLen = 1;
		// 110xxxxx なら 2 バイト
		else if ((c & 0xE0) == 0xC0) charLen = 2;
		// 1110xxxx なら 3 バイト（日本語の多く）
		else if ((c & 0xF0) == 0xE0) charLen = 3;
		// 11110xxx なら 4 バイト
		else if ((c & 0xF8) == 0xF0) charLen = 4;

		// 文字列の最後で途切れていたら
		if (i + charLen > utf8Text.size())
		{
			charLen = static_cast<int>(utf8Text.size() - i);    // 残りのバイト数にする
		}

		std::string oneChar = utf8Text.substr(i, charLen);      // 1 文字分のバイト

		int wsize = MultiByteToWideChar(CP_UTF8, 0, oneChar.c_str(), (int)oneChar.size(), NULL, 0);     // 変換後の文字数を先に調べる
		std::wstring wch(wsize, 0);                                                                     // その数の箱
		MultiByteToWideChar(CP_UTF8, 0, oneChar.c_str(), (int)oneChar.size(), &wch[0], wsize);          // 変換する

		// 変換できたら
		if (!wch.empty())
		{
			result.push_back(wch[0]);       // 結果に加える
		}

		i += charLen;       // 次の文字へ
	}

	return result;      // 結果を返す
}

// =================================================================
// フォント名をファイルから読み込む（1 行 = 1 つ。空の行は飛ばす）
// =================================================================
void C_FontNames::Load(const std::string& filepath)
{
	names.clear();      // 前の一覧を消す

	std::ifstream ifs(filepath);    // ファイルを開く
	// 開けなかったら
	if (!ifs)
	{
		OutputDebugStringA("フォント名ファイルが見つかりません\n");     // Visual Studio の出力ウィンドウに知らせる
		return;                                                         // 一覧は空のまま
	}

	std::string line;       // 読んだ 1 行
	// 1 行ずつ読む
	while (std::getline(ifs, line))
	{
		// 空の行でなければ
		if (!line.empty())
		{
			names.push_back(line);      // 一覧に加える
		}
	}
}

// =================================================================
// index 番目のフォント名を返す（範囲の外なら "Unknown"）
// =================================================================
const char* C_FontNames::Get(int index) const
{
	// 範囲の外なら
	if (index < 0 || index >= (int)names.size())
	{
		return "Unknown";       // 知らない名前
	}

	return names[index].c_str();    // その名前（c_str：const char* にする）
}

// =================================================================
// フォント名の数
// =================================================================
int C_FontNames::Count() const
{
	return (int)names.size();       // 一覧の数
}


// EnumFontFamiliesEx で呼ばれる、コールバック関数
// フォントが 1 つ見つかるたびに Windows から呼ばれ、lParam で渡した一覧に名前を加える（1 を返すと列挙を続ける）
static int CALLBACK EnumFontFamExProc(
	const LOGFONTW* lpelfe,         // 見つかったフォントの情報
	const TEXTMETRICW* lpntme,      // フォントの大きさなどの情報（使わない）
	DWORD FontType,                 // フォントの種類（使わない）
	LPARAM lParam)                  // EnumFontFamiliesExW に渡した値（ここでは名前の一覧へのポインタ）
{
	std::vector<std::wstring>* fontList = reinterpret_cast<std::vector<std::wstring>*> (lParam);    // 名前の一覧に戻す

	std::wstring name = lpelfe->lfFaceName;     // フォント名

	// @ で始まるフォント名は、縦書き用の重複データなのでスキップする
	if (!name.empty() && name[0] == L'@')
	{
		return 1;       // 列挙を継続
	}

	// 重複を避ける
	for (auto& existing : *fontList)
	{
		// もう一覧にあれば
		if (existing == name)
		{
			return 1;       // 加えずに列挙を継続
		}
	}

	fontList->push_back(name);      // 一覧に加える
	return 1;                       // 列挙を継続
}

// =================================================================
// システムにインストールされている、日本語フォント名の一覧を取得（UTF-8 の文字列で返す）
// =================================================================
std::vector<std::string> C_FontNames::GetInstalledJapaneseFontNames()
{
	std::vector<std::wstring> wideNames;    // 見つかったフォント名（ワイド文字列）

	HDC hdc = GetDC(NULL);      // 画面全体のキャンバスを借りる

	LOGFONTW lf = {};                   // 探すフォントの条件
	lf.lfCharSet = SHIFTJIS_CHARSET;    // 日本語の文字が入っているフォント

	EnumFontFamiliesExW(hdc, &lf, EnumFontFamExProc, reinterpret_cast<LPARAM>(&wideNames), 0);      // 条件に合うフォントを 1 つずつ EnumFontFamExProc に渡してもらう

	ReleaseDC(NULL, hdc);       // 借りたキャンバスを返す

	std::vector<std::string> result;    // 結果（UTF-8）
	// 名前を 1 つずつ
	for (auto& wname : wideNames)
	{
		int size = WideCharToMultiByte(CP_UTF8, 0, wname.c_str(), (int)wname.size(), NULL, 0, NULL, NULL);      // UTF-8 にしたときのバイト数を先に調べる
		std::string utf8name(size, 0);                                                                          // その数の箱
		WideCharToMultiByte(CP_UTF8, 0, wname.c_str(), (int)wname.size(), &utf8name[0], size, NULL, NULL);      // UTF-8 にする
		result.push_back(utf8name);                                                                             // 結果に加える
	}

	return result;      // 結果を返す
}