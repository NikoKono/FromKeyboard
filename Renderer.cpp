
#include "Renderer.h"
#include "Application.h"
#include <wincodec.h>		// WIC（画像を PNG にして書く）
#include <wrl/client.h>		// ComPtr（COM の部品を、使い終わったら自動で Release する）
#pragma comment(lib, "windowscodecs.lib")	// WIC のライブラリ


using namespace DirectX::SimpleMath;

int Renderer::m_BackBufferWidth = 0;
int Renderer::m_BackBufferHeight = 0;


//Direct3Dのバージョン
D3D_FEATURE_LEVEL Renderer::m_FeatureLevel = D3D_FEATURE_LEVEL_11_0;

// デバイス＝DirectXの各種機能を作る ※ID3D11で始まるポインタ型の変数は、解放する必要がある
ID3D11Device* Renderer::m_pDevice{};
// コンテキスト＝描画関連を司る機能
ID3D11DeviceContext* Renderer::m_pDeviceContext{};
// スワップチェイン＝ダブルバッファ機能
IDXGISwapChain* Renderer::m_pSwapChain{};
// レンダーターゲット＝描画先を表す機能
ID3D11RenderTargetView* Renderer::m_pRenderTargetView{};
// デプスバッファ
ID3D11DepthStencilView* Renderer::m_pDepthStencilView{};

ID3D11Buffer* Renderer::m_pWorldBuffer{}; // ワールド行列
ID3D11Buffer* Renderer::m_pViewBuffer{}; // ビュー行列
ID3D11Buffer* Renderer::m_pProjectionBuffer{}; // プロジェクション行列

ID3D11Buffer * Renderer::m_pLightBuffer{};		//ライト設定（平行光源）
ID3D11Buffer * Renderer::m_pMaterialBuffer{};		//マテリアル設定（平行光源）
ID3D11Buffer * Renderer::m_pTextureBuffer{};		// uv設定

// デプスステンシルステート
ID3D11DepthStencilState* Renderer::m_pDepthStateEnable{};
ID3D11DepthStencilState* Renderer::m_pDepthStateDisable{};

ID3D11BlendState* Renderer::m_pBlendState[MAX_BLENDSTATE]; // ブレンドステート配列
ID3D11BlendState* Renderer::m_pBlendStateATC{}; // 特定のアルファテストとカバレッジ（ATC）用のブレンドステート

// 画面外のキャンバス（エディタのゲーム画面・プレビュー画面。最初は何も作らない）
ID3D11Texture2D*			Renderer::m_pOffscreenTex[Renderer::OFFSCREEN_COUNT]{};		// 絵を描き込む画像
ID3D11RenderTargetView*		Renderer::m_pOffscreenRTV[Renderer::OFFSCREEN_COUNT]{};		// 描き込み先の窓口
ID3D11ShaderResourceView*	Renderer::m_pOffscreenSRV[Renderer::OFFSCREEN_COUNT]{};		// 画像として読む窓口
ID3D11DepthStencilView*		Renderer::m_pOffscreenDSV[Renderer::OFFSCREEN_COUNT]{};		// 奥行き（深度バッファ）
int							Renderer::m_OffscreenWidth[Renderer::OFFSCREEN_COUNT]{};	// 作った大きさ（横）
int							Renderer::m_OffscreenHeight[Renderer::OFFSCREEN_COUNT]{};	// 作った大きさ（縦）
int							Renderer::m_OffscreenCurrent = -1;							// 今の描き込み先（-1 は画面）
int							Renderer::m_OffscreenPrevious = -1;							// Begin の前の描き込み先



