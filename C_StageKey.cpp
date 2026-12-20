#include "C_StageKey.h"

void C_StageKey::Init()
{
    scale = {keySizeX,keySizeY,1};      // 大きさ
    size = {scale.x / 2,scale.y / 2,1};     // テクスチャサイズ

    renderer = stageKeyTex;     // 渡されたテクスチャを使用

    switch(stageNum)
    {
        case STAGE_1_1:
            leftNum = 0;
            upNum = 0;

            pos.x = -470;
            pos.y = -200;

            break;

        case STAGE_1_2:
            leftNum = 1;
            upNum = 0;
            pos.x = -280;
            pos.y = 220;
            break;

        case STAGE_1_3:
            leftNum = 2;
            upNum = 0;
            pos.x = -40;
            pos.y = 30;
            break;

        case STAGE_1_4:
            leftNum = 3;
            upNum = 0;
            pos.x = 260;
            pos.y = 140;
            break;

        case STAGE_1_5:
            leftNum = 4;
            upNum = 0;
            pos.x = 460;
            pos.y = -160;
            break;

        case STAGE_2_1:
            leftNum = 0;
            upNum = 1;

            pos.x = -470+1280;
            pos.y = -200;

            break;

        case STAGE_2_2:
            leftNum = 1;
            upNum = 1;
            pos.x = -280 + 1280;
            pos.y = 220;
            break;

        case STAGE_2_3:
            leftNum = 2;
            upNum = 1;
            pos.x = -40 + 1280;
            pos.y = 30;
            break;

        case STAGE_2_4:
            leftNum = 3;
            upNum = 1;
            pos.x = 260 + 1280;
            pos.y = 140;
            break;

        case STAGE_2_5:
            leftNum = 4;
            upNum = 1;
            pos.x = 460 + 1280;
            pos.y = -160;
            break;

        case STAGE_3_1:
            leftNum = 0;
            upNum = 2;

            pos.x = -470 + 1280;
            pos.y = -200;

            break;

        case STAGE_3_2:
            leftNum = 1;
            upNum = 2;
            pos.x = -280 + 1280;
            pos.y = 220;
            break;

        case STAGE_3_3:
            leftNum = 2;
            upNum = 2;
            pos.x = -40 + 1280;
            pos.y = 30;
            break;

        case STAGE_3_4:
            leftNum = 3;
            upNum = 2;
            pos.x = 260 + 1280;
            pos.y = 140;
            break;

        case STAGE_3_5:
            leftNum = 4;
            upNum = 2;
            pos.x = 460 + 1280;
            pos.y = -160;
            break;

        case STAGE_4_1:
            leftNum = 0;
            upNum = 3;

            pos.x = 3500;
            pos.y = -200;

            break;

        case STAGE_4_2:
            leftNum = 1;
            upNum = 3;
            pos.x = 3500;
            pos.y = 220;
            break;

        case STAGE_4_3:
            leftNum = 2;
            upNum = 3;
            pos.x = 3500;
            pos.y = 30;
            break;

        case STAGE_4_4:
            leftNum = 3;
            upNum = 3;
            pos.x = 3500;
            pos.y = 140;
            break;

        case STAGE_4_5:
            leftNum = 4;
            upNum = 3;
            pos.x = 3500;
            pos.y = -160;
            break;

        default:

            leftNum = 5;
            upNum = 0;
            pos.x = 3000;       // 邪魔なので一旦非表示にさせるために画面外に表示させている
            pos.y = 0;
            break;
    }

}

void C_StageKey::Update()
{

}

void C_StageKey::Draw()
{
    // まだ遊べないステージ（出現前）は描かない
    if(!visible || popScale <= 0.0f)
    {
        return;
    }

    renderer->SetUV(leftNum,upNum,5,4);   // 左から何番目、上から何番目、縦に何分割、横に何分割
    stageKeyTex->Draw( pos,rot,scale * popScale,color );
}

void C_StageKey::SetTex(Texture2D* tex)
{
    stageKeyTex = tex;
}

void C_StageKey::SetStageNum(int test)
{
    stageNum = test;
}

