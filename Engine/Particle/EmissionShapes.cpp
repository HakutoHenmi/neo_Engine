// EmissionShapes.cpp
// 球と円錐からパーティクルを出すときの位置と向き。
#include "EmissionShapes.h"

namespace Engine {

void SphereEmission::Shape(
    const EmissionShapeParams& params, EmissionRandom random, Vector3& position, Vector3& velocity) const {
	const float theta = random(0, 3.14159265f * 2.0f);
	const float phi = std::acos(random(-1.0f, 1.0f));
	const float r = params.radius * std::pow(random(0.0f, 1.0f), 1.0f / 3.0f);
	const Vector3 offset = {
	    r * std::sin(phi) * std::cos(theta), r * std::sin(phi) * std::sin(theta), r * std::cos(phi)};
	position.x += offset.x;
	position.y += offset.y;
	position.z += offset.z;
	velocity.x += offset.x * 0.5f;
	velocity.y += offset.y * 0.5f;
	velocity.z += offset.z * 0.5f;
}

void ConeEmission::Shape(
    const EmissionShapeParams& params, EmissionRandom random, Vector3& position, Vector3& velocity) const {
	const float angle = random(0, params.angle);
	const float theta = random(0, 3.14159265f * 2.0f);
	const float r = params.radius * std::tan(angle);
	Vector3 dir = {r * std::cos(theta), 1.0f, r * std::sin(theta)};
	const float len = std::sqrt(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z);
	dir.x /= len;
	dir.y /= len;
	dir.z /= len;
	const float speed = std::sqrt(velocity.x * velocity.x + velocity.y * velocity.y + velocity.z * velocity.z);
	velocity = {dir.x * speed, dir.y * speed, dir.z * speed};
	const float baseR = params.radius * std::sqrt(random(0, 1));
	position.x += baseR * std::cos(theta);
	position.z += baseR * std::sin(theta);
}

const IEmissionShape& EmissionShapeFor(EmissionShape shape) {
	static const PointEmission point;
	static const SphereEmission sphere;
	static const ConeEmission cone;
	// EmissionShape の順の表
	static const IEmissionShape* const table[] = {&point, &sphere, &cone};
	const size_t index = static_cast<size_t>(shape);
	return *table[index < std::size(table) ? index : 0];
}

} // namespace Engine
