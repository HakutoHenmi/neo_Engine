// RendererShared.h
// Renderer の実装 (Renderer*.cpp) が読み込むヘッダーと、画面を消す色・行列の変換・LOD を作る途中の結果。
#pragma once
#include <stdexcept>
#include "Renderer.h"
#include "../Scene/LoadingScreen.h"
#include "DlssRuntime.h"
#include "Model.h"
#include "StaticLod.h"
#include "ShadowCaster.h"
#include "../Camera/CameraMatrices.h"
#include "../Core/PathUtils.h"
#include "../Core/LoadProfile.h"
#include "../Core/JobSystem.h"
#include "ShaderCache.h"
#include "../Time/TimeManager.h"
#include "../../Game/ObjectTypes.h"

#include <algorithm>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstring>
#include <numeric>
#include <fstream>
#include <filesystem>

#include <directxmath.h>
#include <d3dcompiler.h>
#include <d3dx12.h>
#include "../Core/UnicodeUtils.h"
#ifdef _MSC_VER
#pragma warning(disable : 4865)
#endif

#pragma comment(lib, "d3dcompiler.lib")

namespace Engine {

// クリア値の定数定義
inline const float kPPSceneClearColor[] = {0.1f, 0.25f, 0.5f, 1.0f};
inline const float kFinalSceneClearColor[] = {0.0f, 0.0f, 0.0f, 1.0f};
inline Matrix4x4 XMToM4(const DirectX::XMMATRIX& xm) {
	Matrix4x4 out{};
	DirectX::XMStoreFloat4x4(reinterpret_cast<DirectX::XMFLOAT4X4*>(&out), xm);
	return out;
}
// モデルの範囲の箱が描く形を収めている静的なインスタンス描画のメッシュ: 画面外のものは飛ばす
inline bool CullableInstances(const std::string& shader) {
	return shader == "EnvironmentSurface" || shader == "MeadowGrass" || shader == "CitySurface" ||
	       shader == "LowpolySurface";
}
inline XMMATRIX M4ToXM(const Matrix4x4& m) {
	return XMLoadFloat4x4(reinterpret_cast<const XMFLOAT4X4*>(&m));
}
// 1 つのメッシュの LOD を作る途中の結果 (簡略化したモデルは、まだ models_ に入れていない)
struct Renderer::LodJob {
	uint32_t mesh = 0;
	bool grassCards = false, authoredLeaves = false, valid = false;
	SceneryLods lod;
	std::array<std::shared_ptr<Model>, 2> reduced;
};

} // namespace Engine
