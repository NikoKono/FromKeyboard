#pragma once

#include <xaudio2.h>

// サウンドファイル
typedef enum
{
	SOUND_LABEL_BGM000 = 0,		                        // タイトル
	SOUND_LABEL_BGM001,			                        // セレクト
	SOUND_LABEL_BGM002,			                        // チュートリアル
	SOUND_LABEL_BGM003,			                        // ゲーム_1
    SOUND_LABEL_BGM004,			                        // ゲーム_2
    SOUND_LABEL_BGM005,			                        // ゲーム_3
    SOUND_LABEL_BGM006,			                        // ゲーム_4
    SOUND_LABEL_BGM007,			                        // リザルト

	SOUND_LABEL_SE000,			                        // オプション調整
	SOUND_LABEL_SE001,			                        // 戻る
	SOUND_LABEL_SE002,			                        // 上る
	SOUND_LABEL_SE003,			                        // ほこり
	SOUND_LABEL_SE004,			                        // 落下
	SOUND_LABEL_SE005,			                        // フィールド移動
	SOUND_LABEL_SE006,			                        // ゲームクリア
	SOUND_LABEL_SE007,			                        // ゲームスタート
	SOUND_LABEL_SE008,			                        // ステージキーライン伸び
	SOUND_LABEL_SE009,			                        // セーブ
	SOUND_LABEL_SE010,			                        // セレクトキー出現
	SOUND_LABEL_SE011,			                        // 選択
	SOUND_LABEL_SE012,			                        // 決定
	SOUND_LABEL_SE013,			                        // 飛び越え
	SOUND_LABEL_SE014,			                        // キーオフ
	SOUND_LABEL_SE015,			                        // キーオン
	SOUND_LABEL_SE016,			                        // 移動
	SOUND_LABEL_SE017,			                        // オプションを開く
	SOUND_LABEL_SE018,			                        // 会話

	SOUND_LABEL_MAX,			                        // サウンドの最大値
} SOUND_LABEL;

class Sound {
private:
	float m_bgmVolume = 1.0f;	                        // BGM全体の音量
	float m_seVolume = 1.0f;	                        // SE

	// BGM のフェード（暗転・明転に合わせて、流れている BGM をだんだん小さく／大きくする）
	// 実際の BGM の音量 = m_bgmVolume（オプションの設定）× m_bgmFade（フェードの倍率 0〜1）
	float m_bgmFade = 1.0f;			// 今のフェードの倍率
	float m_bgmFadeFrom = 1.0f;		// フェードを始めたときの倍率
	float m_bgmFadeTo = 1.0f;		// フェードの行き先の倍率
	float m_bgmFadeTime = 0.0f;		// フェードにかける秒数
	float m_bgmFadeTimer = 0.0f;	// フェードを始めてからの秒数
	bool m_bgmFading = false;		// フェード中か
	bool m_bgmStopAfterFade = false;	// フェードアウトし終えたら BGM を止めるか

	void ApplyBGMVolume();			// 流れている BGM すべてに、m_bgmVolume × m_bgmFade を反映する
	static bool IsBGM(int label) { return label >= SOUND_LABEL_BGM000 && label <= SOUND_LABEL_BGM007; }

	                        // パラメータ構造体
	typedef struct
	{
		LPCSTR filename;		                        // 音声ファイルまでのパスを設定
		bool bLoop;										// trueでループ。通常BGMはtrue、SEはfalse。
	} PARAM;

