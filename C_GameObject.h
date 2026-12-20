#pragma once
#include "SimpleMath.h"
#include "Shader.h"
#include "Texture2D.h"
#include <Windows.h>
#include <string>

// ================================================================================
// やること
// ================================================================================

// =============================================================================
// C_GameObject
// ゲーム内に存在するすべてのオブジェクトの「共通の親クラス」
// ・位置、回転、スケールを持つ
// ・Update / Draw / Uninit のライフサイクルを持つ
// ・描画は Texture2D (Renderer) に委譲する
// ・自分自身は描画ロジックを持たない(責務分離)
// =============================================================================

// GameObject は存在と更新だけを担当
// Draw は Renderer に丸投げし、 Uninit で Renderer を破棄

class Scene;
class C_UVAnimator;

// オブジェクトクラス
class C_GameObject
{
    public:
    Scene * scene = nullptr;
    std::string saveID;             // セーブ用の識別名

    DirectX::SimpleMath::Vector3 initialPos = {0,0,0};
    DirectX::SimpleMath::Vector3 initialScale = {1,1,1};
    DirectX::SimpleMath::Color initialColor = {1,1,1,1};

    DirectX::SimpleMath::Vector3 pos = {0,0,0};         // Transform(位置・回転・スケール)
    DirectX::SimpleMath::Vector3 rot = {0,0,0};         // GameObject が持つべき最低限の情報
    DirectX::SimpleMath::Vector3 scale = {100,100,1};
    DirectX::SimpleMath::Color color = {1,1,1,1};

    DirectX::SimpleMath::Vector3 size;

    float radius    = 1;            // 当たり判定の半径
    bool isDeadFlg  = false;        // 削除フラグ
    bool hidden     = false;        // true なら描かない（下の Draw を使うオブジェクトだけ。Draw を書き換えているクラスは各自で判断する）

    Texture2D * renderer    = nullptr;      // GameObject = 位置、Renderer = 描画
    C_UVAnimator * animator = nullptr;      // アニメーション管理クラス


        virtual ~C_GameObject()
        {
            Uninit();
        }

        virtual void Init(){};          // 生成直後に呼ばれる初期化処理         子クラスが override して使う
        virtual void Update(){};        // 位置の変更や入力処理
        virtual void Draw()             // 描画処理     Renderer(Texture2D)に描画を委譲する
        {
            if(renderer && !hidden)
            {
                renderer->Draw(pos,rot,scale,color);
            }
        }

        virtual void Uninit()               // Renderer の GPU リソースを開放、 delete する
        {
            if(renderer)
            {
                renderer = nullptr;
            }
        }

        virtual DirectX::SimpleMath::Vector3 GetPosition(){ return pos; }
        virtual DirectX::SimpleMath::Vector3 GetScale(){ return scale; }

        virtual void OnCollision(C_GameObject * other){ return; }

        // 二つの円が重なっているかどうか調べる
        bool Collides(const C_GameObject * other)const
        {
            // 二つのオブジェクトの中心座標の差分を求める
            float dx = pos.x - other->pos.x;
            float dy = pos.y - other->pos.y;

            // 距離の二乗を計算
            float distSq = dx * dx + dy * dy;

            // 二つの円の半径を足した値
            float radiusSum = radius + other->radius;

            // 距離の二乗 <= 半径の合計の二乗なら衝突している
            return distSq <= radiusSum * radiusSum;
        }

        // スクリーン上の矩形を取得
        // posを左上、scaleを幅高さとして扱う
        virtual RECT GetScreenRect( )const
        {
            RECT rect;
            rect.left = static_cast<LONG>(pos.x-scale.x/2);
            rect.top = static_cast<LONG>(pos.y-scale.y/2);
            rect.right = static_cast<LONG>(pos.x + scale.x/2);
            rect.bottom = static_cast<LONG>(pos.y + scale.y/2);
            return rect;
        }

        struct WorldRect
        {
            float left;
            float top;
            float right;
            float bottom;
        };

        // クリック判定￥当たり判定用のワールド空間短形を返す
        virtual WorldRect GetScreenRect( )
        {
            WorldRect rect;
            rect.left = pos.x - scale.x / 2;
            rect.top = pos.y + scale.y / 2;
            rect.right = pos.x + scale.x / 2;
            rect.bottom = pos.y - scale.y / 2;
            return rect;
        }

        virtual C_UVAnimator * GetAnimator( )const { return animator; }
        void SetAnimator( C_UVAnimator * _animator )
        {
            animator = _animator;
        }

        // 現在のpos/scaleを初期値として記録する。Init直後に呼ぶもの
        void SaveAsInitial( )
        {
            initialPos = pos;
            initialScale = scale;
            initialColor = color;
        }

        void ResetToInitial( )
        {
            pos = initialPos;
            scale = initialScale;
            color = initialColor;
        }
};