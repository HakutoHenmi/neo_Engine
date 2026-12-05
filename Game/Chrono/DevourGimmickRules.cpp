// DevourGimmickRules.cpp
// 部屋のギミック (ばね・車・ハンマー・盾・将棋の駒など) の形の内外の判定と規則。
#include "DevourGimmickRules.h"
#include "WeaponShapeSdf.h"

namespace Game::Chrono {

bool BattleInsideCar(Vec p) {
	if (std::abs(p.x) < 1.7f && p.y > .9f && p.y < 2.2f && std::abs(p.z) < 3.2f)
		return true;
	if (std::abs(p.x) < 1.4f && p.y >= 2.2f && p.y < 3.3f && p.z > -1.8f && p.z < 1.f)
		return true;
	for (float x : {-1.75f, 1.75f})
		for (float z : {-2.1f, 2.1f}) {
			const float dy = p.y - .9f, dz = p.z - z;
			if (std::abs(p.x - x) < .45f && dy * dy + dz * dz < .81f)
				return true;
		}
	return false;
}

bool BattleInsideHammer(Vec p) {
	if (std::abs(p.x) < .45f && std::abs(p.z) < .45f && p.y > .4f && p.y < 4.2f)
		return true;
	return std::abs(p.x) < 2.2f && std::abs(p.z) < 1.4f && p.y >= 4.f && p.y < 6.4f;
}

bool BattleInsideShield(Vec p) {
	const float dx = p.x, dy = p.y - 3.f, r = std::sqrt(dx * dx + dy * dy);
	if (r < 3.f && p.z > 1.2f && p.z < 2.4f)
		return true;
	return r < 1.1f && p.z >= 2.4f && p.z < 2.4f + std::sqrt(std::max(0.f, 1.21f - r * r));
}

bool BattleInsideSword(Vec p) {
	if (std::abs(p.x) < .6f && std::abs(p.y - 2.2f) < .38f && p.z > 0 && p.z < 7.5f - std::abs(p.x) * 1.5f)
		return true;
	if (std::abs(p.x) < 1.9f && std::abs(p.y - 2.2f) < .55f && p.z > -.5f && p.z <= 0)
		return true;
	return LifeSegmentDistance(p, {0, 2.2f, -2.6f}, {0, 2.2f, -.5f}) < .5f;
}

bool BattleInsideSpring(Vec p) {
	const float r = std::sqrt(p.x * p.x + p.z * p.z);
	if (r < 2.2f && p.y > 4.1f && p.y < 4.7f)
		return true;
	if (p.y < 0 || p.y > 4.3f)
		return false;
	const float a = std::atan2(p.z, p.x) / 6.2831853f, t = p.y / .7f - a, frac = t - std::round(t), dy = frac * .7f;
	return (r - 1.8f) * (r - 1.8f) + dy * dy < .42f * .42f;
}

bool BattleInsideVacuum(Vec p) {
	if (std::abs(p.x) < 1.4f && p.y > .6f && p.y < 3.4f && p.z > -3.f && p.z < .4f)
		return true;
	if (LifeSegmentDistance(p, {0, 3.4f, -2.6f}, {0, 4.6f, -.4f}) < .42f)
		return true;
	if (LifeSegmentDistance(p, {0, 1.8f, .4f}, {0, 1.f, 4.2f}) < .7f)
		return true;
	return std::abs(p.x) < 1.4f && p.y > .3f && p.y < 1.6f && p.z > 4.f && p.z < 4.9f;
}

bool BattleInsideShogi(Vec p) {
	if (p.y < 0 || p.y > 6.2f)
		return false;
	const float half = p.y < 4.2f ? 2.6f - .1f * p.y : 2.18f * (6.2f - p.y) / 2.f;
	return std::abs(p.x) < half && std::abs(p.z) < 1.1f - .08f * p.y;
}

bool BattleInsideHeart(Vec p) {
	if (std::abs(p.z) > 1.2f * (1 - std::min(1.f, std::abs(p.x) / 3.4f) * .4f))
		return false;
	const float x = p.x / 2.6f, y = (p.y - 3.f) / 2.6f, a = x * x + y * y - 1;
	return a * a * a - x * x * y * y * y <= 0;
}

bool GimmickInsideBall(Vec p) {
	Vec d = p - Vec{0, GimmickBallRadius, 0};
	if (Length(d) > GimmickBallRadius)
		return false;
	const Vec holes[] = {{-.55f, .8f, .35f}, {.55f, .8f, .35f}, {0, .62f, -.78f}};
	for (const auto& h : holes) {
		Vec axis = Unit(h);
		float along = Dot(d, axis);
		if (along > GimmickBallRadius * .5f && Length(d - axis * along) < .38f)
			return false;
	}
	return true;
}

bool GimmickInsideGun(Vec p) {
	if (std::abs(p.x) < 1.2f && p.y > 1.6f && p.y < 4 && p.z > -2.6f && p.z < 1.4f)
		return true;
	if (LifeSegmentDistance(p, {0, 3.2f, 1.4f}, {0, 3.2f, 5.4f}) < .75f)
		return true;
	if (std::abs(p.x) < .8f && p.y > 0 && p.y < 1.8f && p.z > -2.4f + .3f * (1.8f - p.y) &&
	    p.z < -.8f + .3f * (1.8f - p.y))
		return true;
	return Length(p - Vec{0, 5.3f, -1}) < 1.5f;
}

bool GimmickInsideDomino(Vec p) {
	return std::abs(p.x) < GimmickDominoHalfX && p.y > 0 && p.y < GimmickDominoHeight &&
	       std::abs(p.z) < GimmickDominoHalfZ;
}

bool GimmickInsidePlane(Vec p) {
	if (p.z < -3.5f || p.z > 4.5f)
		return false;
	float span = 3.8f * (4.5f - p.z) / 8;
	if (p.y > 1.5f && p.y < 2.7f && std::abs(p.x) < span)
		return true;
	return std::abs(p.x) < .5f && p.y > .4f && p.y < 1.6f && p.y > 1.6f - 1.2f * (4.5f - p.z) / 8;
}

bool GimmickInsideSheet(Vec p) {
	float r = (p.x / 3.6f) * (p.x / 3.6f) + (p.z / 5.4f) * (p.z / 5.4f);
	return r < 1 && p.y >= 0 && p.y < .25f + .95f * std::sqrt(1 - r);
}

bool GimmickInsideDrop(Vec p) {
	float h = std::sqrt(p.x * p.x + p.z * p.z);
	if (Length(p - Vec{0, 2.1f, 0}) < 2.1f)
		return true;
	return p.y > 2.1f && p.y < 6 && h < 2.1f * (6 - p.y) / 3.9f;
}

bool GimmickInsideHeli(Vec p) {
	const Vec d = p - Vec{0, 2, .3f};
	if ((d.x / 1.9f) * (d.x / 1.9f) + (d.y / 1.6f) * (d.y / 1.6f) + (d.z / 2.2f) * (d.z / 2.2f) < 1)
		return true;
	if (LifeSegmentDistance(p, {0, 2.3f, -1.6f}, {0, 2.8f, -4.6f}) < .45f)
		return true;
	if (LifeSegmentDistance(p, {0, 3.3f, 0}, {0, GimmickRotorY, 0}) < .35f)
		return true;
	// (翼は細すぎると流体の格子より薄くなって消えるので、厚みと幅を持たせる)
	if (std::abs(p.y - GimmickRotorY) < .32f && ((std::abs(p.x) < .6f && std::abs(p.z) < GimmickRotorReach) ||
	                                             (std::abs(p.z) < .6f && std::abs(p.x) < GimmickRotorReach)))
		return true;
	return false;
}

bool GimmickInsideCarp(Vec p) {
	const float u = (p.z + 4.6f) / 9.2f;
	if (u < 0 || u > 1)
		return false;
	const float radius = u > .82f ? 1.25f : (.45f + .8f * u / .82f);
	const Vec c{0, 2, 0};
	const float r = std::sqrt(p.x * p.x + (p.y - c.y) * (p.y - c.y));
	if (u >= .12f && r < radius && !(u > .97f && r < radius * .55f))
		return true;
	// 尾びれ (後ろの端で上下に開く 2 枚)
	if (u < .12f && std::abs(p.x) < .35f && std::abs(p.y - c.y) < .4f + 2.4f * (.12f - u) / .12f &&
	    std::abs(p.y - c.y) > .15f)
		return true;
	// 目 (左右に出た丸)
	return Length(Vec{std::abs(p.x) - 1.15f, p.y - 2.45f, p.z - 3.2f}) < .42f;
}

bool GimmickInsideSpark(Vec p) {
	const Vec d = p - Vec{0, 2.4f, 0};
	if (Length(d) < GimmickSparkRadius)
		return true;
	const Vec spikes[] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
	for (const auto& s : spikes) {
		const float along = Dot(d, s);
		if (along > 0 && along < GimmickSparkRadius * 1.5f &&
		    Length(d - s * along) < .55f * (1 - along / (GimmickSparkRadius * 1.5f)))
			return true;
	}
	return false;
}

bool GimmickInsideMikoshi(Vec p) {
	p.y -= GimmickMikoshiLift;
	for (float z : {-GimmickMikoshiCrossZ, GimmickMikoshiCrossZ})
		if (LifeSegmentDistance(p, {-GimmickMikoshiCrossX, .55f, z}, {GimmickMikoshiCrossX, .55f, z}) < .4f)
			return true;
	if (LifeSegmentDistance(
	        p, {-GimmickMikoshiPoleX, .55f, -GimmickMikoshiPoleZ}, {-GimmickMikoshiPoleX, .55f, GimmickMikoshiPoleZ}) <
	    .42f)
		return true;
	if (LifeSegmentDistance(
	        p, {GimmickMikoshiPoleX, .55f, -GimmickMikoshiPoleZ}, {GimmickMikoshiPoleX, .55f, GimmickMikoshiPoleZ}) <
	    .42f)
		return true;
	const float ax = std::abs(p.x), az = std::abs(p.z);
	if (p.y > .8f && p.y < 1.4f && ax < 2.1f && az < 2.1f)
		return true; // 台
	if (p.y >= 1.4f && p.y < 3.4f && ax < 1.35f && az < 1.35f)
		return true; // お社の箱
	// 屋根: 軒が広く、上へ細くなる (反りを付けて、ふつうの箱の家と違って見えるように)
	// (軒は箱より大きく張り出し、下の面を反らせる: 軒先ほど高い)
	if (p.y >= 3.2f && p.y < 5.2f) {
		const float u = (p.y - 3.2f) / 2.f, half = 2.9f - 2.6f * std::sqrt(u);
		const float edge = std::max(ax, az);
		if (edge < half && (edge < 1.4f || p.y > 3.2f + .35f * (edge - 1.4f)))
			return true;
	}
	return Length(p - Vec{0, 5.65f, 0}) < .5f; // 鳳凰
}

bool GimmickInsideKoma(Vec p) {
	const float h = std::sqrt(p.x * p.x + p.z * p.z);
	if (p.y > GimmickKomaWaist + .6f && p.y < GimmickKomaTop && h < .5f)
		return true; // 軸
	float limit = 0;
	if (p.y > 0 && p.y <= GimmickKomaWaist)
		limit = GimmickKomaRadius * std::pow(p.y / GimmickKomaWaist, .75f);
	else if (p.y > GimmickKomaWaist && p.y < GimmickKomaWaist + .9f) {
		const float u = (p.y - GimmickKomaWaist) / .9f;
		limit = GimmickKomaRadius * std::sqrt(std::max(0.f, 1 - u * u));
	}
	if (h >= limit)
		return false;
	// 切れ込み: 縁の 4 か所を削る
	if (h > GimmickKomaRadius * .68f && p.y > GimmickKomaWaist - .9f) {
		const float a = std::atan2(p.z, p.x), k = std::remainder(a, 1.5707963f);
		if (std::abs(k) < .2f)
			return false;
	}
	return true;
}

Vec GimmickRotateX(Vec p, Vec pivot, float a) {
	Vec d = p - pivot;
	float c = std::cos(a), s = std::sin(a);
	return pivot + Vec{d.x, d.y * c - d.z * s, d.y * s + d.z * c};
}

Vec GimmickRotateZ(Vec p, Vec pivot, float a) {
	Vec d = p - pivot;
	float c = std::cos(a), s = std::sin(a);
	return pivot + Vec{d.x * c - d.y * s, d.x * s + d.y * c, d.z};
}

Vec GimmickPosePoint(int shape, Vec p, const GimmickPose& pose) {
	if (shape >= WeaponShapeFirst)
		return WeaponShapePose(shape, p, pose);
	if (shape == GimmickBallShape)
		return GimmickRotateX(p, {0, GimmickBallRadius, 0}, pose.spin);
	if (shape == GimmickDominoShape)
		return GimmickRotateX(p, {0, 0, GimmickDominoHalfZ}, pose.tip);
	// こま: 軸のまわりに回り (spin)、とがった先を支点に傾く (roll・pitch)
	if (shape == GimmickKomaShape) {
		const float c = std::cos(pose.spin), s = std::sin(pose.spin);
		p = {p.x * c - p.z * s, p.y, p.x * s + p.z * c};
		p = GimmickRotateZ(p, {0, 0, 0}, pose.roll);
		return GimmickRotateX(p, {0, 0, 0}, pose.pitch);
	}
	if (shape == GimmickPlaneShape || shape == GimmickCarpShape || shape == GimmickMikoshiShape) {
		p = GimmickRotateZ(p, {0, 2, 0}, pose.roll);
		return GimmickRotateX(p, {0, 2, 0}, -pose.pitch);
	}
	if (shape == GimmickSparkShape) {
		const float c = std::cos(pose.spin), s = std::sin(pose.spin);
		const Vec d = p - Vec{0, 2.4f, 0};
		return Vec{0, 2.4f, 0} + Vec{d.x * c - d.y * s, d.x * s + d.y * c, d.z};
	}
	if (shape == GimmickSheetShape)
		return GimmickRotateX(p, {0, 0, 0}, -pose.pitch);
	// ヘリコプター: 回転翼だけが軸の周りを回り、全体は進む向きへ少し前に傾く
	if (shape == GimmickHeliShape) {
		if (p.y > GimmickRotorY - .4f) {
			const float c = std::cos(pose.spin), s = std::sin(pose.spin);
			p = {p.x * c - p.z * s, p.y, p.x * s + p.z * c};
		}
		p = GimmickRotateZ(p, {0, 2, 0}, pose.roll);
		return GimmickRotateX(p, {0, 2, 0}, pose.pitch);
	}
	// 戦闘: ハンマーは柄の根もとを支点に前へ振り下ろし、ハートはゆっくり回る
	if (shape == BattleHammerShape)
		return GimmickRotateX(p, {0, .4f, 0}, pose.pitch);
	// 剣は柄の根もとを軸に左右へ振る (spin)・ばねは縮む (squash)
	if (shape == BattleSwordShape) {
		const float c = std::cos(pose.spin), s = std::sin(pose.spin);
		const Vec d = p - Vec{0, 0, -1.f};
		return Vec{0, 0, -1.f} + Vec{d.x * c + d.z * s, d.y, -d.x * s + d.z * c};
	}
	// 消しゴムは前後にこする (spin をずらす量に使う)・だるまは揺れる (roll)
	if (shape == BattleEraserShape)
		return {p.x, p.y, p.z + pose.spin};
	if (shape == BattleDarumaShape)
		return GimmickRotateZ(p, {0, 0, 0}, pose.roll);
	if (shape == BattleSpringShape) {
		const float k = 1 - pose.squash;
		return {p.x * (1 + .3f * pose.squash), p.y * k, p.z * (1 + .3f * pose.squash)};
	}
	if (shape == BattleHeartShape) {
		const float c = std::cos(pose.spin), s = std::sin(pose.spin);
		return {p.x * c - p.z * s, p.y, p.x * s + p.z * c};
	}
	if (shape == GimmickDropShape) {
		float wide = 1 / std::sqrt(std::max(.2f, 1 - pose.squash));
		return {p.x * wide, p.y * (1 - pose.squash), p.z * wide};
	}
	return p;
}

const GimmickShapeData& GimmickShapeInfo(int shape) {
	// GimmickBallShape (20) から GimmickHeliShape (26) の順。それ以外の番号はしずく (GimmickDropShape) として扱う
	static const GimmickShapeData table[] = {
	    {{GimmickBallRadius, 2 * GimmickBallRadius, GimmickBallRadius},
	     {{0, GimmickBallRadius, 0}, 1.5f},
	     GimmickInsideBall},                                            // 玉
	    {{1.6f, 6.8f, 5.6f}, {{0, 2.8f, -.6f}, 1.f}, GimmickInsideGun}, // 水鉄砲
	    {{GimmickDominoHalfX, GimmickDominoHeight, GimmickDominoHalfZ},
	     {{0, GimmickDominoHeight * .5f, 0}, 1.f},
	     GimmickInsideDomino},                                           // ドミノ
	    {{3.8f, 2.7f, 4.5f}, {{0, 2.1f, .8f}, .5f}, GimmickInsidePlane}, // 紙飛行機
	    {{3.6f, 1.2f, 5.4f}, {{0, .5f, 0}, .45f}, GimmickInsideSheet},   // 流れる膜
	    {{2.1f, 6, 2.1f}, {{0, 2.1f, 0}, 1.6f}, GimmickInsideDrop},      // しずく
	    {{GimmickRotorReach, GimmickRotorY + .4f, GimmickRotorReach},
	     {{0, 2, .3f}, 1.3f},
	     GimmickInsideHeli},                                                                      // ヘリコプター
	    {{1.6f, 3.3f, 4.6f}, {{0, 2, .5f}, .5f, {0, 2, -2.6f}, {0, 2, 3.2f}}, GimmickInsideCarp}, // こいのぼり
	    {{2.5f, 4.9f, 2.5f}, {{0, 2.4f, 0}, 1.f}, GimmickInsideSpark},                            // 電気の玉
	    {{GimmickMikoshiCrossX + .5f, GimmickMikoshiTop, GimmickMikoshiPoleZ + .5f},
	     {{0, 2.4f + GimmickMikoshiLift, 0}, .5f},
	     GimmickInsideMikoshi},                                                                           // おみこし
	    {{GimmickKomaRadius, GimmickKomaTop, GimmickKomaRadius}, {{0, 2.f, 0}, .45f}, GimmickInsideKoma}, // こま
	    {{2.2f, 5.1f, 2.3f}, {{0, 2.f, 0}, .5f}, LifeInsideHydrant},
	    {{2.3f, 3.3f, 3.2f}, {{0, 1.6f, 0}, .6f}, BattleInsideCar},    // 戦闘: 車
	    {{2.2f, 6.4f, 1.4f}, {{0, 5.2f, 0}, 1.f}, BattleInsideHammer}, // 戦闘: ハンマー
	    {{3.f, 6.f, 3.5f}, {{0, 3.f, 1.8f}, .5f}, BattleInsideShield}, // 戦闘: 盾
	    {{3.4f, 6.3f, 1.2f}, {{0, 3.f, 0}, .8f}, BattleInsideHeart},
	    {{1.9f, 2.8f, 7.5f}, {{0, 2.2f, 1.f}, .4f}, BattleInsideSword}, // 能力: 剣
	    {{2.3f, 4.8f, 2.3f}, {{0, 2.2f, 0}, .5f}, BattleInsideSpring},  // 能力: ばね
	    {{1.5f, 5.f, 4.9f}, {{0, 2.f, -1.2f}, .8f}, BattleInsideVacuum},
	    {{2.7f, 6.3f, 1.2f}, {{0, 2.6f, 0}, .8f}, BattleInsideShogi},
	    {{2.9f, 2.6f, 1.5f}, {{0, 1.3f, 0}, .8f}, BattleInsideEraser}, // 能力: 消しゴム
	    {{2.2f, 6.1f, 2.2f},
	     {{0, 2.1f, 0}, 1.1f},
	     BattleInsideDaruma}}; // 能力: だるま                                                                   // 能力: 将棋の駒                                                                // 能力: 掃除機                                                                    // 戦闘: ハート                                                                     // 消火栓 (戦闘モードと同じ形)                               // こま
	static_assert(BattleDarumaShape - GimmickBallShape + 1 == int(std::size(table)), "形の番号と表の行数をそろえる");
	const int index = shape - GimmickBallShape;
	return table[index >= 0 && index < int(std::size(table)) ? index : GimmickDropShape - GimmickBallShape];
}

int WeaponShapeGrid::PieceAt(Vec p) const {
	const int x = int(std::floor((p.x - lo.x) / cell)), y = int(std::floor((p.y - lo.y) / cell)),
	          z = int(std::floor((p.z - lo.z) / cell));
	if (piece.empty() || x < 0 || y < 0 || z < 0 || x >= nx || y >= ny || z >= nz)
		return -1;
	return int(piece[size_t((z * ny + y) * nx + x)]) - 1;
}

bool WeaponShapeGrid::Inside(Vec p) const {
	const int x = int(std::floor((p.x - lo.x) / cell)), y = int(std::floor((p.y - lo.y) / cell)),
	          z = int(std::floor((p.z - lo.z) / cell));
	if (x < 0 || y < 0 || z < 0 || x >= nx || y >= ny || z >= nz)
		return false;
	return fill[size_t((z * ny + y) * nx + x)] != 0;
}

std::vector<WeaponShapeGrid>& WeaponShapeGrids() {
	static std::vector<WeaponShapeGrid> grids;
	return grids;
}

const WeaponShapeGrid* WeaponShapeOf(int shape) {
	const auto& grids = WeaponShapeGrids();
	const int i = shape - WeaponShapeFirst;
	return i >= 0 && i < int(grids.size()) ? &grids[size_t(i)] : nullptr;
}

GimmickBounds GimmickShapeBounds(int shape) {
	if (const auto* w = WeaponShapeOf(shape))
		return w->bounds;
	return GimmickShapeInfo(shape).bounds;
}

Vec WeaponShapePose(int shape, Vec p, const GimmickPose& pose) {
	const auto* g = WeaponShapeOf(shape);
	if (!g)
		return p;
	return WeaponShapePoseAs(shape, g->PieceAt(p), p, pose);
}

Vec WeaponShapePoseAs(int shape, int index, Vec p, const GimmickPose& pose) {
	const auto* g = WeaponShapeOf(shape);
	if (!g)
		return p;
	if (index >= 0 && index < int(g->pieces.size())) {
		const auto& w = g->pieces[size_t(index)];
		const float side = p.x < 0 ? -1.f : 1.f;
		const Vec pv{w.pivot.x * side, w.pivot.y, w.pivot.z};
		const Vec d = p - pv;
		switch (w.motion) {
		case 1: {
			const float a = pose.roll * side, c = std::cos(a), s = std::sin(a);
			p = pv + Vec{d.x * c - d.y * s, d.x * s + d.y * c, d.z};
			break;
		}
		case 2: {
			const float c = std::cos(pose.spin), s = std::sin(pose.spin);
			p = pv + Vec{d.x * c - d.z * s, d.y, d.x * s + d.z * c};
			break;
		}
		case 3:
			p.y = pv.y + d.y * (1 - .25f * std::max(0.f, pose.tip));
			break;
		case 4: {
			const float k = 1 + .18f * pose.pitch;
			p = pv + d * k;
			break;
		}
		case 5:
			p.y += .12f * pose.tip * g->cell * 4;
			break;
		case 6: {
			// 振り下ろす: 支点 (鏡に映さない) の左右の軸のまわりに、上を前へ倒す
			const Vec q = p - w.pivot;
			const float c = std::cos(pose.swing), s = std::sin(pose.swing);
			p = w.pivot + Vec{q.x, q.y * c - q.z * s, q.y * s + q.z * c};
			break;
		}
		case 7: {
			// 斜めにはばたく: 前後から上へ傾けた軸 n のまわりに回す (ロドリゲスの回転)
			const Vec n{0, std::sin(SdfStrokeTilt), std::cos(SdfStrokeTilt)};
			const float a = pose.roll * side, c = std::cos(a), s = std::sin(a);
			const Vec nd{n.y * d.z - n.z * d.y, n.z * d.x - n.x * d.z, n.x * d.y - n.y * d.x};
			const float dot = n.x * d.x + n.y * d.y + n.z * d.z;
			p = pv + d * c + nd * s + n * (dot * (1 - c));
			break;
		}
		case 8: {
			// かむ: 支点の左右の軸のまわりに、前を上へ開く (tip は -1..1 でゆっくり行き来する)
			const Vec q = p - w.pivot;
			const float a = -(SdfChompRest + SdfChompWide * (.5f + .5f * pose.tip));
			const float c = std::cos(a), s = std::sin(a);
			p = w.pivot + Vec{q.x, q.y * c - q.z * s, q.y * s + q.z * c};
			break;
		}
		case 9: {
			// プロペラ: 支点の前後の軸のまわりに回る
			const float c = std::cos(pose.spin), s = std::sin(pose.spin);
			p = pv + Vec{d.x * c - d.y * s, d.x * s + d.y * c, d.z};
			break;
		}
		case 10: {
			// 歩く足: 腰 (支点) の左右の軸のまわりに前後へ振る。左右の足は逆に
			const float a = .5f * std::sin(pose.walk) * side, c = std::cos(a), s = std::sin(a);
			p = pv + Vec{d.x, d.y * c - d.z * s, d.y * s + d.z * c};
			break;
		}
		case 11:
			// 突き出すこぶし: 前へまっすぐ出す (右と左で少しずらす)
			p.z += pose.punch * g->cell * 9 * (side > 0 ? 1.f : .8f);
			break;

		default:
			break;
		}
	}
	const float k = pose.squash;
	p = {p.x * (1 + .4f * k), p.y * (1 + .15f * k), p.z * (1 - k)};
	return p * pose.scale;
}

bool GimmickInside(int shape, Vec p) {
	if (const auto* w = WeaponShapeOf(shape))
		return w->Inside(p);
	return GimmickShapeInfo(shape).inside(p);
}

GimmickCore GimmickShapeCore(int shape) {
	if (const auto* w = WeaponShapeOf(shape))
		return w->core;
	return GimmickShapeInfo(shape).core;
}

float GimmickPathLength(const std::vector<Vec>& path) {
	float total = 0;
	for (size_t i = 1; i < path.size(); ++i)
		total += Length(path[i] - path[i - 1]);
	return total;
}

Vec GimmickPathPoint(const std::vector<Vec>& path, float s, Vec* direction) {
	if (path.empty())
		return {};
	if (path.size() == 1) {
		if (direction)
			*direction = {0, 0, 1};
		return path[0];
	}
	for (size_t i = 1; i < path.size(); ++i) {
		Vec a = path[i - 1], b = path[i];
		float length = Length(b - a);
		if (s <= length || i + 1 == path.size()) {
			if (direction)
				*direction = length > 1e-4f ? (b - a) * (1 / length) : Vec{0, 0, 1};
			return a + (b - a) * (std::clamp(s, 0.f, length) / std::max(length, 1e-4f));
		}
		s -= length;
	}
	return path.back();
}

Vec GimmickPathHeading(const std::vector<Vec>& path, float s) {
	Vec d;
	GimmickPathPoint(path, s, &d);
	Vec flat{d.x, 0, d.z};
	if (Length(flat) > .05f)
		return Unit(flat);
	for (float k = 4; k < 200; k += 4) {
		Vec ahead;
		GimmickPathPoint(path, s + k, &ahead);
		flat = {ahead.x, 0, ahead.z};
		if (Length(flat) > .05f)
			return Unit(flat);
		GimmickPathPoint(path, s - k, &ahead);
		flat = {ahead.x, 0, ahead.z};
		if (Length(flat) > .05f)
			return Unit(flat);
	}
	return {0, 0, 1};
}

float GimmickAim(float clock) {
	float u = std::fmod(clock / GimmickAimPeriod, 1.f);
	return u < .5f ? u * 2 : 2 - u * 2;
}

std::vector<bool>
    GimmickPinsDown(const std::vector<Vec>& pins, float lateral, float ballRadius, float pinRadius, float spacing) {
	std::vector<bool> down(pins.size());
	for (size_t i = 0; i < pins.size(); ++i)
		down[i] = std::abs(pins[i].z - lateral) < ballRadius * GimmickPinHitShare + pinRadius;
	for (int round = 0; round < 4; ++round)
		for (size_t i = 0; i < pins.size(); ++i) {
			if (!down[i])
				continue;
			const float side = pins[i].z - lateral;
			for (size_t k = 0; k < pins.size(); ++k) {
				if (down[k])
					continue;
				Vec d = pins[k] - pins[i];
				if (d.x > 0 && Length(d) < spacing * GimmickPinChain && d.z * side >= -.01f)
					down[k] = true;
			}
		}
	return down;
}

float GlidePitchFor(float forward) {
	return GlidePitchRest +
	       (forward > 0 ? (GlidePitchDive - GlidePitchRest) * forward : (GlidePitchRest - GlidePitchClimb) * forward);
}

float GlideSpeedStep(float speed, float pitch, float dt) {
	speed += (-GlideGravity * std::sin(pitch) - GlideDrag * (speed - GlideCruise)) * dt;
	return std::clamp(speed, GlideMinSpeed, GlideMaxSpeed);
}

Vec WirePoint(Vec a, Vec b, float t) {
	const float length = Length(b - a);
	Vec p = a + (b - a) * t;
	p.y -= length * WireSag * 4 * t * (1 - t);
	return p;
}

int WireChoose(const std::vector<Vec>& directions, Vec wish, float least) {
	int best = -1;
	float score = least;
	for (size_t i = 0; i < directions.size(); ++i) {
		const float d = Dot(directions[i], wish);
		if (d > score) {
			score = d;
			best = int(i);
		}
	}
	return best;
}

float MikoshiBounce(float age) {
	const float u = std::fmod(age, MikoshiBeat) / MikoshiBeat;
	return std::sin(3.1415927f * u);
}

Vec KomaReflect(Vec heading, Vec normal) {
	normal.y = 0;
	if (Length(normal) < 1e-4f)
		return heading * -1.f;
	normal = Unit(normal);
	Vec out = heading - normal * (2 * Dot(heading, normal));
	out.y = 0;
	return Length(out) > 1e-4f ? Unit(out) : heading * -1.f;
}

bool HoseLaunch(Vec origin, Vec target, bool high, Vec& velocity, float& flight) {
	const Vec delta = target - origin;
	const float d2 = Dot(delta, delta), g = HydrantGravity, v = HydrantJetSpeed;
	const float a = v * v - g * delta.y, disc = a * a - g * g * d2;
	if (d2 < 1e-6f || disc < 0 || a <= 0)
		return false;
	const float root = std::sqrt(disc), t2 = high ? 2 * (a + root) / (g * g) : 2 * d2 / (a + root);
	flight = std::sqrt(std::max(t2, 1e-6f));
	velocity = (delta + Vec{0, .5f * g * flight * flight, 0}) * (1 / flight);
	return true;
}

} // namespace Game::Chrono
