#include "C_StageIntro.h"           // このクラスの宣言
#include "C_Player.h"               // プレイヤー（PlayHop で跳ねさせる）
#include "C_Key.h"                  // キー（SetColor・GetIsBlock・scale）
#include "C_GameObject.h"           // ゲームオブジェクト（color・scale）
#include "C_TextRenderer.h"         // 文字を描く部品
#include "C_GameTime.h"             // 1 フレームの間に過ぎた時間（RealDelta）
#include "Texture2D.h"              // 画像
#include "Camera.h"                 // カメラ（g_Camera）
#include "input.h"                  // キー入力（F4）
#include "sound.h"                  // 効果音（g_Sound）
#include "system/imgui/imgui.h"     // ImGui（F4 の画面）

#include <filesystem>       // std::filesystem::exists（画像のファイルがあるかを調べる）
#include <fstream>          // std::ifstream / std::ofstream（ファイルの読み書き）
#include <sstream>          // std::istringstream（1 行を名前と値に分ける）
#include <string>           // std::string
#include <cmath>            // sinf・cosf

using namespace DirectX::SimpleMath;    // Vector3 などを「DirectX::SimpleMath::」を付けずに書けるようにする

// 名前の無い namespace：この .cpp の中だけで使う定数と関数（ほかのファイルからは見えない）
namespace
{
    const char * SETTINGS_PATH = "save/intro_settings.txt";     // 長さを保存するファイル

    const float ZOOM_IN = 2.0f;             // 寄ったときのズームの倍率
    const float ZOOM_OUT_RATE = 0.4f;       // 6. のうち、カメラを全体の表示に戻すのに使う割合
    const float HAZE_RATE = 0.6f;           // 2. のうち、もやもやを出している割合（残りでポップアップする）

    // 『ゲームスタート！』の画像（無ければ仮の画像、それも無ければ文字）
    const char * START_TEXTURE_PATH = "assets/texture/Game/Text_GameStart.png";         // 専用の画像
    const char * TEMP_START_TEXTURE_PATH = "assets/texture/Title/Text_begin.png";       // 仮：タイトルの「はじめから」（513 x 174）

    const float Z_HAZE = -1.0f;             // もやもやの奥行き（キー・ギミックより手前）
    const float Z_START_TEXT = -6.5f;       // 『ゲームスタート！』の奥行き（ほかの画面の部品より手前）

    //const char * GIMMICK_NAMES[C_IntroSettings::GIMMICK_COUNT] = {"ほこり","故障したキー","ブロック","チップ"};                   // F4 の画面に出す名前（GimmickType の順）
    //const char * GIMMICK_KEYS[C_IntroSettings::GIMMICK_COUNT] = {"GimmickDust","GimmickBroken","GimmickBlock","GimmickChip"};     // 保存ファイルでの名前（GimmickType の順）
    const char* GIMMICK_NAMES[C_IntroSettings::GIMMICK_COUNT] = { "ブロック","ほこり","故障したキー","チップ" };                    // F4 の画面に出す名前（GimmickType の順）
    const char* GIMMICK_KEYS[C_IntroSettings::GIMMICK_COUNT] = { "GimmickBlock","GimmickDust","GimmickBroken","GimmickChip" };      // 保存ファイルでの名前（GimmickType の順）

    // =========================================================================================================================================
    // なめらかに動かす（0 ～ 1 の t を、最初と最後がゆっくりになるように変える）
    // =========================================================================================================================================
    float Smooth( float t )
    {
        // 0 より小さければ 0 にする
        if(t < 0.0f) t = 0.0f;
        // 1 より大きければ 1 にする
        if(t > 1.0f) t = 1.0f;
        return t * t * (3.0f - 2.0f * t);       // 3t² − 2t³（smoothstep と呼ばれる式）
    }

    // =========================================================================================================================================
    // ポップアップの大きさ（t が 0 → 1 に進む間に、大きさが 0 → 1.2 → 1.0 と変わる）
    // =========================================================================================================================================
    float PopScale( float t )
    {
        // まだ始まっていない：大きさ 0（見えない）
        if(t <= 0.0f) return 0.0f;

        // 前の 6 割：0 から 1.2 まで大きくなる
        if(t < 0.6f)  return Smooth( t / 0.6f ) * 1.2f;

        // 残りの 4 割：1.2 から 1.0 まで少し縮む
        if(t < 1.0f)  return 1.2f - 0.2f * Smooth( (t - 0.6f) / 0.4f );

        return 1.0f;    // 終わったら元の大きさ
    }
}

