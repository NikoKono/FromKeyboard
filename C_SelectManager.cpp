#include "C_SelectManager.h"
#include "system/imgui/imgui.h"
#include "input.h"
#include "C_SaveData.h"
#include "C_GameScene.h"
#include "C_SceneManager.h"
#include "C_TitleScene.h"
#include "sound.h"

#include <fstream>

C_GameObject * C_SelectManager::PickObjectFromClick( const std::vector<C_GameObject *> & objects )
{
    DirectX::SimpleMath::Vector2 mousePos = Input::GetMouseWorldPos( );     // クリックしたマウスの場所を取得

    // 後ろ（手前に描画されているもの）から順にチェックする
    for(auto it = objects.rbegin( ); it != objects.rend( ); ++it)
    {
        C_GameObject * o = *it;                             // オブジェクトを代入
        C_GameObject::WorldRect r = o->GetScreenRect( );    // ウィンドウからみた場所を代入

        // テクスチャの座標内におさまっているか判定をとる
        bool isInsideX = (mousePos.x >= r.left && mousePos.x <= r.right);   // X座標以内
        bool isInsideY = (mousePos.y >= r.bottom && mousePos.y <= r.top);   // Y座標以内    

        // どちらも判定以内の場合
        if(isInsideX && isInsideY)
        {
            // テクスチャを持っているオブジェクトなら選択対象にする
            // アニメーションの有無は問わない
            if(o->renderer != nullptr || o->GetAnimator( ) != nullptr)
            {
                return o;   // テクスチャありオブジェクトなので返す
            }
        }
    }

    return nullptr;     // テクスチャがない・空白の場所であれば何もないnullを返す

}

void C_SelectManager::SavePositions( std::vector<C_GameObject *> & objects )
{
    std::ofstream ofs( "save/select_positions.txt" );
    if(!ofs)
    {
        return;
    }

    for(auto o : objects)
    {
        if(o->saveID.empty( ))
        {
            continue;
        }

        ofs << "SaveID : " << o->saveID << "\n"
            << "PositionX : " << o->pos.x << "\n"
            << "PositionY : " << o->pos.y << "\n"
            << "PositionZ : " << o->pos.z << "\n"
            << "RotationX : " << o->rot.x << "\n"
            << "RotationY : " << o->rot.y << "\n"
            << "RotationZ : " << o->rot.z << "\n"
            << "ScaleX : " << o->scale.x << "\n"
            << "ScaleY : " << o->scale.y << "\n"
            << "\n";
    }
}

void C_SelectManager::LoadPositions( std::vector<C_GameObject *> & objects )
{
    std::ifstream ifs( "save/select_positions.txt" );
    if(!ifs)
    {
        return;
    }

    std::string label;
    std::string colon;
    std::string id;
    float px = 0,py = 0,pz = 0;
    float rx = 0,ry = 0,rz = 0;
    float sx = 0,sy = 0;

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
        else if(label == "PositionZ")
        {
            ifs >> colon >> pz;
        }
        else if(label == "RotationX")
        {
            ifs >> colon >> rx;
        }
        else if(label == "RotationY")
        {
            ifs >> colon >> ry;
        }
        else if(label == "RotationZ")
        {
            ifs >> colon >> rz;
        }
        else if(label == "ScaleX")
        {
            ifs >> colon >> sx;
        }
        else if(label == "ScaleY")
        {
            ifs >> colon >> sy;

            // ScaleYが最後の項目 → 1オブジェクト分のデータが揃ったとみなして適用する
            for(auto o : objects)
            {
                if(o->saveID == id)
                {
                    o->pos.x = px;
                    o->pos.y = py;
                    o->pos.z = pz;
                    o->rot.x = rx;
                    o->rot.y = ry;
                    o->rot.z = rz;
                    o->scale.x = sx;
                    o->scale.y = sy;
                    break;
                }
            }
        }
    }
}

void C_SelectManager::Init( std::vector<C_StageKey *> & stageKeys,std::vector<C_GameObject *> & objects )
{
    // セーブデータは、タイトルで「はじめから」「つづきから」を選んだときに C_SaveData に入っている（ここでは読み込まない）

    // クリアしているステージを確認
    for(auto key : stageKeys)
    {
        key->SetIsClear( C_SaveData::IsClear( key->GetStageNum() ) );
    }

    LoadPositions( objects );
}

void C_SelectManager::UpdateDebugMode( )
{
    // ---------- デバッグモードの切り替え：Shift + D ----------
    if(Input::GetKeyTrigger( VK_F1 ))
    {
        isDebugMode = !isDebugMode;     // デバッグモードオンオフ

        // オフの場合
        if(!isDebugMode)
        {
            selectedObject = nullptr;   // 選択していたオブジェクトを解除
            isDragging = false;         // ドラッグしていない状態
        }
    }
}

