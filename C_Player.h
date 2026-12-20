#pragma once
#include "Texture2D.h"
#include "C_Key.h"
#include "C_FrameAnimation.h"
#include "CharaEmotions.h"      // 感情の種類（EmotionType）

#define POS_CORRECTION 10
#define SPEED_CORRECTION 0.5f

// ================================================================================================================================================
// ゲームシーンのプレイヤー（スライム）
//
// ・キーからキーへ移動する
// ・状態に合わせてフレームアニメーションを切り替える
// 　　待機   … 何もしていないとき（assets/animation/Slime_Game_Wait.png）
// 　　歩き   … 移動中（assets/animation/Slime_Game_Walk.png）
// 　　ブロック … 行き先がギミックに阻まれたとき、1 回だけ再生して待機に戻る（assets/animation/Slime_Game_Block.png）
// 　　上る   … ブロックの上へ上るとき、1 回だけ再生する（assets/animation/Slime_Game_Climb.png）
// ・歩き・ブロック・上るの画像は右向きで描かれているので、左へ向かうときは左右反転して描画する
// 　（待機の画像は向きがないので反転しない）
// ・再生のしかた（範囲ループ・一時停止・速度変更）は save/player_animation.txt に保存し、Animation Tool（F2）で編集できる
// ・アニメーションには優先度があり、再生中のものより低いアニメーションには割り込まれない
// 　（初期値：待機 0 ＜ 歩き 1 ＜ ブロック・上る 2。歩いていてもブロックにぶつかればブロックが優先される）
// ================================================================================================================================================
class C_Player:public C_GameObject
{
    public:
    // アニメーションの種類
    enum class AnimState
    {
        WAIT,       // 待機
        WALK,       // 歩き
        BLOCK,      // 行き先がブロックだった
        CLIMB,      // ブロックの上へ上る

        COUNT       // 種類の数
    };

    private:
    float speed = 1.0f;         // 移動スピード

    DirectX::SimpleMath::Vector3 nowPos = {0,0,0};      // 現在地

    C_Key * key = nullptr;      // 宛先のキー
    C_Key * nowKey = nullptr;   // 今いるキー

    // ------------------------------------------------------------
    // アニメーション
    // ------------------------------------------------------------
    std::vector<C_FrameAnimData> animData;                          // 状態ごとの再生のしかた（AnimState の順）
    Texture2D * textures[static_cast<int>(AnimState::COUNT)] = {};  // 状態ごとの画像（AnimState の順）
    C_FrameAnimPlayer animPlayer;               // 今のアニメーションを再生する部品
    AnimState animState = AnimState::WAIT;      // 今のアニメーション
    bool isFacingLeft = false;                  // 左を向いているか（歩き・ブロック・上るのときに左右反転する）
    int forcedAnim = -1;                        // ツールで表示を固定しているアニメーション（-1 で固定しない）

    // ジャンプ（山なりに動く。見た目だけ高さを足すので、位置や到着の判定には影響しない）
    bool isJumping = false;
    float jumpStartX = 0.0f;                    // 跳んだ位置の X
    float jumpHeight = 30.0f;                   // 山の高さ（Animation Tool で変えられる。save/player_move.txt に保存）

    // 感情（アイテムを使うと変わる。最初は感情を持っていない）
    bool hasEmotion = false;                    // 感情を持っているか
    EmotionType emotion = HAPPY;                // 今の感情（hasEmotion が false のときは使わない）

    bool isHidden = false;                      // ふつうの Draw で描かないか（アイテムの演出で、バーの手前に別に描いている間）
    void DrawCurrentFrame(const DirectX::SimpleMath::Vector3 & drawPos);    // 今のコマを drawPos に描く（Draw と DrawAt で共通）

    // その場で跳ねる（スタートの演出で使う。見た目だけ高さを足す）
    float hopTimer = 0.0f;                      // 残り時間
    float hopDuration = 0.0f;                   // 跳ねる長さ

    void LoadMoveSettings();                    // save/player_move.txt から読む（ジャンプの高さ）
    bool SaveMoveSettings() const;              // save/player_move.txt に保存する

    // 止まってから待機に切り替わるまで
    float idleTimer = 0.0f;                     // 止まってからの時間（秒）
    AnimState holdAnim = AnimState::WAIT;       // 待機に切り替わるまでくり返す、直前のアニメーション（移動した後なら歩き）

    // 切り替え待ちのアニメーション（今のものが「1 周終わってから切り替える」設定のとき）
    bool hasPending = false;
    AnimState pendingAnim = AnimState::WAIT;
    int pendingCycle = 0;                       // 切り替え待ちにしたときの周回数（これより増えたら切り替える）

