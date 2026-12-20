#include "input.h"
#include "Camera.h"
#include "Application.h"
#include "C_AutoTest.h"     // 自動テスト（押したことにしたキーの表）

HWND g_hWnd = nullptr;
POINT g_prevMousePos = {0,0};

Input* Input::m_Instance = {};


void Input::Create()
{
	if (m_Instance)return;
	m_Instance = new Input;

	m_Instance->VibrationTime = 0;

}

void Input::Update()
{
	// 前フレームの状態を保存
	memcpy(m_Instance->keyState_old,m_Instance->keyState,sizeof(m_Instance->keyState));

#ifdef GAME_DEBUG_MODE
	// 自動テスト中なら（Debug ビルドだけ）
	if (C_AutoTest::IsRunning())
	{
		// 本物のキーボードは読まずに、自動テストが押したことにしたキーの表を写す（別の作業で打ったキー・マウスは混ざらない）
		memcpy(m_Instance->keyState, C_AutoTest::GetKeyState(), sizeof(m_Instance->keyState));
	}
	// 自動テストでなければ
	else
#endif
	{
		//キー入力を更新
		BOOL hr = GetKeyboardState(m_Instance->keyState);

		if(!hr)
		{
			OutputDebugStringA("GetKeyboardState FAILED_");
		}
	}

	// もし、今入力されて過去に入力されていなければ、ログを出力する
	if(m_Instance->keyState[VK_RETURN] & 0x80&&
		!(m_Instance->keyState_old[VK_RETURN]&0x80))
	{
		// でている
		OutputDebugStringA("ENTER TRIGGER\n");
	}
	
	//コントローラー入力を更新(XInput)
	XInputGetState(0, &(m_Instance->controllerState));

	//振動継続時間をカウント
	if (m_Instance->VibrationTime > 0) {
		m_Instance->VibrationTime--;
		if (m_Instance->VibrationTime == 0) { //振動継続時間が経った時に振動を止める
			XINPUT_VIBRATION vibration;
			ZeroMemory(&vibration, sizeof(XINPUT_VIBRATION));
			vibration.wLeftMotorSpeed = 0;
			vibration.wRightMotorSpeed = 0;
			XInputSetState(0, &vibration);
		}
	}

}

void Input::Release()
{
	//振動を終了させる
	XINPUT_VIBRATION vibration;
	ZeroMemory(&vibration, sizeof(XINPUT_VIBRATION));
	vibration.wLeftMotorSpeed = 0;
	vibration.wRightMotorSpeed = 0;
	XInputSetState(0, &vibration);

	//解放
	if (m_Instance)
	{
		delete m_Instance;
		m_Instance = NULL;
	}
}

// 現在のキー状態だけを更新
void Input::RawUpdate()
{
	// キー入力を更新
	// この処理が現在のキー入力を取得している
	BOOL hr = GetKeyboardState(m_Instance->keyState);

	// もし、今入力されて過去に入力されていなければ、ログを出力する
	if(m_Instance->keyState[VK_RETURN] & 0x80 &&
		!(m_Instance->keyState_old[VK_RETURN] & 0x80))
	{
		// でている
		OutputDebugStringA("ENTER TRIGGER\n");
	}


}

// 前フレームの状態を保持
void Input::FrameUpdate()
{
	// 前のフレームの状態を保持
	memcpy(m_Instance->keyState_old,m_Instance->keyState,sizeof(m_Instance->keyState));
}

//キー入力
bool Input::GetKeyPress(int key) //プレス
{
	return m_Instance->keyState[key] & 0x80;
}
bool Input::GetKeyTrigger(int key) //トリガー
{
	return (m_Instance->keyState[key] & 0x80) && !(m_Instance->keyState_old[key] & 0x80);
}
bool Input::GetKeyRelease(int key) //リリース
{
	return !(m_Instance->keyState[key] & 0x80) && (m_Instance->keyState_old[key] & 0x80);
}

