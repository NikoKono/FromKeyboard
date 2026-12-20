#include "C_StageBoard.h"
#include "Scene.h"
#include "C_Key.h"
#include "C_Dust.h"
#include "C_Chip.h"
#include "Texture2D.h"

#include <cmath>
#include <string>

namespace
{
    const char * KEY_CHARS = "QWERTYUIOP`ASDFGHJKL+*ZXCVBNM<>?_";     // 並べるキー（1 段目 11 個・2 段目 11 個・3 段目 11 個）
    const float SHEET_COLUMNS = 11.0f;      // キーボードのシートの横の分割数
    const float SHEET_ROWS = 3.0f;          // キーボードのシートの縦の分割数
    const float KEY_SPACING = 100.0f;       // キーとキーの間隔

    // 段ごとの、一番左のキーの位置（下の段ほど右に半分ずつずれる）
    struct RowStart
    {
        char firstChar;
        float x;
        float y;
    };
    const RowStart ROW_STARTS[] =
    {
        { 'Q',-500.0f,   0.0f },     // 1 段目
        { 'A',-450.0f,-100.0f },     // 2 段目
        { 'Z',-400.0f,-200.0f },     // 3 段目
    };
}

// =============================================================================================================================================
// 盤面を作る
// シーン、ブロック状態、ほこり、故障、チップの場所を読み込んで生成する
// =============================================================================================================================================
void C_StageBoard::Build( Scene & scene,
                          const std::vector<char> & blockedKeys,
                          const std::vector<DustLink> & dustLinks,
                          const std::vector<char> & brokenKeys,
                          const std::vector<char> & chipKeys )
{
    CreateKeys( scene );
    ConnectKeys( );

    // ---------- 開始時のブロック状態 ----------
    for(char c : blockedKeys)
    {
        if(C_Key * key = FindKey( c ))
        {
            key->GetIsBlock( ) = true;
        }
    }

    // ---------- ほこり（2 つのキーの間を両方向とも塞ぎ、間に見た目を置く） ----------
    dustTex = new Texture2D( );
    dustTex->SetTexture( "assets/texture/Game/Dust.png" );
    dustTex->Init( );

    for(const auto & link : dustLinks)
    {
        C_Key * fromKey = FindKey( link.from );
        C_Key * toKey = FindKey( link.to );
        if(fromKey == nullptr || toKey == nullptr)
        {
            continue;
        }

        fromKey->SetDustyTo( toKey,true );
        toKey->SetDustyTo( fromKey,true );

        C_Dust * dust = scene.AddObject<C_Dust>( );
        dust->SetTex( dustTex );
        dust->pos = {
            (fromKey->pos.x + toKey->pos.x) / 2.0f,
            (fromKey->pos.y + toKey->pos.y) / 2.0f,
            fromKey->pos.z - 0.1f
        };

        // 横のつながりなら、ほこりを 90 度回して縦向きに置く
        bool isHorizontal = (fromKey->right == toKey) || (fromKey->left == toKey);
        if(isHorizontal)
        {
            dust->rot = {0,0,1.57079632679f};
        }

        dust->Init( );
        dusts.push_back( dust );
    }

    // ---------- 開始時の故障状態（故障キーは灰色にする） ----------
    for(char c : brokenKeys)
    {
        if(C_Key * key = FindKey( c ))
        {
            key->isBroken = true;
            key->SetColor( 0.5f,0.5f,0.5f );
        }
    }

    // ---------- チップ ----------
    chipTex = new Texture2D( );
    chipTex->Init( );
    chipTex->SetTexture( "assets/texture/Game/Chip.png" );

    for(char c : chipKeys)
    {
        C_Key * key = FindKey( c );
        if(key == nullptr)
        {
            continue;
        }

        key->hasChip = true;

        C_Chip * chip = scene.AddObject<C_Chip>( );
        chip->SetTexture( chipTex );
        chip->pos = key->pos;
        chip->Init( );

        key->chipObject = chip;
    }
}

// キーを並べる（シートの何列目・何段目を切り取るかもここで決める）
void C_StageBoard::CreateKeys( Scene & scene )
{
    keys.clear( );

    keyboardTex = new Texture2D( );
    keyboardTex->Init( );
    keyboardTex->SetTexture( "assets/texture/KeySheet.png" );

    const std::string chars = KEY_CHARS;
    int row = -1;           // 今並べている段（0 〜 2）
    int column = 0;         // その段の何個目か

    for(int i = 0; i < (int)chars.size( ); i++)
    {
        char c = chars[i];

        // 段の最初の文字が来たら、次の段に移る
        for(int r = 0; r < 3; r++)
        {
            if(c == ROW_STARTS[r].firstChar)
            {
                row = r;
                column = 0;
            }
        }
        if(row < 0)
        {
            continue;
        }

        C_Key * key = scene.AddObject<C_Key>( );
        key->keyTex = keyboardTex;
        key->keyChar = c;
        key->Init( );

        // シートの切り取り位置（u = 全体の何個目か、v = 何段目か）
        key->GetUV( ).uw = SHEET_COLUMNS;
        key->GetUV( ).vh = SHEET_ROWS;
        key->GetUV( ).u = static_cast<float>(i);
        key->GetUV( ).v = static_cast<float>(row);

        key->pos = {ROW_STARTS[row].x + column * KEY_SPACING,ROW_STARTS[row].y,0.0f};
        keys.push_back( key );

        column++;
    }
}

// =============================================================================================================================================
// 全キーの隣接関係（左右・斜め上下）を、座標をもとに一括で計算して接続する
// 初期化時に 1 回だけ実行することで、移動処理側は距離計算をせずに済むようにする
// =============================================================================================================================================
void C_StageBoard::ConnectKeys( )
{
    const float rowThreshold = 50.0f;
    const float sameLevelX = 100.0f;
    const float diagX = 50.0f;
    const float margin = 20.0f;

    for(auto key : keys)
    {
        for(auto other : keys)
        {
            if(key == other)
            {
                continue;       // 自分自身はスキップする
            }

            float dx = other->pos.x - key->pos.x;
            float dy = other->pos.y - key->pos.y;

            // 同じ段の左右
            if(fabsf( dy ) < rowThreshold)
            {
                if(fabsf( dx - sameLevelX ) < margin)       key->right = other;
                else if(fabsf( dx + sameLevelX ) < margin)  key->left = other;
            }
            // 一段下の斜め
            else if(fabsf( dy + 100.0f ) < rowThreshold)
            {
                if(fabsf( dx - diagX ) < margin)            key->downRight = other;
                else if(fabsf( dx + diagX ) < margin)       key->downLeft = other;
            }
            // 一段上の斜め
            else if(fabsf( dy - 100.0f ) < rowThreshold)
            {
                if(fabsf( dx - diagX ) < margin)            key->upRight = other;
                else if(fabsf( dx + diagX ) < margin)       key->upLeft = other;
            }
        }
    }
}

C_Key * C_StageBoard::FindKey( char c ) const
{
    for(auto k : keys)
    {
        if(k->keyChar == c)
        {
            return k;
        }
    }
    return nullptr;
}

void C_StageBoard::Uninit( )
{
    Texture2D ** textures[] = {&keyboardTex,&dustTex,&chipTex};
    for(Texture2D ** tex : textures)
    {
        if(*tex)
        {
            (*tex)->Uninit( );
            delete *tex;
            *tex = nullptr;
        }
    }
    keys.clear( );
    dusts.clear( );
}
