#pragma once
#include "C_GameObject.h"
#include "Texture2D.h"
// ==================================================================================
// C_Dust
// キーとキーの間を塞ぐ「ほこり」ギミックの見た目
// 2つのキーの中間地点に配置される
// ==================================================================================

class C_Dust:public C_GameObject
{
    private:
    Texture2D * dustTex = nullptr;     // ほこりのテクスチャ

    public:
    void Init( )override;
    void Update( )override;
    void Draw( )override;
    void Uninit( )override;

    void SetTex( Texture2D * _tex );
};
