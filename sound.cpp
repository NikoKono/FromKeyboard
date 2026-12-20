#include "sound.h"
#include "C_AutoTest.h"     // 自動テスト中は音量を保存しない（SkipSave）
#include <fstream>

#ifdef _XBOX //Big-Endian
#define fourccRIFF 'RIFF'
#define fourccDATA 'data'
#define fourccFMT 'fmt '
#define fourccWAVE 'WAVE'
#define fourccXWMA 'XWMA'
#define fourccDPDS 'dpds'
#endif
#ifndef _XBOX //Little-Endian
#define fourccRIFF 'FFIR'
#define fourccDATA 'atad'
#define fourccFMT ' tmf'
#define fourccWAVE 'EVAW'
#define fourccXWMA 'AMWX'
#define fourccDPDS 'sdpd'
#endif

Sound g_Sound;

//=============================================================================
// 初期化
//=============================================================================
HRESULT Sound::Init()
{
	//g_Sound.Play( SOUND_LABEL_BGM001 );

	HRESULT hr;

	HANDLE hFile;
	DWORD  dwChunkSize;
	DWORD  dwChunkPosition;
	DWORD  filetype;

	// COMの初期化
	hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
	if (FAILED(hr)) {
		CoUninitialize();
		return -1;
	}

	/**** Create XAudio2 ****/
	hr = XAudio2Create(&m_pXAudio2, 0);		// 第二引数は､動作フラグ デバッグモードの指定(現在は未使用なので0にする)
	//hr=XAudio2Create(&g_pXAudio2, 0, XAUDIO2_DEFAULT_PROCESSOR);		// 第三引数は、windowsでは無視
	if (FAILED(hr)) {
		CoUninitialize();
		return -1;
	}

	/**** Create Mastering Voice ****/
	hr = m_pXAudio2->CreateMasteringVoice(&m_pMasteringVoice);			// 今回はＰＣのデフォルト設定に任せている
	/*, XAUDIO2_DEFAULT_CHANNELS, XAUDIO2_DEFAULT_SAMPLERATE, 0, 0, NULL*/		// 本当６個の引数を持っている
	if (FAILED(hr)) {
		if (m_pXAudio2)	m_pXAudio2->Release();
		CoUninitialize();
		return -1;
	}

	/**** Initalize Sound ****/
	for (int i = 0; i < SOUND_LABEL_MAX; i++)
	{
		memset(&m_wfx[i], 0, sizeof(WAVEFORMATEXTENSIBLE));
		memset(&m_buffer[i], 0, sizeof(XAUDIO2_BUFFER));

		hFile = CreateFileA(m_param[i].filename, GENERIC_READ, FILE_SHARE_READ, NULL,
			OPEN_EXISTING, 0, NULL);
		if (hFile == INVALID_HANDLE_VALUE) {
			return HRESULT_FROM_WIN32(GetLastError());
		}
		if (SetFilePointer(hFile, 0, NULL, FILE_BEGIN) == INVALID_SET_FILE_POINTER) {
			return HRESULT_FROM_WIN32(GetLastError());
		}

		HRESULT hr;

		hr = FindChunk( hFile,fourccRIFF,dwChunkSize,dwChunkPosition );
		if(FAILED( hr )) { CloseHandle( hFile ); return hr; }

		hr = ReadChunkData( hFile,&filetype,sizeof( DWORD ),dwChunkPosition );
		if(FAILED( hr )) { CloseHandle( hFile ); return hr; }
		if(filetype != fourccWAVE) { CloseHandle( hFile ); return S_FALSE; }

		// ★fmtチャンクが見つからなかった場合のチェックを追加
		hr = FindChunk( hFile,fourccFMT,dwChunkSize,dwChunkPosition );
		if(FAILED( hr ) || hr == S_FALSE) {
			char buf[256];
			sprintf_s( buf,"fmtチャンクが見つかりません: %s (index=%d)\n",m_param[i].filename,i );
			OutputDebugStringA( buf );
			CloseHandle( hFile );
			return E_FAIL;
		}
		ReadChunkData( hFile,&m_wfx[i],dwChunkSize,dwChunkPosition );

		// ★dataチャンクが見つからなかった場合のチェックを追加
		hr = FindChunk( hFile,fourccDATA,dwChunkSize,dwChunkPosition );
		if(FAILED( hr ) || hr == S_FALSE) {
			char buf[256];
			sprintf_s( buf,"dataチャンクが見つかりません: %s (index=%d)\n",m_param[i].filename,i );
			OutputDebugStringA( buf );
			CloseHandle( hFile );
			return E_FAIL;
		}
		m_DataBuffer[i] = new BYTE[dwChunkSize];
		ReadChunkData( hFile,m_DataBuffer[i],dwChunkSize,dwChunkPosition );

		CloseHandle( hFile );

		m_buffer[i].AudioBytes = dwChunkSize;
		m_buffer[i].pAudioData = m_DataBuffer[i];
		m_buffer[i].Flags = XAUDIO2_END_OF_STREAM;
		if(m_param[i].bLoop)
			m_buffer[i].LoopCount = XAUDIO2_LOOP_INFINITE;
		else
			m_buffer[i].LoopCount = 0;

		m_pXAudio2->CreateSourceVoice( &m_pSourceVoice[i],&(m_wfx[i].Format) );

		hFile = CreateFileA( m_param[i].filename,GENERIC_READ,FILE_SHARE_READ,NULL,
			OPEN_EXISTING,0,NULL );
		if(hFile == INVALID_HANDLE_VALUE) {
			// ★このログが出力されているか確認してほしい
			char buf[256];
			sprintf_s( buf,"音声ファイルが見つかりません: %s (index=%d)\n",m_param[i].filename,i );
			OutputDebugStringA( buf );
			return HRESULT_FROM_WIN32( GetLastError( ) );
		}
	}

	return hr;
}