//--------------------------------------------------------------------------------------
//初期化処理
//--------------------------------------------------------------------------------------
HRESULT Renderer::Init()
{
	HRESULT hr = S_OK;

	// デバイス、スワップチェーン作成
	DXGI_SWAP_CHAIN_DESC swapChainDesc{};
	swapChainDesc.BufferCount = 1; // バックバッファの数を1に設定（ダブルバッファリング）
	swapChainDesc.BufferDesc.Width = Application::GetWidth(); // バッファの幅をウィンドウサイズに合わせる
	swapChainDesc.BufferDesc.Height = Application::GetHeight(); // バッファの高さをウィンドウサイズに合わせる
	swapChainDesc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM; // バッファのピクセルフォーマットを設定
	swapChainDesc.BufferDesc.RefreshRate.Numerator = 60; // リフレッシュレートを設定（Hz）
	swapChainDesc.BufferDesc.RefreshRate.Denominator = 1;
	swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; // バッファの使用用途を設定
	swapChainDesc.OutputWindow = Application::GetWindow(); // スワップチェーンのターゲットウィンドウを設定
	swapChainDesc.SampleDesc.Count = 1; // マルチサンプリングの設定（アンチエイリアスのサンプル数とクオリティ）
	swapChainDesc.SampleDesc.Quality = 0; //同上
	swapChainDesc.Windowed = TRUE; // ウィンドウモード（フルスクリーンではなく、ウィンドウモードで実行）

	// デバイスとスワップチェインを同時に作成する関数の呼び出し
	hr = D3D11CreateDeviceAndSwapChain(NULL,
		D3D_DRIVER_TYPE_HARDWARE, // ドライバータイプ(ハードウェアGPUを使用)
		NULL,               // ソフトウェアラスタライザを指定しないのでNULL
		0,                  // フラグ（D3D11_CREATE_DEVICE_DEBUGなど） 0は何も指定しない
		NULL,               // 機能レベルの配列。NULLならデフォルトの機能レベルセットが使われる
		0,                  // 機能レベルの配列の要素数(NULLなら0でOK)
		D3D11_SDK_VERSION,  // SDKのバージョン 常に「D3D11_SDK_VERSION」を指定
		&swapChainDesc,     // スワップチェーンの設定構造体へのポインタ
		&m_pSwapChain,      // 作成されたスワップチェーンを受け取るポインタ
		&m_pDevice,	        // 作成されたデバイスを受け取るポインタ
		&m_FeatureLevel,    // 作成されたデバイスの機能レベルを受け取る変数へのポインタ
		&m_pDeviceContext); // 作成されたデバイスコンテキストを受け取るポインタ
	if (FAILED(hr)) return hr;

	// レンダーターゲットビュー・デプスステンシルバッファ・デプスステンシルビュー作成
	hr = CreateRenderAndDepthResources(swapChainDesc.BufferDesc.Width,swapChainDesc.BufferDesc.Height);
	if (FAILED(hr)) return hr;

	// ビューポート設定
	D3D11_VIEWPORT viewport{};
	viewport.Width = (FLOAT)Application::GetWidth();   // ビューポートの幅
	viewport.Height = (FLOAT)Application::GetHeight(); // ビューポートの高さ
	viewport.MinDepth = 0.0f;                          // 深度範囲の最小値
	viewport.MaxDepth = 1.0f;                          // 深度範囲の最大値
	viewport.TopLeftX = 0;                             // ビューポートの左上隅のX座標
	viewport.TopLeftY = 0;                             // ビューポートの左上隅のY座標）
	m_pDeviceContext->RSSetViewports(1, &viewport);

	// ラスタライザステート設定
	D3D11_RASTERIZER_DESC rasterizerDesc{};
	rasterizerDesc.FillMode = D3D11_FILL_SOLID; //ソリッド
	//rasterizerDesc.FillMode = D3D11_FILL_WIREFRAME; //ワイヤーフレーム
	rasterizerDesc.CullMode = D3D11_CULL_BACK; //ポリゴン裏をカリング
	//rasterizerDesc.CullMode = D3D11_CULL_FRONT; //ポリゴン表をカリング
	//rasterizerDesc.CullMode = D3D11_CULL_NONE; //カリングしない(裏も表も表示される)
	rasterizerDesc.DepthClipEnable = TRUE;
	rasterizerDesc.MultisampleEnable = FALSE;
	ID3D11RasterizerState* rs{};
	hr = m_pDevice->CreateRasterizerState(&rasterizerDesc, &rs);
	if (FAILED(hr)) return hr;
	m_pDeviceContext->RSSetState(rs);
	rs->Release();

	// ブレンド ステート生成
	D3D11_BLEND_DESC BlendDesc{};
	BlendDesc.AlphaToCoverageEnable = FALSE;                     // アルファ・トゥ・カバレッジを無効化（透明度をカバレッジとして利用しない）
	BlendDesc.IndependentBlendEnable = TRUE;                     // 各レンダーターゲットに対して個別のブレンド設定を有効化
	BlendDesc.RenderTarget[0].BlendEnable = FALSE;               // ブレンドを無効に設定（不透明な描画）
	BlendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;  // ソース（描画するピクセル）のアルファ値を使用
	BlendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA; // デスティネーション（既存のピクセル）の逆アルファ値を使用
	BlendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;      // ソースとデスティネーションを加算する操作
	BlendDesc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;   // ソースのアルファ値をそのまま使用
	BlendDesc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO; // デスティネーションのアルファ値を無視
	BlendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD; // アルファ値に対して加算操作を行う
	BlendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL; // レンダーターゲットのカラーチャンネル書き込みマスク
	hr = m_pDevice->CreateBlendState(&BlendDesc, &m_pBlendState[0]);
	if (FAILED(hr)) return hr;

	// ブレンド ステート生成 (アルファ ブレンド用)
	BlendDesc.RenderTarget[0].BlendEnable = TRUE;
	hr = m_pDevice->CreateBlendState(&BlendDesc, &m_pBlendState[1]);
	if (FAILED(hr)) return hr;

	// ブレンド ステート生成 (加算合成用)
	BlendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_ONE;
	hr = m_pDevice->CreateBlendState(&BlendDesc, &m_pBlendState[2]);
	if (FAILED(hr)) return hr;

	// ブレンド ステート生成 (減算合成用)
	BlendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_REV_SUBTRACT;
	hr = m_pDevice->CreateBlendState(&BlendDesc, &m_pBlendState[3]);
	if (FAILED(hr)) return hr;

	SetBlendState(BS_ALPHABLEND);

	// デプスステンシルステート設定
	D3D11_DEPTH_STENCIL_DESC depthStencilDesc{};
	depthStencilDesc.DepthEnable = TRUE;
	depthStencilDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
	depthStencilDesc.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
	depthStencilDesc.StencilEnable = FALSE;

	hr = m_pDevice->CreateDepthStencilState(&depthStencilDesc, &m_pDepthStateEnable); //深度有効ステート
	if (FAILED(hr)) return hr;

	depthStencilDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
	hr = m_pDevice->CreateDepthStencilState(&depthStencilDesc, &m_pDepthStateDisable); //深度無効ステート
	if (FAILED(hr)) return hr;

	m_pDeviceContext->OMSetDepthStencilState(m_pDepthStateEnable, NULL);

	// サンプラーステート設定
	D3D11_SAMPLER_DESC smpDesc{};
	smpDesc.Filter = D3D11_FILTER_ANISOTROPIC;
	smpDesc.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
	smpDesc.AddressV = D3D11_TEXTURE_ADDRESS_WRAP;
	smpDesc.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
	smpDesc.MaxAnisotropy = 4;
	smpDesc.MaxLOD = D3D11_FLOAT32_MAX;

	ID3D11SamplerState* samplerState{};
	hr = m_pDevice->CreateSamplerState(&smpDesc, &samplerState);
	if (FAILED(hr)) return hr;

	m_pDeviceContext->PSSetSamplers(0, 1, &samplerState);
	samplerState->Release();

	// 定数バッファ生成
	D3D11_BUFFER_DESC bufferDesc{};
	bufferDesc.ByteWidth = sizeof(Matrix);
	bufferDesc.Usage = D3D11_USAGE_DEFAULT;
	bufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	bufferDesc.CPUAccessFlags = 0;
	bufferDesc.MiscFlags = 0;
	bufferDesc.StructureByteStride = sizeof(float);

	hr = m_pDevice->CreateBuffer(&bufferDesc, NULL, &m_pWorldBuffer);
	m_pDeviceContext->VSSetConstantBuffers(0, 1, &m_pWorldBuffer);
	if (FAILED(hr)) return hr;

	hr = m_pDevice->CreateBuffer(&bufferDesc, NULL, &m_pViewBuffer);
	m_pDeviceContext->VSSetConstantBuffers(1, 1, &m_pViewBuffer);
	if (FAILED(hr)) return hr;

	hr = m_pDevice->CreateBuffer(&bufferDesc, NULL, &m_pProjectionBuffer);
	m_pDeviceContext->VSSetConstantBuffers(2, 1, &m_pProjectionBuffer);
	if (FAILED(hr)) return hr;

	bufferDesc.ByteWidth = sizeof(LIGHT);
	hr = m_pDevice->CreateBuffer(&bufferDesc,NULL,&m_pLightBuffer);
	m_pDeviceContext->VSSetConstantBuffers(3,1,&m_pLightBuffer);

	if(FAILED(hr))
	{
		return hr;
	}

	//ライト初期化
	LIGHT light{};
	light.Enable = true;
	light.Direction = Vector4(0.5f,-1.0f,0.8f,0.0f);			//方向
	light.Direction.Normalize();
	light.Diffuse = Color(2.0f,2.0f,2.0f,1.0f);			//平行光源の強さと色
	light.Ambient = Color(0.2f,0.2f,0.2f,1.0f);			//環境光の強さと色
	SetLight(light);

	bufferDesc.ByteWidth = sizeof(MATERIAL);
	hr = m_pDevice->CreateBuffer(&bufferDesc,NULL,&m_pMaterialBuffer);
	m_pDeviceContext->VSSetConstantBuffers(4,1,&m_pMaterialBuffer);
	m_pDeviceContext->PSSetConstantBuffers(4,1,&m_pMaterialBuffer);
	if(FAILED(hr)) return hr;

	//マテリアル初期化
	MATERIAL material{};
	material.Diffuse = Color(1.0f,1.0f,1.0f,1.0f);
	material.Ambient = Color(1.0f,1.0f,1.0f,1.0f);
	SetMaterial(material);

	bufferDesc.ByteWidth = sizeof(Matrix);
	hr = m_pDevice->CreateBuffer(&bufferDesc,NULL,&m_pTextureBuffer);
	m_pDeviceContext->VSSetConstantBuffers(5,1,&m_pTextureBuffer);
	if(FAILED(hr))
	{
		return hr;
	}

	// uv初期化
	SetUV(0,0,1,1);

	return S_OK;
}

