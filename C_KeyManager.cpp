#include "C_KeyManager.h"
#include "input.h"
#include "sound.h"

// ゴールキーの色を変色させて目立たせる
void C_KeyManager::UpdateGoalKeyHighlight( )
{
    if(goalKey == nullptr)
    {
        return;
    }

    goalKey->SetColor( 1.0f,1.0f,0.0f );
}

// プレイヤーが今いるキーにチップが乗っていれば拾う
void C_KeyManager::UdateChipPickup( )
{
    C_Key * nowKey = player->GetPlayerNowKey( );
    if(nowKey == nullptr)
    {
        return;
    }

    if(nowKey->hasChip)
    {
        nowKey->PickUpChip( );
    }
}

// すべてのチップを拾い終えているかどうか
bool C_KeyManager::AllChipsCollected( ) const
{
    for(auto key : keys)
    {
        if(key->hasChip)
        {
            if(key->hasChip)
            {
                return false;
            }
        }
    }

    return true;
}

// キーマネージャー初期化
void C_KeyManager::Init(char start,char goal)
{
    // キー分繰り返す
    for(auto key : keys)
    {
        key->inputNum = ConvertCharToVk(key->keyChar);    // キーの値を調べてそれぞれのキーの値へ代入

        if(key->keyChar == start)
        {
            startKey = key;
        }

        if(key->keyChar == goal)
        {
            goalKey = key;
        }
    }

    goalFlg = false;        // クリアフラグをオフ

    // ここでプレイヤーの実際の座標(pos)も、目標座標と同時に、瞬間的にセットする
    player->pos = startKey->pos;      // 見た目の座標を即座に合わせる
    player->SetPosKey( startKey );      // 目標キー情報も設定する
    player->SetNowKey( startKey );

    if(currentKey == nullptr)
    {
        currentKey = startKey;
    }
}

void C_KeyManager::Update()
{
    // Spaceが押されたら（落ちている途中は切り替えない）
    if(Input::GetKeyTrigger(VK_SPACE) && fallRoute.empty( ))
    {
        // プレイヤーの移動処理とブロック変更の処理を切り替える
        isMove = !isMove;
        g_Sound.Play( SOUND_LABEL_SE017 );
    }

    // ゴールキーを変色させて目立たせる
    UpdateGoalKeyHighlight( );

    // プレイヤーが今いるキーにチップがあれば拾う
    UdateChipPickup( );

    // 移動できない状態であれば
    if(!isMove)
    {
        // キーをブロックへ変更させる処理へ
        KeyBlockChange();
    }

    // 移動できる状態であれば
    else
    {
        // 入力された順番にキーをキューへ入れる（落ちている途中の入力は受け付けない）
        if(fallRoute.empty( ))
        {
            QueueSetKey();
        }

        // 入力があって、落ちている途中でないときだけ
        if(!inputQueue.empty() && fallRoute.empty( ))
        {
            PlayerMove();       // プレイヤーの移動処理へ
        }
    }

    // 落ちている途中なら、1 段ずつ次のキーへ進める（ブロックの切り替え中も、落ちるのは止めない）
    UpdateFallRoute( );

    // 宛先のキーが参照なしでない場合
    if(currentKey != nullptr)
    {
        player->SetPlayerKey(currentKey);       // プレイヤーの宛先を移動させる
    }

    // もしプレイヤーがゴールのキーにたどり着いていれば（落ちている途中で通っただけのときは、ゴールにしない）
    if(isMove && fallRoute.empty( ) && player->GetPlayerNowKey() == goalKey&&AllChipsCollected())
    {
        goalFlg = true;     // ゴールフラグを立てる
    }
}

// そのキーに立っていられるか
// 一番下の段なら立っていられる。それ以外は、左下か右下のキーが足場（ブロック状態で、故障していない）なら立っていられる
// 左下・右下にキーが無いところ（盤面の端）は、足場が無いのと同じに扱う
bool C_KeyManager::IsStandable( C_Key * key ) const
{
    if(key == nullptr)
    {
        return false;
    }

    if(key->GetUV( ).v == BottomNum)
    {
        return true;
    }

    auto isSolid = [](C_Key * k)
    {
        return k != nullptr && !k->isBroken && k->GetIsBlock( );
    };
    return isSolid( key->downLeft ) || isSolid( key->downRight );
}

