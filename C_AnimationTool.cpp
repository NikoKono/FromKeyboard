#include "C_AnimationTool.h"
#include "C_GameTime.h"
#include "system/imgui/imgui.h"
#include <algorithm>

namespace
{
	// 編集できるアニメーションの名前（C_Player::AnimState の順）
	const char* STATE_NAMES[] = { "WAIT（待機）", "WALK（歩き）", "BLOCK（ブロック）", "CLIMB（上る）" };
	constexpr int STATE_COUNT = static_cast<int>(C_Player::AnimState::COUNT);
	static_assert(sizeof(STATE_NAMES) / sizeof(STATE_NAMES[0]) == STATE_COUNT, "STATE_NAMES は AnimState と同じ数にする");

	// 1 フレーム分の時間は C_GameTime::Delta( )（実際に過ぎた時間）を使う

	// ルールの種類ごとの色（コマの一覧・タイムラインの印と、ルールの一覧の文字色をそろえる）
	const ImVec4 COLOR_LOOP  = ImVec4(0.40f, 0.80f, 1.00f, 1.0f);	// 範囲ループ：水色
	const ImVec4 COLOR_HOLD  = ImVec4(1.00f, 0.65f, 0.30f, 1.0f);	// 一時停止：オレンジ
	const ImVec4 COLOR_SPEED = ImVec4(0.60f, 1.00f, 0.50f, 1.0f);	// 速度変更：黄緑
	const ImU32 COLOR_SELECT  = IM_COL32(255, 255, 255, 255);		// 選んでいる範囲の枠
	const ImU32 COLOR_CURRENT = IM_COL32(255, 220, 60, 255);		// プレビューで表示中のコマの枠

	// コマ f の UV（左右反転するときは左右を入れ替える）
	void GetFrameUV(int f, int frameCount, bool flip, ImVec2& uv0, ImVec2& uv1)
	{
		float w = 1.0f / static_cast<float>(std::max(frameCount, 1));
		uv0 = ImVec2(w * f, 0.0f);
		uv1 = ImVec2(w * (f + 1), 1.0f);
		if (flip)
		{
			std::swap(uv0.x, uv1.x);
		}
	}

	// コマ番号ごとの色（タイムラインでコマを見分けるため）
	ImU32 FrameColor(int f, int frameCount)
	{
		float h = static_cast<float>(f) / static_cast<float>(std::max(frameCount, 1));
		return ImColor::HSV(h, 0.45f, 0.75f);
	}
}

// ================================================================================================================================================
// 毎フレーム呼ぶ
// ================================================================================================================================================
void C_AnimationTool::Update(C_Player* player)
{
	if (!isOpen || player == nullptr)
	{
		return;
	}

	auto state = static_cast<C_Player::AnimState>(editState);
	C_FrameAnimData& data = player->GetAnimData(state);

	// プレビューを進める
	if (needRebuild)
	{
		preview.SetLoop(previewLoop);
		preview.Build(data, false);
		needRebuild = false;
	}
	preview.SetLoop(previewLoop);
	preview.Update(C_GameTime::Delta( ) * previewSpeed);

	if (statusTimer > 0.0f)
	{
		statusTimer -= C_GameTime::Delta( );
	}

	ImGui::SetNextWindowSize(ImVec2(620, 720), ImGuiCond_FirstUseEver);
	if (!ImGui::Begin("アニメーションツール (F2)", &isOpen))
	{
		ImGui::End();
		return;
	}

	// ---------- 編集するアニメーションを選ぶ ----------
	int prevState = editState;
	ImGui::SetNextItemWidth(220);
	ImGui::Combo("アニメーション", &editState, STATE_NAMES, STATE_COUNT);
	if (editState != prevState)
	{
		// 切り替えたら、プレビューと選択範囲を最初から
		state = static_cast<C_Player::AnimState>(editState);
		selectStart = selectEnd = 0;
		preview.Build(player->GetAnimData(state), true);

		// ゲーム画面に固定表示しているなら、表示も切り替える
		if (player->GetForcedAnim() >= 0)
		{
			player->SetForcedAnim(editState);
		}
	}
	C_FrameAnimData& editData = player->GetAnimData(state);

	// ゲーム画面のプレイヤーをこのアニメーションに固定する
	ImGui::SameLine();
	bool forced = (player->GetForcedAnim() == editState);
	if (ImGui::Checkbox("ゲーム画面に表示", &forced))
	{
		player->SetForcedAnim(forced ? editState : -1);
	}
	if (ImGui::IsItemHovered())
	{
		ImGui::SetTooltip("ゲーム中のプレイヤーを、このアニメーションのくり返し表示に固定します。\nもう一度押すと、普段どおりの切り替えに戻ります。");
	}

	bool changed = false;

	DrawSettings(player, editData, changed);
	DrawPreview(player, editData);
	DrawFrameStrip(player, editData);
	DrawRuleButtons(editData, changed);
	DrawRules(editData, changed);
	DrawTimeline(editData);

	// ---------- ジャンプ（アニメーションの種類に関係なく共通） ----------
	ImGui::SeparatorText("ジャンプ");
	ImGui::SetNextItemWidth(160);
	float jumpHeight = player->GetJumpHeight();
	if (ImGui::DragFloat("ジャンプの高さ", &jumpHeight, 0.5f, 0.0f, 300.0f, "%.1f"))
	{
		player->SetJumpHeight(jumpHeight);
	}
	ImGui::PushTextWrapPos(0.0f);
	ImGui::TextDisabled("※ 足場のブロックが通常のキーを 1 つはさんで飛んでいる横移動で、山なりに動く高さ（「保存」で save/player_move.txt に保存）");
	ImGui::PopTextWrapPos();

	DrawFileButtons(player);

	// 設定を変えたら、ゲームとプレビューに反映する
	if (changed)
	{
		player->OnAnimDataChanged(state);
		selectStart = std::clamp(selectStart, 0, editData.frameCount - 1);
		selectEnd = std::clamp(selectEnd, 0, editData.frameCount - 1);
		needRebuild = true;
	}

	ImGui::End();
}

