#include "Renderer.h"
#include "Camera.h"
#include "Application.h"
#include "Input.h"

float m_CameraDirection = 0.0f;
float m_CameraPitch = 0.0f;
Camera g_Camera;

using namespace DirectX::SimpleMath;

//=======================================
//初期化処理
//=======================================
void Camera::Init()
{
	m_Position = Vector3(0.0f, 45.0f, -20.0f);

	m_Target = Vector3(0.0f, 0.0f, 0.0f);
	m_CameraPitch = 0.0f;
	m_CameraDirection = 3.14f;
}


//=======================================
//更新処理
//=======================================
void Camera::Update()
{
	// 右ボタンを押している間、カメラを回転させる
	if(Input::GetKeyTrigger(VK_RBUTTON))
	{
		// 基準点を記録
		GetCursorPos(&g_prevMousePos);
		ScreenToClient(g_hWnd,&g_prevMousePos);
	}

	// 右ボタンを押している間、カメラを回転させる
	if(Input::GetKeyPress(VK_RBUTTON))
	{
		POINT currentMouse;

		// 現在のマウス座標を取得(画面の絶対座標)
		GetCursorPos(&currentMouse);

		// 画面座標　→　ウィンドウ内のローカル座標に変換
		ScreenToClient(g_hWnd,&currentMouse);

		// マウスの横移動量(前フレームとの差分)を求める
		float dx = currentMouse.x - g_prevMousePos.x;
		float dy = currentMouse.y - g_prevMousePos.y;

		// 横移動量に応じてカメラの向き(角度)を変化させる
		// [+=]なので角度を累積して回転する
		m_CameraDirection += dx * 0.003f;
		m_CameraPitch += dy * 0.003f;

		// 上下回転の制限(真下、真上にいきすぎないように)
		const float pitchMin = -0.5f;
		const float pitchMax = 1.2f;

		if(m_CameraPitch < pitchMin)
		{
			m_CameraPitch = pitchMin;
		}

		if(m_CameraPitch > pitchMax)
		{
			m_CameraPitch = pitchMax;
		}
		
		// 今回の座標を「前フレームの座標」として記録
		g_prevMousePos = currentMouse;
	}

	else
	{
		// 右ボタンを押していたかどうかを覚えておくフラグ
		static bool wasPressed = false;

		if(wasPressed)
		{
			// 離した瞬間に初期化

			// マウスの前回位置を現在位置で初期化
			// 次に右ボタンを押したときにマウス移動量(dx)が大きくならず、角度が飛ばないようにする
			GetCursorPos(&g_prevMousePos);
			ScreenToClient(g_hWnd,&g_prevMousePos);
		}

		// 右ボタンを離したことを記録
		wasPressed = false;
	}

	// カメラ距離
	float radius = 60.0f;

	// 回転角度を使ってカメラ位置を決定(座標方式)

	// カメラの位置を更新
	//Vector3 pos = m_Target;
	//pos.x += sin(m_CameraDirection) * 50;
	//pos.y += 20;
	//pos.z += cos(m_CameraDirection) * 50;

	//m_Position = pos;

	Vector3 pos = m_Target;
	pos.x = m_Target.x+cos(m_CameraPitch)*sin(m_CameraDirection) * radius;
	pos.y = m_Target.y + sin(m_CameraPitch) * radius + 20;
	pos.z = m_Target.z + cos(m_CameraPitch) * cos(m_CameraDirection) * radius;

	m_Position = pos;
}

//=======================================
//描画処理
//=======================================
void Camera::SetCamera(int mode)
{
	// 3D
	if(mode == 0)
	{
		// ビュー変換後列作成
		Vector3 up = Vector3(0.0f,1.0f,0.0f);
		m_ViewMatrix = DirectX::XMMatrixLookAtLH(m_Position,m_Target,up); //左手系

		Renderer::SetViewMatrix(&m_ViewMatrix);

		////プロジェクション行列の生成
		//constexpr float fieldOfView = DirectX::XMConvertToRadians(45.0f);    // 視野角

		//float aspectRatio = static_cast<float>(Application::GetWidth()) / static_cast<float>(Application::GetHeight());	// アスペクト比	
		//float nearPlane = 1.0f;       // ニアクリップ
		//float farPlane = 1000.0f;      // ファークリップ

		////プロジェクション行列の生成
		//Matrix projectionMatrix = DirectX::XMMatrixPerspectiveFovLH(fieldOfView,aspectRatio,nearPlane,farPlane);	//左手系


		//Renderer::SetProjectionMatrix(&projectionMatrix);

		float worldWidth = 1280.0f;
		float worldHeight = 720.0f;

		float nearPlane = 1.0f;
		float farPlane = 1000.0f;

		Matrix projectionMatrix =
			DirectX::XMMatrixOrthographicLH(worldWidth,worldHeight,nearPlane,farPlane);

		Renderer::SetProjectionMatrix(&projectionMatrix);
	}

	// 2D
	else if(mode == 1)
	{
		// ビュー変換後列作成
		Vector3 pos = Vector3(0.0f,0.0f,-10.0f) + m_Offset2D;
		Vector3 tgt = Vector3(0.0f,0.0f,0.0f) + m_Offset2D;
		Vector3 up = Vector3(0.0f,1.0f,0.0f);
		m_ViewMatrix = DirectX::XMMatrixLookAtLH(pos,tgt,up); //左手系

		Renderer::SetViewMatrix(&m_ViewMatrix);

		//プロジェクション行列の生成
		//constexpr float fieldOfView = DirectX::XMConvertToRadians(45.0f);    // 視野角

		//float aspectRatio = static_cast<float>(Application::GetWidth()) / static_cast<float>(Application::GetHeight());	// アスペクト比	
		float nearPlane = 1.0f;			// ニアクリップ
		float farPlane = 1000.0f;		// ファークリップ

		// 常に基準解像度(1280 * 720)を使用する。実際のウィンドウサイズには影響されない
		const float baseWidth = 1280.0f;
		const float baseHeight = 720.0f;

		//プロジェクション行列の生成
		//Matrix	projectionMatrix = DirectX::XMMatrixOrthographicLH( static_cast<float>(Application::GetWidth( )),static_cast<float>(Application::GetHeight( )),nearPlane,farPlane );	//左手系
		// ズームの倍率のぶん、映す範囲を狭くする（2 倍なら半分の範囲を画面いっぱいに映す）
		Matrix	projectionMatrix = DirectX::XMMatrixOrthographicLH( baseWidth / m_Zoom2D,baseHeight / m_Zoom2D,nearPlane,farPlane);	//左手系

		projectionMatrix = DirectX::XMMatrixTranspose(projectionMatrix);
		Renderer::SetProjectionMatrix(&projectionMatrix);
	}
}

// カメラの角度を取得する
float Camera::GetCameraRot()
{
	return m_CameraDirection;
}


//=======================================
//終了処理
//=======================================
void Camera::Uninit()
{

}

void Camera::SetTarget(Vector3 target)
{
	// カメラの中止店を更新
	m_Target = target;
}

