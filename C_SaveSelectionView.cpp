#include "C_SaveSelectionView.h"    // このファイルで中身を書くクラスの宣言
#include "C_SaveRepository.h"       // ステージ番号を「2-3」のような文字にする（StageToLabel）
#include "C_TextRenderer.h"         // 文字を画像にして描くクラス
#include "Texture2D.h"              // 画像

#include <algorithm>    // std::min

using namespace DirectX::SimpleMath;    // Vector3・Color を、前に DirectX::SimpleMath:: を付けずに書けるようにする

// 無名の namespace：このファイルの中だけで使う定数（ほかのファイルからは見えない）
namespace
{
    // ---------- 配置（基準解像度 1280 × 720、画面の中心が 0, 0） ----------
    const float PANEL_W = 1060.0f;          // セーブデータの枠の幅
    const float PANEL_H = 196.0f;           // セーブデータの枠の高さ
    const float PANEL_GAP = 16.0f;          // 枠と枠の間
    const float LEFT_BOX_W = 440.0f;        // 左の箱（プレイヤー）の幅
    const float RIGHT_COL_W = 500.0f;       // 右の列の幅
    const float ROW_H = 38.0f;              // 右の列の 1 行の高さ
    const float ICON_SIZE = 26.0f;          // アイテム・仲間のアイコンの大きさ
    const float ICON_GAP = 8.0f;            // アイコンどうしの間

    // 奥行き（小さいほど手前。タイトルのオブジェクトは z = 10）
    const float Z_PANEL = 6.0f;     // 枠の塗りと枠線
    const float Z_INNER = 5.0f;     // 枠の中の箱・タブの下地・プレイヤー
    const float Z_TEXT = 4.0f;      // 文字

    const Color COLOR_LINE( 1.0f,1.0f,1.0f,1.0f );          // 枠線
    const Color COLOR_FILL( 0.0f,0.0f,0.0f,0.85f );         // 枠の中の塗り
    const Color COLOR_SELECT( 1.0f,0.85f,0.3f,1.0f );       // 選んでいる枠の線
    const Color COLOR_ITEM( 1.0f,0.8f,0.25f,1.0f );         // アイテムのアイコン（仮の四角）

    // 文字の画像は上側に余白があり、そのまま枠の中心に置くと少し上に見えるので、そのぶん下げて置く
    const float TEXT_DROP = 6.0f;
}

// ================================================================================================================
// スロットの枠の中心の y を返す（index は 0 〜 2。0 が一番上）
// 3 枚と間の高さの半分を一番上の端とし、そこから 1 枚ずつ下へずらす
// ================================================================================================================
float C_SaveSelectionView::GetSlotCenterY( int index )
{
    const float top = (PANEL_H * SLOT_COUNT + PANEL_GAP * (SLOT_COUNT - 1)) * 0.5f;     // 一番上の枠の上端（全体の高さの半分）
    return top - PANEL_H * 0.5f - index * (PANEL_H + PANEL_GAP);                        // 上端から枠の高さの半分だけ下が 1 枚目の中心。そこから（枠 + 間）ずつ下へ
}

// ================================================================================================================
// 白い文字の部品を作る（解放は Uninit で行う）
// ================================================================================================================
C_TextRenderer * C_SaveSelectionView::MakeText( int fontSize )
{
    C_TextRenderer * text = new C_TextRenderer( );      // 文字の部品を作る
    text->Init( );                                      // 初期化
    text->SetFontSize( fontSize );                      // 文字の大きさ（次の SetText から使われる）
    text->SetFontColor( 1.0f,1.0f,1.0f );               // 白（同上）
    return text;                                        // 作った部品を返す
}

