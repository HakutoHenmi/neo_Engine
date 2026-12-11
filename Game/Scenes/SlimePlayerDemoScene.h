#pragma once
#include "GameScene.h"
namespace Game {
// スライムの操作だけを試すデモのシーン (GameScene に操作用の設定を足す)
class SlimePlayerDemoScene : public GameScene {
public:
	void Initialize(Engine::WindowDX* dx, const Engine::SceneParameters& params) override;
};
} // namespace Game
