#include <chrono>
#include <thread>
#include <fstream>
#include <cstdio>

#include "Application.h"
//#include ".h"
#include "C_Game.h"
#include "input.h"
#include "Renderer.h"
#include "system/imgui/imgui.h"
#include "system/imgui/imgui_impl_win32.h"
#include "system/imgui/imgui_impl_dx11.h"
#include "sound.h"
#include "C_OptionSystem.h"
#include "C_TextEncodingHelper.h"
#include "C_EditorView.h"           // デバッグ画面のエディタの見た目（ゲームの絵を ImGui の中に表示する）
#include "C_AutoTest.h"             // 自動テスト（Debug ビルドだけ）
#include "C_GameTime.h"             // 自動テスト中は 1 フレームの時間を決める
#include <shellapi.h>               // CommandLineToArgvW（起動オプションを言葉に分ける）
#pragma comment(lib, "Shell32.lib") // CommandLineToArgvW を使うために必要

// ウィンドウクラス名（内部でしか使わないので ASCII のみにしている）
// ※ /utf-8 でコンパイルすると TEXT("日本語") は UTF-8 のバイト列になる。
// 　x64 はマルチバイト文字セットなので A 版の API がそれを Shift-JIS として読んでしまい、
// 　ウィンドウの登録・生成に失敗していた
const auto ClassName = TEXT("DX22_01_plane_WindowClass");
// ウィンドウ名（日本語なのでワイド文字列で持ち、SetWindowTextW で設定する）
const wchar_t* const WindowName = L"現在のFPS数";

// ImGui の初期化が済んでいるか（初期化前に失敗したとき、終了処理で ImGui を触らないため）
static bool s_isImGuiInitialized = false;

// 自動テストで起動したか（--autotest が付いていたか。Debug ビルドだけ true になる）
// 手順ファイルが読めなかったときも true のまま（ウィンドウを手前に出さずに、すぐ閉じるため）
static bool s_isAutoTest = false;

#ifdef GAME_DEBUG_MODE
// =============================================================================================================================================
// 起動オプションから、自動テストの手順ファイルの場所を探す（--autotest 手順.txt）
// 見つからなければ空の文字列を返す
// =============================================================================================================================================
static std::wstring FindAutoTestPath()
{
    int argc = 0;                                                   // 言葉の数
    LPWSTR * argv = CommandLineToArgvW(GetCommandLineW(), &argc);   // 起動オプションを言葉に分ける（空白で区切る。"" で囲めば空白も入れられる）
    std::wstring path;                                              // 見つかった場所

    // 言葉の数だけ（最後の 1 つは、後ろに場所が続かないので見ない）
    for (int i = 1; argv != nullptr && i < argc - 1; i++)
    {
        // --autotest なら
        if (wcscmp(argv[i], L"--autotest") == 0)
        {
            path = argv[i + 1];     // 次の言葉が手順ファイルの場所
            break;
        }
    }

    LocalFree(argv);    // CommandLineToArgvW が用意したメモリを返す
    return path;
}
#endif

// 初期化の途中で失敗した理由を出力する（デバッガの出力ウィンドウと標準エラーの両方）
static void ReportInitError(const char* step)
{
    char buf[256];
    sprintf_s(buf, "[InitApp] %s failed (GetLastError = %lu)\n", step, GetLastError());
    OutputDebugStringA(buf);
    fputs(buf, stderr);
}

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler( HWND hWnd,UINT msg,WPARAM wParam,LPARAM lParam );

HINSTANCE  Application::m_hInst;   // インスタンスハンドル
HWND       Application::m_hWnd;    // ウィンドウハンドル
uint32_t   Application::m_Width;   // ウィンドウの横幅
uint32_t   Application::m_Height;  // ウィンドウの縦幅

//-----------------------------------------------------------------------------
// コンストラクタ
//-----------------------------------------------------------------------------
Application::Application(uint32_t width,uint32_t height)
{
    m_Height = height;
    m_Width = width;

    timeBeginPeriod(1); //タイマー精度を1ミリ秒に設定
}

//-----------------------------------------------------------------------------
// デストラクタ
//-----------------------------------------------------------------------------
Application::~Application()
{
    timeEndPeriod(1); // タイマー精度を元に戻す
}

