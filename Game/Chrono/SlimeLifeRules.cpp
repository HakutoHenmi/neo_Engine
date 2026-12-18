// SlimeLifeRules.cpp
// スライムの子分の数・待ち時間、つかむ・吸収する・変形する条件と、体の色。
#include "SlimeLifeRules.h"

namespace Game::Chrono {

LifeActionData LifeActionInfo(LifeAction action) {
	static_assert(LifeActionTable.size() == std::size(Data::WeaponKeys), "行動と調整値の順序をそろえる");
	const size_t index = size_t(action) < LifeActionTable.size() ? size_t(action) : 0;
	const auto settings = Data::SlimeSettings();
	return {LifeActionTable[index], settings->weapons[index].duration, settings->weapons[index].damage};
}

const char* LifeEnterHint(LifeAction action, bool devour) {
	const auto& info = LifeActionInfo(action);
	return devour && info.enterHintDevour ? info.enterHintDevour : info.enterHint;
}

float LifeRequiredMass(LifeAction action) {
	const size_t i = size_t(action);
	return LifeActionTable[i < LifeActionTable.size() ? i : 0].requiredMass;
}

auto SlimeColor::ToRGB() const -> Vec {
	float hue = (h - std::floor(h)) * 6, sv = std::clamp(s, 0.f, 1.f), value = std::clamp(v, 0.f, 1.f),
	      f = hue - std::floor(hue);
	float p = value * (1 - sv), q = value * (1 - sv * f), t = value * (1 - sv * (1 - f));
	switch (int(hue) % 6) {
	case 0:
		return {value, t, p};
	case 1:
		return {q, value, p};
	case 2:
		return {p, value, t};
	case 3:
		return {p, q, value};
	case 4:
		return {t, p, value};
	default:
		return {value, p, q};
	}
}

auto SlimeColor::FromRGB(Vec rgb) -> SlimeColor {
	rgb = {std::clamp(rgb.x, 0.f, 1.f), std::clamp(rgb.y, 0.f, 1.f), std::clamp(rgb.z, 0.f, 1.f)};
	float hi = std::max({rgb.x, rgb.y, rgb.z}), lo = std::min({rgb.x, rgb.y, rgb.z}), d = hi - lo;
	SlimeColor out;
	out.v = hi;
	out.s = hi > 0 ? d / hi : 0;
	out.h = 0;
	if (d > 1e-6f) {
		out.h = (hi == rgb.x   ? (rgb.y - rgb.z) / d
		         : hi == rgb.y ? 2 + (rgb.z - rgb.x) / d
		                       : 4 + (rgb.x - rgb.y) / d) /
		        6;
		out.h -= std::floor(out.h);
	}
	return out;
}

auto SlimeColor::Legacy(int index) -> SlimeColor {
	const Vec colors[] = {{.4f, .8f, .1f},    {.12f, .65f, .95f}, {.9f, .28f, .58f},
	                      {.65f, .32f, .95f}, {.95f, .64f, .12f}, {.25f, .85f, .65f}};
	return FromRGB(colors[std::clamp(index, 0, 5)]);
}

float SlimeRecipe::RecipeValue(Data::RecipeParameter parameter) const {
	const auto settings = Data::SlimeSettings();
	return RecipeValue(settings->recipe[size_t(parameter)]);
}

float SlimeRecipe::RecipeValue(const Data::RecipeCurve& curve) const {
	float value = curve.base;
	for (size_t i = 0; i < curve.materials.size(); ++i)
		value += curve.materials[i] * Ratio(int(i));
	return value;
}

float SlimeRecipe::Speed() const {
	const auto s = Data::SlimeSettings();
	return s->speedScale * RecipeValue(s->recipe[size_t(Data::RecipeParameter::Speed)]);
}

float SlimeRecipe::Rebound() const {
	const auto s = Data::SlimeSettings();
	return Ratio(1) >= s->reboundThreshold ? RecipeValue(s->recipe[size_t(Data::RecipeParameter::Rebound)]) : 0;
}

float SlimeRecipe::ChildCooldown() const {
	const auto s = Data::SlimeSettings();
	return s->childCooldown / RecipeValue(s->recipe[size_t(Data::RecipeParameter::ChildCooldownDivisor)]);
}

int SlimeRecipe::Style() const {
	int best = 0;
	for (int i = 1; i < 4; ++i)
		if (mix[size_t(i)] > mix[size_t(best)])
			best = i;
	return Ratio(best) >= Data::SlimeSettings()->styleThreshold ? best : -1;
}

auto SlimeRecipe::StyleInfo() const -> const StyleText& {
	static constexpr StyleText table[] = {
	    {"バランス型", "得意：移動・取り込み・踏みつけを両立", "材料を半分以上にすると個性が強くなる"},
	    {"さらさら回収型", "得意：高速移動・広い取り込み", "注意：止まりにくい・被弾で大きくちぎれる"},
	    {"ぷるぷる踏みつけ型", "得意：高いジャンプ・広く強い踏みつけ", "注意：取り込みが遅い・着地で一度弾む"},
	    {"ねばねば本体型", "得意：素早く包む・被弾時に本体を保つ", "注意：移動と切り返しが重い・子は小さい"},
	    {"ふわふわ群れ型", "得意：長い滞空・子が速く何度も攻撃", "注意：本体が傷つきやすく吹き飛ばされる"}};
	return table[Style() + 1];
}

bool LifeCanMorph(const LifeBody& body, LifeAction action) {
	return LifeCanMorph(body.mass, action) && (action != LifeAction::Tire || body.tireUnlocked) &&
	       (action != LifeAction::Hydrant || body.hydrantUnlocked) &&
	       (action != LifeAction::Signal || body.signalUnlocked) &&
	       (action != LifeAction::Vacuum || body.vacuumUnlocked) &&
	       (action != LifeAction::Spring || body.springUnlocked);
}

float LifeScale(float mass) {
	float ratio = std::max(1.f, mass) / LifeStartMass;
	return ratio > 1 ? std::sqrt(ratio) : std::cbrt(ratio);
}

float LifeDensity(float mass, uint32_t particles, uint32_t totalParticles) {
	// 粒子数と大きさから密度を求める
	float scale = LifeScale(mass);
	return 275.f * float(particles) / (float(std::max(1u, totalParticles)) * scale * scale * scale);
}

float LifeSmooth(float t) {
	t = std::clamp(t, 0.f, 1.f);
	return t * t * (3 - 2 * t);
}

float LifeDistance(Vec a, Vec b) {
	Vec d = a - b;
	d.y = 0;
	return Length(d);
}

Vec LifeMoveVelocity(Vec velocity, Vec wish, const SlimeRecipe& recipe, bool grounded, float dt, float speedScale) {
	// 入力があれば加速、無ければ減速 (空中は弱い)
	float rate = Length(wish) > .05f ? recipe.Acceleration() : recipe.Braking();
	rate *= grounded ? 1.f : .65f + .6f * recipe.Ratio(3);
	float blend = 1 - std::exp(-rate * dt);
	velocity.x += (wish.x * recipe.Speed() * speedScale - velocity.x) * blend;
	velocity.z += (wish.z * recipe.Speed() * speedScale - velocity.z) * blend;
	return velocity;
}

void LifeTickMotion(
    LifeBody& b, const SlimeRecipe& recipe, Vec velocity, bool grounded, bool landed, float dt, Vec facing) {
	b.velocity = velocity;
	Vec planar{velocity.x, 0, velocity.z};
	float speed = Length(planar);
	// 向きの目標 (無ければ移動の向き)
	if (Length(facing) < .1f)
		facing = speed > .25f ? Unit(planar) : b.forward;
	// 液体の前方向を目標の向きへ回す
	if (Length(facing) > .1f) {
		float yaw = std::atan2(b.liquidForward.x, b.liquidForward.z), goal = std::atan2(facing.x, facing.z);
		float delta = std::remainder(goal - yaw, 6.2831853f), rate = 14 + 4 * recipe.Ratio(2);
		float step = std::clamp(delta * (1 - std::exp(-rate * dt)), -12 * dt, 12 * dt);
		yaw += step;
		b.liquidForward = {std::sin(yaw), 0, std::cos(yaw)};
	}
	// 体の半径
	float radius = (2.55f * recipe.Spread() * (1 - b.air) + 1.8f * b.air) * LifeScale(b.mass);
	// 先に進むのはコントローラーと中心だけ。柔らかい外側は別に遅れて付いていく。
	// シミュレーションの外側の粒子を平行移動や回転はしない
	b.fluidOffset = (b.fluidOffset - planar * dt) * std::exp(-(10 + 8 * recipe.Ratio(2) + 5 * recipe.Ratio(1)) * dt);
	// 遅れの上限
	float lag = Length(b.fluidOffset), limit = radius * .32f;
	if (lag > limit)
		b.fluidOffset = b.fluidOffset * (limit / lag);
	// 核の先行 (前へ少し出る)
	Vec previousLead = b.coreLead;
	b.coreLead = Lerp(
	    b.coreLead, b.liquidForward * (radius * (.16f + .08f * std::min(1.f, speed / 12))), 1 - std::exp(-18 * dt));
	b.coreVelocity = velocity + (dt > 1e-5f ? (b.coreLead - previousLead) * (1 / dt) : Vec{});
	// 移動の向きに体を伸ばすひずみ
	Vec strain{};
	if (speed > .25f) {
		Vec direction = planar * (1 / speed);
		float amount = (.08f + .02f * recipe.Ratio(0)) * std::min(1.f, speed / 12) * (grounded ? 1.f : .25f);
		strain = {
		    amount * (direction.x * direction.x - direction.z * direction.z), 0,
		    amount * 2 * direction.x * direction.z};
	}
	b.flowShape = Lerp(b.flowShape, strain, 1 - std::exp(-(7 + 2 * recipe.Ratio(0) + 3 * recipe.Ratio(2)) * dt));
	// 着地したら縦の揺れを起こす
	if (landed)
		b.aspectVelocity -= 6 * recipe.Slosh();
	// 移動は横に伸ばし、上から潰すのは衝撃だけ
	// (操作を待っている間は、ドーム型に盛り上がった形を保つ)
	float target = grounded ? 1 + (LifeDomeAspect - 1) * b.dome
	                        : 1 + std::min(.45f, std::abs(velocity.y) * .028f) * recipe.Slosh();
	// 1/120 秒刻みでばねの揺れを計算する
	int steps = std::max(1, int(std::ceil(dt * 120)));
	float h = dt / steps;
	for (int i = 0; i < steps; ++i) {
		b.aspectVelocity += ((35 + 80 * recipe.Ratio(1)) * (target - b.aspect) -
		                     (3 + 7 * recipe.Ratio(2) + 3 * recipe.Ratio(1)) * b.aspectVelocity) *
		                    h;
		b.aspect = std::clamp(b.aspect + b.aspectVelocity * h, .48f, 1.65f);
	}
	// 空中の割合と動きの量
	b.air += ((grounded ? 0.f : 1.f) - b.air) * (1 - std::exp(-14 * dt));
	b.motion += (std::min(1.f, Length(Vec{velocity.x, 0, velocity.z}) / 18) - b.motion) * (1 - std::exp(-7 * dt));
}

Vec LifeRadii(const LifeBody& b, const SlimeRecipe& recipe) {
	// 広がり・大きさ・縦横比
	float spread = recipe.Spread(), s = LifeScale(b.mass), cross = 1 / std::sqrt(b.aspect);
	// 地上の楕円と空中の球を空中の割合で補間する
	Vec base = Lerp({2.55f * spread, 1.8f / (spread * spread), 2.55f * spread}, {1.8f, 1.8f, 1.8f}, b.air);
	float y = std::max(.65f * s, base.y * b.aspect * s), width = std::sqrt(base.y * b.aspect * s / y);
	return {base.x * cross * s * width, y, base.z * cross * s * width};
}

bool LifeInMouth(Vec from, Vec forward, Vec target, float mass, float extra, const SlimeRecipe& recipe) {
	// 対象との差 (高さは別に見る)
	Vec delta = target - from;
	float height = std::abs(delta.y);
	delta.y = 0;
	// 取り込みの距離
	float range = recipe.AbsorbRange() * LifeScale(mass) + extra;
	// 高さが近く、距離の範囲内で、正面にあれば口の中
	return height < 3 * LifeScale(mass) && Length(delta) <= range &&
	       (Length(delta) < .5f || Dot(Unit(delta), forward) > recipe.AbsorbDot());
}

float LifeOrbRadius(float reward) {
	const float radii[] = {.42f, .68f, .96f};
	return radii[LifeOrbTier(reward)];
}

Vec LifeOrbColor(float reward) {
	const Vec colors[] = {{.12f, .85f, 1}, {1, .68f, .12f}, {.76f, .3f, 1}};
	return colors[LifeOrbTier(reward)];
}

float SlimeLife::TotalMass() const {
	float n = 0;
	for (const auto& b : bodies)
		n += b.mass;
	return n;
}

float SlimeLife::ReservedMass() const {
	float n = TotalMass();
	for (const auto& b : bodies) {
		n += b.pendingGrowth;
		if (b.action == LifeAction::Engulf)
			for (const auto& grab : b.grabs)
				if (!grab.committed && !grab.cancelled)
					n += grab.reward;
	}
	return n;
}

int SlimeLife::ChildLimit() const {
	float growth = LifeStartMass + absorbedMass;
	return growth >= LifePlaneMass ? 12 : growth >= LifeHammerMass ? 6 : 2;
}

int SlimeLife::ChildCount() const {
	int count = 0;
	for (size_t i = 1; i < bodies.size(); ++i)
		if (bodies[i].mass > 0)
			++count;
	return count;
}

void LifeUnlockMorphItem(SlimeLife& life, uint32_t target) {
	// 小物でなければ何もしない
	if (!(target & 0x80000000u))
		return;
	size_t index = target & 0x7fffffffu;
	// タイヤか消火栓のアイテムなら本体の形を解放する
	if (index < life.props.size() && life.props[index].morphItem == LifeMorphItem::Tire)
		life.bodies[0].tireUnlocked = true;
	if (index < life.props.size() && life.props[index].morphItem == LifeMorphItem::Hydrant)
		life.bodies[0].hydrantUnlocked = true;
	if (index < life.props.size() && life.props[index].morphItem == LifeMorphItem::Signal)
		life.bodies[0].signalUnlocked = true;
	if (index < life.props.size() && life.props[index].morphItem == LifeMorphItem::Vacuum)
		life.bodies[0].vacuumUnlocked = true;
	if (index < life.props.size() && life.props[index].morphItem == LifeMorphItem::Spring)
		life.bodies[0].springUnlocked = true;
}

bool LifeTargetReserved(const SlimeLife& life, uint32_t target) {
	// 取り込み中の体のつかみを調べる
	for (const auto& body : life.bodies)
		if (body.action == LifeAction::Engulf)
			for (const auto& grab : body.grabs)
				if (grab.target == target && !grab.cancelled)
					return true;
	return false;
}

bool LifeCanContactAbsorb(
    const LifeBody& body, Vec from, Vec target, float required, float hp, float maxHp, const SlimeRecipe& recipe) {
	// 本体が大きく、相手が小さく、取り込める状態か
	if (body.mass < LifeContactAbsorbMass || body.down || body.health <= 0 || required > body.mass * .25f ||
	    !LifeCanAbsorb(body.mass, required, hp, maxHp))
		return false;
	// 足元を掃引して、速く動いても小さな球をまたがないようにする
	// 前の位置から今の位置の線分で、一番近い点を求める
	Vec travel = body.at - from;
	travel.y = 0;
	Vec delta = target - from;
	delta.y = 0;
	float squared = Dot(travel, travel);
	float t = squared > .00001f ? std::clamp(Dot(delta, travel) / squared, 0.f, 1.f) : 0;
	Vec nearest = Lerp(from, body.at, t);
	float scale = LifeScale(body.mass), radius = 2.1f * recipe.Spread() * scale;
	return LifeDistance(nearest, target) <= radius && std::abs(nearest.y - target.y) < 1.8f * scale;
}

bool LifeCollectTouch(
    SlimeLife& life, uint32_t target, Vec at, float required, float hp, float maxHp, float reward, Vec from) {
	auto& body = life.bodies[0];
	if (reward <= 0 || life.ReservedMass() + reward > LifeMaxMass || LifeTargetReserved(life, target) ||
	    !LifeCanContactAbsorb(body, from, at, required, hp, maxHp, life.recipe))
		return false;
	// 接触での成長は、待っている触手のつかみや武器の行動とは別
	// 量・最大体力・体力を増やし、形を解放する
	body.mass += reward;
	body.maxHealth += reward;
	body.health = std::min(body.maxHealth, body.health + reward);
	life.absorbedMass += reward;
	++life.absorbed;
	LifeUnlockMorphItem(life, target);
	return true;
}

bool LifeAddGrab(
    SlimeLife& life, LifeBody& body, uint32_t target, Vec at, float required, float hp, float maxHp, float reward) {
	// 待機か取り込み中で、上限内で、取り込めて、口の中にあれば
	if (body.mass <= 0 || body.down || (body.action != LifeAction::Idle && body.action != LifeAction::Engulf) ||
	    reward <= 0 || life.ReservedMass() + reward > LifeMaxMass || LifeTargetReserved(life, target) ||
	    !LifeCanAbsorb(body.mass, required, hp, maxHp) ||
	    !LifeInMouth(body.at, body.forward, at, body.mass, 0, life.recipe))
		return false;
	// 待機なら取り込みを始める
	if (body.action == LifeAction::Idle) {
		body.grabs.clear();
		body.grabOrigin = body.at;
		body.action = LifeAction::Engulf;
		body.actionAge = 0;
		body.committed = false;
		body.restoreDuration = Data::SlimeSettings()->engulfRestoreSeconds;
	}
	body.grabs.push_back({target, at, reward});
	return true;
}

bool LifeHoldGrab(const LifeBody& body, Vec at, const SlimeRecipe& recipe) {
	// 一度手を伸ばしたら、通り過ぎたり向きを変えたりしてもつかみは取り消さない。
	// 動く敵は、元の取り込み範囲から逃げられる
	// つかんだ位置からの範囲
	float scale = LifeScale(body.mass), range = recipe.AbsorbRange() * scale + recipe.AbsorbHold();
	// 高さと距離の範囲内か
	return std::abs(at.y - body.grabOrigin.y) < 3 * scale + recipe.AbsorbHold() &&
	       LifeDistance(body.grabOrigin, at) <= range &&
	       LifeDistance(body.at, at) <= range + recipe.Speed() * recipe.AbsorbDuration();
}

bool LifeCommitGrab(SlimeLife& life, LifeBody& body, LifeGrab& grab) {
	if (grab.committed || grab.cancelled)
		return false;
	// 確定して成長を予約し、形を解放する
	grab.committed = true;
	body.committed = true;
	body.pendingGrowth += grab.reward;
	++life.absorbed;
	LifeUnlockMorphItem(life, grab.target);
	return true;
}

float LifeTravelScale(const LifeBody& body) {
	// タイヤは速いまま、消火栓は少し遅い
	if (body.action == LifeAction::Tire)
		return 1;
	if (body.action == LifeAction::Hydrant)
		return .85f;
	// 信号機は構えて撃つ形なのでゆっくり
	if (body.action == LifeAction::Signal)
		return .6f;
	// 武器は攻撃中は遅く、それ以外も少し遅い
	if (LifeRequiredMass(body.action) > 0)
		return body.weapon.active ? .4f : .7f;
	return body.action == LifeAction::Restore ? .8f : 1.f;
}

void LifeInitializeBodies(SlimeLife& life, uint32_t particles) {
	// すべての体を空にし、本体だけ開始の量にする
	life.bodies = {};
	life.absorbedMass = 0;
	auto& parent = life.bodies[0];
	parent.mass = parent.health = parent.maxHealth = LifeStartMass;
	parent.particles = particles;
}

float LifeCompleteGrowth(SlimeLife& life, LifeBody& collector) {
	// 予約した成長を本体に加える (上限まで)
	float amount = std::clamp(collector.pendingGrowth, 0.f, std::max(0.f, LifeMaxMass - life.TotalMass()));
	collector.pendingGrowth = 0;
	auto& parent = life.bodies[0];
	parent.mass += amount;
	parent.maxHealth += amount;
	parent.health = std::min(parent.maxHealth, parent.health + amount);
	life.absorbedMass += amount;
	return amount;
}

int LifeTakeHit(SlimeLife& life, float damage) {
	// 本体
	auto& parent = life.bodies[0];
	// 攻撃が無効なら何もしない
	if (damage <= 0 || parent.health <= 0 || parent.down)
		return -1;
	// 体力を減らす (配合の倍率)
	parent.health = std::max(0.f, parent.health - damage * life.recipe.DamageMultiplier());
	// 体力・量・粒子が無ければ分裂しない
	if (parent.health <= 0 || parent.mass <= 0 || parent.particles < 2)
		return -1;
	// 空いている子の枠を探す
	for (size_t i = 1; i <= size_t(life.ChildLimit()); ++i)
		if (life.bodies[i].mass <= 0) {
			// 分ける量 (配合の上限と割合)
			float mass = std::min(life.recipe.SplitCap(), parent.mass * life.recipe.SplitRatio()),
			      fraction = mass / parent.mass;
			// 子を作り、体力と粒子を割合で分ける
			auto& child = life.bodies[i];
			child = {};
			child.at = parent.at;
			child.forward = parent.forward;
			child.mass = mass;
			child.maxHealth = parent.maxHealth * fraction;
			child.health = std::min(parent.health, child.maxHealth);
			child.particles =
			    std::clamp(uint32_t(std::round(float(parent.particles) * fraction)), 1u, parent.particles - 1);
			// 本体から引く
			parent.particles -= child.particles;
			parent.mass -= mass;
			parent.health -= child.health;
			parent.maxHealth -= child.maxHealth;
			++life.splits;
			return int(i);
		}
	return -1;
}

} // namespace Game::Chrono
