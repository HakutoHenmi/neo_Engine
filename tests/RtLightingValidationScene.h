#pragma once
#include "../Game/Scenes/GameScene.h"
#include "../Game/UI/GraphicsUI.h"
#include "../Game/Editor/EditorUI.h"
#include <filesystem>
#include <fstream>
#include <chrono>

// Production battlefield, fixed gameplay/camera, independently toggled RT effects.
class RtLightingValidationScene final : public Game::GameScene {
	Engine::WindowDX* window_ = nullptr;
	int frame_ = 0;
	bool passed_ = true;
	Engine::Renderer::GraphicsSettings original_{};
	uint32_t reflectionPixels_ = 0, indirectPixels_ = 0, reflectionHits_ = 0, indirectHits_ = 0;
	uint32_t shadowFrames_ = 0;
	double floorMotionDelta_ = 0;
	std::vector<unsigned char> previousPixels_;
	double stationaryDelta_ = 0, whiteFraction_ = 0;
	std::vector<unsigned char> stationaryPixels_;
	uint32_t menuDlssFrames_ = 0, resetsBeforeResume_ = 0;
	bool resumePassed_ = true;
	bool angleMode_ = false, editorMode_ = false;
	double angleMaxDelta_ = 0;
	int angleCases_ = 0;
	bool travelMode_ = false;
	double travelDelta_ = 0, travelMeanDelta_ = 0, travelMaximum_ = 0;
	int travelCases_ = 0;
	uint32_t priorDescriptor_ = UINT32_MAX, priorSlot_ = UINT32_MAX;
	bool descriptorIsolation_ = true;
	void TravelCapture(int caseIndex);
	std::array<size_t, 4> Region(size_t x0, size_t y0, size_t x1, size_t y1);
	std::chrono::steady_clock::time_point started_{};
	bool warmed_ = false;
	entt::entity moved_ = entt::null;
	uint32_t stationaryBuilds_ = 0, orbitBuilds_ = 0;
	bool initialPassed_ = false, orbitPassed_ = false, movePassed_ = false;
	void Capture(const wchar_t* path);
	void MovingCapture(int frame);
	void StabilityCapture(bool stationary);

public:
	void Initialize(Engine::WindowDX* dx, const Engine::SceneParameters&) override;
	void Update() override;
	void Draw() override;
	void DrawEditor() override;
};
