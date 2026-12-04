// EditorInternal.cpp
// エディタの実装どうしで使う小さな補助 (文字の小文字化)。
#include "EditorInternal.h"

namespace Game::EditorInternal {

std::string ToLower(std::string s) {
	// 1 文字ずつ小文字にする
	std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
	return s;
}

} // namespace Game::EditorInternal
