#include "C_GameDialogue.h"
#include "C_GameTime.h"
#include "C_TextParser.h"
#include "C_TextEncodingHelper.h"
#include "input.h"
#include "sound.h"
#include "system/imgui/imgui.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>

// =============================================================================================================================================
// 初期化
// 処理の流れ
//   1. 感情の演出の設定（感情の曲線・文字の動きと色・会話SEの速さ）を読み込む
//   2. ウィンドウ・吹き出しの画像と、話者アイコンを読み込む
//   3. 画面上部のウィンドウと、吹き出しの文字を作る
//   4. セリフのファイルを読み込む
// =============================================================================================================================================
void C_GameDialogue::Init()
{
	// ---------- 1. 感情の演出の設定を読み込む（プロローグで調整したものをそのまま使う） ----------
	emotionTable.Init();
	personality.LoadFromFile("save/emotion_curves.txt");
	voiceSettings.InitDefaults();
	voiceSettings.LoadFromFile("save/voice_animation.txt");

	// 感情の余韻（プロローグで調整したものをそのまま使う）。イベントの回数と余韻の状態は、ステージごとに最初から
	residue.InitDefaults();
	residue.LoadFromFile("save/emotion_residue.txt");
	ResetEventCounts();

	// ---------- 2. 画像を読み込む ----------
	windowTex = new Texture2D();
	windowTex->SetTexture("assets/texture/Game/MessageWindow.png");
	windowTex->Init();

	// 吹き出しの本体はウィンドウと同じ画像（白地に黒枠の角丸）を、文字の大きさに合わせて伸び縮みさせて使う
	bubbleTex = new Texture2D();
	bubbleTex->SetTexture("assets/texture/Game/MessageWindow.png");
	bubbleTex->Init();

	// 吹き出しのしっぽ（上の辺は枠線なし。本体の下側に重ねて、つながって見えるようにする）
	tailTex = new Texture2D();
	tailTex->SetTexture("assets/texture/Game/SpeechBubbleTail.png");
	tailTex->Init();

	coreIconTex = new Texture2D();
	coreIconTex->SetTexture("assets/texture/Slime.png");
	coreIconTex->Init();

	playerIconTex = new Texture2D();
	playerIconTex->SetTexture("assets/texture/Prologue/Icon_Normal.png");
	playerIconTex->Init();

	// ---------- 3. 画面上部のウィンドウと、吹き出しの文字を作る ----------
	window = new C_MessageWindow();
	window->SetWindowTexture(windowTex);
	window->RegisterSpeakerIcon(SpeakerType::CORE, coreIconTex);
	window->RegisterSpeakerIcon(SpeakerType::PLAYER, playerIconTex);
	window->Init();

	// Init で画面下に置かれるため、画面上部に移す（画面の高さは 720、中心が 0）
	window->pos = { 0.0f, 245.0f, 0.0f };
	window->scale = { 1000.0f, 210.0f, 0.0f };

	bubbleText = new C_TextRenderer();
	bubbleText->Init();

	// ---------- 4. セリフのファイルを読み込む ----------
	LoadFromFile("save/game_dialogue.txt");
}

// =============================================================================================================================================
// 部品を解放する
// =============================================================================================================================================
void C_GameDialogue::Uninit()
{
	// 会話SEが鳴り続けないように止め、速さを元に戻す
	g_Sound.Stop(SOUND_LABEL_SE018);
	g_Sound.SetPlaybackSpeed(SOUND_LABEL_SE018, 1.0f);

	if (window != nullptr)
	{
		window->Uninit();
		delete window;
		window = nullptr;
	}

	if (bubbleText != nullptr)
	{
		bubbleText->Uninit();
		delete bubbleText;
		bubbleText = nullptr;
	}

	Texture2D** textures[] = { &windowTex, &bubbleTex, &tailTex, &coreIconTex, &playerIconTex };
	for (Texture2D** tex : textures)
	{
		if (*tex != nullptr)
		{
			(*tex)->Uninit();
			delete *tex;
			*tex = nullptr;
		}
	}
}

// =============================================================================================================================================
// 1 行のセリフ（[話者][感情:程度]本文）を読み取る
// =============================================================================================================================================
void C_GameDialogue::ParseLine(const std::string& raw, DialogueStyle style, C_GameDialogueLine& out)
{
	out = C_GameDialogueLine();
	out.style = style;
	out.text = raw;

	// ---------- 先頭の [話者] ----------
	if (!out.text.empty() && out.text[0] == '[')
	{
		size_t close = out.text.find(']');
		if (close != std::string::npos)
		{
			std::string name = out.text.substr(1, close - 1);

			if (name == "CORE")
			{
				out.speaker = SpeakerType::CORE;
			}
			else if (name == "PLAYER")
			{
				out.speaker = SpeakerType::PLAYER;
			}
			else
			{
				out.speaker = SpeakerType::NONE;	// 話者なし（ウィンドウの話者アイコンを出さない）
			}

			out.speakerName = name;
			out.text = out.text.substr(close + 1);
		}
	}

	// ---------- その直後の [感情:程度]、または複数の感情を混ぜた [感情=割合,感情=割合:程度] ----------
	if (!out.text.empty() && out.text[0] == '[')
	{
		size_t close = out.text.find(']');

		// 中身が感情タグとして読み取れた場合だけ取り除く（[br] は感情タグとして読み取れないのでそのまま）
		if (close != std::string::npos && ParseEmotionTag(out.text.substr(1, close - 1), out.mix))
		{
			out.hasEmotion = !out.mix.Empty();
			out.text = out.text.substr(close + 1);
		}
	}

	// ---------- 本文の中の表示の指示（[wait=秒] [speed=倍率] [instant] [/instant] [hold=秒]） ----------
	ExtractDirectives(out);

	// ---------- 本文の中の範囲の装飾（{c=255:0:0,s=40}文字{/}。プロローグと同じ書き方） ----------
	// 指示を取り除いた後に読む（文字の番号を、画面に出す文字だけで数えるため）
	std::string plain;													// タグを取り除いた本文
	ParseInlineDecorations(out.text, plain, out.decorations);			// 装飾の一覧を取り出す
	out.text = plain;													// タグを取り除いた本文にする
}

