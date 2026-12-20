#pragma once                        // このヘッダーを 1 回だけ読み込む
#include "Scene.h"                  // 親クラス（objects の一覧と、AddObject・Draw を持つ）
#include "Texture2D.h"              // 画像
#include "C_TextRenderer.h"         // 文字を画像にして描くクラス（編集用プレビュー）
#include "C_TextDecoration.h"       // セリフの範囲ごとの装飾
#include "C_MessageWindow.h"        // メッセージウィンドウ（SpeakerType もここにある）
#include "C_Speaker.h"              // キャラクター（スライムのコマ割りアニメーション）

// テストで入れてみる：感情表現
#include "CharaEmotions.h"                  // 感情の種類と程度
#include "C_EmotionExpressionTable.h"       // 感情 → 文字の動き・色
#include "C_WindowTextMoves.h"              // セリフ全体の動き
#include "C_EmotionCurve.h"                 // 感情の曲線（程度 → 気分）
#include "C_VoiceAnimationSettings.h"       // 感情 → 会話SEの速さ・アニメーション
#include "C_EmotionEffect.h"                // 感情エフェクト（!! など）
#include "C_CameraShake.h"                  // カメラのぶれ
#include "C_EmotionMix.h"                   // 複数の感情を割合で混ぜたもの
#include "C_EmotionResidue.h"               // 感情の余韻
#include "C_ScreenTransition.h"             // 暗転・明転
#include "C_Live2DModel.h"                  // Live2D のモデル
#include "C_Live2DPose.h"                   // Live2D のポーズ（感情・セリフごとの動き）

#include "system/imgui/imgui.h"         // ImVec2（デバッグ画面のパネルの位置と大きさ）

#include <vector>       // std::vector
#include <string>       // std::string

// セリフ 1 つ分（台本の 1 行から読み込む）
struct C_DialogueLine
{
	SpeakerType speaker = SpeakerType::CORE;    // セリフの話者アイコン
	std::string speakerTag;                     // ファイルに書かれていた話者タグそのもの（例："[NONE]"）。保存時にそのまま書き戻す
	std::string text;                           // 話者・感情のタグを除いたセリフ本文

	// このセリフの感情（複数の感情を割合で混ぜられる）
	// mix が元のデータ。hasEmotion と emotion は、mix から自動で作る「主な感情（一番割合が大きい感情）と程度」
	// （エフェクトの画像・アニメーションなど、1 つしか選べないものは emotion を使う）
	C_EmotionMix mix;           // 混ぜる感情と割合、セリフの程度
	bool hasEmotion = false;    // このセリフに感情が設定されているか
	CharaEmotions emotion;      // 主な感情と程度（SyncEmotionFromMix で mix から作る）

	// mix から hasEmotion と emotion を作り直す（mix を変えたら必ず呼ぶ）
	void SyncEmotionFromMix()
	{
		hasEmotion = !mix.Empty();              // 割合の合計が 0 より大きければ感情あり
		emotion.emotion = mix.Dominant();       // 一番割合が大きい感情
		emotion.intensity = mix.value;          // セリフの程度
	}

	// セリフの一部分（範囲）ごとの装飾（色・大きさ・感情）
	// 範囲は [br] を除いた文字の通し番号で、重ならないように開始位置の順に並べる
	// テキストファイルにはセリフ本文の中に {e=HAPPY:0.80,c=255:80:80,s=40}文字{/} の形で書き込む
	std::vector<C_TextDecoration> decorations;
};

// =================================================================
// やること
// 感情に合わせて話者、話者テクスチャを変更する
// ｜感情の程度に合わせて○○以上ならこのテクスチャという設定をする
// ｜そのテクスチャがNullの場合は表示しない
// 
// プレビュー画面のバグを取り除く
// ｜装飾文字と通常文字でフォントサイズを別々にした場合、
// 　メッセージウィンドウのテキストではどちらかに統一されてしまう
// 
// ｜装飾文字を利用してしまうと全体的な文字の大きさや色が反映されない
// 　適用するときは装飾文字を適用しているため全体の適用がされない
// →適用ボタンを押したときは通常文字の処理 + 装飾文字の処理を書き分ける
// 
// ｜文字を大きくしても実際の文字の大きさが適用されない
// 
// ｜キャラクターの感情と制作者が大事だと思っている部分の文字の装飾を分けたい
// ｜テキスト送りを導入する
// 　｜話している速度に合わせてサウンドを流す
// =================================================================