// =============================================================================================================================================
// 長さの設定を save/intro_settings.txt から読む
// 書式：「名前 : 値」を 1 行ずつ（FadeIn・GimmickDust など）。ファイルが無いときや、読めない行は今の値のまま
// =============================================================================================================================================
void C_IntroSettings::Load( )
{
    std::ifstream ifs( SETTINGS_PATH );     // ファイルを開く
    // 開けなければ（ファイルが無ければ）何もしない
    if(!ifs)
    {
        return;     // 終了
    }

    std::string line;       // 読んだ 1 行

    // 1 行ずつ、最後まで読む
    while(std::getline( ifs,line ))
    {
        std::istringstream ss( line );      // 1 行を空白で区切って読むための部品
        std::string name,colon;             // 名前と「:」
        float value = 0.0f;                 // 値

        // 「名前 : 値」の形で読めない行・マイナスの値は飛ばす
        if(!(ss >> name >> colon >> value) || colon != ":" || value < 0.0f)
        {
            continue;       // 次の行へ
        }

        // 名前に合った長さに代入する
        if(name == "FadeIn")         fadeIn = value;
        else if(name == "ToGoal")    toGoal = value;
        else if(name == "GoalHold")  goalHold = value;
        else if(name == "ToStart")   toStart = value;
        else if(name == "Hop")       hop = value;
        else if(name == "GameStart") gameStart = value;
        // ギミックの種類ごとの名前（GimmickDust など）と比べる
        for(int i = 0; i < GIMMICK_COUNT; i++)
        {
            // 名前が同じなら、その種類の長さに代入する
            if(name == GIMMICK_KEYS[i])
            {
                gimmick[i] = value;     // その種類の長さ
            }
        }
    }
}

// =============================================================================================================================================
// 長さの設定を save/intro_settings.txt に保存する（保存できたら true）
// =============================================================================================================================================
bool C_IntroSettings::Save( ) const
{
    std::ofstream ofs( SETTINGS_PATH );     // ファイルを開く（前の中身は消して書き直す）

    // 開けなければ、保存できなかったことを返す
    if(!ofs)
    {
        return false;       // 失敗
    }

    ofs << "FadeIn : " << fadeIn << "\n";       // 1. の長さ

    // ギミックの種類ごとに 1 行ずつ書く
    for(int i = 0; i < GIMMICK_COUNT; i++)
    {
        ofs << GIMMICK_KEYS[i] << " : " << gimmick[i] << "\n";      // 2. の長さ（GimmickDust : 2 など）
    }

    ofs << "ToGoal : " << toGoal << "\n"            // 3. の長さ
        << "GoalHold : " << goalHold << "\n"        // ゴールを見せる長さ
        << "ToStart : " << toStart << "\n"          // 4. の長さ
        << "Hop : " << hop << "\n"                  // 5. の長さ
        << "GameStart : " << gameStart << "\n";     // 6. の長さ

    return true;                                    // 成功
}

// =============================================================================================================================================
// 準備する
// ｜ゴール・スタートの位置、演出するギミックの一覧、プレイヤーを覚える
// ｜ギミックの元の大きさを覚える・長さの設定を読む・画像を読み込む
// ｜最後に Restart で、ギミックを隠して 1. から始める
// =============================================================================================================================================
void C_StageIntro::Init( const Vector3 & goal,const Vector3 & start,const std::vector<Gimmick> & gimmickList,C_Player * playerPtr )
{
    goalPos = goal;             // 引数で指定されたゴール位置を代入
    startPos = start;           // 引数で指定されたスタート位置を代入
    gimmicks = gimmickList;     // 指定されたギミックの一覧をコピーして持っておく
    player = playerPtr;         // プレイヤーを覚えておく（5. で跳ねさせる）

    // ギミックの元の大きさを覚えておく（ポップアップのあとに戻す）
    for(auto & g : gimmicks)
    {
        // オブジェクト（ほこり・チップ）なら、オブジェクトの大きさを覚える
        if(g.obj)      g.baseScale = g.obj->scale;

        // キー（故障・ブロック）なら、キーの大きさを覚える
        else if(g.key) g.baseScale = g.key->scale;
    }

    settings.Load( );       // 段階ごとの長さを save/intro_settings.txt から読む

    fade.Init( );       // 明るくするトランジションの準備

    whiteTex = new Texture2D( );                                    // 『ゲームスタート！』の後ろに敷く帯の画像を作る
    whiteTex->SetTexture( "assets/texture/Common/White.png" );      // 白い画像（描くときに黒く塗る）
    whiteTex->Init( );                                              // 初期化

    hazeTex = new Texture2D( );                                 // もやもやの画像を作る
    hazeTex->SetTexture( "assets/texture/Game/Dust.png" );      // ほこりの画像を、もやもやとして使う
    hazeTex->Init( );                                           // 初期化

    // 『ゲームスタート！』：専用の画像 → 仮の画像（タイトルの「はじめから」） → 文字 の順に探す
    const char * texPath = nullptr;     // 使う画像のパス（どちらも無ければ nullptr のまま）

    // 専用の画像のファイルがあれば、それを使う
    if(std::filesystem::exists( START_TEXTURE_PATH ))
    {
        texPath = START_TEXTURE_PATH;           // 専用の画像
        startTexSize = {640.0f,160.0f,1.0f};    // 描く大きさ
    }

    // 無ければ、仮の画像があればそれを使う
    else if(std::filesystem::exists( TEMP_START_TEXTURE_PATH ))
    {
        texPath = TEMP_START_TEXTURE_PATH;      // 仮の画像（タイトルの「はじめから」）
        startTexSize = {513.0f,174.0f,1.0f};    // 元の画像と同じ大きさ
    }

    // 画像が見つかったら、画像を読み込む
    if(texPath)
    {
        startTex = new Texture2D( );        // 画像を作る
        startTex->SetTexture( texPath );    // 見つかった画像を読み込む
        startTex->Init( );                  // 初期化
    }

    // どちらも無ければ、文字で出す
    else
    {
        startText = new C_TextRenderer( );              // 文字を描く部品を作る
        startText->Init( );                             // 初期化
        startText->SetFontSize( 80 );                   // 文字の大きさ
        startText->SetFontColor( 1.0f,0.85f,0.3f );     // 文字の色（黄色）
        startText->SetText( "ゲームスタート！" );       // 出す文字
        startText->pos = {0.0f,0.0f,Z_START_TEXT};      // 画面の中心
        startTexSize = startText->scale;                // 文字の画像の大きさを、描く大きさにする
    }

    Restart( );     // ギミックを隠して、1. から始める
}

