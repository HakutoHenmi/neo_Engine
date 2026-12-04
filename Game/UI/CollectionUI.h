// CollectionUI.h
// タイトルの「ずかん」: これまでに飲みこんだ物の一覧。左に升を並べ、選んだ物を右に大きく出す。
// まだ飲みこんでいない物は影絵で出す。項目は Resources/Data/collection.json、数は保存の記録 (Game/Data/Collection.h)
// 升は 7 段まで見せ、それより多い分は上下に送る (ホイール・選んだ升に合わせて動く)
#pragma once
#include "ScaleUI.h"
#include "../Data/Collection.h"

namespace Game::UI {
// 升の並び (設計座標)
inline constexpr int CollectionCols = 9, CollectionRows = 7;
inline constexpr float CollectionCell = 76, CollectionLeft = 48, CollectionTop = 124;
inline constexpr Rect CollectionBack{1066, 36, 160, 42};
// scroll は上に送った段の数 (小数で、なめらかに動く)
Rect CollectionCellRect(int index, float scroll = 0);
inline int CollectionRowCount() {
	return (int(Collection::Entries().size()) + CollectionCols - 1) / CollectionCols;
}

// 開いている間の状態: 選んでいる項目・いちばん上に見せる段・開いてからの時間・今見えている段の位置 (first へ追いつく)・集めた数
struct CollectionState {
	int selected = 0, first = 0;
	float age = 0, pickedAt = 0, scroll = 0;
	Collection::Counts counts;
};
// 送る段を範囲に収め、keep なら選んだ升が見える所まで送る
void ClampCollectionScroll(CollectionState& state, bool keep);
// 段が見えている割合 (枠の上下の端からはみ出すほど 0 へ)
float CollectionRowShown(int index, float scroll);
// 開くときに記録を読み直し、最初に見つけた物を選ぶ
void OpenCollection(CollectionState& state);
int CollectionCount(const CollectionState& state, int index);
// 操作: 矢印・十字キーで升を動かし、マウスは乗せるかクリックで選ぶ。閉じるなら true を返す
bool UpdateCollection(Canvas& ui, CollectionState& state, float dt);
void DrawCollection(Canvas& ui, const CollectionState& state);
} // namespace Game::UI