// =============================================================================================================================================
// 本文から表示の指示を取り出して、本文から取り除く
// 指示ごとに「何文字目を出す前に行うか」を覚えておく（[br] は文字に数えない。表示するときの文字の並びと同じ数え方）
// 指示として読めない [ ] （[br] など）は、そのまま本文に残す
// =============================================================================================================================================
void C_GameDialogue::ExtractDirectives(C_GameDialogueLine& line)
{
	// 本文の頭から、今までに残した本文の文字数を数える（[br] を除く）
	auto countChars = [](const std::string& text)
	{
		std::string noBr;
		for (const auto& part : SplitByBrTag(text))
		{
			noBr += part;
		}

		// 範囲の装飾のタグ {…} は画面に出ないので数えない（指示の後で取り除くため、ここではまだ本文に残っている）
		std::string noTag;		// タグを除いた本文
		bool inTag = false;		// { の中か
		// 1 バイトずつ（{ と } は 1 バイトの文字なので、日本語の途中で間違えることはない）
		for (char c : noBr)
		{
			// タグの始まりなら
			if (c == '{')
			{
				inTag = true;
				continue;
			}
			// タグの中なら
			if (inTag)
			{
				// タグの終わりなら
				if (c == '}')
				{
					inTag = false;
				}
				continue;		// タグの文字は数えない
			}
			noTag += c;
		}
		return static_cast<int>(Utf8ToWideChars(noTag).size());
	};

	// [ ] の中身を指示として読む（読めなければ false）
	auto parse = [](const std::string& inner, C_DialogueDirective& d)
	{
		size_t eq = inner.find('=');
		std::string name = (eq == std::string::npos) ? inner : inner.substr(0, eq);
		float value = 0.0f;
		if (eq != std::string::npos)
		{
			try { value = std::stof(inner.substr(eq + 1)); }
			catch (...) { return false; }
		}

		if (name == "wait" && eq != std::string::npos)		{ d.type = DialogueDirectiveType::WAIT; d.value = value; return true; }
		if (name == "speed" && eq != std::string::npos)		{ d.type = DialogueDirectiveType::SPEED; d.value = value; return true; }
		if (name == "hold" && eq != std::string::npos)		{ d.type = DialogueDirectiveType::HOLD; d.value = value; return true; }
		if (name == "instant" && eq == std::string::npos)	{ d.type = DialogueDirectiveType::INSTANT_ON; return true; }
		if (name == "/instant" && eq == std::string::npos)	{ d.type = DialogueDirectiveType::INSTANT_OFF; return true; }
		return false;
	};

	std::string clean;
	size_t i = 0;
	while (i < line.text.size())
	{
		if (line.text[i] == '[')
		{
			size_t close = line.text.find(']', i);
			C_DialogueDirective d;
			if (close != std::string::npos && parse(line.text.substr(i + 1, close - i - 1), d))
			{
				d.charIndex = countChars(clean);
				line.directives.push_back(d);
				i = close + 1;
				continue;
			}
		}
		clean += line.text[i];
		i++;
	}
	line.text = clean;
}

// =============================================================================================================================================
// イベントのセリフをすべて順番待ちに積む
// 処理の流れ
//   1. 同じイベントのセリフが表示中か、前に流してから間もない場合は流さない（force なら流す）
//   2. そのイベントの回数を 1 つ増やす
//   3. 回数に合ったセリフ（イベント名#回数）を探し、順番待ちに積む
// =============================================================================================================================================
bool C_GameDialogue::PlayEvent(const std::string& eventName, bool force)
{
	// ---------- 1. 連続で出しすぎないようにする ----------
	if (!force)
	{
		if (IsEventActive(eventName))
		{
			return false;
		}

		auto last = eventLastPlayed.find(eventName);
		if (last != eventLastPlayed.end() && gameTime - last->second < eventCooldown)
		{
			return false;
		}
	}

	// ---------- 2・3. 回数を増やし、その回数に合ったセリフを探す ----------
	int count = eventCounts[eventName] + 1;
	const std::vector<C_GameDialogueLine>* eventLines = nullptr;	// 流すセリフ

	// ステージ名が決まっていれば、そのステージ用のセリフ（例：START_1-1、BLOCKED_DUST_2-1#2）を先に探す
	if (!stageName.empty())
	{
		eventLines = FindEventLines(eventName + "_" + stageName, count);
	}
	// ステージ用のセリフが無ければ
	if (eventLines == nullptr)
	{
		eventLines = FindEventLines(eventName, count);		// 共通のセリフを探す
	}
	if (eventLines == nullptr)
	{
		return false;	// このイベントのセリフが書かれていない
	}

	eventCounts[eventName] = count;
	eventLastPlayed[eventName] = gameTime;

	for (C_GameDialogueLine line : *eventLines)
	{
		line.eventName = eventName;
		C_Channel& channel = (line.style == DialogueStyle::WINDOW) ? windowChannel : bubbleChannel;
		channel.queue.push_back(line);
	}
	return true;
}

