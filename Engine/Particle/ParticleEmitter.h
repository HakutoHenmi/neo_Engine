#pragma once

#include "EmissionShapes.h"
#include "Particle.h"
#include <string>
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 26819)
#endif
#include "../ThirdParty/nlohmann/json.hpp"
#ifdef _MSC_VER
#pragma warning(pop)
#endif

namespace Engine {

// パーティクルの発生源の設定 (放出の数・形・速さ・色・大きさなど)。エディタで編集し、保存する
struct EmitterParams {
	std::string name = "Default Emitter";

	// 放出
	float emitRate = 10.0f; // 1 秒あたりの粒子数
	int burstCount = 0;

	// Shape
	EmissionShape shape = EmissionShape::Point;
	float shapeRadius = 1.0f; // SphereやConeの底面半径
	float shapeAngle = 0.5f;  // Coneの広がり角 (ラジアン)

	// 位置・回転・大きさ
	Vector3 position{0, 0, 0};

	// 寿命
	float lifeTime = 1.0f;
	float lifeTimeVariance = 0.2f;

	// 速度
	Vector3 startVelocity{0, 1, 0};
	Vector3 velocityVariance{0.5f, 0.5f, 0.5f};

	// 加速度と物理
	Vector3 acceleration{0, -9.8f, 0};
	float damping = 0.0f; // 速度の減衰(空気抵抗など)

	// 大きさ
	Vector3 startSize{1, 1, 1};
	Vector3 startSizeVariance{0, 0, 0};
	Vector3 endSize{0, 0, 0};
	Vector3 endSizeVariance{0, 0, 0};

	// 色
	Vector4 startColor{1, 1, 1, 1};
	Vector4 endColor{1, 1, 1, 0};

	// 回転
	Vector3 startRotation{0, 0, 0};
	Vector3 angularVelocity{0, 0, 0};
	Vector3 angularVelocityVariance{0, 0, 0};

	// 描画
	std::string meshPath = "Resources/Models/plane.obj"; // 放出するメッシュ
	std::string texturePath = "Resources/Textures/uvChecker.png";
	std::string shaderName = ""; // 空なら既定のもの
	bool useBillboard = true;
	bool isAdditive = false; // 加算合成

	// UVアニメーション
	bool useUvAnim = false;
	int uvAnimCols = 1;
	int uvAnimRows = 1;
	float uvAnimFps = 10.0f;
};

// 設定に従ってパーティクルを放出し、動かして描く発生源
class ParticleEmitter {
public:
	void Initialize(Renderer& renderer, const std::string& name = "Emitter");
	void Update(float dt);
	void Draw(const Camera& cam);

	void EmitBurst(int count);

	bool SaveToJson(const std::string& path);
	bool LoadFromJson(const std::string& path);

	EmitterParams params;

	// 制御用
	bool isPlaying = true;

private:
	ParticleSystem particleSystem_;
	Renderer* renderer_ = nullptr;
	float emitTimer_ = 0.0f;
	std::string currentTexturePath_;
	bool currentBillboard_ = true;

	void ApplySystemSettings();
	static float RandomFloat(float min, float max);
	Vector3 RandomVector3(const Vector3& base, const Vector3& variance);
};

} // namespace Engine
