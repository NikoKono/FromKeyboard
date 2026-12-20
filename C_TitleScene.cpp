// ==================================================================================
// C_TitleScene.cpp
//
// タイトル画面のシーン
// ｜背景、フォルダアイコン、ときどき遊びに来るキャラクター（Live2D。C_TitleVisitor）
// ｜メニュー（はじめから・つづきから）とセーブデータ選択 → 暗転してプロローグ / セレクトシーンへ
// ｜オブジェクトをクリックして選択 → IMGUIでパラメータ調整ドラッグ移動
// ｜調整した位置/スケールはファイルに保存し、次回起動時に復元する
// ==================================================================================
#include "Application.h"            // 画面の幅・高さ（GetWidth / GetHeight）
#include "C_GameTime.h"             // 1 フレームの時間（Delta）
#include "C_TitleScene.h"           // このファイルで中身を書くクラスの宣言
#include "C_PrologueScene.h"        // はじめから：移り先のプロローグ
#include "C_SelectScene.h"          // つづきから：移り先のセレクトシーン
#include "C_SaveData.h"             // 今遊んでいるデータ（StartNewGame / LoadFromSlot）
#include "C_SaveRepository.h"       // セーブファイルの読み書き（Load / IsUsed / LoadLastSlot）
#include "C_SceneManager.h"         // シーンの切り替え（g_SceneManager.ChangeScene）
#include "input.h"                  // キー・マウスの入力
#include "system/imgui/imgui.h"     // デバッグ用の画面（ImGui）
#include "sound.h"                  // BGM・効果音（g_Sound）
#include "C_AutoTest.h"             // 自動テスト中は位置を保存しない（SkipSave）
#include "C_OptionSystem.h"         // オプション画面（g_OptionSystem）
#include "Camera.h"                 // カメラ（g_Camera）

#include <windows.h>    // OutputDebugStringA
#include <algorithm>    // std::any_of / std::remove / std::max（名前の重なりの確認・空白を取り除く）
#include <fstream>      // ファイルの読み書き（ofstream / ifstream）

// ==================================================================================
// クリック判定
// マウス座標にあるオブジェクトを、手前(vectorの後ろ)から順に探して返す
// ==================================================================================
C_GameObject * C_TitleScene::PickObjectFromClick( )
{
    DirectX::SimpleMath::Vector2 mousePos = Input::GetMouseWorldPos( );     // マウスの位置（ワールド座標）

    // 後ろ（手前に描画されているもの）から順にチェックする（rbegin / rend：後ろから前へたどる）
    for(auto it = objects.rbegin( ); it != objects.rend( ); ++it)
    {
        C_GameObject * o = *it;     // 今調べているオブジェクト

        C_GameObject::WorldRect r = o->GetScreenRect( );    // オブジェクトが占める四角形（ワールド座標。y は上がプラス）

        // テクスチャの座標内におさまっているか判定をとる
        bool isInsideX = (mousePos.x >= r.left && mousePos.x <= r.right);       // 横が範囲内か
        bool isInsideY = (mousePos.y >= r.bottom && mousePos.y <= r.top);       // 縦が範囲内か

        // どちらも判定以内で、隠れていない場合
        if(isInsideX && isInsideY && !o->hidden)
        {
            // テクスチャを持っているオブジェクトなら選択対象にする
            // アニメーションの有無は問わない
            if(o->renderer != nullptr || o->GetAnimator()!=nullptr)
            {
                return o;       // 見つかった
            }
        }
    }
    return nullptr;     // 何も無かった
}

// ==================================================================================
// テクスチャの読み込みと、それに対応するクリック判定用オブジェクトの生成をまとめて行う
// ==================================================================================
C_GameObject * C_TitleScene::CreateTextureObject( Texture2D *& outTex,const char * texturePath,const std::string & saveID,DirectX::SimpleMath::Vector3 pos,DirectX::SimpleMath::Vector3 scale,DirectX::SimpleMath::Color color )
{
    // テクスチャの生成
    outTex = new Texture2D( );              // 画像を作る（呼んだ側の変数に入る）
    outTex->SetTexture( texturePath );      // 読み込むファイルを指定する
    outTex->Init( );                        // 画像を読み込む

    // クリック判定・パラメータ保持用オブジェクトの生成
    C_GameObject * obj = AddObject<C_GameObject>( );    // objects に加える（描く順は加えた順）
    obj->pos        = pos;                              // 位置
    obj->scale      = scale;                            // 大きさ
    obj->color      = color;                            // 色
    obj->renderer   = outTex;                           // 描く画像
    obj->saveID     = saveID;                           // 保存するときの名前
    obj->SaveAsInitial( );                              // リセットボタン用に初期値を記録

    return obj;     // 作ったオブジェクトを返す
}

// ==================================================================================
// 位置・スケール・色の保存
// saveID が設定されているオブジェクトだけを対象に、
// "ラベル : 値" の形式でテキストファイルへ書き出す
// ==================================================================================
void C_TitleScene::SavePositions( )
{
    // 自動テスト中なら（シーンを抜けるときにも呼ばれるので、テストで位置が書き換わらないように）
    if(C_AutoTest::SkipSave( "save/title_positions.txt" ))
    {
        return;     // 保存しない
    }

    std::ofstream ofs( "save/title_positions.txt" );    // 書き込み用に開く（前の中身は消える）
    // 開けなかったら
    if(!ofs)
    {
        return;     // 何もしない
    }

    // オブジェクトを 1 つずつ
    for(auto o : objects)
    {
        // 保存する名前が無ければ
        if(o->saveID.empty( ))
        {
            continue;       // IDがないオブジェクトは保存しない
        }

        ofs << "SaveID : "      << o->saveID    << "\n"
            << "PositionX : "   << o->pos.x     << "\n"
            << "PositionY : "   << o->pos.y     << "\n"
            << "ScaleX : "      << o->scale.x   << "\n"
            << "ScaleY : "      << o->scale.y   << "\n"
            << "ColorR : " << o->color.x << "\n"
            << "ColorG : " << o->color.y << "\n"
            << "ColorB : " << o->color.z << "\n"
            << "ColorA : " << o->color.w << "\n"
            << "\n";    // オブジェクトごとの区切り（空行）
    }
}