// =============================================================================================================================================
// イベント名と回数から、流すセリフを探す
// 「イベント名#回数」のうち、今の回数以下で一番大きいものを使う。無ければ回数の無い「イベント名」を使う
// =============================================================================================================================================
const std::vector<C_GameDialogueLine>* C_GameDialogue::FindEventLines(const std::string& eventName, int count)const
{
	const std::string prefix = eventName + "#";
	const std::vector<C_GameDialogueLine>* best = nullptr;
	int bestCount = 0;

	for (const auto& pair : events)
	{
		// 「イベント名#回数」の形か
		if (pair.first.compare(0, prefix.size(), prefix) != 0)
		{
			continue;
		}

		int n = std::atoi(pair.first.c_str() + prefix.size());
		if (n >= 1 && n <= count && n > bestCount)
		{
			best = &pair.second;
			bestCount = n;
		}
	}

	if (best != nullptr)
	{
		return best;
	}

	// 回数の無い書き方
	auto it = events.find(eventName);
	return (it != events.end()) ? &it->second : nullptr;
}

// =============================================================================================================================================
// そのイベントのセリフが表示中か、順番待ちにあるか
// =============================================================================================================================================
bool C_GameDialogue::IsEventActive(const std::string& eventName)const
{
	for (const C_Channel* channel : { &windowChannel, &bubbleChannel })
	{
		if (channel->showing && channel->current.eventName == eventName)
		{
			return true;
		}
		for (const auto& line : channel->queue)
		{
			if (line.eventName == eventName)
			{
				return true;
			}
		}
	}
	return false;
}

// =============================================================================================================================================
// イベントの回数と、感情の余韻を最初の状態に戻す
// =============================================================================================================================================
void C_GameDialogue::ResetEventCounts()
{
	eventCounts.clear();
	eventLastPlayed.clear();
	residueState.clear();
	residueTime.clear();
	lastEffectiveText[0].clear();
	lastEffectiveText[1].clear();
}

// =============================================================================================================================================
// セリフに書かれた感情に、その話者の前のセリフからの余韻を足して、実際の感情を作る
// 処理の流れ
//   1. 話者の直前のセリフの実際の感情を、たった時間に合わせて薄める（residueHalfLife 秒で半分）
//   2. 感情ごとの残りやすさで弱めて余韻にする（怒り → 不機嫌 などに置き換わる）
//   3. セリフに書かれた感情に余韻を足し、このセリフの実際の感情とする（次のセリフの計算に使う）
// =============================================================================================================================================
C_EmotionMix C_GameDialogue::ApplyResidue(const C_GameDialogueLine& line)
{
	const std::string& speaker = line.speakerName;
	C_EmotionMix previous = residueState[speaker];

	// ---------- 1. 時間がたった分だけ薄める ----------
	auto timeIt = residueTime.find(speaker);
	if (timeIt != residueTime.end() && residueHalfLife > 0.0f)
	{
		float fade = std::pow(0.5f, (gameTime - timeIt->second) / residueHalfLife);
		for (auto& part : previous.parts)
		{
			part.percent *= fade;
		}
	}

	// ---------- 2. 余韻にする ----------
	C_EmotionMix carried = residue.Carry(previous);

	// ---------- 3. セリフに書かれた感情に足す ----------
	C_EmotionMix effective = C_EmotionResidue::Combine(line.mix, carried);
	residueState[speaker] = effective;
	residueTime[speaker] = gameTime;
	return effective;
}

// =============================================================================================================================================
// セリフを 1 つ順番待ちに積む
// =============================================================================================================================================
void C_GameDialogue::Say(DialogueStyle style, const std::string& rawLine)
{
	C_GameDialogueLine line;
	ParseLine(rawLine, style, line);

	C_Channel& channel = (style == DialogueStyle::WINDOW) ? windowChannel : bubbleChannel;
	channel.queue.push_back(line);
}

// =============================================================================================================================================
// 表示中・順番待ちのセリフをすべて消す
// =============================================================================================================================================
void C_GameDialogue::Clear()
{
	windowChannel = C_Channel();
	bubbleChannel = C_Channel();
	g_Sound.Stop(SOUND_LABEL_SE018);
}

// =============================================================================================================================================
// その表示のしかたでセリフを表示中か
// =============================================================================================================================================
bool C_GameDialogue::IsShowing(DialogueStyle style)const
{
	return (style == DialogueStyle::WINDOW) ? windowChannel.showing : bubbleChannel.showing;
}

