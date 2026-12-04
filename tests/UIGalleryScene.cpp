// UIGalleryScene.cpp
// UI の画像を 1 ページずつ並べて表示する。
// 検証用のシーンなので Release には入れない (SceneRegistry.cpp と同じ条件)
#ifndef NDEBUG
#include "UIGalleryScene.h"

auto UIGalleryScene::PagePath(int page) -> const wchar_t* {
	static const wchar_t* paths[kPages] = {
	    L"tests/out/gallery-title.png",       L"tests/out/gallery-select.png",  L"tests/out/gallery-result-win.png",
	    L"tests/out/gallery-result-lose.png", L"tests/out/gallery-pause.png",   L"tests/out/gallery-graphics.png",
	    L"tests/out/gallery-credits.png",     L"tests/out/gallery-loading.png", L"tests/out/gallery-splash.png"};
	return paths[page];
}

void UIGalleryScene::Load() {
	scene_.reset();
	if (page_ == 0)
		scene_ = std::make_unique<Game::TitleScene>();
	else if (page_ == 1)
		scene_ = std::make_unique<Game::SelectScene>();
	if (scene_)
		scene_->Initialize(window_, {});
}

void UIGalleryScene::Initialize(Engine::WindowDX* dx, const Engine::SceneParameters&) {
	window_ = dx;
	std::filesystem::create_directories("tests/out");
	Load();
}

void UIGalleryScene::Update() {
	if (scene_)
		scene_->Update();
	if (++frame_ != (page_ == 0 ? 150 : 40))
		return;
	DirectX::ScratchImage image;
	auto hr = DirectX::CaptureTexture(
	    window_->Queue(), window_->GetCurrentBackBufferResource(), false, image, D3D12_RESOURCE_STATE_PRESENT,
	    D3D12_RESOURCE_STATE_PRESENT);
	if (SUCCEEDED(hr))
		DirectX::SaveToWICFile(
		    *image.GetImage(0, 0, 0), DirectX::WIC_FLAGS_NONE, DirectX::GetWICCodec(DirectX::WIC_CODEC_PNG),
		    PagePath(page_));
	if (++page_ == kPages) {
		PostQuitMessage(0);
		return;
	}
	frame_ = 0;
	Load();
}

void UIGalleryScene::Draw() {
	if (scene_) {
		scene_->Draw();
		return;
	}
	auto* renderer = Engine::Renderer::GetInstance();
	Game::UI::Canvas ui(renderer);
	switch (page_) {
	case 2:
		ui.Result(true, "02:34.56", "KOs 1000  |  BEST CHAIN 214  |  CORES 3 / 3");
		break;
	case 3:
		ui.Result(false, "04:12.08", "KOs 612  |  BEST CHAIN 88  |  CORES 1 / 3");
		break;
	case 4:
		ui.Pause();
		break;
	case 5:
		Game::UI::DrawGraphics(ui, *renderer);
		break;
	case 6:
		Game::UI::DrawCredits(ui, 1);
		break;
	case 7: {
		Engine::LoadingScreen::State state;
		state.scene = "Game+Engine";
		state.elapsed = 3;
		state.progress = .46f;
		Game::UI::Loading::DrawLoadingFrame(state);
		break;
	}
	default: {
		Engine::LoadingScreen::State state;
		state.scene = "Startup";
		state.startup = true;
		state.elapsed = 3.4f;
		state.progress = 1;
		state.finished = true;
		Game::UI::Loading::DrawLoadingFrame(state);
		break;
	}
	}
}

#endif // NDEBUG