//--------------------------------------------------------------------------------------
// レンダーターゲットビュー・デプスステンシルバッファ・デプスステンシルビュー作成
//--------------------------------------------------------------------------------------
HRESULT Renderer::CreateRenderAndDepthResources(const int width,const int height)
{
	// レンダーターゲットビュー作成
	ID3D11Texture2D* renderTarget{};
	HRESULT hr = m_pSwapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (LPVOID*)&renderTarget);
	if (FAILED(hr)) return hr;
	if (renderTarget != nullptr) hr = m_pDevice->CreateRenderTargetView(renderTarget, NULL, &m_pRenderTargetView);
	renderTarget->Release();
	if (FAILED(hr)) return hr;

	// デプスステンシルバッファ作成
	// ※（デプスバッファ = 深度バッファ = Zバッファ）→奥行を判定して前後関係を正しく描画できる
	ID3D11Texture2D* depthStencile{};
	D3D11_TEXTURE2D_DESC textureDesc{};
	//textureDesc.Width = Application::GetWidth();   // バッファの幅をスワップチェーンに合わせる
	//textureDesc.Height = Application::GetHeight(); // バッファの高さをスワップチェーンに合わせる

	// フルスクリーンにするために追加
	textureDesc.Width = width;
	textureDesc.Height = height;

	textureDesc.MipLevels = 1;                            // ミップレベルは1（ミップマップは使用しない）
	textureDesc.ArraySize = 1;                            // テクスチャの配列サイズ（通常1）
	textureDesc.Format = DXGI_FORMAT_D16_UNORM;           // フォーマットは16ビットの深度バッファを使用
	textureDesc.SampleDesc.Count = 1;                     // スワップチェーンと同じサンプル設定
	textureDesc.SampleDesc.Quality = 0;                   // 同上
	textureDesc.Usage = D3D11_USAGE_DEFAULT;              // 使用方法はデフォルト（GPUで使用）
	textureDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;     // 深度ステンシルバッファとして使用
	textureDesc.CPUAccessFlags = 0;                       // CPUからのアクセスは不要
	textureDesc.MiscFlags = 0;                            // その他のフラグは設定なし
	hr = m_pDevice->CreateTexture2D(&textureDesc, NULL, &depthStencile);
	if (FAILED(hr)) return hr;

	// デプスステンシルビュー作成
	D3D11_DEPTH_STENCIL_VIEW_DESC depthStencilViewDesc{};
	depthStencilViewDesc.Format = textureDesc.Format; // デプスステンシルバッファのフォーマットを設定
	depthStencilViewDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D; // ビューの次元を2Dテクスチャとして設定（2Dテクスチャ用のデプスステンシルビュー）
	depthStencilViewDesc.Flags = 0; // 特別なフラグは設定しない（デフォルトの動作）
	if (depthStencile != nullptr)m_pDevice->CreateDepthStencilView(depthStencile, &depthStencilViewDesc, &m_pDepthStencilView);
	if (FAILED(hr)) return hr;
	depthStencile->Release();

	return S_OK;
}

//--------------------------------------------------------------------------------------
//終了処理
//--------------------------------------------------------------------------------------
void Renderer::Uninit()
{
	m_pDeviceContext->ClearState();

	SAFE_RELEASE(m_pLightBuffer);
	SAFE_RELEASE(m_pMaterialBuffer);
	SAFE_RELEASE(m_pTextureBuffer);

	SAFE_RELEASE(m_pWorldBuffer);
	SAFE_RELEASE(m_pViewBuffer);
	SAFE_RELEASE(m_pProjectionBuffer);

	SAFE_RELEASE(m_pDepthStateEnable);
	SAFE_RELEASE(m_pDepthStateDisable);
	for(int i = 0;i < MAX_BLENDSTATE;i++)
	{
		SAFE_RELEASE(m_pBlendState[i]);
	}

	// 画面外のキャンバスを 1 つずつ解放する
	for (int i = 0; i < OFFSCREEN_COUNT; i++)
	{
		ReleaseOffscreen(i);
	}

	SAFE_RELEASE(m_pDepthStencilView);
	SAFE_RELEASE(m_pRenderTargetView);
	SAFE_RELEASE(m_pSwapChain);
	SAFE_RELEASE(m_pDeviceContext);
	SAFE_RELEASE(m_pDevice);
}

//--------------------------------------------------------------------------------------
//描画開始
//--------------------------------------------------------------------------------------
void Renderer::DrawStart()
{
	// 画面塗りつぶし色
	float clearColor[4] = { 0.0f, 0.0f, 1.0f, 1.0f }; //red,green,blue,alpha

	// 描画先のキャンバスと使用する深度バッファを指定する
	m_pDeviceContext->OMSetRenderTargets(1, &m_pRenderTargetView, m_pDepthStencilView);
	m_OffscreenCurrent = -1;		// 今の描き込み先は画面
	m_OffscreenPrevious = -1;		// 戻す先も画面
	// 描画先キャンバスを塗りつぶす
	m_pDeviceContext->ClearRenderTargetView(m_pRenderTargetView, clearColor);
	// 深度バッファをリセットする
	m_pDeviceContext->ClearDepthStencilView(m_pDepthStencilView, D3D11_CLEAR_DEPTH, 1.0f, 0);
}

//--------------------------------------------------------------------------------------
//描画終了
//--------------------------------------------------------------------------------------
void Renderer::DrawEnd()
{
	// ダブルバッファの切り替えを行い画面を更新する
	m_pSwapChain->Present(1, 0);
}

