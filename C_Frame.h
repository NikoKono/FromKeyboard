#pragma once                    // このヘッダーを 1 回だけ読み込む
#include "C_GameObject.h"       // 親クラス（位置・回転・大きさ・色・hidden を持つ）

// ============================================================================================================
// フレームクラス
//
// タイトルの選択でつかう（今、このクラスを使っているのは C_TitleScene だけ）
//
// このクラスのやること
// ｜枠の画像を描く（位置はシーンが決める）
//
// やらないこと
// ｜キー入力・選択の状態（タイトルでは C_TitleMenu が選択を持ち、C_TitleScene が位置を決める）
// ============================================================================================================

class C_Frame:public C_GameObject
{
    private:
    Texture2D * frameTex = nullptr;     // 枠テクスチャ（SetTex で受け取る。解放はシーン側で行う）

    public:
    void Init( )override;       // 初期化（位置・大きさの初期値）
    void Update( )override;     // 更新（何もしない）
    void Draw( )override;       // 描画
    void Uninit( )override;     // 終了（何もしない）

    void SetTex( Texture2D*);       // テクスチャをセットする
};