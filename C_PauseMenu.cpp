#include "C_PauseMenu.h"
#include "C_TextRenderer.h"
#include "Texture2D.h"
#include "input.h"
#include "sound.h"

using namespace DirectX::SimpleMath;

namespace
{
    // 奥行き（小さいほど手前。カメラは z = -10 で、z が -9 より奥のものが映る。ゲームのオブジェクトは z = 0 付近）
    const float Z_DIM = -5.0f;      // 画面全体を暗くする板
    const float Z_PANEL = -5.2f;    // メニューの枠
    const float Z_FRAME = -5.4f;    // 枠線・選択枠
    const float Z_TEXT = -5.6f;     // 文字
    const float Z_CONFIRM = -6.0f;  // 確認の箱（メニューより手前）

    const float PANEL_W = 720.0f;
    const float PANEL_H = 360.0f;
    const float ITEM_W = 360.0f;
    const float ITEM_H = 64.0f;
    const float RESUME_Y = 30.0f;
    const float SELECT_Y = -60.0f;

    const Color COLOR_LINE( 1.0f,1.0f,1.0f,1.0f );        // 枠線
    const Color COLOR_FILL( 0.0f,0.0f,0.0f,0.9f );        // 枠の中の塗り
    const Color COLOR_SELECT( 1.0f,0.85f,0.3f,1.0f );     // 選んでいる項目の枠

    // 文字の画像は上側に余白があり、そのまま中心に置くと少し上に見えるので、そのぶん下げて置く
    const float TEXT_DROP = 6.0f;
}

C_TextRenderer * C_PauseMenu::MakeText( int fontSize,const char * text,float x,float y,float z )
{
    C_TextRenderer * t = new C_TextRenderer( );
    t->Init( );
    t->SetFontSize( fontSize );
    t->SetFontColor( 1.0f,1.0f,1.0f );
    t->SetText( text );
    t->pos = {x,y - TEXT_DROP,z};
    return t;
}

void C_PauseMenu::Init( )
{
    whiteTex = new Texture2D( );
    whiteTex->SetTexture( "assets/texture/Common/White.png" );
    whiteTex->Init( );

    titleText = MakeText( 40,"ポーズ",0.0f,120.0f,Z_TEXT );
    resumeText = MakeText( 32,"ゲームに戻る",0.0f,RESUME_Y,Z_TEXT );
    selectText = MakeText( 32,"セレクトに戻る",0.0f,SELECT_Y,Z_TEXT );
    guideText = MakeText( 22,"上下キー：選ぶ　Enter：決定　Backspace / 左 Shift：ゲームに戻る",0.0f,-140.0f,Z_TEXT );

    confirmText = MakeText( 32,"セレクトにもどりますか？",0.0f,40.0f,Z_CONFIRM - 0.3f );
    yesText = MakeText( 32,"はい",-110.0f,-40.0f,Z_CONFIRM - 0.3f );
    noText = MakeText( 32,"いいえ",110.0f,-40.0f,Z_CONFIRM - 0.3f );

    phase = Phase::Closed;
}

void C_PauseMenu::Uninit( )
{
    auto release = [](C_TextRenderer *& t)
    {
        if(t != nullptr)
        {
            t->Uninit( );
            delete t;
            t = nullptr;
        }
    };
    release( titleText );
    release( resumeText );
    release( selectText );
    release( guideText );
    release( confirmText );
    release( yesText );
    release( noText );

    if(whiteTex != nullptr)
    {
        whiteTex->Uninit( );
        delete whiteTex;
        whiteTex = nullptr;
    }
}

void C_PauseMenu::Open( )
{
    phase = Phase::Menu;
    cursor = 0;             // 開いたときは「ゲームに戻る」を選んでおく
    confirmYes = false;
    g_Sound.Play( SOUND_LABEL_SE017 );      // SE：オプションを開く（メニューを開いた音）
}

