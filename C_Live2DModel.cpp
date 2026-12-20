#include "C_Live2DModel.h"      // このファイルで中身を書くクラスの宣言
#include "Camera.h"             // g_Camera（描く前にカメラの行列を GPU に送る）

#include <algorithm>        // std::clamp・std::min・std::max・std::find・std::fill
#include <filesystem>       // std::filesystem（パスからフォルダ・ファイル名を取り出す、ファイルがあるか調べる）
#include <fstream>          // std::ifstream・std::ofstream（ファイルを読む・書く）
#include <malloc.h>         // _aligned_malloc・_aligned_free（境界をそろえてメモリを確保する）
#include <random>           // std::mt19937 など（まばたきの間隔をランダムに決める）
#include <regex>            // std::regex（正規表現。JSON の中から必要な部分を探す）
#include <sstream>          // 文字列のストリーム

// Cubism Core（Live2D 公式の SDK）
// ライブラリは Debug（MTd）/ Release（MT）で分かれている
// このプロジェクトの x64 は Debug・Release のどちらも /MTd で、_DEBUG も定義しているので、実際にはどちらでも MTd を使う
// 置き場所はプロジェクトの設定（追加のライブラリディレクトリ）に登録している
#include "assets/animation/Live2D/Core/include/Live2DCubismCore.h"      // Cubism Core の関数（csm～）と型
// _DEBUG が定義されていれば（Debug 用の設定なら）
#if defined(_DEBUG)
#pragma comment(lib, "Live2DCubismCore_MTd.lib")    // このライブラリをリンクする（#pragma comment(lib)：プロジェクトの設定に書かなくてもリンクできる）
// そうでなければ
#else
#pragma comment(lib, "Live2DCubismCore_MT.lib")     // Release 用のライブラリをリンクする
#endif

using namespace DirectX::SimpleMath;    // Vector3 などを「DirectX::SimpleMath::」を付けずに書けるようにする

// 名前の無い namespace：この中の関数は、このファイルの中だけで使える（ほかのファイルの同じ名前とぶつからない）
namespace
{
	// ================================================================================================================================================
	// Cubism Core のログをデバッグ出力へ流す
	// csmSetLogFunction に渡しておくと、Cubism Core が何か知らせたいときにこの関数を呼ぶ
	// ================================================================================================================================================
	void CubismLog(const char* message)
	{
		OutputDebugStringA("[Live2D] ");    // Visual Studio の「出力」に書く（どこからの出力か分かるように頭に付ける）
		OutputDebugStringA(message);        // 知らせの本文
		OutputDebugStringA("\n");           // 改行
	}

	// ================================================================================================================================================
	// ファイルを丸ごと読む（バイナリのまま out に入れる。開けなければ false）
	// ================================================================================================================================================
	bool ReadAllBytes(const std::string& path, std::vector<char>& out)
	{
		std::ifstream ifs(path, std::ios::binary);      // バイナリ（改行などを変換しない）で開く
		// 開けなければ
		if (!ifs)
		{
			return false;       // 失敗
		}
		out.assign(std::istreambuf_iterator<char>(ifs), std::istreambuf_iterator<char>());      // 最初から最後まで 1 バイトずつ読んで out に入れる（引数なしのイテレーターが「終わり」）
		return true;                                                                            // 成功
	}
}

// ================================================================================================================================================
// 読み込み
// ================================================================================================================================================

// ================================================================================================================================================
// 失敗したときの後始末
// 理由を覚えてデバッグ出力に書き、途中まで読み込んだものを解放して false を返す（return Fail("…"); と 1 行で書けるように）
// ================================================================================================================================================
bool C_Live2DModel::Fail(const std::string& message)
{
	lastError = message;                                            // 理由を覚える（GetLastError で取り出せる）
	OutputDebugStringA(("[Live2D] " + message + "\n").c_str());     // デバッグ出力に書く（c_str()：std::string を const char* に変換する）
	Release();                                                      // 途中まで読み込んだものを解放する
	return false;                                                   // 失敗
}

// ================================================================================================================================================
// model3.json を読み込む
// 1. model3.json から moc3 と画像のファイル名を読み取る
// 2. moc3 を読み込み、モデルを作る
// 3. キャンバスの情報（中心と高さ）を読む
// 4. 画像を読み込む
// 5. メッシュごとに、頂点・インデックスバッファを作る
// 6. 描画の準備（シェーダー・マテリアル）
// 7. 表示名（cdi3.json）を読み、裏面も描く設定を作る
// ================================================================================================================================================
bool C_Live2DModel::Load(const std::string& model3JsonPath)
{
	Release();                          // 前に読み込んだものがあれば解放する
	csmSetLogFunction(CubismLog);       // Cubism Core のログを CubismLog で受け取る。何か知らせたいときにCubismlogを呼び出すように登録

	// ---------- 1. model3.json から moc3 と画像のファイル名を読み取る ----------
	std::vector<char> jsonBytes;    // model3.json の中身（バイト）

	// model3JsonPathを関数で読み込んで、jsonBytesに結果を入れる。結果が入らない場合、処理を行う
	if (!ReadAllBytes(model3JsonPath, jsonBytes))
	{
		return Fail("model3.json が開けません: " + model3JsonPath);     // 失敗
	}
	std::string json(jsonBytes.begin(), jsonBytes.end());           // バイトを文字列にする（正規表現で探すため）

	// 正規表現とは
	// 探したい文字の形を記号で書く方法
	// "Moc"などの形を探し、""の中のファイル名だけを取り出している

	std::filesystem::path baseDir = std::filesystem::path(model3JsonPath).parent_path();      // model3.json があるフォルダ（中に書かれたファイル名は、ここからの場所）

	std::smatch m;      // 正規表現で見つかった部分（m[1] が 1 つ目の ( ) の中）
	// "Moc": "～.moc3" が見つからなければ（\\s* は空白が 0 個以上、([^\"]+) は " 以外の文字の並び = ファイル名）
	if (!std::regex_search(json, m, std::regex("\"Moc\"\\s*:\\s*\"([^\"]+)\"")))
	{
		return Fail("model3.json に Moc がありません");     // 失敗
	}
	std::string mocPath = (baseDir / m[1].str()).string();      // moc3 のパス（fs::path どうしの / でフォルダとファイル名をつなぐ）

	// "Textures": [ "a.png", "b.png" ] の中身
	std::vector<std::string> texturePaths;      // 画像のパスの一覧

	// "Textures": [ … ] が見つかれば（[^\\]]* は ] 以外の文字の並び = [ ] の中身）
	if (std::regex_search(json, m, std::regex("\"Textures\"\\s*:\\s*\\[([^\\]]*)\\]")))
	{
		std::string list = m[1].str();      // [ ] の中身
		std::regex item("\"([^\"]+)\"");    // " で囲まれた部分（ファイル名 1 つ）
		// list の中で item に合う部分を、見つかった順に 1 つずつ（sregex_iterator：見つかった部分を順にたどる。引数なしが「終わり」）
		for (auto it = std::sregex_iterator(list.begin(), list.end(), item); it != std::sregex_iterator(); ++it)
		{
			std::filesystem::path p = baseDir / (*it)[1].str();      // 画像のパス（(*it)[1] は " の中のファイル名）

			// 書かれた場所に無ければ、model3.json と同じフォルダを探す
			// （書き出したときのフォルダ構成から画像だけ移動していることがあるため）
			if (!std::filesystem::exists(p))
			{
				p = baseDir / p.filename();     // フォルダを外したファイル名だけで探し直す
			}
			texturePaths.push_back(p.string());     // 一覧に加える
		}
	}

	// ---------- 2. moc3 を読み込み、モデルを作る ----------
	std::vector<char> mocBytes;     // moc3 の中身（バイト）
	// 読めないか、空なら
	if (!ReadAllBytes(mocPath, mocBytes) || mocBytes.empty())
	{
		return Fail("moc3 が開けません: " + mocPath);       // 失敗
	}
	const unsigned int mocSize = static_cast<unsigned int>(mocBytes.size());    // moc3 の大きさ（バイト）

	// moc3 は 64 バイト境界、モデルは 16 バイト境界に置く決まりがある（std::vector では境界がそろわないので、別に確保してコピーする）
	mocMemory = _aligned_malloc(mocSize, csmAlignofMoc);    // 境界をそろえてメモリを確保する（csmAlignofMoc = 64）
	memcpy(mocMemory, mocBytes.data(), mocSize);            // 読んだ中身をコピーする

	// moc3 のバージョンが、この SDK が読める一番新しいものより新しければ
	if (csmGetMocVersion(mocMemory, mocSize) > csmGetLatestMocVersion())
	{
		return Fail("moc3 のバージョンが新しすぎます（SDK を更新してください）");       // 失敗
	}
	// 中身が正しい形になっていなければ
	if (!csmHasMocConsistency(mocMemory, mocSize))
	{
		return Fail("moc3 が壊れています: " + mocPath);     // 失敗
	}

	moc = csmReviveMocInPlace(mocMemory, mocSize);      // mocMemory の中身をそのまま使える形にする（InPlace：新しくメモリを確保せず、その場で使う）
	// できなければ
	if (moc == nullptr)
	{
		return Fail("moc3 を読み込めません");       // 失敗
	}

	const unsigned int modelSize = csmGetSizeofModel(moc);              // モデルに必要なメモリの大きさ
	modelMemory = _aligned_malloc(modelSize, csmAlignofModel);          // 境界をそろえてメモリを確保する（csmAlignofModel = 16）
	model = csmInitializeModelInPlace(moc, modelMemory, modelSize);     // 確保したメモリの中にモデルを作る
	// 作れなければ
	if (model == nullptr)
	{
		return Fail("モデルを作れません");      // 失敗
	}

	ReadCanvasInfo();		// キャンバスの情報を読む

	if (!LoadTexture(texturePaths))
	{
		return false;		// 失敗(理由の記録と解放は中野Failで済んでいる)
	}

	CreateMesh();	// メッシュとインデックスバッファの作成
	
	CreateShaderAndMaterial();	// シェーダーとマテリアルを作成


	// ---------- 7. 表示名（cdi3.json） ----------
	parameterNames.clear();     // パラメータの表示名を空にする
	// パラメータを 1 つずつ
	for (int i = 0; i < csmGetParameterCount(model); i++)
	{
		parameterNames.push_back(csmGetParameterIds(model)[i]);     // まずは ID を表示名にしておく（cdi3.json に名前があれば下で上書きする）
	}
	partNames.clear();      // パーツの表示名を空にする
	// パーツを 1 つずつ
	for (int i = 0; i < csmGetPartCount(model); i++)
	{
		partNames.push_back(csmGetPartIds(model)[i]);       // まずは ID を表示名にしておく
	}
	
	drawableHidden.assign(static_cast<int>(meshes.size()), false);        // メッシュはすべて表示する（assign：count 個を false にする）
	drawableHighlight.assign(static_cast<int>(meshes.size()), false);     // どのメッシュも目立たせない
	// "DisplayInfo": "～.cdi3.json" が見つかれば
	if (std::regex_search(json, m, std::regex("\"DisplayInfo\"\\s*:\\s*\"([^\"]+)\"")))
	{
		LoadDisplayInfo((baseDir / m[1].str()).string());       // cdi3.json から表示名を読む
	}

	D3D11_RASTERIZER_DESC rd{};                                                         // ラスタライザー（三角形をピクセルにする段階）の設定
	rd.FillMode = D3D11_FILL_SOLID;                                                     // 中を塗りつぶす
	rd.CullMode = D3D11_CULL_NONE;                                                      // 裏面も描く（裏向きの三角形を捨てない）
	rd.DepthClipEnable = TRUE;                                                          // 奥行きの範囲外は描かない（通常の設定）
	Renderer::GetDevice()->CreateRasterizerState(&rd, noCullState.GetAddressOf());      // 設定を作って noCullState に入れる（GetAddressOf：ComPtr の中身を入れてもらうためのアドレス）

	CreateClippingMaskStates();	// マスク用の設定を作る

	lastError.clear();      // 失敗の理由を空にする
	return true;            // 成功
}

