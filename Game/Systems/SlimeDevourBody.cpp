// SlimeDevourBody.cpp
// 飲み込む体の動き (ばね・跳ねる・吸い込み・食べた物の見た目)。
#include "SlimeDevourShared.h"

namespace Game {

// 飲めない物に当たると止まる。勢いが強いと弾かれる
ChronoSystem::V
    ChronoSystem::DevourPropBlock(entt::registry& r, Player& p, GameContext& ctx, V old, V next, float topSpeed) {
	auto& body = life_.bodies[0];
	const float mass = body.mass, reach = DevourBodyRadius(mass) * .7f, tall = 2 * LifeScale(mass);
	for (const auto& prop : life_.props) {
		if (!prop.active || prop.sealed || prop.foot <= 0 || prop.morphItem != LifeMorphItem::None ||
		    DevourCanCover(mass, prop.radius))
			continue;
		const float base = prop.at.y - std::min(1.2f, prop.height * .5f);
		if (old.y > base + prop.height || old.y + tall < base)
			continue;
		// 脚の間に閉じ込められた (上から落ちて軽トラの車輪の間に入った) なら、この物では止めずに外へ出られるようにする
		if (DevourTrappedAmongFeet(prop.feet, next.x - prop.at.x, next.z - prop.at.z, reach))
			continue;
		// 地面に触れる部分ごとの丸があれば、一番深く入った丸で止める (無ければ物全体の丸)
		V center = prop.at;
		float touch = reach + prop.foot, deepest = 0;
		for (const auto& foot : prop.feet) {
			const V c = prop.at + V{foot.x, 0, foot.z};
			V d = next - c;
			d.y = 0;
			const float into = reach + foot.y - Length(d);
			if (into > deepest) {
				deepest = into;
				center = c;
				touch = reach + foot.y;
			}
		}
		if (!prop.feet.empty() && deepest <= 0)
			continue;
		V delta = next - center;
		delta.y = 0;
		float distance = Length(delta);
		if (distance >= touch)
			continue;
		V normal = distance > .001f ? delta * (1 / distance) : body.forward * -1.f;
		next.x = center.x + normal.x * touch;
		next.z = center.z + normal.z * touch;
		float into = -Dot(p.velocity, normal);
		if (into <= 0)
			continue;
		float impact = DevourBumpImpact(into, topSpeed);
		p.velocity = p.velocity + normal * into;
		if (impact > 0 && devourBumpCool_ <= 0) {
			DevourBump(r, p, ctx, prop.at, impact);
			break;
		}
	}
	return next;
}
// 炎などで体の一部が剥がれる: 小さくなり、剥がれた分は周りに光る球で落ちる (拾い直せる)
void ChronoSystem::DevourShedBody(Player& p, GameContext& ctx, float damage, V source) {
	auto& body = life_.bodies[0];
	float loss = DevourShed(body.mass, damage);
	p.invincible = .7f;
	p.damageAge = 0;
	p.damageSource = source;
	++p.stats.hitsTaken;
	V away = body.at - source;
	away.y = 0;
	away = Length(away) > .01f ? Unit(away) : V{body.forward.z, 0, -body.forward.x};
	if (loss > 0) {
		body.mass -= loss;
		body.maxHealth = body.health = body.mass;
		float radius = DevourBodyRadius(body.mass);
		for (int k = 0; k < 3; ++k) {
			float a = (float(k) - 1) * .7f;
			V side{away.x * std::cos(a) - away.z * std::sin(a), 0, away.x * std::sin(a) + away.z * std::cos(a)};
			LifeCollectible orb;
			orb.at = body.at + side * (radius + 4 + 2 * float(k));
			orb.at.y = InkGround(orb.at) + 1;
			orb.required = 1;
			orb.reward = loss * .27f;
			orb.orb = true;
			orb.radius = .6f;
			life_.props.push_back(orb);
		}
		life_.message = "熱い！ 体が剥がれた -" + std::to_string(int(std::ceil(loss))) + " / 落ちた球は拾い直せる";
		life_.messageAge = 2;
	}
	++life_.revision;
	LifeImpact(ctx, ImpactPlayerHurt, body.at, away * .6f + V{0, .8f, 0}, std::clamp(damage / 10, .8f, 1.4f));
}
// 体と同じ流体の粒子を周りへばらまく (本体と同じ流体シミュレーションの、弾道で飛ぶ粒子。描き方も本体と同じ)。
// 飛沫は毎回ばらばら: 向き・高さ・速さ・しずくの大きさ・粒の数・飛ぶ時間をすべて乱数で決める。
// 大きめのしずくを count 個と、細かく速く飛ぶ霧のような飛沫をその半分混ぜる。
// (多すぎると体の前に粒の輪ができ、飛ぶ範囲を描く範囲に足すほど流体の升目が粗くなって体もごつごつする)
// 1 本の粒は飛ぶ間に少しずつ速さがずれてちぎれ、しずくは進む向きに伸び、地面に落ちると平たく広がって消える (シェーダー)。
// しずくは体の大きさに合わせて大きくする (大きい体は流体を描く升目が粗く、小さいままだと見えなくなる)
void ChronoSystem::DevourSplash(V at, float radius, int count, float strength) {
	auto* renderer = Engine::Renderer::GetInstance();
	auto rgb = life_.recipe.color.ToRGB();
	const Engine::Vector4 color{rgb.x, rgb.y, rgb.z, 1};
	auto uniform = [&](float low, float high) {
		return std::uniform_real_distribution<float>(low, high)(DevourRandom());
	};
	float ground = InkGround(at), base = std::max(.3f, .3f * LifeScale(life_.bodies[0].mass));
	// 流体を描く範囲に、しずくが飛ぶ範囲を入れる (体の範囲だけだと外へ飛んだしずくが切れる)
	devourSplashes_.push_back({V{at.x, ground + 5 * strength, at.z}, radius + 7 * strength + 2 * base, 0});
	auto throwDrop = [&](float sizeScale, float speedScale, int particlesLow, int particlesHigh, float lifeLow,
	                     float lifeHigh) {
		float a = uniform(0, 6.2831853f);
		V direction{std::cos(a), 0, std::sin(a)};
		// 体の表面の少し外から飛ばす (内側から出すと体の表面と溶け合って、ざらざらの皮になる)
		V from = V{at.x, ground + uniform(.3f, 1.2f) * strength, at.z} + direction * (radius * uniform(1.f, 1.3f));
		V velocity =
		    direction * (uniform(4, 11) * strength * speedScale) + V{0, uniform(4, 11) * strength * speedScale, 0};
		int particles = int(uniform(float(particlesLow), float(particlesHigh) + .99f));
		float life = uniform(lifeLow, lifeHigh);
		renderer->EmitGPUFluid(
		    EV(from), EV(velocity * .2f), color, particles, 4 + life / 10, false,
		    base * sizeScale * uniform(.55f, 1.15f));
	};
	// しずく 1 つは 1〜5 粒。粒を多く詰めると隣と溶け合って、ごつごつした塊になる
	// 大きめのしずく
	for (int i = 0; i < count; ++i)
		throwDrop(1, 1, 1, 3, .45f, .8f);
	// 細かい霧のような飛沫 (小さく速い)
	for (int i = 0; i < count / 2; ++i)
		throwDrop(.45f, 1.35f, 1, 2, .3f, .55f);
}
// 吸収モードの体を毎フレーム進める: 大口の形・体の中の物・しずく・コンボの時間・ギミックなど
void ChronoSystem::TickDevourBody(entt::registry& r, Player& p, GameContext& ctx, float dt) {
	auto& body = life_.bodies[0];
	TickDevourLog(dt, ctx.input ? ctx.input->FrameIndex() : 0);
	DevourDigest(body, devourDigest_, dt);
	devourGulp_.age += dt;
	devourSizePulse_ = std::max(0.f, devourSizePulse_ - dt * 4);
	// 大口は形の時間を進め、閉じ終えたら液体の体へ戻る
	if (devourBiteAge_ >= 0) {
		devourBiteAge_ += dt;
		if (devourBiteAge_ >= DevourPounceTime || body.action != LifeAction::Idle) {
			if (body.action == LifeAction::Idle) {
				body.aspect = 1;
				body.aspectVelocity = 3;
			}
			devourBiteAge_ = -1;
		}
	}
	for (auto& pop : devourPops_)
		pop.age += dt;
	devourPops_.erase(
	    std::remove_if(
	        devourPops_.begin(), devourPops_.end(),
	        [](const DevourPop& pop) { return pop.age > DevourPopLife(pop.kind); }),
	    devourPops_.end());
	TickDevourFlies(r, dt);
	TickDevourMovers(r, dt);
	TickDevourGimmicks(r, ctx, dt);
	TickDevourSpills(ctx, dt);
	TickDevourGrowth(dt);
	if (devour_)
		TickDevourTrail(p, dt);
	// 体の中の物: 新しい物は表面に付き、後から飲んだ物に埋もれて沈む (飲んだ順に層になる)。体が育って小さく見えるようになった物は溶ける
	{
		float bodyRadius = DevourBodyRadius(body.mass), cover = 0;
		devourChew_ = std::max(0.f, devourChew_ - dt);
		devourHeavy_ = std::max(0.f, devourHeavy_ - dt);
		devourBumpCool_ = std::max(0.f, devourBumpCool_ - dt);
		devourBumpMemory_ = std::max(0.f, devourBumpMemory_ - dt);
		for (auto meal = devourMeals_.rbegin(); meal != devourMeals_.rend(); ++meal) {
			meal->age += dt;
			meal->now += (DevourMealDepth(cover) - meal->now) * (1 - std::exp(-5 * dt));
			float size = meal->radius * meal->fit / bodyRadius;
			cover += size * size;
		}
		devourMeals_.erase(
		    std::remove_if(
		        devourMeals_.begin(), devourMeals_.end(),
		        [&](const DevourMeal& m) { return m.age > 2 && m.radius * m.fit < bodyRadius * kMealMelt; }),
		    devourMeals_.end());
	}
	// しずくが飛んでいる範囲は、しずくが消えるまで (0.6 秒) 覚えておく
	for (auto& splash : devourSplashes_)
		splash.age += dt;
	devourSplashes_.erase(
	    std::remove_if(
	        devourSplashes_.begin(), devourSplashes_.end(), [](const DevourSplashArea& s) { return s.age > .7f; }),
	    devourSplashes_.end());
	devourClock_.comboClock = std::max(0.f, devourClock_.comboClock - dt);
	if (devourClock_.comboClock <= 0)
		devourClock_.combo = 0;
}
// 掃除機の吸い口 (形の前の端の床の近く)
ChronoSystem::V ChronoSystem::DevourVacuumMouth() const {
	const auto& body = life_.bodies[0];
	float scale = LifeScale(body.mass);
	V right{body.forward.z, 0, -body.forward.x};
	return body.at + body.forward * (6.2f * scale) + right * (DevourVacuumMouthX * scale) +
	       V{0, -1.25f + .6f * scale, 0};
}
// 掃除機: 押している間、吸い口の前の小さい物を順に吸い寄せ、届いたら飲み込む
void ChronoSystem::TickDevourVacuum(entt::registry& r, GameContext& ctx, float dt, bool held) {
	auto& body = life_.bodies[0];
	V mouth = DevourVacuumMouth();
	float gained = 0;
	int eaten = 0;
	for (auto& suck : devourSucks_) {
		suck.age += dt;
		if (suck.age >= suck.flight) {
			devourEatBy_ = suck.toBody ? 0 : 1;
			gained += DevourEat(r, suck.index);
			++eaten;
		}
	}
	devourSucks_.erase(
	    std::remove_if(devourSucks_.begin(), devourSucks_.end(), [](const DevourSuck& s) { return s.age >= s.flight; }),
	    devourSucks_.end());
	if (eaten) {
		devourClock_.combo += eaten;
		devourClock_.comboClock = 1.4f;
		float weight = DevourGulpWeight(eaten, gained, body.mass);
		PlayDevourGulp(weight, devourClock_.combo);
		Rumble::Play(.1f + .3f * weight, .2f, .06f + .08f * weight);
		// ぱくっ: 体が上へ伸びて弾み、飲んだ所に文字が出る。大きい物は画面も揺れて輪が広がり、足が少し重くなる
		if (body.aspect < 1.3f)
			body.aspectVelocity = std::max(body.aspectVelocity, 4 + 9 * weight);
		devourSizePulse_ = 1;
		V radii = LifeRadii(body, life_.recipe);
		float scale = LifeScale(body.mass), side = (float(devourPops_.size() % 3) - 1) * radii.x * .5f;
		(void)side;
		(void)scale;
		if (devourPops_.size() < (devourSucking_ ? 2u : 8u))
			devourPops_.push_back(
			    {devourEatAt_,
			     DevourWord(
			         weight >= .6f   ? "gulpBig"
			         : weight >= .3f ? "gulpMiddle"
			                         : "gulpSmall"),
			     0, weight, 0, DevourSeed()});
		// (掃除機は続けて飲むので、体が隠れないよう揺れは出さない。
		//  大きい物で出していた床に広がる水色の輪は、水しぶきと重なって安っぽく見えたので出さない)
		if (weight >= .3f && !devourSucking_) {
			LifeImpact(ctx, ImpactDevour, body.at, {0, 1, 0}, .3f + .9f * weight);
			devourChew_ = .25f * weight;
		}
		if (weight > .4f)
			DevourSplash(
			    body.at, LifeRadii(body, life_.recipe).x * .7f, 4 + int(8 * weight),
			    std::sqrt(LifeScale(body.mass)) * .7f);
	}
	devourSucking_ = held && body.action == LifeAction::Vacuum && body.weapon.ready && !finished_;
	devourSuckClock_ -= dt;
	// 吸っている間だけ連続音を鳴らす
	if (devourSucking_ != (devourVacuumVoice_ != 0)) {
		auto* audio = Engine::Audio::GetInstance();
		if (devourSucking_)
			devourVacuumVoice_ = audio->Play(devourSounds_.vacuumLoop, true, .2f * audio->GetMasterSEVolume());
		else {
			audio->Stop(devourVacuumVoice_);
			devourVacuumVoice_ = 0;
		}
	}
	if (!devourSucking_ || devourSuckClock_ > 0)
		return;
	// 一番近い物から吸い寄せる
	int best = -1;
	float nearest = 1e9f;
	for (size_t i = 0; i < life_.props.size(); ++i) {
		const auto& prop = life_.props[i];
		if (!prop.active || prop.sealed || !DevourVacuumReaches(mouth, body.forward, prop.at, body.mass, prop.radius))
			continue;
		float d = LifeDistance(prop.at, mouth);
		if (d < nearest) {
			nearest = d;
			best = int(i);
		}
	}
	if (best < 0)
		return;
	// (吸い口に着いた後、柄とホースの中を通って本体へ入る時間も足す)
	DevourPull(r, size_t(best), DevourVacuumFlight + DevourVacuumTubeTime, false);
	devourSucks_.back().tube = DevourVacuumTubeTime;
	devourSuckClock_ = DevourVacuumInterval;
}
// バネ: 押している間は縮んで溜め、離すと向いている方へ跳ぶ。着地できる所まで距離を詰める
void ChronoSystem::TickDevourSpring(Player& p, float dt, bool held, V wish) {
	auto& body = life_.bodies[0];
	auto& w = body.weapon;
	devourHopCooldown_ = std::max(0.f, devourHopCooldown_ - dt);
	bool spring = body.action == LifeAction::Spring;
	float goal = !spring                                  ? 1
	             : w.charging                             ? 1 - .5f * w.charge
	             : !devourHop_.active                     ? 1
	             : devourHop_.age < devourHop_.time * .5f ? 1.25f
	                                                      : .9f;
	body.springStretch += (goal - body.springStretch) * (1 - std::exp(-14 * dt));
	if (!spring || devourHop_.active)
		return;
	if (held && w.ready && p.grounded && devourHopCooldown_ <= 0) {
		w.charging = true;
		w.charge = std::min(1.f, w.charge + dt / DevourSpringChargeTime);
		return;
	}
	if (!w.charging)
		return;
	float power = std::max(DevourSpringMinPower, w.charge);
	w.charging = false;
	w.charge = 0;
	StartDevourHop(power, wish);
}
// 跳び始める: 向いている方へ、着地できる所まで距離を詰めて弧を決める
void ChronoSystem::StartDevourHop(float power, V wish) {
	auto& body = life_.bodies[0];
	V direction = Length(wish) > .05f ? Unit(wish) : body.forward;
	direction.y = 0;
	body.forward = direction;
	V radii = LifeRadii(body, life_.recipe);
	float margin = std::clamp(std::max(radii.x, radii.z) * .7f, .5f, 18.f), range = DevourSpringRange(body.mass, power);
	V to = body.at;
	if (!devour_)
		to = ConstrainLifeMovement(body.at, body.at + direction * range, margin);
	else
		for (float f = 1; f > .05f; f -= .1f) {
			V at = body.at + direction * (range * f);
			if (DevourWalkable(at, margin)) {
				to = at;
				break;
			}
		}
	to.y = InkGround(to) + 1.25f;
	devourHop_ = {true, false, body.at, to, 0, DevourSpringTime(power), DevourSpringRise(body.mass, power)};
	++devourLog_.hops;
	PlayDevourSound(devourSounds_.bounce, .4f + .25f * power, 1.3f);
}
// 跳んでいる間の位置を進める
ChronoSystem::V ChronoSystem::DevourHopStep(float dt) {
	auto& hop = devourHop_;
	hop.age = std::min(hop.time, hop.age + dt);
	float u = hop.age / hop.time;
	V at = Lerp(hop.from, hop.to, u);
	at.y += hop.height * 4 * u * (1 - u);
	if (u >= 1) {
		hop.active = false;
		hop.landed = true;
	}
	return at;
}
// 着地: 周りの小さい物を衝撃で飲み込み、体が縮んで弾む
void ChronoSystem::DevourSpringLand(entt::registry& r, GameContext& ctx) {
	auto& body = life_.bodies[0];
	devourHop_.landed = false;
	devourHopCooldown_ = DevourSpringCooldown;
	body.springStretch = .5f;
	float gained = 0, shock = DevourSpringShock(body.mass), mass = body.mass;
	int count = 0;
	devourEatBy_ = 2;
	for (size_t i = 0; i < life_.props.size(); ++i) {
		const auto& prop = life_.props[i];
		if (!prop.active || prop.sealed || !DevourCanCover(mass, prop.radius) ||
		    LifeDistance(prop.at, body.at) > shock + prop.radius * .5f)
			continue;
		gained += DevourEat(r, i);
		++count;
	}
	float weight = count ? DevourGulpWeight(count, gained, mass) : .2f;
	if (count) {
		++devourClock_.combo;
		devourClock_.comboClock = 1.4f;
		life_.message = "ズドン！ " + std::to_string(count) + "個 / 成長 +" + DevourAmount(gained);
		life_.messageAge = 1.4f;
	}
	DevourSplash(body.at, shock * .8f, std::min(30, 12 + 3 * count), std::sqrt(LifeScale(mass)));
	LifeImpact(ctx, ImpactStompMiss, body.at, {0, 1, 0}, .8f + .7f * weight);
	PlayDevourSound(devourSounds_.splat, .5f + .3f * weight, .9f);
	if (count)
		PlayDevourGulp(weight, devourClock_.combo);
}
// 引き寄せている物の位置
ChronoSystem::V ChronoSystem::DevourSuckAt(const DevourSuck& suck) const {
	const auto& body = life_.bodies[0];
	V radii = LifeRadii(body, life_.recipe), core = body.at + body.fluidOffset + V{0, -1.25f + radii.y * .45f, 0};
	const auto& prop = life_.props[suck.index];
	// 掃除機: 吸い口に着いたら、柄とホースの中を通って本体へ入る
	const float approach = std::max(.01f, suck.flight - suck.tube);
	if (!suck.toBody && suck.tube > 0 && suck.age >= approach) {
		const float scale = LifeScale(body.mass), k = std::min(1.f, (suck.age - approach) / suck.tube);
		const V p = DevourVacuumTubePoint(k * k * (3 - 2 * k));
		const V right{body.forward.z, 0, -body.forward.x};
		return body.at + right * (p.x * scale) + V{0, -1.25f + p.y * scale, 0} + body.forward * (p.z * scale);
	}
	float u = std::min(1.f, suck.age / approach);
	return Lerp(suck.from, suck.toBody ? core : DevourVacuumMouth(), u * u) +
	       V{0, suck.toBody ? 0 : prop.radius * std::sin(3.1415927f * u), 0};
}
// 体の中の物の位置 (体の揺れに合わせてゆらゆら動く)
ChronoSystem::V ChronoSystem::DevourMealAt(const DevourMeal& meal) const {
	const auto& body = life_.bodies[0];
	V radii = LifeRadii(body, life_.recipe), core = body.at + body.fluidOffset + V{0, -1.25f + radii.y * .45f, 0};
	float a = meal.age * .9f + meal.dir.x * 5;
	// 新しい物は体の表面まで押し出す (皮が物を包むので、体の形が歪む)。低い体でも床には埋まらない
	float size = meal.radius * meal.fit, wide = radii.x * meal.now, deep = radii.z * meal.now,
	      high = (radii.y * .8f + size * .4f) * meal.now;
	float lift = meal.lift * meal.now * DevourBodyRadius(body.mass);
	V at = core + V{meal.dir.x * (wide + lift), meal.dir.y * (high + lift), meal.dir.z * (deep + lift)} +
	       V{std::sin(a) * .12f, std::sin(a * 1.3f) * .1f, std::cos(a) * .12f} * LifeScale(body.mass);
	at.y = std::max(at.y, body.at.y - 1.25f + size * .5f);
	return at;
}
// ギミックの形の中の物の位置: 形の芯 (姿勢と向きに合わせる) から、物ごとの向きへ少しだけ散らす
ChronoSystem::V ChronoSystem::GimmickMealAt(const DevourMeal& meal) const {
	const auto& body = life_.bodies[0];
	const int shape = DevourToolShape() > 0 ? DevourToolShape() : Chrono::GimmickDropShape;
	const float scale = LifeScale(body.mass);
	const auto core = Chrono::GimmickShapeCore(shape);
	V inside = core.center + meal.dir * (core.thin * Chrono::GimmickMealSpread);
	// 長い形は、物ごとの向きの前後の成分で線の上の位置を決め、横と上下の成分だけ少し散らす
	if (Length(core.spineB - core.spineA) > .01f) {
		const float t = .5f + .5f * std::clamp(meal.dir.z, -1.f, 1.f);
		inside =
		    Lerp(core.spineA, core.spineB, t) + V{meal.dir.x, meal.dir.y, 0} * (core.thin * Chrono::GimmickMealSpread);
	}
	V local = Chrono::GimmickPosePoint(DevourPoseShape(), inside, DevourToolPose()) * scale;
	const V f = body.forward, right{f.z, 0, -f.x};
	return body.at + V{0, -1.25f, 0} + right * local.x + V{0, local.y, 0} + f * local.z;
}
// ギミックの形の中の物を縮める倍率: 形の厚みに収まる大きさまで (元より大きくはしない)
float ChronoSystem::GimmickMealFit(const DevourMeal& meal, float extent) const {
	const int shape = DevourToolShape() > 0 ? DevourToolShape() : Chrono::GimmickDropShape;
	const float limit =
	    Chrono::GimmickShapeCore(shape).thin * Chrono::GimmickMealSize * LifeScale(life_.bodies[0].mass);
	return std::min(meal.fit, limit / std::max(.01f, extent));
}
// 大きい物の周りの液体の皮: 体の中心から物までを液体の管でつなぎ、物が内側から皮を押し広げて見えるようにする
void ChronoSystem::DevourMealSkin(std::vector<Engine::Renderer::FluidTendril>& arms) const {
	// 武器やギミックの形の間は皮を張らない (形が崩れる)。形へ移る間は皮を小さくしていく
	const auto& body = life_.bodies[0];
	if (body.mass <= 0 || LifeWeaponForm(body.action))
		return;
	const float keep = 1 - devourMealMorph_;
	if (keep < .02f)
		return;
	V radii = LifeRadii(body, life_.recipe), core = body.at + body.fluidOffset + V{0, -1.25f + radii.y * .45f, 0};
	float bodyRadius = DevourBodyRadius(body.mass);
	// 飲み込んでいる物へ、体から液体の腕を伸ばして包む (腕は太く、物より先まで伸びる)
	size_t bites = 0;
	for (const auto& suck : devourSucks_)
		if (suck.toBody && bites < kBiteArmLimit) {
			++bites;
			V at = DevourSuckAt(suck);
			float size = std::max(life_.props[suck.index].radius, bodyRadius * .22f);
			arms.push_back({EV(Lerp(core, at, .1f)), size * .9f * keep, EV(at), size * 1.5f * keep});
		}
	// 新しい物を先に包み、残りは大きい順に包む (沈んだ物も体より背が高いと上へ突き出る)
	std::vector<const DevourMeal*> big;
	for (const auto& meal : devourMeals_)
		big.push_back(&meal);
	std::reverse(big.begin(), big.end());
	size_t fresh = std::min(big.size(), kMealSkinFresh);
	std::sort(big.begin() + std::ptrdiff_t(fresh), big.end(), [](const DevourMeal* a, const DevourMeal* b) {
		return a->radius * a->fit > b->radius * b->fit;
	});
	if (big.size() > kMealSkinLimit)
		big.resize(kMealSkinLimit);
	for (const auto* meal : big) {
		float size = meal->radius * meal->fit;
		V at = DevourMealAt(*meal); // 物の形に皮を張る
		auto visual = cityVisuals_.find(meal->visual);
		bool shaped = visual != cityVisuals_.end() && visual->second.half.x > 0;
		float yaw = visual != cityVisuals_.end() ? visual->second.rotate.y : 0;
		V half = shaped ? visual->second.half * meal->fit : V{size, size, size} * .7f;
		float skin = bodyRadius * .1f + (shaped ? visual->second.round * meal->fit : 0);
		if (keep < 1) {
			at = Lerp(GimmickMealAt(*meal), at, keep);
			half = half * keep;
			skin *= keep;
		}
		arms.push_back({EV(at), yaw, EV(half), -skin});
	}
}
// 体の中に見えたまま、中心へ沈みながら溶けていく物を描く
void ChronoSystem::DrawDevourMeals(GameContext& ctx) {
	const auto& body = life_.bodies[0];
	if (body.mass <= 0)
		return;
	// 結果の「おなかの中」では、体の中の物の代わりに升の物を描く
	if (finished_ && DevourShelfDive() > 0) {
		DrawDevourShelf3D(ctx);
		return;
	}
	// 吸い口へ飛んでくる物と、吸い込む風の筋
	V mouth = DevourVacuumMouth();
	for (const auto& suck : devourSucks_) {
		const auto& prop = life_.props[suck.index];
		// (掃除機: 吸い口までに小さくなり、ホースの中は細い管に収まる大きさで通る)
		const float approach = std::max(.01f, suck.flight - suck.tube);
		float u = std::min(1.f, suck.age / approach),
		      shrink = suck.toBody ? 1 + .25f * std::sin(3.1415927f * u) - .3f * u : 1 - .78f * u;
		if (!suck.toBody && suck.tube > 0 && suck.age >= approach)
			shrink = .22f - .1f * std::min(1.f, (suck.age - approach) / suck.tube);
		V at = DevourSuckAt(suck);
		if (!prop.orb && DrawCityPropInTentacle(ctx, prop.visual, at, shrink))
			continue;
		float radius = std::max(prop.shard, LifeOrbRadius(prop.reward)) * shrink;
		Engine::Transform t;
		t.translate = EV(at);
		t.scale = {radius, radius, radius};
		auto tint = LifeOrbColor(prop.reward);
		ctx.renderer->DrawMeshInstanced(sphere_, white_, t, {tint.x, tint.y, tint.z, 1});
	}
	if (devourSucking_) {
		float range = DevourVacuumRange(body.mass), scale = LifeScale(body.mass);
		V right{body.forward.z, 0, -body.forward.x};
		// 風の筋: 吸い口へ向かって細くなる線 (数を増やし、明るく)
		for (int i = 0; i < 24; ++i) {
			float lane = (StageNoise(i + 1) * 2 - 1) * .8f, u = std::fmod(life_.age * 2.4f + StageNoise(i + 40), 1.f);
			V at =
			    mouth + (body.forward + right * lane) * (range * (1 - u)) + V{0, range * .12f * StageNoise(i + 80), 0};
			ctx.renderer->DrawLine3D(EV(at), EV(Lerp(at, mouth, .3f)), {.85f, 1, .7f, .9f});
		}
		// ちり: 渦を巻きながら吸い口へ速くなって集まり、吸い口で消える小さな粒 (吸っている所がひと目で分かるように)
		for (int i = 0; i < 20; ++i) {
			const float u = std::fmod(life_.age * 1.7f + StageNoise(i + 120), 1.f), pull = u * u;
			const float lane = (StageNoise(i + 160) * 2 - 1) * .7f, spin = life_.age * 6 + StageNoise(i + 200) * 6.283f;
			const float swirl = (1 - pull) * range * .12f;
			V at = mouth + (body.forward + right * lane) * (range * (1 - pull)) + right * (std::cos(spin) * swirl) +
			       V{0, std::sin(spin) * swirl + range * .06f * (1 - pull), 0};
			Engine::Transform t;
			t.translate = EV(at);
			const float size = (.16f + .1f * StageNoise(i + 240)) * scale * (1 - .6f * pull);
			t.scale = {size, size, size};
			ctx.renderer->DrawMeshInstanced(sphere_, white_, t, {.92f, .96f, 1, 1});
		}
	}
	// ギミックの形になる間は、体の中の物を小さくして形の芯へ集める (見えたまま、形からははみ出さない)
	devourMealMorph_ = std::clamp(
	    devourMealMorph_ + (DevourMealsMorphed() ? 1.f : -1.f) * std::min(ctx.dt, .05f) / Chrono::GimmickFormTime, 0.f,
	    1.f);
	const float morph = LifeSmooth(devourMealMorph_);
	// 武器の形の間は体の形が違うので、体の中の物は見せない
	if (LifeWeaponForm(body.action))
		return;
	for (const auto& meal : devourMeals_) {
		V at = DevourMealAt(meal);
		auto visual = cityVisuals_.find(meal.visual);
		// (half は皮の丸みの分だけ小さくした箱なので、物の大きさは丸みを足して測る。足さないと大きく見積もれず、ギミックの形からはみ出す)
		const float extent =
		    visual != cityVisuals_.end() && visual->second.half.x > 0
		        ? std::max({visual->second.half.x, visual->second.half.y, visual->second.half.z}) + visual->second.round
		        : std::max(LifeOrbRadius(1), meal.radius * .6f);
		float fit = meal.fit;
		if (morph > 0) {
			at = Lerp(at, GimmickMealAt(meal), morph);
			fit = fit + (GimmickMealFit(meal, extent) - fit) * morph;
		}
		if (!meal.orb && DrawCityPropInTentacle(ctx, meal.visual, at, fit))
			continue;
		float radius = std::max(LifeOrbRadius(1), meal.radius * .6f) * fit;
		Engine::Transform t3;
		t3.translate = EV(at);
		t3.scale = {radius, radius, radius};
		ctx.renderer->DrawMeshInstanced(sphere_, white_, t3, {meal.tint.x, meal.tint.y, meal.tint.z, 1});
	}
}

} // namespace Game