// from から to への移動がジャンプか
// ｜同じ段の横の移動（一番下の段は足場が無いので対象外）
// ｜from と to の両方に立っていられる（to に足場が無いときは落下になる）
// ｜from と to の間の下のキー（2 つが共通で乗っているキー）が足場ではない
bool C_KeyManager::IsJump( C_Key * from,C_Key * to ) const
{
    if(from == nullptr || to == nullptr)
    {
        return false;
    }

    if(from->GetUV( ).v != to->GetUV( ).v || from->GetUV( ).v == BottomNum)
    {
        return false;
    }

    if(!IsStandable( from ) || !IsStandable( to ))
    {
        return false;
    }

    // 間の下のキー
    C_Key * between = nullptr;
    if(from->right == to)
    {
        between = from->downRight;      // 右へ：from の右下 = to の左下
    }
    else if(from->left == to)
    {
        between = from->downLeft;       // 左へ：from の左下 = to の右下
    }

    if(between == nullptr)
    {
        return false;
    }

    bool betweenIsSolid = !between->isBroken && between->GetIsBlock( );
    return !betweenIsSolid;
}

// from から落ちる道を調べる（from 自身は含めない。落ちないときは route は空のまま）
// ｜進んでいる向き（toRight）の斜め下へ 1 段ずつ落ちる
// ｜その向きの斜め下にキーが無い（盤面の端）ときは、反対側の斜め下へ落ちる（盤面に沿って宛先を変える）
// ｜　例：W にいて足場が S だけのとき、Q へ動くと → Q の左下が無いので A → A の左下も無いので Z
// ｜足場（ブロック）の上に来たら、そこで着地する
// ｜落ちる先が故障したキーなら、落ちられない（BROKEN）
// ｜左下・右下どちらにもキーが無いなら、落ちられない（NO_KEY）
// 先に道を最後まで調べてから動き始めるので、途中で止まって動けなくなることはない
C_KeyManager::FallResult C_KeyManager::BuildFallRoute( C_Key * from,bool toRight,std::vector<C_Key *> & route ) const
{
    route.clear( );

    C_Key * key = from;
    while(!IsStandable( key ))
    {
        C_Key * forward = toRight ? key->downRight : key->downLeft;     // 進んでいる向きの斜め下
        C_Key * other = toRight ? key->downLeft : key->downRight;       // 反対側の斜め下
        C_Key * below = (forward != nullptr) ? forward : other;

        if(below == nullptr)
        {
            return FallResult::NO_KEY;
        }

        if(below->isBroken)
        {
            return FallResult::BROKEN;
        }

        // 落ちる先との間にほこりがあれば、飛び込めない
        if(key->IsDustyTo( below ))
        {
            return FallResult::DUST;
        }

        route.push_back( below );
        key = below;
    }

    return FallResult::OK;
}

// 落ちる道を 1 段ずつ進める
// 今の宛先のキーに着いたら、次に落ちるキーを宛先にする（着いたキーのチップは UdateChipPickup で拾われる）
void C_KeyManager::UpdateFallRoute( )
{
    if(fallRoute.empty( ) || currentKey == nullptr)
    {
        return;
    }

    // まだ今の宛先へ向かっている途中
    // （プレイヤーが「今いるキー」を更新し終えてから進める。先に進めると、そのキーのチップを拾えない）
    if(player->pos != currentKey->pos || player->GetPlayerNowKey( ) != currentKey)
    {
        return;
    }

    currentKey = fallRoute.front( );
    fallRoute.pop_front( );
}

// プレイヤーをセットする
void C_KeyManager::SetPlayer(C_Player *_player)
{
    player = _player;       // ゲームシーンで生成したものを使う
}

// 扱うキーをセットする
void C_KeyManager::SetKeys(std::vector<C_Key *> _keys)
{
    keys = _keys;
}

// ゴールいているかどうかを返す
bool C_KeyManager::IsGoal()
{
    return goalFlg;
}

// 入力されたキーを数字にして返す
int C_KeyManager::ConvertCharToVk(char c)
{
    // もし入力された値がアルファベットであれば
    if(c >= 'A' && c <= 'Z')
    {
        return c;       // そのまま返す
    }

    // 記号であれば数値に変換したものを返す
    switch(c)
    {
        // アポストロフィ
        case '`':
            return VK_OEM_3;
            break;

        // 小なり
        case '<':
            return VK_OEM_COMMA;
            break;

        // 大なり
        case '>':
            return VK_OEM_PERIOD;
            break;

        // プラス
        case '+':
            return VK_OEM_PLUS;
            break;
    }

    return 0;
}

