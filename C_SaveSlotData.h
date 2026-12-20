#pragma once
#include <map>
#include <set>
#include <string>
#include <vector>

// ================================================================================================================
// C_SaveSlotData
// セーブデータ 1 つ分（スロット 1 つ分）の中身
//
// 担当すること
// ｜ゲームの進み具合そのものを持つ（クリアしたステージ・セレクトの説明を見たか・プレイ時間・アイテム・仲間）
// ｜中身から分かること（遊べる一番先のステージ・ほかのデータと進み具合が同じか）を求める
//
// 担当しないこと
// ｜ファイルの読み書き（C_SaveRepository）
// ｜今どのスロットで遊んでいるか（C_SaveData）
// ｜画面に表示すること（タイトル・セーブ選択画面の表示は、別のクラスが中身を読んで描く）
// ================================================================================================================
struct C_SaveSlotData
{
    static constexpr int MAX_ITEMS = 10;    // 表示するアイテムの数の上限
    static constexpr int STAGE_COUNT = 20;  // ステージの総数（進み具合を求めるのに使う）

    std::set<int> clearedStages;            // クリアしたステージ番号（0 = 1-1）
    bool tutorialDone = false;              // セレクトシーンの説明を見たか
    int revealedMax = 0;                    // セレクトシーンで、出現の演出を見せ終えた一番先のステージ番号
    double playTimeSeconds = 0.0;           // プレイ時間（秒。タイトル以外のシーンにいた時間の合計）
    std::vector<int> items;                 // 手に入れた特殊なアイテム（手に入れたステージ番号。例：1-5 なら 4）
    std::vector<std::string> friends;       // 加わった仲間（仕様が決まるまでは名前・ID を入れておく入れ物）

    // ステージごとの記録（セレクト画面の「ゲームを開始するまでの詳細」に出す予定）
    struct StageRecord
    {
        int bestStars = 0;          // 一番多く取った星の数（1 〜 3）
        double bestTime = 0.0;      // 一番短いクリアタイム（秒）
    };
    std::map<int,StageRecord> records;      // ステージ番号 → 記録（クリアしたステージだけ入る）

    // 記録を更新する（星は多いほう、時間は短いほうを残す。初めての記録はそのまま入れる）
    void UpdateRecord( int stageNum,int stars,double seconds )
    {
        auto it = records.find( stageNum );
        if(it == records.end( ))
        {
            records[stageNum] = {stars,seconds};
            return;
        }
        if(stars > it->second.bestStars)
        {
            it->second.bestStars = stars;
        }
        if(seconds < it->second.bestTime)
        {
            it->second.bestTime = seconds;
        }
    }

    // 遊べる一番先のステージ番号（1-1 から順にクリアしたところの次）
    int GetUnlockedMax( int stageCount )const
    {
        int n = 0;
        while(n < stageCount - 1 && clearedStages.count( n ) > 0)
        {
            n++;
        }
        return n;
    }

    // 進み具合が同じか（クリアしたステージがまったく同じなら同じ）
    // 何も進めずに 2 か所へセーブしたデータを見分けるのに使う
    bool IsSameProgress( const C_SaveSlotData & other )const
    {
        return clearedStages == other.clearedStages;
    }
};
