#include "C_FrameAnimation.h"
#include "C_StringUtil.h"

#include <algorithm>
#include <fstream>
#include <sstream>

namespace
{
	constexpr float MIN_DURATION = 0.001f;		// 1 区切りの最短の表示時間（0 秒で止まらないように）
	constexpr int MAX_TIMELINE_STEPS = 10000;	// タイムラインの最大の長さ（設定ミスで無限に伸びないように）

	// "1,2,3" をカンマで分ける
	std::vector<std::string> SplitComma(const std::string& s)
	{
		std::vector<std::string> out;
		std::stringstream ss(s);
		std::string item;
		while (std::getline(ss, item, ','))
		{
			out.push_back(StringUtil::Trim(item));
		}
		return out;
	}
}

// ================================================================================================================================================
// C_FrameAnimData
// ================================================================================================================================================

// frame コマ目の表示時間（速度変更と一時停止を反映したもの）
float C_FrameAnimData::GetFrameDuration(int frame) const
{
	// 速度変更：範囲が重なっているときは掛け合わせる
	float speed = 1.0f;
	for (const auto& s : speeds)
	{
		if (frame >= s.start && frame <= s.end && s.speed > 0.0f)
		{
			speed *= s.speed;
		}
	}

	float duration = interval / speed;

	// 一時停止：そのコマの表示時間に足す
	for (const auto& h : holds)
	{
		if (h.frame == frame)
		{
			duration += h.seconds;
		}
	}

	return std::max(duration, MIN_DURATION);
}

// ルールからタイムラインを作る
std::vector<C_AnimStep> C_FrameAnimData::BuildTimeline() const
{
	std::vector<C_AnimStep> out;
	if (frameCount <= 0)
	{
		return out;
	}

	// 範囲ループごとに「何回再生したか」を数える（1 回目は普通に通るので 1 から）
	std::vector<int> played(loops.size(), 1);

	int frame = 0;
	while (frame < frameCount && static_cast<int>(out.size()) < MAX_TIMELINE_STEPS)
	{
		out.push_back({ frame, GetFrameDuration(frame) });

		// このコマで終わる範囲ループがあり、まだ回数が残っていれば範囲の最初へ戻る
		bool jumped = false;
		for (size_t i = 0; i < loops.size(); i++)
		{
			const auto& loop = loops[i];
			if (loop.end != frame || loop.start > loop.end || played[i] >= loop.count)
			{
				continue;
			}

			played[i]++;

			// 内側にある範囲ループは、外側をもう一周するときに回数を数え直す
			for (size_t j = 0; j < loops.size(); j++)
			{
				if (j != i && loops[j].start >= loop.start && loops[j].end <= loop.end)
				{
					played[j] = 1;
				}
			}

			frame = loop.start;
			jumped = true;
			break;
		}

		if (!jumped)
		{
			frame++;
		}
	}

	return out;
}

// コマ番号が範囲外にならないように直す
void C_FrameAnimData::Clamp()
{
	frameCount = std::max(frameCount, 1);
	interval = std::max(interval, MIN_DURATION);
	const int last = frameCount - 1;

	for (auto& l : loops)
	{
		l.start = std::clamp(l.start, 0, last);
		l.end = std::clamp(l.end, l.start, last);
		l.count = std::max(l.count, 1);
	}
	for (auto& h : holds)
	{
		h.frame = std::clamp(h.frame, 0, last);
		h.seconds = std::max(h.seconds, 0.0f);
	}
	for (auto& s : speeds)
	{
		s.start = std::clamp(s.start, 0, last);
		s.end = std::clamp(s.end, s.start, last);
		s.speed = std::max(s.speed, 0.01f);
	}
}

// ================================================================================================================================================
// 保存・読み込み
// ================================================================================================================================================
bool C_FrameAnimFile::Load(const std::string& path, std::vector<C_FrameAnimData>& inOutList)
{
	std::ifstream ifs(path);
	if (!ifs)
	{
		return false;
	}

	C_FrameAnimData* current = nullptr;
	std::string line;
	while (std::getline(ifs, line))
	{
		line = StringUtil::Trim(line);
		if (line.empty() || line[0] == '#')
		{
			continue;
		}

		// [名前]：その名前の設定を探して、ルールを空にしてから読み込む
		if (line.front() == '[' && line.back() == ']')
		{
			std::string name = line.substr(1, line.size() - 2);
			current = nullptr;
			for (auto& d : inOutList)
			{
				if (d.name == name)
				{
					current = &d;
					break;
				}
			}
			if (current == nullptr)
			{
				inOutList.push_back({});
				current = &inOutList.back();
				current->name = name;
			}
			current->loops.clear();
			current->holds.clear();
			current->speeds.clear();
			continue;
		}

		if (current == nullptr)
		{
			continue;
		}

		size_t eq = line.find('=');
		if (eq == std::string::npos)
		{
			continue;
		}
		std::string key = StringUtil::Trim(line.substr(0, eq));
		std::string value = StringUtil::Trim(line.substr(eq + 1));
		std::vector<std::string> v = SplitComma(value);

		try
		{
			if (key == "texture")
			{
				current->texturePath = value;
			}
			else if (key == "frames")
			{
				current->frameCount = std::stoi(value);
			}
			else if (key == "interval")
			{
				current->interval = std::stof(value);
			}
			else if (key == "repeat" && v.size() >= 3)
			{
				current->loops.push_back({ std::stoi(v[0]), std::stoi(v[1]), std::stoi(v[2]) });
			}
			else if (key == "hold" && v.size() >= 2)
			{
				current->holds.push_back({ std::stoi(v[0]), std::stof(v[1]) });
			}
			else if (key == "speed" && v.size() >= 3)
			{
				current->speeds.push_back({ std::stoi(v[0]), std::stoi(v[1]), std::stof(v[2]) });
			}
			else if (key == "priority")
			{
				current->priority = std::stoi(value);
			}
			else if (key == "interrupt")
			{
				current->interrupt = (std::stoi(value) == 1) ? C_AnimInterrupt::END_OF_CYCLE : C_AnimInterrupt::IMMEDIATE;
			}
			else if (key == "lockmove")
			{
				current->lockMove = (std::stoi(value) != 0);
			}
			else if (key == "enterdelay")
			{
				current->enterDelay = std::stof(value);
			}
		}
		catch (...)
		{
			// 数字として読めない行は飛ばす
		}
	}

	for (auto& d : inOutList)
	{
		d.Clamp();
	}
	return true;
}

