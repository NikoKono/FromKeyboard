#pragma once                // このヘッダーを 1 回だけ読み込む
#include "Texture2D.h"      // 画像（画面に重ねる黒い板）

// ================================================================================================================================================
// C_ScreenTransition
// 画面のトランジション（画面全体を暗くする・明るくする）
// どのシーンからでも使える
//
// 使い方
//   1. Init() で準備する
//   2. StartFadeOut(秒) で暗くしていく／StartFadeIn(秒) で暗い状態から明るくしていく
//   3. 毎フレーム Update() を呼び、Draw() をシーンの一番最後に呼ぶ（すべての上に黒い板を重ねる）
//   4. IsFinished() が true になったら、次の処理（シーンの切り替えなど）に進む
//
// シーンの切り替え（C_SceneManager::ChangeScene）はその場で切り替わるため、
// 切り替え前のシーンで FadeOut しきってから切り替え、切り替え後のシーンで FadeIn する
// ================================================================================================================================================
class C_ScreenTransition
{
	private:
		// 今していること
		enum class State
		{
			None,       // 何もしていない（暗さは今の値のまま）
			FadeOut,    // 暗くしている
			FadeIn,     // 明るくしている
		};

		State state = State::None;      // 今していること
		float alpha = 0.0f;             // 黒い板の濃さ（0 = 透明 〜 1 = 真っ黒）
		float duration = 0.6f;          // 暗くする・明るくするのにかける秒数
		float timer = 0.0f;             // 始めてからの時間
		bool finished = false;          // 最後に始めたトランジションが終わったか

		Texture2D* blackTex = nullptr;      // 画面に重ねる板（白い画像を黒く塗って使う）

	public:
		~C_ScreenTransition() { Uninit(); }     // デストラクタ（消えるときに、Uninit を呼び忘れていても画像を解放する）

		void Init();        // 準備する（黒い板の画像を読み込む）
		void Uninit();      // 解放する

		void StartFadeOut(float seconds);                               // 今の画面から、だんだん暗くしていく
		void StartFadeIn(float seconds);                                // 真っ暗な状態から、だんだん明るくしていく
		void SetBlack(bool black) { alpha = black ? 1.0f : 0.0f; }      // すぐに真っ暗／透明にする（state は変えない）

		void Update(float deltaTime);       // 時間を進めて、黒い板の濃さを変える
		void Draw();                        // シーンの一番最後に呼ぶ

		bool IsBusy()const { return state != State::None; }     // トランジションの途中か
		bool IsFinished()const { return finished; }             // 最後に始めたトランジションが終わったか
		float GetAlpha()const { return alpha; }                 // 今の黒い板の濃さ
};
