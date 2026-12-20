#include "C_SaveMenu.h"

void C_SaveMenu::Open( int playingSlot )
{
    currentSlot = playingSlot;
    selectedSlot = (playingSlot >= 1 && playingSlot <= SLOT_COUNT) ? playingSlot : 1;
    confirmYes = false;
    phase = Phase::SelectSlot;
}

C_SaveMenu::Event C_SaveMenu::Update( const Input & input,int & outSlot )
{
    outSlot = 0;

    switch(phase)
    {
        // ---------- 保存するスロットを選ぶ ----------
        case Phase::SelectSlot:
            if(input.back)
            {
                phase = Phase::Closed;
                return Event::Closed;
            }
            if(input.up)
            {
                selectedSlot = (selectedSlot - 2 + SLOT_COUNT) % SLOT_COUNT + 1;   // 1 つ上（一番上なら一番下）
                return Event::Moved;
            }
            if(input.down)
            {
                selectedSlot = selectedSlot % SLOT_COUNT + 1;                      // 1 つ下（一番下なら一番上）
                return Event::Moved;
            }
            if(input.decide)
            {
                // 今遊んでいるデータと同じスロットなら、上書きしてよいかを確かめる
                if(currentSlot != 0 && selectedSlot == currentSlot)
                {
                    confirmYes = false;
                    phase = Phase::Confirm;
                    return Event::ConfirmOpened;
                }
                outSlot = selectedSlot;
                return Event::Save;
            }
            return Event::None;

        // ---------- 「上書きしますか？」 ----------
        case Phase::Confirm:
            if(input.back)
            {
                phase = Phase::SelectSlot;
                return Event::ConfirmCanceled;
            }
            if(input.up || input.down || input.left || input.right)
            {
                confirmYes = !confirmYes;       // はい ⇔ いいえ
                return Event::Moved;
            }
            if(input.decide)
            {
                phase = Phase::SelectSlot;      // どちらを選んでも、スロットの選択に戻る
                if(confirmYes)
                {
                    outSlot = selectedSlot;
                    return Event::Save;
                }
                return Event::ConfirmCanceled;
            }
            return Event::None;

        default:
            return Event::None;
    }
}
