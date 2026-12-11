// FluidGpuTestsShared.h
// GPU 流体のテスト (FluidGpuTests*.cpp) の D3D11 の準備・粒子とバッファの型・テストの関数の宣言。
#pragma once
#define NOMINMAX
#include "../Engine/Fluid/FluidMorphShape.h"
#include "../Engine/Fluid/SlimeEngulfShape.h"
#include "../Engine/Fluid/FluidEmission.h"
#include "../Game/Chrono/SlimeWeaponRules.h"
#include "../Game/Chrono/SlimeTentacleRules.h"
#include "../Engine/Fluid/FluidVolumeDomain.h"
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <DirectXMath.h>
#include <DirectXPackedVector.h>
#include <wrl.h>
#include <wincodec.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>
#include <map>
#include <fstream>
using Microsoft::WRL::ComPtr;
using namespace DirectX;
using namespace DirectX::PackedVector;

inline void Check(HRESULT h) {
	if (FAILED(h)) {
		char msg[64];
		sprintf_s(msg, "HRESULT 0x%08x", (unsigned)h);
		throw std::runtime_error(msg);
	}
}
inline void Require(bool value, const char* message) {
	if (!value)
		throw std::runtime_error(message);
}
// テストで使う流体の粒子 1 つ (シェーダーの構造化バッファと同じ並び)
struct Particle {
	XMFLOAT3 position;
	float density;
	XMFLOAT3 velocity;
	float pressure;
	XMFLOAT4 color;
	float type;
	XMFLOAT3 pad;
};
// テストで流体を寄せる形 1 つ (行列の 3 行と形の情報)
struct Shape {
	XMFLOAT4 r[3];
	XMFLOAT4 info;
};
// 流体のボリュームのシェーダーへ渡す定数 (原点・マスの大きさ・数・前のフレームの値)
struct VolumeCB {
	XMFLOAT3 origin;
	float cell;
	UINT size[3], count;
	XMFLOAT3 previous;
	float history;
	float dt, iso, axis, debug;
	XMFLOAT4 colors[3];
	XMFLOAT3 playerBodyCenter{};
	float playerDecoration = 0;
	XMFLOAT3 playerForward{0, 0, 1};
	float playerFaceCamera = 0;
	XMFLOAT3 playerRadii{2.55f, 1.8f, 2.55f};
	float playerMotion = 0;
	XMFLOAT3 playerSlope{};
	float playerAir = 0;
	XMFLOAT4 playerLiquidCore{};
	XMFLOAT4 playerMorph{};
	XMFLOAT4 sunDirection{};
};
// テストで使う GPU のバッファと SRV・UAV
struct Buffer {
	ComPtr<ID3D11Buffer> resource;
	ComPtr<ID3D11ShaderResourceView> srv;
	ComPtr<ID3D11UnorderedAccessView> uav;
};
// テストで使う 3D テクスチャと SRV・UAV
struct Texture {
	ComPtr<ID3D11Texture3D> resource;
	ComPtr<ID3D11ShaderResourceView> srv;
	ComPtr<ID3D11UnorderedAccessView> uav;
	UINT size;
};
// 流体のシェーダーを D3D11 で動かして結果を読み戻すテスト用の GPU の環境
class Gpu {
public:
	ComPtr<ID3D11Device> device;
	ComPtr<ID3D11DeviceContext> context;
	ComPtr<ID3D11SamplerState> sampler;
	std::map<std::string, ComPtr<ID3D11ComputeShader>> kernels;
	Gpu() {
		D3D_FEATURE_LEVEL feature;
		Check(D3D11CreateDevice(
		    nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &device, &feature, &context));
		D3D11_SAMPLER_DESC desc{};
		desc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
		desc.AddressU = desc.AddressV = desc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
		desc.MaxLOD = D3D11_FLOAT32_MAX;
		Check(device->CreateSamplerState(&desc, &sampler));
		auto s = sampler.Get();
		context->CSSetSamplers(0, 1, &s);
		context->PSSetSamplers(0, 1, &s);
	}
	ComPtr<ID3DBlob> Compile(
	    const wchar_t* file, const char* entry, const char* target,
	    ID3DInclude* includes = D3D_COMPILE_STANDARD_FILE_INCLUDE) {
		ComPtr<ID3DBlob> code, error;
		HRESULT h = D3DCompileFromFile(
		    file, nullptr, includes, entry, target, D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3, 0,
		    &code, &error);
		if (FAILED(h) && error)
			fprintf(stderr, "%s\n", (const char*)error->GetBufferPointer());
		Check(h);
		return code;
	}
	void Kernel(const char* entry, bool simulation = false) {
		auto code = Compile(
		    simulation ? L"Resources/Shaders/FluidSimCS.hlsl" : L"Resources/Shaders/FluidVolumeCS.hlsl", entry,
		    "cs_5_0");
		Check(device->CreateComputeShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, &kernels[entry]));
	}
	Buffer MakeBuffer(UINT count, UINT stride, const void* data = nullptr) {
		Buffer result;
		D3D11_BUFFER_DESC d{};
		d.ByteWidth = count * stride;
		d.Usage = D3D11_USAGE_DEFAULT;
		d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
		d.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
		d.StructureByteStride = stride;
		D3D11_SUBRESOURCE_DATA initial{data, 0, 0};
		Check(device->CreateBuffer(&d, data ? &initial : nullptr, &result.resource));
		Check(device->CreateShaderResourceView(result.resource.Get(), nullptr, &result.srv));
		Check(device->CreateUnorderedAccessView(result.resource.Get(), nullptr, &result.uav));
		return result;
	}
	Texture MakeTexture(UINT size) {
		Texture t;
		t.size = size;
		D3D11_TEXTURE3D_DESC d{};
		d.Width = d.Height = d.Depth = size;
		d.MipLevels = 1;
		d.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
		d.Usage = D3D11_USAGE_DEFAULT;
		d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
		Check(device->CreateTexture3D(&d, nullptr, &t.resource));
		Check(device->CreateShaderResourceView(t.resource.Get(), nullptr, &t.srv));
		Check(device->CreateUnorderedAccessView(t.resource.Get(), nullptr, &t.uav));
		return t;
	}
	ComPtr<ID3D11Buffer> Constant(UINT bytes) {
		D3D11_BUFFER_DESC d{};
		d.ByteWidth = (bytes + 15) & ~15U;
		d.Usage = D3D11_USAGE_DEFAULT;
		d.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		ComPtr<ID3D11Buffer> b;
		Check(device->CreateBuffer(&d, nullptr, &b));
		return b;
	}
	void Unbind() {
		ID3D11UnorderedAccessView* uavs[8]{};
		context->CSSetUnorderedAccessViews(0, 8, uavs, nullptr);
		ID3D11ShaderResourceView* srvs[9]{};
		context->CSSetShaderResources(0, 9, srvs);
		context->PSSetShaderResources(0, 9, srvs);
		context->VSSetShaderResources(0, 9, srvs);
		context->OMSetRenderTargets(0, nullptr, nullptr);
	}
	void Dispatch(const char* name, UINT x, UINT y = 1, UINT z = 1) {
		context->CSSetShader(kernels.at(name).Get(), nullptr, 0);
		context->Dispatch(x, y, z);
	}
	template<class T> std::vector<T> Read(Buffer& b) {
		Unbind();
		D3D11_BUFFER_DESC d;
		b.resource->GetDesc(&d);
		d.BindFlags = d.MiscFlags = d.StructureByteStride = 0;
		d.Usage = D3D11_USAGE_STAGING;
		d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
		ComPtr<ID3D11Buffer> staging;
		Check(device->CreateBuffer(&d, nullptr, &staging));
		context->CopyResource(staging.Get(), b.resource.Get());
		D3D11_MAPPED_SUBRESOURCE m{};
		Check(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &m));
		std::vector<T> result(d.ByteWidth / sizeof(T));
		memcpy(result.data(), m.pData, d.ByteWidth);
		context->Unmap(staging.Get(), 0);
		return result;
	}
	std::vector<XMFLOAT4> Read(Texture& t) {
		Unbind();
		D3D11_TEXTURE3D_DESC d;
		t.resource->GetDesc(&d);
		d.BindFlags = 0;
		d.Usage = D3D11_USAGE_STAGING;
		d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
		ComPtr<ID3D11Texture3D> staging;
		Check(device->CreateTexture3D(&d, nullptr, &staging));
		context->CopyResource(staging.Get(), t.resource.Get());
		D3D11_MAPPED_SUBRESOURCE m{};
		Check(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &m));
		std::vector<XMFLOAT4> result(t.size * t.size * t.size);
		for (UINT z = 0; z < t.size; ++z)
			for (UINT y = 0; y < t.size; ++y) {
				auto row = (const HALF*)((const char*)m.pData + z * m.DepthPitch + y * m.RowPitch);
				for (UINT x = 0; x < t.size; ++x)
					result[(z * t.size + y) * t.size + x] = XMFLOAT4(
					    XMConvertHalfToFloat(row[x * 4]), XMConvertHalfToFloat(row[x * 4 + 1]),
					    XMConvertHalfToFloat(row[x * 4 + 2]), XMConvertHalfToFloat(row[x * 4 + 3]));
			}
		context->Unmap(staging.Get(), 0);
		return result;
	}
};
inline UINT Hash(const XMFLOAT3& p) {
	return ((UINT)(int)floor(p.x / .4f) * 73856093U ^ (UINT)(int)floor(p.y / .4f) * 19349663U ^
	        (UINT)(int)floor(p.z / .4f) * 83492791U) &
	       65535U;
}
inline Particle MakeParticle(float x, float y, float z, float type) {
	return {
	    {x, y, z},
	    type == 1 ? 125.0f : 275.0f,
	    {0, 0, 0},
	    0,
	    {type == 0 ? 0.05f : 0.1f, 0.8f, type == 0 ? 0.05f : 1.0f, 1},
	    type,
	    {0, 0, 0}};
}
void TestPbf(Gpu& g);
void TestLiquefyRetention(Gpu& g);
void TestReversalSymmetry(Gpu& g);
void TestChronoLiquid(Gpu& g);
void TestStreamEmission(Gpu& g);
std::vector<Particle> TestSettledPlayer(Gpu& g);
// テクスチャを PNG に書き出す (FluidGpuTestsVolume.cpp)
void WritePng(ID3D11Device* device, ID3D11DeviceContext* context, ID3D11Texture2D* source, const wchar_t* path);
void TestVolume(
    Gpu& g, int waterLayers = 2, float waterOffset = 0, bool draw = true, float spacing = .2f,
    bool expandedSlime = false, const std::vector<Particle>* player = nullptr, float voxelSize = .25f);
