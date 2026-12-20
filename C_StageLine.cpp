#include "C_StageLine.h"

void C_StageLine::Init( )
{

}

void C_StageLine::Update( )
{

}

void C_StageLine::Draw( )
{
    if(!visible || reveal <= 0.0f)
    {
        return;
    }

    if(reveal >= 1.0f)
    {
        //renderer->SetUV( 1,1,1,1 );   // 左から何番目、上から何番目、縦に何分割、横に何分割
        lineTex->Draw( pos,rot,scale,color );
        return;
    }

    // 出現の演出中：始点のキーから終点のキーへ向かって伸びていく
    // （pos は線の真ん中なので、始点 = 真ん中から線の向きに半分戻った位置）
    DirectX::SimpleMath::Vector3 dir( cosf( rot.z ),sinf( rot.z ),0.0f );
    DirectX::SimpleMath::Vector3 start = pos - dir * (scale.x * 0.5f);
    float length = scale.x * reveal;
    DirectX::SimpleMath::Vector3 center = start + dir * (length * 0.5f);
    lineTex->SetUV( 0.0f,0.0f,1.0f / reveal,1.0f );   // 画像も伸びた分だけ見せる（引き伸ばさない）
    lineTex->Draw( center,rot,{length,scale.y,scale.z},color );
    lineTex->SetUV( 0.0f,0.0f,1.0f,1.0f );
}
