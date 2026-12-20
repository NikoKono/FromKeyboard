#include "C_TextRenderer.h"             // このファイルで中身を書くクラスの宣言
#include "C_GameTime.h"                 // 1 フレームの時間（Delta）
#include "C_TextEncodingHelper.h"       // UTF-8 の文字列を 1 文字ずつのワイド文字に分ける（Utf8ToWideChars）

#include <algorithm>    // std::clamp
#include <cmath>        // sinf / cosf

// =================================================================
// 引数の text という日本語を含む文字列を受け取って
//		それを画像に変換する処理を行う関数
// =================================================================

// =================================================================
// GDIでテキストをビットマップ化し、Texture2Dに焼きこむ
//
// 指定された任意の文字列をテクスチャに変換する
// （① 文字列の大きさを測る → ② 白い文字を黒い下地に描く → ③ 明るさを透明度にして、色を文字色に置き換える）
// =================================================================
void C_TextRenderer::GenerateTextTexture(const std::string& text)
{
	// HDC
	// ｜絵を描くためのキャンバスの引換券の型
	HDC measureDC = CreateCompatibleDC(NULL);       // 文字列の実際のサイズを計測（測るためだけのキャンバス）

	// HFONT
	// ｜Windows 管理のフォントデータ
	// ｜図書館の本の貸し出しカード
	// ｜この番号のカードを見せることで本(フォント)を使えますよという引換券の型

	// CreateFontW
	// ｜こういう見た目のフォントがほしいという詳細な注文書をWindowsに提出する関数
	// 　｜フォントサイズ
	// 　｜文字の幅
	// 　｜文字の傾き角度
	// 　｜文字を並べる方向の角度
	// 　｜文字の太さ
	// 　｜斜体
	// 　｜下線
	// 　｜取り消し線
	// 　｜言語の文字セット
	// 　｜文字の形の再現度
	// 　｜描画から超えた場合の処理方法
	// 　｜文字の輪郭の滑らかさ
	// 　｜文字同士の間隔
	// 　｜どのフォントを使うか
	HFONT measureFont = CreateFontW(fontSize, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
		SHIFTJIS_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
		ANTIALIASED_QUALITY, DEFAULT_PITCH, fontName.c_str());

	// SelectObject
	// ｜キャンバスにこれから使う道具をセットする処理
	// ｜変数にとどめておくのは元に戻す処理を追加したときに使うため
	HFONT oldMeasureFont = (HFONT)SelectObject(measureDC, measureFont);

	std::wstring wtext = ConvertToWide(text);       // 渡された文字列を GDI が扱えるワイド文字列に変換する

	SIZE textSize = {};                                                                 // 測った大きさ（cx：幅、cy：高さ。ピクセル数）
	GetTextExtentPoint32W(measureDC, wtext.c_str(), (int)wtext.length(), &textSize);    // このフォントで文字列を書いたときの大きさを測る

	SelectObject(measureDC, oldMeasureFont);    // キャンバスのフォントを元に戻す（使っているフォントは削除できないため、先に外す）
	DeleteObject(measureFont);                  // 測るために作ったフォントを削除する
	DeleteDC(measureDC);                        // 測るために作ったキャンバスを削除する

	// 計測結果に余白を加えて実際に使うビットマップサイズを決定する
	const int paddingX = 20;    // 横の余白（左右合わせて）
	const int paddingY = 10;    // 縦の余白（上下合わせて）

	width = textSize.cx + paddingX;     // 文章全体の幅に左右の余白を足したものをビットマップの幅とする
	height = textSize.cy + paddingY;    // 文章全体の高さに上下の余白を足したものをビットマップの高さに設定


	// もし文字の幅が最低サイズより小さければ
	if (width < 100)
	{
		width = 100;    // 最低サイズに設定
	}

	// もし文字の高さが最低サイズより小さければ
	if (height < 40)
	{
		height = 40;    // 最低サイズに設定
	}

	// GDI でオフスクリーンのビットマップを用意
	HDC hdc = CreateCompatibleDC(NULL);     // 画面外で絵を描く準備をしている

	// 計算した width * height のサイズで実際に絵の色情報を記録する場所を確保する
	// GetDC(NULL) で画面全体のキャンバスを取り出し、それと同じ色の形式のビットマップを作るお手本にしている
	HBITMAP hBitmap = CreateCompatibleBitmap(GetDC(NULL), width, height);

	// 用意したキャンバスに絵を記録する場所を紐づける
	// これ以降、hdcに何か描くとその結果は hBitmapに記録される
	SelectObject(hdc, hBitmap);

	// 背景を黒で塗りつぶす（あとで明るさを透明度にするので、黒い所は透明になる）
	// ビットマップ全体を覆う四角形の範囲を指定
	RECT rect = { 0,0,width,height };

	// 黒色で塗りつぶすための絵の具を用意
	HBRUSH bgBrush = CreateSolidBrush(RGB(0, 0, 0));

	// 用意したブラシを使って指定した全体を黒く塗りつぶす
	// 透明度の計算専用の下地
	FillRect(hdc, &rect, bgBrush);

	// 塗りつぶしたブラシは不要のため削除
	DeleteObject(bgBrush);

	// これから文字を描く際、文字の背後に文字専用の背景色を敷かないようにする
	// 文字の周りに余計な四角い背景色がつかないようにしている
	SetBkMode(hdc, TRANSPARENT);

	// 常に白色で文字を書く
	// 白なら背景(黒)とのコントラストが最大になるため
	// その場所がどれくらい文字でおおわれているかを誤差なく判定できる
	// 実際に使いたい文字色は後でピクセルごとに別途上書き
	// :: は関数名の衝突を避けるため（Windows の SetTextColor を呼ぶことをはっきりさせる）
	::SetTextColor(hdc, RGB(255, 255, 255));

	//　hFont にこういう見た目のフォントがほしいという注文書を保存
	HFONT hFont = CreateFontW(fontSize, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
		SHIFTJIS_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
		ANTIALIASED_QUALITY, DEFAULT_PITCH, fontName.c_str());

	// 本番のキャンバスにこのフォントをセットする
	HFONT oldFont = (HFONT)SelectObject(hdc, hFont);

	// このキャンバスに実際に文字を描く本番の命令（左上 (0,0) から書く）
	TextOutW(hdc, 0, 0, wtext.c_str(), wtext.length());

	// 描画が終わったためhdcをもともとセットされていた古いフォントに戻す
	SelectObject(hdc, oldFont);

	// 描画のためだけに作った本番用のフォントを不要になったので削除
	DeleteObject(hFont);

	// ビットマップのピクセルデータを取得し、D3D11のテクスチャとして転送する
	// Texture2D側にこのピクセルデータを使ってテクスチャを作り直させる
	BITMAPINFO bmpInfo = {};                                // ビットマップの情報を格納するための設定書
	bmpInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);    // 設定書自体のデータサイズを指定
	bmpInfo.bmiHeader.biWidth = width;                      // ビットマップの幅(ピクセル数)を設定
	bmpInfo.bmiHeader.biHeight = -height;                   // ビットマップの高さを指定 「-」 なのは上下が逆になるのを防ぐ
	bmpInfo.bmiHeader.biPlanes = 1;                         // 色の面の数
	bmpInfo.bmiHeader.biBitCount = 32;                      // １ピクセル当たり、何ビットの色情報を使うか
	bmpInfo.bmiHeader.biCompression = BI_RGB;               // データが圧縮されているかどうか

	// ピクセルデータを受け取るためのバッファを用意する
	std::vector<BYTE> pixels(width * height * 4);

	// 実際にビットマップからピクセルデータを取り出す
	GetDIBits(hdc, hBitmap, 0, height, pixels.data(), &bmpInfo, DIB_RGB_COLORS);

	// 後始末
	DeleteObject(hBitmap);      // ビットマップを削除する
	DeleteDC(hdc);              // キャンバスを削除する

	// 白で描いた明るさを透明度として使い、実際の色は指定された文字色に置き換える
	for (int i = 0; i < width * height; i++ )
	{
		// GetDIBits で取得した直後の pixels はGDIのネイティブな並び順に
		// なっているため BGRA の順で並んでいる
		BYTE b = pixels[i * 4 + 0];     // １ピクセルごとの情報を保存
		BYTE g = pixels[i * 4 + 1];     // 緑（今は使っていない）
		BYTE r = pixels[i * 4 + 2];     // 赤

		// 白で描いているので、r,g,b はどれもその場所がどれくらい文字でおおわれているかを表す
		BYTE alpha = r;

		// 色の情報は GDI の描画結果を使わず、
		// ユーザーが指定した文字色に丸ごと置き換える
		// （テクスチャは R8G8B8A8 の形式で作るので、ここからは RGBA の順に入れる）
		pixels[i * 4 + 0] = static_cast<BYTE>(textColorR);      // 赤
		pixels[i * 4 + 1] = static_cast<BYTE>(textColorG);      // 緑
		pixels[i * 4 + 2] = static_cast<BYTE>(textColorB);      // 青

		// 透明度だけは白で描いた結果をそのまま使う
		pixels[i * 4 + 3] = alpha;
	}

	// もし文字のテクスチャが生成されていなければ
	if (textTex == nullptr)
	{
		textTex = new Texture2D();      // 新しく Texture2D を作成（2 回目からは同じものを使い回す）
	}

	// 完成したピクセルデータを使って
	// Texture2D 側に実際の D3D11 テクスチャを作らせる
	textTex->SetTextureFromPixels(pixels.data(), width, height);
	textTex->Init();    // テクスチャを画面に描画するための頂点バッファやシェーダーなどを準備する

	// オブジェクト自体の表示サイズも生成したテクスチャの実際のサイズに合わせて更新する
	scale = { static_cast<float>(width),static_cast<float>(height),1 };
}