// ================================================================================================================================================
// cdi3.json から、パラメータとパーツの表示名（Editor 上の名前）を読む
// cdi3.json：{ "Parameters": [ { "Id": "ParamEyeLOpen", "GroupId": "", "Name": "左目　開閉" }, ... ], "Parts": [...] }
// ================================================================================================================================================
void C_Live2DModel::LoadDisplayInfo(const std::string& cdi3JsonPath)
{
	std::vector<char> bytes;    // cdi3.json の中身（バイト）
	// 読めなければ
	if (!ReadAllBytes(cdi3JsonPath, bytes))
	{
		CubismLog("cdi3.json が無いので、パラメータは ID のまま表示します");    // デバッグ出力に知らせる
		return;                                                                 // ID のまま
	}
	std::string json(bytes.begin(), bytes.end());       // バイトを文字列にする

	// "Parameters": [ ... ] と "Parts": [ ... ] の中を、それぞれ別に見る（名前が混ざらないように）
	std::regex entry("\\{[^}]*\"Id\"\\s*:\\s*\"([^\"]+)\"[^}]*\"Name\"\\s*:\\s*\"([^\"]*)\"[^}]*\\}");      // { … "Id": "～" … "Name": "～" … } の 1 つ分（[1] が Id、[2] が Name）
	std::smatch m;                                                                                          // 見つかった部分
	// "Parameters": [ … ] が見つかれば
	if (std::regex_search(json, m, std::regex("\"Parameters\"\\s*:\\s*\\[([^\\]]*)\\]")))
	{
		std::string list = m[1].str();      // [ ] の中身
		// 1 つ分ずつ
		for (auto it = std::sregex_iterator(list.begin(), list.end(), entry); it != std::sregex_iterator(); ++it)
		{
			int index = FindParameter((*it)[1].str().c_str());      // Id からパラメータの番号を探す
			std::string name = (*it)[2].str();                      // 表示名
			// モデルにあるパラメータで、名前が空でなければ
			if (index >= 0 && !name.empty())
			{
				parameterNames[index] = name;       // 表示名を入れる
			}
		}
	}
	// "Parts": [ … ] が見つかれば
	if (std::regex_search(json, m, std::regex("\"Parts\"\\s*:\\s*\\[([^\\]]*)\\]")))
	{
		std::string list = m[1].str();      // [ ] の中身
		// 1 つ分ずつ
		for (auto it = std::sregex_iterator(list.begin(), list.end(), entry); it != std::sregex_iterator(); ++it)
		{
			int index = FindPart((*it)[1].str().c_str());       // Id からパーツの番号を探す
			std::string name = (*it)[2].str();                  // 表示名
			// モデルにあるパーツで、名前が空でなければ
			if (index >= 0 && !name.empty())
			{
				partNames[index] = name;    // 表示名を入れる
			}
		}
	}
}

bool C_Live2DModel::LoadTexture(const std::vector<std::string>& texturePaths)
{
	// ---------- 4. 画像 ----------
	// 画像のパスを 1 つずつ（const auto&：コピーせず、書き換えずに使う）
	for (const auto& path : texturePaths)
	{
		auto tex = std::make_unique<Texture>();     // 画像を作る（make_unique：new して unique_ptr に入れる）
		// 読み込めなければ
		if (!tex->Load(path))
		{
			return Fail("画像が開けません: " + path);       // 失敗
		}
		textures.push_back(std::move(tex));     // 一覧に加える（std::move：unique_ptr はコピーできないので、持ち主を移す）
	}
	// 画像が 1 枚も無ければ
	if (textures.empty())
	{
		return Fail("model3.json に Textures がありません");    // 失敗
	}

	return true;
}



// ================================================================================================================================================
// メッシュとインデックスバッファの作成
// ================================================================================================================================================
void C_Live2DModel::CreateMesh()
{
	// ---------- 5. メッシュごとの頂点・インデックスバッファ ----------
	csmUpdateModel(model);      // 一度計算しておく（頂点の数などを読むため）

	const int count = csmGetDrawableCount(model);                       // メッシュの数
	const int* vertexCounts = csmGetDrawableVertexCounts(model);        // メッシュごとの頂点の数（配列）
	const int* indexCounts = csmGetDrawableIndexCounts(model);          // メッシュごとのインデックスの数（配列）
	const unsigned short** indices = csmGetDrawableIndices(model);      // メッシュごとのインデックス（配列の配列。indices[メッシュ][何番目]）
	const int* textureIndices = csmGetDrawableTextureIndices(model);    // メッシュごとの使う画像の番号
	const int* maskCounts = csmGetDrawableMaskCounts(model);            // メッシュごとのクリッピングマスクの数
	const int* blendModes = csmGetDrawableBlendModes(model);            // メッシュごとの合成モード（0：通常、1：加算、2：乗算）

	meshes.resize(count);       // メッシュの数だけ用意する
	// メッシュを 1 枚ずつ
	for (int i = 0; i < count; i++)
	{
		DrawableMesh& mesh = meshes[i];                                                                 // このメッシュ（& なのでコピーではなく、meshes の中のものを直接さわる）
		mesh.textureIndex = std::clamp(textureIndices[i], 0, static_cast<int>(textures.size()) - 1);    // 使う画像の番号（std::clamp で、画像の数の範囲に収める）

		mesh.vertices.resize(std::max(vertexCounts[i], 1));     // 頂点の数だけ用意する（0 個だとバッファを作れないので、最低 1 個）
		// 頂点を 1 つずつ（auto&：書き換えるので & を付ける）
		for (auto& v : mesh.vertices)
		{
			v.normal = Vector3(0, 0, -1);       // 法線（手前向き。光の計算はしないので見た目には使わない）
			v.color = Color(1, 1, 1, 1);        // 色（白。Update で乗算色と不透明度を入れる）
		}
		mesh.vertexBuffer.Create(mesh.vertices);    // 頂点バッファを作る（位置と UV は Update で入れる）

		mesh.indices.assign(indices[i], indices[i] + indexCounts[i]);       // インデックスをコピーする（先頭のポインタから、数の分だけ）
		// インデックスが無ければ
		if (mesh.indices.empty())
		{
			mesh.indices.push_back(0);      // バッファを作れるように 1 つ入れておく
		}
		mesh.indexBuffer.Create(mesh.indices);      // インデックスバッファを作る

		// クリッピングマスクを覚える（Draw でマスクの形に切り抜く）
		mesh.masks.clear();     // 読み込み直したときのために空にする
		// マスクを 1 つずつ
		for (int k = 0; k < maskCounts[i]; k++)
		{
			const int maskIndex = csmGetDrawableMasks(model)[i][k];        // マスクにするメッシュの番号（masks[メッシュ][何番目]）
			// 範囲内なら
			if (maskIndex >= 0 && maskIndex < count)
			{
				mesh.masks.push_back(maskIndex);        // 加える
			}
		}
		// 反転マスク（マスクの外側に描く）なら
		if (maskCounts[i] > 0 && (csmGetDrawableConstantFlags(model)[i] & csmIsInvertedMask) != 0)
		{
			CubismLog("反転マスクは未対応です（通常のマスクとして描きます）");      // デバッグ出力に警告を出す
		}

		// この簡易版では描けないものがあれば知らせる
		// 通常以外の合成モードなら
		if (blendModes != nullptr && blendModes[i] != 0)
		{
			CubismLog("通常以外の合成モードは、加算以外は通常として描きます");      // デバッグ出力に警告を出す
		}
	}
	drawOrder.resize(count);    // 描く順番の配列も、メッシュの数だけ用意する（中身は Update で決める）
}

// ================================================================================================================================================
// キャンバスの情報をよむ
// ================================================================================================================================================
void C_Live2DModel::ReadCanvasInfo()
{
	// ---------- 3. キャンバスの情報 ----------
	// 原点（origin）はキャンバスの左上から測ったピクセル位置。頂点はそこを 0 とした「単位」で入っている（上がプラス）
	csmVector2 size, origin;                                        // キャンバスの大きさ（ピクセル）と原点の位置（ピクセル）
	float pixelsPerUnit = 1.0f;                                     // 1 単位が何ピクセルか
	csmReadCanvasInfo(model, &size, &origin, &pixelsPerUnit);       // キャンバスの情報を読む（& を付けて渡した変数に入れてくれる）
	canvasCenterX = (size.X * 0.5f - origin.X) / pixelsPerUnit;     // キャンバスの中心 X（原点から、右がプラスの単位）
	canvasCenterY = (origin.Y - size.Y * 0.5f) / pixelsPerUnit;     // キャンバスの中心 Y（原点から、上がプラスの単位。ピクセルは下がプラスなので引く順が逆）
	canvasHeight = size.Y / pixelsPerUnit;                          // キャンバスの高さ（単位）
	canvasAspect = (size.Y > 0.0f) ? size.X / size.Y : 1.0f;        // 横 / 縦（条件 ? A : B：条件が true なら A、false なら B。高さが 0 なら 1）
}