// =============================================================================================================================================
// 片付ける
// ｜途中で終わっても、ギミックは見える状態に戻しておく
// ｜読み込んだ画像・文字の部品を解放する
// =============================================================================================================================================
void C_StageIntro::Uninit( )
{
    // ギミックをすべて、元の大きさで見える状態にする
    for(auto & g : gimmicks)
    {
        ShowGimmick( g,1.0f );      // 大きさの倍率 1.0（元の大きさ）で見せる
    }

    fade.Uninit( );                                                 // トランジションの片付け
    Texture2D ** textures[] = {&whiteTex,&hazeTex,&startTex};       // 解放する画像の「ポインタのアドレス」の一覧（解放したあと nullptr を入れるため）

    // 一覧の画像を 1 つずつ解放する
    for(Texture2D ** tex : textures)
    {
        // 画像があれば（nullptr でなければ）解放する
        if(*tex)
        {
            (*tex)->Uninit( );      // 画像の片付け
            delete *tex;            // メモリを解放する
            *tex = nullptr;         // 解放したことが分かるように nullptr にする
        }
    }

    // 文字の部品があれば解放する
    if(startText)
    {
        startText->Uninit( );       // 文字の部品の片付け
        delete startText;           // メモリを解放する
        startText = nullptr;        // 解放したことが分かるように nullptr にする
    }
}

// =============================================================================================================================================
// 最初から再生し直す（Init の最後と、F4 の画面の「最初から再生」で呼ぶ）
// ｜ギミックをいったん元の大きさに戻してから、すべて隠す
// ｜カメラを全体の表示に戻し、真っ暗にして 1. から始める
// =============================================================================================================================================
void C_StageIntro::Restart( )
{
    // ギミックを隠す（元の大きさは Init で覚えてある）
    for(auto & g : gimmicks)
    {
        ShowGimmick( g,1.0f );      // 途中で再生し直したときのために、いったん元の大きさに戻す
    }

    gimmickStep = 0;    // まだどの種類も演出していない
    HideGimmicks( );    // ギミックをすべて隠す

    cameraOffset = {0,0,0};             // カメラの位置を全体の表示に戻す
    cameraZoom = 1.0f;                  // ズームを等倍に戻す
    fade.SetBlack( true );              // すぐに真っ暗にする
    finishedNow = false;                // 終わった瞬間の印を消す
    ChangePhase( Phase::FadeIn );       // 1. から始める
}

// =============================================================================================================================================
// その種類のギミックがあるか（一覧の中に、type と同じ種類が 1 つでもあれば true）
// =============================================================================================================================================
bool C_StageIntro::HasGimmick( int type ) const
{
    // 一覧のギミックを 1 つずつ見る
    for(const auto & g : gimmicks)
    {
        // 同じ種類が見つかったら
        if(g.type == type)
        {
            return true;    // ある
        }
    }
    return false;       // 無い
}

