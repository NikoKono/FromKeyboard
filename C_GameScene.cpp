#include "C_GameScene.h"
#include "Application.h"
#include "C_SceneManager.h"
#include "C_ResultTalkScene.h"
#include "C_SelectScene.h"
#include "C_SaveData.h"
#include "C_GameTime.h"
#include "C_OptionSystem.h"
#include "sound.h"
#include "Camera.h"
#include "system/imgui/imgui.h"
#include "C_Item.h"         // アイテムの辞書（どの感情になるか・名前）

#include <algorithm>

// ==================================================================================
// ステージの面に合ったフィールドの BGM（1 つの面は 5 ステージ）
// ==================================================================================
SOUND_LABEL C_GameScene::GetFieldBGM( ) const
{
    const int stagePerArea = 5;             // 1面に何ステージあるか
    switch(currentStageNum / stagePerArea)  // 現在のステージが総数のいくつ目なのか
    {
        case 0:  return SOUND_LABEL_BGM003; // 各面のBGMを流す
        case 1:  return SOUND_LABEL_BGM004;
        case 2:  return SOUND_LABEL_BGM005;
        case 3:  return SOUND_LABEL_BGM006;
        default: return SOUND_LABEL_BGM003; // 範囲外、例外の場合は1面のステージを流す
    }
}

// ==================================================================================
// 初期化
// ==================================================================================
void C_GameScene::Init()
{
    // SE:ゲームスタートは、スタートの演出の『ゲームスタート！』に合わせて鳴らす（C_StageIntro）
    g_Sound.Play( GetFieldBGM() );      // 流すBGMはフィールドのBGMを取得して流す
    g_Camera.SetOffset2D( {0,0,0} );    // カメラのずれを初期化
    g_Camera.SetZoom2D( 1.0f );         // 拡縮距離を初期化

    // 背景
    bgTex = new Texture2D();    // 背景テクスチャを新しく取得
    bgTex->SetTexture("assets/texture/Select/BG_Select_1.png");     // テクスチャを新しくセットする
    bgTex->Init();              // 背景のテクスチャの初期化

    // キーボードの盤面（キーを並べて、ステージのギミックを置く）
    board.Build( *this,initialBlockedKeys,initialDustLinks,initialBrokenKeys,initialChipKeys );     // それぞれの要素から盤面を生成する
    startKey = board.FindKey( startKeyChar );   // 盤面からスタート位置のキーの文字を見つけて代入する
    goalKey = board.FindKey( goalKeyChar );     // 盤面からゴール位置のキーの文字を見つけて代入する

    // プレイヤー（アニメーションの画像は、プレイヤーが Init で自分で読み込む）
    player = AddObject<C_Player>(); // プレイヤーをゲームに追加
    player->Init();                 // 初期化

    // キー入力でプレイヤーを動かす部品
    keyMgr.SetKeys( board.GetKeys( ) );         // 使うキーを設定
    keyMgr.SetPlayer( player );                 // 使うプレイヤーを設定
    keyMgr.Init( startKeyChar,goalKeyChar );    // スターとキーとゴールキーを設定

    // ゲーム中のセリフ（ステージ開始時のセリフは、スタートの演出が終わってから流す）
    dialogue.Init( );
    dialogue.SetStageName( std::to_string( currentStageNum / 5 + 1 ) + "-" + std::to_string( currentStageNum % 5 + 1 ) );     // ステージ名（例：1-1）。START_1-1 のようなステージ用のセリフがあれば、そちらを流す

    // 星の数・クリアタイム・スタートの演出・リザルト・ポーズメニュー
    score.Begin( stageBlockLimit,stageGimmickLimit );   // 星の数を各条件から設定する
    SetupIntro( );      // ゲーム開始前の演出の初期化
    result.Init( );     // ステージリザルト初期化
    pauseMenu.Init( );  // ポーズメニュー初期化
    transition.Init( ); // トランジション初期化

    // アイテムの個数（必ずステージの初期値から始める。次のステージには持ち越さない）
    inventory.SetInitialCounts( initialItemCounts );
    inventoryBar.Init( inventory );     // バーに並べるアイテムを、最初の個数から決める（すべて 0 ならバーを出さない）
    itemPresentation.Init( );           // アイテムを使うときの演出
    itemIcons.Init( );                  // アイテムのアイコンの画像を読み込む
    itemScreenEffect.Init( );           // 使った後の画面の演出（しずく・矢印・紙吹雪）
}

