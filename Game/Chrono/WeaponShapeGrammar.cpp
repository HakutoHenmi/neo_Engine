// WeaponShapeGrammar.cpp
// 武器の性質から型 (アーキタイプ) を選び、部品を並べて形を組み立てる。
#include "WeaponShapeGrammar.h"

namespace Game::Chrono {

const char* ShapeArchetypeName(ShapeArchetype a) {
	static constexpr const char* names[] = {"車輪", "滑空", "槍", "どっしり", "大砲"};
	return names[std::min(int(a), int(ShapeArchetype::Count) - 1)];
}

ShapeArchetype ChooseArchetype(const FuseLevels& lv) {
	auto L = [&](FuseTrait t) { return lv[size_t(t)]; };
	if (L(FuseTrait::Roll))
		return ShapeArchetype::Wheel;
	if (L(FuseTrait::Homing) || L(FuseTrait::Float) || L(FuseTrait::Return))
		return ShapeArchetype::Glider;
	if (L(FuseTrait::Pierce))
		return ShapeArchetype::Lance;
	if (L(FuseTrait::Heavy))
		return ShapeArchetype::Brute;
	return ShapeArchetype::Cannon;
}

} // namespace Game::Chrono

namespace Game::Chrono::ShapeGrammarDetail {

Vec Norm(Vec v) {
	const float l = SdfLength(v);
	return l > 1e-6f ? v * (1 / l) : Vec{0, 0, 1};
}

std::array<Vec, 3> Facing(Vec forward, Vec up) {
	const Vec w = Norm(forward);
	Vec u = Cross(up, w);
	if (SdfLength(u) < 1e-4f)
		u = Cross(Vec{1, 0, 0}, w);
	u = Norm(u);
	return {u, Cross(w, u), w};
}

std::array<Vec, 3> TurnY(float a) {
	const float c = std::cos(a), s = std::sin(a);
	return {Vec{c, 0, -s}, Vec{0, 1, 0}, Vec{s, 0, c}};
}

} // namespace Game::Chrono::ShapeGrammarDetail

