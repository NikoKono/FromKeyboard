#pragma once                        // このヘッダーを 1 回だけ読み込む
#include "Scene.h"                  // 親クラス（objects の一覧と、AddObject・Draw を持つ）
#include "C_TitleVisitor.h"         // タイトルにときどき遊びに来るキャラクター（Live2D）
#include "C_Frame.h"                // 選んでいる項目を囲む選択枠
#include "C_TitleMenu.h"            // メニューの選択状態と選び方のルール
#include "C_InputActions.h"         // 「上へ」「決定」などの操作とキーの対応表
#include "C_ScreenTransition.h"     // 暗転（画面全体を暗くする）
#include "C_SaveSelection.h"        // セーブデータ選択の選択状態と選び方のルール
#include "C_SaveSelectionView.h"    // セーブデータ選択画面の描画

// =========================================================================================
// 今日やること
// =========================================================================================

// =========================================================================================
// C_TitleScene
// タイトル画面のシーン（ゲームを起動して最初に出る画面）
// ｜画面の状態：Menu（はじめから・つづきから）と SaveSelect（セーブデータ選択）の 2 つ
// ｜決定したら暗転し、プロローグ（はじめから）かセレクトシーン（つづきから）へ移る
// ｜F1 のデバッグモードで、部品の位置・大きさ・色をマウスと ImGui で編集でき、save/title_positions.txt に保存する
// =========================================================================================
class C_TitleScene:public Scene
{
    private:

    bool isDebugMode = false;       // デバッグツール（編集）が有効かどうか
    bool isDragging = false;        // ドラッグしているかどうか

    Texture2D * bgTex = nullptr;            // 背景テクスチャ
    Texture2D * folderTex = nullptr;        // フォルダテクスチャ（2 つのフォルダで共有）
    Texture2D * frameTex = nullptr;         // 枠テクスチャ
    Texture2D * beginTex = nullptr;         // はじめから文字テクスチャ
    Texture2D * continueTex = nullptr;      // つづきから文字テクスチャ

    C_Frame * p_frame = nullptr;                // 選択枠

    // ---------- 遊びに来るキャラクター（Live2D） ----------
    C_TitleVisitor visitor;                     // ゲームの進行度に合わせて、ときどき画面に出てくる
    int visitorEditIndex = 0;                   // デバッグ画面で編集中のアニメーション
    bool isVisitorDirty = false;                // 変更がまだファイルに保存されていないか
    std::string visitorSaveMessage;             // 保存結果の表示用メッセージ
    char visitorNameBuffer[64] = {};            // 名前を変えるときの入力欄
    void DrawVisitorEditor( );                  // デバッグ画面：遊びに来るキャラクターの設定


    C_GameObject * bgObject = nullptr;          // 背景オブジェクト
    C_GameObject * folderObj_1 = nullptr;       // フォルダオブジェクト（1 つ目）
    C_GameObject * folderObj_2 = nullptr;       // フォルダオブジェクト（2 つ目）
    C_GameObject * beginObj = nullptr;          // はじめから文字オブジェクト
    C_GameObject * continueObj = nullptr;       // つづきから文字オブジェクト
    C_GameObject * selectedObject = nullptr;    // 選択中のオブジェクト（デバッグモードでクリックしたもの）

    // ---------- タイトルメニュー ----------
    C_TitleMenu menu;                                       // 選択状態と選び方のルール
    C_InputActions inputActions;                            // 上下・決定・戻るのキーの割り当て
    C_GameObject * beginFolder = nullptr;                   // 「はじめから」のフォルダ（空のフォルダ）
    C_GameObject * continueFolder = nullptr;                // 「つづきから」のフォルダ（中身の入ったフォルダ）
    DirectX::SimpleMath::Vector2 frameOffset = {0,0};       // 選択枠をフォルダからどれだけずらして置くか
    bool debugShowContinue = false;                         // デバッグ用：セーブデータが無くても「つづきから」を出す

    // ---------- 次のシーンへの移り変わり ----------
    // 決定したら暗転と BGM のフェードアウトを同じ秒数で始め、暗くなりきったらシーンを切り替える
    C_ScreenTransition transition;
    bool isLeaving = false;                     // 暗転中か（入力は受け付けない）
    float leaveTime = 0.8f;                     // 暗転にかける秒数
    enum class LeaveTo { Prologue, Select };    // 暗転のあとに移るシーン（Prologue：プロローグ、Select：セレクトシーン）
    LeaveTo leaveTo = LeaveTo::Prologue;        // 今回の移り先
    void StartLeaving( LeaveTo to );            // 暗転と BGM のフェードアウトを始める

    // ---------- 画面の状態 ----------
    // Menu       … タイトルメニュー（はじめから・つづきから）
    // SaveSelect … セーブデータ選択（つづきからを決定したとき。Backspace でメニューに戻る）
    // どちらの画面でも、タイトルの BGM はそのまま流し続ける
    enum class TitleState { Menu, SaveSelect };
    TitleState state = TitleState::Menu;    // 今の画面

    // ---------- セーブデータ選択 ----------
    C_SaveSelection saveSelection;      // 選択状態と選び方のルール
    C_SaveSelectionView saveView;       // 描画
    void OpenSaveSelect( );             // セーブデータを読み込んで、選択画面に切り替える
    void UpdateSaveSelectInput( );      // 上下・決定・戻る

    bool UpdateMenuInput( );        // 上下・決定。シーンを切り替えたら true
    void UpdateMenuView( );         // 「つづきから」の表示と、選択枠の位置
    void UpdateDebugEditor( );      // F1：配置の編集
    bool HasAnySaveData( )const;    // 「つづきから」を出すか

    C_UVAnimator * selectedAnim = nullptr;              // アニメーション管理クラス（選択中のオブジェクトのもの。無ければ nullptr）
    DirectX::SimpleMath::Vector2 dragOffset = {0,0};    // クリック位置とオブジェクト中心のずれ

    C_GameObject * PickObjectFromClick( );      // クリックしたオブジェクトを返す関数

    // テクスチャ読み込み + クリック判定用オブジェクト生成をまとめて行うヘルパー関数
    // outTexには生成したTexture2Dのポインタを、戻り値には生成したC_GameObjectのポインタを渡す
    C_GameObject * CreateTextureObject(
        Texture2D *& outTex,                            // 作った画像を入れる先（& なので、呼んだ側の変数に直接入る）
        const char * texturePath,                       // 画像のファイル
        const std::string & saveID,                     // 位置を保存するときの名前
        DirectX::SimpleMath::Vector3 pos,               // 位置
        DirectX::SimpleMath::Vector3 scale,             // 大きさ
        DirectX::SimpleMath::Color color = {1,1,1,1}    // 色（省略したら白 = 画像のまま）
    );

    void SavePositions( );      // 部品の位置・大きさ・色をファイルに保存する
    void LoadPositions( );      // 保存した位置・大きさ・色を読み込んで反映する

    public:
    C_TitleScene( ){};      // コンストラクタ（何もしない。準備は Init で行う）
    ~C_TitleScene( ){};     // デストラクタ（何もしない。片付けは Uninit で行い、objects は親クラスが消す）

    bool CountsPlayTime( )const override{ return false; }       // タイトルにいる間はプレイ時間を数えない

    void Init( ) override;                              // 初期化
    void Update( )override;                             // 更新
    void Draw( )override;                               // 描画
    void Uninit( )override;                             // 終了
    void UIadjustmentSystem( C_UVAnimator* target);     // デバッグモード：選んだ部品を ImGui で調整する
};