//=============================================================================
// 開放処理
//=============================================================================
void Sound::Uninit(void)
{
	for (int i = 0; i < SOUND_LABEL_MAX; i++)
	{
		if (m_pSourceVoice[i])
		{
			m_pSourceVoice[i]->Stop(0);
			m_pSourceVoice[i]->FlushSourceBuffers();
			m_pSourceVoice[i]->DestroyVoice();			// オーディオグラフからソースボイスを削除
			delete[]  m_DataBuffer[i];
		}
	}

	m_pMasteringVoice->DestroyVoice();

	if (m_pXAudio2) m_pXAudio2->Release();

	// COMの破棄
	CoUninitialize();
}

//=============================================================================
// 再生
//=============================================================================
void Sound::Play(SOUND_LABEL label)
{
	if(label < 0 || label >= SOUND_LABEL_MAX)
	{
		return;		// 不正なラベル
	}

	IXAudio2SourceVoice*& pSV = m_pSourceVoice[(int)label];

	if (pSV != nullptr)
	{
		pSV->DestroyVoice();
		pSV = nullptr;
	}

	//// ソースボイス作成
	//m_pXAudio2->CreateSourceVoice(&pSV, &(m_wfx[(int)label].Format));

	HRESULT hr = m_pXAudio2->CreateSourceVoice( &pSV,&(m_wfx[(int)label].Format) );

	if(FAILED( hr ) || pSV == nullptr)
	{
		char buf[256];
		sprintf_s( buf,"CreateSourceVoice failed for label %d! HRESULT = 0x%08X\n",(int)label,hr );
		OutputDebugStringA( buf );
		return;   // 失敗したらここで終了し、クラッシュを防ぐ

	}

	pSV->SubmitSourceBuffer(&(m_buffer[(int)label]));	// ボイスキューに新しいオーディオバッファーを追加

	// 再生速度を反映（未設定の場合は等速）
	float speed = (m_playbackSpeed[(int)label] > 0.0f) ? m_playbackSpeed[(int)label] : 1.0f;
	pSV->SetFrequencyRatio(speed);

	// 作成直後、カテゴリーに応じた音量を適応
	if(label >= SOUND_LABEL_BGM000 && label <= SOUND_LABEL_BGM007)
	{
		// 新しい BGM を流すときは、途中のフェードを取り消して元の音量で流す
		m_bgmFading = false;
		m_bgmStopAfterFade = false;
		m_bgmFade = 1.0f;
		pSV->SetVolume( m_bgmVolume * m_bgmFade );
	}

	else
	{
		pSV->SetVolume( m_seVolume );
	}

	// 再生
	pSV->Start(0);
}

//=============================================================================
// 停止
//=============================================================================
void Sound::Stop(SOUND_LABEL label)
{
	if (m_pSourceVoice[(int)label] == NULL) return;

	XAUDIO2_VOICE_STATE xa2state;
	m_pSourceVoice[(int)label]->GetState(&xa2state);
	if (xa2state.BuffersQueued)
	{
		m_pSourceVoice[(int)label]->Stop(0);
	}
}