// スタートの演出に、演出するギミック（ほこり・故障・ブロック・チップ）とスタート・ゴールの位置を渡す
void C_GameScene::SetupIntro( )
{
    std::vector<C_StageIntro::Gimmick> gimmickList;     // ギミックリストを作成

    // 使用するステージのほこりの総数分繰り返す
    for(C_Dust * d : board.GetDusts( ))
    {
        C_StageIntro::Gimmick g;                // ギミック構造体を作成
        g.type = C_IntroSettings::GIMMICK_DUST; // ギミック種類を指定
        g.obj = d;                              // ほこりオブジェクトを代入
        g.pos = d->pos;                         // ポップアップ演出を出す場所はそのままの位置へ
        gimmickList.push_back( g );             // ギミックリストへ追加
    }

    // 
    auto addKeys = [&](C_IntroSettings::GimmickType type,const std::vector<char> & chars)
    {
        // 
        for(char c : chars)
        {
            // 使う盤面からキーを見つけ出し代入
            C_Key * k = board.FindKey( c );

            // もし見つからなければ
            if(k == nullptr)
            {
                continue;   // もう一度
            }

            C_StageIntro::Gimmick g;    // 構造体を作成
            g.type = type;              // ギミック種類を指定
            g.pos = k->pos;             // ポップアップ位置を取得した位置へ

            // もし、タイプがチップの場合
            if(type == C_IntroSettings::GIMMICK_CHIP)
            {
                g.obj = k->chipObject;      // チップはキーの上のオブジェクトをポップアップさせる

                // オブジェクトがない場合
                if(g.obj == nullptr)
                {
                    continue;   // もう一度
                }
            }

            // チップ以外の場合
            else
            {
                g.key = k;  // 発生させるキーを指定のキーへ
            }
            gimmickList.push_back( g ); // ギミックリストへ設定したギミック情報を追加
        }
    };
    addKeys( C_IntroSettings::GIMMICK_BROKEN,initialBrokenKeys );   // 故障キーと設定されたものの構造体を"故障キー"として情報を設定
    addKeys( C_IntroSettings::GIMMICK_BLOCK,initialBlockedKeys );   // ブロック状態と設定されたものの構造体を"ブロック状態"として情報を設定
    addKeys( C_IntroSettings::GIMMICK_CHIP,initialChipKeys );       // チップ集めと設定されたものの構造体を"チップ集め"として情報を設定

    // ゴールのキーは、演出の間も黄色くして目立たせる（ゲーム中は C_KeyManager が毎フレーム色を付ける）
    if(goalKey)
    {
        goalKey->SetColor( 1.0f,1.0f,0.0f );    // クリア用のカラーコードを指定
    }

    // ゴールキーの設定・スターとキーの設定がされている場合は位置を指定
    // ギミックリストやプレイヤーの位置の初期化を行う。
    intro.Init( goalKey ? goalKey->pos : DirectX::SimpleMath::Vector3( 0,0,0 ),
                startKey ? startKey->pos : DirectX::SimpleMath::Vector3( 0,0,0 ),
                gimmickList,player );
}

