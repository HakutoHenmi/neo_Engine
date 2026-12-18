// OptionsUI.cpp
// 設定画面の操作と描画。
#include "OptionsUI.h"
#include "../Data/PlayerOptions.h"

namespace Game::UI {
namespace {
namespace S = Scale;
// 行の並び (映像設定は最後。出さないときは数から外す)
enum Row : int { kBgm, kSe, kCamera, kInvertY, kRumble, kGraphics, kRowCount };
constexpr const char* kNames[kRowCount] = {"options.bgm",     "options.se",     "options.camera",
                                           "options.invertY", "options.rumble", "options.graphics"};
constexpr Rect kBack{1104, 36, 136, 42};
int RowsOf(bool graphicsRow) {
	return graphicsRow ? kRowCount : kRowCount - 1;
}
Rect RowRect(int i) {
	return {48, 154 + float(i) * 64, 1184, 56};
}
// 値の棒 (クリックした所の値にする)
Rect BarRect(int i) {
	const Rect r = RowRect(i);
	return {640, r.y + 16, 440, 24};
}
// 棒で変える値: 指す先・最小・最大
struct Slider {
	float* value = nullptr;
	float low = 0, high = 1;
};
Slider SliderOf(int i) {
	auto& o = Data::Options();
	if (i == kBgm)
		return {&o.bgm, 0, 1};
	if (i == kSe)
		return {&o.se, 0, 1};
	if (i == kCamera)
		return {&o.camera, .5f, 2};
	return {};
}
bool* ToggleOf(int i) {
	auto& o = Data::Options();
	return i == kInvertY ? &o.invertY : i == kRumble ? &o.rumble : nullptr;
}
} // namespace

OptionsResult UpdateOptions(Canvas& ui, int& row, bool graphicsRow, bool& saveFailed) {
	if (BackPressed() || ui.MouseClick(kBack)) {
		PlayUISound(UISound::Back);
		Engine::Input::GetInstance()->LatchPad();
		return OptionsResult::Back;
	}
	const int count = RowsOf(graphicsRow);
	row = std::clamp(row, 0, count - 1);
	const int before = row;
	const int step =
	    (Pressed(DIK_DOWN) || Pressed(DIK_S) || PadPressed(XINPUT_GAMEPAD_DPAD_DOWN | Engine::Input::kPadLsDown) ? 1
	                                                                                                             : 0) -
	    (Pressed(DIK_UP) || Pressed(DIK_W) || PadPressed(XINPUT_GAMEPAD_DPAD_UP | Engine::Input::kPadLsUp) ? 1 : 0);
	row = (row + step + count) % count;
	// マウスを動かしたときだけ、乗っている行を選ぶ
	static float lastX = -1, lastY = -1;
	const auto pointer = ui.Pointer();
	const bool moved = !UsingPad() && lastX >= 0 && std::abs(pointer[0] - lastX) + std::abs(pointer[1] - lastY) > .5f;
	lastX = pointer[0];
	lastY = pointer[1];
	bool clicked = false;
	for (int i = 0; i < count; ++i) {
		const Rect r = RowRect(i);
		const bool inside = pointer[0] >= r.x && pointer[0] < r.x + r.w && pointer[1] >= r.y && pointer[1] < r.y + r.h;
		if (moved && inside)
			row = i;
		if (ui.MouseClick(r)) {
			row = i;
			clicked = true;
		}
	}
	const bool decide = clicked || Pressed(DIK_RETURN) || Pressed(DIK_SPACE) || PadPressed(XINPUT_GAMEPAD_A);
	const int turn =
	    (Pressed(DIK_RIGHT) || Pressed(DIK_D) || PadPressed(XINPUT_GAMEPAD_DPAD_RIGHT | Engine::Input::kPadLsRight)
	         ? 1
	         : 0) -
	    (Pressed(DIK_LEFT) || Pressed(DIK_A) || PadPressed(XINPUT_GAMEPAD_DPAD_LEFT | Engine::Input::kPadLsLeft) ? 1
	                                                                                                             : 0);
	if (row == kGraphics) {
		if (decide) {
			PlayUISound(UISound::Confirm);
			Engine::Input::GetInstance()->LatchPad();
			return OptionsResult::Graphics;
		}
	} else if (bool* toggle = ToggleOf(row)) {
		if (decide || turn) {
			*toggle = !*toggle;
			saveFailed = !Data::SaveOptions();
			PlayUISound(UISound::Confirm);
			return OptionsResult::Stay;
		}
	} else {
		const Slider s = SliderOf(row);
		const Rect bar = BarRect(row);
		float value = *s.value;
		if (turn)
			value += float(turn) * .1f;
		else if (clicked && pointer[0] >= bar.x - 12 && pointer[0] <= bar.x + bar.w + 12)
			value = s.low + (s.high - s.low) * (pointer[0] - bar.x) / bar.w;
		// 10% きざみにそろえる
		value = std::clamp(std::round(value * 10) / 10, s.low, s.high);
		if (value != *s.value) {
			*s.value = value;
			Data::ApplyOptions();
			saveFailed = !Data::SaveOptions();
			PlayUISound(UISound::Confirm);
			return OptionsResult::Stay;
		}
	}
	if (row != before)
		PlayUISound(UISound::Move);
	return OptionsResult::Stay;
}

void DrawOptions(Canvas& ui, int row, bool graphicsRow, bool saveFailed) {
	S::Backdrop(ui);
	ui.Big(Str("options.heading"), 48, 18, 86, S::Black, S::JpBig, S::JpBigBase);
	S::Hint(ui, "keyboard_arrows_vertical", "xbox_dpad_vertical", Str("options.select"), 700, 40);
	S::Hint(ui, "keyboard_arrows_horizontal", "xbox_dpad_horizontal", Str("options.change"), 880, 40);
	S::Hint(ui, "keyboard_escape", "xbox_button_b", Str("options.back"), 1110, 40);
	for (int i = 0; i < RowsOf(graphicsRow); ++i) {
		const Rect r = RowRect(i);
		const bool on = i == row;
		const auto ink = on ? S::Yellow : S::Black;
		const float middle = r.y + r.h * .5f;
		if (on)
			ui.Fill(r, S::Black);
		else
			ui.Fill({r.x, r.y + r.h - 2, r.w, 2}, S::Black);
		ui.TextMid(Str(kNames[i]), r.x + 20, middle, 28, ink, S::Jp);
		if (const bool* toggle = ToggleOf(i)) {
			const Rect badge{980, r.y + 8, 100, 40};
			ui.Fill(badge, *toggle ? S::Red : WithAlpha(on ? S::White : S::Black, .2f));
			ui.TextIn(Str(*toggle ? "options.on" : "options.off"), badge, 26, *toggle ? S::White : ink, S::Num);
		} else if (const Slider s = SliderOf(i); s.value) {
			const Rect bar = BarRect(i);
			const float share = (*s.value - s.low) / (s.high - s.low);
			ui.Fill(bar, WithAlpha(on ? S::White : S::Black, .2f));
			ui.Fill({bar.x, bar.y, bar.w * share, bar.h}, S::Red);
			ui.Fill({bar.x + bar.w * share - 4, bar.y - 6, 8, bar.h + 12}, ink);
			ui.TextMid(std::to_string(int(std::round(*s.value * 100))) + "%", 1120, middle, 32, ink, S::Num);
		} else
			ui.TextMid(Str("options.open"), 980, middle, 24, ink, S::Jp);
	}
	ui.Text(
	    Str(saveFailed ? "pause.saveFailed" : "options.autoSave"), 50, 548, 18, saveFailed ? S::Red : S::Black, S::Jp);
	S::Tape(ui, {{5}, {30}, {100}, {500}, {2200}});
}

} // namespace Game::UI
