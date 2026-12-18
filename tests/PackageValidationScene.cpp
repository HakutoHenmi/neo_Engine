// PackageValidationScene.cpp
// 配布用の素材を読み込み、すべて表示できるか確かめる。
#include "PackageValidationScene.h"

void DlssPackageValidationScene::Capture(const wchar_t* path) {
	DirectX::ScratchImage image;
	auto hr = DirectX::CaptureTexture(
	    window_->Queue(), window_->GetCurrentBackBufferResource(), false, image, D3D12_RESOURCE_STATE_PRESENT,
	    D3D12_RESOURCE_STATE_PRESENT);
	if (SUCCEEDED(hr))
		hr = DirectX::SaveToWICFile(
		    *image.GetImage(0, 0, 0), DirectX::WIC_FLAGS_NONE, DirectX::GetWICCodec(DirectX::WIC_CODEC_PNG), path);
	passed_ &= SUCCEEDED(hr);
}

void DlssPackageValidationScene::Initialize(Engine::WindowDX* dx, const Engine::SceneParameters&) {
	window_ = dx;
	std::filesystem::create_directories("DlssCheck");
	Engine::SceneParameters p;
	p.stagePath = Game::Data::MainStagePath();
	game_.Initialize(dx, p);
}

void DlssPackageValidationScene::Update() {
	if (frame_ < 90)
		game_.Update();
	++frame_;
	auto* r = Engine::Renderer::GetInstance();
	if (frame_ == 80)
		Capture(L"DlssCheck/game.png");
	if (frame_ == 120) {
		Capture(L"DlssCheck/settings.png");
		passed_ &= r->SupportsDlss() && r->DlssActive() && r->DlssEvaluatedFrames() > 60;
		std::ofstream("DlssCheck/result.txt")
		    << (passed_ ? "PASS" : "FAIL") << " Release DLSS: frames=" << r->DlssEvaluatedFrames()
		    << " status=" << r->DlssStatus();
		PostQuitMessage(passed_ ? 0 : 2);
	}
}

void DlssPackageValidationScene::Draw() {
	if (frame_ < 90)
		game_.Draw();
	else {
		Game::UI::Canvas ui(Engine::Renderer::GetInstance());
		Game::UI::DrawGraphics(ui, *Engine::Renderer::GetInstance());
	}
}

void PackageValidationScene::Load() {
	// 8: 設定画面・9: クレジットの最後のページ (シーンは使わない)
	if (page_ >= 8) {
		scene_.reset();
		return;
	}
	// 7: ゲームのポーズ画面
	if (page_ == 7) {
		static_cast<Game::GameScene*>(scene_.get())->SetPaused(true);
		return;
	}
	if (page_ == 0)
		scene_ = std::make_unique<Game::TitleScene>();
	else if (page_ == 1)
		scene_ = std::make_unique<Game::SelectScene>();
	else if (page_ == 6)
		scene_ = std::make_unique<Game::GameScene>();
	else
		scene_.reset();
	if (scene_) {
		Engine::SceneParameters p;
		p.stagePath = Game::Data::MainStagePath();
		scene_->Initialize(window_, p);
	}
}

void PackageValidationScene::Initialize(Engine::WindowDX* dx, const Engine::SceneParameters&) {
	window_ = dx;
	std::filesystem::create_directories("PackageCheck");
	Load();
}

void PackageValidationScene::Update() {
	if (scene_ && (page_ == 0 || page_ >= 6))
		scene_->Update();
	// タイトルは登場の演出が終わってから撮る
	if (++frame_ < (page_ == 0 ? 300 : 90))
		return;
	auto* r = Engine::Renderer::GetInstance();
	passed_ &= r->MeasureTextWidth(Game::UI::GameTitle(), 1, Game::UI::JapaneseFont) > 0;
	passed_ &= r->MeasureTextWidth("BEGIN EXPEDITION", 1, Game::UI::Font) > 0;
	if (page_ == 6) {
		// ゲーム中の HUD (変形のステッカー・アイコン・体の粒・見せ場の暗幕) が配布物に入っていること
		for (const char* hud :
		     {"blob", "sticker", "spotlight", "form_tire", "form_hydrant", "form_signal", "form_hammer", "form_sword",
		      "form_plane"})
			passed_ &= r->LoadTexture2D(std::string("Resources/Textures/UI/HUD/") + hud + ".png") != 0;
	}
	DirectX::ScratchImage image;
	auto hr = DirectX::CaptureTexture(
	    window_->Queue(), window_->GetCurrentBackBufferResource(), false, image, D3D12_RESOURCE_STATE_PRESENT,
	    D3D12_RESOURCE_STATE_PRESENT);
	if (SUCCEEDED(hr))
		hr = DirectX::SaveToWICFile(
		    *image.GetImage(0, 0, 0), DirectX::WIC_FLAGS_NONE, DirectX::GetWICCodec(DirectX::WIC_CODEC_PNG),
		    (L"PackageCheck/page-" + std::to_wstring(page_) + L".png").c_str());
	passed_ &= SUCCEEDED(hr);
	// 設定を保存できること (今の値をそのまま書く)
	if (page_ == 8)
		passed_ &= Game::Data::SaveOptions();
	if (++page_ == 10) {
		std::ofstream("PackageCheck/result.txt")
		    << (passed_ ? "PASS" : "FAIL")
		    << " Release package: title, select, battle (HUD textures), pause, options, credits, both fonts";
		PostQuitMessage(passed_ ? 0 : 2);
		return;
	}
	frame_ = 0;
	Load();
}

void PackageValidationScene::Draw() {
	if (scene_)
		scene_->Draw();
	else {
		Game::UI::Canvas ui(Engine::Renderer::GetInstance());
		if (page_ == 8)
			Game::UI::DrawOptions(ui, 2, true, false);
		else
			Game::UI::DrawCredits(ui, page_ == 9 ? 4 : page_ - 2);
	}
}
