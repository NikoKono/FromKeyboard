#pragma once
#include "C_GameObject.h"
#include "C_StageKey.h"
// ================================================================================ 
// ステージライン
// ステージキー同士につながっているもの
// 
// 何が必要？
// ｜どこに表示させる？
// →ステージに配置されているステージキー1（始点）とステージキー2（終点）の位置を受け取る
// ｜始点と終点のキーがある場合は表示させる
// ｜もしどちらかがない状態（始点から1-1、4-5から終点など）の場合は表示しない
// 
// どうやって線を斜めにする？
// ｜始点と終点のキーの位置から線の長さを求める
// ｜始点と終点のキーの位置から線の角度を求める
// ｜線の長さと角度をもとに、線のスケールと回転を設定する
// ｜線の描画は、始点のキーの位置を基準にして行う
// ================================================================================

class C_StageLine:public C_GameObject
{
    private:
    C_StageKey * startKey;      // 始点のキー
    C_StageKey * endKey;        // 終点のキー

    public:
    Texture2D * lineTex;        // 線のテクスチャ
    bool  visible = true;       // 表示するか（まだ遊べないステージへのラインは表示しない）
    float reveal = 1.0f;        // 出現の演出中の伸び具合（0 = 始点のキーの位置 〜 1 = 終点のキーまで）
    void Init( )override;
    void Update( )override;
    void Draw( )override;

    void SetStartKey( C_StageKey * key ){ startKey = key; }     // 始点のキーを設定
    void SetEndKey( C_StageKey * key ){ endKey = key; }         // 終点のキーを設定
    void SetLineTex( Texture2D * tex ){ lineTex = tex; }        // 線のテクスチャを設定
    void SetPosition( DirectX::SimpleMath::Vector3 pos ){ this->pos = pos; }     // 線の位置を設定
    void SetRotation( DirectX::SimpleMath::Vector3 rot ){ this->rot = rot; }     // 線の回転を設定
    void SetScale( DirectX::SimpleMath::Vector3 scale ){ this->scale = scale; }     // 線の回転を設定
};