//=============================================================================
// 一時停止
//=============================================================================
void Sound::Resume(SOUND_LABEL label)
{
	IXAudio2SourceVoice*& pSV = m_pSourceVoice[(int)label];
	pSV->Start();
}

//=============================================================================
// BGM音量の設定
// 現在再生中の全BGMボイスに対して音量を反映
//=============================================================================
void Sound::SetBGMVolume( float volume )
{
	m_bgmVolume = volume;

	// 流れている BGM に反映する（フェード中なら、フェードの倍率も掛ける）
	ApplyBGMVolume( );
}

//=============================================================================
// 流れている BGM すべてに、オプションの音量 × フェードの倍率を反映する
//=============================================================================
void Sound::ApplyBGMVolume( )
{
	for(int i = SOUND_LABEL_BGM000; i <= SOUND_LABEL_BGM007; i++)
	{
		if(m_pSourceVoice[i] != nullptr)
		{
			m_pSourceVoice[i]->SetVolume( m_bgmVolume * m_bgmFade );
		}
	}
}

//=============================================================================
// BGM のフェードアウト：流れている BGM すべてを、seconds 秒かけて小さくする
//=============================================================================
void Sound::FadeOutBGM( float seconds )
{
	m_bgmFadeFrom = m_bgmFade;
	m_bgmFadeTo = 0.0f;
	m_bgmFadeTime = (seconds > 0.0f) ? seconds : 0.0f;
	m_bgmFadeTimer = 0.0f;
	m_bgmFading = true;
	m_bgmStopAfterFade = true;

	if(m_bgmFadeTime <= 0.0f)
	{
		UpdateFade( 0.0f );		// 0 秒なら、すぐに止める
	}
}

//=============================================================================
// BGM のフェードイン：流れている BGM すべてを、0 から seconds 秒かけて元の音量にする
//=============================================================================
void Sound::FadeInBGM( float seconds )
{
	m_bgmFade = 0.0f;
	m_bgmFadeFrom = 0.0f;
	m_bgmFadeTo = 1.0f;
	m_bgmFadeTime = (seconds > 0.0f) ? seconds : 0.0f;
	m_bgmFadeTimer = 0.0f;
	m_bgmFading = true;
	m_bgmStopAfterFade = false;
	ApplyBGMVolume( );

	if(m_bgmFadeTime <= 0.0f)
	{
		UpdateFade( 0.0f );
	}
}

//=============================================================================
// フェードを進める（毎フレーム呼ぶ）
//=============================================================================
void Sound::UpdateFade( float deltaTime )
{
	if(!m_bgmFading)
	{
		return;
	}

	m_bgmFadeTimer += deltaTime;
	float rate = (m_bgmFadeTime > 0.0f) ? (m_bgmFadeTimer / m_bgmFadeTime) : 1.0f;
	if(rate > 1.0f)
	{
		rate = 1.0f;
	}
	m_bgmFade = m_bgmFadeFrom + (m_bgmFadeTo - m_bgmFadeFrom) * rate;
	ApplyBGMVolume( );

	if(rate < 1.0f)
	{
		return;
	}

	// ---------- フェードが終わった ----------
	m_bgmFading = false;
	if(m_bgmStopAfterFade)
	{
		// 小さくなりきった BGM を止め、次に流す BGM のために倍率を元に戻す
		for(int i = SOUND_LABEL_BGM000; i <= SOUND_LABEL_BGM007; i++)
		{
			Stop( static_cast<SOUND_LABEL>(i) );
		}
		m_bgmStopAfterFade = false;
		m_bgmFade = 1.0f;
		ApplyBGMVolume( );
	}
}

//=============================================================================
// SE音量の設定
//=============================================================================
void Sound::SetSEVolume( float volume )
{
	m_seVolume = volume;

	// SEのラベル範囲
	for(int i = SOUND_LABEL_SE000; i < SOUND_LABEL_MAX; i++)
	{
		if(m_pSourceVoice[i] != nullptr)
		{
			m_pSourceVoice[i]->SetVolume( volume );
		}
	}
}

// ==================================================================================
// マスター音量の設定
// ==================================================================================
void Sound::SetMasterVolume( float volume )
{
	if(m_pMasteringVoice != nullptr)
	{
		m_pMasteringVoice->SetVolume( volume );
	}
}

