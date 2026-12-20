#include "C_SelectScene.h"
#include "C_GameTime.h"
#include "C_GameScene.h"
#include "Application.h"
#include "C_SaveData.h"
#include "sound.h"
#include "Camera.h"
#include "C_AreaBackground.h"
#include "C_OptionSystem.h"
#include "C_SceneManager.h"
#include "C_SaveRepository.h"
#include "input.h"
#include "system/imgui/imgui.h"

#include <algorithm>
#include <windows.h>
#include <fstream>
#include <sstream>

std::vector<C_SelectScene::StageData> C_SelectScene::stageDataTable;

// ===========================================================================================================================
// ステージキー同士をつなぐラインを生成する
// 生成だけする理由は、ステージキーよりも奥側に描写するため
// ===========================================================================================================================
void C_SelectScene::CreateStageLines( )
{
    // ラインを作成
    // allStage - 1 は最初と最後のステージはつながらないため、すべてのステージから１ステージ分引いている
    for(int i = 0; i < allStage - 1; i++)
    {
        C_StageLine * cstageLine = AddObject<C_StageLine>( );   // ラインオブジェクト生成
        stageLines.push_back( cstageLine );                     // ラインオブジェクトをコンテナに追加
    }
}

// ===========================================================================================================================
// ステージキーを生成する
// ===========================================================================================================================
void C_SelectScene::CreateStageKeys( )
{
    // ステージキーを作成
    for(int i = 0; i < allStage; i++)
    {
        C_StageKey * cstageKey = AddObject<C_StageKey>( );      // 新しいステージキーを作成

        cstageKey->stageKeyTex = p_stageKeyTex;                 // 新しく作ったものにテクスチャを指定
        cstageKey->SetStageNum( i );                            // ステージ番号割り振り
        cstageKey->Init( );                                     // 初期化
        cstageKey->saveID = "stagekey_" + std::to_string( i );  // 保存するIDを決定

        stageKey.push_back( cstageKey );                        // 作ったステージキーをコンテナに入れる
    }
}

// ===========================================================================================================================
// ステージキー同士をつなぐラインの条件
// ===========================================================================================================================
void C_SelectScene::SetupStageLines( )
{
    // CreateStageLines で作成済みのラインに対してそれぞれ始点と終点を作成
    for(int i = 0; i < allStage - 1; i++)
    {
        stageLines[i]->SetLineTex( p_stageLine );                   // 線のテクスチャを入れる
        stageLines[i]->SetStartKey( stageKey[i] );                  // 始点のキーを取り出す
        stageLines[i]->SetEndKey( stageKey[i + 1] );                // 終点のキーを取り出す

        // 三平方の定理
        float dx = stageKey[i + 1]->pos.x - stageKey[i]->pos.x;     // 終点から始点のｘ座標を引き算し、長さを取得
        float dy = stageKey[i + 1]->pos.y - stageKey[i]->pos.y;     // 終点から始点のｙ座標を引き算し、長さを取得

        // 長さ
        float load = sqrt( dx * dx + dy * dy );                     // 両方の長さを掛け算し、ベクトルを求める
        stageLines[i]->SetScale( {load,30,1} );                     // どれくらいの長さのものを用意するか指定

        // 角度
        float angle = std::atan2( dy,dx );                          // z軸回転角（ラジアン）

        stageLines[i]->SetRotation( {0,0,angle} );                  // 始点から終点まで角度を変更

        // ラインの位置を求める
        stageLines[i]->SetPosition(
            {stageKey[i]->pos.x + dx * 0.5f,
            stageKey[i]->pos.y + dy * 0.5f,
            stageKey[i]->pos.z}
        );

        stageLines[i]->saveID = "stageline_" + std::to_string( i );     // 保存するIDを決定
        stageLines[i]->Init( );                                         // 作成したラインの初期化
    }
}

// ===========================================================================================================================
// プレイヤーを生成する
// ===========================================================================================================================
void C_SelectScene::CreatePlayer( )
{
    cSelectPlayer = AddObject<C_SelectPlayer>( );       // プレイヤーオブジェクト追加
    cSelectPlayer->SetTex( p_playerTex );               // プレイヤーテクスチャ指定
    cSelectPlayer->SetKeys( stageKey );                 // ステージキーの情報をプレイヤーに渡す
    cSelectPlayer->Init( );                             // 初期化
    cSelectPlayer->saveID = "player";                   // 保存ID決定
}

// ===========================================================================================================================
// Enterキーが押されたら、現在のステージ番号を取得してゲームシーンに遷移する
// ===========================================================================================================================
void C_SelectScene::HandleEnterKey( )
{
    if(g_OptionSystem.IsOpen( ))
    {
        return;
    }

    // Enterキーが押されていなければ何もしない
    if(!Input::GetKeyTrigger( VK_RETURN ))
    {
        return;
    }

    C_StageKey * key = cSelectPlayer->GetCurrentKey( );         // プレイヤーが現在乗っているステージキーを取得する

    // もしどこにも乗っていなければ何もしない
    if(key == nullptr)
    {
        return;
    }

    // すぐには始めず、ステージ名と記録を出して確認する（はい：StartStage でゲームシーンへ）
    g_Sound.Play( SOUND_LABEL_SE012 );                          // SE:決定を流す
    startConfirm.Open( key->GetStageNum( ) );
}

