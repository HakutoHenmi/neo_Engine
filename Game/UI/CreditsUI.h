// CreditsUI.h
// クレジット画面 (音楽・素材・フォント・ソフトウェアの表記) の描画。
// ページの見出しと各行の文章は Resources/Data/credits.json に置く。
#pragma once
// 共通の UI 描画 (Canvas・色・ボタン)
#include "ScaleUI.h"
#include "../Data/GameData.h"
#include <vector>

// UI 関連はすべて Game::UI 名前空間に置く
namespace Game::UI {
// 操作の案内の当たり判定と、巻尺の上の章の帯
inline constexpr Rect CreditsBack{1066, 36, 160, 42};
inline Rect CreditsTab(int page) {
	return {20 + float(page) * 250, 564, 234, 43};
}

// クレジットの 1 ページ (見出しと、名前・詳細の行)
struct CreditsPage {
	std::string heading, note, tab;
	std::vector<std::pair<std::string, std::string>> rows;
};
// credits.json の中身 (画面の題名とページ)
struct CreditsData {
	std::string title;
	std::vector<CreditsPage> pages;
};

// credits.json を読み込む (最初に使われたときに 1 回だけ)
const CreditsData& Credits();
// ページ数
inline int CreditsPageCount() {
	return int(Credits().pages.size());
}

// 操作: 左右 / LB RB / 章の帯のクリックでめくる。閉じるなら true を返す
bool UpdateCredits(Canvas& ui, int& page);
// タイトル画面と GPU のレイアウト検証で共有する。座標はすべて Canvas の座標系
void DrawCredits(Canvas& ui, int page);
} // namespace Game::UI