// =================================================================
// 文字の装飾
// richLines（行ごとの、1 文字ごとの情報）から、全部の文字を 1 枚のテクスチャに描き込む
// ① 全体の大きさを測る → ② 1 文字ずつ白で描き、位置を記録する → ③ 文字ごとの色に置き換える
// =================================================================
void C_TextRenderer::GenerateRichTextTexture()
{
	// 文章内の全文字のテクスチャ内でのX座標範囲を記録したリストを初期化する
	charBoundsLines.clear();

	// もし文字が 1 行も無ければ
	if (richLines.empty())
	{
		return;     // 終了（テクスチャは前のまま）
	}

	// ---------- ①全体のサイズを計測する ----------
	HDC measureDC = CreateCompatibleDC(NULL);       // 測るためだけのキャンバス

	int maxLineWidth = 0;       // いちばん長い行の幅
	int lineHeight = 0;         // 1 行の高さ（いちばん大きい文字の高さ。全部の行で同じにする）

	// 1 行ずつ
	for (auto& line : richLines)
	{
		int totalWidth = 0;     // この行の幅

		// その行の 1 文字ずつ
		for (auto& tc : line)
		{
			HFONT measureFont = CreateFontW(tc.fontSize, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
				SHIFTJIS_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
				ANTIALIASED_QUALITY, DEFAULT_PITCH, fontName.c_str());
			HFONT oldMeasureFont = (HFONT)SelectObject(measureDC, measureFont);     // この文字の大きさのフォントをセットする

			SIZE charSize = {};                                                 // この文字の大きさ
			GetTextExtentPoint32W(measureDC, &tc.character, 1, &charSize);      // 1 文字だけ測る

			totalWidth += charSize.cx;      // 行の幅に足す
			// この文字がこれまでより高ければ、1 行の高さにする
			if (charSize.cy > lineHeight) lineHeight = charSize.cy;

			SelectObject(measureDC, oldMeasureFont);    // フォントを元に戻す
			DeleteObject(measureFont);                  // 測るために作ったフォントを削除する
		}

		// この行がこれまでより長ければ、いちばん長い行の幅にする
		if (totalWidth > maxLineWidth) maxLineWidth = totalWidth;
	}

	DeleteDC(measureDC);    // 測るためのキャンバスを削除する

	const int paddingX = 20;        // 横の余白（左右合わせて）
	const int paddingY = 10;        // 縦の余白（上下合わせて）
	const int lineSpacing = 8;      // 行と行の、間隔

	width = maxLineWidth + paddingX;                                            // いちばん長い行の幅に余白を足す
	height = (lineHeight + lineSpacing) * (int)richLines.size() + paddingY;     // （1 行の高さ + 行の間隔）× 行数に余白を足す

	char bufW[128];                                                                                                                     // デバッグの知らせを作る場所
	sprintf_s(bufW, "[this=%p] maxLineWidth=%d, width=%d, richLines.size()=%d\n", this, maxLineWidth, width, (int)richLines.size());    // 測った大きさを文字にする
	OutputDebugStringA(bufW);                                                                                                           // Visual Studio の出力ウィンドウに出す

	// 最低サイズより小さければ、最低サイズにする
	if (width < 100) width = 100;
	// 同じく高さ
	if (height < 40)  height = 40;

	// ---------- ②実際にビットマップへ描画する ----------
	HDC hdc = CreateCompatibleDC(NULL);                                         // 画面外で絵を描くキャンバス
	HBITMAP hBitmap = CreateCompatibleBitmap(GetDC(NULL), width, height);       // 絵を記録する場所（画面と同じ色の形式）
	SelectObject(hdc, hBitmap);                                                 // キャンバスに紐づける

	RECT rect = { 0,0,width,height };                   // ビットマップ全体
	HBRUSH bgBrush = CreateSolidBrush(RGB(0, 0, 0));    // 黒の絵の具
	FillRect(hdc, &rect, bgBrush);                      // 全体を黒く塗る（黒い所は透明になる）
	DeleteObject(bgBrush);                              // 絵の具を削除する

	SetBkMode(hdc, TRANSPARENT);                // 文字の後ろに背景色を敷かない
	::SetTextColor(hdc, RGB(255, 255, 255));    // 白で描く（明るさを透明度に使うため）

	struct CharRange { int startX; int startY; int endX; int endY; float r, g, b; };    // 1 文字が占める四角形と、その文字の色
	std::vector<CharRange> charRanges;                                                  // 全部の文字の四角形と色

	int currentY = paddingY / 2;    // 今の行の上端（上の余白の分だけ下から始める）
	const int lineCount = (int)richLines.size();    // 行数

	// 1 行ずつ
	for (int li = 0; li < lineCount; li++)
	{
		auto& line = richLines[li];             // この行
		int currentX = paddingX / 2;            // 次の文字の左端（左の余白の分だけ右から始める）
		std::vector<CharBounds> lineBounds;     // この行の、1 文字ずつのX範囲
		size_t firstRange = charRanges.size();  // この行の最初の文字の四角形の番号

		// 色を塗る四角形の上下（行の間隔・余白まで広げる。文字の形が 1 行の高さからはみ出しても、はみ出た所に同じ色が付くように）
		int colorTop = (li == 0) ? 0 : currentY - lineSpacing / 2;                                  // 1 行目は画像の上端から
		int colorBottom = (li == lineCount - 1) ? height : currentY + lineHeight + lineSpacing / 2; // 最後の行は画像の下端まで

		// その行の 1 文字ずつ
		for (auto& tc : line)
		{
			HFONT hFont = CreateFontW(tc.fontSize, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
				SHIFTJIS_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
				ANTIALIASED_QUALITY, DEFAULT_PITCH, fontName.c_str());

			HFONT oldFont = (HFONT)SelectObject(hdc, hFont);    // この文字の大きさのフォントをセットする

			int yOffset = lineHeight - tc.fontSize;     // 小さい文字ほど下へずらす（行の中で文字の下側をそろえる）
			// 大きさの差がマイナスなら（フォントの大きさより 1 行の高さが小さいとき）
			if (yOffset < 0) yOffset = 0;

			int startX = currentX;      // この文字の左端

			TextOutW(hdc, currentX, currentY + yOffset, &tc.character, 1);      // 1 文字描く

			SIZE charSize = {};                                         // この文字の大きさ
			GetTextExtentPoint32W(hdc, &tc.character, 1, &charSize);    // 1 文字だけ測る
			currentX += charSize.cx;                                    // 次の文字は、この文字の幅だけ右から

			lineBounds.push_back({ startX, currentX });                                                                 // この文字のX範囲を記録する
			charRanges.push_back({ startX, colorTop, currentX, colorBottom, tc.colorR, tc.colorG, tc.colorB });        // この文字の、色を塗る四角形と色を記録する

			SelectObject(hdc, oldFont);     // フォントを元に戻す
			DeleteObject(hFont);            // この文字のために作ったフォントを削除する
		}

		// この行に文字があれば、最初の文字は画像の左端から、最後の文字は右端まで色を塗る（左右にはみ出た所も同じ色にする）
		if (charRanges.size() > firstRange)
		{
			charRanges[firstRange].startX = 0;      // 最初の文字
			charRanges.back().endX = width;         // 最後の文字
		}
		charBoundsLines.push_back(lineBounds);      // この行のX範囲を記録する

		currentY += lineHeight + lineSpacing;       // 次の行へ
	}

	// ---------- ③ピクセルデータを取得し、文字ごとの色を適用する ----------
	BITMAPINFO bmpInfo = {};                                // ビットマップの情報（GenerateTextTexture と同じ）
	bmpInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);    // 設定書自体のデータサイズ
	bmpInfo.bmiHeader.biWidth = width;                      // 幅
	bmpInfo.bmiHeader.biHeight = -height;                   // 高さ（「-」で上から下の順にする）
	bmpInfo.bmiHeader.biPlanes = 1;                         // 色の面の数
	bmpInfo.bmiHeader.biBitCount = 32;                      // 1 ピクセル 32 ビット（4 バイト）
	bmpInfo.bmiHeader.biCompression = BI_RGB;               // 圧縮しない

	std::vector<BYTE> pixels(width * height * 4);                                   // ピクセルデータを受け取る場所
	GetDIBits(hdc, hBitmap, 0, height, pixels.data(), &bmpInfo, DIB_RGB_COLORS);    // ビットマップからピクセルデータを取り出す（BGRA の順）

	DeleteObject(hBitmap);      // ビットマップを削除する
	DeleteDC(hdc);              // キャンバスを削除する

	// 上から 1 行ずつ
	for (int y = 0; y < height; y++)
	{
		// 左から 1 ピクセルずつ
		for (int x = 0; x < width; x++)
		{
			int idx = (y * width + x) * 4;      // このピクセルのデータの位置（1 ピクセル 4 バイト）
			BYTE alpha = pixels[idx + 2];       // 白で描いた明るさを透明度にする（赤を使う。白なので青・緑も同じ）

			float cr = textColorR / 255.0f, cg = textColorG / 255.0f, cb = textColorB / 255.0f;      // どの文字にも入らない所は文字全体の色（前は白だったので、はみ出た所だけ白くなり、色が二重に見えた）
			// このピクセルを含む文字を探す
			for (auto& cRange : charRanges)
			{
				// このピクセルが、その文字の四角形の中なら
				if (x >= cRange.startX && x < cRange.endX && y >= cRange.startY && y < cRange.endY)
				{
					cr = cRange.r;      // その文字の色にする
					cg = cRange.g;      // 緑
					cb = cRange.b;      // 青
					break;              // 見つかったので探すのをやめる
				}
			}

			pixels[idx + 0] = static_cast<BYTE>(cr * 255);      // 赤（テクスチャは R8G8B8A8 なので RGBA の順に入れる）
			pixels[idx + 1] = static_cast<BYTE>(cg * 255);      // 緑
			pixels[idx + 2] = static_cast<BYTE>(cb * 255);      // 青
			pixels[idx + 3] = alpha;                            // 透明度
		}
	}

	// まだ文字のテクスチャが無ければ
	if (textTex == nullptr)
	{
		textTex = new Texture2D();      // 新しく作る（2 回目からは同じものを使い回す）
	}

	textTex->SetTextureFromPixels(pixels.data(), width, height);    // ピクセルデータから D3D11 のテクスチャを作る
	textTex->Init();                                                // 描画の準備をする

	scale = { static_cast<float>(width), static_cast<float>(height), 1 };       // 表示サイズをテクスチャの大きさに合わせる

	// 個別に動く文字があるかどうか（あれば 1 文字ずつ描画する）
	hasCharMotion = false;      // まず無いことにする
	// 1 行ずつ
	for (const auto& line : richLines)
	{
		// その行の 1 文字ずつ
		for (const auto& tc : line)
		{
			// 文字だけの動きがある、またはセリフ全体の動きの効き方が他の文字と違う文字がある
			if (tc.motion != 0 || tc.autoMotionWeight != 1.0f)
			{
				hasCharMotion = true;       // 1 文字ずつ描画する
			}
		}
	}
}