// ===========================================================================================================================
// ステージを始める（確認で「はい」を選んだとき）
// ===========================================================================================================================
void C_SelectScene::StartStage( int stageNum )
{
    g_Sound.Play( SOUND_LABEL_SE012 );                          // SE:決定を流す
    g_Sound.Stop( SOUND_LABEL_BGM001 );                         // セレクトBGMを止める
    C_SaveData::SetLastPlayedStage( stageNum );                 // 戻ってきたときに、このステージの上から始める
    C_GameScene * newScene = CreateStage( stageNum );           // ステージ番号を引数にして新しいゲームシーンを生成する



    // もし新しいシーンが生成されていれば、ステージ番号をセットしてシーンを切り替える
    if(newScene != nullptr)
    {
        newScene->SetStageNum( stageNum );                      // 新しいシーンにステージ番号をセットする
        g_SceneManager.ChangeScene( newScene );                 // シーンを切り替える
    }

}

// ===========================================================================================================================
// デバッグ用：マウスクリックの座標をログに出力する
// ===========================================================================================================================
void C_SelectScene::DebugMouseClickLog( )
{
    // マウス座標（ウィンドウ座標系）
    POINT pt;                                                               // ポイント生成
    GetCursorPos( &pt );                                                    // マウスカーソル位置を取得
    ScreenToClient( g_hWnd,&pt );                                           // ウィンドウ座標系に変換

    // ウィンドウサイズ（ピクセル）
    int w = static_cast<int>(Application::GetWidth( ));                     // 幅
    int h = static_cast<int>(Application::GetHeight( ));                    // 高さ

    // もしどちらも0サイズ（生成されていない）場合は何もしない
    if(w == 0 || h == 0)
    {
        return;     // 終了
    }

    
    float viewX = (float)pt.x - (float)w * 0.5f;                            // 幅
    float viewY = (float)h * 0.5f - (float)pt.y;                            // 高さ

    // 左クリック判定
    bool leftPressed = (GetAsyncKeyState( VK_LBUTTON ) & 0x8000) != 0;      // 左クリックが押されているかどうかを判定する

    // 押下のトリガー
    static bool prevLeft = false;                                           // 
    bool leftTrigger = leftPressed && !prevLeft;                            // 

    prevLeft = leftPressed;                                                 // 
}

// ===========================================================================================================================
// プレイヤーが乗っているステージキーだけを強調表示させる
// ===========================================================================================================================
void C_SelectScene::UpdateStageKeyHighlight( )
{
    C_StageKey * currentKey = cSelectPlayer->GetCurrentKey( );      // プレイヤーが乗っているステージキーを取得する

    // ステージキー回数分繰り返す
    for(auto key : stageKey)
    {
        // もしプレイヤーが乗っているステージキーと同じなら、色を強調色にする
        if(key == currentKey)
        {
            key->color = {1,1,1,1};
        }

        // もしプレイヤーが乗っているステージキーと同じでなければ、色を暗くする
        else
        {
            key->color = {0.4f,0.4f,0.4f,1.0f};
        }
    }
}

// =======================================================================================================================================================================================
// ショートカットキー実装
// =======================================================================================================================================================================================
void C_SelectScene::HandleShortcutKeys( )
{
    if(g_OptionSystem.IsOpen( ))
    {
        return;
    }

    // Ctrl + S でセーブ画面を開く
    if((Input::GetKeyPress( VK_LCONTROL ) || Input::GetKeyPress( VK_RCONTROL )) && Input::GetKeyTrigger( 'S' ))
    {
        OpenSaveMenu( );
        return;
    }

    // Alt + 右入力 で次のフィールドへ移動
    if(Input::GetKeyPress( VK_MENU ) && 
        (Input::GetKeyTrigger( VK_RIGHT )||
            Input::GetKeyTrigger(VK_D)))
    {
        JumpToNextArea( 1 );                                                // フィールド画面を移動させる
        g_Sound.Play( SOUND_LABEL_SE005 );
        return;
    }

    // Alt + 左入力 で前のフィールドへ移動
    if(Input::GetKeyPress( VK_MENU ) && 
        (Input::GetKeyTrigger( VK_LEFT )||
            Input::GetKeyTrigger(VK_A)))
    {
        JumpToNextArea( -1 );                                               // フィールド画面を移動させる
        g_Sound.Play( SOUND_LABEL_SE005 );
        return;
    }

    // Alt + F4 でゲームを終了する
    if(Input::GetKeyPress( VK_MENU ) && Input::GetKeyTrigger( VK_F4 ))
    {
        PostMessage( g_hWnd,WM_CLOSE,0,0 );                                 // Windowsに終了メッセージを送る
    }
}

