// WeaponCraftScreen.cpp
// 武器づくりの画面の操作と描画。
#include "WeaponCraftShared.h"

namespace Game {

void ChronoSystem::UpdateWeaponCraft(GameContext& ctx, float dt) {
	auto& b = battle_;
	auto& c = b.craft;
	c.age += dt;
	// 確認用 (--craft-shape-sheet): 流体が落ち着いたら形を測って書き、終わる
	{
		static bool written = false;
		if (!written && c.age > 1.5f && HasArg(L"--craft-shape-sheet")) {
			written = true;
			WriteWeaponShapeSheet();
			PostQuitMessage(0);
		}
	}
	// 確認用 (--motif-stats): 186 万通りの当てはめを数えて書き、終わる。(--motif-shape-check): 型紙から作った形を測って書き、終わる
	{
		static bool written = false;
		if (!written && c.age > .5f &&
		    (HasArg(L"--motif-stats") || HasArg(L"--motif-shape-check") || HasArg(L"--motif-base-sheet"))) {
			written = true;
			if (HasArg(L"--motif-stats"))
				WriteMotifStats();
			else if (HasArg(L"--motif-base-sheet"))
				WriteMotifBaseSheet();
			else
				WriteMotifShapeCheck();
			PostQuitMessage(0);
		}
	}
	// 確認用 (--item-profile-sheet): 図鑑の物を全部プロフィールにして書き、終わる
	{
		static bool written = false;
		if (!written && c.age > .5f && HasArg(L"--item-profile-sheet")) {
			written = true;
			WriteItemProfileSheet();
			PostQuitMessage(0);
		}
	}
	if (c.hold >= 0) {
		if (c.age >= c.hold)
			FinishWeaponCraft();
		return;
	}
	// 開いてすぐの入力は受けない: 残り時間で自動で開いたとき、成長の間の攻撃の連打 (左クリック・パッド)・R・Enter が
	// 材料選びに漏れて、最初から材料が入ってしまわないように。kCraftInputDelay 秒たち、そのあと kCraftInputQuiet 秒
	// マウスのボタン・パッドのボタン・決定のキーを何も押していなかったら受け始める (ImGui のクリックは数フレーム遅れて届くこともある)
	if (!c.inputReady) {
		bool busy = false;
		if (auto* in = Engine::Input::GetInstance())
			busy = in->IsMouseDown(0) || in->IsMouseDown(1) || in->PadDown(0xFFFF) || in->Down(DIK_RETURN) ||
			       in->Down(DIK_SPACE) || in->Down(DIK_R) || in->Down(DIK_BACK);
		c.inputQuiet = busy ? 0.f : c.inputQuiet + dt;
		if (c.age < kCraftInputDelay || c.inputQuiet < kCraftInputQuiet)
			return;
		c.inputReady = true;
	}
	// 初めての材料選びと割り振りでは、先に説明を出す (読んでいる間は画面を触らせない。一度だけ)
	if (coach_.hint == 0 && c.step == 0 && TutorialHintWanted(HintCraft))
		OpenCoach(HintCraft);
	if (coach_.hint == 0 && c.step == 2 && TutorialHintWanted(HintBoost))
		OpenCoach(HintBoost);
	if (coach_.hint == HintCraft || coach_.hint == HintBoost) {
		auto* in = Engine::Input::GetInstance();
		const bool pressed = UI::Pressed(DIK_RETURN) || UI::Pressed(DIK_SPACE) || UI::PadPressed(XINPUT_GAMEPAD_A) ||
		                     (in && in->IsMouseTrigger(0));
		TickCoach(dt, coach_.hint == HintCraft ? kCraftCoachPages : kBoostCoachPages, pressed);
		return;
	}
	UI::Canvas ui(ctx.renderer, ctx.viewportSize.x, ctx.viewportSize.y);
	const int n = int(c.bags.size());
	const CraftGrid grid = CraftGridFor(n);
	// 形の見本の窓をドラッグすると、スライムを回して見られる (横に動かすと横に、縦に動かすと見下ろす角度が変わる)
	if (auto* input = Engine::Input::GetInstance(); input && !UI::UsingPad()) {
		const auto mouse = ui.Pointer();
		if (input->IsMouseTrigger(0) && ui.Hover(kPreview))
			c.previewDrag = true;
		if (!input->IsMouseDown(0))
			c.previewDrag = false;
		if (c.previewDrag) {
			c.previewYaw -= (mouse[0] - c.previewMouse[0]) * kPreviewDragTurn;
			c.previewPitch = std::clamp(c.previewPitch + (mouse[1] - c.previewMouse[1]) * kPreviewDragTurn, .05f, 1.2f);
			c.previewIdle = 0;
		}
		c.previewMouse = mouse;
	}
	auto remove = [&](size_t at) {
		if (at >= c.picks.size())
			return;
		--c.used[size_t(c.picks[at].bag)];
		c.picks.erase(c.picks.begin() + std::ptrdiff_t(at));
		PlayDevourSound(devourSounds_.pounce, .35f, .8f);
	};
	auto notice = [&](const std::string& text) {
		c.notice = text;
		c.noticeAge = 0;
		PlayDevourSound(devourSounds_.hit, .3f, .6f);
	};
	auto* input = Engine::Input::GetInstance();
	c.noticeAge += dt;
	c.stepAge += dt;
	for (auto& flash : c.levelFlash)
		flash += dt;
	const bool confirm = UI::Pressed(DIK_SPACE) || PadBothShoulders() || ui.MouseClick(kGoButton);
	const bool back = UI::Pressed(DIK_BACK) || UI::PadPressed(XINPUT_GAMEPAD_B) ||
	                  (input && !UI::UsingPad() && input->IsMouseTrigger(1));
	// ---- 1. 材料を 3 つ選ぶ ----
	if (c.step == 0) {
		auto add = [&](int bag) {
			if (bag < 0 || bag >= n)
				return;
			if (int(c.picks.size()) >= CraftParts) {
				notice("材料は 3 つまで。「決定」で残りを cm に変えよう");
				return;
			}
			if (c.used[size_t(bag)] >= int(c.bags[size_t(bag)].items.size())) {
				notice("もう残っていない");
				return;
			}
			++c.used[size_t(bag)];
			c.picks.push_back({bag, -1});
			PlayDevourSound(devourSounds_.note, .5f, 1.f + .2f * float(c.picks.size() - 1));
		};
		// 升を動かす (矢印・十字キー)。マウスを乗せた升も選ぶ
		if (n > 0) {
			const int dx =
			    (UI::Pressed(DIK_RIGHT) || UI::PadPressed(XINPUT_GAMEPAD_DPAD_RIGHT | Engine::Input::kPadLsRight) ? 1
			                                                                                                      : 0) -
			    (UI::Pressed(DIK_LEFT) || UI::PadPressed(XINPUT_GAMEPAD_DPAD_LEFT | Engine::Input::kPadLsLeft) ? 1 : 0);
			const int dy =
			    (UI::Pressed(DIK_DOWN) || UI::PadPressed(XINPUT_GAMEPAD_DPAD_DOWN | Engine::Input::kPadLsDown) ? 1
			                                                                                                   : 0) -
			    (UI::Pressed(DIK_UP) || UI::PadPressed(XINPUT_GAMEPAD_DPAD_UP | Engine::Input::kPadLsUp) ? 1 : 0);
			if (dx || dy)
				c.cursor = std::clamp(c.cursor + dx + dy * grid.cols, 0, n - 1);
			for (int i = 0; i < n; ++i) {
				const auto r = CraftCellRect(grid, i);
				if (!UI::UsingPad() && ui.Hover(r))
					c.cursor = i;
				if (ui.MouseClick(r))
					add(i);
			}
			if (UI::Pressed(DIK_RETURN) || UI::PadPressed(XINPUT_GAMEPAD_A))
				add(c.cursor);
		}
		// 枠をクリックするとその材料を外す。右クリック・B で最後の 1 つを外す
		for (int part = 0; part < CraftParts; ++part)
			if (ui.MouseClick(CraftSocket(part)) && part < int(c.picks.size()))
				remove(size_t(part));
		if (back && !c.picks.empty())
			remove(c.picks.size() - 1);
		if (UI::Pressed(DIK_R) || UI::PadPressed(XINPUT_GAMEPAD_Y) || ui.MouseClick(kAutoButton)) {
			AutoWeaponCraft(false);
			PlayDevourSound(devourSounds_.rankUp, .4f, 1.3f);
		}
		// 決定: 材料がそろったら (物が 3 つより少なければ、入れられるだけ入れたら)、残りの物を全部 cm に変える
		if (confirm) {
			int left = 0;
			for (int i = 0; i < n; ++i)
				left += int(c.bags[size_t(i)].items.size()) - c.used[size_t(i)];
			if (c.picks.empty() || (int(c.picks.size()) < CraftParts && left > 0))
				notice("先に材料を 3 つ選んでね");
			else {
				c.step = 1;
				c.stepAge = 0;
				c.energy = CraftEnergy();
				c.alloc = {};
				c.holdRow = -1;
				PlayDevourSound(devourSounds_.rankUp, .55f, .9f);
			}
		}
		return;
	}
	// ---- 2. 残りの物が cm になる演出 (クリック・Enter・A で飛ばせる) ----
	if (c.step == 1) {
		// (決定のボタンの押し続け・連打で、割り振らずに挑戦まで進まないよう、飛ばすのはクリック・Enter・A だけ)
		const bool skip = UI::Pressed(DIK_RETURN) || UI::PadPressed(XINPUT_GAMEPAD_A) ||
		                  (input && !UI::UsingPad() && input->IsMouseTrigger(0));
		// (物が飛び込むたびに小さく鳴らす)
		const int before = int((c.stepAge - dt) / .09f), now = int(c.stepAge / .09f);
		if (now != before && c.stepAge < kConvertTime - .3f)
			PlayDevourSound(devourSounds_.note, .25f, 1.2f + .04f * float(now % 12));
		if (skip || c.stepAge >= kConvertTime) {
			c.step = 2;
			c.stepAge = 0;
			PlayDevourSound(devourSounds_.rankUp, .5f, 1.4f);
		}
		return;
	}
	// ---- 3. cm を割り振る ----
	const BattleWeapon weapon = CraftedWeapon();
	int spent = 0;
	for (int v : c.alloc)
		spent += v;
	// 1cm 入れる / 戻す。入れられなければ false (最大・cm 切れ・0)
	auto nudge = [&](int row, int dir) {
		int& v = c.alloc[size_t(row)];
		const int cap = weapon.caps[size_t(row)];
		if (dir > 0 && (spent >= c.energy || CraftBoostFull(v, cap)))
			return false;
		if (dir < 0 && v <= 0)
			return false;
		const int levelBefore = CraftLevelOf(v, cap);
		c.warned = false;
		v += dir;
		spent += dir;
		const int levelAfter = CraftLevelOf(v, cap);
		if (levelAfter > levelBefore) {
			c.levelFlash[size_t(row)] = 0;
			PlayDevourSound(devourSounds_.rankUp, .45f, 1.f + .06f * float(levelAfter));
		} else if (levelAfter < levelBefore)
			PlayDevourSound(devourSounds_.pounce, .35f, .8f);
		return true;
	};
	// 行を選ぶ (↑↓・1〜3・行のクリック)
	{
		const int dy =
		    (UI::Pressed(DIK_DOWN) || UI::PadPressed(XINPUT_GAMEPAD_DPAD_DOWN | Engine::Input::kPadLsDown) ? 1 : 0) -
		    (UI::Pressed(DIK_UP) || UI::PadPressed(XINPUT_GAMEPAD_DPAD_UP | Engine::Input::kPadLsUp) ? 1 : 0);
		if (dy)
			c.boost = (c.boost + dy + CraftBoostCount) % CraftBoostCount;
		const uint8_t numbers[] = {DIK_1, DIK_2, DIK_3};
		for (int k = 0; k < CraftBoostCount; ++k)
			if (UI::Pressed(numbers[k]) || ui.MouseClick(CraftBoostRow(k)))
				c.boost = k;
	}
	// ＋− を押している行と向き (マウスはボタンの上で押している間、キーとパッドは ←→ を押している間)
	int row = -1, dir = 0;
	if (input && !UI::UsingPad() && input->IsMouseDown(0))
		for (int k = 0; k < CraftBoostCount; ++k) {
			if (ui.Hover(CraftMinusButton(k)))
				row = k, dir = -1;
			else if (ui.Hover(CraftPlusButton(k)))
				row = k, dir = 1;
		}
	if (dir == 0 && input) {
		const bool left = input->Down(DIK_LEFT) || input->PadDown(XINPUT_GAMEPAD_DPAD_LEFT | Engine::Input::kPadLsLeft),
		           right =
		               input->Down(DIK_RIGHT) || input->PadDown(XINPUT_GAMEPAD_DPAD_RIGHT | Engine::Input::kPadLsRight);
		if (left != right)
			row = c.boost, dir = right ? 1 : -1;
	}
	// 押し始めは 1 つ。押し続けると kHoldDelay 秒のあとから、だんだん速く (毎秒 kHoldRateMin → kHoldRateMax)
	if (dir == 0) {
		c.holdRow = -1;
		c.holdDir = 0;
	} else if (row != c.holdRow || dir != c.holdDir) {
		c.holdRow = row;
		c.holdDir = dir;
		c.holdTime = 0;
		c.holdCarry = 0;
		c.boost = row;
		if (!nudge(row, dir))
			PlayDevourSound(devourSounds_.hit, .3f, .6f);
		else if (dir > 0)
			PlayDevourSound(devourSounds_.note, .35f, 1.3f + .1f * float(row));
	} else {
		c.holdTime += dt;
		if (c.holdTime > kHoldDelay) {
			const float speed = kHoldRateMin + (kHoldRateMax - kHoldRateMin) *
			                                       std::clamp((c.holdTime - kHoldDelay) / kHoldRamp, 0.f, 1.f);
			c.holdCarry += speed * dt;
			int moved = 0;
			while (c.holdCarry >= 1) {
				c.holdCarry -= 1;
				if (!nudge(row, dir))
					break;
				++moved;
			}
			if (moved > 0 && std::fmod(c.holdTime, .08f) < dt)
				PlayDevourSound(devourSounds_.note, .2f, 1.3f + .1f * float(row));
		}
	}
	// 戻る: 材料選びへ (割り振った cm は全部戻る)
	if (back || UI::PadPressed(XINPUT_GAMEPAD_Y) || ui.MouseClick(kAutoButton)) {
		c.step = 0;
		c.stepAge = 0;
		c.alloc = {};
		c.energy = 0;
		c.holdRow = -1;
		c.warned = false;
		c.noticeAge = 99;
		PlayDevourSound(devourSounds_.pounce, .4f, .7f);
		return;
	}
	// 挑戦: 開いてすぐは受けない (決定・演出を飛ばす押し続けで始まらないように)。cm が残っていれば、1 回目は知らせるだけ
	if (confirm && c.stepAge > .4f) {
		const int left = c.energy - spent;
		if (left > 0 && !(c.warned && c.noticeAge < 2)) {
			notice("まだ " + std::to_string(left) + "cm 残っている！もう一度押すと挑戦");
			c.warned = true;
		} else
			FinishWeaponCraft();
	}
}

namespace {
const std::vector<uint8_t>& CraftPreviewSilhouette(int shape, const WeaponShapeGrid& grid) {
	static std::map<int, std::vector<uint8_t>> sides;
	auto& side = sides[shape];
	if (side.empty()) {
		side.assign(size_t(grid.nz * grid.ny), 0);
		for (int z = 0; z < grid.nz; ++z)
			for (int y = 0; y < grid.ny; ++y)
				for (int x = 0; x < grid.nx; ++x)
					if (grid.fill[size_t((z * grid.ny + y) * grid.nx + x)]) {
						side[size_t(z * grid.ny + y)] = 1;
						break;
					}
	}
	return side;
}
} // namespace

void ChronoSystem::DrawWeaponCraftInventory(UI::Canvas& ui) const {
	using namespace UI::Scale;
	const auto& b = battle_;
	const auto& c = b.craft;
	const int n = int(c.bags.size());
	const CraftGrid grid = CraftGridFor(n);
	const float t = c.age;
	// ---- 左: 集めた物 (cm に変えたあとは薄く) ----
	Plate(ui, {40, 130, 710, 436}, Cream);
	ui.Text(c.step == 0 ? "集めた物" : "集めた物 → cm", 56, 136, 22, Black, Jp);
	for (int i = 0; i < n; ++i) {
		const auto& bag = c.bags[size_t(i)];
		const auto r = CraftCellRect(grid, i);
		const int left = int(bag.items.size()) - c.used[size_t(i)];
		const float pop = Overshoot((t - float(i) * .015f) / .25f);
		if (pop <= 0)
			continue;
		// (変える演出: 升ごとに少しずつ遅れて、絵が縮んで消える。残りの無い升はそのまま)
		const float gone = c.step == 0 || left <= 0 ? 0.f
		                   : c.step == 1            ? std::clamp(ConvertProgress(c.stepAge, i, n) * 1.6f, 0.f, 1.f)
		                                            : 1.f;
		const float shrink = pop * (1 - .7f * gone);
		const UI::Rect art{
		    r.x + r.w * .5f * (1 - shrink) + 4, r.y + r.h * .5f * (1 - shrink) + 4, r.w * shrink - 8, r.h * shrink - 8};
		const bool lit = left > 0 && gone < 1;
		ui.Rounded(r, lit ? White : UI::WithAlpha(Black, .12f), 10);
		const std::string image = ImageOf(bag.id);
		if (!image.empty())
			ui.Photo(image, art, Engine::Vector4{1, 1, 1, lit ? 1 - .65f * gone : .3f});
		// 点 (大きさ) と残りの数 (変えたあとは 0)
		const int value = CraftBagValue(bag, b.unit);
		for (int k = 0; k < value; ++k)
			ui.Dot(r.x + 9 + float(k) * 11, r.y + 9, 4.5f, lit ? Red : UI::WithAlpha(Red, .35f));
		const std::string count = "x" + std::to_string(gone >= 1 ? 0 : left);
		const float cw = ui.Width(count, 18, Num) + 8;
		ui.Fill({r.x + r.w - cw - 2, r.y + r.h - 22, cw, 20}, lit ? Black : UI::WithAlpha(Black, .4f));
		ui.Text(count, r.x + r.w - cw + 2, r.y + r.h - 25, 18, Yellow, Num);
		if (i == c.cursor && c.step == 0) {
			ui.RoundedRing({r.x - 3, r.y - 3, r.w + 6, r.h + 6}, Red, 12);
			ui.RoundedRing({r.x - 1, r.y - 1, r.w + 2, r.h + 2}, Red, 11);
		}
	}
	// 割り振る間: 変えたことが分かるように、升の上に一言
	if (c.step == 2) {
		const std::string text = "材料の 3 つ以外は、全部で " + std::to_string(c.energy) + "cm になった！";
		const float w = ui.Width(text, 22, Jp) + 36;
		ui.Rounded({395 - w * .5f, 520, w, 40}, UI::WithAlpha(Black, .78f), 10);
		ui.Text(text, 395 - w * .5f + 18, 526, 22, Yellow, Jp);
	}
}

// 左下の cm の巻尺 (成長の HUD と同じ巻尺: 黄色の帯・上の黒い線・3 つの高さの目盛り・Anton の数字・赤い読み取りの線)。
// テープは左の端から引き出してあり、出ている長さが「のこりの cm」。変える演出では伸び、割り振ると巻き戻る。
// 演出では、升の物の絵がテープの先へ飛び込む
void ChronoSystem::DrawWeaponCraftEnergy(UI::Canvas& ui) const {
	using namespace UI::Scale;
	const auto& b = battle_;
	const auto& c = b.craft;
	const int n = int(c.bags.size());
	const CraftGrid grid = CraftGridFor(n);
	int spent = 0;
	for (int v : c.alloc)
		spent += v;
	// 演出の間は、飛び込んだ分だけ数え上がる
	float shown = float(c.energy - spent);
	if (c.step == 1) {
		float arrived = 0, total = 0;
		for (int i = 0; i < n; ++i) {
			const auto& bag = c.bags[size_t(i)];
			const float worth = float((int(bag.items.size()) - c.used[size_t(i)]) * CraftBagValue(bag, b.unit));
			total += worth;
			arrived += worth * (ConvertProgress(c.stepAge, i, n) >= 1 ? 1.f : 0.f);
		}
		shown = total > 0 ? float(c.energy) * arrived / total : float(c.energy);
	}
	// ---- 数: 「のこり」と大きい数字・cm・全部の cm (下の端を揃える) ----
	{
		const float x = kTapeLeft + 14, base = 650;
		ui.Text("のこり", x, 590, 18, Black, Jp);
		const std::string number = std::to_string(int(std::lround(shown)));
		ui.Text(number, x, base - 52 * .8f, 52, Black, Num);
		const float unitX = x + ui.Width(number, 52, Num) + 4;
		ui.Text("cm", unitX, base - 26 * .8f, 26, Black, Num);
		if (c.step == 2)
			ui.Text(
			    "/ " + std::to_string(c.energy) + "cm", unitX + ui.Width("cm", 26, Num) + 10, base - 18 * .8f, 18,
			    UI::WithAlpha(Black, .5f), Num);
	}
	// ---- 巻尺 ----
	// 目盛りの間隔: 全部の cm が帯の長さに収まる 1cm の長さ。数字は 90 以上離れる切りのいい間隔で
	const float total = float(std::max(1, c.energy));
	const float pxPerCm = (kTapeRight - kTapeLeft - 24) / total;
	float labelStep = 1;
	for (float step : {1.f, 2.f, 5.f, 10.f, 20.f, 50.f, 100.f, 200.f, 500.f, 1000.f})
		if (step * pxPerCm >= 90) {
			labelStep = step;
			break;
		}
	const float tickStep = labelStep / 10, tip = kTapeLeft + shown * pxPerCm;
	ui.Fill({kTapeLeft, kTapeTop, kTapeRight - kTapeLeft, kTapeHeight}, UI::WithAlpha(Black, .06f));
	ui.Fill({kTapeLeft, kTapeTop, std::max(0.f, tip - kTapeLeft), kTapeHeight}, Yellow);
	ui.Fill({kTapeLeft, kTapeTop, std::max(0.f, tip - kTapeLeft), 2}, Black);
	for (int i = 0;; ++i) {
		const float cm = tickStep * float(i), x = kTapeLeft + cm * pxPerCm;
		if (x > tip)
			break;
		const bool big = i % 10 == 0, mid = i % 5 == 0;
		ui.Fill({x, kTapeTop, big ? 2.6f : 1.4f, kTapeHeight * (big ? .8f : mid ? .55f : .32f)}, Black);
		// (数字は cm のまま: 100 を超えても m にしない。強化に使う単位なので)
		const std::string label = std::to_string(int(std::lround(cm))) + "cm";
		if (big && i > 0 && x + 6 + ui.Width(label, 18, Num) < tip)
			ui.Text(label, x + 5, kTapeTop + kTapeHeight * .32f, 18, Black, Num);
	}
	// 先の金具と、読み取りの赤い線
	if (shown > 0) {
		ui.Fill({tip - 3, kTapeTop - 4, 6, kTapeHeight + 8}, Black);
		ui.Fill({tip - 1.5f, kTapeTop - 10, 3, kTapeHeight + 14}, Red);
	}
	// 物の絵: 升の真ん中から、弧を描いてテープの先へ (cm の多い物ほど大きい)
	if (c.step == 1)
		for (int i = 0; i < n; ++i) {
			const auto& bag = c.bags[size_t(i)];
			if (int(bag.items.size()) - c.used[size_t(i)] <= 0)
				continue;
			const float p = ConvertProgress(c.stepAge, i, n);
			if (p <= 0 || p >= 1)
				continue;
			const auto r = CraftCellRect(grid, i);
			const float e = EaseIn(p), sx = r.x + r.w * .5f, sy = r.y + r.h * .5f, tx = std::max(tip, kTapeLeft + 20),
			            ty = kTapeTop + kTapeHeight * .5f;
			const float x = sx + (tx - sx) * e, y = sy + (ty - sy) * e - 80 * std::sin(3.1415927f * p);
			// (物の絵そのものが、小さくなりながらテープへ飛び込む: 物が cm に変わる)
			const std::string image = ImageOf(bag.id);
			const float size = (30 + 6 * float(CraftBagValue(bag, b.unit))) * (1 - .65f * e);
			if (!image.empty())
				ui.Photo(image, {x - size * .5f, y - size * .5f, size, size});
		}
}

void ChronoSystem::DrawWeaponCraftSelection(UI::Canvas& ui, int filled) const {
	using namespace UI::Scale;
	const auto& b = battle_;
	const auto& c = b.craft;
	const int n = int(c.bags.size());
	// ---- 左下: 材料を選ぶ間は、選んでいる物の性質と操作。決定のあとは、cm の巻尺と割り振りの操作 ----
	Plate(ui, {40, 584, 710, 116}, Cream);
	if (c.step > 0) {
		DrawWeaponCraftEnergy(ui);
		const bool pad = UI::UsingPad();
		const std::string top = c.noticeAge < 2 ? c.notice
		                        : c.step == 1   ? std::string("集めた物を cm に変えています…")
		                                        : std::string("レベルが上がると強くなる");
		ui.Text(top, 330, 590, 17, c.noticeAge < 2 ? UI::WithAlpha(Black, .6f) : Red, Jp);
		// (操作はキーの絵で出す。マウスでは − ＋ のボタンも押せる)
		if (c.step == 1)
			CraftPrompts(ui, {{kKeySkip, "飛ばす"}}, 330, 616, 15);
		else {
			CraftPrompts(ui, {{kKeyBoost, "割り振る", pad ? "" : "− ＋ でも"}, {kKeyRow, "行を選ぶ"}}, 330, 612, 15);
			CraftPrompts(ui, {{kKeyRemove, "材料選びに戻る"}, {kKeyDecide, "挑戦", DecideHow()}}, 330, 644, 15);
		}
		return;
	}
	if (n > 0) {
		const auto& bag = c.bags[size_t(std::clamp(c.cursor, 0, n - 1))];
		const auto traits = FuseTraitsOf(bag.action);
		std::string text;
		for (FuseTrait tr : traits)
			if (tr != FuseTrait::Count)
				text += (text.empty() ? "" : "・") + std::string(FuseTraitName(tr));
		if (text.empty())
			text = "なし (大きさだけ)";
		ui.Text(NameOf(bag.id), 56, 590, 28, Black, Jp);
		ui.Text("性質: " + text, 56 + ui.Width(NameOf(bag.id), 28, Jp) + 18, 600, 20, Black, Jp);
		// (材料にしなければ、1 つで何 cm になるか)
		const std::string worth = "1 つ " + std::to_string(CraftBagValue(bag, b.unit)) + "cm";
		ui.Text(worth, 734 - ui.Width(worth, 18, Jp), 600, 18, UI::WithAlpha(Black, .6f), Jp);
		const std::string where = c.noticeAge < 2 ? c.notice
		                          : filled < CraftParts
		                              ? std::string("→ 「") + CraftPartRole(filled) + "」として混ぜる"
		                              : std::string("材料がそろった！「決定」で残りの物を全部 cm に変える");
		ui.Text(where, 56, 630, 20, c.noticeAge < 2 ? UI::WithAlpha(Black, .6f) : Red, Jp);
	}
	CraftPrompts(
	    ui, {{kKeyAdd, "入れる"}, {kKeyRemove, "1 つ戻す"}, {kKeyAuto, "おまかせ"}, {kKeyDecide, "決定", DecideHow()}},
	    56, 660, 16);
}

void ChronoSystem::DrawWeaponCraftSockets(UI::Canvas& ui, const BattleWeapon& weapon) const {
	using namespace UI::Scale;
	const int filled = weapon.filled;
	// ---- 右: 武器の札 ----
	// (札は形の見本の窓を開けて描く: 窓に実際のスライムが映る)
	{
		const float line = 4, drop = 7;
		FillAround(
		    ui, {kCard.x - line + drop, kCard.y - line + drop, kCard.w + 2 * line, kCard.h + 2 * line}, kPreview,
		    Black);
		FillAround(ui, {kCard.x - line, kCard.y - line, kCard.w + 2 * line, kCard.h + 2 * line}, kPreview, Black);
		FillAround(ui, kCard, kPreview, White);
	}
	ui.Fill({kCard.x, kCard.y, 8, kCard.h}, Red);
	ui.Text(
	    filled > 0 ? weapon.name : std::string("（材料を 3 つ入れてね）"), kCard.x + 18, kCard.y + 10,
	    filled > 0 && ui.Width(weapon.name, 22, Jp) > 430 ? 18.f : 22.f, Black, Jp);
	for (int part = 0; part < CraftParts; ++part) {
		const auto s = CraftSocket(part);
		const bool has = part < filled;
		ui.Rounded(s, has ? White : UI::WithAlpha(Black, .1f), 10);
		ui.RoundedRing(s, part == 0 ? Red : Black, 10);
		if (has) {
			const std::string image = ImageOf(weapon.ids[size_t(part)]);
			if (!image.empty())
				ui.Photo(image, {s.x + 5, s.y + 5, s.w - 10, s.h - 10});
		} else
			ui.Text("?", s.x + s.w * .5f - 8, s.y + 10, 32, UI::WithAlpha(Black, .3f), Num);
		ui.Text(CraftPartRole(part), s.x + 4, s.y + s.h + 2, 14, Black, Jp);
		if (part + 1 < CraftParts)
			ui.Text("+", s.x + s.w + 2, s.y + 18, 20, Black, Num);
	}
}

void ChronoSystem::DrawWeaponCraftPreview(UI::Canvas& ui, const BattleWeapon& weapon) {
	using namespace UI::Scale;
	const int filled = weapon.filled;
	// 形の見本: 実際のスライムが今の材料の形になって、この窓に映る (TickCraftPreview・CraftPreviewCamera)。窓は枠と名前だけ描く
	ui.RoundedRing(kPreview, Black, 6);
	ui.Fill({kPreview.x, kPreview.y, 76, 22}, Black);
	ui.Text("変形の形", kPreview.x + 6, kPreview.y + 2, 15, White, Jp);
	if (filled <= 0)
		ui.Text("材料を入れると変形", kPreview.x + 8, kPreview.y + kPreview.h - 24, 14, White, Jp);
	else if (!UI::UsingPad())
		ui.Text("ドラッグで回す", kPreview.x + kPreview.w - 104, kPreview.y + kPreview.h - 22, 14, White, Jp);
	// (確認用: --craft-preview-silhouette なら、前の影絵の見本も重ねる)
	static const bool silhouette = wcsstr(GetCommandLineW(), L"--craft-preview-silhouette") != nullptr;
	const int shape = filled > 0 && silhouette ? BuildWeaponShape(weapon) : 0;
	if (const auto* g = WeaponShapeOf(shape)) {
		const auto& side = CraftPreviewSilhouette(shape, *g);
		const float cell = std::min((kPreview.w - 16) / float(g->nz), (kPreview.h - 28) / float(g->ny)),
		            ox = kPreview.x + (kPreview.w - cell * float(g->nz)) * .5f, oy = kPreview.y + kPreview.h - 8;
		for (int z = 0; z < g->nz; ++z)
			for (int y = 0; y < g->ny; ++y)
				if (side[size_t(z * g->ny + y)])
					ui.Fill(
					    {ox + float(z) * cell, oy - float(y + 1) * cell, cell + .5f, cell + .5f},
					    Engine::Vector4{.25f, .55f, .85f, 1});
		// (F4) 材料の物が体の中のどこに浮かぶか: その所に物の絵を重ねる
		// (本体の物が隠れないよう、本体を最後に重ねる)
		for (int i = std::min(g->anchors, filled); i-- > 0;) {
			const std::string image = ImageOf(weapon.ids[size_t(i)]);
			if (image.empty())
				continue;
			const float size = std::clamp(g->anchorFit[size_t(i)] * 2 / g->cell * cell, 18.f, 52.f),
			            px = ox + (g->anchor[size_t(i)].z - g->lo.z) / g->cell * cell,
			            py = oy - (g->anchor[size_t(i)].y - g->lo.y) / g->cell * cell;
			ui.Photo(image, {px - size * .5f, py - size * .5f, size, size});
		}
	}
}

void ChronoSystem::DrawWeaponCraftTraits(UI::Canvas& ui, const BattleWeapon& weapon) const {
	using namespace UI::Scale;
	const int filled = weapon.filled;
	// 性質名と、レベルが2以上の場合の倍率を表示する。
	float x = kCard.x + 16, y = kCard.y + 140;
	ui.Text("性質", x, y, 17, Black, Jp);
	y += 26;
	bool any = false;
	for (int tr = 0; tr < FuseTraitCount; ++tr) {
		const int level = weapon.lv[size_t(tr)];
		if (level <= 0)
			continue;
		any = true;
		const std::string label =
		    std::string(FuseTraitName(FuseTrait(tr))) + (level > 1 ? " x" + std::to_string(level) : "");
		const float w = ui.Width(label, 15, Jp) + 14;
		const float right = y < kPreview.y + kPreview.h ? kPreview.x - 8 : kCard.x + kCard.w - 14;
		if (x + w > right) {
			x = kCard.x + 16;
			y += 30;
		}
		ui.Rounded({x, y, w, 25}, TraitColor(tr), 7);
		ui.Text(label, x + 7, y + 2, 15, White, Jp);
		x += w + 6;
	}
	if (!any)
		ui.Text(filled > 0 ? "性質なし" : "材料を入れると並ぶ", kCard.x + 16, y, 15, UI::WithAlpha(Black, .5f), Jp);
	// どう動くか (性質から作る説明)。見本の窓の左の幅で、言葉の切れ目で行を分ける (強化の行の上まで)
	if (filled > 0) {
		const auto words = FuseWeaponDescriptionPhrases(weapon.lv);
		const float width = kPreview.x - 8 - (kCard.x + 16), size = 15, step = 20, bottom = kPreview.y + kPreview.h;
		std::vector<std::string> lines(1);
		for (size_t i = 0; i < words.size(); ++i) {
			const std::string w = words[i] + (i + 1 < words.size() ? "、" : "");
			if (!lines.back().empty() && ui.Width(lines.back() + w, size, Jp) > width)
				lines.emplace_back();
			lines.back() += w;
		}
		float ly = y + 36;
		for (const auto& l : lines) {
			if (ly + step > bottom)
				break;
			ui.Text(l, kCard.x + 16, ly, size, Black, Jp);
			ly += step;
		}
	}
}

void ChronoSystem::DrawWeaponCraftBoosts(UI::Canvas& ui, const BattleWeapon& weapon) const {
	using namespace UI::Scale;
	const auto& c = battle_.craft;
	const bool open = c.step == 2;
	int spent = 0;
	for (int v : c.alloc)
		spent += v;
	// 強化 (弾数・威力・連射): − レベル (次のレベルまでの貯め) 今の値 ＋。決定するまでは押せない
	for (int k = 0; k < CraftBoostCount; ++k) {
		const auto row = CraftBoostRow(k);
		const int points = weapon.points[size_t(k)], cap = weapon.caps[size_t(k)];
		const int level = CraftLevelOf(points, cap);
		const bool full = level >= CraftLevels, active = open && k == c.boost;
		ui.Rounded(row, active ? UI::WithAlpha(Red, .16f) : UI::WithAlpha(Black, .06f), 8);
		if (active)
			ui.RoundedRing(row, Red, 8);
		const Engine::Vector4 ink = open ? Black : UI::WithAlpha(Black, .4f);
		ui.Text(CraftBoostName(k), row.x + 8, row.y + 8, 19, ink, Jp);
		// − と ＋ (押せないときは薄く)
		// (記号は文字ではなく線で描く: 小さくならないように)
		auto button = [&](UI::Rect r, bool plus, bool can) {
			const bool down = open && c.holdRow == k && c.holdDir == (plus ? 1 : -1);
			ui.Rounded(r, can ? (down ? Red : Black) : UI::WithAlpha(Black, .15f), 7);
			const Engine::Vector4 mark = can ? Yellow : UI::WithAlpha(White, .8f);
			const float cx = r.x + r.w * .5f, cy = r.y + r.h * .5f, half = 8, thick = 3;
			ui.Fill({cx - half, cy - thick * .5f, half * 2, thick}, mark);
			if (plus)
				ui.Fill({cx - thick * .5f, cy - half, thick, half * 2}, mark);
		};
		button(CraftMinusButton(k), false, open && points > 0);
		button(CraftPlusButton(k), true, open && !full && spent < c.energy);
		// レベル (上がった瞬間は大きく光る)
		const float flash = std::clamp(1 - c.levelFlash[size_t(k)] / .45f, 0.f, 1.f);
		const std::string lv = full ? "MAX" : "Lv" + std::to_string(level);
		ui.Text(lv, row.x + 92, row.y + 6 - 3 * flash, 22 + 6 * flash, full ? Red : flash > 0 ? Red : ink, Num);
		// 次のレベルまでの貯め (バー) と「あと何」
		const UI::Rect bar{row.x + 150, row.y + 10, 110, 10};
		const int from = CraftLevelNeed(level, cap), to = CraftLevelNeed(level + 1, cap);
		const float fill = full ? 1.f : float(points - from) / float(std::max(1, to - from));
		const Engine::Vector4 color = k == 0   ? Engine::Vector4{.24f, .55f, .86f, 1}
		                              : k == 1 ? Engine::Vector4{.94f, .47f, .16f, 1}
		                                       : Engine::Vector4{.35f, .71f, .31f, 1};
		ui.Fill(bar, UI::WithAlpha(Black, .18f));
		ui.Fill({bar.x, bar.y, bar.w * std::clamp(fill, 0.f, 1.f), bar.h}, open ? color : UI::WithAlpha(color, .4f));
		// (レベルの区切りの目盛り)
		for (int s = 1; s < CraftLevels; ++s)
			ui.Fill(
			    {bar.x + bar.w * float(s) / float(CraftLevels) - .5f, bar.y + bar.h + 2, 1, 3},
			    UI::WithAlpha(Black, .25f));
		ui.Fill({bar.x, bar.y + bar.h + 2, bar.w * float(level) / float(CraftLevels), 3}, color);
		ui.Text(
		    full ? std::string("最大") : "次の Lv まで " + std::to_string(to - points) + "cm", bar.x, row.y + 24, 12,
		    UI::WithAlpha(Black, open ? .65f : .35f), Jp);
		// 今の値
		char value[48];
		const char* unit = "";
		if (k == 0) {
			// (撃ち方の数に足した、1 回で撃つ数)
			snprintf(value, sizeof(value), "%d", FuseShotCount(FusePatternOf(weapon.lv), points, cap));
			unit = "発";
		} else if (k == 1) {
			snprintf(value, sizeof(value), "x%.1f", CraftPower(points, cap));
		} else {
			const float iv = CraftInterval(points, weapon.lv[size_t(FuseTrait::Heavy)], cap) *
			                 FusePatternInterval(FusePatternOf(weapon.lv));
			snprintf(value, sizeof(value), "%.1f", 1 / iv);
			unit = "回/秒";
		}
		ui.Text(value, row.x + 272, row.y + 3, 24, ink, Num);
		ui.Text(unit, row.x + 274 + ui.Width(value, 24, Num), row.y + 12, 14, ink, Jp);
	}
}

void ChronoSystem::DrawWeaponCraft(GameContext& ctx) {
	using namespace UI::Scale;
	UI::Canvas ui(ctx.renderer, ctx.viewportSize.x, ctx.viewportSize.y);
	const auto& c = battle_.craft;
	FillAround(ui, {0, 0, 1280, 720}, kPreview, UI::WithAlpha(Yellow, .95f));
	ui.Big("変形武器をつくろう", 40, 10, 64, Black, JpBig, JpBigBase);
	ui.Text(
	    c.step == 0 ? "① 混ぜる物を 3 つ選んで「決定」。性質が全部まざる。残りの物は全部 cm になる (大きい物ほど多い)"
	                : "② 集めた cm を 弾数・威力・連射 に割り振ろう。レベルが上がると強くなる (戻って選び直せる)",
	    44, 90, 19, Black, Jp);
	DrawWeaponCraftInventory(ui);
	const BattleWeapon weapon = CraftedWeapon();
	DrawWeaponCraftSockets(ui, weapon);
	DrawWeaponCraftPreview(ui, weapon);
	DrawWeaponCraftTraits(ui, weapon);
	DrawWeaponCraftBoosts(ui, weapon);
	// (左下は最後に描く: 光の玉が札の上を飛ぶように)
	DrawWeaponCraftSelection(ui, weapon.filled);
	// ---- 右下: 材料を選ぶ間は おまかせ・決定、割り振る間は 戻る・挑戦 (演出の間は出さない) ----
	if (c.step == 1)
		return;
	DrawWeaponCraftButtons(ui, weapon);
	// 初めての説明 (升の数などの文字も含めて、一番上に重ねる)
	{
		UI::Coach::OnTop top(ctx.renderer);
		DrawCraftCoach(ui);
	}
}

void ChronoSystem::DrawWeaponCraftButtons(UI::Canvas& ui, const BattleWeapon& weapon) const {
	using namespace UI::Scale;
	const auto& c = battle_.craft;
	const float t = c.age;
	const bool pad = UI::UsingPad();
	// ボタンの左にキーの絵、残りの幅の真ん中に名前
	auto label = [&](UI::Rect r, const UI::Scale::InputKey& key, const std::string& text, float size,
	                 Engine::Vector4 ink, float alpha) {
		const float chip = 34, kx = r.x + 12, right = KeyChip(ui, key, kx, r.y + (r.h - chip) * .5f, chip, pad, alpha);
		const float w = ui.Width(text, size, Jp), tx = right + std::max(10.f, (r.x + r.w - right - w) * .5f);
		ui.Text(text, tx, r.y + (r.h - size) * .5f - 3, size, ink, Jp);
	};
	Plate(ui, kAutoButton, Cream);
	label(kAutoButton, c.step == 0 ? kKeyAuto : kKeyRemove, c.step == 0 ? "おまかせ" : "戻る", 24, Black, 1);
	const float pulse = .5f + .5f * std::sin(t * 5);
	const bool ready = c.step == 2 || weapon.filled >= CraftParts;
	// (材料がそろうまでは、薄い札に薄い文字)
	Plate(ui, kGoButton, ready ? Red : Cream, 3, ready ? 5 + 2 * pulse : 3);
	label(
	    kGoButton, kKeyDecide, c.step == 0 ? "決定！" : "これで挑戦！", 26, ready ? White : UI::WithAlpha(Black, .3f),
	    ready ? 1.f : .35f);
}

// 初めての材料選びと割り振りの説明: 説明する所へ窓を縮め、ページを替えると窓が次の所へ動く
void ChronoSystem::DrawCraftCoach(UI::Canvas& ui) const {
	namespace S = UI::Scale;
	namespace C = UI::Coach;
	const auto& k = coach_;
	if (k.hint != HintCraft && k.hint != HintBoost)
		return;
	const bool pad = UI::UsingPad();
	auto text = [](const char* key) -> const std::string& {
		return Data::Text("ui_text.json", std::string("tutorial.") + key);
	};
	const bool craft = k.hint == HintCraft;
	// ページごとの窓
	auto focus = [&](int page) -> UI::Rect {
		if (craft) {
			switch (page) {
			case 0:
				return {40, 130, 710, 436};
			case 1:
				return {kCard.x + 8, kCard.y + 42, kPreview.x - kCard.x - 16, 236};
			case 2:
				return C::Grow(CraftSocket(0), 8);
			default:
				return {40, 584, 1200, 116};
			}
		}
		return page == 0 ? UI::Rect{40, 584, 710, 116}
		                 : C::Grow(
		                       UI::Rect{
		                           CraftBoostRow(0).x, CraftBoostRow(0).y, CraftBoostRow(0).w,
		                           CraftBoostRow(2).y + CraftBoostRow(2).h - CraftBoostRow(0).y},
		                       6);
	};
	C::Card card;
	card.head = text(craft ? "craftHead" : "boostHead");
	card.page = k.page;
	card.count = craft ? kCraftCoachPages : kBoostCoachPages;
	card.next = text(k.page + 1 < card.count ? "next" : "close");
	if (craft) {
		switch (k.page) {
		case 0:
			card.body = text("craft1");
			card.subs = {text("craft1Sub")};
			break;
		case 1: {
			card.body = text("craft2");
			// 例の 3 つの物の絵と、それぞれの性質 (collection.json の能力から引く)
			for (const char* id : kCraftExample) {
				const int index = Collection::IndexOf(id);
				if (index < 0)
					continue;
				const auto& entry = Collection::Entries()[size_t(index)];
				std::string traits;
				for (FuseTrait tr : FuseTraitsOf(BattleActionOf(entry.action, entry.battle)))
					if (tr != FuseTrait::Count)
						traits += (traits.empty() ? "" : "・") + std::string(FuseTraitName(tr));
				card.icons.push_back({Collection::ImagePath(entry), traits});
			}
			card.iconJoin = "＋";
			card.foot = {"→ " + text("craft2Sub"), text("craft2Sub2")};
			break;
		}
		case 2:
			card.body = text("craft3");
			card.subs = {text("craft3Sub")};
			break;
		default:
			card.body = text("craft4");
			card.subs = {text("craft4Sub")};
			card.keys = {
			    {kKeyAdd, text("craftAdd")},
			    {kKeyRemove, text("craftRemove")},
			    {kKeyAuto, text("craftAuto")},
			    {kKeyDecide, text("craftDecide"), DecideHow()}};
			break;
		}
	} else if (k.page == 0) {
		card.body = text("boost1");
		card.subs = {text("boost1Sub")};
	} else {
		card.body = text("boost2");
		card.subs = {text("boost2Sub")};
		card.keys = {
		    {kKeyBoost, text("boostAdd")},
		    {kKeyRow, text("boostRow")},
		    {kKeyRemove, text("boostBack")},
		    {kKeyDecide, text("boostGo"), DecideHow()}};
	}
	C::Page page;
	page.focused = true;
	page.to = focus(k.page);
	page.from = k.page == 0 ? C::Screen : focus(k.page - 1);
	page.age = k.age;
	page.total = k.total;
	page.first = k.page == 0;
	C::Present(ui, card, page, pad);
}

} // namespace Game