// ==================================================================================
// 更新
// 段階ごとに、することを分ける
// ｜セレクトに戻る途中 → スタートの演出 → リザルト → ポーズ → 遊んでいる
// ==================================================================================
void C_GameScene::Update()
{
    // F2：アニメーションのツール　F4：スタートの演出の画面
    if(Input::GetKeyTrigger( VK_F2 ))
    {
        animTool.Toggle( );
    }
    intro.UpdateTool( );

    // ImGui の欄に文字を入力している間は、キー入力でプレイヤーが動かないようにする
    bool isTypingInTool = ImGui::GetIO( ).WantTextInput;

    // ---------- セレクトに戻る途中（ポーズメニューで「はい」を選んだあと） ----------
    if(isLeavingToSelect)
    {
        transition.Update( C_GameTime::Delta( ) );
        if(transition.IsFinished( ))
        {
            g_Sound.Stop( GetFieldBGM( ) );
            g_SceneManager.ChangeScene( new C_SelectScene( ) );     // この呼び出しのあとは、このシーンの変数を触らない
        }
        return;
    }

    // ---------- スタートの演出（終わるまで操作できない。アニメーションは動かす） ----------
    if(intro.IsPlaying( ))
    {
        intro.Update( );
        UpdateObjects( );
        animTool.Update( player );
        if(intro.TakeFinished( ))
        {
            dialogue.PlayEvent( "START" );      // 演出が終わったら、ステージ開始時のセリフを流す
        }
        return;
    }

    // ---------- リザルト（ゴールしたあと。暗くしきったら、リザルト後の会話シーンへ。会話が無いステージはセレクトシーンへ） ----------
    if(result.IsActive( ))
    {
        result.Update( );
        UpdateObjects( );
        if(result.IsFinished( ))
        {
            g_Sound.Stop( SOUND_LABEL_BGM007 );     // リザルトの BGM を止める
            g_SceneManager.ChangeScene( C_ResultTalkScene::CreateAfterResult( currentStageNum ) );    // 会話があるステージは会話シーン、無ければセレクトシーンへ（この呼び出しのあとは、このシーンの変数を触らない）
        }
        return;
    }

    // ---------- ポーズメニュー（開いている間はゲームを止める） ----------
    if(pauseMenu.IsOpen( ))
    {
        if(pauseMenu.Update( ) == C_PauseMenu::Result::ToSelect)
        {
            isLeavingToSelect = true;
            transition.StartFadeOut( 0.6f );
        }
        animTool.Update( player );
        return;
    }

    // 左 Shift で開く（移動中でも開ける。右 Shift のオプションを開いているときは開かない）
    if(Input::GetKeyTrigger( VK_LSHIFT ) && !g_OptionSystem.IsOpen( ) && !isTypingInTool)
    {
        pauseMenu.Open( );
        animTool.Update( player );
        return;
    }

    // ---------- 遊んでいる ----------
    UpdatePlaying( isTypingInTool );
}