//-----------------------------------------------------------------------------
// 実行
//-----------------------------------------------------------------------------
void Application::Run()
{
    //初期化
    bool okfg = InitApp();
    if(okfg) { MainLoop(); }

    UninitApp(); // 終了処理
}



//-----------------------------------------------------------------------------
// 初期化処理
//-----------------------------------------------------------------------------
bool Application::InitApp()
{
#ifdef GAME_DEBUG_MODE
    std::wstring autoTestPath = FindAutoTestPath();     // --autotest の手順ファイル（無ければ空）
    // 手順ファイルの場所が書かれていれば
    if (!autoTestPath.empty())
    {
        s_isAutoTest = true;                    // 自動テストで起動した
        C_AutoTest::Start(autoTestPath);        // 手順ファイルを読む（読めなければ、すぐ終わる合図が立つ）
        C_GameTime::SetFixedStep(true);         // 1 フレームの時間を 1/60 秒に決める
    }
#endif

    // 自動テスト中でなければ（自動テスト中は、前に書いたフォントの一覧をそのまま読む）
    if (!C_AutoTest::SkipSave("save/font_names.txt"))
    {
        auto installedFonts = g_FontNames.GetInstalledJapaneseFontNames();      // PC に入っている日本語フォントの名前

        std::ofstream ofs("save/font_names.txt");       // 一覧を書くファイル
        // フォントの数だけ
        for (auto& name : installedFonts)
        {
            ofs << name << "\n";        // 1 行に 1 つ書く
        }

        ofs.close();        // 閉じる（このあと Load で読むので、ここで書き終える）
    }

    g_FontNames.Load("save/font_names.txt");

    // インスタンスハンドルを取得
    auto hInst = GetModuleHandle(nullptr);
    if(hInst == nullptr)
    {
        ReportInitError("GetModuleHandle");
        return false;
    }

    // ウィンドウの設定
    WNDCLASSEX wc = {};
    wc.cbSize = sizeof(WNDCLASSEX);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hIcon = LoadIcon(hInst,IDI_APPLICATION);
    wc.hCursor = LoadCursor(hInst,IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_BACKGROUND);
    wc.lpszMenuName = nullptr;
    wc.lpszClassName = ClassName;
    wc.hIconSm = LoadIcon(hInst,IDI_APPLICATION);

    // ウィンドウの登録
    if(!RegisterClassEx(&wc))
    {
        ReportInitError("RegisterClassEx");
        return false;
    }

    // インスタンスハンドル設定
    m_hInst = hInst;

    // ウィンドウのサイズを設定
    RECT rc = {};
    rc.right = static_cast<LONG>(m_Width);
    rc.bottom = static_cast<LONG>(m_Height);

    // ウィンドウサイズを調整
    auto style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
    AdjustWindowRect(&rc,style,FALSE);

    // ウィンドウを生成
    m_hWnd = CreateWindowEx(
        0,
        //        WS_EX_TOPMOST,
        ClassName,
        TEXT(""),       // タイトルは生成後に SetWindowTextW で日本語を設定する
        style,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        rc.right - rc.left,
        rc.bottom - rc.top,
        nullptr,
        nullptr,
        m_hInst,
        nullptr);

    if(m_hWnd == nullptr)
    {
        ReportInitError("CreateWindowEx");
        return false;
    }

    // ウィンドウのタイトルを設定（日本語なのでワイド文字版を使う）
    SetWindowTextW(m_hWnd, WindowName);

    //g_pSwapChain->SetFullscreenState(TRUE, NULL);
    //SetWindowLongPtr(m_hWnd,GWL_STYLE,WS_POPUP | WS_MINIMIZEBOX);
    ////ディスプレイ解像度を取得
    //int screenWidth = GetSystemMetrics(SM_CXSCREEN);
    //int screenHeight = GetSystemMetrics(SM_CYSCREEN);
    //SetWindowPos(m_hWnd,HWND_TOP,0,0,screenWidth,screenHeight,SWP_FRAMECHANGED | SWP_SHOWWINDOW);

    // 自動テストなら
    if (s_isAutoTest)
    {
        ShowWindow(m_hWnd, SW_SHOWMINNOACTIVE);     // 最小化して表示し、手前に出さない（ほかの作業の入力を奪わない）
    }
    // ふつうに起動したなら
    else
    {
        // ウィンドウを表示
        ShowWindow(m_hWnd,SW_SHOWNORMAL);

        // ウィンドウを更新
        UpdateWindow(m_hWnd);

        // ウィンドウにフォーカスを設定
        SetFocus(m_hWnd);
    }

    g_hWnd = m_hWnd;

    Input::Create();

    Renderer::Init();

    g_Sound.Init( );
    g_Sound.LoadVolumeSettings( );

    g_OptionSystem.Init( );

    g_FontNames.Load("save/font_names.txt");

    // imgui初期化
    ImGui::CreateContext( );
    ImGui_ImplWin32_Init( m_hWnd );

    ImGuiIO& io = ImGui::GetIO();

    // 自動テスト中なら（ウィンドウの位置は読むが、閉じるときに imgui.ini へ書かない）
    if (C_AutoTest::SkipSave("imgui.ini"))
    {
        ImGui::LoadIniSettingsFromDisk(io.IniFilename);     // 今までのウィンドウの位置を読む
        io.IniFilename = nullptr;                           // 名前を消すと、ImGui は自分で保存しなくなる
    }

    // 実際に画面上で使う可能性のある文字列をすべて集めて、
    // 必要な文字範囲を動的に生成する
    ImFontGlyphRangesBuilder builder;
    builder.AddRanges(io.Fonts->GetGlyphRangesJapanese());

    for(int i = 0; i < g_FontNames.Count(); i++)
    {
        builder.AddText(g_FontNames.Get(i));
    }

    static ImVector<ImWchar> ranges;
    builder.BuildRanges(&ranges);

    ImFont* font=io.Fonts->AddFontFromFileTTF(
        "C:\\Windows\\Fonts\\YuGothM.ttc",
        18.0f,
        nullptr,
        ranges.Data
    );

    if (font == nullptr)
    {
        OutputDebugStringW(L"日本語フォントの読み込みに失敗\n");
    }

    // エディタの見出し用の大きなフォント（太字）
    // 大きな文字は画像が大きくなるので、見出しに使う文字だけを入れる
    ImFontGlyphRangesBuilder headerBuilder;                     // 入れる文字の一覧を作る道具
    headerBuilder.AddText(C_EditorView::HEADER_GLYPHS);         // 見出し・タブ・編集項目の名前に使う文字
    static ImVector<ImWchar> headerRanges;                      // 入れる文字の範囲（フォントの画像を作るまで残すため static）
    headerBuilder.BuildRanges(&headerRanges);                   // 範囲にする
    ImFont* headerFont = io.Fonts->AddFontFromFileTTF(
        "C:\\Windows\\Fonts\\YuGothB.ttc",                      // 游ゴシックの太字
        48.0f,                                                  // 大きさ（描くときに縮めて使う）
        nullptr,
        headerRanges.Data
    );
    C_EditorView::SetHeaderFont(headerFont);                    // 覚える（読み込めなければ nullptr で、ふつうのフォントで描く）

    C_EditorView::ApplyTheme();                                 // ImGui の色をエディタ用にする（灰色・藍色・黄色）

    ImGui_ImplDX11_Init(Renderer::GetDevice(), Renderer::GetDeviceContext());
    s_isImGuiInitialized = true;


    // 正常終了
    return true;

}