// ================================================================================================================================================
// 基本の設定（コマ数・1 コマの秒数）
// ================================================================================================================================================
void C_AnimationTool::DrawSettings(C_Player* player, C_FrameAnimData& data, bool& changed)
{
	ImGui::SeparatorText("基本の設定");
	ImGui::TextDisabled("画像：%s", data.texturePath.c_str());

	ImGui::SetNextItemWidth(120);
	if (ImGui::InputInt("コマ数", &data.frameCount))
	{
		changed = true;
	}
	ImGui::SameLine();
	ImGui::SetNextItemWidth(160);
	if (ImGui::DragFloat("1 コマの秒数", &data.interval, 0.005f, 0.01f, 3.0f, "%.3f 秒"))
	{
		changed = true;
	}

	bool isOneShot = (editState == static_cast<int>(C_Player::AnimState::BLOCK) || editState == static_cast<int>(C_Player::AnimState::CLIMB));

	ImGui::Text("1 周の長さ：%.2f 秒（%d 区切り）", preview.GetTotalTime(), static_cast<int>(preview.GetTimeline().size()));
	if (isOneShot)
	{
		ImGui::SameLine();
		ImGui::TextDisabled("※ ゲーム中は 1 回だけ再生");
	}

	// 待機に切り替わるまでの時間（待機だけ）
	if (editState == static_cast<int>(C_Player::AnimState::WAIT))
	{
		ImGui::SetNextItemWidth(160);
		if (ImGui::DragFloat("待機に切り替わるまで", &data.enterDelay, 0.05f, 0.0f, 30.0f, "%.2f 秒"))
		{
			if (data.enterDelay < 0.0f)
			{
				data.enterDelay = 0.0f;
			}
			changed = true;
		}
		ImGui::PushTextWrapPos(0.0f);		// ウィンドウの幅で折り返す
		ImGui::TextDisabled("※ 止まってからこの時間は、直前のアニメーション（移動した後なら歩き）をくり返す");
		ImGui::PopTextWrapPos();
		if (player != nullptr && player->IsWaitingForIdle())
		{
			ImGui::Text("ゲーム中：止まってから %.2f 秒", player->GetIdleTimer());
		}
	}

	// ---------- 再生の優先順位 ----------
	ImGui::SeparatorText("再生の優先順位");

	ImGui::SetNextItemWidth(120);
	if (ImGui::InputInt("優先度", &data.priority))
	{
		changed = true;
	}
	if (ImGui::IsItemHovered())
	{
		ImGui::SetTooltip("大きいほど強い。再生中のアニメーションより優先度が低いものは割り込めません。\n例：歩き 1 ＜ ブロック 2 なら、歩いていてもブロックが最後まで再生されます。");
	}

	ImGui::SameLine();
	const char* interruptNames[] = { "すぐ切り替える", "1 周終わってから" };
	int interrupt = static_cast<int>(data.interrupt);
	ImGui::SetNextItemWidth(170);
	if (ImGui::Combo("切り替え", &interrupt, interruptNames, IM_ARRAYSIZE(interruptNames)))
	{
		data.interrupt = static_cast<C_AnimInterrupt>(interrupt);
		changed = true;
	}
	if (ImGui::IsItemHovered())
	{
		ImGui::SetTooltip("このアニメーションの再生中に、優先度が同じか高いものが来たときの切り替え方。\nすぐ切り替える：途中で切り上げる（例：待機の途中で歩き出す）\n1 周終わってから：今の 1 周を最後まで再生してから切り替える");
	}

	if (isOneShot)
	{
		if (ImGui::Checkbox("再生し終わるまで移動を待たせる", &data.lockMove))
		{
			changed = true;
		}
		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("オンにすると、このアニメーションが終わるまで次のキーへ移動しません。\nオフなら、移動はすぐ始まり、見た目だけこのアニメーションが続きます。");
		}
	}

	// 全部のアニメーションの優先度を一覧で見る
	if (ImGui::TreeNode("優先度の一覧"))
	{
		if (ImGui::BeginTable("priorities", 4, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg))
		{
			ImGui::TableSetupColumn("アニメーション");
			ImGui::TableSetupColumn("優先度");
			ImGui::TableSetupColumn("切り替え");
			ImGui::TableSetupColumn("移動を待たせる");
			ImGui::TableHeadersRow();
			for (int i = 0; i < STATE_COUNT; i++)
			{
				const C_FrameAnimData& d = player->GetAnimData(static_cast<C_Player::AnimState>(i));
				bool oneShot = (i == static_cast<int>(C_Player::AnimState::BLOCK) || i == static_cast<int>(C_Player::AnimState::CLIMB));
				ImGui::TableNextRow();
				ImGui::TableNextColumn(); ImGui::TextUnformatted(STATE_NAMES[i]);
				ImGui::TableNextColumn(); ImGui::Text("%d", d.priority);
				ImGui::TableNextColumn(); ImGui::TextUnformatted(interruptNames[static_cast<int>(d.interrupt)]);
				ImGui::TableNextColumn(); ImGui::TextUnformatted(oneShot ? (d.lockMove ? "する" : "しない") : "-");
			}
			ImGui::EndTable();
		}
		ImGui::TreePop();
	}

	// ゲーム中のプレイヤーの今の状態
	ImGui::Text("ゲーム中：%s", STATE_NAMES[static_cast<int>(player->GetAnimState())]);
	if (player->HasPendingAnim())
	{
		ImGui::SameLine();
		ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.4f, 1.0f), "次は %s へ切り替え待ち", STATE_NAMES[static_cast<int>(player->GetPendingAnim())]);
	}
	if (player->GetMoveLocked())
	{
		ImGui::SameLine();
		ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.5f, 1.0f), "（移動を待たせています）");
	}
}