//--------------------------------------------------------------------------------------
// 画面外のキャンバスを解放する
//--------------------------------------------------------------------------------------
void Renderer::ReleaseOffscreen(int index)
{
	SAFE_RELEASE(m_pOffscreenSRV[index]);		// 画像として読む窓口
	SAFE_RELEASE(m_pOffscreenRTV[index]);		// 描き込み先の窓口
	SAFE_RELEASE(m_pOffscreenDSV[index]);		// 奥行き
	SAFE_RELEASE(m_pOffscreenTex[index]);		// 画像そのもの
	m_OffscreenWidth[index] = 0;				// 大きさも無しにする
	m_OffscreenHeight[index] = 0;				// 同上
}

//--------------------------------------------------------------------------------------
// 画面外のキャンバスを、画面（バックバッファ）と同じ大きさで用意する
// 画面と同じ大きさにすることで、ゲームの描画の処理を変えずにそのまま描き込める
// まだ無いか、画面の大きさが変わっていたら作り直す（戻り値：使える状態なら true）
//--------------------------------------------------------------------------------------
bool Renderer::PrepareOffscreen(int index)
{
	// 番号が範囲の外か、スワップチェーンが無ければ
	if (index < 0 || index >= OFFSCREEN_COUNT || m_pSwapChain == nullptr)
	{
		return false;		// 用意できない
	}

	DXGI_SWAP_CHAIN_DESC desc{};		// 画面（バックバッファ）の情報
	m_pSwapChain->GetDesc(&desc);		// 今の大きさを調べる
	int width = (int)desc.BufferDesc.Width;			// 画面の横の大きさ
	int height = (int)desc.BufferDesc.Height;		// 画面の縦の大きさ

	// すでに同じ大きさで作ってあれば
	if (m_pOffscreenTex[index] != nullptr && m_OffscreenWidth[index] == width && m_OffscreenHeight[index] == height)
	{
		return true;		// そのまま使う
	}

	ReleaseOffscreen(index);		// 古いものを解放してから作り直す

	// ---------- 絵を描き込む画像（描き込み先にも、画像としても使える） ----------
	D3D11_TEXTURE2D_DESC texDesc{};
	texDesc.Width = width;													// 画面と同じ横幅
	texDesc.Height = height;												// 画面と同じ高さ
	texDesc.MipLevels = 1;													// ミップマップは使わない
	texDesc.ArraySize = 1;													// 1 枚
	texDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;							// 画面と同じ色の形式
	texDesc.SampleDesc.Count = 1;											// アンチエイリアスなし
	texDesc.Usage = D3D11_USAGE_DEFAULT;									// GPU で読み書きする
	texDesc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;		// 描き込み先 ＋ 画像として読む
	// 作れなければ
	if (FAILED(m_pDevice->CreateTexture2D(&texDesc, nullptr, &m_pOffscreenTex[index])))
	{
		ReleaseOffscreen(index);		// 途中まで作ったものを解放する
		return false;					// 用意できない
	}
	// 描き込み先の窓口と、画像として読む窓口を作れなければ
	if (FAILED(m_pDevice->CreateRenderTargetView(m_pOffscreenTex[index], nullptr, &m_pOffscreenRTV[index])) ||
		FAILED(m_pDevice->CreateShaderResourceView(m_pOffscreenTex[index], nullptr, &m_pOffscreenSRV[index])))
	{
		ReleaseOffscreen(index);		// 途中まで作ったものを解放する
		return false;					// 用意できない
	}

	// ---------- 奥行き（画面のものと同じ設定） ----------
	D3D11_TEXTURE2D_DESC depthDesc{};
	depthDesc.Width = width;							// 画面と同じ横幅
	depthDesc.Height = height;							// 画面と同じ高さ
	depthDesc.MipLevels = 1;							// ミップマップは使わない
	depthDesc.ArraySize = 1;							// 1 枚
	depthDesc.Format = DXGI_FORMAT_D16_UNORM;			// 16 ビットの深度
	depthDesc.SampleDesc.Count = 1;						// アンチエイリアスなし
	depthDesc.Usage = D3D11_USAGE_DEFAULT;				// GPU で使う
	depthDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;		// 深度バッファとして使う
	ID3D11Texture2D* depthTex = nullptr;				// 深度の画像（窓口を作ったら手放す）
	// 深度の画像を作れたら
	if (SUCCEEDED(m_pDevice->CreateTexture2D(&depthDesc, nullptr, &depthTex)))
	{
		m_pDevice->CreateDepthStencilView(depthTex, nullptr, &m_pOffscreenDSV[index]);		// 窓口を作る（窓口が画像を持ち続ける）
		depthTex->Release();																// 自分の持ち分は手放す
	}

	m_OffscreenWidth[index] = width;		// 作った大きさを覚える
	m_OffscreenHeight[index] = height;		// 同上
	return true;							// 使える
}

//--------------------------------------------------------------------------------------
// index 番（-1 なら画面）を描き込み先にする
//--------------------------------------------------------------------------------------
void Renderer::BindTarget(int index)
{
	// 画面外のキャンバスで、作ってあれば
	if (index >= 0 && index < OFFSCREEN_COUNT && m_pOffscreenRTV[index] != nullptr)
	{
		m_pDeviceContext->OMSetRenderTargets(1, &m_pOffscreenRTV[index], m_pOffscreenDSV[index]);		// そのキャンバスに描く
		m_OffscreenCurrent = index;																		// 今の描き込み先
	}
	// それ以外なら
	else
	{
		m_pDeviceContext->OMSetRenderTargets(1, &m_pRenderTargetView, m_pDepthStencilView);		// 画面に描く
		m_OffscreenCurrent = -1;																// 今の描き込み先は画面
	}
}

//--------------------------------------------------------------------------------------
// index 番のキャンバスを塗りつぶし、そこへ描き始める
// End を呼ぶまでの描画は、すべてこのキャンバスに描かれる（1 段だけ入れ子にできる）
//--------------------------------------------------------------------------------------
void Renderer::BeginOffscreen(int index, const float clearColor[4])
{
	// 用意できなければ
	if (!PrepareOffscreen(index))
	{
		return;		// 今の描き込み先のまま
	}

	m_OffscreenPrevious = m_OffscreenCurrent;													// 戻す先を覚える
	BindTarget(index);																			// このキャンバスに描く
	m_pDeviceContext->ClearRenderTargetView(m_pOffscreenRTV[index], clearColor);				// 塗りつぶす
	// 奥行きがあれば
	if (m_pOffscreenDSV[index] != nullptr)
	{
		m_pDeviceContext->ClearDepthStencilView(m_pOffscreenDSV[index], D3D11_CLEAR_DEPTH, 1.0f, 0);		// 奥行きを一番奥にする
	}
}