// =============================================================================================================================================
// 表示する文字数を設定する（-1 で全部）
// =============================================================================================================================================
void C_GameDialogue::SetVisibleChars(DialogueStyle style, int lineIndex, int charInLine)
{
	if (style == DialogueStyle::WINDOW)
	{
		window->SetDialogueVisibleCharCount(lineIndex, charInLine);
	}
	else
	{
		bubbleText->SetVisibleCharCount(lineIndex, charInLine);
	}
}

// =============================================================================================================================================
// 表示中のセリフの行数
// =============================================================================================================================================
int C_GameDialogue::GetLineCount(DialogueStyle style)const
{
	return (style == DialogueStyle::WINDOW) ? window->GetDialogueLineCount() : bubbleText->GetLineCount();
}

// =============================================================================================================================================
// 表示中のセリフのその行の文字数
// =============================================================================================================================================
int C_GameDialogue::GetCharCountInLine(DialogueStyle style, int lineIndex)const
{
	return (style == DialogueStyle::WINDOW) ? window->GetDialogueCharCountInLine(lineIndex) : bubbleText->GetCharCountInLine(lineIndex);
}

// =============================================================================================================================================
// 順番待ちの先頭のセリフを表示し始める
// 処理の流れ
//   1. 順番待ちの先頭を取り出し、文字送りの状態を最初に戻す
//   2. 感情があれば、感情の曲線を通して文字の色・動き・会話SEの速さを決める
//   3. 1 文字ごとの情報を作り、ウィンドウか吹き出しの文字に渡す（最初は 0 文字表示）
// =============================================================================================================================================
void C_GameDialogue::StartNextLine(C_Channel& channel, DialogueStyle style)
{
	// ---------- 1. 順番待ちの先頭を取り出す ----------
	channel.current = channel.queue.front();
	channel.queue.pop_front();
	channel.showing = true;
	channel.typed = false;
	channel.timer = 0.0f;
	channel.holdTimer = 0.0f;
	channel.lineIndex = 0;
	channel.charInLine = 0;
	channel.voiceCounter = 0;
	channel.typedCount = 0;
	channel.nextDirective = 0;
	channel.waitTimer = 0.0f;
	channel.speedScale = 1.0f;
	channel.instant = false;
	channel.holdOverride = -1.0f;

	const C_GameDialogueLine& line = channel.current;
	C_WindowTextMoves& moves = (style == DialogueStyle::WINDOW) ? window->GetTextMoves() : bubbleText->GetTextMoves();

	// ---------- 2. 感情に合わせて、文字の色・動き・会話SEの速さを決める ----------
	float r = 1.0f, g = 1.0f, b = 1.0f;		// 感情が無いときは白い文字（ウィンドウと吹き出しが黒いので）
	channel.voiceSpeed = voiceSettings.GetNeutral().voiceSpeed;

	// 実際の感情：セリフに書かれた感情に、その話者の前のセリフからの余韻を足したもの
	// （表示し始めるこのタイミングで計算するので、前のセリフから時間がたっているほど余韻は薄い）
	C_EmotionMix effectiveMix = ApplyResidue(line);

	// デバッグ表示用に、実際の感情の内訳を残しておく
	std::string& debugText = lastEffectiveText[(style == DialogueStyle::WINDOW) ? 0 : 1];
	debugText.clear();
	for (int i = 0; i < (int)effectiveMix.parts.size(); i++)
	{
		char buf[64];
		sprintf_s(buf, "%s %.0f%%  ", GetEmotionTypeLabels()[static_cast<int>(effectiveMix.parts[i].type)], effectiveMix.Weight(i) * 100.0f);
		debugText += buf;
	}

	if (!effectiveMix.Empty())
	{
		// 感情ごとに「セリフの程度 → 話者 × 感情の曲線 → 効果の強さ → 色と動き」を求め、割合で混ぜる（プロローグと同じ流れ）
		C_BlendedExpression blended = BlendExpression(effectiveMix, line.speakerName, personality, emotionTable);
		ApplyBlendedMotion(moves, blended);

		r = blended.colorR;
		g = blended.colorG;
		b = blended.colorB;

		// 会話SEの速さも、感情ごとの速さを割合で平均する（効果の強さが 0.2 未満の感情は「感情なし」の速さ）
		channel.voiceSpeed = BlendVoiceSpeed(effectiveMix, line.speakerName, personality, voiceSettings, 0.2f);
	}
	else
	{
		moves.Stop();
	}

	// ---------- 3. 1 文字ごとの情報を作って渡す ----------
	int fontSize = (style == DialogueStyle::WINDOW) ? windowFontSize : bubbleFontSize;
	std::vector<std::vector<C_TextChar>> richLines;
	channel.totalChars = 0;

	int globalIndex = 0;		// [br] を除いた、セリフ全体での文字の番号（範囲の装飾の番号と同じ数え方）

	for (const auto& lineText : SplitByBrTag(line.text))
	{
		std::vector<C_TextChar> chars;
		for (wchar_t ch : Utf8ToWideChars(lineText))
		{
			C_TextChar tc(ch, r, g, b, fontSize);		// まずはセリフ全体の色と、通常の大きさ

			// この文字を含む範囲の装飾があれば、その色・大きさ・揺れにする（プロローグと同じ書き方）
			for (const C_TextDecoration& deco : line.decorations)
			{
				// この文字が範囲の外なら
				if (globalIndex < deco.startIndex || globalIndex > deco.EndIndex())
				{
					continue;		// 次の装飾へ
				}

				// 範囲に感情を付けていれば、その感情の色と動き
				if (deco.hasEmotion)
				{
					CharaEmotions expressed = deco.emotion;															// 範囲の感情
					expressed.intensity = personality.ToEffectIntensity(line.speakerName, deco.emotion);			// 程度を、曲線を通した効果の強さに置き換える
					EmotionExpressionPreset expr = emotionTable.Resolve(expressed);									// その感情の色と動き
					tc.colorR = expr.colorR;					// 色
					tc.colorG = expr.colorG;
					tc.colorB = expr.colorB;
					tc.motion = static_cast<int>(expr.motion);	// 動き
					tc.motionStrength = expr.baseStrength;
					tc.motionSpeed = expr.baseSpeed;
				}
				// 色を指定していれば（感情の色より優先する）
				if (deco.hasColor)
				{
					tc.colorR = deco.colorR;
					tc.colorG = deco.colorG;
					tc.colorB = deco.colorB;
				}
				// 大きさを指定していれば
				if (deco.hasSize)
				{
					tc.fontSize = deco.fontSize;
				}
				// 揺れを指定していれば（感情の動きより優先する）
				if (deco.hasMotion)
				{
					tc.motion = deco.motionType;
					tc.motionStrength = deco.motionStrength;
					tc.motionSpeed = deco.motionSpeed;
				}
			}

			chars.push_back(tc);
			globalIndex++;		// 次の文字
		}
		channel.totalChars += (int)chars.size();
		richLines.push_back(chars);
	}

	if (style == DialogueStyle::WINDOW)
	{
		window->SetSpeaker(line.speaker);
		window->SetDialogueRichLines(richLines);
	}
	else
	{
		bubbleText->SetRichTextLines(richLines);
	}

	// 最初は 0 文字表示から始める
	SetVisibleChars(style, 0, 0);
}

