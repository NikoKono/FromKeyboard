#include "C_GameTime.h"
#include "input.h"
#include "system/imgui/imgui.h"

#include <fstream>
#include <sstream>
#include <string>

namespace
{
    const char * SPEED_SAVE_PATH = "save/speed_settings.txt";

    float ClampScale( float v,float minV,float maxV )
    {
        if(v < minV) return minV;
        if(v > maxV) return maxV;
        return v;
    }
}

// =============================================================================================================================================
// save/speed_settings.txt から読む
// 書式：「名前 : 倍率」を 1 行ずつ（Move / Anim / Text）。ファイルが無ければ、すべて 1.0 のまま
// =============================================================================================================================================
void C_GameTime::LoadSpeedSettings( )
{
    std::ifstream ifs( SPEED_SAVE_PATH );
    if(!ifs)
    {
        return;
    }

    std::string line;
    while(std::getline( ifs,line ))
    {
        std::istringstream ss( line );
        std::string name,colon;
        float value = 1.0f;
        if(!(ss >> name >> colon >> value) || colon != ":")
        {
            continue;
        }

        value = ClampScale( value,MIN_SCALE,MAX_SCALE );
        if(name == "Move")      moveScale = value;
        else if(name == "Anim") animScale = value;
        else if(name == "Text") textScale = value;
    }
}

// =============================================================================================================================================
// save/speed_settings.txt に保存する
// =============================================================================================================================================
bool C_GameTime::SaveSpeedSettings( )
{
    std::ofstream ofs( SPEED_SAVE_PATH );
    if(!ofs)
    {
        return false;
    }

    ofs << "Move : " << moveScale << "\n"
        << "Anim : " << animScale << "\n"
        << "Text : " << textScale << "\n";
    return true;
}

// =============================================================================================================================================
// 「速さの調整」ウィンドウ（F3 で開く・閉じる）
// 動き・アニメーション・タイプライター表示の速さを、2 倍の速さの基準から 1.0 〜 10.0 倍で変えられる
// =============================================================================================================================================
void C_GameTime::UpdateSpeedWindow( )
{
    if(Input::GetKeyTrigger( VK_F3 ))
    {
        windowOpen = !windowOpen;
        saved = false;
    }

    if(!windowOpen)
    {
        return;
    }

    ImGui::SetNextWindowSize( ImVec2( 440.0f,0.0f ),ImGuiCond_FirstUseEver );   // 項目の名前が切れない幅で開く
    ImGui::Begin( "速さの調整（F3）",&windowOpen );

    ImGui::Text( "基準：実際の時間の %.0f 倍",BASE_SPEED );
    ImGui::Separator( );

    ImGui::PushItemWidth( 220.0f );     // スライダーの幅を固定して、項目の名前が切れないようにする
    ImGui::SliderFloat( "動き",&moveScale,MIN_SCALE,MAX_SCALE,"%.1f 倍" );
    ImGui::SliderFloat( "アニメーション",&animScale,MIN_SCALE,MAX_SCALE,"%.1f 倍" );
    ImGui::SliderFloat( "タイプライター表示",&textScale,MIN_SCALE,MAX_SCALE,"%.1f 倍" );
    ImGui::PopItemWidth( );

    // 文字で入力された値も範囲に収める
    moveScale = ClampScale( moveScale,MIN_SCALE,MAX_SCALE );
    animScale = ClampScale( animScale,MIN_SCALE,MAX_SCALE );
    textScale = ClampScale( textScale,MIN_SCALE,MAX_SCALE );

    if(ImGui::Button( "すべて 1.0 倍に戻す" ))
    {
        moveScale = animScale = textScale = 1.0f;
        saved = false;
    }
    ImGui::SameLine( );
    if(ImGui::Button( "保存" ))
    {
        saved = SaveSpeedSettings( );
    }
    if(saved)
    {
        ImGui::Text( "save/speed_settings.txt に保存しました" );
    }

    ImGui::End( );
}
