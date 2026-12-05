// DebugLab.cpp
// デバッグ実験室 (ChronoSystem の一部。状態は Chrono/DebugLab.h)。
//  - 実験室: チャレンジの専用の平らな場で、変形武器を何度でも作り直して試す。時間切れは無く、積み木は壊れてもしばらくすると戻る
//    F1 で作る画面 (材料を 3 つ選んで Space ですぐ決まる。cm の割り振りは無く、強化は全体のレベル)、PageUp / PageDown か ＋ − で
//    強化の全体のレベル、1〜0 で昔の能力に変身 (Shift を押しながらで次の 10 個)、床の輪の中で F を押すと、そのギミックの場所へ
//  - ギミックの場所: そのステージの成長の場面 (時間は止まる)。選んだギミックの輪から始め、F3 / F4 で前後のギミックへ、F5 でやり直し、
//    F2 で実験室へ戻る。1〜4 でハンマー・タイヤ・掃除機・ばねに変形できる (アイテムを拾わなくても何度でも)
#include "DevourBattleShared.h"

namespace Game {

namespace {
// 床の輪 (各ステージのギミックへの入り口): ステージの地図・ギミックの種類・名前
struct LabPortal {
	const char* map;
	GimmickKind kind;
	const char* name;
};
constexpr LabPortal kPortals[] = {
    {"room", GimmickKind::Shoot, "だるま落とし"}, {"room", GimmickKind::Domino, "ドミノ"},
    {"room", GimmickKind::Bowling, "ボウリング"}, {"room", GimmickKind::Paint, "絵の具"},
    {"room", GimmickKind::Liquid, "液体の道"},    {"room", GimmickKind::Plane, "紙飛行機"},
    {"slope", GimmickKind::Wire, "電柱と電線"},   {"slope", GimmickKind::Glide, "こいのぼり"},
    {"slope", GimmickKind::Mikoshi, "おみこし"},  {"slope", GimmickKind::Koma, "こま"},
    {"slope", GimmickKind::Hose, "消火栓"},
};
constexpr int kPortalCount = int(sizeof(kPortals) / sizeof(kPortals[0]));
// 輪の置き場所 (場の真ん中からの unit。体は真ん中から +z を向いて始まるので、輪は後ろに 2 列で並べる)・輪の半径 (unit)
constexpr float kPortalStep = 4.5f, kPortalRowZ = -9, kPortalRowGap = 5, kPortalRadius = 1.6f;
Chrono::Vec PortalSpot(int i) {
	const int row = i < 6 ? 0 : 1, column = row == 0 ? i : i - 6, count = row == 0 ? 6 : kPortalCount - 6;
	return {(float(column) - float(count - 1) * .5f) * kPortalStep, 0, kPortalRowZ - kPortalRowGap * float(row)};
}
int StageOfMap(const char* map) {
	const auto& stages = DevourStages();
	for (size_t i = 0; i < stages.size(); ++i)
		if (stages[i].map == map)
			return int(i);
	return -1;
}
const char* StageNameOfMap(const char* map) {
	const int s = StageOfMap(map);
	return s < 0 ? map : DevourStages()[size_t(s)].name.c_str();
}
// 数字キーの能力 (1〜0。Shift を押しながらで 2 ページ目)
constexpr BattleAction kAbilities[2][10] = {
    {BattleAction::Smash, BattleAction::Spring, BattleAction::Sword, BattleAction::Ride, BattleAction::Roll,
     BattleAction::Spin, BattleAction::Vacuum, BattleAction::Guard, BattleAction::Heli, BattleAction::Fly},
    {BattleAction::Water, BattleAction::Kyo, BattleAction::Kei, BattleAction::Gin, BattleAction::Hi, BattleAction::Kaku,
     BattleAction::Ou, BattleAction::Tower, BattleAction::Domino, BattleAction::Paint},
};
constexpr uint8_t kNumberKeys[10] = {DIK_1, DIK_2, DIK_3, DIK_4, DIK_5, DIK_6, DIK_7, DIK_8, DIK_9, DIK_0};
} // namespace

// ---- 実験室の積み木: 3 枚の長い壁 (硬い・金も入る)・奥の高い塔・左右の低い壁。同じ縦の列ごとにまとめて、列ごとに元へ戻す ----
void ChronoSystem::BuildLabBlocks() {
	auto& b = battle_;
	const float u = b.unit, size = u * ChallengeBlockSize;
	std::vector<BlockSpot> spots = ChallengeBlockLayout(0);
	auto add = [&](float x, float z, int level, BlockType type) { spots.push_back({x, z, level, type}); };
	for (int t = 0; t < 5; ++t)
		for (int dx = 0; dx < 2; ++dx)
			for (int dz = 0; dz < 2; ++dz)
				for (int level = 0; level < 8; ++level)
					add(-12 + 6 * float(t) + float(dx), 34 + float(dz), level,
					    level == 7 && dx == 0 && dz == 0 ? BlockType::Gold : BlockType::Normal);
	for (int side = -1; side <= 1; side += 2)
		for (int z = 0; z <= 20; ++z)
			for (int level = 0; level < 2; ++level)
				add(18 * float(side), float(z), level, z % 7 == 3 && level == 1 ? BlockType::Hard : BlockType::Normal);
	b.blocks.clear();
	labColumns_.clear();
	std::map<std::pair<int, int>, size_t> columnOf;
	for (const auto& spot : spots) {
		ChallengeBlock blk;
		blk.id = ChallengeBlockIdBase + uint32_t(b.blocks.size());
		blk.type = spot.type;
		blk.color = spot.color;
		blk.size = size;
		blk.at = b.arenaAt + V{spot.x * u, 0, spot.z * u};
		blk.at.y = InkGround(blk.at) + size * (.5f + float(spot.level));
		blk.home = blk.at;
		blk.hp = blk.maxHp = ChallengeBlockHp[int(spot.type)];
		const auto key = std::make_pair(int(std::lround(spot.x * 4)), int(std::lround(spot.z * 4)));
		auto found = columnOf.find(key);
		if (found == columnOf.end()) {
			found = columnOf.emplace(key, labColumns_.size()).first;
			labColumns_.emplace_back();
		}
		labColumns_[found->second].push_back(b.blocks.size());
		b.blocks.push_back(blk);
	}
	labColumnDown_.assign(labColumns_.size(), 0);
}

// 強化の全体のレベルを武器の 3 つの強化に入れる
void ChronoSystem::ApplyLabBoost(BattleWeapon& w) const {
	const int level = std::clamp(DebugLab().boost, 0, CraftLevels);
	for (int k = 0; k < CraftBoostCount; ++k)
		w.points[size_t(k)] = CraftLevelNeed(level, w.caps[size_t(k)]);
}

// 武器を作り終えた: 材料を覚え (ギミックの場所から戻ったときに作り直す)、始まりの演出を飛ばしてすぐ使えるようにする
void ChronoSystem::LabCraftFinished() {
	auto& b = battle_;
	auto& lab = DebugLab();
	lab.filled = b.weapon.filled;
	for (int i = 0; i < 3; ++i)
		lab.ids[size_t(i)] = i < b.weapon.filled ? b.weapon.ids[size_t(i)] : std::string();
	b.phase = BattleStep::Fight;
	b.intro = ChallengeIntro;
}

// 実験室に入った: 時間は無し。前に作った武器があれば同じ材料で作り直し、無ければ作る画面を開く
void ChronoSystem::StartLabFight() {
	auto& b = battle_;
	auto& lab = DebugLab();
	b.time = 1e7f;
	b.intro = ChallengeIntro;
	OpenWeaponCraft();
	if (lab.filled <= 0)
		return;
	auto& c = b.craft;
	for (int i = 0; i < lab.filled; ++i)
		for (int bag = 0; bag < int(c.bags.size()); ++bag)
			if (c.bags[size_t(bag)].id == lab.ids[size_t(i)] &&
			    c.used[size_t(bag)] < int(c.bags[size_t(bag)].items.size())) {
				++c.used[size_t(bag)];
				c.picks.push_back({bag, -1});
				break;
			}
	if (c.picks.empty())
		return;
	FinishWeaponCraft();
}

// 実験室とギミックの場所の行き来: ステージを決めて作り直す (Reset。次の Update から新しい場面)
void ChronoSystem::SwitchLab(entt::registry& r, bool gimmicks, int stage, int gimmickKind) {
	auto& lab = DebugLab();
	if (gimmicks && !lab.gimmicks)
		lab.labStage = devourStage_;
	lab.gimmicks = gimmicks;
	lab.gimmickKind = gimmickKind;
	if (gimmicks && stage >= 0)
		devourStage_ = stage;
	else if (!gimmicks && lab.labStage >= 0)
		devourStage_ = lab.labStage;
	Reset(r);
}

// 実験室の毎フレーム: 積み木を戻す・キーの操作。場面を作り直したら true (呼んだ側はすぐ戻る)
bool ChronoSystem::TickLab(entt::registry& r, GameContext& ctx, float dt) {
	auto& b = battle_;
	auto& body = life_.bodies[0];
	auto& lab = DebugLab();
	labNoticeAge_ = std::max(0.f, labNoticeAge_ - dt);
	// 積み木: 列の中に壊れた・ずれた積み木があれば、LabBlockRespawn 秒たったら列を丸ごと元に戻す (体が列に触れている間は待つ)
	const float R = DevourBodyRadius(body.mass);
	for (size_t c = 0; c < labColumns_.size(); ++c) {
		bool off = false;
		for (size_t i : labColumns_[c]) {
			const auto& blk = b.blocks[i];
			if (!blk.alive || (!blk.falling && Length(blk.at - blk.home) > blk.size * .5f)) {
				off = true;
				break;
			}
		}
		if (!off) {
			labColumnDown_[c] = 0;
			continue;
		}
		labColumnDown_[c] += dt;
		if (labColumnDown_[c] < LabBlockRespawn)
			continue;
		const V home = b.blocks[labColumns_[c].front()].home;
		if (Length(V{body.at.x - home.x, 0, body.at.z - home.z}) < R + b.unit)
			continue;
		for (size_t i : labColumns_[c]) {
			auto& blk = b.blocks[i];
			blk.alive = true;
			blk.at = blk.home;
			blk.velocity = {};
			blk.hp = blk.maxHp;
			blk.fragile = blk.burn = blk.burnDps = blk.burnTick = blk.flash = blk.tint = 0;
			blk.painted = blk.falling = blk.loose = false;
		}
		labColumnDown_[c] = 0;
	}
	if (b.phase != BattleStep::Fight || !ctx.input)
		return false;
	auto notice = [&](const std::string& text) {
		labNotice_ = text;
		labNoticeAge_ = 2;
	};
	// F1: 武器を作り直す (作る画面。材料を選んで Space ですぐ決まる)
	if (ctx.input->Trigger(DIK_F1)) {
		OpenWeaponCraft();
		return false;
	}
	// 強化の全体のレベル
	const int step =
	    (ctx.input->Trigger(DIK_PRIOR) || ctx.input->Trigger(DIK_EQUALS) || ctx.input->Trigger(DIK_ADD) ? 1 : 0) -
	    (ctx.input->Trigger(DIK_NEXT) || ctx.input->Trigger(DIK_MINUS) || ctx.input->Trigger(DIK_SUBTRACT) ? 1 : 0);
	if (step) {
		lab.boost = std::clamp(lab.boost + step, 0, CraftLevels);
		if (WeaponsActive())
			ApplyLabBoost(b.weapon);
		notice("強化 全体 Lv" + std::to_string(lab.boost));
		PlayDevourSound(devourSounds_.rankUp, .4f, 1.f + .05f * float(lab.boost));
	}
	// 1〜0: 能力に変身 (Shift で 2 ページ目)。その能力の物を集めていれば、その物の大きさで使う
	const int page = Controls::Key(VK_SHIFT) ? 1 : 0;
	for (int k = 0; k < 10; ++k)
		if (ctx.input->Trigger(kNumberKeys[k])) {
			const BattleAction action = kAbilities[page][k];
			BattleItem item;
			item.radius = b.unit * .5f;
			for (const auto& bag : b.startBag)
				if (bag.action == action && !bag.items.empty()) {
					item = bag.items.front();
					break;
				}
			StartBattleAbility(ctx, action, item);
			notice(BattleActionName(action));
		}
	// 床の輪: 中に入って F で、そのギミックの場所へ
	labPortal_ = -1;
	for (int i = 0; i < kPortalCount; ++i) {
		const V at = b.arenaAt + PortalSpot(i) * b.unit;
		if (Length(V{body.at.x - at.x, 0, body.at.z - at.z}) < kPortalRadius * b.unit + R * .3f)
			labPortal_ = i;
	}
	// 確認用 (--lab-portal=番号): 実験室に入って 1 秒たったら、その輪に入って F を押したことにする (一度だけ)
	static bool portalArgUsed = false;
	int pressedPortal = labPortal_ >= 0 && ctx.input->Trigger(DIK_F) ? labPortal_ : -1;
	if (!portalArgUsed && b.clock > 1) {
		portalArgUsed = true;
		const std::string arg = ArgText(L"--lab-portal=");
		if (!arg.empty())
			pressedPortal = std::clamp(std::atoi(arg.c_str()), 0, kPortalCount - 1);
	}
	if (pressedPortal >= 0) {
		const auto& portal = kPortals[pressedPortal];
		const int stage = StageOfMap(portal.map);
		if (stage < 0) {
			notice(std::string("ステージ ") + portal.map + " が無い");
			return false;
		}
		SwitchLab(r, true, stage, int(portal.kind));
		return true;
	}
	return false;
}

// 実験室の床の輪 (ギミックの場所への入り口)
void ChronoSystem::DrawLab(GameContext& ctx) {
	if (!LabActive() || battle_.phase == BattleStep::Craft)
		return;
	const auto& b = battle_;
	for (int i = 0; i < kPortalCount; ++i) {
		const V at = b.arenaAt + PortalSpot(i) * b.unit;
		const bool inside = i == labPortal_;
		const float radius = kPortalRadius * b.unit;
		const Engine::Vector4 color = kPortals[i].map[0] == 'r' ? Engine::Vector4{1, .55f, .1f, inside ? .95f : .75f}
		                                                        : Engine::Vector4{.2f, .65f, 1, inside ? .95f : .75f};
		if (gimmickCurtain_) {
			Engine::Transform t;
			t.translate = EV(V{at.x, InkGround(at) + .05f, at.z});
			t.scale = {radius, Chrono::GimmickCurtainHeight(radius), radius};
			ctx.renderer->DrawMeshInstanced(gimmickCurtain_, white_, t, color, "GimmickCurtain");
		}
		if (disc_) {
			Engine::Matrix4x4 m{};
			m.m[0][0] = radius;
			m.m[1][1] = 1;
			m.m[2][2] = radius;
			m.m[3][0] = at.x;
			m.m[3][1] = InkGround(at) + .03f;
			m.m[3][2] = at.z;
			m.m[3][3] = 1;
			ctx.renderer->DrawMeshInstanced(disc_, white_, m, {color.x, color.y, color.z, .5f});
		}
	}
}

// 実験室の HUD: 輪の名前と、右の操作の札
void ChronoSystem::DrawLabUI(GameContext& ctx) {
	using namespace UI::Scale;
	if (!LabActive() || battle_.phase == BattleStep::Craft)
		return;
	UI::Canvas ui(ctx.renderer, ctx.viewportSize.x, ctx.viewportSize.y);
	const auto& b = battle_;
	const auto& lab = DebugLab();
	// 輪の上の名前
	for (int i = 0; i < kPortalCount; ++i) {
		const V at = b.arenaAt + PortalSpot(i) * b.unit;
		float x, y;
		if (!GimmickScreen(ctx, V{at.x, InkGround(at) + b.unit * 1.6f, at.z}, x, y))
			continue;
		const std::string line1 = StageNameOfMap(kPortals[i].map), line2 = kPortals[i].name;
		const float w = std::max(ui.Width(line1, 13, Jp), ui.Width(line2, 17, Jp)) + 16;
		const bool inside = i == labPortal_;
		Plate(ui, {x - w * .5f, y - 44, w, 44}, inside ? Yellow : Cream, 2, 3);
		ui.Text(line1, x - ui.Width(line1, 13, Jp) * .5f, y - 41, 13, {.35f, .35f, .35f, 1}, Jp);
		ui.Text(line2, x - ui.Width(line2, 17, Jp) * .5f, y - 24, 17, Black, Jp);
	}
	// 右の操作の札
	const int page = Controls::Key(VK_SHIFT) ? 1 : 0;
	std::vector<std::string> lines;
	lines.push_back("F1  武器を作り直す (全部の物から)");
	lines.push_back(
	    "PageUp / PageDown  強化 全体 Lv" + std::to_string(lab.boost) + " / " + std::to_string(CraftLevels));
	lines.push_back(page ? "1〜0 (Shift)  変身 2 ページ目" : "1〜0  変身 (Shift で次の 10 個)");
	for (int k = 0; k < 10; k += 2) {
		const auto key = [&](int i) {
			return std::to_string((i + 1) % 10) + " " + BattleActionName(kAbilities[page][i]);
		};
		lines.push_back("   " + key(k) + "    " + key(k + 1));
	}
	lines.push_back("後ろの輪に入って F  ギミックの場所へ");
	lines.push_back("積み木は壊れてもしばらくすると戻る");
	float w = 0;
	for (const auto& line : lines)
		w = std::max(w, ui.Width(line, 15, Jp));
	w += 28;
	const float x = 1280 - 24 - w, top = 112, h = 40 + 22 * float(lines.size());
	Plate(ui, {x, top, w, h}, Cream, 3, 4);
	ui.TextMid("デバッグ実験室", x + 14, top + 18, 20, Red, Jp);
	for (size_t i = 0; i < lines.size(); ++i)
		ui.Text(lines[i], x + 14, top + 34 + 22 * float(i), 15, Black, Jp);
	// 知らせ (強化のレベル・使った能力)
	if (labNoticeAge_ > 0 && !labNotice_.empty()) {
		const float nw = ui.Width(labNotice_, 24, Jp) + 40;
		ui.MultiplyAlpha(std::min(1.f, labNoticeAge_ * 2));
		Plate(ui, {640 - nw * .5f, 520, nw, 44}, Yellow, 3, 4);
		ui.TextMid(labNotice_, 640 - nw * .5f + 20, 542, 24, Black, Jp);
		ui.MultiplyAlpha(1 / std::max(.01f, std::min(1.f, labNoticeAge_ * 2)));
	}
}

// ---- ギミックの場所 ----
// 入ったとき: 時間を止める大きさ (2 番目の目標) にして、変形を全部使えるようにし、選んだ種類のギミックの輪に立つ
void ChronoSystem::StartLabGimmicks(entt::registry& r) {
	if (life_.bodies.empty())
		return;
	const auto& stage = CurrentDevourStage();
	auto& body = life_.bodies[0];
	body.mass = DevourGoalMass(stage, stage.goals[std::min<size_t>(1, stage.goals.size() - 1)]);
	devourTutorial_.step = -1;
	body.tireUnlocked = body.vacuumUnlocked = body.springUnlocked = body.hydrantUnlocked = body.signalUnlocked = true;
	devourItemReady_ = true;
	labGimmick_ = 0;
	for (size_t i = 0; i < gimmicks_.size(); ++i)
		if (int(gimmicks_[i].kind) == DebugLab().gimmickKind) {
			labGimmick_ = int(i);
			break;
		}
	if (!gimmicks_.empty())
		WarpToGimmick(r, labGimmick_);
}

// その番号のギミックの輪の真ん中へ移る (体の粒子とカメラも置き直す)
void ChronoSystem::WarpToGimmick(entt::registry& r, int index) {
	if (gimmicks_.empty() || life_.bodies.empty())
		return;
	labGimmick_ = (index % int(gimmicks_.size()) + int(gimmicks_.size())) % int(gimmicks_.size());
	if (GimmickRiding())
		EndGimmickRide(false);
	const auto& g = gimmicks_[size_t(labGimmick_)];
	auto& body = life_.bodies[0];
	body.at = V{g.at.x, g.at.y + 1.25f, g.at.z};
	body.velocity = {};
	body.engulfPoint = body.grabOrigin = body.at;
	body.grabs.clear();
	if (auto* t = r.try_get<TransformComponent>(player_))
		t->translate = Write(body.at);
	if (auto* p = r.try_get<Player>(player_))
		p->velocity = {};
	V face = g.face;
	face.y = 0;
	if (Length(face) > .01f) {
		body.forward = Unit(face);
		yaw_ = std::atan2(face.x, face.z);
	}
	cameraReady_ = false;
	lifeReseed_ = true;
	labNotice_ = g.name;
	labNoticeAge_ = 2;
}

// ギミックの場所の毎フレーム: 時間を止め、変形をいつでも使えるようにする。キーで移る・やり直す・戻る。作り直したら true
bool ChronoSystem::TickLabGimmicks(entt::registry& r, GameContext& ctx) {
	devourClock_.left = CurrentDevourStage().time;
	devourItemReady_ = true;
	labNoticeAge_ = std::max(0.f, labNoticeAge_ - ctx.dt);
	if (!ctx.input)
		return false;
	if (ctx.input->Trigger(DIK_F2)) {
		SwitchLab(r, false, -1, -1);
		return true;
	}
	if (ctx.input->Trigger(DIK_F5)) {
		const int kind = gimmicks_.empty() ? -1 : int(gimmicks_[size_t(labGimmick_)].kind);
		SwitchLab(r, true, devourStage_, kind);
		return true;
	}
	if (ctx.input->Trigger(DIK_F3))
		WarpToGimmick(r, labGimmick_ - 1);
	if (ctx.input->Trigger(DIK_F4))
		WarpToGimmick(r, labGimmick_ + 1);
	return false;
}

void ChronoSystem::DrawLabGimmicksUI(GameContext& ctx) {
	using namespace UI::Scale;
	if (!LabGimmicks())
		return;
	UI::Canvas ui(ctx.renderer, ctx.viewportSize.x, ctx.viewportSize.y);
	std::vector<std::string> lines;
	lines.push_back("F2  実験室へ戻る");
	lines.push_back("F3 / F4  前 / 次のギミックへ");
	lines.push_back("F5  ギミックをやり直す (作り直す)");
	lines.push_back("1〜4  ハンマー・タイヤ・掃除機・ばね");
	lines.push_back("輪の中で左クリック  ギミックを始める");
	if (!gimmicks_.empty())
		lines.push_back(
		    "いま " + std::to_string(labGimmick_ + 1) + " / " + std::to_string(gimmicks_.size()) + "  " +
		    gimmicks_[size_t(labGimmick_)].name);
	float w = 0;
	for (const auto& line : lines)
		w = std::max(w, ui.Width(line, 15, Jp));
	w += 28;
	const float x = 1280 - 24 - w, top = 112, h = 40 + 22 * float(lines.size());
	Plate(ui, {x, top, w, h}, Cream, 3, 4);
	ui.TextMid("ギミックの場所 (" + CurrentDevourStage().name + ")", x + 14, top + 18, 20, Red, Jp);
	for (size_t i = 0; i < lines.size(); ++i)
		ui.Text(lines[i], x + 14, top + 34 + 22 * float(i), 15, Black, Jp);
	if (labNoticeAge_ > 0 && !labNotice_.empty()) {
		const float nw = ui.Width(labNotice_, 24, Jp) + 40;
		Plate(ui, {640 - nw * .5f, 520, nw, 44}, Yellow, 3, 4);
		ui.TextMid(labNotice_, 640 - nw * .5f + 20, 542, 24, Black, Jp);
	}
}

} // namespace Game