// =======================================================================================================================================================================================
// フィールドごとにプレイヤーを移動させる
// =======================================================================================================================================================================================
void C_SelectScene::JumpToNextArea( int direction )
{
    const int stagePerArea = 5;                                     // 1つのフィールドに何ステージあるかを定義する
    C_StageKey * currentKey = cSelectPlayer->GetCurrentKey( );      // プレイヤーが乗っているステージキーを取得する

    // もしプレイヤーがどこにも乗っていなければ何もしない
    if(currentKey == nullptr)
    {
        return; // 終了
    }

    int currentStageNum = currentKey->GetStageNum( );               // プレイヤーが乗っているステージ番号を取得する

    // 今何面の何番目にいるか計算
    int areaIndex = currentStageNum / stagePerArea;                 // 何フィールド目にいるかを計算
    int indexInArea = currentStageNum % stagePerArea;               // 何ステージ目にいるかを計算

    int newAreaIndex = areaIndex + direction;                       // 移動先のフィールド番号を計算
    int newStageNum = newAreaIndex * stagePerArea + indexInArea;    // 新しいステージ番号を計算

    // 範囲外なら何もしない
    if(newStageNum < 0 || newStageNum >= (int)stageKey.size( ))
    {
        return; // 終了
    }

    // まだ遊べないステージへは行かない（移動先の面に遊べるステージがあれば、その一番先へ）
    if(newStageNum > maxPlayable)
    {
        if(maxPlayable / stagePerArea != newAreaIndex)
        {
            return;
        }
        newStageNum = maxPlayable;
    }

    cSelectPlayer->JumpToStageNum( newStageNum );                   // プレイヤーを新しいステージ番号にジャンプさせる
}

// ===========================================================================================================================
// それぞれのステージの情報をテキストファイルから読み込む
// ===========================================================================================================================
void C_SelectScene::UpdateCameraFollow( )
{
    C_StageKey * currentKey = cSelectPlayer->GetCurrentKey( );  // プレイヤーが乗っているステージキーを取得する

    // もしプレイヤーがどこにも乗っていなければ何もしない
    if(currentKey == nullptr)
    {
        return; // 終了
    }

    // フィールドごとの区切り
    const int stagePerArea = 5;                                 // 1つのフィールドに何ステージあるかを定義する
    int currentStageNum = currentKey->GetStageNum( );           // 現在のステージ番号を取得する

    // 新しいステージの出現演出中は、出てくるステージのある面を映す
    if(revealPhase != RevealPhase::None && revealStage >= 0)
    {
        currentStageNum = revealStage;
    }
    int areaIndex = currentStageNum / stagePerArea;             // 何フィールド目にいるかを計算

    // フィールドごとにカメラがどれだけ右にずれるべきかを計算する
    const float areaWidth = 1280.0f;                            // 1つのフィールドの幅を定義する
    float targetOffsetX = areaIndex * areaWidth;                // 目標のオフセット量を計算する

    // 目標のオフセットへ滑らかに近づける
    float diff = targetOffsetX - cameraOffsetX;                 // 目標の座標からカメラの座標を差し引く
    float moveSpeed = 800;                                      // カメラ移動速度定義
    float delta = C_GameTime::Delta( );                                       // 処理時間定義

    // もし
    if(fabsf( diff ) > 1.0f)
    {
        float moveAmount = moveSpeed * delta;                   // 動く合計値を処理時間と動く速さから求める

        // もし合計値が補正よりも強い（通り越した）場合
        if(moveAmount > fabsf( diff ))
        {
            cameraOffsetX = targetOffsetX;                      // ターゲットの場所まで強制的に補正する
        }

        else
        {
            cameraOffsetX += (diff > 0?moveAmount:-moveAmount); // 移動を続ける
        }
    }

    else
    {
        cameraOffsetX = targetOffsetX;                          // ターゲットの場所まで強制的に補正する
    }

    g_Camera.SetOffset2D( {cameraOffsetX,0,0,} );               // カメラに補正量を追加する
}

void C_SelectScene::CreateAreaBackgrounds( )
{
    areaBgTex = new Texture2D( );
    areaBgTex->SetTexture( "assets/texture/Select/BG_Select.png" );
    areaBgTex->Init( );

    const int areaCount = 4;
    const float areaWidth = 1280.0f;

    for(int i = 0; i < areaCount; i++)
    {
        C_AreaBackground * bgObj = AddObject<C_AreaBackground>( );
        bgObj->SetTex( areaBgTex );
        bgObj->SetAreaIndex( i,areaCount );
        bgObj->pos = {i * areaWidth,0,10};
        bgObj->scale = {areaWidth,720,1};
        bgObj->renderer = areaBgTex;
        bgObj->Init( );
    }
}

void C_SelectScene::CreateExploredBadges( )
{
    exploredBadgeTex = new Texture2D( );
    exploredBadgeTex->SetTexture( "assets/texture/Select/ExploredBadge.png" );
    exploredBadgeTex->Init( );

    for(auto key : stageKey)
    {
        C_ExploredBadge * badge = AddObject<C_ExploredBadge>( );
        badge->SetTex( exploredBadgeTex );

        // ステージキーの少し下に配置する
        badge->pos = {key->pos.x,key->pos.y - 90,key->pos.z};
        badge->scale = {150,50};
        badge->Init( );

        exploredBadges.push_back( badge );
    }
}

void C_SelectScene::UpdateExploredBadges( )
{
    for(size_t i = 0; i < stageKey.size( ); i++)
    {
        exploredBadges[i]->SetDisplay( stageKey[i]->GetIsClear( ) );
    }
}

