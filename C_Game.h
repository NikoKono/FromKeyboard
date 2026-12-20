#pragma once
#include "C_SceneManager.h"
#include "C_TitleScene.h"
//#include "C_GameScene.h"
#include "C_SelectScene.h"

// =====================================================
// 次やること
// 弾の発生場所をプレイヤーの位置に固定する
// =====================================================


// 責務
// SceneManager を初期化
// SceneManager.Update を呼び出す
// SceneManager.Draw() を呼び出す
// カメラを管理する(必要ならば)
// オブジェクトは一切持たない

class C_Game
{
    public:
    void Init();            // SceneManager を初期化し、最初のシーン(タイトル)をセット
    void Update();          // SceneManager.Update() を呼び出し、現在のシーンを更新
    void Draw();            // SceneManager.Draw() を呼び出し、現在のシーンを描画する
    void Uninit();          // SceneManager の後始末
};