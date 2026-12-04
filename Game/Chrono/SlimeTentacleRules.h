// SlimeTentacleRules.h
// スライムの取り込みの触手の形 (太さと、伸びて縮む曲線)。
#pragma once
#include "SlimeLifeRules.h"

namespace Game::Chrono {
// 取り込みが確定する時点 (時間の割合) と、触手の分割数
inline constexpr float LifeTentacleCapturePhase = .60f;
inline constexpr int LifeTentacleSegments = 28;
// 触手の太さ (根元から先へ細くなる)
float LifeTentacleRadius(float mass, float along);
// 触手の along (0: 根元, 1: 先) の位置。伸びて対象をつかみ、確定後は縮んで戻る (3 次ベジェに揺れを足す)
Vec LifeTentaclePoint(const LifeBody& body, const SlimeRecipe& recipe, const LifeGrab& grab, size_t index, float along);
} // namespace Game::Chrono
