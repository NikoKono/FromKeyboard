#pragma once
#include "C_Key.h"
#include "C_Player.h"

#include <queue>
#include <deque>
#include <vector>

#define BottomNum 2

// キーに対応したオブジェクトをプレイヤーに引き渡すマネージャー
class C_KeyManager
{
    public:
    // ギミックに阻まれた理由（ゲーム中のセリフを出すのに使う）
    enum class BlockReason
    {
        NONE,       // 阻まれていない
        DUST,       // 移動先との間にほこりがある
        BROKEN,     // 移動先のキーが故障している
        BLOCKED,    // 移動先のキーがブロック状態
        FALL_BROKEN,// 落ちる道の途中に故障したキーがある
        FALL_DUST,  // 落ちる道の途中にほこりがある
    };

    private:
    BlockReason lastBlockReason = BlockReason::NONE;    // 最後に阻まれた理由（TakeBlockReason で受け取ると NONE に戻る）

    bool goalFlg;       // ゴールしているかどうか
    bool isMove = true;    // 動ける状態かどうか

    std::queue<C_Key *> inputQueue;     // 入力キュー
    C_Key * firstKey = nullptr;     // 最初に入力されたキー
    C_Key * currentKey = nullptr;       // 最後に押されたキー

    C_Key * goalKey = nullptr;      // 最後に押されたキー
    C_Key * startKey = nullptr;     // 最後に押されたキー

    std::vector<C_Key *> keys;  // キーコンテナ
    C_Player * player;          // プレイヤー情報

    // 落ちる道（移動先のキーに着いたあと、上から順に 1 つずつ落ちていくキー）
    // 1 段ずつ順番に通るので、途中のキーのチップも拾える
    std::deque<C_Key *> fallRoute;

    // 落ちる道を調べた結果
    enum class FallResult
    {
        OK,         // 着地できる（落ちない場合も含む）
        NO_KEY,     // 下の左右どちらにもキーが無い（入力を受け付けない）
        BROKEN,     // 落ちる道の途中に故障したキーがある（移動しない）
        DUST,       // 落ちる道の途中にほこりがある（移動しない）
    };

    int blockToggleCount = 0;   // キーのブロックを切り替えた回数（通常 → ブロック・ブロック → 通常のどちらも 1 回）

    public:
    bool IsFalling( ) const { return !fallRoute.empty( ); }    // 落ちている途中か
    bool IsMoveMode( ) const { return isMove; }                // 移動の状態か（false ならキーをブロックに変える状態。Space で切り替わる）
    int GetBlockToggleCount( ) const { return blockToggleCount; }

    private:

    bool IsStandable( C_Key * key ) const;     // そのキーに立っていられるか（一番下の段、または左下・右下に足場がある）
    bool IsJump( C_Key * from,C_Key * to ) const;  // from から to への移動がジャンプか（足場のブロックが通常のキーを 1 つはさんで飛んでいる）
    FallResult BuildFallRoute( C_Key * from,bool toRight,std::vector<C_Key *> & route ) const;    // from から落ちる道を調べる
    void UpdateFallRoute( );                    // 落ちる道を 1 段ずつ進める

    void UpdateGoalKeyHighlight( );
    void UdateChipPickup( );
    bool AllChipsCollected( )const;

    public:
    void Init(char start,char goal);
    void Update();

    void SetPlayer(C_Player *);                 // ゲームシーンから生成されたプレイヤーをセット
    void SetKeys(std::vector<C_Key *>_keys);    // ゲームシーンから生成されたキーをセットする
    bool IsGoal();                              // ゴールしているかを返す

    // 最後にギミックに阻まれた理由を受け取る（受け取ったら NONE に戻るので、1 回の阻まれにつき 1 回だけ受け取れる）
    BlockReason TakeBlockReason( )
    {
        BlockReason reason = lastBlockReason;
        lastBlockReason = BlockReason::NONE;
        return reason;
    }

    // キー設定
    int ConvertCharToVk(char c);            // 入力されたキーを数字にして返す
    bool IsNeighbor(C_Key *,C_Key * b);     // 隣り合ったきーか判断する
    void QueueSetKey();                     // 入力されたキーをキューに入れる

    void KeyBlockChange();                  // 入力されたキーをブロックへ変更する処理
    void PlayerMove();                      // プレイヤーをキー入力で動かす処理

    bool IsUpperMove(C_Key *&);
    void HandleUpperMove(C_Key *& next);    // 上段移動



    // プレイヤーの一つ隣のキーを返す関数
    C_Key * PlayerNeighborKey(int);
};