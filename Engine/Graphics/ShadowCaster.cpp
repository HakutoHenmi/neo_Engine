// ShadowCaster.cpp
// シェーダーの名前から、不透明な影を落とす描き方かを決める。
#include "ShadowCaster.h"

namespace Engine {

bool CastsOpaqueShadow(std::string_view shader) {
	// 部屋の天井と照明器具は光を遮らない
	if (shader == "LowpolyNoShadow" || shader == "CraftBackdrop")
		return false;
	for (auto effect :
	     {"2D",
	      "Distortion",
	      "Particle",
	      "ParticleAdditive",
	      "ParticleInstanced",
	      "ProceduralSmoke",
	      "ProceduralSmokeAdditive",
	      "ProceduralSmokeInstanced",
	      "SlimeBeam",
	      "EnergyBeam",
	      "EnergyCylinder",
	      "HordeEffect",
	      "DomainFill",
	      "DomainGlow",
	      "PileMeteor",
	      "LiquidTrail",
	      "Hologram",
	      "ForceField",
	      "Reflection",
	      "Glass",
	      "EmissiveGlow",
	      "SlimeNoFace",
	      "SlimeNoFaceNoDepth"})
		if (shader == effect)
			return false;
	return true;
}

} // namespace Engine