	PARAM m_param[SOUND_LABEL_MAX] =
	{
		{"sounds/BGM/Title.wav", true},					// タイトル
        {"sounds/BGM/Select.wav",true},					// セレクト
        {"sounds/BGM/Tutorial.wav",true},				// チュートリアル
        {"sounds/BGM/Field_1.wav",true},				// ゲーム_1
        {"sounds/BGM/Field_2.wav",true},				// ゲーム_2
		{"sounds/BGM/Field_3.wav",true},				// ゲーム_3
        {"sounds/BGM/Field_4.wav",true},				// ゲーム_4
        {"sounds/BGM/Result.wav",true},					// リザルト

		{"sounds/SE/OptionAdjustment.wav",false},		// オプション調整
		{"sounds/SE/Back.wav",false},					// 戻る
		{"sounds/SE/Clamp.wav",false},					// 上る
		{"sounds/SE/Dust.wav",false},					// ほこり
		{"sounds/SE/Fall.wav",false},					// 落下
		{"sounds/SE/FieldChange.wav",false},			// フィールド移動
		{"sounds/SE/GameFinish.wav",false},				// ゲームクリア
		{"sounds/SE/GameStart.wav",false},				// ゲームスタート
		{"sounds/SE/Line.wav",false},					// ステージキーライン伸び
		{"sounds/SE/Save.wav",false},					// セーブ
		{"sounds/SE/SelectKeyAppearance.wav",false},	// セレクトキー出現
		{"sounds/SE/Choice.wav",false},					// 選択
		{"sounds/SE/Decision.wav",false},				// 決定
		{"sounds/SE/JumpOver.wav",false},				// 飛び越え
		{"sounds/SE/KeyOff.wav",false},					// キーオフ
		{"sounds/SE/KeyOn.wav",false},					// キーオン
		{"sounds/SE/Move.wav",false},					// 移動
		{"sounds/SE/OpenOption.wav",false},				// オプションを開く
		{"sounds/SE/Talk.wav",false},					// 会話
	};

	IXAudio2* m_pXAudio2 = NULL;
	IXAudio2MasteringVoice* m_pMasteringVoice = NULL;
	//IXAudio2 * m_pXAudio2 = nullptr;
	//IXAudio2MasteringVoice * m_pMasteringVoice = nullptr;
	IXAudio2SourceVoice* m_pSourceVoice[SOUND_LABEL_MAX];
	WAVEFORMATEXTENSIBLE m_wfx[SOUND_LABEL_MAX]; // WAVフォーマット
	XAUDIO2_BUFFER m_buffer[SOUND_LABEL_MAX];
	BYTE* m_DataBuffer[SOUND_LABEL_MAX];
	float m_playbackSpeed[SOUND_LABEL_MAX] = {};	// 再生速度（0 は未設定 = 等速として扱う）

	HRESULT FindChunk(HANDLE, DWORD, DWORD&, DWORD&);
	HRESULT ReadChunkData(HANDLE, void*, DWORD, DWORD);

public:
	// ゲームループ開始前に呼び出すサウンドの初期化処理
	HRESULT Init(void);

	// ゲームループ終了後に呼び出すサウンドの解放処理
	void Uninit(void);

	// 引数で指定したサウンドを再生する
	void Play(SOUND_LABEL label);

	// 引数で指定したサウンドを停止する
	void Stop(SOUND_LABEL label);

	// 引数で指定したサウンドの再生を再開する
	void Resume(SOUND_LABEL label);

	// 引数で指定したサウンドの再生速度を設定する（1.0 で等速、0.25 ～ 2.0）
	// 次に Play したときにも同じ速度で再生される
	void SetPlaybackSpeed(SOUND_LABEL label, float speed);

	void SetBGMVolume( float volume );
	void SetSEVolume( float volume );

	float GetBGMVolume( )const{ return m_bgmVolume; }

	// ---------- BGM のフェード ----------
	// 暗転（FadeOut）・明転（FadeIn）のトランジションと同じ秒数を渡して使う
	// ・FadeOutBGM … 流れている BGM すべてを、seconds 秒かけて 0 まで小さくする。小さくなりきったら止め、倍率を 1 に戻す
	// ・FadeInBGM  … 流れている BGM すべてを、0 から seconds 秒かけて元の音量まで大きくする
	// ・UpdateFade … フェードを進める（C_Game::Update から毎フレーム呼んでいる）
	// ・新しい BGM を Play したら、途中のフェードは取り消して元の音量で流す
	//   （フェードアウトの途中で次のシーンが BGM を流しても、止められないように）
	void FadeOutBGM( float seconds );
	void FadeInBGM( float seconds );
	void UpdateFade( float deltaTime );
	bool IsBGMFading( )const{ return m_bgmFading; }
	float GetBGMFade( )const{ return m_bgmFade; }
	float GetSEVolume( )const{ return m_seVolume; }

	// マスター音量
	void SetMasterVolume( float volume );

	void SaveVolumeSettings( );
	void LoadVolumeSettings( );
};

extern Sound g_Sound;