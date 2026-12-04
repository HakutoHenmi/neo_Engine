// BattleAbility.cpp
// チャレンジ中の能力 (撃つ・置く・跳ねる…) の始まりと毎フレームの動き。
#include "DevourBattleShared.h"

namespace Game {

// 能力を始める: 体の形を変え (投げる以外)、能力の時間と強さを決める。当たりは TickBattleAbility で進める
void ChronoSystem::StartBattleAbility(GameContext& ctx, BattleAction action, const BattleItem& item) {
	auto& b = battle_;
	auto& body = life_.bodies[0];
	const auto& stage = CurrentDevourStage();
	const float R = DevourBodyRadius(body.mass);
	const V aim = Forward(yaw_, 0);
	body.forward = aim;
	// 体を形に変える (同じ形ならそのまま続ける)
	auto setTool = [&](int shape, float seconds) {
		if (b.toolShape != shape) {
			b.toolShape = shape;
			b.toolAge = 0;
			b.toolPose = b.toolPrevious = {};
		}
		b.toolLeft = seconds;
	};
	b.ability = action;
	b.abilityAge = 0;
	b.abilityLeft = BattleActionTime(action);
	b.abilityPower = action == BattleAction::Heal ? BattlePower(stage, body.mass) : ChallengePowerNow();
	b.abilityItem = BattleItemScale(b.unit, item.radius);
	b.abilityTick = 0;
	b.abilityHit = false;
	b.abilityHitAt = -1;
	b.dashDir = aim;
	b.abilitySource = b.impactSerial++;
	// 衝撃を作る (能力・効き目・形。中心は体、向きは狙っている向き)
	auto make = [&](ImpactEffect effect, ImpactShape shape) {
		BattleImpact i;
		i.action = action;
		i.effect = effect;
		i.shape = shape;
		i.at = body.at;
		i.dir = aim;
		return i;
	};
	// 自分に効く能力・場所に置く能力も、体のまわり (置いた所) に衝撃を出して知らせる (チャレンジの物が反応できるように)
	auto self = [&](float reach) {
		BattleImpact i = make(ImpactEffect::Self, ImpactShape::Sphere);
		i.reach = reach;
		EmitBattleImpact(ctx, i);
	};
	auto zone = [&](V at, float reach) {
		BattleImpact i = make(ImpactEffect::Zone, ImpactShape::Sphere);
		i.at = at;
		i.reach = reach;
		EmitBattleImpact(ctx, i);
	};
	switch (action) {
	case BattleAction::Throw: {
		const float speed = battle_.unit * 11;
		BattleShot shot;
		shot.at = body.at + aim * (R * .8f) + V{0, R * .4f, 0};
		shot.velocity = aim * speed + V{0, speed * .12f, 0};
		shot.visual = item.visual;
		shot.push = 3;
		shot.radius = std::max(item.radius, battle_.unit * .2f);
		shot.damage = BattleThrowDamage * b.abilityPower * b.abilityItem;
		shot.by = action;
		// (チャレンジ: 大きい物ほど当たる数が多く、床に落ちても転がって当たり続ける)
		shot.hits = ChallengeThrowHits(b.abilityItem);
		b.shots.push_back(shot);
		b.abilityLeft = 0;
		PlayDevourSound(devourSounds_.pounce, .6f, 1.1f);
		break;
	}
	case BattleAction::Ride:
	case BattleAction::Rc:
		setTool(BattleCarShape, b.abilityLeft + .25f);
		PlayDevourSound(devourSounds_.pounce, .8f, .8f);
		LifeImpact(ctx, ImpactTireLaunch, body.at, aim, 1);
		break;
	case BattleAction::Roll:
		setTool(GimmickBallShape, b.abilityLeft + .2f);
		PlayDevourSound(devourSounds_.pounce, .8f, .6f);
		LifeImpact(ctx, ImpactTireLaunch, body.at, aim, 1);
		break;
	case BattleAction::Fly:
		setTool(GimmickPlaneShape, b.abilityLeft + .2f);
		PlayDevourSound(devourSounds_.pounce, .7f, 1.3f);
		break;
	case BattleAction::Smash:
		setTool(BattleHammerShape, b.abilityLeft);
		b.abilityHitAt = BattleSmashWindup + BattleSmashSwing;
		PlayDevourSound(devourSounds_.morph, .5f, 1.2f);
		break;
	case BattleAction::Sword:
		setTool(BattleSwordShape, b.abilityLeft);
		b.abilityHitAt = .16f;
		PlayDevourSound(devourSounds_.morph, .5f, 1.4f);
		break;
	case BattleAction::Spring:
		setTool(BattleSpringShape, b.abilityLeft);
		b.abilityHitAt = .65f;
		PlayDevourSound(devourSounds_.morph, .5f, .9f);
		break;
	case BattleAction::Guard:
		setTool(BattleShieldShape, BattleGuardTime);
		b.guard = BattleGuardTime;
		self(R * 1.2f);
		PlayDevourSound(devourSounds_.morph, .6f);
		// (盾を構えて前へ短く突進する盾タックル)
		b.abilityLeft = ChallengeTackleTime;
		LifeImpact(ctx, ImpactTireLaunch, body.at, aim, .7f);
		break;
	case BattleAction::Heal:
		setTool(BattleHeartShape, b.abilityLeft);
		self(R * 1.2f);
		PlayDevourSound(devourSounds_.rankUp, .6f);
		break;
	case BattleAction::Heli:
		setTool(GimmickHeliShape, b.abilityLeft);
		PlayDevourSound(devourSounds_.morph, .5f, 1.3f);
		break;
	case BattleAction::Water:
		setTool(GimmickGunShape, b.abilityLeft);
		PlayDevourSound(devourSounds_.morph, .5f, 1.1f);
		break;
	case BattleAction::Spin:
		setTool(GimmickKomaShape, b.abilityLeft);
		PlayDevourSound(devourSounds_.morph, .5f, 1.6f);
		break;
	case BattleAction::Vacuum:
		setTool(BattleVacuumShape, b.abilityLeft);
		PlayDevourSound(devourSounds_.vacuumLoop, .4f);
		break;
	// 将棋の駒: 駒の形になり、駒の動きで当てる (王は形でいる 3 秒間ずっと無敵)
	case BattleAction::Fu:
	case BattleAction::Gin:
	case BattleAction::Kin:
	case BattleAction::Kaku:
	case BattleAction::Hi:
	case BattleAction::Ou:
		setTool(BattleShogiShape, b.abilityLeft + .15f);
		b.abilityHitAt = action == BattleAction::Ou ? .05f : .12f;
		PlayDevourSound(devourSounds_.morph, .5f, 1.5f);
		break;
	case BattleAction::Kyo:
		setTool(BattleShogiShape, b.abilityLeft + .15f);
		PlayDevourSound(devourSounds_.pounce, .8f, 1.2f);
		LifeImpact(ctx, ImpactTireLaunch, body.at, aim, 1);
		break;
	// 置く・まく物: 置いた物は TickBattlePlaced で進める
	case BattleAction::Marbles:
		// ビー玉: 前の扇の範囲へ、ばらばらに転がるようにまく
		for (int i = 0; i < BattleMarbleCount; ++i) {
			BattlePlaced m;
			m.kind = action;
			m.visual = item.visual;
			m.itemRadius = item.radius;
			m.size = battle_.unit * .28f;
			m.radius = battle_.unit * .45f;
			const V dir = Forward(yaw_ + BU(-.7f, .7f), 0);
			const float speed = battle_.unit * BU(5, 11);
			m.at = body.at + dir * (R * .8f) + V{0, R * .3f, 0};
			m.velocity = dir * speed + V{0, battle_.unit * BU(2, 5), 0};
			m.life = BattleMarbleLife;
			m.power = b.abilityPower;
			b.placed.push_back(m);
		}
		zone(body.at + aim * (R * 3), R * 3);
		PlayDevourSound(devourSounds_.note, .6f, 1.6f);
		break;
	case BattleAction::Tower: {
		// 積み木の塔: 前に横長の壁を建てる。前に物があれば、その手前に建てる。倒れる向きは、物の多い側 (前か後ろ)
		const float size = std::max(R * .55f, battle_.unit * .5f);
		float ahead = R * BattleTowerAhead;
		V fall = aim;
		{
			const V side{aim.z, 0, -aim.x};
			int front = 0, back = 0;
			for (const auto& t : CollectBattleTargets()) {
				V d = t.at - body.at;
				d.y = 0;
				const float along = Dot(d, aim), across = std::abs(Dot(d, side));
				if (across > R * BattleTowerHalf + t.radius)
					continue;
				if (along > 0 && along < ahead + size + t.radius)
					ahead = std::max(R * .9f, std::min(ahead, along - t.radius - size * .6f - R * ChallengeTowerGap));
				if (along > -R * 2 && along < R * 6)
					(along >= ahead ? front : back) += 1;
			}
			if (back > front)
				fall = aim * -1.f;
		}
		BattlePlaced t;
		t.kind = action;
		t.visual = item.visual;
		t.itemRadius = item.radius;
		t.at = body.at + aim * ahead;
		t.at.y = InkGround(t.at);
		t.dir = fall;
		t.radius = R * BattleTowerHalf;
		t.size = size;
		t.life = BattleTowerLife;
		t.power = b.abilityPower;
		b.placed.push_back(t);
		zone(t.at, t.radius);
		PlayDevourSound(devourSounds_.morph, .6f, .8f);
		LifeImpact(ctx, ImpactStomp, t.at, {0, 1, 0}, .4f);
		break;
	}
	case BattleAction::Domino:
		// ドミノ: ドミノの形で前へ倒れ込みながら、前へ一列に並べたドミノを順に倒す
		setTool(GimmickDominoShape, .9f);
		for (int i = 0; i < BattleDominoCount; ++i) {
			BattlePlaced d;
			d.kind = action;
			d.visual = item.visual;
			d.itemRadius = item.radius;
			d.index = i;
			d.dir = aim;
			d.at = body.at + aim * (R * (1.6f + BattleDominoGap * float(i)));
			d.at.y = InkGround(d.at);
			d.size = std::max(R * 1.4f, battle_.unit * .9f);
			d.radius = R * .9f;
			d.life = BattleDominoStart + BattleDominoStep * float(i) + 1.2f;
			d.power = b.abilityPower;
			b.placed.push_back(d);
		}
		PlayDevourSound(devourSounds_.morph, .5f, 1.3f);
		break;
	case BattleAction::Paint: {
		// 絵の具: 足元の床をまるく塗る (色は毎回変える)
		static const Engine::Vector4 paints[] = {
		    {.95f, .3f, .35f, 1},
		    {.3f, .55f, .95f, 1},
		    {.98f, .85f, .25f, 1},
		    {.4f, .85f, .4f, 1},
		    {.8f, .45f, .9f, 1}};
		static int turn = 0;
		BattlePlaced c;
		c.kind = action;
		c.at = body.at;
		c.at.y = InkGround(c.at);
		c.radius = R * BattlePaintRadius;
		c.life = BattlePaintLife;
		c.color = paints[(turn++) % 5];
		b.placed.push_back(c);
		zone(c.at, c.radius);
		PlayDevourSound(devourSounds_.splat, .6f);
		break;
	}
	case BattleAction::Decoy: {
		// ぬいぐるみ: 少し前に置く。最後に弾けてまわりを吹き飛ばす
		BattlePlaced d;
		d.kind = action;
		d.visual = item.visual;
		d.itemRadius = item.radius;
		d.at = body.at + aim * (R * BattleDecoyAhead);
		d.at.y = InkGround(d.at);
		d.size = std::max(R * 1.1f, battle_.unit * .8f);
		d.radius = R * BattleDecoyReach;
		d.life = BattleDecoyLife;
		d.power = b.abilityPower;
		b.placed.push_back(d);
		zone(d.at, d.radius);
		PlayDevourSound(devourSounds_.pounce, .6f, .9f);
		break;
	}
	// 飛び道具: 投げた物の飛び方を変える (UpdateDevourBattle の飛んでいる物の更新)
	case BattleAction::Coin:
	case BattleAction::Disc:
	case BattleAction::Bounce:
	case BattleAction::Homing:
	case BattleAction::Fan:
	case BattleAction::Pierce: {
		const float u = battle_.unit, power = b.abilityPower * b.abilityItem;
		auto launch = [&](V dir, float speed, float lift) {
			BattleShot s;
			s.mode = action;
			s.by = action;
			s.visual = item.visual;
			s.at = body.at + dir * (R * .9f) + V{0, R * .45f, 0};
			s.velocity = dir * speed + V{0, lift, 0};
			s.push = 3;
			return s;
		};
		const V dir = Forward(yaw_, 0);
		if (action == BattleAction::Coin) {
			auto s = launch(dir, u * 16, 0);
			s.size = u * .8f;
			s.radius = u * .4f;
			s.damage = BattleCoinDamage * power;
			s.hits = BattleCoinHops;
			s.life = BattleCoinLife;
			b.shots.push_back(s);
		} else if (action == BattleAction::Disc) {
			auto s = launch(dir, u * 13, 0);
			s.at.y = InkGround(s.at) + u * .3f;
			s.size = u * 1.5f;
			s.radius = u * .7f;
			s.damage = BattleDiscDamage * power;
			s.hits = BattleDiscHits;
			s.life = BattleDiscLife;
			s.push = 5;
			b.shots.push_back(s);
		} else if (action == BattleAction::Bounce) {
			auto s = launch(dir, u * 10, u * 6);
			s.size = u * .8f;
			s.radius = u * .45f;
			s.damage = BattleBounceDamage * power;
			s.hits = BattleBounceHits;
			s.life = BattleBounceLife;
			s.push = 5;
			b.shots.push_back(s);
		} else if (action == BattleAction::Homing) {
			auto s = launch(dir, u * 9, 0);
			s.size = u * 1.6f;
			s.radius = u * .5f;
			s.damage = BattleHomingDamage * power;
			s.life = BattleHomingLife;
			s.push = 4;
			b.shots.push_back(s);
		} else if (action == BattleAction::Fan) {
			for (int i = 0; i < BattleFanCards; ++i) {
				const float a = (float(i) / float(BattleFanCards - 1) - .5f) * .9f;
				auto s = launch(Forward(yaw_ + a, 0), u * 15, 0);
				s.size = u * 1.f;
				s.radius = u * .45f;
				s.damage = BattleFanDamage * power;
				s.life = 1.4f;
				b.shots.push_back(s);
			}
		} else {
			auto s = launch(dir, u * 18, 0);
			s.size = u * 2.4f;
			s.radius = u * .45f;
			s.damage = BattlePierceDamage * power;
			s.hits = 99;
			s.life = BattlePierceLife;
			s.push = 4;
			b.shots.push_back(s);
		}
		PlayDevourSound(
		    devourSounds_.pounce, .55f,
		    action == BattleAction::Coin     ? 1.8f
		    : action == BattleAction::Pierce ? 1.4f
		                                     : 1.15f);
		break;
	}
	// 止める・弱らせる
	case BattleAction::Pause:
		// リモコン: まわりの物をしばらく止める
		{
			BattleImpact i = make(ImpactEffect::Stun, ImpactShape::Sphere);
			i.reach = 1e9f;
			i.flat = false;
			i.seconds = BattlePauseTime;
			i.bigScale = BattlePauseBoss / BattlePauseTime;
			EmitBattleImpact(ctx, i);
		}
		b.message = "一時停止！";
		b.messageAge = 1.5f;
		PlayDevourSound(devourSounds_.note, .7f, .6f);
		LifeImpact(ctx, ImpactSignalPulse, body.at, {0, 1, 0}, 1);
		break;
	case BattleAction::Read: {
		// まんが: 重い本を前に広げて落とし、範囲の中の物を押しつぶす
		const V at = body.at + aim * (R * 1.5f);
		{
			BattleImpact i = make(ImpactEffect::Hit, ImpactShape::Sphere);
			i.at = at;
			i.reach = R * BattleReadReach;
			i.damage = ChallengeBookDamage * b.abilityPower;
			i.push = 2;
			i.radial = true;
			EmitBattleImpact(ctx, i);
			LifeImpact(ctx, ImpactStomp, at, {0, 1, 0}, .6f);
			PlayDevourSound(devourSounds_.splat, .7f, .7f);
		}
		BattlePlaced m;
		m.kind = action;
		m.visual = item.visual;
		m.itemRadius = item.radius;
		m.at = at;
		m.at.y = InkGround(at);
		m.size = R * .8f;
		m.life = BattleReadTime;
		b.placed.push_back(m);
		PlayDevourSound(devourSounds_.note, .6f, 1.1f);
		break;
	}
	case BattleAction::Cage: {
		// かご: 前の近い相手 1 つを閉じ込める
		// (大きい相手 (重い物) は選ばない)
		bool found = false;
		BattleTarget target;
		float best = R * BattleCageReach;
		for (const auto& t : CollectBattleTargets()) {
			if (t.big)
				continue;
			V d = t.at - body.at;
			d.y = 0;
			const float dist = Length(d);
			if (dist < best && (dist < R * 1.5f || Dot(d * (1 / std::max(.01f, dist)), aim) > .3f)) {
				best = dist;
				target = t;
				found = true;
			}
		}
		BattleImpact i = make(ImpactEffect::Capture, ImpactShape::Sphere);
		i.at = found ? target.at : body.at + aim * (R * 2);
		i.reach = found ? 0.f : R;
		i.seconds = BattleCageTime;
		i.only = found ? target.id : 0;
		i.limit = 1;
		i.label = "閉じ込めた！";
		if (found && EmitBattleImpact(ctx, i) > 0) {
			BattlePlaced c;
			c.kind = action;
			c.visual = item.visual;
			c.itemRadius = item.radius;
			c.target = target.id;
			c.at = target.at;
			c.size = target.radius * 2.6f;
			c.life = BattleCageTime;
			b.placed.push_back(c);
			PlayDevourSound(devourSounds_.hit, .6f, .7f);
		} else {
			if (!found)
				EmitBattleImpact(ctx, i);
			b.message = "閉じ込める相手がいない";
			b.messageAge = 1.f;
		}
		break;
	}
	case BattleAction::Sticky: {
		// ノート: 紙を飛ばして、当たった相手に貼り付けて止める
		const float u = battle_.unit;
		BattleShot s;
		s.mode = action;
		s.by = action;
		s.visual = item.visual;
		s.at = body.at + aim * (R * .9f) + V{0, R * .45f, 0};
		s.velocity = aim * (u * 14);
		s.size = u * 1.2f;
		s.radius = u * .5f;
		s.damage = BattleStickyDamage * b.abilityPower;
		s.life = 2;
		s.push = 1;
		b.shots.push_back(s);
		PlayDevourSound(devourSounds_.pounce, .5f, 1.4f);
		break;
	}
	case BattleAction::Erase:
		setTool(BattleEraserShape, b.abilityLeft);
		b.abilityHitAt = .2f;
		PlayDevourSound(devourSounds_.morph, .5f, 1.2f);
		break;
	case BattleAction::Tea: {
		// 湯のみ: 前の扇の範囲へ熱いお茶をまく。かかった相手はやけどでしばらく削られる
		{
			BattleImpact i = make(ImpactEffect::Burn, ImpactShape::Cone);
			i.reach = R * BattleTeaReach;
			i.cone = .35f;
			i.seconds = BattleBurnTime;
			i.damage = BattleBurnDps * b.abilityPower;
			i.label = "あちっ！";
			EmitBattleImpact(ctx, i);
		}
		for (int k = 0; k < 14; ++k) {
			const V d = Forward(yaw_ + BU(-.55f, .55f), 0);
			b.fx.push_back(
			    {body.at + d * (R * BU(1, BattleTeaReach)) + V{0, R * .3f, 0},
			     R * .22f,
			     0,
			     .4f,
			     {.65f, .75f, .35f, 1}});
		}
		PlayDevourSound(devourSounds_.splat, .6f, 1.2f);
		break;
	}
	// 自分を強くする
	case BattleAction::Roly:
		setTool(BattleDarumaShape, b.abilityLeft);
		self(R * 1.2f);
		b.message = "起き上がりこぼし！";
		b.messageAge = 1.5f;
		PlayDevourSound(devourSounds_.morph, .6f, .7f);
		break;
	case BattleAction::Beckon: {
		// 招き猫: まわりの物を前の 1 か所へ招き寄せる
		const V spot = body.at + aim * (R * 3);
		{
			BattleImpact i = make(ImpactEffect::Pull, ImpactShape::Sphere);
			i.at = spot;
			i.reach = R * BattleBeckonReach;
			i.push = 2;
			i.pullCap = R * 4;
			i.bigScale = .25f;
			EmitBattleImpact(ctx, i);
		}
		BattlePlaced m;
		m.kind = action;
		m.visual = item.visual;
		m.itemRadius = item.radius;
		m.at = spot;
		m.at.y = InkGround(spot);
		m.size = R * 1.2f;
		m.life = 1.5f;
		b.placed.push_back(m);
		PlayDevourSound(devourSounds_.rankUp, .6f, 1.3f);
		break;
	}
	case BattleAction::Brew:
		b.regen = BattleBrewTime;
		self(R * 1.2f);
		b.message = "お茶でひと息… 少しずつ回復";
		b.messageAge = 1.5f;
		PlayDevourSound(devourSounds_.rankUp, .5f, .9f);
		break;
	case BattleAction::Fluff:
		b.fluff = BattleFluffTime;
		self(R * 1.6f);
		b.message = "ふわふわ… 攻撃が当たりにくい";
		b.messageAge = 1.5f;
		PlayDevourSound(devourSounds_.morph, .4f, 1.6f);
		break;
	case BattleAction::Smell: {
		// 靴下: 足元ににおいの雲を置く。中の物を外へ押し出す
		BattlePlaced c;
		c.kind = action;
		c.at = body.at;
		c.at.y = InkGround(c.at);
		c.radius = R * BattleSmellRadius;
		c.life = BattleSmellLife;
		c.visual = item.visual;
		c.itemRadius = item.radius;
		b.placed.push_back(c);
		zone(c.at, c.radius);
		PlayDevourSound(devourSounds_.splat, .5f, .7f);
		break;
	}
	case BattleAction::Kei: {
		// 桂馬: 斜め前へ跳ぶ。左右は近い相手のいる側 (いなければ右)
		const V right{aim.z, 0, -aim.x};
		float side = 1;
		BattleTarget nearest;
		if (NearestBattleTarget(body.at, 1e9f, nearest))
			side = Dot(nearest.at - body.at, right) < 0 ? -1.f : 1.f;
		b.dashDir = Unit(aim * 2 + right * side);
		b.abilityHitAt = kKeiJump + .02f;
		setTool(BattleShogiShape, b.abilityLeft + .15f);
		PlayDevourSound(devourSounds_.pounce, .7f, 1.5f);
		break;
	}
	default:
		break;
	}
	// どのチャレンジでも同じ、自分に効く能力 (回復で時間が増えるなど)
	ApplyChallengeSelf(action);
}

// 能力を進める: 突進の当たり・回り続ける当たり・水を撃つ・吸い込む・ためた一撃 (叩く・剣・ばね)。当たりは全部衝撃で出す
void ChronoSystem::TickBattleAbility(GameContext& ctx, float dt) {
	auto& b = battle_;
	auto& body = life_.bodies[0];
	if (b.abilityLeft <= 0)
		return;
	b.abilityAge += dt;
	b.abilityLeft -= dt;
	const float R = DevourBodyRadius(body.mass), unit = battle_.unit, power = b.abilityPower * b.abilityItem;
	auto make = [&](ImpactEffect effect, ImpactShape shape) {
		BattleImpact i;
		i.action = b.ability;
		i.effect = effect;
		i.shape = shape;
		i.at = body.at;
		i.dir = body.forward;
		return i;
	};
	auto around = [&](float reach, float damage, float push) {
		BattleImpact i = make(ImpactEffect::Hit, ImpactShape::Sphere);
		i.reach = reach;
		i.damage = damage;
		i.push = push;
		i.radial = true;
		EmitBattleImpact(ctx, i);
	};
	auto front = [&](float reach, float cone, float damage, float push) {
		BattleImpact i = make(ImpactEffect::Hit, ImpactShape::Cone);
		i.reach = reach;
		i.cone = cone;
		i.damage = damage;
		i.push = push;
		i.radial = true;
		EmitBattleImpact(ctx, i);
	};
	switch (b.ability) {
	case BattleAction::Ride:
	case BattleAction::Rc:
	case BattleAction::Fly:
	case BattleAction::Roll:
	case BattleAction::Kyo: {
		// 突進: 触れた相手に当てる。転がるは同じ相手に何度も当たる (0.35 秒ごと)。香車は止まらずに突き抜ける
		const float damage = (b.ability == BattleAction::Roll  ? BattleRollDamage
		                      : b.ability == BattleAction::Fly ? BattleFlyDamage
		                      : b.ability == BattleAction::Rc  ? BattleRcDamage
		                      : b.ability == BattleAction::Kyo ? BattleKyoDamage
		                                                       : BattleRideDamage) *
		                     b.abilityPower;
		BattleImpact i = make(ImpactEffect::Hit, ImpactShape::Sphere);
		i.reach = R;
		i.dir = b.dashDir;
		i.damage = damage;
		i.push = 5;
		i.source = b.abilitySource;
		i.rehit = b.ability == BattleAction::Roll ? .35f : 99.f;
		EmitBattleImpact(ctx, i);
		break;
	}
	case BattleAction::Guard: {
		// 盾タックル: 盾の前に触れた物に強く当てて押し出す (同じ物には 1 回)
		BattleImpact i = make(ImpactEffect::Hit, ImpactShape::Cone);
		i.dir = b.dashDir;
		i.reach = R * ChallengeTackleReach;
		i.cone = .2f;
		i.damage = ChallengeTackleDamage * b.abilityPower;
		i.push = 6;
		i.radial = true;
		i.source = b.abilitySource;
		i.rehit = 99;
		EmitBattleImpact(ctx, i);
		break;
	}
	case BattleAction::Heli:
	case BattleAction::Spin:
		// 回る翼・こま: 0.2 秒ごとにまわりへ当てて弾き飛ばす
		b.abilityTick -= dt;
		if (b.abilityTick <= 0) {
			b.abilityTick = .2f;
			if (b.ability == BattleAction::Heli)
				around(R * BattleHeliReach, BattleHeliDamage * power, 2);
			else
				around(R * BattleSpinReach, BattleSpinDamage * power, 5);
		}
		break;
	case BattleAction::Water:
		// 水鉄砲: 前へ水の粒を撃ち続ける (当たると強く押し流す)
		b.abilityTick -= dt;
		if (b.abilityTick <= 0 && b.abilityAge > .2f) {
			b.abilityTick = .07f;
			const V dir = Forward(yaw_ + BU(-.06f, .06f), 0);
			const float speed = unit * 18;
			BattleShot shot;
			shot.at = body.at + dir * (R * 1.2f) + V{0, R * .5f, 0};
			shot.velocity = dir * speed + V{0, speed * .05f, 0};
			shot.style = 2;
			shot.by = BattleAction::Water;
			shot.radius = unit * .22f;
			shot.damage = BattleWaterDamage * power;
			shot.push = 5;
			b.shots.push_back(shot);
		}
		break;
	case BattleAction::Vacuum: {
		// 掃除機: 前の相手を吸い寄せて少しずつ削り、落ちた物も吸い込む
		const float reach = R * BattleVacuumReach;
		{
			BattleImpact i = make(ImpactEffect::Pull, ImpactShape::Cone);
			i.reach = reach;
			i.cone = .3f;
			i.push = 6 * dt;
			i.bigScale = .2f;
			EmitBattleImpact(ctx, i);
		}
		b.abilityTick -= dt;
		if (b.abilityTick <= 0) {
			b.abilityTick = .2f;
			front(reach, .3f, BattleVacuumDamage * power, -1);
		}
		break;
	}
	case BattleAction::Fu:
	case BattleAction::Kei:
	case BattleAction::Gin:
	case BattleAction::Kin:
	case BattleAction::Kaku:
	case BattleAction::Hi:
	case BattleAction::Ou: {
		// 将棋の駒: 駒の動ける向きへ一度に当てる。突き (歩・銀・金) は近く、ビーム (角・飛車) はステージの端まで届く
		if (b.abilityHit || b.abilityAge < b.abilityHitAt)
			break;
		b.abilityHit = true;
		const V f = Forward(yaw_, 0), rt{f.z, 0, -f.x};
		const float power2 = b.abilityPower;
		// 向き dir へ長さ len・太さ width の線の上に当て、線に沿って光の粒を並べる
		auto line = [&](V dir, float len, float width, float damage, float push) {
			dir = Unit(dir);
			const V from = body.at;
			BattleImpact i = make(ImpactEffect::Hit, ImpactShape::Segment);
			i.to = from + dir * len;
			i.dir = dir;
			i.width = width;
			i.damage = damage;
			i.push = push;
			EmitBattleImpact(ctx, i);
			const int dots = std::clamp(int(len / (R * .7f)), 2, 40);
			for (int k = 1; k <= dots; ++k)
				b.fx.push_back(
				    {from + dir * (len * float(k) / float(dots)) + V{0, R * .4f, 0}, R * .28f, 0, .3f,
				     ActionColor(b.ability)});
		};
		const float thrust = R * BattleThrustLength, beam = BlocksStageActive() ? ChallengeBlocksHalf * 2 * b.unit
		                                                    : b.arenaRadius > 0 ? b.arenaRadius * 2
		                                                                        : R * 40;
		const V back = f * -1.f, left = rt * -1.f;
		switch (b.ability) {
		case BattleAction::Fu:
			line(f, thrust * 1.2f, R * BattleThrustWidth, BattleFuDamage * power2, 7);
			LifeImpact(ctx, ImpactBladeHit, body.at + f * R, f, 1);
			break;
		case BattleAction::Gin:
			for (const V& d : {f, f + rt, f + left, back + rt, back + left})
				line(d, thrust, R * BattleThrustWidth, BattleGinDamage * power2, 5);
			LifeImpact(ctx, ImpactBladeHit, body.at, f, 1);
			break;
		case BattleAction::Kin:
			for (const V& d : {f, f + rt, f + left, rt, left, back})
				line(d, thrust, R * BattleThrustWidth, BattleKinDamage * power2, 5);
			LifeImpact(ctx, ImpactBladeHit, body.at, f, 1);
			break;
		case BattleAction::Kaku:
			for (const V& d : {f + rt, f + left, back + rt, back + left})
				line(d, beam, R * BattleBeamWidth, BattleKakuDamage * power2, 4);
			LifeImpact(ctx, ImpactStructureHit, body.at, f, 1);
			break;
		case BattleAction::Hi:
			for (const V& d : {f, rt, left, back})
				line(d, beam, R * BattleBeamWidth, BattleHiDamage * power2, 4);
			LifeImpact(ctx, ImpactStructureHit, body.at, f, 1);
			break;
		case BattleAction::Kei:
			around(R * BattleKeiReach, BattleKeiDamage * power2, 6);
			LifeImpact(ctx, ImpactStomp, body.at, {0, 1, 0}, 1);
			break;
		case BattleAction::Ou:
			around(R * BattleOuReach, BattleOuDamage * power2, 9);
			LifeImpact(ctx, ImpactStructureBreak, body.at, {0, 1, 0}, 1);
			for (int k = 0; k < 16; ++k) {
				const float a = 6.2831853f * float(k) / 16;
				b.fx.push_back(
				    {body.at + V{std::cos(a), 0, std::sin(a)} * (R * BattleOuReach) + V{0, R * .4f, 0}, R * .4f, 0, .4f,
				     ActionColor(b.ability)});
			}
			break;
		default:
			break;
		}
		PlayDevourSound(devourSounds_.hit, .8f, b.ability == BattleAction::Ou ? .7f : 1.2f);
		break;
	}
	case BattleAction::Erase:
		// 消しゴム: こすった前の相手を弱らせる (受ける当たりが増える)
		if (!b.abilityHit && b.abilityAge >= b.abilityHitAt) {
			b.abilityHit = true;
			BattleImpact i = make(ImpactEffect::Weaken, ImpactShape::Cone);
			i.reach = R * BattleEraseReach;
			i.cone = -.1f;
			i.seconds = BattleWeakTime;
			i.damage = BattleEraseDamage * b.abilityPower;
			i.push = 2;
			i.label = "うすくなった";
			EmitBattleImpact(ctx, i);
			PlayDevourSound(devourSounds_.hit, .5f, 1.5f);
		}
		break;
	case BattleAction::Smash:
	case BattleAction::Sword:
	case BattleAction::Spring:
		// ためた一撃: 振り下ろした・振り抜いた・着地した瞬間に 1 回当てる
		if (!b.abilityHit && b.abilityHitAt >= 0 && b.abilityAge >= b.abilityHitAt) {
			b.abilityHit = true;
			if (b.ability == BattleAction::Smash) {
				front(R * BattleSmashReach, -.2f, BattleSmashDamage * power, 4);
				LifeImpact(ctx, ImpactHammerHit, body.at + body.forward * R, body.forward, 1);
				PlayDevourSound(devourSounds_.hit, .8f, .8f);
			} else if (b.ability == BattleAction::Sword) {
				front(R * BattleSwordReach, -.15f, BattleSwordDamage * power, 3);
				LifeImpact(ctx, ImpactBladeHit, body.at + body.forward * R, body.forward, 1);
				PlayDevourSound(devourSounds_.hit, .7f, 1.4f);
			} else {
				around(R * BattleSpringReach, BattleSpringDamage * power, 7);
				LifeImpact(ctx, ImpactStomp, body.at, {0, 1, 0}, 1);
				PlayDevourSound(devourSounds_.bounce, .9f, .8f);
			}
		}
		break;
	default:
		break;
	}
}

// 置いた物を進める: ビー玉の罠・積み木の塔の壁と崩れ・ドミノが順に倒れる・においの雲・ぬいぐるみが弾ける
void ChronoSystem::TickBattlePlaced(GameContext& ctx, float dt) {
	auto& b = battle_;
	const float unit = battle_.unit;
	for (auto& pl : b.placed) {
		pl.age += dt;
		auto make = [&](ImpactEffect effect, ImpactShape shape) {
			BattleImpact i;
			i.action = pl.kind;
			i.effect = effect;
			i.shape = shape;
			i.at = pl.at;
			i.dir = pl.dir;
			return i;
		};
		switch (pl.kind) {
		case BattleAction::Marbles:
			// 転がって止まる。止まっていない相手が踏んだら転ばせて消える
			if (!pl.landed) {
				pl.velocity.y -= unit * 30 * dt;
				pl.at = pl.at + pl.velocity * dt;
				const float floor = InkGround(pl.at) + pl.size * .5f;
				if (pl.at.y <= floor) {
					pl.at.y = floor;
					pl.velocity.y = 0;
					pl.velocity.x *= std::exp(-3 * dt);
					pl.velocity.z *= std::exp(-3 * dt);
					if (Length(pl.velocity) < unit * .5f)
						pl.landed = true;
				}
			}
			if (!pl.done) {
				BattleImpact i = make(ImpactEffect::Stun, ImpactShape::Sphere);
				i.reach = pl.radius;
				i.seconds = BattleMarbleStun;
				i.damage = BattleMarbleDamage * pl.power;
				i.spareBig = i.onlyFree = true;
				i.limit = 1;
				i.label = "すべった！";
				if (EmitBattleImpact(ctx, i) > 0)
					pl.done = true;
			}
			break;
		case BattleAction::Tower: {
			// 壁: 相手は塔を通り抜けられない。時間が来たら前へ崩れて当てる
			const V side{pl.dir.z, 0, -pl.dir.x};
			{
				BattleImpact i = make(ImpactEffect::Wall, ImpactShape::Segment);
				i.at = pl.at - side * pl.radius;
				i.to = pl.at + side * pl.radius;
				i.width = pl.size * .6f;
				EmitBattleImpact(ctx, i);
			}
			if (!pl.done && pl.age >= pl.life - .3f) {
				pl.done = true;
				BattleImpact i = make(ImpactEffect::Hit, ImpactShape::Strip);
				i.width = pl.radius;
				i.back = pl.size;
				i.reach = pl.size + unit * 4;
				i.damage = BattleTowerDamage * pl.power;
				i.push = 6;
				EmitBattleImpact(ctx, i);
				LifeImpact(ctx, ImpactStructureBreak, pl.at, pl.dir, .8f);
				PlayDevourSound(devourSounds_.shatter, .8f, 1.1f);
			}
			break;
		}
		case BattleAction::Domino: {
			// 1 枚ずつ順に倒れ、倒れた所に当てる
			const float fall = BattleDominoStart + BattleDominoStep * float(pl.index);
			if (!pl.done && pl.age >= fall + .12f) {
				pl.done = true;
				BattleImpact i = make(ImpactEffect::Hit, ImpactShape::Sphere);
				i.at = pl.at + pl.dir * (pl.size * .6f);
				i.reach = pl.radius;
				i.damage = BattleDominoDamage * pl.power;
				i.push = 4;
				EmitBattleImpact(ctx, i);
				if (pl.index % 3 == 2)
					PlayDevourSound(devourSounds_.hit, .4f, 1.6f);
			}
			break;
		}
		case BattleAction::Smell: {
			// においの雲: 中にいる相手を外へ押し出す
			BattleImpact i = make(ImpactEffect::PushOut, ImpactShape::Sphere);
			i.reach = pl.radius;
			i.push = std::min(1.f, dt * 8);
			EmitBattleImpact(ctx, i);
			break;
		}
		case BattleAction::Decoy:
			if (!pl.done && pl.age >= pl.life - .05f) {
				pl.done = true;
				BattleImpact i = make(ImpactEffect::Hit, ImpactShape::Sphere);
				i.reach = pl.radius;
				i.damage = BattleDecoyDamage * pl.power;
				i.push = 7;
				i.radial = true;
				EmitBattleImpact(ctx, i);
				for (int k = 0; k < 14; ++k) {
					const float a = 6.2831853f * float(k) / 14;
					b.fx.push_back(
					    {pl.at + V{std::cos(a), 0, std::sin(a)} * pl.radius + V{0, pl.size * .4f, 0},
					     pl.size * .25f,
					     0,
					     .35f,
					     {1, .95f, .9f, 1}});
				}
				LifeImpact(ctx, ImpactStructureBreak, pl.at, {0, 1, 0}, .8f);
				PlayDevourSound(devourSounds_.shatter, .8f, .9f);
			}
			break;
		default:
			break;
		}
	}
	b.placed.erase(
	    std::remove_if(
	        b.placed.begin(), b.placed.end(),
	        [](const BattlePlaced& pl) { return pl.age > pl.life || (pl.kind == BattleAction::Marbles && pl.done); }),
	    b.placed.end());
}

// ステージの物のモデルを好きな向きと大きさで描く (height は描く大きさ (高さか幅の大きい方)、yaw は向き、tilt は前へ倒す角度)。
// 大きさはモデルの高さと幅から決める (物の半径はギミックの当たりに合わせて大きくしてある物があり、半径からだと小さく描かれる)
void ChronoSystem::DrawBattleProp(GameContext& ctx, uint32_t visual, V at, float height, float yaw, float tilt) {
	auto found = cityVisuals_.find(visual);
	if (found == cityVisuals_.end())
		return;
	const auto& v = found->second;
	const float big = std::max(v.height, 2 * (std::max(v.half.x, v.half.z) + v.round)),
	            shrink = height / std::max(.01f, big);
	Engine::Transform t;
	t.scale = EV(v.scale * shrink);
	t.rotate = EV(V{v.rotate.x + tilt, yaw, v.rotate.z});
	t.translate = EV(at - v.center * shrink + V{0, v.height * shrink * .5f, 0});
	ctx.renderer->DrawMeshInstanced(v.mesh, v.texture, t, v.color, v.shader, v.extra);
}

} // namespace Game