// =================================================================
// 会話シーンの設定（どの会話にするか）
// プロローグ・リザルト後の会話など、会話シーンを使う側が決める
// =================================================================
struct C_ConversationConfig
{
	std::string scriptPath = "save/prologue.txt";							// 台本（セリフのファイル）
	// 1 つの台本ファイルに、いくつもの会話を書き分けるときの目印（例：STAGE1-1）
	// 空なら、ファイルの全部の行を 1 つの会話として読む（プロローグ）
	// 空でなければ、「目印 : セリフ」の行だけを読む（# で始まる行と、ほかの目印の行は読まない。保存しても消さない）
	std::string scriptTag;
	std::string backgroundPath = "assets/texture/Select/BG_Select_1.png";	// 背景の画像
	bool useTransitionIn = false;		// 始まりに開始トランジション（暗い状態から明るくする）を入れるか
	bool useTransitionOut = false;		// 終わりに終了トランジション（暗くしていく）を入れるか
	float transitionTime = 0.6f;		// トランジションにかける秒数

	// Live2D のキャラクター（どの会話シーンでも、初期値でスライムの Live2D モデルを使う）
	// 空にすると使わず、今までどおりコマ割りアニメーションのスライムを表示する
	std::string live2DModelPath = "assets/animation/Live2D/Slime_Data.model3.json";     // model3.json のパス
	float live2DHeight = 200.0f;                                                        // 表示する高さ（キャンバスの高さを何ピクセルで表示するか）
	// モーション（motion3.json）は、model3.json と同じフォルダにあるものをすべて読み込む
	// どの場面でどれを再生するかは、ツール（F1 → Live2D Animation）で決めて保存する
	// 　感情ごと・感情なし … save/live2d_poses.txt（すべての会話シーンで共通）
	// 　セリフ専用         … save/〇〇_live2d.txt（台本ごと。例：save/prologue.txt → save/prologue_live2d.txt）
};

// =================================================================
// C_ConversationScene
// 会話シーン（プロローグ・リザルト後の会話など、会話をする場面の土台）
// セリフをタイプライター表示し、セリフの感情に合わせて表情・エフェクト・カメラ・声・動きを演出する
// 使う側は、コンストラクタで config（台本・背景・トランジションの有無）を設定し、
// 必要なら OnConversationEnd()（会話が終わったあとの行き先）を書き換える
//
// 会話の段階
//   TransitionIn  … 開始トランジション中（背景・キャラクターだけ表示。ウィンドウとセリフは出さない。入力は受け付けない）
//   Talking       … 会話中（Enter でセリフを進める）
//   TransitionOut … 終了トランジション中（入力は受け付けない。暗くなりきったら OnConversationEnd）
//
// 処理の流れ（詳しくは C_ConversationScene.cpp の先頭に書いている）
//   Init()             … 画面の部品と演出の設定を用意し、1 つ目のセリフを表示する（開始トランジションがあれば、明るくなってから）
//   ShowCurrentLine()  … 今のセリフの感情に合わせて、すべての演出をまとめて切り替える
//   Update()           … 入力（F1 / Enter / マウス）、デバッグ画面、文字送り、カメラ・アニメーションの更新
//   Draw()             … 背景 → メッセージウィンドウ・キャラクター → エフェクト → ハイライトの順に描く
//
// メンバーは、次のまとまりごとに並べている
//   画面の部品 / セリフと文字送り / なぞった範囲の編集 / 感情の曲線 / 表情 /
//   声とアニメーション / 感情エフェクト / カメラ演出 / デバッグ画面 / 共通の処理
// =================================================================
class C_ConversationScene :public Scene
{
	private:
		// ===== 画面の部品 =====
		Texture2D* bgTex = nullptr;					// テクスチャ：背景
		Texture2D* highlightTex = nullptr;			// テクスチャ：デバッグ時に、なぞった範囲・装飾済みの範囲を重ねて表示する
		Texture2D* m_messageWinTex = nullptr;		// テクスチャ：メッセージウィンドウ
		Texture2D* m_coreIconTex = nullptr;		// テクスチャ：コアの話者アイコン（通常の表情）
		Texture2D* m_playerTex = nullptr;		// テクスチャ：プレイヤーの話者アイコン
		Texture2D* m_SpeakerTex = nullptr;		// テクスチャ：キャラクター（アニメーションが始まるまでの仮の見た目）