// ================================================================================================================================================
// シェーダーとマテリアルを作成
// ================================================================================================================================================
void C_Live2DModel::CreateShaderAndMaterial()
{
	// ---------- 6. 描画の準備 ----------
	shader.Create("shader/unlitTextureVS.hlsl", "shader/unlitTexturePS.hlsl");      // 光の計算をしない、画像をそのまま描くシェーダー

	material = std::make_unique<Material>();    // マテリアルを作る
	MATERIAL mtrl{};                            // マテリアルの設定（{}：すべて 0 で初期化する）
	mtrl.Diffuse = Color(1, 1, 1, 1);           // 色（白 = 画像の色のまま）
	mtrl.TextureEnable = true;                  // 画像を使う
	material->Create(mtrl);                     // 設定からマテリアルを作る
}

// ================================================================================================================================================
// マスク用の設定を作る
// ================================================================================================================================================
void C_Live2DModel::CreateClippingMaskStates()
{
	// ---------- 8. クリッピングマスク用の設定 ----------
// マスクを描くとき：奥行きは見ずに、描いた点のステンシルを 1 にする
	D3D11_DEPTH_STENCIL_DESC dsd{};                                 // 奥行き・ステンシルの設定
	dsd.DepthEnable = FALSE;                                        // 奥行きは比べない
	dsd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;               // 奥行きも書かない
	dsd.DepthFunc = D3D11_COMPARISON_ALWAYS;                        // （使わないが）いつでも通す
	dsd.StencilEnable = TRUE;                                       // ステンシルを使う
	dsd.StencilReadMask = 0xFF;                                     // 印のすべてのビットを読む
	dsd.StencilWriteMask = 0xFF;                                    // 印のすべてのビットを書く
	dsd.FrontFace.StencilFunc = D3D11_COMPARISON_ALWAYS;            // いつでも通す
	dsd.FrontFace.StencilPassOp = D3D11_STENCIL_OP_REPLACE;         // 通ったら印を基準値（1）にする
	dsd.FrontFace.StencilFailOp = D3D11_STENCIL_OP_KEEP;            // 通らなければそのまま
	dsd.FrontFace.StencilDepthFailOp = D3D11_STENCIL_OP_KEEP;       // 同上
	dsd.BackFace = dsd.FrontFace;                                   // 裏面も同じ（Live2D のメッシュは表裏が混ざる）
	Renderer::GetDevice()->CreateDepthStencilState(&dsd, maskWriteState.ReleaseAndGetAddressOf());     // 設定を作る（ReleaseAndGetAddressOf：前のものを解放してから入れてもらう）

	// 切り抜くメッシュを描くとき：印が 1 の点にだけ描く（印は書き換えない）
	dsd.StencilWriteMask = 0x00;                                    // 印は書かない
	dsd.FrontFace.StencilFunc = D3D11_COMPARISON_EQUAL;             // 印が基準値（1）と同じ点だけ通す
	dsd.FrontFace.StencilPassOp = D3D11_STENCIL_OP_KEEP;            // 通っても印はそのまま
	dsd.BackFace = dsd.FrontFace;                                   // 裏面も同じ
	Renderer::GetDevice()->CreateDepthStencilState(&dsd, maskTestState.ReleaseAndGetAddressOf());      // 設定を作る

	// 色を書き込まない合成（マスクは画面に描かず、印を付けるだけ）
	D3D11_BLEND_DESC bd{};                                          // 合成の設定（{}：すべて 0 = 色を書かない）
	bd.RenderTarget[0].BlendEnable = FALSE;                         // 合成しない
	bd.RenderTarget[0].RenderTargetWriteMask = 0;                   // 赤・緑・青・不透明度のどれも書かない
	Renderer::GetDevice()->CreateBlendState(&bd, noColorBlend.ReleaseAndGetAddressOf());               // 設定を作る

}

// ================================================================================================================================================
// 読み込んだものをすべて解放する（何も読み込んでいないときに呼んでも大丈夫）
// ================================================================================================================================================
void C_Live2DModel::Release()
{
	parameterNames.clear();         // パラメータの表示名
	partNames.clear();              // パーツの表示名
	drawableHidden.clear();         // 隠す設定
	drawableHighlight.clear();      // 目立たせる設定
	meshes.clear();                 // メッシュ（中のバッファも一緒に解放される）
	drawOrder.clear();              // 描く順番
	textures.clear();               // 画像（unique_ptr なので自動で delete される）
	material.reset();               // マテリアル（reset：unique_ptr の中身を delete して空にする）
	noCullState.Reset();            // 裏面も描く設定（Reset：ComPtr の中身を Release して空にする）

	// 先にnullptrにするのは、メモリという箱を消したときに消えた場所を指し続けないようにするため
	model = nullptr;    // モデルは modelMemory の中にあるので、ポインタを消すだけ
	moc = nullptr;      // moc も mocMemory の中にあるので、ポインタを消すだけ

	// モデルのメモリがあれば
	if (modelMemory)
	{
		_aligned_free(modelMemory);     // _aligned_malloc で確保したメモリは _aligned_free で解放する
		modelMemory = nullptr;          // 2 回解放しないように空にする
	}

	// moc3 のメモリがあれば
	if (mocMemory)
	{
		_aligned_free(mocMemory);       // 解放する
		mocMemory = nullptr;            // 空にする
	}
}

// ================================================================================================================================================
// パラメータ
// ================================================================================================================================================

// ================================================================================================================================================
// ID からパラメータの番号を探す（無ければ -1）
// ================================================================================================================================================
int C_Live2DModel::FindParameter(const char* id) const
{
	// モデルが無ければ
	if (!model)
	{
		return -1;      // 見つからない
	}
	const int count = csmGetParameterCount(model);      // パラメータの数
	const char** ids = csmGetParameterIds(model);       // ID の配列（ids[番号] が ID の文字列）
	// パラメータを 1 つずつ
	for (int i = 0; i < count; i++)
	{
		// ID が同じなら（strcmp：2 つの文字列が同じなら 0 を返す）
		if (strcmp(ids[i], id) == 0)
		{
			return i;       // その番号
		}
	}
	return -1;      // 見つからない
}

// ================================================================================================================================================
// パラメータの数（モデルが無ければ 0）
// ================================================================================================================================================
int C_Live2DModel::GetParameterCount() const
{
	return model ? csmGetParameterCount(model) : 0;     // モデルがあれば数、無ければ 0
}

// ================================================================================================================================================
// ここから下の Get～ は、番号が範囲内なら Cubism Core の配列から値を返し、範囲外なら代わりの値を返す
// （model && index >= 0 && index < 数 ? 配列[index] : 代わりの値）
// ================================================================================================================================================
const char* C_Live2DModel::GetParameterId(int index) const
{
	return (model && index >= 0 && index < GetParameterCount()) ? csmGetParameterIds(model)[index] : "";    // ID（範囲外なら空の文字列）
}

// ================================================================================================================================================
// パラメータの今の値（範囲外なら 0）
// ================================================================================================================================================
float C_Live2DModel::GetParameter(int index) const
{
	return (model && index >= 0 && index < GetParameterCount()) ? csmGetParameterValues(model)[index] : 0.0f;       // 今の値
}

// ================================================================================================================================================
// パラメータの最小値（範囲外なら 0）
// ================================================================================================================================================
float C_Live2DModel::GetParameterMin(int index) const
{
	return (model && index >= 0 && index < GetParameterCount()) ? csmGetParameterMinimumValues(model)[index] : 0.0f;    // 最小値
}

// ================================================================================================================================================
// パラメータの最大値（範囲外なら 1）
// ================================================================================================================================================
float C_Live2DModel::GetParameterMax(int index) const
{
	return (model && index >= 0 && index < GetParameterCount()) ? csmGetParameterMaximumValues(model)[index] : 1.0f;    // 最大値
}

// ================================================================================================================================================
// パラメータの初期値（範囲外なら 0）
// ================================================================================================================================================
float C_Live2DModel::GetParameterDefault(int index) const
{
	return (model && index >= 0 && index < GetParameterCount()) ? csmGetParameterDefaultValues(model)[index] : 0.0f;    // 初期値
}

// ================================================================================================================================================
// パラメータに Editor で付けた形（キーフォーム）の数（範囲外なら 0）
// ================================================================================================================================================
int C_Live2DModel::GetParameterKeyCount(int index) const
{
	return (model && index >= 0 && index < GetParameterCount()) ? csmGetParameterKeyCounts(model)[index] : 0;       // キーフォームの数
}

// ================================================================================================================================================
// パラメータの表示名（cdi3.json の名前。無ければ ID）
// ================================================================================================================================================
const char* C_Live2DModel::GetParameterName(int index) const
{
	// 表示名の一覧の範囲内なら
	if (index >= 0 && index < static_cast<int>(parameterNames.size()))
	{
		return parameterNames[index].c_str();       // 表示名
	}
	return GetParameterId(index);       // ID
}

// ================================================================================================================================================
// パラメータに値を入れる（範囲外の値は最小～最大に収める。番号が範囲外なら何もしない）
// ================================================================================================================================================
void C_Live2DModel::SetParameter(int index, float value)
{
	// モデルが無いか、番号が範囲外なら
	if (!model || index < 0 || index >= GetParameterCount())
	{
		return;     // 何もしない
	}
	csmGetParameterValues(model)[index] = std::clamp(value, GetParameterMin(index), GetParameterMax(index));    // 値の配列に直接書き込む（見た目に反映されるのは Update のあと）
}

// ================================================================================================================================================
// すべてのパラメータを初期値に戻す
// ================================================================================================================================================
void C_Live2DModel::ResetParameters()
{
	// パラメータを 1 つずつ
	for (int i = 0; i < GetParameterCount(); i++)
	{
		SetParameter(i, GetParameterDefault(i));    // 初期値を入れる
	}
}

// ================================================================================================================================================
// ID からパーツの番号を探す（無ければ -1）
// ================================================================================================================================================
int C_Live2DModel::FindPart(const char* id) const
{
	// モデルが無ければ
	if (!model)
	{
		return -1;      // 見つからない
	}
	const int count = csmGetPartCount(model);       // パーツの数
	const char** ids = csmGetPartIds(model);        // ID の配列
	// パーツを 1 つずつ
	for (int i = 0; i < count; i++)
	{
		// ID が同じなら
		if (strcmp(ids[i], id) == 0)
		{
			return i;       // その番号
		}
	}
	return -1;      // 見つからない
}

