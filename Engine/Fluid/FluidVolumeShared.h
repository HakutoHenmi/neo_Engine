// FluidVolumeShared.h
// 流体の体積の描画 (FluidVolume*.cpp) で使う、格子の大きさ・遠くの水の定数と、GPU に渡す定数バッファの形。
#pragma once
#include "FluidVolumeDomain.h"
#include "../Graphics/Renderer.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <d3dcompiler.h>
#include <d3dx12.h>

namespace Engine {

inline constexpr UINT kVolumeWidth = 176;
inline constexpr UINT kVolumeHeight = 64;
inline constexpr UINT kFarWaterWidth = 128, kFarWaterHeight = 64;
inline constexpr float kFarWaterCell = 1.f;
// interior: x は体の中から見る量 (結果画面の「おなかの中」)、y はそれより手前を体の中の物として見せる深さ
struct FarWaterConstants {
	Vector3 origin;
	float cell;
	UINT dimensions[3];
	UINT enabled;
	Vector4 interior;
};
inline constexpr float kVoxelSize = 0.56f;
inline constexpr float kVolumeHalfWidth = kVolumeWidth * kVoxelSize * 0.5f;
inline constexpr D3D12_RESOURCE_STATES kVolumeRead = static_cast<D3D12_RESOURCE_STATES>(
    D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
// VolumeSettings (b1) と同じ並び。256 バイトに詰めた CBFrame ではない。
struct VolumeConstants {
	Vector3 origin;
	float cell;
	UINT dimensions[3];
	UINT count;
	Vector3 previousOrigin;
	float historyValid;
	float dt, iso, axis, debug;
	Vector4 colors[3];
	Vector3 playerBodyCenter;
	float playerDecoration;
	Vector3 playerForward;
	float playerFaceCamera;
	Vector3 playerRadii;
	float playerMotion;
	Vector3 playerSlope;
	float playerAir;
	Vector4 playerLiquidCore; // 描画専用: 位置と有効化。
	Vector4 playerMorph;      // 形・物理上の質量の倍率・主な粒子数・有効かどうか。
	Vector4 sunDirection;     // 描画専用: 光の進む向きと強さ。
};
inline constexpr UINT kVolumeComputeConstantCount = 44;

} // namespace Engine
