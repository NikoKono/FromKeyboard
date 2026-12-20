#include "C_AreaBackground.h"

void C_AreaBackground::Init( )
{
    renderer = bgTex;
}

void C_AreaBackground::Update( )
{

}

void C_AreaBackground::Draw( )
{
    // 自分の担当区画だけを切り出す
    // SetUV(u, v, uw, vh): u=左から何番目(0始まり), v=上から何番目, uw=横の分割数, vh=縦の分割数
    bgTex->SetUV( static_cast<float>(areaIndex),0.0f,static_cast<float>(areaCount),1.0f );
    bgTex->Draw( pos,rot,scale,color );

}

void C_AreaBackground::Uninit( )
{}

void C_AreaBackground::SetTex( Texture2D * tex )
{
    bgTex = tex;
}

void C_AreaBackground::SetAreaIndex( int index,int count )
{
    areaIndex = index;
    areaCount = count;
}