// ================================================================================================================================================
// パーツの不透明度を入れる（0～1 に収める。番号が範囲外なら何もしない）
// ================================================================================================================================================
void C_Live2DModel::SetPartOpacity(int index, float value)
{
	// モデルが無いか、番号が範囲外なら
	if (!model || index < 0 || index >= csmGetPartCount(model))
	{
		return;     // 何もしない
	}
	csmGetPartOpacities(model)[index] = std::clamp(value, 0.0f, 1.0f);      // 不透明度の配列に直接書き込む
}

// ================================================================================================================================================
// パーツの数（モデルが無ければ 0）
// ================================================================================================================================================
int C_Live2DModel::GetPartCount() const
{
	return model ? csmGetPartCount(model) : 0;      // モデルがあれば数、無ければ 0
}

// ================================================================================================================================================
// パーツの ID（範囲外なら空の文字列）
// ================================================================================================================================================
const char* C_Live2DModel::GetPartId(int index) const
{
	return (model && index >= 0 && index < GetPartCount()) ? csmGetPartIds(model)[index] : "";      // ID
}

// ================================================================================================================================================
// パーツの表示名（cdi3.json の名前。無ければ ID）
// ================================================================================================================================================
const char* C_Live2DModel::GetPartName(int index) const
{
	// 表示名の一覧の範囲内なら
	if (index >= 0 && index < static_cast<int>(partNames.size()))
	{
		return partNames[index].c_str();    // 表示名
	}
	return GetPartId(index);    // ID
}

// ================================================================================================================================================
// パーツの親のパーツの番号（一番上か、範囲外なら -1）
// ================================================================================================================================================
int C_Live2DModel::GetPartParent(int index) const
{
	return (model && index >= 0 && index < GetPartCount()) ? csmGetPartParentPartIndices(model)[index] : -1;    // 親の番号
}

// ================================================================================================================================================
// 表示名（cdi3.json の名前）からパーツの番号を探す。表示名に無ければ ID としても探す（無ければ -1）
// ================================================================================================================================================
int C_Live2DModel::FindPartByName(const std::string& name) const
{
	// パーツを 1 つずつ
	for (int i = 0; i < static_cast<int>(partNames.size()); i++)
	{
		// 表示名が同じなら
		if (partNames[i] == name)
		{
			return i;       // 見つかった
		}
	}
	return FindPart(name.c_str());      // ID として探す
}

// ================================================================================================================================================
// レイヤー（メッシュ）の表示
// ================================================================================================================================================

// ================================================================================================================================================
// メッシュの数
// ================================================================================================================================================
int C_Live2DModel::GetDrawableCount() const
{
	return static_cast<int>(meshes.size());     // 読み込んだときに作ったメッシュの数
}

// ================================================================================================================================================
// メッシュの ID（範囲外なら空の文字列）
// ================================================================================================================================================
const char* C_Live2DModel::GetDrawableId(int index) const
{
	return (model && index >= 0 && index < GetDrawableCount()) ? csmGetDrawableIds(model)[index] : "";      // ID
}

// ================================================================================================================================================
// ID からメッシュの番号を探す（無ければ -1）
// ================================================================================================================================================
int C_Live2DModel::FindDrawable(const char* id) const
{
	// メッシュを 1 枚ずつ
	for (int i = 0; i < GetDrawableCount(); i++)
	{
		// ID が同じなら
		if (strcmp(GetDrawableId(i), id) == 0)
		{
			return i;       // その番号
		}
	}
	return -1;      // 見つからない
}

// ================================================================================================================================================
// メッシュが入っているパーツの番号（どこにも入っていないか、範囲外なら -1）
// ================================================================================================================================================
int C_Live2DModel::GetDrawableParentPart(int index) const
{
	return (model && index >= 0 && index < GetDrawableCount()) ? csmGetDrawableParentPartIndices(model)[index] : -1;    // パーツの番号
}

// ================================================================================================================================================
// メッシュが、そのパーツ（の中のパーツも含む）に入っているか
// ================================================================================================================================================
bool C_Live2DModel::IsDrawableInPart(int drawable, int part) const
{
	// 親をたどって、そのパーツに行き着けば中に入っている（パーツの中のパーツにも対応）
	int p = GetDrawableParentPart(drawable);    // まずはメッシュが直接入っているパーツ
	// パーツがある間、親へたどっていく（guard：親子がぐるぐる回っていても、64 回で止める）
	for (int guard = 0; p >= 0 && guard < 64; guard++)
	{
		// 探しているパーツなら
		if (p == part)
		{
			return true;    // 入っている
		}
		p = GetPartParent(p);       // 1 つ上のパーツへ
	}
	return false;       // 一番上まで行っても見つからなかった
}

// ================================================================================================================================================
// メッシュをゲーム側で隠しているか（範囲外なら false）
// ================================================================================================================================================
bool C_Live2DModel::IsDrawableHidden(int index) const
{
	return index >= 0 && index < static_cast<int>(drawableHidden.size()) && drawableHidden[index];      // 範囲内で、隠す設定なら true
}

// ================================================================================================================================================
// すべてのメッシュを表示する
// ================================================================================================================================================
void C_Live2DModel::ResetLayerVisibility()
{
	std::fill(drawableHidden.begin(), drawableHidden.end(), false);     // 最初から最後まで false を入れる
}

// ================================================================================================================================================
// id がパーツなら中のメッシュすべて、メッシュならそのメッシュだけ、表示 / 非表示にする（見つからなければ false）
// ================================================================================================================================================
bool C_Live2DModel::SetLayerVisible(const std::string& id, bool visible)
{
	int part = FindPart(id.c_str());    // まずはパーツとして探す
	// パーツなら
	if (part >= 0)
	{
		// メッシュを 1 枚ずつ
		for (int i = 0; i < GetDrawableCount(); i++)
		{
			// そのパーツに入っていれば
			if (IsDrawableInPart(i, part))
			{
				drawableHidden[i] = !visible;       // 表示するなら隠さない、表示しないなら隠す
			}
		}
		return true;    // 見つかった
	}

	int drawable = FindDrawable(id.c_str());    // パーツでなければメッシュとして探す
	// メッシュなら
	if (drawable >= 0)
	{
		drawableHidden[drawable] = !visible;    // そのメッシュだけ切り替える
		return true;                            // 見つかった
	}
	return false;       // どちらにも無い
}

// ================================================================================================================================================
// メッシュ 1 枚だけを目立たせる（-1 なら解除）
// ================================================================================================================================================
void C_Live2DModel::SetHighlightDrawable(int index)
{
	// メッシュを 1 枚ずつ
	for (int i = 0; i < static_cast<int>(drawableHighlight.size()); i++)
	{
		drawableHighlight[i] = (i == index);    // 指定したメッシュだけ true（-1 ならどれも false）
	}
}

// ================================================================================================================================================
// パーツの中のメッシュすべてを目立たせる（-1 なら解除）
// ================================================================================================================================================
void C_Live2DModel::SetHighlightPart(int index)
{
	// メッシュを 1 枚ずつ
	for (int i = 0; i < static_cast<int>(drawableHighlight.size()); i++)
	{
		drawableHighlight[i] = (index >= 0 && IsDrawableInPart(i, index));      // そのパーツに入っていれば true
	}
}

// ================================================================================================================================================
// 更新：パラメータから頂点を計算し、頂点バッファに入れる
// ・Cubism Core にパラメータから頂点の位置を計算してもらう
// ・頂点の位置をキャンバスの中心が 0・高さが 1 になるように直し、UV・色と一緒に頂点バッファへ送る
// ・描く順番（Editor の描画順やパラメータで変わる）を並べ直す
// ================================================================================================================================================
void C_Live2DModel::Update()
{
	// モデルが無ければ
	if (!model)
	{
		return;     // 何もしない
	}

	csmUpdateModel(model);      // パラメータ・パーツの不透明度から、頂点の位置・不透明度・描く順番を計算する

	const int count = static_cast<int>(meshes.size());                          // メッシュの数
	const int* vertexCounts = csmGetDrawableVertexCounts(model);                // メッシュごとの頂点の数
	const csmVector2** positions = csmGetDrawableVertexPositions(model);        // メッシュごとの頂点の位置（positions[メッシュ][頂点]）
	const csmVector2** uvs = csmGetDrawableVertexUvs(model);                    // メッシュごとの頂点の UV（画像のどこを貼るか）
	const float* opacities = csmGetDrawableOpacities(model);                    // メッシュごとの不透明度
	const csmVector4* multiplyColors = csmGetDrawableMultiplyColors(model);     // メッシュごとの乗算色（Editor で設定した色。無いモデルでは nullptr）

	// メッシュを 1 枚ずつ
	for (int i = 0; i < count; i++)
	{
		DrawableMesh& mesh = meshes[i];                                                         // このメッシュ
		const int vc = std::min(vertexCounts[i], static_cast<int>(mesh.vertices.size()));       // 書き込む頂点の数（用意した数を超えないように）

		// メッシュ全体の色（乗算色と不透明度）
		Color meshColor(1, 1, 1, opacities[i]);     // 白で、不透明度だけ入れる
		// 乗算色があれば
		if (multiplyColors)
		{
			meshColor.x = multiplyColors[i].X;      // 赤
			meshColor.y = multiplyColors[i].Y;      // 緑
			meshColor.z = multiplyColors[i].Z;      // 青
		}

		// 頂点を 1 つずつ
		for (int v = 0; v < vc; v++)
		{
			// 位置：キャンバスの中心が 0 になるようにずらし、高さ 1 の大きさにそろえる（拡大は Draw で行う）
			mesh.vertices[v].position = Vector3(
				(positions[i][v].X - canvasCenterX) / canvasHeight,
				(positions[i][v].Y - canvasCenterY) / canvasHeight,
				0.0f);

			// UV：Live2D は下が 0、DirectX は上が 0 なので上下を反転する
			mesh.vertices[v].uv = Vector2(uvs[i][v].X, 1.0f - uvs[i][v].Y);
			mesh.vertices[v].color = meshColor;     // メッシュ全体の色
		}
		mesh.vertexBuffer.Modify(mesh.vertices);    // 計算した頂点を GPU のバッファに書き込む
	}

	// 描く順番（renderOrders[メッシュ番号] = 何番目に描くか）を、番号の並びに直す
	const int* renderOrders = csmGetRenderOrders(model);    // メッシュごとの、描く順番
	// メッシュを 1 枚ずつ
	for (int i = 0; i < count; i++)
	{
		const int order = renderOrders[i];      // このメッシュを何番目に描くか
		// 範囲内なら
		if (order >= 0 && order < count)
		{
			drawOrder[order] = i;       // order 番目に描くのは i 番のメッシュ
		}
	}

	csmResetDrawableDynamicFlags(model);    // 「この更新で変わった」印を消す（次の更新で変わったかを調べられるように）
}