// =======================================================================================================================================================================================
// 初期化
// =======================================================================================================================================================================================
void C_SelectScene::Init()
{
    g_Sound.Play( SOUND_LABEL_BGM001 );                                     // セレクトBGMを再生
    LoadStageDataTable( );                                                  // セレクトデータをテキストファイルから読み込む

    //bgTex           = CreateTex( "assets/texture/Select/BG_Select.png" );   // 背景テクスチャ作成
    p_stageLine     = CreateTex( "assets/texture/Select/StageLine.png" );   // ステージラインテクスチャ作成
    p_stageKeyTex   = CreateTex( "assets/texture/Select/StageKey.png" );    // ステージキーテクスチャ作成
    p_playerTex     = CreateTex( "assets/texture/Select/Slime.png" );       // プレイヤーテクスチャ作成

    // vectorコンテナ中の要素をクリアする
    stageKey.clear();                                                       // ステージキーコンテナクリア
    stageLines.clear( );                                                    // ステージラインコンテナクリア

    CreateAreaBackgrounds( );
    CreateStageLines( );                                                    // ステージライン作成
    CreateStageKeys( );                                                     // ステージキー作成
    CreatePlayer( );                                                        // プレイヤー作成
    selectMgr.Init( stageKey,objects );                                     // セレクトマネージャー初期化
    SetupStageLines( );                                                     // ステージラン条件作成
    CreateExploredBadges( );

    // ---------- 遊べるステージ ----------
    // （セーブデータは selectMgr.Init で読み込み済み）
    maxPlayable = C_SaveData::GetUnlockedMax( allStage );
    cSelectPlayer->SetMaxIndex( maxPlayable );

    // 最後に遊んだステージの上から始める（起動してすぐは、遊べる一番先のステージ）
    int startStage = C_SaveData::GetLastPlayedStage( );
    if(startStage < 0 || startStage > maxPlayable)
    {
        startStage = maxPlayable;
    }

    // ---------- セーブ画面 ----------
    saveView.SetDepthOffset( -10.0f );     // ステージキー・プレイヤー（z = 0 付近）より手前に出す
    saveView.Init( );
    startConfirm.Init( );                  // ステージを始める前の確認
    inputActions = C_InputActions::MakeMenuDefaults( );
    saveMenu.Close( );

    // ---------- キャラクターのセリフ ----------
    dialogue.Init( );
    dialogue.LoadFromFile( "save/select_dialogue.txt" );

    revealPhase = RevealPhase::None;
    revealStage = -1;
    playedUnlockTalk = false;

    if(!C_SaveData::IsTutorialDone( ))
    {
        // 初めてセレクトシーンに来た（プロローグのあと）：キャラクターが一連の流れを説明する
        // 今遊べるところまでは、出現の演出なしでそのまま見せる
        dialogue.PlayEvent( "TUTORIAL",true );
        C_SaveData::SetTutorialDone( true );
        C_SaveData::SetRevealedMax( maxPlayable );
        // （ファイルへは、次にセーブしたときに一緒に書かれる）
    }

    // まだ出現を見せていないステージは、いったん隠しておき、演出で出す
    ApplyStageVisibility( );
    if(C_SaveData::GetRevealedMax( ) < maxPlayable)
    {
        // 出現させるステージの手前（クリアしたステージ）から始める
        startStage = std::min( startStage,C_SaveData::GetRevealedMax( ) );
        revealPhase = RevealPhase::Wait;
        revealStage = C_SaveData::GetRevealedMax( ) + 1;
        revealTimer = 0.0f;
    }

    cSelectPlayer->PlaceAt( startStage );

    // カメラは最初からその面に合わせておく（Init の直後にカメラが横に流れないように）
    cameraOffsetX = (float)((revealStage >= 0 ? revealStage : startStage) / 5) * 1280.0f;
    g_Camera.SetOffset2D( {cameraOffsetX,0,0} );
}

// =======================================================================================================================================================================================
// 遊べるところまでのキーとラインだけを表示する
// 出現演出をまだ見せていないステージ（revealedMax より先）は隠しておく
// =======================================================================================================================================================================================
void C_SelectScene::ApplyStageVisibility( )
{
    int shownMax = std::min( maxPlayable,C_SaveData::GetRevealedMax( ) );

    for(size_t i = 0; i < stageKey.size( ); i++)
    {
        stageKey[i]->visible = ((int)i <= shownMax);
        stageKey[i]->popScale = 1.0f;
    }

    // ライン i はキー i とキー i+1 をつなぐ
    for(size_t i = 0; i < stageLines.size( ); i++)
    {
        stageLines[i]->visible = ((int)i + 1 <= shownMax);
        stageLines[i]->reveal = 1.0f;
    }
}

// =======================================================================================================================================================================================
// 新しいステージの出現演出
//   Wait  … 少し間をおく（シーンが切り替わってすぐに始まらないように）
//   Line  … クリアしたステージのキーから、新しいステージのキーへラインが伸びる
//   Key   … 新しいステージのキーが、少し大きくなってから元の大きさに収まるように飛び出す
//   After … 次に出すステージがあれば続けて出す。全部出し終えたら UNLOCK のセリフを流す
// =======================================================================================================================================================================================
void C_SelectScene::StartNextReveal( )
{
    if(C_SaveData::GetRevealedMax( ) < maxPlayable)
    {
        revealStage = C_SaveData::GetRevealedMax( ) + 1;
        revealPhase = RevealPhase::Line;
        revealTimer = 0.0f;
        return;
    }

    revealPhase = RevealPhase::None;
    revealStage = -1;

    // まだ道ができたときのセリフを流していなければ
    if(!playedUnlockTalk)
    {
        // クリアしたステージ（最後に遊んだステージ）用のセリフ（例：UNLOCK_1-1）を流す
        int cleared = C_SaveData::GetLastPlayedStage( );                                                    // クリアしたステージの番号

        // 最後に遊んだステージが分からなければ（起動中だけ覚えている値なので、出現の演出が残ったセーブを読み込んだ直後は -1）
        if(cleared < 0)
        {
            cleared = maxPlayable - 1;      // 今出てきたステージの 1 つ前をクリアしたことにする（ステージをクリアすると次のステージが出てくるため）
        }
        std::string stageEvent = "UNLOCK_" + std::to_string( cleared / 5 + 1 ) + "-" + std::to_string( cleared % 5 + 1 );     // そのステージ用のイベント名

        // そのステージ用のセリフが書かれていなければ
        if(!dialogue.PlayEvent( stageEvent,true ))
        {
            dialogue.PlayEvent( "UNLOCK",true );    // 共通のセリフを流す
        }
        playedUnlockTalk = true;                    // 2 回流さない
    }
}