// ==============================================================================================================
// マルチバイト文字列 → ワイド文字列の変換ヘルパー
// （UTF-8 の std::string を、GDI が受け取れる std::wstring にする）
// ==============================================================================================================
std::wstring C_TextRenderer::ConvertToWide(const std::string& str)
{
	// 文字列が空の場合
	if (str.empty())
	{
		return std::wstring();      // すぐに返して終了
	}

	// 必要なワイド文字数を計算して代入
	// ｜最後の引数を NULL,0にすることで実際には変換せず、変換後に何文字になるかだけを先に計算してもらう
	// 　｜変換前の文字列の文字コード
	// 　｜変換方法
	// 　｜変換したい元の文字列そのもの
	// 　｜変換したい文字列が何バイトあるか
	// 　｜変換した結果をどこに書き込むか
	// 　｜書き込み先の箱のサイズ
	int size = MultiByteToWideChar(CP_UTF8, 0, str.c_str(), (int)str.size(), NULL, 0);

	// 計算した数分の空の箱を用意
	std::wstring wstr(size, 0);

	// 今度は実際に変換し、結果を用意しておいた箱に書き込む
	MultiByteToWideChar(CP_UTF8, 0, str.c_str(), (int)str.size(), &wstr[0], size);      // 実際に変換

	return wstr;    // 変換したワイド文字列を返す
}

