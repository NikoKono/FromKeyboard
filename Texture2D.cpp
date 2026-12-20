#include "Texture2D.h"
#include "Camera.h"

using namespace std;
using namespace DirectX::SimpleMath;

//=======================================
// 初期化処理
//=======================================
void Texture2D::Init()
{
	// 頂点データ作成
	m_Vertices.resize(4);

	m_Vertices[0].position = Vector3(-0.5f, 0.5f, 0);
	m_Vertices[1].position = Vector3(0.5f, 0.5f, 0);
	m_Vertices[2].position = Vector3(-0.5f, -0.5f, 0);
	m_Vertices[3].position = Vector3(0.5f, -0.5f, 0);

	// 頂点カラー（白）
	m_Vertices[0].color = Color(1, 1, 1, 1);
	m_Vertices[1].color = Color(1, 1, 1, 1);
	m_Vertices[2].color = Color(1, 1, 1, 1);
	m_Vertices[3].color = Color(1, 1, 1, 1);

	// UV （左上 → 右下）
	m_Vertices[0].uv = Vector2(0, 0);
	m_Vertices[1].uv = Vector2(1, 0);
	m_Vertices[2].uv = Vector2(0, 1);
	m_Vertices[3].uv = Vector2(1, 1);

	// 頂点バッファ生成
	m_VertexBuffer.Create(m_Vertices);

	// インデックスバッファ生成
	m_Indices.resize(4);

	m_Indices[0] = 0;
	m_Indices[1] = 1;
	m_Indices[2] = 2;
	m_Indices[3] = 3;

	// インデックスバッファ生成
	m_IndexBuffer.Create(m_Indices);

	// シェーダー読み込み
	m_Shader.Create("shader/unlitTextureVS.hlsl", "shader/unlitTexturePS.hlsl");

	// マテリアル作成
	m_Material = std::make_unique<Material>();
	MATERIAL mtrl;
	mtrl.Diffuse = Color(1, 1, 1, 1);
	mtrl.TextureEnable = true; // テクスチャを使うか否かのフラグ
	m_Material->Create(mtrl);

	//animator->Update( 0.016 );
}

//=======================================
// 描画処理
//=======================================
void Texture2D::Draw(const Vector3& pos,const Vector3& rot,const Vector3& scale,const Color& color)
{
	// グローバルカメラを選択する
	Camera * cam = &g_Camera;
	cam->SetCamera(1);

	// SRT情報作成
	Matrix r = Matrix::CreateFromYawPitchRoll(rot.y, rot.x, rot.z);
	Matrix t = Matrix::CreateTranslation(pos.x, pos.y, pos.z);
	Matrix s = Matrix::CreateScale(scale.x, scale.y, scale.z);

	Matrix worldmtx;
	worldmtx = s * r * t;
	Renderer::SetWorldMatrix(&worldmtx); // GPUにセット

	// 色をマテリアルに反映
	m_Material->SetDiffuse(color);

	// 描画の処理
	ID3D11DeviceContext* devicecontext;
	devicecontext = Renderer::GetDeviceContext();

	// トポロジーをセット（プリミティブタイプ）
	devicecontext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);

	m_Shader.SetGPU();
	m_VertexBuffer.SetGPU();
	m_IndexBuffer.SetGPU();

	m_Texture.SetGPU();
	m_Material->SetGPU();

	// UVの設定を指定
	float u = m_NumU/* - 1*/;
	float v = m_NumV/* - 1*/;
	float uw = 1 / m_SplitX;
	float vh = 1 / m_SplitY;

	// 左右反転するとき
	// シェーダーでは「(元のuv + u) * uw」で UV を求めているので、
	// u を -(コマ番号+1)、uw をマイナスにすると「(コマ番号+1 - 元のuv) / 分割数」になり、
	// 同じコマの範囲のまま左右が入れ替わる
	if (m_FlipX)
	{
		u = -(u + 1.0f);
		uw = -uw;
	}

	Renderer::SetUV(u,v,uw,vh);

	devicecontext->DrawIndexed(
		(UINT)m_Indices.size(), // 描画するインデックス数
		0, // 最初のインデックスバッファの位置
		0);
}

//=======================================
// 終了処理
//=======================================
void Texture2D::Uninit()
{
	m_VertexBuffer = {};
	m_IndexBuffer = {};
	m_Texture = {};
	m_Shader = {};
	m_Material.reset();

	//m_VertexBuffer
}

// テクスチャを指定
void Texture2D::SetTexture(const char* imgname)
{
	// テクスチャロード
	bool sts = m_Texture.Load(imgname);
	assert(sts == true);
}

void Texture2D::SetTextureFromPixels(const unsigned char* pixels, int width, int height)
{
	bool sts = m_Texture.LoadFromPixels(pixels, width, height);
	assert(sts == true);
}

// 色を指定
void Texture2D::SetColor(const float & r,const float & g,const float & b,const float & a)
{
	for(auto & o : m_Vertices)
	{
		o.color = Color(r,g,b,a);
	}

	// 頂点バッファ生成
	m_VertexBuffer.Create(m_Vertices);
}

// UV座標を指定
// u,v,uw,vh
void Texture2D::SetUV(const float& nu, const float& nv, const float& sx, const float& sy)
{
	// u = 左から何個目   v = 上から何個目  uw = 縦に何分割  vh =    横に何分割

	m_NumU = nu;		// 左から何個目
	m_NumV = nv;		// 上から何個目
	m_SplitX = sx;		// 縦に分割数
	m_SplitY = sy;		// 横に分割数
}

void Texture2D::SetUVRatio(const float& u, const float& v, const float& uWidthRatio, const float& vHeightRatio)
{
	m_NumU = u;
	m_NumV = v;
	m_SplitX = 1.0f / uWidthRatio;
	m_SplitY = 1.0f / vHeightRatio;
}