void C_SelectScene::UpdateReveal( )
{
    const float delta = C_GameTime::Delta( );
    const float waitTime = 0.6f;
    const float lineTime = 0.7f;
    const float keyTime = 0.45f;
    const float afterTime = 0.3f;

    if(revealPhase == RevealPhase::None || revealStage < 0 || revealStage >= (int)stageKey.size( ))
    {
        return;
    }

    revealTimer += delta;
    C_StageKey * key = stageKey[revealStage];
    C_StageLine * line = (revealStage - 1 >= 0 && revealStage - 1 < (int)stageLines.size( )) ? stageLines[revealStage - 1] : nullptr;

    switch(revealPhase)
    {
        case RevealPhase::Wait:
            if(revealTimer >= waitTime)
            {
                revealPhase = RevealPhase::Line;
                revealTimer = 0.0f;
            }
            break;

        case RevealPhase::Line:
        {
            float t = std::min( revealTimer / lineTime,1.0f );
            float eased = 1.0f - (1.0f - t) * (1.0f - t);   // 最初は速く、最後はゆっくり
            if(line != nullptr)
            {
                line->visible = true;
                line->reveal = eased;
            }
            if(t >= 1.0f)
            {
                revealPhase = RevealPhase::Key;
                revealTimer = 0.0f;
                g_Sound.Play( SOUND_LABEL_SE005 );
            }
            break;
        }

        case RevealPhase::Key:
        {
            float t = std::min( revealTimer / keyTime,1.0f );
            // 0 → 1.25 倍まで大きくなってから 1 倍に戻る
            float s = (t < 0.6f) ? (t / 0.6f) * 1.25f : 1.25f - ((t - 0.6f) / 0.4f) * 0.25f;
            key->visible = true;
            key->popScale = s;
            if(t >= 1.0f)
            {
                key->popScale = 1.0f;
                revealPhase = RevealPhase::After;
                revealTimer = 0.0f;

                // このステージは出現を見せ終えた
                C_SaveData::SetRevealedMax( revealStage );
            }
            break;
        }

        case RevealPhase::After:
            if(revealTimer >= afterTime)
            {
                StartNextReveal( );
            }
            break;

        default:
            break;
    }
}

// =======================================================================================================================================================================================
// 説明中・出現演出中は、プレイヤーの移動とステージの決定を受け付けない
// =======================================================================================================================================================================================
bool C_SelectScene::IsInputLocked( )const
{
    return revealPhase != RevealPhase::None || dialogue.IsShowing( DialogueStyle::WINDOW ) || saveMenu.IsOpen( ) || startConfirm.IsOpen( );
}

// =======================================================================================================================================================================================
// セーブ画面（Ctrl + S）
// =======================================================================================================================================================================================
namespace
{
    const char * SAVE_MENU_GUIDE = "上下キー：選ぶ　Enter：ここにセーブ　Backspace：閉じる";
}

void C_SelectScene::OpenSaveMenu( )
{
    saveMenu.Open( C_SaveData::GetCurrentSlot( ) );
    RefreshSaveView( );
    saveView.SetGuide( SAVE_MENU_GUIDE );
    g_Sound.Play( SOUND_LABEL_SE017 );      // SE:メニューを開く
}

void C_SelectScene::RefreshSaveView( )
{
    C_SaveSelection::Slot slots[C_SaveSelection::SLOT_COUNT];
    for(int i = 0; i < C_SaveSelection::SLOT_COUNT; i++)
    {
        slots[i].used = C_SaveRepository::Load( i + 1,slots[i].data );
    }
    C_SaveSelection selection;
    selection.Setup( slots,C_SaveRepository::LoadLastSlot( ) );
    saveView.SetSlots( selection );                         // 進み具合・アイテム・仲間・プレイ時間を、ファイルの内容で作り直す
    saveView.SetPlayingSlot( saveMenu.GetCurrentSlot( ) );
}

