#pragma once
#include "Scene.h"
#include "C_ScreenTransition.h"
#include "C_GameDialogue.h"

class C_TextRenderer;

// =========================================================================================
// リザルト画面
// クリアを表示し、talkWaitTime 秒たったら自動で暗くして、リザルト後の会話シーンへ移る
// （会話シーンのあとはセレクトシーンへ戻る。キー操作でほかの画面へ移ることはない）
//
// 今日やること
// 
// なぜか図形の色が暗いまま
// 線の淵と塗りつぶしの二色が同じ色になる原因を突き止めよう
// =========================================================================================

class C_ResultScene:public Scene
{
    private:
        int currentStageNum = 0;                    // クリアしたステージの番号

    // ---------- 星の数・クリアタイム（ゲームシーンから受け取る） ----------
    int resultStars = 0;                // 取った星の数（1 〜 3）
    float resultTime = 0.0f;            // クリアタイム（秒）
    int resultGimmickHits = 0;          // ギミックに引っかかった回数
    int resultBlockToggles = 0;         // ブロックを切り替えた回数
    int resultBlockLimit = 0;           // 星の条件：ブロックの切り替えの回数
    int resultGimmickLimit = 0;         // 星の条件：ギミックに引っかかった回数
    C_TextRenderer * starText = nullptr;    // ★★☆
    C_TextRenderer * timeText = nullptr;    // クリアタイム：00:12.34
    C_TextRenderer * blockText = nullptr;   // ブロックの切り替え：2 回（5 回未満で★）
    C_TextRenderer * gimmickText = nullptr; // ギミック：1 回（3 回未満で★）

    // ---------- 会話シーンへの自動の移り変わり ----------
    float talkWaitTime = 3.0f;          // リザルトを表示してから、自動で会話シーンへ移るまでの秒数
    float talkWaitTimer = 0.0f;         // リザルトを表示してからの時間（デバッグモード中は数えない）
    bool isLeavingToTalk = false;       // 終了トランジション中か（会話シーンへ移っている途中）
    C_ScreenTransition transition;      // 画面を暗くする（リザルトの終了トランジション）

    // オートセーブができなかったとき（空いているスロットが無いとき）に知らせるウィンドウ
    C_GameDialogue notice;
    bool hasNotice = false;

    bool isDebugMode = false;               // デバッグツール（編集）が有効かどうか
    bool isDragging = false;                // ドラッグしているかどうか

    Texture2D * bgTex = nullptr;            // 背景テクスチャ
    Texture2D * playerTex = nullptr;        // プレイヤーテクスチャ
    Texture2D * text_Clear = nullptr;       // 「Clear!」の文字テクスチャ
    Texture2D * upBarTex = nullptr;         // 上の帯テクスチャ

    C_UVAnimator * bgAnim = nullptr;        // 背景アニメーション

    C_GameObject * bgObject = nullptr;      // 背景オブジェクト
    C_GameObject * playerObj = nullptr;     // プレイヤーオブジェクト
    C_GameObject * text_ClearObj = nullptr; // 「Clear!」の文字オブジェクト
    C_GameObject * upBarObj = nullptr;      // 上の帯オブジェクト

    C_GameObject * selectedObject = nullptr;    // 選択中のオブジェクト


    C_UVAnimator * selectedAnim = nullptr;              // アニメーション管理クラス
    DirectX::SimpleMath::Vector2 dragOffset = {0,0};    // クリック位置とオブジェクト中心のずれ

    C_GameObject * PickObjectFromClick( );              // クリックしたオブジェクトを返す関数

    // テクスチャ読み込み + クリック判定用オブジェクト生成をまとめて行うヘルパー関数
    // outTexには生成したTexture2Dのポインタを、戻り値には生成したC_GameObjectのポインタを渡す
    C_GameObject * CreateTextureObject(
        Texture2D *& outTex,
        const char * texturePath,
        const std::string & saveID,
        DirectX::SimpleMath::Vector3 pos,
        DirectX::SimpleMath::Vector3 scale,
        DirectX::SimpleMath::Color color = {1,1,1,1}
    );

    void SavePositions( );
    void LoadPositions( );

    public:
    C_ResultScene( ){};
    ~C_ResultScene( ){};

    void Init( ) override;       // 初期化
    void Update( )override;      // 更新
    void Draw( )override;        // 描画
    void Uninit( )override;      // 終了
    void UIadjustmentSystem( C_UVAnimator * target );
    void SetStageNum( int num ){ currentStageNum = num; }

    // 星の数・クリアタイムと、その内訳・条件を受け取る（Init より前に呼ぶ）
    void SetResult( int stars,float seconds,int gimmickHits,int blockToggles,int blockLimit,int gimmickLimit )
    {
        resultStars = stars;
        resultTime = seconds;
        resultGimmickHits = gimmickHits;
        resultBlockToggles = blockToggles;
        resultBlockLimit = blockLimit;
        resultGimmickLimit = gimmickLimit;
    }

};