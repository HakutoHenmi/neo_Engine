// MotifShape.cpp
// 型紙に当てはめた物を、土台と部品として向きを合わせて組み立てる。
#include "MotifShape.h"

namespace Game::Chrono::MotifShapeDetail {

std::array<Vec, 3> Orient(const MotifPlace& pl, Vec h, bool upright) {
	std::array<Vec, 3> axes{AxisVec(0), AxisVec(1), AxisVec(2)};
	if (pl.keep || (pl.longAxis < 0 && pl.thinAxis < 0))
		return axes;
	if (upright && pl.longAxis != 1) {
		// 前後左右の長い方を long の向きへ (long が上下でも無いときは、thin の向きに短い方を)
		const bool xLonger = h.x >= h.z;
		const int want = pl.longAxis == 0 || pl.longAxis == 2 ? pl.longAxis
		                 : pl.thinAxis == 0                   ? 2
		                 : pl.thinAxis == 2                   ? 0
		                                                      : -1;
		if (want >= 0 && (want == 0) != xLonger)
			axes = {AxisVec(2), AxisVec(1), AxisVec(0)};
		return axes;
	}
	std::array<int, 3> order{0, 1, 2};
	std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return Comp(h, a) > Comp(h, b); });
	std::array<int, 3> to{-1, -1, -1};
	std::array<bool, 3> taken{};
	if (pl.longAxis >= 0) {
		to[size_t(order[0])] = pl.longAxis;
		taken[size_t(pl.longAxis)] = true;
	}
	if (pl.thinAxis >= 0 && !taken[size_t(pl.thinAxis)]) {
		to[size_t(order[2])] = pl.thinAxis;
		taken[size_t(pl.thinAxis)] = true;
	}
	// 残りの向きは、なるべく元の向きのまま
	for (int m : order)
		if (to[size_t(m)] < 0 && !taken[size_t(m)]) {
			to[size_t(m)] = m;
			taken[size_t(m)] = true;
		}
	for (int m : order)
		for (int w = 0; w < 3 && to[size_t(m)] < 0; ++w)
			if (!taken[size_t(w)]) {
				to[size_t(m)] = w;
				taken[size_t(w)] = true;
			}
	for (int m = 0; m < 3; ++m)
		axes[size_t(m)] = AxisVec(to[size_t(m)]);
	return axes;
}

SdfPart Fill(SdfKind kind, Vec half) {
	SdfPart s;
	s.kind = kind;
	s.half = half;
	s.round = std::min({half.x, half.y, half.z}) * .6f;
	if (kind == SdfKind::Capsule) {
		int w = 2;
		if (half.x > Comp(half, w))
			w = 0;
		if (half.y > Comp(half, w))
			w = 1;
		const int u = w == 0 ? 1 : 0, v = 3 - w - u;
		s.axes = {AxisVec(u), AxisVec(v), AxisVec(w)};
		s.half = {Comp(half, u), Comp(half, v), Comp(half, w)};
	}
	return s;
}

} // namespace Game::Chrono::MotifShapeDetail