C_PauseMenu::Result C_PauseMenu::Update( )
{
    switch(phase)
    {
        // ---------- ゲームに戻る / セレクトに戻る ----------
        case Phase::Menu:
            if(input.IsTriggered( InputAction::Back ) || Input::GetKeyTrigger( VK_LSHIFT ))
            {
                phase = Phase::Closed;
                g_Sound.Play( SOUND_LABEL_SE001 );      // SE：戻る
                return Result::Resume;
            }
            if(input.IsTriggered( InputAction::Up ) || input.IsTriggered( InputAction::Down ))
            {
                cursor = 1 - cursor;                    // 2 つしかないので、上下どちらでも入れ替える
                g_Sound.Play( SOUND_LABEL_SE011 );      // SE：選択
                return Result::None;
            }
            if(input.IsTriggered( InputAction::Decide ))
            {
                g_Sound.Play( SOUND_LABEL_SE012 );      // SE：決定
                if(cursor == 0)
                {
                    phase = Phase::Closed;
                    return Result::Resume;
                }
                confirmYes = false;                     // 確認は「いいえ」を選んだ状態で出す
                phase = Phase::Confirm;
            }
            return Result::None;

        // ---------- セレクトにもどりますか？ ----------
        case Phase::Confirm:
            if(input.IsTriggered( InputAction::Back ) || Input::GetKeyTrigger( VK_LSHIFT ))
            {
                phase = Phase::Menu;
                g_Sound.Play( SOUND_LABEL_SE001 );      // SE：戻る
                return Result::None;
            }
            if(input.IsTriggered( InputAction::Up ) || input.IsTriggered( InputAction::Down ) ||
               input.IsTriggered( InputAction::Left ) || input.IsTriggered( InputAction::Right ))
            {
                confirmYes = !confirmYes;               // はい ⇔ いいえ
                g_Sound.Play( SOUND_LABEL_SE011 );      // SE：選択
                return Result::None;
            }
            if(input.IsTriggered( InputAction::Decide ))
            {
                g_Sound.Play( SOUND_LABEL_SE012 );      // SE：決定
                if(confirmYes)
                {
                    phase = Phase::Closed;
                    return Result::ToSelect;
                }
                phase = Phase::Menu;                    // いいえ：メニューに戻る
            }
            return Result::None;

        default:
            return Result::None;
    }
}

void C_PauseMenu::Draw( )
{
    if(phase == Phase::Closed)
    {
        return;
    }

    // 後ろのゲーム画面を暗くして、まん中にメニューの枠を出す
    DrawRect( {0.0f,0.0f,Z_DIM},1280.0f,720.0f,{0,0,0,0.5f} );
    DrawRect( {0.0f,0.0f,Z_PANEL},PANEL_W,PANEL_H,COLOR_FILL );
    DrawFrame( {0.0f,0.0f,Z_FRAME},PANEL_W,PANEL_H,4.0f,COLOR_LINE );

    // 選んでいる項目を黄色の枠で囲み、選んでいないほうは少し暗くする
    float itemY = (cursor == 0) ? RESUME_Y : SELECT_Y;
    DrawFrame( {0.0f,itemY,Z_FRAME},ITEM_W,ITEM_H,4.0f,COLOR_SELECT );
    resumeText->color = {1,1,1,(cursor == 0) ? 1.0f : 0.5f};
    selectText->color = {1,1,1,(cursor == 1) ? 1.0f : 0.5f};

    titleText->Draw( );
    resumeText->Draw( );
    selectText->Draw( );
    guideText->Draw( );

    // 確認の箱（メニューより手前）
    if(phase == Phase::Confirm)
    {
        DrawRect( {0.0f,0.0f,Z_CONFIRM},1280.0f,720.0f,{0,0,0,0.45f} );
        DrawRect( {0.0f,0.0f,Z_CONFIRM - 0.1f},560.0f,220.0f,{0,0,0,0.95f} );
        DrawFrame( {0.0f,0.0f,Z_CONFIRM - 0.2f},560.0f,220.0f,4.0f,COLOR_LINE );

        confirmText->Draw( );

        C_TextRenderer * chosen = confirmYes ? yesText : noText;
        DrawFrame( {chosen->pos.x,chosen->pos.y + TEXT_DROP,Z_CONFIRM - 0.25f},150.0f,54.0f,4.0f,COLOR_SELECT );
        yesText->color = {1,1,1,confirmYes ? 1.0f : 0.5f};
        noText->color = {1,1,1,confirmYes ? 0.5f : 1.0f};
        yesText->Draw( );
        noText->Draw( );
    }
}

void C_PauseMenu::DrawRect( const Vector3 & center,float w,float h,const Color & color )
{
    whiteTex->SetUV( 0.0f,0.0f,1.0f,1.0f );
    whiteTex->Draw( center,{0,0,0},{w,h,1.0f},color );
}

void C_PauseMenu::DrawFrame( const Vector3 & center,float w,float h,float thickness,const Color & color )
{
    const float hw = w * 0.5f;
    const float hh = h * 0.5f;
    DrawRect( {center.x,center.y + hh - thickness * 0.5f,center.z},w,thickness,color );     // 上
    DrawRect( {center.x,center.y - hh + thickness * 0.5f,center.z},w,thickness,color );     // 下
    DrawRect( {center.x - hw + thickness * 0.5f,center.y,center.z},thickness,h,color );     // 左
    DrawRect( {center.x + hw - thickness * 0.5f,center.y,center.z},thickness,h,color );     // 右
}
