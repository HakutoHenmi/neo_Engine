// DomainHighlight.h
// 描いた輪の内側を塗るための三角形を作る。
#pragma once
#include "DomainRules.h"
namespace Game::Chrono {
// 偶奇の走査の帯で、へこんだ輪や 8 の字の両方の輪にも対応する。
// すべての頂点と交点で分けるので、帯の中で辺の並びが変わらない
std::vector<std::array<Vec, 3>> DomainHighlight(const DomainLoop& loop);
} // namespace Game::Chrono