void C_SelectScene::UpdateSaveMenu( )
{
    C_SaveMenu::Input input;
    input.up = inputActions.IsTriggered( InputAction::Up );
    input.down = inputActions.IsTriggered( InputAction::Down );
    input.left = inputActions.IsTriggered( InputAction::Left );
    input.right = inputActions.IsTriggered( InputAction::Right );
    input.decide = inputActions.IsTriggered( InputAction::Decide );
    input.back = inputActions.IsTriggered( InputAction::Back );

    int slot = 0;
    switch(saveMenu.Update( input,slot ))
    {
        case C_SaveMenu::Event::Moved:
            g_Sound.Play( SOUND_LABEL_SE011 );      // SE:選択
            saveView.SetGuide( SAVE_MENU_GUIDE );   // 前のお知らせ（セーブしました）を消す
            break;

        case C_SaveMenu::Event::ConfirmOpened:
            g_Sound.Play( SOUND_LABEL_SE012 );      // SE:決定
            break;

        case C_SaveMenu::Event::ConfirmCanceled:
        case C_SaveMenu::Event::Closed:
            g_Sound.Play( SOUND_LABEL_SE001 );      // SE:戻る
            break;

        case C_SaveMenu::Event::Save:
            if(C_SaveData::SaveToSlot( slot ))
            {
                // 保存したスロットが、以後の「今遊んでいるデータ」になる。表示もファイルの内容で作り直す
                g_Sound.Play( SOUND_LABEL_SE009 );  // SE:セーブ
                saveMenu.SetCurrentSlot( slot );
                RefreshSaveView( );
                saveView.SetGuide( "データ" + std::to_string( slot ) + " にセーブしました　（Backspace：閉じる）" );
            }
            else
            {
                g_Sound.Play( SOUND_LABEL_SE001 );
                saveView.SetGuide( "セーブできませんでした" );
            }
            break;

        default:
            break;
    }
}

// =======================================================================================================================================================================================
// デバッグ画面（F1）：進み具合の確認・リセット
// =======================================================================================================================================================================================
void C_SelectScene::DrawProgressDebug( )
{
    // ボタンを押したら、ImGui のウィンドウを閉じてからシーンを作り直す
    // （ChangeScene はこのシーンをその場で消すので、呼んだあとにこのシーンの変数を触らないようにする）
    bool restartScene = false;

    ImGui::Begin( "ステージの進み具合" );
    ImGui::Text( "遊べる一番先のステージ : %d-%d（番号 %d）",maxPlayable / 5 + 1,maxPlayable % 5 + 1,maxPlayable );
    ImGui::Text( "出現演出を見せたところ : 番号 %d",C_SaveData::GetRevealedMax( ) );
    ImGui::Text( "説明 : %s",C_SaveData::IsTutorialDone( ) ? "見た" : "まだ" );
    if(C_SaveData::GetCurrentSlot( ) > 0)
    {
        ImGui::Text( "遊んでいるデータ : データ%d",C_SaveData::GetCurrentSlot( ) );
    }
    else
    {
        ImGui::Text( "遊んでいるデータ : まだセーブしていない" );
    }
    ImGui::TextDisabled( "下のボタンはファイルには書かない（次にセーブしたときに保存される）" );
    ImGui::Separator( );

    // 遊べる一番先のステージをクリアしたことにして、セレクトシーンに戻ってきたときの演出を確かめる
    if(ImGui::Button( "次のステージを出す（今の一番先をクリア扱い）" ) && maxPlayable < allStage - 1)
    {
        C_SaveData::SetClear( maxPlayable );
        C_SaveData::SetLastPlayedStage( maxPlayable );
        restartScene = true;
    }
    if(ImGui::Button( "説明をもう一度見る" ))
    {
        C_SaveData::SetTutorialDone( false );
        restartScene = true;
    }
    if(ImGui::Button( "進み具合をリセット（1-1 だけにする）" ))
    {
        C_SaveData::ResetProgress( );
        restartScene = true;
    }
    ImGui::End( );

    if(restartScene)
    {
        g_SceneManager.ChangeScene( new C_SelectScene( ) );
    }
}

// =======================================================================================================================================================================================
// テクスチャ作成
// =======================================================================================================================================================================================
Texture2D * C_SelectScene::CreateTex( const char * filePath )
{
    Texture2D * tex = new Texture2D( ); // 新しいテクスチャを作成

    tex->SetTexture( filePath );        // ファイルパスからテクスチャを読み込む
    tex->Init( );                       // 初期化

    return tex;                         // 作成したテクスチャを返す
}

