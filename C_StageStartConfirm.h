#pragma once
#include "C_InputActions.h"
#include "SimpleMath.h"
#include <string>

class Texture2D;
class C_TextRenderer;

// ================================================================================================================
// C_StageStartConfirm
// セレクト画面で、ステージを始める前に出す確認の画面
//
// 出すもの
// ｜ステージ名（1-1 など）
// ｜そのステージの記録（一番多く取った星の数・一番短いクリアタイム。まだクリアしていなければ「記録なし」）
// ｜「このステージを始めますか？」と はい / いいえ（開いたときは「はい」を選んでおく）
//
// 操作
// ｜上下左右：はい / いいえ を切り替える　Enter：決定　Backspace：閉じる
// ================================================================================================================
class C_StageStartConfirm
{
    public:
        enum class Result
        {
            None,       // 開いたまま
            Start,      // はい：ステージを始める
            Cancel,     // いいえ・Backspace：閉じた
        };

    private:
        bool isOpen = false;
        bool yesSelected = true;
        int stageNum = 0;

        C_InputActions input = C_InputActions::MakeMenuDefaults( );

        Texture2D * whiteTex = nullptr;
        C_TextRenderer * titleText = nullptr;       // ステージ 1-1
        C_TextRenderer * recordText = nullptr;      // ベスト：★★☆　クリアタイム 00:16.89
        C_TextRenderer * questionText = nullptr;    // このステージを始めますか？
        C_TextRenderer * yesText = nullptr;         // はい
        C_TextRenderer * noText = nullptr;          // いいえ
        C_TextRenderer * guideText = nullptr;       // 操作の説明

        void DrawRect( const DirectX::SimpleMath::Vector3 & center,float w,float h,const DirectX::SimpleMath::Color & color );
        void DrawFrame( const DirectX::SimpleMath::Vector3 & center,float w,float h,float thickness,const DirectX::SimpleMath::Color & color );

    public:
        void Init( );
        void Uninit( );

        void Open( int stage );         // ステージ番号（0 = 1-1）を渡して開く
        bool IsOpen( ) const { return isOpen; }
        int GetStageNum( ) const { return stageNum; }

        Result Update( );               // 開いているときに毎フレーム呼ぶ
        void Draw( );                   // カメラを画面に固定してから呼ぶ（ほかのものより手前に出す）
};