// ==================================================================================
// 位置・スケール・色の読み込み
//
// ifstream の >> は「空白区切りの１トークン」を読む動作をする
// スペース・タブ・改行はすべて区切り文字として無視されるため、
// 保存側で改行を入れて見やすくしていても、読み込み側は単語単位で進められる
//
// 読み込みの流れ：
//      "SaveID" → "PositionX" → "PositionY"  → "ScaleX"  → "ScaleY" → "ColorR" ～ "ColorA" の順で１セットとして書かれている
//      最後の項目 (ColorA) まで読めたタイミングで１オブジェクト分のデータがそろったとみなし、
//      該当オブジェクトへまとめて反映する
// ==================================================================================
void C_TitleScene::LoadPositions( )
{
    std::ifstream ifs( "save/title_positions.txt" );    // 読み込み用に開く
    // 開けなかったら
    if(!ifs)
    {
        return;     // ファイルがなければ何もしない
    }

    std::string label;                      // "SaveID","PositionX"などのラベル部分
    std::string colon;                      // " : "を読み捨てるための受け皿
    std::string id;                         // 読み込んだ saveID
    float px = 0,py = 0,sx = 0,sy = 0;      // 読み込んだ位置・大きさ
    float cr = 1,cg = 1,cb = 1,ca = 1;      // 読み込んだ色

    // ラベルを 1 つ読めるあいだ（ファイルの最後まで）
    while(ifs >> label)
    {
        // 名前
        if(label == "SaveID")
        {
            ifs >> colon >> id;     // ":" を読み捨てて、名前を読む
        }

        // 位置 X
        else if(label == "PositionX")
        {
            ifs >> colon >> px;     // ":" を読み捨てて、値を読む
        }

        // 位置 Y
        else if(label == "PositionY")
        {
            ifs >> colon >> py;     // 同上
        }

        // 大きさ X
        else if(label == "ScaleX")
        {
            ifs >> colon >> sx;     // 同上
        }

        // 大きさ Y
        else if(label == "ScaleY")
        {
            ifs >> colon >> sy;     // 同上
        }

        // 色 赤
        else if(label == "ColorR")
        {
            ifs >> colon >> cr;     // 同上
        }

        // 色 緑
        else if(label == "ColorG")
        {
            ifs >> colon >> cg;     // 同上
        }

        // 色 青
        else if(label == "ColorB")
        {
            ifs >> colon >> cb;     // 同上
        }

        // 色 透明度（1 セットの最後）
        else if(label == "ColorA")
        {
            ifs >> colon >> ca;     // 同上

            // ColorAが最後の項目 → ここで1オブジェクト分のデータが揃ったとみなして適用する
            for(auto o : objects)
            {
                // 名前が同じオブジェクトなら
                if(o->saveID == id)
                {
                    o->pos.x = px;                  // 位置
                    o->pos.y = py;                  // 同上
                    o->scale.x = sx;                // 大きさ
                    o->scale.y = sy;                // 同上
                    o->color = {cr,cg,cb,ca};       // 色
                    break;                          // 見つかったので探すのをやめる
                }
            }
        }
    }
}


//======================================================================================
// 初期化
// 部品を作って objects に加え、保存した配置を読み込み、メニューと選択枠の位置を決める
//======================================================================================
void C_TitleScene::Init( )
{
    g_Camera.SetOffset2D({ 0,0,0 });    // カメラのずれを無くす（前のシーンのぶれ・スクロールを残さない）

    g_Sound.Play( SOUND_LABEL_BGM000 );     // タイトルの BGM を流す

    float w = static_cast<float>(Application::GetWidth( ));     // 画面の幅
    float h = static_cast<float>(Application::GetHeight( ));    // 画面の高さ


    // ---------- 背景 ----------
    bgObject = CreateTextureObject( bgTex,"assets/texture/Title/BG_BeginningAndFinal.png","bg",{0,0,10},{w,h,1} );      // 画面いっぱいの背景

    // ---------- 選択枠テクスチャ ----------
    frameTex = new Texture2D( );                                        // 新しいメモリ確保
    frameTex->SetTexture( "assets/texture/Title/SelectFrame.png" );     // 選択枠の画像のファイルを指定
    frameTex->Init( );                                                  // 選択枠の画像を読み込む

    p_frame = AddObject<C_Frame>( );                                    // 選択枠を objects に加える
    p_frame->SetTex( frameTex );                                        // 描く画像
    p_frame->SetAnimator( new C_UVAnimator( frameTex,1,1,0.0f ) );      // 1 コマだけのコマ送り（デバッグモードで UV を調整できるようにするため）
    p_frame->Init( );                                                   // 初期化（位置・大きさの初期値）
    p_frame->saveID = "frame";                                          // 保存するときの名前
    p_frame->SaveAsInitial( );                                          // リセットボタン用に初期値を記録

    // ---------- 遊びに来るキャラクター（Live2D） ----------
    // 会話シーンと同じスライムのモデルと、同じフォルダのモーションを使う。設定は save/title_visitors.txt
    // ゲームの進行度（セーブデータ）もここで決める
    visitor.Init( "assets/animation/Live2D/Slime_Data.model3.json","assets/animation/Live2D","save/title_visitors.txt" );

    // ---------- フォルダアイコン ----------
    // 同じ画像を使い回すので、テクスチャは folderTex で共有し、
    // saveID はそれぞれ別の名前にする
    folderObj_1 = CreateTextureObject( folderTex,"assets/texture/Title/Folder.png",
        "folder_1",{0,0,10},{100,100,1} );

    // 2回目はテクスチャの再生成を避けるため、CreateTextureObject を使わずに AddObject で作り、
    // 1 回目に作った folderTex をそのまま渡す
    folderObj_2 = AddObject<C_GameObject>( );       // フォルダを objects に加える
    folderObj_2->pos = {0,0,10};                    // 位置（あとで LoadPositions で置き直す）
    folderObj_2->scale = {100,100,1};               // 大きさ
    folderObj_2->color = {1,1,1,1};                 // 色
    folderObj_2->renderer = folderTex;              // すでに生成済みのfolderTexをそのまま使う
    folderObj_2->saveID = "folder_2";               // 保存するときの名前
    folderObj_2->SaveAsInitial( );                  // リセットボタン用に初期値を記録

    // ---------- はじめからテクスチャ ----------
    beginObj = CreateTextureObject( beginTex,"assets/texture/Title/Text_begin.png","begin",{0,0,10},{100,100,1} );

    // ---------- つづきからテクスチャ ----------
    continueObj = CreateTextureObject( continueTex,"assets/texture/Title/Text_continue.png","continue",{0,0,10},{100,100,1} );


    // ---------- 保存済みの位置・スケールがあれば復元 ----------
    // 上記の初期値設定がすべて終わった後に呼ぶ
    LoadPositions( );

    // ---------- 暗転 ----------
    transition.Init( );     // 黒い板の画像を用意する
    isLeaving = false;      // まだ暗転していない

    // ---------- セーブデータ選択画面 ----------
    saveView.Init( );               // 枠や文字を用意する
    state = TitleState::Menu;       // メニューから始める

    // ---------- メニュー ----------
    inputActions = C_InputActions::MakeMenuDefaults( );     // 標準のキーの割り当て（↑↓ / WS・Enter・Backspace など）
    menu.Setup( HasAnySaveData( ) );                        // セーブデータがあるときだけ「つづきから」を並べる

    // 項目ごとのフォルダ：文字に縦の位置が近いほうのフォルダを、その項目のフォルダとする
    // （空のフォルダ＝はじめから、中身の入ったフォルダ＝つづきから。配置を編集しても対応が崩れないように位置で決める）
    // nearer：text に縦の位置が近いほうを a・b から返す関数（ラムダ式 = その場で作る名前の無い関数）
    auto nearer = [](C_GameObject * text,C_GameObject * a,C_GameObject * b)
    {
        return (fabsf( a->pos.y - text->pos.y ) <= fabsf( b->pos.y - text->pos.y )) ? a : b;    // 縦の差（fabsf = 絶対値）が小さいほう
    };
    beginFolder = nearer( beginObj,folderObj_1,folderObj_2 );                       // 「はじめから」の文字に近いほう
    continueFolder = (beginFolder == folderObj_1) ? folderObj_2 : folderObj_1;      // 残りのほう

    // 選択枠のずれ：読み込んだ枠の位置と、そのときに枠が重なっていたフォルダとの差
    C_GameObject * frameOn = nearer( p_frame,beginFolder,continueFolder );              // 枠が重なっていたフォルダ
    frameOffset = {p_frame->pos.x - frameOn->pos.x,p_frame->pos.y - frameOn->pos.y};    // フォルダから枠へのずれ
}

