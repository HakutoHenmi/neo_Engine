#pragma once
#include <Windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl.h>
#include <filesystem>
#include <string>
#include <fstream>
#include "../../externals/Streamline/include/sl.h"
#include "../../externals/Streamline/include/sl_dlss.h"
namespace Engine {
bool VerifyDlssDll(const wchar_t* path);
// DLSS のエラーは常に %LOCALAPPDATA%/LiquidTime/dlss-error.log に残し、プレイヤーの PC での失敗を追えるようにする
void AppendDlssErrorLog(const char* text);
// 必要なときだけ動的に読み込む SDK。DLL が無くても通常の D3D12 で動く。
class DlssRuntime {
	HMODULE module_ = nullptr;
	bool initialized_ = false, supported_ = false;
	Microsoft::WRL::ComPtr<ID3D12Device> hookDevice_;
	PFun_slShutdown* shutdown_ = nullptr;
	PFun_slSetD3DDevice* device_ = nullptr;
	PFun_slUpgradeInterface* upgrade_ = nullptr;
	PFun_slGetNewFrameToken* token_ = nullptr;
	PFun_slSetConstants* constants_ = nullptr;
	PFun_slSetTagForFrame* tag_ = nullptr;
	PFun_slEvaluateFeature* evaluate_ = nullptr;
	PFun_slIsFeatureSupported* support_ = nullptr;
	PFun_slGetFeatureFunction* feature_ = nullptr;
	PFun_slDLSSSetOptions* options_ = nullptr;
	PFun_slDLSSGetOptimalSettings* optimal_ = nullptr;
	template<class T> bool load(T*& function, const char* name) {
		function = reinterpret_cast<T*>(GetProcAddress(module_, name));
		return function != nullptr;
	}
	std::string status_ = "SDK unavailable";
	uint32_t frame_ = 0;
	sl::DLSSMode mode_ = sl::DLSSMode::eMaxQuality;

public:
	static DlssRuntime& Get();
	bool Supported() const {
		return supported_;
	}
	const std::string& Status() const {
		return status_;
	}
	void Initialize();
	void SetDevice(ID3D12Device* device, LUID luid);
	void UpgradeSwapchain(Microsoft::WRL::ComPtr<IDXGISwapChain4>& swapchain);
	void UpgradeFactory(Microsoft::WRL::ComPtr<IDXGIFactory7>& factory);
	HRESULT CreateQueue(ID3D12Device* device, const D3D12_COMMAND_QUEUE_DESC& description, ID3D12CommandQueue** queue);
	// upscale=false は DLAA: 入力と出力が同じ大きさで、アンチエイリアスだけに使う
	bool QualitySize(UINT width, UINT height, UINT& inputWidth, UINT& inputHeight, bool upscale = true);
	bool Evaluate(
	    ID3D12GraphicsCommandList* list, ID3D12Resource* color, ID3D12Resource* depth, ID3D12Resource* motion,
	    ID3D12Resource* output, ID3D12Resource* exposure, const sl::Constants& camera, UINT width, UINT height);
	void Shutdown();
	void Unload();
};
} // namespace Engine
