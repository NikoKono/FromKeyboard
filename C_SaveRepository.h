#pragma once
#include "C_SaveSlotData.h"
#include <string>

// ================================================================================================================
// C_SaveRepository
// セーブファイルの読み書きだけをまとめた関数（状態を持たないので、クラスではなく namespace にしている）
//
// ファイル
// ｜save/save_1.txt 〜 save_3.txt … スロットごとのセーブデータ（ファイル名の番号 = スロット番号 = 画面の「データ1」など）
// ｜save/save_meta.txt         … 最後にセーブしたスロット（ゲームを終了しても残す。次に起動したとき、そのデータにカーソルを合わせる）
//
// セーブデータのファイルの書き方（空行で区切ったまとまりごとに、1 つの種類の情報を書く）
//      Clear : 1-1 1-2 1-3        … クリアしたステージ
//
//      Tutorial : 1               … セレクトの説明を見たか（1 = 見た）
//      Revealed : 1-4             … セレクトで出現の演出を見せ終えた一番先のステージ
//
//      PlayTime : 5025.40         … プレイ時間（秒）
//
//      Items : 1-5                … 手に入れた特殊なアイテム（手に入れたステージ）
//      Friends :                  … 加わった仲間
// ステージは「面-番号」で書く（1-1 〜 4-5）
//
// 担当しないこと
// ｜どのスロットに保存するかを決めること（C_SaveData）
// ｜セーブデータの選択のルール・表示
// ================================================================================================================
namespace C_SaveRepository
{
    constexpr int SLOT_COUNT = 3;           // セーブスロットの数（スロット番号は 1 〜 3）

    std::string GetSlotPath( int slot );    // スロットのファイル名

    bool IsUsed( int slot );                                    // そのスロットにセーブデータがあるか
    bool Load( int slot,C_SaveSlotData & out );                 // 読み込む（データが無ければ false）
    bool Save( int slot,const C_SaveSlotData & data );          // 書き込む（書けなければ false）
    int FindFirstEmptySlot( );                                  // 一番上の空いているスロット（全部埋まっていれば 0）

    int LoadLastSlot( );                                        // 最後にセーブしたスロット（記録が無ければ 0）
    void SaveLastSlot( int slot );

    // ステージ番号 ⇔ 「面-番号」の文字（0 ⇔ "1-1"、4 ⇔ "1-5"、5 ⇔ "2-1"）
    std::string StageToLabel( int stageNum );
    bool LabelToStage( const std::string & label,int & outStageNum );
}