// ================================================================================================================
// 文字を作り直し、左端が left の位置に来るように置く
// ================================================================================================================
void C_SaveSelectionView::SetTextLeft( C_TextRenderer * text,const std::string & s,float left,float y,float z )
{
    text->SetText( s );                                             // 文字の画像を作る（scale が文字の大きさになる）
    text->pos = {left + text->scale.x * 0.5f,y - TEXT_DROP,z};      // 文字の画像は中心が pos なので、幅の半分ずらして左端をそろえる
}

// ================================================================================================================
// 画像と文字の部品を用意する
// （SetDepthOffset はこれより前に呼ぶ。確認の文字の z を、ここで zOffset から決めるため）
// ================================================================================================================
void C_SaveSelectionView::Init( )
{
    whiteTex = new Texture2D( );                                    // 白い画像を作る
    whiteTex->SetTexture( "assets/texture/Common/White.png" );      // 読み込むファイル
    whiteTex->Init( );                                              // 読み込む

    playerTex = new Texture2D( );                           // プレイヤーの画像を作る
    playerTex->SetTexture( "assets/texture/Slime.png" );    // 仮のスライムの画像
    playerTex->Init( );                                     // 読み込む
    friendTex = playerTex;                                  // 仲間のアイコンが用意できるまでは、同じ画像を使う

    // スロットごとの文字を作る
    for(auto & t : texts)
    {
        t.tab = MakeText( 30 );         // データN
        t.stage = MakeText( 28 );       // ステージ
        t.items = MakeText( 28 );       // アイテム
        t.friends = MakeText( 28 );     // 仲間
        t.playTime = MakeText( 28 );    // プレイ時間
        t.empty = MakeText( 34 );       // データなし
    }
    guide = MakeText( 24 );                                                         // 操作の説明
    SetGuide( "上下キー：選ぶ　Enter：このデータで遊ぶ　Backspace：もどる" );       // セーブデータ選択の説明（セーブ画面では SetGuide で変える）

    playingTag = MakeText( 26 );                    // プレイ中の印
    playingTag->SetFontColor( 1.0f,0.85f,0.3f );    // 黄色
    playingTag->SetText( "プレイ中" );              // 文字の画像を作る

    confirmText = MakeText( 32 );                                               // 上書きの確認
    confirmText->SetText( "セーブデータを上書きしますか？" );                   // 文字の画像を作る
    confirmText->pos = {0.0f,40.0f - TEXT_DROP,(Z_TEXT + zOffset) - 2.0f};      // 確認の箱の上のほう（ほかの文字より手前）
    yesText = MakeText( 32 );                                                   // はい
    yesText->SetText( "はい" );                                                 // 文字の画像を作る
    yesText->pos = {-110.0f,-40.0f - TEXT_DROP,(Z_TEXT + zOffset) - 2.0f};      // 確認の箱の左下
    noText = MakeText( 32 );                                                    // いいえ
    noText->SetText( "いいえ" );                                                // 文字の画像を作る
    noText->pos = {110.0f,-40.0f - TEXT_DROP,(Z_TEXT + zOffset) - 2.0f};        // 確認の箱の右下
}

// ================================================================================================================
// 画面の下の説明を変える（「セーブしました」などのお知らせにも使う）
// ================================================================================================================
void C_SaveSelectionView::SetGuide( const std::string & text )
{
    guide->SetText( text );                             // 文字の画像を作り直す
    guide->pos = {0.0f,-345.0f,(Z_TEXT + zOffset)};     // 画面の下のまん中
}