// =============================================================================================================================================
// 文字送り・表示時間を進める
// 処理の流れ
//   表示していない → 順番待ちがあれば表示し始める
//   文字送り中     → 決まった間隔ごとに 1 文字ずつ表示する（行の最後まで行ったら次の行へ）
//   全部表示した後 → 表示時間がたったら消し、順番待ちがあれば次のセリフへ
// =============================================================================================================================================
void C_GameDialogue::UpdateChannel(C_Channel& channel, DialogueStyle style)
{
	const float deltaTime = C_GameTime::Delta( );

	// ---------- 表示していない：順番待ちがあれば表示し始める ----------
	if (!channel.showing)
	{
		if (!channel.queue.empty())
		{
			StartNextLine(channel, style);
		}
		return;
	}

	// ---------- 文字送り中（基本はタイプライター表示。本文の指示で止める・速さを変える・一気に出す） ----------
	if (!channel.typed)
	{
		// [wait=秒] で一時停止している
		if (channel.waitTimer > 0.0f)
		{
			channel.waitTimer -= C_GameTime::TextDelta( );
			return;
		}

		// 今の文字の位置にある指示を行う（一時停止が始まったら、このフレームはここまで）
		if (ApplyDirectives(channel))
		{
			return;
		}

		// [instant]：次の指示の位置（無ければ最後）まで一気に出す（会話SEは最初の 1 回だけ）
		if (channel.instant)
		{
			int stopAt = GetNextDirectiveIndex(channel);
			bool first = true;
			while (channel.typedCount < stopAt)
			{
				if (!AdvanceOneChar(channel, style, first))
				{
					return;
				}
				first = false;
			}
			return;
		}

		// タイプライター表示：決まった間隔ごとに 1 文字（[speed=倍率] で間隔が変わる）
		channel.timer += C_GameTime::TextDelta( ) * channel.speedScale;
		if (channel.timer < charInterval)
		{
			return;
		}
		channel.timer = 0.0f;
		AdvanceOneChar(channel, style, true);
		return;
	}

	// ---------- 全部表示した後：表示時間がたったら次のセリフへ ----------
	channel.holdTimer += deltaTime;
	float holdTime = (channel.holdOverride >= 0.0f) ? channel.holdOverride : holdBase + holdPerChar * channel.totalChars;
	if (channel.holdTimer >= holdTime)
	{
		channel.showing = false;

		if (!channel.queue.empty())
		{
			StartNextLine(channel, style);
		}
	}
}