void Sound::SaveVolumeSettings( )
{
	// 自動テスト中なら（オプション画面はキーで操作できるので、テストで音量が書き換わらないように）
	if(C_AutoTest::SkipSave( "save/sound_settings.txt" ))
	{
		return;     // 保存しない
	}

	std::ofstream ofs( "save/sound_settings.txt" );
	if(!ofs)
	{
		return;
	}

	ofs << "BGMVolume : " << m_bgmVolume << "\n"
		<< "SEVolume : " << m_seVolume << "\n";

}

void Sound::LoadVolumeSettings( )
{
	std::ifstream ifs( "save/sound_settings.txt" );
	if(!ifs)
	{
		return;				// ファイルがなければデフォルトのまま
	}

	std::string label;
	std::string colon;
	float value = 0;

	while(ifs >> label)
	{
		if(label == "BGMVolume")
		{
			ifs >> colon >> value;
			SetBGMVolume( value );
		}
	}
}

//=============================================================================
// ユーティリティ関数群
//=============================================================================
HRESULT Sound::FindChunk(HANDLE hFile, DWORD fourcc, DWORD& dwChunkSize, DWORD& dwChunkDataPosition)
{
	HRESULT hr = S_OK;
	if (INVALID_SET_FILE_POINTER == SetFilePointer(hFile, 0, NULL, FILE_BEGIN))
		return HRESULT_FROM_WIN32(GetLastError());
	DWORD dwChunkType;
	DWORD dwChunkDataSize;
	DWORD dwRIFFDataSize = 0;
	DWORD dwFileType;
	DWORD bytesRead = 0;
	DWORD dwOffset = 0;
	while (hr == S_OK)
	{
		DWORD dwRead;
		if (0 == ReadFile(hFile, &dwChunkType, sizeof(DWORD), &dwRead, NULL))
			hr = HRESULT_FROM_WIN32(GetLastError());
		if (0 == ReadFile(hFile, &dwChunkDataSize, sizeof(DWORD), &dwRead, NULL))
			hr = HRESULT_FROM_WIN32(GetLastError());
		switch (dwChunkType)
		{
		case fourccRIFF:
			dwRIFFDataSize = dwChunkDataSize;
			dwChunkDataSize = 4;
			if (0 == ReadFile(hFile, &dwFileType, sizeof(DWORD), &dwRead, NULL))
				hr = HRESULT_FROM_WIN32(GetLastError());
			break;
		default:
			if (INVALID_SET_FILE_POINTER == SetFilePointer(hFile, dwChunkDataSize, NULL, FILE_CURRENT))
				return HRESULT_FROM_WIN32(GetLastError());
		}
		dwOffset += sizeof(DWORD) * 2;
		if (dwChunkType == fourcc)
		{
			dwChunkSize = dwChunkDataSize;
			dwChunkDataPosition = dwOffset;
			return S_OK;
		}
		dwOffset += dwChunkDataSize;
		if (bytesRead >= dwRIFFDataSize) return S_FALSE;
	}
	return S_OK;
}

HRESULT Sound::ReadChunkData(HANDLE hFile, void* buffer, DWORD buffersize, DWORD bufferoffset)
{
	HRESULT hr = S_OK;
	if (INVALID_SET_FILE_POINTER == SetFilePointer(hFile, bufferoffset, NULL, FILE_BEGIN))
		return HRESULT_FROM_WIN32(GetLastError());
	DWORD dwRead;
	if (0 == ReadFile(hFile, buffer, buffersize, &dwRead, NULL))
		hr = HRESULT_FROM_WIN32(GetLastError());
	return hr;
}

//=============================================================================
// 再生速度の設定
// XAudio2 の周波数比を変えるため、速度と一緒に音の高さも変わる
//=============================================================================
void Sound::SetPlaybackSpeed(SOUND_LABEL label, float speed)
{
	if(label < 0 || label >= SOUND_LABEL_MAX)
	{
		return;		// 不正なラベル
	}

	// CreateSourceVoice の既定の上限（XAUDIO2_DEFAULT_FREQ_RATIO = 2.0）を超えないようにする
	if(speed < 0.25f) speed = 0.25f;
	if(speed > 2.0f)  speed = 2.0f;

	m_playbackSpeed[(int)label] = speed;

	// 再生中のボイスがあればすぐに反映する
	if(m_pSourceVoice[(int)label] != nullptr)
	{
		m_pSourceVoice[(int)label]->SetFrequencyRatio(speed);
	}
}