// ================================================================================================================
// 「セーブデータを上書きしますか？」と はい / いいえ を重ねて描く（セーブ画面用）
// yesSelected：「はい」を選んでいるか
// ================================================================================================================
void C_SaveSelectionView::DrawConfirm( bool yesSelected )
{
    // 後ろを少し暗くしてから、まん中に確認の箱を出す（ほかの枠より手前の z に描く）
    const float z = (Z_TEXT + zOffset) - 1.0f;                          // 文字より 1 手前
    DrawRect( {0.0f,0.0f,z},1280.0f,720.0f,{0,0,0,0.45f} );             // 画面全体を少し暗くする
    DrawRect( {0.0f,0.0f,z - 0.1f},560.0f,220.0f,{0,0,0,0.95f} );       // 確認の箱の塗り
    DrawFrame( {0.0f,0.0f,z - 0.2f},560.0f,220.0f,4.0f,COLOR_LINE );    // 確認の箱の枠線

    confirmText->Draw( );       // 「上書きしますか？」

    // 選んでいる方を黄色の枠で囲む
    C_TextRenderer * chosen = yesSelected ? yesText : noText;                                                           // 選んでいる方の文字
    DrawFrame( {chosen->pos.x,chosen->pos.y + TEXT_DROP,(Z_TEXT + zOffset) - 2.1f},150.0f,54.0f,4.0f,COLOR_SELECT );    // 文字を下げた分だけ戻した位置を中心に囲む
    yesText->color = {1,1,1,yesSelected ? 1.0f : 0.5f};                                                                 // 選んでいれば濃く、そうでなければ薄く
    noText->color = {1,1,1,yesSelected ? 0.5f : 1.0f};                                                                  // 同上
    yesText->Draw( );                                                                                                   // はい
    noText->Draw( );                                                                                                    // いいえ
}

// ================================================================================================================
// 画像と文字の部品を解放する
// ================================================================================================================
void C_SaveSelectionView::Uninit( )
{
    // release：文字の部品を 1 つ解放する関数（ラムダ式。*& なので、呼んだ側の変数も nullptr になる）
    auto release = [](C_TextRenderer *& t)
    {
        // 部品があれば
        if(t != nullptr)
        {
            t->Uninit( );       // 文字の画像を解放する
            delete t;           // 部品を解放する
            t = nullptr;        // 2 回解放しないように
        }
    };
    // スロットごとの文字を解放する
    for(auto & t : texts)
    {
        release( t.tab );           // データN
        release( t.stage );         // ステージ
        release( t.items );         // アイテム
        release( t.friends );       // 仲間
        release( t.playTime );      // プレイ時間
        release( t.empty );         // データなし
    }
    release( guide );           // 操作の説明
    release( playingTag );      // プレイ中の印
    release( confirmText );     // 上書きの確認
    release( yesText );         // はい
    release( noText );          // いいえ

    // 画像を 1 つずつ（** ：画像を指す変数そのものを指す。解放したあと nullptr にするため）
    for(Texture2D ** tex : {&whiteTex,&playerTex})
    {
        // 画像があれば
        if(*tex != nullptr)
        {
            (*tex)->Uninit( );      // GPU のデータを解放する
            delete *tex;            // 画像のオブジェクトを解放する
            *tex = nullptr;         // 2 回解放しないように
        }
    }
    friendTex = nullptr;    // playerTex と同じ画像なので、解放せずに外すだけ
}

