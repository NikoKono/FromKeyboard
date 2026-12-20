// ==================================================================================
// C_ResultScene.cpp
// 
// リザルト画面のシーン
// ｜背景、上の帯、「Clear!」の文字、プレイヤーを表示する
// ｜talkWaitTime 秒たったら自動で暗くして、リザルト後の会話シーンへ移る（キー操作はない）
// ｜デバッグモード（F1）では、オブジェクトをクリックして選択 → IMGUIでパラメータ調整・ドラッグ移動
// ｜調整した位置/スケールはファイルに保存し、次回起動時に復元する
// ==================================================================================
#include "Application.h"
#include "C_GameTime.h"
#include "C_ResultScene.h"
#include "C_TextRenderer.h"
#include <string>
#include "C_ResultTalkScene.h"
#include "C_SceneManager.h"
#include "C_SaveData.h"
#include "input.h"
#include "system/imgui/imgui.h"
#include "C_UVAnimator.h"
#include "sound.h"
#include "C_AutoTest.h"     // 自動テスト中は位置を保存しない（SkipSave）

#include <windows.h>
#include <fstream>
#include <sstream>

// ==================================================================================
// クリック判定
// マウス座標にあるオブジェクトを、手前(vectorの後ろ)から順に探して返す
// ==================================================================================
C_GameObject * C_ResultScene::PickObjectFromClick( )
{
    DirectX::SimpleMath::Vector2 mousePos = Input::GetMouseWorldPos( );

    // 後ろ（手前に描画されているもの）から順にチェックする
    for(auto it = objects.rbegin( ); it != objects.rend( ); ++it)
    {
        C_GameObject * o = *it;

        C_GameObject::WorldRect r = o->GetScreenRect( );

        // テクスチャの座標内におさまっているか判定をとる
        bool isInsideX = (mousePos.x >= r.left && mousePos.x <= r.right);
        bool isInsideY = (mousePos.y >= r.bottom && mousePos.y <= r.top);

        // どちらも判定以内の場合
        if(isInsideX && isInsideY)
        {
            // テクスチャを持っているオブジェクトなら選択対象にする
            // アニメーションの有無は問わない
            if(o->renderer != nullptr || o->GetAnimator( ) != nullptr)
            {
                return o;
            }
        }
    }
    return nullptr;
}

// ==================================================================================
// テクスチャの読み込みと、それに対応するクリック判定用オブジェクトの生成をまとめて行う
// ==================================================================================
C_GameObject * C_ResultScene::CreateTextureObject( Texture2D *& outTex,const char * texturePath,const std::string & saveID,DirectX::SimpleMath::Vector3 pos,DirectX::SimpleMath::Vector3 scale,DirectX::SimpleMath::Color color )
{
    // テクスチャの生成
    outTex = new Texture2D( );
    outTex->SetTexture( texturePath );
    outTex->Init( );

    // クリック判定・パラメータ保持用オブジェクトの生成
    C_GameObject * obj = AddObject<C_GameObject>( );
    obj->pos = pos;
    obj->scale = scale;
    obj->color = color;
    obj->renderer = outTex;
    obj->saveID = saveID;
    obj->SaveAsInitial( );          // リセットボタン用に初期値を記録

    return obj;
}

// ==================================================================================
// 位置・スケールの保存
// saveID が設定されているオブジェクトだけを対象に、
// "ラベル : 値" の形式でテキストファイルへ書き出す
// ==================================================================================
void C_ResultScene::SavePositions( )
{
    // 自動テスト中なら（シーンを抜けるときにも呼ばれるので、テストで位置が書き換わらないように）
    if(C_AutoTest::SkipSave( "save/result_positions.txt" ))
    {
        return;     // 保存しない
    }

    std::ofstream ofs( "save/result_positions.txt" );
    if(!ofs)
    {
        return;
    }

    for(auto o : objects)
    {
        if(o->saveID.empty( ))
        {
            continue;       // IDがないオブジェクトは保存しない
        }

        ofs << "SaveID : " << o->saveID << "\n"
            << "PositionX : " << o->pos.x << "\n"
            << "PositionY : " << o->pos.y << "\n"
            << "ScaleX : " << o->scale.x << "\n"
            << "ScaleY : " << o->scale.y << "\n"
            << "\n";        // オブジェクトごとの区切り（空行）
    }
}