//--------------------------------------------------------------------------------------
// BeginOffscreen の前の描き込み先に戻す
//--------------------------------------------------------------------------------------
void Renderer::EndOffscreen()
{
	BindTarget(m_OffscreenPrevious);		// 戻す
	m_OffscreenPrevious = -1;				// 次に戻す先は画面
}

//--------------------------------------------------------------------------------------
// index 番のキャンバスの画像（ImGui::Image に渡す。まだ無ければ nullptr）
//--------------------------------------------------------------------------------------
ID3D11ShaderResourceView* Renderer::GetOffscreenSRV(int index)
{
	// 番号が範囲の外なら
	if (index < 0 || index >= OFFSCREEN_COUNT)
	{
		return nullptr;		// 無し
	}
	return m_pOffscreenSRV[index];		// その画像
}

//--------------------------------------------------------------------------------------
// 画面（バックバッファ）を塗りつぶす
//--------------------------------------------------------------------------------------
void Renderer::ClearScreen(const float clearColor[4])
{
	m_pDeviceContext->ClearRenderTargetView(m_pRenderTargetView, clearColor);		// 塗りつぶす
}

//--------------------------------------------------------------------------------------
// ライトを設定
//--------------------------------------------------------------------------------------

void Renderer::SetLight(LIGHT Light)
{
	//ライトの設定をGPU側へ送る
	m_pDeviceContext->UpdateSubresource(m_pLightBuffer,0,NULL,&Light,0,0);
}

//--------------------------------------------------------------------------------------
//　マテリアルを設定
//--------------------------------------------------------------------------------------
void Renderer::SetMaterial(MATERIAL Material)
{
	m_pDeviceContext->UpdateSubresource(m_pMaterialBuffer,0,NULL,&Material,0,0);
}

// UV情報を設定
void Renderer::SetUV(float u,float v,float uw,float vh)
{
	// uvの行列作成
	Matrix mat = Matrix::CreateScale(uw,vh,1.0f);
	mat *= Matrix::CreateTranslation(u,v,0.0f).Transpose();

	m_pDeviceContext->UpdateSubresource(m_pTextureBuffer,0,NULL,&mat,0,0);
}

void Renderer::SetFullscreen(bool fullscreen)
{
	if(m_pSwapChain)
	{
		m_pSwapChain->SetFullscreenState(fullscreen,nullptr);
	}
}

void Renderer::GetBackBufferSize(int& w,int& h)
{
	w = m_BackBufferWidth;
	h = m_BackBufferHeight;
}

//--------------------------------------------------------------------------------------
// 深度ステンシルの有効・無効を設定
//--------------------------------------------------------------------------------------
void Renderer::SetDepthEnable(bool Enable)
{
	if (Enable) 
	{
		// 深度テストを有効にするステンシルステートをセット
		m_pDeviceContext->OMSetDepthStencilState(m_pDepthStateEnable, NULL);
	}
	else
	{
		// 深度テストを無効にするステンシルステートをセット
		m_pDeviceContext->OMSetDepthStencilState(m_pDepthStateDisable, NULL);
	}
}

//--------------------------------------------------------------------------------------
// アルファテストとカバレッジ（ATC）の有効・無効を設定
//--------------------------------------------------------------------------------------
void Renderer::SetATCEnable(bool Enable)
{
	// ブレンドファクター（透明度などの調整に使用）
	float blendFactor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

	if (Enable)
	{
		// アルファテストとカバレッジ (ATC) を有効にするブレンドステートをセット
		m_pDeviceContext->OMSetBlendState(m_pBlendStateATC, blendFactor, 0xffffffff);
	}
	else 
	{
		// 通常のブレンドステートをセット
		m_pDeviceContext->OMSetBlendState(m_pBlendState[0], blendFactor, 0xffffffff);
	}
}

//--------------------------------------------------------------------------------------
//
//--------------------------------------------------------------------------------------
void Renderer::SetWorldViewProjection2D()
{
	Matrix world = Matrix::Identity;			// 単位行列にする
	world = world.Transpose();			// 転置
	m_pDeviceContext->UpdateSubresource(m_pWorldBuffer, 0, NULL, &world, 0, 0);

	Matrix view = Matrix::Identity;			// 単位行列にする
	view = view.Transpose();			// 転置
	m_pDeviceContext->UpdateSubresource(m_pViewBuffer, 0, NULL, &view, 0, 0);

	// 全画面の比率を正しいものにするために新しい関数を用意
	int w,h;

	GetBackBufferSize(w,h);

	// 2D描画を左上原点にする

	Matrix projection = DirectX::XMMatrixOrthographicOffCenterLH(
		0.0f,
		(float)w,	// ビューボリュームの最小Ｘ
		(float)h,	// ビューボリュームの最小Ｙ
		0.0f,											// ビューボリュームの最大Ｙ
		0.0f,
		1.0f);

	projection = projection.Transpose();

	m_pDeviceContext->UpdateSubresource(m_pProjectionBuffer, 0, NULL, &projection, 0, 0);
}

//--------------------------------------------------------------------------------------
// ワールド行列を設定
//--------------------------------------------------------------------------------------
void Renderer::SetWorldMatrix(Matrix* WorldMatrix)
{
	Matrix world;
	world = WorldMatrix->Transpose(); // 転置

	// ワールド行列をGPU側へ送る
	m_pDeviceContext->UpdateSubresource(m_pWorldBuffer, 0, NULL, &world, 0, 0);
}

//--------------------------------------------------------------------------------------
// ビュー行列を設定
//--------------------------------------------------------------------------------------
void Renderer::SetViewMatrix(Matrix* ViewMatrix)
{
	Matrix view;
	view = ViewMatrix->Transpose(); // 転置

	// ビュー行列をGPU側へ送る
	m_pDeviceContext->UpdateSubresource(m_pViewBuffer, 0, NULL, &view, 0, 0);
}

//--------------------------------------------------------------------------------------
// プロジェクション行列を設定
//--------------------------------------------------------------------------------------
void Renderer::SetProjectionMatrix(Matrix* ProjectionMatrix)
{
	Matrix projection;
	projection = ProjectionMatrix->Transpose(); // 転置

	// プロジェクション行列をGPU側へ送る
	m_pDeviceContext->UpdateSubresource(m_pProjectionBuffer, 0, NULL, &projection, 0, 0);
}

