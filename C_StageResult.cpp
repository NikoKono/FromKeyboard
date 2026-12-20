#include "C_StageResult.h"
#include "C_TextRenderer.h"
#include "C_GameTime.h"
#include "Texture2D.h"
#include "Camera.h"

#include <string>

using namespace DirectX::SimpleMath;

namespace
{
    // ---------- 段階ごとの長さ（秒。実際の時間） ----------
    const float ZOOM_TIME = 1.0f;       // 1. ゴールへズーム
    const float SHOW_TIME = 3.0f;       // 2. リザルトを出しておく時間
    const float FADE_TIME = 0.6f;       // 3. 暗くする

    const float ZOOM_IN = 2.0f;         // 寄ったときのズームの倍率

    // ---------- 配置（基準解像度 1280 × 720、画面の中心が 0, 0。ゴールのキーは画面の中心に大きく映る） ----------
    const Vector3 CLEAR_POS = {0.0f,220.0f,0.0f};       // 「Clear!!」
    const Vector3 CLEAR_SIZE = {530.0f,153.0f,1.0f};    //   （元の画像 758 x 219 の 0.7 倍）
    const float PANEL_Y = -215.0f;                      // 下の帯の中心
    const float PANEL_H = 250.0f;                       // 下の帯の高さ

    const float Z_PANEL = -6.0f;
    const float Z_TEXT = -6.4f;

    float Smooth( float t )
    {
        if(t < 0.0f) t = 0.0f;
        if(t > 1.0f) t = 1.0f;
        return t * t * (3.0f - 2.0f * t);
    }

    // ポップアップの大きさ（0 → 1.2 → 1.0）
    float PopScale( float t )
    {
        if(t <= 0.0f) return 0.0f;
        if(t < 0.6f)  return Smooth( t / 0.6f ) * 1.2f;
        if(t < 1.0f)  return 1.2f - 0.2f * Smooth( (t - 0.6f) / 0.4f );
        return 1.0f;
    }
}

C_TextRenderer * C_StageResult::MakeText( int fontSize,const std::string & s,float y,float r,float g,float b )
{
    C_TextRenderer * t = new C_TextRenderer( );
    t->Init( );
    t->SetFontSize( fontSize );
    t->SetFontColor( r,g,b );
    t->SetText( s );
    t->pos = {0.0f,y,Z_TEXT};
    texts.push_back( t );
    return t;
}

// ==============================================================================================================
// 初期化
// ==============================================================================================================
void C_StageResult::Init( )
{
    fade.Init( );

    whiteTex = new Texture2D( );
    whiteTex->SetTexture( "assets/texture/Common/White.png" );
    whiteTex->Init( );

    clearTex = new Texture2D( );
    clearTex->SetTexture( "assets/texture/Result/Text_Clear.png" );
    clearTex->Init( );

    phase = Phase::None;
}

void C_StageResult::Uninit( )
{
    fade.Uninit( );
    for(Texture2D ** tex : {&whiteTex,&clearTex})
    {
        if(*tex)
        {
            (*tex)->Uninit( );
            delete *tex;
            *tex = nullptr;
        }
    }
    for(auto t : texts)
    {
        t->Uninit( );
        delete t;
    }
    texts.clear( );
    starText = nullptr;
}

