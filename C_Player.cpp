#include "C_Player.h"
#include "C_GameTime.h"
#include "input.h"
#include <fstream>
#include <string>

// ================================================================================================================================================
// アニメーションの設定
// 画像はすべて横一列にコマが並んでいる（1 コマ 520 x 494）
// 下の値は初期値で、save/player_animation.txt があればその内容で上書きする（Animation Tool で編集・保存できる）
// ================================================================================================================================================
namespace
{
    const char * ANIM_SAVE_PATH = "save/player_animation.txt";
    const char * MOVE_SAVE_PATH = "save/player_move.txt";       // 動きの設定（ジャンプの高さ）

    // 状態ごとの初期値（名前、画像、コマ数、1 コマの秒数、優先度）
    // 優先度：待機 ＜ 歩き ＜ ブロック・上る
    // 　→ 待機は歩きにすぐ切り替わり、ブロック・上るは歩きに割り込まれず最後まで再生される
    struct DefaultClip
    {
        const char * name;
        const char * path;
        int frames;
        float interval;
        int priority;
    };

    const DefaultClip DEFAULT_CLIPS[] =
    {
        { "WAIT",  "assets/animation/Slime_Game_Wait.png",  8, 0.5f, 0 },
        { "WALK",  "assets/animation/Slime_Game_Walk.png",  6, 0.5f, 1 },
        { "BLOCK", "assets/animation/Slime_Game_Block.png", 8, 0.5f, 2 },
        { "CLIMB", "assets/animation/Slime_Game_Climb.png", 8, 0.5f, 2 },
    };
    static_assert(sizeof(DEFAULT_CLIPS) / sizeof(DEFAULT_CLIPS[0]) == static_cast<int>(C_Player::AnimState::COUNT),
        "DEFAULT_CLIPS は AnimState と同じ順・同じ数にする");
}

C_Player::~C_Player()
{
    ReleaseClips();
}

void C_Player::Init()
{
    scale = {53,50,1};      // プレイヤーの大きさ（1 コマの縦横比 520:494 に合わせている）
    size = {scale.x / 2,scale.y / 2,1};     // テクスチャサイズ

    speed = 3.0f;          // 移動スピード
    nowPos = pos;           // 現在地
    //nowKey = key;           // 現在地を初期値に

    // アニメーションの設定を初期値で作り、保存ファイルがあれば上書きする
    animData.clear();
    for (const auto & d : DEFAULT_CLIPS)
    {
        C_FrameAnimData data;
        data.name = d.name;
        data.texturePath = d.path;
        data.frameCount = d.frames;
        data.interval = d.interval;
        data.priority = d.priority;

        // 待機は、止まってから 2 秒たって切り替える（それまでは直前のアニメーションをくり返す）
        if (std::string(d.name) == "WAIT")
        {
            data.enterDelay = 2.0f;
        }
        animData.push_back(data);
    }
    C_FrameAnimFile::Load(ANIM_SAVE_PATH, animData);
    LoadMoveSettings();     // ジャンプの高さ

    // 画像を読み込む
    LoadTextures();

    isFacingLeft = false;
    ChangeAnim(AnimState::WAIT);
}

// アニメーションの画像を読み込む（設定の画像パスを使う）
void C_Player::LoadTextures()
{
    for (int i = 0; i < static_cast<int>(AnimState::COUNT); i++)
    {
        if (textures[i])
        {
            textures[i]->Uninit();
            delete textures[i];
        }
        textures[i] = new Texture2D();
        textures[i]->Init();
        textures[i]->SetTexture(animData[i].texturePath.c_str());
    }
}

// アニメーションの画像を解放する（何度呼んでもよい）
void C_Player::ReleaseClips()
{
    for (auto & tex : textures)
    {
        if (tex)
        {
            tex->Uninit();
            delete tex;
            tex = nullptr;
        }
    }
    renderer = nullptr;
}

// アニメーションを切り替える（最初のコマから再生し直す）
void C_Player::ChangeAnim(AnimState state)
{
    animState = state;

    // 待機・歩きはくり返し、ブロック・上るは 1 回だけ再生する（ツールで表示を固定しているときはくり返す）
    bool loop = (state == AnimState::WAIT || state == AnimState::WALK || forcedAnim >= 0);
    animPlayer.SetLoop(loop);
    animPlayer.Build(animData[static_cast<int>(state)], true);

    renderer = textures[static_cast<int>(state)];    // 今のアニメーションの画像で描画する
    hasPending = false;                              // 切り替えたので、切り替え待ちは消す
}

