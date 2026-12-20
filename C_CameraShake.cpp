#include "C_CameraShake.h"
#include "Camera.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

#ifndef NOMINMAX
#define NOMINMAX		// Windows.h の min / max マクロが std::clamp と衝突しないようにする
#endif
#include <Windows.h>

// =============================================================================================================================================
// 初期値を設定する
// 怒りだけ、程度が高いときに細かく素早くぶらす
// =============================================================================================================================================
void C_CameraShake::InitDefaults()
{
	settings.clear();		// 感情ごとの設定を初期化

	// 感情の種類の総数分繰り返す
	for (int i = 0; i < EMOTION_TYPE_COUNT; i++)
	{
		settings[static_cast<EmotionType>(i)] = C_CameraShakeSetting();		// 初期状態では無効
	}

	// 怒り：程度 0.6 からぶれ始め、程度 1.0 で最大 14 ピクセル。1 秒間に 30 回位置を変え、1 秒かけて弱まる
	settings[EmotionType::ANGRY] = { true, 0.6f, 14.0f, 30.0f, 1.0f };
}

// =============================================================================================================================================
// 感情の種類と程度から、ぶれ幅を求める
// しきい値で 0、程度 1.0 で最大のぶれ幅になるように、しきい値を超えた分だけ大きくする
// =============================================================================================================================================
float C_CameraShake::GetAmplitudeFor(EmotionType emotion, float strength)const
{
	auto it = settings.find(emotion);
	if (it == settings.end() || !it->second.enabled)
	{
		return 0.0f;
	}

	const C_CameraShakeSetting& s = it->second;
	if (strength < s.threshold)
	{
		return 0.0f;
	}

	// しきい値が 1.0 のときは、程度 1.0 でだけ最大のぶれ幅
	float range = 1.0f - s.threshold;
	float t = (range > 0.0001f) ? (strength - s.threshold) / range : 1.0f;
	return s.amplitude * std::clamp(t, 0.0f, 1.0f);
}

// =============================================================================================================================================
// 感情の種類と程度に合わせてぶらす
// =============================================================================================================================================
void C_CameraShake::StartForEmotion(EmotionType emotion, float strength)
{
	float amp = GetAmplitudeFor(emotion, strength);
	if (amp <= 0.0f)
	{
		Stop();
		return;
	}

	const C_CameraShakeSetting& s = settings[emotion];
	Start(amp, s.frequency, s.duration);
}

// =============================================================================================================================================
// ぶれ幅・速さ・時間を指定してぶらす
// =============================================================================================================================================
void C_CameraShake::Start(float newAmplitude, float newFrequency, float newDuration)
{
	active = (newAmplitude > 0.0f);
	amplitude = newAmplitude;
	frequency = std::max(newFrequency, 1.0f);
	duration = std::max(newDuration, 0.0f);
	timer = 0.0f;
	stepTimer = 0.0f;

	if (!active)
	{
		Stop();
	}
}

// =============================================================================================================================================
// ぶれを止めて、カメラを元の位置に戻す
// =============================================================================================================================================
void C_CameraShake::Stop()
{
	active = false;
	offset = { 0, 0, 0 };
	g_Camera.SetOffset2D(offset);
}

// =============================================================================================================================================
// 今のぶれ幅（時間で弱まった分も含む）
// =============================================================================================================================================
float C_CameraShake::GetCurrentAmplitude()const
{
	if (!active)
	{
		return 0.0f;
	}

	// 続く時間が決まっている場合は、時間とともに弱める
	float decay = (duration > 0.0f) ? std::clamp(1.0f - timer / duration, 0.0f, 1.0f) : 1.0f;
	return amplitude * decay;
}

// =============================================================================================================================================
// 毎フレーム呼び、カメラのずれを更新する
// 決まった間隔ごとに、ぶれ幅の範囲でランダムな位置に動かす（細かく素早いぶれ）
// =============================================================================================================================================
void C_CameraShake::Update(float deltaTime)
{
	if (!active)
	{
		return;
	}

	timer += deltaTime;

	// 続く時間を過ぎたら止める
	if (duration > 0.0f && timer >= duration)
	{
		Stop();
		return;
	}

	stepTimer += deltaTime;
	if (stepTimer >= 1.0f / frequency)
	{
		stepTimer = 0.0f;

		float amp = GetCurrentAmplitude();
		auto random = []() { return (float)rand() / (float)RAND_MAX * 2.0f - 1.0f; };	// -1 〜 1
		offset = { random() * amp, random() * amp, 0.0f };
	}

	g_Camera.SetOffset2D(offset);
}

// =============================================================================================================================================
// ファイルから読み込む
// 書式：
//   Shake : 感情名 有効(1/0) しきい値 ぶれ幅 速さ 時間
// =============================================================================================================================================
bool C_CameraShake::LoadFromFile(const std::string& path)
{
	std::ifstream ifs(path);

	if (!ifs)
	{
		OutputDebugStringA("camera effect file not found (default values are used)\n");
		return false;
	}

	std::string line;
	while (std::getline(ifs, line))
	{
		size_t colon = line.find(':');
		if (colon == std::string::npos)
		{
			continue;
		}

		std::string label = line.substr(0, colon);
		label.erase(std::remove(label.begin(), label.end(), ' '), label.end());
		std::istringstream values(line.substr(colon + 1));

		if (label == "Shake")
		{
			std::string emotionName;
			int enabled;
			C_CameraShakeSetting s;
			EmotionType emotion;
			if (values >> emotionName >> enabled >> s.threshold >> s.amplitude >> s.frequency >> s.duration
				&& StringToEmotionType(emotionName, emotion))
			{
				s.enabled = (enabled != 0);
				s.threshold = std::clamp(s.threshold, 0.0f, 1.0f);
				s.amplitude = std::max(s.amplitude, 0.0f);
				s.frequency = std::max(s.frequency, 1.0f);
				s.duration = std::max(s.duration, 0.0f);
				settings[emotion] = s;
			}
		}
	}

	return true;
}

// =============================================================================================================================================
// ファイルへ保存する
// =============================================================================================================================================
bool C_CameraShake::SaveToFile(const std::string& path)const
{
	std::ofstream ofs(path);

	if (!ofs)
	{
		OutputDebugStringA("camera effect file could not be written\n");
		return false;
	}

	for (const auto& pair : settings)
	{
		const C_CameraShakeSetting& s = pair.second;
		char buf[160];
		sprintf_s(buf, "Shake : %s %d %.2f %.1f %.1f %.2f\n",
			EmotionTypeToString(pair.first), s.enabled ? 1 : 0, s.threshold, s.amplitude, s.frequency, s.duration);
		ofs << buf;
	}

	return true;
}
