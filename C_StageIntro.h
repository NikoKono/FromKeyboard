#pragma once                        // このヘッダーを 1 回だけ読み込む（何度 #include されても 2 回目以降は読み飛ばす）
#include "C_ScreenTransition.h"     // 画面を暗くする・明るくするトランジション（C_ScreenTransition）
#include "SimpleMath.h"             // Vector3 などの数学の型（DirectX::SimpleMath）
#include <vector>                   // std::vector（ギミックの一覧に使う）

// ポインタとして使うだけのクラスは、名前だけ先に知らせておく（前方宣言。中身は .cpp で #include する）
class C_Player;             // プレイヤー（5. で跳ねさせる）
class C_Key;                // キー（故障・ブロックのギミック）
class C_GameObject;         // ゲームオブジェクト（ほこり・チップのギミック）
class C_TextRenderer;       // 文字を描く部品（『ゲームスタート！』の画像が無いときに使う）
class Texture2D;            // 画像

// ================================================================================================================
// スタートの演出の長さ（秒。save/intro_settings.txt に保存し、F4 の画面で変えられる）
// ================================================================================================================
struct C_IntroSettings
{
    // ギミックの種類（演出する順番。上から 0, 1, 2, 3 の番号になる）
    enum GimmickType
    {
        GIMMICK_DUST,       // 0：ほこり
        GIMMICK_BROKEN,     // 1：故障したキー
        GIMMICK_BLOCK,      // 2：ブロック状態のキー
        GIMMICK_CHIP,       // 3：チップ
        GIMMICK_COUNT,      // 4：種類の数（配列の大きさに使う。ギミックの種類としては使わない）
    };

    float fadeIn = 0.6f;                                        // 1. 真っ暗な画面から明るくする
    float gimmick[GIMMICK_COUNT] = {2.0f,2.0f,2.0f,2.0f};       // 2. ギミックの種類ごと（もやもやが出て、ギミックがポップアップするまで）
    float toGoal = 1.0f;                                        // 3. ゴールへズーム
    float goalHold = 0.6f;                                      // 　 ゴールを見せ続ける
    float toStart = 1.0f;                                       // 4. スタート地点へ
    float hop = 0.6f;                                           // 5. プレイヤーが跳ねる
    float gameStart = 1.6f;                                     // 6. 『ゲームスタート！』

    void Load( );           // save/intro_settings.txt を読む（無ければ上の値のまま）
    bool Save( ) const;     // save/intro_settings.txt に保存する（const：このメンバー関数は中の値を書き換えない）
};

// ================================================================================================================
// C_StageIntro
// ステージが始まるときの演出
//
// 流れ（すべて終わったら、プレイヤーを動かせるようになる）
// ｜1. トランジション             … 真っ暗な画面から明るくする
// ｜2. ギミックの演出             … ほこり → 故障 → ブロック → チップ の順に、出る場所にもやもやが出てギミックがポップアップする
// ｜                               　（その種類が無いステージでは飛ばす。演出が始まるまでは、ギミックを隠しておく）
// ｜3. ゴールへカメラがズーム  　 … 全体の表示から、ゴールのキーへ寄っていく
// ｜4. スタート地点へズーム       … ゴールからスタートのキーへ、寄ったまま動く
// ｜5. プレイヤーのアニメーション … その場で 1 回跳ねる
// ｜6. 『ゲームスタート！』       … カメラを全体の表示に戻しながら、画像を大きく出して消す
//
// 『ゲームスタート！』の画像は assets/texture/Game/Text_GameStart.png
// まだ無いあいだは、ゲーム画面に使わない仮の画像（タイトルの「はじめから」）を出す
//
// 長さは F4 の画面（スタートの演出）で変えられ、「最初から再生」でその場で確かめられる
// ================================================================================================================
class C_StageIntro
{
    public:
        // 演出するギミック 1 つ分（ゲームシーンが作って、Init で渡す）
        struct Gimmick
        {
            C_IntroSettings::GimmickType type = C_IntroSettings::GIMMICK_DUST;      // ギミックの種類
            C_Key * key = nullptr;                                                  // 故障・ブロックのキー（ほこり・チップのときは nullptr）
            C_GameObject * obj = nullptr;                                           // ほこり・チップのオブジェクト（故障・ブロックのときは nullptr）
            DirectX::SimpleMath::Vector3 pos;                                       // もやもやを出す位置
            DirectX::SimpleMath::Vector3 baseScale = {1,1,1};                       // 元の大きさ（ポップアップのあとに戻す）
        };

