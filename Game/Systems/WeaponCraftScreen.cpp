// WeaponCraftScreen.cpp
// 武器づくりの画面の操作と描画。
#include "WeaponCraftShared.h"

namespace Game {

namespace {
// cm を使い切ったか: のこりが 0 か、どの強化も最大でこれ以上入らない
bool CraftBoostsSpent(const CraftState& c, const BattleWeapon& weapon) {
	int spent = 0;
	bool room = false;
	for (int k = 0; k < CraftBoostCount; ++k) {
		spent += c.alloc[size_t(k)];
		room = room || !CraftBoostFull(c.alloc[size_t(k)], weapon.caps[size_t(k)]);
	}
	return spent >= c.energy || !room;
}
} // namespace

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
	// 確認用 (--motif-stage-stats): このステージで集めた物だけで、3 つの組み合わせ (順番あり・同じ物も可) を全部当てはめて
	// tests/out/motifs/stage_combos.tsv に書き、終わる (物の名前 3 つ・姿・それぞれの枠・点数)
	{
		static bool written = false;
		if (!written && c.age > .5f && HasArg(L"--motif-stage-stats")) {
			written = true;
			std::filesystem::create_directories("tests/out/motifs");
			std::ofstream out("tests/out/motifs/stage_combos.tsv", std::ios::binary);
			const auto& motifs = Motifs();
			std::vector<MotifItem> items;
			std::vector<std::string> names, ids;
			for (const auto& bag : c.bags) {
				const ItemProfile* p = ItemProfileOf(bag.id);
				if (!p)
					continue;
				items.push_back(PrepareMotifItem(motifs, *p, FuseTraitsOf(bag.action, bag.big)));
				names.push_back(NameOf(bag.id));
				ids.push_back(bag.id);
				out << "#item\t" << NameOf(bag.id) << '\t' << bag.id << '\t' << int(p->shape) << '\n';
			}
			const size_t n = items.size();
			for (size_t a = 0; a < n; ++a)
				for (size_t b2 = 0; b2 < n; ++b2)
					for (size_t d = 0; d < n; ++d) {
						uint32_t seed = 0;
						for (const std::string* id : {&ids[a], &ids[b2], &ids[d]})
							for (char ch : *id)
								seed = seed * 31 + uint8_t(ch);
						const MotifChoice mc =
						    ChooseMotif(motifs, {&items[a], &items[b2], &items[d]}, MotifHash(seed, 7));
						out << names[a] << '\t' << names[b2] << '\t' << names[d] << '\t'
						    << (mc.motif >= 0 ? motifs[size_t(mc.motif)].name : std::string("-"));
						for (int k = 0; k < 3; ++k)
							out << '\t'
							    << (mc.motif >= 0 && mc.slotOf[size_t(k)] >= 0
							            ? motifs[size_t(mc.motif)].slots[size_t(mc.slotOf[size_t(k)])].name
							            : std::string("-"));
						out << '\t' << mc.score << '\n';
					}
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
		const bool boost = coach_.hint == HintBoost;
		// 強化の説明を閉じたら、割り振り終わるまで目を誘導する (説明を閉じた押し続けで挑戦が始まらないよう、段階の秒も戻す)
		if (TickCoach(dt, boost ? kBoostCoachPages : kCraftCoachPages, pressed) && boost) {
			c.guide = 1;
			c.guideAge = 0;
			c.stepAge = 0;
		}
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
	// (デバッグ実験室では F1 でも決まる。F1 で開いた押しそのままでは決めない)
	const bool confirm = UI::Pressed(DIK_SPACE) || PadBothShoulders() || ui.MouseClick(kGoButton) ||
	                     (LabActive() && c.age > .3f && UI::Pressed(DIK_F1));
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
		// 性質でさがす: 見出しの右の印をクリックすると、その性質を持つ物だけを光らせる (もう一度で戻す)。
		// Tab・パッドの X で、性質を順に切り替える (最後の次は全部)。切り替えたら、光った最初の物へ升を移す
		{
			const auto traits = CraftFilterTraits(c);
			int want = c.traitFilter;
			for (int i = 0; i < int(traits.size()); ++i)
				if (ui.MouseClick(CraftFilterChip(i)))
					want = want == traits[size_t(i)] ? -1 : traits[size_t(i)];
			if ((UI::Pressed(DIK_TAB) || UI::PadPressed(XINPUT_GAMEPAD_X)) && !traits.empty()) {
				const auto at = std::find(traits.begin(), traits.end(), c.traitFilter);
				want = at == traits.end() ? traits.front() : at + 1 == traits.end() ? -1 : *(at + 1);
			}
			if (want != c.traitFilter) {
				c.traitFilter = want;
				for (int i = 0; i < n && want >= 0; ++i)
					if (CraftBagHasTrait(c.bags[size_t(i)], want)) {
						c.cursor = i;
						break;
					}
				PlayDevourSound(devourSounds_.note, .35f, want < 0 ? .9f : 1.25f);
			}
		}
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
			if ((dx || dy) && c.traitFilter < 0)
				c.cursor = std::clamp(c.cursor + dx + dy * grid.cols, 0, n - 1);
			else if (dx || dy) {
				// 性質でさがしている間は、光っている物から光っている物へ飛ぶ。
				// ←→ は並びの前後の次の物、↑↓ はその向きの行で一番近い物 (行の近さ → 列の近さ)。無ければ動かない
				auto lit = [&](int i) { return CraftBagHasTrait(c.bags[size_t(i)], c.traitFilter); };
				int to = -1;
				if (dx) {
					for (int i = c.cursor + dx; i >= 0 && i < n && to < 0; i += dx)
						if (lit(i))
							to = i;
				} else {
					const int row = c.cursor / grid.cols, col = c.cursor % grid.cols;
					int best = INT_MAX;
					for (int i = 0; i < n; ++i) {
						const int r = i / grid.cols, cc = i % grid.cols;
						if ((r - row) * dy <= 0 || !lit(i))
							continue;
						const int score = std::abs(r - row) * 100 + std::abs(cc - col);
						if (score < best)
							best = score, to = i;
					}
				}
				if (to >= 0)
					c.cursor = to;
			}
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
			if (c.picks.empty() || (int(c.picks.size()) < CraftParts && left > 0 && !LabActive()))
				notice("先に材料を 3 つ選んでね");
			else if (LabActive()) {
				// (デバッグ実験室: cm に変える演出と強化の割り振りは飛ばす。強化は全体のレベルで決まる)
				PlayDevourSound(devourSounds_.rankUp, .55f, .9f);
				FinishWeaponCraft();
			} else {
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
	// 札の性質を 1 つずつ見る (X・Tab): その性質の説明を出し、その性質から来た句だけを濃く残す (最後の次は無し)
	if (UI::Pressed(DIK_TAB) || UI::PadPressed(XINPUT_GAMEPAD_X)) {
		std::vector<int> have;
		for (int tr = 0; tr < FuseTraitCount; ++tr)
			if (weapon.lv[size_t(tr)] > 0)
				have.push_back(tr);
		const auto at = std::find(have.begin(), have.end(), c.cardTrait);
		c.cardTrait = have.empty() ? -1 : at == have.end() ? have.front() : at + 1 == have.end() ? -1 : *(at + 1);
		PlayDevourSound(devourSounds_.note, .3f, c.cardTrait < 0 ? .9f : 1.2f);
	}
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
	// 目の誘導: 使い切ったら (どの行にもこれ以上入らないときも)「これで挑戦」だけを照らす。− で戻したら、また割り振りを照らす
	if (c.guide > 0) {
		const int want = CraftBoostsSpent(c, weapon) ? 2 : 1;
		if (want != c.guide) {
			c.guide = want;
			c.guideAge = 0;
			if (want == 2)
				PlayDevourSound(devourSounds_.rankUp, .45f, 1.5f);
		}
		c.guideAge += dt;
	}
	// 戻る: 材料選びへ (割り振った cm は全部戻る)
	if (back || UI::PadPressed(XINPUT_GAMEPAD_Y) || ui.MouseClick(kAutoButton)) {
		c.step = 0;
		c.stepAge = 0;
		c.alloc = {};
		c.cardTrait = -1;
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

const std::vector<ChronoSystem::CraftFit>& ChronoSystem::CraftFits() const {
	const auto& c = battle_.craft;
	const BattleWeapon weapon = CraftedWeapon();
	std::string key = std::to_string(c.bags.size());
	for (int i = 0; i < weapon.filled; ++i)
		key += "|" + weapon.ids[size_t(i)];
	if (key == craftFitKey_ && craftFit_.size() == c.bags.size())
		return craftFit_;
	craftFitKey_ = key;
	craftFit_.assign(c.bags.size(), {});
	if (weapon.filled >= CraftParts)
		return craftFit_;
	for (size_t i = 0; i < c.bags.size(); ++i) {
		BattleWeapon next = weapon;
		next.ids[size_t(weapon.filled)] = c.bags[i].id;
		next.actions[size_t(weapon.filled)] = c.bags[i].action;
		next.big[size_t(weapon.filled)] = c.bags[i].big;
		next.filled = weapon.filled + 1;
		const MotifChoice mc = WeaponMotif(next);
		craftFit_[i] = {mc.motif, mc.motif >= 0 ? mc.slotOf[size_t(weapon.filled)] : -1};
	}
	return craftFit_;
}

// zoomOnly: 選んでいる升を大きく描き直すだけ (呼ぶ側が OnTop の中で呼ぶ: レンダラーは文字を全部の絵の後に描くので、
// 普通に重ねると、下になったまわりの升の数の文字が透けて見える)
void ChronoSystem::DrawWeaponCraftInventory(UI::Canvas& ui, bool zoomOnly) const {
	using namespace UI::Scale;
	const auto& b = battle_;
	const auto& c = b.craft;
	const int n = int(c.bags.size());
	const CraftGrid grid = CraftGridFor(n);
	const float t = c.age;
	// ---- 左: 集めた物 (cm に変えたあとは薄く) ----
	if (!zoomOnly)
		Plate(ui, {40, 130, 710, 436}, Cream);
	// (目の誘導の間は、この枠に やること を大きく書く: DrawCraftGuide)
	if (c.step == 2 && c.guide > 0)
		return;
	if (!zoomOnly)
		ui.Text(c.step == 0 ? "集めた物" : "集めた物 → cm", 56, 136, 22, Black, Jp);
	// 性質でさがす: 集めた物にある性質の印を並べる。光らせている性質 (と、マウスを乗せた性質) は濃く、ほかは薄く
	const int filter = c.step == 0 ? c.traitFilter : -1;
	if (c.step == 0 && !zoomOnly) {
		const auto traits = CraftFilterTraits(c);
		ui.Text("性質でさがす", kFilterX - 104, kFilterY + 3, 16, UI::WithAlpha(Black, .6f), Jp);
		for (int i = 0; i < int(traits.size()); ++i) {
			const auto r = CraftFilterChip(i);
			const int tr = traits[size_t(i)];
			const bool on = filter == tr, hover = !UI::UsingPad() && ui.Hover(r);
			TraitBadge(ui, tr, r, filter < 0 || on || hover ? 1.f : .35f);
			if (on || hover)
				ui.RoundedRing(UI::Coach::Grow(r, 2), on ? Black : UI::WithAlpha(Black, .5f), 7);
		}
	}
	// 升 1 つを r に描く (選んでいる升は最後に大きく描き直すので、ここでは飛ばす)
	const int zoom = c.step == 0 && n > 0 && grid.cell < 80 ? std::clamp(c.cursor, 0, n - 1) : -1;
	auto drawCell = [&](int i, UI::Rect r) {
		const auto& bag = c.bags[size_t(i)];
		const int left = int(bag.items.size()) - c.used[size_t(i)];
		const float pop = Overshoot((t - float(i) * .015f) / .25f);
		if (pop <= 0)
			return;
		// (変える演出: 升ごとに少しずつ遅れて、絵が縮んで消える。残りの無い升はそのまま)
		const float gone = c.step == 0 || left <= 0 ? 0.f
		                   : c.step == 1            ? std::clamp(ConvertProgress(c.stepAge, i, n) * 1.6f, 0.f, 1.f)
		                                            : 1.f;
		const float shrink = pop * (1 - .7f * gone);
		const UI::Rect art{
		    r.x + r.w * .5f * (1 - shrink) + 2, r.y + r.h * .5f * (1 - shrink) + 2, r.w * shrink - 4, r.h * shrink - 4};
		// (印・点・数の大きさは升に合わせる: 小さな升で大きな印をのせると、絵がほとんど隠れる)
		const float mark = std::clamp(r.w * .27f, 12.f, 17.f), dot = mark * .26f;
		const bool lit = left > 0 && gone < 1;
		ui.Rounded(r, lit ? White : UI::WithAlpha(Black, .12f), 10);
		const std::string image = ImageOf(bag.id);
		if (!image.empty())
			ui.Photo(image, art, Engine::Vector4{1, 1, 1, lit ? 1 - .65f * gone : .3f});
		// 点 (大きさ) と残りの数 (変えたあとは 0)
		const int value = CraftBagValue(bag, b.unit);
		for (int k = 0; k < value; ++k)
			ui.Dot(r.x + dot + 4 + float(k) * dot * 2.4f, r.y + dot + 4, dot, lit ? Red : UI::WithAlpha(Red, .35f));
		// (残りの数は右下の小さな札。1 つしか無い物も「x1」と出す)
		const std::string count = "x" + std::to_string(gone >= 1 ? 0 : left);
		const float countSize = mark, cw = ui.Width(count, countSize, Num) + 6, ch = mark + 1;
		ui.Fill({r.x + r.w - cw - 1, r.y + r.h - ch - 1, cw, ch}, lit ? Black : UI::WithAlpha(Black, .4f));
		ui.TextMid(count, r.x + r.w - cw + 2, r.y + r.h - 1 - ch * .5f, countSize, Yellow, Num);
		// 性質の印 (右上に縦に。1 文字の色の四角): どの物にどの性質があるか、升を見るだけで分かるように
		// (左上は大きさの点、右下は残りの数なので、空いている右上に置く)
		if (c.step == 0) {
			// (下の数の札にかからない所まで。入りきらない性質は升を選ぶと下の説明に出る)
			float my = r.y + 2;
			for (FuseTrait tr : FuseTraitsOf(bag.action, bag.big))
				if (tr != FuseTrait::Count && my + mark <= r.y + r.h - mark - 2) {
					TraitBadge(ui, int(tr), {r.x + r.w - mark - 2, my, mark, mark});
					my += mark + 1;
				}
		}
		// 性質でさがしている間: その性質を持つ物は性質の色の縁、持たない物は薄くする
		if (filter >= 0) {
			if (CraftBagHasTrait(bag, filter)) {
				ui.RoundedRing({r.x - 2, r.y - 2, r.w + 4, r.h + 4}, TraitColor(filter), 11);
				ui.RoundedRing({r.x - 1, r.y - 1, r.w + 2, r.h + 2}, TraitColor(filter), 10);
				ui.RoundedRing(r, TraitColor(filter), 10);
			} else
				ui.Rounded(r, UI::WithAlpha(Cream, .78f), 10);
		}
		if (i == c.cursor && c.step == 0) {
			// (性質でさがしている間は、光った物の性質の色の縁と見分けられるよう、選んでいる升は黒い太い縁にする。
			// 縁は升の間のすき間 (3px) の中に収める)
			const Engine::Vector4 ring = filter >= 0 ? Black : Red;
			for (float g = filter >= 0 ? 0.f : 1.f; g <= 3; g += filter >= 0 ? 1.f : 2.f)
				ui.RoundedRing({r.x - g, r.y - g, r.w + 2 * g, r.h + 2 * g}, ring, 10 + g);
		}
	};
	// 選んでいる升: 物が多くて升が小さいときは、まわりの升にかぶせて大きく描く (絵と性質の印を見やすく)。
	// 枠 (左の板) からはみ出さないよう寄せる
	if (zoomOnly) {
		if (zoom < 0)
			return;
		const auto r = CraftCellRect(grid, zoom);
		const float size = std::max(84.f, r.w * 1.6f);
		const float x = std::clamp(r.x + r.w * .5f - size * .5f, 48.f, 742.f - size),
		            y = std::clamp(r.y + r.h * .5f - size * .5f, 170.f, 560.f - size);
		ui.Rounded({x + 3, y + 5, size, size}, UI::WithAlpha(Black, .25f), 12);
		drawCell(zoom, {x, y, size, size});
		return;
	}
	for (int i = 0; i < n; ++i)
		if (i != zoom)
			drawCell(i, CraftCellRect(grid, i));
	// 割り振る間: 変えたことが分かるように、升の上に一言 (目の誘導の間は、誘導の札と重なるので出さない)

	if (c.step == 2 && c.guide == 0) {
		const std::string text = "材料の 3 つ以外は、全部で " + std::to_string(c.energy) + "cm になった！";
		const float w = ui.Width(text, 22, Jp) + 36;
		ui.Rounded({395 - w * .5f, 520, w, 40}, UI::WithAlpha(Black, .78f), 10);
		ui.TextMid(text, 395 - w * .5f + 18, 540, 22, Yellow, Jp);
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
		ui.Text(top, 330, 587, 17, c.noticeAge < 2 ? UI::WithAlpha(Black, .6f) : Red, Jp);
		// (操作はキーの絵で出す。マウスでは − ＋ のボタンも押せる)
		if (c.step == 1)
			CraftPrompts(ui, {{kKeySkip, "飛ばす"}}, 330, 616, 15);
		else {
			// (2 行の操作は、下の巻尺 (kTapeTop) にかからないよう詰めて置く: キーの絵の高さは 14 x 1.55)
			CraftPrompts(
			    ui,
			    {{kKeyBoost, "割り振る", pad ? "" : "− ＋ でも"}, {kKeyRow, "行を選ぶ"}, {kKeyFilter, "性質を見る"}},
			    330, 607, 14);
			CraftPrompts(ui, {{kKeyRemove, "材料選びに戻る"}, {kKeyDecide, "挑戦", DecideHow()}}, 330, 634, 14);
		}
		return;
	}
	// 1 行目: 物の名前・1 つの cm・どこに入るか (右寄せ)。2〜3 行目: 性質ごとに、印・名前・その性質 1 つで何が起きるか。
	// 「性質でさがす」の印にマウスを乗せている間は、その性質の説明と、持っている物の数を出す
	int hoverTrait = -1, holders = 0;
	if (!UI::UsingPad()) {
		const auto list = CraftFilterTraits(c);
		for (int i = 0; i < int(list.size()); ++i)
			if (ui.Hover(CraftFilterChip(i)))
				hoverTrait = list[size_t(i)];
	}
	auto traitLine = [&](int tr, float y) {
		TraitBadge(ui, tr, {56, y + 1, 22, 22});
		const std::string name = FuseTraitName(FuseTrait(tr));
		ui.TextMid(name, 86, y + 12, 18, TraitInk(tr), Jp);
		// (長い説明は板 (右端 734) からはみ出さないよう小さくする)
		const std::string effect = FuseTraitEffect(FuseTrait(tr));
		const float ex = 86 + ui.Width(name, 18, Jp) + 12, room = 734 - ex, full = ui.Width(effect, 17, Jp);
		const float es = full <= room ? 17.f : (std::max)(11.f, 17.f * room / full);
		ui.TextMid(effect, ex, y + 12, es, Black, Jp);
	};
	if (hoverTrait >= 0) {
		for (const auto& bag : c.bags)
			holders += CraftBagHasTrait(bag, hoverTrait) ? 1 : 0;
		ui.Text("性質でさがす", 56, 590, 24, Black, Jp);
		const std::string count = std::to_string(holders) + " 種類の物が持っている (クリックで光らせる)";
		ui.Text(count, 734 - ui.Width(count, 15, Jp), 597, 15, UI::WithAlpha(Black, .6f), Jp);
		traitLine(hoverTrait, 624);
	} else if (n > 0) {
		const auto& bag = c.bags[size_t(std::clamp(c.cursor, 0, n - 1))];
		const std::string name = NameOf(bag.id);
		ui.Text(name, 56, 588, 24, Black, Jp);
		// (材料にしなければ、1 つで何 cm になるか)
		const std::string worth = "1 つ " + std::to_string(CraftBagValue(bag, b.unit)) + "cm";
		const float nameEnd = 56 + ui.Width(name, 24, Jp) + 10;
		ui.Text(worth, nameEnd, 597, 15, UI::WithAlpha(Black, .55f), Jp);
		// (入れたら姿のどの枠になるか: 今の材料にこの物を足して当てはめる。姿が変わるなら、変わった後の姿で書く)
		std::string into = std::string("→ 「") + CraftPartRole(filled) + "」として混ぜる";
		if (filled < CraftParts && c.noticeAge >= 2) {
			BattleWeapon next = CraftedWeapon();
			next.ids[size_t(filled)] = bag.id;
			next.actions[size_t(filled)] = bag.action;
			next.big[size_t(filled)] = bag.big;
			next.filled = filled + 1;
			const MotifChoice mc = WeaponMotif(next);
			const int slot = mc.slotOf[size_t(filled)];
			if (mc.motif >= 0 && slot >= 0)
				into = "→ " + Motifs()[size_t(mc.motif)].name + "の「" +
				       Motifs()[size_t(mc.motif)].slots[size_t(slot)].name + "」になる";
			else if (mc.motif >= 0)
				into = "→ 形には使わない (性質だけ混ざる)";
		}
		// (性質でさがしている間は、どの性質でさがしているかと、持っている物の数)
		int finders = 0;
		if (c.traitFilter >= 0)
			for (const auto& other : c.bags)
				finders += CraftBagHasTrait(other, c.traitFilter) ? 1 : 0;
		const std::string where = c.noticeAge < 2      ? c.notice
		                          : c.traitFilter >= 0 ? std::string("「") + FuseTraitName(FuseTrait(c.traitFilter)) +
		                                                     "」でさがし中 (" + std::to_string(finders) + " 種類)"
		                          : filled < CraftParts
		                              ? into
		                              : std::string("材料がそろった！「決定」で残りの物を全部 cm に変える");
		const float room = 734 - (nameEnd + ui.Width(worth, 15, Jp) + 16);
		const float whereSize = ui.Width(where, 16, Jp) <= room ? 16.f : 13.f;
		ui.Text(
		    where, 734 - ui.Width(where, whereSize, Jp), 596 + (16 - whereSize) * .5f, whereSize,
		    c.noticeAge < 2 ? UI::WithAlpha(Black, .6f) : Red, Jp);
		float y = 618;
		for (FuseTrait tr : FuseTraitsOf(bag.action, bag.big))
			if (tr != FuseTrait::Count) {
				traitLine(int(tr), y);
				y += 26;
			}
		if (y == 618)
			ui.Text(
			    "性質なし: 混ぜても大きさだけ。cm にすると強化に使える", 56, 620, 17, UI::WithAlpha(Black, .6f), Jp);
	}
	CraftPrompts(
	    ui,
	    {{kKeyAdd, "入れる"},
	     {kKeyRemove, "1 つ戻す"},
	     {kKeyAuto, "おまかせ"},
	     {kKeyFilter, "性質でさがす"},
	     {kKeyDecide, "決定", DecideHow()}},
	    56, 672, 14);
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
	// 姿の型紙の枠の名前: 入れた物はその物が入った枠 (翼・胴…)、空いた所はまだ埋まっていない枠 (「?」付き)
	const MotifChoice motifChoice = WeaponMotif(weapon);
	std::array<std::string, CraftParts> slotLabel{};
	if (motifChoice.motif >= 0) {
		const auto& m = Motifs()[size_t(motifChoice.motif)];
		std::vector<bool> used(m.slots.size(), false);
		for (int part = 0; part < filled; ++part)
			if (const int sl = motifChoice.slotOf[size_t(part)]; sl >= 0) {
				slotLabel[size_t(part)] = m.slots[size_t(sl)].name;
				used[size_t(sl)] = true;
			}
		size_t open = 0;
		for (int part = filled; part < CraftParts; ++part) {
			while (open < m.slots.size() && used[open])
				++open;
			if (open < m.slots.size())
				slotLabel[size_t(part)] = m.slots[open++].name + "?";
		}
	}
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
			ui.TextIn("?", s, 32, UI::WithAlpha(Black, .3f), Num);
		// (下の名前: 姿の型紙に当てはまれば、姿の中での枠の名前 (入れた物は赤・まだ空いた枠は薄く「?」付き)。
		//  本体は「本体・胴」のように両方。当てはまらなければ 本体・材料)
		const std::string& slot = slotLabel[size_t(part)];
		if (slot.empty())
			ui.Text(CraftPartRole(part), s.x + 4, s.y + s.h + 2, 14, Black, Jp);
		else {
			const std::string label = part == 0 ? std::string(CraftPartRole(0)) + "・" + slot : slot;
			ui.Text(label, s.x + 4, s.y + s.h + 2, 14, has ? Red : UI::WithAlpha(Black, .45f), Jp);
		}

		if (part + 1 < CraftParts)
			ui.TextMid("+", s.x + s.w + 2, s.y + s.h * .5f, 20, Black, Num);
	}
}

void ChronoSystem::DrawWeaponCraftPreview(UI::Canvas& ui, const BattleWeapon& weapon) {
	using namespace UI::Scale;
	const int filled = weapon.filled;
	// 形の見本: 実際のスライムが今の材料の形になって、この窓に映る (TickCraftPreview・CraftPreviewCamera)。窓は枠と名前だけ描く
	ui.RoundedRing(kPreview, Black, 6);
	ui.Fill({kPreview.x, kPreview.y, 76, 22}, Black);
	ui.TextMid("変形の形", kPreview.x + 6, kPreview.y + 11, 15, White, Jp);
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
	// 性質名と、レベルが2以上の場合の倍率を表示する。マウスを乗せた性質は、下の説明でその性質の句だけを濃く残す
	float x = kCard.x + 16, y = kCard.y + 140;
	ui.Text("性質", x, y, 17, Black, Jp);
	ui.Text("(色が説明の色)", x + 42, y + 3, 13, UI::WithAlpha(Black, .45f), Jp);
	y += 26;
	bool any = false;
	int hover = -1;
	std::vector<std::pair<int, UI::Rect>> chips;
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
		const UI::Rect chip{x, y, w, 25};
		if (!UI::UsingPad() && ui.Hover(chip))
			hover = tr;
		chips.push_back({tr, chip});
		ui.Rounded(chip, TraitColor(tr), 7);
		ui.TextMid(label, x + 7, y + 12.5f, 15, TraitChipInk(tr), Jp);
		x += w + 6;
	}
	// マウスを乗せていなければ、X・Tab で選んだ性質 (割り振りの間)。選んでいる印は黒い縁で囲む
	if (hover < 0 && battle_.craft.step == 2 && battle_.craft.cardTrait >= 0 &&
	    weapon.lv[size_t(battle_.craft.cardTrait)] > 0)
		hover = battle_.craft.cardTrait;
	for (const auto& [tr, chip] : chips)
		if (tr == hover)
			ui.RoundedRing(UI::Coach::Grow(chip, 2), Black, 8);
	if (!any)
		ui.Text(filled > 0 ? "性質なし" : "材料を入れると並ぶ", kCard.x + 16, y, 15, UI::WithAlpha(Black, .5f), Jp);
	// どう動くか (性質から作る説明)。句ごとに、その句を生んだ性質の色で書く (撃ち方・体の特徴は黒)。
	// 見本の窓の左の幅で、句の切れ目で行を分ける (強化の行の上まで)
	if (filled > 0) {
		const float left = kCard.x + 16, width = kPreview.x - 8 - left, size = 15, step = 20,
		            bottom = kPreview.y + kPreview.h;
		float ly = y + 36, lx = left;
		// 文を流し込む: 今の行に入らなければ次の行へ。1 行に入りきらない長い文は、1 文字ずつ足してはみ出す前で行を替える
		// (見本の窓にかからないよう、どの文も width の中に収める。下端を越える行は描かない)
		auto flow = [&](const std::string& text, const Engine::Vector4& ink) {
			const float whole = ui.Width(text, size, Jp);
			if (lx + whole <= left + width) {
				if (ly + step <= bottom)
					ui.Text(text, lx, ly, size, ink, Jp);
				lx += whole;
				return;
			}
			if (lx > left && whole <= width) {
				lx = left;
				ly += step;
				if (ly + step <= bottom)
					ui.Text(text, lx, ly, size, ink, Jp);
				lx += whole;
				return;
			}
			std::string line;
			for (size_t at = 0; at < text.size();) {
				const unsigned char lead = (unsigned char)text[at];
				const size_t len = lead < 0x80 ? 1 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3 : 4;
				const std::string ch = text.substr(at, len);
				if (lx + ui.Width(line + ch, size, Jp) > left + width && (!line.empty() || lx > left)) {
					if (!line.empty() && ly + step <= bottom)
						ui.Text(line, lx, ly, size, ink, Jp);
					line.clear();
					lx = left;
					ly += step;
				}
				line += ch;
				at += len;
			}
			if (ly + step <= bottom)
				ui.Text(line, lx, ly, size, ink, Jp);
			lx += ui.Width(line, size, Jp);
		};
		// 性質の印に乗せている間: 1 行目に、その性質 1 つで何が起きるか
		if (hover >= 0) {
			const std::string head = std::string(FuseTraitName(FuseTrait(hover))) + ": ";
			ui.Text(head, lx, ly, size, TraitInk(hover), Jp);
			lx += ui.Width(head, size, Jp);
			flow(FuseTraitEffect(FuseTrait(hover)), Black);
			lx = left;
			ly += step + 6;
		}
		auto phrases = FuseWeaponDescription(weapon.lv);
		// 完全版の特別仕様: 撃ち方の説明の代わりに出す (消防車は弾を撃たないので、ほかの説明も出さない)
		// (長い 1 つの言葉は折り返せないので、短く区切る)
		// (飛行機・ロケット・海賊船・新幹線・魔法使いは撃ち方の説明 (先頭) を入れ替え、性質の説明は残す。
		//  消防車・ドラゴンは弾を撃たないので、ほかの説明も出さない。ロボットの腕はパンチを足す)
		auto replaceHead = [&](std::vector<FusePhrase> head) {
			if (!phrases.empty())
				phrases.erase(phrases.begin());
			phrases.insert(phrases.begin(), head.begin(), head.end());
		};
		switch (weapon.special) {
		case KitPlane:
			replaceHead(
			    {{"【特別仕様】いつも空を飛ぶ"},
			     {"Space で上昇"},
			     {"Shift で下降"},
			     {"速く動いて"},
			     {"正面へ拡散弾を撃つ"}});
			break;
		case KitFireTruck:
			phrases = {{"【特別仕様】押し続けると放水して"}, {"水の当たった積み木を"}, {"次々に壊す"}};
			break;
		case KitDragon:
			phrases = {{"【特別仕様】押し続けると口から炎を吹いて"}, {"前の積み木を燃やして壊す"}};
			break;
		case KitRocket:
			replaceHead({{"【特別仕様】大きなロケット弾を 1 発"}, {"速くまっすぐ飛んで"}, {"大きく爆発する"}});
			break;
		case KitPirate:
			replaceHead({{"【特別仕様】大砲の玉を横に並べて撃ち"}, {"落ちた所で爆発する"}});
			break;
		case KitTrain:
			replaceHead({{"【特別仕様】車両のように連なった弾が"}, {"まっすぐ走り"}, {"当たると次々に跳び移る"}});
			break;
		case KitWizard:
			replaceHead({{"【特別仕様】光の弾が"}, {"近くの積み木を追いかける"}});
			break;
		default:
			break;
		}
		if (weapon.punch > 0)
			phrases.insert(
			    phrases.begin(),
			    {weapon.punch >= 1 ? "【特別仕様】歩くロボット。撃つたびに強いパンチ" : "腕でパンチ (少し)"});
		for (size_t i = 0; i < phrases.size(); ++i) {
			const auto& p = phrases[i];
			const std::string w = p.text + (i + 1 < phrases.size() ? "、" : "");
			if (ly + step > bottom)
				break;
			const int tr = p.trait == FuseTrait::Count ? -1 : int(p.trait);
			Engine::Vector4 ink = tr >= 0 ? TraitInk(tr) : Black;
			if (hover >= 0 && tr != hover)
				ink = UI::WithAlpha(Black, .22f);
			flow(w, ink);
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
	// 強化 (弾数・大きさ・連射): − レベル (次のレベルまでの貯め) 今の値 ＋。決定するまでは押せない
	for (int k = 0; k < CraftBoostCount; ++k) {
		const auto row = CraftBoostRow(k);
		const int points = weapon.points[size_t(k)], cap = weapon.caps[size_t(k)];
		const int level = CraftLevelOf(points, cap);
		const bool full = level >= CraftLevels, active = open && k == c.boost;
		ui.Rounded(row, active ? UI::WithAlpha(Red, .16f) : UI::WithAlpha(Black, .06f), 8);
		if (active)
			ui.RoundedRing(row, Red, 8);
		const Engine::Vector4 ink = open ? Black : UI::WithAlpha(Black, .4f);
		// (名前・Lv・今の値は、行の上下の真ん中にそろえる)
		ui.TextMid(CraftBoostName(k), row.x + 8, row.y + row.h * .5f, 19, ink, Jp);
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
		ui.TextMid(lv, row.x + 92, row.y + row.h * .5f, 22 + 6 * flash, full ? Red : flash > 0 ? Red : ink, Num);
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
			snprintf(value, sizeof(value), "%d", FuseShotCount(weapon.lv, points, cap, weapon.special));

			unit = "発";
		} else if (k == 1) {
			// (弾の大きさの倍率と、1 回で巻き込める積み木の数)
			snprintf(value, sizeof(value), "x%.1f", CraftSize(points, cap, weapon.special));
			unit = CraftSizeTouch(points, cap, weapon.special) > 1 ? "まとめて" : "";
		} else {
			const float iv = CraftInterval(points, weapon.lv[size_t(FuseTrait::Heavy)], cap, weapon.special) *
			                 FusePatternInterval(FusePatternOf(weapon.lv)) * FuseIntervalScale(weapon.lv);

			snprintf(value, sizeof(value), "%.2f", 1 / iv);
			unit = "回/秒";
		}
		ui.TextMid(value, row.x + 272, row.y + row.h * .5f, 24, ink, Num);
		ui.TextMid(unit, row.x + 274 + ui.Width(value, 24, Num), row.y + row.h * .5f + 4, 14, ink, Jp);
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
	                : "② 集めた cm を 弾数・大きさ・連射 に割り振ろう。レベルが上がると強くなる (戻って選び直せる)",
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
	// 初めての説明 (升の数などの文字も含めて、一番上に重ねる)。選んでいる升の拡大は、その下の一番上
	{
		UI::Coach::OnTop top(ctx.renderer);
		DrawWeaponCraftInventory(ui, true);
		DrawCraftGuide(ui);
		DrawCraftCoach(ui);
	}
}

namespace {
// holes の外を暗くする (窓を何個でも開けられる Dim)。窓の縁で画面を升に切り、窓の外の升を横につなげて塗る
void DimAround(UI::Canvas& ui, const std::vector<UI::Rect>& holes, float alpha) {
	if (alpha <= 0)
		return;
	std::vector<float> xs{-400, 1680}, ys{-400, 1120};
	for (const auto& h : holes) {
		xs.insert(xs.end(), {h.x, h.x + h.w});
		ys.insert(ys.end(), {h.y, h.y + h.h});
	}
	std::sort(xs.begin(), xs.end());
	xs.erase(std::unique(xs.begin(), xs.end()), xs.end());
	std::sort(ys.begin(), ys.end());
	ys.erase(std::unique(ys.begin(), ys.end()), ys.end());
	const Engine::Vector4 color{0, 0, 0, alpha};
	for (size_t j = 0; j + 1 < ys.size(); ++j) {
		const float cy = (ys[j] + ys[j + 1]) * .5f;
		size_t run = SIZE_MAX;
		for (size_t i = 0; i + 1 < xs.size(); ++i) {
			const float cx = (xs[i] + xs[i + 1]) * .5f;
			bool inside = false;
			for (const auto& h : holes)
				inside = inside || (cx > h.x && cx < h.x + h.w && cy > h.y && cy < h.y + h.h);
			if (!inside && run == SIZE_MAX)
				run = i;
			if ((inside || i + 2 == xs.size()) && run != SIZE_MAX) {
				const float right = inside ? xs[i] : xs[i + 1];
				ui.Fill({xs[run], ys[j], right - xs[run], ys[j + 1] - ys[j]}, color);
				run = SIZE_MAX;
			}
		}
	}
}
} // namespace

// 強化の説明のあとの目の誘導 (触れる)。ほかの UI の上に札を重ねないよう、やることは左の大きい枠 (誘導の間は
// 集めた物の升を出さない) に大きく書き、照らす所には番号の丸だけを付ける。
//   割り振る間: ① のこりの cm (巻尺) ・② 強化の行 (巻尺)・③ 見本の窓 (赤い縁) を明るく残す
//   使い切ったら: 「これで挑戦」のボタンだけを明るく残す
void ChronoSystem::DrawCraftGuide(UI::Canvas& ui) const {
	namespace S = UI::Scale;
	namespace C = UI::Coach;
	const auto& c = battle_.craft;
	if (c.guide <= 0 || c.step != 2 || coach_.hint != 0)
		return;
	auto text = [](const char* key) -> const std::string& {
		return Data::Text("ui_text.json", std::string("tutorial.") + key);
	};
	const float t = c.guideAge, fade = S::Clamp01(t / .3f), wave = std::sin(c.age * 6);
	// 番号の丸 (赤に白の数字、黒い縁)
	auto badge = [&](float x, float y, int number, float r) {
		ui.Dot(x, y, r + 2.5f, S::Black);
		ui.Dot(x, y, r, S::Red);
		const std::string n = std::to_string(number);
		const float size = r * 1.35f;
		// (Anton の数字は、渡した y の下 .21〜.77 に描かれるので、その真ん中を丸の中心に合わせる)
		ui.TextMid(n, x - ui.Width(n, size, S::Num) * .5f, y, size, S::White, S::Num);
	};
	const UI::Rect board{40, 130, 710, 436}, energy = C::Grow({40, 584, 710, 116}, 2);
	const UI::Rect boosts{
	    CraftBoostRow(0).x - 6, CraftBoostRow(0).y + 1, CraftBoostRow(0).w + 12,
	    CraftBoostRow(2).y + CraftBoostRow(2).h - CraftBoostRow(0).y + 5};
	// (強化の行の巻尺の上の帯は、見本の窓の下の縁にちょうど付く。見本の窓は巻尺ではなく赤い縁で照らす)
	std::vector<UI::Rect> holes, tapes;
	if (c.guide == 1) {
		holes = {energy, boosts, kPreview};
		tapes = {energy, boosts};
	} else
		holes = tapes = {C::Grow(kGoButton, 8)};
	DimAround(ui, holes, .5f * fade);
	for (size_t i = 0; i < tapes.size(); ++i)
		C::TapeFrame(ui, tapes[i], (t - .12f * float(i)) / C::TapeTime, c.age);
	// 左の大きい枠: やること
	S::Plate(ui, board, S::Cream);
	if (c.guide == 1) {
		const float red = .5f + .5f * wave;
		for (int i = 0; i < 3; ++i)
			ui.RoundedRing(C::Grow(kPreview, -float(i)), UI::WithAlpha(S::Red, fade * (.7f + .3f * red)), 6);
		int spent = 0;
		for (int v : c.alloc)
			spent += v;
		const float x = board.x + 36;
		C::Rich(ui, text("guideTitle1"), x, board.y + 22, 54);
		C::Rich(ui, text("guideTitle2"), x, board.y + 90, 54);
		// あと ○○cm (大きい数字)
		{
			const float base = board.y + 268;
			const std::string left = text("guideLeft"), number = std::to_string(std::max(0, c.energy - spent));
			ui.Text(left, x, base - 36, 30, S::Black, S::Jp);
			const float nx = x + ui.Width(left, 30, S::Jp) + 12;
			ui.Text(number, nx, base - 100 * .8f, 100, S::Red, S::Num);
			ui.Text("cm", nx + ui.Width(number, 100, S::Num) + 6, base - 44 * .8f, 44, S::Red, S::Num);
		}
		// 番号と説明
		const char* keys[] = {"guideCm", "guideBoost", "guidePreview"};
		for (int i = 0; i < 3; ++i) {
			const float y = board.y + 300 + float(i) * 44;
			badge(x + 14, y + 16, i + 1, 14);
			C::Rich(ui, text(keys[i]), x + 40, y, 24);
		}
		// 照らす所の番号 (のこりの cm は枠の右上、強化の行は左の縁、見本の窓は右上の内側)
		if (t > .15f) {
			const float r = 15 + 1.5f * wave;
			badge(energy.x + energy.w - 26, energy.y + 24, 1, r);
			badge(boosts.x - 14, boosts.y + boosts.h * .5f, 2, r);
			badge(kPreview.x + kPreview.w - 22, kPreview.y + 22, 3, r);
		}
	} else {
		const float x = board.x + 36;
		C::Rich(ui, text("guideGo1"), x, board.y + 80, 64);
		C::Rich(ui, text("guideGo2"), x, board.y + 170, 54);
		C::Rich(ui, text("guideGoSub"), x, board.y + 260, 24, UI::WithAlpha(S::Black, .65f));
		CraftPrompts(ui, {{kKeyDecide, text("boostGo"), DecideHow()}}, x, board.y + 320, 24);
		// 「これで挑戦」の上 (札の下の空き) から下を指す
		const float cx = kGoButton.x + kGoButton.w * .5f;
		if (t > .15f)
			C::Pointer(ui, cx, 624 + 3 * (.5f + .5f * wave), 0, 1, 10);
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
		ui.TextMid(text, tx, r.y + r.h * .5f, size, ink, Jp);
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