namespace Game::Chrono {

std::vector<SdfPart> DesignWeaponShape(const ShapeDesignInput& in, float minHalf, ShapeArchetype* chosen) {
	using namespace ShapeGrammarDetail;
	auto L = [&](FuseTrait t) { return in.lv[size_t(t)]; };
	auto own = [&](FuseTrait t) { return std::max(1, in.owner[size_t(t)]); };
	const ShapeArchetype archetype = ChooseArchetype(in.lv);
	if (chosen)
		*chosen = archetype;
	std::vector<SdfPart> parts;
	auto make = [&](SdfKind kind, Vec half, const std::array<Vec, 3>& axes, int owner, bool mirror = false,
	                float round = .12f) {
		SdfPart s;
		s.kind = kind;
		s.half = half;
		s.axes = axes;
		s.part = owner;
		s.mirror = mirror;
		s.round = round;
		SdfApplyFloor(s, minHalf);
		return s;
	};
	// 性質の部品は ShapePartScale 倍 (体は make のまま)
	auto part = [&](SdfKind kind, Vec half, const std::array<Vec, 3>& axes, int owner, bool mirror = false,
	                float round = .12f) {
		return make(kind, half * in.partScale, axes, owner, mirror, round * in.partScale);
	};
	// ---- 体: 型ごとの基本の大きさに、本体の物の長さと平たさ、重さをかける ----
	const SdfPart& item = in.body;
	const float elong = item.half.z / std::max(.05f, (item.half.x + item.half.y) * .5f),
	            flat = item.half.y / std::max(.05f, item.half.x);
	const float stretch = std::clamp(1 + .12f * (elong - 1), 1.f, 1.35f),
	            squash = std::clamp(.8f + .2f * flat, .8f, 1.f),
	            heavy = 1 + ShapeHeavyGrow * float(L(FuseTrait::Heavy));
	SdfPart body;
	switch (archetype) {
	case ShapeArchetype::Wheel:
		body = make(SdfKind::Ellipsoid, Vec{.78f, .78f * squash, .78f * stretch} * heavy, kForward, 1);
		break;
	// (滑空体と槍の体は、前後の長さを幅の ShapeBodyAspect 倍までにする。細長い胴は、上から見ると形として良くない並びになりやすい)
	case ShapeArchetype::Glider:
		body = make(
		    SdfKind::Ellipsoid, Vec{.55f, .52f * squash, std::min(.7f * stretch, .55f * ShapeBodyAspect)} * heavy,
		    kForward, 1);
		break;
	case ShapeArchetype::Lance:
		body = make(
		    SdfKind::Capsule, Vec{.5f, .5f * squash, std::min(.62f * stretch, .5f * ShapeBodyAspect)} * heavy, kForward,
		    1);
		break;
	case ShapeArchetype::Brute:
		body = make(SdfKind::RoundBox, Vec{.85f, .72f * squash, .7f * stretch} * heavy, kForward, 1, false, .3f);
		break;
	default:
		// 大砲: 体は本体の物の形 (カプセルは立てた筒・板は立てた箱・ほかは立てた卵)
		// (立てた体は細長くしない。細い縦の筒は、正面から見ると柱になるので、太く短い筒にする)
		if (item.kind == SdfKind::Capsule)
			body = make(SdfKind::Capsule, Vec{.66f, .66f, .72f * std::min(stretch, 1.15f)} * heavy, kUp, 1);
		else if (item.kind == SdfKind::RoundBox)
			body = make(
			    SdfKind::RoundBox, Vec{.66f, .5f * squash + .1f, .72f * std::min(stretch, 1.15f)} * heavy, kUp, 1,
			    false, .25f);
		else
			body = make(SdfKind::Ellipsoid, Vec{.66f, .6f * squash, .75f * std::min(stretch, 1.15f)} * heavy, kUp, 1);
		break;
	}
	const float lift = L(FuseTrait::Bounce) > 0 ? ShapeLegLift : 0.f;
	const Vec be = SdfExtent(body);
	body.center = {0, be.y + lift, 0};
	parts.push_back(body);
	const float cy = body.center.y, bx = be.x, by = be.y, bz = be.z;
	float front = bz;
	// 付け所へ置く: anchor から dir の向きへ、部品の大きさの (1 - 2 x 重なり) だけ出す
	auto place = [&](SdfPart s, Vec anchor, Vec dir) {
		const Vec e = SdfExtent(s);
		s.center = anchor + Vec{dir.x * e.x, dir.y * e.y, dir.z * e.z} * (1 - 2 * in.overlap);
		parts.push_back(s);
		return parts.back();
	};
	// ---- 型ごとの決まった部品 ----
	// 大砲: 前に太く短い四角い砲口 (丸い先の細長い筒にはしない)
	// (貫通があれば砲口は付けない: ドリルの先が前の先になる。前に部品を 2 つ重ねると、前へ長く伸びた形になるため)
	if (archetype == ShapeArchetype::Cannon && !L(FuseTrait::Pierce)) {
		const auto& b = place(
		    make(
		        SdfKind::RoundBox, {std::max(.38f, bx * .6f), std::max(.34f, by * .5f), .28f}, kForward, 1, false,
		        .08f),
		    {0, cy + by * .1f, bz}, {0, 0, 1});
		parts.back().front = true;
		front = b.center.z + SdfExtent(b).z;
	}
	// 槍: 先は短く太い円すい (長く細い先にはしない)
	if (archetype == ShapeArchetype::Lance) {
		const float h = .3f * (1 + .2f * float(L(FuseTrait::Pierce) - 1));
		const auto& t =
		    place(part(SdfKind::Cone, {.42f, .1f, h}, kForward, own(FuseTrait::Pierce)), {0, cy, bz}, {0, 0, 1});
		parts.back().front = true;
		front = t.center.z + SdfExtent(t).z;
	}
	// どっしり: 左右に太いこぶし (体の横の下の方、少し前)
	// (どっしりのこぶしは大きく、体の横へはっきり出す。性質の少ない物でも、ただの塊に見えないように)
	if (archetype == ShapeArchetype::Brute)
		place(
		    part(SdfKind::Ellipsoid, Vec{.42f, .38f, .4f} * heavy, kForward, own(FuseTrait::Heavy), true),
		    {bx * 1.1f, cy - by * .3f, bz * .2f}, {1, 0, 0});
	// 大砲: 左右の下に台車の車輪 (横向きの平たい円盤)。性質の無い物だけでも、大砲の形が読めるように
	if (archetype == ShapeArchetype::Cannon)
		place(
		    part(SdfKind::RoundBox, {.1f, .42f, .42f}, kForward, 1, true, .36f),
		    {bx * 1.05f, .42f * in.partScale, -bz * .1f}, {1, 0, 0});
	if (archetype == ShapeArchetype::Glider) {
		const FuseTrait wingBy = L(FuseTrait::Homing)  ? FuseTrait::Homing
		                         : L(FuseTrait::Float) ? FuseTrait::Float
		                                               : FuseTrait::Return;
		const float s = 1 + .25f * float(std::max(0, L(wingBy) - 1));
		place(
		    part(SdfKind::RoundBox, {.6f * s, .09f, .32f}, TurnY(-.35f), own(wingBy), true),
		    {bx, cy + by * .1f, -bz * .1f}, {1, 0, 0});
		parts.back().motion = SdfMotion::Flap;
	}
	// ---- 性質の部品: 型で使った性質と重いを除き、強い順に CraftShapeTraitParts 個まで ----
	// (槍の先は貫通、滑空体の翼は翼にした性質で、もう付けてある)
	const FuseTrait wingTrait = L(FuseTrait::Homing)  ? FuseTrait::Homing
	                            : L(FuseTrait::Float) ? FuseTrait::Float
	                                                  : FuseTrait::Return;
	std::vector<FuseTrait> chosenTraits;
	for (int level = 3; level >= 1; --level)
		for (FuseTrait t : ShapeTraitOrder) {
			if (int(chosenTraits.size()) >= CraftShapeTraitParts)
				break;
			if (L(t) != level)
				continue;
			if (archetype == ShapeArchetype::Lance && t == FuseTrait::Pierce)
				continue;
			if (archetype == ShapeArchetype::Glider && t == wingTrait)
				continue;
			chosenTraits.push_back(t);
		}
	// 上の付け所は真ん中・後ろ・前の順に使う
	int topUsed = 0;
	auto topSlot = [&] {
		const float z = topUsed == 0 ? 0.f : topUsed == 1 ? -bz * .45f : bz * .4f;
		++topUsed;
		return Vec{0, cy + by, z};
	};
	for (FuseTrait t : chosenTraits) {
		const int o = own(t);
		const float s = 1 + .25f * float(L(t) - 1);
		switch (t) {
		case FuseTrait::Homing:
			place(
			    part(SdfKind::RoundBox, {.55f * s, .09f, .3f}, TurnY(-.35f), o, true), {bx, cy + by * .15f, -bz * .1f},
			    {1, 0, 0});
			parts.back().motion = SdfMotion::Flap;
			break;
		// 貫通: 太く短いドリルの先 (根もとは体の幅の 7 割)
		case FuseTrait::Pierce: {
			const auto& c = place(
			    part(SdfKind::Cone, {std::max(.3f, bx * .7f / in.partScale), .1f, .22f * s}, kForward, o),
			    {0, cy, front}, {0, 0, 1});
			parts.back().front = true;
			front = c.center.z + SdfExtent(c).z;
			break;
		}
		// 爆発: 爆弾の口金 (平たい円盤) と、後ろへ倒れた短い火花。まっすぐ上に立つ柱にはしない (先の丸い柱は形として良くないため)
		case FuseTrait::Explode: {
			const Vec at = topSlot();
			const auto& cap = place(
			    part(SdfKind::RoundBox, Vec{.3f, .08f, .3f} * s, kForward, o, false, .06f), at + Vec{0, 0, -bz * .2f},
			    {0, 1, 0});
			const Vec ce = SdfExtent(cap);
			place(
			    part(SdfKind::Cone, {.18f, .05f, .2f}, Facing({0, .6f, -1}), o),
			    cap.center + Vec{0, ce.y * .5f, -ce.z * .6f}, {0, .5f, -1});
			break;
		}
		case FuseTrait::Spin: {
			const Vec at = topSlot();
			place(part(SdfKind::Ellipsoid, {.15f, .15f, .15f}, kForward, o), at, {0, 1, 0});
			parts.back().motion = SdfMotion::Rotor;
			const Vec hub = parts.back().center;
			for (float a : {.785f, -.785f}) {
				place(part(SdfKind::RoundBox, {.75f * s, .06f, .13f}, TurnY(a), o), hub, {0, 0, 0});
				parts.back().motion = SdfMotion::Rotor;
			}
			break;
		}
		case FuseTrait::Split:
			place(
			    part(SdfKind::Ellipsoid, Vec{.24f, .24f, .24f} * s, kForward, o, true), {bx * .55f, cy + by * .8f, 0},
			    {.3f, .6f, 0});
			parts.back().motion = SdfMotion::Bob;
			if (L(t) >= 2) {
				place(
				    part(SdfKind::Ellipsoid, Vec{.22f, .22f, .22f}, kForward, o, true),
				    {bx * .75f, cy + by * .2f, -bz * .3f}, {.6f, .2f, 0});
				parts.back().motion = SdfMotion::Bob;
			}
			break;
		case FuseTrait::Bounce:
			place(
			    part(SdfKind::Capsule, {.16f, .16f, .3f + .08f * float(L(t) - 1)}, kUp, o, true), {bx * .5f, 0, 0},
			    {0, 1, 0});
			parts.back().motion = SdfMotion::Leg;
			break;
		// 熱い: 背中の左右に、外の後ろへなびく 2 つの炎 (真ん中に 1 本立てない)
		case FuseTrait::Burn:
			place(
			    part(SdfKind::Cone, {.22f * s, .05f, .24f * s}, Facing({.6f, .8f, -.8f}), o, true),
			    {bx * .45f, cy + by * .8f, -bz * .2f}, {.4f, .5f, -.3f});
			parts.back().motion = SdfMotion::Flicker;
			break;
		// 吸い寄せ: 体の前の左右に、外へ開いた角ばった 2 本の角 (先の丸い棒を前に並べない)
		case FuseTrait::Magnet:
			place(
			    part(SdfKind::RoundBox, {.1f, .14f, .24f * s}, TurnY(.45f), o, true, .03f),
			    {bx * .6f, cy - by * .1f, bz * .45f}, {.5f, 0, .5f});
			break;
		// 止める: 外へ開いた短い 2 本の角 (高く立てない)
		case FuseTrait::Stun:
			place(
			    part(SdfKind::Cone, {.13f, .04f, .15f * s}, Facing({.8f, 1, 0}, {0, 0, 1}), o, true),
			    {bx * .65f, cy + by * .75f, bz * .25f}, {.6f, .6f, 0});
			break;
		// ふわふわ: 背中に乗った平たい雲 (縦に長い玉にはしない)
		case FuseTrait::Float:
			place(
			    part(SdfKind::Ellipsoid, Vec{.42f, .26f, .36f} * s, kForward, o), topSlot() + Vec{0, 0, -bz * .15f},
			    {0, 1, 0});
			break;
		case FuseTrait::Return:
			place(
			    part(SdfKind::RoundBox, {.55f * s, .08f, .18f}, TurnY(.8f), o, true), {bx, cy + by * .25f, -bz * .45f},
			    {1, 0, 0});
			parts.back().motion = SdfMotion::Flap;
			break;
		// 速い: 左右の後ろに平たいひれ (後ろの真ん中に 1 つ突き出す物は付けない)
		case FuseTrait::Speed:
			place(
			    part(SdfKind::RoundBox, {.32f * s, .06f, .26f}, TurnY(.5f), o, true, .05f),
			    {bx * .8f, cy + by * .1f, -bz * .55f}, {1, 0, 0});
			break;
		// 連鎖: 体の左右の後ろに、体に沿って並んだ平たい輪 (鎖の環)
		case FuseTrait::Chain:
			place(
			    part(SdfKind::RoundBox, Vec{.08f, .2f, .2f} * s, kForward, o, true, .1f), {bx, cy, -bz * .35f},
			    {1, 0, 0});
			break;
		// 雪だるま: 体の前の下に、大きな丸い玉 (転がして積み木をくっつける玉)
		case FuseTrait::Snowball:
			place(
			    part(SdfKind::Ellipsoid, Vec{.34f, .34f, .34f} * s, kForward, o), {0, cy - by * .45f, bz * .95f},
			    {0, 0, 1});
			break;
		// 勢い: 背中の左右の後ろに、後ろへ吹き出す 2 つの炎 (速く撃つほど勢いよく見える)
		case FuseTrait::Momentum:
			place(
			    part(SdfKind::Cone, {.14f * s, .04f, .26f * s}, Facing({.3f, .2f, -1}), o, true),
			    {bx * .4f, cy + by * .2f, -bz * .8f}, {.3f, .2f, -1});
			parts.back().motion = SdfMotion::Flicker;
			break;
		case FuseTrait::Weaken:

			place(
			    part(SdfKind::RoundBox, Vec{.16f, .14f, .24f} * s, kForward, o, true, .03f), {bx, cy - by * .1f, 0},
			    {1, 0, 0});
			break;
		default:
			break;
		}
	}
	// 形の決まり (形として良くない並びを作らないため。tests/WeaponShapeMetricsTests.cpp で全部の組み合わせを確かめる):
	//  1. 真ん中の線上の部品 (左右の組でない) は、体の前後と左右の外へ出さない (出てよいのは太く短い前の先と、低く平たい水たまりだけ)
	//  2. 左右の組の丸い部品 (だ円体・カプセル) は、体の前後の端ではなく真ん中寄り (前後 ShapePairReach x 体の長さの半分まで) に置く
	for (size_t i = 1; i < parts.size(); ++i) {
		auto& s = parts[i];
		const Vec e = SdfExtent(s);
		if (!s.mirror && !s.front && !s.flat) {
			s.center.z = e.z >= bz ? 0.f : std::clamp(s.center.z, -bz + e.z, bz - e.z);
			s.center.x = e.x >= bx ? 0.f : std::clamp(s.center.x, -bx + e.x, bx - e.x);
		}
		if (s.mirror && (s.kind == SdfKind::Ellipsoid || s.kind == SdfKind::Capsule))
			s.center.z = std::clamp(s.center.z, -bz * ShapePairReach, bz * ShapePairReach);
	}
	//  3. 前の先 (ドリル・砲口) が体の前から出る長さは、体の半分の大きさの ShapeFrontReach 倍まで (長く伸びた前の部分を作らない)
	{
		float tip = bz;
		for (const auto& s : parts)
			if (s.front)
				tip = std::max(tip, s.center.z + SdfExtent(s).z);
		const float over = tip - (bz + ShapeFrontReach * std::max(bx, bz));
		if (over > 0)
			for (auto& s : parts)
				if (s.front)
					s.center.z -= over;
	}
	//  4. 上への突き出しの上限: 体の上から体の高さの半分 (半分の大きさ by の 1 倍) まで。それより高い部品は体の方へ沈める
	// (細い部品が上に長く立つと、柱のような形になる。形として良くないので作らない。WeaponShapeMetrics の「柱」の判定でも確かめる)
	const float top = cy + by * (1 + ShapeTopReach);
	for (size_t i = 1; i < parts.size(); ++i) {
		auto& s = parts[i];
		const float h = SdfExtent(s).y;
		if (s.center.y + h > top)
			s.center.y = std::max(top - h, cy);
	}
	// 動く部品の支点 (右側の部品の座標。左は鏡に映して使う): 翼は体の横の付け根・羽根は真ん中の軸 (上下)・足は床・炎と分身の玉は部品の真ん中
	for (size_t i = 1; i < parts.size(); ++i) {
		auto& s = parts[i];
		switch (s.motion) {
		case SdfMotion::Flap:
			s.pivot = {bx * .9f, s.center.y, s.center.z};
			break;
		case SdfMotion::Rotor:
			s.pivot = {0, s.center.y, s.center.z};
			break;
		case SdfMotion::Leg:
			s.pivot = {s.center.x, 0, s.center.z};
			break;
		default:
			s.pivot = s.center;
			break;
		}
	}
	return parts;
}

} // namespace Game::Chrono