		C_TextRenderer* previewText = nullptr;		// 装飾：編集用プレビュー

		C_MessageWindow* m_mesWin;					// C_MessageWindow のクラス取得

		CharaEmotions testEmotion;				// キャラクターの感情の種類
		C_EmotionExpressionTable emotionTable;	// キャラクターの感情により動きを指定する
		C_WindowTextMoves textMoves;			// キャラクターの感情により動くテキスト

		// キャラクター（スライム）。アニメーションを再生し、感情エフェクトの位置の基準にもなる
		C_Speaker* testSpeaker = nullptr;

		// ===== Live2D のキャラクター（config.live2DModelPath を指定したときだけ） =====
		// 読み込めたら、コマ割りアニメーションのスライムの代わりに表示する（位置は testSpeaker と同じ）
		C_Live2DModel live2D;           // Live2D のモデル（読み込み・パラメータ・描画）
		C_Live2DBlink live2DBlink;      // 自動まばたき
		bool useLive2D = false;         // Live2D で表示しているか（読み込めて、デバッグ画面でオンのとき）
		int live2DEyeL = -1;            // ParamEyeLOpen（左目の開閉）の番号（無ければ -1）
		int live2DEyeR = -1;            // ParamEyeROpen（右目の開閉）の番号（無ければ -1）

		// モーション（モデルと同じフォルダの *.motion3.json をすべて読み込む）
		std::vector<C_Live2DMotion> live2DMotions;                                                      // 読み込んだモーションの一覧（名前の順）
		int live2DMotionIndex = -1;                                                                     // 再生中のモーション（-1 なら再生しない）
		float live2DMotionTime = 0.0f;                                                                  // 繰り返す部分の時刻（再生を始めてからの秒数）
		float live2DOnceTime = 0.0f;                                                                    // 1 回だけの部分の時刻（新しいセリフになると 0 に戻す）
		bool live2DMotionPlaying = true;                                                                // 一時停止中は false
		C_Live2DLoopTable live2DLoops;                                                                  // モーションごとの、繰り返す部分と 1 回だけの部分の分け方
		C_Live2DLayerBase live2DLayers;                                                                 // レイヤーの基本の表示（使わないパーツ・メッシュを隠す）
		int live2DHoverDrawable = -1;                                                                   // ツールでマウスを乗せているメッシュ（目立たせる）
		int live2DHoverPart = -1;                                                                       // ツールでマウスを乗せているパーツ
		void DrawLive2DLayerRow(const char* label, const std::string& id, int drawable, int part);      // ツールのレイヤー 1 行分
		int FindLive2DMotion(const std::string& name) const;                                            // 名前から番号を探す（無ければ -1）
		void StartLive2DMotion(const std::string& name, bool restart);                                  // 違うモーションなら最初から再生する（restart なら同じでもやり直す）

		// ポーズ（感情・セリフごとの、モーションとパラメータの調整。C_Live2DPose.h を参照）
		C_Live2DPoseTable live2DPoses;                                                      // ポーズの表（感情なし・感情ごと・セリフ専用）
		std::string live2DPosePath;                                                         // セリフ専用の保存先（台本のファイル名に _live2d を付けたもの）
		C_Live2DPose live2DActivePose;                                                      // 今のセリフで選ばれたポーズ
		C_Live2DPoseTable::Source live2DPoseSource = C_Live2DPoseTable::Source::Neutral;    // そのポーズがどこから選ばれたか（セリフ専用 / 感情ごと / 感情なし）
		bool live2DPoseUsesEmotion = false;                                                 // 今のセリフで感情ごとのポーズを使っているか
		EmotionType live2DPoseEmotion = EmotionType::HAPPY;                                 // そのときの主な感情
		// 今のセリフに合うポーズを選ぶ（ShowCurrentLine から呼ぶ）
		// newLine … 新しいセリフになったとき true（同じモーションのままでも、1 回だけの部分を最初から再生し直す）
		void ApplyLive2DPoseForLine(const C_DialogueLine& effective, bool newLine);