// =============================================================================================================================================
// 1 文字進める（全部の文字を出し終えたら、全文表示にして false）
// =============================================================================================================================================
bool C_GameDialogue::AdvanceOneChar(C_Channel& channel, DialogueStyle style, bool playSe)
{
	// 今の行をすべて表示し終えていれば、文字が残っている次の行へ進む
	int lineCount = GetLineCount(style);
	while (channel.lineIndex < lineCount && channel.charInLine >= GetCharCountInLine(style, channel.lineIndex))
	{
		channel.lineIndex++;
		channel.charInLine = 0;
	}

	// 全部の行を表示し終えたら、全文表示にして表示時間を数え始める
	if (channel.lineIndex >= lineCount)
	{
		channel.typed = true;
		SetVisibleChars(style, -1, -1);
		return false;
	}

	// 1 文字進める
	channel.charInLine++;
	channel.typedCount++;
	SetVisibleChars(style, channel.lineIndex, channel.charInLine);

	// 文字送りに合わせて会話SEを鳴らす
	if (playSe && playVoice && (voiceCharInterval <= 1 || channel.voiceCounter % voiceCharInterval == 0))
	{
		g_Sound.SetPlaybackSpeed(SOUND_LABEL_SE018, channel.voiceSpeed);
		g_Sound.Play(SOUND_LABEL_SE018);
	}
	channel.voiceCounter++;
	return true;
}

// =============================================================================================================================================
// 今の文字の位置にある指示を行う（一時停止が始まったら true）
// =============================================================================================================================================
bool C_GameDialogue::ApplyDirectives(C_Channel& channel)
{
	const auto& list = channel.current.directives;
	while (channel.nextDirective < list.size() && list[channel.nextDirective].charIndex <= channel.typedCount)
	{
		const C_DialogueDirective& d = list[channel.nextDirective];
		channel.nextDirective++;

		switch (d.type)
		{
			case DialogueDirectiveType::WAIT:
				if (d.value > 0.0f)
				{
					channel.waitTimer = d.value;
					return true;
				}
				break;

			case DialogueDirectiveType::SPEED:
				channel.speedScale = (d.value > 0.0f) ? d.value : 1.0f;
				break;

			case DialogueDirectiveType::INSTANT_ON:
				channel.instant = true;
				break;

			case DialogueDirectiveType::INSTANT_OFF:
				channel.instant = false;
				channel.timer = 0.0f;
				break;

			case DialogueDirectiveType::HOLD:
				channel.holdOverride = (d.value >= 0.0f) ? d.value : -1.0f;
				break;
		}
	}
	return false;
}

// 次の指示の文字の番号（無ければとても大きい数）
int C_GameDialogue::GetNextDirectiveIndex(const C_Channel& channel) const
{
	const auto& list = channel.current.directives;
	if (channel.nextDirective < list.size())
	{
		return list[channel.nextDirective].charIndex;
	}
	return 0x7fffffff;
}

// =============================================================================================================================================
// 毎フレーム呼ぶ
// =============================================================================================================================================
void C_GameDialogue::Update()
{
	// ステージが始まってからの時間（イベントの間隔・余韻の薄れ具合に使う）
	gameTime += C_GameTime::Delta( );

	// F1 でデバッグ画面を切り替える
	if (Input::GetKeyTrigger(VK_F1))
	{
		isDebugMode = !isDebugMode;
	}

	// ウィンドウと吹き出しは、それぞれ別々に進める
	UpdateChannel(windowChannel, DialogueStyle::WINDOW);
	UpdateChannel(bubbleChannel, DialogueStyle::BUBBLE);

	if (isDebugMode)
	{
		DrawDebugWindow();
	}
}

// =============================================================================================================================================
// 描画する
// ウィンドウは画面上部に、吹き出しはキャラクターの頭上に描く
// =============================================================================================================================================
void C_GameDialogue::Draw(const DirectX::SimpleMath::Vector3& characterPos)
{
	if (windowChannel.showing && window != nullptr)
	{
		window->Draw();		// ウィンドウ・話者アイコン・文字をまとめて描く
	}

	if (bubbleChannel.showing && bubbleText != nullptr)
	{
		DrawBubble(characterPos);
	}
}