// 1 回だけ再生するアニメーション（ブロック・上る）が最後まで再生し終わったか
bool C_Player::IsOneShotFinished() const
{
    return animPlayer.IsFinished();
}

// 1 回だけ再生するアニメーションか（ブロック・上る）
bool C_Player::IsOneShotState(AnimState state)
{
    return state == AnimState::BLOCK || state == AnimState::CLIMB;
}

// 今のアニメーションが移動を待たせているか（「移動を待たせる」設定の 1 回だけのアニメーションを再生している途中）
bool C_Player::IsMoveLocked() const
{
    if (forcedAnim >= 0 || !IsOneShotState(animState) || animPlayer.IsFinished())
    {
        return false;
    }
    return animData[static_cast<int>(animState)].lockMove;
}

// ================================================================================================================================================
// アニメーションの再生を頼む
//
// 　① 同じアニメーション           … 1 回だけのもの（ブロック・上る）は最初から再生し直す。くり返すもの（待機・歩き）はそのまま
// 　② 今のものより優先度が低い     … 断る（今のものが 1 回だけで、もう再生し終わっていれば受け付ける）
// 　③ 優先度が同じか高い           … 今のものの「切り替えのタイミング」に従う
// 　　　すぐ切り替える             … その場で切り替える
// 　　　1 周終わってから           … 切り替え待ちにして、今の 1 周が終わったら切り替える
//
// 待機・歩きは毎フレーム頼まれるので、ブロック・上るの再生中は②で断られ続け、再生し終わってから切り替わる
// ================================================================================================================================================
void C_Player::RequestAnim(AnimState state)
{
    if (forcedAnim >= 0)
    {
        return;     // ツールで表示を固定しているときは切り替えない
    }

    // ① 同じアニメーション
    if (state == animState)
    {
        if (IsOneShotState(state))
        {
            ChangeAnim(state);      // もう一度ぶつかった・上ったときは最初から
        }
        else if (hasPending && !IsOneShotState(pendingAnim))
        {
            hasPending = false;     // 例：待機→歩きの切り替え待ち中に止まった → 待機のままでよいので取り消す
        }
        return;
    }

    const C_FrameAnimData & current = animData[static_cast<int>(animState)];
    const C_FrameAnimData & next = animData[static_cast<int>(state)];
    bool currentDone = IsOneShotState(animState) && animPlayer.IsFinished();

    // ② 優先度が低いものは断る
    if (!currentDone && next.priority < current.priority)
    {
        return;
    }

    // ③ すぐ切り替える
    if (currentDone || current.interrupt == C_AnimInterrupt::IMMEDIATE)
    {
        ChangeAnim(state);
        return;
    }

    // ③ 1 周終わってから切り替える：切り替え待ちにする
    if (hasPending)
    {
        // すでに同じものを待っている、またはもっと優先度の高いものを待っているなら、そのまま
        if (pendingAnim == state || animData[static_cast<int>(pendingAnim)].priority > next.priority)
        {
            return;
        }
    }
    hasPending = true;
    pendingAnim = state;
    pendingCycle = animPlayer.GetCycleCount();
}

// 行き先がギミックに阻まれたとき（ブロックのアニメーションを 1 回再生する）
void C_Player::PlayBlock(float targetX)
{
    // 行こうとした方向を向く（真上・真下なら向きはそのまま）
    if (targetX < pos.x)
    {
        isFacingLeft = true;
    }
    else if (targetX > pos.x)
    {
        isFacingLeft = false;
    }

    RequestAnim(AnimState::BLOCK);
}

// ブロックの上へ上るとき（上るアニメーションを 1 回再生する）
void C_Player::PlayClimb(float targetX)
{
    // 上る方向を向く（真上なら向きはそのまま）
    if (targetX < pos.x)
    {
        isFacingLeft = true;
    }
    else if (targetX > pos.x)
    {
        isFacingLeft = false;
    }

    RequestAnim(AnimState::CLIMB);
}

// ジャンプするとき（今の位置から宛先まで、山なりに描く）
void C_Player::PlayJump()
{
    isJumping = true;
    jumpStartX = pos.x;
}

// ------------------------------------------------------------------------------------------------------------------------------------------------
// Animation Tool から使う
// ------------------------------------------------------------------------------------------------------------------------------------------------

// 設定を変えたあとに呼ぶ（今そのアニメーションを再生していれば、だいたい同じ位置から作り直す）
void C_Player::OnAnimDataChanged(AnimState state)
{
    animData[static_cast<int>(state)].Clamp();
    if (animState == state)
    {
        animPlayer.Build(animData[static_cast<int>(state)], false);
        pendingCycle = animPlayer.GetCycleCount();  // 作り直すと周回数が 0 に戻るので合わせる
    }

    // 「1 周終わってから」をやめたなら、切り替え待ちはすぐ切り替える
    const C_FrameAnimData & current = animData[static_cast<int>(animState)];
    if (hasPending && current.interrupt == C_AnimInterrupt::IMMEDIATE)
    {
        ChangeAnim(pendingAnim);
    }
}

