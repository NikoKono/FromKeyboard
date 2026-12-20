#pragma once
#include "C_GameObject.h"
#include "sound.h"

// =======================================================================================
// オプション画面の選択枠
// 
// オプション画面から現在選択されている場所（数字）を読み取って位置を変更する
// その位置によって音量や文字送りの速さを設定する
// =======================================================================================

class C_OptionFrame:public C_GameObject
{
    private:
    int posNum = 0;             // これをもとに調整するものを決める
    bool isDisplay = false;
    bool displayFlg = false;
    Texture2D * frameTex;
    C_UVAnimator * animator;

    void AdjustVolume( int direction );     // 選択中の項目の音量を増減する

    public:
    void Init( )override;
    void Update( )override;
    void Draw( )override;
    void Uninit( )override;

    void SetPosition(int posNum );
    void SetTex( Texture2D * _tex );
    void SetDisplay( bool flg ){ displayFlg = flg; };
};