//左アナログスティック
DirectX::XMFLOAT2 Input::GetLeftAnalogStick(void)
{
	SHORT x = m_Instance->controllerState.Gamepad.sThumbLX; // -32768～32767
	SHORT y = m_Instance->controllerState.Gamepad.sThumbLY; // -32768～32767

	DirectX::XMFLOAT2 res = {};
	res.x = x / 32767.0f; //-1～1
	res.y = y / 32767.0f; //-1～1
	return res;
}

//右アナログスティック
DirectX::XMFLOAT2 Input::GetRightAnalogStick(void)
{
	SHORT x = m_Instance->controllerState.Gamepad.sThumbRX; // -32768～32767
	SHORT y = m_Instance->controllerState.Gamepad.sThumbRY; // -32768～32767

	DirectX::XMFLOAT2 res = {};
	res.x = x / 32767.0f; //-1～1
	res.y = y / 32767.0f; //-1～1
	return res;
}

//左トリガー
float Input::GetLeftTrigger(void)
{
	BYTE t = m_Instance->controllerState.Gamepad.bLeftTrigger; // 0～255
	return t / 255.0f;
}
//右トリガー
float Input::GetRightTrigger(void)
{
	BYTE t = m_Instance->controllerState.Gamepad.bRightTrigger; // 0～255
	return t / 255.0f;
}

//ボタン入力
bool Input::GetButtonPress(WORD btn) //プレス
{
	return (m_Instance->controllerState.Gamepad.wButtons & btn) != 0;
}
bool Input::GetButtonTrigger(WORD btn) //トリガー
{
	return (m_Instance->controllerState.Gamepad.wButtons & btn) != 0 && (m_Instance->controllerState_old.Gamepad.wButtons & btn) == 0;
}
bool Input::GetButtonRelease(WORD btn) //リリース
{
	return (m_Instance->controllerState.Gamepad.wButtons & btn) == 0 && (m_Instance->controllerState_old.Gamepad.wButtons & btn) != 0;
}

DirectX::XMFLOAT2 Input::GetMouseWorldPos( void )
{
    POINT p;
    GetCursorPos( &p );				// スクリーン座標を取得
    ScreenToClient( Application::GetWindow(),&p );	// ウィンドウ内のローカル座標

	// カメラと同じ基準解像度を使う
	const float baseWidth = 1280.0f;
	const float baseHeight = 720.0f;

	// 実際のウィンドウサイズに対するマウスの位置の割合を計算し
	// それを基準解像度に当てはめることで実サイズにかかわらず正しい座標を得る
	float actualWidth = static_cast<float>(Application::GetWidth());
	float actualHeight = static_cast<float>(Application::GetHeight());

	float ratioX = static_cast<float>(p.x) / actualWidth;
	float ratioY = static_cast<float>(p.y) / actualHeight;

	DirectX::SimpleMath::Vector2 res;
	res.x = (ratioX * baseWidth) - baseWidth / 2.0f;
	res.y = baseHeight / 2.0f - (ratioY * baseHeight);

	// カメラのオフセット分を加算して実際のワールド座標に補正
	DirectX::SimpleMath::Vector3 camOffset = g_Camera.GetOffset2D( );
    res.x += camOffset.x;
    res.y += camOffset.y;

	return res;
}

DirectX::XMFLOAT2 Input::GetMousePos( void )
{
	POINT p;
    GetCursorPos( &p );				// スクリーン座標を取得
    ScreenToClient( g_hWnd,&p );	// ウィンドウ内のローカル座標

	DirectX::XMFLOAT2 res = {};
    res.x = static_cast<float>(p.x);
    res.y = static_cast<float>(p.y);
    return res;
}

//振動
void Input::SetVibration(int frame, float powor)
{
	// XINPUT_VIBRATION構造体のインスタンスを作成
	XINPUT_VIBRATION vibration;
	ZeroMemory(&vibration, sizeof(XINPUT_VIBRATION));

	// モーターの強度を設定（0～65535）
	vibration.wLeftMotorSpeed = (WORD)(powor * 65535.0f);
	vibration.wRightMotorSpeed = (WORD)(powor * 65535.0f);
	XInputSetState(0, &vibration);

	//振動継続時間を代入
	m_Instance->VibrationTime = frame;
}