// 隣接しているキーを探す
bool C_KeyManager::IsNeighbor(C_Key * a,C_Key * b)
{
    if(a == nullptr || b == nullptr)
    {
        return false;
    }

    return(a->right == b) || (a->left == b) ||
    (a->upRight == b) || (a->upLeft == b) ||
    (a->downRight == b) || (a->downLeft == b);
}

// 入力されたキーをキューに入れる
void C_KeyManager::QueueSetKey( )
{
    for(auto keyObj : keys)
    {
        // キーが入力されたとき
        if(Input::GetKeyTrigger( keyObj->inputNum ))
        {
            // 中身が空の状態であれば
            if(inputQueue.empty( ))
            {
                inputQueue.push( keyObj );        // キューの中からキーを取り出す
            }

            // そうでない場合(中にまだストックがある場合は)
            else
            {
                C_Key * last = inputQueue.back( );       // 最後に入力されたキーを後ろへ入れる
                inputQueue.push( keyObj );                // 次のキーを取り出す
            }
        }
    }
}

// 入力されたキーをブロック状態にする
void C_KeyManager::KeyBlockChange( )
{
    for(auto keyObj : keys)
    {
        // キーが入力されたとき
        if(Input::GetKeyTrigger( keyObj->inputNum ))
        {
            // プレイヤーと同じ位置に入力された場合はブロック状態にできない
            if(player->GetPlayerKey( ) == keyObj)
            {
                return;
            }

            // 落ちている途中は切り替えない（先に調べた落ちる道が変わってしまうため）
            if(!fallRoute.empty( ))
            {
                return;
            }


            // 故障キーなら切り替えを受け付けない
            if(keyObj->isBroken)
            {
                return;
            }

            if(keyObj->hasChip)
            {
                return;
            }

            keyObj->GetIsBlock( ) = !keyObj->GetIsBlock( );         // キーのブロック状態のオンオフを切り替える
            blockToggleCount++;                                     // スコアの減点に使う（通常 → ブロック、ブロック → 通常のどちらも数える）

            // オン状態にしたとき
            if(keyObj->GetIsBlock( ))
            {
                g_Sound.Play( SOUND_LABEL_SE015 );  // SE：キーオンを流す
            }

            // オフ状態にしたとき
            else
            {
                g_Sound.Play( SOUND_LABEL_SE014 );  // SE:キーオフを流す
            }
        }
    }
}