//======================================================================================
// 更新
//
// 処理の流れ（上から順に 1 フレームに 1 回）
//   0. 暗転中なら、暗くなりきるのを待ってシーンを切り替える（ほかのことはしない）
//   1. F1 でデバッグモード（UI の配置編集）を切り替える
//   2. オプション画面（右 Shift）を更新する … メニューより先に行い、開いた瞬間からメニューを止める
//   3. デバッグモード中     → 配置編集（UpdateDebugEditor）。メニューは動かさない
//      デバッグモードでない → オプション画面が閉じていれば、メニューの入力（UpdateMenuInput）
//                             セーブデータ選択中なら、その入力（UpdateSaveSelectInput）
//   4. オブジェクトのアニメーションを進め、選択枠を選んでいる項目の位置へ置く（UpdateMenuView）
//
// メニューやセーブデータ選択のキー入力を読むのは、この関数から呼ぶ UpdateMenuInput・UpdateSaveSelectInput・UpdateDebugEditor だけ
//======================================================================================
void C_TitleScene::Update( )
{
    // ---------- 0. 暗転中：暗くなりきるのを待ってプロローグかセレクトシーンへ（入力は受け付けない） ----------
    if(isLeaving)
    {
        transition.Update( C_GameTime::Delta( ) );      // 黒い板を濃くしていく
        // オブジェクトを 1 つずつ
        for(auto o : objects)
        {
            o->Update( );       // 暗くなっていく間もアニメーションは続ける
        }
        visitor.Update( C_GameTime::RealDelta( ),C_GameTime::AnimDelta( ) );     // 遊びに来ているキャラクターも動かし続ける
        // 暗くなりきったら
        if(transition.IsFinished( ))
        {
            g_Sound.Stop( SOUND_LABEL_BGM000 );     // フェードが終わりきっていなくても、ここで確実に止める
            // つづきからなら
            if(leaveTo == LeaveTo::Select)
            {
                g_SceneManager.ChangeScene( new C_SelectScene );    // つづきから：読み込んだデータでセレクトシーンへ
            }
            // はじめからなら
            else
            {
                g_SceneManager.ChangeScene( new C_PrologueScene );      // はじめから：プロローグへ
            }
        }
        return;     // 切り替えた場合も、このシーンはもう消えているので何もしない
    }

    // ---------- 1. デバッグモードの切り替え：F1 ----------
    if(Input::GetKeyTrigger( VK_F1 ))
    {
        isDebugMode = !isDebugMode;     // オン・オフを入れ替える

        // デバッグモードを抜けるときは、選択状態・ドラッグ状態をリセットしておく
        if(!isDebugMode)
        {
            selectedObject = nullptr;       // 選んでいた部品を外す
            selectedAnim = nullptr;         // そのコマ送りも外す
            isDragging = false;             // ドラッグをやめる
        }
    }

    // ---------- 2. オプション画面 ----------
    g_OptionSystem.Update( );

    // ---------- 3. 配置編集 / メニューの入力 ----------
    // デバッグモード中なら
    if(isDebugMode)
    {
        UpdateDebugEditor( );       // 配置の編集
    }
    // オプション画面が閉じていれば
    else if(!g_OptionSystem.IsOpen( ))
    {
        // セーブデータ選択中なら
        if(state == TitleState::SaveSelect)
        {
            UpdateSaveSelectInput( );       // セーブデータ選択の入力
        }
        // メニューの入力で、シーンを切り替えたら
        else if(UpdateMenuInput( ))
        {
            return;     // シーンを切り替えた（このシーンはもう消えている）ので、以降は何もしない
        }
    }

    // ---------- 4. アニメーションと、選択枠の位置 ----------
    for(auto o : objects)
    {
        o->Update( );       // アニメーションを進める
    }
    UpdateMenuView( );      // 「つづきから」の表示と、選択枠の位置

    // ---------- 5. 遊びに来るキャラクター ----------
    // 出てくるまでの時間は実際の秒、動きはキャラクターの Live2D と同じ時間（アニメーションの速さの倍率込み）で進める
    visitor.Update( C_GameTime::RealDelta( ),C_GameTime::AnimDelta( ) );
}

//======================================================================================
// メニューの入力
// 上下で選び（循環）、決定で選んでいる項目に進む
// シーンを切り替えたら true を返す（呼び出し元はすぐに return すること）
// （今はどちらの項目もここではシーンを切り替えないので、いつも false を返す）
//======================================================================================
bool C_TitleScene::UpdateMenuInput( )
{
    // 「上へ」が押されたら
    if(inputActions.IsTriggered( InputAction::Up ))
    {
        // 1 つ上へ動けたら（項目が 1 つしか無ければ動かない）
        if(menu.MovePrev( ))
        {
            g_Sound.Play( SOUND_LABEL_SE011 );      // SE:選択
        }
    }
    // 「下へ」が押されたら
    if(inputActions.IsTriggered( InputAction::Down ))
    {
        // 1 つ下へ動けたら
        if(menu.MoveNext( ))
        {
            g_Sound.Play( SOUND_LABEL_SE011 );      // SE:選択
        }
    }

    // 「決定」が押されていなければ
    if(!inputActions.IsTriggered( InputAction::Decide ))
    {
        return false;       // ここで終わり
    }

    g_Sound.Play( SOUND_LABEL_SE012 );      // SE:決定

    // 選んでいる項目で分ける
    switch(menu.GetSelected( ))
    {
        // はじめから
        case TitleMenuItem::Begin:
            // はじめから：空のデータで始め、暗転してからプロローグへ（BGM は止めずに、暗転に合わせて小さくしていく）
            // （どのスロットにもまだ入っていない。最初のオートセーブで、一番上の空いているスロットに保存される）
            C_SaveData::StartNewGame( );
            StartLeaving( LeaveTo::Prologue );
            return false;

        // つづきから
        case TitleMenuItem::Continue:
            // つづきから：セーブデータ選択画面に切り替える
            OpenSaveSelect( );
            return false;
    }
    return false;       // ここには来ない（項目は 2 つだけ）
}

//======================================================================================
// 暗転と BGM のフェードアウトを、同じ秒数で始める
// to：暗くなりきったあとに移るシーン
//======================================================================================
void C_TitleScene::StartLeaving( LeaveTo to )
{
    isLeaving = true;                           // 暗転中にする（Update の 0 番だけが動く）
    leaveTo = to;                               // 移り先を覚える
    transition.StartFadeOut( leaveTime );       // 画面を暗くしていく
    g_Sound.FadeOutBGM( leaveTime );            // BGM を小さくしていく
}

