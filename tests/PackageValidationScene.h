#pragma once
#include "../Game/Scenes/TitleScene.h"
#include "../Game/Scenes/SelectScene.h"
#include "../Game/Scenes/GameScene.h"
#include "../Game/UI/CreditsUI.h"
#include "../Game/UI/GraphicsUI.h"
#include "../Game/UI/OptionsUI.h"
#include "../Game/Data/PlayerOptions.h"
#include "../Game/Chrono/InkRules.h"
#include "../externals/DirectXTex/DirectXTex.h"
#include <filesystem>
#include <fstream>

// Explicit --package-smoke only: exercises the actual Release renderer and assets.
// Runs in Release from the EXE directory, with no repository SDK lookup.
class DlssPackageValidationScene final : public Engine::IScene {
	Engine::WindowDX* window_ = nullptr;
	Game::GameScene game_;
	int frame_ = 0;
	bool passed_ = true;
	void Capture(const wchar_t* path);

public:
	void Initialize(Engine::WindowDX* dx, const Engine::SceneParameters&) override;
	void Update() override;
	void Draw() override;
};

// リリース版の中身で各シーンを開けるかを順に確かめるテスト用シーン
class PackageValidationScene final : public Engine::IScene {
	Engine::WindowDX* window_ = nullptr;
	std::unique_ptr<Engine::IScene> scene_;
	int page_ = 0, frame_ = 0;
	bool passed_ = true;
	void Load();

public:
	void Initialize(Engine::WindowDX* dx, const Engine::SceneParameters&) override;
	void Update() override;
	void Draw() override;
};
