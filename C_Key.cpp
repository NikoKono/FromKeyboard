#include "C_Key.h"

void C_Key::Init()
{
    scale = {100,100,1};

    renderer = keyTex;
}

void C_Key::Update()
{

}

void C_Key::Draw()
{
    if(isBlock)
    {
        //keyTex->SetColor(1,1,1,1.0f);  // 切り取られているキーを半透明にする
        color.w = 1.0f;
    }

    else
    {
        //keyTex->SetColor(1,1,1,0.5f);
        color.w = 0.5f;
    }

    // u,v,uw,vh
    // u = 左から何個目   v = 上から何個目  uw = 縦に何分割  vh =    横に何分割
    //renderer->SetUV(u,v,uw,vh);
    renderer->SetUV(uv.u,uv.v,uv.uw,uv.vh);

    keyTex->Draw(pos,rot,scale,color);

}

void C_Key::DrawUV(DirectX::SimpleMath::Vector3,DirectX::SimpleMath::Vector2,DirectX::SimpleMath::Vector2)
{

}

bool& C_Key::GetIsBlock()
{
    return isBlock;
}

UV& C_Key::GetUV()
{
    return uv;
}

void C_Key::SetNeighberKey( C_Key * _right,C_Key * _left,C_Key * _upRight,C_Key * _upLeft,C_Key * _downRight,C_Key * _downLeft )
{
    right = _right;
    left = _left;
    upRight = _upRight;
    upLeft = _upLeft;
    downRight = _downRight;
    downLeft = _downLeft;
}
