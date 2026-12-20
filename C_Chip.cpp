#include "C_Chip.h"

void C_Chip::Init( )
{
    scale = {100,100,1};
    renderer = chipTex;
}

void C_Chip::Update( )
{

}

void C_Chip::Draw( )
{
    chipTex->Draw( pos,rot,scale,color );
}

void C_Chip::Uninit( )
{

}

void C_Chip::SetTexture( Texture2D * tex )
{
    chipTex = tex;
}
