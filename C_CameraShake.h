#pragma once
#include "CharaEmotions.h"
#include "SimpleMath.h"

#include <map>
#include <string>

// ================================================================================================================================================
// C_CameraShake
// 感情の程度に合わせて、カメラ（2D）を細かくぶらす演出
//
// ｜感情の種類ごとに「ぶらし始める程度」「ぶれ幅」「ぶれの速さ」「続く時間」を設定する
// ｜程度がしきい値を超えた分だけ、ぶれ幅が大きくなる（しきい値で 0、程度 1.0 で最大のぶれ幅）
// ｜続く時間が 0 なら、次のセリフに変わるまでぶれ続ける。0 より大きければ、時間とともに弱まって止まる
// ｜カメラの 2D オフセット（g_Camera.SetOffset2D）を毎フレーム書き換えてぶらす
// ================================================================================================================================================

// 感情 1 つ分の設定
struct C_CameraShakeSetting
{
	bool enabled = false;		// この感情でカメラをぶらすか
	float threshold = 0.6f;		// ぶらし始める感情の程度（効果の強さ。これ未満ならぶらさない）
	float amplitude = 12.0f;	// 程度 1.0 のときのぶれ幅（ピクセル）
	float frequency = 30.0f;	// 1 秒間に何回ぶれる位置を変えるか（大きいほど細かく素早い）
	float duration = 1.0f;		// ぶれが続く時間（秒）。0 なら次のセリフまで続ける
};

class C_CameraShake
{
	private:
		std::map<EmotionType, C_CameraShakeSetting> settings;	// 感情ごとの設定

		bool active = false;			// ぶらしている最中か
		float amplitude = 0.0f;			// 今のぶれ幅（程度に合わせて決めたもの）
		float frequency = 30.0f;		// 今のぶれの速さ
		float duration = 0.0f;			// 今のぶれが続く時間
		float timer = 0.0f;				// ぶらし始めてからの時間
		float stepTimer = 0.0f;			// 次にぶれる位置を変えるまでの時間
		DirectX::SimpleMath::Vector3 offset = { 0, 0, 0 };		// 今のカメラのずれ

	public:
		void InitDefaults();		// 初期値を設定する

		C_CameraShakeSetting& Get(EmotionType emotion) { return settings[emotion]; }

		// 感情の種類と程度に合わせてぶらす（しきい値未満・無効ならぶれを止める）
		void StartForEmotion(EmotionType emotion, float strength);

		// ぶれ幅・速さ・時間を指定してぶらす
		void Start(float newAmplitude, float newFrequency, float newDuration);

		// ぶれを止めて、カメラを元の位置に戻す
		void Stop();						

		// 毎フレーム呼び、カメラのずれを更新する
		void Update(float deltaTime);		

		bool IsActive()const { return active; }

		// 今のぶれ幅（時間で弱まった分も含む）
		float GetCurrentAmplitude()const;	

		// 感情の種類と程度から、ぶれ幅を求める（しきい値未満・無効なら 0）
		float GetAmplitudeFor(EmotionType emotion, float strength)const;

		bool LoadFromFile(const std::string& path);
		bool SaveToFile(const std::string& path)const;
};