//-----------------------------------------------------------------------------
// 終了処理
//-----------------------------------------------------------------------------
void Application::UninitApp()
{
    // ImGui は初期化できていたときだけ終了する
    // （初期化前に失敗したまま Shutdown を呼ぶと、ImGui 内部の assert で止まる）
    if(s_isImGuiInitialized)
    {
        ImGui_ImplDX11_Shutdown( );
        ImGui_ImplWin32_Shutdown( );
        ImGui::DestroyContext( );
        s_isImGuiInitialized = false;
    }

    g_Sound.Uninit( );
    g_OptionSystem.Uninit( );

    // ウィンドウの登録を解除
    if(m_hInst != nullptr)
    {
        UnregisterClass(ClassName,m_hInst);
    }

    m_hInst = nullptr;
    m_hWnd = nullptr;
    Input::Release();
}

//-----------------------------------------------------------------------------
// メインループ
//-----------------------------------------------------------------------------
void Application::MainLoop()
{
    MSG msg = {};

    //// ゲームオブジェクト
    C_Game game;


    // ゲーム初期化処理
    game.Init();

    // 自動テストなら
    if (s_isAutoTest)
    {
        g_Sound.SetMasterVolume(0.0f);      // 音を消す（音量の設定ファイルには書かないので、ふつうに起動すれば元の音量）
    }

    // FPS計測用変数
    int fpsCounter = 0;
    long long oldTick = GetTickCount64(); // 前回計測時の時間
    long long nowTick = oldTick; // 今回計測時の時間

    // FPS固定用変数
    LARGE_INTEGER liWork; // workがつく変数は作業用変数
    long long frequency;// どれくらい細かく時間をカウントできるか
    QueryPerformanceFrequency(&liWork);
    frequency = liWork.QuadPart;
    // 時間（単位：カウント）取得
    QueryPerformanceCounter(&liWork);
    long long oldCount = liWork.QuadPart;// 前回計測時の時間
    long long nowCount = oldCount;// 今回計測時の時間


    // ゲームループ
    while(1)
    {
        // 新たにメッセージがあれば
        if(PeekMessage(&msg,NULL,0,0,PM_REMOVE))
        {
            // ウィンドウプロシージャにメッセージを送る
            TranslateMessage(&msg);
            DispatchMessage(&msg);

            // 「WM_QUIT」メッセージを受け取ったらループを抜ける
            if(msg.message == WM_QUIT) {
                break;
            }
        }

        else
        {
            //Input::FrameUpdate();       // 前フレームのキー入力状態を取得

            ImGui_ImplDX11_NewFrame( );
            ImGui_ImplWin32_NewFrame( );
            ImGui::NewFrame( );

            Renderer::DrawStart();

            QueryPerformanceCounter(&liWork);// 現在時間を取得
            nowCount = liWork.QuadPart;

            //Input::RawUpdate();     // 現在のキー入力を取得

#ifdef GAME_DEBUG_MODE
            C_AutoTest::Update();   // 自動テストの命令を 1 フレーム分進める（Input::Update より前に、押したことにするキーを決める）
#endif

            Input::Update();

            C_EditorView::BeginFrame();     // エディタを出していれば、ゲーム画面・プレビュー画面のキャンバスを用意する

            game.Update();      // ゲーム更新

            // エディタを出していれば（デバッグ画面）
            if (C_EditorView::IsActive())
            {
                C_EditorView::BeginGameDraw();      // ゲームの絵はキャンバスに描く（ImGui の中に縮小して表示する）
                game.Draw();                        // ゲーム描画
                C_EditorView::EndGameDraw();        // 画面に戻して灰色で塗る
            }
            // 出していなければ
            else
            {
                game.Draw();        // ゲーム描画（そのまま画面に描く）
            }

            // ImGui描画
            //DebugUI ();
            ImGui::Render( );
            ImGui_ImplDX11_RenderDrawData( ImGui::GetDrawData( ) );

#ifdef GAME_DEBUG_MODE
            std::string shotPath;       // 自動テストで保存する画面のファイル名
            // 自動テストに画面を保存する頼みがあれば（Present の前に読む。Present のあとの画面の板は、中身が決まっていない）
            if (C_AutoTest::TakeShotRequest(shotPath))
            {
                bool ok = Renderer::SaveBackBufferPng(std::wstring(shotPath.begin(), shotPath.end()));     // PNG で保存する（名前は英数字だけなので、1 文字ずつ wstring にしてよい）
                C_AutoTest::ReportShot(shotPath, ok);       // 結果をログに書く
            }
#endif

            Renderer::DrawEnd();

#ifdef GAME_DEBUG_MODE
            // 自動テストの手順が終わったら
            if (C_AutoTest::IsFinished())
            {
                DestroyWindow(m_hWnd);      // 確認を出さずに閉じる（「終了しますか？」は WM_CLOSE で出るので、それを通らない）
            }
#endif

            fpsCounter++; // ゲーム処理を実行したら＋１する
            oldCount = nowCount;

        }
    }

    // ゲーム終了処理
    game.Uninit();

    C_AutoTest::End();      // 自動テストのログを閉じる（シーンの終了で止めた保存も書き終えてから。自動テストでなければ何もしない）
}