// 遊んでいる間の更新
void C_GameScene::UpdatePlaying( bool isTypingInTool )
{
    // クリアタイム：スタートの演出のあとから、ゴールのキーにたどり着くまで（ポーズ中は数えない）
    // バーのワイプの途中と、アイテムの演出の途中は数えない（演出を見るたびに損をしないように。バーを開いて選んでいる間は数える）
    // 使った後の画面の演出（しずく・矢印・紙吹雪）の途中も数えない
    if(!inventoryBar.IsWiping( ) && !itemPresentation.IsPlaying( ) && !itemScreenEffect.IsPlaying( ))
    {
        score.AddTime( C_GameTime::RealDelta( ) );
    }

    // 画面上部のメッセージウィンドウでキャラクターが話している間は、操作を受け付けない（説明を読んでもらうため）
    // その間は Enter でセリフを送れる（文字送りの途中なら全文を出し、出し終えていれば次のセリフへ。セレクトシーンと同じ）
    // 頭の上の吹き出し（BUBBLE）は独り言なので、出ていても操作できる
    bool isReading = dialogue.IsShowing( DialogueStyle::WINDOW );

    // 話している間に Enter が押されて、オプションを開いていなければ
    if(isReading && Input::GetKeyTrigger( VK_RETURN ) && !g_OptionSystem.IsOpen( ) && !isTypingInTool)
    {
        dialogue.Advance( DialogueStyle::WINDOW );      // セリフを送る
    }

    // ツールで文字を入力しているとき・オプション（右 Shift）を開いているとき・キャラクターが話しているときは、操作を受け付けない
    bool canControl = !isTypingInTool && !g_OptionSystem.IsOpen( ) && !isReading;

    // 操作を受け付けるなら（受け付けない間は、バーも演出も止めておく）
    if(canControl)
    {
        UpdateItemFlow( );      // バーを開く・選ぶ・使う・やめると、アイテムの演出
    }

    // バーが閉じていて、演出もしていなくて、操作を受け付けるなら（その間だけスライムを動かす）
    if(!inventoryBar.IsActive( ) && !itemPresentation.IsActive( ) && !itemScreenEffect.IsPlaying( ) && canControl)
    {
        keyMgr.Update();
    }

    // 演出でスライムをバーの手前に描いている間は、ふつうの描画では描かない（2 匹に見えないように）
    player->SetHidden( itemPresentation.IsSlimeInUi( ) );

    // ギミックに阻まれたら、回数を数えて、理由に合わせたセリフを流す
    C_KeyManager::BlockReason reason = keyMgr.TakeBlockReason( );
    if(reason != C_KeyManager::BlockReason::NONE)
    {
        score.AddGimmickHit( );
        PlayBlockedDialogue( reason );
    }

    UpdateObjects( );
    g_OptionSystem.Update( );
    dialogue.Update( );             // ゲーム中のセリフの文字送り・表示時間（F1 でデバッグ画面）
    animTool.Update( player );

#ifdef GAME_DEBUG_MODE
    // F1 のデバッグモードを開いていれば
    if(dialogue.IsDebugMode( ))
    {
        DrawInventoryDebugWindow( );        // インベントリ（アイテムを選んで使う）
    }
#endif

    // デバッグ用：F5 ですぐクリアする（Debug ビルドだけ。Release ビルドでは効かない）
    // Enter はバーでアイテムを使うときの決定に使うので、F5 に移した。バーを開いている間は効かない
    bool debugClear = false;
#ifdef GAME_DEBUG_MODE
    debugClear = Input::GetKeyTrigger( VK_F5 ) && canControl && !inventoryBar.IsActive( ) && !itemPresentation.IsActive( ) && !itemScreenEffect.IsPlaying( );
#endif

    if(keyMgr.IsGoal( ) || debugClear)
    {
        OnGoal( debugClear );
    }
}

// ギミックに阻まれたときのセリフ（同じ理由で阻まれた回数に合わせて変わる。save/game_dialogue.txt の BLOCKED_〇〇#回数）
void C_GameScene::PlayBlockedDialogue( C_KeyManager::BlockReason reason )
{
    switch(reason)
    {
        case C_KeyManager::BlockReason::DUST:        dialogue.PlayEvent( "BLOCKED_DUST" );        break;
        case C_KeyManager::BlockReason::BROKEN:      dialogue.PlayEvent( "BLOCKED_BROKEN" );      break;
        case C_KeyManager::BlockReason::BLOCKED:     dialogue.PlayEvent( "BLOCKED_KEY" );         break;
        case C_KeyManager::BlockReason::FALL_BROKEN: dialogue.PlayEvent( "BLOCKED_FALL_BROKEN" ); break;
        case C_KeyManager::BlockReason::FALL_DUST:   dialogue.PlayEvent( "BLOCKED_FALL_DUST" );   break;
        default: break;
    }
}