namespace Game::Chrono {

std::vector<SdfPart> BuildMotifParts(
    const Motif& motif, const MotifChoice& choice, const std::array<const ItemProfile*, 3>& items, float minHalf) {
	using namespace MotifShapeDetail;
	const auto& fields = SdfFields();
	const int slots = int(motif.slots.size());
	std::vector<int> itemOf(size_t(slots), -1), partOf(size_t(slots), -1);
	for (int i = 0; i < 3; ++i)
		if (choice.slotOf[size_t(i)] >= 0 && choice.slotOf[size_t(i)] < slots)
			itemOf[size_t(choice.slotOf[size_t(i)])] = i;
	int main = 0;
	for (int s = 0; s < slots; ++s)
		if (motif.slots[size_t(s)].main) {
			main = s;
			break;
		}
	std::vector<int> order{main};
	for (int s = 0; s < slots; ++s)
		if (s != main)
			order.push_back(s);
	std::vector<SdfPart> parts;
	for (int s : order) {
		const auto& slot = motif.slots[size_t(s)];
		const auto& pl = slot.place;
		const int it = itemOf[size_t(s)];
		const ItemProfile* prof = it >= 0 ? items[size_t(it)] : nullptr;
		SdfPart p;
		if (prof && prof->field >= 0 && prof->field < int(fields.size())) {
			const Vec h = fields[size_t(prof->field)].half;
			const float big = std::max({h.x, h.y, h.z, 1e-4f});
			p.kind = SdfKind::Item;
			p.field = prof->field;
			p.scale = (s == main ? 1.f : pl.scale) / big;
			p.axes = Orient(pl, h, prof->Has(ItemUpright));
			p.half = h * p.scale;
			p.part = it + 1;
		} else if (pl.hasFill || s == main) {
			p = Fill(pl.hasFill ? pl.fillKind : SdfKind::Ellipsoid, pl.hasFill ? pl.fillHalf : Vec{.8f, .6f, .8f});
			p.part = 0;
		} else
			continue;
		p.mirror = slot.mirror;
		p.motion = pl.motion;
		SdfApplyFloor(p, minHalf);
		if (!parts.empty()) {
			const SdfPart& base =
			    pl.on >= 0 && partOf[size_t(pl.on)] >= 0 ? parts[size_t(partOf[size_t(pl.on)])] : parts[0];
			p.center = base.center + Mul(pl.at, SdfExtent(base)) + Mul(pl.off, SdfExtent(p));
		}
		partOf[size_t(s)] = int(parts.size());
		parts.push_back(p);
	}
	// 形の決まり
	const SdfPart& body = parts[0];
	const Vec bc = body.center, be = SdfExtent(body);
	const float bodyTop = bc.y + be.y * (1 + ShapeTopReach), reach = ShapeFrontReach * std::max(be.x, be.z);
	for (size_t i = 1; i < parts.size(); ++i) {
		auto& p = parts[i];
		const Vec e = SdfExtent(p);
		if (!p.mirror) {
			// 1. 真ん中の線上の部品: 前後に出る長さは、reach と、その部品の太さ (幅と高さの大きい方) まで
			p.center.x = 0;
			const float allow = std::min(reach, 2 * std::max(e.x, e.y));
			const float front = p.center.z + e.z - (bc.z + be.z), back = (bc.z - be.z) - (p.center.z - e.z);
			if (front > allow)
				p.center.z -= front - allow;
			if (back > allow)
				p.center.z += back - allow;
		} else {
			// 3. 左右の組は前後の真ん中寄り
			p.center.z = std::clamp(p.center.z, bc.z - be.z * ShapePairReach, bc.z + be.z * ShapePairReach);
			p.center.x = std::max(p.center.x, e.x * .5f);
		}
	}
	// 2. 上への突き出し (土台のある左右の部品は、土台を決めたあとで)
	for (int pass = 0; pass < 2; ++pass)
		for (int s : order) {
			const int at = partOf[size_t(s)];
			if (at <= 0)
				continue;
			auto& p = parts[size_t(at)];
			const auto& pl = motif.slots[size_t(s)].place;
			const bool onBase = p.mirror && pl.on >= 0 && partOf[size_t(pl.on)] >= 0;
			if ((pass == 1) != onBase)
				continue;
			float top = bodyTop;
			if (onBase) {
				const SdfPart& base = parts[size_t(partOf[size_t(pl.on)])];
				top = std::max(top, base.center.y + SdfExtent(base).y * (1 + ShapeTopReach));
			}
			const float h = SdfExtent(p).y;
			if (p.center.y + h > top)
				p.center.y = std::max(top - h, bc.y);
		}
	// 床にそろえる・動く部品の支点 (翼は体の横の付け根)
	float low = 1e9f;
	for (const auto& p : parts)
		low = std::min(low, p.center.y - SdfExtent(p).y);
	for (auto& p : parts) {
		p.center.y -= low;
		p.pivot = p.motion == SdfMotion::Flap ? Vec{bc.x + be.x * .9f, p.center.y, p.center.z} : p.center;
	}
	return parts;
}

Vec MotifBaseScale(const ItemProfile* body) {
	if (!body)
		return {1, 1, 1};
	const Vec s = body->size;
	const float len = std::max({s.x, s.z, 1e-3f}), wid = std::max(std::min(s.x, s.z), 1e-3f), h = std::max(s.y, 1e-3f);
	const float mean = std::cbrt(len * wid * h);
	auto f = [&](float v) { return std::clamp(std::pow(v / mean, .35f), 1 - MotifBaseFlex, 1 + MotifBaseFlex); };
	Vec k{f(wid), f(h), f(len)};
	const float c = std::cbrt(k.x * k.y * k.z);
	return k * (1 / c);
}

std::vector<SdfPart> BuildMotifBase(const Motif& motif, Vec scale) {
	using namespace MotifShapeDetail;
	std::vector<SdfPart> parts;
	for (const auto& b : motif.base) {
		SdfPart s;
		s.kind = b.kind;
		s.center = Mul(b.center, scale);
		s.mirror = b.mirror;
		s.part = 0;
		// 軸の向き w = 世界の軸 a、u・v は残りの 2 つ (a の次、その次)
		const int a = std::clamp(b.axis, 0, 2), u = (a + 1) % 3, v = (a + 2) % 3;
		if (b.kind == SdfKind::Cone) {
			const float across = (Comp(scale, u) + Comp(scale, v)) * .5f;
			s.half = {b.half.x * across, b.half.y * across, b.half.z * Comp(scale, a)};
			s.axes = {AxisVec(u), AxisVec(v), AxisVec(a)};
		} else if (b.kind == SdfKind::Capsule) {
			const Vec h = Mul(b.half, scale);
			s.half = {Comp(h, u), Comp(h, v), Comp(h, a)};
			s.axes = {AxisVec(u), AxisVec(v), AxisVec(a)};
		} else {
			s.half = Mul(b.half, scale);
		}
		s.round = b.round * (scale.x + scale.y + scale.z) / 3;
		parts.push_back(s);
	}
	return parts;
}

std::vector<MotifSocketPoint>
    MotifSocketPoints(const MotifSocket& socket, int count, Vec scale, const std::vector<SdfPart>& base, float blend) {
	using namespace MotifShapeDetail;
	using ShapeGrammarDetail::Norm;
	std::vector<MotifSocketPoint> points;
	count = std::max(1, count);
	auto distance = [&](Vec p) { return SdfShapeDistance(base, p, blend); };
	auto gradient = [&](Vec p) {
		const float e = .02f;
		return Norm(
		    {distance(p + Vec{e, 0, 0}) - distance(p - Vec{e, 0, 0}),
		     distance(p + Vec{0, e, 0}) - distance(p - Vec{0, e, 0}),
		     distance(p + Vec{0, 0, e}) - distance(p - Vec{0, 0, e})});
	};
	for (int i = 0; i < count; ++i) {
		MotifSocketPoint q;
		if (socket.pattern == MotifPattern::Ring) {
			// 軸が y なら u = x・v = z (90 度が前)、x なら u = z・v = y、z なら u = x・v = y
			const Vec a = socket.axis;
			const Vec u = std::abs(a.y) > .5f ? Vec{1, 0, 0} : std::abs(a.x) > .5f ? Vec{0, 0, 1} : Vec{1, 0, 0};
			const Vec v = std::abs(a.y) > .5f ? Vec{0, 0, 1} : Vec{0, 1, 0};
			const bool closed = std::abs(socket.angle1 - socket.angle0) >= 359.f;
			const float t = closed ? float(i) / float(count) : count == 1 ? .5f : float(i) / float(count - 1);
			const float th = (socket.angle0 + (socket.angle1 - socket.angle0) * t) * 3.14159265f / 180.f;
			q.pos = socket.at + u * (socket.radius1 * std::cos(th)) + v * (socket.radius2 * std::sin(th));
			q.tangent = Norm(u * (-socket.radius1 * std::sin(th)) + v * (socket.radius2 * std::cos(th)));
		} else if (socket.pattern == MotifPattern::Line) {
			const float t = count == 1 ? .5f : float(i) / float(count - 1);
			q.pos = socket.from + (socket.to - socket.from) * t;
			q.tangent = Norm(socket.to - socket.from);
		} else {
			q.pos = socket.at;
		}
		q.pos = Mul(q.pos, scale);
		q.tangent = Norm(Mul(q.tangent, scale));
		// 面に寄せる (2 回)。外への向きは、データの normal か、面の向き
		for (int k = 0; k < 2; ++k)
			q.pos = q.pos - gradient(q.pos) * distance(q.pos);
		q.normal = SdfLength(socket.normal) > 0 ? Norm(socket.normal) : gradient(q.pos);
		points.push_back(q);
	}
	return points;
}

} // namespace Game::Chrono

