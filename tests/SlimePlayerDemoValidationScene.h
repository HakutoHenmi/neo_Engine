#pragma once
#include "../Game/Scenes/SlimePlayerDemoScene.h"
#include "../Game/Systems/ChronoSystem.h"
#include "../Engine/Time/TimeManager.h"
#include "../externals/DirectXTex/DirectXTex.h"
#include <filesystem>
#include <fstream>

// スライムの操作デモを自動で動かし、水と変形を確かめるテスト用シーン
class SlimePlayerDemoValidationScene final : public Game::SlimePlayerDemoScene {
	Engine::WindowDX* window_ = nullptr;
	int frame_ = 0, form_ = 1;
	float age_ = 0, readyAge_ = 0;
	bool farWaterOnly_ = false, nearWaterOnly_ = false;
	float farAge_ = 0, maxWaterTravel_ = 0;
	bool cameraOnly_ = false;
	std::string meshName_ = "Chrono Demo practice floor";
	bool camera_ = true, resources_ = true, movement_ = false, jump_ = false, reset_ = false, split_ = false;
	std::array<bool, 2> forms_{}, attacks_{}; // 1: タイヤ、2: 消火栓
	int allForm_ = 0;
	bool allForms_ = true, hopped_ = false, sucked_ = false;
	int absorbed_ = 0; // 全部の形を順に試す
	void Capture(const std::wstring& path);
	void CheckStoppedCamera();

public:
	void Initialize(Engine::WindowDX* dx, const Engine::SceneParameters& params) override;
	void Update() override;
};
