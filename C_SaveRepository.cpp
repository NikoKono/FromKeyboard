#include "C_SaveRepository.h"
#include "C_AutoTest.h"         // 自動テスト中はセーブしない（SkipSave）
#include "C_StringUtil.h"

#include <cstdio>
#include <fstream>
#include <sstream>

namespace
{
    const int STAGES_PER_AREA = 5;          // 1 つの面のステージ数

    // "1-1 1-2" のようなステージの並びを読む
    std::vector<int> ParseStages( const std::string & value )
    {
        std::vector<int> stages;
        std::stringstream ss( value );
        std::string word;
        while(ss >> word)
        {
            int stage = 0;
            if(C_SaveRepository::LabelToStage( word,stage ))
            {
                stages.push_back( stage );
            }
        }
        return stages;
    }

    template<typename Container>
    std::string JoinStages( const Container & stages )
    {
        std::string s;
        for(int stage : stages)
        {
            if(!s.empty( ))
            {
                s += " ";
            }
            s += C_SaveRepository::StageToLabel( stage );
        }
        return s;
    }
}

namespace C_SaveRepository
{
    std::string GetSlotPath( int slot )
    {
        return "save/save_" + std::to_string( slot ) + ".txt";
    }

    std::string StageToLabel( int stageNum )
    {
        return std::to_string( stageNum / STAGES_PER_AREA + 1 ) + "-" + std::to_string( stageNum % STAGES_PER_AREA + 1 );
    }

    bool LabelToStage( const std::string & label,int & outStageNum )
    {
        size_t dash = label.find( '-' );
        if(dash == std::string::npos)
        {
            return false;
        }
        int area = std::atoi( label.substr( 0,dash ).c_str( ) );
        int index = std::atoi( label.substr( dash + 1 ).c_str( ) );
        if(area < 1 || index < 1 || index > STAGES_PER_AREA)
        {
            return false;
        }
        outStageNum = (area - 1) * STAGES_PER_AREA + (index - 1);
        return true;
    }

    bool IsUsed( int slot )
    {
        C_SaveSlotData data;
        return Load( slot,data );
    }

    bool Load( int slot,C_SaveSlotData & out )
    {
        out = C_SaveSlotData( );

        std::ifstream ifs( GetSlotPath( slot ) );
        if(!ifs)
        {
            return false;       // ファイルが無い＝空のスロット
        }

        bool hasData = false;
        std::string line;
        while(std::getline( ifs,line ))
        {
            // UTF-8 の BOM と、前後の空白を取り除く
            if(line.size( ) >= 3 && (unsigned char)line[0] == 0xEF && (unsigned char)line[1] == 0xBB && (unsigned char)line[2] == 0xBF)
            {
                line = line.substr( 3 );
            }
            line = StringUtil::Trim( line );

            // 空行はまとまりの区切り、# はコメント
            if(line.empty( ) || line[0] == '#')
            {
                continue;
            }

            size_t colon = line.find( ':' );
            if(colon == std::string::npos)
            {
                continue;
            }
            std::string key = StringUtil::Trim( line.substr( 0,colon ) );
            std::string value = StringUtil::Trim( line.substr( colon + 1 ) );
            hasData = true;

            if(key == "Clear")
            {
                for(int stage : ParseStages( value ))
                {
                    out.clearedStages.insert( stage );
                }
            }
            else if(key == "Tutorial")
            {
                out.tutorialDone = (std::atoi( value.c_str( ) ) != 0);
            }
            else if(key == "Revealed")
            {
                int stage = 0;
                if(LabelToStage( value,stage ))
                {
                    out.revealedMax = stage;
                }
            }
            else if(key == "PlayTime")
            {
                out.playTimeSeconds = std::atof( value.c_str( ) );
            }
            else if(key == "Items")
            {
                out.items = ParseStages( value );
            }
            else if(key == "Record")
            {
                // Record : 1-1 3 12.34（ステージ・一番多く取った星の数・一番短いクリアタイム（秒））
                std::stringstream ss( value );
                std::string label;
                int stars = 0;
                double seconds = 0.0;
                int stage = 0;
                if(ss >> label >> stars >> seconds && LabelToStage( label,stage ))
                {
                    out.records[stage] = {stars,seconds};
                }
            }
            else if(key == "Friends")
            {
                std::stringstream ss( value );
                std::string name;
                while(ss >> name)
                {
                    out.friends.push_back( name );
                }
            }
        }
        return hasData;     // 中身の無いファイルは、空のスロットとして扱う
    }

