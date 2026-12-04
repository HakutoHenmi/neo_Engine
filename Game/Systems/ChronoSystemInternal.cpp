// ChronoSystemInternal.cpp
// 自己ベストの記録ファイルの場所 (LOCALAPPDATA の下)。
#include "ChronoSystemInternal.h"

namespace Game::ChronoDetail {

std::filesystem::path RecordPath() {
	wchar_t buffer[32768]{};
	DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", buffer, 32768);
	return n > 0 && n < 32768 ? std::filesystem::path(buffer) / L"LiquidTime" / L"records-v1.json"
	                          : std::filesystem::path{};
}

} // namespace Game::ChronoDetail
