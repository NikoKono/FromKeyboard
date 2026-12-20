#pragma once                    // このヘッダーを 1 回だけ読み込む
#include "C_SaveSelection.h"    // セーブデータ選択の選択状態（SetSlots で中身を受け取る）
#include "SimpleMath.h"         // Vector3 / Color

class Texture2D;            // 前方宣言（ポインタで持つだけなので、中身の #include は .cpp で行う）
class C_TextRenderer;       // 同上

// ================================================================================================================
// C_SaveSelectionView
// セーブデータ選択画面の描画だけを担当する
//
// 描くもの（スロット 1 つにつき 1 枚の枠。3 枚を上から並べる）
// ｜セーブデータの枠・「データN」のタブ・選択枠（選んでいる枠は明るく、ほかは暗く）
// ｜左：プレイヤー（キャラクターの集合画像が用意できるまでは、スライムの画像）
// ｜右：ステージ（進み具合 = 遊べる一番先のステージ）・アイテム・仲間・プレイ時間（00:00:00）
// ｜アイテム・仲間のアイコンは、手に入れた分だけを 1 つのまとまりにして、行の中で中央ぞろえにする（0 〜 10 個）
// ｜データが無いスロットは「データなし」と出す
// ｜セーブ画面（Ctrl + S）でも使う：今遊んでいるデータに「プレイ中」の印を付け、上書きの確認（はい / いいえ）を重ねて出す
//
// 担当しないこと
// ｜キー入力・選択のルール（C_SaveSelection）
// ｜セーブファイルの読み込み（C_SaveRepository）
// ================================================================================================================
class C_SaveSelectionView
{
    private:
        static constexpr int SLOT_COUNT = C_SaveSelection::SLOT_COUNT;      // スロットの数（3）

        Texture2D * whiteTex = nullptr;     // 枠・四角を塗るための白い画像（色を付けて使う）
        Texture2D * playerTex = nullptr;    // プレイヤー（仮：スライム）
        Texture2D * friendTex = nullptr;    // 仲間のアイコン（仮：スライム）

        // スロットごとの文字
        struct SlotTexts
        {
            C_TextRenderer * tab = nullptr;         // データN
            C_TextRenderer * stage = nullptr;       // ステージ：2-3
            C_TextRenderer * items = nullptr;       // アイテム：
            C_TextRenderer * friends = nullptr;     // 仲間：
            C_TextRenderer * playTime = nullptr;    // プレイ時間：00:00:00
            C_TextRenderer * empty = nullptr;       // データなし
        };
        SlotTexts texts[SLOT_COUNT];            // 3 つのスロットの文字
        bool used[SLOT_COUNT] = {};             // スロットにデータがあるか（= {} で全部 false から始める）
        int itemCount[SLOT_COUNT] = {};         // アイテムのアイコンを並べる数
        int friendCount[SLOT_COUNT] = {};       // 仲間のアイコンを並べる数

        C_TextRenderer * guide = nullptr;       // 操作の説明（画面ごとに SetGuide で変える）

        float zOffset = 0.0f;       // 奥行きのずらし量（SetDepthOffset。手前にあるオブジェクトより前に出すときに使う）

        // セーブ画面用
        int playingSlot = 0;                        // 今遊んでいるデータ（「プレイ中」の印を付ける。0 なら付けない）
        C_TextRenderer * playingTag = nullptr;      // プレイ中
        C_TextRenderer * confirmText = nullptr;     // セーブデータを上書きしますか？
        C_TextRenderer * yesText = nullptr;         // はい
        C_TextRenderer * noText = nullptr;          // いいえ

        C_TextRenderer * MakeText( int fontSize );                                                              // 白い文字の部品を作る
        static void SetTextLeft( C_TextRenderer * text,const std::string & s,float left,float y,float z );      // 左端をそろえて置く

        void DrawRect( const DirectX::SimpleMath::Vector3 & center,float w,float h,const DirectX::SimpleMath::Color & color );                      // 塗りつぶした四角を描く
        void DrawFrame( const DirectX::SimpleMath::Vector3 & center,float w,float h,float thickness,const DirectX::SimpleMath::Color & color );     // 四角の枠線を描く
        void DrawIconRow( Texture2D * icon,int count,float centerX,float y,float z,float alpha,bool square );                                       // アイコンを横に並べて描く
        static float GetSlotCenterY( int index );                                                                                                   // スロットの枠の中心の y（index は 0 〜 2）

    public:
        // 奥行き（z）をずらす。小さいほど手前（カメラは z = -10、映るのは z が -9 より奥）
        // シーンのオブジェクトが z = 0 付近にあるセレクトシーンでは、-10 にして手前に出す（Init より前に呼ぶ）
        void SetDepthOffset( float offset ){ zOffset = offset; }

        void Init( );       // 画像と文字の部品を用意する
        void Uninit( );     // 画像と文字の部品を解放する

        // 表示する中身を作り直す（セーブデータ選択画面に入るたびに呼ぶ）
        void SetSlots( const C_SaveSelection & selection );

        // 描く（selectedSlot は 1 〜 3。0 なら選択なし）
        void Draw( int selectedSlot );

        // ---------- セーブ画面用 ----------
        void SetGuide( const std::string & text );                  // 画面の下の説明（「セーブしました」などのお知らせにも使う）
        void SetPlayingSlot( int slot ){ playingSlot = slot; }      // 今遊んでいるデータ（0 なら印を付けない）
        void DrawConfirm( bool yesSelected );                       // 「セーブデータを上書きしますか？」と はい / いいえ を重ねて描く
};
