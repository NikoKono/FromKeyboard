#pragma once
#include "Scene.h"
#include "SimpleMath.h"
#include "C_Player.h"
#include "C_Key.h"
#include "C_KeyManager.h"
#include "C_GameObject.h"
#include "Texture2D.h"
#include "C_SceneManager.h"
#include "input.h"
#include <string>
#include "C_StageDataTypes.h"
#include "C_Dust.h"
#include "sound.h"
#include "C_GameDialogue.h"
#include "C_AnimationTool.h"
#include "C_PauseMenu.h"
#include "C_StageIntro.h"
#include "C_StageBoard.h"
#include "C_StageScore.h"
#include "C_StageResult.h"
#include "C_ScreenTransition.h"
#include "C_Inventory.h"        // アイテムの個数の計算
#include "C_InventoryBar.h"     // 画面上部のアイテムのバー
#include "C_ItemPresentation.h" // アイテムを使うときの演出
#include "C_ItemIcons.h"        // アイテムのアイコンの画像（バーと演出で 1 つを使い回す）
#include "C_ItemScreenEffect.h" // アイテムを使った後の画面の演出

// ==============================================================================
// C_GameScene
// ゲームシーン：ステージの流れをまとめる
//
// 流れ
// ｜スタートの演出（C_StageIntro）
// ｜→ 遊ぶ（キー入力でプレイヤーを動かす：C_KeyManager。ゲーム中のセリフ：C_GameDialogue）
// ｜　 ・左 Shift でポーズメニュー（C_PauseMenu）。セレクトに戻ることもできる
// ｜→ ゴールしたら、ゲームの画面のままリザルトを出す（C_StageResult）
// ｜→ リザルト後の会話シーンへ
//
// 役割ごとの部品
// ｜C_StageBoard  … キーボードの盤面（キーを並べる・つながり・ギミックを置く）
// ｜C_StageScore  … 星の数とクリアタイムを数える
// ｜C_StageIntro  … スタートの演出（F4 で長さを調整）
// ｜C_StageResult … ゴールしたときのリザルトの表示
// ｜C_PauseMenu   … ポーズメニュー
// ==============================================================================
class C_GameScene:public Scene
{
    private:
    // ---------- ステージの内容（セレクトシーンから受け取る） ----------
    int currentStageNum = 0;                // 今プレイしてるステージ
    char startKeyChar = 'Z';                // スタートのキー
    char goalKeyChar = 'M';                 // ゴールのキー
    std::vector<char> initialBlockedKeys;   // 開始時にブロック状態のキー
    std::vector<DustLink> initialDustLinks; // ほこりのあるキーの組
    std::vector<char> initialBrokenKeys;    // 開始時に故障しているキー
    std::vector<char> initialChipKeys;      // 開始時にチップがあるキー
    int stageBlockLimit = -1;               // 星の条件：StarBlockLimit（-1 なら共通の値）
    int stageGimmickLimit = -1;             // 星の条件：StarGimmickLimit（-1 なら共通の値）
    int initialItemCounts[ITEM_KIND_COUNT] = {};    // アイテムの最初の個数：ItemCounts（紙吹雪・雨雲・目覚ましの順）

    // ---------- 部品 ----------
    Texture2D * bgTex = nullptr;            // 背景
    C_StageBoard board;                     // キーボードの盤面
    C_Player * player = nullptr;            // プレイヤー
    C_Key * startKey = nullptr;             // スタートのキー
    C_Key * goalKey = nullptr;              // ゴールのキー
    C_KeyManager keyMgr;                    // キー入力でプレイヤーを動かす
    C_GameDialogue dialogue;                // ゲーム中のセリフ（画面上部のウィンドウ / キャラクターの吹き出し）
    C_AnimationTool animTool;               // プレイヤーのアニメーションを編集するツール（F2）
    C_StageScore score;                     // 星の数・クリアタイム
    C_StageIntro intro;                     // スタートの演出
    C_StageResult result;                   // ゴールしたときのリザルト
    C_PauseMenu pauseMenu;                  // ポーズメニュー（左 Shift）
    C_ScreenTransition transition;          // セレクトに戻るときに画面を暗くする
    bool isLeavingToSelect = false;         // セレクトに戻る途中か
    C_Inventory inventory;                  // アイテムの個数（ステージごとの初期値から始める）
    C_InventoryBar inventoryBar;            // 画面上部のアイテムのバー（¥ キーで開く）
    C_ItemPresentation itemPresentation;    // アイテムを使うときの演出（吸い込み・見せびらかし・ズーム）
    C_ItemIcons itemIcons;                  // アイテムのアイコンの画像（バーと演出に、描くときだけ貸す）
    C_ItemScreenEffect itemScreenEffect;    // アイテムを使った後の画面の演出（しずく・矢印・紙吹雪。画面が隠れた間に感情が変わる）
    bool CanOpenInventoryBar( );            // バーを開いてよい場面か
    void UpdateItemFlow( );                 // バー・アイテムの演出の更新（開く・選ぶ・使う・やめる）

