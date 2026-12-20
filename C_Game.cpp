#include "C_Game.h"
#include "C_GameTime.h"
#include "sound.h"

void C_Game::Init()
{
    //g_SceneManager.ChangeScene(new C_SelectScene);
    C_GameTime::LoadSpeedSettings( );   // 速さの調整（save/speed_settings.txt）を読む
    g_SceneManager.ChangeScene( new C_TitleScene );
}

void C_Game::Update()
{
    C_GameTime::Tick( );            // 前のフレームから実際に過ぎた時間を測る（ここ 1 か所だけ）
    g_Sound.UpdateFade( C_GameTime::Delta( ) );   // BGM のフェード（暗転・明転に合わせた音量の変化）を進める
    g_SceneManager.Update();
    C_GameTime::UpdateSpeedWindow( );   // F3：速さの調整（動き・アニメーション・タイプライター表示）
}

void C_Game::Draw()
{
    g_SceneManager.Draw();
}

void C_Game::Uninit()
{

}