// ================================================================================================================
// 表示する中身を作り直す（セーブデータ選択画面に入るたびに呼ぶ）
// スロットごとに、タブ・ステージ・アイテム・仲間・プレイ時間の文字を作って置き、アイコンの数を決める
// ================================================================================================================
void C_SaveSelectionView::SetSlots( const C_SaveSelection & selection )
{
    const float rightLeft = PANEL_W * 0.5f - 30.0f - RIGHT_COL_W;       // 右の列の左端
    const float tabLeft = -PANEL_W * 0.5f + 40.0f;                      // タブの左端（枠の左端から 40 右）

    // スロットを 1 つずつ
    for(int i = 0; i < SLOT_COUNT; i++)
    {
        const C_SaveSelection::Slot & slot = selection.GetSlot( i + 1 );    // このスロットの中身（スロット番号は 1 から）
        const float cy = GetSlotCenterY( i );                               // このスロットの枠の中心の y
        SlotTexts & t = texts[i];                                           // このスロットの文字

        used[i] = slot.used;                                                                                        // データがあるか
        SetTextLeft( t.tab,"データ" + std::to_string( i + 1 ),tabLeft,cy + PANEL_H * 0.5f,(Z_TEXT + zOffset) );     // 「データN」を枠の上端に置く

        // データが無ければ
        if(!slot.used)
        {
            t.empty->SetText( "データなし" );                                   // 文字の画像を作る
            t.empty->pos = {0.0f,cy - 10.0f - TEXT_DROP,(Z_TEXT + zOffset)};    // 枠のまん中あたり
            itemCount[i] = 0;                                                   // アイコンは並べない
            friendCount[i] = 0;                                                 // 同上
            continue;                                                           // 次のスロットへ
        }

        const C_SaveSlotData & d = slot.data;                                                                                                                                   // データの中身
        const float rowTop = cy + PANEL_H * 0.5f - 40.0f;                                                                                                                       // 1 行目（タブの下から始め、4 行が枠の中に収まるように）
        SetTextLeft( t.stage,"ステージ：" + C_SaveRepository::StageToLabel( d.GetUnlockedMax( C_SaveSlotData::STAGE_COUNT ) ),rightLeft + 14.0f,rowTop,(Z_TEXT + zOffset) );    // 1 行目：遊べる一番先のステージ
        SetTextLeft( t.items,"アイテム：",rightLeft + 14.0f,rowTop - (ROW_H + 4.0f),(Z_TEXT + zOffset) );                                                                       // 2 行目（アイコンは Draw で並べる）
        SetTextLeft( t.friends,"仲間：",rightLeft + 14.0f,rowTop - (ROW_H + 4.0f) * 2.0f,(Z_TEXT + zOffset) );                                                                  // 3 行目（同上）
        SetTextLeft( t.playTime,"プレイ時間：" + FormatPlayTime( d.playTimeSeconds ),rightLeft + 14.0f,rowTop - (ROW_H + 4.0f) * 3.0f,(Z_TEXT + zOffset) );                     // 4 行目

        itemCount[i] = std::min( static_cast<int>(d.items.size( )),C_SaveSlotData::MAX_ITEMS );         // 持っているアイテムの数（多くても MAX_ITEMS 個まで）
        friendCount[i] = std::min( static_cast<int>(d.friends.size( )),C_SaveSlotData::MAX_ITEMS );     // 仲間の数（同上）
    }
}

// ================================================================================================================
// 塗りつぶした四角を描く（白い画像に色を付けて、大きさを変えて描く）
// ================================================================================================================
void C_SaveSelectionView::DrawRect( const Vector3 & center,float w,float h,const Color & color )
{
    whiteTex->SetUV( 0.0f,0.0f,1.0f,1.0f );                 // 画像全体を使う
    whiteTex->Draw( center,{0,0,0},{w,h,1.0f},color );      // 中心・回転なし・幅と高さ・色
}

// ================================================================================================================
// 四角の枠線を描く（上・下・左・右の細長い四角を 4 本描く）
// thickness：線の太さ
// ================================================================================================================
void C_SaveSelectionView::DrawFrame( const Vector3 & center,float w,float h,float thickness,const Color & color )
{
    const float hw = w * 0.5f;                                                              // 幅の半分
    const float hh = h * 0.5f;                                                              // 高さの半分
    DrawRect( {center.x,center.y + hh - thickness * 0.5f,center.z},w,thickness,color );     // 上
    DrawRect( {center.x,center.y - hh + thickness * 0.5f,center.z},w,thickness,color );     // 下
    DrawRect( {center.x - hw + thickness * 0.5f,center.y,center.z},thickness,h,color );     // 左
    DrawRect( {center.x + hw - thickness * 0.5f,center.y,center.z},thickness,h,color );     // 右
}

