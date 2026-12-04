// SlimeLifeShared.h
// スライムの生活 (SlimeLife*.cpp) の色・数字の文字・武器の形のメッシュと粒の並び。
#pragma once
#include "ChronoSystemInternal.h"
#include "../Chrono/RoomRules.h"
#include "../Chrono/DevourAnimation.h"
#include <map>

namespace Game {

// スライムの色を描画用の色にする / 数値を小数 1 桁の文字列にする
inline Engine::Vector4 LifeColor(const SlimeColor& color) {
	auto rgb = color.ToRGB();
	return {rgb.x, rgb.y, rgb.z, 1};
}
inline std::string LifeNumber(float value) {
	char text[32];
	snprintf(text, sizeof(text), "%.1f", value);
	return text;
}
// 子分の縁取りと印の色 (元気なら水色、体力が減るほど赤くなる)
inline Engine::Vector4 LifeChildTint(const LifeBody& child) {
	float health = std::clamp(child.health / std::max(1.f, child.maxHealth) * 1.5f - .2f, 0.f, 1.f);
	return {1 + (.35f - 1) * health, .3f + (1 - .3f) * health, .2f + (.95f - .2f) * health, 1};
}
// 武器の形のメッシュ (1: ハンマー, 2: 剣, それ以外: 飛行機)
inline const Engine::FluidShape::Mesh& LifeWeaponMesh(int shape) {
	// 武器のメッシュは一度だけ読み込んで使い回す
	static const Engine::FluidShape::Mesh hammer("Resources/Models/SlimeLife/hammer.obj"),
	    sword("Resources/Models/SlimeLife/sword.obj"), plane("Resources/Models/SlimeLife/plane.obj");
	return shape == 1 ? hammer : shape == 2 ? sword : plane;
}
// 形ごとの粒子の配置 (0: 球、4: タイヤ、5: 消火栓、それ以外は武器のメッシュ) を作って使い回す
inline const std::vector<Engine::FluidShape::Point>& LifeCloud(int shape, uint32_t count) {
	using namespace Engine::FluidShape;
	// 形と粒子数ごとの点の配置のキャッシュ
	static std::map<std::pair<int, uint32_t>, std::vector<Point>> cache;
	auto key = std::make_pair(shape, count);
	auto found = cache.find(key);
	if (found != cache.end())
		return found->second;
	// 20〜25: 部屋のギミックの形 (ボール・水鉄砲・ドミノ・紙飛行機・流れる膜・しずく)
	if (Chrono::GimmickShape(shape)) {
		std::vector<Point> points;
		points.reserve(count);
		const auto box = Chrono::GimmickShapeBounds(shape);
		for (uint32_t i = 1; points.size() < count; ++i) {
			Point p{(Halton(i, 2) * 2 - 1) * box.x, Halton(i, 3) * box.y, (Halton(i, 5) * 2 - 1) * box.z};
			if (Chrono::GimmickInside(shape, {p.x, p.y, p.z}))
				points.push_back(p);
		}
		std::stable_sort(points.begin(), points.end(), [](Point a, Point b) { return Morton(a) < Morton(b); });
		return cache.emplace(key, std::move(points)).first->second;
	}
	// 0: 楕円体の中に置く
	if (shape == 0)
		return cache.emplace(key, Sample(nullptr, count)).first->second;
	// 4: タイヤの形の中に Halton 列で点を置き、Morton 順に並べる
	if (shape == 4) {
		std::vector<Point> points;
		points.reserve(count);
		for (uint32_t i = 1; points.size() < count; ++i) {
			Point p{
			    (Halton(i, 2) * 2 - 1) * LifeTireTube, Halton(i, 3) * LifeTireRadius * 2,
			    (Halton(i, 5) * 2 - 1) * LifeTireRadius};
			if (LifeInsideTire({p.x, p.y, p.z}))
				points.push_back(p);
		}
		std::stable_sort(points.begin(), points.end(), [](Point a, Point b) { return Morton(a) < Morton(b); });
		return cache.emplace(key, std::move(points)).first->second;
	}
	// 5: 消火栓の形の中に点を置く
	if (shape == 5) {
		std::vector<Point> points;
		points.reserve(count);
		for (uint32_t i = 1; points.size() < count; ++i) {
			Point p{(Halton(i, 2) * 2 - 1) * 2.2f, Halton(i, 3) * 5.1f, (Halton(i, 5) * 2 - 1) * 2.2f};
			if (LifeInsideHydrant({p.x, p.y, p.z}))
				points.push_back(p);
		}
		std::stable_sort(points.begin(), points.end(), [](Point a, Point b) { return Morton(a) < Morton(b); });
		return cache.emplace(key, std::move(points)).first->second;
	}
	// 6: 信号機の形の中に点を置く
	// 7: 掃除機、8: バネの形の中に点を置く
	if (shape == 7) {
		std::vector<Point> points;
		points.reserve(count);
		for (uint32_t i = 1; points.size() < count; ++i) {
			Point p{
			    (Halton(i, 2) * 2 - 1) * DevourVacuumHalf, Halton(i, 3) * DevourVacuumTop,
			    DevourVacuumBack + Halton(i, 5) * (DevourVacuumFront - DevourVacuumBack)};
			if (DevourInsideVacuum({p.x, p.y, p.z}) &&
			    (!DevourVacuumBody({p.x, p.y, p.z}) || Halton(i, 7) < DevourVacuumBodyDensity))
				points.push_back(p);
		}
		std::stable_sort(points.begin(), points.end(), [](Point a, Point b) { return Morton(a) < Morton(b); });
		return cache.emplace(key, std::move(points)).first->second;
	}
	if (shape == 8) {
		std::vector<Point> points;
		points.reserve(count);
		for (uint32_t i = 1; points.size() < count; ++i) {
			Point p{
			    (Halton(i, 2) * 2 - 1) * DevourSpringPlateRadius, Halton(i, 3) * DevourSpringHeight,
			    (Halton(i, 5) * 2 - 1) * DevourSpringPlateRadius};
			if (DevourInsideSpring({p.x, p.y, p.z}))
				points.push_back(p);
		}
		std::stable_sort(points.begin(), points.end(), [](Point a, Point b) { return Morton(a) < Morton(b); });
		return cache.emplace(key, std::move(points)).first->second;
	}
	if (shape == 6) {
		std::vector<Point> points;
		points.reserve(count);
		for (uint32_t i = 1; points.size() < count; ++i) {
			Point p{(Halton(i, 2) * 2 - 1) * 2.3f, Halton(i, 3) * SignalHeight, (Halton(i, 5) * 2 - 1) * 1.2f};
			if (LifeInsideSignal({p.x, p.y, p.z}))
				points.push_back(p);
		}
		std::stable_sort(points.begin(), points.end(), [](Point a, Point b) { return Morton(a) < Morton(b); });
		return cache.emplace(key, std::move(points)).first->second;
	}
	// それ以外: 武器のメッシュの中に点を置く
	return cache.emplace(key, Sample(&LifeWeaponMesh(shape), count)).first->second;
}
// 現在の行動 (吸収と回復) にかかる時間
inline float LifeDuration(const LifeBody& body, const SlimeRecipe& recipe) {
	return body.action == LifeAction::Engulf ? recipe.AbsorbDuration() : body.restoreDuration;
}

} // namespace Game
