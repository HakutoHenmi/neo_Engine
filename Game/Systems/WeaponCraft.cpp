// WeaponCraft.cpp
// 変形武器づくり (ChronoSystem の一部。規則は Chrono/WeaponCraftRules.h)。
//  - 準備フェーズが終わると、チャレンジの始まりの前に「作る画面」を開く。集めた物を全部並べ、3 つを混ぜて武器を 1 本作る
//    (3 つの物の性質 (追尾・貫通・重い・爆発…) が全部まざった弾を撃つ。枠が埋まったあとに入れた物は、選んでいる強化 (弾数・威力・連射) の点になる)
//  - 材料を 3 つ選んで「決定」すると、残りの物は全部 cm (大きさ) になる (演出)。その cm を弾数・威力・連射に − ＋ で割り振り、
//    レベル (Lv0〜10) が上がると強くなる。「戻る」で材料選びへ戻ると、割り振りは全部戻る
//  - 武器の形: 材料 3 つの物のモデル (ローポリ) を細かい箱に分けて、本体・前の部品・左右の部品として組み合わせる。
//    スライムの体 (流体の粒子) は撃つ間この形に変形する。材料が 1 つでも違えば、並べる順が違っても違う形になる
//  - 回数の制限はない。押している間、連射の間隔ごとに撃つ。撃ち方 (扇・連なり・全方位・衛星・大砲・降り注ぎ・槍・置き罠・挟み撃ち) は
//    性質の組み合わせで決まり (FusePatternOf)、性質でスライムの体も変わる (速さ・体当たり・狙いの補正・歩いた跡の塗り)
// 操作 (作る画面): 材料: クリック / Enter / A で入れる・右クリック / Backspace / B で 1 つ戻す・R / Y でおまかせ・Space / LB＋RB の同時押しで決定。
//   割り振り: − ＋ / ←→ で 1 つずつ (長押しで速く)・1〜3 / ↑↓ で行・右クリック / B で戻る・Space / LB＋RB の同時押しで挑戦 (パッドの START はポーズ)
#include "WeaponCraftShared.h"
#include <random>

