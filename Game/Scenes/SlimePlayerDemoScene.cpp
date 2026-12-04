// SlimePlayerDemoScene.cpp
// スライム操作デモのシーンの初期化。
#include "SlimePlayerDemoScene.h"

namespace Game {

void SlimePlayerDemoScene::Initialize(Engine::WindowDX* dx, const Engine::SceneParameters& params) {
	auto demo = params;
	demo.stagePath = Data::SlimePlayerDemoStage;
	GameScene::Initialize(dx, demo);
}

} // namespace Game