//======================================================================================
// セーブデータ選択画面に切り替える
// 3 つのスロットを読み込み、最初に選ぶスロットを決めてから表示する（BGM はそのまま）
//======================================================================================
void C_TitleScene::OpenSaveSelect( )
{
    C_SaveSelection::Slot slots[C_SaveSelection::SLOT_COUNT];       // 読み込んだスロットの中身
    // スロットを 1 つずつ
    for(int i = 0; i < C_SaveSelection::SLOT_COUNT; i++)
    {
        slots[i].used = C_SaveRepository::Load( i + 1,slots[i].data );      // ファイルから読み込む（読めたら true = データあり。スロット番号は 1 から）
    }
    saveSelection.Setup( slots,C_SaveRepository::LoadLastSlot( ) );     // 中身を渡し、最後にセーブしたスロットをもとに最初に選ぶスロットを決める
    saveView.SetSlots( saveSelection );                                 // 表示する文字を作り直す
    state = TitleState::SaveSelect;                                     // セーブデータ選択の画面にする
}

//======================================================================================
// セーブデータ選択の入力
// 上下：データがあるスロットだけを循環して選ぶ　決定：読み込んでセレクトシーンへ　戻る：メニューへ
//======================================================================================
void C_TitleScene::UpdateSaveSelectInput( )
{
    // 「戻る」が押されたら
    if(inputActions.IsTriggered( InputAction::Back ))
    {
        g_Sound.Play( SOUND_LABEL_SE001 );      // SE:戻る
        state = TitleState::Menu;               // メニューに戻る
        return;                                 // ここで終わり
    }
    // 「上へ」が押されて、1 つ上のデータへ動けたら
    if(inputActions.IsTriggered( InputAction::Up ) && saveSelection.MovePrev( ))
    {
        g_Sound.Play( SOUND_LABEL_SE011 );      // SE:選択
    }
    // 「下へ」が押されて、1 つ下のデータへ動けたら
    if(inputActions.IsTriggered( InputAction::Down ) && saveSelection.MoveNext( ))
    {
        g_Sound.Play( SOUND_LABEL_SE011 );      // SE:選択
    }

    // 「決定」が押されていないか、選べるデータが 1 つも無ければ
    if(!inputActions.IsTriggered( InputAction::Decide ) || !saveSelection.HasAny( ))
    {
        return;     // ここで終わり
    }

    // 読み込めたら、暗転してからセレクトシーンへ（読み込めなければ何もしない）
    if(C_SaveData::LoadFromSlot( saveSelection.GetSelectedSlot( ) ))
    {
        g_Sound.Play( SOUND_LABEL_SE012 );      // SE:決定
        StartLeaving( LeaveTo::Select );        // 暗転してセレクトシーンへ
    }
    // 読み込めなかったら
    else
    {
        g_Sound.Play( SOUND_LABEL_SE001 );                                          // SE:戻る（決定できなかったことを知らせる）
        OutputDebugStringA( "[Title] セーブデータを読み込めませんでした\n" );       // Visual Studio の出力ウィンドウに知らせる
    }
}

//======================================================================================
// メニューの見た目
// 「つづきから」が無いときは、その文字とフォルダを隠す
// 選択枠は、選んでいる項目のフォルダに、読み込んだ配置と同じずれで重ねる
//======================================================================================
void C_TitleScene::UpdateMenuView( )
{
    // セーブデータ選択中は、メニュー（文字・フォルダ・選択枠）を隠す
    const bool inMenu = (state == TitleState::Menu);                                    // メニューの画面か
    const bool showContinue = inMenu && menu.Contains( TitleMenuItem::Continue );       // 「つづきから」を出すか
    beginObj->hidden = !inMenu;                                                         // 「はじめから」の文字
    // 「はじめから」のフォルダがあれば
    if(beginFolder != nullptr)
    {
        beginFolder->hidden = !inMenu;      // 「はじめから」のフォルダ
    }
    p_frame->hidden = !inMenu;              // 選択枠
    continueObj->hidden = !showContinue;    // 「つづきから」の文字
    // 「つづきから」のフォルダがあれば
    if(continueFolder != nullptr)
    {
        continueFolder->hidden = !showContinue;     // 「つづきから」のフォルダ
    }

    C_GameObject * target = (menu.GetSelected( ) == TitleMenuItem::Continue) ? continueFolder : beginFolder;    // 枠を重ねるフォルダ
    // フォルダがあって、デバッグモードで枠をドラッグしていなければ
    if(target != nullptr && !isDragging)
    {
        p_frame->pos.x = target->pos.x + frameOffset.x;     // フォルダの位置からずれの分だけ動かす
        p_frame->pos.y = target->pos.y + frameOffset.y;     // 同上
    }
}

//======================================================================================
// 「つづきから」を出すか
// セーブデータが 1 つでもあれば出す（どのスロットも空＝初めて起動したとき。項目ごと出さない）
//======================================================================================
bool C_TitleScene::HasAnySaveData( )const
{
    // デバッグ用に「つづきから」を出す設定なら
    if(debugShowContinue)
    {
        return true;    // 出す
    }
    // スロットを 1 つずつ（番号は 1 から）
    for(int slot = 1; slot <= C_SaveRepository::SLOT_COUNT; slot++)
    {
        // そのスロットにデータがあれば
        if(C_SaveRepository::IsUsed( slot ))
        {
            return true;    // 出す
        }
    }
    return false;       // どのスロットも空なので出さない
}

