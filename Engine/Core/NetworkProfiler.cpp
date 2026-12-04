#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#pragma warning(push)
#pragma warning(disable : 4127)
#include "../../externals/httplib/httplib.h"
#pragma warning(pop)
#include "../ThirdParty/nlohmann/json.hpp"

#include "NetworkProfiler.h"
#include <iostream>

#pragma comment(lib, "ws2_32.lib")

#include <string>

namespace Engine {

bool NetworkProfiler::Initialize(int port) {
	if (isRunning_)
		return false;

	port_ = port;
	isRunning_ = true;
	server_ = std::make_unique<httplib::Server>();

	// CORS の設定
	auto set_cors_headers = [](httplib::Response& res) {
		res.set_header("Access-Control-Allow-Origin", "*");
		res.set_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
		res.set_header("Access-Control-Allow-Headers", "Content-Type");
	};

	server_->Options(
	    ".*", [set_cors_headers](const httplib::Request&, httplib::Response& res) { set_cors_headers(res); });

	// エンドポイント: 計測値の取得
	server_->Get("/api/metrics", [this, set_cors_headers](const httplib::Request& req, httplib::Response& res) {
		(void)req;
		set_cors_headers(res);

		ProfilerData currentData = GetData();

		nlohmann::json j;
		j["frameNumber"] = currentData.frameNumber;
		j["fps"] = currentData.fps;
		j["deltaTime"] = currentData.deltaTime;
		j["drawCalls"] = currentData.drawCalls;
		j["particleCount"] = currentData.particleCount;
		j["lightCount"] = currentData.lightCount;
		j["playerX"] = currentData.playerX;
		j["playerY"] = currentData.playerY;
		j["playerZ"] = currentData.playerZ;
		j["cpuLogicTimeMs"] = currentData.cpuLogicTimeMs;
		j["gpuRenderTimeMs"] = currentData.gpuRenderTimeMs;
		j["systemRamUsageMB"] = currentData.systemRamUsageMB;
		j["videoRamUsageMB"] = currentData.videoRamUsageMB;
		j["eventMarker"] = currentData.eventMarker;

		res.set_content(j.dump(), "application/json");
	});

	// エンドポイント: パラメータの取得
	server_->Get("/api/parameters", [this, set_cors_headers](const httplib::Request& req, httplib::Response& res) {
		(void)req;
		set_cors_headers(res);
		std::string paramJson = "{}";
		{
			std::lock_guard<std::mutex> lock(dataMutex_);
			if (paramGetCb_) {
				paramJson = paramGetCb_();
			}
		}
		res.set_content(paramJson, "application/json");
	});

	// エンドポイント: パラメータの更新
	server_->Post("/api/parameters", [this, set_cors_headers](const httplib::Request& req, httplib::Response& res) {
		set_cors_headers(res);
		try {
			auto j = nlohmann::json::parse(req.body);
			std::string target = j.value("target", "");
			std::string prop = j.value("property", "");
			float val = j.value("value", 0.0f);

			{
				std::lock_guard<std::mutex> lock(dataMutex_);
				if (paramUpdateCb_) {
					paramUpdateCb_(target, prop, val);
				}
			}
			res.set_content("{\"status\":\"ok\"}", "application/json");
		} catch (...) {
			res.status = 400;
			res.set_content("{\"status\":\"error\", \"message\":\"Invalid JSON\"}", "application/json");
		}
	});

	// エンドポイント: アセット一覧の取得
	server_->Get("/api/assets", [this, set_cors_headers](const httplib::Request& req, httplib::Response& res) {
		(void)req;
		set_cors_headers(res);

		auto assets = GetAssets();
		nlohmann::json j = nlohmann::json::array();
		for (const auto& a : assets) {
			nlohmann::json obj;
			obj["name"] = a.name;
			obj["type"] = a.type;
			obj["size"] = a.sizeMB;

			char sizeBuf[32];
			snprintf(sizeBuf, sizeof(sizeBuf), "%.1f MB", a.sizeMB);
			obj["sizeStr"] = std::string(sizeBuf);

			obj["details"] = a.details;
			obj["refCount"] = a.refCount;
			obj["status"] = a.status;
			j.push_back(obj);
		}
		res.set_content(j.dump(), "application/json");
	});

	// 裏のスレッドでサーバーを起動する
	serverThread_ = std::make_unique<std::thread>(&NetworkProfiler::ServerThreadRun, this);

	return true;
}

void NetworkProfiler::ServerThreadRun() {
	std::cout << "[NetworkProfiler] Starting HTTP server on port " << port_ << std::endl;
	// この PC の中だけで待ち受ける (0.0.0.0 だと外から届くため、Windows がネットワークの許可を求める)
	server_->listen("127.0.0.1", port_);
}

void NetworkProfiler::Shutdown() {
	if (!isRunning_)
		return;

	if (server_) {
		server_->stop();
	}

	if (serverThread_ && serverThread_->joinable()) {
		serverThread_->join();
	}

	server_.reset();
	serverThread_.reset();
	isRunning_ = false;
	std::cout << "[NetworkProfiler] Server stopped." << std::endl;
}

NetworkProfiler::NetworkProfiler() = default;

NetworkProfiler::~NetworkProfiler() {
	Shutdown();
}

void NetworkProfiler::CommitFrame() {
	std::lock_guard<std::mutex> lock(dataMutex_);
	data_.frameNumber++;
}

} // namespace Engine

