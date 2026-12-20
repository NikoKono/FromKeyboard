#include "C_SaveSelection.h"    // このファイルで中身を書くクラスの宣言
#include <cstdio>               // sprintf_s

// ================================================================================================================
// スロットの中身を受け取り、最初に選ぶスロットを決める
// newSlots：読み込んだ 3 つのスロット　lastSlot：最後にセーブしたスロット（無ければ 0）
// ================================================================================================================
void C_SaveSelection::Setup( const Slot newSlots[SLOT_COUNT],int lastSlot )
{
    // スロットを 1 つずつ
    for(int i = 0; i < SLOT_COUNT; i++)
    {
        slots[i] = newSlots[i];     // 写して持っておく
    }
    selected = ChooseInitial( slots,lastSlot );     // 最初に選ぶスロット
}

// ================================================================================================================
// 最初に選ぶスロットを決める（ルールは .h の説明のとおり）
// 戻り値：スロット番号 1 〜 3（データが 1 つも無ければ 0）
// ================================================================================================================
int C_SaveSelection::ChooseInitial( const Slot s[SLOT_COUNT],int lastSlot )
{
    int usedCount = 0;      // データがあるスロットの数
    int onlyUsed = 0;       // データがあるスロットの番号（1 つだけのときに使う）
    // スロットを 1 つずつ
    for(int i = 0; i < SLOT_COUNT; i++)
    {
        // データがあれば
        if(s[i].used)
        {
            usedCount++;            // 数える
            onlyUsed = i + 1;       // 番号を覚える（配列は 0 から、スロット番号は 1 から）
        }
    }

    // ---------- 0 個・1 個 ----------
    if(usedCount == 0)
    {
        return 0;       // 選択なし
    }
    // 1 個なら
    if(usedCount == 1)
    {
        return onlyUsed;    // そのスロット
    }

    // ---------- 複数：最後にセーブしたスロットを基準にする ----------
    if(lastSlot >= 1 && lastSlot <= SLOT_COUNT && s[lastSlot - 1].used)
    {
        // 基準と進み具合がまったく同じスロットの中で、プレイ時間が一番長いもの（同じなら基準のまま）
        int best = lastSlot;    // 今いちばん良いスロット
        // スロットを 1 つずつ
        for(int i = 0; i < SLOT_COUNT; i++)
        {
            // データが無いか、基準と進み具合が違えば
            if(!s[i].used || !s[i].data.IsSameProgress( s[lastSlot - 1].data ))
            {
                continue;       // 比べない
            }
            // 今いちばん良いものより長く遊んでいれば
            if(s[i].data.playTimeSeconds > s[best - 1].data.playTimeSeconds)
            {
                best = i + 1;       // こちらにする
            }
        }
        return best;    // 決まったスロット
    }

    // ---------- 最後にセーブしたスロットが分からない：一番先まで進んでいるもの（同じならプレイ時間が長いもの） ----------
    int best = 0;       // 今いちばん良いスロット（まだ無い）
    // スロットを 1 つずつ
    for(int i = 0; i < SLOT_COUNT; i++)
    {
        // データが無ければ
        if(!s[i].used)
        {
            continue;       // 比べない
        }
        // まだ 1 つも見ていなければ
        if(best == 0)
        {
            best = i + 1;       // とりあえずこれにする
            continue;           // 次へ
        }
        const C_SaveSlotData & a = s[i].data;                               // 今見ているスロット
        const C_SaveSlotData & b = s[best - 1].data;                        // 今いちばん良いスロット
        int progressA = a.GetUnlockedMax( C_SaveSlotData::STAGE_COUNT );    // 遊べる一番先のステージ
        int progressB = b.GetUnlockedMax( C_SaveSlotData::STAGE_COUNT );    // 同上
        // 先まで進んでいるか、同じ進み具合で長く遊んでいれば
        if(progressA > progressB || (progressA == progressB && a.playTimeSeconds > b.playTimeSeconds))
        {
            best = i + 1;       // こちらにする
        }
    }
    return best;    // 決まったスロット
}

// ================================================================================================================
// 1 つ上の、データがあるスロットへ（循環）。動いたら true
// ================================================================================================================
bool C_SaveSelection::MovePrev( )
{
    // 選べるスロットが無ければ
    if(selected == 0)
    {
        return false;       // 動かない
    }
    // 上へ 1 つずつ（一番上の次は一番下）たどって、データがあるスロットを探す
    for(int step = 1; step < SLOT_COUNT; step++)
    {
        int candidate = (selected - 1 - step + SLOT_COUNT) % SLOT_COUNT + 1;    // step 個上のスロット（0 から数える番号に直して循環させ、1 からに戻す）
        // データがあれば
        if(slots[candidate - 1].used)
        {
            selected = candidate;       // そこを選ぶ
            return true;                // 動いた
        }
    }
    return false;       // ほかに選べるスロットが無い
}

// ================================================================================================================
// 1 つ下の、データがあるスロットへ（循環）。動いたら true
// ================================================================================================================
bool C_SaveSelection::MoveNext( )
{
    // 選べるスロットが無ければ
    if(selected == 0)
    {
        return false;       // 動かない
    }
    // 下へ 1 つずつ（一番下の次は一番上）たどって、データがあるスロットを探す
    for(int step = 1; step < SLOT_COUNT; step++)
    {
        int candidate = (selected - 1 + step) % SLOT_COUNT + 1;     // step 個下のスロット
        // データがあれば
        if(slots[candidate - 1].used)
        {
            selected = candidate;       // そこを選ぶ
            return true;                // 動いた
        }
    }
    return false;       // ほかに選べるスロットが無い
}

// ================================================================================================================
// プレイ時間を「時:分:秒」（00:00:00）の文字にする。1 秒未満は切り捨てる
// ================================================================================================================
std::string FormatPlayTime( double seconds )
{
    // マイナスなら
    if(seconds < 0.0)
    {
        seconds = 0.0;      // 0 にする
    }
    long long total = static_cast<long long>(seconds);      // 1 秒未満は切り捨て
    long long h = total / 3600;                             // 時（1 時間 = 3600 秒）
    int m = static_cast<int>((total / 60) % 60);            // 分（全部の分から、時の分を除いた余り）
    int s = static_cast<int>(total % 60);                   // 秒

    char buf[32];                                   // 文字を作る場所
    sprintf_s( buf,"%02lld:%02d:%02d",h,m,s );      // 2 けたに満たなければ 0 を付ける（%02）
    return buf;                                     // std::string にして返す
}