// =======================================================================================================================================================================================
// 更新
// =======================================================================================================================================================================================
void C_SelectScene::Update()
{
    bool changeScene = selectMgr.Update( objects,stageKey );    // セレクトマネージャーの更新処理を呼び出す

    // もしシーン切り替えが発生している場合は、これ以上の更新処理を行わない
    if(changeScene)
    {
        return; //　終了
    }

    // オブジェクトをすべて更新
    for(auto o : objects)
    {
        o->Update( );   // オブジェクト更新
    }

    UpdateStageKeyHighlight( );                                 // プレイヤーが乗っているステージキーだけを強調表示する   
    UpdateExploredBadges( );
    UpdateReveal( );                                            // 新しいステージの出現演出
    dialogue.Update( );                                         // キャラクターのセリフ

    // 説明中・出現演出中・セーブ画面を開いている間は、移動・ショートカット・ステージの決定を受け付けない
    // （Enter はセリフを送る・セーブ画面の決定に使う）
    const bool saveMenuWasOpen = saveMenu.IsOpen( );
    const bool startConfirmWasOpen = startConfirm.IsOpen( );           // このフレームで開いた場合は、開いたキー（S）でカーソルが動かないよう、次のフレームから操作する
    const bool locked = IsInputLocked( );
    cSelectPlayer->SetInputLocked( locked );
    if(!locked)
    {
        HandleShortcutKeys( );                                  // ショートカットキーの処理（Ctrl + S でセーブ画面を開く）
    }
    cSelectPlayer->SetInputLocked( IsInputLocked( ) );
    UpdateCameraFollow( );                                      // カメラの追従処理
    
    g_OptionSystem.Update( );

    if(saveMenu.IsOpen( ))
    {
        if(saveMenuWasOpen && !g_OptionSystem.IsOpen( ))
        {
            UpdateSaveMenu( );
        }
    }
    else if(startConfirm.IsOpen( ))
    {
        // ステージを始める前の確認（開いたフレームは、開いた Enter で決定しないように次のフレームから）
        if(startConfirmWasOpen && !g_OptionSystem.IsOpen( ) && startConfirm.Update( ) == C_StageStartConfirm::Result::Start)
        {
            StartStage( startConfirm.GetStageNum( ) );     // この呼び出しのあとは、このシーンの変数を触らない
            return;
        }
    }
    else if(locked)
    {
        if(Input::GetKeyTrigger( VK_RETURN ) && !g_OptionSystem.IsOpen( ))
        {
            dialogue.Advance( DialogueStyle::WINDOW );
        }
    }
    else
    {
        HandleEnterKey( );                                      // Enterキーが押されたらゲームシーンに遷移する
    }
    DebugMouseClickLog( );                                      // デバッグ用：マウスクリックの座標をログに出力する

    if(selectMgr.IsDebugMode( ))
    {
        DrawProgressDebug( );
    }
}

// =======================================================================================================================================================================================
// 描画
// =======================================================================================================================================================================================
void C_SelectScene::Draw()
{
    //float w = static_cast<float>(Application::GetWidth( ));     // ウィンドウサイズの幅を取得する
    //float h = static_cast<float>(Application::GetHeight( ));    // ウィンドウサイズの高さを取得する

    //bgTex->Draw({0,0,10},{0,0,0},{w*4,h,1},{1,1,1,1});          // 描画：背景
    Scene::Draw();                                              // オブジェクト類の描画

    // キャラクターのセリフ（ウィンドウは画面に固定して出すので、カメラの横のずれを外して描く）
    DirectX::SimpleMath::Vector3 offset = g_Camera.GetOffset2D( );
    g_Camera.SetOffset2D( {0,0,0} );
    dialogue.Draw( cSelectPlayer->GetDrawPos( ) - offset );

    // セーブ画面（画面に固定して、いちばん手前に出す）
    if(saveMenu.IsOpen( ))
    {
        saveView.Draw( saveMenu.GetSelectedSlot( ) );
        if(saveMenu.GetPhase( ) == C_SaveMenu::Phase::Confirm)
        {
            saveView.DrawConfirm( saveMenu.IsConfirmYes( ) );
        }
    }

    // ステージを始める前の確認（画面に固定して、いちばん手前に出す）
    startConfirm.Draw( );

    // オプション画面（画面に固定して出す。カメラのずれを戻した後に描くと、プレイヤーが右へ進んだ分だけ画面の外へずれて見えなくなる）
    g_OptionSystem.Draw( );

    g_Camera.SetOffset2D( offset );     // カメラのずれを元に戻す（次のフレームの追従のため）
}

// =======================================================================================================================================================================================
// 終了
// =======================================================================================================================================================================================
void C_SelectScene::Uninit()
{
    dialogue.Uninit( );
    saveView.Uninit( );
    startConfirm.Uninit( );

    // メモリ解放処理
    //Destroy( bgTex );
    Destroy( areaBgTex );
    Destroy( exploredBadgeTex );
    Destroy( p_stageLine );
    Destroy( p_stageKeyTex );
    Destroy( p_playerTex );
}

// =======================================================================================================================================================================================
// それぞれのテクスチャのメモリをリセット
// =======================================================================================================================================================================================
void C_SelectScene::Destroy( Texture2D *& tex )
{
    // もしテクスチャが nullptr なら何もしない
    if(tex == nullptr)
    {
        return; // 終了
    }

    tex->Uninit( ); 
    delete tex;     // テクスチャを削除
    tex = nullptr;  // ポインタを nullptr にリセット
}

// =======================================================================================================================================================================================
// ステージ番号を引数にして新しいゲームシーンを生成する
// =======================================================================================================================================================================================
C_GameScene * C_SelectScene::CreateStage( int stageNum )
{
    // もしステージ番号が範囲外なら nullptr を返す
    if(stageNum < 0 || stageNum >= (int)stageDataTable.size( ))
    {
        OutputDebugStringA( "警告：未実装のステージが選択されました\n" );
        return nullptr; // 終了
    }

    C_GameScene * newScene = new C_GameScene( );
    newScene->SetStartGoalKey( stageDataTable[stageNum].startKey,stageDataTable[stageNum].goalKey );    // スタートキーとゴールキーをセットする
    newScene->SetBlockedKeys( stageDataTable[stageNum].blockedKeys );                                   // ブロック状態のキーをセットする
    newScene->SetDustLinks( stageDataTable[stageNum].dustLinks );                                       // ほこりのリンク情報をセットする
    newScene->SetBrokenKeys( stageDataTable[stageNum].brokenKeys );                                     // 故障キーをセットする
    newScene->SetChipKeys( stageDataTable[stageNum].chipKeys );                                         // チップがあるキーをセットする
    newScene->SetStarLimits( stageDataTable[stageNum].starBlockLimit,stageDataTable[stageNum].starGimmickLimit );   // 星の条件の回数をセットする
    newScene->SetItemCounts( stageDataTable[stageNum].itemCounts );                                     // アイテムの最初の個数をセットする

    return newScene;    // 新しいシーンを返して終了
}

