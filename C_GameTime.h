#pragma once
#include <chrono>

// =================================================================
// C_GameTime
// 1 フレームの間に実際に過ぎた時間を、ゲーム全体で 1 か所だけ測る
//
// ゲームのループは画面の更新の速さで回っていて、1 フレームが 1/60 秒とは限らない
// （120Hz の画面なら 1/120 秒）。固定の 0.016 秒で進めると、画面によって速さが変わってしまうので、
// 動き・アニメーション・タイマーは Delta( ) の時間で進める
//
// 使い方
// ｜C_Game::Update の最初で Tick( ) を 1 回だけ呼ぶ
// ｜進める側は C_GameTime::Delta( ) を使う
// =================================================================
class C_GameTime
{
    private:
        // 1 フレームで進める時間の上限
        // シーンの読み込みやウィンドウをつかんでいた間の時間を 1 度に進めると、
        // キャラクターがワープしたりタイマーが飛んだりするので、ここで止める（20FPS 相当）
        static constexpr float MAX_DELTA = 0.05f;

        // プレイ時間に使う上限（今までどおり 1 秒）
        static constexpr float MAX_REAL_DELTA = 1.0f;

        // ゲームの時間の進み方の基準（実際の時間の 2 倍）
        // これまでの動き・アニメーションは 120fps の画面で約 2 倍の速さで見ながら調整してきたので、
        // その見た目に合わせて、すべてを 2 倍の速さを基準にする
        static constexpr float BASE_SPEED = 2.0f;

        // 速さの調整の範囲（ImGui の「速さの調整」で変える）
        static constexpr float MIN_SCALE = 1.0f;
        static constexpr float MAX_SCALE = 10.0f;

        inline static std::chrono::steady_clock::time_point lastTime = std::chrono::steady_clock::now( );
        inline static float delta = BASE_SPEED / 60.0f;
        inline static float realDelta = 1.0f / 60.0f;

        // 種類ごとの速さの倍率（1.0 〜 10.0。save/speed_settings.txt に保存する）
        inline static float moveScale = 1.0f;       // 動き（プレイヤーの移動）
        inline static float animScale = 1.0f;       // アニメーション（コマ送り・Live2D）
        inline static float textScale = 1.0f;       // タイプライター表示（1 文字ずつ出す速さ）

        inline static bool windowOpen = false;      // 「速さの調整」ウィンドウを開いているか（F3）
        inline static bool saved = false;           // 保存したことを知らせる

        inline static bool fixedStep = false;       // 1 フレームの時間を 1/60 秒に決めるか（自動テストで使う）

    public:
        // 前のフレームからの時間を測る（1 フレームに 1 回だけ呼ぶ）
        static void Tick( )
        {
            auto now = std::chrono::steady_clock::now( );
            float elapsed = std::chrono::duration<float>( now - lastTime ).count( );
            lastTime = now;

            // 1 フレームの時間を決めているなら（自動テスト）
            if(fixedStep)
            {
                elapsed = 1.0f / 60.0f;     // 測った時間は使わず、いつも 1/60 秒にする（PC の重さに関係なく、毎回同じ結果になる）
            }

            realDelta = (elapsed > MAX_REAL_DELTA) ? MAX_REAL_DELTA : elapsed;
            delta = ((elapsed > MAX_DELTA) ? MAX_DELTA : elapsed) * BASE_SPEED;
        }

        // 1 フレームの時間を 1/60 秒に決める（自動テスト。最小化したウィンドウは画面の更新を待たないので、測った時間だとフレームごとの進み方が変わってしまう）
        static void SetFixedStep( bool enable ){ fixedStep = enable; }

        // 動き・アニメーション・タイマーを進める時間（秒。2 倍の速さが基準）
        static float Delta( ){ return delta; }

        // 種類ごとの倍率をかけた時間
        static float MoveDelta( ){ return delta * moveScale; }     // 動き
        static float AnimDelta( ){ return delta * animScale; }     // アニメーション
        static float TextDelta( ){ return delta * textScale; }     // タイプライター表示

        // プレイ時間を数える時間（秒。実際の時間。上限 1 秒）
        static float RealDelta( ){ return realDelta; }

        // ---------- 速さの調整（C_GameTime.cpp） ----------
        static void LoadSpeedSettings( );   // save/speed_settings.txt から読む（ゲームの起動時）
        static bool SaveSpeedSettings( );   // save/speed_settings.txt に保存する
        static void UpdateSpeedWindow( );   // F3 で開く・閉じる、開いていれば ImGui のウィンドウを描く
};