		// ツール（Live2D Animation ウィンドウ）
		bool live2DTestMode = false;                                                                                        // ツールで編集中のポーズを再生している（セリフが変わっても切り替えない）
		C_Live2DPose live2DEditPose;                                                                                        // ツールで編集中のポーズ
		int live2DSaveTarget = 0;                                                                                           // 保存先：0 = このセリフ専用、1 = 感情、2 = 感情なし
		int live2DSaveEmotion = 0;                                                                                          // 保存先が感情のときの、感情の種類
		std::string live2DToolMessage;                                                                                      // ツールに出す知らせ（「保存しました」など）
		const C_Live2DPose& GetRunningLive2DPose() const { return live2DTestMode ? live2DEditPose : live2DActivePose; }     // 今動かすポーズ（テスト中なら編集中のもの、そうでなければ会話で選ばれたもの）
		C_Live2DPose* GetLive2DSaveTargetPose(bool create);                                                                 // 保存先のポーズ（このセリフ専用が無く create = false なら nullptr）
		void BeginLive2DTest();                                                                                             // 今のポーズを写して、テストを始める

		void InitLive2D();              // 準備する（モデル・モーション・表を読み込む。Init から呼ぶ）
		void UpdateLive2D();            // 毎フレーム、パラメータを決めて頂点を計算し直す
		void DrawLive2DSection();           // デバッグ画面：表示の切り替え・まばたきの調整
		void DrawLive2DAnimationTab();      // デバッグ画面（下のパネルの「アニメーション」）：今の場面・アニメーションのテスト・場面への保存
		void DrawLive2DPartsTab();          // デバッグ画面（下のパネルの「パーツ」）：パラメータの調整・レイヤーの表示

		int selectedFontIndex = 0;      // 選んでいるフォントの番号（g_FontNames の何番目か）
		int previewFontsize = 32;       // 文字の大きさ（範囲の装飾で大きさを指定しない文字はこの大きさ）

		float previewColor[3] = { 1.0f,1.0f,1.0f };     // 通常の文字色（セリフに感情が無いときの色。メッセージウィンドウが黒いので白）

		// ===== セリフと文字送り =====
		std::vector<C_DialogueLine>lines;		// 読み込んだセリフ一覧
		int currentLine = 0;					// 表示中のセリフの番号

		bool isDebugMode = false;			// デバッグモードが有効かどうか（F1 で切り替える）
		bool showPreview = false;			// プレビューを表示

		char searchBuffer[128] = "";    // デバッグ画面の検索欄に入力した文字

		// ===== なぞった範囲の編集（Range Edit） =====
		// メッセージウィンドウの文字をマウスでなぞって範囲を選び、その部分だけに色・大きさ・感情を付ける
		int selectStartCharIndex = -1;			// なぞり始めた文字の番号（-1 なら選択なし）
		int selectEndCharIndex = -1;			// なぞり終わった文字の番号
		bool isSelectingText = false;			// マウスでなぞっている最中か

		// 範囲編集（なぞった部分に付ける装飾）の入力中の値
		bool rangeUseColor = false;                     // 色を付けるか
		float rangeColor[3] = { 1.0f, 0.3f, 0.3f };     // 付ける色（赤・緑・青。0～1）
		bool rangeUseSize = false;                      // 大きさを変えるか
		int rangeSize = 32;                             // 付ける大きさ
		bool rangeUseEmotion = false;                   // 感情を付けるか
		int rangeEmotionIndex = 0;                      // 付ける感情の種類（EmotionType の番号）
		float rangeEmotionValue = 0.8f;                 // 付ける感情の程度（0 = つらい出来事 〜 1 = うれしい出来事）
		bool rangeResetAuto = false;                    // この範囲ではセリフ全体の感情（自動）をリセットするか（false なら手動と自動の平均）
		bool rangeUseMotion = false;                    // 揺れを付けるか（感情とは別に、動きを直接指定する）
		int rangeMotionType = 1;                        // 揺れの種類：1 = 震える、2 = 波打つ、3 = 点滅
		float rangeMotionStrength = 4.0f;               // 揺れの強さ（ピクセル）
		float rangeMotionSpeed = 3.0f;                  // 揺れの速さ
		bool rangeLiveApply = true;                     // true なら、値を動かすたびに選択範囲へすぐ反映する（見ながら細かく調整できる）

		C_TextDecoration MakeRangeDecoration()const;	// 入力中の値から、範囲に付ける装飾を作る

		void DrawRangeEditSection();			// ImGui：なぞった範囲の編集
		void LoadRangeEditFromSelection();		// 選択範囲の先頭にある装飾を、入力中の値に読み込む
		void ApplyRangeDecoration(int start, int end, const C_TextDecoration* newDeco);	// 範囲の装飾を置き換える（nullptr なら外すだけ）
		bool GetSelectionRange(int& outStart, int& outEnd)const;	// 選択範囲（小さい順）を返す（選択なしなら false）

