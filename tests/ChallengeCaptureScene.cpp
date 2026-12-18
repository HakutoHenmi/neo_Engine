// ChallengeCaptureScene.cpp
// チャレンジの各場面へ進め、画面を撮る。
#include "ChallengeCaptureScene.h"
#include "../Game/Systems/ChronoSystem.h"
#include <algorithm>

void ChallengeCaptureScene::Capture(const wchar_t* path) {
	DirectX::ScratchImage image;
	auto result = DirectX::CaptureTexture(
	    window_->Queue(), window_->GetCurrentBackBufferResource(), false, image, D3D12_RESOURCE_STATE_PRESENT,
	    D3D12_RESOURCE_STATE_PRESENT);
	if (SUCCEEDED(result))
		DirectX::SaveToWICFile(
		    *image.GetImage(0, 0, 0), DirectX::WIC_FLAGS_NONE, DirectX::GetWICCodec(DirectX::WIC_CODEC_PNG), path);
}

void ChallengeCaptureScene::Initialize(Engine::WindowDX* window, const Engine::SceneParameters&) {
	window_ = window;
	Engine::SceneParameters params;
	params.stagePath = Game::Data::MainStagePath();
	Game::GameScene::Initialize(window, params);
	std::filesystem::create_directories("tests/out");
	start_ = std::chrono::steady_clock::now();
}

void ChallengeCaptureScene::Update() {
	Game::GameScene::Update();
	// スクリーンショットを撮る時刻と保存先
	struct Shot {
		float at;
		const wchar_t* path;
	};
	static constexpr Shot shots[] = {
	    {3.f, L"tests/out/challenge-growth.png"},
	    {7.5f, L"tests/out/challenge-intro.png"},
	    {14.f, L"tests/out/challenge-play.png"},
	    {24.f, L"tests/out/challenge-result.png"}};
	const auto now = std::chrono::steady_clock::now();
	const float elapsed = std::chrono::duration<float>(now - start_).count();
	static const bool logFrames = wcsstr(GetCommandLineW(), L"--challenge-capture-frames") != nullptr;
	if (logFrames && lastFrame_.time_since_epoch().count() != 0) {
		const float ms = std::chrono::duration<float, std::milli>(now - lastFrame_).count();
		if (int(elapsed) != frameSecond_) {
			if (frameCount_ > 0)
				frameLog_ += std::to_string(frameSecond_) + "s avg=" + std::to_string(frameSum_ / float(frameCount_)) +
				             " max=" + std::to_string(frameMax_) + '\n';
			frameSecond_ = int(elapsed);
			frameCount_ = 0;
			frameSum_ = frameMax_ = 0;
		}
		++frameCount_;
		frameSum_ += ms;
		frameMax_ = (std::max)(frameMax_, ms);
	}
	lastFrame_ = now;
	static const bool logFloor = wcsstr(GetCommandLineW(), L"--challenge-capture-floor") != nullptr;
	if (logFloor && GetChronoSystem() && int(elapsed * 2) != floorTick_) {
		floorTick_ = int(elapsed * 2);
		const auto& fluid = GetRenderer()->GetFluidBodySnapshot();
		const auto& life = GetChronoSystem()->LifeState();
		if (!life.bodies.empty() && fluid.offsets.size() > 64) {
			std::vector<float> ys;
			for (const auto& o : fluid.offsets)
				ys.push_back(fluid.core.y + o.y);
			std::sort(ys.begin(), ys.end());
			char line[200];
			snprintf(
			    line, sizeof(line), "t=%.1f bodyFloor=%.2f fluidMin=%.2f fluidP10=%.2f fluidMid=%.2f\n", elapsed,
			    life.bodies[0].at.y - 1.25f, ys.front(), ys[ys.size() / 10], ys[ys.size() / 2]);
			floorLog_ += line;
		}
	}
	if (next_ < int(std::size(shots)) && elapsed >= shots[next_].at) {
		Capture(shots[next_].path);
		++next_;
	}
	static const wchar_t* burstArg = wcsstr(GetCommandLineW(), L"--challenge-capture-burst");
	static const bool burst = burstArg != nullptr;
	static const float burstAt = burstArg && burstArg[25] == L'=' ? float(_wtof(burstArg + 26)) : 9.f;
	// (--challenge-capture-burst-frames=枚数:間隔 で、撮る枚数と間隔を変えられる。無ければ 8 枚・0.1 秒)
	static const wchar_t* framesArg = wcsstr(GetCommandLineW(), L"--challenge-capture-burst-frames=");
	static const int burstCount = framesArg ? _wtoi(framesArg + 33) : 8;
	static const float burstStep = [] {
		const wchar_t* f = wcsstr(GetCommandLineW(), L"--challenge-capture-burst-frames=");
		if (!f)
			return .1f;
		const wchar_t* colon = wcschr(f + 33, L':');
		return colon ? float(_wtof(colon + 1)) : .1f;
	}();
	if (burst && burst_ < burstCount && elapsed >= burstAt + burstStep * float(burst_)) {
		const std::wstring path = L"tests/out/challenge-burst-" + std::to_wstring(burst_) + L".png";
		Capture(path.c_str());
		++burst_;
	}
	// (--challenge-capture-end=秒 で、終わる時刻を遅らせられる。長い結果の演出を連写するとき)
	static const float quitAt = [] {
		const wchar_t* e = wcsstr(GetCommandLineW(), L"--challenge-capture-end=");
		return e ? float(_wtof(e + 24)) : 26.f;
	}();
	if (next_ >= int(std::size(shots)) && elapsed > quitAt) {
		if (logFloor && !floorLog_.empty())
			std::ofstream("tests/out/challenge-floor.txt") << floorLog_;
		if (logFrames && !frameLog_.empty()) {
			std::ofstream("tests/out/challenge-frames.txt") << frameLog_;
			frameLog_.clear();
		}
		PostQuitMessage(0);
	}
}
