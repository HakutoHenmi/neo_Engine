// DevourBattle.cpp
// 変形チャレンジ (吸収のあとの第 2 フェーズ。ChronoSystem の一部)。規則は Chrono/ChallengeRules.h
//  - 成長 (吸収) とチャレンジでステージの制限時間を分け合う。長押しか残り 30 秒でチャレンジへ移り、残り時間で挑む
//  - 準備フェーズで吸収した物は「袋」に入る。チャレンジが始まる前に、袋の物から変形武器を作って使う (WeaponCraft.cpp)
//  - 物ごとに能力がある (collection.json の action。省略は battle の分類の動き)。投げる以外は変形する
//  - 物を使っても体は縮まない。大きさは威力 (BattlePower) になる
//  - 時間が来たら終わり。こわした数を自己ベストとして残し、次のステージへはいつでも進める。結果画面の L / B でチャレンジだけやり直せる
// 操作: WASD / 左スティックで移動、マウス / 右スティックで向き、左クリック / RT で撃つ
// 規則は Chrono/DevourBattleRules.h、物の能力は collection.json の battle / action、能力の形は Chrono/DevourGimmickRules.h
#include "DevourBattleShared.h"

namespace Game {

// 戦闘を使うか: 従来の進行を確かめる自動テストと計測では、時間切れからそのまま結果画面へ進む
bool ChronoSystem::BattleEnabled() {
	if (HasArg(L"--devour-battle") || HasArg(L"--slime-life-exit-gate") || QuickChallenge().active || DebugLab().active)
		return true;
	return !HasArg(L"--slime-life-smoke") && !HasArg(L"--load-profile-auto");
}

// 吸収が終わった体と袋を覚え、建物を戻して戦闘の始まりの演出へ
void ChronoSystem::StartDevourBattle(entt::registry& r, int rank) {
	auto& b = battle_;
	auto& body = life_.bodies[0];
	// 準備フェーズの終わりにまだ体に入りきっていない成長は、ここで体に足してから大きさを覚える
	body.mass = std::min(LifeMaxMass, body.mass + std::max(0.f, body.pendingGrowth));
	body.pendingGrowth = 0;
	b.startAt = body.at;
	b.startForward = body.forward;
	b.startMass = body.mass;
	b.unit = BattleUnitAt(body.mass);
	b.rank = rank;
	// チャレンジ: ステージを始めるときに決めたもの。時間は成長の残り (やり直しも同じ時間)
	b.challenge = challenge_;
	b.challengeTime = ChallengeTimeFor(devourClock_.left);
	// 戦う場所: マップの外 (+x の側) に置いた専用の広い平らなステージへ飛ばす
	BuildBattleArena(r);
	b.startAt = b.arenaAt + V{0, 1.25f, 0};
	b.startForward = {0, 0, 1};
	// 吸収した物を種類ごとに袋へ入れる (建物は使えない。戦闘で街に戻す)
	b.startBag.clear();
	for (const auto& eaten : devourEaten_) {
		bool building = false;
		const BattleAction action = ActionOfId(eaten.id, building);
		if (building)
			continue;
		auto bag =
		    std::find_if(b.startBag.begin(), b.startBag.end(), [&](const BattleBag& x) { return x.id == eaten.id; });
		if (bag == b.startBag.end()) {
			b.startBag.push_back({eaten.id, action, 0, {}});
			bag = b.startBag.end() - 1;
		}
		bag->items.push_back(
		    {eaten.visual, eaten.id, eaten.gain > 0 ? eaten.gain : DevourReward(eaten.radius), eaten.radius});
	}
	// 小さい物 (collection.json の bundle) は bundle 個ずつ束にして 1 回分にする。縮む量は束の合計 (1 回の上限はある)。引く重みは束の数
	for (auto& bag : b.startBag) {
		const int index = Collection::IndexOf(bag.id);
		const int bundle = index < 0 ? 1 : Collection::Entries()[size_t(index)].bundle;
		if (bundle > 1) {
			std::vector<BattleItem> bundled;
			for (size_t i = 0; i < bag.items.size(); i += size_t(bundle)) {
				BattleItem item = bag.items[i];
				for (size_t k = i + 1; k < std::min(bag.items.size(), i + size_t(bundle)); ++k) {
					item.gain += bag.items[k].gain;
					item.radius = std::max(item.radius, bag.items[k].radius);
				}
				bundled.push_back(item);
			}
			bag.items = std::move(bundled);
		}
		bag.absorbed = int(bag.items.size());
	}
	// 変形武器は新しいチャレンジごとに作り直す (やり直しでは同じ武器のまま)
	b.crafted = false;
	// 部屋: 残すのは家具 (机・こたつ・ベッドなど、吸収できない物) だけ。吸収しきれなかった小物は片付ける
	// (家具は吸収の対象の一覧 life_.props に入っていないので、一覧に残っている物を全部消せばよい。積み木の壁も道が開く)
	if (CurrentDevourStage().map == "room") {
		for (size_t i = 0; i < life_.props.size(); ++i)
			if (life_.props[i].active)
				DevourRemoveProp(r, i);
		// 部屋のギミック (だるま落としなど) の看板・床の輪・部品も隠し、看板の土台の坂と作動範囲の光の膜も消す (戦闘では使わない)
		auto hide = [&](uint32_t visual) {
			if (visual == 0xffffffffu)
				return;
			auto e = entt::entity(visual);
			if (r.valid(e))
				if (auto* mr = r.try_get<MeshRendererComponent>(e))
					mr->enabled = false;
		};
		for (const auto& g : gimmicks_) {
			hide(g.sign);
			hide(g.ring);
			hide(g.extra);
			for (uint32_t part : g.parts)
				hide(part);
			for (uint32_t reward : g.rewards)
				hide(reward);
		}
		gimmickSigns_.clear();
	}
	// 吸収で飲んだ建物を街に戻す (見た目と通れなさ。もう飲めない)
	b.buildings.clear();
	for (size_t i = 0; i < life_.props.size(); ++i) {
		auto& prop = life_.props[i];
		if (prop.visual == 0xffffffffu)
			continue;
		auto e = entt::entity(prop.visual);
		if (!r.valid(e))
			continue;
		const auto* name = r.try_get<NameComponent>(e);
		if (!name)
			continue;
		bool building = false;
		ActionOfId(Collection::KeyOfName(name->name), building);
		if (!building)
			continue;
		if (!prop.active)
			if (auto* mr = r.try_get<MeshRendererComponent>(e))
				mr->enabled = true;
		prop.active = false;
		b.buildings.push_back(i);
	}
	BeginBattleFight(r);
}

// 専用の広いステージを作る: マップの外に平らな床 (積み木の街では隠す。確認用の平らな配置で使う)。やり直しでは作り直さない
void ChronoSystem::BuildBattleArena(entt::registry& r) {
	auto& b = battle_;
	const auto& stage = CurrentDevourStage();
	b.arenaRadius = battle_.unit * BattleArenaUnits;
	// マップの範囲 (吸収の対象の物の位置) の +x の端から、半径の数倍離す
	float maxX = -1e9f, minZ = 1e9f, maxZ = -1e9f;
	for (const auto& prop : life_.props) {
		maxX = std::max(maxX, prop.at.x);
		minZ = std::min(minZ, prop.at.z);
		maxZ = std::max(maxZ, prop.at.z);
	}
	if (maxX < -1e8f) {
		maxX = life_.bodies[0].at.x;
		minZ = maxZ = life_.bodies[0].at.z;
	}
	// (積み木の街は広いので、街の柵の外に元の部屋や町が見えないよう、ずっと遠く (BattleArenaFar) に置く。普段の描く範囲の外になる)
	b.arenaAt = {
	    maxX + std::max(b.arenaRadius * BattleArenaGap, (ChallengeBlocksHalf + BattleArenaFar) * battle_.unit), 0,
	    (minZ + maxZ) * .5f};
	if (r.valid(battleArenaEntity_))
		return;
	const float R = b.arenaRadius, floorHalf = R * 1.6f;
	auto make = [&](const char* name, const std::vector<std::array<V, 2>>& list, V color) {
		CityParts::CityBuilder builder;
		for (const auto& box : list)
			builder.Box(CityParts::CityMetal, box[0], box[1]);
		auto& g = builder.geometry[CityParts::CityMetal];
		auto e = r.create();
		r.emplace<NameComponent>(e, name);
		r.emplace<TransformComponent>(e).scale = {1, 1, 1};
		auto& mr = r.emplace<MeshRendererComponent>(e);
		mr.modelHandle = Engine::Renderer::GetInstance()->CreateDynamicMesh(g.vertices, g.indices);
		mr.textureHandle = white_;
		mr.extraTextureHandles = lowMaps_;
		mr.shaderName = "LowpolySurface";
		mr.useCubemap = false;
		mr.color = {color.x, color.y, color.z, 1};
		return e;
	};
	const V c = b.arenaAt;
	battleArenaEntity_ = make(
	    "Chrono Battle floor", {{V{c.x - floorHalf, -4, c.z - floorHalf}, V{c.x + floorHalf, 0, c.z + floorHalf}}},
	    stage.battleColor);
}

// 戦闘の中身を始めから (やり直しもここ)
void ChronoSystem::BeginBattleFight(entt::registry& r) {
	auto& b = battle_;
	auto& body = life_.bodies[0];
	body.at = b.startAt;
	body.forward = b.startForward;
	body.mass = b.startMass;
	body.velocity = {};
	body.air = 0;
	// 準備フェーズの取り込み中に時間切れになると、触手 (grabs) が元のマップの物へ伸びたまま残る。行動と体のひずみも全部戻す
	body.action = LifeAction::Idle;
	body.grabs.clear();
	body.target = 0xffffffffu;
	body.committed = false;
	body.actionAge = 0;
	body.pendingGrowth = 0;
	body.liquidForward = body.previousForward = body.forward;
	body.engulfPoint = body.grabOrigin = body.at;
	body.flowShape = {};
	body.fluidOffset = {};
	body.coreLead = {};
	body.coreVelocity = {};
	body.aspect = 1;
	body.aspectVelocity = 0;
	body.dome = 0;
	body.motion = 0;
	// 飛びかかりの途中だった場合も止める (元のマップの目標へ体を引っぱり続けないように)
	devourBiteAge_ = -1;
	// 吸い込み中だった物 (devourSucks_) は、元のマップの位置から体へ液体の腕を伸ばして描くので、残ると準備のステージから体が伸びて見える。
	// 戦闘では吸い込みを進めないので全部やめる。水鉄砲の水も消す
	devourSucks_.clear();
	devourSucking_ = false;
	devourSuckClock_ = 0;
	gimmickJets_.clear();
	// 準備フェーズの変形とギミックも全部やめる。残すと、チャレンジのステージへ飛んだあとも
	//  - ギミックに乗ったまま: カメラが元のマップのギミックを映し続け (GimmickCameraSubject)、体は道具の形のまま
	//  - 消火栓の水・飛び散ったしずく: 元のマップの位置が流体の描く範囲に入り、遠く離れたステージまでの巨大な範囲になって体が描けなくなる
	//  - 変形 (タイヤ・掃除機など) の武器の状態・バネで跳んでいる途中・ヘリコプター: 戦闘では進めないので、そのまま固まる
	// その結果スライムが画面から消えたままになっていた
	if (GimmickRiding())
		EndGimmickRide(false);
	ResetHose();
	devourHeli_ = {};
	devourHop_ = {};
	devourHopCooldown_ = 0;
	devourSplashes_.clear();
	devourMorphLeft_ = 0;
	devourStun_ = 0;
	body.weapon = {};
	body.springStretch = 1;
	body.tireSpin = 0;
	life_.tackleTime = 0;
	life_.chargeLocked = false;
	++life_.revision;
	// 遠くへ飛ぶので、体の粒子を新しい位置に置き直し、カメラもすぐ追いつかせる
	if (auto* t = r.try_get<TransformComponent>(player_))
		t->translate = Write(body.at);
	cameraReady_ = false;
	lifeReseed_ = true;
	b.bag = b.startBag;
	// 確認用: --devour-battle-item=id の物は、袋の中で 40 個に増やす (ステージに少ししか無い物の能力も続けて試せるように)
	{
		const std::string forced = ArgText(L"--devour-battle-item=");
		if (!forced.empty())
			for (auto& bag : b.bag)
				if (bag.id == forced && !bag.items.empty())
					while (bag.items.size() < 40)
						bag.items.push_back(bag.items.front());
	}
	b.time = b.challengeTime;
	if (const wchar_t* arg = wcsstr(GetCommandLineW(), L"--devour-battle-time="))
		b.time = std::max(10.f, float(_wtof(arg + 21)));
	b.phase = BattleStep::Intro;
	b.intro = 0;
	b.clock = 0;
	b.overAge = 0;
	b.cooldown = 0;
	b.guard = 0;
	b.combo = 0;
	b.comboClock = 0;
	b.timeBonus = 0;
	b.newBest = false;
	b.matrix = {};
	b.matrix.active = HasArg(L"--challenge-matrix");
	weaponCheck_.active = HasArg(L"--weapon-check");
	b.impactMemo.clear();
	b.tally = {};
	b.impactCheck = HasArg(L"--challenge-impact-check");
	b.checkNext = 0;
	b.checkClock = .5f;
	if (b.impactCheck)
		b.time = float(int(BattleAction::Count)) * BattleImpactCheckStep + 7;
	{
		auto best = challengeBests_.find(ChallengeBestKey(CurrentDevourStage().id, b.challenge));
		b.best = best == challengeBests_.end() ? 0 : best->second;
	}
	b.regen = b.fluff = 0;
	b.toolShape = 0;
	b.toolAge = b.toolLeft = 0;
	b.abilityLeft = 0;
	b.abilityHitAt = -1;
	b.velocity = {};
	b.previousFire = true;
	b.shots.clear();
	b.crackRuns.clear();
	b.fx.clear();
	b.placed.clear();
	b.pops.clear();
	b.spent = 0;
	b.message.clear();
	b.messageAge = 0;
	// 物のスロットを袋から埋める (最初はルーレットなし)。最初は物の入った一番前のスロットを選ぶ (無ければ飴玉)
	// (配置を決めてから、その配置のステージを見せる)
	BuildChallenge();
	ShowChallengeStage(r);
	// 積み木の街は手前の広場の真ん中から始める
	b.fallSpeed = 0;
	if (BlocksStageActive()) {
		body.at = ArenaPoint(0, ChallengeBlocksStartZ) + V{0, ChallengeBodyGround, 0};
		// 確認用: --blocks-start-bowl で、すり鉢の真ん中の上 (縁と同じ場の床の高さ) から始め、くぼみの底へ落とす
		// (変形の形が体と一緒にくぼみへ下りるかを見るため)
		if (wcsstr(GetCommandLineW(), L"--blocks-start-bowl") && !Chrono::Land().bowls.empty()) {
			body.at = ArenaPoint(Chrono::Land().bowls[0].x, Chrono::Land().bowls[0].z);
			body.at.y = battle_.arenaAt.y + ChallengeBodyGround;
		}
		body.engulfPoint = body.grabOrigin = body.at;
		if (auto* t = r.try_get<TransformComponent>(player_))
			t->translate = Write(body.at);
	}
	// 変形武器: 回数と待ちを戻す。まだ作っていなければ (新しいチャレンジ) 作る画面を開く
	b.weapon.cool = 0;
	b.weaponShape = 0;
	b.weaponForm = 0;
	// (デバッグ実験室: 時間は無し。前に作った武器があれば作り直す)
	if (LabActive())
		StartLabFight();
	else if (!b.crafted)
		OpenWeaponCraft();
	++b.tries;
	StartChallengeLog();
	lifeHitStop_ = 0;
	V facing = body.forward;
	facing.y = 0;
	if (Length(facing) > .01f)
		yaw_ = std::atan2(facing.x, facing.z);
	pitch_ = .22f;
	Music::Play(Music::Battle);
}

// 結果画面から戦闘だけやり直す
void ChronoSystem::RetryDevourBattle(entt::registry& r) {
	for (auto e : resultHidden_)
		if (r.valid(e) && r.all_of<MeshRendererComponent>(e))
			r.get<MeshRendererComponent>(e).enabled = true;
	resultHidden_.clear();
	finished_ = won_ = false;
	finishAge_ = 0;
	resultCameraAge_ = 0;
	resultMeasured_ = false;
	resultScreenSet_ = false;
	BeginBattleFight(r);
}

// 積み木を 1 個こわした: コンボをつなぎ、その場所に「+1」を浮かべる。時間が終わったあとは出さない
void ChronoSystem::ShowBlockBroken(V at, const std::string& label) {
	auto& b = battle_;
	if (b.phase != BattleStep::Fight)
		return;
	b.combo = b.comboClock > 0 ? b.combo + 1 : 1;
	b.comboClock = ChallengeComboWindow;
	b.pops.push_back({at, label.empty() ? std::string("+1") : label + " +1", 0, {1, .85f, .3f, 1}});
}

// ---- 衝撃 (能力の当たり) ----
// 衝撃を受ける相手の一覧: チャレンジの物
const std::vector<BattleTarget>& ChronoSystem::CollectBattleTargets() const {
	static const std::vector<BattleTarget> none;
	// (変形武器を作る画面の見本の撃ち方は、相手を持たない: 隠してあるチャレンジの物を狙わない)
	if (battle_.phase == BattleStep::Craft)
		return none;
	auto& out = targetCache_;
	if (targetCacheFrame_ == battleFrame_)
		return out;
	targetCacheFrame_ = battleFrame_;
	out.clear();
	out.reserve(battle_.blocks.size());
	// 積み木 (硬い積み木は重い相手)
	for (const auto& blk : battle_.blocks)
		if (blk.alive)
			out.push_back(
			    {BattleTargetKind::Block, blk.id, blk.at, blk.size * .6f, blk.type == BlockType::Hard, false});
	// 横の升目に分ける (升は unit の 4 倍)
	targetCellStart_.clear();
	targetCellItems_.clear();
	targetGridW_ = targetGridH_ = 0;
	targetMaxRadius_ = 0;
	if (!out.empty()) {
		float x0 = 1e30f, z0 = 1e30f, x1 = -1e30f, z1 = -1e30f;
		for (const auto& t : out) {
			x0 = std::min(x0, t.at.x);
			z0 = std::min(z0, t.at.z);
			x1 = std::max(x1, t.at.x);
			z1 = std::max(z1, t.at.z);
			targetMaxRadius_ = std::max(targetMaxRadius_, t.radius);
		}
		targetGridCell_ = std::max(battle_.unit * 4, 1e-3f);
		targetGridX_ = x0;
		targetGridZ_ = z0;
		targetGridW_ = std::clamp(int((x1 - x0) / targetGridCell_) + 1, 1, 1024);
		targetGridH_ = std::clamp(int((z1 - z0) / targetGridCell_) + 1, 1, 1024);
		auto cellOf = [&](const BattleTarget& t) {
			const int cx = std::clamp(int((t.at.x - x0) / targetGridCell_), 0, targetGridW_ - 1),
			          cz = std::clamp(int((t.at.z - z0) / targetGridCell_), 0, targetGridH_ - 1);
			return cz * targetGridW_ + cx;
		};
		targetCellStart_.assign(size_t(targetGridW_ * targetGridH_ + 1), 0);
		for (const auto& t : out)
			++targetCellStart_[size_t(cellOf(t)) + 1];
		for (size_t c = 1; c < targetCellStart_.size(); ++c)
			targetCellStart_[c] += targetCellStart_[c - 1];
		targetCellItems_.resize(out.size());
		std::vector<int> fill(targetCellStart_.begin(), targetCellStart_.end() - 1);
		for (int i = 0; i < int(out.size()); ++i)
			targetCellItems_[size_t(fill[size_t(cellOf(out[size_t(i)]))]++)] = i;
	}
	return out;
}

void ChronoSystem::BattleTargetsNear(float x0, float z0, float x1, float z1, std::vector<int>& out) const {
	out.clear();
	if (targetGridW_ <= 0)
		return;
	const float r = targetMaxRadius_;
	const int cx0 = std::max(0, int(std::floor((x0 - r - targetGridX_) / targetGridCell_))),
	          cz0 = std::max(0, int(std::floor((z0 - r - targetGridZ_) / targetGridCell_))),
	          cx1 = std::min(targetGridW_ - 1, int(std::floor((x1 + r - targetGridX_) / targetGridCell_))),
	          cz1 = std::min(targetGridH_ - 1, int(std::floor((z1 + r - targetGridZ_) / targetGridCell_)));
	for (int cz = cz0; cz <= cz1; ++cz)
		for (int cx = cx0; cx <= cx1; ++cx) {
			const size_t c = size_t(cz * targetGridW_ + cx);
			for (int k = targetCellStart_[c]; k < targetCellStart_[c + 1]; ++k)
				out.push_back(targetCellItems_[size_t(k)]);
		}
	std::sort(out.begin(), out.end());
}

bool ChronoSystem::NearestBattleTarget(
    V from, float maxDistance, BattleTarget& out, const std::vector<uint32_t>* exclude) const {
	float best = maxDistance;
	bool found = false;
	const auto& targets = CollectBattleTargets();
	if (targets.empty() || targetGridW_ <= 0)
		return false;
	// 横の升目を、from のある升から外へ 1 周ずつ調べる (積み木の街には 2 万個ほどあり、弾ごとに全部を見ると重い)。
	// k 周目まで調べたあとに残る相手は、横に k 升ぶん (k * 升の大きさ) より遠いので、それより近い相手が見つかっていれば終わる
	const float cell = targetGridCell_;
	const int cx = int(std::floor((from.x - targetGridX_) / cell)),
	          cz = int(std::floor((from.z - targetGridZ_) / cell));
	// (from が升目の外でも、升目の一番遠い角まで回れば全部を見たことになる)
	const int kMax =
	    std::max({std::abs(cx), std::abs(cz), std::abs(targetGridW_ - 1 - cx), std::abs(targetGridH_ - 1 - cz)});
	auto visit = [&](int x, int z) {
		if (x < 0 || z < 0 || x >= targetGridW_ || z >= targetGridH_)
			return;
		const size_t c = size_t(z * targetGridW_ + x);
		for (int k = targetCellStart_[c]; k < targetCellStart_[c + 1]; ++k) {
			const auto& t = targets[size_t(targetCellItems_[size_t(k)])];
			const float d = Length(t.at - from);
			if (d >= best)
				continue;
			if (exclude && std::find(exclude->begin(), exclude->end(), t.id) != exclude->end())
				continue;
			best = d;
			out = t;
			found = true;
		}
	};
	for (int ring = 0; ring <= kMax; ++ring) {
		if (ring == 0)
			visit(cx, cz);
		else {
			for (int x = cx - ring; x <= cx + ring; ++x) {
				visit(x, cz - ring);
				visit(x, cz + ring);
			}
			for (int z = cz - ring + 1; z <= cz + ring - 1; ++z) {
				visit(cx - ring, z);
				visit(cx + ring, z);
			}
		}
		// (次の周の相手は、横に ring 升ぶんより遠い)
		if (best <= float(ring) * cell)
			break;
	}
	return found;
}

// 衝撃を出す: 形に入った相手それぞれに効き目を与える。数え方 (確認用) も残す
int ChronoSystem::EmitBattleImpact(
    GameContext& ctx, const BattleImpact& impact, std::vector<BattleTarget>* touched,
    const std::vector<uint32_t>* exclude) {
	auto& b = battle_;
	// (作る画面の見本の撃ち方は、何にも効かない: チャレンジの物を始まる前に壊さない)
	if (b.phase == BattleStep::Craft)
		return 0;
	const size_t a = std::min(size_t(impact.action), size_t(BattleAction::Count) - 1);
	++b.tally.emitted[a];
	++b.tally.effects[a][size_t(impact.effect)];
	int count = 0;
	// 衝撃の範囲を囲む横の四角の近くの相手だけを調べる (積み木の街には 9000 個ほどある)
	const auto& targets = CollectBattleTargets();
	std::vector<int> nearby;
	{
		const Vec from = impact.at;
		float x0 = from.x, z0 = from.z, x1 = from.x, z1 = from.z, grow = impact.reach;
		if (impact.shape == ImpactShape::Segment) {
			x0 = std::min(from.x, impact.to.x);
			x1 = std::max(from.x, impact.to.x);
			z0 = std::min(from.z, impact.to.z);
			z1 = std::max(from.z, impact.to.z);
			grow = impact.width;
		} else if (impact.shape == ImpactShape::Strip)
			grow = std::max(impact.reach, impact.back) + impact.width;
		BattleTargetsNear(x0 - grow, z0 - grow, x1 + grow, z1 + grow, nearby);
	}
	for (int index : nearby) {
		const auto& t = targets[size_t(index)];
		if (impact.limit > 0 && count >= impact.limit)
			break;
		if (impact.only != 0 && t.id != impact.only)
			continue;
		if (exclude && std::find(exclude->begin(), exclude->end(), t.id) != exclude->end())
			continue;
		if ((impact.spareBig && t.big) || (impact.onlyFree && t.stopped))
			continue;
		if (!BattleImpactTouches(impact, t.at, t.radius))
			continue;
		// 同じ衝撃は、同じ相手に rehit 秒たつまで当てない
		BattleImpactMemo* memo = nullptr;
		if (impact.source != 0 && impact.rehit > 0) {
			for (auto& m : b.impactMemo)
				if (m.source == impact.source && m.target == t.id)
					memo = &m;
			if (memo && memo->left > 0)
				continue;
		}
		bool hit = false;
		switch (t.kind) {
		case BattleTargetKind::Block: {
			const size_t k = size_t(t.id - ChallengeBlockIdBase);
			if (k < b.blocks.size())
				hit = ApplyImpactToBlock(ctx, b.blocks[k], impact);
			break;
		}
		}
		if (!hit)
			continue;
		if (impact.source != 0 && impact.rehit > 0) {
			if (memo)
				memo->left = impact.rehit;
			else
				b.impactMemo.push_back({impact.source, t.id, impact.rehit});
		}
		++count;
		if (touched)
			touched->push_back(t);
		if (impact.label)
			b.pops.push_back({t.at + V{0, t.radius, 0}, impact.label, 0, ActionColor(impact.action)});
	}
	if (count > 0)
		++b.tally.touched[a];
	return count;
}

// 全部の能力の衝撃の数を書く (--challenge-impact-check)。一度も衝撃を出さなかった能力は missing に並べる
void ChronoSystem::WriteImpactCheck() const {
	const auto& b = battle_;
	std::filesystem::create_directories("tests/out");
	std::ofstream out("tests/out/challenge-impacts.txt");
	static constexpr const char* keys[] = {
	    "throw",   "ride",   "smash",  "guard",  "heal",  "heli", "water", "roll",   "spin",   "sword", "fly",
	    "spring",  "vacuum", "rc",     "fu",     "kyo",   "kei",  "gin",   "kin",    "kaku",   "hi",    "ou",
	    "marbles", "tower",  "domino", "paint",  "decoy", "coin", "disc",  "bounce", "homing", "fan",   "pierce",
	    "pause",   "read",   "cage",   "sticky", "erase", "tea",  "roly",  "beckon", "brew",   "fluff", "smell"};
	static_assert(std::size(keys) == size_t(BattleAction::Count));
	std::string missing;
	int ok = 0;
	out << "step=" << BattleImpactCheckStep << '\n';
	for (size_t a = 0; a < size_t(BattleAction::Count); ++a) {
		out << keys[a] << " emitted=" << b.tally.emitted[a] << " touched=" << b.tally.touched[a] << " effects=";
		bool first = true;
		for (size_t k = 0; k < size_t(ImpactEffect::Count); ++k)
			if (b.tally.effects[a][k]) {
				out << (first ? "" : ",") << ImpactEffectName(ImpactEffect(k)) << ':' << b.tally.effects[a][k];
				first = false;
			}
		out << '\n';
		if (b.tally.emitted[a] > 0)
			++ok;
		else
			missing += std::string(missing.empty() ? "" : ",") + keys[a];
	}
	out << "summary emitted=" << ok << "/" << int(BattleAction::Count)
	    << " missing=" << (missing.empty() ? "none" : missing) << '\n';
}

} // namespace Game