// =================================================================
// 指定した文字番号の文字が、ワールド座標でどのX範囲にあるかを返す
// charIndex：文字番号（行をまたいだ通し番号）　outStartX：左端のX　outEndX：右端のX（無ければ false）
// =================================================================
bool C_TextRenderer::GetCharBoundsWorldX(int charIndex, float& outStartX, float& outEndX) const
{
	int globalIndex = 0;                            // 今見ている文字の通し番号
	float textureLeft = pos.x - scale.x / 2.0f;     // テクスチャの左端のワールド座標（中心から幅の半分だけ左）

	// 1 行ずつ
	for (auto& line : charBoundsLines)
	{
		// その行の 1 文字ずつ
		for (auto& bounds : line)
		{
			// 探している文字なら
			if (globalIndex == charIndex)
			{
				outStartX = textureLeft + bounds.startX;    // 左端（テクスチャ内の位置をワールド座標にする）
				outEndX = textureLeft + bounds.endX;        // 右端
				return true;                                // 見つかった
			}
			globalIndex++;      // 次の文字
		}
	}

	return false;       // 見つからなかった

	//// もし文字番号が0より下の場合もしくは
	//// 文字番号が文字総数のメモリサイズ以上の場合
	//if (charIndex < 0 || charIndex >= (int)charBoundsList.size())
	//{
	//	return false;	// 終了
	//}

	//// テクスチャ内のローカル座標(0~width)をワールド座標に変換する
	//float textureLeft = pos.x - scale.x / 2.0f;

	//// 表示する最小値X = テクスチャの左座標 + 選択された文章の charIndex の表示する一番左のX座標
	//outStartX = textureLeft + charBoundsList[charIndex].startX;

	//// 表示する最大値X = テクスチャの左座標 + 選択された文章の charIndex の表示する一番右のX座標
	//outEndX = textureLeft + charBoundsList[charIndex].endX;

	//return true;		// 終了
}

