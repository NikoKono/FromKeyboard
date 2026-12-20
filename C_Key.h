#pragma once
#include "C_GameObject.h"
#include "C_Chip.h"

class C_Chip;    // 前方宣言

// uv座標を構造体に
struct UV
{
    float u,v,uw,vh;
};

class C_Key:public C_GameObject
{
    private:    
    DirectX::SimpleMath::Color color = {1,1,1,1};
    UV uv;

    public:

    int inputNum;       // 入力の数値を覚える
    char keyChar;       // キーの文字
    bool isBlock = false;       // 今、ブロック状態かどうか
    bool isBroken = false;      // 故障キー：常に通後負荷、入力による状態変更もできない
    bool hasChip = false;       // キーの上にチップが乗っているかどうか

    class C_Chip * chipObject = nullptr;        // このキーに乗っているチップの実態

    C_Key * left = nullptr;
    C_Key * right = nullptr;
    C_Key * upLeft = nullptr;
    C_Key * upRight = nullptr;
    C_Key * downLeft = nullptr;
    C_Key * downRight = nullptr;

    // 各方向へのほこりフラグ
    bool isDustyRight = false;
    bool isDustyLeft = false;
    bool isDustyUpRight = false;
    bool isDustyUpLeft = false;
    bool isDustyDownRight = false;
    bool isDustyDownLeft = false;

    Texture2D * keyTex = nullptr;   // テクスチャ

    void Init()override;
    void Update()override;
    void Draw();
    void DrawUV(DirectX::SimpleMath::Vector3,DirectX::SimpleMath::Vector2,DirectX::SimpleMath::Vector2);

    bool& GetIsBlock();      // ブロック状態かどうかを返す
    //UV GetUV();
    UV& GetUV();            // uv取得

    void SetColor( float r,float g,float b )
    {
        color.x = r;
        color.y = g;
        color.z = b;
    }

    void ConnectKeys( );
    void SetNeighberKey( C_Key * _right,C_Key * _left,C_Key * _upRight,C_Key * _upLeft,C_Key * _downRight,C_Key * _downLeft );

    // 指定した隣接キーへの方向がほこりでふさがれているかどうか
    bool IsDustyTo( C_Key * target )
    {
        if(target == right) return isDustyRight;
        if(target == left)      return isDustyLeft;
        if(target == upRight)   return isDustyUpRight;
        if(target == upLeft)    return isDustyUpLeft;
        if(target == downRight) return isDustyDownRight;
        if(target == downLeft)  return isDustyDownLeft;
        return false;
    }

    // targetとの間にほこりを設置する
    void SetDustyTo( C_Key * target,bool dusty )
    {
        if(target == right)     isDustyRight = dusty;
        if(target == left)      isDustyLeft = dusty;
        if(target == upRight)   isDustyUpRight = dusty;
        if(target == upLeft)    isDustyUpLeft = dusty;
        if(target == downRight) isDustyDownRight = dusty;
        if(target == downLeft)  isDustyDownLeft = dusty;
    }

    // 実際に通行可能かどうか
    bool IsPassable( )const
    {
        if(isBroken)
        {
            return false;   // 故障していればisBlockの値に関係なく常に通後負荷
        }

        return !isBlock;
    }

    void PickUpChip( )
    {
        hasChip = false;
        if(chipObject != nullptr)
        {
            chipObject->isDeadFlg = true;
            chipObject = nullptr;
        }
    }
};