// WeaponCraftShared.h
// 武器づくり (WeaponCraft*.cpp・WeaponShapeBuild.cpp・WeaponFusedShot.cpp) の物の名前と画像・画面の枠の位置。
#pragma once
#include "ChronoSystemInternal.h"
#include "../Data/Collection.h"
#include "../Chrono/WeaponShapeSdf.h"
#include "../Chrono/WeaponShapeGrammar.h"
#include "../Chrono/MotifShape.h"
#include "../Chrono/WeaponShapeMetrics.h"
#include "../UI/CoachUI.h"
#include <filesystem>
#include <tuple>
#include <fstream>

namespace Game {

inline std::string NameOf(const std::string& id) {
	const int index = Collection::IndexOf(id);
	return index < 0 ? id : Collection::Entries()[size_t(index)].name;
}
inline std::string ImageOf(const std::string& id) {
	const int index = Collection::IndexOf(id);
	return index < 0 ? std::string() : Collection::ImagePath(Collection::Entries()[size_t(index)]);
}
// 材料の升の並び (設計座標)
struct CraftGrid {
	int cols = 8;
	float cell = 84, x = 56, y = 176;
};
inline CraftGrid CraftGridFor(int count) {
	CraftGrid g;
	g.cols = count <= 24 ? 6 : count <= 40 ? 8 : 10;
	const int rows = std::max(1, (count + g.cols - 1) / g.cols);
	g.cell = std::min({84.f, 668.f / float(g.cols), 360.f / float(rows)});
	return g;
}
inline UI::Rect CraftCellRect(const CraftGrid& g, int i) {
	return {g.x + float(i % g.cols) * g.cell + 3, g.y + float(i / g.cols) * g.cell + 3, g.cell - 6, g.cell - 6};
}
// 右の武器の札 (1 枚)・枠・形の見本・強化の行・ボタン
inline constexpr UI::Rect kCard{770, 130, 470, 500};
inline UI::Rect CraftSocket(int part) {
	return {kCard.x + 16 + float(part) * 76, kCard.y + 50, 64, 64};
}
// (形の見本は、実際のスライムを映す窓。札と背景はこの窓を開けて描く。札の右側を強化の行の上まで使う)
inline constexpr UI::Rect kPreview{kCard.x + 244, kCard.y + 40, 216, 302};
// 見本の回る速さ (ラジアン/秒。1 周 約 16 秒)・手で回したあと自動で回り始めるまでの秒・ドラッグの回る量 (ラジアン/UI の 1 点)
inline constexpr float kPreviewSpin = .4f, kPreviewSpinWait = 2.f, kPreviewDragTurn = .012f;
// rect から hole を除いた所を塗る (hole は rect の中。上・下・左・右の 4 つの帯)
inline void FillAround(UI::Canvas& ui, UI::Rect rect, UI::Rect hole, Engine::Vector4 color) {
	const float x0 = std::max(rect.x, hole.x), x1 = std::min(rect.x + rect.w, hole.x + hole.w),
	            y0 = std::max(rect.y, hole.y), y1 = std::min(rect.y + rect.h, hole.y + hole.h);
	if (x0 >= x1 || y0 >= y1) {
		ui.Fill(rect, color);
		return;
	}
	ui.Fill({rect.x, rect.y, rect.w, y0 - rect.y}, color);
	ui.Fill({rect.x, y1, rect.w, rect.y + rect.h - y1}, color);
	ui.Fill({rect.x, y0, x0 - rect.x, y1 - y0}, color);
	ui.Fill({x1, y0, rect.x + rect.w - x1, y1 - y0}, color);
}
inline UI::Rect CraftBoostRow(int boost) {
	return {kCard.x + 14, kCard.y + 352 + float(boost) * 46, 442, 40};
}
// 強化の行の − と ＋ (− は名前の右、＋ は行の右の端)
inline UI::Rect CraftMinusButton(int boost) {
	const UI::Rect row = CraftBoostRow(boost);
	return {row.x + 52, row.y + 6, 30, 28};
}
inline UI::Rect CraftPlusButton(int boost) {
	const UI::Rect row = CraftBoostRow(boost);
	return {row.x + row.w - 38, row.y + 6, 30, 28};
}
// ＋− の長押し: 速く入れ始めるまでの秒・速さ (1 秒に入れる数) の始めと最後・最後の速さになるまでの秒
inline constexpr float kHoldDelay = .35f, kHoldRateMin = 8, kHoldRateMax = 60, kHoldRamp = 1.6f;
// cm に変える演出の秒
inline constexpr float kConvertTime = 1.9f;
// 作る画面を開いてから入力を受け始めるまでの秒と、そのあと何も押していない秒
inline constexpr float kCraftInputDelay = .5f, kCraftInputQuiet = .3f;
// 作る画面の見本で、車輪・履帯の物を回して見せる速さ (1 秒に進む長さ)
inline constexpr float kCraftPreviewRoll = 1.5f;
// 左下の札の下の帯: cm の巻尺 (左の端・右の端・上・高さ)
inline constexpr float kTapeLeft = 43, kTapeRight = 747, kTapeTop = 664, kTapeHeight = 33;
// 升 i の光の玉の進み (0 はまだ、1 は器に着いた)。升ごとに少しずつ遅らせる
inline float ConvertProgress(float age, int i, int n) {
	const float gap = std::min(.035f, .8f / float(std::max(1, n)));
	return std::clamp((age - .15f - gap * float(i)) / .55f, 0.f, 1.f);
}
inline constexpr UI::Rect kAutoButton{770, 648, 180, 52}, kGoButton{966, 648, 274, 52};
// 作る画面の操作のキー (左下の案内・右下のボタン・初めての説明で同じ絵を出す。UpdateWeaponCraft の入力と合わせる)
inline const UI::Scale::InputKey kKeyAdd{"mouse_left,keyboard_enter", "xbox_button_a"},
    kKeyRemove{"mouse_right,keyboard_backspace", "xbox_button_b"}, kKeyAuto{"keyboard_r", "xbox_button_y"},
    kKeyDecide{"keyboard_space", "xbox_lb,xbox_rb"}, kKeyBoost{"keyboard_arrows_horizontal", "xbox_dpad_horizontal"},
    kKeyRow{"keyboard_arrows_vertical", "xbox_dpad_vertical"}, kKeySkip{"mouse_left,keyboard_enter", "xbox_button_a"};
// パッドの「決定」「挑戦」: LB と RB の同時押し (START はポーズを開くので使わない)。
// 片方を押した瞬間に、もう片方も押していれば決める
inline bool PadBothShoulders() {
	auto* in = Engine::Input::GetInstance();
	constexpr uint32_t lb = XINPUT_GAMEPAD_LEFT_SHOULDER, rb = XINPUT_GAMEPAD_RIGHT_SHOULDER;
	return in && in->PadDown(lb) && in->PadDown(rb) && in->PadTrigger(lb | rb);
}
// パッドで遊んでいるときに、決定のキーに添える押し方
inline std::string DecideHow() {
	return UI::UsingPad() ? "同時押し" : "";
}
// 操作の案内を横に並べる (キーの絵・押し方・名前)。右の端の X を返す
inline float CraftPrompts(UI::Canvas& ui, const std::vector<UI::Scale::Prompt>& prompts, float x, float y, float size) {
	const bool pad = UI::UsingPad();
	for (size_t i = 0; i < prompts.size(); ++i) {
		if (i)
			x += 18;
		x = UI::Scale::DrawPrompt(ui, prompts[i], x, y, size, pad);
	}
	return x;
}
// 初めての説明のページの数 (材料選び・割り振り)
inline constexpr int kCraftCoachPages = 4, kBoostCoachPages = 2;
// 説明の 2 ページ目の例の材料 (性質が全部混ざる例: 貫通・速い + 転がる・重い + 追尾)
inline constexpr const char* kCraftExample[] = {"enpitsu", "bowling_ball", "kami_hikoki"};
// 性質の色 (札の性質の印)
inline Engine::Vector4 TraitColor(int t) {
	static constexpr Engine::Vector4 c[] = {
	    {.3f, .6f, .95f, 1},   {.45f, .75f, .4f, 1}, {.95f, .4f, .35f, 1}, {.55f, .4f, .85f, 1}, {.45f, .42f, .4f, 1},
	    {.95f, .6f, .2f, 1},   {.9f, .25f, .2f, 1},  {.85f, .65f, .3f, 1}, {.95f, .5f, .75f, 1}, {.5f, .5f, .62f, 1},
	    {.95f, .35f, .15f, 1}, {.35f, .7f, .75f, 1}, {.2f, .75f, .95f, 1}, {.3f, .55f, .95f, 1}, {.85f, .7f, .35f, 1},
	    {.75f, .85f, .95f, 1}, {.6f, .7f, 1, 1},     {.95f, .8f, .25f, 1}};
	return c[std::clamp(t, 0, FuseTraitCount - 1)];
}

// 材料 1 つの点 (袋の物の大きさの平均)
template<class Bag> static int CraftBagValue(const Bag& bag, float unit) {
	float r = 0;
	for (const auto& it : bag.items)
		r += it.radius;
	return CraftValue(bag.items.empty() ? 0 : r / float(bag.items.size()), unit);
}

} // namespace Game
