// SelectScene.h
// ステージ選択画面のシーン。巻尺の上にステージの範囲と最高記録を見せる。
#pragma once
#include "Scene/IScene.h"
#include "Graphics/Renderer.h"
#include "Core/WindowDX.h"
#include "../UI/ScaleUI.h"
#include <array>
#include <chrono>
#include <vector>

namespace Game {

// ステージ選択画面
class SelectScene : public Engine::IScene {
public:
	~SelectScene() override;
	// UI 専用のシーン: 3D 描画の準備前 (起動直後の軽量な経路) でも動く
	bool RequiresFullRenderer() const override {
		return false;
	}
	// IScene の実装
	void Initialize(Engine::WindowDX* dx, const Engine::SceneParameters& params) override;
	void Update() override;
	void Draw() override;
	void DrawUI() override;
	// エディタ用 (この画面では追加の項目なし)
	void DrawEditor() override;

private:
	// 画面全体の描画
	void DrawMenu();
	// 選んでいるステージへ出発する (未解放なら揺らして知らせる)
	void Confirm();
	// 出発する (選んだステージを保存して、スライムが跳んで本編へ)
	void Leave();
	void PreloadStageMusic(int stage);
	// 部屋の始め方を選ぶ札 (チュートリアルあり / なし): 入力と描画
	void UpdateStartChoice();
	// ステージを選び直す (音を鳴らす。もう選んでいれば何もしない)
	void Select(int stage);
	// マウスが動いたか (止まっているマウスが、キーやコントローラーの選択を上書きしないように)
	void TrackMouse(const UI::Canvas& ui);
	void DrawStartChoice(UI::Canvas&);

	// ウィンドウ・描画のエンジン側オブジェクト
	Engine::WindowDX* dx_ = nullptr;
	Engine::Renderer* renderer_ = nullptr;
	// ステージの一覧・選んでいる番号・スライムの見た目の位置と幅
	std::vector<UI::Scale::StageView> stages_;
	int selected_ = 0;
	float slimeX_ = 0, slimeWidth_ = 140;
	// 画面を開いてからの秒・未解放を決定したときの揺れ・出発の経過 (負なら出発前)
	float age_ = 0, shake_ = 0, leaving_ = -1;
	// 部屋の始め方を選ぶ札: 選んでいる札 (-1 なら閉じている。0 チュートリアルあり・1 なし)・開いてからの秒・
	// 札ごとの持ち上がり (選ぶと 1 へ近づく)・決めたか (出発の間も札を出しておく)
	int startChoice_ = -1;
	float startAge_ = 0;
	std::array<float, 2> startLift_{};
	// 今の札を選んでからの秒 (流れの札が左から光るのを、選び直すたびに最初から見せる)
	float choiceAge_ = 0;
	int choiceShown_ = -1;
	bool startChosen_ = false;
	// 前のフレームのマウスの位置 (負ならまだ無い)・今のフレームで動いたか・始め方の札の「もどる」の案内の場所 (クリックできる)
	float mouseX_ = -1, mouseY_ = -1;
	bool mouseMoved_ = false;
	UI::Rect startBack_{};
	std::chrono::steady_clock::time_point lastTime_{};
};

} // namespace Game
