#pragma once
#include "C_ScreenTransition.h"
#include "SimpleMath.h"
#include <string>
#include <vector>

class C_TextRenderer;
class Texture2D;

// ================================================================================================================
// C_StageResult
// ゴールしたときに、ゲームの画面の上に出すリザルト
//
// 流れ
// ｜1. ゴールへズーム   … ゲームの画面のまま、ゴールのキーへカメラが寄っていく
// ｜2. リザルトを出す   … 寄った画面の上に「Clear!!」・星の数・クリアタイム・星の条件を出す
// ｜3. 暗くする         … 決めた時間がたったら画面を暗くする（暗くしきったら、ゲームシーンがリザルト後の会話へ移る）
//
// オートセーブができなかった（空いているスロットが無かった）ときは、そのお知らせも出す
// ================================================================================================================
class C_StageResult
{
    public:
        // リザルトに出す内容
        struct Data
        {
            int stars = 1;              // 取った星の数（1 〜 3）
            float clearTime = 0.0f;     // クリアタイム（秒）
            int blockToggles = 0;       // ブロックを切り替えた回数
            int blockLimit = 0;         // 星の条件：ブロックの切り替えの回数
            int gimmickHits = 0;        // ギミックに引っかかった回数
            int gimmickLimit = 0;       // 星の条件：ギミックに引っかかった回数
            bool autoSaveSkipped = false;   // オートセーブができなかったか
        };

    private:
        enum class Phase
        {
            None,       // 始まっていない
            ZoomIn,     // 1. ゴールへズーム
            Show,       // 2. リザルトを出している
            FadeOut,    // 3. 暗くしている
            Done,       // 暗くしきった
        };

        Phase phase = Phase::None;
        float timer = 0.0f;         // 今の段階が始まってからの時間（秒。実際の時間）

        DirectX::SimpleMath::Vector3 goalPos;
        DirectX::SimpleMath::Vector3 cameraOffset = {0,0,0};
        float cameraZoom = 1.0f;

        C_ScreenTransition fade;
        Texture2D * whiteTex = nullptr;     // 後ろの帯
        Texture2D * clearTex = nullptr;     // 「Clear!!」
        std::vector<C_TextRenderer *> texts;    // 星・クリアタイム・条件・お知らせ
        C_TextRenderer * starText = nullptr;    // 星（ポップアップさせる）
        DirectX::SimpleMath::Vector3 starBaseScale = {1,1,1};

        C_TextRenderer * MakeText( int fontSize,const std::string & s,float y,float r,float g,float b );

    public:
        void Init( );
        void Uninit( );

        void Start( const DirectX::SimpleMath::Vector3 & goal,const Data & data );     // ゴールした瞬間に呼ぶ
        void Update( );

        void ApplyCamera( ) const;      // ゲームの画面を描く前に呼ぶ（ゴールへのズーム）
        void DrawScreen( );             // カメラを戻してから描く（リザルトの表示と、暗くするトランジション）

        bool IsActive( ) const { return phase != Phase::None; }     // リザルトの途中か（ゴールしたあとか）
        bool IsFinished( ) const { return phase == Phase::Done; }   // 暗くしきったか
};