//--------------------------------------------------------------------------------------
// ウィンドウをリサイズして画面の縦横比を維持する
//--------------------------------------------------------------------------------------
HRESULT Renderer::ResizeWindow(int width, int height)
{
	m_BackBufferWidth = width;
	m_BackBufferHeight = height;

	// スワップチェインが存在しない場合は処理しない
	if (!m_pSwapChain)return S_FALSE;

	// 既存のレンダーターゲットビューを解放
	if (m_pRenderTargetView) {
		m_pRenderTargetView->Release();
		m_pRenderTargetView = nullptr;
	}

	// 既存のデプスステンシルビューを解放
	if (m_pDepthStencilView) {
		m_pDepthStencilView->Release();
		m_pDepthStencilView = nullptr;
	}

	// スワップチェインのバッファサイズを新しいウィンドウサイズに合わせて変更
	m_pSwapChain->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, 0);

	// レンダーターゲットビュー・デプスステンシルバッファ・デプスステンシルビュー作成
	HRESULT hr = CreateRenderAndDepthResources(width,height);
	if (FAILED(hr)) return hr;

	D3D11_VIEWPORT vi = {};

	vi.Width = (float)width;
	vi.Height = (float)height;
	vi.TopLeftX = 0;
	vi.TopLeftY = 0;
	vi.MinDepth = 0.0f;
	vi.MaxDepth = 1.0f;

	m_pDeviceContext->RSSetViewports(1,&vi);
	return S_OK;
}

//--------------------------------------------------------------------------------------
// シェーダーをファイル拡張子に合わせてコンパイル
//--------------------------------------------------------------------------------------
HRESULT Renderer::CompileShader(const char* szFileName, LPCSTR szEntryPoint, LPCSTR szShaderModel, void** ppShaderObject, int* pShaderObjectSize)
{
	//拡張子csoのファイル名を作成
	char csoFileName[256];
	const char* dot = strrchr(szFileName, '.');  // 最後の '.' を探す
	if (dot) {
		int basenameLen = (int)(dot - szFileName);
		strncpy(csoFileName, szFileName, basenameLen); // 拡張子がある場合は拡張子を除いたファイル名をコピー
		csoFileName[basenameLen] = '\0';   // 終端文字を追加
	}
	else {
		strcpy(csoFileName, szFileName);   // 拡張子がない場合はそのままコピー
	}
	strcat(csoFileName, ".cso");// ".cso" 拡張子を付加

	//csoファイルがあれば開く
	FILE* fp;
	int ret = fopen_s(&fp, csoFileName, "rb");
	if (ret == 0)
	{
		// ファイルサイズを取得
		fseek(fp, 0, SEEK_END);
		int size = ftell(fp);
		fseek(fp, 0, SEEK_SET);

		// バイナリデータを読み込み用にメモリ確保
		unsigned char* byteArray = new unsigned char[size];
		fread(byteArray, size, 1, fp);
		fclose(fp);

		// 呼び出し元にポインタとサイズを渡す
		*ppShaderObject = byteArray;
		*pShaderObjectSize = size;
	}
	//csoファイルがなければhlslファイルをコンパイルする
	else
	{
		HRESULT hr = S_OK;
		WCHAR	filename[512];
		size_t 	wLen = 0;
		int err = 0;

		// 文字コードを Shift-JIS → UTF-16 に変換
		setlocale(LC_ALL, "japanese");  // ロケールを設定（Windows特有）
		err = mbstowcs_s(&wLen, filename, 512, szFileName, _TRUNCATE);

		// シェーダーコンパイルオプションを設定
		DWORD dwShaderFlags = D3DCOMPILE_ENABLE_STRICTNESS;
#if defined( DEBUG ) || defined( _DEBUG )
		dwShaderFlags |= D3DCOMPILE_DEBUG; // デバッグビルドの場合はデバッグ情報も含める
#endif

		// コンパイル結果およびエラー情報格納用のBlob
		ID3DBlob* pErrorBlob = nullptr;
		ID3DBlob* pBlob = nullptr;

		// HLSLファイルをコンパイル
		hr = D3DCompileFromFile(
			filename,							// ファイル名
			nullptr,							// マクロ定義なし 
			D3D_COMPILE_STANDARD_FILE_INCLUDE,	// #include 対応 
			szEntryPoint,						// エントリーポイント名
			szShaderModel,						// シェーダーモデル
			dwShaderFlags,						// コンパイルフラグ
			0,									// エフェクトフラグ
			&pBlob,								// 成功時のコンパイル結果
			&pErrorBlob);						// コンパイルエラー出力

		// コンパイル失敗時のエラーメッセージを表示
		if (FAILED(hr))
		{
			if (pErrorBlob != nullptr) {
				MessageBoxA(NULL, (char*)pErrorBlob->GetBufferPointer(), "Error", MB_OK);
			}

			SAFE_RELEASE(pErrorBlob);
			SAFE_RELEASE(pBlob);

			return E_FAIL;
		}

		// エラーブロブがあれば解放
		if (pErrorBlob) pErrorBlob->Release();

		// コンパイル成功時のバイナリデータをコピーして呼び出し元に渡す
		*pShaderObjectSize = (pBlob)->GetBufferSize();
		unsigned char * bytearray = new unsigned char[*pShaderObjectSize];
		memcpy(bytearray,pBlob->GetBufferPointer(),*pShaderObjectSize);
		*ppShaderObject = bytearray;
		SAFE_RELEASE(pBlob);
	}

	return S_OK;
}

//--------------------------------------------------------------------------------------
// 頂点シェーダーオブジェクトを生成する
//--------------------------------------------------------------------------------------
HRESULT Renderer::CreateVertexShader(ID3D11VertexShader** ppVertexShader, ID3D11InputLayout** ppVertexLayout, D3D11_INPUT_ELEMENT_DESC* pLayout, unsigned int numElements, const char* szFileName)
{
	void* ShaderObject = nullptr;
	int	ShaderObjectSize = 0;

	// ファイルの拡張子に合わせてコンパイル
	HRESULT hr = CompileShader(szFileName, "main", "vs_5_0", &ShaderObject, &ShaderObjectSize);
	if (FAILED(hr)) return hr;

	// デバイスを使って頂点シェーダーを作成
	hr = m_pDevice->CreateVertexShader(ShaderObject, ShaderObjectSize, NULL, ppVertexShader);

	if(FAILED(hr))
	{
		delete[] static_cast<unsigned char *> (ShaderObject);
		return hr;
	}

	// デバイスを使って頂点レイアウトを作成
	hr = m_pDevice->CreateInputLayout(pLayout, numElements, ShaderObject, ShaderObjectSize, ppVertexLayout);

	if(FAILED(hr))
	{
		delete[] static_cast<unsigned char *>(ShaderObject);
		return hr;
	}

	//シェーダーオブジェクトを解放
	delete[] static_cast<unsigned char *>(ShaderObject);

	return S_OK;
}

