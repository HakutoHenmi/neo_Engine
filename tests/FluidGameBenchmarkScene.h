#pragma once
#include "../Game/Scenes/GameScene.h"
#include "../Engine/Core/NetworkProfiler.h"
#include <array>
#include <algorithm>
#include <chrono>
#include <fstream>
#include <vector>

// Opt-in Development benchmark of the shipped scene, including its emitter.
// It never enters the editor or writes the scene file.
class FluidGameBenchmarkScene final : public Game::GameScene {
	bool editor_ = false;
	bool collisionProbe_ = false;
	unsigned frames_ = 0;
	std::chrono::steady_clock::time_point previous_{};
	std::array<double, 120> frameSeconds_{};

public:
	explicit FluidGameBenchmarkScene(bool editor = false, bool collisionProbe = false)
	    : editor_(editor), collisionProbe_(collisionProbe) {}
	void Initialize(Engine::WindowDX* dx, const Engine::SceneParameters& params) override;
	void DrawEditor() override;
	void Update() override;
};
