#include "C_ExploredBadge.h"

void C_ExploredBadge::Init( )
{
    renderer = badgeTex;
}

void C_ExploredBadge::Update( )
{

}

void C_ExploredBadge::Draw( )
{
    if(displayFlg)
    {
        badgeTex->Draw( pos,rot,scale,color );
    }
}

void C_ExploredBadge::Uninit( )
{

}

void C_ExploredBadge::SetTex( Texture2D * tex )
{
    badgeTex = tex;
}

void C_ExploredBadge::SetDisplay( bool flg )
{
    displayFlg = flg;
}
