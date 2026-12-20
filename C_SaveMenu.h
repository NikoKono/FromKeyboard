#pragma once

// ================================================================================================================
// C_SaveMenu
// セーブ画面（セレクトシーンで Ctrl + S）の「状態」と「操作のルール」だけを持つ
//
// 担当すること
// ｜開いているか・どのスロットを選んでいるか・上書きの確認中か
// ｜上下でスロットを選ぶ（3 つすべて選べる。空のスロットにも保存できる。一番下の次は一番上へ＝循環）
// ｜今遊んでいるデータと同じスロットを選んで決定したら「上書きしますか？」（はい / いいえ）の確認に進む
// ｜それ以外のスロットを選んで決定したら、すぐに保存する
//
// 担当しないこと
// ｜キー入力の読み取り（呼び出し側が C_InputActions で調べて、押されたかどうかを渡す）
// ｜実際の保存（Update が Event::Save を返したら、呼び出し側が C_SaveData::SaveToSlot を呼ぶ）
// ｜描画・音
// ================================================================================================================
class C_SaveMenu
{
    public:
        static constexpr int SLOT_COUNT = 3;

        enum class Phase
        {
            Closed,         // 閉じている
            SelectSlot,     // 保存するスロットを選んでいる
            Confirm,        // 「上書きしますか？」の確認中
        };

        // Update の結果（呼び出し側が音を鳴らしたり、保存したりするのに使う）
        enum class Event
        {
            None,
            Moved,          // 選ぶスロット・はい / いいえ を動かした
            ConfirmOpened,  // 上書きの確認を出した
            ConfirmCanceled,// 確認で「いいえ」を選んだ（スロットの選択に戻る）
            Save,           // 保存する（outSlot にスロット番号）
            Closed,         // 画面を閉じた
        };

        struct Input
        {
            bool up = false;
            bool down = false;
            bool left = false;
            bool right = false;
            bool decide = false;
            bool back = false;
        };

    private:
        Phase phase = Phase::Closed;
        int selectedSlot = 1;       // 選んでいるスロット（1 〜 3）
        int currentSlot = 0;        // 今遊んでいるデータのスロット（まだどこにも保存していなければ 0）
        bool confirmYes = false;    // 確認で「はい」を選んでいるか（間違えて上書きしないよう、最初は「いいえ」）

    public:
        void Open( int playingSlot );       // 開く（今遊んでいるデータのスロットにカーソルを合わせる。無ければ一番上）
        void Close( ){ phase = Phase::Closed; }
        void SetCurrentSlot( int slot ){ currentSlot = slot; }     // 保存したあと、今遊んでいるスロットを更新する

        Event Update( const Input & input,int & outSlot );

        bool IsOpen( )const{ return phase != Phase::Closed; }
        Phase GetPhase( )const{ return phase; }
        int GetSelectedSlot( )const{ return selectedSlot; }
        int GetCurrentSlot( )const{ return currentSlot; }
        bool IsConfirmYes( )const{ return confirmYes; }
};