// ================================================================================================================================================
// プレビュー（再生・一時停止・コマ送り）
// ================================================================================================================================================
void C_AnimationTool::DrawPreview(C_Player* player, C_FrameAnimData& data)
{
	ImGui::SeparatorText("プレビュー");

	Texture2D* tex = player->GetAnimTexture(static_cast<C_Player::AnimState>(editState));
	int frame = preview.GetFrame();

	ImGui::BeginGroup();
	if (tex && tex->GetSRV())
	{
		ImVec2 uv0, uv1;
		GetFrameUV(frame, data.frameCount, previewFlip, uv0, uv1);

		// 1 コマの縦横比に合わせて表示する
		float aspect = 1.0f;
		if (tex->GetImageHeight() > 0)
		{
			aspect = (static_cast<float>(tex->GetImageWidth()) / std::max(data.frameCount, 1)) / tex->GetImageHeight();
		}
		const float height = 150.0f;
		ImGui::Image((ImTextureID)tex->GetSRV(), ImVec2(height * aspect, height), uv0, uv1,
			ImVec4(1, 1, 1, 1), ImVec4(0.4f, 0.4f, 0.45f, 1.0f));
	}
	ImGui::EndGroup();

	ImGui::SameLine();
	ImGui::BeginGroup();
	ImGui::Text("コマ %d / %d", frame, data.frameCount - 1);
	ImGui::Text("区切り %d / %d", preview.GetStep(), std::max(static_cast<int>(preview.GetTimeline().size()) - 1, 0));
	ImGui::Text("経過 %.2f / %.2f 秒", preview.GetElapsed(), preview.GetTotalTime());

	if (ImGui::Button(preview.IsPlaying() ? "一時停止" : "再生", ImVec2(90, 0)))
	{
		preview.SetPlaying(!preview.IsPlaying());
		if (preview.IsFinished())
		{
			preview.Restart();
		}
	}
	ImGui::SameLine();
	if (ImGui::Button("最初から"))
	{
		preview.Restart();
	}
	ImGui::SameLine();
	if (ImGui::Button(" < "))
	{
		preview.SetPlaying(false);
		preview.SeekStep(preview.GetStep() - 1);
	}
	if (ImGui::IsItemHovered())
	{
		ImGui::SetTooltip("1 区切り戻る");
	}
	ImGui::SameLine();
	if (ImGui::Button(" > "))
	{
		preview.SetPlaying(false);
		preview.SeekStep(preview.GetStep() + 1);
	}
	if (ImGui::IsItemHovered())
	{
		ImGui::SetTooltip("1 区切り進む");
	}

	ImGui::SetNextItemWidth(160);
	ImGui::SliderFloat("再生速度", &previewSpeed, 0.1f, 3.0f, "x %.2f");
	ImGui::Checkbox("左右反転", &previewFlip);
	ImGui::SameLine();
	ImGui::Checkbox("くり返す", &previewLoop);
	ImGui::EndGroup();
}