// =============================================================================================================================================
// まだ演出していないギミックを隠す
// ｜ほこり・チップ：透明にする　故障：普通のキーの色にする　ブロック：ブロック状態を外す
// =============================================================================================================================================
void C_StageIntro::HideGimmicks( )
{
    // 一覧のギミックを 1 つずつ見る
    for(auto & g : gimmicks)
    {
        // 今の種類より前の種類は、もう演出したので隠さない
        if(g.type < gimmickStep)
        {
            continue;       // 次のギミックへ
        }

        // 種類ごとに隠し方を変える
        switch(g.type)
        {
            // ほこり・チップ：オブジェクトを透明にする
            case C_IntroSettings::GIMMICK_DUST:
            case C_IntroSettings::GIMMICK_CHIP:
                // オブジェクトがあれば透明にする（まだ置かれていない）
                if(g.obj) g.obj->color.w = 0.0f;
                break;      // switch を抜ける

            // 故障：普通のキーの色にする
            case C_IntroSettings::GIMMICK_BROKEN:
                // キーがあれば白に戻す（まだ故障していない）
                if(g.key) g.key->SetColor( 1.0f,1.0f,1.0f );
                break;      // switch を抜ける

            // ブロック：ブロック状態を外す
            case C_IntroSettings::GIMMICK_BLOCK:
                // キーがあればブロック状態を外す（まだブロックになっていない。GetIsBlock は値そのものを返すので代入できる）
                if(g.key) g.key->GetIsBlock( ) = false;
                break;      // switch を抜ける

            // それ以外：何もしない
            default:
                break;      // switch を抜ける
        }
    }
}

// =============================================================================================================================================
// ギミックを見せる（popScale：元の大きさに対する倍率。0 なら見えないまま）
// ｜ほこり・チップ：見えるようにして、大きさを変える
// ｜故障：灰色にして、大きさを変える　ブロック：ブロック状態にして、大きさを変える
// =============================================================================================================================================
void C_StageIntro::ShowGimmick( Gimmick & g,float popScale )
{
    Vector3 s = g.baseScale * popScale;     // 元の大きさ × 倍率
    s.z = g.baseScale.z;                    // 奥行きの大きさは変えない
    // 種類ごとに見せ方を変える
    switch(g.type)
    {
        // ほこり・チップ
        case C_IntroSettings::GIMMICK_DUST:
        case C_IntroSettings::GIMMICK_CHIP:
            // オブジェクトがあれば
            if(g.obj)
            {
                g.obj->color.w = (popScale > 0.0f) ? 1.0f : 0.0f;       // 倍率が 0 より大きければ見える（1.0）、0 なら透明（0.0）
                g.obj->scale = s;                                       // 大きさ
            }
            break;      // switch を抜ける

        // 故障したキー
        case C_IntroSettings::GIMMICK_BROKEN:
            // キーがあれば
            if(g.key)
            {
                // 倍率が 0 より大きければ灰色にする（故障キーは灰色）
                if(popScale > 0.0f) g.key->SetColor( 0.5f,0.5f,0.5f );
                g.key->scale = s;       // 大きさ
            }
            break;      // switch を抜ける

        // ブロック状態のキー
        case C_IntroSettings::GIMMICK_BLOCK:
            // キーがあれば
            if(g.key)
            {
                // 倍率が 0 より大きければブロック状態にする
                if(popScale > 0.0f) g.key->GetIsBlock( ) = true;
                g.key->scale = s;       // 大きさ
            }
            break;      // switch を抜ける

        // それ以外：何もしない
        default:
            break;      // switch を抜ける
    }
}

// =============================================================================================================================================
// 次の種類のギミックへ
// ｜今の種類は、元の大きさで見せておく
// ｜そのステージに無い種類は飛ばす。残りが無ければ 3.（ゴールへズーム）へ
// =============================================================================================================================================
void C_StageIntro::NextGimmickStep( )
{
    // 今の種類のギミックを探す
    for(auto & g : gimmicks)
    {
        // 今の種類なら、元の大きさで見せる
        if(g.type == gimmickStep)
        {
            ShowGimmick( g,1.0f );      // 倍率 1.0（元の大きさ）
        }
    }

    gimmickStep++;      // 次の種類へ

    // 種類が残っていて、その種類のギミックが無ければ、さらに次の種類へ
    while(gimmickStep < C_IntroSettings::GIMMICK_COUNT && !HasGimmick( gimmickStep ))
    {
        gimmickStep++;      // 次の種類へ
    }

    timer = 0.0f;       // 次の種類の時間を 0 から数える

    // すべての種類が終わったら
    if(gimmickStep >= C_IntroSettings::GIMMICK_COUNT)
    {
        ChangePhase( Phase::ToGoal );       // 3. ゴールへズームへ
    }
}

