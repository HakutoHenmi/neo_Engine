// QuickChallenge.cpp
// タイトルの隠しコマンドで選ぶ、チャレンジ直行の設定。
#include "QuickChallenge.h"

namespace Game::Chrono {

QuickChallengeState& QuickChallenge() {
	static QuickChallengeState state;
	return state;
}

} // namespace Game::Chrono
