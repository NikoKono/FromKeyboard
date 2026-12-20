#include "C_StageScore.h"

#include <fstream>
#include <sstream>
#include <string>

// save/score_rules.txt を読む（書式：「名前 : 値」を 1 行ずつ。# で始まる行はコメント）
void C_StageScore::LoadDefaults( )
{
    std::ifstream ifs( "save/score_rules.txt" );
    if(!ifs)
    {
        return;
    }

    std::string line;
    while(std::getline( ifs,line ))
    {
        if(line.empty( ) || line[0] == '#')
        {
            continue;
        }
        std::istringstream ss( line );
        std::string name,colon;
        int value = 0;
        if(!(ss >> name >> colon >> value) || colon != ":")
        {
            continue;
        }
        if(name == "DefaultBlockLimit")          blockLimit = value;
        else if(name == "DefaultGimmickLimit")   gimmickLimit = value;
    }
}

void C_StageScore::Begin( int stageBlockLimit,int stageGimmickLimit )
{
    LoadDefaults( );
    if(stageBlockLimit >= 0)   blockLimit = stageBlockLimit;        // ステージごとの回数があれば、そちらを使う
    if(stageGimmickLimit >= 0) gimmickLimit = stageGimmickLimit;
    clearTime = 0.0f;
    gimmickHits = 0;
}

int C_StageScore::CalcStars( int blockToggles ) const
{
    int stars = 1;                          // ★1：クリア
    if(blockToggles < blockLimit)
    {
        stars++;                            // ★2：ブロックの切り替えが少ない
    }
    if(gimmickHits < gimmickLimit)
    {
        stars++;                            // ★3：ギミックに引っかかった回数が少ない
    }
    return stars;
}