// =============================================================================================================================================
// 次の段階に切り替える
// ｜時間を 0 に戻し、段階の始めにすることを行う
// ｜　1. 明るくし始める　2. 最初にある種類を探す（無ければ 3. へ）　5. プレイヤーを跳ねさせる
// ｜　6. 効果音を鳴らす　終わり：終わった瞬間の印を付ける
// =============================================================================================================================================
void C_StageIntro::ChangePhase( Phase next )
{
    phase = next;       // 段階を切り替える
    timer = 0.0f;       // その段階の時間を 0 から数える

    // 段階ごとに、始めにすることを行う
    switch(phase)
    {
        // 1. トランジション：真っ暗な画面から明るくし始める
        case Phase::FadeIn:
            fade.StartFadeIn( settings.fadeIn );    // 決めた長さで明るくする
            break;                                  // switch を抜ける

        // 2. ギミックの演出：最初にある種類から始める（ギミックが無ければ飛ばす）
        case Phase::Gimmick:
            gimmickStep = 0;    // 最初の種類（ほこり）から

            // 種類が残っていて、その種類のギミックが無ければ、次の種類へ
            while(gimmickStep < C_IntroSettings::GIMMICK_COUNT && !HasGimmick( gimmickStep ))
            {
                gimmickStep++;      // 次の種類へ
            }

            // どの種類も無ければ
            if(gimmickStep >= C_IntroSettings::GIMMICK_COUNT)
            {
                ChangePhase( Phase::ToGoal );       // 3. ゴールへズームへ
            }
            break;      // switch を抜ける

        // 5. プレイヤーのアニメーション：その場で跳ねさせる
        case Phase::Hop:
            // プレイヤーがいれば
            if(player)
            {
                player->PlayHop( settings.hop );    // 決めた長さで 1 回跳ねる
            }
            break;      // switch を抜ける

        // 6. 『ゲームスタート！』
        case Phase::GameStart:
            g_Sound.Play( SOUND_LABEL_SE007 );      // SE：ゲームスタート
            break;                                  // switch を抜ける

        // 終わり
        case Phase::Done:
            finishedNow = true;     // 終わった瞬間の印（TakeFinished で受け取る）
            break;                  // switch を抜ける

        // それ以外（3. 4. ゴールを見せる）：始めにすることは無い
        default:
            break;      // switch を抜ける
    }
}

// =============================================================================================================================================
// 演出中に毎フレーム呼ぶ
// ｜時間を進め、段階ごとの長さがたったら次の段階へ
// ｜2. では、もやもやを出している間は隠したまま、そのあとギミックをポップアップさせる
// ｜最後にカメラの位置とズームを決める
// =============================================================================================================================================
void C_StageIntro::Update( )
{
    // 演出が終わっていれば何もしない
    if(phase == Phase::Done)
    {
        return;     // 終了
    }

    const float dt = C_GameTime::RealDelta( );      // 1 フレームの間に実際に過ぎた時間（秒）
    timer += dt;                                    // 今の段階の時間を進める
    fade.Update( dt );                              // トランジションを進める

    // 段階ごとに、時間が経過したら次の段階へ
    switch(phase)
    {
        // 1. トランジション：明るくなりきったら（長さが 0 ならすぐに）2. へ
        case Phase::FadeIn:
            // 明るくなりきったか、長さが 0 以下なら 2. へ
            if(fade.IsFinished( ) || settings.fadeIn <= 0.0f) ChangePhase( Phase::Gimmick );
            break;      // switch を抜ける

        // 2. ギミックの演出（case の中で変数を作るので { } で囲む）
        case Phase::Gimmick:
        {
            // もやもやを出している間は隠したまま、そのあとポップアップさせる
            float duration = settings.gimmick[gimmickStep];                                                     // 今の種類の長さ
            float popStart = duration * HAZE_RATE;                                                              // ポップアップが始まる時間（前の 6 割はもやもや）
            float popT = (duration - popStart > 0.0f) ? (timer - popStart) / (duration - popStart) : 1.0f;      // ポップアップの進み具合（0 → 1。もやもやの間はマイナス）

            // 一覧のギミックを 1 つずつ見る
            for(auto & g : gimmicks)
            {
                // 今の種類なら、進み具合に合った大きさで見せる
                if(g.type == gimmickStep)
                {
                    ShowGimmick( g,PopScale( popT ) );      // 大きさ 0 → 1.2 → 1.0
                }
            }

            // 今の種類の長さがたったら、次の種類へ
            if(timer >= duration)
            {
                NextGimmickStep( );     // 次の種類へ（無ければ 3. へ）
            }
            break;      // switch を抜ける
        }

        // 3. ゴールへズーム：長さがたったら、ゴールを見せる
        case Phase::ToGoal:    if(timer >= settings.toGoal)    ChangePhase( Phase::GoalHold );  break;

        // ゴールを見せる：長さがたったら 4. へ
        case Phase::GoalHold:  if(timer >= settings.goalHold)  ChangePhase( Phase::ToStart );   break;

        // 4. スタート地点へ：長さがたったら 5. へ
        case Phase::ToStart:   if(timer >= settings.toStart)   ChangePhase( Phase::Hop );       break;

        // 5. 跳ねる：長さがたったら 6. へ
        case Phase::Hop:       if(timer >= settings.hop)       ChangePhase( Phase::GameStart ); break;

        // 6. 『ゲームスタート！』：長さがたったら終わり
        case Phase::GameStart: if(timer >= settings.gameStart) ChangePhase( Phase::Done );      break;

        // それ以外：何もしない
        default: break;
    }

    UpdateCamera( );    // 段階に合わせて、カメラの位置とズームを決める
}

