#include "C_OptionSystem.h"
#include "input.h"
#include "system/imgui/imgui.h"
#include <fstream>
#include "sound.h"
#include "Renderer.h"             // 合成のしかたを切り替える（選択枠を加算で描く）

C_OptionSystem g_OptionSystem;

namespace
{
    // 音量のマス（ウィンドウの画像に描かれている 8 個の枠）の位置
    // ウィンドウの大きさ（save/option_positions.txt の Scale）に対する割合で持つ。ImGui でウィンドウを動かしても、マスが付いていく
    // 値は、ウィンドウが 1044 × 619 のときの画面写真から測った（1 個目の中心 X が -172.5、間隔が 88.1、BGM の行の Y が 80、SE の行の Y が -52）
    const int GAUGE_COUNT = 8;                      // 1 行のマスの数
    const float GAUGE_X0 = -172.5f / 1044.0f;       // 1 個目のマスの中心の X
    const float GAUGE_STEP = 88.14f / 1044.0f;      // マスの中心どうしの間隔
    const float GAUGE_ROW_BGM = 80.0f / 619.0f;     // BGM の行の中心の Y
    const float GAUGE_ROW_SE = -52.0f / 619.0f;     // SE の行の中心の Y
    const float GAUGE_W = 70.0f / 1044.0f;          // 塗る幅（枠線の内側に収める）
    const float GAUGE_H = 38.0f / 619.0f;           // 塗る高さ
    const float Z_GAUGE = -8.05f;                   // 奥行き（ウィンドウ（-8.0）より手前、選択枠（-8.1）より奥）
}

void C_OptionSystem::SavePositions( )
{
    std::ofstream ofs( "save/option_positions.txt" );
    if(!ofs)
    {
        return;
    }

    ofs << "SaveID : OptionWindow\n"
        << "PositionX : " << optionWin->pos.x << "\n"
        << "PositionY : " << optionWin->pos.y << "\n"
        << "ScaleX : " << optionWin->scale.x << "\n"
        << "ScaleY : " << optionWin->scale.y << "\n"
        << "\n";

    ofs << "SaveID : OptionFrame\n"
        << "PositionX : " << optionFrame->pos.x << "\n"
        << "PositionY : " << optionFrame->pos.y << "\n"
        << "ScaleX : " << optionFrame->scale.x << "\n"
        << "ScaleY : " << optionFrame->scale.y << "\n"
        << "\n";
}

void C_OptionSystem::LoadPositions( )
{
    std::ifstream ifs( "save/option_positions.txt" );
    if(!ifs)
    {
        return;   // ファイルが無ければ、デフォルト配置のまま
    }

    std::string label;
    std::string colon;
    std::string id;
    float px = 0,py = 0,sx = 0,sy = 0;

    while(ifs >> label)
    {
        if(label == "SaveID")
        {
            ifs >> colon >> id;
        }
        else if(label == "PositionX")
        {
            ifs >> colon >> px;
        }
        else if(label == "PositionY")
        {
            ifs >> colon >> py;
        }
        else if(label == "ScaleX")
        {
            ifs >> colon >> sx;
        }
        else if(label == "ScaleY")
        {
            ifs >> colon >> sy;

            // ScaleYが最後の項目 → 1オブジェクト分のデータが揃ったとみなして適用する
            if(id == "OptionWindow")
            {
                optionWin->pos.x = px;
                optionWin->pos.y = py;
                optionWin->scale.x = sx;
                optionWin->scale.y = sy;
            }
            else if(id == "OptionFrame")
            {
                optionFrame->pos.x = px;
                optionFrame->pos.y = py;
                optionFrame->scale.x = sx;
                optionFrame->scale.y = sy;
            }
        }
    }
}

void C_OptionSystem::Init( )
{
    if(initialized)
    {
        return;
    }

    optionWinTex = new Texture2D( );
    optionWinTex->SetTexture( "assets/texture/Title/OptionWindow.png" );
    optionWinTex->Init( );

    optionWin = new C_OptionWindow( );
    optionWin->SetTex( optionWinTex );
    optionWin->Init( );
    optionWin->SetDisplay( false );

    optionSelectTex = new Texture2D( );
    optionSelectTex->SetTexture( "assets/texture/Title/OptionSelectpng.png" );
    optionSelectTex->Init( );

    optionFrame = new C_OptionFrame( );
    optionFrame->SetTex( optionSelectTex );
    optionFrame->Init( );

    gaugeTex = new Texture2D( );                                    // 音量のマスを塗る画像
    gaugeTex->SetTexture( "assets/texture/Title/OptionGauge.png" ); // 読み込む
    gaugeTex->Init( );                                              // 初期化

    initialized = true;

    LoadPositions( );

    // 奥行き（小さいほど手前）。ポーズメニュー（-5〜-6.3）・ステージ開始の確認（-5〜-5.6）より手前に置く
    // z = 0 のままだと、先に描いたそれらの板が奥行きを書いていて、後から描いても隠れて見えなくなる
    optionWin->pos.z = -8.0f;           // 窓
    optionFrame->pos.z = -8.1f;         // 選んでいる枠（窓より手前）
}

