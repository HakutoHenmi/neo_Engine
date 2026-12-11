#pragma once
// Debug-only gallery: draws every player-facing screen with sample data and saves
// tests/out/gallery-*.png, so UI art changes can be reviewed without playing.
#include "../Game/Scenes/TitleScene.h"
#include "../Game/Scenes/SelectScene.h"
#include "../Game/UI/GameUI.h"
#include "../Game/UI/GraphicsUI.h"
#include "../Game/UI/CreditsUI.h"
#include "../Game/UI/LoadingUI.h"
#include "../externals/DirectXTex/DirectXTex.h"
#include <filesystem>
#include <memory>

// UI の各画面を順に開いてスクリーンショットを撮るテスト用シーン
class UIGalleryScene final : public Engine::IScene {
	Engine::WindowDX* window_ = nullptr;
	std::unique_ptr<Engine::IScene> scene_;
	int page_ = 0, frame_ = 0;
	static constexpr int kPages = 9;
	static const wchar_t* PagePath(int page);
	void Load();

public:
	void Initialize(Engine::WindowDX* dx, const Engine::SceneParameters&) override;
	void Update() override;
	void Draw() override;
};