		// セリフの文字と範囲の装飾から、1 文字ごとの見た目・動きの情報を作る
		std::vector<std::vector<C_TextChar>> BuildRichLines(const C_DialogueLine& line, float baseR, float baseG, float baseB);

		// ===== タイプライター演出と会話SE =====
		float typewriterTimer = 0.0f;			// 経過時間を数える
		int typewriterLineIndex = 0;			// 文字送り中の行（[br] で区切った何行目か）
		int typewriterCharInLine = 0;			// その行の何文字目まで表示したか
		float typewriterInterval = 0.05f;		// 一文字あたり何秒で進めるか
		bool isTypewriterFinished = true;		// 現在のセリフを全部表示し終えたかどうか

		int talkSeCharInterval = 2;				// 何文字ごとに会話SEを鳴らすか（1 なら一文字ごと）
		int talkSeCharCounter = 0;				// 前回会話SEを鳴らしてから表示した文字数

		// セリフの感情・範囲の装飾の変更（config.scriptPath の台本に保存する）
		bool isEmotionDirty = false;			// 感情の変更がまだファイルに保存されていないか
		std::string emotionSaveMessage;			// 保存結果の表示用メッセージ

		// ===== 感情の曲線 =====
		// セリフの程度を、話者 × 感情の種類ごとの曲線で気分に変える。表情・エフェクト・カメラなどすべての演出の元になる
		C_EmotionPersonality personality;		// 話者 × 感情の種類ごとの曲線（セリフの程度 → 気分）
		int curveSpeakerIndex = 0;				// 曲線エディタで編集中の話者
		int curveTargetIndex = 0;				// 曲線エディタで編集中の感情（EmotionType の番号）
		int draggingPointIndex = -1;			// ドラッグ中の中間地点の番号（-1 ならドラッグしていない）
		bool isCurveDirty = false;				// 曲線の変更がまだファイルに保存されていないか
		std::string curveSaveMessage;			// 曲線の保存結果の表示用メッセージ

		// ===== 感情の余韻（感情のグラデーション） =====
		// 前のセリフの感情が、少しずつ薄れながら次のセリフにも残る（怒り → 不機嫌 など）
		// セリフに書かれた感情は変えず、表示するときに余韻を足した「実際の感情」を作って演出に使う
		C_EmotionResidue emotionResidue;
		bool isResidueDirty = false;			// 設定の変更がまだファイルに保存されていないか
		std::string residueSaveMessage;			// 保存結果の表示用メッセージ
		C_EmotionMix ComputeEffectiveMix(int lineIndex);	// そのセリフの実際の感情（最初のセリフから順に余韻を計算する）
		C_DialogueLine MakeEffectiveLine(int lineIndex);	// 実際の感情に置き換えたセリフ（演出はこれを使う）
		void DrawEmotionResidueSection();		// ImGui：感情の余韻の設定

		// ===== 表情（話者アイコン） =====
		// 気分に合わせた表情（話者アイコン）
		// minMood 以上の気分のとき、その表情を使う（minMood の小さい順に並べる）
		// 気分は、感情の曲線の最低値〜最大値の間で 0 〜 1 に置き換えた値を使う
		struct C_MoodFace
		{
			float minMood;				// この表情になる最低の気分
			const char* name;			// 表情の名前（ImGui表示用）
			Texture2D* tex = nullptr;	// 表情のテクスチャ
		};
		std::vector<C_MoodFace> m_coreMoodFaces;	// コアの表情一覧
		std::string currentFaceName;				// 現在表示中の表情の名前（ImGui表示用）

		void InitMoodFaces();						// 表情テクスチャを読み込む
		void UninitMoodFaces();						// 表情テクスチャを解放する
		Texture2D* SelectMoodFace(float mood);		// 気分に合った表情を選ぶ
		void UpdateSpeakerFace(const C_DialogueLine& line);	// セリフの気分に合わせて話者アイコンを切り替える

