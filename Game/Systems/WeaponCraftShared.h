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
	float cell = 84, x = 48, y = 168;
};
// (升の場所は 左の板の中いっぱい: 横 694 x 縦 394。物が多いときは、升がいちばん大きくなる列の数を選ぶ。
//  同じ大きさなら列の少ない方: 升の場所の左上に寄せて、右に空きを残さない)
inline CraftGrid CraftGridFor(int count) {
	CraftGrid g;
	constexpr float kWide = 694, kTall = 394, kMax = 96;
	g.cell = 0;
	for (int cols = 6; cols <= 16; ++cols) {
		const int rows = std::max(1, (count + cols - 1) / cols);
		const float cell = std::min({kMax, kWide / float(cols), kTall / float(rows)});
		if (cell > g.cell + .5f) {
			g.cell = cell;
			g.cols = cols;
		}
	}
	// (縦で大きさが決まったときは、横の余りを左右に分けて真ん中に置く)
	g.x += std::max(0.f, (kWide - g.cell * float(g.cols)) * .5f);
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
    kKeyDecide{"keyboard_space", "xbox_button_x"}, kKeyBoost{"keyboard_arrows_horizontal", "xbox_dpad_horizontal"},
    kKeyRow{"keyboard_arrows_vertical", "xbox_dpad_vertical"}, kKeySkip{"mouse_left,keyboard_enter", "xbox_button_a"},
    kKeyFilter{"keyboard_tab", "xbox_lb,xbox_rb"}, kKeyTraitPrev{"keyboard_q", "xbox_lb"},
    kKeyTraitNext{"keyboard_e", "xbox_rb"};
// パッドで遊んでいるときに、決定のキーに添える押し方 (今は X の 1 回押しなので無し)
inline std::string DecideHow() {
	return "";
}
// 性質を順に切り替える: E・Tab・RB で次、Q・LB で前 (最後の次・最初の前は「無し」= -1)。
// clickBack・clickNext は、性質の並びの両端のキーの絵をクリックしたとき
inline int CraftStepTrait(const std::vector<int>& list, int now, bool clickBack = false, bool clickNext = false) {
	if (list.empty())
		return -1;
	const bool next = clickNext || UI::Pressed(DIK_TAB) || UI::Pressed(DIK_E) ||
	                  UI::PadPressed(XINPUT_GAMEPAD_RIGHT_SHOULDER),
	           back = clickBack || UI::Pressed(DIK_Q) || UI::PadPressed(XINPUT_GAMEPAD_LEFT_SHOULDER);
	const auto at = std::find(list.begin(), list.end(), now);
	if (next)
		return at == list.end() ? list.front() : at + 1 == list.end() ? -1 : *(at + 1);
	if (back)
		return at == list.end() ? list.back() : at == list.begin() ? -1 : *(at - 1);
	return now;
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
// 文字を使わない誘導: 入れた cm の玉が行へ飛ぶ秒・性質の印が枠から札へ飛ぶ秒と、着いて弾む秒・
// 手が止まって「おまかせ」が揺れ始める秒
inline constexpr float kCraftFlightTime = .8f, kTraitFlyTime = .4f, kTraitBounceTime = .35f, kCraftIdleNudge = 8;
// 性質の色 (札の性質の印)
inline Engine::Vector4 TraitColor(int t) {
	static constexpr Engine::Vector4 c[] = {
	    {.3f, .6f, .95f, 1},   {.45f, .75f, .4f, 1}, {.95f, .4f, .35f, 1}, {.55f, .4f, .85f, 1},  {.45f, .42f, .4f, 1},
	    {.95f, .6f, .2f, 1},   {.9f, .25f, .2f, 1},  {.85f, .65f, .3f, 1}, {.95f, .5f, .75f, 1},  {.5f, .5f, .62f, 1},
	    {.95f, .35f, .15f, 1}, {.35f, .7f, .75f, 1}, {.2f, .75f, .95f, 1}, {.75f, .85f, .95f, 1}, {.6f, .7f, 1, 1},
	    {.95f, .8f, .25f, 1},  {.95f, .3f, .55f, 1}, {.6f, .78f, .95f, 1}};

	return c[std::clamp(t, 0, FuseTraitCount - 1)];
}

// 性質の色の文字 (白い札の上で読めるよう、色を暗くする)・性質の印の上の文字の色 (明るい色の印には黒)
inline Engine::Vector4 TraitInk(int t) {
	const auto c = TraitColor(t);
	return {c.x * .72f, c.y * .72f, c.z * .72f, 1};
}
inline Engine::Vector4 TraitChipInk(int t) {
	const auto c = TraitColor(t);
	return .3f * c.x + .59f * c.y + .11f * c.z > .7f ? Engine::Vector4{.1f, .1f, .1f, 1} : Engine::Vector4{1, 1, 1, 1};
}
// 性質の印の 1 文字 (名前の最初の字。性質ごとに全部違う)
inline std::string TraitMark(int t) {
	const std::string name = FuseTraitName(FuseTrait(t));
	const unsigned char lead = name.empty() ? 0 : (unsigned char)name[0];
	const size_t len = lead < 0x80 ? 1 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3 : 4;
	return name.substr(0, len);
}
// 性質の小さい印 (色の四角に 1 文字)
inline void TraitBadge(UI::Canvas& ui, int t, UI::Rect r, float alpha = 1) {
	ui.Rounded(r, UI::WithAlpha(TraitColor(t), alpha), r.w * .22f);
	const std::string mark = TraitMark(t);
	const float size = r.h * .72f;
	ui.TextIn(mark, r, size, UI::WithAlpha(TraitChipInk(t), alpha), UI::Scale::Jp);
}
template<class Bag> bool CraftBagHasTrait(const Bag& bag, int t) {
	for (FuseTrait tr : FuseTraitsOf(bag.action, bag.big))
		if (int(tr) == t)
			return true;
	return false;
}
// 材料選びの「性質でさがす」: 集めた物にある性質 (番号の順) と、その印の場所 (集めた物の見出しの右に並べる)
template<class State> std::vector<int> CraftFilterTraits(const State& c) {
	std::vector<int> out;
	for (int t = 0; t < FuseTraitCount; ++t)
		for (const auto& bag : c.bags)
			if (CraftBagHasTrait(bag, t)) {
				out.push_back(t);
				break;
			}
	return out;
}
// (並びの両端に、前と次の性質へ切り替えるキーの絵を置く: 左は「集めた物」の右、右は最後の印の右)
inline constexpr float kFilterX = 190, kFilterY = 138, kFilterSize = 24, kFilterStep = 26;
inline UI::Rect CraftFilterChip(int i) {
	return {kFilterX + float(i) * kFilterStep, kFilterY, kFilterSize, kFilterSize};
}
inline UI::Rect CraftFilterKey(bool next, int count) {
	return {next ? kFilterX + float(count) * kFilterStep + 6 : kFilterX - 32, kFilterY - 1, 26, 26};
}

// 材料 1 つの点 (袋の物の大きさの平均)
template<class Bag> static int CraftBagValue(const Bag& bag, float unit) {
	float r = 0;
	for (const auto& it : bag.items)
		r += it.radius;
	return CraftValue(bag.items.empty() ? 0 : r / float(bag.items.size()), unit);
}

} // namespace Game
