#pragma once
#include "../Game/Scenes/GameScene.h"
#include "../Game/Editor/EditorUI.h"
#include "../Game/Systems/PhysicsSystem.h"
#include <filesystem>
#include <fstream>
#include <stdexcept>

// Exercises the production physics system and actual editor Play in both scene modes.
// All fixture writes stay in ignored tests/out, with no user-scene saves.
class RigidbodyValidationScene final : public Game::GameScene {
	bool chrono_;
	bool passed_ = true;
	unsigned frame_ = 0;
	std::ofstream report_;
	void Check(bool condition, const char* message);
	void TestPhysics();

public:
	explicit RigidbodyValidationScene(bool chrono = true) : chrono_(chrono) {}
	void Initialize(Engine::WindowDX* window, const Engine::SceneParameters& params) override;
	void Update() override;
};
