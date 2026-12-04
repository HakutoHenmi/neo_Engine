#pragma once
#include "../Engine/Scene/SceneManager.h"
#include "../Game/Editor/EditorUI.h"
#include "../Game/Scenes/TitleScene.h"
#include "../Engine/Scene/LoadingScreen.h"
#include "../externals/DirectXTex/DirectXTex.h"
#include "imgui.h"
#include <filesystem>
#include <fstream>
#include <thread>

// Exercises a real SceneManager reload between editor frames. GPU captures verify
// that the animated loader changes the Game view while preserving the outer UI.
class EditorLoadingValidationScene final : public Engine::IScene {
	Engine::WindowDX* window_ = nullptr;
	Game::TitleScene title_;
	int frames_ = 0;
	inline static bool reloading_ = false, passed_ = true;
	inline static DirectX::ScratchImage before_;
	inline static float left_ = 0, top_ = 0, right_ = 0, bottom_ = 0;
	HRESULT Capture(DirectX::ScratchImage& image);

public:
	void Initialize(Engine::WindowDX* dx, const Engine::SceneParameters&) override;
	void Update() override;
	void Draw() override {
		title_.Draw();
	}
	void DrawEditor() override {
		Game::EditorUI::PresentScene(title_, "Title");
	}
};