// =================================================================
// 初期化
// C_GameObject そのものの大きさを設定する
// =================================================================
void C_TextRenderer::Init()
{
	scale = { static_cast<float>(width),static_cast<float>(height),1 };     // 表示サイズをビットマップの大きさにする（文字の絵を作ると決め直す）
}

// =================================================================
// 更新処理
// テキスト文字列を変換するためのクラスのため特に記述なし
// =================================================================
void C_TextRenderer::Update()
{

}

// =================================================================
// 描画
// セリフ全体の動きを計算してから、次のどれかの方法で描く
// ｜個別に動く文字がある     … DrawPerChar で 1 文字ずつ
// ｜全文を表示              … テクスチャ 1 枚をそのまま
// ｜タイプライター演出の途中  … 行ごとに、見せてよい文字の右端までを切り出して
// =================================================================
void C_TextRenderer::Draw()
{
	// 表示しない設定なら
	if (!displayFlg)
	{
		return;     // 何もしない
	}

	// まだ文字の絵を作っていなければ
	if (textTex == nullptr)
	{
		return;     // 何もしない
	}

	DirectX::SimpleMath::Vector3 offset;                        // セリフ全体の動きでずらす量
	float alpha;                                                // セリフ全体の動きでの透明度（受け取るが、今は描画に使っていない）
	textMoves.Update(C_GameTime::Delta( ), offset, alpha);      // 時間を進めて、ずらす量と透明度を計算する

	// ---------- 個別に動く文字がある場合：1 文字ずつ描画する ----------
	if (hasCharMotion && !charBoundsLines.empty())
	{
		DrawPerChar(offset);    // 1 文字ずつ描く
		return;                 // 終わり
	}

	// ---------- 制限なし（通常表示）の場合 ----------
	if (visibleLineIndex < 0 || charBoundsLines.empty())
	{
		textTex->SetUVRatio(0.0f, 0.0f, 1.0f, 1.0f);            // テクスチャ全体を使う
		DirectX::SimpleMath::Vector3 drawPos = pos + offset;    // 動きの分だけずらした位置
		textTex->Draw(drawPos, rot, scale, color);              // 1 枚そのまま描く
		return;                                                 // 終わり
	}

	auto safeCopy = charBoundsLines;    // 行ごとのX範囲を写しておく（描いている途中で中身が変わっても困らないように）

	// ---------- タイプライター演出中：行ごとに、個別に、描画する ----------
	for (int li = 0; li <= visibleLineIndex && li < (int)charBoundsLines.size(); li++)
	{
		auto& lb = safeCopy[li];    // この行の、1 文字ずつのX範囲
		// 文字が無い行なら
		if (lb.empty())
		{
			continue;       // 次の行へ
		}

		// ---------- この行の、横方向の、表示範囲(endX)を、決める ----------
		int endX;       // この行で見せる右端（テクスチャ内のピクセル）

		// 今表示中の行より前の行なら
		if (li < visibleLineIndex)
		{
			// すでに、終わった、行：全部、見せる
			endX = lb.back().endX;      // 最後の文字の右端まで
		}
		// 今表示中の行なら
		else
		{
			// 今、表示中の、行：先頭から visibleCharInLine 文字分まで
			int visibleCount = visibleCharInLine;       // 見せる文字数
			// その行の文字数より多ければ
			if (visibleCount > (int)lb.size())
			{
				visibleCount = (int)lb.size();      // その行の文字数にする
			}
			// 見せる文字数が 0 以下なら
			if (visibleCount <= 0)
			{
				continue;       // まだ、1文字も、表示しない
			}

			endX = lb[visibleCount - 1].endX;       // 見せる最後の文字の右端まで

		}

		float uRatio = (float)endX / (float)width;      // テクスチャの幅のうち、見せる割合（0～1）
		// 1 より大きければ 1 にする
		if (uRatio > 1.0f) uRatio = 1.0f;
		// 0 より小さければ 0 にする
		if (uRatio < 0.0f) uRatio = 0.0f;

		char buf[256];      // デバッグの知らせを作る場所
		sprintf_s(buf, "[this=%p][行%d] charBoundsLines=%d, lb.size=%d, endX=%d, width=%d, uRatio=%.3f\n",
			this, li, (int)charBoundsLines.size(), (int)lb.size(), endX, width, uRatio);
		OutputDebugStringA(buf);    // Visual Studio の出力ウィンドウに出す（毎フレーム、行ごとに出る）

		// ---------- この行の、縦方向の、範囲(UV)を、決める ----------
		// charBoundsLinesと、同じ、順番で、行の、Y位置を、計算する必要がある
		// (height全体を、行数で、均等に、割っていると、仮定する)
		float lineHeightRatio = 1.0f / (float)charBoundsLines.size();       // 1 行分の高さの割合
		float vStart = lineHeightRatio * li;                                // この行の上端の割合

		// シェーダー側のUVは (元のuv + (u, v)) * (uw, vh) で計算されるため、
		// v には割合(vStart)ではなく「上から何マス目か」を渡す必要がある
		// 割合のまま渡すと vStart * lineHeightRatio の位置から切り出され、2行目以降が上にずれる
		float vCell = vStart / lineHeightRatio;     // 上から何マス目か（= li）

		textTex->SetUVRatio(0.0f, vCell, uRatio, lineHeightRatio);      // 左端から uRatio の幅、この行の高さだけ切り出す


		// ---------- この行の、見た目上の、位置と、大きさを、計算する ----------
		float lineScaleY = scale.y * lineHeightRatio;       // この行の高さ
		float lineScaleX = scale.x * uRatio;                // 見せる部分の幅

		//char buf2[128];
		//sprintf_s(buf2, "行%d: lineHeightRatio=%.3f, lineScaleY=%.1f, lineScaleX=%.1f, uRatio=%.3f\n",
		//	li, lineHeightRatio, lineScaleY, lineScaleX, uRatio);
		//OutputDebugStringA(buf2);

		DirectX::SimpleMath::Vector3 linePos = pos + offset;    // 動きの分だけずらした位置から考える（x・y はこのあと置き直す）

		// Y位置：行ごとに、下に、ずらす（中心基準なので、"上から、何行目か"で、調整する）
		float totalHeight = scale.y;                                                        // 全体の高さ
		float lineTopY = (totalHeight / 2.0f) - (lineHeightRatio * totalHeight * li);       // この行の上端（中心からの高さ）
		linePos.y = pos.y + lineTopY - (lineScaleY / 2.0f);                                 // この行の中心（上端から高さの半分だけ下）

		// X位置：幅が、縮んだ、分だけ、左にずらす（左端を、基準にするため）
		float widthDiff = scale.x - lineScaleX;     // 縮んだ幅
		linePos.x = pos.x - (widthDiff / 2.0f);     // 左端が全体の左端と同じになる中心

		DirectX::SimpleMath::Vector3 lineScale = { lineScaleX, lineScaleY, 1.0f };      // この行の大きさ

		textTex->Draw(linePos, rot, lineScale, color);      // この行を描く
	}
}
// =================================================================
// 1 文字ずつ描画する
// 文字ごとにテクスチャの切り出し範囲（UV）を決めて描くことで、
// 範囲に感情を付けた文字だけを震わせたり波打たせたりできる
// 行の縦の範囲は、通常の描画と同じく高さを行数で均等に分けたものを使う
// offset：セリフ全体の動きでずらす量
// =================================================================
void C_TextRenderer::DrawPerChar(const DirectX::SimpleMath::Vector3& offset)
{
	charMotionTime += C_GameTime::Delta( );     // 文字ごとの動きの時間を進める

	const int lineCount = (int)charBoundsLines.size();          // 行数
	const float lineHeightRatio = 1.0f / (float)lineCount;      // 1 行分の高さの割合
	const float lineHeight = scale.y * lineHeightRatio;         // 1 行の高さ
	const float textureLeft = pos.x - scale.x / 2.0f;           // テクスチャの左端
	const float textureTop = pos.y + scale.y / 2.0f;            // テクスチャの上端（y は上がプラス）

	int globalIndex = 0;    // [br] を除いたセリフ全体での文字の番号

	// 1 行ずつ
	for (int li = 0; li < lineCount; li++)
	{
		const auto& lb = charBoundsLines[li];       // この行の、1 文字ずつのX範囲

		// タイプライター演出中は、表示してよい文字数までにする
		int visibleCount = (int)lb.size();      // この行で見せる文字数（まずは全部）
		// タイプライター演出中なら
		if (visibleLineIndex >= 0)
		{
			// 今表示中の行より後の行なら
			if (li > visibleLineIndex)
			{
				break;      // まだ見せないので終わり
			}
			// 今表示中の行なら
			if (li == visibleLineIndex)
			{
				visibleCount = std::clamp(visibleCharInLine, 0, (int)lb.size());    // 見せる文字数（0 ～ その行の文字数に収める）
			}
		}

		// その行の 1 文字ずつ（見せない文字でも通し番号は進める）
		for (int ci = 0; ci < (int)lb.size(); ci++, globalIndex++)
		{
			// まだ見せない文字なら
			if (ci >= visibleCount)
			{
				continue;       // 描かない
			}

			const CharBounds& bounds = lb[ci];                          // この文字のX範囲
			float charWidth = (float)(bounds.endX - bounds.startX);     // この文字の幅
			// 幅が無い文字なら
			if (charWidth <= 0.0f)
			{
				continue;       // 描かない
			}

			// テクスチャから、この文字の部分だけを切り出す
			// （シェーダーは (元のuv + (u, v)) * (uw, vh) で計算するため、u・v は「何マス目か」で渡す）
			textTex->SetUVRatio((float)bounds.startX / charWidth, (float)li, charWidth / (float)width, lineHeightRatio);

			DirectX::SimpleMath::Vector3 charPos =
			{
				textureLeft + (bounds.startX + bounds.endX) * 0.5f,     // この文字の中心のX（左端と右端のまん中）
				textureTop - lineHeight * (li + 0.5f),                  // この行の中心のY
				pos.z                                                   // 奥行きはそのまま
			};

			DirectX::SimpleMath::Color charColor = color;       // この文字の色（点滅で透明度を変える）

			// この文字の情報があれば
			if (li < (int)richLines.size() && ci < (int)richLines[li].size())
			{
				const C_TextChar& tc = richLines[li][ci];       // この文字の情報
				float phase = (float)globalIndex;               // 動きのずれ（文字ごとに少しずつ違うタイミングで動かす）

				// セリフ全体の動き（自動）を、この文字での効き方の割合で加える
				charPos += offset * tc.autoMotionWeight;

				// この文字だけの動き（手動）。文字ごとに少しずつずらして、まとまって動かないようにする
				float manual = tc.motionStrength * tc.manualMotionWeight;

				// この文字だけの動きの種類で分ける
				switch (tc.motion)
				{
					// 震える
					case 1:
						charPos.x += sinf(charMotionTime * tc.motionSpeed * 10.0f + phase * 1.7f) * manual;     // 横に速く揺らす
						break;

					// 波打つ
					case 2:
						charPos.y += sinf(charMotionTime * tc.motionSpeed + phase * 0.6f) * manual;     // 縦にゆっくり揺らす
						break;

					// 点滅（だんだん薄くなったり濃くなったりする。割合が小さいほど変化も小さい）
					case 3:
						charColor.w *= 1.0f - tc.manualMotionWeight * (0.45f - 0.45f * cosf(charMotionTime * tc.motionSpeed + phase * 0.4f));       // 透明度を 1 ～ 0.1 の間で変える（割合が 1 のとき）
						break;

					// それ以外（動きなし）
					default:
						break;
				}
			}
			// この文字の情報が無ければ
			else
			{
				charPos += offset;      // セリフ全体の動きだけ加える
			}

			textTex->Draw(charPos, rot, { charWidth, lineHeight, 1.0f }, charColor);    // この文字を描く
		}
	}
}