// ==================================================================================
// アイテムを使う
// 使える場面かを確かめてから 1 個使う
// ｜スタートの演出・リザルト・ポーズ中は、そもそもこの関数を呼ぶ UpdatePlaying に来ないので、ここでは確かめない
// ｜確かめる順番：場面（オプション・移動中）→ 同じ感情 → 個数
// ｜　個数を減らす Use は一番最後に呼ぶ（先に減らすと、使えなかったときに個数だけ減ってしまう）
// ｜スライムの感情は、ここでは変えない（演出 C_ItemPresentation が終わったときに、UpdateItemFlow で変える）
// 使えたかどうかと、使えなかった理由を戻り値で返す
// ==================================================================================
C_GameScene::UseItemResult C_GameScene::TryUseItem( ITEM item )
{
    // オプション（右 Shift）を開いていれば
    if(g_OptionSystem.IsOpen( ))
    {
        return UseItemResult::OPTION_OPEN;      // 使えない
    }

    // キーの上で止まっていないか、落ちている途中なら
    if(!player->IsStanding( ) || keyMgr.IsFalling( ))
    {
        return UseItemResult::MOVING;           // 使えない
    }

    EmotionType next = C_Item::ItemEffect( item );      // 使ったらなる感情

    // もうその感情になっていれば（重ね掛けは無い）
    if(player->HasEmotion( ) && player->GetEmotion( ) == next)
    {
        return UseItemResult::SAME_EMOTION;     // 使えない（個数も減らさない）
    }

    // 個数が 0 で使えなければ（使えたときは、ここで 1 個減る）
    if(!inventory.Use( item ))
    {
        return UseItemResult::NO_STOCK;         // 使えない
    }

    return UseItemResult::OK;                   // 使えた（感情は、演出が終わったときに変える）
}

// ==================================================================================
// バーを開いてよい場面かを返す
// ｜このステージでバーを使うか（最初の個数がすべて 0 なら使わない）
// ｜キーの上で止まっているか（移動中・落ちている途中は開かない）
// ｜移動の状態か（キーをブロックに変える状態のときは開かない）
// ｜デバッグモード（F1）を開いていないか（デバッグの「使う」とぶつからないように）
// ｜アイテムの演出の途中ではないか
// スタートの演出・リザルト・ポーズ中・オプションは、呼ぶ側（UpdatePlaying）で外している
// ==================================================================================
bool C_GameScene::CanOpenInventoryBar( )
{
    return inventoryBar.IsShown( )          // このステージでバーを使う
        && player->IsStanding( )            // キーの上で止まっている
        && !keyMgr.IsFalling( )             // 落ちている途中ではない
        && keyMgr.IsMoveMode( )             // 移動の状態
        && !dialogue.IsDebugMode( )         // デバッグモードではない
        && !itemPresentation.IsActive( )    // 演出の途中ではない
        && !itemScreenEffect.IsPlaying( );  // 使った後の画面の演出の途中ではない
}

// ==================================================================================
// バー・アイテムの演出の更新（操作を受け付けるときに毎フレーム呼ぶ）
// ｜演出を進める。アイテムを使った演出が終わった瞬間（TakeFinished）に、使った後の画面の演出を始める
// ｜画面の演出で画面が隠れた瞬間（TakeSwap）に、スライムの感情を変える（覆いが晴れると、顔が変わっている）
// ｜バーを開いていれば、バーを進める（スライムがカーソルになって選んでいる間だけ、操作を受け付ける）
// ｜　Enter：TryUseItem で使えたら、バーを閉じて、スライムを元の位置に戻す演出から見せびらかしへ
// ｜　　　　 使えなかったら、バーは開いたままにして、理由をバーの下に出す（セリフで知らせるかは未定）
// ｜　¥　　：バーを閉じて、スライムを元の位置に戻す（アイテムは使わない）
// ｜バーが閉じていて、¥ が押されて、開いてよい場面なら、バーを開いて吸い込みを始める
// ==================================================================================
void C_GameScene::UpdateItemFlow( )
{
    itemPresentation.Update( inventoryBar.GetCursorPos( ) );       // 演出を進める（吸い込み・選ぶ の間、スライムはカーソルの位置へ向かう）

    // アイテムを使った演出が終わった瞬間なら（1 回だけ true になる）
    if(itemPresentation.TakeFinished( ))
    {
        itemScreenEffect.Start( itemPresentation.GetItem( ) );     // 使った後の画面の演出を始める
    }

    itemScreenEffect.Update( );     // 使った後の画面の演出を進める
    // 画面が隠れた瞬間なら（1 回だけ true になる）
    if(itemScreenEffect.TakeSwap( ))
    {
        player->SetEmotion( C_Item::ItemEffect( itemScreenEffect.GetItem( ) ) );   // 見えない間に、スライムの感情を変える
    }

    // バーが開いているか、ワイプの途中なら
    if(inventoryBar.IsActive( ))
    {
        // バーを進める（スライムが選んでいる途中だけ、操作を受け付ける）
        C_InventoryBar::Result r = inventoryBar.Update( inventory,itemPresentation.IsSelecting( ) );

        // Enter が押されたら
        if(r == C_InventoryBar::Result::USE_REQUESTED)
        {
            ITEM selected = inventoryBar.GetSelectedItem( );       // 選んでいるアイテム
            UseItemResult u = TryUseItem( selected );               // 使ってみる

            // 使えたら
            if(u == UseItemResult::OK)
            {
                inventoryBar.Close( );                  // バーを閉じる（上へ戻っていく）
                itemPresentation.Decide( selected );    // 元の位置に戻ってから、見せびらかしへ
            }
            // 使えなければ
            else
            {
                inventoryBar.SetMessage( GetUseItemResultText( u ) );  // 理由を出す
            }
        }
        // ¥ が押されたら
        else if(r == C_InventoryBar::Result::CANCEL_REQUESTED)
        {
            inventoryBar.Close( );          // バーを閉じる
            itemPresentation.Cancel( );     // 元の位置に戻って終わり
        }
    }
    // ¥ が押されて、開いてよい場面なら
    else if(Input::GetKeyTrigger( C_InventoryBar::TOGGLE_KEY ) && CanOpenInventoryBar( ))
    {
        inventoryBar.Open( inventory );                         // 上から下りてくる
        itemPresentation.StartFromInventory( player->pos );     // スライムが吸い込まれ始める
    }
}

