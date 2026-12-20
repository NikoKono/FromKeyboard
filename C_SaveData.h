#pragma once
#include "C_SaveSlotData.h"

// ================================================================================================================
// C_SaveData
// 「今遊んでいるデータ」の窓口（シーンをまたいでも消えないように static で持つ）
//
// 担当すること
// ｜今遊んでいるデータの中身（C_SaveSlotData）と、どのスロットのデータか
// ｜はじめから・スロットからの読み込み・スロットへの保存・オートセーブの保存先の決め方
// ｜プレイ時間を足していく（C_SceneManager が、タイトル以外のシーンにいる間、毎フレーム呼ぶ）
// ｜セレクト・ゲームシーンから使う、これまでどおりの関数（SetClear・IsClear・GetUnlockedMax など）
//
// 担当しないこと
// ｜ファイルの書き方・読み方（C_SaveRepository）
// ｜セーブデータ選択画面のカーソルのルール・表示
//
// オートセーブ（ステージをクリアしたとき）の保存先
// ｜つづきから・一度セーブしたデータを遊んでいる … そのスロット
// ｜はじめからで、まだどこにもセーブしていない … 一番上の空いているスロット（2 周目以降でも、前のデータは上書きしない）
// ｜空いているスロットが無い                   … 保存しない（NoEmptySlot を返す。画面で「空のセーブスロットがありません。」と出す）
// ================================================================================================================

class C_SaveData
{
    private:
        static C_SaveSlotData current;          // 今遊んでいるデータの中身
        static int currentSlot;                 // そのデータのスロット（1 〜 3。まだどこにもセーブしていなければ 0）
        static int lastPlayedStage;             // 最後に遊んだステージ（起動中だけ覚えておく。-1 ならまだ遊んでいない）
        static bool autoSaveSkipped;            // 直前のオートセーブを、空きが無くてしなかったか（画面で知らせたら消す）

    public:
        enum class AutoSaveResult
        {
            Saved,          // 保存した
            NoEmptySlot,    // 空いているスロットが無いので保存しなかった
            Failed,         // ファイルに書けなかった
        };

        // ---------- はじめから・つづきから ----------
        static void StartNewGame( );                // 空のデータで始める（どのスロットにもまだ入っていない）
        static bool LoadFromSlot( int slot );       // スロットのデータで続きから始める

        // ---------- 保存 ----------
        static bool SaveToSlot( int slot );         // そのスロットに保存し、以後はそのスロットのデータとして遊ぶ
        static AutoSaveResult AutoSave( );          // ステージクリアのときなど（保存先は上の説明のとおり）
        static bool ConsumeAutoSaveSkipped( );      // 空きが無くてオートセーブしなかったか（1 回読んだら消える）

        static int GetCurrentSlot( ){ return currentSlot; }
        static const C_SaveSlotData & GetCurrent( ){ return current; }

        // ---------- プレイ時間 ----------
        static void AddPlayTime( float seconds ){ current.playTimeSeconds += seconds; }
        static double GetPlayTime( ){ return current.playTimeSeconds; }

        // ---------- これまでどおりの関数（セレクト・ゲームシーンから使う） ----------
        static void SetClear( int stageNum ){ current.clearedStages.insert( stageNum ); }
        static void UpdateRecord( int stageNum,int stars,double seconds ){ current.UpdateRecord( stageNum,stars,seconds ); }   // 星の数・クリアタイムの記録
        static bool IsClear( int stageNum ){ return current.clearedStages.count( stageNum ) > 0; }
        static int GetUnlockedMax( int stageCount ){ return current.GetUnlockedMax( stageCount ); }

        static bool IsTutorialDone( ){ return current.tutorialDone; }
        static void SetTutorialDone( bool done ){ current.tutorialDone = done; }
        static int GetRevealedMax( ){ return current.revealedMax; }
        static void SetRevealedMax( int stageNum ){ current.revealedMax = stageNum; }
        static int GetLastPlayedStage( ){ return lastPlayedStage; }
        static void SetLastPlayedStage( int stageNum ){ lastPlayedStage = stageNum; }

        // 進み具合を最初に戻す（デバッグ用。スロットとプレイ時間はそのまま。ファイルには書かない）
        static void ResetProgress( );
};