// =================================================================
// ワールド座標の位置にある文字の通し番号を返す
// （行の左端より左や、テクスチャの上下の外なら -1。行の右端より右なら、その行の最後の文字）
// =================================================================
int C_TextRenderer::GetCharIndexAtWorld(float worldX, float worldY)const
{
	// まだ文字の位置を記録していなければ
	if (charBoundsLines.empty())
	{
		return -1;      // 無し
	}

	const int lineCount = (int)charBoundsLines.size();      // 行数
	const float lineHeight = scale.y / (float)lineCount;    // 1 行の高さ（高さを行数で均等に分ける）
	const float textureLeft = pos.x - scale.x / 2.0f;       // テクスチャの左端
	const float textureTop = pos.y + scale.y / 2.0f;        // テクスチャの上端

	// 何行目か（縦の位置で決める）
	float fromTop = textureTop - worldY;    // 上端から下へどれだけ離れているか
	// テクスチャの上下の外なら
	if (fromTop < 0.0f || fromTop >= scale.y)
	{
		return -1;      // 無し
	}
	int li = std::clamp((int)(fromTop / lineHeight), 0, lineCount - 1);     // 上から何行目か（0 ～ 行数 - 1 に収める）

	// その行より前の文字数
	int globalIndex = 0;    // この行の最初の文字の通し番号
	// その行より前の行を 1 行ずつ
	for (int i = 0; i < li; i++)
	{
		globalIndex += (int)charBoundsLines[i].size();      // その行の文字数を足す
	}

	const auto& lb = charBoundsLines[li];       // この行の、1 文字ずつのX範囲
	// 文字が無い行なら
	if (lb.empty())
	{
		return -1;      // 無し
	}

	float localX = worldX - textureLeft;    // テクスチャの左端からの横の位置

	// 行の左端より左なら選ばない
	if (localX < lb.front().startX)
	{
		return -1;      // 無し
	}

	// その行の 1 文字ずつ
	for (int ci = 0; ci < (int)lb.size(); ci++)
	{
		// その文字のX範囲の中なら
		if (localX >= lb[ci].startX && localX < lb[ci].endX)
		{
			return globalIndex + ci;    // その文字の通し番号
		}
	}

	// 行の右端より右なら、その行の最後の文字
	return globalIndex + (int)lb.size() - 1;
}

