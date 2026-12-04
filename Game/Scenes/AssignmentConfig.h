// AssignmentConfig.h
// 評価課題デモ (AssignmentScene) の設定: Resources/Data/assignment.json の素材・パーティクルの発生源・
// 開始時の値・戦闘の値を読み込む。
#pragma once
#include "../../Engine/Particle/GPUParticle.h"
#include "../../Engine/Math/Matrix4x4.h"
#include "../Data/GameData.h"
#include <DirectXMath.h>
#include <string>
#include <vector>

namespace Game {
namespace AssignmentConfig {
// assignment.json の中身 (素材・パーティクルの発生源・開始時の値・戦闘の値)
struct AssignmentData {
	std::string sword, swordTexture, enemy, enemyTexture, particleModel, particleTexture, mutant;
	std::vector<std::string> mutantAnimations, mutantTextures;
	int materialCount = 0;
	uint32_t cpuParticles = 0, gpuParticles = 0;
	std::vector<Engine::GPUParticleEmitterData> emitters;
	int playerHp = 0, enemyHp = 0;
	Engine::Vector3 enemyPosition{}, enemyScale{};
	float cameraDistance = 0, cameraPitch = 0;
	std::string animation;
	float noticeRange = 0, loseRange = 0, attackRange = 0, attackFacing = 0;
	float enemyAttackRange = 0, enemyHitRange = 0, enemyWindup = 0, enemyCooldown = 0;
	int attackDamage = 0, enemyDamage = 0, enemyGuardedDamage = 0;
};
// assignment.json を読み込む (最初に使われたときに 1 回だけ)
const AssignmentData& Config();
} // namespace AssignmentConfig
} // namespace Game
