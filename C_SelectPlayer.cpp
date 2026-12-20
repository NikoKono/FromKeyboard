#include "C_SelectPlayer.h"
#include "C_GameTime.h"
#include "input.h"
#include "C_OptionSystem.h"
#include "sound.h"

// =======================================================================================================================================================================================
// 指定したステージ番号へ直接移動
// =======================================================================================================================================================================================
void C_SelectPlayer::JumpToStageNum( int stageNum )
{
    if(stageNum < 0 || stageNum >= (int)keys.size( ) || stageNum > maxIndex)
    {
        return;
    }

    // 途中の移動指示は破棄
    while(!inputQueue.empty( ))
    {
        inputQueue.pop( );
    }

    // 現在地から目的地まで１ステップずつ経由する指示をキューに積む
    int direction = (stageNum > currentIndex)?1:-1;
    int steps = std::abs( stageNum - currentIndex );

    for(int i = 0; i < steps; i++)
    {
        inputQueue.push( direction );
    }

    //moveSpeed = jumpFieldMoveSpeed;
    isJumping = true;
}

void C_SelectPlayer::Init( )
{
    scale = {75,75,1};      // プレイヤーの大きさを
    size = {scale.x / 2,scale.y / 2,1};     // テクスチャサイズ
    renderer = playerTex;   // シーンから受け取ったものを代入する
    nowKey = keys[0];   // 現在のキー
    pos = {nowKey->pos.x,nowKey->pos.y - offsetY,nowKey->pos.z};    // プレイヤーの座標に現在キーを当てはめる
    moveSpeed = normalSpeed;
    targetPos = pos;        // 初期位置と目標位置を揃えておく

    // キューを空にしておく
    while(!inputQueue.empty())
    {
        inputQueue.pop( );      // キューに入っている数値をすべて取り出す
    }
}

// 常に次のキーと前のキーを覚えておく
// 現在のキーを常に取得しなければならない
// 入力後に更新することになる
// 最初のキーは1-1、次は1-2、前のキーはない状態のため、その状態で入力されてもキー情報と位置は更新されない
// nullptrの時の入力は何もせずにreturnする
void C_SelectPlayer::Update( )
{
    float delta = C_GameTime::Delta( );       // 1 フレームの間に実際に過ぎた時間

    if(!g_OptionSystem.IsOpen( ) && !inputLocked)
    {
        bool isAltPressed = Input::GetKeyPress( VK_MENU );

        if(!isAltPressed && !isJumping)
        {
            // 右矢印が押されたら
            if(Input::GetKeyTrigger( VK_RIGHT ) ||
                Input::GetKeyTrigger( VK_D ))
            {
                inputQueue.push( 1 );   // １をキューに入れる
                g_Sound.Play( SOUND_LABEL_SE016 );
            }

            // 左矢印が押されたら
            if(Input::GetKeyTrigger( VK_LEFT ) ||
                Input::GetKeyTrigger( VK_A ))
            {
                inputQueue.push( -1 );  // -１をキューに入れる
                g_Sound.Play( SOUND_LABEL_SE016 );
            }
        }

    }   


    // 現在位置を目標位置へ移動
    DirectX::SimpleMath::Vector3 diff = targetPos - pos;
    float distance = diff.Length( );

    if(distance > 0.5f)   // わずかな誤差は無視して、ピタッと止まれるようにする
    {
        DirectX::SimpleMath::Vector3 dir = diff;
        dir.Normalize( );   // 進行方向の単位ベクトル

        float moveAmount = moveSpeed * C_GameTime::MoveDelta( );   // このフレームで進む距離

        // 移動しすぎて目標を飛び越えないようにクランプする
        if(moveAmount > distance)
        {
            pos = targetPos;   // 目標にピッタリ合わせる
        }

        else
        {
            pos += dir * moveAmount;    // 目標に向かって進み続ける
        }
    }

    // 移動中（キューの処理に使える）
    else
    {
        pos = targetPos;   // 誤差が小さければ、そのまま目標地点に固定する

        // 到着していてかつキューに指示が残っている場合
        if(!inputQueue.empty( ))
        {
            int direction = inputQueue.front( );        // キューの最初を取り出して代入
            inputQueue.pop( );                          // キューを削除

            int nextIndex = currentIndex + direction;   // 次の座標を　目標の座標 + 取り出した数値

            // ステージ0以上20未満で、まだ遊べないステージでなければ
            if(nextIndex >= 0 && nextIndex < (int)keys.size( ) && nextIndex <= maxIndex)
            {
                currentIndex = nextIndex;                                               // 目標座標番号を次の座標番号へ更新
                nowKey = keys[currentIndex];                                            // 現在のキーを目標のキーへ更新
                targetPos = {nowKey->pos.x,nowKey->pos.y - offsetY,nowKey->pos.z};      // 目標のｘ、目標のｙ-OffsetY、目標のｚへ目標座標を向かわせる
            }
        }

        else
        {
            //moveSpeed = normalSpeed;
            isJumping = false;
        }
    }
}

void C_SelectPlayer::PlaceAt( int index )
{
    if(keys.empty( ))
    {
        return;
    }
    if(index < 0) index = 0;
    if(index >= (int)keys.size( )) index = (int)keys.size( ) - 1;

    while(!inputQueue.empty( ))
    {
        inputQueue.pop( );
    }
    currentIndex = index;
    nowKey = keys[index];
    pos = {nowKey->pos.x,nowKey->pos.y - offsetY,nowKey->pos.z};
    targetPos = pos;
    isJumping = false;
}

void C_SelectPlayer::Draw( )
{
    renderer->SetUV(0.0f,0.0f,1.0f,1.0f);

    playerTex->Draw( pos,rot,scale,color );
}

void C_SelectPlayer::Uninit( )
{
    
}

void C_SelectPlayer::SetTex( Texture2D * _tex)
{
    playerTex = _tex;
}

void C_SelectPlayer::SetKeys( std::vector<C_StageKey *> _keys)
{
    keys = _keys;
}
