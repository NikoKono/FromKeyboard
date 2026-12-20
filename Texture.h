#pragma once

#include	<d3d11.h>
#include	<string>
#include	<wrl/client.h> // ComPtrの定義を含むヘッダファイル
#include	<filesystem>

using Microsoft::WRL::ComPtr;

//-----------------------------------------------------------------------------
//Textureクラス
//-----------------------------------------------------------------------------
class Texture
{
	std::string m_texname{}; // ファイル名
	ComPtr<ID3D11ShaderResourceView> m_srv{}; // シェーダーリソースビュー

	int m_width = 0; // 幅
	int m_height = 0; // 高さ
	int m_bpp = 0; // BPP
public:
	Texture();			// コンストラクタ
	~Texture();			// デストラクタ

	bool Load(const std::string& filename);
	bool LoadFromFemory(const unsigned char* data,int len);

	bool LoadFromPixels(const unsigned char* pixels, int width, int height);

	void SetGPU();

	// ImGui で画像を表示するときに使う
	ID3D11ShaderResourceView* GetSRV() const { return m_srv.Get(); }
	int GetWidth() const { return m_width; }
	int GetHeight() const { return m_height; }
};