// ================================================================================================================
// アイコンを count 個、1 つのまとまりとして centerX を中心に並べる
// （1 個なら中央、2 個なら 1 つ目が少し左・2 つ目が少し右……とまとまりごと中央ぞろえになる）
// square：true なら画像の代わりに色の付いた四角を描く（アイテムのアイコンが用意できるまで）
// ================================================================================================================
void C_SaveSelectionView::DrawIconRow( Texture2D * icon,int count,float centerX,float y,float z,float alpha,bool square )
{
    // 並べるものが無ければ
    if(count <= 0)
    {
        return;     // 何もしない
    }
    const float groupW = count * ICON_SIZE + (count - 1) * ICON_GAP;    // まとまり全体の幅（アイコンの幅 × 数 + 間 × (数 - 1)）
    float x = centerX - groupW * 0.5f + ICON_SIZE * 0.5f;               // 1 つ目の中心（まとまりの左端から、アイコンの幅の半分だけ右）
    // アイコンを 1 つずつ
    for(int n = 0; n < count; n++)
    {
        // 四角で描くなら
        if(square)
        {
            // アイテムのアイコンが用意できるまでの仮の見た目（色の付いた四角）
            DrawRect( {x,y,z},ICON_SIZE,ICON_SIZE,{COLOR_ITEM.x,COLOR_ITEM.y,COLOR_ITEM.z,alpha} );
        }
        // 画像で描くなら
        else
        {
            icon->SetUV( 0.0f,0.0f,1.0f,1.0f );                                         // 画像全体を使う
            icon->Draw( {x,y,z},{0,0,0},{ICON_SIZE,ICON_SIZE,1.0f},{1,1,1,alpha} );     // アイコンを描く
        }
        x += ICON_SIZE + ICON_GAP;      // 次のアイコンの中心へ
    }
}