// =============================================================================================================================================
// 段階に合わせて、カメラの位置とズームを決める（実際にカメラへ渡すのは ApplyCamera）
// ｜3. 全体 → ゴールへ寄る　ゴールを見せる　4. ゴール → スタートへ動く　5. スタートに寄ったまま
// ｜6. 長さの前の 4 割で、スタート → 全体の表示に戻す　それ以外：全体の表示
// =============================================================================================================================================
void C_StageIntro::UpdateCamera( )
{
    // ラムダ式（その場で作る小さな関数）：経過時間 t と長さ total から、なめらかな進み具合（0 ～ 1）を求める
    auto ratio = [](float t,float total)
    {
        return (total > 0.0f) ? Smooth( t / total ) : 1.0f;     // 長さが 0 ならすぐに 1（終わり）
    };

    const Vector3 overview = {0,0,0};                   // 全体の表示のときのカメラの位置
    Vector3 goal = {goalPos.x,goalPos.y,0.0f};          // ゴールのキーの位置（カメラは x と y だけ動かす）
    Vector3 start = {startPos.x,startPos.y,0.0f};       // スタートのキーの位置

    // 段階ごとに、カメラの位置とズームを決める
    switch(phase)
    {
        // 3. ゴールへズーム：全体の表示からゴールへ寄っていく（case の中で変数を作るので { } で囲む）
        case Phase::ToGoal:
        {
            float t = ratio( timer,settings.toGoal );           // 進み具合（0 → 1）
            cameraOffset = Vector3::Lerp( overview,goal,t );    // 全体の表示とゴールの間を、進み具合の割合で決める（Lerp：線形補間）
            cameraZoom = 1.0f + (ZOOM_IN - 1.0f) * t;           // 等倍から寄ったときの倍率まで
            break;                                              // switch を抜ける
        }

        // ゴールを見せる：ゴールに寄ったまま
        case Phase::GoalHold:
            cameraOffset = goal;        // ゴールの位置
            cameraZoom = ZOOM_IN;       // 寄ったときの倍率
            break;                      // switch を抜ける

        // 4. スタート地点へ：寄ったまま、ゴールからスタートへ動く
        case Phase::ToStart:
            cameraOffset = Vector3::Lerp( goal,start,ratio( timer,settings.toStart ) );     // ゴールとスタートの間を、進み具合の割合で決める
            cameraZoom = ZOOM_IN;                                                           // 寄ったときの倍率
            break;                                                                          // switch を抜ける

        // 5. 跳ねる：スタートに寄ったまま
        case Phase::Hop:
            cameraOffset = start;       // スタートの位置
            cameraZoom = ZOOM_IN;       // 寄ったときの倍率
            break;                      // switch を抜ける

        // 6. 『ゲームスタート！』：長さの前の 4 割で、スタートから全体の表示に戻す（case の中で変数を作るので { } で囲む）
        case Phase::GameStart:
        {
            float t = ratio( timer,settings.gameStart * ZOOM_OUT_RATE );    // 進み具合（0 → 1）
            cameraOffset = Vector3::Lerp( start,overview,t );               // スタートと全体の表示の間
            cameraZoom = ZOOM_IN + (1.0f - ZOOM_IN) * t;                    // 寄ったときの倍率から等倍まで
            break;                                                          // switch を抜ける
        }
        // それ以外（1. 2. 終わり）：全体の表示
        default:
            cameraOffset = overview;    // 全体の表示の位置
            cameraZoom = 1.0f;          // 等倍
            break;                      // switch を抜ける
    }
}

