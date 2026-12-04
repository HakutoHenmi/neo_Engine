#pragma once
#include "../Engine/Scene/IScene.h"
#include "../Engine/Graphics/Renderer.h"
#include "../Engine/Camera/Camera.h"
#include "../Engine/Time/TimeManager.h"
#include <stdexcept>
#include <fstream>

// Opt-in Debug/Development integration smoke scene. No asset/editor saves, no input
// automation. Exercises actual D3D12 initialization, emission, solve and draw.
class FluidValidationScene final : public Engine::IScene {
	Engine::Camera camera_;
	Engine::Renderer* renderer_ = nullptr;
	unsigned frame_ = 0;

public:
	void Initialize(Engine::WindowDX*, const Engine::SceneParameters&) override;
	void Update() override;
	void Draw() override;
};