//======================================================================================
// デバッグモード（F1）：クリックで選ぶ・ドラッグで動かす・ImGui で調整する
// 通常のゲーム進行（メニュー）とは別の処理。ここではメニューを動かさない
//======================================================================================
void C_TitleScene::UpdateDebugEditor( )
{    // ImGuiがマウスを使っている最中（ウィンドウのドラッグ・スライダー操作など）は
    // ゲーム側のクリック判定・ドラッグ処理を行わない
    bool imguiWantsMouse = ImGui::GetIO( ).WantCaptureMouse;    // ImGuiがマウスを使っているかどうか

    // ImGui がマウスを使っていなければ
    if(!imguiWantsMouse)
    {
        // ---------- クリックした瞬間：オブジェクトを選択しドラッグ開始 ----------
        if(Input::GetKeyTrigger( VK_LBUTTON ))
        {
            C_GameObject * picked = PickObjectFromClick( );     // クリックした所の部品
            // 部品があれば
            if(picked != nullptr)
            {
                selectedObject = picked;                    // 選ぶ
                selectedAnim = picked->GetAnimator( );      // そのコマ送り（無ければ nullptr）
                isDragging = true;                          // ドラッグを始める

                // クリック位置とオブジェクト中心のずれを記録しておく
                // 中心をいきなりマウス位置にワープさせず、自然にドラッグさせる
                DirectX::SimpleMath::Vector2 mousePos = Input::GetMouseWorldPos( );     // マウスの位置
                dragOffset.x = selectedObject->pos.x - mousePos.x;                      // 横のずれ
                dragOffset.y = selectedObject->pos.y - mousePos.y;                      // 縦のずれ
            }
        }

        // ---------- 押しっぱなしの間、ドラッグを継続 ----------
        if(isDragging && Input::GetKeyPress( VK_LBUTTON ) && selectedObject != nullptr)
        {
            DirectX::SimpleMath::Vector2 mousePos = Input::GetMouseWorldPos( );     // マウスの位置

            // クリック位置とオブジェクト中心のずれを考慮して、オブジェクトの位置を更新
            selectedObject->pos.x = mousePos.x + dragOffset.x;
            selectedObject->pos.y = mousePos.y + dragOffset.y;
        }
    }

    // ---------- 離したらドラッグ終了 ----------
    // ImGui 操作中に離した場合でも確実にドラッグ状態を解除できるよう、
    // imguiWantsMouse の外側でチェックする
    if(Input::GetKeyRelease( VK_LBUTTON ))
    {
        isDragging = false;     // ドラッグをやめる
        SavePositions( );       // ドラッグ終了時点の位置を保存
    }

    // ---------- 選択中オブジェクトの調整UIを表示 ----------
    if(selectedObject != nullptr)
    {
        UIadjustmentSystem( selectedAnim );     // 位置・大きさ・色・コマ送りの調整
    }

    // サウンドImGui発動
    ImGui::Begin( "音量" );

    float bgmVol = g_Sound.GetBGMVolume( );     // 現在のbgm音量を取得

    // BGM音量調整をスライダーで管理
    if(ImGui::SliderFloat( "BGM の音量",&bgmVol,0.0f,1.0f ))
    {
        g_Sound.SetBGMVolume( bgmVol );     // スライダーで変更したBGM音量を代入
    }

    float seVol = g_Sound.GetSEVolume( );       // 現在のSE音量を取得

    // SE音量調整をスライダーで管理
    if(ImGui::SliderFloat( "SE の音量",&seVol,0.0f,1.0f ))
    {
        g_Sound.SetSEVolume( seVol );       // スライダーで変更したSE音量を代入
    }

    ImGui::End( );      // 「音量」ウィンドウの終わり

    g_OptionSystem.DragDebugUI( );      // オプション画面の部品の配置を調整する ImGui

    DrawVisitorEditor( );               // 遊びに来るキャラクターの設定

    // ---------- メニューの確認用 ----------
    ImGui::Begin( "タイトルメニュー（確認用）" );
    // チェックを切り替えたら
    if(ImGui::Checkbox( "つづきからを表示（テスト用）",&debugShowContinue ))
    {
        menu.Setup( HasAnySaveData( ) );    // 項目を並べ直す
    }
    ImGui::Text( "選択中：%s",menu.GetSelected( ) == TitleMenuItem::Begin ? "はじめから" : "つづきから" );      // 今選んでいる項目
    ImGui::Text( "画面：%s",state == TitleState::Menu ? "タイトルメニュー" : "セーブデータ選択" );              // 今の画面
    // セーブデータ選択中なら
    if(state == TitleState::SaveSelect)
    {
        ImGui::Text( "選んでいるデータ：%d（最後にセーブしたデータ：%d）",saveSelection.GetSelectedSlot( ),C_SaveRepository::LoadLastSlot( ) );     // 選んでいるスロット
    }
    ImGui::End( );      // 「タイトルメニュー（確認用）」ウィンドウの終わり
}
//======================================================================================
// デバッグ画面：遊びに来るキャラクター（Live2D）の設定
// ｜進行度   ：セーブデータから決まった進行度と、試すための切り替え
// ｜アニメーション：モーション・出す進行度・頻度・大きさ・速さ
// ｜位置のキーフレーム：時刻・X・Y・向き（時刻を止めて見ながら合わせる）
//======================================================================================
void C_TitleScene::DrawVisitorEditor( )
{
    ImGui::Begin( "タイトルのキャラクター" );

    // モデルを読み込めていなければ
    if(!visitor.IsLoaded( ))
    {
        ImGui::TextColored( ImVec4( 1.0f,0.4f,0.4f,1.0f ),"モデルを読み込めていません" );     // 赤色で知らせる
        ImGui::TextWrapped( "%s",visitor.GetLastError( ).c_str( ) );                        // 理由
        ImGui::End( );
        return;
    }

    auto & anims = visitor.GetAnims( );                         // アニメーションの一覧（& なので直接書き換える）
    const auto & motionNames = visitor.GetMotionNames( );       // 使えるモーションの名前

    // ---------- 進行度 ----------
    ImGui::SeparatorText( "ゲームの進行度" );
    ImGui::Text( "セーブデータから：%s",C_TitleVisitor::ProgressLabel( C_TitleVisitor::ComputeProgress( ) ).c_str( ) );     // セーブデータで決まる進行度
    int progress = visitor.GetProgress( );      // 今の進行度（試すために切り替えられる）
    ImGui::SetNextItemWidth( 220.0f );          // 次の部品の幅
    // 進行度を切り替えたら（0 = 最初、1 〜 4 = フィールド）
    if(ImGui::SliderInt( "試す進行度",&progress,C_TitleVisitor::PROGRESS_FIRST,C_TitleVisitor::FIELD_COUNT,
        C_TitleVisitor::ProgressLabel( progress ).c_str( ) ))
    {
        visitor.SetProgress( progress );        // 進行度を変え、出てくる時間を決め直す
    }

    // 再生中のもの
    const int playing = visitor.GetPlaying( );     // 再生中の番号
    // 再生中なら
    if(playing >= 0 && playing < (int)anims.size( ))
    {
        ImGui::Text( "再生中：%s（%.2f 秒）%s",anims[playing].name.c_str( ),visitor.GetPlayTime( ),visitor.IsPreviewPaused( ) ? "　止めています" : "" );
    }
    // 再生していなければ
    else
    {
        ImGui::TextDisabled( "再生中：なし" );
    }
    ImGui::SetNextItemWidth( 120.0f );          // 次の部品の幅
    // 休みを変えたら
    if(ImGui::DragFloat( "出終わってからの休み",&visitor.RestSeconds( ),0.1f,0.0f,60.0f,"%.1f 秒" ))
    {
        isVisitorDirty = true;      // 保存していない変更あり
    }

    // ---------- アニメーションの一覧 ----------
    ImGui::SeparatorText( "アニメーション" );
    // アニメーションがあれば
    if(!anims.empty( ))
    {
        // 編集中の番号が範囲の外なら
        if(visitorEditIndex < 0 || visitorEditIndex >= (int)anims.size( ))
        {
            visitorEditIndex = 0;       // 最初のものにする
        }
        std::vector<const char *> labels;       // プルダウンに出す名前
        // アニメーションを 1 つずつ
        for(const auto & a : anims)
        {
            labels.push_back( a.name.c_str( ) );    // 名前を加える
        }
        // 選び直したら
        if(ImGui::Combo( "編集する",&visitorEditIndex,labels.data( ),(int)labels.size( ) ))
        {
            visitorNameBuffer[0] = '\0';        // 名前の入力欄を入れ直す
        }
    }
    // 追加ボタンを押して、モーションがあれば
    if(ImGui::Button( "追加" ) && !motionNames.empty( ))
    {
        std::string motion = anims.empty( ) ? motionNames.front( ) : anims[visitorEditIndex].motion;     // 選んでいるものと同じモーションで作る
        visitorEditIndex = visitor.AddAnim( motion );       // 加えて、それを編集する
        visitorNameBuffer[0] = '\0';                        // 名前の入力欄を入れ直す
        isVisitorDirty = true;                              // 保存していない変更あり
    }
    // アニメーションがあれば
    if(!anims.empty( ))
    {
        ImGui::SameLine( );
        // 削除ボタンを押したら
        if(ImGui::Button( "削除" ))
        {
            visitor.RemoveAnim( visitorEditIndex );                     // 消す
            visitorEditIndex = std::max( 0,visitorEditIndex - 1 );      // 1 つ前を選ぶ
            visitorNameBuffer[0] = '\0';                                // 名前の入力欄を入れ直す
            isVisitorDirty = true;                                      // 保存していない変更あり
        }
    }

    // アニメーションが無ければ
    if(anims.empty( ))
    {
        ImGui::TextDisabled( "アニメーションがありません。「追加」で作ってください" );
    }
    // あれば
    else
    {
        C_TitleVisitor::C_VisitAnim & anim = anims[visitorEditIndex];      // 編集中のアニメーション
        const float motionDuration = visitor.GetMotionDuration( anim.motion );     // モーションの長さ

        // ---------- 名前 ----------
        // 入力欄が空なら
        if(visitorNameBuffer[0] == '\0')
        {
            strncpy_s( visitorNameBuffer,anim.name.c_str( ),_TRUNCATE );       // 今の名前を入れる
        }
        // Enter で決めたら
        if(ImGui::InputText( "名前（Enter で決める）",visitorNameBuffer,sizeof( visitorNameBuffer ),ImGuiInputTextFlags_EnterReturnsTrue ))
        {
            std::string newName = visitorNameBuffer;        // 新しい名前
            newName.erase( std::remove( newName.begin( ),newName.end( ),' ' ),newName.end( ) );     // 空白は使わない（ファイルの区切りになるため）
            // ほかと同じ名前か
            bool duplicated = std::any_of( anims.begin( ),anims.end( ),[&]( const C_TitleVisitor::C_VisitAnim & a ) { return &a != &anim && a.name == newName; } );
            // 空でなく、ほかと同じでなければ
            if(!newName.empty( ) && !duplicated)
            {
                anim.name = newName;        // 変える
                isVisitorDirty = true;      // 保存していない変更あり
            }
            strncpy_s( visitorNameBuffer,anim.name.c_str( ),_TRUNCATE );       // 変えられなかったときのために、今の名前を入れ直す
        }

        // 出すか
        if(ImGui::Checkbox( "出す",&anim.enabled ))
        {
            isVisitorDirty = true;      // 保存していない変更あり
        }

        // ---------- モーション ----------
        int motionIndex = 0;        // 選んでいるモーションの番号
        std::vector<const char *> motionLabels;     // プルダウンに出す名前
        // モーションを 1 つずつ
        for(int i = 0; i < (int)motionNames.size( ); i++)
        {
            motionLabels.push_back( motionNames[i].c_str( ) );      // 加える
            // 同じ名前なら
            if(motionNames[i] == anim.motion)
            {
                motionIndex = i;    // それを選んでいる
            }
        }
        // モーションを選び直したら
        if(!motionLabels.empty( ) && ImGui::Combo( "モーション",&motionIndex,motionLabels.data( ),(int)motionLabels.size( ) ))
        {
            anim.motion = motionNames[motionIndex];     // 変える
            isVisitorDirty = true;                      // 保存していない変更あり
        }
        ImGui::TextDisabled( "モーションの長さ %.2f 秒 / アニメーションの長さ %.2f 秒（最後のキーフレームまで。モーションは繰り返す）",
            motionDuration,anim.GetLength( motionDuration ) );

        // ---------- 出す進行度 ----------
        // 選択肢：共通・最初・フィールド 1 〜 4（番号は -1, 0, 1 〜 4。プルダウンの番号は +1 する）
        const char * progressLabels[] = { "共通（どの進行度でも）","最初（セーブデータなし）","フィールド 1","フィールド 2","フィールド 3","フィールド 4" };
        int progressIndex = anim.progress + 1;      // プルダウンの番号
        // 選び直したら
        if(ImGui::Combo( "出す進行度",&progressIndex,progressLabels,IM_ARRAYSIZE( progressLabels ) ))
        {
            anim.progress = progressIndex - 1;      // 進行度の番号に戻す
            isVisitorDirty = true;                  // 保存していない変更あり
        }

        // ---------- 出てくる頻度 ----------
        int frequency = static_cast<int>(anim.frequency);       // 0 = ランダム、1 = ○秒ごと
        bool frequencyChanged = false;                          // 変えたか
        frequencyChanged |= ImGui::RadioButton( "ランダム",&frequency,0 );      // |=：どちらか 1 つでも変えたら true のまま
        ImGui::SameLine( );
        frequencyChanged |= ImGui::RadioButton( "○秒ごと",&frequency,1 );
        // 変えたら
        if(frequencyChanged)
        {
            anim.frequency = static_cast<C_TitleVisitor::FrequencyType>(frequency);     // 変える
            isVisitorDirty = true;                                                      // 保存していない変更あり
        }
        // ランダムなら
        if(anim.frequency == C_TitleVisitor::FrequencyType::Random)
        {
            // 最短と最長を変えたら
            if(ImGui::DragFloatRange2( "出てくる間隔",&anim.minSeconds,&anim.maxSeconds,0.1f,0.0f,600.0f,"最短 %.1f 秒","最長 %.1f 秒" ))
            {
                isVisitorDirty = true;      // 保存していない変更あり
            }
        }
        // ○秒ごとなら
        else
        {
            ImGui::SetNextItemWidth( 120.0f );      // 次の部品の幅
            // 秒数を変えたら
            if(ImGui::DragFloat( "出てくる間隔",&anim.intervalSeconds,0.1f,0.0f,600.0f,"%.1f 秒ごと" ))
            {
                isVisitorDirty = true;      // 保存していない変更あり
            }
        }
        ImGui::TextDisabled( "次に出てくるまで %.1f 秒%s",std::max( visitor.GetWaitTimer( visitorEditIndex ),0.0f ),
            (anim.progress == C_TitleVisitor::PROGRESS_COMMON || anim.progress == visitor.GetProgress( )) ? "" : "（今の進行度では出ません）" );

        // ---------- 大きさと速さ ----------
        ImGui::SetNextItemWidth( 120.0f );      // 次の部品の幅
        // 大きさを変えたら
        if(ImGui::DragFloat( "大きさ",&anim.size,1.0f,1.0f,3000.0f,"%.0f" ))
        {
            isVisitorDirty = true;      // 保存していない変更あり
        }
        ImGui::SameLine( );
        ImGui::SetNextItemWidth( 120.0f );      // 次の部品の幅
        // 速さを変えたら
        if(ImGui::DragFloat( "再生の速さ",&anim.speed,0.01f,0.1f,10.0f,"x %.2f",ImGuiSliderFlags_AlwaysClamp ))
        {
            isVisitorDirty = true;      // 保存していない変更あり
        }

        // ---------- 試す ----------
        ImGui::SeparatorText( "試す" );
        // 今すぐ再生を押したら
        if(ImGui::Button( "今すぐ再生" ))
        {
            visitor.PlayNow( visitorEditIndex );        // 進行度や番に関係なく出す
        }
        ImGui::SameLine( );
        // やめるを押したら
        if(ImGui::Button( "やめる" ))
        {
            visitor.StopNow( );     // やめる
        }
        const bool isThisPlaying = (visitor.GetPlaying( ) == visitorEditIndex);       // 編集中のものを再生中か
        float previewTime = isThisPlaying ? visitor.GetPlayTime( ) : 0.0f;              // 今の時刻
        ImGui::SetNextItemWidth( 300.0f );                                              // 次の部品の幅
        // 時刻を動かしたら（再生していなければ、再生してからその時刻で止める）
        if(ImGui::SliderFloat( "時刻（動かすと止まる）",&previewTime,0.0f,std::max( anim.GetLength( motionDuration ),0.01f ),"%.2f 秒" ))
        {
            // 再生していなければ
            if(!isThisPlaying)
            {
                visitor.PlayNow( visitorEditIndex );    // 再生を始める
            }
            visitor.SetPreviewTime( previewTime );      // その時刻で止める
        }
        // 止めているなら
        if(isThisPlaying && visitor.IsPreviewPaused( ))
        {
            ImGui::SameLine( );
            // 続きから再生を押したら
            if(ImGui::Button( "続きから再生" ))
            {
                visitor.ResumePreview( );       // 止めた時刻から続ける
            }
        }

        // ---------- 位置のキーフレーム ----------
        ImGui::SeparatorText( "位置のキーフレーム" );
        ImGui::TextDisabled( "位置は画面の中心が 0（右・上がプラス）。間は直線で結ぶ。向きは次のキーフレームまでそのまま" );
        int removeKey = -1;         // 消すキーフレーム（ループの後で消す）
        bool needSort = false;      // 時刻を変え終えたので並べ直すか
        // キーフレームを 1 つずつ
        for(int i = 0; i < (int)anim.keys.size( ); i++)
        {
            C_TitleVisitor::C_VisitKey & key = anim.keys[i];       // このキーフレーム
            ImGui::PushID( i );     // 同じ名前の部品を区別するため、番号を付ける

            ImGui::SetNextItemWidth( 80.0f );       // 次の部品の幅
            // 時刻を変えたら
            if(ImGui::DragFloat( "##Time",&key.time,0.01f,0.0f,60.0f,"%.2f 秒" ))
            {
                isVisitorDirty = true;      // 保存していない変更あり
            }
            // 時刻を変え終えたら（ドラッグ中に並べ替えると、つかんでいる行が入れ替わるので、離したときに並べ直す）
            if(ImGui::IsItemDeactivatedAfterEdit( ))
            {
                needSort = true;    // 並べ直す
            }
            ImGui::SameLine( );
            float position[2] = { key.x,key.y };    // ImGui に渡すための位置
            ImGui::SetNextItemWidth( 160.0f );      // 次の部品の幅
            // 位置を変えたら
            if(ImGui::DragFloat2( "##Pos",position,1.0f,-2000.0f,2000.0f,"%.0f" ))
            {
                key.x = position[0];        // X
                key.y = position[1];        // Y
                isVisitorDirty = true;      // 保存していない変更あり
                // このアニメーションを止めて見ているなら
                if(isThisPlaying && visitor.IsPreviewPaused( ))
                {
                    visitor.SetPreviewTime( visitor.GetPlayTime( ) );      // 動かした位置をすぐに見せる
                }
            }
            ImGui::SameLine( );
            // 向きを変えたら
            if(ImGui::Checkbox( "反転",&key.flip ))
            {
                isVisitorDirty = true;      // 保存していない変更あり
            }
            ImGui::SameLine( );
            // この時刻を見るボタンを押したら
            if(ImGui::SmallButton( "見る" ))
            {
                // 再生していなければ
                if(!isThisPlaying)
                {
                    visitor.PlayNow( visitorEditIndex );    // 再生を始める
                }
                visitor.SetPreviewTime( key.time );         // その時刻で止める
            }
            ImGui::SameLine( );
            // 消すボタンを押したら
            if(ImGui::SmallButton( "消す" ))
            {
                removeKey = i;      // ループの後で消す
            }
            ImGui::PopID( );        // PushID を戻す
        }
        // 消すものがあれば
        if(removeKey >= 0)
        {
            anim.keys.erase( anim.keys.begin( ) + removeKey );      // 消す
            isVisitorDirty = true;                                  // 保存していない変更あり
        }
        // 並べ直すなら
        if(needSort)
        {
            anim.SortKeys( );       // 時刻の順にする
        }
        // キーフレームを足すボタンを押したら
        if(ImGui::Button( "キーフレームを足す" ))
        {
            C_TitleVisitor::C_VisitKey key;         // 足すキーフレーム
            // 止めて見ているなら
            if(isThisPlaying && visitor.IsPreviewPaused( ))
            {
                key.time = visitor.GetPlayTime( );  // 今見ている時刻に足す
            }
            // キーフレームがあれば
            else if(!anim.keys.empty( ))
            {
                key.time = anim.keys.back( ).time + 0.5f;       // 最後の 0.5 秒後に足す
            }
            // キーフレームがあれば
            if(!anim.keys.empty( ))
            {
                const C_TitleVisitor::C_VisitKey & last = anim.keys.back( );    // 最後のキーフレーム
                key.x = last.x;             // 同じ位置から始める（あとで動かす）
                key.y = last.y;
                key.flip = last.flip;       // 同じ向き
            }
            anim.keys.push_back( key );     // 加える
            anim.SortKeys( );               // 時刻の順にする
            isVisitorDirty = true;          // 保存していない変更あり
        }
    }

    // ---------- 保存 ----------
    ImGui::Separator( );
    // 保存ボタンを押したら
    if(ImGui::Button( "キャラクターの設定を保存" ))
    {
        // 自動テスト中なら
        if(C_AutoTest::SkipSave( "save/title_visitors.txt" ))
        {
            visitorSaveMessage = "自動テスト中なので保存しません";
        }
        // 保存できたら
        else if(visitor.SaveToFile( "save/title_visitors.txt" ))
        {
            isVisitorDirty = false;                                         // 保存していない変更は無し
            visitorSaveMessage = "保存しました（save/title_visitors.txt）"; // 保存結果
        }
        // 保存できなかったら
        else
        {
            visitorSaveMessage = "保存できませんでした";       // 失敗を知らせる
        }
    }
    // 保存していない変更があれば
    if(isVisitorDirty)
    {
        ImGui::SameLine( );
        ImGui::TextColored( ImVec4( 1.0f,0.6f,0.2f,1.0f ),"（保存していない変更あり）" );       // オレンジ色で知らせる
    }
    // 保存結果のメッセージがあれば
    else if(!visitorSaveMessage.empty( ))
    {
        ImGui::SameLine( );
        ImGui::Text( "%s",visitorSaveMessage.c_str( ) );       // 保存結果
    }

    ImGui::End( );      // 「タイトルのキャラクター」ウィンドウの終わり
}