// =============================================================================================================================================
// カメラの位置とズームを、演出に合わせる（ゲームの画面を描く前に呼ぶ）
// =============================================================================================================================================
void C_StageIntro::ApplyCamera( ) const
{
    g_Camera.SetOffset2D( cameraOffset );       // カメラの位置
    g_Camera.SetZoom2D( cameraZoom );           // ズームの倍率
}

// =============================================================================================================================================
// ゲームの画面の上に描く（2. のもやもや）
// ｜ギミックが出る場所に、3 つの小さなもやを回しながら重ねる
// ｜もやもやの間はふくらむように濃くなり、ポップアップが始まると薄くなって消える
// =============================================================================================================================================
void C_StageIntro::DrawWorld( )
{
    // 2. の途中でなければ、または画像が無ければ何もしない
    if(phase != Phase::Gimmick || hazeTex == nullptr)
    {
        return;     // 終了
    }

    float duration = settings.gimmick[gimmickStep];                                                                                             // 今の種類の長さ
    float hazeEnd = duration * HAZE_RATE;                                                                                                       // もやもやを出し終える時間
    float t = (hazeEnd > 0.0f) ? timer / hazeEnd : 1.0f;                                                                                        // もやもやの進み具合（0 → 1）
    float alpha = (t < 1.0f) ? 0.75f * Smooth( t * 2.0f ) : 0.75f * (1.0f - Smooth( (timer - hazeEnd) / (duration - hazeEnd + 0.0001f) ));      // 濃さ（もやもやの間は濃くなり、ポップアップ中は薄くなる。0.0001 は 0 で割らないため）

    // 見えないほど薄ければ描かない
    if(alpha <= 0.0f)
    {
        return;     // 終了
    }

    // 一覧のギミックを 1 つずつ見る
    for(const auto & g : gimmicks)
    {
        // 今の種類でなければ飛ばす
        if(g.type != gimmickStep)
        {
            continue;       // 次のギミックへ
        }

        // 3 つの小さなもやを、ゆっくり回しながら重ねる
        for(int i = 0; i < 3; i++)
        {
            float angle = timer * 2.0f + i * 2.094f;                                                                    // 回る角度（2.094 ラジアン ≒ 120 度ずつずらす）
            float wobble = 1.0f + 0.15f * sinf( timer * 6.0f + i );                                                     // ふくらんだり縮んだりする大きさの倍率
            Vector3 p = {g.pos.x + cosf( angle ) * 14.0f,g.pos.y + sinf( angle ) * 8.0f,Z_HAZE - 0.01f * i};            // 描く位置（ギミックの周りを小さく回る）
            hazeTex->Draw( p,{0,0,angle * 0.3f},{70.0f * wobble,45.0f * wobble,1.0f},{0.85f,0.85f,0.85f,alpha} );       // 位置・回転・大きさ・色（薄い灰色）で描く
        }
    }
}

// =============================================================================================================================================
// カメラを戻してから描く
// ｜6. 『ゲームスタート！』：大きく飛び出して少し縮み、最後の 2 割の時間で消える（後ろに暗い帯を敷く）
// ｜1. の明るくするトランジション（一番手前）
// =============================================================================================================================================
void C_StageIntro::DrawScreen( )
{
    // 6. 『ゲームスタート！』の途中なら
    if(phase == Phase::GameStart)
    {
        float total = settings.gameStart;                                                                       // 6. の長さ
        float s = PopScale( (total > 0.0f) ? timer / (total * 0.25f) : 1.0f );                                  // 大きさの倍率（長さの前の 2 割 5 分で 0 → 1.2 → 1.0）
        float fadeTime = total * 0.2f;                                                                          // 消えていく時間（長さの最後の 2 割）
        float alpha = (timer < total - fadeTime || fadeTime <= 0.0f) ? 1.0f : (total - timer) / fadeTime;       // 濃さ（最後の 2 割で 1 → 0）
        // マイナスにならないようにする
        if(alpha < 0.0f) alpha = 0.0f;

        // 画像が背景に溶けないように、後ろに暗い帯を敷く
        whiteTex->SetUV( 0.0f,0.0f,1.0f,1.0f );                                                                                         // 画像全体を使う
        whiteTex->Draw( {0.0f,0.0f,Z_START_TEXT + 0.2f},{0,0,0},{1280.0f,(startTexSize.y + 20.0f) * s,1.0f},{0,0,0,0.55f * alpha} );    // 画面の横幅いっぱい・画像より少し高い帯を、黒く半透明で描く

        Vector3 size = startTexSize * s;    // 描く大きさ（元の大きさ × 倍率）
        size.z = 1.0f;                      // 奥行きの大きさは 1

        // 画像があれば画像を描く
        if(startTex)
        {
            startTex->SetUV( 0.0f,0.0f,1.0f,1.0f );                                     // 画像全体を使う
            startTex->Draw( {0.0f,0.0f,Z_START_TEXT},{0,0,0},size,{1,1,1,alpha} );      // 画面の中心に描く
        }

        // 画像が無ければ文字を描く
        else if(startText)
        {
            startText->scale = size;                // 大きさ
            startText->color = {1,1,1,alpha};       // 濃さ
            startText->Draw( );                     // 描く
        }
    }

    // 1. 真っ暗な画面から明るくする（一番手前）
    fade.Draw( );       // トランジションを描く
}