// ==================================================================================
// 位置・スケールの読み込み
// 
// ifstream の >> は「空白区切りの１トークン」を読む動作をする
// スペース・タブ・改行はすべて区切り文字として無視されるため、
// 保存側で開業を入れて見やすくしていても、読み込み側は単語単位で進められる
// 
// 読み込みの流れ：
//      "SaveID" → "PositionX" → "PositionY"  → "ScaleX"  → "ScaleY" の順で１セットとして書かれている
//      最後の項目 (ScaleY) まで読めたタイミングで１オブジェクト分のデータがそろったとみなし、
//      該当オブジェクトへまとめて反映する
// ==================================================================================
void C_ResultScene::LoadPositions( )
{
    std::ifstream ifs( "save/result_positions.txt" );
    if(!ifs)
    {
        return;     // ファイルがなければ何もしない
    }

    std::string label;      // "SaveID","PositionX"などのラベル部分
    std::string colon;      // " : "を読み捨てるための受け皿
    std::string id;
    float px = 0,py = 0,sx = 0,sy = 0;

    while(ifs >> label)
    {
        if(label == "SaveID")
        {
            ifs >> colon >> id;
        }

        else if(label == "PositionX")
        {
            ifs >> colon >> px;
        }

        else if(label == "PositionY")
        {
            ifs >> colon >> py;
        }

        else if(label == "ScaleX")
        {
            ifs >> colon >> sx;
        }

        else if(label == "ScaleY")
        {
            ifs >> colon >> sy;

            // ScaleYが最後の項目 → ここで1オブジェクト分のデータが揃ったとみなして適用する
            for(auto o : objects)
            {
                if(o->saveID == id)
                {
                    o->pos.x = px;
                    o->pos.y = py;
                    o->scale.x = sx;
                    o->scale.y = sy;
                    break;
                }
            }
        }
    }
}

