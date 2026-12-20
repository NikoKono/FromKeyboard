#pragma once
#include "C_MessageWindow.h"
#include "C_TextRenderer.h"
#include "C_EmotionCurve.h"
#include "C_EmotionExpressionTable.h"
#include "C_VoiceAnimationSettings.h"
#include "C_EmotionMix.h"
#include "C_EmotionResidue.h"
#include "CharaEmotions.h"
#include "C_TextDecoration.h"		// 範囲の装飾（{c=…,s=…}文字{/}）

#include <deque>
#include <map>
#include <string>
#include <vector>

// ================================================================================================================================================
// C_GameDialogue
// ゲームシーン中にキャラクターのセリフを表示する
//
// 表示のしかたは 2 種類
// ｜WINDOW：画面上部のメッセージウィンドウ（話者アイコン付き）。ユーザーに話しかけるときに使う
// ｜BUBBLE：キャラクターの頭上の吹き出し。焦っているときの独り言などに使う（キャラクターが動くと一緒についていく）
// ウィンドウと吹き出しは別々に順番待ちをするので、同時に出すこともできる
//
// 処理の流れ
//   1. Init() で部品を作り、セリフのファイル（save/game_dialogue.txt）を読み込む
//   2. PlayEvent("START") などでイベントのセリフを順番待ちに積む（Say() で 1 つだけ積むこともできる）
//   3. Update() を毎フレーム呼ぶと、順番待ちの先頭から 1 文字ずつ表示し、
//      全部表示してから一定時間たつと消えて、次のセリフに進む
//      （ゲームシーンでは Enter キーがクリア処理に使われているため、セリフ送りは時間で自動に行う）
//   4. Draw() で、ウィンドウと吹き出しを描画する（吹き出しはキャラクターの位置を基準にする）
//
// セリフに感情タグ（[IMPATIENCE:0.20] など）を付けると、プロローグと同じ感情の曲線（save/emotion_curves.txt）を通して
// 文字の色と動き、会話SEの速さ（save/voice_animation.txt）が変わる
// 複数の感情を割合で混ぜることもできる（[FRUSTRATED=50,ANGRY=40,WORRIED=10:0.30] など。混ぜ方は C_EmotionMix を参照）
//
// セリフのファイルの書式（1 行 = 1 つのセリフ。# で始まる行と空行は読み飛ばす）
//   イベント名 : 表示方法 : セリフ
//   （例）START : WINDOW : [CORE]ここがパーツの眠るキーボードだよ！
//   （例）START : BUBBLE : [CORE][IMPATIENCE:0.20]うわっ、ほこりだらけ…！
//   セリフの書式はプロローグと同じ（[話者][感情:程度]本文、[br] で改行）
//
// 回数でセリフを変える（ギミックに何度も阻まれたときなど）
//   イベント名#回数 と書くと、そのイベントが何回目に起きたときのセリフになる
//   （例）BLOCKED_DUST#1 … 1 回目（とっさのセリフ）
//         BLOCKED_DUST#2 … 2 回目以降（#3 が無ければ、3 回目以降もこのセリフ）
//   書いてある回数のうち、今の回数以下で一番大きいものを使う。回数の無い書き方（BLOCKED_DUST）は、どの回数にも当てはまらないときに使う
//   回数はステージごとに数え直す（Init のたびに 0 に戻る）
//   同じイベントのセリフが表示中か、前に流してから eventCooldown 秒以内のときは流さない（連続で出すぎないようにする）
//
// 感情の余韻
//   プロローグと同じ設定（save/emotion_residue.txt）で、前に表示したセリフの感情が次のセリフにも残る
//   ゲームは時間で進むため、前のセリフから時間がたつほど余韻は薄れる（residueHalfLife 秒で半分）
//   （例）1 回目は焦り → 2 回目は焦りの余韻が残った状態でさらに強い感情のセリフになり、強めに注意しているように見える
// ================================================================================================================================================