//======================================================================================
// 描画
// 奥から順に：objects（背景・枠・フォルダ・文字）→ 遊びに来るキャラクター → セーブデータ選択 → オプション画面 → 暗転の黒い板
//======================================================================================
void C_TitleScene::Draw( )
{
    // シーン内のオブジェクトを、objects に入れた順（奥 → 手前）に描く
    // 背景・選択枠・プレイヤー・フォルダ・文字は、どれも objects に入っているので、ここで 1 回ずつ描かれる
    // （以前はここで背景・フォルダ・文字をもう一度描いていたため、2 回ずつ描かれていた）
    Scene::Draw( );

    // 遊びに来るキャラクター（メニューの画面のときだけ。セーブデータ選択の枠とは重ねない）
    if(state == TitleState::Menu)
    {
        visitor.Draw( 10.0f );      // 背景・フォルダ・文字と同じ奥行きで、その手前に描く
    }

    // セーブデータ選択画面（タイトルの背景の上に重ねる）
    if(state == TitleState::SaveSelect)
    {
        saveView.Draw( saveSelection.GetSelectedSlot( ) );      // 選んでいるスロットを明るくして描く
    }

    g_OptionSystem.Draw( );     // オプション画面（開いていれば）

    // 暗転の黒い板（すべての上に重ねる）
    transition.Draw( );
}

