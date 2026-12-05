// LoadingUI.h
// ロード画面・起動スプラッシュ・シーン切り替えの演出。物差しの UI と同じ巻尺の上で動く。
// ロード画面はタイトルと同じ物を、読み込みに合わせてスライムが左から飲み込んでいく。
#pragma once
// 物差しの UI の共通部品
#include "ScaleUI.h"
// ロード画面の状態とシーン管理 (エンジン側)
#include "../../Engine/Scene/LoadingScreen.h"
#include "../../Engine/Scene/SceneManager.h"
#include "../Data/GameData.h"
#include <array>
#include <chrono>
#include <cmath>

namespace Game::UI {
namespace Loading {
namespace S = Scale;
float Smooth(float a, float b, float x);
// 巻尺の目盛りの文字
const std::vector<S::Mark>& Marks();

// 遊び方の 1 ページ (見出しと本文)
struct Page {
	std::string title;
	std::vector<std::string> lines;
};
// loading.json の中身 (ページの文章・ロード中の文・自動でページを送る時間・起動画面の説明文)
struct LoadingData {
	std::vector<Page> pages;
	std::string pageHintPad, pageHintKeys, ready, preparingEngine, generatingField, loading, splashTagline;
	float autoPageSeconds = 5;
};
// loading.json を読み込む (最初に使われたときに 1 回だけ。ロード用のスレッドからも呼ばれる)
const LoadingData& LoadingTexts();

// ページめくりの状態 (表示中のページ・放置時間・表示中の進捗)
struct PagerState {
	int page = 0;
	float idle = 0, shown = 0, lastElapsed = 0, last = 0;
	// 読み込み後に 100% を見せている時間 (少し見せてから閉じる)
	float full = 0;
};
// ページめくりの状態 (起動中ずっと残る)
PagerState& Pager();

// 巻尺の上のスライムと物。progress に合わせて左から飲んでいく。飲まれた物は体の中に見える
void Lineup(Canvas& ui, float progress, float now);

// ロード画面全体。alpha で文字をフェードさせる (巻尺と物は常に表示)
// ロード用のスレッドで動くので、入力と使用中の機器はすべて state から読む
void LoadingContent(Canvas& ui, const Engine::LoadingScreen::State& state, float alpha, bool interactive);

// スプラッシュの下に出す説明文
inline const std::string& SplashTagline() {
	return LoadingTexts().splashTagline;
}
// 起動スプラッシュ: 巻尺が伸びて、ロゴが小さい順に押し出される。読み込みの進み具合は巻尺の上の赤い線
void SplashContent(Canvas& ui, const Engine::LoadingScreen::State& state, float alpha);

// ロード用スレッドが始まる前にメインスレッドで (完全に透明で) 一度描き、
// ロード用スレッドで使うテクスチャと文字を先にキャッシュしておく
void Warmup(Canvas& ui);

// ロード画面の文字の不透明度 (短いロードでは巻尺と物だけを見せる)
inline float ContentAlpha(const Engine::LoadingScreen::State& state) {
	return state.startup ? Smooth(0, .35f, state.elapsed) : Smooth(.45f, .8f, state.elapsed);
}

// ロード画面の 1 フレームを描く (起動直後はスプラッシュ、それ以外はロード画面)
void DrawLoadingFrame(const Engine::LoadingScreen::State& state);

// シーン切り替えの演出: 黄色の面が右から入って覆い、読み込みの後は右へ抜ける
void DrawTransition(const Engine::SceneManager::Transition& transition);

// エンジンの起動前に1回呼び、起動時のロードも覆う
inline void InstallPresentation() {
	Engine::LoadingScreen::SetDrawer(DrawLoadingFrame);
}
// シーン切り替えの演出を登録する
inline void InstallTransitions(Engine::SceneManager& scenes) {
	scenes.SetTransitionDrawer(DrawTransition);
}
} // namespace Loading
} // namespace Game::UI