// 表示のしかた
enum class DialogueStyle
{
	WINDOW,		// 画面上部のウィンドウ（ユーザーに話しかける）
	BUBBLE,		// キャラクターの吹き出し（独り言・焦りなど）
};

// セリフの本文に書ける、表示の指示（本文の中の [ ] で書く。表示する文字からは取り除く）
//   [wait=0.5]   … ここまで出したら 0.5 秒止まる（「…」のあとに少し間をあける など）
//   [speed=2.0]  … ここから文字を出す速さを 2 倍にする（0.5 なら半分の速さ。1.0 で元に戻る）
//   [instant]    … ここから一気に表示する（[/instant] でタイプライター表示に戻る）
//   [hold=3.0]   … 全部出し終えてから消えるまでの時間を 3 秒にする（書かなければ、文字数に合わせた時間）
// ※ 話者・感情のタグ（[CORE][IMPATIENCE:0.20]）より後ろに書く
enum class DialogueDirectiveType
{
	WAIT,			// 一時停止
	SPEED,			// 文字を出す速さ
	INSTANT_ON,		// 一気に表示する
	INSTANT_OFF,	// タイプライター表示に戻る
	HOLD,			// 出し終えてから消えるまでの時間
};

struct C_DialogueDirective
{
	DialogueDirectiveType type = DialogueDirectiveType::WAIT;
	int charIndex = 0;		// 何文字目を出す前に行うか（[br] を除いた、セリフの頭からの文字の番号）
	float value = 0.0f;		// 秒・倍率
};

// ゲーム中のセリフ 1 つ分
struct C_GameDialogueLine
{
	std::vector<C_DialogueDirective> directives;	// 表示の指示（文字の番号の順）
	DialogueStyle style = DialogueStyle::WINDOW;	// 表示のしかた
	SpeakerType speaker = SpeakerType::CORE;		// 話者（ウィンドウの話者アイコンに使う）
	std::string speakerName = "CORE";				// 話者名（感情の曲線を選ぶのに使う）
	std::string text;								// 本文（[br] で改行）
	std::vector<C_TextDecoration> decorations;		// 範囲の装飾（{c=255:0:0,s=40}文字{/}。書き方はプロローグと同じ）
	bool hasEmotion = false;						// 感情が設定されているか
	C_EmotionMix mix;								// 感情（複数の感情を割合で混ぜられる。書式はプロローグと同じ）
	std::string eventName;							// どのイベントで流したセリフか（同じイベントを連続で流さないための判定に使う）
};

class C_GameDialogue
{
	private:
		// ---------- 表示中・順番待ちのセリフ（ウィンドウと吹き出しで 1 つずつ持つ） ----------
		struct C_Channel
		{
			std::deque<C_GameDialogueLine> queue;	// 順番待ちのセリフ
			bool showing = false;					// セリフを表示中か
			C_GameDialogueLine current;				// 表示中のセリフ
			float timer = 0.0f;						// 次の 1 文字を出すまでの時間
			int lineIndex = 0;						// 文字送り中の行
			int charInLine = 0;						// その行の何文字目まで表示したか
			bool typed = false;						// 全部の文字を表示し終えたか
			float holdTimer = 0.0f;					// 全部表示し終えてからの時間
			int totalChars = 0;						// セリフ全体の文字数（表示し続ける時間の計算に使う）
			int voiceCounter = 0;					// 会話SEを鳴らす間隔を数える
			float voiceSpeed = 1.0f;				// このセリフの会話SEの速さ

			// 表示の指示（[wait] [speed] [instant] [hold]）
			int typedCount = 0;						// 表示し終えた文字の数（[br] を除く）
			size_t nextDirective = 0;				// 次に行う指示の番号
			float waitTimer = 0.0f;					// 一時停止の残り時間
			float speedScale = 1.0f;				// 文字を出す速さの倍率
			bool instant = false;					// 一気に表示している途中か
			float holdOverride = -1.0f;				// 出し終えてから消えるまでの時間（-1 なら文字数に合わせた時間）
		};
		C_Channel windowChannel;		// 画面上部のウィンドウ
		C_Channel bubbleChannel;		// キャラクターの吹き出し

