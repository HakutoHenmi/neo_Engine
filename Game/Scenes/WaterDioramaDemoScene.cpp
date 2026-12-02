#include "WaterDioramaDemoScene.h"
#include "../Components/RenderComponents.h"
#include "../UI/GameUI.h"
#include "Core/Input.h"
#include "Time/TimeManager.h"
#include "../../externals/DirectXTex/DirectXTex.h"
#include <algorithm>
#include <cmath>
#include <dinput.h>
#include <filesystem>
#include <fstream>

namespace Game {

WaterDioramaDemoScene::~WaterDioramaDemoScene() {
	if (auto* renderer = Engine::Renderer::GetInstance()) {
		renderer->ClearFluidVolumeFocus();
		// ほかのシーンには標準の大きさと数で渡す
		renderer->SetPoolWater(Engine::Renderer::kPoolFluidCapacity, 1.f);
	}
}

// 粒の大きさか数が変わったら、水を空にして新しい値で出し直す (大きさの違う粒を混ぜない)
void WaterDioramaDemoScene::ApplyPoolWater(float spacing, uint32_t particles) {
	spacing = std::clamp(
	    std::round(spacing / kSpacingStep) * kSpacingStep, Engine::Renderer::kPoolWaterSpacingMin,
	    Engine::Renderer::kPoolWaterSpacingMax);
	particles = std::clamp(particles, kCountStep, Engine::Renderer::kPoolFluidMaxCapacity);
	if (std::abs(spacing - spacing_) < 1e-4f && particles == particles_)
		return;
	spacing_ = spacing;
	particles_ = particles;
	if (auto* renderer = Engine::Renderer::GetInstance())
		renderer->SetPoolWater(particles_, spacing_);
	ResetFluidPreview();
}

// 粒が標準より多いときは、同じ時間でたまるように出す速さも同じ割合で上げる (標準以下ならシーンの値のまま)。
// シーンのエミッターは Initialize の後で読み込まれるので、毎フレーム Update から合わせる
void WaterDioramaDemoScene::ApplyEmitRate() {
	auto& registry = GetComponents();
	for (auto entity : GetRegistry().view<FluidEmitterComponent>()) {
		auto& emitter = registry.get<FluidEmitterComponent>(entity);
		if (baseEmitRate_ <= 0)
			baseEmitRate_ = emitter.emitCountPerFrame;
		// 出口の広さは同じなので、詰められる数 (大きさの 2 乗に反比例) より多くは出さない。
		// 出しすぎると出口で粒が押し合い、しずくが空へ飛び散る
		const float ratio = std::clamp(
		    float(particles_) / float(Engine::Renderer::kPoolFluidCapacity), 1.f,
		    std::max(1.f, 1.f / (spacing_ * spacing_)));
		emitter.emitCountPerFrame = int(std::round(float(baseEmitRate_) * ratio));
	}
}

void WaterDioramaDemoScene::Initialize(Engine::WindowDX* dx, const Engine::SceneParameters& params) {
	auto demo = params;
	demo.stagePath = Stage;
	GameScene::Initialize(dx, demo);
	window_ = dx;
	capture_ = wcsstr(GetCommandLineW(), L"--water-demo-capture") != nullptr;
	if (capture_) {
		std::filesystem::create_directories("tests/out");
		Engine::Renderer::GetInstance()->SetFluidProfilerEnabled(true);
		last_ = std::chrono::steady_clock::now();
	}
	// 粒は標準の大きさと数から始める (--water-demo-spacing=倍率 / --water-demo-particles=数 で起動時に変えられる)
	if (const wchar_t* at = wcsstr(GetCommandLineW(), L"--water-demo-spacing="))
		spacing_ = std::clamp(
		    float(_wtof(at + 21)), Engine::Renderer::kPoolWaterSpacingMin, Engine::Renderer::kPoolWaterSpacingMax);
	if (const wchar_t* at = wcsstr(GetCommandLineW(), L"--water-demo-particles="))
		particles_ = std::clamp(uint32_t(_wtoi(at + 23)), kCountStep, Engine::Renderer::kPoolFluidMaxCapacity);
	if (auto* renderer = Engine::Renderer::GetInstance())
		renderer->SetPoolWater(particles_, spacing_);
	// プレイヤーのいない箱庭: ゲームのシステムは動かさず、流体と描画だけを動かす
	SetIsPlaying(false);
	ResetFluidPreview();
	ApplyCamera();
}

void WaterDioramaDemoScene::Update() {
	ApplyEmitRate();
	GameScene::Update();
	const float dt = std::clamp(Engine::TimeManager::GetInstance().GetUnscaledDeltaTime(), 0.f, .1f);
	auto* input = Engine::Input::GetInstance();
	bool steered = false;
	if (input) {
		// 回る・近づく
		float turn = 0, zoom = 0;
		if (input->Down(DIK_A) || input->Down(DIK_LEFT))
			turn -= 1;
		if (input->Down(DIK_D) || input->Down(DIK_RIGHT))
			turn += 1;
		if (input->Down(DIK_W) || input->Down(DIK_UP))
			zoom -= 1;
		if (input->Down(DIK_S) || input->Down(DIK_DOWN))
			zoom += 1;
		yaw_ += turn * 1.2f * dt;
		distance_ += zoom * 14.f * dt;
		if (input->IsMouseDown(1)) {
			yaw_ += input->GetMouseDeltaX() * .005f;
			pitch_ += input->GetMouseDeltaY() * .004f;
			steered = true;
		}
		distance_ -= input->GetMouseWheelDelta() * .01f;
		steered |= turn != 0 || zoom != 0;
		// R: 水を空にして最初から / Space: 水を止める・流す
		if (input->Trigger(DIK_R))
			ResetFluidPreview();
		if (input->Trigger(DIK_SPACE)) {
			auto& registry = GetComponents();
			for (auto entity : GetRegistry().view<FluidEmitterComponent>()) {
				auto& emitter = registry.get<FluidEmitterComponent>(entity);
				emitter.enabled = !emitter.enabled;
			}
		}
		// Z・X: 粒の大きさ、C・V: 粒の数
		const float grow = float(input->Trigger(DIK_X)) - float(input->Trigger(DIK_Z));
		const int more = int(input->Trigger(DIK_V)) - int(input->Trigger(DIK_C));
		if (grow != 0 || more != 0)
			ApplyPoolWater(
			    spacing_ + grow * kSpacingStep,
			    uint32_t(std::max(0, int(particles_) + more * int(kCountStep))));
	}
	// 触っていない間はゆっくり回る
	idle_ = steered ? 0.f : idle_ + dt;
	if (idle_ > 3)
		yaw_ += .08f * dt;
	pitch_ = std::clamp(pitch_, .15f, 1.35f);
	distance_ = std::clamp(distance_, 10.f, 60.f);
	ApplyCamera();
	if (capture_)
		UpdateCapture();
}

void WaterDioramaDemoScene::Draw() {
	// 箱庭全体 (岩の上の出口まで) を細かい升で描く
	if (auto* renderer = Engine::Renderer::GetInstance())
		renderer->SetFluidVolumeFocus({-7.6f, -.6f, -7.6f}, {7.6f, 7.f, 7.6f});
	GameScene::Draw();
	// 板 (四角形) は Draw の中でしか描かれないので、操作の案内もここで描く
	DrawPanel();
}

// 左上に今の粒の大きさ・数と操作を出す (撮影中は出さない)
void WaterDioramaDemoScene::DrawPanel() {
	auto* renderer = Engine::Renderer::GetInstance();
	if (!renderer || capture_)
		return;
	UI::Canvas ui(renderer);
	ui.Rounded({24, 24, 560, 226}, {.025f, .045f, .055f, .82f}, 16);
	ui.Label("WATER DIORAMA", 44, 40, 18, UI::Lime);
	char line[96];
	snprintf(line, sizeof(line), "粒の大きさ  x%.1f", spacing_);
	ui.Text(line, 44, 66, 24, UI::Paper, UI::JapaneseFont);
	snprintf(line, sizeof(line), "粒の数  %u", particles_);
	ui.Text(line, 300, 66, 24, UI::Paper, UI::JapaneseFont);
	// 水の体積は 数 × 大きさの 3 乗。標準 (x1.0・24576 粒) の約 2 倍を超えると箱からあふれる
	const float volume = float(particles_) / float(Engine::Renderer::kPoolFluidCapacity) * spacing_ * spacing_ * spacing_;
	snprintf(line, sizeof(line), "水の量  標準の %.1f 倍", volume);
	ui.Text(line, 44, 100, 20, volume > 2.f ? UI::Gold : UI::Paper, UI::JapaneseFont);
	ui.Text("Z / X  大きさ　　C / V  数", 44, 140, 20, UI::Lime, UI::JapaneseFont);
	ui.Text("R  空にする　　Space  止める / 流す", 44, 172, 20, UI::Paper, UI::JapaneseFont);
	ui.Text("右ドラッグ・A / D  回る　　ホイール・W / S  近づく", 44, 204, 18, UI::Paper, UI::JapaneseFont);
}

void WaterDioramaDemoScene::Capture(const std::wstring& path) {
	DirectX::ScratchImage image;
	if (SUCCEEDED(DirectX::CaptureTexture(
	        window_->Queue(), window_->GetCurrentBackBufferResource(), false, image, D3D12_RESOURCE_STATE_PRESENT,
	        D3D12_RESOURCE_STATE_PRESENT)))
		DirectX::SaveToWICFile(
		    *image.GetImage(0, 0, 0), DirectX::WIC_FLAGS_NONE, DirectX::GetWICCodec(DirectX::WIC_CODEC_PNG),
		    path.c_str());
}

void WaterDioramaDemoScene::UpdateCapture() {
	const auto now = std::chrono::steady_clock::now();
	const double ms = std::chrono::duration<double, std::milli>(now - last_).count();
	last_ = now;
	clock_ += std::clamp(Engine::TimeManager::GetInstance().GetUnscaledDeltaTime(), 0.f, .1f);
	if (clock_ > 2) {
		wall_ += ms;
		++frames_;
		const auto& stats = Engine::Renderer::GetInstance()->GetFluidProfileStats();
		if (stats.valid && stats.framesSinceSample == 0) {
			sim_ += stats.lastMs[Engine::Renderer::FluidSimulation];
			fluid_ += stats.totalMs;
			++gpuFrames_;
		}
	}
	// 撮る時間 (秒)・名前・カメラ
	struct Shot {
		float at;
		const wchar_t* name;
		float yaw, pitch, distance;
	};
	static const Shot shots[] = {{4, L"start", -.72f, .62f, 27}, {14, L"filling", -.72f, .62f, 27},
	                             {28, L"close", -.4f, .45f, 16}, {42, L"full", -.72f, .62f, 27},
	                             {48, L"top", .2f, 1.25f, 26},   {54, L"fall", -1.1f, .3f, 14}};
	if (shot_ < int(std::size(shots))) {
		const auto& s = shots[size_t(shot_)];
		if (clock_ >= s.at - 1) {
			yaw_ = s.yaw;
			pitch_ = s.pitch;
			distance_ = s.distance;
			idle_ = -100;
			ApplyCamera();
		}
		if (clock_ >= s.at) {
			Capture(std::wstring(L"tests/out/water-demo-") + s.name + L".png");
			char line[200];
			snprintf(
			    line, sizeof(line), "%ls t=%.1f particles=%u cell=%.3f\n", s.name, clock_,
			    Engine::Renderer::GetInstance()->gpuFluidActiveParticleCount_,
			    Engine::Renderer::GetInstance()->volumePreviousVoxelSize_);
			notes_ += line;
			++shot_;
		}
		return;
	}
	char line[200];
	snprintf(
	    line, sizeof(line), "frame_ms=%.2f gpu_sim_ms=%.2f gpu_fluid_ms=%.2f frames=%d\n", wall_ / std::max(1, frames_),
	    sim_ / std::max(1, gpuFrames_), fluid_ / std::max(1, gpuFrames_), frames_);
	std::ofstream("tests/out/water-demo.txt") << notes_ << line;
	PostQuitMessage(0);
}

void WaterDioramaDemoScene::ApplyCamera() {
	const float tx = -.5f, ty = 1.2f, tz = 1.f;
	const float horizontal = std::cos(pitch_) * distance_;
	auto& camera = GetCamera();
	camera.SetPosition(
	    tx - std::sin(yaw_) * horizontal, ty + std::sin(pitch_) * distance_, tz - std::cos(yaw_) * horizontal);
	camera.SetRotation(pitch_, yaw_, 0);
}

} // namespace Game