//======================================================================================
// 初期化
//======================================================================================
void C_ResultScene::Init( )
{
    g_Sound.Play( SOUND_LABEL_BGM007 );

    float w = static_cast<float>(Application::GetWidth( ));
    float h = static_cast<float>(Application::GetHeight( ));


    // ---------- 背景 ----------
    bgObject = CreateTextureObject( bgTex,"assets/texture/Title/BG_BeginningAndFinal.png","ResultBG",{0,0,10},{w,h,1} );

    // ---------- 上の帯 ----------
    upBarObj = CreateTextureObject( upBarTex,"assets/texture/Result/UpBar.png","ResultBar",{0,0,10},{100,100,1} );

    // ---------- プレイヤー ----------
    playerObj = CreateTextureObject( playerTex,"assets/texture/Game/Player_Jump.png","ResultPlayer",{0,0,10},{100,100,1} );

    // ---------- Clear!テクスチャ ----------
    text_ClearObj = CreateTextureObject( text_Clear,"assets/texture/Result/Text_Clear.png","ResultClear",{0,0,10},{100,100,1} );

    // ---------- 保存済みの位置・スケールがあれば復元 ----------
    // 上記の初期値設定がすべて終わった後に呼ぶ
    LoadPositions( );

    // ---------- 星の数・クリアタイム ----------
    // 画面の右側（上の帯の下）に並べる
    {
        auto makeText = [](int fontSize,const std::string & s,float x,float y)
        {
            C_TextRenderer * t = new C_TextRenderer( );
            t->Init( );
            t->SetFontSize( fontSize );
            t->SetFontColor( 1.0f,1.0f,1.0f );
            t->SetText( s );
            t->pos = {x,y,5.0f};    // 背景・画像（z = 10）より手前
            return t;
        };

        int totalCs = static_cast<int>(resultTime * 100.0f + 0.5f);     // 100 分の 1 秒にそろえる
        char timeStr[64];
        sprintf_s( timeStr,"クリアタイム：%02d:%02d.%02d",totalCs / 6000,(totalCs / 100) % 60,totalCs % 100 );

        // 星：取った数だけ ★、残りは ☆（3 つ）
        std::string stars;
        for(int i = 0; i < 3; i++)
        {
            stars += (i < resultStars) ? "★" : "☆";
        }
        starText = makeText( 64,stars,380.0f,80.0f );
        starText->SetFontColor( 1.0f,0.85f,0.3f );
        starText->SetText( stars );

        timeText = makeText( 36,timeStr,380.0f,0.0f );

        // 星の条件と、今回の回数（条件を満たしていれば ★ を付ける）
        auto condition = [](const char * name,int count,int limit)
        {
            return std::string( name ) + std::to_string( count ) + " 回（" + std::to_string( limit ) + " 回未満で★）" + ((count < limit) ? " ★" : "");
        };
        blockText = makeText( 26,condition( "ブロックの切り替え：",resultBlockToggles,resultBlockLimit ),380.0f,-70.0f );
        gimmickText = makeText( 26,condition( "ギミック：",resultGimmickHits,resultGimmickLimit ),380.0f,-115.0f );
    }

    // ---------- 終了トランジション（会話シーンへ移るときに画面を暗くする） ----------
    transition.Init( );

    // ---------- オートセーブができなかったら知らせる ----------
    hasNotice = C_SaveData::ConsumeAutoSaveSkipped( );
    if(hasNotice)
    {
        notice.Init( );
        notice.Say( DialogueStyle::WINDOW,"[NONE]空のセーブスロットがありません。オートセーブはしませんでした。" );
    }
}

