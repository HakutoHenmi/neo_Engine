// ChallengeBlocks.cpp
// 変形チャレンジの物 (ChronoSystem の一部)。今は「積み木クラッシャー」(規則と配置は Chrono/ChallengeRules.h)。
//  - 積み木は能力の衝撃 (BattleImpact) を受けて壊れる。効き目ごとに反応が違うので、44 種のどの能力でも何かが起きる
//      当てる: 削る (硬い積み木は弱い当たりが効かない)・引き寄せる: 吸い寄せて回収 (硬い積み木は動かない)・押し出す (においの雲): 少しずつ削る
//      止める: 当たりがあれば削る。無ければひび (まんが)・弱らせる: ひび・やけど: 硬さを無視して少しずつ削る・閉じ込める: そのまま回収
//      場所に置く: 色ぬりの床の上の積み木はこわれやすくなる
//  - 下の積み木が無くなると、上の積み木は落ちて次の支えに乗る
//  - どのチャレンジでも同じ、自分に効く能力 (ApplyChallengeSelf): 回復で時間が増える・リモコンで時計が止まる・守る/だるまで体当たり
//  - 専用の立体ステージ「積み木の街」(形と配置は Chrono/BlocksLandRules.h、見た目と体の止め方は ChallengeBlocksLand.cpp)。
//    低い所からの短い当たりは、崖の上の積み木に届かない
#include "ChallengeBlocksShared.h"