// =============================================================================================================================================
// F4：スタートの演出の画面（毎フレーム呼ぶ）
// ｜F4 で開く・閉じる（Alt + F4 はウィンドウを閉じる操作なので反応しない）
// ｜段階ごとの長さを変える・「最初から再生」でその場で確かめる・「保存」でファイルに残す
// =============================================================================================================================================
void C_StageIntro::UpdateTool( )
{
    // F4 が押されて、Alt が押されていなければ、開く・閉じるを切り替える
    if(Input::GetKeyTrigger( VK_F4 ) && !Input::GetKeyPress( VK_MENU ))
    {
        toolOpen = !toolOpen;       // 開いていれば閉じる、閉じていれば開く
        toolSaved = false;          // 「保存しました」を消す
    }

    // 閉じていれば何もしない
    if(!toolOpen)
    {
        return;     // 終了
    }

    ImGui::SetNextWindowSize( ImVec2( 460.0f,0.0f ),ImGuiCond_FirstUseEver );       // 最初に開いたときだけ、横幅 460 にする（高さ 0 は中身に合わせる）
    ImGui::Begin( "スタートの演出（F4）",&toolOpen );                               // ウィンドウを始める（右上の × で toolOpen が false になる）

    ImGui::TextUnformatted( "それぞれの段階の長さ（秒）" );                             // 見出し
    ImGui::PushItemWidth( 200.0f );                                                     // ここからの入力欄の横幅を 200 にする
    ImGui::DragFloat( "1. 明るくする",&settings.fadeIn,0.05f,0.0f,10.0f,"%.2f 秒" );    // ドラッグで変えられる欄（変わる量 0.05・0 〜 10 秒）
    // ギミックの種類ごとに欄を作る
    for(int i = 0; i < C_IntroSettings::GIMMICK_COUNT; i++)
    {
        std::string label = std::string( "2. " ) + GIMMICK_NAMES[i];                            // 欄の名前（2. ほこり など）
        ImGui::DragFloat( label.c_str( ),&settings.gimmick[i],0.05f,0.0f,10.0f,"%.2f 秒" );     // その種類の長さ
    }
    ImGui::DragFloat( "3. ゴールへズーム",&settings.toGoal,0.05f,0.0f,10.0f,"%.2f 秒" );        // 3. の長さ
    ImGui::DragFloat( "　 ゴールを見せる",&settings.goalHold,0.05f,0.0f,10.0f,"%.2f 秒" );      // ゴールを見せる長さ
    ImGui::DragFloat( "4. スタート地点へ",&settings.toStart,0.05f,0.0f,10.0f,"%.2f 秒" );       // 4. の長さ
    ImGui::DragFloat( "5. プレイヤーが跳ねる",&settings.hop,0.05f,0.0f,10.0f,"%.2f 秒" );       // 5. の長さ
    ImGui::DragFloat( "6. ゲームスタート",&settings.gameStart,0.05f,0.0f,10.0f,"%.2f 秒" );     // 6. の長さ
    ImGui::PopItemWidth( );                                                                     // 入力欄の横幅を元に戻す

    ImGui::PushTextWrapPos( 0.0f );                                                                                                     // ここからの文字を、ウィンドウの幅で折り返す
    ImGui::TextDisabled( "※ ギミックは、長さの前の 6 割でもやもやを出し、残りでポップアップする。そのステージに無い種類は飛ばす" );    // 説明（薄い文字）
    ImGui::PopTextWrapPos( );                                                                                                           // 折り返しを元に戻す

    // 「最初から再生」が押されたら
    if(ImGui::Button( "最初から再生" ))
    {
        Restart( );     // 演出を最初から再生し直す
    }
    ImGui::SameLine( );     // 次のボタンを同じ行に並べる
    // 「保存」が押されたら
    if(ImGui::Button( "保存" ))
    {
        toolSaved = settings.Save( );       // 保存して、保存できたかを覚える
    }
    // 保存できていれば
    if(toolSaved)
    {
        ImGui::Text( "%s に保存しました",SETTINGS_PATH );       // 保存先を出す
    }

    ImGui::End( );      // ウィンドウを終える
}