namespace Game::Chrono {

const char* SlimeFormName(SlimeForm f) {
	static constexpr const char* names[] = {
	    "スタンダード",     "トゲスライム",       "ウィングスライム", "アーマースライム", "スライムスライダー",
	    "タワースライム",   "クラッシュスライム", "スピアスライム",   "リングスライム",   "キューブスライム",
	    "ネコスライム",     "ドラゴンスライム",   "クラゲスライム",   "ハンマースライム", "モンスタースライム",
	    "分裂スライム",     "飛行機スライム",     "消防車スライム",   "ロケットスライム", "ロボットスライム",
	    "雪だるまスライム", "海賊船スライム",     "新幹線スライム",   "魔法使いスライム"};
	return names[std::min(int(f), int(SlimeForm::Count) - 1)];
}

SlimeForm ChooseSlimeForm(const FuseLevels& lv) {
	auto L = [&](FuseTrait t) { return lv[size_t(t)]; };
	// (性質ごとの型。同じレベルなら、この並びの前の物)
	struct Rule {
		FuseTrait trait;
		SlimeForm form;
	};
	static constexpr Rule rules[] = {{FuseTrait::Pierce, SlimeForm::Spike},   {FuseTrait::Float, SlimeForm::Wing},
	                                 {FuseTrait::Homing, SlimeForm::Wing},    {FuseTrait::Heavy, SlimeForm::Armor},
	                                 {FuseTrait::Speed, SlimeForm::Slider},   {FuseTrait::Momentum, SlimeForm::Slider},
	                                 {FuseTrait::Bounce, SlimeForm::Tower},   {FuseTrait::Explode, SlimeForm::Crash},
	                                 {FuseTrait::Return, SlimeForm::Ring},    {FuseTrait::Roll, SlimeForm::Ring},
	                                 {FuseTrait::Snowball, SlimeForm::Ring},  {FuseTrait::Chain, SlimeForm::Cube},
	                                 {FuseTrait::Magnet, SlimeForm::Jelly},   {FuseTrait::Stun, SlimeForm::Jelly},
	                                 {FuseTrait::Spin, SlimeForm::Hammer},    {FuseTrait::Burn, SlimeForm::Monster},
	                                 {FuseTrait::Weaken, SlimeForm::Monster}, {FuseTrait::Split, SlimeForm::Split}};
	int best = 0;
	SlimeForm form = SlimeForm::Standard;
	for (const auto& r : rules)
		if (L(r.trait) > best) {
			best = L(r.trait);
			form = r.form;
		}
	// 貫通と速いが両方あれば、とげではなく、前へ長く伸びた槍
	if ((form == SlimeForm::Spike || form == SlimeForm::Slider) && L(FuseTrait::Pierce) > 0 && L(FuseTrait::Speed) > 0)
		form = SlimeForm::Spear;
	return form;
}

int CraftKitOf(const std::string* ids, int filled, int& mask) {
	int best = -1, bestCount = 0, bestFirst = 0;
	mask = 0;
	for (int k = 0; k < int(std::size(CraftKits)); ++k) {
		int m = 0, first = filled;
		for (int i = 0; i < filled; ++i)
			for (int j = 0; j < 3; ++j)
				if (ids[i] == CraftKits[k].parts[size_t(j)]) {
					m |= 1 << j;
					first = std::min(first, i);
				}
		const int count = CraftKitCount(m);
		if (count > bestCount || (count > 0 && count == bestCount && first < bestFirst)) {
			best = k;
			bestCount = count;
			bestFirst = first;
			mask = m;
		}
	}
	return best;
}

std::vector<SdfPart>
    DesignSlimeForm(SlimeForm form, float minHalf, Vec* eyeOut, int kit, std::vector<SlimeSocket>* socketsOut) {
	using namespace ShapeGrammarDetail;
	std::vector<SdfPart> parts;
	auto add = [&](SdfKind kind, Vec center, Vec half, const std::array<Vec, 3>& axes, bool mirror = false,
	               float round = .1f) -> SdfPart& {
		SdfPart s;
		s.kind = kind;
		s.center = center;
		s.half = half;
		s.axes = axes;
		s.part = 1;
		s.mirror = mirror;
		s.round = round;
		SdfApplyFloor(s, minHalf);
		parts.push_back(s);
		return parts.back();
	};
	auto ball = [&](Vec c, Vec h, bool mirror = false) -> SdfPart& {
		return add(SdfKind::Ellipsoid, c, h, kForward, mirror);
	};
	// 2 点を結ぶ太さ r の棒
	auto limb = [&](Vec a, Vec b, float r, bool mirror = false) -> SdfPart& {
		return add(SdfKind::Capsule, (a + b) * .5f, {r, r, SdfLength(b - a) * .5f + r}, Facing(b - a), mirror);
	};
	// とがった円すい: 根もと from から dir へ、長さ 2 x half。先は太さの下限より細くてよい (とがって見えるように)
	auto horn = [&](Vec from, Vec dir, float half, float base, bool mirror = false) -> SdfPart& {
		dir = Norm(dir);
		auto& s = add(SdfKind::Cone, from + dir * half, {base, .03f, half}, Facing(dir), mirror, .02f);
		s.half.y = minHalf * .15f;
		return s;
	};
	// 材料の物を置く所 (SlimeSocket)。どの物でもの所は、置く順に並べる
	std::vector<SlimeSocket> sockets;
	auto sock = [&](Vec pos, Vec normal, float size = .42f, int piece = -1) -> SlimeSocket& {
		SlimeSocket s;
		s.pos = pos;
		s.normal = Norm(normal);
		s.along = std::abs(s.normal.z) > .8f ? Vec{0, 1, 0} : Vec{0, 0, 1};
		s.size = size;
		s.piece = piece;
		sockets.push_back(s);
		return sockets.back();
	};
	// (左の鏡の所: 右の所を左へ映して足す)
	auto mirrorSock = [&](const SlimeSocket& right) {
		SlimeSocket s = right;
		s.pos.x = -s.pos.x;
		s.normal.x = -s.normal.x;
		sockets.push_back(s);
	};
	// 組み立てキットの部品の所: 物のモデルの点 at (モデルの座標) を pos に、向き axes で置く
	auto kitSock = [&](int kitPart, Vec pos, float size, const std::array<Vec, 3>& axes, Vec at,
	                   int piece = -1) -> SlimeSocket& {
		auto& s = sock(pos, {0, 1, 0}, size, piece);
		s.kitPart = kitPart;
		s.fixed = true;
		s.axes = axes;
		s.at = at;
		return s;
	};
	// (左右の対の部品の左: 右の所を左へ映す。モデルは鏡にせず回して置く: 左右の成分を裏返した軸のうち、
	//  モデルが対称な向きの軸 flip を逆にすると回転になる (腕・足・大砲は前後 (z)、羽は厚み (y)))
	auto mirrorKit = [&](const SlimeSocket& right, int flip) {
		SlimeSocket s = right;
		s.pos.x = -s.pos.x;
		for (auto& a : s.axes)
			a.x = -a.x;
		s.axes[size_t(flip)] = s.axes[size_t(flip)] * -1.f;
		sockets.push_back(s);
	};
	// (キットのモデルの向き: モデルの前 (+x) を形の前 (+z) へ、上はそのまま)
	const std::array<Vec, 3> noseFront{Vec{0, 0, 1}, Vec{0, 1, 0}, Vec{-1, 0, 0}};
	// 平たい板 (翼・尾翼): 右 right・上 up の向きに置いた角の丸い箱
	auto board = [&](Vec c, Vec half, Vec right, Vec up, bool mirror = false) -> SdfPart& {
		right = Norm(right);
		up = Norm(up);
		return add(SdfKind::RoundBox, c, half, {right, up, Norm(Cross(right, up))}, mirror, .05f);
	};
	// 横向き (左右の軸) の円柱 (タイヤ・ホースの巻き): 円すい台の両はしを同じ太さに
	auto wheel = [&](Vec c, float r, float width, bool mirror) -> SdfPart& {
		auto& s = add(SdfKind::Cone, c, {r, r, width}, Facing({1, 0, 0}), mirror, .08f);
		s.half.y = r;
		return s;
	};
	// 体: 丸いスライムと、床に広がるすそ (平たいだ円体)
	Vec bh{1.f, .7f, .92f}, bc{0, .7f * .95f, 0};
	auto body = [&](Vec half, bool skirt = true) {
		bh = half;
		bc = {0, bh.y * .95f, 0};
		ball(bc, bh);
		if (skirt)
			ball({0, .24f, -.04f}, {bh.x * 1.1f, .24f, bh.z * 1.08f});
	};
	// 体の表面の点 (中心から d の向き)
	auto surface = [&](Vec d) {
		d = Norm(d);
		const float t =
		    1 / std::sqrt((d.x / bh.x) * (d.x / bh.x) + (d.y / bh.y) * (d.y / bh.y) + (d.z / bh.z) * (d.z / bh.z));
		return bc + d * t;
	};
	// 体の表面に、3 割ほど沈めて置く所
	auto onSurface = [&](Vec d, float size = .42f) -> SlimeSocket& {
		d = Norm(d);
		return sock(surface(d) - d * (size * .3f), d, size);
	};
	// ふつうの体の 3 つの所: 頭の上 (目より後ろ)・右の横・左の横 (手に持つように)
	auto bodySockets = [&] {
		onSurface({0, 1, -.45f});
		onSurface({1, .1f, .25f});
		onSurface({-1, .1f, .25f});
	};
	// 目の所 (体の中の、目の高さの点): ふつうは体の真ん中より、体の高さの 3 割上
	Vec eye{};
	bool eyeSet = false;
	auto setEye = [&](Vec e) {
		eye = e;
		eyeSet = true;
	};
	// こうもりの羽 (ウィングとドラゴン): 肩から外の上へ伸びる腕の骨、手首から開く 3 本の指の骨、骨のあいだのとても薄い膜。はばたく
	// (膜は太さの下限よりずっと薄い三角の帯の重なり。膜は指の先まで届かせず、指のあいだのふちを引っこめて、ぎざぎざのふちにする)
	auto batWing = [&](Vec shoulder, float size) {
		const size_t first = parts.size();
		const Vec out = Norm({1, .4f, .05f}), back{0, 0, -1};
		const float arm = 1.35f * size;
		const Vec wrist = shoulder + out * arm;
		const float boneR = minHalf * .55f;
		auto bone = [&](Vec from, Vec dir, float half) {
			auto& s = horn(from, dir, half, boneR, true);
			s.half.x = boneR;
			s.half.y = minHalf * .12f;
		};
		auto& a = limb(shoulder, wrist, boneR, true);
		a.half.x = a.half.y = boneR;
		bone(wrist, Vec{.15f, 1, .3f}, .3f * size);
		const Vec f1 = Norm({.7f, .65f, -.15f}), f2 = Norm({.8f, -.1f, -.6f}), f3 = Norm({.1f, -.35f, -1});
		const float l1 = 2.f * size, l2 = 1.9f * size, l3 = 1.6f * size;
		bone(wrist, f1, l1 * .5f);
		bone(wrist, f2, l2 * .5f);
		bone(wrist, f3, l3 * .5f);
		const float thin = minHalf * .26f;
		auto membrane = [&](Vec pa, Vec pb, Vec pc) {
			const Vec ab = pb - pa, ac = pc - pa;
			const Vec w = Norm(Cross(ab, ac));
			Vec v = Norm(Cross(w, Norm(ab)));
			const float height = ac.x * v.x + ac.y * v.y + ac.z * v.z;
			if (height < 0)
				v = v * -1.f;
			constexpr int strips = 5;
			for (int k = 0; k < strips; ++k) {
				const float t = (float(k) + .5f) / float(strips);
				const Vec e0 = pa + (pc - pa) * t, e1 = pb + (pc - pb) * t;
				auto& s =
				    add(SdfKind::RoundBox, (e0 + e1) * .5f,
				        {std::max(.05f, SdfLength(e1 - e0) * .5f), std::abs(height) * .5f / float(strips) + .04f, thin},
				        {Norm(e1 - e0), v, w}, true, .02f);
				s.axes[1] = Norm(Cross(s.axes[2], s.axes[0]));
				s.half.z = thin;
			}
		};
		const Vec t1 = wrist + f1 * (l1 * .85f), t2 = wrist + f2 * (l2 * .82f), t3 = wrist + f3 * (l3 * .8f);
		const Vec n12 = wrist + Norm(f1 + f2) * (l1 * .45f), n23 = wrist + Norm(f2 + f3) * (l2 * .45f);
		membrane(wrist, t1, n12);
		membrane(wrist, n12, t2);
		membrane(wrist, t2, n23);
		membrane(wrist, n23, t3);
		membrane(shoulder, wrist, t3);
		membrane(shoulder, t3, shoulder + back * (.75f * size) + Vec{0, -.15f * size, 0});
		for (size_t i = first; i < parts.size(); ++i)
			parts[i].motion = SdfMotion::Flap, parts[i].pivot = shoulder;
	};
	switch (form) {
	case SlimeForm::Standard:
		body({1.f, .7f, .92f});
		bodySockets();
		break;
	case SlimeForm::Spike: {
		// とげ: 背中の真ん中に大きな 3 本、上の左右・横・下の横にずらして 4 対
		body({.9f, .66f, .85f});
		// 武器の形に付けるとげ 1 本 (向き・長さ・太さ・左右対称か)
		struct Spike {
			Vec dir;
			float len, base;
			bool mirror;
		};
		static constexpr Spike spikes[] = {
		    {{0, 1, -.1f}, 1.f, .44f, false},        {{0, .65f, -.8f}, .8f, .4f, false},
		    {{0, .75f, .65f}, .7f, .38f, false},     {{.5f, .85f, .25f}, .75f, .38f, true},
		    {{.55f, .75f, -.55f}, .75f, .38f, true}, {{1, .35f, .1f}, .7f, .36f, true},
		    {{.75f, .25f, -.75f}, .6f, .34f, true},  {{.8f, .2f, .7f}, .55f, .34f, true}};
		// (物は大きなとげの先の近くに刺さる: 真ん中の上・後ろ・右の上)
		int n = 0;
		for (const auto& s : spikes) {
			const Vec d = Norm(s.dir);
			const Vec from = surface(d) - d * (s.len * .2f);
			horn(from, d, s.len, s.base, s.mirror);
			if (n == 0 || n == 1 || n == 3)
				sock(from + d * (s.len * 1.3f), d, .36f);
			++n;
		}
		break;
	}
	case SlimeForm::Wing:
		body({.95f, .72f, .88f});
		{
			// (物は左右の羽の膜に乗って、いっしょにはばたく。3 つ目は頭の上)
			const size_t wing = parts.size();
			const Vec shoulder{bh.x * .7f, bc.y + bh.y * .3f, -.05f};
			batWing(shoulder, 1);
			const Vec wrist = shoulder + Norm({1, .4f, .05f}) * 1.35f;
			mirrorSock(sock(wrist + Norm({.8f, -.1f, -.6f}) * .7f, {-.4f, 1, 0}, .4f, int(wing)));
		}
		// とがった耳 (頭の上の左右。はばたかない)
		horn(surface(Norm({.45f, .85f, .3f})), Norm({.35f, 1, .15f}), .38f, .3f, true);
		onSurface({0, 1, -.45f});
		break;
	case SlimeForm::Armor: {
		// 硬い板: 体の表面に、面を外へ向けた平たい箱を並べる (体を小さくし、外側を板の平たい面で作る)
		bh = {.95f, .74f, .95f};
		bc = {0, bh.y * .95f, 0};
		ball(bc, bh * .78f);
		ball({0, .24f, -.04f}, {bh.x * 1.1f, .24f, bh.z * 1.08f});
		auto plate = [&](Vec d, float size) {
			d = Norm(d);
			add(SdfKind::RoundBox, surface(d) - d * .12f, {size, size, .16f}, Facing(d), false, .01f);
		};
		plate({0, 1, 0}, .55f);
		for (int i = 0; i < 5; ++i) {
			const float az = (float(i) + .5f) * 6.2831853f / 5;
			plate({std::sin(az), .9f, std::cos(az)}, .55f);
		}
		for (int i = 0; i < 6; ++i) {
			const float az = float(i) * 6.2831853f / 6;
			plate({std::sin(az), .12f, std::cos(az)}, .55f);
		}
		// (物は板の紋章: 前・上・右の板の面に)
		for (const Vec d : {Vec{0, .12f, 1}, Vec{0, 1, 0}, Vec{.87f, .12f, .5f}}) {
			const Vec n = Norm(d);
			sock(surface(n) + n * .08f, n, .4f);
		}
		break;
	}
	case SlimeForm::Slider: {
		// 低く広がる高速形 (極端に): 床に張りつくほど平たく、前後にとても長いしずく形。前は細く長いくさび、
		// 後ろの左右から大きな三日月のひれが後ろ上へ反り上がり、後ろには置いていかれたしずくが並ぶ (速さの跡)
		bh = {1.25f, .28f, 1.15f};
		bc = {0, .28f, .15f};
		ball(bc, bh);
		ball({0, .14f, .2f}, {1.3f, .14f, 1.45f});
		// 前のくさび (低く細く、前へ長く)
		ball({0, .17f, 1.45f}, {.62f, .16f, .95f});
		ball({0, .12f, 2.25f}, {.3f, .11f, .5f});
		// 後ろへ細くなる尾
		ball({0, .22f, -1.15f}, {.6f, .2f, .85f});
		// 三日月のひれ: 薄い板を 6 枚、外へ広げながら後ろ上へ反らせてつなぐ
		{
			const float thin = minHalf * .32f;
			Vec at{bh.x * .45f, .3f, -.45f};
			Vec dir = Norm({.75f, .05f, -1});
			for (int k = 0; k < 5; ++k) {
				const float len = .45f - .04f * float(k), width = .6f - .08f * float(k);
				auto& s = add(SdfKind::RoundBox, at + dir * len, {width, thin, len}, Facing(dir), true, .03f);
				s.half.y = thin;
				at = at + dir * (len * 1.75f);
				dir = Norm(dir + Vec{-.12f, .14f, -.05f});
			}
		}
		// 速さの跡のしずく (体から離れて、後ろへ小さくなりながら並ぶ)
		ball({0, .2f, -2.45f}, {.24f, .2f, .26f});
		ball({.15f, .16f, -3.f}, {.18f, .16f, .2f});
		ball({-.1f, .13f, -3.45f}, {.14f, .13f, .15f});
		setEye({0, .42f, .35f});
		// (物は背中に乗り、前のくさびの先 (飾り)、後ろの尾に)
		sock({0, bc.y + bh.y * .8f, -.35f}, {0, 1, 0}, .42f);
		sock({0, .18f, 2.35f}, {0, .25f, 1}, .3f);
		sock({0, .32f, -1.25f}, {0, 1, 0}, .34f);
		break;
	}
	case SlimeForm::Tower:
		// 巨大な柱: すその広い土台から、細くなりながら高く伸びる (体の高さの 4 倍)
		bh = {.85f, 1.25f, .85f};
		bc = {0, 1.25f, 0};
		ball(bc, bh);
		ball({0, .3f, 0}, {1.2f, .3f, 1.2f});
		ball({0, 2.45f, 0}, {.58f, .7f, .58f});
		ball({0, 3.15f, 0}, {.38f, .45f, .38f});
		setEye({0, 1.55f, 0});
		// (物は柱の中に、下から上へ小さくなりながら積む)
		sock({0, .95f, 0}, {0, 0, 1}, .5f);
		sock({0, 2.4f, 0}, {0, 0, 1}, .4f);
		sock({0, 3.2f, 0}, {0, 0, 1}, .3f);
		break;
	case SlimeForm::Crash:
		// 圧を込めた形: 大きく丸い体の左右に、こぶしのような大きな玉
		body({.95f, .9f, .9f});
		ball({1.5f, .62f, .2f}, {.66f, .62f, .62f}, true);
		ball({1.05f, .7f, .1f}, {.36f, .32f, .32f}, true);
		// (物は左右のこぶしににぎる。3 つ目は頭の上)
		mirrorSock(sock({1.62f, .62f, .25f}, {1, 0, .2f}, .45f));
		onSurface({0, 1, -.45f});
		break;
	case SlimeForm::Spear: {
		// 槍 (1 つの特徴だけ): 体そのものが、後ろの太い玉から前へ細くなる 1 本の長い槍になる。
		// (槍の軸は根もとの太さより高く置く。低いと床で下半分が切れて、平たいかたまりに見える。先は少し上へ向ける)
		bh = {.95f, .95f, .95f};
		bc = {0, 1.f, -.3f};
		ball(bc, bh);
		const Vec dir = Norm({0, .1f, 1});
		horn(bc + dir * .1f, dir, 2.2f, .92f).half.y = minHalf * .35f;
		// 床に触れる所に小さなすそ (スライムが槍を支えている)
		ball({0, .2f, -.3f}, {.75f, .2f, .75f});
		setEye(bc + Vec{0, .3f, 0});
		// (物は槍の先の近くと真ん中に刺さる。3 つ目は体の上)
		sock(bc + dir * 3.3f, dir, .4f);
		sock(bc + dir * 2.1f, dir, .5f);
		onSurface({0, 1, -.3f});
		break;
	}
	case SlimeForm::Ring: {
		// 輪: 立てた太い輪 (前から見ると穴が見える)。下にすそ
		const float R = 1.05f, tube = .4f;
		const Vec c{0, R + tube, 0};
		bh = {R + tube, R + tube, tube};
		bc = c;
		constexpr int segments = 16;
		for (int i = 0; i < segments; ++i) {
			const float a = float(i) * 6.2831853f / float(segments);
			const Vec p = c + Vec{std::sin(a) * R, std::cos(a) * R, 0};
			const Vec t{std::cos(a), -std::sin(a), 0};
			add(SdfKind::Ellipsoid, p, {tube, tube, R * 6.2831853f / float(segments) * .8f}, Facing(t));
		}
		ball({0, .18f, 0}, {.7f, .18f, .55f});
		// (目は輪の上の太い所)
		setEye({0, c.y + R * .8f, 0});
		// (物は輪の中に、上と左右の上に)
		for (const float a : {0.f, 1.15f, -1.15f})
			sock(c + Vec{std::sin(a) * R, std::cos(a) * R, 0}, {0, 0, 1}, .38f);
		break;
	}
	case SlimeForm::Cube:
		// 立方体: 角の少しだけ丸い大きな箱。下に薄いすそ
		bh = {.95f, .95f, .95f};
		bc = {0, .95f, 0};
		add(SdfKind::RoundBox, bc, bh, kForward, false, .06f);
		add(SdfKind::RoundBox, {0, .1f, 0}, {1.08f, .1f, 1.08f}, kForward, false, .05f);
		// (物は前・上・右の面の紋章)
		sock({0, bc.y, bh.z - .05f}, {0, 0, 1}, .45f);
		sock({0, bc.y + bh.y - .05f, 0}, {0, 1, 0}, .45f);
		sock({bh.x - .05f, bc.y, 0}, {1, 0, 0}, .45f);
		break;
	case SlimeForm::Cat:
		// ネコ: 丸い体に、大きな三角の耳 (kit 1: ネコ耳カチューシャ)・首輪と前の鈴 (kit 2)・後ろから立って先の丸まるしっぽ (kit 4)。
		// (組み立てキットでないネコは全部付く)
		body({1.f, .72f, .92f});
		if (kit & 1) {
			horn(surface(Norm({.5f, .8f, .1f})) - Vec{0, .1f, 0}, {.35f, 1, .05f}, .5f, .44f, true);
			kitSock(0, {0, bc.y + bh.y * .55f, .05f}, .95f, noseFront, {0, 4.f, 0});
		}
		if (kit & 2) {
			const float y = bc.y - .05f;
			constexpr int segments = 16;
			for (int i = 0; i < segments; ++i) {
				const float a = float(i) * 6.2831853f / float(segments);
				const Vec p{std::sin(a) * (bh.x + .02f), y, std::cos(a) * (bh.z + .02f)};
				add(SdfKind::Ellipsoid, p, {.12f, .12f, (bh.x + .02f) * 6.2831853f / float(segments) * .8f},
				    Facing({std::cos(a), 0, -std::sin(a)}));
			}
			ball({0, y - .2f, bh.z + .12f}, {.24f, .24f, .24f});
			kitSock(1, {0, y, 0}, 1.29f, noseFront, {1.35f, .7f, 0});
		}
		if (kit & 4) {
			const Vec pts[] = {
			    {0, .45f, -.8f}, {0, .8f, -1.35f}, {0, 1.5f, -1.55f}, {0, 2.05f, -1.3f}, {0, 2.2f, -.95f}};
			for (size_t i = 0; i + 1 < std::size(pts); ++i)
				limb(pts[i], pts[i + 1], .17f);
			kitSock(2, {0, 1.35f, -1.4f}, .9f, noseFront, {0, 5.4f, 0});
		}
		// (物は耳のあいだ・前足で抱える所・後ろ)
		onSurface({0, 1, -.2f});
		onSurface({0, -.25f, 1});
		onSurface({0, .2f, -1});
		break;
	case SlimeForm::Dragon: {
		// ドラゴン (正面の影絵と横の立体の両方で読めるように、極端に):
		// 前後に長い大きな胴、前へ持ち上げた首と頭 (鼻先つき)、頭から上へ高く立って後ろへ反る 2 本の太い角、
		// 胴の背中から左右に大きく広げて外ほど後ろへ反る丸い羽 (上のふちに丸いでこぼこ)、
		// 胴の後ろから後ろへ伸びるばねのようならせんのしっぽ。羽は肩ではばたく。
		// (羽と頭のあいだ、角と羽のあいだはすき間を空ける。頭は前、羽は後ろへずらして、前から見ても重ならない)
		bh = {1.05f, 1.f, 1.5f};
		bc = {0, 1.15f, -.4f};
		ball(bc, bh);
		// 胸: 胴の前の上のふくらみ (首を受ける)
		ball({0, 1.55f, .6f}, {.8f, .85f, .7f});
		const Vec head{0, 3.3f, 1.1f};
		limb({0, 2.f, .6f}, head + Vec{0, -.2f, -.1f}, .45f);
		ball(head, {.7f, .62f, .78f});
		// 鼻先: 頭の前へ突き出す (横から見て頭の向きが分かる)
		ball(head + Vec{0, -.15f, .7f}, {.45f, .34f, .45f});
		// 角: 頭のてっぺんの左右から、外へ開いて上へ高く、後ろへ反らせる (太く、先は丸く)
		if (kit & 1) {
			const Vec from = head + Vec{.38f, .32f, -.15f}, dir = Norm({.35f, 1, -.5f});
			horn(from, dir, .9f, .48f, true).half.y = minHalf * .55f;
			// 角のモデル: 上 (モデルの y) を角の向きへ、反る向き (モデルの -x) を後ろへ
			const Vec x = Norm(Vec{0, 0, 1} - dir * dir.z);
			mirrorKit(kitSock(0, from + dir * .7f, .75f, {x, dir, Cross(x, dir)}, {-.6f, 4.2f, 0}), 2);
		}
		// 羽: 胴の背中の肩から外へ。外ほど後ろへ反る (上から見ると V の字)。前のふちに太い骨、膜も厚く
		// (肩を軸に、正面に対して斜めにはばたく: 上へ上がるときは後ろへ、下りるときは前へ。
		//  軸は頭より外なので、羽が上がっても頭と角は隠れない)
		if (kit & 2) {
			const size_t first = parts.size();
			auto wz = [](float x) { return -.4f - .45f * (x - 1.4f); };
			const float t = .42f;
			limb({.7f, 2.f, -.3f}, {2.1f, 2.25f, wz(2.1f)}, .34f, true);
			limb({2.1f, 2.25f, wz(2.1f)}, {4.4f, 3.f, wz(4.4f)}, .28f, true);
			for (const float x : {2.45f, 3.2f, 3.95f})
				ball({x, 2.05f, wz(x)}, {.72f, .95f, t}, true);
			ball({2.75f, 1.3f, wz(2.75f)}, {.7f, .45f, t}, true);
			ball({2.5f, 2.85f, wz(2.5f)}, {.32f, .32f, t}, true);
			ball({3.3f, 3.1f, wz(3.3f)}, {.36f, .34f, t}, true);
			ball({4.1f, 2.75f, wz(4.1f)}, {.32f, .32f, t}, true);
			ball({4.4f, 1.75f, wz(4.4f)}, {.32f, .32f, t}, true);
			for (size_t i = first; i < parts.size(); ++i)
				parts[i].motion = SdfMotion::Stroke, parts[i].pivot = {.7f, 2.f, -.3f};
			// 翼のモデル: 外 (モデルの +z) を羽の先へ、前 (+x) を前へ、厚み (y) を上へ。はばたきといっしょに動く
			const Vec out = Norm(Vec{3.7f, 1.f, wz(4.4f) + .3f}), x = Norm(Vec{0, 0, 1} - out * out.z);
			mirrorKit(
			    kitSock(
			        1, Vec{.7f, 2.f, -.3f} + out * 1.9f, 1.9f, {x, Cross(out, x), out}, {-2.f, .6f, 7.2f}, int(first)),
			    1);
		}
		// しっぽ: 胴の後ろから出て、後ろへ伸びるばね (ばねのおもちゃのような、つる巻きのらせん)。
		// 巻きと巻きのあいだはしっかり空ける (横から見ると向こう側の線が巻きのあいだに入るので、ピッチは管の太さの 4 倍ほど。
		// 狭いと液体の表面で 1 本の筒につながる)
		sock({0, bc.y + bh.y * .85f, -.75f}, {0, 1, 0}, .5f);
		sock(head + Vec{0, -.2f, 1.15f}, {0, 0, 1}, .4f);
		if (kit & 4) {
			const Vec start{0, 1.25f, -2.25f}, axis = Norm(Vec{0, .12f, -1}), up = Norm(Vec{0, 1, .12f}), side{1, 0, 0};
			const float radius = .8f, pitch = 2.3f, turns = 1.5f;
			Vec prev{0, .95f, -1.6f};
			constexpr int perTurn = 14;
			const int steps = int(turns * perTurn);
			for (int k = 0; k <= steps; ++k) {
				const float u = float(k) / float(steps), a = u * turns * 6.2831853f;
				const Vec p =
				    start + axis * (pitch * turns * u) + side * (radius * std::sin(a)) - up * (radius * std::cos(a));
				limb(prev, p, .27f - .07f * u);
				prev = p;
			}
			// (物は背中に乗り、口にくわえ、しっぽの先に)
			sock(prev, axis, .42f);
			// しっぽのモデル: 根もと (モデルの前) を胴の後ろへ、先を後ろへ
			kitSock(2, {0, 1.3f, -3.6f}, 2.f, noseFront, {-6.f, 2.f, 0});
		}
		setEye(head + Vec{0, .08f, .15f});
		break;
	}
	case SlimeForm::Jelly: {
		// クラゲ: 持ち上げたかさと、下へ垂れて外へ巻く 6 本の足
		// (かさは高く持ち上げ、足は細く長く、床で外へ大きく巻く。足のあいだが空くように)
		bh = {1.1f, .68f, 1.1f};
		bc = {0, 2.5f, 0};
		ball(bc, bh);
		ball({0, 2.f, 0}, {1.15f, .2f, 1.15f});
		const float r = minHalf * .62f;
		// (物はかさの下に抱え、右と左の足にからめる)
		sock({0, 1.5f, 0}, {0, 0, 1}, .45f);
		for (int i = 0; i < 6; ++i) {
			const float a = (float(i) + .5f) * 6.2831853f / 6;
			const Vec d{std::sin(a), 0, std::cos(a)}, side{d.z, 0, -d.x};
			const Vec p0 = d * .75f + Vec{0, 2.f, 0}, p1 = d * 1.25f + Vec{0, 1.3f, 0} + side * .2f,
			          p2 = d * 1.1f + Vec{0, .55f, 0} - side * .15f, p3 = d * 1.75f + Vec{0, .2f, 0},
			          p4 = d * 2.1f + Vec{0, .55f, 0} + side * .2f;
			for (auto [from, to] : {std::pair{p0, p1}, {p1, p2}, {p2, p3}, {p3, p4}}) {
				auto& s = limb(from, to, r);
				s.half.x = s.half.y = r;
			}
			if (i == 1 || i == 4)
				sock(p1, d, .34f);
		}
		break;
	}
	case SlimeForm::Hammer: {
		// ハンマー: 丸い体の右から上へ伸びる柄と、大きな四角い頭。下に小さな足
		body({.85f, .8f, .8f}, false);
		ball({.5f, .2f, .15f}, {.34f, .2f, .4f}, true);
		// (柄と頭は、撃つたびに握り (grip) を支点に前へ振り下ろす)
		const Vec grip{.75f, 1.05f, 0}, top{1.4f, 2.05f, 0};
		auto& arm = limb(grip, top, .2f);
		arm.motion = SdfMotion::Swing;
		arm.pivot = grip;
		auto& head = add(SdfKind::RoundBox, top + Vec{.05f, .15f, 0}, {.5f, .45f, .7f}, kForward, false, .08f);
		head.motion = SdfMotion::Swing;
		head.pivot = grip;
		// (物はハンマーの頭の前と後ろの面に付いて、いっしょに振り下ろされる。3 つ目は体の上)
		const int headPiece = int(parts.size()) - 1;
		sock(top + Vec{.05f, .15f, .72f}, {0, 0, 1}, .42f, headPiece);
		sock(top + Vec{.05f, .15f, -.72f}, {0, 0, -1}, .42f, headPiece);
		onSurface({-.3f, 1, -.3f});
		break;
	}
	case SlimeForm::Monster: {
		// 怪物: 体ぜんぶが大きな口。下あご (体) と、後ろの支点でかんで開いては閉じる上あご (頭)。
		// 前のふちには、斜め前へ大きく突き出す歯の列 (上は下向き、下は上向き)。上あごに左右の角と背中のとげ。
		// 目は無く、口の中は暗い (WeaponShapeGrid::mouth。口のあいだの点を setEye で渡す)
		// (口はいつも少し開いている: 閉じると、あいだが液体の表面で埋まって口に見えない。
		//  上あごは下あごに後ろだけで重ね、前は初めからすき間を空ける)
		body({1.1f, .55f, 1.f});
		// 下の歯: 下あごの前のふち (上の面) から、上と前へ斜めに
		// (少なく大きく、前へ大きく突き出す: 小さいと液体の表面で口のふちに溶ける)
		for (int i = 0; i < 3; ++i) {
			const float ang = (float(i) - 1) * .5f;
			const Vec rim{.9f * std::sin(ang), bc.y + .3f, .8f * std::cos(ang)};
			horn(rim, {.4f * std::sin(ang), .75f, 1}, .52f, .34f);
		}
		// 上あご: 後ろの支点のまわりにかむ (前を上へ開く)。歯・角・とげもいっしょに動く
		const size_t upper = parts.size();
		const Vec cap{0, bc.y + .95f, -.15f}, hinge{0, bc.y + .55f, -1.f};
		ball(cap, {1.05f, .58f, .92f});
		// 上の歯: 上あごの前のふち (下の面) から、下と前へ斜めに
		for (int i = 0; i < 4; ++i) {
			const float ang = (float(i) - 1.5f) * .45f;
			const Vec rim{.88f * std::sin(ang), cap.y - .28f, cap.z + .82f * std::cos(ang)};
			horn(rim, {.4f * std::sin(ang), -.75f, 1}, .56f, .36f);
		}
		horn(cap + Vec{.6f, .38f, -.1f}, {.6f, 1, -.15f}, .55f, .36f, true);
		horn(cap + Vec{0, .5f, -.45f}, {0, .7f, -.7f}, .45f, .32f);
		horn(cap + Vec{.75f, .2f, -.5f}, {.85f, .4f, -.4f}, .38f, .28f, true);
		for (size_t i = upper; i < parts.size(); ++i)
			parts[i].motion = SdfMotion::Chomp, parts[i].pivot = hinge;
		// 口の中の暗いかたまりの所: 上下の歯の根もとのあいだ (口の線) の、少し奥
		setEye({0, bc.y + .52f, .5f});
		// (物は口にくわえてかまれる・上あごの上に乗る・上あごの右に。上あごの物はいっしょにかむ)
		sock({0, bc.y + .6f, .7f}, {0, 0, 1}, .42f);
		sock(cap + Vec{0, .55f, .3f}, {0, 1, 0}, .36f, int(upper));
		sock(cap + Vec{.98f, .05f, .05f}, {1, 0, 0}, .34f, int(upper));
		break;
	}
	case SlimeForm::Plane: {
		// 飛行機 (組み立てキット): 胴体 (kit 4)・翼 (1)・プロペラ (2)。そろえた部品だけ付く。
		// 胴体が無ければ、丸いスライムに翼やプロペラが付く。胴体は前後に長い筒で、後ろへ細く上がって縦と左右の尾翼、
		// 前の上に操縦席のふくらみ (目の所)。空に浮かぶ (床から離す)
		// (翼・尾翼・羽根は太さの下限の板になる。玉に見えないよう、幅 (前後) を厚みの 2 倍以上に)
		// 吸収した部品の物は、その部品の所に置く: 胴体のモデルは胴の中、翼のモデルは翼の中、プロペラのモデルは前で羽根といっしょに回る
		const bool hull = (kit & 4) != 0, wings = (kit & 1) != 0, prop = (kit & 2) != 0;
		float cy, front, sideX;
		// (胴体があるときの大きさは、太さの下限 (半分) が設計の 0.5 くらいになる量 (CraftKitVolume) に合わせる)
		if (hull) {
			bh = {.75f, .75f, 2.4f};
			bc = {0, 2.4f, .3f};
			ball(bc, bh);
			ball({0, 2.6f, -2.4f}, {.45f, .5f, 1.3f});
			board({0, 3.6f, -3.3f}, {.05f, .75f, .6f}, {1, 0, 0}, {0, 1, -.45f});
			board({1.1f, 2.75f, -3.45f}, {.7f, .05f, .45f}, {1, .06f, 0}, {-.06f, 1, 0}, true);
			ball({0, 3.f, 1.2f}, {.5f, .42f, .75f});
			setEye({0, 2.9f, 1.55f});
			cy = bc.y;
			front = bc.z + bh.z;
			sideX = .55f;
			kitSock(2, {0, cy, -.3f}, 2.5f, noseFront, {0, 2.3f, 0});
			// (ほかの物は胴の上 (操縦席の後ろ) に乗る)
			sock({0, bc.y + bh.y + .05f, -.6f}, {0, 1, 0}, .55f);
		} else {
			body({.95f, .72f, .9f});
			cy = bc.y + .15f;
			front = bc.z + bh.z;
			sideX = bh.x * .75f;
			onSurface({0, 1, -.45f});
		}
		if (wings) {
			// 主翼: 胴の横から外へまっすぐ、少し上へ反らせる。先ほど細く、少し後ろへ
			const Vec r = Norm({1, .1f, 0}), u = Norm({-.1f, 1, 0});
			const Vec root{sideX, cy - (hull ? .2f : 0), hull ? .45f : 0};
			if (hull) {
				board(root + r * .9f, {.9f, .05f, .95f}, r, u, true);
				board(root + r * 2.5f + Vec{0, 0, -.15f}, {.7f, .05f, .7f}, r, u, true);
				kitSock(0, {0, root.y, root.z}, 2.9f, noseFront, {0, .45f, 0});
				mirrorSock(sock(root + r * 2.6f + Vec{0, .1f, -.1f}, u, .45f));
			} else {
				board(root + r * .75f, {.8f, .05f, .55f}, r, u, true);
				board(root + r * 1.9f + Vec{0, 0, -.1f}, {.45f, .05f, .42f}, r, u, true);
				kitSock(0, {0, root.y, root.z}, 2.f, noseFront, {0, .45f, 0});
			}
		}
		if (prop) {
			// プロペラ: 前のとがった鼻と、3 枚の羽根 (前後の軸のまわりに回る)。胴体が無いときは小さめ
			const size_t first = parts.size();
			const Vec hub{0, cy, front + .05f};
			const float spin = hull ? 1.4f : .7f;
			ball(hub + Vec{0, 0, .15f}, Vec{.4f, .4f, .45f} * spin);
			for (int i = 0; i < 3; ++i) {
				const float a = float(i) * 6.2831853f / 3;
				const Vec d{std::sin(a), std::cos(a), 0};
				add(SdfKind::RoundBox, hub + d * (.85f * spin) + Vec{0, 0, .2f}, Vec{.24f * spin, .6f * spin, .05f},
				    {Vec{std::cos(a), -std::sin(a), 0}, d, Vec{0, 0, 1}}, false, .04f);
			}
			for (size_t i = first; i < parts.size(); ++i)
				parts[i].motion = SdfMotion::Prop, parts[i].pivot = hub;
			// プロペラのモデル: 軸 (モデルの上) を前へ、3 枚の羽根をスライムの羽根の向きにそろえる
			const float t = 1.5707963f + .4f;
			kitSock(
			    1, hub + Vec{0, 0, .2f}, 1.05f * spin,
			    {Vec{std::cos(t), std::sin(t), 0}, Vec{0, 0, 1}, Vec{std::sin(t), -std::cos(t), 0}}, {0, 1.35f, 0},
			    int(first));
		}
		break;
	}
	case SlimeForm::FireTruck: {
		// 消防車 (組み立てキット): 車体 (kit 2)・タイヤ (1)・ホース (4)。そろえた部品だけ付く。
		// 車体は運転席が前に乗った箱形 (キャブオーバー): 後ろの長い荷台の箱と、前の一段高い運転席の箱 (前の面はまっすぐ、
		// 上の角だけ丸い。目は運転席の窓)。タイヤは左右に前後 2 つずつ、車体の下に半分隠れる。
		// ホースは荷台の横の巻き取りの輪。車体が無ければ、丸いスライムがタイヤに乗り、ホースは体のまわりに巻く。
		// 吸収した部品の物は、その部品の所に置く: 車体のモデルは車体の中、タイヤのモデルはタイヤの所で転がり、
		// ホースのモデルは荷台の横の巻き取りの輪に (左右)
		const bool hull = (kit & 2) != 0, tires = (kit & 1) != 0, hose = (kit & 4) != 0;
		// (車体があるときの大きさは、太さの下限 (半分) が設計の 0.5 くらいになる量 (CraftKitVolume) に合わせる)
		const float bottom = !tires ? .12f : hull ? .45f : .6f;
		if (hull) {
			bh = {.95f, .8f, 1.65f};
			bc = {0, bottom + bh.y, -.75f};
			add(SdfKind::RoundBox, bc, bh, kForward, false, .15f);
			const Vec cab{0, bottom + .95f, 1.55f};
			add(SdfKind::RoundBox, cab, {.95f, .95f, .65f}, kForward, false, .3f);
			setEye(cab + Vec{0, .35f, .35f});
			// (車体のモデルは体の真ん中に小さめに: まわりのスライムが見えるように)
			kitSock(1, {0, bottom + .95f, 0}, 1.45f, noseFront, {.35f, 4.65f, 0});
			// (ほかの物は荷台の屋根と運転席の屋根に乗る)
			sock({0, bc.y + bh.y + .05f, -1.35f}, {0, 1, 0}, .55f);
			sock(cab + Vec{0, 1.f, -.1f}, {0, 1, 0}, .4f);
		} else if (tires) {
			bh = {.95f, .7f, .95f};
			bc = {0, bottom + bh.y * .9f, 0};
			ball(bc, bh);
			bodySockets();
		} else {
			body({1.f, .7f, .92f});
			bodySockets();
		}
		if (tires) {
			const float x = hull ? .8f : .7f, r = hull ? .55f : .48f;
			for (const float z : hull ? std::array<float, 2>{1.5f, -1.5f} : std::array<float, 2>{.68f, -.68f}) {
				wheel({x, r, z}, r, .05f, true);
				// タイヤのモデル: 軸 (モデルの前後) を左右へ。進むと転がる
				auto& s = kitSock(0, {x + .05f, r, z}, r, noseFront, {0, 4.4f, 0});
				s.mirror = true;
				s.roll = true;
			}
		}
		if (hose) {
			if (hull) {
				// 巻き取りの輪: 荷台の横に、少し出た円盤 (左右)
				const Vec reel{bh.x - .2f, bc.y + .05f, -1.1f};
				wheel(reel, .6f, .05f, true);
				// ホースのモデル: 巻いた面を横へ向け、筒先を前へ
				auto& s =
				    kitSock(2, reel + Vec{.5f, 0, 0}, .75f, {Vec{0, -1, 0}, Vec{1, 0, 0}, Vec{0, 0, 1}}, {0, .75f, 0});
				s.mirror = true;
			} else {
				// 体のまわりに巻いたホースの輪と、頭の上から前へ向けた放水の筒
				const float y = bc.y - .05f;
				constexpr int segments = 16;
				for (int i = 0; i < segments; ++i) {
					const float a = float(i) * 6.2831853f / float(segments);
					const Vec p{std::sin(a) * (bh.x + .05f), y, std::cos(a) * (bh.z + .05f)};
					const Vec t{std::cos(a), 0, -std::sin(a)};
					add(SdfKind::Ellipsoid, p, {.15f, .15f, (bh.x + .05f) * 6.2831853f / float(segments) * .8f},
					    Facing(t));
				}
				horn(bc + Vec{0, bh.y * .8f, .1f}, {0, .35f, 1}, .5f, .2f).half.y = minHalf * .8f;
				kitSock(
				    2, {0, bc.y + bh.y * .75f, -.2f}, .7f, {Vec{1, 0, 0}, Vec{0, 1, 0}, Vec{0, 0, 1}}, {0, .75f, 0});
			}
		}
		break;
	}
	case SlimeForm::Rocket: {
		// ロケット (組み立てキット): 先 (kit 1)・燃料タンク (2)・噴射口 (4)。立てた形。
		// タンクがあれば体は太い縦の筒 (前に丸い窓 = 目)、無ければ丸いスライム。先は上のとがった円すい、
		// 噴射口は下の広がる釣鐘とまわりの 3 枚の羽根 (羽根で立つので、体が床から上がる)
		const bool nose = (kit & 1) != 0, tank = (kit & 2) != 0, nozzle = (kit & 4) != 0;
		const float base = nozzle ? .75f : .05f;
		float top, radius;
		if (tank) {
			radius = .85f;
			const float hl = 1.35f;
			bh = {radius, hl, radius};
			bc = {0, base + hl, 0};
			add(SdfKind::Cone, bc, {radius, radius, hl}, Facing({0, 1, 0}), false, .12f).half.y = radius;
			top = base + 2 * hl;
			setEye(bc + Vec{0, .45f, radius * .55f});
			kitSock(1, bc, hl * 1.02f, noseFront, {0, 5.5f, 0});
			mirrorSock(sock(bc + Vec{radius + .02f, -.5f, 0}, {1, 0, 0}, .4f));
		} else {
			radius = .9f;
			bh = {.9f, .8f, .9f};
			bc = {0, base + .8f, 0};
			ball(bc, bh);
			if (!nozzle)
				ball({0, .22f, 0}, {1.f, .22f, 1.f});
			top = bc.y + bh.y;
			bodySockets();
		}
		if (nose) {
			const float r = tank ? .85f : .62f, half = tank ? .62f : .45f;
			horn({0, top - .12f, 0}, {0, 1, 0}, half, r);
			kitSock(0, {0, top - .12f + half, 0}, half * 1.15f, noseFront, {0, 3.5f, 0});
		} else if (tank)
			sock({0, top + .05f, 0}, {0, 1, 0}, .5f);
		if (nozzle) {
			// 釣鐘 (上がせまく下が広い) と、3 枚の羽根 (床まで)
			add(SdfKind::Cone, {0, base * .55f, 0}, {.68f, .45f, base * .5f}, Facing({0, 1, 0}), false, .05f);
			for (int i = 0; i < 3; ++i) {
				const float a = float(i) * 6.2831853f / 3 + .5236f;
				const Vec d{std::sin(a), 0, std::cos(a)};
				auto& fin = board(d * (radius + .3f) + Vec{0, base + .35f, 0}, {.32f, .6f, .05f}, d, {0, 1, 0});
				fin.half.z = minHalf * .7f;
			}
			kitSock(2, {0, base * .55f + .25f, 0}, radius + .5f, noseFront, {0, 2.6f, 0});
		}
		break;
	}
	case SlimeForm::Robot: {
		// ロボット (組み立てキット): 頭 (kit 1)・腕 (2)・足 (4)。四角い胴に、四角い頭とアンテナ、前へ構えた腕とこぶし (撃つと前へ突き出す)、
		// 2 本の足と靴 (進むと交互に前後へ振れて歩く)。足が無ければ胴はすその上に乗る
		const bool head = (kit & 1) != 0, arms = (kit & 2) != 0, legs = (kit & 4) != 0;
		const float hip = legs ? 1.25f : .15f;
		bh = {.85f, .75f, .6f};
		bc = {0, hip + .75f, 0};
		add(SdfKind::RoundBox, bc, bh, kForward, false, .15f);
		if (!legs)
			ball({0, .22f, 0}, {1.f, .22f, .8f});
		const float top = bc.y + bh.y;
		if (head) {
			const Vec hc{0, top + .5f, .05f};
			add(SdfKind::RoundBox, hc, {.6f, .48f, .52f}, kForward, false, .12f);
			limb(hc + Vec{0, .4f, 0}, hc + Vec{0, .95f, 0}, .08f);
			ball(hc + Vec{0, 1.08f, 0}, {.2f, .2f, .2f});
			setEye(hc + Vec{0, .05f, .3f});
			kitSock(0, hc + Vec{0, -.04f, 0}, .68f, noseFront, {0, 2.8f, 0});
		} else {
			setEye(bc + Vec{0, .3f, .4f});
			sock({0, top + .05f, -.1f}, {0, 1, 0}, .5f);
		}
		// (胸の紋章)
		sock({0, bc.y + .1f, bh.z + .02f}, {0, 0, 1}, .42f);
		if (arms) {
			const size_t first = parts.size();
			const Vec sh{bh.x + .22f, top - .28f, 0}, fist = sh + Vec{.08f, -.35f, 1.1f};
			ball(sh, {.3f, .3f, .3f}, true);
			limb(sh, fist, .24f, true);
			ball(fist, {.36f, .36f, .36f}, true);
			for (size_t i = first; i < parts.size(); ++i)
				parts[i].motion = SdfMotion::Punch, parts[i].pivot = sh;
			// 腕のモデル: 肩の玉 (モデルの原点の近く) を肩に、手を前のこぶしへ
			const Vec d = Norm(fist - sh), u = Norm(Vec{0, 1, 0} - d * d.y);
			mirrorKit(kitSock(1, sh, .82f, {d, u, Cross(d, u)}, {0, 2.f, 0}, int(first)), 2);
		}
		if (legs) {
			const size_t first = parts.size();
			const Vec hipP{.42f, hip + .05f, 0};
			limb(hipP, {.42f, .32f, .02f}, .26f, true);
			add(SdfKind::RoundBox, {.42f, .17f, .15f}, {.3f, .17f, .45f}, kForward, true, .06f);
			for (size_t i = first; i < parts.size(); ++i)
				parts[i].motion = SdfMotion::Walk, parts[i].pivot = hipP;
			mirrorKit(
			    kitSock(2, {.42f, hip * .5f + .05f, .05f}, hip * .55f + .05f, noseFront, {.8f, 6.3f, 0}, int(first)),
			    2);
		}
		break;
	}
	case SlimeForm::Snowman: {
		// 雪だるま (組み立てキット): バケツ (kit 1)・にんじん (2)・マフラー (4)。大きな下の玉と小さな頭の玉 (いつも)。
		// バケツは頭の上の帽子、にんじんは前へとがった鼻、マフラーは首のまわりの輪
		const bool bucket = (kit & 1) != 0, carrot = (kit & 2) != 0, scarf = (kit & 4) != 0;
		bh = {1.f, .88f, 1.f};
		bc = {0, .9f, 0};
		ball(bc, bh);
		ball({0, .2f, 0}, {1.1f, .2f, 1.1f});
		// (頭は体から少し離す: 液体の表面でつながっても、くびれが残るように)
		const Vec head{0, 2.6f, 0};
		const float hr = .66f;
		ball(head, {hr, hr, hr});
		setEye(head + Vec{0, .12f, .3f});
		sock({0, bc.y + .1f, bh.z - .05f}, {0, 0, 1}, .42f);
		mirrorSock(sock({bh.x - .05f, bc.y + .15f, .15f}, {1, 0, .2f}, .42f));
		if (bucket) {
			const Vec at = head + Vec{0, hr + .22f, -.05f};
			add(SdfKind::Cone, at, {.58f, .46f, .28f}, Facing({0, 1, 0}), false, .05f);
			kitSock(0, at, .52f, noseFront, {0, 2.7f, 0});
		} else
			sock(head + Vec{0, hr, 0}, {0, 1, 0}, .4f);
		if (carrot) {
			horn(head + Vec{0, -.02f, hr - .12f}, {0, -.05f, 1}, .34f, .17f);
			kitSock(1, head + Vec{0, -.02f, hr + .25f}, .5f, noseFront, {3.f, 1.3f, 0});
		}
		if (scarf) {
			const float y = head.y - hr + .05f, r = .62f;
			constexpr int segments = 14;
			for (int i = 0; i < segments; ++i) {
				const float a = float(i) * 6.2831853f / float(segments);
				const Vec p{std::sin(a) * r, y, std::cos(a) * r};
				add(SdfKind::Ellipsoid, p, {.2f, .2f, r * 6.2831853f / float(segments) * .8f},
				    Facing({std::cos(a), 0, -std::sin(a)}));
			}
			// (端は後ろへなびく)
			limb({.25f, y, -r}, {.4f, y - .35f, -r - .55f}, .16f);
			kitSock(2, {0, y, 0}, 1.1f, {Vec{0, 0, -1}, Vec{0, 1, 0}, Vec{1, 0, 0}}, {0, 1.f, 0});
		}
		break;
	}
	case SlimeForm::Pirate: {
		// 海賊船 (組み立てキット): 帆 (kit 1)・いかり (2)・大砲 (4)。体は前後に長い船 (いつも): 丸い船底・平たい甲板・
		// 後ろの高い船尾楼 (目)・前へ突き出す棒。帆は真ん中のマストと横に張った帆、いかりは船首の横、大砲は左右の舷側から突き出す
		const bool sail = (kit & 1) != 0, anchor = (kit & 2) != 0, cannon = (kit & 4) != 0;
		bh = {1.05f, .75f, 2.f};
		bc = {0, .75f, 0};
		ball(bc, bh);
		add(SdfKind::RoundBox, {0, 1.2f, -.1f}, {.9f, .22f, 1.6f}, kForward, false, .15f);
		add(SdfKind::RoundBox, {0, 1.62f, -1.45f}, {.85f, .38f, .5f}, kForward, false, .12f);
		limb({0, 1.35f, 1.75f}, {0, 1.75f, 2.65f}, .12f);
		setEye({0, 1.75f, -1.f});
		sock({0, 1.45f, 1.1f}, {0, 1, 0}, .45f);
		sock({0, 2.05f, -1.5f}, {0, 1, 0}, .42f);
		if (sail) {
			limb({0, 1.3f, .25f}, {0, 4.2f, .25f}, .12f);
			auto& s = board({0, 2.85f, .4f}, {1.05f, .85f, .05f}, {1, 0, 0}, {0, 1, 0});
			s.half.z = minHalf * .7f;
			kitSock(0, {0, 2.75f, .25f}, 1.45f, noseFront, {0, 8.f, 0});
		} else
			sock({0, 1.5f, .2f}, {0, 1, 0}, .45f);
		if (anchor)
			kitSock(1, {.8f, .95f, 1.35f}, .55f, noseFront, {0, 6.8f, 0});
		if (cannon)
			for (const float z : {.55f, -.55f}) {
				horn({bh.x - .2f, 1.05f, z}, {1, .06f, 0}, .32f, .26f, true).half.y = minHalf * .8f;
				mirrorKit(kitSock(2, {bh.x - .05f, 1.05f, z}, .45f, kForward, {1.f, 4.4f, 0}), 2);
			}
		break;
	}
	case SlimeForm::Train: {
		// 新幹線 (組み立てキット): 先頭車両 (kit 1)・連結器 (2)・線路 (4)。先頭車両は前へ長くのびて低くとがる鼻と、後ろの四角い車体 (目は運転席)。
		// 連結器は後ろにつないだ小さな 2 両目、線路は下の平たい板 (乗ると少し上がる)
		const bool head = (kit & 1) != 0, coupler = (kit & 2) != 0, rail = (kit & 4) != 0;
		const float floor = rail ? .3f : .05f;
		if (head) {
			bh = {.75f, .72f, 1.5f};
			bc = {0, floor + .75f, -.3f};
			add(SdfKind::RoundBox, bc, bh, kForward, false, .3f);
			ball({0, floor + .62f, 1.5f}, {.72f, .55f, 1.1f});
			ball({0, floor + .45f, 2.45f}, {.5f, .36f, .6f});
			setEye({0, floor + 1.12f, 1.2f});
			kitSock(0, {0, floor + .78f, .45f}, 2.35f, noseFront, {1.5f, 3.f, 0});
			sock({0, bc.y + bh.y + .02f, -.8f}, {0, 1, 0}, .45f);
		} else {
			bh = {.9f, .7f, 1.05f};
			bc = {0, floor + .7f, 0};
			ball(bc, bh);
			bodySockets();
		}
		if (coupler) {
			const float back = bc.z - bh.z;
			limb({0, floor + .55f, back + .15f}, {0, floor + .55f, back - .75f}, .14f);
			add(SdfKind::RoundBox, {0, floor + .62f, back - 1.45f}, {.62f, .55f, .7f}, kForward, false, .25f);
			kitSock(1, {0, floor + .55f, back - .35f}, .5f, noseFront, {1.5f, 1.5f, 0});
			sock({0, floor + 1.2f, back - 1.45f}, {0, 1, 0}, .42f);
		}
		if (rail) {
			const float zc = head ? .1f : -.2f;
			auto& s = add(SdfKind::RoundBox, {0, .14f, zc}, {.85f, .14f, 2.7f}, kForward, false, .05f);
			s.half.y = minHalf * .55f;
			s.flat = true;
			kitSock(2, {0, .12f, zc}, 2.7f, noseFront, {0, 1.f, 0});
		}
		break;
	}
	case SlimeForm::Wizard: {
		// 魔法使い (組み立てキット): とんがり帽子 (kit 1)・杖 (2)・マント (4)。丸いスライムに、広いつばと先の折れた高い帽子、
		// 右手の杖 (先に星。撃つたびに振る)、背中のマント
		const bool hat = (kit & 1) != 0, wand = (kit & 2) != 0, cape = (kit & 4) != 0;
		body({1.f, .75f, .92f});
		const float top = bc.y + bh.y;
		if (hat) {
			auto& brim = add(SdfKind::Cone, {0, top - .08f, 0}, {1.05f, 1.05f, .07f}, Facing({0, 1, 0}), false, .05f);
			brim.half.y = 1.05f;
			brim.half.z = minHalf * .6f;
			horn({0, top - .1f, 0}, Norm({0, 1, -.12f}), .68f, .6f);
			horn({0, top + 1.15f, -.2f}, Norm({0, .35f, -1}), .25f, .24f);
			kitSock(0, {0, top + .3f, 0}, 1.05f, noseFront, {0, 4.9f, 0});
		} else
			onSurface({0, 1, -.45f});
		if (wand) {
			const size_t first = parts.size();
			const Vec hand{bh.x + .05f, bc.y - .05f, .35f}, tip = hand + Vec{.3f, 1.1f, .55f};
			limb(hand, tip, .1f);
			ball(tip, {.3f, .3f, .3f});
			for (size_t i = first; i < parts.size(); ++i)
				parts[i].motion = SdfMotion::Swing, parts[i].pivot = hand;
			const Vec d = Norm(tip - hand), u = Norm(Vec{0, 0, 1} - d * d.z);
			kitSock(1, (hand + tip) * .5f + d * .2f, .82f, {d, u, Cross(d, u)}, {.8f, 1.f, 0}, int(first));
		} else
			onSurface({1, .1f, .25f});
		if (cape) {
			auto& s = board({0, bc.y + .05f, -bh.z - .02f}, {1.f, .82f, .05f}, {1, 0, 0}, Norm({0, 1, .25f}));
			s.half.z = minHalf * .7f;
			kitSock(
			    2, {0, bc.y + .1f, -bh.z - .12f}, 1.f, {Vec{0, 1, 0}, Vec{0, 0, -1}, Vec{-1, 0, 0}}, {-2.f, .5f, 0});
		} else
			onSurface({-1, .1f, .25f});
		break;
	}
	case SlimeForm::Split:
		// 分裂: 真ん中の体のまわりに、離れた大小の玉 (つながらない)
		bh = {.78f, .66f, .74f};
		bc = {0, .66f, 0};
		ball(bc, bh);
		ball({1.35f, .42f, .35f}, {.42f, .4f, .42f});
		ball({-1.3f, .4f, -.25f}, {.4f, .38f, .4f});
		ball({.55f, .36f, -1.25f}, {.36f, .35f, .36f});
		ball({-.65f, .34f, 1.2f}, {.34f, .33f, .34f});
		ball({1.15f, .3f, -1.f}, {.3f, .3f, .3f});
		// (物は分かれた玉の中に 1 つずつ)
		sock({1.35f, .42f, .35f}, {0, 0, 1}, .34f);
		sock({-1.3f, .4f, -.25f}, {0, 0, 1}, .32f);
		sock({.55f, .36f, -1.25f}, {0, 0, 1}, .28f);
		break;
	default:
		body({1.f, .7f, .92f});
		break;
	}
	if (eyeOut)
		*eyeOut = eyeSet ? eye : bc + Vec{0, bh.y * .3f, 0};
	if (socketsOut)
		*socketsOut = std::move(sockets);
	return parts;
}

} // namespace Game::Chrono