// ================================================================================================================================================
// 描画
// ================================================================================================================================================

// ================================================================================================================================================
// モデルを描く
// 高さ 1 にそろえた頂点を、displayHeight の大きさに拡大して pos に置き、drawOrder の順（奥から）にメッシュを描く
// pos：キャンバスの中心を置く位置　displayHeight：キャンバスの高さ（ピクセル）　color：全体に掛ける色　flipX：左右反転するか
// ================================================================================================================================================
void C_Live2DModel::Draw(const Vector3& pos, float displayHeight, const Color& color, bool flipX)
{
	// モデルが無いか、メッシュが無ければ
	if (!model || meshes.empty())
	{
		return;     // 何もしない
	}

	ID3D11DeviceContext* context = Renderer::GetDeviceContext();    // 描画の命令を出す相手（デバイスコンテキスト）

	g_Camera.SetCamera(1);      // カメラの行列を GPU に送る（1：2D の画面のカメラ）

	// 高さ 1 にそろえた頂点を、表示する大きさに拡大して pos へ移す
	// 左右反転するなら横の拡大をマイナスにする（行列の * は、左の拡大をしてから右の移動をする）
	Matrix world = Matrix::CreateScale(flipX ? -displayHeight : displayHeight, displayHeight, 1.0f)
		* Matrix::CreateTranslation(pos.x, pos.y, pos.z);
	Renderer::SetWorldMatrix(&world);       // ワールド行列を GPU に送る
	Renderer::SetUV(0, 0, 1, 1);            // UV はそのまま使う（コマ割り用の設定を打ち消す）

	// 裏面も描く設定にする（終わったら元に戻す）
	Microsoft::WRL::ComPtr<ID3D11RasterizerState> prevState;    // 今の設定を取っておく入れ物
	context->RSGetState(prevState.GetAddressOf());              // 今の設定を取っておく
	context->RSSetState(noCullState.Get());                     // 裏面も描く設定にする（Get：ComPtr の中のポインタ）

	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);     // 頂点を 3 つずつ三角形として描く
	shader.SetGPU();                                                            // シェーダーを使う
	material->SetDiffuse(color);                                                // 全体に掛ける色
	material->SetGPU();                                                         // マテリアルを GPU に送る

	const csmFlags* dynamicFlags = csmGetDrawableDynamicFlags(model);       // メッシュごとの今の状態（見えているかなど。ビットの組み合わせ）
	const int* blendModes = csmGetDrawableBlendModes(model);                // メッシュごとの合成モード

	// ツールで目立たせているメッシュがあれば、それ以外を薄く描く
	const bool anyHighlight = std::find(drawableHighlight.begin(), drawableHighlight.end(), true) != drawableHighlight.end();       // true が 1 つでもあるか（見つからなければ end() が返る）

	// 描く順番に、メッシュの番号を 1 つずつ
	for (int i : drawOrder)
	{
		// 非表示のメッシュ（Editor の不透明度が 0 / ゲーム側で隠したもの）は描かない
		// （隠したメッシュでも、ツールで目立たせているときは、どれのことか分かるように描く）
		// （& csmIsVisible：「見えている」のビットだけ取り出す。0 なら見えていない）
		if ((dynamicFlags[i] & csmIsVisible) == 0 || (IsDrawableHidden(i) && !drawableHighlight[i]))
		{
			continue;       // 次のメッシュへ
		}

		// 目立たせているメッシュがあれば
		if (anyHighlight)
		{
			Color c = color;    // 全体に掛ける色
			// このメッシュが目立たせるものでなければ
			if (!drawableHighlight[i])
			{
				c.w *= 0.15f;       // 薄くする（不透明度を 15% に）
			}
			material->SetDiffuse(c);    // このメッシュの色
			material->SetGPU();         // GPU に送る
		}

		DrawableMesh& mesh = meshes[i];                                     // このメッシュ
		bool additive = (blendModes != nullptr && blendModes[i] == 1);      // 加算の合成モードか
		// 加算なら
		if (additive)
		{
			Renderer::SetBlendState(BS_ADDITIVE);       // 加算で描く（重ねると明るくなる）
		}

		// マスクで切り抜くメッシュなら
		if (!mesh.masks.empty())
		{
			DrawClipped(i);     // マスクの形に切り抜いて描く
		}
		// 切り抜かないなら
		else
		{
			DrawMesh(i);        // そのまま描く
		}

		// 加算にしていたら
		if (additive)
		{
			Renderer::SetBlendState(BS_ALPHABLEND);     // 通常（半透明）に戻す
		}
	}

	context->RSSetState(prevState.Get());       // 取っておいた設定に戻す
}

// ================================================================================================================================================
// メッシュ 1 枚を描く（画像・頂点・インデックスを GPU に送って描く。シェーダー・行列・色は Draw で送ってある）
// ================================================================================================================================================
void C_Live2DModel::DrawMesh(int index)
{
	DrawableMesh& mesh = meshes[index];                                                             // このメッシュ
	textures[mesh.textureIndex]->SetGPU();                                                          // 使う画像
	mesh.vertexBuffer.SetGPU();                                                                     // 頂点バッファ
	mesh.indexBuffer.SetGPU();                                                                      // インデックスバッファ
	Renderer::GetDeviceContext()->DrawIndexed(static_cast<UINT>(mesh.indices.size()), 0, 0);        // インデックスの数だけ描く
}

// このファイルの中だけで使うもの（クリッピングマスク用の、ステンシル付きの奥行きバッファ）
namespace
{
	// 画面の奥行きバッファはステンシルを持たない形式なので、切り抜くときだけ、ステンシル付きのバッファに差し替えて描く
	// 全モデルで 1 つを使い回す（描き込み先の大きさが変わったら作り直す）
	Microsoft::WRL::ComPtr<ID3D11DepthStencilView> g_ClipDepthView;     // ステンシル付きのバッファの窓口
	UINT g_ClipWidth = 0;                                               // 作ったときの横幅
	UINT g_ClipHeight = 0;                                              // 作ったときの高さ
	ID3D11Device* g_ClipDevice = nullptr;                               // 作ったときのデバイス（作り直されていたら、バッファも作り直す）

	// ================================================================================================================================================
	// 描き込み先（renderTarget）と同じ大きさの、ステンシル付きのバッファを用意する（用意できなければ nullptr）
	// ================================================================================================================================================
	ID3D11DepthStencilView* GetClipDepthView(ID3D11RenderTargetView* renderTarget)
	{
		// 描き込み先が無ければ
		if (renderTarget == nullptr)
		{
			return nullptr;     // 用意できない
		}

		// 描き込み先の画像から大きさを調べる
		Microsoft::WRL::ComPtr<ID3D11Resource> resource;                    // 描き込み先の画像
		renderTarget->GetResource(resource.GetAddressOf());                 // 取り出す
		Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;                    // 2D の画像として扱うための入れ物
		// 2D の画像でなければ
		if (FAILED(resource.As(&texture)))
		{
			return nullptr;     // 用意できない
		}
		D3D11_TEXTURE2D_DESC desc{};        // 画像の情報
		texture->GetDesc(&desc);            // 読む

		ID3D11Device* device = Renderer::GetDevice();       // 今のデバイス
		// 前に作ったものが、同じ大きさ・同じデバイスで使えるなら
		if (g_ClipDepthView && g_ClipWidth == desc.Width && g_ClipHeight == desc.Height && g_ClipDevice == device)
		{
			return g_ClipDepthView.Get();       // それを使う
		}

		// 作り直す
		g_ClipDepthView.Reset();                                // 前のものを手放す
		D3D11_TEXTURE2D_DESC depthDesc{};                       // ステンシル付きのバッファの設定
		depthDesc.Width = desc.Width;                           // 描き込み先と同じ横幅
		depthDesc.Height = desc.Height;                         // 描き込み先と同じ高さ
		depthDesc.MipLevels = 1;                                // ミップマップは使わない
		depthDesc.ArraySize = 1;                                // 1 枚
		depthDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;       // 奥行き 24 ビット ＋ ステンシル 8 ビット
		depthDesc.SampleDesc.Count = 1;                         // アンチエイリアスなし
		depthDesc.Usage = D3D11_USAGE_DEFAULT;                  // GPU で使う
		depthDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;         // 奥行き・ステンシルのバッファとして使う
		Microsoft::WRL::ComPtr<ID3D11Texture2D> depthTex;       // バッファの画像
		// 画像を作れなければ
		if (FAILED(device->CreateTexture2D(&depthDesc, nullptr, depthTex.GetAddressOf())))
		{
			return nullptr;     // 用意できない
		}
		// 窓口を作れなければ
		if (FAILED(device->CreateDepthStencilView(depthTex.Get(), nullptr, g_ClipDepthView.GetAddressOf())))
		{
			return nullptr;     // 用意できない
		}

		g_ClipWidth = desc.Width;       // 作ったときの大きさを覚える
		g_ClipHeight = desc.Height;     // 同上
		g_ClipDevice = device;          // 作ったときのデバイスを覚える
		return g_ClipDepthView.Get();   // 使う
	}
}