    bool IsOneShotFinished() const;             // 1 回だけ再生するアニメーションが最後まで再生し終わったか
    static bool IsOneShotState(AnimState state);    // 1 回だけ再生するアニメーションか（ブロック・上る）
    bool IsMoveLocked() const;                  // 今のアニメーションが移動を待たせているか

    // アニメーションの再生を頼む（優先度と切り替えのタイミングに従って、すぐ切り替える・待つ・断るを決める）
    void RequestAnim(AnimState state);

    void LoadTextures();
    void ReleaseClips();
    void ChangeAnim(AnimState state);           // アニメーションを切り替える（最初のコマから再生し直す）
    void UpdateMove();                          // 宛先のキーへ移動する
    void UpdateAnimation();                     // 移動中かどうかでアニメーションを選び、コマを進める

    public:
    ~C_Player() override;

    void Init()override;
    void Update()override;
    void Draw()override;
    void Uninit()override;

    void SetTexture(Texture2D *){}  // 以前の 1 枚絵用の名残（今はアニメーション画像をプレイヤー自身が読み込む）

    void SetPosKey(C_Key*);     // スタート時の位置をセット
    C_Key * GetPlayerKey(/*int*/);     // プレイヤーの今いるキーを取得

    void SetPlayerKey(C_Key*);  // プレイヤーの宛先を変更する
    void SetNowKey( C_Key * k ){ nowKey = k; }
    C_Key * GetPlayerNowKey();  // 立ち止まっているキーを取得する

    // 行き先がギミックに阻まれたときに呼ぶ（ブロックのアニメーションを 1 回再生する）
    // targetX … 行こうとしたキーの X 座標（その方向を向く）
    void PlayBlock(float targetX);

    // ブロックの上へ上るときに呼ぶ（上るアニメーションを 1 回再生する。移動中も歩きより優先する）
    // targetX … 上る先のキーの X 座標（その方向を向く）
    void PlayClimb(float targetX);

    // ジャンプするときに呼ぶ（宛先を変えたあとに呼ぶ。宛先に着くまで山なりに描く）
    void PlayJump();

    // その場で 1 回跳ねる（seconds 秒。高さはジャンプの高さと同じ）
    void PlayHop(float seconds) { hopDuration = seconds; hopTimer = seconds; }
    bool IsHopping() const { return hopTimer > 0.0f; }

    // ---------- 感情（アイテムを使うと変わる） ----------
    void SetEmotion(EmotionType e) { hasEmotion = true; emotion = e; }     // 感情を持たせる
    void ClearEmotion() { hasEmotion = false; }                             // 感情を無くす（ふつうの状態に戻す）
    bool HasEmotion() const { return hasEmotion; }                          // 感情を持っているか
    EmotionType GetEmotion() const { return emotion; }                      // 今の感情（HasEmotion が false のときは意味が無い）
    bool IsStanding() const { return key != nullptr && nowKey == key; }     // キーの上で止まっているか（宛先に着くと nowKey が宛先と同じになる）

    // ---------- アイテムの演出で使う ----------
    void SetHidden(bool hidden) { isHidden = hidden; }                      // ふつうの Draw で描かないようにする（演出で別の場所に描くとき）
    void DrawAt(const DirectX::SimpleMath::Vector3 & drawPos);              // 今のコマを、指定した位置に描く（隠していても描く）

    AnimState GetAnimState() const { return animState; }

    // ---------- Animation Tool から使う ----------
    C_FrameAnimData & GetAnimData(AnimState state) { return animData[static_cast<int>(state)]; }
    Texture2D * GetAnimTexture(AnimState state) { return textures[static_cast<int>(state)]; }
    void OnAnimDataChanged(AnimState state);    // 設定を変えたあとに呼ぶ
    void SetForcedAnim(int state);              // ゲーム画面の表示を指定のアニメーションに固定する（-1 で解除）
    int GetForcedAnim() const { return forcedAnim; }
    int GetAnimFrame() const { return animPlayer.GetFrame(); }
    bool HasPendingAnim() const { return hasPending; }
    AnimState GetPendingAnim() const { return pendingAnim; }
    bool GetMoveLocked() const { return IsMoveLocked(); }
    float GetIdleTimer() const { return idleTimer; }
    float GetJumpHeight() const { return jumpHeight; }
    void SetJumpHeight(float h) { jumpHeight = (h < 0.0f) ? 0.0f : h; }
    bool IsWaitingForIdle() const { return holdAnim != AnimState::WAIT; }   // 待機に切り替わるのを待っているか
    bool SaveAnimData() const;                  // save/player_animation.txt に保存する
    bool ReloadAnimData();                      // save/player_animation.txt から読み直す
};