    private:
        // 演出の段階（enum class：Phase::FadeIn のように、必ず「Phase::」を付けて書く列挙型）
        enum class Phase
        {
            FadeIn,         // 1. トランジション
            Gimmick,        // 2. ギミックの演出（gimmickStep の種類を演出している）
            ToGoal,         // 3. ゴールへズーム
            GoalHold,       // 　 ゴールを少し見せる
            ToStart,        // 4. スタート地点へ
            Hop,            // 5. プレイヤーのアニメーション
            GameStart,      // 6. 『ゲームスタート！』
            Done,           // 終わり
        };

        C_IntroSettings settings;       // 段階ごとの長さ
        Phase phase = Phase::Done;      // 今の段階（Init → Restart で FadeIn から始まる）
        int gimmickStep = 0;            // 演出しているギミックの種類（GimmickType の番号）
        float timer = 0.0f;             // 今の段階が始まってからの時間（秒。実際の時間）
        bool finishedNow = false;       // 終わった瞬間か（TakeFinished で受け取る）

        DirectX::SimpleMath::Vector3 goalPos;       // ゴールのキーの位置
        DirectX::SimpleMath::Vector3 startPos;      // スタートのキーの位置
        std::vector<Gimmick> gimmicks;              // 演出するギミックの一覧
        C_Player * player = nullptr;                // プレイヤー（5. で跳ねさせる）

        // カメラ（その段階の位置と倍率。ApplyCamera で g_Camera に渡す）
        DirectX::SimpleMath::Vector3 cameraOffset = {0,0,0};    // カメラの位置（0,0,0 が全体の表示）
        float cameraZoom = 1.0f;                                // ズームの倍率（1.0 が等倍）

        C_ScreenTransition fade;                                                // 1. の明るくするトランジション
        Texture2D * whiteTex = nullptr;                                         // 白い画像（『ゲームスタート！』の後ろの暗い帯に、黒く塗って使う）
        Texture2D * hazeTex = nullptr;                                          // もやもや（ほこりの画像を薄く重ねる）
        Texture2D * startTex = nullptr;                                         // 『ゲームスタート！』の画像（仮の画像も含む）
        DirectX::SimpleMath::Vector3 startTexSize = {640.0f,160.0f,1.0f};       // 『ゲームスタート！』を描く大きさ
        C_TextRenderer * startText = nullptr;                                   // 画像がどちらも無いときの文字

        bool toolOpen = false;      // F4：スタートの演出の画面を開いているか
        bool toolSaved = false;     // その画面で「保存」したか（「保存しました」を出す）

        void ChangePhase( Phase next );                     // 次の段階に切り替える（段階の始めにすることも行う）
        bool HasGimmick( int type ) const;                  // その種類のギミックがあるか
        void NextGimmickStep( );                            // 次の種類のギミックへ（無ければ 3. へ）
        void HideGimmicks( );                               // まだ演出していないギミックを隠す
        void ShowGimmick( Gimmick & g,float popScale );     // ギミックを見せる（popScale：大きさの倍率。0 なら隠したまま）
        void UpdateCamera( );                               // 段階に合わせて、カメラの位置とズームを決める

    public:
        // 準備する（ゴール・スタートの位置、演出するギミックの一覧、プレイヤーを受け取る）
        void Init( const DirectX::SimpleMath::Vector3 & goal,const DirectX::SimpleMath::Vector3 & start,
                   const std::vector<Gimmick> & gimmickList,C_Player * playerPtr );
        void Uninit( );     // 片付ける（画像の解放）

        void Restart( );        // 最初から再生し直す（F4 の画面から）
        void Update( );         // 演出中に毎フレーム呼ぶ
        void UpdateTool( );     // 毎フレーム呼ぶ（F4 で開く・閉じる、開いていれば ImGui の画面を描く）

        void ApplyCamera( ) const;      // ゲームの画面を描く前に呼ぶ（カメラの位置とズームを演出に合わせる）
        void DrawWorld( );              // ゲームの画面の上に描く（もやもや）
        void DrawScreen( );             // カメラを戻してから描く（『ゲームスタート！』と、明るくするトランジション）

        bool IsPlaying( ) const { return phase != Phase::Done; }    // 演出の途中か（終わっていなければ true）

        // 演出が終わった瞬間を 1 回だけ受け取る（受け取ったら false に戻すので、次からは false が返る）
        bool TakeFinished( )
        {
            bool f = finishedNow;       // 今の値を取っておく
            finishedNow = false;        // 1 回受け取ったら戻す
            return f;                   // 取っておいた値を返す
        }
};