    // アイテムを使った結果（使えなかったときは、その理由）
    enum class UseItemResult
    {
        OK,             // 使えた
        OPTION_OPEN,    // オプションを開いている
        MOVING,         // 移動中・落ちている途中
        SAME_EMOTION,   // もうその感情になっている
        NO_STOCK,       // 個数が 0
    };
    UseItemResult TryUseItem( ITEM item );                  // 使える場面か確かめてから 1 個使い、スライムの感情を変える
    static const char * GetUseItemResultText( UseItemResult r );   // 結果の説明（デバッグ画面に出す）

    // ---------- デバッグ画面（F1）の「インベントリ」 ----------
    int debugSelectedItem = 0;                              // プルダウンで選んでいるアイテムの番号
    UseItemResult debugLastResult = UseItemResult::OK;      // 最後に「使う」を押したときの結果
    bool hasDebugLastResult = false;                        // 一度でも「使う」を押したか（押す前は結果を出さない）
    void DrawInventoryDebugWindow( );                       // F1 のデバッグモードのときに、インベントリの画面を描く

    SOUND_LABEL GetFieldBGM( )const;        // ステージの面に合ったフィールドの BGM

    void SetupIntro( );                     // スタートの演出に、ギミックとスタート・ゴールの位置を渡す
    void UpdateObjects( );                  // シーンのオブジェクトを更新し、消えたものを片付ける
    void UpdatePlaying( bool isTypingInTool );  // 遊んでいる間の更新
    void PlayBlockedDialogue( C_KeyManager::BlockReason reason );  // ギミックに阻まれたときのセリフ
    void OnGoal( bool debugClear );         // ゴールしたとき（記録・オートセーブをして、リザルトを始める）
    void DrawGameWorld( );                  // 背景・キーボード・プレイヤーなど、カメラで映すもの

    public:
    C_GameScene(){};
    ~C_GameScene(){};

    void Init() override;       // 初期化
    void Update()override;      // 更新
    void Draw()override;        // 描画
    void Uninit()override;      // 終了

    // ---------- ステージの内容（Init より前に呼ぶ） ----------
    void SetStageNum( int num ){ currentStageNum = num; }
    void SetBlockedKeys( const std::vector<char> & keys ){ initialBlockedKeys = keys; }
    void SetDustLinks( const std::vector<DustLink> & links ){ initialDustLinks = links; }
    void SetBrokenKeys( const std::vector<char> & keys ){ initialBrokenKeys = keys; }
    void SetChipKeys( const std::vector<char> & keys ){ initialChipKeys = keys; }
    void SetStartGoalKey( char start,char goal )
    {
        startKeyChar = start;
        goalKeyChar = goal;
    }
    // 星の条件の回数（-1 なら save/score_rules.txt の共通の値）
    void SetStarLimits( int blockLimit,int gimmickLimit )
    {
        stageBlockLimit = blockLimit;
        stageGimmickLimit = gimmickLimit;
    }
    // アイテムの最初の個数（紙吹雪・雨雲・目覚ましの順）
    void SetItemCounts( const int counts[ITEM_KIND_COUNT] )
    {
        // アイテムの種類の数だけ
        for(int i = 0; i < ITEM_KIND_COUNT; i++)
        {
            initialItemCounts[i] = counts[i];       // 写す（配列は = でまとめて写せないので、1 つずつ）
        }
    }
};