//--------------------------------------------------------------------------------------
// ピクセルシェーダーオブジェクトを生成する
//--------------------------------------------------------------------------------------
HRESULT Renderer::CreatePixelShader(ID3D11PixelShader** ppPixelShader, const char* szFileName)
{
	void* ShaderObject = nullptr;
	int	ShaderObjectSize = 0;

	// ファイルの拡張子に合わせてコンパイル
	HRESULT hr = CompileShader(szFileName, "main", "ps_5_0", &ShaderObject, &ShaderObjectSize);
	if (FAILED(hr)) return hr;

	// ピクセルシェーダーを生成
	hr = m_pDevice->CreatePixelShader(ShaderObject, ShaderObjectSize, nullptr, ppPixelShader);
	if(FAILED(hr))
	{
		delete[] static_cast<unsigned char *> (ShaderObject);
		return hr;
	}

	// シェーダーオブジェクトを開放
	delete[] static_cast<unsigned char *>(ShaderObject);

	return S_OK;
}

//--------------------------------------------------------------------------------------
//インデックスバッファを作成
//--------------------------------------------------------------------------------------
bool Renderer::CreateIndexBuffer(
	unsigned int indexnum,						// インデックス数
	void* indexdata,							// インデックスデータ格納メモリ先頭アドレス
	ID3D11Buffer** pIndexBuffer) {				// インデックスバッファ

	// インデックスバッファ生成
	D3D11_BUFFER_DESC bd;
	D3D11_SUBRESOURCE_DATA InitData;

	ZeroMemory(&bd, sizeof(bd));
	bd.Usage = D3D11_USAGE_DEFAULT;								// バッファ使用方
	bd.ByteWidth = sizeof(unsigned int) * indexnum;				// バッファの大き
	bd.BindFlags = D3D11_BIND_INDEX_BUFFER;						// インデックスバッファ
	bd.CPUAccessFlags = 0;										// CPUアクセス不要

	ZeroMemory(&InitData, sizeof(InitData));
	InitData.pSysMem = indexdata;

	HRESULT hr = m_pDevice->CreateBuffer(&bd, &InitData, pIndexBuffer);
	if (FAILED(hr)) {
		MessageBox(nullptr, "CreateBuffer(index buffer) error", "Error", MB_OK);
		return false;
	}

	return true;
}

//--------------------------------------------------------------------------------------
//頂点バッファを作成
//--------------------------------------------------------------------------------------
bool Renderer::CreateVertexBuffer(
	unsigned int stride,				// １頂点当たりバイト数
	unsigned int vertexnum,				// 頂点数
	void* vertexdata,					// 頂点データ格納メモリ先頭アドレス
	ID3D11Buffer** pVertexBuffer) {		// 頂点バッファ

	HRESULT hr;

	// 頂点バッファ生成
	D3D11_BUFFER_DESC bd;
	ZeroMemory(&bd, sizeof(bd));
	bd.Usage = D3D11_USAGE_DEFAULT;				// バッファ使用方法
	bd.ByteWidth = stride * vertexnum;			// バッファの大きさ
	bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;	// 頂点バッファ
	bd.CPUAccessFlags = 0;						// CPUアクセス不要

	D3D11_SUBRESOURCE_DATA InitData;
	ZeroMemory(&InitData, sizeof(InitData));
	InitData.pSysMem = vertexdata;				// バッファの初期値

	hr = m_pDevice->CreateBuffer(&bd, &InitData, pVertexBuffer);		// バッファ生成
	if (FAILED(hr)) {
		MessageBox(nullptr, "CreateBuffer(vertex buffer) error", "Error", MB_OK);
		return false;
	}

	return true;
}

//--------------------------------------------------------------------------------------
//頂点バッファを作成(CPU書き込み可能)
//--------------------------------------------------------------------------------------
bool Renderer::CreateVertexBufferWrite(
	unsigned int stride,				// １頂点当たりバイト数
	unsigned int vertexnum,				// 頂点数
	void* vertexdata,					// 頂点データ格納メモリ先頭アドレス
	ID3D11Buffer** pVertexBuffer) {		// 頂点バッファ

	HRESULT hr;

	// 頂点バッファ生成
	D3D11_BUFFER_DESC bd;
	ZeroMemory(&bd, sizeof(bd));
	bd.Usage = D3D11_USAGE_DYNAMIC;							// バッファ使用方法
	bd.ByteWidth = stride * vertexnum;						// バッファの大きさ
	bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;				// 頂点バッファ
	bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;				// CPUアクセス可能

	D3D11_SUBRESOURCE_DATA InitData;
	ZeroMemory(&InitData, sizeof(InitData));
	InitData.pSysMem = vertexdata;							// バッファの初期値

	hr = m_pDevice->CreateBuffer(&bd, &InitData, pVertexBuffer);		// バッファ生成
	if (FAILED(hr)) {
		MessageBox(nullptr, "CreateBuffer(vertex buffer) error", "Error", MB_OK);
		return false;
	}

	return true;
}

//--------------------------------------------------------------------------------------
//コンスタントバッファを作成
//--------------------------------------------------------------------------------------
bool Renderer::CreateConstantBuffer(
	unsigned int bytesize,					// コンスタントバッファサイズ
	ID3D11Buffer** pConstantBuffer) {			// コンスタントバッファ

	// コンスタントバッファ生成
	D3D11_BUFFER_DESC bd;

	ZeroMemory(&bd, sizeof(bd));
	bd.Usage = D3D11_USAGE_DEFAULT;								// バッファ使用方法
	bd.ByteWidth = bytesize;									// バッファの大き
	bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;					// コンスタントバッファ
	bd.CPUAccessFlags = 0;										// CPUアクセス不要

	HRESULT hr = m_pDevice->CreateBuffer(&bd, nullptr, pConstantBuffer);
	if (FAILED(hr)) {
		MessageBox(nullptr, "CreateBuffer(constant buffer) error", "Error", MB_OK);
		return false;
	}

	return true;
}

//--------------------------------------------------------------------------------------
//コンスタントバッファを作成(CPU書き込み可能)
//--------------------------------------------------------------------------------------
bool Renderer::CreateConstantBufferWrite(
	unsigned int bytesize,					// コンスタントバッファサイズ
	ID3D11Buffer** pConstantBuffer) {			// コンスタントバッファ

	// コンスタントバッファ生成
	D3D11_BUFFER_DESC bd;

	ZeroMemory(&bd, sizeof(bd));
	bd.Usage = D3D11_USAGE_DYNAMIC;							// バッファ使用方法
	bd.ByteWidth = bytesize;									// バッファの大き
	bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;					// コンスタントバッファ
	bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;					// CPUアクセス可能

	HRESULT hr = m_pDevice->CreateBuffer(&bd, nullptr, pConstantBuffer);
	if (FAILED(hr)) {
		MessageBox(nullptr, "CreateBuffer(constant buffer) error", "Error", MB_OK);
		return false;
	}

	return true;
}
namespace
{
	// =============================================================================================================================================
	// BGRA の色の並び（1 ピクセル 4 バイト、すき間なし。PNG の書き手が受け付ける並び）を、WIC で PNG ファイルに書く
	// 手順：WIC の工場を作る → 書き出し先のファイルを開く → PNG の書き手を作る → 1 枚分の大きさと色の形を決める → 色を渡す → 書き終える
	// どこかで失敗したら、そこから先は飛ばして false を返す（hr が失敗のままになるので、後ろの if がすべて通らない）
	// =============================================================================================================================================
	bool WritePngBGRA(const std::wstring& path, const std::vector<BYTE>& pixels, UINT width, UINT height)
	{
		using Microsoft::WRL::ComPtr;

		// COM を使えるようにする（音の初期化ですでに使えるようになっていても、もう一度呼んでよい。呼んだ数だけ後で戻す）
		HRESULT coHr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);

