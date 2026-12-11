#pragma once
#include <cstdint>
#include <string>
#include <thread>
#include <memory>
#include <mutex>
#include <functional>
#include <vector>

namespace httplib {
class Server;
}

namespace Engine {

// プロファイラへ送る 1 フレームの計測値 (FPS・描画数など)
struct ProfilerData {
	uint32_t frameNumber;
	float fps;
	float deltaTime;
	uint32_t drawCalls;
	uint32_t particleCount;
	uint32_t lightCount;
	float playerX;
	float playerY;
	float playerZ;
	float cpuLogicTimeMs;
	float gpuRenderTimeMs;
	float systemRamUsageMB;
	float videoRamUsageMB;
	std::string eventMarker;
};

// プロファイラへ送る読み込み済みアセットの情報
struct AssetInfo {
	std::string name;
	std::string type;
	float sizeMB;
	std::string details;
	int refCount;
	std::string status;
};

// 計測値とアセットの情報を HTTP でブラウザのプロファイラへ送るシングルトン
class NetworkProfiler {
public:
	static NetworkProfiler& GetInstance();

	bool Initialize(int port = 8080);
	void Shutdown();

	// 毎フレームの終わりに呼び、内部の計測値を更新する
	void CommitFrame();

	// データの設定
	void SetFPS(float fps);
	void SetDeltaTime(float dt);
	void SetDrawCalls(uint32_t count);
	void SetParticleCount(uint32_t count);
	void SetLightCount(uint32_t count);
	void SetPlayerPos(float x, float y, float z);
	void SetCpuLogicTime(float ms);
	void SetGpuRenderTime(float ms);
	void SetSystemRamUsage(float mb);
	void SetVideoRamUsage(float mb);
	void SetEventMarker(const std::string& marker);

	ProfilerData GetData();

	// アセットの追跡
	void RegisterAsset(const std::string& name, const std::string& type, float sizeMB, const std::string& details);

	std::vector<AssetInfo> GetAssets();

	using ParameterUpdateCallback =
	    std::function<void(const std::string& target, const std::string& property, float value)>;
	using ParameterGetCallback = std::function<std::string()>; // 現在のパラメータを JSON 文字列で返す

	void SetParameterUpdateCallback(ParameterUpdateCallback cb);

	void SetParameterGetCallback(ParameterGetCallback cb);

private:
	NetworkProfiler();
	~NetworkProfiler();

	void ServerThreadRun();

	ProfilerData data_ = {};
	std::mutex dataMutex_;

	std::vector<AssetInfo> registeredAssets_;
	std::mutex assetMutex_;

	ParameterUpdateCallback paramUpdateCb_;
	ParameterGetCallback paramGetCb_;

	std::unique_ptr<httplib::Server> server_;
	std::unique_ptr<std::thread> serverThread_;
	int port_ = 8080;
	bool isRunning_ = false;
};

} // namespace Engine
