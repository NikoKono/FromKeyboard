#include "C_OptionFrame.h"
#include "input.h"
#include "sound.h"

void C_OptionFrame::AdjustVolume( int direction )
{
    const float step = 1.0f / 8.0f; // 一回の操作で変化させる量（オプション画面のマスが 8 個なので、1 回でマス 1 個ぶん）
    float vol = 0;

    switch(posNum)
    {
        case 0:     // BGM音量
            //float vol = g_Sound.GetBGMVolume( );
            vol = g_Sound.GetBGMVolume( );
            vol += step * direction;

            // 0.0~1.0の範囲に収める
            if(vol < 0.0f)
            {
                vol = 0.0f;
            }

            if(vol > 1.0f)
            {
                vol = 1.0f;
            }

            g_Sound.SetBGMVolume( vol );
            g_Sound.SaveVolumeSettings( );
            break;

        case 1:
            //float vol = g_Sound.GetSEVolume( );
            vol = g_Sound.GetSEVolume( );
            vol += step * direction;

            if( vol < 0.0f )
            {
                vol = 0.0f;
            }

            if(vol > 1.0f)
            {
                vol = 1.0f;
            }

            g_Sound.SetSEVolume( vol );
            g_Sound.Play( SOUND_LABEL_SE000 );
            g_Sound.SaveVolumeSettings( );
            break;

        default:
            break;
    }
}

void C_OptionFrame::Init( )
{
    
}

void C_OptionFrame::Update( )
{
    int maxNum = 2;
    int minNum = 0;

    // この時点でwsを押すとフレーム移動する
    // 上移動
    if(Input::GetKeyTrigger( VK_W ))
    {
        posNum--;               // 位置番号を上に変更
        g_Sound.Play( SOUND_LABEL_SE011 );

        // 一番上の状態より少ない数値だと
        if(posNum < minNum)
        {
            posNum = maxNum;    // 位置番号を一番下に変更
        }
    }

    // 下移動
    if(Input::GetKeyTrigger( VK_S ))
    {
        posNum++;               // 位置番号を下に変更
        g_Sound.Play( SOUND_LABEL_SE011 );

        // 一番下の状態より多い数値だと
        if(posNum > maxNum)
        {
            posNum = minNum;    // 位置番号を一番上に変更
        }
    }

    //SetPosition( posNum );

    // ---------- 左右キーで、選択中の項目の音量を増減する ----------
    if(Input::GetKeyTrigger( VK_D ) || Input::GetKeyTrigger( VK_RIGHT ))
    {
        AdjustVolume( +1 );   // 音量アップ
    }

    if(Input::GetKeyTrigger( VK_A ) || Input::GetKeyTrigger( VK_LEFT ))
    {
        AdjustVolume( -1 );   // 音量ダウン
    }
}

void C_OptionFrame::Draw( )
{
    if(displayFlg)
    {
        frameTex->Draw( pos,rot,scale,color );
        SetPosition( posNum );
    }
}

void C_OptionFrame::Uninit( )
{

}

// =============================================================================================================================================
// 選んでいる項目の位置に、枠を動かす
// Y は、ウィンドウの画像に描かれた項目名の中心（ウィンドウが 1044 × 619・中央のときの画面写真で測った）
// 前は 90・-50・-190 で、どの行も文字より 8〜13 上にずれていた（文字が 2 行ある「文字送りのはやさ」で一番目立っていた）
// =============================================================================================================================================
void C_OptionFrame::SetPosition( int posNum )
{
    // 選んでいる項目で分ける
    switch(posNum)
    {
        // BGM なら
        case 0:
            pos.y = 77;
            break;

        // SE なら
        case 1:
            pos.y = -62;
            break;

        // 文字送りのはやさなら
        case 2:
            pos.y = -198;
            break;

        default:
            break;
    }
}

void C_OptionFrame::SetTex( Texture2D * _tex )
{
    frameTex = _tex;
}