namespace Engine {

auto NetworkProfiler::GetInstance() -> NetworkProfiler& {
	static NetworkProfiler instance;
	return instance;
}

void NetworkProfiler::SetFPS(float fps) {
	std::lock_guard<std::mutex> lock(dataMutex_);
	data_.fps = fps;
}

void NetworkProfiler::SetDeltaTime(float dt) {
	std::lock_guard<std::mutex> lock(dataMutex_);
	data_.deltaTime = dt;
}

void NetworkProfiler::SetDrawCalls(uint32_t count) {
	std::lock_guard<std::mutex> lock(dataMutex_);
	data_.drawCalls = count;
}

void NetworkProfiler::SetParticleCount(uint32_t count) {
	std::lock_guard<std::mutex> lock(dataMutex_);
	data_.particleCount = count;
}

void NetworkProfiler::SetLightCount(uint32_t count) {
	std::lock_guard<std::mutex> lock(dataMutex_);
	data_.lightCount = count;
}

void NetworkProfiler::SetPlayerPos(float x, float y, float z) {
	std::lock_guard<std::mutex> lock(dataMutex_);
	data_.playerX = x;
	data_.playerY = y;
	data_.playerZ = z;
}

void NetworkProfiler::SetCpuLogicTime(float ms) {
	std::lock_guard<std::mutex> lock(dataMutex_);
	data_.cpuLogicTimeMs = ms;
}

void NetworkProfiler::SetGpuRenderTime(float ms) {
	std::lock_guard<std::mutex> lock(dataMutex_);
	data_.gpuRenderTimeMs = ms;
}

void NetworkProfiler::SetSystemRamUsage(float mb) {
	std::lock_guard<std::mutex> lock(dataMutex_);
	data_.systemRamUsageMB = mb;
}

void NetworkProfiler::SetVideoRamUsage(float mb) {
	std::lock_guard<std::mutex> lock(dataMutex_);
	data_.videoRamUsageMB = mb;
}

void NetworkProfiler::SetEventMarker(const std::string& marker) {
	std::lock_guard<std::mutex> lock(dataMutex_);
	data_.eventMarker = marker;
}

auto NetworkProfiler::GetData() -> ProfilerData {
	std::lock_guard<std::mutex> lock(dataMutex_);
	return data_;
}

void NetworkProfiler::RegisterAsset(
    const std::string& name, const std::string& type, float sizeMB, const std::string& details) {
	std::lock_guard<std::mutex> lock(assetMutex_);
	AssetInfo info;
	info.name = name;
	info.type = type;
	info.sizeMB = sizeMB;
	info.details = details;
	info.refCount = 1;
	info.status = "loaded";
	registeredAssets_.push_back(info);
}

auto NetworkProfiler::GetAssets() -> std::vector<AssetInfo> {
	std::lock_guard<std::mutex> lock(assetMutex_);
	return registeredAssets_;
}

void NetworkProfiler::SetParameterUpdateCallback(ParameterUpdateCallback cb) {
	std::lock_guard<std::mutex> lock(dataMutex_);
	paramUpdateCb_ = cb;
}

void NetworkProfiler::SetParameterGetCallback(ParameterGetCallback cb) {
	std::lock_guard<std::mutex> lock(dataMutex_);
	paramGetCb_ = cb;
}

} // namespace Engine