// 入力されたキーへプレイヤーを移動させる処理
void C_KeyManager::PlayerMove( )
{
    // プレイヤーと同じ場所が入力された場合
    if(player->pos != player->GetPlayerKey( )->pos)
    {
        return; // なにもしない
    }

    C_Key * next = inputQueue.front( ); // キューの先頭を取り出して代入

    // もし、入力されたキーと隣り合っていない場合
    if(!IsNeighbor( currentKey,next ))
    {
        inputQueue.pop( );  // キューを削除
        return; // 終了
    }

    // 入力されたキーとの間にほこりがある場合
    if(currentKey->IsDustyTo( next ))
    {
        lastBlockReason = BlockReason::DUST;    // ほこりに阻まれたことを記録（ゲーム中のセリフに使う）
        player->PlayBlock( next->pos.x );       // 行こうとした方向を向いて、ブロックのアニメーションを再生
        inputQueue.pop( );  // キューを削除
        return; // 終了
    }

    // 宛先のキーが故障状態の場合
    if(next->isBroken)
    {
        lastBlockReason = BlockReason::BROKEN;  // 故障キーに阻まれたことを記録（ゲーム中のセリフに使う）

        // SE：故障キーに向かって入力した
        // 鳴ったことを確かめやすいように、今はゲーム中に使っていないセーブの音を仮で使う（専用の音ができたら差し替える）
        g_Sound.Play( SOUND_LABEL_SE009 );
        player->PlayBlock( next->pos.x );       // 行こうとした方向を向いて、ブロックのアニメーションを再生
        inputQueue.pop( );  // キューを削除
        return; // 終了
    }

    // 宛先のキーがブロック状態の場合
    if(next->GetIsBlock( ))
    {
        lastBlockReason = BlockReason::BLOCKED; // ブロック状態のキーに阻まれたことを記録（ゲーム中のセリフに使う）
        player->PlayBlock( next->pos.x );       // 行こうとした方向を向いて、ブロックのアニメーションを再生
        inputQueue.pop( );  // キューを削除
        return; // 終了
    }

    // 上段への入力の場合
    if(IsUpperMove( next ))
    {
        return HandleUpperMove( next ); // 上段に移動
    }

    // 移動先のキーに足場が無ければ、落ちる道を先に最後まで調べる
    // （動き始めてから故障したキーに当たって動けなくならないように、判定だけを先にする）
    std::vector<C_Key *> route;
    bool toRight = next->pos.x > player->pos.x;     // 進んでいる向き（落ちるときも、この向きの斜め下へ落ちる）
    FallResult fall = BuildFallRoute( next,toRight,route );

    // 落ちる道の途中に故障したキーがある：移動も落下もしない
    if(fall == FallResult::BROKEN)
    {
        lastBlockReason = BlockReason::FALL_BROKEN;     // 「故障してるから移動できない」のセリフに使う
        player->PlayBlock( next->pos.x );               // 行こうとした方向を向いて、ブロックのアニメーションを再生
        inputQueue.pop( );
        return;
    }

    // 落ちる道の途中にほこりがある：故障したキーと同じく、移動も落下もしない
    if(fall == FallResult::DUST)
    {
        lastBlockReason = BlockReason::FALL_DUST;       // 「ほこりがあって飛び込めない」のセリフに使う
        player->PlayBlock( next->pos.x );
        inputQueue.pop( );
        return;
    }

    // 下の左右どちらにもキーが無い（盤面の外へ落ちてしまう）：入力を受け付けない
    if(fall == FallResult::NO_KEY)
    {
        inputQueue.pop( );
        return;
    }

    // 落ちる場合は、移動先のキーに着いたあと 1 段ずつ落ちる（UpdateFallRoute）
    fallRoute.assign( route.begin( ),route.end( ) );
    if(!route.empty( ))
    {
        g_Sound.Play( SOUND_LABEL_SE004 );  // SE:落下を流す

        // 落ちている間の入力は行わないので、先に押されていた分も捨てる
        std::queue<C_Key *> empty;
        inputQueue.swap( empty );
        currentKey = next;
        g_Sound.Play( SOUND_LABEL_SE016 );  // SE:移動を流す
        return;
    }

    // ジャンプ：同じ段を横に移動するとき、足場のブロックが通常のキーを 1 つはさんで飛んでいる
    // 例：D にいて X がブロック・C が通常・V がブロックのとき、D → F は足場が X → V と飛ぶのでジャンプ
    // 　　（X が通常で C・V がブロックなら、足場は C のまま続いているので、ただの移動）
    if(IsJump( currentKey,next ))
    {
        currentKey = next;
        player->PlayJump( );                // 山なりに動く
        g_Sound.Play( SOUND_LABEL_SE013 );  // SE:飛び越えを流す
        inputQueue.pop( );
        return;
    }

    // 移動
    currentKey = next;                  // 宛先キーを目的地へ代入
    g_Sound.Play( SOUND_LABEL_SE016 );  // SE:移動を流す
    inputQueue.pop( );                  // キューを削除

    return;
}

// 上に移動できるかどうか判断
bool C_KeyManager::IsUpperMove(C_Key *& next)
{
    return next->GetUV().v == player->GetPlayerKey()->GetUV().v - 1;
}

// 一段上に上る
void C_KeyManager::HandleUpperMove(C_Key *& next)
{
    // 宛先が故障状態の場合
    if(next->isBroken)
    {
        inputQueue.pop( );
        return;
    }

    // キー分繰り返す
    for(auto key : keys)
    {
        // 隣り合っていない場合
        if(!IsNeighbor(next,key))
        {
            continue;       // やり直し
        }

        // 同じ段もしくは上段の場合
        if(key->GetUV().v <= next->GetUV().v||
            player->GetPlayerKey()->keyChar == key->keyChar)
        {
            continue;
        }

        // 故障キーは判定から除外
        if(key->isBroken)
        {
            continue;
        }

        // そのキーがブロック状態の場合
        if(key->GetIsBlock( ))
        {
            // プレイヤーと同じであれば
            if(player->pos == next->pos)
            {
                continue;   // やり直し
            }

            currentKey = next;      // 向かうキーを next へ変更
            player->PlayClimb( next->pos.x );   // 上る方向を向いて、上るアニメーションを再生
            g_Sound.Play( SOUND_LABEL_SE002 );
            inputQueue.pop();
            return;
        }

        else
        {
            next = inputQueue.front();
            inputQueue.pop();
            return;
        }
    }

    inputQueue.pop( );
}

C_Key * C_KeyManager::PlayerNeighborKey(int pluss)
{
    if(pluss > 0)
    {
        return player->GetPlayerKey();
    }
    return nullptr;
}
