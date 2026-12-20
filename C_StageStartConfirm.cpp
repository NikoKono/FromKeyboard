#include "C_StageStartConfirm.h"
#include "C_TextRenderer.h"
#include "C_SaveData.h"
#include "C_SaveRepository.h"
#include "Texture2D.h"
#include "input.h"
#include "sound.h"

using namespace DirectX::SimpleMath;

namespace
{
    // 奥行き（小さいほど手前。セレクトのステージキー・プレイヤーは z = 0 付近）
    const float Z_DIM = -5.0f;
    const float Z_PANEL = -5.2f;
    const float Z_FRAME = -5.4f;
    const float Z_TEXT = -5.6f;

    const float PANEL_W = 640.0f;
    const float PANEL_H = 320.0f;
    const float YES_X = -110.0f;
    const float NO_X = 110.0f;
    const float CHOICE_Y = -60.0f;

    const Color COLOR_LINE( 1.0f,1.0f,1.0f,1.0f );
    const Color COLOR_FILL( 0.0f,0.0f,0.0f,0.9f );
    const Color COLOR_SELECT( 1.0f,0.85f,0.3f,1.0f );

    const float TEXT_DROP = 6.0f;   // 文字の画像の上側の余白のぶん、少し下げて置く
}

void C_StageStartConfirm::Init( )
{
    whiteTex = new Texture2D( );
    whiteTex->SetTexture( "assets/texture/Common/White.png" );
    whiteTex->Init( );

    auto make = [](int size,float x,float y)
    {
        C_TextRenderer * t = new C_TextRenderer( );
        t->Init( );
        t->SetFontSize( size );
        t->SetFontColor( 1.0f,1.0f,1.0f );
        t->pos = {x,y - TEXT_DROP,Z_TEXT};
        return t;
    };
    titleText = make( 40,0.0f,110.0f );
    recordText = make( 28,0.0f,50.0f );
    questionText = make( 30,0.0f,0.0f );
    yesText = make( 32,YES_X,CHOICE_Y );
    noText = make( 32,NO_X,CHOICE_Y );
    guideText = make( 20,0.0f,-125.0f );

    questionText->SetText( "このステージを始めますか？" );
    yesText->SetText( "はい" );
    noText->SetText( "いいえ" );
    guideText->SetText( "左右キー：選ぶ　Enter：決定　Backspace：閉じる" );
}

void C_StageStartConfirm::Uninit( )
{
    for(C_TextRenderer ** t : {&titleText,&recordText,&questionText,&yesText,&noText,&guideText})
    {
        if(*t)
        {
            (*t)->Uninit( );
            delete *t;
            *t = nullptr;
        }
    }
    if(whiteTex)
    {
        whiteTex->Uninit( );
        delete whiteTex;
        whiteTex = nullptr;
    }
}

// =============================================================================================================================================
// 開く：ステージ名と記録の文字を作る
// =============================================================================================================================================
void C_StageStartConfirm::Open( int stage )
{
    stageNum = stage;
    yesSelected = true;
    isOpen = true;

    titleText->SetText( "ステージ " + C_SaveRepository::StageToLabel( stageNum ) );

    // 記録（一番多く取った星の数・一番短いクリアタイム）
    const auto & records = C_SaveData::GetCurrent( ).records;
    auto it = records.find( stageNum );
    if(it == records.end( ))
    {
        recordText->SetText( "記録なし" );
    }
    else
    {
        std::string stars;
        for(int i = 0; i < 3; i++)
        {
            stars += (i < it->second.bestStars) ? "★" : "☆";
        }
        int totalCs = static_cast<int>(it->second.bestTime * 100.0 + 0.5);
        char timeStr[64];
        sprintf_s( timeStr,"%02d:%02d.%02d",totalCs / 6000,(totalCs / 100) % 60,totalCs % 100 );
        recordText->SetText( "ベスト：" + stars + "　クリアタイム " + timeStr );
    }
}

C_StageStartConfirm::Result C_StageStartConfirm::Update( )
{
    if(!isOpen)
    {
        return Result::None;
    }

    if(input.IsTriggered( InputAction::Back ))
    {
        isOpen = false;
        g_Sound.Play( SOUND_LABEL_SE001 );      // SE：戻る
        return Result::Cancel;
    }
    if(input.IsTriggered( InputAction::Left ) || input.IsTriggered( InputAction::Right ) ||
       input.IsTriggered( InputAction::Up ) || input.IsTriggered( InputAction::Down ))
    {
        yesSelected = !yesSelected;             // はい ⇔ いいえ
        g_Sound.Play( SOUND_LABEL_SE011 );      // SE：選択
        return Result::None;
    }
    if(input.IsTriggered( InputAction::Decide ))
    {
        isOpen = false;
        if(yesSelected)
        {
            return Result::Start;               // SE：決定は、ステージを始めるときにセレクトシーンが鳴らす
        }
        g_Sound.Play( SOUND_LABEL_SE001 );      // SE：戻る
        return Result::Cancel;
    }
    return Result::None;
}

void C_StageStartConfirm::Draw( )
{
    if(!isOpen)
    {
        return;
    }

    // 後ろを暗くして、まん中に確認の枠を出す
    DrawRect( {0.0f,0.0f,Z_DIM},1280.0f,720.0f,{0,0,0,0.45f} );
    DrawRect( {0.0f,0.0f,Z_PANEL},PANEL_W,PANEL_H,COLOR_FILL );
    DrawFrame( {0.0f,0.0f,Z_FRAME},PANEL_W,PANEL_H,4.0f,COLOR_LINE );

    // 選んでいる方を黄色の枠で囲み、選んでいない方は少し暗くする
    float x = yesSelected ? YES_X : NO_X;
    DrawFrame( {x,CHOICE_Y,Z_FRAME},150.0f,54.0f,4.0f,COLOR_SELECT );
    yesText->color = {1,1,1,yesSelected ? 1.0f : 0.5f};
    noText->color = {1,1,1,yesSelected ? 0.5f : 1.0f};

    titleText->Draw( );
    recordText->Draw( );
    questionText->Draw( );
    yesText->Draw( );
    noText->Draw( );
    guideText->Draw( );
}

void C_StageStartConfirm::DrawRect( const Vector3 & center,float w,float h,const Color & color )
{
    whiteTex->SetUV( 0.0f,0.0f,1.0f,1.0f );
    whiteTex->Draw( center,{0,0,0},{w,h,1.0f},color );
}

void C_StageStartConfirm::DrawFrame( const Vector3 & center,float w,float h,float thickness,const Color & color )
{
    const float hw = w * 0.5f;
    const float hh = h * 0.5f;
    DrawRect( {center.x,center.y + hh - thickness * 0.5f,center.z},w,thickness,color );     // 上
    DrawRect( {center.x,center.y - hh + thickness * 0.5f,center.z},w,thickness,color );     // 下
    DrawRect( {center.x - hw + thickness * 0.5f,center.y,center.z},thickness,h,color );     // 左
    DrawRect( {center.x + hw - thickness * 0.5f,center.y,center.z},thickness,h,color );     // 右
}
