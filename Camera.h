#pragma once

#include	<SimpleMath.h>

//-----------------------------------------------------------------------------
//Cameraクラス
//-----------------------------------------------------------------------------
class Camera {
private:
	DirectX::SimpleMath::Vector3	m_Position = DirectX::SimpleMath::Vector3(0.0f, 0.0f, 0.0f);
	DirectX::SimpleMath::Vector3	m_Rotation = DirectX::SimpleMath::Vector3(0.0f, 0.0f, 0.0f);
	DirectX::SimpleMath::Vector3	m_Scale = DirectX::SimpleMath::Vector3(1.0f, 1.0f, 1.0f);

	DirectX::SimpleMath::Vector3	m_Target{};
	DirectX::SimpleMath::Matrix		m_ViewMatrix{};

	DirectX::SimpleMath::Vector3 m_Offset2D = DirectX::SimpleMath::Vector3( 0.0f,0.0f,0.0f );
	float m_Zoom2D = 1.0f;		// 2D カメラのズームの倍率（1 で等倍。2 なら 2 倍に大きく映る）

	//float m_CameraDirection = 0;		//　カメラの方向

public:
	void Init();
	void Update();
	void SetCamera(int mode = 0);
	float GetCameraRot();
	void Uninit();

	void SetTarget(DirectX::SimpleMath::Vector3 target);

	// 2Dカメラのオフセットを設定・取得する
	void SetOffset2D( DirectX::SimpleMath::Vector3 offset ){ m_Offset2D = offset; }
	DirectX::SimpleMath::Vector3 GetOffset2D( )const{ return m_Offset2D; }

	// 2Dカメラのズームの倍率を設定・取得する（1 で等倍。使い終わったら 1 に戻す）
	void SetZoom2D( float zoom ){ m_Zoom2D = (zoom > 0.01f) ? zoom : 0.01f; }
	float GetZoom2D( )const{ return m_Zoom2D; }
};

extern float m_CameraDirection;			// カメラのx軸方向
extern float m_CameraPitch;				//カメラのy軸方向
extern Camera g_Camera;