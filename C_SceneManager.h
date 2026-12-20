#pragma once
#include "Scene.h"
#include "C_SaveData.h"
#include "C_GameTime.h"

// =====================================================
// C_SceneManager
// ゲーム全体の「現在のシーン」を管理するクラス
// ・Scene 切り替え
// ・現在のシーンの Update
// ・古いシーンの破棄
// =====================================================


class C_SceneManager
{
    private:
    Scene * currentScene = nullptr;         // 現在のシーンを保持するポインタ

    public:

    // デストラクタで現在のシーンを安全に削除
    ~C_SceneManager()
    {
        if(currentScene)
        {
            //currentScene->Uninit();     // シーン固有の終了処理
            delete currentScene;        // GameObject の delete は Scene のデストラクタ
        }
    }

    // 今のシーンを Uninit 、次のシーンを Init して現在のシーンにセット
    void ChangeScene(Scene * next)
    {
        // 今のシーンを削除
        if(currentScene)
        {
            currentScene->Uninit();
            delete currentScene;
        }

        // 新しいシーンに切り替え
        currentScene = next;
        currentScene->Init();
    }

    // 現在のシーンの更新処理
    void Update()
    {
        if(currentScene)
        {
            // プレイ時間を数える（タイトル以外のすべてのシーン。オプションを開いている間も数える）
            // シーンごとに書き足すと数え漏れが出るので、ここ 1 か所で数える
            // 時間は C_GameTime（C_Game::Update の最初で測る）。上限は 1 秒
            if(currentScene->CountsPlayTime())
            {
                C_SaveData::AddPlayTime( C_GameTime::RealDelta( ) );
            }

            currentScene->Update();
        }
    }

    // 現在のシーンの描画処理
    void Draw()
    {
        if(currentScene)
        {
            currentScene->Draw();
        }
    }
};

extern C_SceneManager g_SceneManager;