// ゲーム画面のプレイヤーを、指定したアニメーションのくり返し表示に固定する（-1 で解除）
void C_Player::SetForcedAnim(int state)
{
    forcedAnim = state;
    ChangeAnim(state >= 0 ? static_cast<AnimState>(state) : AnimState::WAIT);
}

bool C_Player::SaveAnimData() const
{
    bool animOk = C_FrameAnimFile::Save(ANIM_SAVE_PATH, animData);
    bool moveOk = SaveMoveSettings();       // ジャンプの高さもいっしょに保存する
    return animOk && moveOk;
}

bool C_Player::ReloadAnimData()
{
    bool ok = C_FrameAnimFile::Load(ANIM_SAVE_PATH, animData);
    LoadMoveSettings();
    ChangeAnim(animState);
    return ok;
}

// save/player_move.txt から読む（書式：「JumpHeight : 30」。ファイルが無ければ初期値のまま）
void C_Player::LoadMoveSettings()
{
    std::ifstream ifs(MOVE_SAVE_PATH);
    if (!ifs)
    {
        return;
    }

    std::string name, colon;
    float value = 0.0f;
    while (ifs >> name >> colon >> value)
    {
        if (name == "JumpHeight" && colon == ":")
        {
            SetJumpHeight(value);
        }
    }
}

// save/player_move.txt に保存する
bool C_Player::SaveMoveSettings() const
{
    std::ofstream ofs(MOVE_SAVE_PATH);
    if (!ofs)
    {
        return false;
    }
    ofs << "JumpHeight : " << jumpHeight << "\n";
    return true;
}

// 移動中かどうかでアニメーションを選び、コマを進める
void C_Player::UpdateAnimation()
{
    const float delta = C_GameTime::AnimDelta( );     // 1 フレームで進めるアニメーションの時間（速さの調整の倍率込み）

    bool isMoving = (key != nullptr) && (pos != key->pos);

    // 向かう方向を向く（真上・真下への移動なら向きはそのまま）
    // 移動を待たせている間は、ぶつかった方向を向いたままにする
    if (isMoving && !IsMoveLocked())
    {
        if (key->pos.x < pos.x)
        {
            isFacingLeft = true;
        }
        else if (key->pos.x > pos.x)
        {
            isFacingLeft = false;
        }
    }

    // 普段のアニメーション（移動中なら歩き、止まっていれば待機）を頼む
    // ブロック・上るの再生中は、優先度が低いので再生し終わるまで断られる
    // 止まってから待機に切り替わるまでの間（待機の enterDelay 秒。初期値 2 秒）は、直前のアニメーション（移動した後なら歩き）をくり返す
    if (isMoving)
    {
        idleTimer = 0.0f;
        holdAnim = AnimState::WALK;
        RequestAnim(AnimState::WALK);
    }
    else
    {
        idleTimer += C_GameTime::RealDelta();       // 実際に過ぎた時間で数える
        if (holdAnim != AnimState::WAIT && idleTimer < animData[static_cast<int>(AnimState::WAIT)].enterDelay)
        {
            RequestAnim(holdAnim);
        }
        else
        {
            holdAnim = AnimState::WAIT;
            RequestAnim(AnimState::WAIT);
        }
    }

    // コマを進める
    animPlayer.Update(delta);

    // 切り替え待ちがあり、今の 1 周（1 回だけのものは最後）まで再生し終わったら切り替える
    if (hasPending && (animPlayer.GetCycleCount() > pendingCycle || animPlayer.IsFinished()))
    {
        ChangeAnim(pendingAnim);
    }
}

void C_Player::Draw()
{
    // 隠しているなら（アイテムの演出で、画面の部品の手前に別に描いているとき）
    if (isHidden)
    {
        return;     // ここでは描かない
    }

    // ジャンプ中は、進んだ割合に合わせて山なりに高さを足して描く
    DirectX::SimpleMath::Vector3 drawPos = pos;
    if (isJumping && key != nullptr)
    {
        float total = fabsf(key->pos.x - jumpStartX);
        if (total > 0.0f)
        {
            float progress = 1.0f - fabsf(key->pos.x - pos.x) / total;
            drawPos.y += sinf(progress * 3.14159265f) * jumpHeight;
        }
    }

    // その場で跳ねている間も、山なりに高さを足して描く
    if (hopTimer > 0.0f && hopDuration > 0.0f)
    {
        float progress = 1.0f - hopTimer / hopDuration;
        drawPos.y += sinf(progress * 3.14159265f) * jumpHeight;
    }
    DrawCurrentFrame(drawPos);      // 今のコマを描く
}