// ================================================================================================================================================
// マスクで切り抜いてメッシュ 1 枚を描く
// 1. 描き込み先はそのままで、奥行きバッファだけステンシル付きのものに差し替え、ステンシルを 0 にする
// 2. マスクのメッシュを「色は書かず、ステンシルに 1 を付ける」設定で描く
// 3. 切り抜くメッシュを「ステンシルが 1 の点にだけ描く」設定で描く
// 4. 奥行きバッファ・奥行きの設定・合成の設定を元に戻す
// ・マスクのメッシュは、不透明度が 0 でも、ゲーム側で隠していても形として使う（Editor と同じ。不透明度 0 のマスクで切り抜くことが多いため）
// ・切り抜くメッシュは画面の奥行きを見ずに描く（エフェクトのように、手前に重ねるものを想定）
// ================================================================================================================================================
void C_Live2DModel::DrawClipped(int index)
{
	ID3D11DeviceContext* context = Renderer::GetDeviceContext();    // 描画の命令を出す相手

	// 今の描き込み先と奥行きバッファを取っておく（Get 系は参照を 1 つ増やして返すので、ComPtr で受けて自動で手放す）
	Microsoft::WRL::ComPtr<ID3D11RenderTargetView> renderTarget;    // 描き込み先
	Microsoft::WRL::ComPtr<ID3D11DepthStencilView> prevDepth;       // 元の奥行きバッファ
	context->OMGetRenderTargets(1, renderTarget.GetAddressOf(), prevDepth.GetAddressOf());

	ID3D11DepthStencilView* clipDepth = GetClipDepthView(renderTarget.Get());      // ステンシル付きのバッファ
	// 用意できなければ（設定が作れていない場合も）
	if (clipDepth == nullptr || !maskWriteState || !maskTestState || !noColorBlend)
	{
		DrawMesh(index);    // 切り抜かずに描く
		return;             // 終わり
	}

	// 今の奥行きの設定と合成の設定を取っておく
	Microsoft::WRL::ComPtr<ID3D11DepthStencilState> prevDepthState;     // 奥行きの設定
	UINT prevStencilRef = 0;                                            // ステンシルの基準値
	context->OMGetDepthStencilState(prevDepthState.GetAddressOf(), &prevStencilRef);
	Microsoft::WRL::ComPtr<ID3D11BlendState> prevBlend;                 // 合成の設定
	float prevBlendFactor[4] = {};                                      // 合成の係数
	UINT prevSampleMask = 0;                                            // サンプルのマスク
	context->OMGetBlendState(prevBlend.GetAddressOf(), prevBlendFactor, &prevSampleMask);

	// ---------- 1. ステンシル付きのバッファに差し替え、ステンシルを 0 にする ----------
	ID3D11RenderTargetView* rtv = renderTarget.Get();                               // 描き込み先（そのまま）
	context->OMSetRenderTargets(1, &rtv, clipDepth);                                // 奥行きバッファだけ差し替える
	context->ClearDepthStencilView(clipDepth, D3D11_CLEAR_STENCIL, 1.0f, 0);        // ステンシルをすべて 0 にする

	// ---------- 2. マスクを描いて、ステンシルに 1 を付ける ----------
	context->OMSetBlendState(noColorBlend.Get(), nullptr, 0xFFFFFFFF);      // 色は書かない
	context->OMSetDepthStencilState(maskWriteState.Get(), 1);               // 描いた点の印を 1 にする
	// マスクを 1 つずつ
	for (int mask : meshes[index].masks)
	{
		DrawMesh(mask);     // 形だけ描く
	}

	// ---------- 3. 印が 1 の点にだけ、切り抜くメッシュを描く ----------
	context->OMSetBlendState(prevBlend.Get(), prevBlendFactor, prevSampleMask);     // 色の合成を元に戻す（通常・加算は Draw で決めたもの）
	context->OMSetDepthStencilState(maskTestState.Get(), 1);                        // 印が 1 の点にだけ描く
	DrawMesh(index);                                                                // 描く

	// ---------- 4. 元に戻す ----------
	ID3D11DepthStencilView* prev = prevDepth.Get();                             // 元の奥行きバッファ
	context->OMSetRenderTargets(1, &rtv, prev);                                 // 戻す
	context->OMSetDepthStencilState(prevDepthState.Get(), prevStencilRef);      // 奥行きの設定を戻す
}

// ================================================================================================================================================
// キャンバスの 横 / 縦
// ================================================================================================================================================
float C_Live2DModel::GetCanvasAspect() const
{
	return canvasAspect;    // Load で計算した値
}

// ================================================================================================================================================
// モーション（motion3.json）
// ================================================================================================================================================
// このファイルの中だけで使う関数
namespace
{
	// ================================================================================================================================================
	// "key": 数値 を探す（無ければ fallback）
	// ================================================================================================================================================
	float FindJsonNumber(const std::string& json, const char* key, float fallback)
	{
		std::smatch m;                                                                  // 見つかった部分
		std::regex re(std::string("\"") + key + "\"\\s*:\\s*(-?[0-9.eE+-]+)");          // "key" : 数字（-? はマイナスがあってもなくても、[0-9.eE+-]+ は数字・小数点・指数の並び）
		// 見つからなければ
		if (!std::regex_search(json, m, re))
		{
			return fallback;    // 初期値を返す
		}

		// 数字にできなければ例外が出るので、try で受け止める（"-" や "e" だけ、float に入らない大きな数字など）
		try
		{
			return std::stof(m[1].str());       // 数値にして返す（std::stof：文字列を float にする）
		}
		// 数字にできなかったら
		catch (...)
		{
			return fallback;    // 初期値を返す
		}
	}

	// ================================================================================================================================================
	// "key": true / false を探す（無ければ fallback）
	// ================================================================================================================================================
	bool FindJsonBool(const std::string& json, const char* key, bool fallback)
	{
		std::smatch m;                                                                  // 見つかった部分
		std::regex re(std::string("\"") + key + "\"\\s*:\\s*(true|false)");             // "key" : true か false
		return std::regex_search(json, m, re) ? (m[1].str() == "true") : fallback;      // 見つかれば "true" かどうかを返す
	}

	// ================================================================================================================================================
	// 3 次ベジェの 1 軸ぶん
	// a：始まりの点　b・c：途中の 2 つの制御点　d：終わりの点　s：0〜1 のどのあたりか → その位置の値を返す
	// ================================================================================================================================================
	float Bezier(float a, float b, float c, float d, float s)
	{
		float r = 1.0f - s;                                                                     // 残りの割合
		return r * r * r * a + 3.0f * r * r * s * b + 3.0f * r * s * s * c + s * s * s * d;     // 3 次ベジェの式（4 つの点を、s に応じた重みで混ぜる）
	}
}

// ================================================================================================================================================
// motion3.json を読み込む
// ・Meta から長さ・ループするか・ベジェの扱いを読む
// ・Curves の曲線を 1 本ずつ、動かすもの（Target）・ID・区間（Segments）に分けて読む
// ================================================================================================================================================
bool C_Live2DMotion::Load(const std::string& motion3JsonPath)
{
	*this = C_Live2DMotion();       // 自分を初期の状態に戻す（新しく作ったものを自分に代入する）
	path = motion3JsonPath;         // パスを覚える

	// 名前は「Sample_1.motion3.json」→「Sample_1」
	name = std::filesystem::path(motion3JsonPath).filename().string();       // フォルダを外したファイル名
	size_t dot = name.find('.');                                // 最初の . の位置（無ければ npos）
	// . があれば
	if (dot != std::string::npos)
	{
		name = name.substr(0, dot);     // 最初の . より前だけにする
	}

	std::vector<char> bytes;    // motion3.json の中身（バイト）
	// 読めなければ
	if (!ReadAllBytes(motion3JsonPath, bytes))
	{
		lastError = "motion3.json が開けません: " + motion3JsonPath;        // 理由を覚える
		OutputDebugStringA(("[Live2D] " + lastError + "\n").c_str());       // デバッグ出力に書く
		return false;                                                       // 失敗
	}
	std::string json(bytes.begin(), bytes.end());       // バイトを文字列にする

	// ---------- Meta ----------
	duration = FindJsonNumber(json, "Duration", 0.0f);                          // 長さ（秒）
	loop = FindJsonBool(json, "Loop", true);                                    // ループするか
	beziersRestricted = FindJsonBool(json, "AreBeziersRestricted", false);      // ベジェの時間の軸を直線として扱ってよいか

	// ---------- Curves ----------
	// 1 つの曲線は { "Target": "...", "Id": "...", "Segments": [ ... ] } の形
	// "Target" が出てくる位置で区切り、その間から Id と Segments を読む
	std::regex targetRe("\"Target\"\\s*:\\s*\"([^\"]+)\"");         // "Target": "～"
	std::regex idRe("\"Id\"\\s*:\\s*\"([^\"]+)\"");                 // "Id": "～"
	std::regex segRe("\"Segments\"\\s*:\\s*\\[([^\\]]*)\\]");       // "Segments": [ ～ ]

	std::vector<std::pair<size_t, std::string>> targets;    // "Target" が出てくる位置と、その中身（pair：2 つの値の組。first・second で取り出す）
	// "Target" を見つかった順に 1 つずつ
	for (auto it = std::sregex_iterator(json.begin(), json.end(), targetRe); it != std::sregex_iterator(); ++it)
	{
		targets.push_back({ static_cast<size_t>(it->position(0)), (*it)[1].str() });    // 見つかった位置と中身を加える
	}

	// 曲線を 1 本ずつ
	for (size_t t = 0; t < targets.size(); t++)
	{
		size_t begin = targets[t].first;                                                // この曲線の始まり（"Target" の位置）
		size_t end = (t + 1 < targets.size()) ? targets[t + 1].first : json.size();     // この曲線の終わり（次の "Target" の位置。最後の曲線ならファイルの終わり）

		// Editor が書き出すファイルは、どの曲線も Target → Id → Segments の順
		std::string block = json.substr(begin, end - begin);    // この曲線の部分だけ切り出す

		std::smatch m;                                      // 見つかった部分
		Curve curve;                                        // 読み込む曲線
		const std::string& target = targets[t].second;      // "Target" の中身
		// "Parameter" ならパラメータ、"PartOpacity" ならパーツの不透明度、それ以外は使わないもの（? : を 2 つ続けている）
		curve.target = (target == "Parameter") ? TargetType::Parameter
			: (target == "PartOpacity") ? TargetType::PartOpacity
			: TargetType::Other;

		// "Id" が見つかれば
		if (std::regex_search(block, m, idRe))
		{
			curve.id = m[1].str();      // 動かすパラメータ・パーツの ID
		}

		// "Segments" が見つからなければ
		if (!std::regex_search(block, m, segRe))
		{
			continue;       // この曲線は飛ばす
		}

		// 数字を順に読む
		std::vector<float> numbers;         // Segments の中の数字の並び
		std::string list = m[1].str();      // [ ] の中身
		const char* p = list.c_str();       // 今読んでいる文字の位置
		// 文字列の終わり（'\0'）まで
		while (*p)
		{
			char* next = nullptr;               // 数字を読み終わった次の位置
			float value = strtof(p, &next);     // p から数字を 1 つ読む（読めなければ next は p のまま）
			// 数字が読めなかったら
			if (next == p)
			{
				p++;            // 数字でない文字（, や改行）は飛ばす
				continue;       // 次の文字へ
			}
			numbers.push_back(value);       // 読めた数字を加える
			p = next;                       // 読み終わった次の位置へ
		}

		// 最初の 2 つが始まりの点。あとは「種類, 点…」の繰り返し
		// （種類 0：直線・2：ステップ・3：逆ステップは点 1 つ、1：ベジェは点 3 つ（制御点 2 つ + 終わりの点））
		// 数字が 2 つより少なければ
		if (numbers.size() < 2)
		{
			continue;       // この曲線は飛ばす
		}
		curve.points.push_back({ numbers[0], numbers[1] });     // 始まりの点（時刻, 値）
		size_t i = 2;                                           // 次に読む数字の位置
		bool broken = false;                                    // 途中で壊れていたか
		// 数字が残っている間
		while (i < numbers.size())
		{
			int type = static_cast<int>(numbers[i++]);      // 区間の種類（i++：使ってから 1 進める）
			int pointCount = (type == 1) ? 3 : 1;           // この区間で読む点の数（ベジェは 3 つ、それ以外は 1 つ）
			// 知らない種類か、点の数だけ数字が残っていなければ
			if (type < 0 || type > 3 || i + pointCount * 2 > numbers.size())
			{
				broken = true;      // 壊れている
				break;              // 読むのをやめる
			}
			curve.segments.push_back({ static_cast<SegmentType>(type), static_cast<int>(curve.points.size()) - 1 });    // 区間を加える（始まりは、今ある最後の点 = 前の区間の終わりの点）
			// 点の数だけ
			for (int k = 0; k < pointCount; k++)
			{
				curve.points.push_back({ numbers[i], numbers[i + 1] });     // 点（時刻, 値）を加える
				i += 2;                                                     // 2 つ読んだので 2 進める
			}
		}
		// 壊れていたら
		if (broken)
		{
			OutputDebugStringA(("[Live2D] motion3.json の曲線が途中で壊れています: " + curve.id + "\n").c_str());       // デバッグ出力に知らせる（読めたところまでは使う）
		}

		curves.push_back(std::move(curve));     // 曲線を加える（std::move：中の vector をコピーせずに移す）
	}

	// 曲線が 1 本も無ければ
	if (curves.empty())
	{
		lastError = "motion3.json に曲線がありません: " + motion3JsonPath;      // 理由を覚える
		OutputDebugStringA(("[Live2D] " + lastError + "\n").c_str());           // デバッグ出力に書く
		return false;                                                           // 失敗
	}

	loaded = true;      // 読み込めた
	return true;        // 成功
}

