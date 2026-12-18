// WeaponFusedShot.cpp
// 作った武器の弾を撃ち、飛ばし、当てる。
#include "WeaponCraftShared.h"
#include "ChallengeBlocksShared.h"

namespace Game {

namespace {
// 場に出せる弾の数の上限 (確認用: --shot-limit=N で変えられる)
int ShotLimit() {
	static const int n = std::max(16, int(ArgFloat(L"--shot-limit=", float(FuseShotLimit))));
	return n;
}
// 新しい弾 need 個の空きを作る: 終わった弾を除き、それでも足りなければ、寿命の進んだ飛んでいる弾から消す
// (衛星と置き罠は残す: それぞれの数の上限で入れ替わる)
void MakeShotRoom(std::vector<BattleShot>& shots, int need) {
	if (ShotLimit() - int(shots.size()) >= need)
		return;
	shots.erase(
	    std::remove_if(shots.begin(), shots.end(), [](const BattleShot& s) { return s.age >= 99 || s.age > s.life; }),
	    shots.end());
	while (ShotLimit() - int(shots.size()) < need) {
		auto oldest = shots.end();
		float most = -1;
		for (auto it = shots.begin(); it != shots.end(); ++it) {
			if (it->fused && (it->pattern == FusePattern::Orbit || it->pattern == FusePattern::Mine))
				continue;
			const float used = it->age / std::max(it->life, .01f);
			if (used > most) {
				most = used;
				oldest = it;
			}
		}
		if (oldest == shots.end())
			return;
		shots.erase(oldest);
	}
}
} // namespace

// ---- チャレンジで使う ----
// 弾を 1 つ作る: 性質で速さ・大きさ・当たりが決まる (撃ち方ごとの置き方と飛び方は、呼んだ側で変える)
BattleShot ChronoSystem::MakeFusedShot(float yaw) const {
	const auto& b = battle_;
	const auto& w = b.weapon;
	const auto& body = life_.bodies[0];
	const float unit = b.unit, R = DevourBodyRadius(body.mass);
	auto L = [&](FuseTrait t) { return w.lv[size_t(t)]; };
	const float power = CraftPower(w.points[1], w.caps[1], w.special);
	const bool snow = L(FuseTrait::Snowball) > 0;
	// (雪だるまも床を転がる)
	const bool roll = L(FuseTrait::Roll) > 0 || snow,
	           flying = !roll && (L(FuseTrait::Homing) > 0 || L(FuseTrait::Float) > 0 || L(FuseTrait::Return) > 0);
	const float speed = unit * FuseSpeed * (1 + FuseSpeedStep * float(L(FuseTrait::Speed))) /
	                    (1 + FuseHeavySlow * float(L(FuseTrait::Heavy))) *
	                    (L(FuseTrait::Float) > 0 ? FuseFloatSlow : 1.f) * (snow ? FuseSnowSpeed : 1.f);
	// (強化の大きさで、弾の半径がそのまま大きくなる)
	const float grow = CraftSize(w.points[1], w.caps[1], w.special);
	const float radius = unit * FuseRadius * BattleItemScale(unit, w.items[0].radius) * grow *
	                     (1 + FuseHeavyGrow * float(L(FuseTrait::Heavy))) *
	                     (1 + FuseReturnGrow * float(std::max(0, L(FuseTrait::Return) - 1)));
	const V dir = Forward(yaw, 0);
	BattleShot s;
	s.fused = true;
	s.lv = w.lv;
	s.pattern = FusePatternOf(w.lv);
	s.mode = BattleAction::Pierce;
	s.by = BattleAction::Throw;
	s.visual = w.items[0].visual;
	s.radius = radius;
	s.size = radius * 2.2f;
	s.power = power;
	s.touch = CraftSizeTouch(w.points[1], w.caps[1], w.special);
	s.at = body.at + dir * (R * .9f);
	{
		// (撃ち出す所の地面は、体より少し上の面まで見る: 上り坂や段の前では、その面の上から撃ち出す (坂の中から出すと、すぐ当たって消える))
		const float ground = ShotGround(V{s.at.x, body.at.y + unit * BlocksEdgeRise, s.at.z});
		s.at.y = std::max(body.at.y + R * .45f, ground + std::max(unit * FuseLaunchHeight, radius * .6f));
	}
	// (山なりの弾の上がり方: 一番高い所が FuseArcApex を越えない。速い弾が間の積み木を飛び越えないように)
	const float gravity = unit * FuseGravity * (L(FuseTrait::Float) > 0 ? .35f : 1.f);
	const float lift = std::min(speed * .28f, std::sqrt(2 * gravity * unit * FuseArcApex));
	s.velocity = dir * speed + V{0, roll || flying ? 0.f : lift, 0};
	if (roll) {
		s.rolling = true;
		s.at.y = ShotGround(s.at) + radius;
	}
	s.damage = BattleThrowDamage * ChallengePowerNow() * power * (1 + FuseDamageHeavy * float(L(FuseTrait::Heavy)));
	s.hits = 1 + FusePierceHits * L(FuseTrait::Pierce) + L(FuseTrait::Heavy);
	// (転がる弾は倒しながら進み、戻る弾は当たっても消えずに往復する)
	if (roll)
		s.hits += std::max(0, FuseRollHits(w.lv) - 1);
	if (L(FuseTrait::Return) > 0) {
		s.hits = std::max(s.hits, FuseReturnHits);
		s.trips = L(FuseTrait::Return) - 1;
	}
	s.bounces = FuseBounces * L(FuseTrait::Bounce);
	s.chain = FuseChainHops * L(FuseTrait::Chain);
	s.life = FuseLife + FuseFloatLife * float(L(FuseTrait::Float)) + FuseBounceLife * float(L(FuseTrait::Bounce)) +
	         FuseReturnLife * float(L(FuseTrait::Return)) + (roll ? 1.f : 0.f) +
	         FuseRollLife * float(std::max(0, L(FuseTrait::Roll) - 1));
	s.push = 3 * (1 + float(L(FuseTrait::Heavy)));
	s.baseRadius = radius;
	// 雪だるま: 積み木に当たっても消えずに転がり続け (壁に当たるか、残る秒が切れると崩れる)、長く残る
	if (snow) {
		s.hits = 9999;
		s.life += FuseSnowLife * float(L(FuseTrait::Snowball));
	}
	return s;
}

// 撃つ向き: スライムの体の向き (カメラは自由に回せる。撃つ向きはスライムが向いている方)
// 狙いの補正: 追尾の性質があれば、体の向きの前 FuseAimCone の中で一番近い相手へ向ける
float ChronoSystem::FusedAimYaw() const {
	const auto& b = battle_;
	const V facing = life_.bodies[0].forward;
	const float base = std::atan2(facing.x, facing.z);
	if (b.weapon.lv[size_t(FuseTrait::Homing)] <= 0)
		return base;
	const V from = life_.bodies[0].at;
	float best = 1e9f, aim = base;
	for (const auto& t : CollectBattleTargets()) {
		V to = t.at - from;
		to.y = 0;
		const float d = Length(to);
		if (d < .01f || d > b.unit * 25 || d >= best)
			continue;
		const float a = std::atan2(to.x, to.z);
		if (std::abs(std::remainder(a - base, 6.2831853f)) > FuseAimCone)
			continue;
		best = d;
		aim = a;
	}
	return aim;
}

float ChronoSystem::FusedInterval() const {
	const auto& b = battle_;
	const auto& w = b.weapon;
	const float base = CraftInterval(w.points[2], w.lv[size_t(FuseTrait::Heavy)], w.caps[2], w.special) *
	                   FusePatternInterval(FusePatternOf(w.lv)) * FuseIntervalScale(w.lv);
	const int momentum = w.lv[size_t(FuseTrait::Momentum)];
	if (momentum <= 0 || b.phase != BattleStep::Fight)
		return base;
	// 勢い: コンボが FuseMomentumCombo に近づくほど、1 秒に撃つ回数が増える (コンボが切れると b.combo が 0 に戻り、元の速さ)
	const float rush = 1 + FuseMomentumStep * float(momentum) * std::min(1.f, float(b.combo) / FuseMomentumCombo);
	return std::max(std::min(base, FuseMomentumFloor), base / rush);
}

float ChronoSystem::WeaponMoveScale() const {
	if (!WeaponsActive() || battle_.weapon.filled <= 0)
		return 1.f;
	const float move = FuseMoveScale(battle_.weapon.lv);
	// 完全版: どのキットもガラクタ合体より速く動く
	return battle_.weapon.special ? std::min(move * KitMoveSpeed, KitMoveMax) : move;
}

// 撃つ: 性質の組み合わせで決まる撃ち方 (FusePatternOf) で、1 回の数だけ撃つ (回数の制限はない。連射の間隔ごと)。体は武器の形になる
void ChronoSystem::UseBattleWeapon(GameContext& ctx) {
	auto& b = battle_;
	auto& w = b.weapon;
	if (w.filled <= 0 || w.cool > 0)
		return;
	auto& body = life_.bodies[0];
	const float unit = b.unit, R = DevourBodyRadius(body.mass);
	auto L = [&](FuseTrait t) { return w.lv[size_t(t)]; };
	const FusePattern pattern = FusePatternOf(w.lv);
	// (確認用: --shot-stress=N で 1 回の数を N 倍にして、弾の多いときの重さを測る)
	static const int stress = std::max(1, int(ArgFloat(L"--shot-stress=", 1)));
	const int shots = FuseShotCount(w.lv, w.points[0], w.caps[0], w.special) * stress;
	const float interval = FusedInterval();
	w.cool = interval;
	const float aim = FusedAimYaw();
	auto room = [&] { return ShotLimit() - int(b.shots.size()); };
	// 完全版 消防車: 押している間、屋根のノズルから前へ放水する。完全版 ドラゴン: 口から炎を吹く
	// (弾は出さない。粒と当たりは SprayWater)
	if (KitSprays(w.special)) {
		w.cool = KitSprayGap;
		b.sprayLeft = KitSprayGap + .06f;
		b.sprayKind = w.special == KitDragon ? 2 : 1;
		SprayWater(ctx);
		b.weaponShape = w.shape;
		b.weaponForm = std::max(b.weaponForm, CraftFormTime);
		++b.spent;
		return;
	}
	// 完全版 飛行機: 機首から扇に広がる弾を、前の下 (KitPlaneFanReach 先の地面の積み木) へ向けて撃つ (重力なしでまっすぐ)
	if (w.special == KitPlane) {
		const int n = KitSpecialShots(KitPlane, shots);
		MakeShotRoom(b.shots, n);
		for (int k = 0; k < n; ++k) {
			const float yawK = aim + KitPlaneFanSpread * (float(k) / float(n - 1) - .5f);
			const V dir = Forward(yawK, 0);
			BattleShot s = MakeFusedShot(yawK);
			s.aerial = true;
			s.rolling = false;
			s.bounces = 0;
			s.at = body.at + Forward(aim, 0) * (R * 1.1f) + V{0, R * .05f, 0};
			// (宙の弾は地面から半径の .3 より下で終わる: 撃った所が低いと、出た瞬間に消えて見えない)
			s.at.y = std::max(s.at.y, ShotGround(s.at) + s.radius * KitAerialLift);
			V flat{s.velocity.x, 0, s.velocity.z};
			const float speed = std::max(unit, Length(flat)) * 1.3f;
			const V to = s.at + dir * (unit * KitPlaneFanReach);
			const float dist = Length(V{to.x - s.at.x, 0, to.z - s.at.z});
			const float ty = ShotGround(to) + s.radius * KitAerialLand;
			s.velocity = dir * speed + V{0, (ty - s.at.y) * speed / dist, 0};
			s.life = dist / speed * 1.6f + .3f;
			s.size *= .75f;
			if (room() > 0)
				b.shots.push_back(s);
		}
		b.weaponShape = w.shape;
		b.weaponForm = std::max(CraftFormTime, interval + CraftFormHold);
		++b.spent;
		b.weaponKick = std::max(b.weaponKick, CraftKick * .5f);
		PlayDevourSound(devourSounds_.pounce, b.phase == BattleStep::Craft ? .12f : .3f, 1.5f);
		return;
	}
	// ほかの特別な撃ち方のあとに共通の: 形を保つ・数える・反動・音
	auto finish = [&](float kick, float pitch) {
		b.weaponShape = w.shape;
		b.weaponForm = std::max(CraftFormTime, w.cool + CraftFormHold);
		++b.spent;
		b.weaponKick = std::max(b.weaponKick, CraftKick * kick);
		PlayDevourSound(devourSounds_.pounce, b.phase == BattleStep::Craft ? .12f : .4f, pitch);
	};
	const V front = Forward(aim, 0), right{front.z, 0, -front.x};
	// 完全版 ロケット: 大きなロケット弾を 1 発 (速くまっすぐ飛び、前の地面か当たった所で大きく爆発する)。間隔は長い
	if (w.special == KitRocket) {
		w.cool = interval * KitRocketGap;
		MakeShotRoom(b.shots, 1);
		BattleShot s = MakeFusedShot(aim);
		s.aerial = true;
		s.rolling = false;
		s.bounces = 0;
		s.hits = 1;
		s.lv[size_t(FuseTrait::Explode)] += 2;
		s.lv[size_t(FuseTrait::Split)] = 0;
		s.radius *= KitRocketSize;
		s.size *= KitRocketSize * .85f;
		// (見た目は材料の物ではなく、小さなロケット: DrawDevourBattle の style 5)
		s.style = 5;
		s.damage *= KitRocketDamage;
		s.power *= KitRocketBlast;
		// (背の高いロケットの体の前から撃つと、後ろのカメラからは体に隠れて見えない: 体の左右から交互に撃ち出し、
		//  前の地面の 1 点へ寄りながら下りていく)
		const float side = (b.spent % 2 ? 1.f : -1.f) * R * KitRocketSide;
		s.at = body.at + front * (R * .5f) + right * side + V{0, R * KitRocketLaunch, 0};
		s.at.y = std::max(s.at.y, ShotGround(s.at) + s.radius * KitRocketLift);
		const float speed = std::max(unit, Length(V{s.velocity.x, 0, s.velocity.z})) * KitRocketSpeed;
		const V to = body.at + front * (unit * KitRocketReach);
		const V across{to.x - s.at.x, 0, to.z - s.at.z};
		const float dist = Length(across);
		s.velocity =
		    Unit(across) * speed + V{0, (ShotGround(to) + s.radius * KitAerialLand - s.at.y) * speed / dist, 0};
		s.life = dist / speed * 1.5f + .3f;
		if (room() > 0)
			b.shots.push_back(s);
		finish(1.6f, .8f);
		return;
	}
	// 完全版 海賊船: 大砲の玉を横に並べて、前へ山なりに撃つ (落ちた所で爆発する)
	if (w.special == KitPirate) {
		w.cool = interval * KitPirateGap;
		const int n = KitSpecialShots(KitPirate, shots);
		MakeShotRoom(b.shots, n);
		const float g = unit * FuseGravity, T = KitPirateTime;
		for (int k = 0; k < n; ++k) {
			BattleShot s = MakeFusedShot(aim);
			s.style = 4;
			s.radius = std::min(s.radius, unit * .75f * CraftSize(w.points[1], w.caps[1], w.special));
			s.rolling = false;
			s.bounces = 0;
			s.lv[size_t(FuseTrait::Explode)] = std::max(1, s.lv[size_t(FuseTrait::Explode)]);
			s.lv[size_t(FuseTrait::Split)] = 0;
			s.lv[size_t(FuseTrait::Float)] = 0;
			s.lv[size_t(FuseTrait::Homing)] = 0;
			const float side = (float(k) - float(n - 1) * .5f) * unit * KitPirateSpacing;
			s.at = body.at + right * side + front * (R * .6f) + V{0, R * .35f, 0};
			const V to = s.at + front * (unit * KitPirateReach);
			const V d = to - s.at;
			const float dy = ShotGround(to) + s.radius * .5f - s.at.y;
			s.velocity = {d.x / T, (dy + .5f * g * T * T) / T, d.z / T};
			s.life = T + 1.5f;
			if (room() > 0)
				b.shots.push_back(s);
		}
		finish(1.3f, .75f);
		return;
	}
	// 完全版 新幹線: 車両のように前後に連なった弾を、まっすぐ前へ (当たると次の相手へ跳び移る)
	if (w.special == KitTrain) {
		const int n = KitSpecialShots(KitTrain, shots);
		MakeShotRoom(b.shots, n);
		for (int k = 0; k < n; ++k) {
			BattleShot s = MakeFusedShot(aim);
			s.aerial = true;
			s.rolling = false;
			s.bounces = 0;
			s.chain += KitTrainChain;
			s.hits += 2;
			s.size *= 1.15f;
			s.at = body.at + front * (R * 1.f - unit * KitTrainSpacing * float(k));
			s.at.y = std::max(
			    {ShotGround(s.at) + unit * .55f, ShotGround(s.at) + s.radius * KitAerialLift, body.at.y - R * .2f});
			const float speed = std::max(unit, Length(V{s.velocity.x, 0, s.velocity.z})) * KitTrainSpeed;
			s.velocity = front * speed;
			s.life = KitTrainLife;
			if (room() > 0)
				b.shots.push_back(s);
		}
		finish(.8f, 1.2f);
		return;
	}
	// 完全版 魔法使い: 杖の先から、強く追いかける光の弾を扇に
	if (w.special == KitWizard) {
		const int n = KitSpecialShots(KitWizard, shots);
		MakeShotRoom(b.shots, n);
		for (int k = 0; k < n; ++k) {
			const float yawK = aim + (n > 1 ? KitWizardSpread * (float(k) / float(n - 1) - .5f) : 0.f);
			BattleShot s = MakeFusedShot(yawK);
			s.style = 3;
			// (地面すれすれを飛ぶ: 落ちて着いたところで終わらず、通り道の積み木を追いかけて当たり続ける)
			s.aerial = true;
			s.rolling = false;
			s.bounces = 0;
			s.lv[size_t(FuseTrait::Homing)] += KitWizardHoming;
			s.lv[size_t(FuseTrait::Roll)] = s.lv[size_t(FuseTrait::Snowball)] = 0;
			// (ふわふわは消す: 浮く高さのぶん積み木の上を通り過ぎる。遅くなった分も戻す)
			if (s.lv[size_t(FuseTrait::Float)] > 0)
				s.velocity = s.velocity * (1 / FuseFloatSlow);
			s.lv[size_t(FuseTrait::Float)] = 0;
			s.velocity.y = 0;
			s.radius *= .8f;
			// (光の弾は積み木をいくつも突き抜け、当たるたびに小さくはじける)
			s.hits += 4;
			s.lv[size_t(FuseTrait::Explode)] = std::max(1, s.lv[size_t(FuseTrait::Explode)]);
			s.life += 1;
			s.hits += 1;
			if (room() > 0)
				b.shots.push_back(s);
		}
		finish(.5f, 1.6f);
		return;
	}
	// ロボットの腕: 撃つたびに前を殴る (腕が前へ突き出す。腕だけなら弱く短い)
	if (w.punch > 0 && b.phase != BattleStep::Craft) {
		BattleImpact i;
		i.action = BattleAction::Smash;
		i.effect = ImpactEffect::Hit;
		i.shape = ImpactShape::Cone;
		i.at = body.at;
		i.dir = front;
		i.reach = R * 1.1f + unit * KitPunchReach * w.punch;
		i.cone = KitPunchCone;
		i.damage = BattleThrowDamage * ChallengePowerNow() * CraftPower(w.points[1], w.caps[1], w.special) *
		           KitPunchDamage * w.punch;
		i.push = 4 * w.punch;
		i.limit = 0;
		EmitBattleImpact(ctx, i);
		b.fx.push_back(
		    {body.at + front * (R + unit * 1.5f * w.punch), unit * 1.6f * w.punch, 0, .2f, {1, .9f, .5f, .6f}});
	}
	// 場に残る撃ち方 (衛星・罠) は数に上限があり、超えたら古い物から終わらせる
	// (古い物は静かに消す: 爆発・分裂・壁は本来の終わり方 (残る秒が切れた・当たった) のときだけ。
	//  ここで終わらせると、出すたびに入れ替わる分が爆発し続ける)
	auto makeRoom = [&](FusePattern p, int adding, int limit) {
		int over = adding - limit;
		for (const auto& s : b.shots)
			if (s.fused && s.pattern == p && s.age < 99)
				++over;
		for (auto& s : b.shots)
			if (over > 0 && s.fused && s.pattern == p && s.age < 99) {
				b.fx.push_back({s.at, s.radius * 1.2f, 0, .2f, {.8f, .95f, 1, .6f}});
				s.age = 99;
				--over;
			}
	};
	auto push = [&](const BattleShot& s) {
		if (room() > 0)
			b.shots.push_back(s);
	};
	// 1 回に撃つ数は毎回そろえる: 場の弾が上限なら、終わった弾と古い弾 (寿命の進んだ順) を先に消す
	// (足りないまま並べると、扇の片側 (先に並べる左) だけが出て、向きが左へずれて見え、数も毎回変わる)
	const int adding = pattern == FusePattern::Orbit   ? std::min(shots, FuseOrbitLimit)
	                   : pattern == FusePattern::Burst ? 1
	                                                   : std::max(1, shots);
	MakeShotRoom(b.shots, adding);
	switch (pattern) {
	case FusePattern::Single:
	case FusePattern::Fan: {
		// 一発は (強化で増えた分を) 狭く、扇は広く並べる
		const float step = pattern == FusePattern::Fan ? CraftSpreadStep * 2.2f : CraftSpreadStep * .6f;
		const float spread = std::min(CraftSpreadMax, step * float(shots - 1));
		for (int k = 0; k < shots; ++k)
			push(MakeFusedShot(aim + (shots > 1 ? -spread * .5f + spread * float(k) / float(shots - 1) : 0.f)));
		break;
	}
	case FusePattern::Burst:
		// 1 発目は今、残りは FuseBurstGap ごとに同じ向きへ (TickBattleWeapons)
		push(MakeFusedShot(aim));
		w.burstLeft = shots - 1;
		w.burstClock = FuseBurstGap * (L(FuseTrait::Snowball) > 0 ? FuseSnowBurstGap : 1.f);
		break;
	case FusePattern::Ring:
		for (int k = 0; k < shots; ++k) {
			BattleShot s = MakeFusedShot(aim + 6.2831853f * float(k) / float(shots));
			s.velocity.y *= .5f;
			push(s);
		}
		break;
	case FusePattern::Orbit: {
		// 体のまわりを回る衛星
		const int n = std::min(shots, FuseOrbitLimit);
		makeRoom(FusePattern::Orbit, n, FuseOrbitLimit);
		const float base = life_.age * FuseOrbitTurn;
		for (int k = 0; k < n; ++k) {
			BattleShot s = MakeFusedShot(aim);
			s.orbitAngle = base + 6.2831853f * float(k) / float(n);
			s.orbitRadius = R * FuseOrbitRadius * (1 + .25f * float(L(FuseTrait::Magnet)));
			s.life = FuseOrbitLife + FuseFloatLife * float(L(FuseTrait::Float));
			s.hits = 9999;
			s.rolling = false;
			push(s);
		}
		break;
	}
	case FusePattern::Mortar:
		// 狙った向きの遠くへ、山なりに落とす (大きく、落ちた所で爆発)
		for (int k = 0; k < shots; ++k) {
			BattleShot s = MakeFusedShot(aim);
			s.rolling = false;
			s.radius *= 1.3f;
			s.size *= 1.3f;
			s.power *= 1.3f;
			s.damage *= 1.2f;
			s.bounces = 0;
			const float side = shots > 1 ? (float(k) / float(shots - 1) - .5f) * unit * 4 : 0.f;
			const V to =
			    body.at + front * (unit * FuseMortarReach * (1 + .15f * float(L(FuseTrait::Heavy)))) + right * side;
			const float g = unit * FuseGravity * (L(FuseTrait::Float) > 0 ? .35f : 1.f), T = FuseMortarTime;
			const V d = to - s.at;
			// (着くのは弾の下の面が地面に触れたとき (真ん中が半径の半分の高さ)。真ん中を地面に合わせると、大きな弾ほど手前に落ちる)
			const float dy = ShotGround(to) + s.radius * .5f - s.at.y;
			s.velocity = {d.x / T, (dy + .5f * g * T * T) / T, d.z / T};
			s.life = T + 2;
			push(s);
		}
		break;
	case FusePattern::Rain: {
		// 近い相手の上から真下へ。相手が足りなければ前の広い所へ散らす
		std::vector<uint32_t> used;
		for (int k = 0; k < shots; ++k) {
			BattleShot s = MakeFusedShot(aim);
			BattleTarget t;
			V at;
			if (NearestBattleTarget(body.at, unit * 22, t, &used)) {
				used.push_back(t.id);
				at = t.at;
			} else {
				const float a = aim + (float(k % 5) - 2) * .35f, dist = unit * (5 + 2.5f * float(k / 5 + (k % 2)));
				at = body.at + Forward(a, 0) * dist;
			}
			s.at = {at.x, ShotGround(at) + unit * FuseRainHeight * (1 + .15f * float(k)), at.z};
			s.velocity = {0, -unit * 16, 0};
			s.rolling = false;
			s.bounces = 0;
			push(s);
		}
		break;
	}
	case FusePattern::Lance:
		// まっすぐ速く、長い間突き抜ける (重力なし)
		for (int k = 0; k < shots; ++k) {
			BattleShot s = MakeFusedShot(aim + (shots > 1 ? (float(k) / float(shots - 1) - .5f) * .12f : 0.f));
			s.velocity = V{s.velocity.x, 0, s.velocity.z} * 1.7f;
			s.rolling = false;
			s.hits += 3;
			s.life = 1.4f;
			s.size *= 1.25f;
			push(s);
		}
		break;
	case FusePattern::Mine:
		// 前の少し先の床に置く。相手が近づくと効く (止まった的にも届くように、前へ並べる)
		makeRoom(FusePattern::Mine, shots, FuseMineLimit);
		for (int k = 0; k < shots; ++k) {
			BattleShot s = MakeFusedShot(aim);
			const float a = aim + (shots > 1 ? (float(k) / float(shots - 1) - .5f) * 1.2f : 0.f);
			const V at = body.at + Forward(a, 0) * (R * 1.4f + unit * (2.5f + .8f * float(k % 3)));
			s.at = {at.x, ShotGround(at) + s.radius, at.z};
			s.velocity = {};
			s.rolling = false;
			s.bounces = 0;
			s.life = FuseMineLife;
			push(s);
		}
		break;
	case FusePattern::Twin:
		// 左右へ開いて撃ち、内へ曲がって前で交わる (戻る性質で、そのあと帰ってくる)
		for (int k = 0; k < shots; ++k) {
			const float sideSign = k % 2 ? 1.f : -1.f, wide = .75f + .12f * float(k / 2);
			BattleShot s = MakeFusedShot(aim + sideSign * wide);
			s.velocity.y = 0;
			s.rolling = false;
			s.curve = -sideSign * FuseTwinCurve;
			push(s);
		}
		break;
	default:
		push(MakeFusedShot(aim));
		break;
	}
	// (撃ち続けている間は形を保つ: 次の弾までの間 + CraftFormHold。間に液体へ戻ると、そのたびに平たく広がって見える)
	b.weaponShape = w.shape;
	b.weaponForm = std::max(CraftFormTime, interval + CraftFormHold);
	// (体の向きは変えない: 撃つたびにカメラの向きへ向けると、横に動きながら撃つとき移動の向きと行き来してガクガクする)
	++b.spent;
	// (F5) 反動: 1 発ごとに前後に縮む。速く連射するほど 1 発の反動は小さい (震えすぎないように)
	b.weaponKick = std::max(
	    b.weaponKick, CraftKick * std::clamp(interval / .25f, .25f, 1.f) * (1 + .15f * float(L(FuseTrait::Heavy))));
	// ハンマー: 撃つたびに前へ振り下ろす (振り下ろしたあと戻りかけていれば、もう一度振る)
	if (b.weaponSwing < 0 || b.weaponSwing > CraftSwingHit + CraftSwingHold)
		b.weaponSwing = 0;
	const float pitch = pattern == FusePattern::Mortar  ? .7f
	                    : pattern == FusePattern::Lance ? 1.7f
	                    : pattern == FusePattern::Mine  ? .9f
	                                                    : 1.3f;
	// (作る画面の見本は小さな音で。連射の見本で鳴りっぱなしにならないように)
	// (弾の数では大きくしない。速く連射するほど 1 発の音を小さくする: 間が 0.3 秒以上なら 0.4、短いほど下げて 0.4 の 35% まで)
	const float volume = b.phase == BattleStep::Craft ? .12f : .4f * std::clamp(interval / .3f, .35f, 1.f);
	PlayDevourSound(
	    devourSounds_.pounce, volume, pitch / (1 + .2f * float(L(FuseTrait::Heavy))) * (interval < .12f ? 1.25f : 1.f));
}

// 体の特徴: 体当たり (回る・重い・熱い・止める)
void ChronoSystem::TickWeaponBody(GameContext& ctx, float dt) {
	auto& b = battle_;
	auto& w = b.weapon;
	if (w.filled <= 0 || b.phase != BattleStep::Fight)
		return;
	const auto& body = life_.bodies[0];
	const float unit = b.unit, R = DevourBodyRadius(body.mass);
	auto L = [&](FuseTrait t) { return w.lv[size_t(t)]; };
	w.bodyHitClock -= dt;
	if (FuseBodyHits(w.lv) && w.bodyHitClock <= 0) {
		w.bodyHitClock = FuseBodyHitEvery;
		const float power = CraftPower(w.points[1], w.caps[1], w.special);
		BattleImpact i;
		i.action = BattleAction::Throw;
		i.effect = ImpactEffect::Hit;
		i.shape = ImpactShape::Sphere;
		i.at = body.at;
		i.reach = R * (1.05f + .2f * float(L(FuseTrait::Spin)));
		i.damage = BattleThrowDamage * ChallengePowerNow() * power * FuseBodyHitDamage *
		           (1 + .5f * float(L(FuseTrait::Spin) + L(FuseTrait::Heavy)));
		i.push = 2 + 2.5f * float(L(FuseTrait::Heavy));
		i.radial = true;
		std::vector<BattleTarget> touched;
		if (EmitBattleImpact(ctx, i, &touched) > 0) {
			b.fx.push_back({body.at, i.reach, 0, .2f, {1, .8f, .4f, .5f}});
			for (const auto& t : touched) {
				auto extra = [&](ImpactEffect e, float seconds, float damage) {
					BattleImpact x;
					x.action = BattleAction::Throw;
					x.effect = e;
					x.at = t.at;
					x.reach = t.radius + unit;
					x.only = t.id;
					x.limit = 1;
					x.seconds = seconds;
					x.damage = damage;
					EmitBattleImpact(ctx, x);
				};
				if (L(FuseTrait::Stun) > 0)
					ShakeAround(ctx, t, i.damage * FuseShakeShare, L(FuseTrait::Stun));
				if (L(FuseTrait::Burn) > 0)
					extra(ImpactEffect::Burn, BattleBurnTime, BattleBurnDps * power * float(L(FuseTrait::Burn)));
			}
		}
	}
}

void ChronoSystem::TickBattleWeapons(GameContext& ctx, float dt) {
	auto& b = battle_;
	// 確認用 (--weapon-facing-log): チャレンジの間、毎フレームの体の向き (度)・カメラの向き (度)・撃った数を
	// tests/out/weapon-facing.txt に書く (横に動きながら撃ってガクガクしないかを、向きの 1 フレームの変わり方で確かめる)
	if (b.phase == BattleStep::Fight && HasArg(L"--weapon-facing-log")) {
		static std::ofstream log;
		if (!log.is_open()) {
			std::filesystem::create_directories("tests/out");
			log.open("tests/out/weapon-facing.txt");
		}
		const V f = life_.bodies[0].forward;
		// (後ろの 3 つ: 撃つボタンを押しているか・次に撃てるまでの秒・連打を覚えている残りの秒)
		log << b.clock << ' ' << std::atan2(f.x, f.z) * 57.29578f << ' ' << yaw_ * 57.29578f << ' ' << b.spent << ' '
		    << (Controls::MorphAttack() ? 1 : 0) << ' ' << b.weapon.cool << ' ' << b.weapon.tapBuffer << '\n';
	}
	b.weapon.cool = std::max(0.f, b.weapon.cool - dt);
	// 連なり撃ちの残り: 同じ向き (今の狙い) へ続けて撃つ (作る画面の見本でも: そのときは見本の弾の並びに足す)
	if (b.weapon.burstLeft > 0) {
		b.weapon.burstClock -= dt;
		while (b.weapon.burstLeft > 0 && b.weapon.burstClock <= 0) {
			b.weapon.burstClock +=
			    FuseBurstGap * (b.weapon.lv[size_t(FuseTrait::Snowball)] > 0 ? FuseSnowBurstGap : 1.f);

			--b.weapon.burstLeft;
			MakeShotRoom(b.shots, 1);
			if (int(b.shots.size()) < ShotLimit())
				b.shots.push_back(MakeFusedShot(FusedAimYaw()));
		}
	}
	if (b.phase != BattleStep::Craft)
		TickWeaponBody(ctx, dt);
	TickWater(dt);
	b.weaponForm = std::max(0.f, b.weaponForm - dt);
	// 武器を作ったら、撃たなくてもチャレンジの間はずっと武器の形でいる (撃つたびに形になるのではなく、作った武器の姿で動き回る)
	if (b.weapon.shape > 0 && b.phase != BattleStep::Craft) {
		b.weaponShape = b.weapon.shape;
		b.weaponForm = std::max(b.weaponForm, 1.f);
	}
	if (b.weaponForm <= 0) {
		b.weaponShape = 0;
		b.weaponAge = 0;
	} else
		b.weaponAge += dt;
	// (F5) 姿勢: 翼ははばたき、羽根は回り、足と分身の玉は弾み、炎はゆらぐ。撃つたびに前後に縮む反動。
	// 形になるときは小さい所から少し大きくなりすぎて戻り (ぽんと出てくる)、形が終わるときは少し縮む
	{
		b.weaponPosePrevious = b.weaponPose;
		auto& pose = b.weaponPose;
		const float t = b.weaponAge;
		pose.roll = CraftFlap * std::sin(t * 8);
		pose.spin += dt * 20;
		pose.tip = std::sin(t * 7);
		pose.pitch = std::sin(t * 23) * .7f + std::sin(t * 13) * .3f;
		b.weaponKick *= std::exp(-14 * dt);
		pose.squash = b.weaponKick;
		// ハンマーの振り下ろし: 少し後ろへ振りかぶり、速く前へ振り下ろして床をたたき、少し止まってからゆっくり戻る
		pose.swing = 0;
		if (b.weaponSwing >= 0) {
			b.weaponSwing += dt;
			const float s = b.weaponSwing;
			if (s < CraftSwingWind)
				pose.swing = -CraftSwingBack * std::sin(1.5707963f * s / CraftSwingWind);
			else if (s < CraftSwingHit) {
				const float u = (s - CraftSwingWind) / (CraftSwingHit - CraftSwingWind);
				pose.swing = -CraftSwingBack + (CraftSwingDown + CraftSwingBack) * u * u;
			} else if (s < CraftSwingHit + CraftSwingHold)
				pose.swing = CraftSwingDown;
			else if (s < CraftSwingHit + CraftSwingHold + CraftSwingReturn) {
				const float u = (s - CraftSwingHit - CraftSwingHold) / CraftSwingReturn;
				pose.swing = CraftSwingDown * (1 - u * u * (3 - 2 * u));
			} else
				b.weaponSwing = -1;
		}
		// ロボット: 足は進んだ長さで交互に振れ (止まると止まる)、こぶしは撃った直後に前へ突き出して戻る
		pose.walk = b.wheelTravel / std::max(.05f, b.unit * .9f);
		pose.punch = b.weaponSwing >= 0 ? std::sin(3.1415927f * std::clamp(b.weaponSwing / .3f, 0.f, 1.f)) : 0.f;

		const float in = std::clamp(t / CraftPopTime, 0.f, 1.f), out = std::clamp(b.weaponForm / .12f, 0.f, 1.f);
		pose.scale = (in < 1 ? .72f + .28f * in + .16f * std::sin(3.1415927f * in) : 1.f) * (.85f + .15f * out);
		if (b.weaponShape == 0)
			pose = {};
	}
	// 車輪・履帯の物を回す: 体の前の向きに進んだ長さを足す (作る画面の見本では、止まっていても回って見えるようにゆっくり進める)
	{
		const auto& body = life_.bodies[0];
		V f{body.forward.x, 0, body.forward.z};
		const float len = Length(f);
		const float speed = b.phase == BattleStep::Craft
		                        ? kCraftPreviewRoll
		                        : (len > .01f ? (body.velocity.x * f.x + body.velocity.z * f.z) / len : 0.f);
		b.wheelTravel += speed * dt;
	}
}

// 爆発と分裂 (当たったとき・落ちたとき)。分裂は 1 回だけ (分かれた弾はもう分かれない)
void ChronoSystem::BurstFusedShot(GameContext& ctx, BattleShot& s, bool landed) {
	auto& b = battle_;
	const float unit = b.unit;
	auto L = [&](FuseTrait t) { return s.lv[size_t(t)]; };
	if (L(FuseTrait::Explode) > 0) {
		const float reach =
		    unit * (FuseExplodeReach + FuseExplodeStep * float(L(FuseTrait::Explode) - 1)) * std::sqrt(s.power);
		BattleImpact i;
		i.action = BattleAction::Throw;
		i.effect = ImpactEffect::Hit;
		i.shape = ImpactShape::Sphere;
		i.at = s.at;
		i.reach = reach;
		i.damage = s.damage * .8f;
		i.push = 3;
		i.radial = true;
		EmitBattleImpact(ctx, i);
		b.fx.push_back({s.at, reach, 0, .3f, {1, .6f, .25f, .6f}});
		// (作る画面の見本では、地面の揺れと粒は出さない: 光の輪だけ)
		if (b.phase != BattleStep::Craft)
			LifeImpact(ctx, ImpactStomp, s.at, {0, 1, 0}, std::min(1.f, .3f + reach / (unit * 6)));
	}
	if (L(FuseTrait::Split) > 0 && !s.split) {
		s.split = true;
		const int pieces = FuseSplitPieces + L(FuseTrait::Split) - 1;
		V flat{s.velocity.x, 0, s.velocity.z};
		const float speed = std::max(Length(flat), unit * 8);
		// (雪だるまは壁に当たって崩れたときに分かれるので、来た向きへ散らす)
		const float face = std::atan2(flat.x, flat.z) + (L(FuseTrait::Snowball) > 0 && landed ? 3.14159f : 0.f);

		for (int k = 0; k < pieces; ++k) {
			if (int(b.shots.size() + b.newShots.size()) >= ShotLimit())
				break;
			BattleShot c = s;
			c.split = true;
			c.trips = 0;
			c.lv[size_t(FuseTrait::Split)] = 0;
			c.radius *= FuseSplitScale;
			c.size *= FuseSplitScale;
			c.damage *= .6f;
			c.age = 0;
			c.life = std::max(.8f, s.life * .5f);
			c.hits = std::max(1, s.hits);
			const float a = face + (float(k) / float(std::max(1, pieces - 1)) - .5f) * 2.2f;
			const V d = Forward(a, 0);
			c.velocity = d * speed + V{0, c.rolling ? 0.f : unit * (landed ? 5.f : 2.f), 0};
			c.at = s.at + d * (s.radius * .6f);
			b.newShots.push_back(c);
		}
	}
}

// 揺らす: 当たった積み木 (target) のまわりの積み木にも当てる (当たった積み木には当てない)。まわりの積み木が崩れると、上の積み木も落ちる
void ChronoSystem::ShakeAround(GameContext& ctx, const BattleTarget& target, float damage, int level) {
	const float unit = battle_.unit;
	BattleImpact i;
	i.action = BattleAction::Throw;
	i.effect = ImpactEffect::Hit;
	i.shape = ImpactShape::Sphere;
	i.at = target.at;
	i.reach = target.radius + unit * (FuseShakeReach + FuseShakeStep * float(level - 1));
	i.damage = damage;
	i.push = 1.5f;
	i.radial = true;
	const std::vector<uint32_t> skip{target.id};
	// (文字は当たった所に 1 つだけ。まわりの積み木ごとに出すと画面が文字だらけになる)
	if (EmitBattleImpact(ctx, i, nullptr, &skip) > 0) {
		battle_.fx.push_back({target.at, i.reach, 0, .25f, {.9f, .8f, .55f, .5f}});
		battle_.pops.push_back({target.at + V{0, target.radius, 0}, "ぐらっ！", 0, {.95f, .8f, .45f, 1}});
	}
}
// ひび: 当たった積み木とそのまわりの積み木にひびを入れる (ひびの間は、受ける当たりが ChallengeFragileTake 倍で、硬さを無視する)
// 重ねたひび (レベル 2 から) は、当てた所から隣の積み木へ走って割っていく (TickCrackRuns)
void ChronoSystem::CrackAround(GameContext& ctx, const BattleTarget& target, int level) {
	BattleImpact i;
	i.action = BattleAction::Throw;
	i.effect = ImpactEffect::Weaken;
	i.at = target.at;
	i.reach = target.radius + battle_.unit * FuseCrackReach * (1 + FuseCrackGrow * float(level - 1));
	i.seconds = BattleWeakTime;
	if (EmitBattleImpact(ctx, i) > 0)
		battle_.pops.push_back({target.at + V{0, target.radius, 0}, "ピシッ", 0, {.85f, .9f, 1, 1}});
}

// 走るひび: 少しずつ間を空けて、今の所から一番近い積み木を割り、その先へ進む (割る数は決まっているので、広がり続けない)
void ChronoSystem::TickCrackRuns(GameContext& ctx, float dt) {
	auto& b = battle_;
	const float unit = b.unit;
	std::vector<int> close;
	for (size_t n = 0; n < b.crackRuns.size(); ++n) {
		auto& run = b.crackRuns[n];
		run.wait -= dt;
		if (run.wait > 0)
			continue;
		run.wait = FuseCrackRunGap;
		const float reach = unit * FuseCrackRunReach;
		const auto& targets = CollectBattleTargets();
		BattleTargetsNear(run.at.x - reach, run.at.z - reach, run.at.x + reach, run.at.z + reach, close);
		const BattleTarget* next = nullptr;
		float best = 1e9f;
		for (int index : close) {
			const auto& t = targets[size_t(index)];
			const size_t k = size_t(t.id - ChallengeBlockIdBase);
			const float d = Length(t.at - run.at);
			if (k < b.blocks.size() && b.blocks[k].alive && d < best && d < reach + t.radius) {
				best = d;
				next = &t;
			}
		}
		if (!next) {
			run.left = 0;
			continue;
		}
		const BattleTarget hit = *next;
		// (ひびの走った跡を、白い光の点でつなぐ)
		for (int k = 0; k < 4; ++k)
			b.fx.push_back({Lerp(run.at, hit.at, float(k) / 3), unit * .22f, 0, .3f, {.9f, .96f, 1, .95f}});
		auto& blk = b.blocks[size_t(hit.id - ChallengeBlockIdBase)];
		blk.fragile = std::max(blk.fragile, BattleWeakTime);
		DamageBlock(ctx, blk, run.damage, V{}, true);
		run.at = hit.at;
		--run.left;
	}
	b.crackRuns.erase(
	    std::remove_if(b.crackRuns.begin(), b.crackRuns.end(), [](const CrackRun& r) { return r.left <= 0; }),
	    b.crackRuns.end());
}

// 弾が終わる: 爆発・分裂。雪だるまは崩れて、くっつけた積み木をまわりへ飛ばす (大きいほど広く強く当たる)
void ChronoSystem::EndFusedShot(GameContext& ctx, BattleShot& s) {
	auto& b = battle_;
	if (s.age >= 99)
		return;
	if (s.lv[size_t(FuseTrait::Snowball)] > 0 && s.stuck > 0) {
		BattleImpact i;
		i.action = BattleAction::Throw;
		i.effect = ImpactEffect::Hit;
		i.shape = ImpactShape::Sphere;
		i.at = s.at;
		i.reach = s.radius * FuseSnowCrumbleReach;
		i.damage = s.damage * FuseSnowCrumble;
		i.push = 3;
		i.radial = true;
		EmitBattleImpact(ctx, i, nullptr, &s.hit);
		b.fx.push_back({s.at, i.reach, 0, .3f, {.85f, .92f, 1, .7f}});
		if (b.phase != BattleStep::Craft) {
			for (size_t k = 0; k < s.stuckColors.size(); ++k) {
				const float a = float(k) * 2.39996f;
				ChallengeDebris d;
				d.at = s.at + V{std::sin(a), .3f, std::cos(a)} * (s.radius * .7f);
				d.size = s.baseRadius * .9f;
				d.color = s.stuckColors[k];
				d.velocity = V{std::sin(a), 0, std::cos(a)} * (b.unit * 5) + V{0, b.unit * 6, 0};
				d.spin = V{6, -5, 7};
				b.debris.push_back(d);
			}
			LifeImpact(ctx, ImpactStomp, s.at, {0, 1, 0}, std::min(1.f, .3f + s.radius / (b.unit * 3)));
		}
	}
	BurstFusedShot(ctx, s, true);
	s.age = 99;
}

// 変形武器の弾: 性質ごとに動き、当たる
// 弾の下の地面の高さ。作る画面の見本では、ステージの起伏ではなく見本の箱の平らな床 (体の立つ高さ) にする
// (見本のスライムはステージの中に立っているので、坂や段の地面を使うと、向きによって弾がすぐ地面に着いて消え、見本の窓に映らない)
float ChronoSystem::ShotGround(V at) const {
	if (battle_.phase == BattleStep::Craft)
		return life_.bodies[0].at.y - 1.25f;
	return InkGround(at);
}

void ChronoSystem::TickFusedShot(GameContext& ctx, BattleShot& s, float dt) {
	auto& b = battle_;
	const auto& body = life_.bodies[0];
	const float unit = b.unit, R = DevourBodyRadius(body.mass);
	auto L = [&](FuseTrait t) { return s.lv[size_t(t)]; };
	if (s.age >= 99)
		return;
	s.age += dt;
	s.hitCool = std::max(0.f, s.hitCool - dt);
	s.spin += dt * (10 + 12 * float(L(FuseTrait::Spin)));
	const FusePattern pattern = s.pattern;
	// 衛星: 体のまわりを回る (重力・床・縁は無い)。回りながら、当たった相手にも少しあとでまた当たれる
	if (pattern == FusePattern::Orbit) {
		s.orbitAngle += dt * FuseOrbitTurn * (1 + .25f * float(L(FuseTrait::Speed)));
		const V around{std::sin(s.orbitAngle), 0, std::cos(s.orbitAngle)};
		const V tangent{around.z, 0, -around.x};
		const float wobble = L(FuseTrait::Float) > 0 ? .3f * R * std::sin(s.age * 3 + s.orbitAngle) : 0.f;
		s.at = body.at + around * s.orbitRadius + V{0, R * .2f + wobble, 0};
		s.velocity = tangent * (-FuseOrbitTurn * s.orbitRadius);
		if (std::fmod(s.age, .6f) < dt)
			s.hit.clear();
	}
	// 置き罠: 止まって待ち、相手が近づくと効く
	bool triggered = false;
	if (pattern == FusePattern::Mine) {
		s.velocity = {};
		s.at.y = ShotGround(s.at) + s.radius;
		BattleTarget close;
		triggered = s.age > .25f && NearestBattleTarget(s.at, unit * FuseMineReach, close);
		if (std::fmod(s.age, .5f) < dt)
			b.fx.push_back({s.at, unit * FuseMineReach * .7f, 0, .3f, {1, .45f, .35f, .35f}});
	}
	// 挟み撃ち: 開いた向きから内へ曲がる (前で交わったら、まっすぐに)
	if (s.curve != 0) {
		if (s.age > .8f)
			s.curve = 0;
		else {
			const float a = std::atan2(s.velocity.x, s.velocity.z) + s.curve * dt;
			const float sp = Length(V{s.velocity.x, 0, s.velocity.z});
			const V d = Forward(a, 0);
			s.velocity = {d.x * sp, s.velocity.y, d.z * sp};
		}
	}
	const bool stays = pattern == FusePattern::Orbit || pattern == FusePattern::Mine;
	V flat{s.velocity.x, 0, s.velocity.z};
	float speed = Length(flat);
	// (槍はまっすぐ宙を飛ぶ。大砲と降り注ぎは重力で落ちる)
	const bool falls = pattern == FusePattern::Mortar || pattern == FusePattern::Rain;
	// (挟み撃ちも宙を飛ぶ: 落ちると、曲がって前で交わる前に地面に着いて終わる)
	const bool flying = !stays && !falls && !s.aerial &&
	                    (pattern == FusePattern::Lance || pattern == FusePattern::Twin ||
	                     (!s.rolling && L(FuseTrait::Roll) == 0 &&
	                      (L(FuseTrait::Homing) > 0 || L(FuseTrait::Float) > 0 || s.returning)));
	// 追いかける: 近い相手へ向きを曲げる (当てた相手は追わない)
	auto steer = [&](V to, float rate) {
		to.y = 0;
		if (speed < .01f || Length(to) < .01f)
			return;
		const float now = std::atan2(flat.x, flat.z), want = std::atan2(to.x, to.z);
		const float turn = std::clamp(std::remainder(want - now, 6.2831853f), -rate * dt, rate * dt);
		const V d = Forward(now + turn, 0);
		s.velocity = {d.x * speed, s.velocity.y, d.z * speed};
		flat = {s.velocity.x, 0, s.velocity.z};
	};
	if (L(FuseTrait::Homing) > 0 && !s.returning && !stays && !falls) {
		BattleTarget target;
		if (NearestBattleTarget(s.at, unit * 30, target, &s.hit))
			steer(target.at - s.at, FuseHomingTurn * float(L(FuseTrait::Homing)));
	}
	// 戻ってくる: 体から FuseReturnReach 離れたら (遅い弾は時間の 7 割を過ぎたら) 体へ戻る (戻ったら消える。行きに当てた相手にもまた当たれる)
	// (何かに当たって当たれる数が無くなったときと、壁に当たったときも、消えずに戻り始める)
	const bool comesBack = L(FuseTrait::Return) > 0 && !stays && !falls && !s.aerial;
	auto turnBack = [&] {
		s.returning = true;
		s.curve = 0;
		s.hit.clear();
		s.hits = std::max(s.hits, FuseReturnHits);
	};
	if (L(FuseTrait::Return) > 0 && !stays && !s.returning &&
	    (Length(V{s.at.x - body.at.x, 0, s.at.z - body.at.z}) >
	         unit * (FuseReturnReach + FuseReturnReachStep * float(L(FuseTrait::Return) - 1)) ||
	     s.age > s.life * .7f))
		turnBack();
	if (s.returning) {
		V to = body.at - s.at;
		to.y = 0;
		if (Length(to) < R * 1.2f) {
			if (s.trips <= 0) {
				s.age = 99;
				return;
			}
			// 重ねた戻る: 体まで戻ったら、今の体の向きへもう一度飛んでいく
			--s.trips;
			s.returning = false;
			s.age = 0;
			s.hit.clear();
			s.hits = std::max(s.hits, FuseReturnHits);
			flat = Forward(FusedAimYaw(), 0) * speed;
			s.velocity = {flat.x, s.velocity.y, flat.z};
		} else
			steer(to, 8);
	}
	// 重ねた転がる: 転がるほど速くなる
	if (s.rolling && L(FuseTrait::Roll) > 1 && speed > .01f && speed < unit * FuseSpeed * FuseRollRushMax) {
		const float rush = std::exp(FuseRollRush * float(L(FuseTrait::Roll) - 1) * dt);
		s.velocity = {s.velocity.x * rush, s.velocity.y, s.velocity.z * rush};
		flat = {s.velocity.x, 0, s.velocity.z};
		speed *= rush;
	}
	// 上下: 転がる・浮く・放物線 (衛星と罠は動きを上で決めた)
	if (stays || s.aerial) {
	} else if (s.rolling) {
		s.at.y = ShotGround(s.at) + s.radius;
		s.velocity.y = 0;
		if (L(FuseTrait::Roll) == 0 && L(FuseTrait::Snowball) == 0) {
			const float k = std::exp(-ChallengeThrowRoll * dt);
			s.velocity.x *= k;
			s.velocity.z *= k;
			if (speed < unit * 1.2f) {
				EndFusedShot(ctx, s);
				return;
			}
		}
	} else if (flying) {
		// (ふわふわの弾も、地面の積み木 1 段に当たれる高さで揺れる)
		const float want =
		    ShotGround(s.at) + R * .6f +
		    (L(FuseTrait::Float) > 0 ? unit * (FuseFloatHeight + FuseFloatWave * std::sin(s.age * 3)) : 0.f);
		s.at.y += (want - s.at.y) * std::min(1.f, dt * 4);
		s.velocity.y = 0;
	} else
		s.velocity.y -= unit * FuseGravity * (L(FuseTrait::Float) > 0 ? .35f : 1.f) * dt;
	if (!stays) {
		const V before = s.at;
		s.at = s.at + s.velocity * dt;
		// 積み木の街: 橋・坂・塔・手すりに当たる (速い弾でも薄い橋をすり抜けない)。上から落ちたら面の上に乗る (下の床の処理で跳ねる・転がる)。
		// 壁に当たったら、跳ねる・転がる・戻る弾は跳ね返り、ほかは終わる
		V hit, n;
		bool wall = false;
		// (作る画面の見本の弾は、ステージの橋・坂・壁に当てない: 見本は無地の箱の中で撃って見せる)
		if (b.phase != BattleStep::Craft && BlocksSweep(before, s.at, unit * ChallengeBlocksStep, hit, n, wall)) {
			if (L(FuseTrait::Bounce) > 0 && s.bounces > 0 && !s.rolling && !flying) {
				// 跳ねる弾: 当たった面 (床・坂・壁) の向きで跳ね返る (坂でも壁でも同じ決まり)。床や坂では跳ねた数を数え、爆発する弾は爆発する
				const float into = Dot(s.velocity, n);
				if (into < 0) {
					s.velocity = s.velocity - n * (into * 1.75f);
					if (n.y > .3f && Dot(s.velocity, n) < unit * 5)
						s.velocity = s.velocity + n * (unit * 5 - Dot(s.velocity, n));
					s.hit.clear();
				}
				s.at = wall ? hit : hit + V{0, s.radius * .5f, 0};
				if (!wall) {
					--s.bounces;
					if (L(FuseTrait::Explode) > 0)
						BurstFusedShot(ctx, s, true);
				}
			} else if (!wall)
				s.at.y = std::max(s.at.y, hit.y);
			else if (L(FuseTrait::Bounce) > 0 || (s.rolling && L(FuseTrait::Snowball) == 0) || s.returning) {
				// 跳ね終わった弾・転がる弾・戻る弾: 壁の横の向きで跳ね返る
				s.at = hit;
				V side{n.x, 0, n.z};
				side = Length(side) > 1e-3f ? Unit(side) : V{0, 0, 1};
				const float into = Dot(s.velocity, side);
				if (into < 0) {
					s.velocity = s.velocity - side * (2 * into);
					s.hit.clear();
				}
			} else if (comesBack) {
				s.at = hit;
				turnBack();
			} else {
				s.at = hit;
				EndFusedShot(ctx, s);
				return;
			}
		}
	}
	// 積み木の街: 着地しない弾 (体のまわりを回る衛星・宙を飛ぶ弾・転がる弾) は、地面・坂・橋の中に入らない
	// (体の高さに合わせて回る衛星や、地面からの高さへ遅れて追いつく弾が、上り坂や丘の中を通らないように)
	if ((BlocksStageActive() || b.phase == BattleStep::Craft) &&
	    (pattern == FusePattern::Orbit || flying || s.rolling)) {
		const float floor = ShotGround(s.at) + s.radius * .5f;
		if (s.at.y < floor)
			s.at.y = floor;
	}
	// 飛行機の拡散弾: 地面に着いたら終わる
	if (s.aerial && s.at.y < ShotGround(s.at) + s.radius * .3f) {
		EndFusedShot(ctx, s);
		return;
	}
	// 床に落ちた: 跳ねる・転がり始める (当たれる数が残っていれば)・終わる。落ちた所に体液
	// (宙の弾 (キット) は上の「地面に着いたら終わる」だけ: ここで半径の半分の高さで終わらせると、狙った地面へ下りる前に消える)
	if (!s.rolling && !flying && !stays && !s.aerial) {
		const float floor = ShotGround(s.at) + s.radius * .5f;
		// (着くのは下りているときだけ。上がっている途中に床より下とすると、大きな弾が撃った瞬間に着いて終わる)
		if (s.at.y < floor && (s.velocity.y <= 0 || s.at.y < ShotGround(s.at))) {
			s.at.y = floor;
			if (s.bounces > 0) {
				--s.bounces;
				s.velocity.y = std::max(std::abs(s.velocity.y) * .75f, unit * 5);
				if (L(FuseTrait::Explode) > 0)
					BurstFusedShot(ctx, s, true);
			} else if (s.hits > 0 && L(FuseTrait::Explode) == 0 && L(FuseTrait::Split) == 0) {
				s.rolling = true;
				s.velocity.y = 0;
			} else {
				EndFusedShot(ctx, s);
				return;
			}
		}
	}
	// 積み木の街・ステージの縁: 跳ねる・転がる弾は跳ね返る。ほかは終わる
	// (作る画面の見本の弾は見ない: 見本のスライムはステージの外にいるので、縁で押し戻すと弾が全部ステージの縁へ飛んで、見本の窓に映らない)
	if (b.phase != BattleStep::Craft) {
		const V c = b.arenaAt;
		bool out = false;
		V n{};
		// (積み木の街は四角い縁の柵。戦う円の縁で消すと、広い街の途中で弾が見えない壁に当たって消える)
		if (BlocksStageActive()) {
			const float half = ChallengeBlocksHalf * unit - s.radius;
			if (s.at.x - c.x > half) {
				n = {-1, 0, 0};
				out = true;
				s.at.x = c.x + half;
			} else if (c.x - s.at.x > half) {
				n = {1, 0, 0};
				out = true;
				s.at.x = c.x - half;
			}
			if (s.at.z - c.z > half) {
				n = {0, 0, -1};
				out = true;
				s.at.z = c.z + half;
			} else if (c.z - s.at.z > half) {
				n = {0, 0, 1};
				out = true;
				s.at.z = c.z - half;
			}
		} else if (b.arenaRadius > 0) {
			V o = s.at - c;
			o.y = 0;
			const float len = Length(o);
			if (len > b.arenaRadius - s.radius && len > .01f) {
				n = o * (-1 / len);
				out = true;
				s.at = c + o * ((b.arenaRadius - s.radius) / len) + V{0, s.at.y - c.y, 0};
			}
		}
		if (out && !stays) {
			if (L(FuseTrait::Bounce) > 0 || (s.rolling && L(FuseTrait::Snowball) == 0) || s.returning) {
				const float into = Dot(s.velocity, n);
				if (into < 0) {
					s.velocity = s.velocity - n * (2 * into);
					s.hit.clear();
				}
			} else if (comesBack)
				turnBack();
			else {
				EndFusedShot(ctx, s);
				return;
			}
		}
	}
	// 吸い寄せる: まわりの相手を少しずつ引き寄せる
	if (L(FuseTrait::Magnet) > 0) {
		s.pulse -= dt;
		if (s.pulse <= 0) {
			s.pulse = .3f;
			BattleImpact i;
			i.action = BattleAction::Throw;
			i.effect = ImpactEffect::Pull;
			i.at = s.at;
			i.reach = unit * FuseMagnetReach * float(L(FuseTrait::Magnet));
			i.push = 1.5f;
			i.pullCap = unit * 1.5f;
			i.bigScale = .3f;
			EmitBattleImpact(ctx, i);
		}
	}
	// 飛んだ跡の粒 (細い物でも道すじが分かるように)
	if (pattern != FusePattern::Mine && std::fmod(s.age, .04f) < dt)
		b.fx.push_back({s.at, s.radius * .4f, 0, .22f, {.55f, .8f, 1, .8f}});
	// 当たり: 回る弾は当たりが広く、何体にも当たる
	if (s.hits > 0 && s.hitCool <= 0 && (pattern != FusePattern::Mine || triggered)) {
		const float reach = pattern == FusePattern::Mine ? unit * FuseMineReach * 1.3f * std::sqrt(float(s.touch))
		                                                 : s.radius * (1 + FuseSpinGrow * float(L(FuseTrait::Spin)));
		BattleImpact i;
		i.action = BattleAction::Throw;
		i.effect = ImpactEffect::Hit;
		i.shape = ImpactShape::Sphere;
		i.at = s.at;
		i.reach = reach;
		i.flat = s.rolling;
		i.dir = flat;
		i.damage = s.damage;
		i.push = s.push;
		// (雪だるまは、触れた積み木を全部まとめて巻き込む)
		const bool snowball = L(FuseTrait::Snowball) > 0;
		// (ほかの弾は、強化の大きさの分だけまとめて巻き込む)
		i.limit = L(FuseTrait::Spin) > 0 || pattern == FusePattern::Mine || snowball ? 0 : std::max(1, s.touch);
		if (pattern == FusePattern::Mine)
			i.radial = true;
		std::vector<BattleTarget> touched;
		if (EmitBattleImpact(ctx, i, &touched, &s.hit) > 0) {
			// (罠は 1 回効いたら終わる)
			if (pattern == FusePattern::Mine)
				s.hits = 1;
			for (const auto& t : touched) {
				s.hit.push_back(t.id);
				// 揺らす・ひび・熱い: 当てた積み木 (揺らすとひびは、そのまわりも) に、続けて効き目を出す
				auto extra = [&](ImpactEffect e, float seconds, float damage, const char* label) {
					BattleImpact x;
					x.action = BattleAction::Throw;
					x.effect = e;
					x.at = t.at;
					x.reach = t.radius + unit;
					x.only = t.id;
					x.limit = 1;
					x.seconds = seconds;
					x.damage = damage;
					x.label = label;
					EmitBattleImpact(ctx, x);
				};
				if (L(FuseTrait::Stun) > 0)
					ShakeAround(ctx, t, s.damage * FuseShakeShare, L(FuseTrait::Stun));
				if (L(FuseTrait::Weaken) > 0)
					CrackAround(ctx, t, L(FuseTrait::Weaken));
				if (L(FuseTrait::Burn) > 0)
					extra(
					    ImpactEffect::Burn, BattleBurnTime, BattleBurnDps * s.power * float(L(FuseTrait::Burn)),
					    "じりじり");
				// 雪だるま: 当てた積み木をくっつけて大きくなる (大きくなった分だけ当たりも強く)
				if (snowball) {
					++s.stuck;
					const float before = s.radius;
					s.radius = std::min(
					    s.baseRadius * FuseSnowMax,
					    s.radius + s.baseRadius * FuseSnowGrow * float(L(FuseTrait::Snowball)));
					s.size *= s.radius / before;
					s.damage *= s.radius / before;
					if (s.stuckColors.size() < 28 && t.id >= ChallengeBlockIdBase &&
					    t.id - ChallengeBlockIdBase < b.blocks.size()) {
						const auto& blk = b.blocks[size_t(t.id - ChallengeBlockIdBase)];
						s.stuckColors.push_back(BlockColor(blk.type, blk.id, blk.color));
					}
				}
			}
			// 重ねたひび: 当てた所から隣の積み木へ走る (1 回の当たりで 1 本)
			if (const int run = FuseCrackRun(L(FuseTrait::Weaken)); run > 0)
				b.crackRuns.push_back({touched.front().at, run, FuseCrackRunGap, s.damage});
			b.fx.push_back({s.at, reach * 1.4f, 0, .18f, {1, .85f, .4f, .8f}});
			s.hitCool = .08f;
			// (雪だるまは当たっても消えず、跳び移る・跳ねるもしない: 転がり続けて、触れた積み木を巻き込む)
			if (!snowball) {
				s.hits -= 1;
				BurstFusedShot(ctx, s, false);
				// 跳び移る: 次に近い相手へ (いれば当たれる数も戻る)。跳ねる: 当たった相手から離れる向きへ跳ねる
				BattleTarget next;
				if (s.chain > 0 && NearestBattleTarget(s.at, unit * 12, next, &s.hit)) {
					--s.chain;
					V to = next.at - s.at;
					to.y = 0;
					s.velocity = Unit(to) * std::max(speed, unit * 14) + V{0, s.velocity.y, 0};
					s.hits = std::max(s.hits, 1);
					PlayDevourSound(devourSounds_.note, .35f, 1.9f);
				} else if (L(FuseTrait::Bounce) > 0 && s.hits > 0 && !touched.empty()) {
					V away = s.at - touched.front().at;
					away.y = 0;
					away = Length(away) > .01f ? Unit(away) : V{0, 0, 1};
					s.velocity = V{away.x * speed, flying || s.rolling ? 0.f : unit * 6, away.z * speed};
				}
				if (s.hits <= 0 && comesBack) {
					// (行きで当たりきったら戻り始める。帰りで当たりきったら、もう当たらずに戻る)
					if (!s.returning)
						turnBack();
				} else if (s.hits <= 0) {
					EndFusedShot(ctx, s);
					return;
				}
			}
		}
	}
	if (s.age > s.life)
		EndFusedShot(ctx, s);
}
// 水の粒の大きさの基準: 戦う間は unit。作る画面の見本は unit を 1 割に縮めているので、体の大きさから決める (見本の窓に弧が収まる)
float ChronoSystem::WaterUnit() const {
	return battle_.phase == BattleStep::Craft ? DevourBodyRadius(life_.bodies[0].mass) * .2f : battle_.unit;
}

// 完全版 消防車: 屋根の前のノズルの位置と、水の出る速さ (体の向き = 狙いへ、少し上向き)
void ChronoSystem::SprayNozzle(V& at, V& velocity) const {
	const auto& body = life_.bodies[0];
	const float R = DevourBodyRadius(body.mass), unit = WaterUnit();
	const V front = Forward(FusedAimYaw(), 0);
	// (ドラゴンの炎は、前に持ち上げた頭の口から、まっすぐ少し下へ)
	if (battle_.sprayKind == 2) {
		at = body.at + front * (R * 1.05f) + V{0, R * .9f, 0};
		// (前の地面の積み木の高さへ向けて吹く: 頭の高さのまままっすぐだと、積み木の上を通り過ぎる)
		const V to = at + front * (unit * KitFireSpeed * KitFireTime * .55f);
		const V aimAt{to.x, ShotGround(to) + unit * .45f, to.z};
		velocity = Unit(aimAt - at) * (unit * KitFireSpeed);
		return;
	}
	at = body.at + front * (R * .75f) + V{0, R * .55f, 0};
	const float speed = unit * KitSpraySpeed;
	velocity = front * (speed * std::cos(KitSprayLift)) + V{0, speed * std::sin(KitSprayLift), 0};
}

// 放水 1 回分の当たり: 水の弧を細かく区切った線 (街の物や地面に当たったらそこまで) と、落ちた所のしぶき。
// 同じ積み木には続けて当たらない (rehit) ので、押し続けると弧に沿った積み木が次々に崩れる
void ChronoSystem::SprayWater(GameContext& ctx) {
	auto& b = battle_;
	if (b.phase == BattleStep::Craft)
		return;
	const float unit = b.unit;
	V p, v;
	SprayNozzle(p, v);
	const bool fire = b.sprayKind == 2;
	const float g = fire ? -unit * KitFireRise : unit * KitSprayGravity,
	            power = CraftPower(b.weapon.points[1], b.weapon.caps[1], b.weapon.special),
	            grow = CraftSize(b.weapon.points[1], b.weapon.caps[1], b.weapon.special);
	BattleImpact base;
	base.action = BattleAction::Throw;
	base.effect = ImpactEffect::Hit;
	base.shape = ImpactShape::Segment;
	base.flat = false;
	base.width = unit * KitSprayWidth * grow;
	base.damage = BattleThrowDamage * ChallengePowerNow() * power * (fire ? KitFireDamage : KitSprayDamage);
	base.push = KitSprayPush;
	base.dir = Unit(V{v.x, 0, v.z});
	base.limit = 0;
	base.source = 0x5917A7E1u;
	base.rehit = .22f;
	// 炎: 口から前へ広がる扇の当たり (地面の積み木をまとめて焼く)。通った所の積み木は燃えて、しばらくじわじわ壊れる
	if (fire) {
		const auto& body = life_.bodies[0];
		BattleImpact cone = base;
		cone.shape = ImpactShape::Cone;
		cone.flat = true;
		cone.at = body.at;
		cone.reach = DevourBodyRadius(body.mass) + unit * KitFireReach;
		// (強化の大きさで炎の扇が広がる)
		cone.cone = std::max(.2f, KitFireCone - .15f * (grow - 1));
		EmitBattleImpact(ctx, cone);
		BattleImpact burn = cone;
		burn.effect = ImpactEffect::Burn;
		burn.seconds = BattleBurnTime;
		burn.damage = BattleBurnDps * power * 1.5f;
		burn.source = 0x5917A7E2u;
		EmitBattleImpact(ctx, burn);
		return;
	}
	const float step = .05f;
	for (float t = 0; t < 2.5f; t += step) {
		V next = p + v * step;
		v.y -= g * step;
		V hit, n;
		bool wall = false, stop = false;
		if (BlocksSweep(p, next, unit * ChallengeBlocksStep, hit, n, wall)) {
			next = hit;
			stop = true;
		} else if (next.y < ShotGround(next)) {
			next.y = ShotGround(next);
			stop = true;
		}
		BattleImpact i = base;
		i.at = p;
		i.to = next;
		EmitBattleImpact(ctx, i);
		p = next;
		if (stop)
			break;
	}
	// 水: 落ちた所のしぶき
	BattleImpact splash = base;
	splash.shape = ImpactShape::Sphere;
	splash.at = p;
	splash.reach = unit * KitSpraySplash * std::sqrt(grow);
	splash.radial = true;
	EmitBattleImpact(ctx, splash);
}

// 水の粒: 放水している間はノズルから出し (少しばらつかせる)、重力で落ちる。地面に着いたら小さなしぶきの粒に分かれて消える
void ChronoSystem::TickWater(float dt) {
	auto& b = battle_;
	const float unit = WaterUnit();
	auto rnd = [&] {
		b.sprayRand = b.sprayRand * 1664525u + 1013904223u;
		return float(b.sprayRand >> 8) / 16777216.f;
	};
	const float g = unit * KitSprayGravity;
	if (b.sprayLeft > 0) {
		b.sprayLeft -= dt;
		V at, v;
		SprayNozzle(at, v);
		const float speed = Length(v);
		const bool fire = b.sprayKind == 2;
		b.sprayCarry += dt * (fire ? 200 : 240);
		while (b.sprayCarry >= 1 && b.water.size() < 1400) {
			b.sprayCarry -= 1;
			WaterDrop d;
			// (炎は広がって、速さもばらつく)
			const float yaw = (rnd() - .5f) * (fire ? .35f : .09f), pitch = (rnd() - .5f) * (fire ? .22f : .07f),
			            k = fire ? .7f + rnd() * .45f : .93f + rnd() * .12f;
			const V f = Unit(V{v.x, 0, v.z}), side{f.z, 0, -f.x};
			V dir = Unit(v) + side * yaw + V{0, pitch, 0};
			d.velocity = Unit(dir) * (speed * k);
			// (1 フレームの中で出た時間をずらして、粒が塊にならず線になるように)
			const float early = rnd() * dt;
			d.at = at + d.velocity * early + side * ((rnd() - .5f) * unit * .25f);
			d.age = early;
			d.life = fire ? KitFireTime * (.75f + rnd() * .4f) : 2.5f;
			d.size = unit * (fire ? .3f + rnd() * .2f : .22f + rnd() * .16f);
			d.fire = fire;
			b.water.push_back(d);
		}
	} else
		b.sprayCarry = 0;
	const size_t count = b.water.size();
	for (size_t k = 0; k < count; ++k) {
		auto& d = b.water[k];
		d.age += dt;
		d.velocity.y -= (d.fire ? -unit * KitFireRise : g * (d.splash ? .8f : 1.f)) * dt;
		d.at = d.at + d.velocity * dt;
		if (d.splash || d.age >= d.life)
			continue;
		const float ground = ShotGround(d.at);
		// (炎の粒は地面をはって進む)
		if (d.fire) {
			if (d.at.y < ground + d.size)
				d.at.y = ground + d.size, d.velocity.y = std::max(d.velocity.y, 0.f);
			continue;
		}
		if (d.at.y < ground) {
			d.age = d.life;
			if (b.water.size() < 1600)
				for (int s = 0; s < 2; ++s) {
					WaterDrop sp;
					const float a = rnd() * 6.2831853f, out = unit * (1.5f + rnd() * 3);
					sp.at = {d.at.x, ground + unit * .1f, d.at.z};
					sp.velocity = V{std::sin(a) * out, unit * (3 + rnd() * 4), std::cos(a) * out} + d.velocity * .15f;
					sp.velocity.y = std::abs(sp.velocity.y);
					sp.life = .35f + rnd() * .2f;
					sp.size = d.size * .7f;
					sp.splash = true;
					b.water.push_back(sp);
				}
		}
	}
	b.water.erase(
	    std::remove_if(b.water.begin(), b.water.end(), [](const WaterDrop& d) { return d.age >= d.life; }),
	    b.water.end());
}

} // namespace Game