//======================================================================================
// 終了
// このシーンで new した画像・コマ送りを解放する（objects のオブジェクトは、親クラス Scene のデストラクタが消す）
//======================================================================================
void C_TitleScene::Uninit( )
{
    // シーンを抜ける前に最新の位置を保存しておく
    SavePositions( );

    transition.Uninit( );       // 黒い板の画像を解放する
    saveView.Uninit( );         // セーブデータ選択画面の画像・文字を解放する

    // ---------- 背景の解放 ----------
    if(bgTex)
    {
        bgTex->Uninit( );       // GPU のデータを解放する
        delete bgTex;           // 画像のオブジェクトを解放する
        bgTex = nullptr;        // 2 回解放しないように
    }

    // ---------- フォルダーテクスチャの解放（2 つのフォルダで共有しているので 1 回だけ） ----------
    if(folderTex)
    {
        folderTex->Uninit( );       // GPU のデータを解放する
        delete folderTex;           // 画像のオブジェクトを解放する
        folderTex = nullptr;        // 2 回解放しないように
    }

    // ---------- 選択枠の解放（コマ送りも、このシーンで new したものなので解放する） ----------
    if(p_frame != nullptr)
    {
        delete p_frame->GetAnimator( );     // コマ送りを解放する
        p_frame->SetAnimator( nullptr );    // 解放したものを指さないように
    }
    // 選択枠の画像があれば
    if(frameTex)
    {
        frameTex->Uninit( );    // GPU のデータを解放する
        delete frameTex;        // 画像のオブジェクトを解放する
        frameTex = nullptr;     // 2 回解放しないように
    }

    // ---------- 遊びに来るキャラクターの解放 ----------
    visitor.Uninit( );      // モデルとモーションを解放する

    // ---------- 「はじめから」の文字の解放 ----------
    if(beginTex)
    {
        beginTex->Uninit( );    // GPU のデータを解放する
        delete beginTex;        // 画像のオブジェクトを解放する
        beginTex = nullptr;     // 2 回解放しないように
    }

    // ---------- 「つづきから」の文字の解放 ----------
    if(continueTex)
    {
        continueTex->Uninit( );     // GPU のデータを解放する
        delete continueTex;         // 画像のオブジェクトを解放する
        continueTex = nullptr;      // 2 回解放しないように
    }
}