namespace Game::Chrono::MotifShapeDetail {

std::array<Vec, 3> ItemAxes(Vec h, bool longItem, bool upright, Vec n, Vec spread, Vec along) {
	using ShapeGrammarDetail::Cross;
	using ShapeGrammarDetail::Norm;
	auto flat = [&](Vec v) { return Norm(v - n * VecDot(v, n)); };
	std::array<int, 3> order{0, 1, 2};
	std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return Comp(h, a) > Comp(h, b); });
	std::array<Vec, 3> axes{};
	if (upright && std::abs(n.y) < .5f) {
		// 上下を保つ: 場の y は上。x と z の薄い方を外へ
		const Vec up = Norm(Vec{0, 1, 0} - n * n.y), side = Norm(Cross(up, n));
		const bool xThin = h.x <= h.z;
		axes[1] = up;
		axes[xThin ? 0 : 2] = n;
		axes[xThin ? 2 : 0] = side;
		return axes;
	}
	const Vec first = flat(longItem ? spread : along);
	const Vec third = Norm(Cross(n, first));
	axes[size_t(order[0])] = first;
	axes[size_t(order[2])] = n;
	axes[size_t(order[1])] = third;
	return axes;
}

} // namespace Game::Chrono::MotifShapeDetail

namespace Game::Chrono {

float MotifSocketLength(const MotifSocket& s, Vec scale) {
	using namespace MotifShapeDetail;
	if (s.pattern == MotifPattern::Ring) {
		const float span = std::abs(s.angle1 - s.angle0) * 3.14159265f / 180.f;
		const float across = (scale.x + scale.y + scale.z) / 3;
		return span * (s.radius1 + s.radius2) * .5f * across;
	}
	if (s.pattern == MotifPattern::Line)
		return SdfLength(Mul(s.to - s.from, scale));
	return 0;
}

std::vector<SdfPart> BuildSocketParts(
    const Motif& motif, const std::array<const ItemProfile*, 3>& items, float minHalf,
    std::vector<MotifModel>* models) {
	using namespace MotifShapeDetail;
	using ShapeGrammarDetail::Cross;
	using ShapeGrammarDetail::Norm;
	const auto& fields = SdfFields();
	const Vec scale = MotifBaseScale(items[0]);
	std::vector<SdfPart> parts = BuildMotifBase(motif, scale);
	for (auto& s : parts) {
		s.part = 1;
		SdfApplyFloor(s, minHalf);
	}
	std::vector<MotifModel> placed;
	for (const auto& socket : motif.sockets) {
		const int item = socket.emblem ? 2 : 1;
		const ItemProfile* prof = items[size_t(item)];
		if (!prof || prof->field < 0 || prof->field >= int(fields.size()))
			continue;
		const Vec h = fields[size_t(prof->field)].half;
		const float big = std::max({h.x, h.y, h.z, 1e-4f});
		int count = 1;
		float size = MotifEmblemSize;
		if (!socket.emblem) {
			// 1 つ目の物に比べて小さい物ほど多く並べる
			const float ratio = items[0] ? prof->realSize / std::max(1e-4f, items[0]->realSize) : 1.f;
			const int want = ratio < .5f ? 7 : ratio < 1.f ? 5 : 4;
			const float length = MotifSocketLength(socket, scale);
			const bool closed =
			    socket.pattern == MotifPattern::Ring && std::abs(socket.angle1 - socket.angle0) >= 359.f;
			const float gaps = float(closed ? want : want - 1);
			size = std::clamp(length / (2 * MotifPitch * std::max(1.f, gaps)), MotifModelMin, MotifModelMax);
			count =
			    std::clamp(int(length / (2 * MotifPitch * size)) + (closed ? 0 : 1), MotifRepeatMin, MotifRepeatMax);
		}
		const bool longItem = prof->shape == ItemShapeClass::Long;
		for (const auto& q : MotifSocketPoints(socket, count, scale, parts, CraftBlend)) {
			// 長い物を伸ばす向き: 輪は中心から外 (放射)、列は列を横切る向き、点は上 (面が上向きなら前)
			Vec spread{0, 1, 0};
			if (socket.pattern == MotifPattern::Ring)
				spread = Norm(q.pos - Mul(socket.at, scale));
			else if (socket.pattern == MotifPattern::Line)
				spread = Norm(Cross(q.normal, q.tangent));
			else if (std::abs(q.normal.y) > .9f)
				spread = {0, 0, 1};
			MotifModel m;
			m.item = item;
			m.axes = ItemAxes(h, longItem, prof->Has(ItemUpright), q.normal, spread, q.tangent);
			m.scale = size / big;
			const float out =
			    m.scale * (std::abs(VecDot(m.axes[0], q.normal)) * h.x + std::abs(VecDot(m.axes[1], q.normal)) * h.y +
			               std::abs(VecDot(m.axes[2], q.normal)) * h.z);
			m.pos = q.pos + q.normal * (out * MotifModelOut - minHalf * MotifSurfaceInset);
			m.emblem = socket.emblem;
			if (socket.spin) {
				m.spin = true;
				// 横向きの軸の輪 (車輪) は輪の中心のまわりに輪ごと回る。それ以外はその場で回る
				const Vec center = Mul(socket.at, scale);
				const bool wheel = socket.pattern == MotifPattern::Ring && std::abs(Norm(socket.axis).x) > .9f;
				m.pivot = wheel ? Vec{m.pos.x, center.y, center.z} : m.pos;
				m.radius =
				    wheel
				        ? std::sqrt(
				              (m.pos.y - center.y) * (m.pos.y - center.y) + (m.pos.z - center.z) * (m.pos.z - center.z))
				        : size;
				m.radius = std::max(m.radius, size);
			}
			placed.push_back(m);
			if (socket.mirror) {
				MotifModel l = m;
				l.pos.x = -l.pos.x;
				l.pivot.x = -l.pivot.x;
				for (auto& a : l.axes)
					a.x = -a.x;
				l.mirrored = true;
				placed.push_back(l);
			}
		}
	}
	// 床にそろえる
	float low = 1e9f;
	for (const auto& p : parts)
		low = std::min(low, p.center.y - SdfExtent(p).y);
	for (auto& p : parts) {
		p.center.y -= low;
		p.pivot = p.center;
	}
	for (auto& m : placed) {
		m.pos.y -= low;
		m.pivot.y -= low;
	}
	if (models)
		*models = std::move(placed);
	return parts;
}

} // namespace Game::Chrono
