#pragma once
#include "C_InputActions.h"
#include "SimpleMath.h"

class Texture2D;
class C_TextRenderer;

// ================================================================================================================
// C_PauseMenu
// ゲーム中のポーズメニュー（左 Shift で開く）
//
// 流れ
// ｜開くと、ゲームを一時停止してメニューを出す（移動中でも開ける）
// ｜　ゲームに戻る   … メニューを閉じて、止めていた移動やアニメーションをそのまま再開する
// ｜　セレクトに戻る … 『セレクトにもどりますか？』と はい / いいえ を出す
// ｜　　　はい   … セレクトに戻る（トランジションはゲームシーンが行う）
// ｜　　　いいえ … メニューに戻る
//
// 操作
// ｜上下：選ぶ（確認では 上下左右 で はい / いいえ を切り替える）　Enter：決定
// ｜Backspace / 左 Shift：ゲームに戻る（確認を出しているときは、メニューに戻る）
//
// 担当しないこと
// ｜ゲームを止めること・シーンを切り替えること（ゲームシーンが Update の結果を見て行う）
// ================================================================================================================
class C_PauseMenu
{
    public:
        // Update の結果
        enum class Result
        {
            None,       // 何もなし（開いたまま）
            Resume,     // ゲームに戻る
            ToSelect,   // セレクトに戻る（確認で はい を選んだ）
        };

    private:
        enum class Phase
        {
            Closed,     // 閉じている
            Menu,       // ゲームに戻る / セレクトに戻る を選んでいる
            Confirm,    // セレクトにもどりますか？（はい / いいえ）
        };

        Phase phase = Phase::Closed;
        int cursor = 0;                 // 0：ゲームに戻る　1：セレクトに戻る
        bool confirmYes = false;        // 確認で「はい」を選んでいるか（開いたときは「いいえ」）

        C_InputActions input = C_InputActions::MakeMenuDefaults( );

        Texture2D * whiteTex = nullptr;         // 枠・四角を塗るための白い画像
        C_TextRenderer * titleText = nullptr;   // ポーズ
        C_TextRenderer * resumeText = nullptr;  // ゲームに戻る
        C_TextRenderer * selectText = nullptr;  // セレクトに戻る
        C_TextRenderer * confirmText = nullptr; // セレクトにもどりますか？
        C_TextRenderer * yesText = nullptr;     // はい
        C_TextRenderer * noText = nullptr;      // いいえ
        C_TextRenderer * guideText = nullptr;   // 操作の説明

        C_TextRenderer * MakeText( int fontSize,const char * text,float x,float y,float z );
        void DrawRect( const DirectX::SimpleMath::Vector3 & center,float w,float h,const DirectX::SimpleMath::Color & color );
        void DrawFrame( const DirectX::SimpleMath::Vector3 & center,float w,float h,float thickness,const DirectX::SimpleMath::Color & color );

    public:
        void Init( );
        void Uninit( );

        void Open( );
        bool IsOpen( ) const { return phase != Phase::Closed; }

        Result Update( );   // 開いているときに毎フレーム呼ぶ
        void Draw( );       // 開いているときにシーンの最後のほうで呼ぶ（ゲームの画面より手前に描く）
};