		// ===== 声とアニメーション =====
		// 感情に合わせた会話SEの再生速度とキャラクターのアニメーション
		static constexpr float EMOTION_ANIMATION_THRESHOLD = 0.2f;	// 効果の強さがこれ未満なら感情のアニメーションに切り替えない
		float currentVoiceSpeed = 1.0f;								// 現在の会話SEの再生速度（ImGui表示用）
		void ApplyVoiceAndAnimation(const C_DialogueLine& line, const C_VoiceAnimSetting& setting);	// 会話SEの再生速度とアニメーションを切り替える

		// 会話SEの再生速度・アニメーションの設定（感情の曲線とは切り離し、デバッグ画面から自由に変更・保存できる）
		C_VoiceAnimationSettings voiceAnimSettings;
		int voiceAnimEditIndex = 0;				// デバッグ画面で編集中の設定（0 = 感情なし、1 以降 = 各感情）
		bool isVoiceAnimDirty = false;			// 設定の変更がまだファイルに保存されていないか
		std::string voiceAnimSaveMessage;		// 保存結果の表示用メッセージ

		// ===== 感情エフェクト =====
		// 感情エフェクト（感情の種類と程度に合わせて、Live2D のエフェクトをキャラクターに重ねて再生する。設定はデバッグ画面で調整・保存できる）
		C_EmotionEffect emotionEffect;
		int effectEditIndex = 0;				// デバッグ画面で編集中のエフェクト
		bool isEffectPreview = false;			// true なら編集中のエフェクトを出し続ける（消えたらまた最初から。位置合わせ用）
		bool isEffectDirty = false;				// 変更がまだファイルに保存されていないか
		std::string effectSaveMessage;			// 保存結果の表示用メッセージ
		char effectNameBuffer[64] = {};			// デバッグ画面で名前を変えるときの入力欄
		// セリフの感情に合わせてエフェクトを切り替える
		// newLine：true なら新しいセリフ（「感情が続く間」のもの以外は最初から出し直す）。false なら設定を変えただけ（再生中のものは続ける）
		void UpdateEmotionEffect(const C_DialogueLine& line, bool newLine = false);

		// ===== カメラ演出 =====
		// カメラ演出（感情の程度に合わせてカメラをぶらす。設定はデバッグ画面で調整・保存できる）
		C_CameraShake cameraShake;
		bool isCameraDirty = false;				// 変更がまだファイルに保存されていないか
		std::string cameraSaveMessage;			// 保存結果の表示用メッセージ
		void UpdateCameraShake(const C_DialogueLine& line);		// セリフの感情に合わせてカメラをぶらす
		void GetBlendedCameraShake(const C_DialogueLine& line, float& outAmplitude, float& outFrequency, float& outDuration);	// 割合で混ぜた感情から、ぶれ幅・速さ・続く時間を求める
		void DrawCameraEffectSection();			// ImGui：カメラ演出の設定

		// ===== デバッグ画面（ImGui：感情の設定） =====
		int selectedLegendIndex = 0;			// グラフの凡例で選んでいる色の番号
		void DrawLineEmotionSection();			// セリフごとの感情設定
		void DrawPersonalityCurveSection();		// 感情の曲線エディタ（話者 × 感情の種類ごと）
		void DrawGraphLegendSection();			// グラフの凡例（色のプルダウンと説明）
		void DrawVoiceAnimationSection();		// 会話SEの再生速度とアニメーションの設定
		void DrawEmotionEffectSection();		// 感情エフェクトの位置・大きさ・感情との対応の設定

		// ===== デバッグ画面のエディタ（Unity のように、画面の端に ImGui を並べる。中身は C_ConversationEditor.cpp） =====
		// 左上：編集項目　中央上：ゲーム画面 / プレビュー画面　右：パラメータ　下：Live2D のパーツ / アニメーション
		enum class EditorItem { Camera, Text, Emotion, Effect };		// 編集項目（右のパラメータに出す内容）
		EditorItem editorItem = EditorItem::Camera;						// 選んでいる編集項目
		bool editorShowPreview = false;									// 中央に出す画面（false：ゲーム画面　true：プレビュー画面）
		bool editorShowLive2DParts = true;								// 下に出すタブ（true：パーツ　false：アニメーション）
		void DrawEditorLayout();										// パネルを 4 つ並べる（デバッグモード中、毎フレーム）
		void DrawEditorItemPanel(const ImVec2& pos, const ImVec2& size);		// 左上：編集項目のタイル
		void DrawEditorViewPanel(const ImVec2& pos, const ImVec2& size);		// 中央上：ゲーム画面 / プレビュー画面
		void DrawEditorParameterPanel(const ImVec2& pos, const ImVec2& size);	// 右：選んだ編集項目のパラメータ
		void DrawEditorLive2DPanel(const ImVec2& pos, const ImVec2& size);		// 下：Live2D のパーツ / アニメーション
		void DrawTextToolSection();										// 「文字」のパラメータ（台本・プレビュー文字・感情のテスト・範囲の装飾）
		void SelectEditorItem(EditorItem item);							// 編集項目を選ぶ（プレビューにキャラクターを映すかも合わせる）