void C_SelectManager::UpdateSelect( std::vector<C_GameObject *> & objects )
{
    // ---------- デバッグモード中のみクリック、ドラッグ処理 ----------
    if(isDebugMode)
    {
        bool imguiWantsMouse = ImGui::GetIO( ).WantCaptureMouse;    // クリックされたかどうか

        // クリックされていなければ
        if(!imguiWantsMouse)
        {
            // クリックされたら
            if(Input::GetKeyTrigger(VK_LBUTTON))
            {
                C_GameObject * picked = PickObjectFromClick(objects );     // オブジェクトを取得

                // クリックしたオブジェクトがなければ
                if(picked != nullptr)
                {
                    selectedObject = picked;    // 選択されているオブジェクトを代入
                    isDragging = true;          // ドラッグしている判定に

                    DirectX::SimpleMath::Vector2 mousePos = Input::GetMouseWorldPos( );     // マウス位置をワールド座標で代入
                    dragOffset.x = selectedObject->pos.x - mousePos.x;                      // ドラッグのずれを修正：ｘ
                    dragOffset.y = selectedObject->pos.y - mousePos.y;                      // ドラッグのずれを修正：ｙ
                }
            }


        }

        // もし、Ｌボタンが離されたら
        if(Input::GetKeyRelease( VK_LBUTTON ))
        {
            if(isDragging)
            {
                SavePositions( objects );     // 位置を保存する
            }

            isDragging = false;     // ドラッグしていない
        }

        // もしオブジェクトが選択されていなければ
        if(selectedObject != nullptr)
        {
            //DrawImGui( );  // デバッグモードオン
        }

        // 今デバッグモード中であることを表示
        ImGui::Begin( "デバッグの状態" );
        ImGui::Text( "デバッグモード中（F1 で終わる）" );
        ImGui::End( );
    }
}

void C_SelectManager::UpdateDrag( )
{
    // ドラッグされてる状態かつ、Ｌボタンが押されてるかつ、選択されているオブジェクトがなければ
    if(isDragging && Input::GetKeyPress( VK_LBUTTON ) && selectedObject != nullptr)
    {
        DirectX::SimpleMath::Vector2 mousePos = Input::GetMouseWorldPos( );     // マウスの位置をワールド座標で取得
        selectedObject->pos.x = mousePos.x + dragOffset.x;                      // 選択しているオブジェクトの位置をマウスの位置へ動かす：ｘ
        selectedObject->pos.y = mousePos.y + dragOffset.y;                      // 選択しているオブジェクトの位置をマウスの位置へ動かす：ｙ
    }
}

bool C_SelectManager::Update( std::vector<C_GameObject *> & objects,std::vector<C_StageKey *> & stageKeys )
{
    UpdateDebugMode( );
    UpdateSelect( objects );
    UpdateDrag( );
    DrawImGui( objects,stageKeys );

    if(Input::GetKeyPress( VK_LSHIFT ))
    {
        g_Sound.Play( SOUND_LABEL_SE001 );
        C_TitleScene * newScene = new C_TitleScene( );    // 新しいゲームシーンを作る
        g_SceneManager.ChangeScene( newScene );           // シーンを切り替える
        g_Sound.Stop( SOUND_LABEL_BGM001 );
        return true;
    }

    return false;
}

void C_SelectManager::DrawImGui( std::vector<C_GameObject *> & objects,std::vector<C_StageKey *> & stageKeys )
{
    // 選択しているオブジェクトがない場合
    if(selectedObject == nullptr)
    {
        return;     // なにもしない
    }

    ImGui::Begin( "選んだ部品の調整" );     // IMGUI:Select Debug 実装

    // ---------- 位置の調整（共通） ----------
    float pos[2] = {selectedObject->pos.x,selectedObject->pos.y};       // 選択しているオブジェクトのｘ、ｙ

    // もしドラッグ中であれば
    if(ImGui::DragFloat2( "位置",pos,1.0f ))
    {
        selectedObject->pos.x = pos[0];     // 変更した位置ｘを選択しているオブジェクト位置のｘへ代入
        selectedObject->pos.y = pos[1];     // 変更した位置ｙを選択しているオブジェクト位置のｙへ代入
        SavePositions( objects );                     // 位置を保存する
    }

    // ---------- 大きさの調整（共通） ----------
    float scale[2] = {selectedObject->scale.x,selectedObject->scale.y};

    // 
    if(ImGui::DragFloat2( "大きさ",scale,1.0f,1.0f,2000.0f ))
    {
        selectedObject->scale.x = scale[0]; // 変更した大きさｘを選択しているオブジェクトの大きさのｘへ代入
        selectedObject->scale.y = scale[1]; // 変更した大きさｙを選択しているオブジェクトの大きさのｙへ代入
        SavePositions( objects );                     // 位置を保存する
    }

    ImGui::Separator( );    // ImGuiを分けられる関数

    // ---------- C_StageKey専用の項目 ----------
    C_StageKey * key = dynamic_cast<C_StageKey *>(selectedObject);  // 選択しているオブジェクトをステージキーへキャストし、代入

    // もしキーが選択されていれば
    if(key != nullptr)
    {
        ImGui::Text( "ステージ番号 : %d",key->GetStageNum( ) );     // ステージ番号を表示

        bool isClear = key->GetIsClear( );                      // クリア判定を取得

        // もしチェックボックスにチェックが入れば
        if(ImGui::Checkbox( "クリア済み",&isClear ))
        {
            key->SetIsClear( isClear );                         // クリアしたことにする
        }

        // ★デバッグ用：現在のクリア状況をまとめて保存
        if(ImGui::Button( "クリア状況をセーブする" ))
        {
            // 全ステージキーの状態をC_SaveDataへ反映してから保存
            for(auto k : stageKeys)
            {
                if(k->GetIsClear( ))
                {
                    C_SaveData::SetClear( k->GetStageNum( ) );
                }
            }

            C_SaveData::AutoSave( );    // 今のデータのスロットへ保存（まだ無ければ一番上の空きへ）
        }

        ImGui::Separator( );        // ImGui分離

        // ★デバッグ用：クリア状況を無視して、このステージへ直接飛ぶ
        if(ImGui::Button( "このステージを遊ぶ（デバッグ）" ))
        {
            C_GameScene * newScene = new C_GameScene( );
            newScene->SetStageNum( key->GetStageNum( ) );
            g_SceneManager.ChangeScene( newScene );
        }
    }

    else
    {
        ImGui::Text( "この部品はステージキーではありません" );
    }

    ImGui::End( );
}
