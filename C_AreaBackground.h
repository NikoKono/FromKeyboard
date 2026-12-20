#pragma once
#include "C_GameObject.h"
#include "Texture2D.h"

// ==================================================================================
// C_AreaBackground
// 4分割された1枚の背景画像から、自分の担当区画だけを切り出して描画する
// ==================================================================================
class C_AreaBackground: public C_GameObject
{
    private:
    Texture2D * bgTex = nullptr;
    int areaIndex = 0;    // 何番目の区画を担当するか(0～3)
    int areaCount = 4;    // 全部で何分割されているか

    public:
    void Init( ) override;
    void Update( ) override;
    void Draw( ) override;
    void Uninit( ) override;

    void SetTex( Texture2D * tex );
    void SetAreaIndex( int index,int count );
};