// =======================================================================================================================================================================================
// それぞれのステージの情報をテキストファイルから読み込む
// =======================================================================================================================================================================================
void C_SelectScene::LoadStageDataTable( )
{
    stageDataTable.clear( );                                                // ステージデータテーブルをクリアする
    std::ifstream ifs( "save/stage_data.txt" );                             // stage_data.txt を開く

    // もしファイルが開けなかった場合は、デバッグ出力にメッセージを出して終了する
    if(!ifs)
    {
        OutputDebugStringA( "ステージデータファイルが開けませんでした\n" ); // メッセージに出力
        return; // 終了
    }

    std::string line;                                                       // テキストファイルの文字列
    StageData current = {};                                                 // ステージデータ型
    bool hasData = false;                                                   // データがあるかどうか

    // 文字列がある場合
    while(std::getline( ifs,line ))
    {
        std::stringstream iss( line );
        std::string label;
        iss >> label;

        // 文字列が空の場合は、ステージデータの区切りとみなす
        if(label.empty( ))
        {
            // もしデータがある場合は、ステージデータテーブルに追加する
            if(hasData)
            {
                stageDataTable.push_back( current );                        // ステージデータテーブルに追加
                current = StageData{};                                      // データ追加
                hasData = false;                                            // データがあるかどうかをリセット
            }
            continue;   // 終了
        }

        std::string colon;                                                  // コロンを読み飛ばすための文字列

        // もしラベルが "StageNum" の場合は、番号を読み飛ばす
        if(label == "StageNum")
        {
            hasData = true;                                                 // データがあることを示す
        }

        // もしラベルが "StageKey" の場合は、スタートキーを読み込む
        else if(label == "StageKey")
        {
            std::string value;                                              // スタートキーの値を読み込むための文字列
            iss >> colon >> value;                                          // コロンを読み飛ばして、スタートキーの値を読み込む
            current.startKey = value[0];                                    // 取得した文字をスタートキーへ代入
        }

        // もしラベルが "GoalKey" の場合は、ゴールキーを読み込む
        else if(label == "GoalKey")
        {
            std::string value;                                              // ゴールキーの値を読み込むための文字列
            iss >> colon >> value;                                          // コロンを読み飛ばして、ゴールキーの値を読み込む
            current.goalKey = value[0];                                     // 取得した文字をゴールキーへ代入
        }

        // もしラベルが "BlockedKeys" の場合は、ブロック状態のキーを読み込む
        else if(label == "BlockedKeys")
        {
            iss >> colon;                                                   // コロン
            std::string key;                                                // キー

            // キーを取得しないところまで繰り返す
            while(iss >> key)
            {
                current.blockedKeys.push_back( key[0] );                    // ブロックキーをコンテナへ
            }
        }

        // もしラベルが "DustLinks" の場合は、ほこりのリンク情報を読み込む
        else if(label == "DustLinks")
        {
            iss >> colon;                                                   
            std::string pair;
            while(iss >> pair)
            {
                // "Z-A" のような "X-Y" 形式をパースする
                if(pair.size( ) == 3 && pair[1] == '-')
                {
                    DustLink link;
                    link.from = pair[0];
                    link.to = pair[2];
                    current.dustLinks.push_back( link );
                }
            }
        }

        // もしラベルが "BrokenKeys" の場合は、壊れているキーを読み込む
        else if(label == "BrokenKeys")
        {
            iss >> colon;
            std::string key;
            while(iss >> key)
            {
                current.brokenKeys.push_back( key[0] );
            }
        }

        // 星の条件の回数（StarBlockLimit : 5 / StarGimmickLimit : 3）
        else if(label == "StarBlockLimit")
        {
            iss >> colon >> current.starBlockLimit;
        }
        else if(label == "StarGimmickLimit")
        {
            iss >> colon >> current.starGimmickLimit;
        }

        // もしラベルが "ItemCounts" の場合は、アイテムの最初の個数を読み込む（ItemCounts : 2 1 0 … 紙吹雪・雨雲・目覚ましの順）
        else if(label == "ItemCounts")
        {
            iss >> colon;                                                   // コロンを読み飛ばす

            // アイテムの種類の数だけ
            for(int i = 0; i < ITEM_KIND_COUNT; i++)
            {
                // 数として読めなければ（書かれている数が足りないときなど）
                if(!(iss >> current.itemCounts[i]))
                {
                    current.itemCounts[i] = 0;                              // その種類は 0 個にする
                    break;                                                  // 残りも書かれていないので、読むのをやめる（残りは 0 のまま）
                }
            }
        }

        // もしラベルが "ChipKeys" の場合は、チップが乗っているキーを読み込む
        else if(label == "ChipKeys")
        {
            iss >> colon;
            std::string key;
            while(iss >> key)
            {
                current.chipKeys.push_back( key[0] );
            }
        }
    }

    // ファイル末尾に空行がない場合の救済
    if(hasData)
    {
        stageDataTable.push_back( current );                                    // データテーブルにすべての情報を入れる
    }
}
