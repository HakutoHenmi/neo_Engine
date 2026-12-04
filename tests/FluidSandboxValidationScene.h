#pragma once
#include "../Game/Scenes/GameScene.h"
#include "../Game/Editor/EditorUI.h"
#include "../Engine/Time/TimeManager.h"
#include "../externals/DirectXTex/DirectXTex.h"
#include <filesystem>
#include <fstream>
#include <stdexcept>

// Opt-in integration scene; never saves editor assets or modifies game settings.
class FluidSandboxValidationScene final : public Game::GameScene {
	Engine::WindowDX* window_ = nullptr;
	unsigned frames_ = 0;
	bool passed_ = true;
	std::ofstream report_;
	void Check(bool condition, const char* message);
	void Capture(const wchar_t* path);

public:
	void Initialize(Engine::WindowDX* window, const Engine::SceneParameters& params) override;
	void Update() override;
	void Draw() override;
};