    bool Save( int slot,const C_SaveSlotData & data )
    {
        // 自動テスト中なら保存しない（テストで遊んだ記録が、本当のセーブデータに混ざらないように）
        if(C_AutoTest::SkipSave( GetSlotPath( slot ).c_str( ) ))
        {
            return true;        // 保存できたことにする（呼んだ側を「失敗した」の流れに入れず、テストを最後まで進める）
        }

        std::ofstream ofs( GetSlotPath( slot ) );
        if(!ofs)
        {
            return false;
        }

        char playTime[32];
        sprintf_s( playTime,"%.2f",data.playTimeSeconds );

        ofs << "# セーブデータ " << slot << "（空行で区切ったまとまりごとに 1 つの種類の情報。ステージは「面-番号」）\n";
        ofs << "Clear : " << JoinStages( data.clearedStages ) << "\n";
        ofs << "\n";
        ofs << "Tutorial : " << (data.tutorialDone ? 1 : 0) << "\n";
        ofs << "Revealed : " << StageToLabel( data.revealedMax ) << "\n";
        ofs << "\n";
        ofs << "PlayTime : " << playTime << "\n";
        ofs << "\n";
        ofs << "Items : " << JoinStages( data.items ) << "\n";
        ofs << "Friends :";
        for(const auto & name : data.friends)
        {
            ofs << " " << name;
        }
        ofs << "\n";

        // ステージごとの記録（ステージ・一番多く取った星の数・一番短いクリアタイム（秒））
        if(!data.records.empty( ))
        {
            ofs << "\n";
            for(const auto & r : data.records)
            {
                char seconds[32];
                sprintf_s( seconds,"%.2f",r.second.bestTime );
                ofs << "Record : " << StageToLabel( r.first ) << " " << r.second.bestStars << " " << seconds << "\n";
            }
        }
        return true;
    }

    int FindFirstEmptySlot( )
    {
        for(int slot = 1; slot <= SLOT_COUNT; slot++)
        {
            if(!IsUsed( slot ))
            {
                return slot;
            }
        }
        return 0;
    }

    int LoadLastSlot( )
    {
        std::ifstream ifs( "save/save_meta.txt" );
        if(!ifs)
        {
            return 0;
        }
        std::string line;
        while(std::getline( ifs,line ))
        {
            size_t colon = line.find( ':' );
            if(colon != std::string::npos && StringUtil::Trim( line.substr( 0,colon ) ) == "LastSlot")
            {
                int slot = std::atoi(StringUtil::Trim( line.substr( colon + 1 ) ).c_str( ) );
                return (slot >= 1 && slot <= SLOT_COUNT) ? slot : 0;
            }
        }
        return 0;
    }

    void SaveLastSlot( int slot )
    {
        // 自動テスト中なら（最後に遊んだスロットが、テストで書き換わらないように）
        if(C_AutoTest::SkipSave( "save/save_meta.txt" ))
        {
            return;     // 保存しない
        }

        std::ofstream ofs( "save/save_meta.txt" );
        if(!ofs)
        {
            return;
        }
        ofs << "# 最後にセーブしたスロット（次に起動したとき、セーブデータ選択でここにカーソルを合わせる）\n";
        ofs << "LastSlot : " << slot << "\n";
    }
}
