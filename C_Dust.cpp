#include "C_Dust.h"


void C_Dust::Init( )
{
    scale = {80,30,1};   // ほこりの大きさ（仮。見た目に合わせて調整してください）
    renderer = dustTex;
}

void C_Dust::Update( )
{

}

void C_Dust::Draw( )
{
    dustTex->Draw( pos,rot,scale,color );
}

void C_Dust::Uninit( )
{

}

void C_Dust::SetTex( Texture2D * tex )
{
    dustTex = tex;
}