// ================================================================================================================================================
// モデルの中から、曲線が動かすパラメータ・パーツを探して番号を覚える（ID で毎回探すと遅いため）
// 見つからなかった ID は missingIds に入れる
// ================================================================================================================================================
void C_Live2DMotion::Bind(const C_Live2DModel& model)
{
	missingIds.clear();     // 見つからなかった ID を空にする
	// 曲線を 1 本ずつ
	for (auto& curve : curves)
	{
		// 動かすものの種類で分ける
		switch (curve.target)
		{
			case TargetType::Parameter:   curve.index = model.FindParameter(curve.id.c_str()); break;       // パラメータの番号を探す
			case TargetType::PartOpacity: curve.index = model.FindPart(curve.id.c_str()); break;            // パーツの番号を探す
			default:                      curve.index = -1; continue;                                       // 使わない種類は数えない（continue：下の「見つからない」に数えず、次の曲線へ）
		}

		// 見つからなければ
		if (curve.index < 0)
		{
			missingIds.push_back(curve.id);                                                                                 // 見つからなかった ID に加える
			OutputDebugStringA(("[Live2D] モーション " + name + " の " + curve.id + " がモデルにありません\n").c_str());    // デバッグ出力に知らせる
		}
	}
}

// ================================================================================================================================================
// 曲線の time 秒の時点の値を計算する
// time が入っている区間を探し、その区間の種類（直線・ステップ・逆ステップ・ベジェ）に合わせて値を出す
// restricted：true ならベジェの時間の軸を直線として扱う（計算が軽い）
// ================================================================================================================================================
float C_Live2DMotion::Curve::Evaluate(float time, bool restricted) const
{
	// 点が無ければ
	if (points.empty())
	{
		return 0.0f;    // 0
	}
	// 区間が無いか、最初の点より前なら
	if (segments.empty() || time <= points.front().time)
	{
		return points.front().value;    // 最初の点の値
	}

	// 区間を 1 つずつ
	for (const auto& seg : segments)
	{
		const Point& p0 = points[seg.start];                                                // 区間の始まりの点
		const int endIndex = seg.start + ((seg.type == SegmentType::Bezier) ? 3 : 1);       // 区間の終わりの点の番号（ベジェは 3 つ先、それ以外は 1 つ先）
		const Point& pEnd = points[endIndex];                                               // 区間の終わりの点

		// 終わりの点より後なら
		if (time > pEnd.time)
		{
			continue;       // まだ先の区間
		}

		const float length = pEnd.time - p0.time;                                   // 区間の長さ（秒）
		const float rate = (length > 0.0f) ? (time - p0.time) / length : 1.0f;      // 区間の中のどのあたりか（0〜1。長さが 0 なら 1）

		// 区間の種類で分ける
		switch (seg.type)
		{
			// 直線
			case SegmentType::Linear:
				return p0.value + (pEnd.value - p0.value) * rate;       // 2 つの値を rate の割合で混ぜる

			// ステップ（次の点までは始まりの値のまま）
			case SegmentType::Stepped:
				return (time >= pEnd.time) ? pEnd.value : p0.value;     // 終わりの時刻ちょうどなら終わりの値、それまでは始まりの値

			// 逆ステップ（区間に入った瞬間に次の点の値になる）
			case SegmentType::InverseStepped:
				return pEnd.value;      // 終わりの点の値

			// ベジェ（case の中で変数を作るので { } で囲む）
			case SegmentType::Bezier:
			{
				const Point& p1 = points[seg.start + 1];    // 1 つ目の制御点
				const Point& p2 = points[seg.start + 2];    // 2 つ目の制御点
				float s = rate;                             // ベジェの位置（0〜1）。restricted なら時間の割合をそのまま使う
				// 時間の軸を直線として扱わないなら
				if (!restricted)
				{
					// 時間の軸もベジェなので、その時刻になる位置 s を二分探索で求める
					float lo = 0.0f, hi = 1.0f;     // 探す範囲（最初は 0〜1 全体）
					// 24 回、範囲を半分にしていく（2 の 24 乗 ≒ 1600 万分の 1 まで絞れる）
					for (int n = 0; n < 24; n++)
					{
						s = (lo + hi) * 0.5f;       // 範囲の真ん中
						// 真ん中の時刻が求める時刻より前なら、後ろ半分を探す（lo = s）。そうでなければ前半分を探す（hi = s）
						if (Bezier(p0.time, p1.time, p2.time, pEnd.time, s) < time) lo = s;
						else hi = s;
					}
				}
				return Bezier(p0.value, p1.value, p2.value, pEnd.value, s);     // その位置の値
			}
		}
	}

	return points.back().value;     // 最後の点より後なら、最後の点の値
}

// ================================================================================================================================================
// time 秒の時点の値を、すべての曲線についてモデルに入れる
// ループするモーションは、長さで割った余りの時刻を使う（長さを過ぎたら最初に戻る）
// ================================================================================================================================================
void C_Live2DMotion::Apply(C_Live2DModel& model, float time) const
{
	// 読み込めていなければ
	if (!loaded)
	{
		return;     // 何もしない
	}

	float t = time;     // 使う時刻
	// ループするモーションで、長さがあれば
	if (loop && duration > 0.0f)
	{
		t = fmodf(time, duration);      // 長さで割った余り（fmodf：float の余り）
		// マイナスの時刻だと余りもマイナスになるので
		if (t < 0.0f)
		{
			t += duration;      // 0〜長さ に直す
		}
	}

	// 曲線を 1 本ずつ
	for (const auto& curve : curves)
	{
		// モデルに無いものなら
		if (curve.index < 0)
		{
			continue;       // 飛ばす
		}
		float value = curve.Evaluate(t, beziersRestricted);     // その時刻の値
		// パラメータなら
		if (curve.target == TargetType::Parameter)
		{
			model.SetParameter(curve.index, value);     // パラメータに入れる
		}
		// パーツの不透明度なら
		else if (curve.target == TargetType::PartOpacity)
		{
			model.SetPartOpacity(curve.index, value);       // パーツの不透明度に入れる
		}
	}
}

// ================================================================================================================================================
// 曲線ごとに「繰り返す」か「1 回だけ」かを分けて値を入れる
// loopIds に入っている ID の曲線は loopTime を長さで割った余りの時刻、それ以外は onceTime（長さを過ぎたら最後の値のまま）
// （Editor の「ループ」の設定は使わず、こちらで曲線ごとに決める）
// ================================================================================================================================================
void C_Live2DMotion::ApplySplit(C_Live2DModel& model, float loopTime, float onceTime, const std::vector<std::string>& loopIds) const
{
	// 読み込めていなければ
	if (!loaded)
	{
		return;     // 何もしない
	}

	float loopT = loopTime;     // 繰り返す曲線に使う時刻
	// 長さがあれば
	if (duration > 0.0f)
	{
		loopT = fmodf(loopTime, duration);      // 長さで割った余り
		// マイナスなら
		if (loopT < 0.0f)
		{
			loopT += duration;      // 0〜長さ に直す
		}
	}
	const float onceT = std::clamp(onceTime, 0.0f, std::max(duration, 0.0f));       // 1 回だけの曲線に使う時刻（0〜長さ に収める = 過ぎたら最後で止まる）

	// 曲線を 1 本ずつ
	for (const auto& curve : curves)
	{
		// モデルに無いものなら
		if (curve.index < 0)
		{
			continue;       // 飛ばす
		}
		const bool loops = std::find(loopIds.begin(), loopIds.end(), curve.id) != loopIds.end();    // この曲線の ID が loopIds に入っているか
		float value = curve.Evaluate(loops ? loopT : onceT, beziersRestricted);                     // 繰り返すなら loopT、そうでなければ onceT の時点の値
		// パラメータなら
		if (curve.target == TargetType::Parameter)
		{
			model.SetParameter(curve.index, value);     // パラメータに入れる
		}
		// パーツの不透明度なら
		else if (curve.target == TargetType::PartOpacity)
		{
			model.SetPartOpacity(curve.index, value);       // パーツの不透明度に入れる
		}
	}
}

