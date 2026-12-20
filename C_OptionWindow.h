#pragma once
#include "C_GameObject.h"


// ==============================================================================================
// オプションウィンドウ
// 上下入力でコマンド選択
// Enterキーでその項目を決定
// 決定した項目では矢印キーかADキーでゲージを調整できる。
// F1キーからF8キーは直接値が入力される（音量0でもF8を押すとマックス音量になる）
// ==============================================================================================

class C_OptionWindow:public C_GameObject
{
    private:
    int selectNum;      // どの項目を選んでいるのか
    bool displayFlg;
    Texture2D * windowTex;  // ウィンドウテクスチャ
    C_UVAnimator * animator = nullptr;    // アニメーション管理クラス

    public:
    void Init( )override;
    void Update( )override;
    void Draw( )override;
    void Uninit( )override;

    void SetDisplay( bool flg );
    void SetTex( Texture2D * _tex );
};