// ================================================================================================================================================
// 今のコマを、指定した位置に描く
// アイテムの演出で、スライムをバーの手前（画面の部品）に描くときに使う。隠していても描く
// ================================================================================================================================================
void C_Player::DrawAt(const DirectX::SimpleMath::Vector3 & drawPos)
{
    DrawCurrentFrame(drawPos);      // 今のコマを描く
}

// ================================================================================================================================================
// 今のアニメーションの今のコマを、drawPos に描く（Draw と DrawAt で共通の部分）
// ================================================================================================================================================
void C_Player::DrawCurrentFrame(const DirectX::SimpleMath::Vector3 & drawPos)
{
    Texture2D * tex = textures[static_cast<int>(animState)];    // 今のアニメーションの画像
    // 画像が無ければ
    if (tex == nullptr)
    {
        return;     // 描かない
    }

    // 今のコマを選ぶ
    const C_FrameAnimData & data = animData[static_cast<int>(animState)];
    tex->SetUV(static_cast<float>(animPlayer.GetFrame()), 0, static_cast<float>(data.frameCount), 1);

    // 歩き・ブロック・上るは右向きの画像なので、左を向いているときは左右反転する（待機は向きがないので反転しない）
    tex->SetFlipX(animState != AnimState::WAIT && isFacingLeft);

    tex->Draw(drawPos, rot, scale, color);      // 描く
}

void C_Player::Uninit()
{
    ReleaseClips();
}

void C_Player::Update()
{
    // その場で跳ねる時間を進める
    if (hopTimer > 0.0f)
    {
        hopTimer -= C_GameTime::RealDelta();
    }

    // 宛先のキーへ移動する（「移動を待たせる」アニメーションの再生中は、終わるまで動かない）
    if (!IsMoveLocked())
    {
        UpdateMove();
    }
    UpdateAnimation();  // 移動中かどうかでアニメーションを切り替える
}

// 宛先のキーへ移動する
void C_Player::UpdateMove()
{
    if(key == nullptr)
    {
        return;
    }

    // 位置と宛先の位置が異なるとき
    if(pos != key->pos)
    {
        // 至近距離であれば、補正を効かせて終了
        if(pos.x <= key->pos.x + POS_CORRECTION &&
            pos.x >= key->pos.x - POS_CORRECTION &&
            pos.y <= key->pos.y + POS_CORRECTION &&
            pos.y >= key->pos.y - POS_CORRECTION)
        {
            pos = key->pos;
            return;
        }

        // このフレームで進む距離
        // speed は「1/60 秒あたりに進む距離」。実際に過ぎた時間に合わせて、画面の更新の速さに関係なく同じ速さで動かす
        float step = speed * C_GameTime::MoveDelta( ) * 60.0f;

        // 宛先のキーが斜めの時は、斜め移動が不自然に見えないように横の速さを補正する
        float stepX = (pos.y != key->pos.y) ? step * SPEED_CORRECTION : step;

        // 宛先を飛び越えないように、残りの距離より多くは進まない
        auto moveToward = [](float now,float target,float amount)
        {
            if(now < target){ return (now + amount > target) ? target : now + amount; }
            if(now > target){ return (now - amount < target) ? target : now - amount; }
            return now;
        };
        pos.x = moveToward( pos.x,key->pos.x,stepX );   // 左右へ移動する
        pos.y = moveToward( pos.y,key->pos.y,step );    // 上下へ移動する
    }

    // 宛先の位置と同じ座標になれば現在の立っているキーを更新
    if(pos==key->pos)
    {
        nowKey = key;
        isJumping = false;      // 着いたらジャンプは終わり
    }
}

void C_Player::SetPosKey(C_Key *startKey)
{
    key = startKey;
}

C_Key * C_Player::GetPlayerKey(/*int pluss*/)
{
    // もし引数がマイナスであればキーをデクリメント
    //if(pluss > 0)
    //{
    //    return key++;
    //}

    //else if(pluss < 0)
    //{
    //    return key--;
    //}

    // それ以外の場合はそのまま返す
    return key;
}

void C_Player::SetPlayerKey(C_Key *_key)
{
    key = _key;
}

C_Key * C_Player::GetPlayerNowKey()
{
    return nowKey;
}
