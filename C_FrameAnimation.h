#pragma once
#include <string>
#include <vector>

// ================================================================================================================================================
// コマ割りアニメーションの「再生のしかた」を表すデータと、それを再生する部品
//
// 画像は横一列にコマが並んでいるものとし、次の 3 種類のルールで再生のしかたを変えられる
// 　・範囲ループ（repeat）… start 〜 end コマ目を count 回くり返してから先へ進む
// 　・一時停止（hold）   … frame コマ目で seconds 秒だけ止まる（そのコマを通るたびに止まる）
// 　・速度変更（speed）  … start 〜 end コマ目を speed 倍の速さで再生する
//
// ルールから「どのコマを何秒表示するか」の並び（タイムライン）を作り、それを順に再生する
// コマ番号はすべて 0 始まり（ツールの表示も 0 始まり）
// ================================================================================================================================================

// 範囲ループ：start 〜 end コマ目を count 回（合計で）再生する
struct C_AnimLoopRange
{
	int start = 0;
	int end = 0;
	int count = 2;
};

// 一時停止：frame コマ目を表示したまま seconds 秒止まる
struct C_AnimHold
{
	int frame = 0;
	float seconds = 0.5f;
};

// 速度変更：start 〜 end コマ目を speed 倍で再生する（2.0 で 2 倍速、0.5 で半分の速さ）
struct C_AnimSpeedRange
{
	int start = 0;
	int end = 0;
	float speed = 2.0f;
};

// タイムラインの 1 区切り：frame コマ目を duration 秒表示する
struct C_AnimStep
{
	int frame = 0;
	float duration = 0.1f;
};

// 別のアニメーションへ切り替えるタイミング（再生中のアニメーション側の設定）
enum class C_AnimInterrupt
{
	IMMEDIATE = 0,		// 途中でもすぐ切り替える
	END_OF_CYCLE = 1,	// 今の 1 周（1 回だけ再生するものは最後）まで再生してから切り替える
};

// ------------------------------------------------------------------------------------------------------------------------------------------------
// 1 種類分のアニメーションの設定
// ------------------------------------------------------------------------------------------------------------------------------------------------
struct C_FrameAnimData
{
	std::string name;					// 名前（WAIT / WALK など。保存ファイルの見出しになる）
	std::string texturePath;			// 画像のパス
	int frameCount = 1;					// コマ数（横に並んでいる数）
	float interval = 0.1f;				// 1 コマの基本の表示時間（秒）

	// ---------- 再生の優先順位 ----------
	int priority = 0;					// 優先度（大きいほど強い。再生中のものより低いアニメーションには割り込まれない）
	C_AnimInterrupt interrupt = C_AnimInterrupt::IMMEDIATE;	// 自分より優先度が同じか高いものが来たとき、いつ切り替えるか
	bool lockMove = false;				// 再生し終わるまでプレイヤーの移動を待たせる（1 回だけ再生するものだけ有効）
	float enterDelay = 0.0f;			// このアニメーションに切り替わるまでの待ち時間（秒。待機で使う：止まってからこの時間は、直前のアニメーションをくり返す）

	std::vector<C_AnimLoopRange> loops;		// 範囲ループ
	std::vector<C_AnimHold> holds;			// 一時停止
	std::vector<C_AnimSpeedRange> speeds;	// 速度変更

	// frame コマ目の表示時間（速度変更と一時停止を反映したもの）
	float GetFrameDuration(int frame) const;

	// ルールからタイムラインを作る
	std::vector<C_AnimStep> BuildTimeline() const;

	// コマ番号が範囲外にならないように直す（コマ数を変えたあとなどに呼ぶ）
	void Clamp();
};

// ------------------------------------------------------------------------------------------------------------------------------------------------
// 複数のアニメーション設定をまとめて保存・読み込みする
// 保存形式（テキスト）：
// 　[WALK]
// 　texture=assets/animation/Slime_Game_Walk.png
// 　frames=6
// 　interval=0.08
// 　repeat=2,4,3      … 範囲ループ start,end,count
// 　hold=5,0.5        … 一時停止 frame,seconds
// 　speed=0,2,2.0     … 速度変更 start,end,speed
// 　priority=1        … 優先度
// 　interrupt=0       … 切り替えのタイミング（0：すぐ　1：1 周終わってから）
// 　lockmove=0        … 再生し終わるまで移動を待たせるか（0 / 1）
// 　enterdelay=2.0    … このアニメーションに切り替わるまでの待ち時間（秒。待機で使う）
// ------------------------------------------------------------------------------------------------------------------------------------------------
namespace C_FrameAnimFile
{
	// path を読み込み、同じ名前の設定を上書きする（ファイルが無ければ何もしないで false）
	bool Load(const std::string& path, std::vector<C_FrameAnimData>& inOutList);

	// まとめて保存する
	bool Save(const std::string& path, const std::vector<C_FrameAnimData>& list);
}

// ------------------------------------------------------------------------------------------------------------------------------------------------
// タイムラインを再生する部品
// ------------------------------------------------------------------------------------------------------------------------------------------------
class C_FrameAnimPlayer
{
	private:
	std::vector<C_AnimStep> timeline;
	int step = 0;				// 今のタイムラインの位置
	float timer = 0.0f;			// 今の区切りに入ってからの時間
	bool isLoop = true;			// 最後まで行ったら最初に戻るか
	bool isFinished = false;	// ループしないとき、最後まで再生し終わったか
	bool isPlaying = true;		// 再生中か（一時停止中は進まない）
	int cycleCount = 0;			// 最初に戻った回数（「1 周終わったら切り替える」の判定に使う）

	public:
	// データからタイムラインを作り直す（restart = true なら最初から、false なら同じ位置あたりから続ける）
	void Build(const C_FrameAnimData& data, bool restart);

	void Restart();
	void Update(float delta);

	void SetLoop(bool loop) { isLoop = loop; }
	void SetPlaying(bool playing) { isPlaying = playing; }
	bool IsPlaying() const { return isPlaying; }
	bool IsFinished() const { return isFinished; }
	int GetCycleCount() const { return cycleCount; }

	int GetFrame() const;				// 今表示するコマ
	int GetStep() const { return step; }
	void SeekStep(int s);				// タイムラインの位置を直接変える（ツールのコマ送り用）
	float GetElapsed() const;			// 最初からの経過時間
	float GetTotalTime() const;			// 1 周の長さ
	const std::vector<C_AnimStep>& GetTimeline() const { return timeline; }
};
