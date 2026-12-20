#pragma once                    // このヘッダーを 1 回だけ読み込む
#include "C_GameObject.h"       // 親クラス（位置・回転・大きさ・色と、描く画像 renderer を持つ）
#include "C_UVAnimator.h"       // スプライトシートのコマを、一定の間隔で切り替えるクラス
#include "CharaEmotions.h"      // 感情（種類と程度）

#include <map>          // std::map（名前 → アニメーション の表）
#include <string>       // std::string
#include <vector>       // std::vector

// =============================================================================================================================================================================================
// 話者の情報をまとめたクラス
// ｜話者の位置、回転角度、大きさ			継承：C_GameObject
// ｜話者の感情								CharaEmotions.h
// ｜話者のアニメーション					C_UVAnimator（スプライトシートを名前付きで複数登録し、切り替えて再生する）
// ============================================================================================================================================================================================
class C_Speaker :public C_GameObject
{
	private:
		CharaEmotions emotions;     // キャラクターごとに感情を持っている

		// 名前付きのアニメーション 1 つ分
		struct C_SpeakerAnimation
		{
			Texture2D* tex = nullptr;               // スプライトシート
			C_UVAnimator* animator = nullptr;       // コマ送りを管理する
			float baseInterval = 0.1f;              // 等速のときの 1 コマの秒数
			float frameAspect = 1.0f;               // 1 コマの 横 / 縦 の比率（表示サイズの計算に使う）
			bool playOnce = false;                  // true なら 1 回だけ再生して nextName へ移る
			std::string nextName;                   // 1 回再生し終えたあとに再生するアニメーション
		};

		std::map<std::string, C_SpeakerAnimation> animations;       // 登録済みのアニメーション（名前 → アニメーション）

		std::string currentName;        // 再生中のアニメーション名
		float currentSpeed = 1.0f;      // 再生中のアニメーションの速度倍率
		int prevFrameIndex = 0;         // 前のフレームのコマ番号（1 回再生の終わりを判定する）

		std::string pendingName;        // 1 回再生中に要求されたアニメーション（再生し終えたら切り替える）
		float pendingSpeed = 1.0f;      // そのアニメーションの速度倍率

		float displayHeight = 200.0f;       // 表示する高さ（横幅は 1 コマの比率から決める）

		void StartAnimation(const std::string& name, float speed);      // アニメーションを最初から再生する
		void ReleaseAnimations();                                       // 登録済みのアニメーションを解放する

	public:
		~C_Speaker() override { ReleaseAnimations(); }      // デストラクタ（消えるときに、登録したアニメーションの画像を解放する）

		void Init()override;        // 初期化（override：親クラスの同じ名前の関数を、この中身に置き換える）
		void Update()override;      // 更新
		void Draw()override;        // 描画
		void Uninit()override;      // 終了

		// キャラの感情と程度をセットする
		void SetCharaEmotions(EmotionType _emotion,float _intensity);

		// 描く画像を直接指定する（アニメーションが始まるまでの仮の見た目）
		void SetSpeakerTexture(Texture2D* _tex);

		// スプライトシートを名前付きで登録する
		// columns / rows：横・縦のコマ数、frameAspect：1 コマの 横 / 縦、interval：1 コマの秒数
		// playOnce が true のアニメーションは 1 回再生したあと nextName に切り替わる
		// 同じ名前がもう登録されているか、コマ数が 0 以下なら登録せずに false を返す
		bool RegisterAnimation(const std::string& name, const char* path, int columns, int rows,
			float frameAspect, float interval, bool playOnce = false, const std::string& nextName = "");

		// アニメーションを再生する（speed は再生速度の倍率）
		// 再生中と同じ名前なら最初からやり直さず、速度だけ変える
		// 1 回再生のアニメーション中なら、再生し終えてから切り替える
		void PlayAnimation(const std::string& name, float speed = 1.0f);

		// 1 回再生中かどうかに関係なく、すぐに最初から再生する（デバッグの試し再生用）
		void ForcePlayAnimation(const std::string& name, float speed = 1.0f);

		// 素材ごとの基本の 1 コマの秒数を取得・変更する（再生中なら速度にすぐ反映される）
		float GetBaseInterval(const std::string& name)const;                // 取得する（登録されていなければ 0）
		void SetBaseInterval(const std::string& name, float interval);      // 変更する（0 以下なら変えない）

		std::vector<std::string> GetAnimationNames()const;      // 登録済みのアニメーション名の一覧

		const std::string& GetCurrentAnimation()const { return currentName; }       // 再生中のアニメーション名
		float GetCurrentAnimationSpeed()const { return currentSpeed; }              // 再生中のアニメーションの速度倍率

		void SetDisplayHeight(float height) { displayHeight = height; }     // 表示する高さを変える（次に StartAnimation したときに大きさへ反映される）

		// 表示するか（Live2D で代わりに表示するときは false にする。アニメーションの更新や位置はそのまま使える）
		void SetVisible(bool visible) { isVisible = visible; }
		bool IsVisible() const { return isVisible; }    // 表示しているか

	private:
		bool isVisible = true;      // 表示するか（false なら Draw で描かない）
};
