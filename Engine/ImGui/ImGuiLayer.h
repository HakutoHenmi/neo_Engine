#pragma once
// ===============================
//  ImGuiLayer : ImGui初期化/描画/エディターレイアウト
// ===============================
#include "../Core/GameObject.h"
#include "../Core/WindowDX.h"
#include "imgui.h"
#include <Windows.h>
#include <d3d12.h>
#include <string>
#include <vector>

namespace Engine {

// Dear ImGui の初期化・フレームの開始と終了・描画を DirectX 12 に合わせて行う
class ImGuiLayer {
public:
	bool Initialize(
	    HWND hwnd, WindowDX& dx, ID3D12DescriptorHeap* srvHeap, D3D12_CPU_DESCRIPTOR_HANDLE fontCpuHandle,
	    D3D12_GPU_DESCRIPTOR_HANDLE fontGpuHandle, float jpFontSize = 15.0f,
	    const char* jpFontPath = "Resources/Textures/fonts/Huninn/Huninn-Regular.ttf");

	void NewFrame(WindowDX& dx);

	void Render(WindowDX& dx);
	void Render(ID3D12GraphicsCommandList* commands);
	void Shutdown();

	ImFont* GetDefaultFont() const {
		return fontDefault_;
	}
	ImFont* GetJPFont() const {
		return fontJP_;
	}

private:
	ID3D12DescriptorHeap* srvHeap_ = nullptr;
	ImFont* fontDefault_ = nullptr;
	ImFont* fontJP_ = nullptr;

	int selectedObjectIndex_ = -1;
	std::string currentDir_ = "Resources";
};

} // namespace Engine