// =============================================================================================================================================
// 吹き出しを描画する
// 処理の流れ
//   1. 文字の大きさに余白を足して、吹き出しの本体の大きさを決める
//   2. キャラクターの頭上に置き、画面からはみ出さないように位置を調整する
//   3. 本体 → しっぽ（キャラクターの方向）→ 文字 の順に描く
// =============================================================================================================================================
void C_GameDialogue::DrawBubble(const DirectX::SimpleMath::Vector3& characterPos)
{
	const float paddingX = 26.0f;		// 文字と吹き出しの枠の間の余白（横）
	const float paddingY = 18.0f;		// 文字と吹き出しの枠の間の余白（縦）
	const float tailWidth = 36.0f;		// しっぽの幅
	const float tailHeight = 24.0f;		// しっぽの高さ
	const float screenHalfW = 640.0f;	// 画面の幅の半分（基準解像度 1280）
	const float screenHalfH = 360.0f;	// 画面の高さの半分（基準解像度 720）
	const float screenMargin = 10.0f;	// 画面の端から離す量

	// ---------- 1. 本体の大きさ（文字のテクスチャの大きさ + 余白） ----------
	float bubbleW = bubbleText->scale.x + paddingX * 2.0f;
	float bubbleH = bubbleText->scale.y + paddingY * 2.0f;

	// ---------- 2. キャラクターの頭上に置き、画面からはみ出さないようにする ----------
	DirectX::SimpleMath::Vector3 center =
	{
		characterPos.x,
		characterPos.y + characterHalfHeight + tailHeight + bubbleOffsetY + bubbleH / 2.0f,
		characterPos.z - 5.0f
	};
	center.x = std::clamp(center.x, -screenHalfW + bubbleW / 2.0f + screenMargin, screenHalfW - bubbleW / 2.0f - screenMargin);
	center.y = std::min(center.y, screenHalfH - bubbleH / 2.0f - screenMargin);

	// ---------- 3. 本体 → しっぽ → 文字 の順に描く ----------
	bubbleTex->SetUV(0.0f, 0.0f, 1.0f, 1.0f);
	bubbleTex->Draw(center, { 0, 0, 0 }, { bubbleW, bubbleH, 1.0f }, { 1, 1, 1, 1 });

	// しっぽはキャラクターのいる方向に寄せる（本体の角にはかからないようにする）
	// 本体の下の枠線に少し重ねて、つながって見えるようにする
	float tailX = std::clamp(characterPos.x, center.x - bubbleW / 2.0f + 30.0f, center.x + bubbleW / 2.0f - 30.0f);
	float tailY = center.y - bubbleH / 2.0f - tailHeight / 2.0f + 3.0f;
	tailTex->SetUV(0.0f, 0.0f, 1.0f, 1.0f);
	tailTex->Draw({ tailX, tailY, center.z - 0.5f }, { 0, 0, 0 }, { tailWidth, tailHeight, 1.0f }, { 1, 1, 1, 1 });

	// 文字は本体の中心に置く
	bubbleText->pos = { center.x, center.y, center.z - 1.0f };
	bubbleText->Draw();
}

// =============================================================================================================================================
// セリフのファイルを読み込む
// 書式：イベント名 : 表示方法 : セリフ（# で始まる行と空行は読み飛ばす）
// =============================================================================================================================================
// =============================================================================================================================================
// Enter などでセリフを送る
// 文字送り中なら全文を表示し、全部表示し終えていれば次のフレームで次のセリフへ進む
// =============================================================================================================================================
void C_GameDialogue::Advance(DialogueStyle style)
{
	C_Channel& channel = (style == DialogueStyle::WINDOW) ? windowChannel : bubbleChannel;
	if (!channel.showing)
	{
		return;
	}
	if (!channel.typed)
	{
		channel.typed = true;
		channel.waitTimer = 0.0f;
		SetVisibleChars(style, -1, -1);
		return;
	}
	channel.holdTimer = 1.0e6f;		// 表示時間を過ぎたことにする
}

bool C_GameDialogue::LoadFromFile(const std::string& path)
{
	std::ifstream ifs(path);

	if (!ifs)
	{
		OutputDebugStringA("game dialogue file not found\n");
		return false;
	}

	events.clear();
	eventOrder.clear();

	// 前後の空白を取り除く
	auto trim = [](const std::string& s)
	{
		size_t start = s.find_first_not_of(" \t\r");
		size_t end = s.find_last_not_of(" \t\r");
		return (start == std::string::npos) ? std::string() : s.substr(start, end - start + 1);
	};

	std::string line;
	bool firstLine = true;
	while (std::getline(ifs, line))
	{
		// UTF-8 の BOM が付いていたら取り除く
		if (firstLine && line.size() >= 3 && (unsigned char)line[0] == 0xEF && (unsigned char)line[1] == 0xBB && (unsigned char)line[2] == 0xBF)
		{
			line = line.substr(3);
		}
		firstLine = false;

		std::string trimmed = trim(line);
		if (trimmed.empty() || trimmed[0] == '#')
		{
			continue;
		}

		// イベント名 : 表示方法 : セリフ（セリフの中の ':' は区切りに使わない）
		size_t first = trimmed.find(':');
		size_t second = (first == std::string::npos) ? std::string::npos : trimmed.find(':', first + 1);
		if (second == std::string::npos)
		{
			continue;
		}

		std::string eventName = trim(trimmed.substr(0, first));
		std::string styleName = trim(trimmed.substr(first + 1, second - first - 1));
		std::string text = trim(trimmed.substr(second + 1));

		DialogueStyle style;
		if (styleName == "WINDOW")
		{
			style = DialogueStyle::WINDOW;
		}
		else if (styleName == "BUBBLE")
		{
			style = DialogueStyle::BUBBLE;
		}
		else
		{
			continue;	// 知らない表示方法は読み飛ばす
		}

		C_GameDialogueLine dialogueLine;
		ParseLine(text, style, dialogueLine);

		// デバッグ画面には、回数（#回数）を除いたイベント名を 1 つずつ並べる
		std::string baseName = eventName.substr(0, eventName.find('#'));
		if (std::find(eventOrder.begin(), eventOrder.end(), baseName) == eventOrder.end())
		{
			eventOrder.push_back(baseName);
		}
		events[eventName].push_back(dialogueLine);

		// デバッグ画面の「試しに表示する」欄の初期値に、最初に見つかったセリフを入れる
		char* testBuffer = (style == DialogueStyle::WINDOW) ? testWindowText : testBubbleText;
		if (testBuffer[0] == '\0')
		{
			strncpy_s(testBuffer, sizeof(testWindowText), text.c_str(), _TRUNCATE);
		}
	}

	return true;
}