// ==================================================================================
// アイテムを使った結果の説明を返す（デバッグ画面に出す）
// ==================================================================================
const char * C_GameScene::GetUseItemResultText( UseItemResult r )
{
    // 結果で分ける
    switch(r)
    {
        // 使えたら
        case UseItemResult::OK:           return "使えた";
        // オプションを開いていたら
        case UseItemResult::OPTION_OPEN:  return "使えない：オプションを開いている";
        // 移動中なら
        case UseItemResult::MOVING:       return "使えない：移動中・落ちている途中";
        // 同じ感情なら
        case UseItemResult::SAME_EMOTION: return "使えない：もうその感情になっている";
        // 個数が 0 なら
        case UseItemResult::NO_STOCK:     return "使えない：個数が 0";
    }
    return "？";        // ここには来ない
}

// ==================================================================================
// デバッグモード（F1）のインベントリの画面
// ｜個数の表（C_Inventory）・アイテムを選ぶプルダウン・「使う」ボタン・スライムの今の感情を出す
// ｜「使う」で使えたら、すぐに演出を見られるように、デバッグモードを閉じる
// ｜　使えなかったときは閉じずに、理由を出したままにする（閉じても見る演出が無いため）
// ｜デバッグから使ったときは、演出は「見せびらかし・カメラのズームイン」から始める
// ｜　（吸い込み・アイテムを選ぶ・元のキーに戻るは、上部のバーから選んだときだけ。演出は段階 5 で作る）
// ==================================================================================
void C_GameScene::DrawInventoryDebugWindow( )
{
    // ウィンドウが閉じられていれば（折りたたまれているときも、中身は描かない。AlwaysAutoResize：中身に合わせて大きさを変える）
    if(!ImGui::Begin( "インベントリ",nullptr,ImGuiWindowFlags_AlwaysAutoResize ))
    {
        ImGui::End( );      // Begin を呼んだら、必ず End も呼ぶ
        return;             // 中身は描かない
    }

    inventory.DrawDebugTable( );        // 個数の表
    ImGui::Separator( );                // 区切りの線

    // アイテムの名前の一覧（プルダウンに出す）
    const char * names[ITEM_KIND_COUNT];
    // アイテムの種類の数だけ
    for(int i = 0; i < ITEM_KIND_COUNT; i++)
    {
        names[i] = C_Item::GetName( static_cast<ITEM>(i) );    // 名前を入れる
    }
    ImGui::Combo( "アイテム",&debugSelectedItem,names,ITEM_KIND_COUNT );     // 選ぶプルダウン（選んだ番号が debugSelectedItem に入る）

    // バーを開いているか、演出の途中なら
    if(inventoryBar.IsActive( ) || itemPresentation.IsActive( ) || itemScreenEffect.IsPlaying( ))
    {
        ImGui::Text( "バーを開いている・演出の途中なので使えない" );     // 2 つの使い方がぶつからないように
    }
    // 「使う」が押されたら
    else if(ImGui::Button( "使う" ))
    {
        ITEM selected = static_cast<ITEM>(debugSelectedItem);      // 選んでいるアイテム
        debugLastResult = TryUseItem( selected );                   // 使ってみる
        hasDebugLastResult = true;                                  // 結果を出す

        // 使えたら
        if(debugLastResult == UseItemResult::OK)
        {
            dialogue.SetDebugMode( false );                             // デバッグモードを閉じて、すぐに演出を見られるようにする
            itemPresentation.StartFromDebug( selected,player->pos );    // ズームイン・見せびらかしから始める（吸い込み・選ぶ・戻るは無い）
        }
    }

    // 一度でも「使う」を押していれば
    if(hasDebugLastResult)
    {
        ImGui::Text( "結果：%s",GetUseItemResultText( debugLastResult ) );     // 最後に押したときの結果
    }

    ImGui::Separator( );                // 区切りの線
    // スライムが感情を持っていれば
    if(player->HasEmotion( ))
    {
        ImGui::Text( "スライムの感情：%s",GetEmotionTypeLabels( )[player->GetEmotion( )] );     // 今の感情
    }
    // 持っていなければ
    else
    {
        ImGui::Text( "スライムの感情：なし" );
    }

    // 「感情を無くす」が押されたら（同じアイテムをもう一度試すため）
    if(ImGui::Button( "感情を無くす" ))
    {
        player->ClearEmotion( );        // ふつうの状態に戻す
    }

    ImGui::End( );      // ウィンドウの終わり
}

