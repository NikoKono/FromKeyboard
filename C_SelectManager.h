#include "C_GameObject.h"
#include "C_StageKey.h"
#include <vector>

class C_SelectManager
{
    private:
    bool isDebugMode = false;
    bool isDragging = false;

    C_GameObject * selectedObject = nullptr;

    DirectX::SimpleMath::Vector2 dragOffset;

    C_GameObject * PickObjectFromClick( const std::vector<C_GameObject *> & objects );

    void SavePositions( std::vector<C_GameObject *> & objects );
    void LoadPositions( std::vector<C_GameObject *> & objects );

    public:
        void Init( std::vector<C_StageKey *> & stageKeys,std::vector<C_GameObject *> & objects );
        void UpdateDebugMode( );
        void UpdateSelect( std::vector<C_GameObject *> & objects );
        void UpdateDrag( );
        bool Update( std::vector<C_GameObject *> & objects,std::vector<C_StageKey *> & stageKeys );
        bool IsDebugMode( )const{ return isDebugMode; }
        void DrawImGui( std::vector<C_GameObject *> & objects,std::vector<C_StageKey*>& stageKeys );
};