		// ---------- 調整できる値（デバッグ画面で変更できる） ----------
		float charInterval = 0.05f;		// 1 文字を出す間隔（秒）
		float holdBase = 1.5f;			// 全部表示し終えてから消えるまでの基本の時間（秒）
		float holdPerChar = 0.06f;		// 1 文字あたりに足す表示時間（長いセリフほど長く表示する）
		bool playVoice = true;			// 文字送りに合わせて会話SEを鳴らすか
		int voiceCharInterval = 2;		// 何文字ごとに会話SEを鳴らすか
		int windowFontSize = 32;		// ウィンドウの文字の大きさ
		int bubbleFontSize = 26;		// 吹き出しの文字の大きさ
		float bubbleOffsetY = 10.0f;	// 吹き出しをキャラクターの頭上からさらに上にずらす量
		float characterHalfHeight = 30.0f;	// キャラクターの中心から頭の上までの高さ

		// ---------- 画面の部品 ----------
		Texture2D* windowTex = nullptr;		// ウィンドウの画像（吹き出しの本体にも同じ画像を使う）
		Texture2D* bubbleTex = nullptr;		// 吹き出しの本体
		Texture2D* tailTex = nullptr;		// 吹き出しのしっぽ
		Texture2D* coreIconTex = nullptr;	// 話者アイコン：コア
		Texture2D* playerIconTex = nullptr;	// 話者アイコン：プレイヤー
		C_MessageWindow* window = nullptr;	// 画面上部のウィンドウ
		C_TextRenderer* bubbleText = nullptr;	// 吹き出しの文字

		// ---------- 感情の演出（プロローグと同じ設定ファイルを使う） ----------
		C_EmotionPersonality personality;		// 話者 × 感情の種類ごとの曲線
		C_EmotionExpressionTable emotionTable;	// 感情の種類 → 文字の動き・色
		C_VoiceAnimationSettings voiceSettings;	// 感情ごとの会話SEの速さ

		// ---------- セリフのファイルの内容 ----------
		std::map<std::string, std::vector<C_GameDialogueLine>> events;	// イベント名（#回数 も含む）→ セリフ一覧
		std::vector<std::string> eventOrder;							// 回数を除いたイベント名を、ファイルに書かれていた順番で（デバッグ画面の表示用）

		// ---------- イベントの回数（ギミックに何度も阻まれたときなどに、セリフを変える） ----------
		float gameTime = 0.0f;							// このステージが始まってからの時間（秒）
		std::map<std::string, int> eventCounts;			// イベントごとの、流した回数
		std::string stageName;							// 今のステージ名（例："1-1"。空ならステージごとのセリフは探さない）
		std::map<std::string, float> eventLastPlayed;	// イベントごとの、最後に流した時間
		float eventCooldown = 2.5f;						// 同じイベントを流してから、次に流せるまでの秒数

		// ---------- 感情の余韻（前に表示したセリフの感情が、次のセリフにも残る） ----------
		C_EmotionResidue residue;						// 感情ごとの残りやすさ・余韻の感情（プロローグと同じ設定）
		std::map<std::string, C_EmotionMix> residueState;	// 話者ごとの、直前のセリフの実際の感情
		std::map<std::string, float> residueTime;		// 話者ごとの、直前のセリフを表示した時間
		float residueHalfLife = 15.0f;					// 余韻が時間で半分に薄れるまでの秒数（0 なら時間では薄れない）
		std::string lastEffectiveText[2];				// デバッグ表示用：ウィンドウ・吹き出しの直前のセリフの実際の感情

		// イベント名と回数から、流すセリフを探す（見つからなければ nullptr）
		const std::vector<C_GameDialogueLine>* FindEventLines(const std::string& eventName, int count)const;

