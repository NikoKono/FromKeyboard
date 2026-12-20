#pragma once                    // このヘッダーを 1 回だけ読み込む
#include "C_SaveSlotData.h"     // セーブデータ 1 つ分の中身（進み具合・プレイ時間など）
#include <string>               // std::string

// ================================================================================================================
// C_SaveSelection
// セーブデータ選択画面の「選択状態」と「選び方のルール」だけを持つ
//
// 担当すること
// ｜3 つのスロットのうち、どれにデータがあるか（データがあるスロットだけ選べる）
// ｜最初にどのスロットにカーソルを合わせるか（ChooseInitial）
// ｜上下で選ぶときのルール（空のスロットは飛ばし、一番下の次は一番上へ＝循環）
//
// 担当しないこと
// ｜ファイルの読み込み（Setup に読み込んだ結果を渡す。読み込むのは C_TitleScene が C_SaveRepository で行う）
// ｜キー入力・描画・音
//
// 最初に選ぶスロットのルール
// ｜データが 0 個 … 選択なし
// ｜データが 1 個 … そのスロット
// ｜データが複数 … 最後にセーブしたスロット（save_meta.txt の LastSlot）
// 　　　　　　　　 ただし、そのスロットと進み具合がまったく同じスロットがほかにもあれば、その中でプレイ時間が一番長いもの
// 　　　　　　　　 （何も進めずに 2 か所へセーブした場合に、より長く遊んだほうを選ぶため）
// 　　　　　　　　 最後にセーブしたスロットが分からない・空のときは、進み具合が一番先のもの（同じならプレイ時間が長いもの）
// ================================================================================================================
class C_SaveSelection
{
    public:
        static constexpr int SLOT_COUNT = 3;    // スロットの数（constexpr：コンパイルのときに決まる定数）

        // スロット 1 つ分
        struct Slot
        {
            bool used = false;      // データがあるか（無ければ選べない）
            C_SaveSlotData data;    // データの中身
        };

    private:
        Slot slots[SLOT_COUNT];     // 3 つのスロット（配列の番号は 0 から。スロット番号は 1 から）
        int selected = 0;           // 選んでいるスロット（1 〜 3。選べるものが無ければ 0）

    public:
        // スロットの中身を受け取り、最初に選ぶスロットを決める（lastSlot は最後にセーブしたスロット。無ければ 0）
        void Setup( const Slot newSlots[SLOT_COUNT],int lastSlot );

        bool MovePrev( );       // 1 つ上の、データがあるスロットへ（循環）。動いたら true
        bool MoveNext( );       // 1 つ下の、データがあるスロットへ（循環）。動いたら true

        int GetSelectedSlot( )const{ return selected; }                     // 選んでいるスロット（1 〜 3。無ければ 0）
        bool HasAny( )const{ return selected != 0; }                        // 選べるスロットがあるか
        const Slot & GetSlot( int slot )const{ return slots[slot - 1]; }    // slot は 1 〜 3

        // 最初に選ぶスロット（ルールは上の説明のとおり）
        static int ChooseInitial( const Slot slots[SLOT_COUNT],int lastSlot );
};

// プレイ時間を「時:分:秒」（00:00:00）の文字にする。1 秒未満は切り捨てる
std::string FormatPlayTime( double seconds );