//======================================================================================
// 更新
//======================================================================================
void C_ResultScene::Update( )
{
    float delta = C_GameTime::Delta( );      // 1 フレームの間に実際に過ぎた時間

    if(hasNotice)
    {
        notice.Update( );
    }

    // ---------- 会話シーンへの自動の移り変わり ----------
    // 終了トランジション中は、暗くなりきるのを待ってから会話シーンへ移る（ほかの操作は受け付けない）
    if(isLeavingToTalk)
    {
        transition.Update( delta );
        if(transition.IsFinished( ))
        {
            g_SceneManager.ChangeScene( C_ResultTalkScene::CreateAfterResult( currentStageNum ) );     // 会話があるステージは会話シーン、無ければセレクトシーンへ
        }
        return;
    }

    // リザルトを表示してから talkWaitTime 秒たったら、終了トランジションを始める
    // デバッグモード中は数えない（UI の位置を調整している途中で移らないようにする）
    if(!isDebugMode)
    {
        talkWaitTimer += delta;
        if(talkWaitTimer >= talkWaitTime)
        {
            isLeavingToTalk = true;
            transition.StartFadeOut( 0.6f );
            g_Sound.Stop( SOUND_LABEL_BGM007 );     // リザルトのBGMを止める
            return;
        }
    }

    // ---------- デバッグモードの切り替え：Shift + D ----------
    // Shiftを押しながらDが押された瞬間だけとトグルする
    if(Input::GetKeyTrigger( VK_F1 ))
    {
        isDebugMode = !isDebugMode;

        // デバッグモードを抜けるときは、選択状態・ドラッグ状態をリセットしておく
        if(!isDebugMode)
        {
            selectedObject = nullptr;
            selectedAnim = nullptr;
            isDragging = false;
        }
    }

    // ---------- デバッグモード中のみ、クリック・ドラッグ処理を行う ----------
    if(isDebugMode)
    {
        // ImGuiがマウスを使っている最中（ウィンドウのドラッグ・スライダー操作など）は
        // ゲーム側のクリック判定・ドラッグ処理を行わない
        bool imguiWantsMouse = ImGui::GetIO( ).WantCaptureMouse;   // ImGuiがマウスを使っているかどうか

        if(!imguiWantsMouse)
        {
            // ---------- クリックした瞬間：オブジェクトを選択しドラッグ開始 ----------
            if(Input::GetKeyTrigger( VK_LBUTTON ))
            {
                C_GameObject * picked = PickObjectFromClick( );
                if(picked != nullptr)
                {
                    selectedObject = picked;
                    selectedAnim = picked->GetAnimator( );
                    isDragging = true;

                    // クリック位置とオブジェクト中心のずれを記録しておく
                    // 中心をいきなりマウス位置にワープさせず、自然にドラッグさせる
                    DirectX::SimpleMath::Vector2 mousePos = Input::GetMouseWorldPos( );
                    dragOffset.x = selectedObject->pos.x - mousePos.x;
                    dragOffset.y = selectedObject->pos.y - mousePos.y;
                }
            }

            // ---------- 押しっぱなしの間、ドラッグを継続 ----------
            if(isDragging && Input::GetKeyPress( VK_LBUTTON ) && selectedObject != nullptr)
            {
                DirectX::SimpleMath::Vector2 mousePos = Input::GetMouseWorldPos( );

                // クリック位置とオブジェクト中心のずれを考慮して、オブジェクトの位置を更新
                selectedObject->pos.x = mousePos.x + dragOffset.x;
                selectedObject->pos.y = mousePos.y + dragOffset.y;
            }
        }

        // ---------- 離したらドラッグ終了 ----------
        // ImGui 操作中に話した場合でも確実にドラッグ状態を解除できるよう、
        // imguiWantsMouse の外側でチェックする
        if(Input::GetKeyRelease( VK_LBUTTON ))
        {
            isDragging = false;
            SavePositions( );       // ドラッグ終了時点の位置を保存
        }

        // ---------- 選択中オブジェクトの調整UIを表示 ----------
        if(selectedObject != nullptr)
        {
            UIadjustmentSystem( selectedAnim );
        }
    }


    // ---------- シーン内オブジェクトの更新 ----------
    for(auto o : objects)
    {
        o->Update( );
    }

    // ※ リザルト画面ではキー操作でほかの画面へ移らない（時間がたつと自動で会話シーンへ移る）
}

//======================================================================================
// 描画
//======================================================================================
void C_ResultScene::Draw( )
{
    bgTex->Draw( bgObject->pos,bgObject->rot,bgObject->scale,bgObject->color );                     // 背景の描画


    // アニメーション付きオブジェクト（プレイヤーなど）はここでまとめて描画される
    Scene::Draw( );

    // プレイヤーテクスチャ
    playerTex->Draw( playerObj->pos,playerObj->rot,playerObj->scale,playerObj->color );

    // ---------- Clear!テクスチャ ----------
    //text_ClearObj = CreateTextureObject( text_Clear,"assets/texture/Result/Text_Clear.png","ResultBack",{0,0,10},{100,100,1} );
    text_Clear->Draw( text_ClearObj->pos,text_ClearObj->rot,text_ClearObj->scale,text_ClearObj->color );

    // ---------- テクスチャ ----------
    //upBarObj = CreateTextureObject( upBarTex,"assets/texture/Result/UpBar.png","ResultBack",{0,0,10},{100,100,1} );
    upBarTex->Draw( upBarObj->pos,upBarObj->rot,upBarObj->scale,upBarObj->color );

    // ---------- 星の数・クリアタイム ----------
    for(C_TextRenderer * t : {starText,timeText,blockText,gimmickText})
    {
        if(t) t->Draw( );
    }

    // ---------- オートセーブができなかったお知らせ ----------
    if(hasNotice)
    {
        notice.Draw( {0,0,0} );
    }

    // ---------- 終了トランジション（すべての上に黒い板を重ねる） ----------
    transition.Draw( );
}