// ================================================================================================================
// 描く（selectedSlot は 1 〜 3。0 なら選択なし）
// スロットごとに：枠 → タブ → （プレイ中の印）→ データなし か プレイヤー・4 行の情報・アイコン。最後に操作の説明
// ================================================================================================================
void C_SaveSelectionView::Draw( int selectedSlot )
{
    const float rightCenterX = PANEL_W * 0.5f - 30.0f - RIGHT_COL_W * 0.5f;     // 右の列の中心の x
    const float leftCenterX = -PANEL_W * 0.5f + 30.0f + LEFT_BOX_W * 0.5f;      // 左の箱の中心の x
    const float labelW = 150.0f;                                                // 「アイテム：」などの文字の幅のぶん
    const float iconCenterX = rightCenterX + labelW * 0.5f;                     // アイコンを並べる場所の中心

    // スロットを 1 つずつ
    for(int i = 0; i < SLOT_COUNT; i++)
    {
        const bool isSelected = (selectedSlot == i + 1);                        // 選んでいるスロットか
        const float alpha = isSelected ? 1.0f : 0.45f;                          // 選んでいない枠・空の枠は暗く
        const float cy = GetSlotCenterY( i );                                   // 枠の中心の y
        const Color line = isSelected ? COLOR_SELECT : Color( 1,1,1,alpha );    // 枠線の色（選んでいれば黄色）
        SlotTexts & t = texts[i];                                               // このスロットの文字

        // ---------- セーブデータの枠と選択枠 ----------
        DrawRect( {0.0f,cy,(Z_PANEL + zOffset)},PANEL_W,PANEL_H,COLOR_FILL );                               // 枠の中の塗り
        DrawFrame( {0.0f,cy,(Z_PANEL + zOffset) - 0.1f},PANEL_W,PANEL_H,isSelected ? 6.0f : 4.0f,line );    // 枠線（選んでいれば太く）

        // ---------- データN のタブ ----------
        const float tabW = t.tab->scale.x + 16.0f;                                                  // タブの幅（文字の幅 + 左右の余白）
        const Vector3 tabCenter( t.tab->pos.x,t.tab->pos.y + TEXT_DROP,(Z_INNER + zOffset) );       // タブの中心（文字を下げた分だけ戻す）
        // 文字の画像の余白が枠線に重ならないよう、塗り → 文字 → 枠線 の順に描く
        DrawRect( tabCenter,tabW,44.0f,{0,0,0,1} );
        t.tab->color = {1,1,1,alpha};                                                               // 文字の濃さ
        t.tab->Draw( );                                                                             // 「データN」
        DrawFrame( {tabCenter.x,tabCenter.y,(Z_TEXT + zOffset) - 0.1f},tabW,44.0f,3.0f,line );      // タブの枠線

        // 今遊んでいるデータ（セーブ画面）には「プレイ中」の印を、タブの右に付ける
        if(playingSlot == i + 1)
        {
            // タブと同じように黒い下地を敷いてから、黄色の文字を描く（枠の線に重なっても読めるように）
            const float tagW = playingTag->scale.x;                                                                                                     // 印の幅
            const Vector3 tagCenter( tabCenter.x + tabW * 0.5f + 14.0f + tagW * 0.5f,tabCenter.y,(Z_INNER + zOffset) );                                 // タブの右端から 14 右に、印の左端を置く
            DrawRect( tagCenter,tagW,40.0f,{0,0,0,1} );                                                                                                 // 黒い下地
            playingTag->pos = {tagCenter.x,tagCenter.y - TEXT_DROP,(Z_TEXT + zOffset)};                                                                 // 文字の位置
            playingTag->color = {1,1,1,alpha};                                                                                                          // 文字の濃さ
            playingTag->Draw( );                                                                                                                        // 「プレイ中」
            DrawFrame( {tagCenter.x,tagCenter.y,(Z_TEXT + zOffset) - 0.1f},tagW,40.0f,2.0f,{COLOR_SELECT.x,COLOR_SELECT.y,COLOR_SELECT.z,alpha} );      // 黄色の枠線
        }

        // データが無ければ
        if(!used[i])
        {
            t.empty->color = {1,1,1,alpha};     // 文字の濃さ
            t.empty->Draw( );                   // 「データなし」
            continue;                           // 次のスロットへ
        }

        // ---------- 左：プレイヤー ----------
        DrawFrame( {leftCenterX,cy - 12.0f,(Z_INNER + zOffset)},LEFT_BOX_W,PANEL_H - 60.0f,3.0f,{1,1,1,alpha} );                // 左の箱の枠線
        playerTex->SetUV( 0.0f,0.0f,1.0f,1.0f );                                                                                // 画像全体を使う
        playerTex->Draw( {leftCenterX,cy - 12.0f,(Z_INNER + zOffset) - 0.1f},{0,0,0},{110.0f,110.0f,1.0f},{1,1,1,alpha} );      // 箱のまん中にプレイヤーを描く

        // ---------- 右：ステージ・アイテム・仲間・プレイ時間 ----------
        for(C_TextRenderer * row : {t.stage,t.items,t.friends,t.playTime})
        {
            // 文字 → 枠線 の順（文字の画像の余白で枠線が欠けないように、枠線を手前に描く）
            row->color = {1,1,1,alpha};
            row->Draw( );                                                                                                           // 文字
            DrawFrame( {rightCenterX,row->pos.y + TEXT_DROP,(Z_TEXT + zOffset) - 0.1f},RIGHT_COL_W,ROW_H,2.0f,{1,1,1,alpha} );      // 行の枠線
        }
        DrawIconRow( nullptr,itemCount[i],iconCenterX,t.items->pos.y + TEXT_DROP,(Z_TEXT + zOffset),alpha,true );           // アイテム（仮の四角）
        DrawIconRow( friendTex,friendCount[i],iconCenterX,t.friends->pos.y + TEXT_DROP,(Z_TEXT + zOffset),alpha,false );    // 仲間（画像）
    }

    guide->Draw( );     // 操作の説明
}
