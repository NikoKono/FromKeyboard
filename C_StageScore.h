#pragma once

// ================================================================================================================
// C_StageScore
// ステージの星の数とクリアタイムを数える
//
// 星の数（3 つ）
// ｜★1：クリアしたら取れる
// ｜★2：ブロックを切り替えた回数が blockLimit 回より少なければ取れる（通常 → ブロック、ブロック → 通常のどちらも 1 回）
// ｜★3：ギミックに引っかかった回数が gimmickLimit 回より少なければ取れる
// 回数はステージごとに save/stage_data.txt の StarBlockLimit / StarGimmickLimit で決める
// 書いていないステージは save/score_rules.txt の DefaultBlockLimit / DefaultGimmickLimit を使う
//
// クリアタイム：スタートの演出が終わってから、ゴールのキーにたどり着くまで（ポーズ中は数えない）
// ================================================================================================================
class C_StageScore
{
    public:
        static constexpr int MAX_STARS = 3;

    private:
        int blockLimit = 5;         // この回数以上ブロックを切り替えると、★2 が取れない
        int gimmickLimit = 3;       // この回数以上ギミックに引っかかると、★3 が取れない
        float clearTime = 0.0f;     // クリアタイム（秒）
        int gimmickHits = 0;        // ギミックに引っかかった回数

        void LoadDefaults( );       // save/score_rules.txt を読む（無ければ上の値のまま）

    public:
        // ステージの開始時に呼ぶ（stageBlockLimit・stageGimmickLimit が -1 なら共通の値を使う）
        void Begin( int stageBlockLimit,int stageGimmickLimit );

        void AddTime( float seconds ){ clearTime += seconds; }
        void AddGimmickHit( ){ gimmickHits++; }

        int CalcStars( int blockToggles ) const;    // 星の数を求める（1 〜 3）

        float GetClearTime( ) const { return clearTime; }
        int GetGimmickHits( ) const { return gimmickHits; }
        int GetBlockLimit( ) const { return blockLimit; }
        int GetGimmickLimit( ) const { return gimmickLimit; }
};
