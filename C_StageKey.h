#pragma once
#include "C_GameObject.h"
#include "Texture2D.h"

// ステージキー
enum STAGE_NUMBER
{
    STAGE_1_1,
    STAGE_1_2,
    STAGE_1_3,
    STAGE_1_4,
    STAGE_1_5,
    STAGE_2_1,
    STAGE_2_2,
    STAGE_2_3,
    STAGE_2_4,
    STAGE_2_5,
    STAGE_3_1,
    STAGE_3_2,
    STAGE_3_3,
    STAGE_3_4,
    STAGE_3_5,
    STAGE_4_1,
    STAGE_4_2,
    STAGE_4_3,
    STAGE_4_4,
    STAGE_4_5
};

class C_StageKey:public C_GameObject
{
    private:
    int   stageNum;                 // ステージ番号

    float keySizeX = 170.0f;        // キーサイズ
    float keySizeY = 140.0f;        // キーサイズ
    float leftNum;                  // UV 左から〇番目
    float upNum;                    // UV 上から〇番目

    bool  isClearFlg = false;       // クリアされているステージか

    STAGE_NUMBER STAGENUMBER = STAGE_1_1;       // 列挙型：ステージナンバー

    public:
    Texture2D * stageKeyTex;    // ステージキーテクスチャ
    bool  visible = true;       // 表示するか（まだ遊べないステージは表示しない）
    float popScale = 1.0f;      // 出現の演出中の大きさの倍率（1 で通常の大きさ）

    C_StageKey(){};     // コンストラクタ
    ~C_StageKey(){};    // デストラクタ

    void Init();        // 初期化
    void Update();      // 更新
    virtual void Draw();        // 描画

    void SetTex(Texture2D*);    // 外部からテクスチャを指定
    void SetStageNum(int);      // 外部からステージ番号を指定

    bool GetIsClear( )const{ return isClearFlg; }           // クリア状態の取得
    void SetIsClear( bool clear ){ isClearFlg = clear; }    // クリア状態の代入
    int  GetStageNum( )const { return stageNum; }           // ステージ番号の取得
};