//======================================================================================
// UI調整システム
// 選択中のオブジェクト（selectedObject）の位置・スケール・色と、
// アニメーションパラメータ（target）をImGuiで編集する
//======================================================================================
void C_TitleScene::UIadjustmentSystem(C_UVAnimator* target )
{
    // 選んでいる部品が無ければ
    if(selectedObject == nullptr)
    {
        return;     // 何もしない
    }

    ImGui::Begin( "選んだ部品の調整" );

    // ---------- 位置の調整 ----------
    float pos[2] = {selectedObject->pos.x,selectedObject->pos.y};       // ImGui に渡すための、今の位置
    // 動かしたら
    if(ImGui::DragFloat2( "位置",pos,1.0f ))
    {
        selectedObject->pos.x = pos[0];     // 部品に戻す
        selectedObject->pos.y = pos[1];     // 同上
        SavePositions( );                   // 変更のたびに保存
    }

    // ---------- スケールの調整 ----------
    float scale[2] = {selectedObject->scale.x,selectedObject->scale.y};     // 今の大きさ
    // 動かしたら（1 ～ 2000 の間）
    if(ImGui::DragFloat2( "大きさ",scale,1.0f,1.0f,2000.0f ))
    {
        selectedObject->scale.x = scale[0];     // 部品に戻す
        selectedObject->scale.y = scale[1];     // 同上
        SavePositions( );                       // 変更のたびに保存
    }


    // ---------- 色の調整 ----------
    float col[4] = {selectedObject->color.x,selectedObject->color.y,selectedObject->color.z,selectedObject->color.w};       // 今の色（赤・緑・青・透明度）
    // 変えたら
    if(ImGui::ColorEdit4( "色",col ))
    {
        selectedObject->color = {col[0],col[1],col[2],col[3]};      // 部品に戻す
        SavePositions( );                                           // 変更のたびに保存
    }

    // ---------- 初期位置に戻すボタン ----------
    if(ImGui::Button( "最初の位置に戻す" ))
    {
        selectedObject->ResetToInitial( );      // SaveAsInitial で覚えた位置・大きさ・色に戻す（ファイルへの保存は次に動かしたとき）
    }

    ImGui::Separator( );    // 区切りの線

    // ---------- アニメーション調整（アニメーターを持っている場合のみ表示） ----------
    if(target != nullptr)
    {
        int fx = target->GetFrameX( );                  // 今のコマ（横）
        int fy = target->GetFrameY( );                  // 今のコマ（縦）
        int mx = target->GetMaxX( );                    // 横のコマ数
        int my = target->GetMaxY( );                    // 縦のコマ数
        float interval  = target->GetInterval( );       // 1 コマの秒数
        Texture2D * tex = target->GetTexture( );        // コマ送りしている画像
        bool isPlaying  = target->GetIsPlaying( );      // 再生中か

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

        target->SetFrameX( fx );                // ImGui で変えた値をコマ送りに戻す
        target->SetFrameY( fy );                // 同上
        target->SetMaxX( mx );                  // 同上
        target->SetMaxY( my );                  // 同上
        target->SetInterval( interval );        // 同上
        target->SetIsPlaying( isPlaying );      // 同上

        // UV を即時反映（SetFrameX / Y だけでは、次にコマが進むまで UV が変わらないため）
        tex->SetUV( fx,fy,mx,my );
    }

    // コマ送りを持っていない部品なら
    else
    {
        ImGui::Text( "この部品にはアニメーションがありません" );
    }


    ImGui::End( );      // 「選んだ部品の調整」ウィンドウの終わり
}
