#pragma once
#include "C_GameObject.h"
#include "Texture2D.h"

// クリア済みステージキーの下に表示するバッジ

class C_ExploredBadge:public C_GameObject
{
    private:
    Texture2D * badgeTex = nullptr;
    bool displayFlg = false;

    public:
    void Init( )override;
    void Update( )override;
    void Draw( )override;
    void Uninit( )override;

    void SetTex( Texture2D * tex );
    void SetDisplay( bool flg );
};