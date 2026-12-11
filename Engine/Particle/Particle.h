#pragma once
#include <string>
#include <vector>

#include "../Camera/Camera.h"
#include "../Core/ObjectPool.h"
#include "../Math/Matrix4x4.h"
#include "../Graphics/Renderer.h"
#include "../Math/Transform.h"
#include "../Core/WindowDX.h"

namespace Engine {

// CPU パーティクル 1 粒の状態 (位置・速さ・大きさ・色・寿命)
struct Particle {
	Vector3 pos{};
	Vector3 vel{};
	Vector3 acceleration{};

	Vector3 startScale{1, 1, 1};
	Vector3 endScale{0, 0, 0};
	Vector3 scale{1, 1, 1};

	Vector4 startColor{1, 1, 1, 1};
	Vector4 endColor{1, 1, 1, 0};
	Vector4 color{1, 1, 1, 1};

	float life = 1.0f;
	float age = 0.0f;

	float damping = 0.0f; // 摩擦・空気抵抗

	// 回転制御用
	Vector3 rotation{}; // 現在の回転角 (ラジアン)
	Vector3 angVel{};   // 回転速度
};

// CPU でパーティクルを動かし、インスタンス描画でまとめて描く
class ParticleSystem {
public:
	// texturePath は任意。存在する png を指定してください（例: "Resources/Textures/uvChecker.png"）
	// useBillboard が true ならパーティクルをカメラへ向ける。
	void Initialize(
	    Renderer& renderer, size_t maxCount = 1000, const std::string& meshPath = "Resources/Models/plane.obj",
	    const std::string& texturePath = "Resources/Textures/uvChecker.png", bool sRGB = true,
	    bool useBillboard = true);

	void Update(float dt);
	void Draw(const Camera& cam);
	void Draw(
	    const Camera& cam, const std::string& shaderName, bool useUvAnim = false, int uvCols = 1, int uvRows = 1,
	    float uvFps = 10.0f);

	void Clear();
	size_t ActiveCount() const {
		return particles_.ActiveCount();
	}

	// angVel は回転速度、damping は速度の減衰率。
	void Emit(
	    const Vector3& pos, const Vector3& vel, const Vector3& acceleration, const Vector3& startScale,
	    const Vector3& endScale, const Vector4& startColor, const Vector4& endColor, float life,
	    const Vector3& angVel = {0, 0, 0}, float damping = 0.0f);

private:
	Renderer* renderer_ = nullptr;

	Renderer::MeshHandle mesh_ = 0;
	Renderer::TextureHandle tex_ = 0;

	// 生存中の粒だけを走査し、放出は空きを O(1) で取り出す (Object Pool)。
	ObjectPool<Particle> particles_;

	// ビルボードを使用するかどうか
	bool useBillboard_ = true;
};

} // namespace Engine
