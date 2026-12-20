#pragma once
#include "C_StageDataTypes.h"
#include <vector>

class Scene;
class C_Key;
class C_Dust;
class Texture2D;

// ================================================================================================================
// C_StageBoard
// ゲームシーンのキーボードの盤面
//
// 担当すること
// ｜キーを並べる（QWERTY の 3 段。並びはコードで決めている）
// ｜隣り合うキーのつながり（左右・斜め上下）を、座標から求める
// ｜ステージのギミックを置く（ブロック・ほこり・故障・チップ）
// ｜文字からキーを探す
//
// 担当しないこと
// ｜キーの上をプレイヤーが動くルール（C_KeyManager）
// ｜キー・ほこり・チップのオブジェクトの更新と描画（シーンのオブジェクトとして、シーンが行う）
// ================================================================================================================
class C_StageBoard
{
    private:
        std::vector<C_Key *> keys;          // 盤面のキー（オブジェクトそのものはシーンが持つ）
        std::vector<C_Dust *> dusts;        // ほこりの見た目（オブジェクトそのものはシーンが持つ）

        Texture2D * keyboardTex = nullptr;  // キーボードのシート
        Texture2D * dustTex = nullptr;      // ほこり
        Texture2D * chipTex = nullptr;      // チップ

        void CreateKeys( Scene & scene );   // キーを並べる
        void ConnectKeys( );                // 隣り合うキーのつながりを求める

    public:
        // 盤面を作る（キーを並べ、ステージのギミックを置く）
        void Build( Scene & scene,
                    const std::vector<char> & blockedKeys,
                    const std::vector<DustLink> & dustLinks,
                    const std::vector<char> & brokenKeys,
                    const std::vector<char> & chipKeys );
        void Uninit( );     // 画像を解放する（オブジェクトはシーンが解放する）

        C_Key * FindKey( char c ) const;    // 文字からキーを探す（無ければ nullptr）

        const std::vector<C_Key *> & GetKeys( ) const { return keys; }
        const std::vector<C_Dust *> & GetDusts( ) const { return dusts; }
};
