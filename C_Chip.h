#pragma once
#include "C_GameObject.h"
#include "Texture2D.h"

class C_Chip:public C_GameObject
{
    private:
    Texture2D * chipTex = nullptr;   // テクスチャ

    public:
    void Init( )override;
    void Update( ) override;
    void Draw( ) override;
    void Uninit( ) override;

    void SetTexture( Texture2D * tex );
};