void C_OptionSystem::Update( )
{
    if(Input::GetKeyTrigger( VK_RSHIFT ))
    {
        isOption = !isOption;
        optionWin->SetDisplay( isOption );
        optionFrame->SetDisplay( isOption );

        if(isOption)
        {
            g_Sound.Play( SOUND_LABEL_SE017 );
        }

        else
        {
            g_Sound.Play( SOUND_LABEL_SE001 );
        }
    }

    if(isOption)
    {
        optionFrame->Update( );
    }

    optionWin->Update( );
}

// =============================================================================================================================================
// オプション画面を描く（ウィンドウ → 音量のマス → 選択枠の順）
// =============================================================================================================================================
void C_OptionSystem::Draw( )
{
    optionWin->Draw( );

    // 開いていれば
    if(isOption)
    {
        DrawGauges( );                              // 今の音量のぶんだけマスを塗る

        // 選択枠は加算で描く（灰色の板なので、ふつうに重ねると、ウィンドウの画像に描かれた項目名（BGM など）が隠れる）
        // 加算なら、黒い所は今までと同じ灰色になり、白い文字は白いまま見える
        Renderer::SetBlendState( BS_ADDITIVE );     // 加算で描く
        optionFrame->Draw( );                       // 選択枠
        Renderer::SetBlendState( BS_ALPHABLEND );   // 通常（半透明）に戻す
    }
}

// =============================================================================================================================================
// 今の音量のぶんだけ、マスを塗る（BGM と SE の行。音量 1.0 で 8 個すべて、0 で 0 個）
// =============================================================================================================================================
void C_OptionSystem::DrawGauges( )
{
    const float winW = optionWin->scale.x;      // ウィンドウの幅
    const float winH = optionWin->scale.y;      // ウィンドウの高さ
    const float rowY[2] = {GAUGE_ROW_BGM,GAUGE_ROW_SE};                         // 行の Y（割合）
    const float volume[2] = {g_Sound.GetBGMVolume( ),g_Sound.GetSEVolume( )};   // 行の音量

    // 行の数だけ（BGM・SE）
    for(int row = 0; row < 2; row++)
    {
        int filled = static_cast<int>(volume[row] * GAUGE_COUNT + 0.5f);       // 塗るマスの数（四捨五入）

        // 塗るマスの数だけ
        for(int i = 0; i < filled && i < GAUGE_COUNT; i++)
        {
            DirectX::SimpleMath::Vector3 center = {
                optionWin->pos.x + (GAUGE_X0 + GAUGE_STEP * i) * winW,         // X：1 個目から間隔ずつ右へ
                optionWin->pos.y + rowY[row] * winH,                            // Y：その行
                Z_GAUGE};                                                       // ウィンドウより手前
            gaugeTex->Draw( center,{0,0,0},{GAUGE_W * winW,GAUGE_H * winH,1.0f},{1,1,1,1} );     // 白く塗る
        }
    }
}

void C_OptionSystem::Uninit( )
{
    if(optionWin)
    {
        optionWin->Uninit( );
        delete optionWin;
        optionWin = nullptr;
    }

    if(optionFrame)
    {
        optionFrame->Uninit( );
        delete optionFrame;
        optionFrame = nullptr;
    }

    if(optionWinTex)
    {
        optionWinTex->Uninit( );
        delete optionWinTex;
        optionWinTex = nullptr;
    }

    if(optionSelectTex)
    {
        optionSelectTex->Uninit( );
        delete optionSelectTex;
        optionSelectTex = nullptr;
    }

    // 音量のマスの画像を作ってあれば
    if(gaugeTex)
    {
        gaugeTex->Uninit( );        // 解放
        delete gaugeTex;            // 消す
        gaugeTex = nullptr;         // 消したことが分かるように
    }
}

void C_OptionSystem::DragDebugUI( )
{
    if(optionWin == nullptr || optionFrame == nullptr)
    {
        return;
    }

    ImGui::Begin( "オプション画面の配置" );

    ImGui::Text( "-- オプションのウィンドウ --" );

    float winPos[2] = {optionWin->pos.x,optionWin->pos.y};
    if(ImGui::DragFloat2( "ウィンドウの位置",winPos,1.0f ))
    {
        optionWin->pos.x = winPos[0];
        optionWin->pos.y = winPos[1];
        SavePositions( );
    }

    float winScale[2] = {optionWin->scale.x,optionWin->scale.y};
    if(ImGui::DragFloat2( "ウィンドウの大きさ",winScale,1.0f ))
    {
        optionWin->scale.x = winScale[0];
        optionWin->scale.y = winScale[1];
        SavePositions( );
    }

    ImGui::Separator( );
    ImGui::Text( "-- オプションの選択枠 --" );

    float framePos[2] = {optionFrame->pos.x,optionFrame->pos.y};
    if(ImGui::DragFloat2( "選択枠の位置",framePos,1.0f ))
    {
        optionFrame->pos.x = framePos[0];
        optionFrame->pos.y = framePos[1];
        SavePositions( );
    }

    float frameScale[2] = {optionFrame->scale.x,optionFrame->scale.y};
    if(ImGui::DragFloat2( "選択枠の大きさ",frameScale,1.0f,1.0f,2000.0f ))
    {
        optionFrame->scale.x = frameScale[0];
        optionFrame->scale.y = frameScale[1];
        SavePositions( );
    }

    ImGui::End( );
}