// ゴールしたとき：記録を残してオートセーブし、ゲームの画面のままリザルトを始める
void C_GameScene::OnGoal( bool debugClear )
{
    int blockToggles = keyMgr.GetBlockToggleCount( );
    int stars = score.CalcStars( blockToggles );

    // クリア状況と記録（星の数・クリアタイム）を残して、オートセーブする
    // （保存先は C_SaveData::AutoSave を参照。空きが無ければ保存せず、リザルトで知らせる）
    // デバッグ用の Enter でのクリアは、記録には残さない
    C_SaveData::SetClear( currentStageNum );
    if(!debugClear)
    {
        C_SaveData::UpdateRecord( currentStageNum,stars,score.GetClearTime( ) );
    }
    C_SaveData::AutoSave( );

    g_Sound.Play( SOUND_LABEL_SE006 );      // SE:ゲームクリア
    g_Sound.Stop( GetFieldBGM( ) );         // BGM:フィールドを止めて、リザルトの BGM にする
    g_Sound.Play( SOUND_LABEL_BGM007 );

    dialogue.Clear( );                      // 表示中のセリフは消して、リザルトだけを見せる

    C_StageResult::Data data;
    data.stars = stars;
    data.clearTime = score.GetClearTime( );
    data.blockToggles = blockToggles;
    data.blockLimit = score.GetBlockLimit( );
    data.gimmickHits = score.GetGimmickHits( );
    data.gimmickLimit = score.GetGimmickLimit( );
    data.autoSaveSkipped = C_SaveData::ConsumeAutoSaveSkipped( );
    result.Start( goalKey ? goalKey->pos : DirectX::SimpleMath::Vector3( 0,0,0 ),data );
}

