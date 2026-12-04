// Headless SM5 regression tests. Executes the production HLSL on D3D11 WARP;
// tests numerical kernels independently of game content and the D3D12 renderer.
#define NOMINMAX
#include "FluidGpuTestsShared.h"
static_assert(sizeof(Particle) == 64 && sizeof(Shape) == 64 && sizeof(VolumeCB) == 224);

#include "SlimeFluidTests.inl"
#include "FluidMorphTests.inl"
#include "FluidShadowTests.inl"
#include "FluidSurfaceTests.inl"
#include "SlimeFaceTests.inl"
#include "SlimeDecorationPreview.inl"
#include "GraphicsPostValidation.inl"
#include "FluidSandboxTests.inl"
#include "HydrantFluidTests.inl"
#include "FarWaterTests.inl"
int main(int argc, char** argv) {
	if (argc > 1 && std::strcmp(argv[1], "--graphics-only") == 0) {
		try {
			Check(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
			Gpu gpu;
			TestGraphicsPost(gpu);
			return 0;
		} catch (const std::exception& error) {
			fprintf(stderr, "FAIL graphics: %s\n", error.what());
			return 2;
		}
	}
	try {
		if (argc > 1 && std::strcmp(argv[1], "--far-water-only") == 0) {
			Check(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
			Gpu gpu;
			TestFarWater(gpu);
			return 0;
		}
		if (argc > 1 && std::strcmp(argv[1], "--hydrant-only") == 0) {
			Check(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
			Gpu gpu;
			TestHydrantFluid(gpu);
			return 0;
		}
		if (argc > 1 && std::strcmp(argv[1], "--growth-only") == 0) {
			Check(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
			Gpu gpu;
			TestScaleInvariantDensity(gpu);
			return 0;
		}
		if (argc > 1 && std::strcmp(argv[1], "--surface-only") == 0) {
			Check(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
			Gpu gpu;
			TestFluidTendrils(gpu);
			TestHammerSurface(gpu);
			TestHammerSurface(gpu, true);
			TestHammerSurface(gpu, false, Game::Chrono::LifeAction::Sword);
			TestHammerSurface(gpu, false, Game::Chrono::LifeAction::Plane);
			TestHammerSurface(gpu, true, Game::Chrono::LifeAction::Hammer, Game::Chrono::LifeMaxMass);
			for (auto form :
			     {Game::Chrono::LifeAction::Hammer, Game::Chrono::LifeAction::Sword, Game::Chrono::LifeAction::Plane})
				TestHammerSurface(gpu, false, form, Game::Chrono::LifeMaxMass);
			return 0;
		}
		if (argc > 1 && std::strcmp(argv[1], "--sandbox-only") == 0) {
			Check(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
			Gpu gpu;
			TestFluidSandbox(gpu);
			return 0;
		}
		if (argc > 1 && std::strcmp(argv[1], "--face-only") == 0) {
			Check(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
			Gpu gpu;
			TestPlayerFace(gpu);
			TestSlimeDecorationPreview(gpu);
			return 0;
		}
		if (argc > 1 && std::strcmp(argv[1], "--morph-only") == 0) {
			Check(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
			Gpu gpu;
			TestFluidMorph(gpu);
			return 0;
		}
		if (argc > 1 && std::strcmp(argv[1], "--slime-only") == 0) {
			Check(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
			Gpu gpu;
			TestSlimeFluid(gpu);
			TestPlayerFace(gpu);
			return 0;
		}
		if (argc > 1 && std::strcmp(argv[1], "--chrono-only") == 0) {
			Check(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
			Gpu gpu;
			TestChronoLiquid(gpu);
			return 0;
		}
		if (argc > 1 && std::strcmp(argv[1], "--liquefy-only") == 0) {
			Check(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
			Gpu gpu;
			TestLiquefyRetention(gpu);
			return 0;
		}
		if (argc > 1 && std::strcmp(argv[1], "--reversal-only") == 0) {
			Check(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
			Gpu gpu;
			TestReversalSymmetry(gpu);
			return 0;
		}
		if (argc > 1 && std::strcmp(argv[1], "--volume-only") == 0) {
			Check(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
			Gpu gpu;
			TestVolume(gpu);
			TestVolume(gpu, 1, 0, true, .4f, false, nullptr, .4f);
			TestVolume(gpu, 1, 0, true, .4f, false, nullptr, .56f);
			return 0;
		}
		if (argc > 1 && std::strcmp(argv[1], "--near-volume-only") == 0) {
			Check(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
			Gpu gpu;
			TestVolume(gpu, 1, 0, true, .4f, false, nullptr, .18f);
			return 0;
		}
		for (int hz : {30, 60, 120}) {
			float remainder = 0;
			int emitted = 0;
			for (int frame = 0; frame < hz; ++frame)
				emitted += Engine::AccumulateFluidEmission(40, 1.0f / hz, remainder);
			Require(std::abs(emitted - 2400) <= 1, "emission depends on render FPS");
		}
		Check(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
		Gpu gpu;
		TestPlayerFace(gpu);
		TestPbf(gpu);
		TestLiquefyRetention(gpu);
		TestReversalSymmetry(gpu);
		TestStreamEmission(gpu);
		TestVolume(gpu);
		TestVolume(gpu, 1, 0, false, .4f);
		TestVolume(gpu, 1, 0, false, .6f);
		TestVolume(gpu, 1, 0, true, .6f, true);
		for (int offset = 0; offset < 4; ++offset)
			TestVolume(gpu, 1, offset * .0625f, false);
		auto player = TestSettledPlayer(gpu);
		TestVolume(gpu, 1, 0, true, .4f, false, &player);
		puts("ALL FLUID GPU TESTS PASSED (WARP, production HLSL)");
		return 0;
	} catch (const std::exception& e) {
		fprintf(stderr, "FAIL: %s\n", e.what());
		return 1;
	}
}
