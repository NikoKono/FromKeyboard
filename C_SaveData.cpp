#include "C_SaveData.h"
#include "C_SaveRepository.h"

C_SaveSlotData C_SaveData::current;
int C_SaveData::currentSlot = 0;
int C_SaveData::lastPlayedStage = -1;
bool C_SaveData::autoSaveSkipped = false;

void C_SaveData::StartNewGame( )
{
    current = C_SaveSlotData( );
    currentSlot = 0;
    lastPlayedStage = -1;
    autoSaveSkipped = false;
}

bool C_SaveData::LoadFromSlot( int slot )
{
    C_SaveSlotData data;
    if(!C_SaveRepository::Load( slot,data ))
    {
        return false;
    }
    current = data;
    currentSlot = slot;
    lastPlayedStage = -1;
    autoSaveSkipped = false;
    return true;
}

bool C_SaveData::SaveToSlot( int slot )
{
    if(slot < 1 || slot > C_SaveRepository::SLOT_COUNT)
    {
        return false;
    }
    if(!C_SaveRepository::Save( slot,current ))
    {
        return false;
    }
    currentSlot = slot;
    C_SaveRepository::SaveLastSlot( slot );     // 次に起動したとき、このデータにカーソルを合わせる
    return true;
}

C_SaveData::AutoSaveResult C_SaveData::AutoSave( )
{
    int slot = currentSlot;
    if(slot == 0)
    {
        // まだどこにもセーブしていない：一番上の空いているスロットへ（前の周のデータは上書きしない）
        slot = C_SaveRepository::FindFirstEmptySlot( );
        if(slot == 0)
        {
            autoSaveSkipped = true;
            return AutoSaveResult::NoEmptySlot;
        }
    }
    return SaveToSlot( slot ) ? AutoSaveResult::Saved : AutoSaveResult::Failed;
}

bool C_SaveData::ConsumeAutoSaveSkipped( )
{
    bool skipped = autoSaveSkipped;
    autoSaveSkipped = false;
    return skipped;
}

void C_SaveData::ResetProgress( )
{
    current.clearedStages.clear( );
    current.tutorialDone = false;
    current.revealedMax = 0;
    current.items.clear( );
    current.friends.clear( );
    lastPlayedStage = -1;
}