// シーンのオブジェクトを更新し、消えたものを片付ける
void C_GameScene::UpdateObjects( )
{
    for(auto o : objects)
    {
        o->Update( );
    }

    objects.erase( std::remove_if( objects.begin( ),objects.end( ),[](C_GameObject * o)
    {
        if(o->isDeadFlg)
        {
            delete o;
            return true;
        }
        return false;
    } ),objects.end( ) );
}

// ==================================================================================
// 描画
// ==================================================================================
void C_GameScene::Draw()
{
    DrawGameWorld( );

    // ---------- 画面の部品（カメラを等倍・中央に戻して描く） ----------
    g_Camera.SetOffset2D( {0,0,0} );
    g_Camera.SetZoom2D( 1.0f );

    itemScreenEffect.DrawTint( player != nullptr && player->HasEmotion( ),player != nullptr ? player->GetEmotion( ) : HAPPY );     // 感情に合わせた画面の色（にっこりは明るく・しょんぼりは暗く・せっかちは赤く。ゲームの画面の上、バーの下）

    // ゲーム中のセリフ（ウィンドウは画面上部、吹き出しはプレイヤーの頭上）
    dialogue.Draw( player != nullptr ? player->pos : DirectX::SimpleMath::Vector3( 0,0,0 ) );
    // リザルトを出していなければ（リザルトの画面には、バーの目印を出さない）
    if(!result.IsActive( ))
    {
        inventoryBar.Draw( itemIcons );       // 画面上部のアイテムのバーと、右上の目印（バーを使うステージだけ）
    }

    // 演出でスライムがバーに吸い込まれている・選んでいる・戻っている間は、バーより後（手前）に描く
    if(itemPresentation.IsSlimeInUi( ))
    {
        player->DrawAt( itemPresentation.GetSlimePos( ) );     // 演出が決めた位置に描く
    }
    itemScreenEffect.Draw( );   // 使った後の画面の演出（バー・スライムより手前）

    intro.DrawScreen( );        // 『ゲームスタート！』と、明るくするトランジション
    result.DrawScreen( );       // リザルトの表示と、暗くするトランジション
    pauseMenu.Draw( );          // ポーズメニュー（開いているときだけ）
    g_OptionSystem.Draw( );     // オプション画面（ポーズメニューの上にも出せるように、ポーズより後に描く）
    transition.Draw( );         // セレクトに戻るときのトランジション（一番手前）
}

// 背景・キーボード・プレイヤーなど、カメラで映すもの
void C_GameScene::DrawGameWorld( )
{
    float w = static_cast<float>(Application::GetWidth( ));
    float h = static_cast<float>(Application::GetHeight( ));

    // 背景は画面に固定する（演出でカメラが動いても、背景の外側が見えないようにする）
    g_Camera.SetOffset2D( {0,0,0} );
    g_Camera.SetZoom2D( 1.0f );
    bgTex->Draw( {0,0,10},{0,0,0},{w,h,1},{1,1,1,1} );

    // スタートの演出中・リザルト中は、カメラを演出に合わせて動かす
    intro.ApplyCamera( );
    result.ApplyCamera( );
    itemPresentation.ApplyCamera( );    // アイテムの演出：スライムへのズーム

    Scene::Draw( );         // キー・ほこり・チップ・プレイヤー
    intro.DrawWorld( );     // スタートの演出：もやもや
    itemPresentation.DrawWorld( itemIcons );      // アイテムの演出：頭の上に掲げたアイテム
}

// ==================================================================================
// 終了
// ==================================================================================
void C_GameScene::Uninit()
{
    dialogue.Uninit( );
    pauseMenu.Uninit( );
    inventoryBar.Uninit( );
    itemPresentation.Uninit( );
    itemIcons.Uninit( );
    itemScreenEffect.Uninit( );
    transition.Uninit( );
    intro.Uninit( );
    result.Uninit( );
    board.Uninit( );

    // 演出で動かしたカメラを、ほかのシーンのために元に戻す
    g_Camera.SetOffset2D( {0,0,0} );
    g_Camera.SetZoom2D( 1.0f );

    if(bgTex)
    {
        bgTex->Uninit();
        delete bgTex;
        bgTex = nullptr;
    }
}
