// CinematicRules.h
// ムービーのカメラの計算 (緩急・構図の補間・注視・全体を収める構図)。
#pragma once
#include "ChronoRules.h"
namespace Game::Chrono {
// start〜end の間をなめらかに 0〜1 にする
float ShotEase(float age, float start, float end);
// カメラの姿勢 (位置・回転・画角)
struct CinematicPose {
	Vec at{}, rotation{};
	float fov = 1.13f;
};
// 2 つの構図を補間する (回転は近い向きで回す)
CinematicPose BlendShot(CinematicPose a, CinematicPose b, float t);
// 位置から注視点を向く構図
CinematicPose AimShot(Vec at, Vec focus, float fov);
// モデル全体の角が収まるよう合わせ、上下の黒帯と下の字幕の分の余白を取る
CinematicPose FrameShot(Bounds bounds, Vec outward, float fov, float aspect);
} // namespace Game::Chrono