		// そのイベントのセリフが表示中か、順番待ちにあるか
		bool IsEventActive(const std::string& eventName)const;

		// セリフに書かれた感情に、その話者の前のセリフからの余韻を足して、実際の感情を作る（話者の余韻の状態も更新する）
		C_EmotionMix ApplyResidue(const C_GameDialogueLine& line);

		// ---------- デバッグ画面 ----------
		bool isDebugMode = false;			// F1 で切り替える
		char testWindowText[256] = "";		// 試しに表示するウィンドウのセリフ
		char testBubbleText[256] = "";		// 試しに表示する吹き出しのセリフ

		// 1 行のセリフ（[話者][感情:程度]本文）を読み取る
		static void ParseLine(const std::string& raw, DialogueStyle style, C_GameDialogueLine& out);

		void StartNextLine(C_Channel& channel, DialogueStyle style);	// 順番待ちの先頭のセリフを表示し始める
		void UpdateChannel(C_Channel& channel, DialogueStyle style);	// 文字送り・表示時間を進める
		bool AdvanceOneChar(C_Channel& channel, DialogueStyle style, bool playSe);	// 1 文字進める（出し終えたら false）
		bool ApplyDirectives(C_Channel& channel);						// 今の文字の位置にある指示を行う（一時停止が始まったら true）
		int GetNextDirectiveIndex(const C_Channel& channel)const;		// 次の指示の文字の番号（無ければとても大きい数）
		static void ExtractDirectives(C_GameDialogueLine& line);		// 本文から指示を取り出して、本文から取り除く
		void SetVisibleChars(DialogueStyle style, int lineIndex, int charInLine);	// 表示する文字数を設定する（-1 で全部）
		int GetLineCount(DialogueStyle style)const;						// 表示中のセリフの行数
		int GetCharCountInLine(DialogueStyle style, int lineIndex)const;	// 表示中のセリフのその行の文字数

		void DrawBubble(const DirectX::SimpleMath::Vector3& characterPos);	// 吹き出しを描画する
		void DrawDebugWindow();												// ImGui：デバッグ画面

	public:
		void Init();		// 部品を作り、セリフのファイルを読み込む
		void Uninit();		// 部品を解放する
		void Update();		// 毎フレーム呼ぶ（文字送り・表示時間・デバッグ画面）
		void Draw(const DirectX::SimpleMath::Vector3& characterPos);	// 描画する（吹き出しは characterPos を基準にする）

		// イベントのセリフをすべて順番待ちに積む（流したら true）
		// 回数を 1 つ増やし、その回数に合ったセリフ（イベント名#回数）を流す
		// force が false なら、同じイベントのセリフが表示中か、前に流してから eventCooldown 秒以内のときは流さない
		bool PlayEvent(const std::string& eventName, bool force = false);
		// ステージ名を設定する（例："1-1"）。設定すると、PlayEvent は「イベント名_1-1」のセリフがあればそちらを先に使う（無ければ共通のイベント名）
		void SetStageName(const std::string& name) { stageName = name; }
		void ResetEventCounts();										// イベントの回数と、感情の余韻を最初の状態に戻す
		void Say(DialogueStyle style, const std::string& rawLine);		// セリフを 1 つ順番待ちに積む（"[CORE][IMPATIENCE:0.20]本文" の形）
		void Clear();													// 表示中・順番待ちのセリフをすべて消す
		void Advance(DialogueStyle style);								// 文字送り中なら全文を出し、出し終えていれば次のセリフへ進める（Enter で送るとき）

		bool IsShowing(DialogueStyle style)const;						// その表示のしかたでセリフを表示中か

		bool IsDebugMode()const { return isDebugMode; }					// デバッグモード（F1）を開いているか
		void SetDebugMode(bool open) { isDebugMode = open; }			// デバッグモードを開く / 閉じる（アイテムを使ったら、演出を見せるために閉じる）

		bool LoadFromFile(const std::string& path);						// セリフのファイルを読み込む
};
