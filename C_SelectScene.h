#pragma once
#include "Scene.h"
#include "Texture2D.h"
#include "C_StageKey.h"
#include "C_StageLine.h"
#include "C_SelectPlayer.h"
#include "C_SelectManager.h"
#include "C_StageDataTypes.h"
#include "C_ExploredBadge.h"
#include "C_GameDialogue.h"
#include "C_SaveMenu.h"
#include "C_SaveSelectionView.h"
#include "C_StageStartConfirm.h"
#include "C_InputActions.h"
#include "ItemType.h"           // アイテムの種類の数（ITEM_KIND_COUNT。ステージごとのアイテムの個数に使う）
#include <vector>

// ==================================================================================
// ステージ読み込みの際にブロック状態になっているキーを指定する
// =================================================================================
class C_GameScene;

class C_SelectScene:public Scene
{
    private:
    int  allStage = 20;                                 // すべてのステージ数
    float cameraOffsetX = 0.0f;                         // カメラのオフセット量

    Texture2D * bgTex = nullptr;                        // テクスチャ：背景
    Texture2D * p_stageLine;                            // テクスチャ：ステージライン
    Texture2D * p_stageKeyTex;                          // テクスチャ：ステージキー
    Texture2D * p_playerTex;                            // テクスチャ：プレイヤー
    Texture2D * areaBgTex;                              // ４舞分がつながった１枚の画像
    Texture2D * exploredBadgeTex = nullptr;                              // ４舞分がつながった１枚の画像

    C_StageKey * p_stageKey;                            // ステージキー
    C_SelectPlayer* cSelectPlayer;                      // プレイヤー    
    C_SelectManager selectMgr;                          // セレクトマネージャー

    std::vector<C_StageKey *> stageKey;                 // ステージキー管理コンテナ
    std::vector<C_StageLine *> stageLines;              // ステージライン管理コンテナ
    std::vector<C_GameObject *> areaBgObjects;
    std::vector<C_ExploredBadge *> exploredBadges;

    // Init内の各処理を分割したもの
    void CreateStageLines( );                           // ステージライン作成
    void CreateStageKeys( );                            //　ステージキー作成
    void SetupStageLines( );                            // ステージライン条件作成
    void CreatePlayer( );                               // プレイヤー作成

    // Update内の処理を分割したもの
    void HandleEnterKey( );                             // エンターキーが入力されたか確認する
    void DebugMouseClickLog( );                         // デバッグ：マウスクリック入力を確認する

    void UpdateStageKeyHighlight( );                    // プレイヤーのいる位置のキーだけ強調表示
    void HandleShortcutKeys( );                         // ショートカットの処理
    void JumpToNextArea( int direction );               // 面ごとにプレイヤーを移動させる

    void UpdateCameraFollow( );                         // カメラ追従機能
    void CreateAreaBackgrounds( );
    void CreateExploredBadges( );
    void UpdateExploredBadges( );

    // ---------- 遊べるステージ（1-1 から順に、クリアしたところの次まで） ----------
    // 遊べないステージのキーと、そこへ向かうラインは表示しない
    // 新しく遊べるようになったステージは、セレクトシーンに戻ってきたときに
    // 「ラインが伸びる → キーが飛び出す」演出で出現させる
    int maxPlayable = 0;                                // 遊べる一番先のステージ番号
    void ApplyStageVisibility( );                       // 遊べるところまでのキーとラインだけ表示する

    enum class RevealPhase { None, Wait, Line, Key, After };
    RevealPhase revealPhase = RevealPhase::None;
    int revealStage = -1;                               // 出現させているステージ番号
    float revealTimer = 0.0f;
    void StartNextReveal( );                            // まだ出現させていないステージがあれば、次の演出を始める
    void UpdateReveal( );
    bool playedUnlockTalk = false;                      // 出現のあとのセリフを流したか

    // ---------- キャラクターの説明（save/select_dialogue.txt） ----------
    // 初めてセレクトシーンに来たとき（プロローグのあと）に TUTORIAL、新しいステージが出たときに UNLOCK を流す
    C_GameDialogue dialogue;
    bool IsInputLocked( )const;                         // 説明中・出現演出中は、移動・ステージ決定を受け付けない

    void DrawProgressDebug( );                          // デバッグ画面：進み具合の確認・リセット

    // ---------- セーブ画面（Ctrl + S） ----------
    // 3 つのスロットのどれにでも保存できる。今遊んでいるデータと同じスロットは「上書きしますか？」を確かめる
    // 開いている間は、プレイヤーの移動・ステージの決定を受け付けない。Backspace で閉じる
    C_SaveMenu saveMenu;                                // 状態と操作のルール
    C_SaveSelectionView saveView;                       // 描画（セーブデータ選択画面と同じ見た目）

    // ---------- ステージを始める前の確認（ステージ名・記録・はい / いいえ） ----------
    C_StageStartConfirm startConfirm;
    void StartStage( int stageNum );                    // ステージを始める（ゲームシーンへ）
    C_InputActions inputActions;                        // 上下左右・決定・戻るのキーの割り当て
    void OpenSaveMenu( );
    void UpdateSaveMenu( );
    void RefreshSaveView( );                            // セーブファイルを読み直して、表示を作り直す（保存したあとにも呼ぶ）


    public:
    C_SelectScene(){};                                  // コンストラクタ
    ~C_SelectScene(){};                                 // デストラクタ

    void Init() override;                               // 初期化
    Texture2D * CreateTex( const char * filePath );
    void Update()override;                              // 更新
    void Draw()override;                                // 描画
    void Uninit()override;                              // 終了
    void Destroy( Texture2D *& tex);

    static C_GameScene * CreateStage( int stageNum );   // ゲームステージ作成

    private:
    struct StageData                                    // 各ステージの情報
    {
        char startKey;
        char goalKey;
        std::vector<char> blockedKeys;                  // ブロック状態のキーを格納する配列
        std::vector<DustLink> dustLinks;
        std::vector<char> brokenKeys;                   // 壊れているキーを格納する配列
        std::vector<char> chipKeys;                     // チップが乗っているキーを格納する配列
        int starBlockLimit = -1;                        // 星の条件：この回数以上ブロックを切り替えると ★2 が取れない（-1 なら共通の値）
        int starGimmickLimit = -1;                      // 星の条件：この回数以上ギミックに引っかかると ★3 が取れない（-1 なら共通の値）
        int itemCounts[ITEM_KIND_COUNT] = {};           // アイテムの最初の個数（紙吹雪・雨雲・目覚ましの順。書いていなければすべて 0）
    };

    static std::vector<StageData> stageDataTable;       // ステージデータ格納コンテナ

    static void LoadStageDataTable( );                  // テキストファイルから読み込む
};