//======================================================================================
// 終了
//======================================================================================
void C_ResultScene::Uninit( )
{
    // シーンを抜ける前に最新の位置を保存しておく
    SavePositions( );

    // 終了トランジションの板を解放する
    transition.Uninit( );

    // 星の数・クリアタイムの文字を解放する
    for(C_TextRenderer ** t : {&starText,&timeText,&blockText,&gimmickText})
    {
        if(*t)
        {
            (*t)->Uninit( );
            delete *t;
            *t = nullptr;
        }
    }

    if(hasNotice)
    {
        notice.Uninit( );
    }

    // ---------- 背景の開放 ----------
    if(bgTex)
    {
        bgTex->Uninit( );
        delete bgTex;
        bgTex = nullptr;
    }

    // ---------- フォルダーテクスチャの開放 ----------
    if(playerTex)
    {
        playerTex->Uninit( );
        delete playerTex;
        playerTex = nullptr;
    }


    if(text_Clear)
    {
        text_Clear->Uninit( );
        delete text_Clear;
        text_Clear = nullptr;
    }

    if(upBarTex)
    {
        upBarTex->Uninit( );
        delete upBarTex;
        upBarTex = nullptr;
    }
}

//======================================================================================
// UI調整システム
// 選択中のオブジェクト（selectedObject）の位置・スケールと、
// アニメーションパラメータ（target）をImGuiで編集する
//======================================================================================
void C_ResultScene::UIadjustmentSystem( C_UVAnimator * target )
{
    if(selectedObject == nullptr)
    {
        return;
    }

    ImGui::Begin( "選んだ部品の調整" );

    // ---------- 位置の調整 ----------
    float pos[2] = {selectedObject->pos.x,selectedObject->pos.y};
    if(ImGui::DragFloat2( "位置",pos,1.0f ))
    {
        selectedObject->pos.x = pos[0];
        selectedObject->pos.y = pos[1];
        SavePositions( );       // 変更のたびに保存
    }

    // ---------- スケールの調整 ----------
    float scale[2] = {selectedObject->scale.x,selectedObject->scale.y};
    if(ImGui::DragFloat2( "大きさ",scale,1.0f,1.0f,2000.0f ))
    {
        selectedObject->scale.x = scale[0];
        selectedObject->scale.y = scale[1];
        SavePositions( );       // 変更のたびに保存
    }

    // ---------- 初期位置に戻すボタン ----------
    if(ImGui::Button( "最初の位置に戻す" ))
    {
        selectedObject->ResetToInitial( );
    }

    ImGui::Separator( );

    // ---------- アニメーション調整（アニメーターを持っている場合のみ表示） ----------
    if(target != nullptr)
    {
        int fx = target->GetFrameX( );
        int fy = target->GetFrameY( );
        int mx = target->GetMaxX( );
        int my = target->GetMaxY( );
        float interval = target->GetInterval( );
        Texture2D * tex = target->GetTexture( );
        bool isPlaying = target->GetIsPlaying( );

        // 再生・停止の切り替え
        ImGui::Checkbox( "アニメーションを再生",&isPlaying );

        // 現在のフレーム位置
        ImGui::SliderInt( "今のコマ（横）",&fx,0,mx - 1 );
        ImGui::SliderInt( "今のコマ（縦）",&fy,0,my - 1 );

        // 分割数（スプライトシートの設定）
        ImGui::SliderInt( "横のコマ数",&mx,1,20 );
        ImGui::SliderInt( "縦のコマ数",&my,1,20 );

        // アニメーション速度
        ImGui::DragFloat( "1 コマの秒数",&interval,0.01f,0.01f,1.0f );

        target->SetFrameX( fx );
        target->SetFrameY( fy );
        target->SetMaxX( mx );
        target->SetMaxY( my );
        target->SetInterval( interval );
        target->SetIsPlaying( isPlaying );

        // UV を即時反映
        tex->SetUV( fx,fy,mx,my );
    }

    else
    {
        ImGui::Text( "この部品にはアニメーションがありません" );
    }


    ImGui::End( );
}