		ComPtr<IWICImagingFactory> factory;		// WIC の部品を作る工場
		ComPtr<IWICStream> stream;				// 書き出し先のファイル
		ComPtr<IWICBitmapEncoder> encoder;		// PNG の書き手
		ComPtr<IWICBitmapFrameEncode> frame;	// 1 枚分の絵

		HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory));	// 工場を作る
		// ここまで成功していれば
		if (SUCCEEDED(hr)) hr = factory->CreateStream(&stream);								// ファイルの窓口を作る
		// ここまで成功していれば
		if (SUCCEEDED(hr)) hr = stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE);	// ファイルを書き込み用に開く（あれば上書き）
		// ここまで成功していれば
		if (SUCCEEDED(hr)) hr = factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder);	// PNG の書き手を作る
		// ここまで成功していれば
		if (SUCCEEDED(hr)) hr = encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache);	// 書き手とファイルをつなぐ
		// ここまで成功していれば
		if (SUCCEEDED(hr)) hr = encoder->CreateNewFrame(&frame, nullptr);					// 1 枚分の絵を作る
		// ここまで成功していれば
		if (SUCCEEDED(hr)) hr = frame->Initialize(nullptr);									// 細かい設定は使わない
		// ここまで成功していれば
		if (SUCCEEDED(hr)) hr = frame->SetSize(width, height);								// 大きさ

		WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;							// 渡す色の形（B・G・R・A の順に 1 バイトずつ）
		// ここまで成功していれば
		if (SUCCEEDED(hr)) hr = frame->SetPixelFormat(&format);								// 色の形を伝える（書き手が受け付けない形なら、別の形に書き換えられる）
		// 書き換えられていたら（渡す色の並びと合わないので、書くと色がおかしくなる）
		if (SUCCEEDED(hr) && !IsEqualGUID(format, GUID_WICPixelFormat32bppBGRA)) hr = E_FAIL;

		UINT stride = width * 4;		// 1 行のバイト数
		// ここまで成功していれば
		if (SUCCEEDED(hr)) hr = frame->WritePixels(height, stride, static_cast<UINT>(pixels.size()), const_cast<BYTE*>(pixels.data()));	// 色を渡す
		// ここまで成功していれば
		if (SUCCEEDED(hr)) hr = frame->Commit();		// 1 枚分を書き終える
		// ここまで成功していれば
		if (SUCCEEDED(hr)) hr = encoder->Commit();		// ファイルを書き終える

		// 部品を先に手放す（COM を戻す前に Release しておく）
		frame.Reset();
		encoder.Reset();
		stream.Reset();
		factory.Reset();

		// 最初に COM を使えるようにできていたら
		if (SUCCEEDED(coHr))
		{
			CoUninitialize();		// 呼んだ分だけ戻す
		}
		return SUCCEEDED(hr);
	}
}

// =============================================================================================================================================
// 今の画面（バックバッファ）を PNG で保存する（自動テストのスクリーンショット）
// DrawEnd（Present）の前に呼ぶ。Present のあとのバックバッファは、中身が決まっていない
//
// 手順
// ｜1. バックバッファは GPU だけが読めるので、CPU が読める板（ステージング）を同じ大きさで作り、写す
// ｜2. Map で板の色を読み、BGRA の並びに直して配列に写す（画面は RGBA、PNG の書き手は BGRA）。アルファは 255 にそろえる（半透明の所が、PNG で透けて見えないように）
// ｜3. WIC で PNG に書く
// =============================================================================================================================================
bool Renderer::SaveBackBufferPng(const std::wstring& path)
{
	using Microsoft::WRL::ComPtr;

	ComPtr<ID3D11Texture2D> backBuffer;		// 今の画面
	HRESULT hr = m_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer));		// 画面の板をもらう
	// もらえなければ
	if (FAILED(hr))
	{
		return false;
	}

	D3D11_TEXTURE2D_DESC desc;		// 板の作り方
	backBuffer->GetDesc(&desc);		// 画面と同じ作り方から始める
	desc.Usage = D3D11_USAGE_STAGING;				// CPU へ写すための板
	desc.BindFlags = 0;								// 描画には使わない
	desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;	// CPU が読める
	desc.MiscFlags = 0;								// 特別な使い方はしない

	ComPtr<ID3D11Texture2D> staging;		// CPU が読める板
	hr = m_pDevice->CreateTexture2D(&desc, nullptr, &staging);		// 作る
	// 作れなければ
	if (FAILED(hr))
	{
		return false;
	}
	m_pDeviceContext->CopyResource(staging.Get(), backBuffer.Get());	// 画面を板に写す

	D3D11_MAPPED_SUBRESOURCE mapped;		// 読める場所
	hr = m_pDeviceContext->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped);	// CPU から読めるようにする（写し終わるまで待つ）
	// 読めなければ
	if (FAILED(hr))
	{
		return false;
	}

	std::vector<BYTE> pixels(desc.Width * desc.Height * 4);		// PNG に渡す色（すき間なしで並べ直す）
	// 行の数だけ
	for (UINT y = 0; y < desc.Height; y++)
	{
		const BYTE* src = static_cast<const BYTE*>(mapped.pData) + y * mapped.RowPitch;	// 板の y 行目（1 行の長さは RowPitch。横幅 × 4 より長いことがある）
		BYTE* dst = &pixels[y * desc.Width * 4];		// 配列の y 行目
		// 横のピクセルの数だけ
		for (UINT x = 0; x < desc.Width; x++)
		{
			dst[x * 4 + 0] = src[x * 4 + 2];	// B（画面の 3 番目）
			dst[x * 4 + 1] = src[x * 4 + 1];	// G
			dst[x * 4 + 2] = src[x * 4 + 0];	// R（画面の 1 番目）
			dst[x * 4 + 3] = 255;				// アルファは 255 にする
		}
	}
	m_pDeviceContext->Unmap(staging.Get(), 0);		// 読み終わった

	return WritePngBGRA(path, pixels, desc.Width, desc.Height);		// PNG に書く
}
