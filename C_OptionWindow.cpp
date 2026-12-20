#include "C_OptionWindow.h"

void C_OptionWindow::Init( )
{
    
}

void C_OptionWindow::Update( )
{

}

void C_OptionWindow::Draw( )
{
    if(displayFlg)
    {
        windowTex->Draw( pos,rot,scale,color );
    }
}

void C_OptionWindow::Uninit( )
{

}

void C_OptionWindow::SetDisplay( bool flg )
{
    displayFlg = flg;
}

void C_OptionWindow::SetTex( Texture2D * _tex )
{
    windowTex = _tex;
}