bool C_FrameAnimFile::Save(const std::string& path, const std::vector<C_FrameAnimData>& list)
{
	std::ofstream ofs(path);
	if (!ofs)
	{
		return false;
	}

	ofs << "# ゲーム中のアニメーション設定（Animation Tool で編集・保存する）\n";
	ofs << "# repeat=start,end,count  hold=frame,seconds  speed=start,end,speed  （コマ番号は 0 始まり）\n";

	for (const auto& d : list)
	{
		ofs << "\n[" << d.name << "]\n";
		ofs << "texture=" << d.texturePath << "\n";
		ofs << "frames=" << d.frameCount << "\n";
		ofs << "interval=" << d.interval << "\n";
		ofs << "priority=" << d.priority << "\n";
		ofs << "interrupt=" << static_cast<int>(d.interrupt) << "\n";
		ofs << "lockmove=" << (d.lockMove ? 1 : 0) << "\n";
		ofs << "enterdelay=" << d.enterDelay << "\n";
		for (const auto& l : d.loops)
		{
			ofs << "repeat=" << l.start << "," << l.end << "," << l.count << "\n";
		}
		for (const auto& h : d.holds)
		{
			ofs << "hold=" << h.frame << "," << h.seconds << "\n";
		}
		for (const auto& s : d.speeds)
		{
			ofs << "speed=" << s.start << "," << s.end << "," << s.speed << "\n";
		}
	}
	return true;
}

// ================================================================================================================================================
// C_FrameAnimPlayer
// ================================================================================================================================================

// データからタイムラインを作り直す
void C_FrameAnimPlayer::Build(const C_FrameAnimData& data, bool restart)
{
	// 作り直す前の経過時間（restart = false のとき、だいたい同じ位置から続けるため）
	float elapsed = GetElapsed();

	timeline = data.BuildTimeline();

	if (restart)
	{
		Restart();
		return;
	}

	// 経過時間から位置を探し直す
	Restart();
	float total = GetTotalTime();
	if (total <= 0.0f)
	{
		return;
	}
	if (isLoop)
	{
		while (elapsed >= total)
		{
			elapsed -= total;
		}
	}
	while (step < static_cast<int>(timeline.size()) && elapsed >= timeline[step].duration)
	{
		elapsed -= timeline[step].duration;
		step++;
	}
	if (step >= static_cast<int>(timeline.size()))
	{
		step = static_cast<int>(timeline.size()) - 1;
		elapsed = 0.0f;
		isFinished = !isLoop;
	}
	timer = elapsed;
}

void C_FrameAnimPlayer::Restart()
{
	step = 0;
	timer = 0.0f;
	isFinished = false;
	cycleCount = 0;
}

void C_FrameAnimPlayer::Update(float delta)
{
	if (!isPlaying || isFinished || timeline.empty())
	{
		return;
	}

	timer += delta;

	// 今の区切りの時間を過ぎたら次の区切りへ（1 フレームで複数進むこともある）
	while (timer >= timeline[step].duration)
	{
		timer -= timeline[step].duration;
		step++;

		if (step >= static_cast<int>(timeline.size()))
		{
			if (isLoop)
			{
				step = 0;
				cycleCount++;
			}
			else
			{
				// ループしないときは最後のコマで止まる
				step = static_cast<int>(timeline.size()) - 1;
				timer = 0.0f;
				isFinished = true;
				break;
			}
		}
	}
}

int C_FrameAnimPlayer::GetFrame() const
{
	if (timeline.empty())
	{
		return 0;
	}
	return timeline[step].frame;
}

void C_FrameAnimPlayer::SeekStep(int s)
{
	if (timeline.empty())
	{
		return;
	}
	step = std::clamp(s, 0, static_cast<int>(timeline.size()) - 1);
	timer = 0.0f;
	isFinished = false;
}

float C_FrameAnimPlayer::GetElapsed() const
{
	float t = timer;
	for (int i = 0; i < step && i < static_cast<int>(timeline.size()); i++)
	{
		t += timeline[i].duration;
	}
	return t;
}

float C_FrameAnimPlayer::GetTotalTime() const
{
	float t = 0.0f;
	for (const auto& s : timeline)
	{
		t += s.duration;
	}
	return t;
}