		// プレビュー画面（ゲームとは別に、選んだ感情の演出だけを試す）
		C_CameraShake previewShake;										// プレビュー画面だけのカメラのぶれ
		DirectX::SimpleMath::Vector3 previewCameraOffset = { 0, 0, 0 };	// プレビュー画面のカメラのずれ（previewShake が決める）
		std::string previewEffectName;									// プレビュー画面に出すエフェクトの名前（空なら出さない）
		int previewEmotionIndex = 0;									// 試す感情の種類（番号）
		float previewEmotionValue = 0.8f;								// 試す感情の程度
		bool previewShowCharacter = false;								// プレビュー画面にキャラクターを映すか（カメラのぶれだけを見るときは映さない）
		Texture2D* previewWhiteTex = nullptr;							// プレビュー画面の背景・方眼を描く白い画像（1 ピクセル）
		void PlayPreview(const C_DialogueLine& line);					// そのセリフの感情で、プレビュー画面のぶれとエフェクトを始める
		void UpdatePreviewShake(float deltaTime);						// プレビュー画面のぶれを進める（ゲームのカメラのずれには残さない）
		void DrawPreviewView();											// プレビュー画面を、プレビュー用のキャンバスに描く

		// ===== 共通の処理 =====
		static std::string GetSpeakerName(const C_DialogueLine& line);	// 話者タグから話者名を取り出す（"[CORE]" → "CORE"）

		void LoadDialogueFromFile();		// テキストファイルから読み込む
		bool SaveDialogueToFile();			// セリフ一覧（感情タグ付き）をテキストファイルへ書き出す
		void ApplyLineEmotion(const C_DialogueLine& line, float& outR, float& outG, float& outB);	// セリフの感情を文字の動きに反映し、文字色を返す
		void UpdateTypewriter();			// タイプライター演出を一文字ずつ進める
		void FinishTypewriter();			// タイプライター演出を飛ばして全文を表示する
		void ShowCurrentLine(bool restartTypewriter = true);	// 現在のセリフを表示し、感情に合わせた演出をまとめて切り替える（false ならタイプライター演出をやり直さない）

		// ===== 会話の段階とトランジション =====
		// ===== 会話の段階とトランジション =====
		enum class ConversationPhase
		{
			TransitionIn,       // 開始トランジション中（背景・キャラクターのみ表示）
			Talking,            // 会話中
			TransitionOut,      // 終了トランジション中
		};
		ConversationPhase phase = ConversationPhase::Talking;       // 今の会話の段階
		C_ScreenTransition transition;                              // 画面を暗くする・明るくする
		void StartTalking();                                        // 会話を始める（ウィンドウを表示し、1 つ目のセリフを表示する）
		void EndConversation();                                     // 会話を終える（終了トランジションがあれば暗くしてから OnConversationEnd を呼ぶ）

	protected:
		C_ConversationConfig config;    // どの会話にするか（使う側がコンストラクタで設定する）

		// 会話が終わったあとの行き先（初期状態はセレクトシーン。使う側で書き換えられる）
		virtual void OnConversationEnd();

	public:
		C_ConversationScene() {};               // コンストラクタ（何もしない。準備は Init で行う）
		virtual ~C_ConversationScene() {};      // デストラクタ（virtual：子クラスを親クラスのポインタで消しても、子クラスのデストラクタが呼ばれる）

		void Init()override;        // 初期化（画面の部品・演出の設定を用意し、1 つ目のセリフを表示する）
		void Update()override;      // 更新（入力・デバッグ画面・文字送り・カメラ・アニメーション）
		void Draw()override;        // 描画
		void Uninit()override;      // 終了（画像・部品を解放する）

		// 台本の 1 行が「目印 : セリフ」の形で、目印が tag と同じなら true を返し、セリフの部分を outBody に入れる
		static bool MatchScriptTag(const std::string& raw, const std::string& tag, std::string& outBody);
};