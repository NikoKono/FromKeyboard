#pragma once                // このヘッダーを 1 回だけ読み込む
#include "Texture2D.h"      // 画像（SetUV で、画像のどのコマを描くかを決める）

// ========================================================
// UVアニメーションを管理するクラス
// Texture2Dに対して、一定間隔でUVを切り替える
// （スプライトシート = 1 枚の画像に横 maxX × 縦 maxY のコマを並べたもの。描くコマを順に切り替えて動いて見せる）
// =======================================================

class C_UVAnimator
{
    private:
    Texture2D * tex;                // アニメーション対象のテクスチャ
    int frameX,frameY;              // 現在のX、Yフレーム番号（左から何列目、上から何行目のコマか。0 から数える）
    int maxX,maxY;                  // X,Y方向の最大フレーム数（分割数）
    float interval;                 // 何秒ごとに次のフレームへ進むか
    float timer;                    // 経過時間（前のコマに切り替えてからの秒数）
    bool isPlaying = true;          // アニメーション再生中かどうか
    bool isReplaying = false;       // 巻き戻し再生（最後のコマから最初のコマへ戻っている途中）か

    public:

    // =======================================================
    // コンストラクタ
    // t：アニメーションさせる画像　maxX・maxY：横・縦のコマ数　interval：1 コマの秒数
    // : のあとに並べたもの（初期化リスト）で、メンバーに最初の値を入れてから { } の中を行う
    // =======================================================

    C_UVAnimator( Texture2D * t,int maxX,int maxY,float interval )
    :tex( t ),frameX( 0 ),frameY( 0 ),
        maxX( maxX ),maxY( maxY ),
        interval( interval ),timer( 0.0f )
    {
        tex->SetUV( frameX,frameY,maxX,maxY );      // UV座標を設定（最初のコマ = 左上を描くようにする）
    }

    // =======================================================
    // 時間を進め、1 コマの秒数が過ぎたら次のコマへ切り替える
    // delta：1 フレームの時間（秒）
    // replay：true なら巻き戻し再生（最後まで行ったら逆向きに戻る）、false なら通常のループ再生（最後まで行ったら最初へ）
    // =======================================================
    void Update( float delta,bool replay )
    {
        // 再生中でなければ
        if(!isPlaying)
        {
            return;     // 再生中じゃないときは何もしない
        }

        timer += delta;     // 経過時間を進める

        // まだ 1 コマの秒数が過ぎていなければ
        if(timer < interval)
        {
            return;     // まだ次のフレームに進まない
        }

        timer = 0;      // 経過時間を 0 から数え直す

        int totalFrames = maxX * maxY;                  // 総フレーム数
        int currentIndex = frameY * maxX + frameX;      // 現在のフレームインデックス（左上から右へ 0, 1, 2 … と数えた通し番号）

        // 巻き戻し再生のものか判断
        if(replay)
        {
            // 巻き戻し再生じゃないとき、フレームを順に進める
            if(!isReplaying)
            {
                currentIndex++;     // 次のコマへ
                // 最後のコマまで来たら
                if(currentIndex >= totalFrames - 1)
                {
                    currentIndex = totalFrames - 1;     // 最後の駒にクランプ（それより先に行かないように収める）
                    isReplaying = true;                 // 巻き戻し再生に切り替え
                }
            }

            // 巻き戻し再生のとき、フレームを逆に進める
            else
            {
                currentIndex--;     // 前のコマへ
                // 最初のコマまで戻ったら
                if(currentIndex <= 0)
                {
                    currentIndex = 0;       // 最初の駒にクランプ（それより前に行かないように収める）
                    isReplaying = false;    // 巻き戻し再生を終了（次からまた順に進める）
                }
            }

        }

        // 巻き戻し再生でないとき
        else
        {
            // 通常ループ再生
            currentIndex++;     // 次のコマへ
            // 最後のコマを過ぎたら
            if(currentIndex >= totalFrames)
            {
                currentIndex = 0;       // 最初の駒に戻る（ループ）
            }
        }

        // 通し番号からX,Yに変換
        frameX = currentIndex % maxX;       // 列（通し番号を横のコマ数で割った余り）
        frameY = currentIndex / maxX;       // 行（通し番号を横のコマ数で割った商。int どうしの割り算なので小数は切り捨て）

        tex->SetUV( frameX,frameY,maxX,maxY );      // UV座標を設定（そのコマを描くようにする）
    }

    int GetFrameX( ) const { return frameX; }           // 今の列
    int GetFrameY( ) const { return frameY; }           // 今の行
    int GetMaxX( ) const { return maxX; }               // 横のコマ数
    int GetMaxY( ) const { return maxY; }               // 縦のコマ数
    float GetInterval( ) const { return interval; }     // 1 コマの秒数
    Texture2D * GetTexture( ) const { return tex; }     // アニメーションさせている画像
    bool GetIsPlaying( )const { return isPlaying; }     // 再生中か

    void SetFrameX( int x ) { frameX = x; }                         // 今の列を変える（画像の UV は次に Update でコマが進むまで変わらない）
    void SetFrameY( int y ) { frameY = y; }                         // 今の行を変える（同上）
    void SetMaxX( int x ) { maxX = x; }                             // 横のコマ数を変える
    void SetMaxY( int y ) { maxY = y; }                             // 縦のコマ数を変える
    void SetInterval( float i ) { interval = i; }                   // 1 コマの秒数を変える（速さを変える）
    void SetIsPlaying( bool playing ){ isPlaying = playing; }       // 再生する / 止める
};