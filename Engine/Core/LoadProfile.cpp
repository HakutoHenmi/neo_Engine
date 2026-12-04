// LoadProfile.cpp
// ロードの段階ごとの時間を記録し、--load-profile のときにログへ書き出す。
#include "LoadProfile.h"

namespace Engine::LoadProfile {

bool Enabled() {
	static const bool enabled = wcsstr(GetCommandLineW(), L"--load-profile") != nullptr;
	return enabled;
}

double ProcessSeconds() {
	FILETIME created{}, exited{}, kernel{}, user{}, now{};
	GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user);
	GetSystemTimePreciseAsFileTime(&now);
	ULARGE_INTEGER start{}, end{};
	start.LowPart = created.dwLowDateTime;
	start.HighPart = created.dwHighDateTime;
	end.LowPart = now.dwLowDateTime;
	end.HighPart = now.dwHighDateTime;
	return double(end.QuadPart - start.QuadPart) / 10000000.0;
}

void Record(const char* category, const std::string& name, double ms) {
	if (!Enabled())
		return;
	static std::mutex mutex;
	std::lock_guard<std::mutex> lock(mutex);
	static bool first = true;
	FILE* file = nullptr;
	fopen_s(&file, "load-profile.txt", first ? "w" : "a");
	if (!file)
		return;
	first = false;
	fprintf(file, "%.3f\t%s\t%.2f\t%s\n", ProcessSeconds(), category, ms, name.c_str());
	fclose(file);
}

void Log(const char* category, const std::string& text, double ms) {
	Record(category, text, ms);
	static std::mutex mutex;
	std::lock_guard<std::mutex> lock(mutex);
	static const std::filesystem::path path = [] {
		wchar_t buffer[MAX_PATH]{};
		const DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", buffer, MAX_PATH);
		if (n == 0 || n >= MAX_PATH)
			return std::filesystem::path{};
		std::error_code ec;
		auto dir = std::filesystem::path(buffer) / L"LiquidTime";
		std::filesystem::create_directories(dir, ec);
		return dir / L"load-log.txt";
	}();
	static int lines = 0;
	if (path.empty() || lines > 2000)
		return;
	FILE* file = nullptr;
	_wfopen_s(&file, path.c_str(), lines++ == 0 ? L"w" : L"a");
	if (!file)
		return;
	fprintf(file, "%.3f\t%s\t%.1f\t%s\n", ProcessSeconds(), category, ms, text.c_str());
	fclose(file);
}

StepState& Steps() {
	static StepState s;
	return s;
}

void SetMainThread() {
	std::lock_guard<std::mutex> lock(Steps().mutex);
	Steps().main = std::this_thread::get_id();
}

std::string CurrentStep() {
	std::lock_guard<std::mutex> lock(Steps().mutex);
	return Steps().current;
}

std::string TakeSlowSteps() {
	std::lock_guard<std::mutex> lock(Steps().mutex);
	std::string out;
	out.swap(Steps().slow);
	return out;
}

Scope::Scope(const char* category, std::string name, double recordAboveMs)
    : category_(category), name_(std::move(name)), recordAboveMs_(recordAboveMs),
      start_(std::chrono::steady_clock::now()) {
	if (!OnMainThread())
		return;
	tracked_ = true;
	std::lock_guard<std::mutex> lock(Steps().mutex);
	previous_ = std::move(Steps().current);
	Steps().current = std::string(category_) + ": " + name_;
}

Scope::~Scope() {
	const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start_).count();
	if (Enabled() && ms >= recordAboveMs_)
		Record(category_, name_, ms);
	if (!tracked_)
		return;
	std::lock_guard<std::mutex> lock(Steps().mutex);
	Steps().current = std::move(previous_);
	// 1 フレームを大きく越えた段階は覚えておく (外側の段階も入るので、内訳がわかる)
	if (ms >= 30 && Steps().slow.size() < 1500) {
		char buffer[32];
		sprintf_s(buffer, " %.0fms; ", ms);
		Steps().slow += std::string(category_) + ": " + name_ + buffer;
	}
}

std::string Narrow(const std::wstring& text) {
	if (text.empty())
		return {};
	std::string out(
	    size_t(WideCharToMultiByte(CP_UTF8, 0, text.c_str(), int(text.size()), nullptr, 0, nullptr, nullptr)), '\0');
	WideCharToMultiByte(CP_UTF8, 0, text.c_str(), int(text.size()), out.data(), int(out.size()), nullptr, nullptr);
	return out;
}

} // namespace Engine::LoadProfile