//-----------------------------------------------------------------------------
// ウィンドウプロシージャ
//-----------------------------------------------------------------------------
LRESULT CALLBACK Application::WndProc(HWND hWnd,UINT uMsg,WPARAM wParam,LPARAM lParam)
{
    static bool isFullscreen = false;
    static bool isMessageBoxShowed = false;

    static uint32_t windowedWidth = 0;
    static uint32_t windowedHeight = 0;

    if(ImGui_ImplWin32_WndProcHandler( hWnd,uMsg,wParam,lParam ))
    {
        return true;
    }

    switch(uMsg)
    {
        case WM_DESTROY:// ウィンドウ破棄のメッセージ
            PostQuitMessage(0);// 「WM_QUIT」メッセージを送る　→　アプリ終了
            break;

        case WM_CLOSE:  // 「x」ボタンが押されたら
        {
            int res = MessageBoxW(hWnd,L"終了しますか？",L"確認",MB_OKCANCEL);   // 日本語なのでワイド文字版
            if(res == IDOK) {
                DestroyWindow(hWnd);  // 「WM_DESTROY」メッセージを送る
            }
        }
        break;

        case WM_KEYDOWN: //キー入力があったメッセージ

            if(LOWORD(wParam) == VK_ESCAPE)
            { //入力されたキーがESCAPEなら
                PostMessage(hWnd,WM_CLOSE,wParam,lParam);//「WM_CLOSE」を送る
            }

            else if(LOWORD(wParam) == VK_F11)
            {
                isFullscreen = !isFullscreen;           // フルスクリーン状態に

                //Renderer::SetFullscreen(isFullscreen);  // 今はフルスクリーンかどうかの返答

                // フルスクリーン側の処理
                if(isFullscreen) 
                {
                    // フルスクリーン化する前に、元のウィンドウサイズを保存
                    windowedWidth = m_Width;
                    windowedHeight = m_Height;

                    //フルスクリーンに切り替え
                    //g_pSwapChain->SetFullscreenState(TRUE, NULL);
                    //ShowWindow(hWnd, SW_MAXIMIZE);

                    // 疑似フルスクリーンモードに変更
                    // 最大化　＋　スタイル変更
                    SetWindowLongPtr(hWnd, GWL_STYLE, WS_POPUP | WS_MINIMIZEBOX); // ウィンドウ枠を削除

                    // ディスプレイ解像度を取得
                    int screenWidth = GetSystemMetrics(SM_CXSCREEN);
                    int screenHeight = GetSystemMetrics(SM_CYSCREEN);
                    SetWindowPos(hWnd, HWND_TOP, 0, 0, screenWidth, screenHeight, SWP_FRAMECHANGED | SWP_SHOWWINDOW);

                    ShowWindow(hWnd,SW_MAXIMIZE);

                    std::this_thread::sleep_for(std::chrono::milliseconds(10));

                    RECT rc;
                    GetClientRect(hWnd,&rc);
                    m_Width = rc.right - rc.left;
                    m_Height = rc.bottom - rc.top;
                    Renderer::ResizeWindow(rc.right - rc.left,rc.bottom - rc.top);
                }

                else 
                {
                    //ウィンドウモードに戻す
                    //g_pSwapChain->SetFullscreenState(FALSE, NULL);
                    //ShowWindow(hWnd, SW_RESTORE);

                    // 通常ウィンドウに戻す
                    SetWindowLongPtr(hWnd, GWL_STYLE, WS_OVERLAPPEDWINDOW); // ウィンドウ枠を戻す
                    SetWindowPos(hWnd, HWND_TOP, 0, 0, m_Width, m_Height, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
                    ShowWindow(hWnd,SW_RESTORE);

                    // 元のサイズに戻す
                    m_Width = windowedWidth;
                    m_Height = windowedHeight;
                    Renderer::ResizeWindow( m_Width,m_Height );
                }
            }
            break;

            case WM_ACTIVATE:
                if(wParam == WA_INACTIVE) {
                    if(isFullscreen && !isMessageBoxShowed) {
                        ShowWindow(hWnd,SW_MINIMIZE);
                    }
                }
                return DefWindowProc(hWnd,uMsg,wParam,lParam);

            case WM_SIZE://ウィンドウサイズに変更があったメッセージ
                if(wParam != SIZE_MINIMIZED)
                {
                    int width = LOWORD(lParam);
                    int height = HIWORD(lParam);
                    Renderer::ResizeWindow(width,height);
                }
                break;

        default:
            // 受け取ったメッセージに対してデフォルトの処理を実行
            return DefWindowProc(hWnd,uMsg,wParam,lParam);
            break;
    }

    return 0;
}