// ================================================================================================================================================
// コマの一覧（クリックで範囲を選ぶ）
// ================================================================================================================================================
void C_AnimationTool::DrawFrameStrip(C_Player* player, C_FrameAnimData& data)
{
	ImGui::SeparatorText("コマの一覧（クリック：始点　Shift + クリック：終点）");

	Texture2D* tex = player->GetAnimTexture(static_cast<C_Player::AnimState>(editState));
	if (tex == nullptr || tex->GetSRV() == nullptr)
	{
		ImGui::TextDisabled("画像が読み込めていません");
		return;
	}

	int lo = std::min(selectStart, selectEnd);
	int hi = std::max(selectStart, selectEnd);
	int current = preview.GetFrame();

	const ImVec2 thumbSize(56, 53);
	ImDrawList* draw = ImGui::GetWindowDrawList();
	float windowRight = ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x;

	for (int f = 0; f < data.frameCount; f++)
	{
		ImGui::PushID(f);
		ImGui::BeginGroup();

		ImVec2 uv0, uv1;
		GetFrameUV(f, data.frameCount, false, uv0, uv1);
		bool selected = (f >= lo && f <= hi);
		ImVec4 bg = selected ? ImVec4(0.30f, 0.35f, 0.55f, 1.0f) : ImVec4(0.12f, 0.12f, 0.14f, 1.0f);

		if (ImGui::ImageButton("frame", (ImTextureID)tex->GetSRV(), thumbSize, uv0, uv1, bg))
		{
			if (ImGui::GetIO().KeyShift)
			{
				selectEnd = f;
			}
			else
			{
				selectStart = selectEnd = f;
			}
		}

		// 枠：選んでいる範囲は白、プレビューで表示中のコマは黄色
		ImVec2 rmin = ImGui::GetItemRectMin();
		ImVec2 rmax = ImGui::GetItemRectMax();
		if (f == current)
		{
			draw->AddRect(rmin, rmax, COLOR_CURRENT, 0.0f, 0, 3.0f);
		}
		else if (selected)
		{
			draw->AddRect(rmin, rmax, COLOR_SELECT, 0.0f, 0, 2.0f);
		}

		// ルールが付いているコマに印を付ける（L：範囲ループ　H：一時停止　S：速度変更）
		bool hasLoop = false, hasHold = false, hasSpeed = false;
		for (const auto& l : data.loops)  { hasLoop  |= (f >= l.start && f <= l.end); }
		for (const auto& h : data.holds)  { hasHold  |= (f == h.frame); }
		for (const auto& s : data.speeds) { hasSpeed |= (f >= s.start && f <= s.end); }

		ImGui::Text("%d", f);
		if (hasLoop)  { ImGui::SameLine(0, 4); ImGui::TextColored(COLOR_LOOP, "L"); }
		if (hasHold)  { ImGui::SameLine(0, 4); ImGui::TextColored(COLOR_HOLD, "H"); }
		if (hasSpeed) { ImGui::SameLine(0, 4); ImGui::TextColored(COLOR_SPEED, "S"); }
		ImGui::TextDisabled("%.2f秒", data.GetFrameDuration(f));

		ImGui::EndGroup();
		ImGui::PopID();

		// 横に入りきらなければ折り返す
		float nextRight = ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x + thumbSize.x + ImGui::GetStyle().FramePadding.x * 2;
		if (f + 1 < data.frameCount && nextRight < windowRight)
		{
			ImGui::SameLine();
		}
	}

	ImGui::Text("選んでいる範囲：%d 〜 %d コマ目", lo, hi);
}

