// WeaponFusedShot.cpp
// 作った武器の弾を撃ち、飛ばし、当てる。
#include "WeaponCraftShared.h"

namespace Game {

// ---- チャレンジで使う ----
// 弾を 1 つ作る: 性質で速さ・大きさ・当たりが決まる (撃ち方ごとの置き方と飛び方は、呼んだ側で変える)
BattleShot ChronoSystem::MakeFusedShot(float yaw) const {
	const auto& b = battle_;
	const auto& w = b.weapon;
	const auto& body = life_.bodies[0];
	const float unit = b.unit, R = DevourBodyRadius(body.mass);
	auto L = [&](FuseTrait t) { return w.lv[size_t(t)]; };
	const float power = CraftPower(w.points[1], w.caps[1]);
	const bool roll = L(FuseTrait::Roll) > 0,
	           flying = !roll && (L(FuseTrait::Homing) > 0 || L(FuseTrait::Float) > 0 || L(FuseTrait::Return) > 0);
	const float speed = unit * FuseSpeed * (1 + FuseSpeedStep * float(L(FuseTrait::Speed))) /
	                    (1 + FuseHeavySlow * float(L(FuseTrait::Heavy))) *
	                    (L(FuseTrait::Float) > 0 ? FuseFloatSlow : 1.f);
	const float radius = unit * FuseRadius * BattleItemScale(unit, w.items[0].radius) * std::sqrt(power) *
	                     (1 + FuseHeavyGrow * float(L(FuseTrait::Heavy)));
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
	s.bounces = FuseBounces * L(FuseTrait::Bounce);
	s.chain = FuseChainHops * L(FuseTrait::Chain);
	s.life = FuseLife + FuseFloatLife * float(L(FuseTrait::Float)) + FuseBounceLife * float(L(FuseTrait::Bounce)) +
	         FuseReturnLife * float(L(FuseTrait::Return)) + (roll ? 1.f : 0.f);
	s.push = 3 * (1 + float(L(FuseTrait::Heavy)));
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

float ChronoSystem::WeaponMoveScale() const {
	return WeaponsActive() && battle_.weapon.filled > 0 ? FuseMoveScale(battle_.weapon.lv) : 1.f;
}

// 撃つ: 性質の組み合わせで決まる撃ち方 (FusePatternOf) で、1 回の数だけ撃つ (回数の制限はない。連射の間隔ごと)。体は武器の形になる
void ChronoSystem::UseBattleWeapon(GameContext&) {
	auto& b = battle_;
	auto& w = b.weapon;
	if (w.filled <= 0 || w.cool > 0)
		return;
	auto& body = life_.bodies[0];
	const float unit = b.unit, R = DevourBodyRadius(body.mass);
	auto L = [&](FuseTrait t) { return w.lv[size_t(t)]; };
	const FusePattern pattern = FusePatternOf(w.lv);
	const int shots = FuseShotCount(pattern, w.points[0], w.caps[0]);
	const float interval = CraftInterval(w.points[2], L(FuseTrait::Heavy), w.caps[2]) * FusePatternInterval(pattern);
	w.cool = interval;
	const float aim = FusedAimYaw();
	auto room = [&] { return FuseShotLimit - int(b.shots.size()); };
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
	const V front = Forward(aim, 0), right{front.z, 0, -front.x};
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
		w.burstClock = FuseBurstGap;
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

// 体の特徴: 体当たり (回る・重い・熱い・止める) と、歩いた跡を塗る (塗り)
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
		const float power = CraftPower(w.points[1], w.caps[1]);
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
			b.weapon.burstClock += FuseBurstGap;
			--b.weapon.burstLeft;
			if (int(b.shots.size()) < FuseShotLimit)
				b.shots.push_back(MakeFusedShot(FusedAimYaw()));
		}
	}
	if (b.phase != BattleStep::Craft)
		TickWeaponBody(ctx, dt);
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
		const float face = std::atan2(flat.x, flat.z);
		for (int k = 0; k < pieces; ++k) {
			if (int(b.shots.size() + b.newShots.size()) >= FuseShotLimit)
				break;
			BattleShot c = s;
			c.split = true;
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
void ChronoSystem::CrackAround(GameContext& ctx, const BattleTarget& target) {
	BattleImpact i;
	i.action = BattleAction::Throw;
	i.effect = ImpactEffect::Weaken;
	i.at = target.at;
	i.reach = target.radius + battle_.unit * FuseCrackReach;
	i.seconds = BattleWeakTime;
	if (EmitBattleImpact(ctx, i) > 0)
		battle_.pops.push_back({target.at + V{0, target.radius, 0}, "ピシッ", 0, {.85f, .9f, 1, 1}});
}

// 弾が終わる: 爆発・分裂・壁 (止まった所に積み木の塔。多すぎないように 6 つまで)
void ChronoSystem::EndFusedShot(GameContext& ctx, BattleShot& s) {
	auto& b = battle_;
	if (s.age >= 99)
		return;
	BurstFusedShot(ctx, s, true);
	// (作る画面の見本では壁を建てない: チャレンジの場に残ってしまう)
	if (s.lv[size_t(FuseTrait::Wall)] > 0 && b.phase != BattleStep::Craft) {
		int towers = 0;
		for (const auto& pl : b.placed)
			if (pl.kind == BattleAction::Tower)
				++towers;
		if (towers < 6) {
			const float R = DevourBodyRadius(life_.bodies[0].mass);
			BattlePlaced t;
			t.kind = BattleAction::Tower;
			t.visual = s.visual;
			t.itemRadius = s.radius;
			t.at = s.at;
			t.at.y = ShotGround(t.at);
			V f{s.velocity.x, 0, s.velocity.z};
			t.dir = Length(f) > .01f ? Unit(f) : V{0, 0, 1};
			t.radius = R * BattleTowerHalf * .7f * float(s.lv[size_t(FuseTrait::Wall)]);
			t.size = std::max(R * .5f, b.unit * .45f);
			t.life = BattleTowerLife;
			t.power = s.power;
			b.placed.push_back(t);
			BattleImpact z;
			z.action = BattleAction::Tower;
			z.effect = ImpactEffect::Zone;
			z.at = t.at;
			z.reach = t.radius;
			EmitBattleImpact(ctx, z);
		}
	}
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
	const bool flying = !stays && !falls &&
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
	if (L(FuseTrait::Return) > 0 && !stays && !s.returning &&
	    (Length(V{s.at.x - body.at.x, 0, s.at.z - body.at.z}) > unit * FuseReturnReach || s.age > s.life * .7f)) {
		s.returning = true;
		s.hit.clear();
		s.hits = std::max(s.hits, 1);
	}
	if (s.returning) {
		V to = body.at - s.at;
		to.y = 0;
		if (Length(to) < R * 1.2f) {
			s.age = 99;
			return;
		}
		steer(to, 8);
	}
	// 上下: 転がる・浮く・放物線 (衛星と罠は動きを上で決めた)
	if (stays) {
	} else if (s.rolling) {
		s.at.y = ShotGround(s.at) + s.radius;
		s.velocity.y = 0;
		if (L(FuseTrait::Roll) == 0) {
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
			else if (L(FuseTrait::Bounce) > 0 || s.rolling || s.returning) {
				// 跳ね終わった弾・転がる弾・戻る弾: 壁の横の向きで跳ね返る
				s.at = hit;
				V side{n.x, 0, n.z};
				side = Length(side) > 1e-3f ? Unit(side) : V{0, 0, 1};
				const float into = Dot(s.velocity, side);
				if (into < 0) {
					s.velocity = s.velocity - side * (2 * into);
					s.hit.clear();
				}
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
	// 床に落ちた: 跳ねる・転がり始める (当たれる数が残っていれば)・終わる。落ちた所に体液
	if (!s.rolling && !flying && !stays) {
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
			if (L(FuseTrait::Bounce) > 0 || s.rolling || s.returning) {
				const float into = Dot(s.velocity, n);
				if (into < 0) {
					s.velocity = s.velocity - n * (2 * into);
					s.hit.clear();
				}
			} else {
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
		const float reach = pattern == FusePattern::Mine ? unit * FuseMineReach * 1.3f * std::sqrt(s.power)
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
		i.limit = L(FuseTrait::Spin) > 0 || pattern == FusePattern::Mine ? 0 : 1;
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
					CrackAround(ctx, t);
				if (L(FuseTrait::Burn) > 0)
					extra(
					    ImpactEffect::Burn, BattleBurnTime, BattleBurnDps * s.power * float(L(FuseTrait::Burn)),
					    "じりじり");
			}
			s.hits -= 1;
			b.fx.push_back({s.at, reach * 1.4f, 0, .18f, {1, .85f, .4f, .8f}});
			s.hitCool = .08f;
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
			if (s.hits <= 0) {
				EndFusedShot(ctx, s);
				return;
			}
		}
	}
	if (s.age > s.life)
		EndFusedShot(ctx, s);
}

} // namespace Game
