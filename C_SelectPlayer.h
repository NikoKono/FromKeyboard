#pragma once
#include "C_GameObject.h"
#include "C_StageKey.h"
#include <queue>

// セレクトシーンでのプレイヤーの動き

// =====================================================
// なにをするか
// 入力によってステージキーの位置を確認してむかう
// そのキーに向かってX,Yのスピードを調整して向かわせる
// 
// 入力方向ってどうやって求める？
// 自分のキーから右上、右下、左上、左下のどこの座標にあるか確かめる
// くの字に配置されたステージでは右入力がお互いに取られてしまうため、
//      次のステージに進んだあとはリターンして処理をしないようにする
// 優先順位は次のステージへ進む＞前のステージへ戻る
// =====================================================

#define offsetY 50      // プレイヤーがキーよりどれくらい下に下がっているか（見やすさ）

class C_SelectPlayer:public C_GameObject
{
    private:
    DirectX::SimpleMath::Vector3 pos;   // 現在位置
    DirectX::SimpleMath::Vector3 targetPos = {0,0,0};   // 移動先の目標座標
    float moveSpeed;
    float normalSpeed = 800.0f;
    float jumpFieldMoveSpeed = 2000.0f;
    bool isJumping = false;

    int currentIndex = 0;   // キーコンテナ中の何番目かを記す
    int maxIndex = 1000;    // 行ける一番先のステージ番号
    bool inputLocked = false;

    std::vector<C_StageKey*> keys;
    std::queue<int> inputQueue;         // 移動方向をためるキュー

    C_StageKey * nowKey = nullptr;      // 現在キー
    C_StageKey * nextKey = nullptr;     // 次のキー
    C_StageKey * backKey = nullptr;     // 前のキー

    Texture2D * playerTex;  // プレイヤーテクスチャ


    public:
    void Init( )override;
    void Update( )override;
    void Draw( )override;
    void Uninit( )override;
    void SetTex(Texture2D* );
    C_StageKey * GetCurrentKey( )const{ return nowKey; }
    DirectX::SimpleMath::Vector3 GetDrawPos( )const{ return pos; }     // 描いている位置（セリフの吹き出しの基準）

    // 行ける一番先のステージ（まだ遊べないステージへは進めない）
    void SetMaxIndex( int index ){ maxIndex = index; }
    // 入力を受け付けないようにする（キャラクターの説明中・新しいステージの出現演出中）
    void SetInputLocked( bool locked ){ inputLocked = locked; }
    // 指定したステージキーの上にすぐ置く（キーの位置を読み込んだあとに呼ぶ）
    void PlaceAt( int index );

    // キーすべての情報を取得する
    void SetKeys(std::vector<C_StageKey*> );
    void JumpToStageNum( int stageNum );
};