// ================================================================================================================================================
// 選んだ範囲にルールを付けるボタン
// ================================================================================================================================================
void C_AnimationTool::DrawRuleButtons(C_FrameAnimData& data, bool& changed)
{
	int lo = std::min(selectStart, selectEnd);
	int hi = std::max(selectStart, selectEnd);

	ImGui::PushStyleColor(ImGuiCol_Text, COLOR_LOOP);
	if (ImGui::Button("+ 範囲ループ"))
	{
		data.loops.push_back({ lo, hi, 2 });
		changed = true;
	}
	ImGui::PopStyleColor();
	if (ImGui::IsItemHovered())
	{
		ImGui::SetTooltip("選んだ範囲を 2 回くり返します（回数はあとで変えられます）");
	}

	ImGui::SameLine();
	ImGui::PushStyleColor(ImGuiCol_Text, COLOR_HOLD);
	if (ImGui::Button("+ 一時停止"))
	{
		data.holds.push_back({ lo, 0.5f });
		changed = true;
	}
	ImGui::PopStyleColor();
	if (ImGui::IsItemHovered())
	{
		ImGui::SetTooltip("選んだ範囲の最初のコマ（%d コマ目）で 0.5 秒止まります", lo);
	}

	ImGui::SameLine();
	ImGui::PushStyleColor(ImGuiCol_Text, COLOR_SPEED);
	if (ImGui::Button("+ 速度変更"))
	{
		data.speeds.push_back({ lo, hi, 2.0f });
		changed = true;
	}
	ImGui::PopStyleColor();
	if (ImGui::IsItemHovered())
	{
		ImGui::SetTooltip("選んだ範囲を 2 倍速で再生します（倍率はあとで変えられます）\n例：0 コマ目から選べば「〜コマ目までは速く」になります");
	}
}

// ================================================================================================================================================
// 付けたルールの一覧（数値の変更・削除）
// ================================================================================================================================================
void C_AnimationTool::DrawRules(C_FrameAnimData& data, bool& changed)
{
	ImGui::SeparatorText("ルール");
	const int last = std::max(data.frameCount - 1, 0);

	if (data.loops.empty() && data.holds.empty() && data.speeds.empty())
	{
		ImGui::TextDisabled("まだありません。コマを選んで上のボタンで追加します。");
		return;
	}

	// 範囲ループ
	for (size_t i = 0; i < data.loops.size(); i++)
	{
		auto& l = data.loops[i];
		ImGui::PushID(static_cast<int>(i) + 1000);
		ImGui::TextColored(COLOR_LOOP, "範囲ループ");
		ImGui::SameLine(110);
		ImGui::SetNextItemWidth(60); changed |= ImGui::DragInt("始点", &l.start, 0.1f, 0, last);
		ImGui::SameLine();
		ImGui::SetNextItemWidth(60); changed |= ImGui::DragInt("終点", &l.end, 0.1f, 0, last);
		ImGui::SameLine();
		ImGui::SetNextItemWidth(60); changed |= ImGui::DragInt("回数", &l.count, 0.1f, 1, 99);
		ImGui::SameLine();
		bool remove = ImGui::SmallButton("削除");
		ImGui::PopID();
		if (remove)
		{
			data.loops.erase(data.loops.begin() + i);
			changed = true;
			break;
		}
	}

	// 一時停止
	for (size_t i = 0; i < data.holds.size(); i++)
	{
		auto& h = data.holds[i];
		ImGui::PushID(static_cast<int>(i) + 2000);
		ImGui::TextColored(COLOR_HOLD, "一時停止");
		ImGui::SameLine(110);
		ImGui::SetNextItemWidth(60); changed |= ImGui::DragInt("コマ", &h.frame, 0.1f, 0, last);
		ImGui::SameLine();
		ImGui::SetNextItemWidth(100); changed |= ImGui::DragFloat("秒", &h.seconds, 0.01f, 0.0f, 10.0f, "%.2f");
		ImGui::SameLine();
		bool remove = ImGui::SmallButton("削除");
		ImGui::PopID();
		if (remove)
		{
			data.holds.erase(data.holds.begin() + i);
			changed = true;
			break;
		}
	}

	// 速度変更
	for (size_t i = 0; i < data.speeds.size(); i++)
	{
		auto& s = data.speeds[i];
		ImGui::PushID(static_cast<int>(i) + 3000);
		ImGui::TextColored(COLOR_SPEED, "速度変更");
		ImGui::SameLine(110);
		ImGui::SetNextItemWidth(60); changed |= ImGui::DragInt("始点", &s.start, 0.1f, 0, last);
		ImGui::SameLine();
		ImGui::SetNextItemWidth(60); changed |= ImGui::DragInt("終点", &s.end, 0.1f, 0, last);
		ImGui::SameLine();
		ImGui::SetNextItemWidth(100); changed |= ImGui::DragFloat("倍", &s.speed, 0.01f, 0.05f, 10.0f, "x %.2f");
		ImGui::SameLine();
		bool remove = ImGui::SmallButton("削除");
		ImGui::PopID();
		if (remove)
		{
			data.speeds.erase(data.speeds.begin() + i);
			changed = true;
			break;
		}
	}
}