// =============================================================================================================================================
// ゴールした瞬間に呼ぶ：表示する文字を作って、ゴールへのズームを始める
// =============================================================================================================================================
void C_StageResult::Start( const Vector3 & goal,const Data & data )
{
    goalPos = goal;

    // 星：取った数だけ ★、残りは ☆
    std::string stars;
    for(int i = 0; i < 3; i++)
    {
        stars += (i < data.stars) ? "★" : "☆";
    }
    starText = MakeText( 64,stars,PANEL_Y + 75.0f,1.0f,0.85f,0.3f );
    starBaseScale = starText->scale;

    // クリアタイム（分:秒.100 分の 1 秒）
    int totalCs = static_cast<int>(data.clearTime * 100.0f + 0.5f);
    char timeStr[64];
    sprintf_s( timeStr,"クリアタイム：%02d:%02d.%02d",totalCs / 6000,(totalCs / 100) % 60,totalCs % 100 );
    MakeText( 34,timeStr,PANEL_Y + 10.0f,1.0f,1.0f,1.0f );

    // 星の条件と、今回の回数（条件を満たしていれば ★ を付ける）
    auto condition = [](const char * name,int count,int limit)
    {
        return std::string( name ) + std::to_string( count ) + " 回（" + std::to_string( limit ) + " 回未満で★）" + ((count < limit) ? " ★" : "");
    };
    MakeText( 24,condition( "ブロックの切り替え：",data.blockToggles,data.blockLimit ),PANEL_Y - 40.0f,1.0f,1.0f,1.0f );
    MakeText( 24,condition( "ギミック：",data.gimmickHits,data.gimmickLimit ),PANEL_Y - 75.0f,1.0f,1.0f,1.0f );

    if(data.autoSaveSkipped)
    {
        MakeText( 22,"空のセーブスロットがありません。オートセーブはしませんでした。",PANEL_Y - 108.0f,1.0f,0.6f,0.3f );
    }

    phase = Phase::ZoomIn;
    timer = 0.0f;
}

void C_StageResult::Update( )
{
    if(phase == Phase::None || phase == Phase::Done)
    {
        return;
    }

    const float dt = C_GameTime::RealDelta( );
    timer += dt;
    fade.Update( dt );

    Vector3 goal = {goalPos.x,goalPos.y,0.0f};      // カメラは x と y だけ動かす
    switch(phase)
    {
        case Phase::ZoomIn:
        {
            float t = Smooth( timer / ZOOM_TIME );
            cameraOffset = Vector3::Lerp( {0,0,0},goal,t );
            cameraZoom = 1.0f + (ZOOM_IN - 1.0f) * t;
            if(timer >= ZOOM_TIME)
            {
                phase = Phase::Show;
                timer = 0.0f;
            }
            break;
        }
        case Phase::Show:
            cameraOffset = goal;
            cameraZoom = ZOOM_IN;
            if(timer >= SHOW_TIME)
            {
                phase = Phase::FadeOut;
                timer = 0.0f;
                fade.StartFadeOut( FADE_TIME );
            }
            break;

        case Phase::FadeOut:
            if(fade.IsFinished( ))
            {
                phase = Phase::Done;
            }
            break;

        default:
            break;
    }
}

void C_StageResult::ApplyCamera( ) const
{
    if(phase == Phase::None)
    {
        return;
    }
    g_Camera.SetOffset2D( cameraOffset );
    g_Camera.SetZoom2D( cameraZoom );
}

void C_StageResult::DrawScreen( )
{
    if(phase == Phase::Show || phase == Phase::FadeOut || phase == Phase::Done)
    {
        // 出てきたところから、0.3 秒でうっすら現れる
        float alpha = (phase == Phase::Show) ? Smooth( timer / 0.3f ) : 1.0f;

        // 下の帯
        whiteTex->SetUV( 0.0f,0.0f,1.0f,1.0f );
        whiteTex->Draw( {0.0f,PANEL_Y,Z_PANEL},{0,0,0},{1280.0f,PANEL_H,1.0f},{0,0,0,0.65f * alpha} );

        // 「Clear!!」
        clearTex->SetUV( 0.0f,0.0f,1.0f,1.0f );
        clearTex->Draw( {CLEAR_POS.x,CLEAR_POS.y,Z_TEXT},{0,0,0},CLEAR_SIZE,{1,1,1,alpha} );

        // 星はポップアップさせる
        if(starText)
        {
            float s = (phase == Phase::Show) ? PopScale( (timer - 0.2f) / 0.5f ) : 1.0f;
            starText->scale = starBaseScale * s;
            starText->scale.z = 1.0f;
        }
        for(auto t : texts)
        {
            t->color = {1,1,1,alpha};
            t->Draw( );
        }
    }

    // 3. 暗くする（一番手前）
    fade.Draw( );
}
