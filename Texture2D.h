#pragma once
#include <vector>
#include <SimpleMath.h>

#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "Texture.h"
#include "Material.h"
#include "Shader.h"
#include "Renderer.h"

// ========================================================
// Texture2D
// GameObject が所有する描画専用コンポーネント
// ・位置や回転は GameObject が持っているため書いていない
// ・描画に必要な GPU リソースだけを管理する
// ・Draw( pos , rot , sale )で GameObject から情報を受け取って描画する
// ========================================================

class Texture2D
{
private:
	std::vector<VERTEX_3D> m_Vertices;		// 頂点データ（四角形の４頂点）

	std::vector<unsigned int> m_Indices;	// インデックスデータ（四角形を描くための順番）

	// CPU リソース（メッシュ）
	IndexBuffer m_IndexBuffer;					// インデックスバッファ
	VertexBuffer<VERTEX_3D> m_VertexBuffer;		// 頂点バッファ

	// GPU リソース（見た目）
	Texture m_Texture;						// テクスチャ
	std::unique_ptr<Material> m_Material;	//マテリアル（色・テクスチャ設定）
	Shader m_Shader;		// シェーダー（描画処理）

	// テクスチャの縦横
	int v_Tex = 1;
	int h_Tex = 1;

	// UV座標の情報
	float m_NumU = 1;
	float m_NumV = 1;
	float m_SplitX = 1;
	float m_SplitY = 1;

	// 左右反転して描画するか（UV を反転させる。スケールをマイナスにすると裏面カリングで消えるため）
	bool m_FlipX = false;

public:
	void Init() ;		// 初期化（ GPU リソースの生成）
	void Draw(const DirectX::SimpleMath::Vector3 & pos,
		const DirectX::SimpleMath::Vector3 & rot,
		const DirectX::SimpleMath::Vector3 & scale,
		const DirectX::SimpleMath::Color & color);		// 描画（ GameObject の Transform を受け取る）

	void Uninit() ;		// 終了処理（ GPU リソースの開放）

	// テクスチャ画像の読み込み
	void SetTexture(const char* imgname);

	// ピクセルデータから直接テクスチャを設定する
	void SetTextureFromPixels(const unsigned char* pixels, int width, int height);

	// 頂点カラーの設定
	void SetColor(const float & r,const float & g,const float & b,const float & a);

	// UV 設定
	void SetUV(const float& nu, const float& nv, const float& sx, const float& sy);

	void SetUVRatio(const float& u, const float& v, const float& uWidthRatio, const float& vHeightRatio);

	// 左右反転の設定（true で左右反転して描画する。SetUV で選んだコマの中だけが反転する）
	void SetFlipX(bool flip) { m_FlipX = flip; }
	bool GetFlipX() const { return m_FlipX; }

	// ImGui で画像を表示するときに使う（ImGui::Image に渡す）
	ID3D11ShaderResourceView* GetSRV() const { return m_Texture.GetSRV(); }
	int GetImageWidth() const { return m_Texture.GetWidth(); }
	int GetImageHeight() const { return m_Texture.GetHeight(); }

};