// =================================================================
// 通し番号の文字のワールド座標での中心と大きさを返す
// =================================================================
bool C_TextRenderer::GetCharRectWorld(int globalIndex, DirectX::SimpleMath::Vector3& outCenter, DirectX::SimpleMath::Vector3& outSize)const
{
	// 番号がマイナスか、まだ文字の位置を記録していなければ
	if (globalIndex < 0 || charBoundsLines.empty())
	{
		return false;       // 無し
	}

	const int lineCount = (int)charBoundsLines.size();      // 行数
	const float lineHeight = scale.y / (float)lineCount;    // 1 行の高さ
	const float textureLeft = pos.x - scale.x / 2.0f;       // テクスチャの左端
	const float textureTop = pos.y + scale.y / 2.0f;        // テクスチャの上端

	int index = globalIndex;    // 今見ている行の中での番号（行の文字数を引いていく）
	// 1 行ずつ
	for (int li = 0; li < lineCount; li++)
	{
		const auto& lb = charBoundsLines[li];       // この行の、1 文字ずつのX範囲
		// この行の中の文字なら
		if (index < (int)lb.size())
		{
			const CharBounds& bounds = lb[index];                                                                                   // その文字のX範囲
			outCenter = { textureLeft + (bounds.startX + bounds.endX) * 0.5f, textureTop - lineHeight * (li + 0.5f), pos.z };       // 中心（左端と右端のまん中、行の中心）
			outSize = { (float)(bounds.endX - bounds.startX), lineHeight, 1.0f };                                                   // 大きさ（文字の幅、1 行の高さ）
			return true;                                                                                                            // 見つかった
		}
		index -= (int)lb.size();    // この行の文字数を引いて、次の行へ
	}

	return false;       // 見つからなかった
}

// =================================================================
// 終了処理
// テクスチャのメモリリークをなくすために削除
// =================================================================
void C_TextRenderer::Uninit()
{
	// テキストテクスチャが生成されたままの場合
	if (textTex != nullptr)
	{
		textTex->Uninit();      // 削除処理（GPU のデータを解放する）
		delete textTex;         // テクスチャのオブジェクトを解放する
		textTex = nullptr;      // ポインタ参照を nullptr へ戻す
	}
}

// =================================================================
// 引数で指定された文字列をテクスチャにする
// =================================================================
void C_TextRenderer::SetText(const std::string& text)
{
	currentText = text;             // 指定された文字列を代入（Regenerate で使う）
	useRichText = false;            // 装飾なしの文字列を使っていることにする（Regenerate で使う）
	GenerateTextTexture(text);      // 代入された文字列を元にテクスチャを作成する
}

// =================================================================
// 指定された文字型の文字を装飾する
// 注意：絵を作る GenerateRichTextTexture は richLines を使うので、chars はここでは描かれない
// （前に SetRichTextLines で受け取った行のまま作り直される）
// =================================================================
void C_TextRenderer::SetRichText(const std::vector<C_TextChar>& chars)
{
	richChars = chars;              // 指定された文字を装飾文字として保持
	useRichText = true;             // 指定された文字は装飾文字をオンにする
	GenerateRichTextTexture();      // richLines からテクスチャを作り直す
}