namespace Game {

// ---- 作る画面 ----
namespace {
// 見本の撃ち方: 見本の窓に収まるよう、弾の動き (速さ・届く距離・重力。どれも戦闘の大きさの基準 unit に比べた量) を
// この倍率に縮める。見える大きさ (体の半径に対する倍率)・まっすぐ飛ぶ弾の速さの上限 (体の半径/秒)・弾が残る秒の上限
constexpr float kDemoScale = .1f, kDemoLook = .7f, kDemoSpeed = 2.5f, kDemoLife = 3;
// 撃つ時計: 長押しの撃ち方は kDemoPeriod 秒ごとに kDemoHold 秒撃ち続ける。連打の撃ち方は kDemoTapPeriod 秒ごとに 1 回
constexpr float kDemoPeriod = 2.6f, kDemoHold = 1.f, kDemoTapPeriod = 1.4f;
// 確認用 (--craft-shape-dump): 武器の形を横・正面・上から見た影絵にして tests/out/craft-shape.ppm に書く
void DumpCraftShape(int shape) {
	if (const auto* g = WeaponShapeOf(shape)) {
		std::filesystem::create_directories("tests/out");
		const int px = 5, W = (g->nz + g->nx + g->nx + 4) * px, H = std::max(g->ny, g->nz) * px + 2 * px;
		std::vector<uint8_t> img(size_t(W * H * 3), 255);
		auto dot = [&](int x, int y, uint8_t shade) {
			for (int a = 0; a < px; ++a)
				for (int k = 0; k < px; ++k) {
					const int X = x * px + a, Y = y * px + k;
					if (X < 0 || Y < 0 || X >= W || Y >= H)
						continue;
					uint8_t* q = &img[size_t((Y * W + X) * 3)];
					q[0] = std::min(q[0], shade);
					q[1] = std::min(q[1], uint8_t(shade / 2 + 60));
					q[2] = std::min(q[2], uint8_t(shade / 3 + 40));
				}
		};
		for (int z = 0; z < g->nz; ++z)
			for (int y = 0; y < g->ny; ++y)
				for (int x = 0; x < g->nx; ++x)
					if (g->fill[size_t((z * g->ny + y) * g->nx + x)]) {
						dot(z, g->ny - 1 - y, uint8_t(60 + 150 * x / std::max(1, g->nx)));
						dot(g->nz + 1 + x, g->ny - 1 - y, uint8_t(60 + 150 * z / std::max(1, g->nz)));
						dot(g->nz + g->nx + 3 + x, g->nz - 1 - z, uint8_t(60 + 150 * y / std::max(1, g->ny)));
					}
		std::ofstream out("tests/out/craft-shape.ppm", std::ios::binary);
		out << "P6" << '\n' << W << " " << H << '\n' << "255" << '\n';
		out.write(reinterpret_cast<const char*>(img.data()), std::streamsize(img.size()));
	}
}
} // namespace

void ChronoSystem::OpenWeaponCraft() {
	auto& b = battle_;
	auto& c = b.craft;
	c = {};
	c.traitPop.fill(99);
	for (const auto& bag : b.startBag)
		if (!bag.items.empty()) {
			c.bags.push_back(bag);
			auto& copy = c.bags.back();
			std::stable_sort(copy.items.begin(), copy.items.end(), [](const BattleItem& x, const BattleItem& y) {
				return x.radius > y.radius;
			});
		}
	// (多く集めた物を前に)
	std::stable_sort(c.bags.begin(), c.bags.end(), [](const BattleBag& x, const BattleBag& y) {
		return x.items.size() > y.items.size();
	});
	c.used.assign(c.bags.size(), 0);
	// 大きい物だけが 2 つ目の性質を持つ (材料 1 つの cm で決める)
	for (auto& bag : c.bags)
		bag.big = FuseBigItem(CraftBagValue(bag, b.unit));
	// 確認用 (--craft-census): 袋ごとの数と 1 つの点、全部の点を tests/out/craft-census-<ステージ>.txt に書く
	if (HasArg(L"--craft-census")) {
		std::filesystem::create_directories("tests/out");
		std::ofstream out("tests/out/craft-census-" + CurrentDevourStage().id + ".txt");
		int items = 0, points = 0;
		for (const auto& bag : c.bags) {
			const int value = CraftBagValue(bag, b.unit);
			items += int(bag.items.size());
			points += value * int(bag.items.size());
			out << bag.id << ' ' << bag.items.size() << ' ' << value << '\n';
		}
		out << "kinds=" << c.bags.size() << " items=" << items << " points=" << points << " unit=" << b.unit << '\n';
	}
	b.phase = BattleStep::Craft;
	CraftScreenOpen() = true;
	// 確認用: 自動で遊ぶときは、おまかせで埋めて --craft-hold= 秒だけ見せてから決める (無ければすぐ決める)。
	// --craft-items=id,id,id で材料の 3 つを決め、--craft-boost=弾数,威力,連射 で強化の点を足せる
	if (HasArg(L"--devour-battle-auto") || b.matrix.active || b.impactCheck) {
		AutoWeaponCraft(true);
		c.hold = ArgFloat(L"--craft-hold=", 0);
		if (c.hold <= 0)
			FinishWeaponCraft();
	}
}

// 入れた材料から武器を作る (形はまだ作らない)
BattleWeapon ChronoSystem::CraftedWeapon() const {
	const auto& b = battle_;
	const auto& c = b.craft;
	BattleWeapon w;
	for (const auto& pick : c.picks) {
		if (pick.bag < 0 || pick.bag >= int(c.bags.size()) || w.filled >= CraftParts)
			continue;
		const auto& bag = c.bags[size_t(pick.bag)];
		const size_t i = size_t(w.filled++);
		w.ids[i] = bag.id;
		w.actions[i] = bag.action;
		w.big[i] = bag.big;
		w.items[i] = bag.items.front();
	}
	// 強化の点 = 割り振った cm
	w.points = c.alloc;
	// 確認用: --fuse-traits=番号,番号,番号 で、物に関係なく性質 (FuseTrait の順の番号) だけの武器にする。強化は --craft-boost の分だけ
	const wchar_t* forcedTraits = wcsstr(GetCommandLineW(), L"--fuse-traits=");
	if (forcedTraits)
		w.points = {};
	// 確認用: --craft-boost=弾数,威力,連射 の点を足す
	if (const wchar_t* at = wcsstr(GetCommandLineW(), L"--craft-boost=")) {
		at += 14;
		for (int k = 0; k < CraftBoostCount && *at; ++k) {
			w.points[size_t(k)] += _wtoi(at);
			while (*at && *at != L',' && *at != L' ')
				++at;
			if (*at == L',')
				++at;
		}
	}
	w.caps = CurrentDevourStage().craftMax;
	w.lv = FuseLevelsOf(w.actions, w.filled, w.big);
	// 組み立てキット: 部品が 2 つで main、3 つ (完全版) でさらに extra の性質が 1 つ上がる
	int kitMask = 0;
	const int kit = Chrono::CraftKitOf(w.ids.data(), w.filled, kitMask);
	const int kitParts = kit >= 0 ? Chrono::CraftKitCount(kitMask) : 0;
	if (kitParts >= 2)
		++w.lv[size_t(Chrono::CraftKits[size_t(kit)].main)];
	if (kitParts >= 3) {
		++w.lv[size_t(Chrono::CraftKits[size_t(kit)].extra)];
		w.special = kit + 1;
	}
	if (forcedTraits) {
		w.lv = {};
		w.special = 0;
		for (const wchar_t* at = forcedTraits + 14; *at >= L'0' && *at <= L'9';) {
			++w.lv[size_t(std::clamp(_wtoi(at), 0, FuseTraitCount - 1))];
			while (*at >= L'0' && *at <= L'9')
				++at;
			if (*at == L',')
				++at;
		}
	}
	// ロボットの腕: 1 つだけでも少しパンチが付き、3 つそろうと強いパンチ
	if (kit + 1 == KitRobot && (kitMask & 2))
		w.punch = kitParts >= 3 ? 1.f : .5f;
	// 名前: 姿の型紙に当てはまれば「{翼}の飛行機」のような姿の名前。当てはまらなければ性質の言葉 + 本体の名前
	if (w.filled > 0) {
		w.name = WeaponMotifName(w, WeaponMotif(w));
		if (w.name.empty())
			w.name = FuseWeaponName(w.lv, NameOf(w.ids[0]));
		// (組み立てキットを 3 つそろえたら、キットの名前だけ:「飛行機」)
		if (kitParts >= 3)
			w.name = Chrono::CraftKits[size_t(kit)].name;
	}

	return w;
}

// cm の量: 材料にしなかった残りの物の点の合計 (1 点 = 1cm)
int ChronoSystem::CraftEnergy() const {
	const auto& c = battle_.craft;
	int energy = 0;
	for (size_t i = 0; i < c.bags.size(); ++i)
		energy += (int(c.bags[i].items.size()) - c.used[i]) * CraftBagValue(c.bags[i], battle_.unit);
	return energy;
}

// おまかせ: 多く集めた物を本体にして、性質の違う物を 2 つ混ぜる。boosts なら (自動で遊ぶ確認用) 残りを cm にして 3 つの強化へ均等に配る
void ChronoSystem::AutoWeaponCraft(bool boosts) {
	auto& c = battle_.craft;
	const std::vector<CraftPick> previous = c.picks;
	c.picks.clear();
	std::fill(c.used.begin(), c.used.end(), 0);
	c.alloc = {};
	const int n = int(c.bags.size());
	if (n == 0)
		return;
	auto take = [&](int bag, int boost) {
		if (bag < 0 || bag >= n || c.used[size_t(bag)] >= int(c.bags[size_t(bag)].items.size()))
			return false;
		++c.used[size_t(bag)];
		c.picks.push_back({bag, boost});
		return true;
	};
	// 確認用: --craft-items=id,id,id
	if (const wchar_t* at = wcsstr(GetCommandLineW(), L"--craft-items=")) {
		at += 14;
		std::string list;
		while (*at && *at != L' ' && *at != L'"')
			list += char(*at++);
		size_t from = 0;
		while (from <= list.size()) {
			const size_t comma = list.find(',', from);
			const std::string id = list.substr(from, comma == std::string::npos ? std::string::npos : comma - from);
			for (int i = 0; i < n; ++i)
				if (c.bags[size_t(i)].id == id) {
					take(i, -1);
					break;
				}
			if (comma == std::string::npos)
				break;
			from = comma + 1;
		}
	} else {
		// 性質を持つ物を、技が重ならないように 3 つ選ぶ。自動で遊ぶとき (boosts) は多く集めた順に決まった物を、
		// 画面の「おまかせ」は押すたびに違う組み合わせを選ぶ (前と同じになったら選び直す)
		std::vector<int> lineup(c.bags.size());
		for (int i = 0; i < n; ++i)
			lineup[size_t(i)] = i;
		static std::mt19937 rng{std::random_device{}()};
		auto same = [&] {
			if (previous.size() != c.picks.size())
				return false;
			for (size_t i = 0; i < previous.size(); ++i)
				if (previous[i].bag != c.picks[i].bag)
					return false;
			return true;
		};
		for (int attempt = 0; attempt < 8; ++attempt) {
			c.picks.clear();
			std::fill(c.used.begin(), c.used.end(), 0);
			if (!boosts)
				std::shuffle(lineup.begin(), lineup.end(), rng);
			std::vector<BattleAction> seen;
			for (int i : lineup) {
				if (int(c.picks.size()) >= CraftParts)
					break;
				const auto traits = FuseTraitsOf(c.bags[size_t(i)].action, c.bags[size_t(i)].big);
				const bool plain = traits[0] == FuseTrait::Count;
				if ((plain && !c.picks.empty()) ||
				    std::find(seen.begin(), seen.end(), c.bags[size_t(i)].action) != seen.end())
					continue;
				seen.push_back(c.bags[size_t(i)].action);
				take(i, -1);
			}
			for (int i : lineup)
				if (int(c.picks.size()) < CraftParts)
					take(i, -1);
			if (boosts || !same())
				break;
		}
	}
	if (!boosts)
		return;
	const CraftCaps caps = CurrentDevourStage().craftMax;
	c.energy = CraftEnergy();
	c.step = 2;
	for (int k = 0; k < CraftBoostCount; ++k)
		c.alloc[size_t(k)] = std::min(caps[size_t(k)], c.energy / CraftBoostCount);
}

// 決める: 武器と形を作り、始まりの演出へ (入れなかった残りは強化に回さない: 強化は自分で入れた分だけ)
void ChronoSystem::FinishWeaponCraft() {
	auto& b = battle_;
	auto& c = b.craft;
	// 本体が空なら、一番多く集めた物を入れる
	bool hasBase = false;
	for (const auto& p : c.picks)
		if (p.boost < 0)
			hasBase = true;
	if (!hasBase)
		for (int bag = 0; bag < int(c.bags.size()); ++bag)
			if (c.used[size_t(bag)] < int(c.bags[size_t(bag)].items.size())) {
				++c.used[size_t(bag)];
				c.picks.insert(c.picks.begin(), {bag, -1});
				break;
			}
	// 見本の撃ち方を片付ける (弾・光の輪。武器は作り直すので、撃つ待ちと連なり撃ちの残りも消える)
	c.demoShots.clear();
	c.demoNewShots.clear();
	b.fx.clear();
	b.weaponKick = 0;
	b.weaponSwing = -1;

	b.weapon = CraftedWeapon();
	if (LabActive())
		ApplyLabBoost(b.weapon);
	b.weapon.shape = BuildWeaponShape(b.weapon);
	if (HasArg(L"--craft-shape-dump"))
		DumpCraftShape(b.weapon.shape);
	b.crafted = true;
	b.phase = BattleStep::Intro;
	b.intro = 0;
	CraftScreenOpen() = false;
	// (デバッグ実験室: 始まりの演出は飛ばしてすぐ使う。材料を覚えておく)
	if (LabActive())
		LabCraftFinished();
	PlayDevourSound(devourSounds_.rankUp, .6f);
}

// 下の真ん中: 武器のステッカー (本体の絵と、混ぜた物の小さな絵・連射の待ち) と名前
void ChronoSystem::DrawWeaponStickers(GameContext& ctx) {
	using namespace UI::Scale;
	UI::Canvas ui(ctx.renderer, ctx.viewportSize.x, ctx.viewportSize.y);
	const auto& b = battle_;
	const auto& w = b.weapon;
	if (w.filled <= 0)
		return;
	const float size = 84, cx = 640, cy = 640, rot = -4 * .0174533f;
	const UI::Rect outer{cx - size * .5f, cy - size * .5f, size, size},
	    inner{outer.x + 5, outer.y + 5, size - 10, size - 10};
	ui.ImageRot(
	    "Resources/Textures/UI/HUD/sticker.png", {outer.x + 3, outer.y + 6, outer.w, outer.h}, rot, {0, 0, 0, .45f});
	ui.ImageRot("Resources/Textures/UI/HUD/sticker.png", outer, rot, Black);
	ui.ImageRot("Resources/Textures/UI/HUD/sticker.png", inner, rot, Yellow);
	{
		const std::string image = ImageOf(w.ids[0]);
		if (!image.empty())
			ui.ImageRot(image, {inner.x + 4, inner.y + 4, inner.w - 8, inner.h - 8}, rot);
	}
	for (int part = 1; part < w.filled; ++part) {
		const std::string image = ImageOf(w.ids[size_t(part)]);
		if (image.empty())
			continue;
		const float s = 28;
		const UI::Rect r{outer.x + outer.w - s * .6f, outer.y - s * .35f + float(part - 1) * (s + 3), s, s};
		ui.Rounded({r.x - 2, r.y - 2, r.w + 4, r.h + 4}, Black, 6);
		ui.Rounded(r, White, 5);
		ui.Photo(image, {r.x + 2, r.y + 2, r.w - 4, r.h - 4});
	}
	const FusePattern pattern = FusePatternOf(w.lv);
	// (勢いでコンボが続くと速くなる。今の速さを出す)
	const float interval = FusedInterval();

	if (w.cool > 0 && interval > .15f) {
		const float share = std::clamp(w.cool / interval, 0.f, 1.f);
		ui.Fill({inner.x, inner.y + inner.h * (1 - share), inner.w, inner.h * share}, {0, 0, 0, .4f});
	}
	// 名前と、弾数・威力・連射
	char stats[96];
	const char* own = KitShotName(w.special);
	if (KitSprays(w.special))
		snprintf(
		    stats, sizeof(stats), "%s (押し続ける)  大きさx%.1f", own, CraftSize(w.points[1], w.caps[1], w.special));
	else
		snprintf(
		    stats, sizeof(stats), "%s%s%s  %d発  大きさx%.1f  %.1f回/秒", own ? own : FusePatternName(pattern),
		    !own && FusePatternTap(pattern) ? " (連打)" : "", w.punch > 0 ? "+パンチ" : "",
		    KitSpecialShots(w.special, FuseShotCount(w.lv, w.points[0], w.caps[0], w.special)),
		    CraftSize(w.points[1], w.caps[1], w.special),
		    1 / (w.special == KitRocket   ? interval * KitRocketGap
		         : w.special == KitPirate ? interval * KitPirateGap
		                                  : interval));
	const float nw = std::max(ui.Width(w.name, 20, Jp), ui.Width(stats, 16, Jp)) + 24, nx = outer.x - 16 - nw;
	Plate(ui, {nx, cy - 30, nw, 60}, Cream, 3, 4);
	// (2 行を札の上下の真ん中にそろえる)
	ui.TextMid(w.name, nx + 12, cy - 13, 20, Black, Jp);
	ui.TextMid(stats, nx + 12, cy + 14, 16, Black, Jp);
	// 右: 撃つ操作の案内 (キーボードなら左クリック、コントローラーなら RT の絵。使っている方に切り替わる)。
	// チャレンジ中はずっと出し、押している間は札を少し沈めて押せていることを見せる
	{
		const bool tap = !own && FusePatternTap(pattern);
		const std::string label = tap ? "連打で撃つ" : "長押しで撃つ";
		constexpr float textSize = 18, chip = textSize * 1.7f;
		const float hx = outer.x + outer.w + 26, hw = chip + 10 + ui.Width(label, textSize, Jp) + 28,
		            down = Controls::MorphAttack() ? 3.f : 0.f;
		Plate(ui, {hx, cy - 26 + down, hw, 52}, Cream, 3, 4 - down);
		Hint(ui, "mouse_left", "xbox_rt", label, hx + 14, cy - chip * .5f + down, Black, textSize, -1);
	}
}

// ---- 作る画面の形の見本 (実際のスライム) ----
// 今の材料で作った形に、実際のスライムをする (形が変わったら、形になってからの秒を 0 に戻して、ぽんと出てくるところから)
void ChronoSystem::TickCraftPreview(GameContext& ctx, float dt) {
	auto& b = battle_;
	const BattleWeapon weapon = CraftedWeapon();
	const int shape = weapon.filled > 0 ? BuildWeaponShape(weapon) : 0;
	if (shape != b.craft.previewShape) {
		b.craft.previewShape = shape;
		b.weaponAge = 0;
	}
	b.weaponShape = shape;
	b.weaponForm = shape > 0 ? 1.f : 0.f;
	if (static int dumped = 0; shape > 0 && shape != dumped && HasArg(L"--craft-shape-dump")) {
		dumped = shape;
		DumpCraftShape(shape);
	}
	auto& c = b.craft;
	// ---- 見本の撃ち方: 見本の窓のスライムが、今の材料と強化で撃って見せる ----
	// (材料が変わったら、出ている弾を消して最初から)
	if (shape != c.demoShape) {
		c.demoShape = shape;
		c.demoClock = 0;
		c.demoShots.clear();
		c.demoNewShots.clear();
	}
	// 武器は今の材料と強化の物にする (撃つ待ちと、連なり撃ちの残りは引き継ぐ)
	{
		BattleWeapon w = weapon;
		w.shape = shape;
		w.cool = b.weapon.cool;
		w.burstLeft = b.weapon.burstLeft;
		w.burstClock = b.weapon.burstClock;
		b.weapon = w;
	}
	// 見本の弾を、チャレンジの弾の並びと入れ替えて進める (撃つ・進める処理をそのまま使う)。
	// 動きは kDemoScale に縮める: 戦闘の大きさの基準 unit を一時的に小さくする。何にも効かない (作る画面の間は衝撃を出さない)
	std::swap(b.shots, c.demoShots);
	std::swap(b.newShots, c.demoNewShots);
	const float unit = b.unit;
	const int spent = b.spent;
	b.unit = unit * kDemoScale;
	if (shape > 0) {
		TickBattleWeapons(ctx, dt);
		const FusePattern pattern = FusePatternOf(b.weapon.lv);
		const float before = c.demoClock;
		c.demoClock += dt;
		if (!KitOwnShot(b.weapon.special) && FusePatternTap(pattern)) {
			if (before == 0 || int(before / kDemoTapPeriod) != int(c.demoClock / kDemoTapPeriod))
				UseBattleWeapon(ctx);
		} else if (KitSprays(b.weapon.special) || std::fmod(c.demoClock, kDemoPeriod) < kDemoHold)
			UseBattleWeapon(ctx);
		// 出たばかりの弾: 見える大きさは体の半径に比べて決まった大きさに (大きい物も細い物も同じくらいに見える)、
		// 残る秒を短く、衛星は窓に収まるよう回る半径を縮める。まっすぐ飛ぶ撃ち方は、窓の中を目で追える速さまでに抑える
		// (大砲・降り注ぎ・衛星・置き罠は、落ちる所や回り方が速さで決まるのでそのまま)
		const float R = DevourBodyRadius(life_.bodies[0].mass);
		const bool straight = pattern != FusePattern::Mortar && pattern != FusePattern::Rain &&
		                      pattern != FusePattern::Orbit && pattern != FusePattern::Mine;
		for (auto& s : b.shots)
			if (!s.demo) {
				s.demo = true;
				s.size = R * kDemoLook * (s.split ? FuseSplitScale : 1.f);
				s.life = std::min(s.life, kDemoLife);
				s.orbitRadius *= .6f;
				const V flat{s.velocity.x, 0, s.velocity.z};
				const float speed = Length(flat);
				if (straight && speed > R * kDemoSpeed)
					s.velocity = V{0, s.velocity.y, 0} + flat * (R * kDemoSpeed / speed);
			}
		for (auto& s : b.shots)
			TickFusedShot(ctx, s, dt);
		b.shots.insert(b.shots.end(), b.newShots.begin(), b.newShots.end());
		b.newShots.clear();
		b.shots.erase(
		    std::remove_if(
		        b.shots.begin(), b.shots.end(), [](const BattleShot& s) { return s.age >= 99 || s.age > s.life; }),
		    b.shots.end());
	} else
		b.shots.clear();
	b.unit = unit;
	b.spent = spent;
	std::swap(b.shots, c.demoShots);
	std::swap(b.newShots, c.demoNewShots);
	// 手で回していないときは、ゆっくり回して全部の向きを見せる (手で回したあとは少し待ってから)
	c.previewIdle += dt;
	if (!c.previewDrag && c.previewIdle > kPreviewSpinWait)
		c.previewYaw += dt * kPreviewSpin * std::clamp((c.previewIdle - kPreviewSpinWait) / .8f, 0.f, 1.f);
}
// カメラを、スライムが形の見本の窓 (kPreview。画面は 1280x720 とみる) の真ん中に、窓の幅か高さの短い方の 8 割ほどの大きさで
// 映るように置く。前の右の上から見下ろす向きから始めて、スライムのまわりを回る (previewYaw・previewPitch)。
// 窓は画面の端にあるので、スライムを画面の真ん中からずらして映す
void ChronoSystem::CraftPreviewCamera(GameContext& ctx) {
	const auto& body = life_.bodies[0];
	const auto* g = WeaponShapeOf(battle_.weaponShape);
	const float scale = LifeScale(body.mass);
	V f = body.forward;
	f.y = 0;
	f = Length(f) > .01f ? Unit(f) : V{0, 0, 1};
	const V side{f.z, 0, -f.x};
	// (形が無いときは液体の体の大きさ)
	const V bounds = g ? V{g->bounds.x, g->bounds.y, g->bounds.z} : V{2.55f, 3.6f, 2.55f};
	const V center = body.at + V{0, -1.25f + bounds.y * .5f * scale, 0};
	float radius = std::max({bounds.x, bounds.y * .5f, bounds.z}) * scale;
	// (はばたく羽・振り下ろすハンマー・回るプロペラは、作ったときの形の外へ動くので、少し広く映す)
	if (g)
		for (const auto& piece : g->pieces)
			if (piece.motion == uint8_t(Chrono::SdfMotion::Flap) || piece.motion == uint8_t(Chrono::SdfMotion::Swing) ||
			    piece.motion == uint8_t(Chrono::SdfMotion::Stroke) ||
			    piece.motion == uint8_t(Chrono::SdfMotion::Prop) || piece.motion == uint8_t(Chrono::SdfMotion::Walk) ||
			    piece.motion == uint8_t(Chrono::SdfMotion::Punch)) {
				radius *= 1.2f;
				break;
			}

	// (前の右から見る角度 0.64 ラジアンに、回した角度を足す)
	const float yaw = .64f + battle_.craft.previewYaw, pitch = battle_.craft.previewPitch;
	const V flat = f * std::cos(yaw) + side * std::sin(yaw);
	const V view = Unit((flat * std::cos(pitch) + V{0, std::sin(pitch), 0}) * -1.f);
	const float aspect = ctx.viewportSize.x / std::max(1.f, ctx.viewportSize.y), tanHalf = std::tan(fov_ * .5f);
	const float hx = (kPreview.x + kPreview.w * .5f) / 1280.f * 2 - 1,
	            hy = 1 - (kPreview.y + kPreview.h * .5f) / 720.f * 2, hh = std::min(kPreview.w, kPreview.h) / 720.f;
	const float distance = radius / (tanHalf * hh * .8f);
	const V camRight = Unit(V{view.z, 0, -view.x});
	const V camUp{
	    view.y * camRight.z - view.z * camRight.y, view.z * camRight.x - view.x * camRight.z,
	    view.x * camRight.y - view.y * camRight.x};
	const V target = center - camRight * (hx * distance * tanHalf * aspect) - camUp * (hy * distance * tanHalf);
	auto& c = battle_.craft;
	c.previewEye = target - view * distance;
	c.previewView = view;
	c.previewCenter = center;
	c.previewRadius = radius;
	c.previewFloor = body.at.y - 1.25f;
	ctx.camera->SetPosition(Write(target - view * distance));
	ctx.camera->SetRotation(-std::asin(std::clamp(view.y, -1.f, 1.f)), std::atan2(view.x, view.z), 0);
	ctx.camera->SetProjection(fov_, aspect, .5f, 2000 + distance * 4);
	ctx.camera->SetHandheld(0);
	ctx.camera->SetShakeStrength(0);
}
// 見本の窓の背景: カメラとスライムを無地の箱で囲む (箱の外のステージは見えない)。箱は横の向きをカメラに合わせ、
// カメラの少し後ろからスライムの少し奥まで、底はスライムの立つ床の高さ。スライムの下に丸い影も置く
void ChronoSystem::DrawCraftBackdrop(GameContext& ctx) {
	if (cube_ == 0 || battle_.phase != BattleStep::Craft)
		return;
	const auto& c = battle_.craft;
	V f{c.previewView.x, 0, c.previewView.z};
	f = Length(f) > .01f ? Unit(f) : V{0, 0, 1};
	const V side{f.z, 0, -f.x};
	const V eye = c.previewEye;
	// (奥の壁はスライムからずっと離す: すぐ後ろにあると、明るい壁がスライムに貼り付いて見える)
	const float reach = Dot(c.previewCenter - eye, f) + c.previewRadius * 9.f, back = 4;
	const float aspect = ctx.viewportSize.x / std::max(1.f, ctx.viewportSize.y), tanHalf = std::tan(fov_ * .5f);
	const float halfWide = (reach + back) * tanHalf * aspect * 1.6f + c.previewRadius * 2;
	const float bottom = c.previewFloor + .02f, top = std::max(eye.y, c.previewCenter.y) + reach * tanHalf * 2 + 10;
	const V mid = eye + f * ((reach - back) * .5f);
	const V at{mid.x, (bottom + top) * .5f, mid.z};
	auto box = [&](V center, V axisX, V axisY, V axisZ, Engine::Vector4 color, const char* shader) {
		Engine::Matrix4x4 m{};
		const V axes[3] = {axisX, axisY, axisZ};
		for (int a = 0; a < 3; ++a) {
			m.m[a][0] = axes[a].x;
			m.m[a][1] = axes[a].y;
			m.m[a][2] = axes[a].z;
			m.m[a][3] = 0;
		}
		m.m[3][0] = center.x;
		m.m[3][1] = center.y;
		m.m[3][2] = center.z;
		m.m[3][3] = 1;
		ctx.renderer->DrawMeshInstanced(cube_, white_, m, color, shader);
	};
	// (色は直線の明るさで渡す: 空色の壁と、少し暗い床。白に近いと壁がスライムより目立つので、少し深い色にする)
	box(at, side * halfWide, V{0, (top - bottom) * .5f, 0}, f * ((reach + back) * .5f), {.46f, .66f, .80f, 1},
	    "CraftBackdrop");
	// 丸い影 (床の少し上。スライムの大きさに合わせる)
	if (disc_ != 0) {
		const float r = c.previewRadius * .75f;
		Engine::Matrix4x4 m{};
		m.m[0][0] = r;
		m.m[1][1] = 1;
		m.m[2][2] = r;
		m.m[3][0] = c.previewCenter.x;
		m.m[3][1] = bottom + .02f;
		m.m[3][2] = c.previewCenter.z;
		m.m[3][3] = 1;
		ctx.renderer->DrawMeshInstanced(disc_, white_, m, {.3f, .36f, .42f, 1}, "CraftBackdrop");
	}
}
// ---- 確認用 (--weapon-check): 全部の変形武器の撃ち方を、積み木の街の平らな所で実際に撃って確かめる ----
// 性質 1 つ (18) と 2 つの組み合わせ (153) の武器を 1 つずつ作り、3 回ずつ撃つ:
//  0: 的なし。弾の地面からの高さと進んだ距離を 0.5 秒ごとではなく毎フレーム見て、地面の積み木 1 段 (高さ 0〜1 個) に当たれる距離の帯を記録
//  1: 前 4 個の所に地面の積み木の横一列 (7 個)。2: 前 11 個の所に同じ列。当たった積み木の数を数える
//  3: 上り坂の手前から坂へ向かって撃つ (撃った弾がすぐ消えないか: 一番長く残った弾の秒と進んだ距離)
// --weapon-check-only=番号,番号 で、その性質を含む武器だけを試す (性質の番号は FuseTrait の順)
// 結果は tests/out/weapon-check.txt (1 行 1 武器。問題のある武器に印)
void ChronoSystem::TickWeaponCheck(GameContext& ctx, float dt, V& input) {
	auto& b = battle_;
	auto& c = weaponCheck_;
	auto& body = life_.bodies[0];
	const float u = b.unit;
	input = {};
	if (!c.started) {
		c.started = true;
		b.time = 1e9f;
		// 武器の一覧: 性質 1 つ (レベル 1)・2 つの組み合わせ (同じ性質を 2 つならレベル 2)
		for (int i = 0; i < FuseTraitCount; ++i)
			for (int j = i; j < FuseTraitCount; ++j) {
				FuseLevels lv{};
				++lv[size_t(i)];
				++lv[size_t(j)];
				c.list.push_back(lv);
			}
		for (int i = 0; i < FuseTraitCount; ++i) {
			FuseLevels lv{};
			lv[size_t(i)] = 1;
			c.list.insert(c.list.begin() + i, lv);
		}
		if (const wchar_t* only = wcsstr(GetCommandLineW(), L"--weapon-check-only=")) {
			std::vector<int> want;
			for (const wchar_t* p = only + 20; *p && *p != L' ';) {
				want.push_back(_wtoi(p));
				while (*p && *p != L',' && *p != L' ')
					++p;
				if (*p == L',')
					++p;
			}
			std::vector<FuseLevels> kept;
			for (const auto& lv : c.list)
				for (int t : want)
					if (t >= 0 && t < FuseTraitCount && lv[size_t(t)] > 0) {
						kept.push_back(lv);
						break;
					}
			c.list = kept;
		}
		// 撃つ所: 前 (+z) 22 個ぶんと左右 4 個ぶんが平らな所 (地面の高さが同じ) を探す
		const V center = b.arenaAt;
		float best = 1e9f;
		for (float x = -100; x <= 100; x += 4)
			for (float z = -100; z <= 80; z += 4) {
				const V at = center + V{x * u, 0, z * u};
				const float g = InkGround(at);
				bool flat = true;
				for (float f = -2; f <= 24 && flat; f += 1)
					for (float s = -4; s <= 4 && flat; s += 2)
						flat = std::abs(InkGround(at + V{s * u, 0, f * u}) - g) < .02f * u;
				if (flat && std::abs(x) + std::abs(z + 104) < best) {
					best = std::abs(x) + std::abs(z + 104);
					c.spot = at;
					c.spot.y = g;
				}
			}
		// 上り坂の試しの所: 前 3〜8 個の間で地面が 1 個以上上がる所 (橋やらせんの坂の上り口)
		{
			float bestRise = 0;
			for (float x = -100; x <= 100; x += 2)
				for (float z = -100; z <= 100; z += 2)
					for (int dir = 0; dir < 4; ++dir) {
						const V f = dir == 0   ? V{0, 0, 1}
						            : dir == 1 ? V{0, 0, -1}
						            : dir == 2 ? V{1, 0, 0}
						                       : V{-1, 0, 0};
						const V at = center + V{x * u, 0, z * u};
						const float g = InkGround(at);
						if (std::abs(InkGround(at + f * (2 * u)) - g) > .05f * u)
							continue;
						const float rise = InkGround(at + f * (8 * u) + V{0, 3 * u, 0}) - g;
						bool smooth = true;
						for (float k = 2; k <= 8 && smooth; k += .5f)
							smooth = InkGround(at + f * ((k + .5f) * u) + V{0, 3 * u, 0}) >=
							         InkGround(at + f * (k * u) + V{0, 3 * u, 0}) - .02f * u;
						if (smooth && rise > bestRise && rise < 3.5f * u) {
							bestRise = rise;
							c.slope = at;
							c.slope.y = g;
							c.slopeDir = f;
						}
					}
		}
		std::filesystem::create_directories("tests/out");
		c.log.open("tests/out/weapon-check.txt");
		c.log << "spot=(" << (c.spot.x - center.x) / u << "," << (c.spot.z - center.z) / u << ") unit=" << u
		      << " body_radius=" << DevourBodyRadius(body.mass) / u << " body_ground=" << ChallengeBodyGround / u
		      << '\n';
		c.log << "slope=(" << (c.slope.x - center.x) / u << "," << (c.slope.z - center.z) / u << ") dir=("
		      << c.slopeDir.x << "," << c.slopeDir.z << ")\n";
		c.log
		    << "traits\tpattern\tspawn_h\tlow_h\tmax_dist\tband(1..20)\tnear_hits\tfar_hits\tslope_life\tslope_dist\tflags\n";
		c.trial = 0;
		c.sub = -1;
	}
	if (c.trial >= int(c.list.size())) {
		if (!c.done) {
			c.done = true;
			c.log << "summary trials=" << c.list.size() << " flagged=" << c.flagged << '\n';
			c.log.close();
			PostQuitMessage(0);
		}
		return;
	}
	// (1 回の試しは、弾が全部終わるまで (遅い弾も遠くまで行けるように)。長くても 4.5 秒)
	auto& w = b.weapon;
	bool flying = w.burstLeft > 0;
	for (const auto& s : b.shots)
		flying = flying || (s.fused && s.age < 99);
	const float subTime = c.clock > .4f && !flying ? 0.f : 4.5f;
	// 次の試し: 体を置き直し、弾と的を消して、武器の性質を入れ替えて撃つ
	if (c.sub < 0 || c.clock >= subTime) {
		if (c.sub == 3) {
			// 1 つの武器の結果を書く
			std::string traits;
			for (int t = 0; t < FuseTraitCount; ++t)
				for (int k = 0; k < c.list[size_t(c.trial)][size_t(t)]; ++k)
					traits += std::string(traits.empty() ? "" : "+") + FuseTraitName(FuseTrait(t));
			const FusePattern pattern = FusePatternOf(c.list[size_t(c.trial)]);
			std::string band;
			for (int d = 1; d <= 20; ++d)
				band += c.band[size_t(d)] ? '#' : '.';
			std::string flags;
			const bool travels = pattern != FusePattern::Orbit && pattern != FusePattern::Mine;
			// (衛星は体のまわりだけ・罠は前に置くだけ・降り注ぎは上から落とすので、それぞれの決まりで見る)
			if (c.nearHits == 0 && pattern != FusePattern::Orbit)
				flags += " NEAR_MISS";
			if (c.farHits == 0 && travels)
				flags += " FAR_MISS";
			if (c.spawnLow > 1.1f && travels && pattern != FusePattern::Rain)
				flags += " SPAWN_HIGH";
			if (c.slopeLife < .2f && travels && pattern != FusePattern::Rain)
				flags += " SLOPE_DIES";
			if (c.maxDist < 4 && travels)
				flags += " SHORT";
			if (c.lowest > 1.1f && travels)
				flags += " NEVER_LOW";
			if (!flags.empty())
				++c.flagged;
			c.log << traits << '\t' << FusePatternName(pattern) << '\t' << c.spawnH << '\t' << c.lowest << '\t'
			      << c.maxDist << '\t' << band << '\t' << c.nearHits << "/7\t" << c.farHits << "/7\t" << c.slopeLife
			      << '\t' << c.slopeDist << '\t' << flags << '\n';
			c.log.flush();
			++c.trial;
			c.sub = -1;
			if (c.trial >= int(c.list.size()))
				return;
		}
		c.sub = (c.sub + 1) % 4;
		c.clock = 0;
		if (c.sub == 0) {
			c.band = {};
			c.spawnH = c.spawnLow = c.lowest = 1e9f;
			c.maxDist = 0;
			c.nearHits = c.farHits = 0;
			c.slopeLife = c.slopeDist = 0;
		}
		b.shots.clear();
		b.newShots.clear();
		b.placed.clear();
		b.impactMemo.clear();
		w.burstLeft = 0;
		w.cool = 0;
		w.lv = c.list[size_t(c.trial)];
		const float lift = body.at.y - InkGround(body.at);
		const V from = c.sub == 3 ? c.slope : c.spot, facing = c.sub == 3 ? c.slopeDir : V{0, 0, 1};
		body.at = from + V{0, lift > 0 ? lift : ChallengeBodyGround, 0};
		body.forward = body.liquidForward = facing;
		b.velocity = {};
		// 的: 地面の積み木の横一列 (硬さは十分にして、壊れずに当たった数を数える)
		b.blocks.clear();
		InvalidateBattleTargets();
		if (c.sub == 1 || c.sub == 2) {
			const float ahead = c.sub == 1 ? 4.f : 11.f;
			for (int k = -3; k <= 3; ++k) {
				ChallengeBlock blk;
				blk.id = ChallengeBlockIdBase + uint32_t(b.blocks.size());
				blk.size = u * ChallengeBlockSize;
				blk.at = c.spot + V{float(k) * u * 1.05f, blk.size * .5f, (ahead + 1.2f) * u};
				blk.hp = blk.maxHp = 1e7f;
				b.blocks.push_back(blk);
			}
		}
		InvalidateBattleTargets();
		UseBattleWeapon(ctx);
		c.fired = true;
	}
	c.clock += dt;
	// 弾を見る: 撃った所 (体の前) からの前の距離と、地面からの高さ (積み木の大きさの何倍か)
	for (const auto& s : b.shots) {
		if (!s.fused || s.age >= 99)
			continue;
		const float h = (s.at.y - InkGround(s.at)) / u,
		            reach = s.radius * (1 + FuseSpinGrow * float(s.lv[size_t(FuseTrait::Spin)])) / u;
		const float d = (s.at.z - c.spot.z) / u;
		if (c.sub == 0) {
			if (s.age < .05f) {
				c.spawnH = std::min(c.spawnH, h);
				c.spawnLow = std::min(c.spawnLow, h - reach);
			}
			c.lowest = std::min(c.lowest, h - reach);
			c.maxDist = std::max(c.maxDist, Length(V{s.at.x - c.spot.x, 0, s.at.z - c.spot.z}) / u);
			// (地面の積み木の真ん中 (高さ 0.5) と当たりの球が届くか。積み木の当たりの半径は大きさの 0.6 倍)
			if (std::abs(h - .5f) < reach + .6f && d >= 0.5f && d < 20.5f)
				c.band[size_t(std::clamp(int(std::lround(d)), 1, 20))] = true;
		}
	}
	if (c.sub == 3) {
		for (const auto& s : b.shots)
			if (s.fused && s.age < 99) {
				c.slopeLife = std::max(c.slopeLife, s.age);
				c.slopeDist = std::max(c.slopeDist, Length(V{s.at.x - c.slope.x, 0, s.at.z - c.slope.z}) / u);
			}
	}
	if (c.sub == 1 || c.sub == 2) {
		int hit = 0;
		for (const auto& blk : b.blocks)
			if (blk.hp < blk.maxHp || !blk.alive)
				++hit;
		(c.sub == 1 ? c.nearHits : c.farHits) = std::max(c.sub == 1 ? c.nearHits : c.farHits, hit);
	}
}

} // namespace Game