// ================================================================================================================================================
// パラメータを動かす曲線の ID の一覧（ファイルに書かれた順）
// ================================================================================================================================================
std::vector<std::string> C_Live2DMotion::GetParameterCurveIds() const
{
	std::vector<std::string> ids;       // 返す一覧
	// 曲線を 1 本ずつ
	for (const auto& curve : curves)
	{
		// パラメータを動かす曲線なら
		if (curve.target == TargetType::Parameter)
		{
			ids.push_back(curve.id);    // 一覧に加える
		}
	}
	return ids;     // 一覧を返す
}

// ================================================================================================================================================
// 指定のパラメータを動かす曲線があるか
// ================================================================================================================================================
bool C_Live2DMotion::HasParameterCurve(const char* id) const
{
	// 曲線を 1 本ずつ
	for (const auto& curve : curves)
	{
		// パラメータを動かす曲線で、ID が同じなら（std::string と const char* は == で比べられる）
		if (curve.target == TargetType::Parameter && curve.id == id)
		{
			return true;    // ある
		}
	}
	return false;       // 無い
}

// ================================================================================================================================================
// 最後に値が変わる時刻（秒）
// 曲線ごとに、区間の点の値が 1 つでも違う（＝その区間で値が動く）最後の区間を探し、その区間の終わりの時刻を使う
// すべての曲線の中で一番遅い時刻を返す（Editor で、動きが終わったあとも長さを余らせて書き出したときの余白を除くため）
// 何も動かないモーションなら 0
// ================================================================================================================================================
float C_Live2DMotion::GetLastKeyTime() const
{
	float lastTime = 0.0f;      // 見つかった中で一番遅い時刻
	// 曲線を 1 本ずつ
	for (const auto& curve : curves)
	{
		// 区間を 1 つずつ
		for (const auto& segment : curve.segments)
		{
			const int last = segment.start + (segment.type == SegmentType::Bezier ? 3 : 1);     // 区間の最後の点（ベジェは制御点 2 つを挟むので +3、それ以外は +1）
			// 点が足りなければ（壊れたファイル）
			if (segment.start < 0 || last >= static_cast<int>(curve.points.size()))
			{
				continue;       // 飛ばす
			}

			bool moves = false;     // この区間で値が動くか
			// 区間の点を 1 つずつ（最初の点と比べる）
			for (int p = segment.start + 1; p <= last; p++)
			{
				// 値が違えば
				if (curve.points[p].value != curve.points[segment.start].value)
				{
					moves = true;       // 動く
					break;              // 調べるのをやめる
				}
			}
			// 動く区間なら
			if (moves)
			{
				lastTime = std::max(lastTime, curve.points[last].time);     // 区間の終わりの時刻で、一番遅いものを残す
			}
		}
	}
	return std::min(lastTime, duration);    // 長さを超えないようにする
}

// ================================================================================================================================================
// 自動まばたき
// ================================================================================================================================================
// このファイルの中だけで使う関数
namespace
{
	// ================================================================================================================================================
	// まばたきに使う乱数（初めて呼ばれたときに 1 回だけ作り、あとは同じものを使い回す）
	// ================================================================================================================================================
	std::mt19937& BlinkRandom()
	{
		static std::mt19937 rng(std::random_device{}());    // 乱数を作る（static：関数を抜けても消えない。random_device で毎回ちがう種を使う）
		return rng;                                         // 作った乱数を返す（& なのでコピーではなく同じもの）
	}
}

// ================================================================================================================================================
// 次のまばたきまでの時間を決めて、待つ段階にする
// allowDouble が true なら、doubleChance の確率で、すぐにもう 1 回まばたきする
// ================================================================================================================================================
void C_Live2DBlink::ScheduleNext(bool allowDouble)
{
	std::uniform_real_distribution<float> chance(0.0f, 1.0f);       // 0〜1 のランダムな数を出すもの

	// たまに続けてもう 1 回まばたきする
	if (allowDouble && chance(BlinkRandom()) < doubleChance)
	{
		waitTime = 0.12f;       // すぐに次のまばたき
	}
	// そうでなければ
	else
	{
		float lo = std::max(0.1f, std::min(intervalMin, intervalMax));      // 間隔の小さいほう（最小と最大を逆に入れても大丈夫なように。0.1 秒より短くはしない）
		float hi = std::max(lo, std::max(intervalMin, intervalMax));        // 間隔の大きいほう
		std::uniform_real_distribution<float> interval(lo, hi);             // lo〜hi のランダムな数を出すもの
		waitTime = interval(BlinkRandom());                                 // 次のまばたきまでの時間
	}
	phase = Phase::Waiting;     // 待つ段階へ
	timer = 0.0f;               // 時間を 0 から数える
}

// ================================================================================================================================================
// すぐにまばたきする（デバッグ用）
// ================================================================================================================================================
void C_Live2DBlink::BlinkNow()
{
	phase = Phase::Closing;     // 閉じる段階へ
	timer = 0.0f;               // 時間を 0 から数える
	hasStarted = true;          // 最初の Update で待ち時間を決め直さないように
}

// ================================================================================================================================================
// 時間を進め、目の開き具合（1 = 開いている、0 = 閉じている）を返す
// 待つ → 閉じる（だんだん 0 へ）→ 閉じたまま → 開く（だんだん 1 へ）→ 待つ … を繰り返す
// ================================================================================================================================================
float C_Live2DBlink::Update(float delta)
{
	// 初めての Update なら
	if (!hasStarted)
	{
		ScheduleNext(false);    // 1 回目のまばたきまでの時間を決める（続けてもう 1 回はしない）
		hasStarted = true;      // 決めた
	}

	// まばたきしない設定なら
	if (!enabled)
	{
		eyeOpen = 1.0f;     // 開いたまま
		return eyeOpen;     // 開き具合を返す
	}

	timer += delta;     // 時間を進める

	// 今の段階で分ける
	switch (phase)
	{
		// 待つ
		case Phase::Waiting:
			eyeOpen = 1.0f;     // 開いている
			// 待ち時間が過ぎたら
			if (timer >= waitTime)
			{
				phase = Phase::Closing;     // 閉じる段階へ
				timer = 0.0f;               // 時間を 0 から数える
			}
			break;

		// 閉じる
		case Phase::Closing:
			eyeOpen = 1.0f - std::min(timer / std::max(closeTime, 0.001f), 1.0f);       // 閉じる時間をかけて 1 → 0（0 で割らないように、最低 0.001 秒）
			// 閉じる時間が過ぎたら
			if (timer >= closeTime)
			{
				phase = Phase::Closed;      // 閉じたままの段階へ
				timer = 0.0f;               // 時間を 0 から数える
			}
			break;

		// 閉じたまま
		case Phase::Closed:
			eyeOpen = 0.0f;     // 閉じている
			// 閉じたままの時間が過ぎたら
			if (timer >= closedTime)
			{
				phase = Phase::Opening;     // 開く段階へ
				timer = 0.0f;               // 時間を 0 から数える
			}
			break;

		// 開く
		case Phase::Opening:
			eyeOpen = std::min(timer / std::max(openTime, 0.001f), 1.0f);       // 開く時間をかけて 0 → 1
			// 開く時間が過ぎたら
			if (timer >= openTime)
			{
				eyeOpen = 1.0f;     // 開ききる
				// 2 回目のまばたきのあとは続けない（すぐの 2 回目なら waitTime は 0.12 秒なので false になる）
				ScheduleNext(waitTime > 0.2f);
			}
			break;
	}

	return eyeOpen;     // 開き具合を返す
}

// ================================================================================================================================================
// まばたきの設定をファイルから読む（開けなければ false）
// 書式：「名前=値」を 1 行ずつ（# で始まる行と、= の無い行は飛ばす）
// ================================================================================================================================================
bool C_Live2DBlink::Load(const std::string& path)
{
	std::ifstream ifs(path);    // ファイルを開く
	// 開けなければ
	if (!ifs)
	{
		return false;       // 失敗（今の値のまま）
	}
	std::string line;       // 読んだ 1 行
	// 1 行ずつ、最後まで
	while (std::getline(ifs, line))
	{
		size_t eq = line.find('=');     // = の位置
		// = が無いか、# で始まる行なら（= があれば line は空ではないので line[0] を見ても大丈夫）
		if (eq == std::string::npos || line[0] == '#')
		{
			continue;       // 飛ばす
		}
		std::string key = line.substr(0, eq);       // = より前（名前）
		float value = 0.0f;                         // = より後（値）
		// 数値に変換してみる（try：中で失敗が起きたら catch へ飛ぶ）
		try
		{
			value = std::stof(line.substr(eq + 1));     // = より後を float にする（数字でなければ失敗する）
		}
		// どんな失敗でも（...：種類を問わない）
		catch (...)
		{
			continue;       // この行は飛ばす
		}

		// 名前に合う値に入れる（知らない名前なら何もしない）
		if (key == "intervalMin") intervalMin = value;
		else if (key == "intervalMax") intervalMax = value;
		else if (key == "closeTime") closeTime = value;
		else if (key == "closedTime") closedTime = value;
		else if (key == "openTime") openTime = value;
		else if (key == "doubleChance") doubleChance = value;
		else if (key == "enabled") enabled = (value != 0.0f);
	}
	return true;    // 成功
}

// ================================================================================================================================================
// まばたきの設定をファイルに保存する（開けなければ false）
// ================================================================================================================================================
bool C_Live2DBlink::Save(const std::string& path) const
{
	std::ofstream ofs(path);    // ファイルを開く（無ければ作り、あれば上書きする）
	// 開けなければ
	if (!ofs)
	{
		return false;       // 失敗
	}
	ofs << "# Live2D の自動まばたきの設定（秒）\n";     // 説明の行（読むときは飛ばす）
	ofs << "enabled=" << (enabled ? 1 : 0) << "\n";     // まばたきするか（1 / 0）
	ofs << "intervalMin=" << intervalMin << "\n";       // 間隔の最小
	ofs << "intervalMax=" << intervalMax << "\n";       // 間隔の最大
	ofs << "closeTime=" << closeTime << "\n";           // 閉じる時間
	ofs << "closedTime=" << closedTime << "\n";         // 閉じたままの時間
	ofs << "openTime=" << openTime << "\n";             // 開く時間
	ofs << "doubleChance=" << doubleChance << "\n";     // 続けてもう 1 回の確率
	return true;                                        // 成功
}