// ================================================================================================================================================
// タイムライン（実際に再生される順番と長さ。クリックでその位置へ移動）
// ================================================================================================================================================
void C_AnimationTool::DrawTimeline(C_FrameAnimData& data)
{
	ImGui::SeparatorText("タイムライン（再生される順番と長さ・クリックで移動）");

	const auto& timeline = preview.GetTimeline();
	float total = preview.GetTotalTime();
	if (timeline.empty() || total <= 0.0f)
	{
		return;
	}

	float width = ImGui::GetContentRegionAvail().x;
	const float height = 34.0f;
	ImVec2 origin = ImGui::GetCursorScreenPos();
	ImGui::InvisibleButton("timeline", ImVec2(width, height));
	bool clicked = ImGui::IsItemActive();
	float mouseX = ImGui::GetIO().MousePos.x;

	ImDrawList* draw = ImGui::GetWindowDrawList();
	draw->AddRectFilled(origin, ImVec2(origin.x + width, origin.y + height), IM_COL32(25, 25, 30, 255));

	float x = origin.x;
	for (int i = 0; i < static_cast<int>(timeline.size()); i++)
	{
		const auto& s = timeline[i];
		float w = width * (s.duration / total);
		ImVec2 a(x, origin.y);
		ImVec2 b(x + w, origin.y + height);

		draw->AddRectFilled(a, b, FrameColor(s.frame, data.frameCount));
		draw->AddRect(a, b, IM_COL32(15, 15, 18, 255));

		// 幅に余裕があればコマ番号を書く
		if (w > 12.0f)
		{
			char label[8];
			snprintf(label, sizeof(label), "%d", s.frame);
			draw->AddText(ImVec2(a.x + 3, a.y + 2), IM_COL32(0, 0, 0, 255), label);
		}

		// クリックした位置の区切りへ移動する
		if (clicked && mouseX >= a.x && mouseX < b.x)
		{
			preview.SetPlaying(false);
			preview.SeekStep(i);
		}

		x += w;
	}

	// 今の位置
	float cursorX = origin.x + width * (preview.GetElapsed() / total);
	draw->AddLine(ImVec2(cursorX, origin.y - 2), ImVec2(cursorX, origin.y + height + 2), COLOR_CURRENT, 2.0f);
}

// ================================================================================================================================================
// 保存・読み込み
// ================================================================================================================================================
void C_AnimationTool::DrawFileButtons(C_Player* player)
{
	ImGui::Separator();
	if (ImGui::Button("保存", ImVec2(100, 0)))
	{
		SetStatus(player->SaveAnimData() ? "save/player_animation.txt に保存しました" : "保存できませんでした");
	}
	ImGui::SameLine();
	if (ImGui::Button("読み込み直す", ImVec2(120, 0)))
	{
		SetStatus(player->ReloadAnimData() ? "保存ファイルから読み込み直しました" : "保存ファイルがありません");
		needRebuild = true;
	}
	if (statusTimer > 0.0f)
	{
		ImGui::SameLine();
		ImGui::TextColored(ImVec4(1.0f, 0.9f, 0.4f, 1.0f), "%s", statusMessage.c_str());
	}
}

void C_AnimationTool::SetStatus(const std::string& message)
{
	statusMessage = message;
	statusTimer = 3.0f;
}