// =================================================================
// 行ごとの、1 文字ごとの情報を受け取って、テクスチャにする
// =================================================================
void C_TextRenderer::SetRichTextLines(const std::vector<std::vector<C_TextChar>>& lines)
{
	richLines = lines;              // 行ごとの文字を保持
	useRichText = true;             // 装飾ありの文字を使っていることにする（Regenerate で使う）
	GenerateRichTextTexture();      // テクスチャを作る
}

// =================================================================
// フォントサイズを指定（作り直しはしない）
// =================================================================
void C_TextRenderer::SetFontSize(int size)
{
	fontSize = size;    // フォントサイズを指定サイズへ変更（SetText で使う）

	// 装飾文字数分（richChars だけを変える。絵を作るときに使う richLines は変わらない）
	for (auto& tc : richChars)
	{
		tc.fontSize = size;     // 装飾する文字のフォントを指定サイズへ変更
	}
}

// =================================================================
// フォント名変更（作り直しはしない）
// =================================================================
void C_TextRenderer::SetFontName(const std::string& name)
{
	// 指定された文字列をマルチバイト列からワイド文字列へ変更
	fontName = ConvertToWide(name);
}

// =================================================================
// フォントを変えた後に今のテキストで作り直すための再生成処理
// =================================================================
void C_TextRenderer::Regenerate()
{
	// もし装飾がオンになっている場合
	if (useRichText)
	{
		GenerateRichTextTexture();      // 装飾ありで作り直す（richLines から）
	}

	// そうでない場合は
	else
	{
		GenerateTextTexture(currentText);       // 装飾なしで作り直す（SetText で受け取った文字列から）
	}
}

// =================================================================
// フォントの色をセット（r・g・b は 0～1。作り直しはしない）
// =================================================================
void C_TextRenderer::SetFontColor(float r, float g, float b)
{
	textColorR = static_cast<int>(r * 255.0f);      // 赤（0～255 にする。SetText で使う）
	textColorG = static_cast<int>(g * 255.0f);      // 緑
	textColorB = static_cast<int>(b * 255.0f);      // 青

	// 装飾文字数分
	for (auto& tc : richChars)
	{
		tc.colorR = r;      // 赤
		tc.colorG = g;      // 緑
		tc.colorB = b;      // 青
	}

	// 絵を作るときに使う行ごとの文字も、同じ色にする
	// （前は richChars だけを変えていたので、Regenerate で作り直しても色が変わらなかった）
	for (auto& line : richLines)
	{
		// その行の 1 文字ずつ
		for (auto& tc : line)
		{
			tc.colorR = r;      // 赤
			tc.colorG = g;      // 緑
			tc.colorB = b;      // 青
		}
	}
}

// =================================================================
// 指定したテクスチャ内ローカルX座標が、何文字目に該当するかを返す
// （行は見ないので、最初の行から順に探して、最初に当たった文字になる）
// =================================================================
int C_TextRenderer::GetCharIndexAtX(float localX) const
{
	int globalIndex = 0;    // 今見ている文字の通し番号

	// セリフ文字分を繰り返し検索
	for (auto& line:charBoundsLines)
	{
		// その行の 1 文字ずつ
		for (auto& bounds : line)
		{
			// その文字のX範囲の中なら
			if (localX >= bounds.startX && localX < bounds.endX)
			{
				return globalIndex;     // その文字の通し番号
			}
			globalIndex++;      // 次の文字
		}
	}

	return -1;      // 見つからなかった
}

// =================================================================
// 文章内の文字数（全部の行の合計）
// =================================================================
int C_TextRenderer::GetCharCount() const
{
	int total = 0;      // 合計
	// 1 行ずつ
	for (auto& line : charBoundsLines)
	{
		total += (int)line.size();      // その行の文字数を足す
	}
	return total;       // 合計を返す
}

// =================================================================
// 文字情報を取得する
// 装飾ありなら richChars を、装飾なしなら SetText の文字列を 1 文字ずつ（今の色・大きさで）返す
// =================================================================
std::vector<C_TextChar> C_TextRenderer::GetRichChars() const
{
	// もし、すでに装飾済みのデータを持っている場合
	if (useRichText)
	{
		return richChars;       // SetRichText で受け取ったもの（SetRichTextLines の行は含まれない）
	}

	// もし通常テキストを使っている場合
	std::vector<C_TextChar> result;                                     // 返す一覧
	std::vector<wchar_t> wideChars = Utf8ToWideChars(currentText);      // 文字列を 1 文字ずつに分ける

	float r = textColorR / 255.0f;      // 赤（0～1 に戻す）
	float g = textColorG / 255.0f;      // 緑
	float b = textColorB / 255.0f;      // 青

	// 1 文字ずつ
	for (auto c : wideChars)
	{
		result.push_back(C_TextChar(c, r, g, b, fontSize));     // 今の色・大きさの文字として加える
	}

	return result;      // 一覧を返す
}

// =================================================================
// タイプライター演出：lineIndex 行目の、先頭から charInLine 文字までを見せる
// （それより前の行は全部見せ、後の行は見せない。lineIndex が -1 なら全文を見せる）
// =================================================================
void C_TextRenderer::SetVisibleCharCount(int lineIndex, int charInLine)
{
	visibleLineIndex = lineIndex;       // 今表示中の行
	visibleCharInLine = charInLine;     // その行で見せる文字数
}

// =================================================================
// その行の文字数を返す（無い行なら 0）
// =================================================================
int C_TextRenderer::GetCharCountInLine(int lineIndex) const
{
	// 無い行なら
	if (lineIndex < 0 || lineIndex >= (int)charBoundsLines.size())
	{
		return 0;       // 0
	}

	return (int)charBoundsLines[lineIndex].size();      // その行の文字数
}

// =================================================================
// 文章の行数を返す
// =================================================================
int C_TextRenderer::GetLineCount() const
{
	return (int)charBoundsLines.size();     // 記録した行の数
}