namespace Game {
namespace {
std::mt19937& BlockRandom() {
	static std::mt19937 random{std::random_device{}()};
	return random;
}
float BR(float low, float high) {
	return std::uniform_real_distribution<float>(low, high)(BlockRandom());
}
} // namespace

// 積み木の街か (積み木クラッシャーで、専用ステージの配置のとき)
bool ChronoSystem::BlocksStageActive() const {
	const auto& b = battle_;
	return b.arenaRadius > 0 && b.challenge == ChallengeKind::Blocks && b.blockPattern == ChallengeBlocksStagePattern;
}

// 結果を「こわした積み木の山」で見せるか: 積み木クラッシャーを遊んで (やり直しも含む) 終わったとき
bool ChronoSystem::BlocksPileResult() const {
	const auto& b = battle_;
	return devour_ && finished_ && b.tries > 0 && b.challenge == ChallengeKind::Blocks;
}
int ChronoSystem::BlocksPileCount() const {
	const auto& b = battle_;
	return b.broken[0] + b.broken[1] + b.broken[2];
}
// こわした積み木を、山に積む順に並べる (普通と硬いを先に、金を最後に。色は場で見えていた色)
void ChronoSystem::BlocksPileBlocks(std::vector<Engine::Vector4>& colors, std::vector<bool>& gold) const {
	colors.clear();
	gold.clear();
	for (int pass = 0; pass < 2; ++pass)
		for (const auto& blk : battle_.blocks)
			if (!blk.alive && (blk.type == BlockType::Gold) == (pass == 1)) {
				colors.push_back(BlockColor(blk.type, blk.id, blk.color));
				gold.push_back(pass == 1);
			}
}

// チャレンジの場の位置 (unit を単位にした、場の真ん中からの x,z と床からの高さ)
Vec ChronoSystem::ArenaPoint(float x, float z, float y) const {
	const float u = battle_.unit;
	V at = battle_.arenaAt + V{x * u, 0, z * u};
	at.y = InkGround(at) + y * u;
	return at;
}

// チャレンジの物を作る (始めるときとやり直しのとき)。配置はふだん積み木の街 (--challenge-pattern=番号 で平らな場の配置も選べる)
void ChronoSystem::BuildChallenge() {
	auto& b = battle_;
	b.blocks.clear();
	b.debris.clear();
	b.broken = {};
	InvalidateBattleTargets();
	// 前の結果の積み木の山を片付ける (「チャレンジだけやり直す」では Reset を通らないので、残った山の広さ (宇宙まで積むととても広い) の中の
	// 積み木が描かれず、見えないのに壊せる積み木になる)
	pile_ = {};
	b.timeStop = b.heavy = 0;
	if (b.challenge != ChallengeKind::Blocks)
		return;
	// デバッグ実験室: 平らな場に、壊れても戻る積み木を並べる (DebugLab.cpp)
	if (LabActive()) {
		b.blockPattern = 0;
		BuildLabBlocks();
		return;
	}
	// (ふだんは専用の立体ステージ「積み木の街」。平らな場の配置 0〜3 は確認用)
	b.blockPattern = b.forcedPattern >= 0 ? b.forcedPattern : ChallengeBlocksStagePattern;
	if (const wchar_t* arg = wcsstr(GetCommandLineW(), L"--challenge-pattern="))
		b.blockPattern = std::clamp(_wtoi(arg + 20), 0, ChallengeBlockPatterns - 1);
	// ステージの種類: --blocks-land=id (city・candy・snow) か、タイトルの隠しコマンドの札で選んだ物。ふだんは積み木の街・お菓子の城・スノードームの村からランダム
	// (「チャレンジだけやり直す」(tries > 0) では選び直さず、同じステージのまま)
	if (b.tries == 0) {
		std::string forced;
		if (const wchar_t* at = wcsstr(GetCommandLineW(), L"--blocks-land="))
			for (at += 14; *at && *at != L' ' && *at != L'"'; ++at)
				forced += char(*at);
		if (!forced.empty()) {
			CurrentBlocksLand() = BlocksLandKind::City;
			for (int k = 0; k < BlocksLandKindCount; ++k)
				if (forced == BlocksLandId(BlocksLandKind(k)))
					CurrentBlocksLand() = BlocksLandKind(k);
		} else if (QuickChallenge().active)
			CurrentBlocksLand() = BlocksLandKind(std::clamp(QuickChallenge().land, 0, BlocksLandKindCount - 1));
		else
			CurrentBlocksLand() =
			    BlocksLandKind(std::uniform_int_distribution<int>(0, BlocksLandKindCount - 1)(BlockRandom()));
	}
	// 結果の景色のモデルは、ここで先に読んでおく (結果が始まったときに読むと、一瞬止まる)
	for (const char* id :
	     {"house_hiraya", "house_kawara", "house_tin", "my_house", "apartment", "danchi", "dagashiya", "sugi",
	      "ki_maru", "matsu", "kaki_no_ki", "sakura", "toybox", "minicar", "toy_ball", "daruma", "nuigurumi", "rc_car",
	      "toy_plane", "bowling_pin", "kei_car", "kumo_a", "kumo_b", "kumo_c",
	      // (ロケットの弾の見た目)
	      "rocket_nozzle", "rocket_tank", "rocket_nose"})
		LowModelOf(id);
	// (地球の絵はステージを始めたときに描き始めてある。ここで描き終わりを待って GPU へ送る。遊んでいる途中で送ると止まる)
	PreparePileWorld(true);
	const float u = b.unit, size = u * ChallengeBlockSize;
	const V center = b.arenaAt;
	const bool land = b.blockPattern == ChallengeBlocksStagePattern;
	if (land && wcsstr(GetCommandLineW(), L"--blocks-land-check"))
		WriteBlocksLandCheck();
	for (const auto& spot : land ? BlocksLandLayout() : ChallengeBlockLayout(b.blockPattern)) {
		ChallengeBlock blk;
		blk.id = ChallengeBlockIdBase + uint32_t(b.blocks.size());
		blk.type = spot.type;
		blk.color = spot.color;
		blk.size = size;
		blk.at = center + V{spot.x * u, 0, spot.z * u};
		// (積み木の街は、spot.y より下から始まる面の上: 橋の下・トンネルの中・塔の上を選べる)
		blk.at.y = (land ? center.y + Land().Support(spot.x, spot.z, spot.y) * u : InkGround(blk.at)) +
		           size * (.5f + float(spot.level));
		blk.hp = blk.maxHp = ChallengeBlockHp[int(spot.type)];
		b.blocks.push_back(blk);
	}
	// 確認用 (--challenge-pile-test=個数): 始めから、その個数の積み木をこわしたことにする (結果の山の見た目を決まった数で撮る)
	if (const wchar_t* arg = wcsstr(GetCommandLineW(), L"--challenge-pile-test=")) {
		const int want = std::min(_wtoi(arg + 22), int(b.blocks.size()));
		for (int i = 0; i < want; ++i) {
			auto& blk = b.blocks[size_t(i) * b.blocks.size() / size_t(std::max(want, 1))];
			if (!blk.alive)
				continue;
			blk.alive = false;
			++b.broken[size_t(blk.type)];
		}
	}
}

// 状況の文字 (HUD の左上の札の 3 行目)
std::string ChronoSystem::ChallengeStatus() const {
	const auto& b = battle_;
	if (b.challenge != ChallengeKind::Blocks)
		return {};
	int left = 0;
	for (const auto& blk : b.blocks)
		if (blk.alive)
			++left;
	const char* place = b.blockPattern == ChallengeBlocksStagePattern ? BlocksLandName(CurrentBlocksLand())
	                                                                  : ChallengeBlockPatternName(b.blockPattern);
	return std::string(place) + "  壊した " + std::to_string(b.broken[0] + b.broken[1] + b.broken[2]) + "  (金 " +
	       std::to_string(b.broken[2]) + ")  のこり " + std::to_string(left);
}

// 今の威力: 体の大きさの威力に、おやつパワー (回復のあとしばらく) をかける
float ChronoSystem::ChallengePowerNow() const {
	const float base = BattlePower(CurrentDevourStage(), life_.bodies[0].mass);
	return battle_.snack > 0 ? base * ChallengeSnackPower : base;
}

// どのチャレンジでも同じ、自分に効く能力
void ChronoSystem::ApplyChallengeSelf(BattleAction action) {
	auto& b = battle_;
	auto& body = life_.bodies[0];
	const V top = body.at + V{0, DevourBodyRadius(body.mass) * 1.4f, 0};
	switch (action) {
	case BattleAction::Heal:
	case BattleAction::Brew: {
		// 時間を足す (合わせて ChallengeTimeBonusMax 秒まで)
		const float add = std::min(
		    action == BattleAction::Heal ? ChallengeHealBonus : ChallengeBrewBonus,
		    std::max(0.f, ChallengeTimeBonusMax - b.timeBonus));
		b.time += add;
		b.timeBonus += add;
		if (action == BattleAction::Heal)
			b.snack = ChallengeSnackTime;
		b.pops.push_back(
		    {top,
		     (add > 0 ? "+" + std::to_string(int(std::round(add))) + "秒  " : std::string()) +
		         (action == BattleAction::Heal ? "おやつパワー！"
		          : add > 0                    ? ""
		                                       : "もう時間は増えない"),
		     0,
		     {.5f, .95f, .5f, 1}});
		break;
	}
	case BattleAction::Pause:
		b.timeStop = std::max(b.timeStop, BattlePauseTime);
		b.message = "一時停止！ 時計が止まった";
		b.messageAge = 1.5f;
		break;
	case BattleAction::Guard:
	case BattleAction::Roly:
		b.heavy =
		    std::max(b.heavy, action == BattleAction::Guard ? BattleGuardTime : BattleActionTime(BattleAction::Roly));
		b.heavySource = b.impactSerial++;
		b.heavyBy = action;
		b.message = action == BattleAction::Guard ? "盾タックル！ しばらく体当たりで壊せる"
		                                          : "体が重く硬くなった！ 体当たりで壊せる";
		b.messageAge = 1.5f;
		break;
	default:
		break;
	}
}

// 積み木を削る: ひびがあれば強く効き、硬さを無視する。硬さに負けたら効かない (「かたい！」)
void ChronoSystem::DamageBlock(GameContext& ctx, ChallengeBlock& blk, float amount, V push, bool ignoreArmor) {
	if (!blk.alive || amount <= 0)
		return;
	if (blk.fragile > 0) {
		amount *= ChallengeFragileTake;
		ignoreArmor = true;
	}
	if (blk.painted)
		amount *= ChallengePaintTake;
	if (!ignoreArmor) {
		amount -= ChallengeBlockArmor[int(blk.type)];
		if (amount <= 0) {
			if (blk.flash <= 0) {
				battle_.pops.push_back({blk.at + V{0, blk.size * .6f, 0}, "かたい！", 0, {.75f, .8f, .9f, 1}});
				PlayBlockSound(devourSounds_.bounce, .3f, 1.6f);
			}
			blk.flash = .12f;
			return;
		}
	}
	blk.hp -= amount;
	blk.flash = .12f;
	if (blk.hp <= 0)
		BreakBlock(ctx, blk, push, nullptr);
}

// 積み木が壊れた: 数える・かけらを飛ばす・上の積み木を落とす
void ChronoSystem::BreakBlock(GameContext& ctx, ChallengeBlock& blk, V push, const char* how) {
	auto& b = battle_;
	if (!blk.alive)
		return;
	blk.alive = false;
	const int type = int(blk.type);
	// (時間が終わったあとにこわれた分は数えない)
	if (b.phase == BattleStep::Fight)
		++b.broken[size_t(type)];
	ShowBlockBroken(
	    blk.at + V{0, blk.size * .6f, 0}, how                           ? how
	                                      : blk.type == BlockType::Gold ? "金！"
	                                      : blk.type == BlockType::Hard ? "硬い！"
	                                                                    : "");
	const Engine::Vector4 color = BlockColor(blk.type, blk.id, blk.color);
	for (int k = 0; k < 4; ++k) {
		ChallengeDebris d;
		d.at = blk.at + V{BR(-.3f, .3f), BR(-.3f, .3f), BR(-.3f, .3f)} * blk.size;
		d.size = blk.size * .45f;
		d.color = color;
		d.velocity = push * .6f + V{BR(-1, 1), 0, BR(-1, 1)} * (b.unit * 3) + V{0, b.unit * BR(4, 8), 0};
		d.spin = V{BR(-8, 8), BR(-8, 8), BR(-8, 8)};
		b.debris.push_back(d);
	}
	if (blk.type == BlockType::Gold) {
		PlayBlockSound(devourSounds_.rankUp, .7f, 1.3f, true);
		LifeImpact(ctx, ImpactKill, blk.at, {0, 1, 0}, .6f);
	} else
		PlayBlockSound(
		    blk.type == BlockType::Hard ? devourSounds_.shatter : devourSounds_.hit,
		    blk.type == BlockType::Hard ? .5f : .3f, BR(.9f, 1.3f));
	DropBlocksAbove(blk);
}

// 間引き: 前の音から gap 秒たっていなければ 0 (鳴らさない)。最近の数 load は fade 秒で減り、
// 鳴らすときの音量の倍率は 1/(1+duckPer*(load-1)) (下限 floor)。やり直しなどで時計が戻ったら数え直す
float SoundGate::Pass(float now, float gap, float fade, float duckPer, float floor) {
	if (at > now)
		*this = {};
	const float since = at < 0 ? 1e9f : now - at;
	load = load * std::exp(-std::min(since, 10.f) / fade) + 1;
	if (since < gap)
		return 0;
	at = now;
	return std::max(floor, 1 / (1 + duckPer * (load - 1)));
}

// 積み木の音を間引いて鳴らす: 壊れた・硬い・金をまとめて kBlockSoundGap 秒に 1 回まで (金は少し短い間で必ず鳴らす)。
// 続けて壊れるほど少し低くして、連鎖がひとかたまりの崩れる音に聞こえるようにする (音量は PlayDevourSound の間引きで下げる)
void ChronoSystem::PlayBlockSound(uint32_t sound, float volume, float pitch, bool important) {
	constexpr float kBlockSoundGap = .12f, kGoldSoundGap = .05f;
	if (blockSound_.Pass(life_.age, important ? kGoldSoundGap : kBlockSoundGap, .4f, 0, 1) <= 0)
		return;
	const float low = std::clamp((blockSound_.load - 1) * .03f, 0.f, .2f);
	PlayDevourSound(sound, volume, pitch * (1 - low));
}

// 下が無くなった: 真上に重なっている積み木を全部落とす
void ChronoSystem::DropBlocksAbove(const ChallengeBlock& below) {
	for (auto& blk : battle_.blocks) {
		if (!blk.alive || &blk == &below || blk.at.y <= below.at.y)
			continue;
		if (std::abs(blk.at.x - below.at.x) < blk.size * .9f && std::abs(blk.at.z - below.at.z) < blk.size * .9f)
			blk.falling = true;
	}
}

// 積み木が衝撃を受ける (効き目ごとの反応)。何かが起きたら true
bool ChronoSystem::ApplyImpactToBlock(GameContext& ctx, ChallengeBlock& blk, const BattleImpact& i) {
	if (!blk.alive)
		return false;
	auto& b = battle_;
	const float unit = b.unit;
	// 積み木の街: 低い所からの短い当たり (床に沿った当たり) は、崖の上の積み木に届かない
	if (i.flat && BlocksStageActive() && i.at.y + unit * 1.5f + i.reach * .3f < blk.at.y - blk.size * .5f)
		return false;
	V d = blk.at - i.at;
	d.y = 0;
	const float dist = Length(d);
	V flatDir{i.dir.x, 0, i.dir.z};
	flatDir = Length(flatDir) > .001f ? Unit(flatDir) : V{0, 0, 1};
	const V radial = dist > .01f ? d * (1 / dist) : flatDir;
	const V push = (i.radial ? radial : flatDir) * (unit * i.push);
	switch (i.effect) {
	case ImpactEffect::Hit:
		DamageBlock(ctx, blk, i.damage, push, false);
		return true;
	case ImpactEffect::Pull: {
		// 硬い積み木は重くて動かない。それ以外は中心へ滑り、中心まで来たら回収する
		if (blk.type == BlockType::Hard)
			return false;
		if (dist < blk.size * ChallengeSuckReach) {
			BreakBlock(ctx, blk, V{}, "回収");
			return true;
		}
		// (引く速さ: 中心までの距離 (pullCap まで) に比例。距離は場の長さなので unit はかけない。かけると unit の 2 乗で速くなり、
		//  大きな体では積み木が中心を通り越して飛んでいき、弾に当たらない)
		const float strength = i.pullCap > 0 ? std::min(dist, i.pullCap) * i.push * 3 : unit * i.push * 8;
		if (!blk.loose) {
			blk.loose = true;
			DropBlocksAbove(blk);
		}
		blk.velocity = blk.velocity - radial * strength;
		return true;
	}
	case ImpactEffect::PushOut:
		if (blk.type == BlockType::Hard)
			return false;
		DamageBlock(ctx, blk, ChallengeSmellDps * b.frameDt, V{}, true);
		return true;
	case ImpactEffect::Stun:
		if (i.action == BattleAction::Pause)
			return false; // リモコンは時計を止める (ApplyChallengeSelf)
		if (i.damage > 0)
			DamageBlock(ctx, blk, i.damage, push, false);
		else
			blk.fragile = std::max(blk.fragile, i.seconds);
		return true;
	case ImpactEffect::Weaken:
		blk.fragile = std::max(blk.fragile, i.seconds);
		DamageBlock(ctx, blk, i.damage, push, false);
		return true;
	case ImpactEffect::Burn:
		blk.burn = i.seconds;
		blk.burnDps = i.damage;
		blk.burnTick = 0;
		return true;
	case ImpactEffect::Capture:
		BreakBlock(ctx, blk, V{}, "回収");
		return true;
	case ImpactEffect::Zone:
		if (i.action != BattleAction::Paint)
			return false;
		blk.painted = true;
		return true;
	default:
		return false;
	}
}

// チャレンジの物を進める: 体当たり (重い体)・ひびとやけど・吸い寄せられて滑る・落ちる・かけら
void ChronoSystem::TickChallenge(GameContext& ctx, float dt) {
	auto& b = battle_;
	auto& body = life_.bodies[0];
	const float R = DevourBodyRadius(body.mass);
	// 守る・だるま: 体に触れた物に当てる
	if (b.heavy > 0) {
		b.heavy -= dt;
		BattleImpact i;
		i.action = b.heavyBy;
		i.at = body.at;
		i.dir = body.forward;
		i.reach = R * 1.05f;
		i.damage = ChallengeHeavyDamage * ChallengePowerNow();
		i.push = 4;
		i.radial = true;
		i.source = b.heavySource;
		i.rehit = ChallengeHeavyRehit;
		EmitBattleImpact(ctx, i);
	}
	if (b.blocks.empty() && b.debris.empty())
		return;
	TickCrackRuns(ctx, dt);
	const float g = b.unit * 30;
	// 落ちている積み木があれば、積み木を横 (x・z) の升目に分けておく (落ちる積み木の支えを、近くの積み木だけから探す。
	// お菓子の城には 19000 個ほどあり、落ちる積み木ごとに全部を調べると重い)
	const float cellSize = std::max(b.unit * ChallengeBlockSize, 1e-3f);
	int gridW = 0, gridH = 0;
	float gridX = 0, gridZ = 0;
	std::vector<int> cellStart, cellItems;
	{
		bool anyFalling = false;
		for (const auto& blk : b.blocks)
			if (blk.alive && (blk.falling || blk.loose)) {
				anyFalling = true;
				break;
			}
		if (anyFalling) {
			float x0 = 1e30f, z0 = 1e30f, x1 = -1e30f, z1 = -1e30f;
			for (const auto& blk : b.blocks)
				if (blk.alive) {
					x0 = std::min(x0, blk.at.x);
					z0 = std::min(z0, blk.at.z);
					x1 = std::max(x1, blk.at.x);
					z1 = std::max(z1, blk.at.z);
				}
			gridX = x0;
			gridZ = z0;
			gridW = std::clamp(int((x1 - x0) / cellSize) + 1, 1, 2048);
			gridH = std::clamp(int((z1 - z0) / cellSize) + 1, 1, 2048);
			auto cellOf = [&](const ChallengeBlock& blk) {
				return std::clamp(int((blk.at.z - gridZ) / cellSize), 0, gridH - 1) * gridW +
				       std::clamp(int((blk.at.x - gridX) / cellSize), 0, gridW - 1);
			};
			cellStart.assign(size_t(gridW * gridH + 1), 0);
			for (const auto& blk : b.blocks)
				if (blk.alive)
					++cellStart[size_t(cellOf(blk)) + 1];
			for (size_t c = 1; c < cellStart.size(); ++c)
				cellStart[c] += cellStart[c - 1];
			cellItems.resize(size_t(cellStart.back()));
			std::vector<int> fill(cellStart.begin(), cellStart.end() - 1);
			for (int i = 0; i < int(b.blocks.size()); ++i)
				if (b.blocks[size_t(i)].alive)
					cellItems[size_t(fill[size_t(cellOf(b.blocks[size_t(i)]))]++)] = i;
		}
	}
	for (auto& blk : b.blocks) {
		if (!blk.alive)
			continue;
		blk.flash = std::max(0.f, blk.flash - dt);
		blk.fragile = std::max(0.f, blk.fragile - dt);
		if (blk.burn > 0) {
			blk.burn -= dt;
			blk.burnTick -= dt;
			if (blk.burnTick <= 0) {
				blk.burnTick = .5f;
				DamageBlock(ctx, blk, blk.burnDps * .5f, V{}, true);
				if (!blk.alive)
					continue;
			}
		}
		// 吸い寄せられて滑る (床の上を摩擦で止まる)
		if (blk.loose) {
			blk.at = blk.at + V{blk.velocity.x, 0, blk.velocity.z} * dt;
			blk.velocity = blk.velocity * std::exp(-4 * dt);
			if (Length(blk.velocity) < b.unit * .2f) {
				blk.loose = false;
				blk.velocity = {};
			}
			blk.falling = true;
		}
		// 落ちる: 真下の一番高い支え (止まっている積み木の上の面か床) まで
		if (blk.falling) {
			float support = InkGround(blk.at);
			// (升目の近くの升 (動いた積み木もあるので 1 つ外まで) の積み木だけを調べる)
			if (gridW > 0) {
				const int cx = int(std::floor((blk.at.x - gridX) / cellSize)),
				          cz = int(std::floor((blk.at.z - gridZ) / cellSize));
				for (int z = std::max(0, cz - 2); z <= std::min(gridH - 1, cz + 2); ++z)
					for (int x = std::max(0, cx - 2); x <= std::min(gridW - 1, cx + 2); ++x) {
						const size_t c = size_t(z * gridW + x);
						for (int k = cellStart[c]; k < cellStart[c + 1]; ++k) {
							const auto& o = b.blocks[size_t(cellItems[size_t(k)])];
							if (!o.alive || &o == &blk || o.falling || o.at.y >= blk.at.y)
								continue;
							if (std::abs(o.at.x - blk.at.x) < blk.size * .9f &&
							    std::abs(o.at.z - blk.at.z) < blk.size * .9f)
								support = std::max(support, o.at.y + o.size * .5f);
						}
					}
			}
			blk.velocity.y -= g * dt;
			blk.at.y += blk.velocity.y * dt;
			if (blk.at.y - blk.size * .5f <= support) {
				blk.at.y = support + blk.size * .5f;
				blk.velocity.y = 0;
				if (!blk.loose)
					blk.falling = false;
			}
		}
	}
	for (auto& d : b.debris) {
		d.age += dt;
		d.velocity.y -= g * dt;
		d.at = d.at + d.velocity * dt;
		const float floor = InkGround(d.at) + d.size * .5f;
		if (d.at.y < floor) {
			d.at.y = floor;
			d.velocity = d.velocity * .4f;
			d.velocity.y = std::abs(d.velocity.y);
		}
	}
	b.debris.erase(
	    std::remove_if(b.debris.begin(), b.debris.end(), [](const ChallengeDebris& d) { return d.age > d.life; }),
	    b.debris.end());
}

// 積み木とかけらを描く (ひびは白っぽく、やけどは橙、色ぬりは明るく、当たった瞬間は白く光る)
void ChronoSystem::DrawChallenge(GameContext& ctx) {
	const auto& b = battle_;
	// (変形武器を作る画面では描かない: 見本の窓にスライムだけが映るように)
	if (cube_ == 0 || b.phase == BattleStep::Craft)
		return;
	auto box = [&](V at, float size, V rotate, Engine::Vector4 c) {
		Engine::Transform t;
		t.translate = EV(at);
		t.scale = {size * .5f, size * .5f, size * .5f};
		t.rotate = EV(rotate);
		const Engine::Vector4 linear{std::pow(c.x, 2.2f), std::pow(c.y, 2.2f), std::pow(c.z, 2.2f), c.w};
		ctx.renderer->DrawMeshInstanced(cube_, white_, t, linear);
	};
	auto mix = [](Engine::Vector4 a, Engine::Vector4 c, float k) {
		return Engine::Vector4{a.x + (c.x - a.x) * k, a.y + (c.y - a.y) * k, a.z + (c.z - a.z) * k, 1};
	};
	for (const auto& blk : b.blocks) {
		if (!blk.alive)
			continue;
		// (結果の積み木の山の場所に残っていた積み木は描かない)
		if (pile_.active && std::abs(blk.at.x - pile_.at.x) < pile_.cover &&
		    std::abs(blk.at.z - pile_.at.z) < pile_.cover)
			continue;
		Engine::Vector4 c = BlockColor(blk.type, blk.id, blk.color);
		if (blk.painted)
			c = mix(c, {1, .35f, .75f, 1}, .35f);
		if (blk.fragile > 0)
			c = mix(c, {1, 1, 1, 1}, .35f);
		if (blk.burn > 0)
			c = mix(c, {1, .45f, .15f, 1}, .45f);
		if (blk.flash > 0)
			c = mix(c, {1, 1, 1, 1}, .7f);
		// 削れた分だけ少し縮める (硬い・金色)
		const float worn = .9f + .1f * std::clamp(blk.hp / std::max(1.f, blk.maxHp), 0.f, 1.f);
		box(blk.at, blk.size * .96f * worn, {0, 0, 0}, c);
	}
	for (const auto& d : b.debris) {
		const float fade = 1 - std::clamp((d.age - d.life * .6f) / (d.life * .4f), 0.f, 1.f);
		box(d.at, d.size * fade, d.spin * d.age, d.color);
	}
	// 雪だるまの弾: くっつけた積み木を玉の表面に並べ、進む向きへ転がす (玉の表面に、決まった並びの席を順に埋める)
	constexpr int kSnowSeats = 28;
	for (const auto& s : b.shots) {
		if (!s.fused || s.age >= 99 || s.stuckColors.empty())
			continue;
		V fwd{s.velocity.x, 0, s.velocity.z};
		fwd = Length(fwd) > .01f ? Unit(fwd) : V{0, 0, 1};
		const V right{fwd.z, 0, -fwd.x}, up{0, 1, 0};
		const float yaw = std::atan2(fwd.x, fwd.z), roll = s.spin * .35f;
		const float c = std::cos(roll), sn = std::sin(roll);
		for (size_t k = 0; k < s.stuckColors.size(); ++k) {
			const float y = 1 - 2 * (float(k) + .5f) / float(kSnowSeats), r = std::sqrt(std::max(0.f, 1 - y * y)),
			            a = float(k) * 2.39996f;
			const float px = r * std::cos(a), py = y * c - r * std::sin(a) * sn, pz = y * sn + r * std::sin(a) * c;
			const V at = s.at + (right * px + up * py + fwd * pz) * (s.radius * .95f);
			box(at, s.baseRadius * .8f, {roll, yaw, float(k)}, s.stuckColors[k]);
		}
	}
}

} // namespace Game