// =============================================================================================================================================
// ImGui：デバッグ画面（F1 で表示）
// イベントのセリフを流す、セリフを試しに表示する、表示の速さ・時間を調整する
// =============================================================================================================================================
void C_GameDialogue::DrawDebugWindow()
{
	ImGui::Begin("ゲーム中のセリフ");

	// ---------- 今の状態 ----------
	ImGui::SeparatorText("表示中のセリフ");
	ImGui::Text("ウィンドウ : %s（順番待ち %d）", windowChannel.showing ? "表示中" : "-", (int)windowChannel.queue.size());
	if (windowChannel.showing)
	{
		ImGui::SameLine();
		ImGui::TextColored(ImVec4(1.0f, 0.9f, 0.3f, 1.0f), "%s", windowChannel.current.text.c_str());
	}
	ImGui::Text("吹き出し : %s（順番待ち %d）", bubbleChannel.showing ? "表示中" : "-", (int)bubbleChannel.queue.size());
	if (bubbleChannel.showing)
	{
		ImGui::SameLine();
		ImGui::TextColored(ImVec4(1.0f, 0.9f, 0.3f, 1.0f), "%s", bubbleChannel.current.text.c_str());
	}

	// ---------- 実際の感情（前のセリフからの余韻を足したもの） ----------
	if (!lastEffectiveText[0].empty())
	{
		ImGui::TextDisabled("  ウィンドウの実際の感情 : %s", lastEffectiveText[0].c_str());
	}
	if (!lastEffectiveText[1].empty())
	{
		ImGui::TextDisabled("  吹き出しの実際の感情 : %s", lastEffectiveText[1].c_str());
	}

	// ---------- イベントのセリフを流す ----------
	// Play は回数を 1 つ増やして、その回数に合ったセリフ（イベント名#回数）を流す（連続で出さない制限は無視する）
	ImGui::SeparatorText("イベント（セリフのファイルに書いたもの）");
	for (const auto& name : eventOrder)
	{
		ImGui::PushID(name.c_str());
		if (ImGui::SmallButton("流す"))
		{
			PlayEvent(name, true);
		}
		ImGui::SameLine();
		auto countIt = eventCounts.find(name);
		ImGui::Text("%s（%d 回流した）", name.c_str(), (countIt != eventCounts.end()) ? countIt->second : 0);
		ImGui::PopID();
	}
	if (ImGui::Button("回数と余韻をリセット"))
	{
		ResetEventCounts();
	}
	ImGui::SameLine();
	if (ImGui::Button("ファイルを読み込み直す"))
	{
		testWindowText[0] = '\0';
		testBubbleText[0] = '\0';
		LoadFromFile("save/game_dialogue.txt");
	}
	ImGui::SameLine();
	if (ImGui::Button("すべて消す"))
	{
		Clear();
	}

	// ---------- セリフを試しに表示する ----------
	ImGui::SeparatorText("テスト（[話者][感情:程度]本文 の形で入力）");
	ImGui::InputText("##TestWindow", testWindowText, sizeof(testWindowText));
	ImGui::SameLine();
	if (ImGui::Button("ウィンドウに出す"))
	{
		Say(DialogueStyle::WINDOW, testWindowText);
	}
	ImGui::InputText("##TestBubble", testBubbleText, sizeof(testBubbleText));
	ImGui::SameLine();
	if (ImGui::Button("吹き出しに出す"))
	{
		Say(DialogueStyle::BUBBLE, testBubbleText);
	}

	// ---------- 表示の速さ・時間・位置 ----------
	ImGui::SeparatorText("設定（ファイルには保存されない）");
	ImGui::SliderFloat("1 文字の間隔", &charInterval, 0.01f, 0.2f, "%.3f 秒");
	ImGui::SliderFloat("表示し続ける基本の時間", &holdBase, 0.0f, 5.0f, "%.1f 秒");
	ImGui::SliderFloat("1 文字ごとに足す表示時間", &holdPerChar, 0.0f, 0.3f, "%.2f 秒");
	ImGui::SliderFloat("吹き出しの高さのずれ", &bubbleOffsetY, -50.0f, 150.0f, "%.0f px");
	ImGui::SliderInt("吹き出しの文字の大きさ", &bubbleFontSize, 12, 48);
	ImGui::Checkbox("会話SEを鳴らす", &playVoice);
	ImGui::SliderFloat("同じイベントを次に流せるまでの時間", &eventCooldown, 0.0f, 10.0f, "%.1f 秒");

	// ---------- 感情の余韻 ----------
	// 感情ごとの残りやすさ・余韻の感情は、プロローグのデバッグ画面（Emotion Residue）で調整して保存したものを使う
	ImGui::SeparatorText("感情の余韻（プロローグと同じ設定）");
	ImGui::Checkbox("感情の余韻を使う", &residue.Enabled());
	ImGui::SliderFloat("余韻が半分になるまでの時間", &residueHalfLife, 0.0f, 60.0f, "%.0f 秒（0 = 時間では薄れない）");

	ImGui::End();
}
