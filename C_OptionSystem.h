#pragma once
#include "C_OptionWindow.h"
#include "C_OptionFrame.h"
#include "Texture2D.h"

// ==============================================================================
// やること
// 
// キャラが喋っている場面を作ろう
// 
// オプションでもっといろんなUIを設定できるようにしよう
// ｜テキストのフォントを変える
// ｜テキストの表示の速さを変える
// ｜テキストの大きさを変える
// ==============================================================================

class C_OptionSystem
{
    private:
    C_OptionWindow * optionWin = nullptr;
    C_OptionFrame * optionFrame = nullptr;
    
    Texture2D * optionWinTex = nullptr;
    Texture2D * optionSelectTex = nullptr;
    Texture2D * gaugeTex = nullptr;         // 音量のマスを塗る画像（OptionGauge.png）

    bool isOption = false;
    bool initialized = false;

    void SavePositions( );
    void LoadPositions( );
    void DrawGauges( );                     // 今の音量のぶんだけ、マスを塗る

    public:
    void Init( );
    void Update( );
    void Draw( );
    void Uninit( );

    bool IsOpen( )const{ return  isOption; }

    void DragDebugUI( );
};

extern C_OptionSystem g_OptionSystem;