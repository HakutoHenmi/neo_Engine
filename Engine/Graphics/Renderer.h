// Engine/Renderer.h
#pragma once

#include <cstdint>
#include <algorithm>
#include <cmath>
#include <array>
#include <memory> // std::shared_ptr のため
#include <string>
#include <unordered_map>
#include <vector>
#include <functional>
#include <atomic>
#include <mutex>

// テキスト描画用
#include "DynamicGlyphCache.h"

#include <d3d12.h>
#include <wrl/client.h>

#include "../Camera/Camera.h"
#include "../Math/Matrix4x4.h"
#include "../Math/Transform.h"
#include "../Core/WindowDX.h"

// Modelクラスを利用するためインクルード
#include "Model.h"
#include "RendererTypes.h"
#include "RendererState.h"

namespace Game {
struct BoxColliderComponent;
struct ContactInfo;
} // namespace Game

namespace Engine {

// DirectX 12 の描画をまとめて受け持つシングルトン (メッシュ・スプライト・ライト・ポストエフェクト・流体)
class Renderer final : private RendererTypes::RendererState {
public:
	// 型と定数は RendererTypes.h にある。Renderer::型名 のままでも使えるよう、ここで別名を付ける
	using MeshHandle = RendererTypes::MeshHandle;
	using TextureHandle = RendererTypes::TextureHandle;
	using SpriteDesc = RendererTypes::SpriteDesc;
	using CollisionRequest = RendererTypes::CollisionRequest;
	using DirectionalLight = RendererTypes::DirectionalLight;
	using PointLight = RendererTypes::PointLight;
	using SpotLight = RendererTypes::SpotLight;
	using AreaLight = RendererTypes::AreaLight;
	static constexpr int kMaxDirLights = RendererTypes::kMaxDirLights;
	static constexpr int kMaxPointLights = RendererTypes::kMaxPointLights;
	static constexpr int kMaxSpotLights = RendererTypes::kMaxSpotLights;
	static constexpr int kMaxAreaLights = RendererTypes::kMaxAreaLights;
	using LightCB = RendererTypes::LightCB;
	using PostProcessParams = RendererTypes::PostProcessParams;
	using GraphicsSettings = RendererTypes::GraphicsSettings;
	using SceneryLodStats = RendererTypes::SceneryLodStats;
	static constexpr uint32_t kFluidProfileStageCount = RendererTypes::kFluidProfileStageCount;
	using FluidProfileStage = RendererTypes::FluidProfileStage;
	using enum RendererTypes::FluidProfileStage;
	using FluidProfileStats = RendererTypes::FluidProfileStats;
	using CustomRenderTarget = RendererTypes::CustomRenderTarget;
	using PendingPaint = RendererTypes::PendingPaint;
	using GPUFluidParticle = RendererTypes::GPUFluidParticle;
	static constexpr float kLiquidBlendPacked = RendererTypes::kLiquidBlendPacked;
	using FluidMorphTarget = RendererTypes::FluidMorphTarget;
	using FluidTendril = RendererTypes::FluidTendril;
	static constexpr size_t kFluidMorphBodyCount = RendererTypes::kFluidMorphBodyCount;
	static constexpr uint32_t kFluidMorphAllBodies = RendererTypes::kFluidMorphAllBodies;
	static constexpr uint32_t kFrameCount = RendererTypes::kFrameCount;
	static constexpr uint32_t kPlayerFluidParticles = RendererTypes::kPlayerFluidParticles;
	using FluidBodySnapshot = RendererTypes::FluidBodySnapshot;
	using HydrantWaterSample = RendererTypes::HydrantWaterSample;
	using HydrantWaterSnapshot = RendererTypes::HydrantWaterSnapshot;
	static constexpr uint32_t kEffectFluidEnd = RendererTypes::kEffectFluidEnd;
	static constexpr float kPoolWaterType = RendererTypes::kPoolWaterType;
	static constexpr uint32_t kShadowMapSize = RendererTypes::kShadowMapSize;
	using FluidAABB = RendererTypes::FluidAABB;
	using SpriteDrawCall = RendererTypes::SpriteDrawCall;
	using Sprite9SliceDesc = RendererTypes::Sprite9SliceDesc;

	std::array<uint32_t, 2> DynamicSrvFrameRange() const {
		return {srvDynamicEnd_ - WindowDX::kSrvDynamicCountPerFrame, srvDynamicEnd_};
	}

	void ApplyGraphicsSettings(GraphicsSettings settings);
	void SetDlssQuality(bool enabled);
	void SetRtShadows(bool enabled);
	void SetRtReflections(bool enabled);
	void SetRtIndirect(bool enabled);
	const GraphicsSettings& GetGraphicsSettings() const {
		return graphicsSettings_;
	}
	bool SaveGraphicsSettings() const;
	void LoadGraphicsSettings();
	bool SupportsRayTracing() const;
	bool RtShadowsAvailable() const {
		return bool(psoRtShadow_);
	}
	bool RtLightingAvailable() const {
		return bool(psoRtLighting_);
	}
	uint32_t RtLightingFrames() const {
		return rtLightingFrames_;
	}
	uint32_t RtReflectionPixels() const {
		return rtReflectionPixels_;
	}
	uint32_t RtIndirectPixels() const {
		return rtIndirectPixels_;
	}
	uint32_t RtReflectionHits() const {
		return rtReflectionHits_;
	}
	uint32_t RtIndirectHits() const {
		return rtIndirectHits_;
	}
	uint32_t RtShadowFrames() const {
		return rtShadowFrames_;
	}
	uint32_t RtShadowPixels() const {
		return rtShadowPixels_;
	}
	uint32_t RtLitPixels() const {
		return rtLitPixels_;
	}
	bool SupportsDlss() const;
	bool DlssActive() const {
		return dlssActive_ && SupportsDlss();
	}
	// 小さい画像からのアップスケール (QUALITY)。そうでなければ有効な DLSS は DLAA
	bool DlssUpscaling() const {
		return DlssActive() && (sceneWidth_ != WindowDX::kW || sceneHeight_ != WindowDX::kH);
	}
	uint32_t DlssEvaluatedFrames() const {
		return dlssEvaluatedFrames_;
	}
	uint32_t DlssHistoryResets() const {
		return dlssHistoryResets_;
	}
	std::string DlssStatus() const;

public:
	Renderer() = default;
	~Renderer();

	Renderer(const Renderer&) = delete;
	Renderer& operator=(const Renderer&) = delete;

	// カスタム描画ジョブの遅延実行
	using CustomDrawJob = std::function<void(ID3D12GraphicsCommandList*)>;
	void SetCustomDrawJob(CustomDrawJob job) {
		customDrawJob_ = job;
	}

	void SetPostEffect(const std::string& name);

private:
	// 中だけで使う型と定数 (RendererTypes.h) の別名
	using Mesh = RendererTypes::Mesh;
	using DrawCall = RendererTypes::DrawCall;
	using InstanceData = RendererTypes::InstanceData;
	using InstancedDrawCall = RendererTypes::InstancedDrawCall;
	using Texture = RendererTypes::Texture;
	using UploadRing = RendererTypes::UploadRing;
	static constexpr uint32_t kSrvStaticMax = RendererTypes::kSrvStaticMax;
	using FluidProfileFrame = RendererTypes::FluidProfileFrame;
	using FluidProfileSample = RendererTypes::FluidProfileSample;
	using TextVertex = RendererTypes::TextVertex;
	using LineVertex = RendererTypes::LineVertex;
	static constexpr uint32_t kMaxLineVertices = RendererTypes::kMaxLineVertices;
	static constexpr UINT kBloomLevels = RendererTypes::kBloomLevels;
	using BloomTarget = RendererTypes::BloomTarget;
	using MotionJob = RendererTypes::MotionJob;
	using RtTriangle = RendererTypes::RtTriangle;
	using RtGeometry = RendererTypes::RtGeometry;
	using RtInstance = RendererTypes::RtInstance;
	using RtFrame = RendererTypes::RtFrame;
	using CBFrame = RendererTypes::CBFrame;
	using PendingTexture = RendererTypes::PendingTexture;
	using SceneryLods = RendererTypes::SceneryLods;
	using PendingLod = RendererTypes::PendingLod;

	CustomDrawJob customDrawJob_ = nullptr;

public:
	bool Initialize(WindowDX* window);
	void Shutdown();

	void WaitGPU(); // 外部から安全な同期処理を呼べるようにする

	ID3D12Device* GetDevice() const {
		return dev_;
	}
	ID3D12GraphicsCommandList* GetCommandList() const {
		return list_;
	}
	static Renderer* GetInstance() {
		return instance_;
	}
	uint32_t RtTlasBuilds() const {
		return rtTlasBuilds_;
	}
	void PrepareDistanceLods(uint32_t mesh, bool grassCards = false, bool authoredLeaves = false);
	void SetDistanceLodEnabled(bool enabled) {
		distanceLodEnabled_ = enabled;
	}
	const SceneryLodStats& GetSceneryLodStats() const {
		return lastSceneryLodStats_;
	}
	std::array<uint32_t, 3> GetDistanceLodMeshes(uint32_t mesh) const;

	void BeginFrame(const float clearColorRGBA[4]);
	void EndFrame();

	void SetPostProcessEnabled(bool on) {
		ppEnabled_ = on;
	}
	bool GetPostProcessEnabled() const {
		return ppEnabled_;
	}

	void SetPostProcessParams(const PostProcessParams& p) {
		ppParams_ = p;
	}
	const PostProcessParams& GetPostProcessParams() const {
		return ppParams_;
	}

	void SetUseCubemapBackground(bool use) {
		cbFrame_.useCubemapBackground = use ? 1 : 0;
	}
	// 環境マップの空を、星空 (宇宙) へ少しずつ変える (0 で空のまま、1 で宇宙)。環境マップを使っているときだけ効く。
	// useCubemapBackground に 2 + 割合 x 1000 として入れる (SkyboxPS.hlsl が読む)
	void SetSkySpaceBlend(float blend);
	bool GetUseCubemapBackground() const {
		return cbFrame_.useCubemapBackground != 0;
	}

	// プロファイラ用統計データ取得
	uint32_t frameDrawCalls_ = 0;
	uint32_t frameParticleCount_ = 0;
	uint32_t GetDrawCallCount() const {
		return frameDrawCalls_;
	}
	uint32_t GetParticleCount() const {
		return frameParticleCount_;
	}
	Vector3 GetPlayerPos() const {
		return cbFrame_.playerPos;
	}

	void SetFluidProfilerEnabled(bool enabled);
	bool IsFluidProfilerEnabled() const {
		return fluidProfilerEnabled_;
	}
	const FluidProfileStats& GetFluidProfileStats() const {
		return fluidProfileStats_;
	}

	D3D12_GPU_DESCRIPTOR_HANDLE GetPostProcessSRV() const {
		return ppSrvGpu_;
	}

	// Gameシーンの最終出力テクスチャ。エディタUIからここを描画する。
	D3D12_GPU_DESCRIPTOR_HANDLE GetGameFinalSRV() const {
		return finalSrvGpu_;
	}

	// 描画領域を強制上書きするメソッド
	// これを呼び出すと、次回の BeginFrame()/EndFrame() において指定領域に描画される
	void SetGameViewport(float x, float y, float w, float h);

	// 描画領域を元（フルスクリーン）に戻すメソッド
	void ResetGameViewport();

	// 現在のメインレンダーターゲットと深度バッファの取得
	D3D12_CPU_DESCRIPTOR_HANDLE GetMainRTV() const {
		return ppRtv_;
	}
	D3D12_CPU_DESCRIPTOR_HANDLE GetMainDSV() const {
		return ppDepthDsv_;
	}

	// SRVヒープの取得（CustomDrawJob用）
	ID3D12DescriptorHeap* GetSrvHeap() const {
		return srvHeap_;
	}

	// スライム屈折用: 現在のシーン色をバックドロップへコピー
	void SnapshotSceneForRefraction(ID3D12GraphicsCommandList* list);
	D3D12_CPU_DESCRIPTOR_HANDLE GetBackdropSrvCpuMaster() const {
		return backdropSrvCpuMaster_;
	}

	// 液体メタボール用の専用レンダーターゲット
	void BeginLiquidPass();
	void EndLiquidPass();
	D3D12_GPU_DESCRIPTOR_HANDLE GetLiquidSrv() const {
		return liquidSrv_[0];
	}

	CustomRenderTarget CreateRenderTarget(uint32_t width, uint32_t height);
	void BeginCustomRenderTarget(const CustomRenderTarget& target);
	void EndCustomRenderTarget();

	void SetCamera(const Camera& camera);

	void SetAmbientColor(const Vector3& color);
	Vector3 GetAmbientColor() const {
		return lightCB_.ambientColor;
	}
	D3D12_GPU_VIRTUAL_ADDRESS GetLightCBAddr() const {
		return cbLightAddr_;
	}
	void SetDirectionalLight(const Vector3& dir, const Vector3& color, bool enabled = true);
	void SetPointLight(
	    int index, const Vector3& pos, const Vector3& color, float range, const Vector3& atten = {1.0f, 0.1f, 0.01f},
	    bool enabled = true);
	void SetSpotLight(
	    int index, const Vector3& pos, const Vector3& dir, const Vector3& color, float range, float innerCos,
	    float outerCos, const Vector3& atten = {1.0f, 0.1f, 0.01f}, bool enabled = true);
	void SetAreaLight(
	    int index, const Vector3& pos, const Vector3& color, float range, const Vector3& right, const Vector3& up,
	    float halfW, float halfH, const Vector3& atten = {1.0f, 0.1f, 0.01f}, bool enabled = true);

	void SetLightCB(const LightCB& cb) {
		lightCB_ = cb;
	}
	LightCB GetLightCB() const {
		return lightCB_;
	}

	TextureHandle LoadTexture2D(const std::string& filePath, bool sRGB = true);
	// NTC のテクスチャセットを GPU で BCn に復元する。names の順にハンドルを返す。
	// libntc.dll が無い・GPU が非対応などで失敗したら空を返すので、呼び出し側が代わりを使う
	std::vector<TextureHandle> LoadNtcTextureSet(const std::string& filePath, const std::vector<std::string>& names);
	// Begin～End の間の LoadTexture2D は場所 (ハンドル) だけ確保し、PrepareDistanceLods は予約だけする。
	// End で LOD の簡略化と画像の展開を並列に行い、まとめて GPU へ送る。End まで描画しないこと (ロード中の組み立て処理で使う)
	void BeginAssetBatch() {
		++assetBatchDepth_;
	}
	void EndAssetBatch();
	// 検証用: テクスチャの GPU リソース (PIXEL_SHADER_RESOURCE 状態)
	ID3D12Resource* GetTextureResource(TextureHandle handle) const {
		return handle < textures_.size() ? textures_[handle].res.Get() : nullptr;
	}
	// 名前付きで大きさに上限のある RGBA8 の塗りアトラスを使い回す。アップロードは呼び出し側がまとめる。
	TextureHandle UpdatePaintTexture(const std::string& name, uint32_t width, uint32_t height, const uint8_t* pixels);
	std::vector<PendingPaint> pendingPaint_;
	void FlushPaintUploads();
	MeshHandle LoadObjMesh(const std::string& objFilePath);
	bool LoadAdditionalAnimation(MeshHandle handle, const std::string& animPath);

	// キューブマップ読み込み (DDS) と Skybox 設定
	TextureHandle LoadCubeMap(const std::string& ddsPath);
	void SetSkyboxTexture(TextureHandle cubeMap);
	// 平行光源のシャドウマップ: 正方形の広さと光の向きの奥行き (ワールド単位)、カメラの前方へ
	// (広さに対する割合で) どれだけずらして中心を置くか。既定値は草原に合わせてある。
	void SetDirectionalShadowRange(float extent, float depth, float lead = 0);
	// 和風ポストプロセス用テクスチャ
	void SetSumiETextures(TextureHandle paper, TextureHandle vignette);

	TextureHandle GetSkyboxTexture() const {
		return skyboxCubeMapHandle_;
	}

	// 動的メッシュの作成と更新
	MeshHandle CreateDynamicMesh(const std::vector<VertexData>& vertices, const std::vector<uint32_t>& indices);
	void UpdateDynamicMesh(MeshHandle handle, const std::vector<VertexData>& vertices);

	// プリミティブ形状の動的生成
	MeshHandle CreateRingMesh(float outerRadius, float innerRadius, uint32_t segments);
	MeshHandle CreateCylinderMesh(float radius, float height, uint32_t segments);

	// テクスチャのSRVハンドルを取得 (ImGui::Imageでサムネイル表示用)
	UINT TextureMipLevels(TextureHandle handle) const {
		return handle < textures_.size() && textures_[handle].res ? textures_[handle].res->GetDesc().MipLevels : 0;
	}
	D3D12_GPU_DESCRIPTOR_HANDLE GetTextureSrvGpu(TextureHandle handle) const;

	// 通常メッシュ描画
	void DrawMesh(
	    MeshHandle mesh, TextureHandle texture, const Transform& transform, const Vector4& mulColor,
	    const std::string& shaderName = "Default", float reflectivity = 0.0f, bool useCubemap = false);
	void DrawMesh(
	    MeshHandle mesh, TextureHandle texture, const Matrix4x4& worldMatrix, const Vector4& mulColor,
	    const std::string& shaderName = "Default", float reflectivity = 0.0f, bool useCubemap = false);

	// インスタンス描画の予約
	void DrawMeshInstanced(
	    MeshHandle mesh, TextureHandle texture, const Transform& transform, const Vector4& mulColor,
	    const std::string& shaderName = "Default", const std::vector<TextureHandle>& extraTex = {});
	void DrawMeshInstanced(
	    MeshHandle mesh, TextureHandle texture, const Matrix4x4& worldMatrix, const Vector4& mulColor,
	    const std::string& shaderName = "Default", const std::vector<TextureHandle>& extraTex = {},
	    uint64_t motionId = 0);

	// パーティクル インスタンス描画
	void DrawParticleInstanced(
	    MeshHandle mesh, TextureHandle texture, const Transform& transform, const Vector4& mulColor,
	    const Vector4& uvScaleOffset, const std::string& shaderName = "Particle");

	// 液体（スライムメタボール）パーティクル インスタンス描画
	void DrawLiquidParticleInstanced(
	    MeshHandle mesh, TextureHandle tex, const Transform& transform, const Vector4& color,
	    const Vector4& uvScaleOffset, const std::string& shaderName);

	static float PackLiquidBlend(float motion, float slopeRight, float slopeForward);
	static float LiquidBlendMotion(float blend) {
		return blend < kLiquidBlendPacked ? blend : std::fmod(std::round(blend - kLiquidBlendPacked), 101.f) / 100.f;
	}
	static_assert(sizeof(FluidMorphTarget) == 128);
	std::vector<FluidMorphTarget> fluidMorphTargets_;
	static_assert(sizeof(FluidTendril) == 32);
	std::vector<FluidTendril> fluidTendrils_;
	void SetFluidTendrils(std::vector<FluidTendril> tendrils) {
		fluidTendrils_ = std::move(tendrils);
	}
	const std::vector<FluidTendril>& GetFluidTendrils() const {
		return fluidTendrils_;
	}
	// 変形のボリュームの領域が覆わなければならない追加の球 (中心 xyz, 半径 w)。投げたスライムなど。
	std::vector<Vector4> fluidVolumeExtras_;
	void SetFluidVolumeExtras(std::vector<Vector4> spheres) {
		fluidVolumeExtras_ = std::move(spheres);
	}
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoVolumeTendrils_;
	uint64_t fluidMorphRevision_ = 0, fluidMorphApplied_ = ~uint64_t(0);
	Microsoft::WRL::ComPtr<ID3D12Resource> fluidMorphScratch_, fluidMorphDummy_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoMorphKeys_, psoMorphSort_, psoMorphAssign_;
	ID3D12Resource* fluidMorphFrame_ = nullptr;
	uint32_t fluidMorphOffset_ = 0;
	float fluidSamplingScale_ = 1; // 持ち主の間隔の最大値 (描画の作業量に上限を設けるため)。
	void InitFluidMorph();
	// extraEntries: 箱と球の後ろに置いた坂の町の地面の高さの表の数 (見る範囲に含めないと、表は全部 0 と読まれる)
	void BindFluidMorphResources(ID3D12Resource* aabb, uint32_t offset = 0, uint32_t extraEntries = 0);
	uint32_t fluidMorphRetargetMask_ = kFluidMorphAllBodies;
	bool fluidMorphSeedPending_ = false;
	float fluidMorphDt_ = -1;
	void SetFluidMorphTargets(
	    std::vector<FluidMorphTarget> targets, uint64_t revision, uint32_t mask = kFluidMorphAllBodies,
	    bool seed = false, float frameDt = -1);
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoMorphMeasure_;
	Microsoft::WRL::ComPtr<ID3D12Resource> morphReadback_[2];
	bool morphPending_[2]{};
	uint64_t morphReadbackRevision_[2]{}, morphMeasuredRevision_ = 0;
	std::array<float, kFluidMorphBodyCount> morphErrors_ = []() {
		std::array<float, kFluidMorphBodyCount> values{};
		values.fill(1000);
		return values;
	}();
	void QueueMorphMeasure();
	void CollectMorphMeasure(uint32_t frame);
	bool FluidMorphReady(uint64_t revision, size_t body, float tolerance) const {
		return morphMeasuredRevision_ == revision && body < kFluidMorphBodyCount && morphErrors_[body] < tolerance;
	}

	Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSigFluid_;
	Microsoft::WRL::ComPtr<ID3D12Resource> gpuFluidBuffer_;
	Microsoft::WRL::ComPtr<ID3D12Resource> gpuFluidGridCountBuffer_;
	Microsoft::WRL::ComPtr<ID3D12Resource> gpuFluidGridOffsetBuffer_;
	Microsoft::WRL::ComPtr<ID3D12Resource> gpuFluidSortedParticlesBuffer_;
	Microsoft::WRL::ComPtr<ID3D12Resource> gpuFluidOriginalIndicesBuffer_;
	Microsoft::WRL::ComPtr<ID3D12Resource> gpuFluidPreviousBuffer_;
	Microsoft::WRL::ComPtr<ID3D12Resource> gpuFluidScratchBuffer_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoFluidSavePrevious_, psoFluidDelta_, psoFluidApply_,
	    psoFluidVelocity_;

	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoFluidEmit_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoFluidExtract_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoFluidSyncLostGroup_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoFluidAbsorbLostGroup_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoFluidInit_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoFluidClearOriginal_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoFluidClearCount_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoGPUFluidShadow_; // シャドウパス用
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoFluidCount_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoFluidPrefixSum_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoFluidSort_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoFluidSortVelocity_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoFluidDensity_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoFluidForce_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoFluidWriteBack_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoFluidDepthRender_[3];
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoFluidRender_[3];
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoFluidDebug_;
	const FluidBodySnapshot& GetFluidBodySnapshot() const {
		return fluidBodySnapshot_;
	}
	FluidBodySnapshot fluidBodySnapshot_;
	Microsoft::WRL::ComPtr<ID3D12Resource> fluidBodyReadback_[kFrameCount];
	Vector3 fluidBodyReadbackCore_[kFrameCount]{};
	bool fluidBodyPending_[kFrameCount]{};
	void CollectFluidBody(uint32_t frame);
	void QueueFluidBody();
	static constexpr uint32_t kHydrantAttackParticles = 12288, kHydrantGuardParticles = 3072;
	static constexpr uint32_t kHydrantWaterParticles = kHydrantAttackParticles + kHydrantGuardParticles;
	uint32_t hydrantAttackCursor_ = kPlayerFluidParticles,
	         hydrantGuardCursor_ = kPlayerFluidParticles + kHydrantAttackParticles;
	HydrantWaterSnapshot hydrantWaterSnapshot_;
	const HydrantWaterSnapshot& GetHydrantWaterSnapshot() const {
		return hydrantWaterSnapshot_;
	}
	bool hydrantWaterReadbackEnabled_ = false;
	void EnableHydrantWaterReadback(bool enabled);
	Microsoft::WRL::ComPtr<ID3D12Resource> hydrantWaterReadback_[kFrameCount];
	bool hydrantWaterPending_[kFrameCount]{};
	// 読み戻した粒の範囲 (坂の町の放水では水専用の流体の範囲を使う)
	uint32_t hydrantWaterReadCount_[kFrameCount]{};
	void CollectHydrantWater(uint32_t frame);
	void QueueHydrantWater();
	Vector3 slimeGround_{};
	bool slimeGrounded_ = false;
	// 消火栓の水が当たる地面の高さの表 (坂の町の放水)。原点 (x, z) から 1 マス cell の n×n (z の行ごと)。
	// 空なら今まで通り高さ 0.22 の平らな床。箱と球の後ろに積んで流体の計算へ渡す
	std::vector<float> hydrantTerrain_;
	float hydrantTerrainX_ = 0, hydrantTerrainZ_ = 0, hydrantTerrainCell_ = 1;
	uint32_t hydrantTerrainSize_ = 0;
	void SetHydrantTerrain(float x, float z, float cell, uint32_t n, std::vector<float> heights);
	void ClearHydrantTerrain();
	bool HydrantTerrainActive() const {
		return hydrantTerrainSize_ > 1 && hydrantTerrain_.size() == size_t(hydrantTerrainSize_) * hydrantTerrainSize_;
	}
	void SetSlimeGround(Vector3 slopeHeight, bool grounded);
	float slimeFaceCamera_ = 0;
	void SetSlimeFaceCamera(float blend) {
		slimeFaceCamera_ = blend;
	}
	// 形になった体の目の所 (体の中の、目の高さの真ん中の点。体の原点からの形の座標で、向きは体の前が +z)。
	// 有効なら、目は形の外の箱の真ん中ではなく、この点から前へ探して顔の面に付く (とげ・羽で箱が広がっても顔に付くように)
	// mouth なら目を出さず、この点を口の中の暗いかたまりにする (怪物の形)
	Vector4 slimeEyeAnchor_{};
	void SetSlimeEyeAnchor(const Vector3& local, bool active, bool mouth = false) {
		slimeEyeAnchor_ = {local.x, local.y, local.z, active ? (mouth ? 2.f : 1.f) : 0.f};
	}

	static constexpr uint32_t kTrailFluidStart = 32000, kTrailFluidCapacity = 16000;
	// 水専用の流体 (たまる水)。プレイヤーのスライムと同じ PBF の計算と体積の描画を、水の性質 (水の相) で使う。
	// 種類の値 kPoolWaterType で出すと、ほかの水しぶきと分けた専用の粒の範囲に入り、時間で消えない (いっぱいになると古い粒から出口へ戻る)
	// kPoolFluidCapacity: 標準の数 (坂の町の放水と水のデモの初期値)。kPoolFluidMaxCapacity: 水のデモで増やせる上限。
	// 粒のバッファは上限まで取るが、シミュレーションは実際に使った番号までしか回さないので、ほかのシーンの負荷は変わらない
	static constexpr uint32_t kPoolFluidStart = kTrailFluidStart + kTrailFluidCapacity, kPoolFluidCapacity = 24576,
	                          kPoolFluidMaxCapacity = 98304;
	// たまる水の粒の数 (専用の範囲のうち使う数) と、粒の間隔の倍率 (1 = 標準)。
	// 変えたら流体を空にしてから出し直す (大きさの違う粒を混ぜると PBF の近傍がそろわない)。
	// 間隔はシミュレーションでは emitColor.y、ボリュームのコンピュートでは debugMode の欄で渡す
	static constexpr float kPoolWaterSpacingMin = .6f, kPoolWaterSpacingMax = 2.f;
	uint32_t poolWaterParticles_ = kPoolFluidCapacity;
	float poolWaterSpacing_ = 1.f;
	void SetPoolWater(uint32_t particles, float spacing);
	static bool IsPoolWater(float type) {
		return type > 1.25f && type < 1.35f;
	}
	uint32_t gpuFluidMaxParticles_ = kPoolFluidStart + kPoolFluidMaxCapacity;
	uint32_t gpuFluidEmitCursorPool_ = kPoolFluidStart;
	// 流体を細かく描く範囲 (箱庭など)。設定するとスライムがいなくても体積の升をこの箱に合わせ、遠くの水の升は使わない
	bool fluidVolumeFocusActive_ = false;
	Vector3 fluidVolumeFocusLow_{}, fluidVolumeFocusHigh_{};
	void SetFluidVolumeFocus(const Vector3& low, const Vector3& high);
	void ClearFluidVolumeFocus() {
		fluidVolumeFocusActive_ = false;
	}
	std::vector<GPUFluidParticle> guidedTrailParticles_;
	uint32_t previousTrailParticleCount_ = 0;
	void SetGuidedLiquidTrail(std::vector<GPUFluidParticle> particles) {
		guidedTrailParticles_ = std::move(particles);
	}
	uint32_t gpuFluidEmitCursorPlayer_ = 0;
	uint32_t gpuFluidEmitCursorSplash_ = kPlayerFluidParticles;
	uint32_t gpuFluidExtractCursor_ = 0;
	uint32_t gpuFluidActiveParticleCount_ = 0;
	// 安全側に倒した寿命のマスク: CPU のタイマーで、生きている GPU の粒子を隠してはいけない。
	// ビットを消すのは流体のプール全体を消すときだけ。
	uint32_t gpuFluidPhaseMask_ = 0;
	bool isGPUFluidReady_ = false;
	bool isGPUFluidInitialized_ = false;

	void InitGPUFluid();
	void UpdateGPUFluid(float dt);
	void PrepareGPUFluidFrame();
	bool fluidFrameUpdated_ = false;
	void ResetGPUFluid();
	void ClearGPUFluid();
	void EmitGPUFluid(
	    const Vector3& pos, const Vector3& velocityDir, const Vector4& color, int count, float type = 0.0f,
	    bool retainWater = false, float nozzleRadius = 0);
	uint32_t ExtractGPUFluidFromPlayer(const Vector3& pos, const Vector3& velocityDir, int count);
	void SyncLostGPUFluidGroup(uint32_t groupId, const Vector3& pos);
	void AbsorbLostGPUFluidGroup(uint32_t groupId);
	void DrawGPUFluid(TextureHandle texture);
	bool InitFluidVolume();
	void PrepareFluidVolume();
	void DrawFluidVolume();
	void DrawFluidVolumeShadow(const Matrix4x4& lightVP);
	// 0: マテリアル, 1: 相 (phase), 2: 法線, 3: 厚み, 4: 領域 / 歩数の予算。
	void SetFluidVolumeDebugMode(uint32_t mode) {
		fluidVolumeDebugMode_ = mode;
	}
	uint32_t GetFluidVolumeDebugMode() const {
		return fluidVolumeDebugMode_;
	}
	bool IsFluidVolumeReady() const {
		return fluidVolumeReady_;
	}
	Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSigVolumeCompute_, rootSigVolumeDraw_;
	Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSigVolumeShadow_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoVolumeShadow_;
	D3D12_GPU_VIRTUAL_ADDRESS volumeFrameSettings_ = 0;
	D3D12_GPU_VIRTUAL_ADDRESS farWaterFrameSettings_ = 0;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoFarWaterSplat_;
	Microsoft::WRL::ComPtr<ID3D12Resource> farWaterAccum_, farWaterMomentum_, farWaterTextures_[4];
	D3D12_GPU_DESCRIPTOR_HANDLE farWaterSrv_[4]{}, farWaterUav_[4]{};
	uint32_t volumeDrawCount_ = 0;
	Vector3 volumeShadowLow_{}, volumeShadowHigh_{};
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoVolumeClear_, psoVolumeShapes_, psoVolumeSplat_, psoVolumeResolve_,
	    psoVolumeSmooth_, psoVolumeTemporal_, psoVolumeOccupancy_, psoVolumeRaymarch_, psoVolumeSpray_;
	Microsoft::WRL::ComPtr<ID3D12Resource> volumeAccum_, volumeMomentum_, volumeShapes_;
	// 0/1: 空間の交互用, 2/3: 時間の交互用, 4: 速度。
	// 5: 安全側に見積もった 4x4x4 の空き空間の加速格子 (周囲の余白を含む)。
	Microsoft::WRL::ComPtr<ID3D12Resource> volumeTextures_[6];
	D3D12_GPU_DESCRIPTOR_HANDLE volumeSrv_[6]{}, volumeUav_[6]{};
	Microsoft::WRL::ComPtr<ID3D12Resource> volumeSurfaceDepth_;
	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> volumeRtvHeap_;
	D3D12_GPU_DESCRIPTOR_HANDLE volumeSurfaceDepthSrv_{};
	// 坂の町の放水の水を画面の上で面にして描く (Resources/Shaders/FluidScreenWater.hlsl)。
	// 0: 粒の近さ (1/奥行きの最大)、1: 厚みと速さ (足し合わせ)、2/3: なめらかにした奥行き (交互に使う)。
	// 体積の升は放水の届く広さ (数十 m) に合わせると粗くなるので、消火栓の水だけはこちらで描く
	Microsoft::WRL::ComPtr<ID3D12Resource> screenWaterTargets_[4];
	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> screenWaterRtvHeap_;
	D3D12_GPU_DESCRIPTOR_HANDLE screenWaterSrv_[4]{};
	Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSigScreenWater_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoScreenWaterSprite_, psoScreenWaterSmooth_, psoScreenWaterComposite_;
	bool screenWaterReady_ = false;
	bool InitScreenWater();
	void DrawScreenWater(D3D12_GPU_VIRTUAL_ADDRESS camera);
	// 坂の町の放水の水の描き方。既定は箱庭のデモ (水専用の流体) と同じ体積の水 (HydrantVolumeWater)。
	// true にすると画面の上の面 (FluidScreenWater.hlsl) で描く (軽いが、映り込みと厚みはデモほど出ない)
	bool hydrantScreenWaterEnabled_ = false;
	bool HydrantScreenWater() const {
		return screenWaterReady_ && hydrantScreenWaterEnabled_ && HydrantTerrainActive();
	}
	bool HydrantVolumeWater() const {
		return HydrantTerrainActive() && !HydrantScreenWater();
	}
	// 流体の近くの粒を探す表の大きさ (変形中は 8192、それ以外は 65536。FluidSimCS の GetGridHash と同じ。体積の BuildShapes へ渡す)
	uint32_t fluidHashBuckets_ = 65536;
	Vector3 volumePreviousOrigin_{};
	Vector4 volumeColors_[3] = {{0.02f, 0.8f, 0.06f, 1}, {1, 0.9f, 0.1f, 1}, {0.1f, 0.65f, 1, 1}};
	void SetSlimeColor(Vector4 color) {
		volumeColors_[0] = color;
	}
	float shadowExtent_ = 100, shadowDepth_ = 100, shadowLead_ = 0;
	float volumePreviousVoxelSize_ = 0;
	bool fluidVolumeReady_ = false, volumeHistoryValid_ = false;
	uint32_t volumeHistoryIndex_ = 0, fluidVolumeDebugMode_ = 0;
	float fluidSimulatedDt_ = 0.0f;
	float fluidDecorationTime_ = 0; // 強化中の戦闘が止まっている間も、見た目の泡は動き続ける。
	void DrawGPUFluidShadow();      // シャドウパス描画用
	void DrawGPUFluidDebug();
	void SetGPUFluidCore(
	    const Vector3& pos, float attraction, const Vector3& scale = {1.0f, 1.0f, 1.0f},
	    const Vector3& forward = {0.0f, 0.0f, 1.0f}, float mode = 0.0f, float flowSpeed = 0.0f);
	// 既存のプレイヤーの粒子を変形させる。腕の別メッシュや追加の放出は使わない。
	void SetGPUFluidTether(const Vector3& tip, bool active);
	void SetWorldFrozen(bool value) {
		worldFrozen_ = value;
	}
	bool GetWorldFrozen() const {
		return worldFrozen_;
	}
	void SetChronoFluidPresentation(float opacity, float flash, bool paused);
	Vector3 gpuFluidTetherTip_{};
	bool gpuFluidTetherActive_ = false;
	float gpuFluidTetherBlend_ = 0.0f;
	void SetGPUFluidDecoy(
	    const Vector3& pos, float attraction, const Vector3& scale = {1.0f, 1.0f, 1.0f},
	    const Vector3& forward = {0.0f, 0.0f, 1.0f}); // デコイ用コア情報設定

	Vector3 gpuFluidCorePos_ = {0, 0, 0};
	Vector3 gpuFluidCoreVelocity_ = {0, 0, 0};
	float gpuFluidCoreAttraction_ = 0.0f;
	Vector3 gpuFluidCoreScale_ = {1.0f, 1.0f, 1.0f};
	Vector3 gpuFluidCoreForward_ = {0.0f, 0.0f, 1.0f};
	float gpuFluidCoreMode_ = 0.0f;
	float chronoFluidOpacity_ = 1, chronoFluidFlash_ = 0;
	// 結果画面の「おなかの中」: 体の中から見る量と、体の中の物として見せる深さ (ビュー空間の z)
	float fluidInterior_ = 0, fluidInteriorDepth_ = 0;
	void SetFluidInterior(float amount, float itemDepth);
	bool chronoFluidPaused_ = false, worldFrozen_ = false;
	float gpuFluidCoreFlowSpeed_ = 0.0f;

	// デコイ用コア情報
	Vector3 gpuFluidDecoyPos_ = {0, 0, 0};
	float gpuFluidDecoyAttraction_ = 0.0f;
	Vector3 gpuFluidDecoyScale_ = {1.0f, 1.0f, 1.0f};
	Vector3 gpuFluidDecoyForward_ = {0.0f, 0.0f, 1.0f};

	void SetFluidAABBs(const std::vector<FluidAABB>& aabbs) {
		gpuFluidAABBs_ = aabbs;
	}
	// 消火栓の水だけが当たって跳ねる、動く障害物 (中心 xyz, 半径 w)。
	void SetFluidSplashSpheres(const std::vector<Vector4>& spheres) {
		gpuFluidSplashSpheres_ = spheres;
	}
	static constexpr size_t kFluidBoxCapacity = 128, kFluidSphereCapacity = 32;
	std::vector<FluidAABB> gpuFluidAABBs_;
	std::vector<Vector4> gpuFluidSplashSpheres_;
	Microsoft::WRL::ComPtr<ID3D12Resource> gpuFluidAABBBuffer_;

	// Compute Shader Skinning
	void ComputeSkinning(Model* model, const std::vector<Matrix4x4>& skeletonParams);

	// デバッグベクトル表示フラグ
	bool drawFluidDebugArrows_ = false;
	void SetDrawFluidDebugArrows(bool b) {
		drawFluidDebugArrows_ = b;
	}
	bool GetDrawFluidDebugArrows() const {
		return drawFluidDebugArrows_;
	}

	// 深度ベースのメタボール用
	// 相 (phase) ごとのレイヤーを分けることで、手前のプレイヤー / 分身が透明の合成の前に
	// 水 (や別の流体の体) を消してしまうのを防ぐ。
	Microsoft::WRL::ComPtr<ID3D12Resource> liquidRT_[3];
	// 視点からの深度と密度。相ごとに独立に再構成する。
	Microsoft::WRL::ComPtr<ID3D12Resource> liquidSurface_[3][2];
	D3D12_CPU_DESCRIPTOR_HANDLE liquidSurfaceRtv_[3][2]{};
	D3D12_GPU_DESCRIPTOR_HANDLE liquidSurfaceSrv_[3][2]{};
	Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSigLiquid_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoLiquidFilter_;
	D3D12_GPU_DESCRIPTOR_HANDLE liquidNullCubeSrv_{};
	D3D12_CPU_DESCRIPTOR_HANDLE liquidRtv_[3]{};
	D3D12_GPU_DESCRIPTOR_HANDLE liquidSrv_[3]{};
	D3D12_RESOURCE_STATES liquidState_[3] = {
	    D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
	    D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE};
	Microsoft::WRL::ComPtr<ID3D12Resource> liquidDepthRT_[3];
	D3D12_CPU_DESCRIPTOR_HANDLE liquidDepthRtv_[3]{};
	D3D12_GPU_DESCRIPTOR_HANDLE liquidDepthSrv_[3]{};
	D3D12_RESOURCE_STATES liquidDepthState_[3] = {
	    D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
	    D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE};

	// パーティクル描画 (UVスケール・オフセット付き)
	void DrawParticle(
	    MeshHandle mesh, TextureHandle texture, const Transform& transform, const Vector4& mulColor,
	    const Vector4& uvScaleOffset, const std::string& shaderName = "Particle");
	void DrawParticle(
	    MeshHandle mesh, TextureHandle texture, const Matrix4x4& worldMatrix, const Vector4& mulColor,
	    const Vector4& uvScaleOffset, const std::string& shaderName = "Particle");

	// スキニングメッシュ描画
	void DrawSkinnedMesh(
	    MeshHandle mesh, TextureHandle texture, const Transform& transform, const std::vector<Matrix4x4>& bones,
	    const Vector4& mulColor = {1, 1, 1, 1});
	void DrawSkinnedMesh(
	    MeshHandle mesh, TextureHandle texture, const Matrix4x4& worldMatrix, const std::vector<Matrix4x4>& bones,
	    const Vector4& mulColor = {1, 1, 1, 1});

	void DrawSprite(TextureHandle texH, const SpriteDesc& s);
	void DrawSprite9Slice(TextureHandle texH, const Sprite9SliceDesc& s);
	void FlushSprites(); // スプライトの描画実行
	// 重ねて描く待ち行列が有効な間に積んだスプライト / 文字は、シーンのすべての
	// スプライトと文字の後に描く (シーンの切り替え、ロード画面)。
	void SetOverlayQueue(bool on) {
		overlayQueue_ = on;
	}
	// 一番上の待ち行列: 重ねる待ち行列 (説明カードなどの最前面の UI) の文字まで描いた後に描く。
	// シーン切り替えの幕に使い、幕の上に UI が透けて見えないようにする。
	void SetTopQueue(bool on) {
		topQueue_ = on;
	}
	// 積んだ 2D の UI だけを、バックバッファーに直接描くフレーム。レンダラー専用の
	// UI 用コマンドリストとアップロード用リングを使う。タイトル / セレクト画面は
	// 3D パイプラインができる前にこれを使い、ロード画面はメインスレッドが読み込みを
	// 続けている間に自分のスレッドからこれを呼ぶ。
	// 合成役がいるときは、エディタを描く前に UI を Game のテクスチャへ描く。
	void RenderUIFrame(
	    const std::function<void()>& draw, const std::function<void(ID3D12GraphicsCommandList*)>& composite = {});
	// クライアント座標。エディタの Game ビューだけが渡す。空の矩形なら
	// Game タブが隠れている間もエディタを保つ。
	void SetEditorLoadingViewport(float x, float y, float w, float h);
	void CaptureEditorLoadingBackground(ID3D12GraphicsCommandList* commands = nullptr);
	bool PrepareEditorLoadingFrame();
	void FinishEditorLoadingFrame() {
		preserveEditorLoading_ = false;
	}
	bool MapLoadingPointer(float& x, float& y) const;
	bool UIReady() const {
		return pso2D_.Get() != nullptr && uiList_ != nullptr;
	}
	// 重い 3D の準備 (パイプライン・ポスト処理・流体・レイトレーシング・空) は、
	// ワールドを描く最初のシーンが必要とするまで後回しにする。
	bool InitializeDeferred();
	bool Ready3D() const {
		return ready3D_;
	}
	// ロード用スレッドの補助。UI スレッドが動いている間は他のスレッドからの 2D の描画を無視し、
	// UI スレッドはそのためにキャッシュしたテクスチャだけを読む。
	void BeginUIThread() {
		tUiThread_ = true;
	}
	void SetUIThreadActive(bool active) {
		uiThreadActive_ = active;
	}
	void SetRecordUITextures(bool record) {
		recordUITextures_ = record;
	}

	// テキスト描画
	// text: UTF-8 文字列
	// x, y: スクリーン座標 (左上基準, ピクセル)
	// scale: フォントのスケール (1.0 = デフォルトサイズ)
	// color: 文字色 (RGBA)
	void DrawString(
	    const std::string& text, float x, float y, float scale = 1.0f, const Vector4& color = {1, 1, 1, 1},
	    const std::string& fontPath = "C:\\Windows\\Fonts\\msgothic.ttc");
	void FlushText(); // テキストの描画実行

	// テキストシステムの初期化 (フォントファイルの読み込み)
	bool InitTextSystem(const std::string& fontPath, float pixelHeight = 48.0f);

	// テキスト描画の幅を事前計算 (レイアウト用)
	float MeasureTextWidth(
	    const std::string& text, float scale = 1.0f, const std::string& fontPath = "C:\\Windows\\Fonts\\msgothic.ttc");
	float GetTextLineHeight(float scale = 1.0f, const std::string& fontPath = "C:\\Windows\\Fonts\\msgothic.ttc") const;

	// 3Dライン描画（エディタ用ギズモ・グリッドなど）
	void DrawLine3D(const Vector3& p0, const Vector3& p1, const Vector4& color, bool xray = false);
	void FlushLines();

	// 現在のドローコールを直ちにフラッシュ（描画発行）し、キューをクリアする
	void FlushDrawCalls();

	// コンピュートシェーダーで衝突判定を実行
	void BeginCollisionCheck(uint32_t maxPairs = 1024);
	void DispatchCollision(
	    MeshHandle meshA,                      // メッシュ (対象)
	    uint32_t meshBHandle,                  // メッシュ (元 / 地形)
	    const Transform& trA,                  // 物体 A の変換
	    const Game::BoxColliderComponent& bcA, // 物体 A の箱の当たり判定
	    const Transform& trB,                  // メッシュ B の変換
	    uint32_t resultIndex);

	// 古いコードとの互換用: 箱 対 メッシュ (trB=単位行列)
	void DispatchCollision(
	    MeshHandle meshA, const Transform& trA, const Game::BoxColliderComponent& bcA, uint32_t resultIndex);

	// 古いコードとの互換用: メッシュ 対 メッシュ
	void DispatchCollision(
	    MeshHandle meshA, const Transform& trA, MeshHandle meshB, const Transform& trB, uint32_t resultIndex);

	void EndCollisionCheck();
	bool GetCollisionResult(uint32_t resultIndex, Game::ContactInfo& outInfo) const;
	bool GetCollisionResult(uint32_t resultIndex) const;
	uint32_t CurrentFrameIndex() const {
		return window_ ? window_->FrameIndex() : 0;
	}
	uint32_t CollisionDispatchCount() const {
		return collisionDispatchCount_;
	}

	bool CreateShaderPipeline(const std::string& shaderName, const std::wstring& vsPath, const std::wstring& psPath);
	const std::vector<std::string>& GetShaderNames() const {
		return shaderNames_;
	}

	// Modelへのポインタを取得
	Model* GetModel(MeshHandle handle);
	// 透明/加算 シェーダー登録
	bool CreateShaderPipelineTransparent(
	    const std::string& shaderName, const std::wstring& vsPath, const std::wstring& psPath, bool additive,
	    bool depthTest = true);
	// 透明/加算 用 PSO作成
	bool CreatePSO_Transparent(
	    const std::string& name, ID3DBlob* vsBlob, ID3DBlob* psBlob, bool additive, bool depthTest = true);

	bool CreatePSOAlpha(const std::string& name, ID3DBlob* vsBlob, ID3DBlob* psBlob);

	// 風とプレイヤーの位置設定
	void SetWindParams(const Vector4& p) {
		cbFrame_.windParams = p;
	}
	// かすみの距離の倍率 (大きいほど遠くからかすむ。1 が街の大きさ)
	void SetFogScale(float scale) {
		cbFrame_.fogParams.x = scale > 0 ? scale : 1.0f;
	}
	void SetPlayerPos(const Vector3& p) {
		cbFrame_.playerPos = p;
	}

	// DynamicGlyphCache からの SRV 割り当て用
	uint32_t AllocateTextSrvIndex() {
		return AllocateSrvIndex(1);
	}
	WindowDX* GetWindow() const {
		return window_;
	}
	ID3D12CommandQueue* GetQueue() const {
		return queue_;
	}

private:
	uint32_t AllocateSrvIndex(uint32_t count = 1);
	uint32_t AllocateDynamicSrvIndex(uint32_t count = 1);
	Microsoft::WRL::ComPtr<ID3DBlob> CompileShader(const char* src, const char* entry, const char* target);
	Microsoft::WRL::ComPtr<ID3DBlob>
	    CompileShaderFromFile(const wchar_t* filePath, const char* entry, const char* target);

	bool InitPipelines();
	bool InitPostProcess_();
	bool CreatePSO(const std::string& name, ID3DBlob* vsBlob, ID3DBlob* psBlob);
	bool CreatePSO(
	    const std::string& name, ID3DBlob* vsBlob, ID3DBlob* psBlob, const D3D12_INPUT_ELEMENT_DESC* layout,
	    UINT numElements);

	// Skybox描画
	void DrawSkybox();
	void InitSkyboxMesh();
	bool InitSkyboxPipeline();

private:
	static Renderer* instance_;

	static thread_local UploadRing* tUiUpload_;
	void InitFluidProfiler();
	void CollectFluidProfile(uint32_t frameIndex);
	void ResolveFluidProfile(uint32_t frameIndex);
	void BeginFluidProfile(FluidProfileStage stage);
	void EndFluidProfile(FluidProfileStage stage);

	bool InitHdrBloom_();
	void RenderHdrBloom_(uint32_t frame);
	void RenderGtao_(uint32_t frame);
	bool RenderOcclusionComposite_(uint32_t frame, bool ambient, bool rtShadow);
	void BindPbrTextures_(const std::vector<TextureHandle>& textures);
	bool InitTemporalInputs_();
	bool EvaluateDlss_(uint32_t frame);
	bool InitRtShadows_();
	bool RenderRtShadows_(uint32_t frame);
	bool InitRtLighting_();
	bool RenderRtLighting_(uint32_t frame, const std::vector<RtInstance>& instances);
	void CompositeRtLighting_(uint32_t frame, float nearPlane, float farPlane, bool fluid);
	void DenoiseRtLighting_(uint32_t frame, float nearPlane, float farPlane);

	void FlushOverlayQueue();
	bool InitSpritePipeline_();
	bool InitUIFrame_();
	bool InitFinalTarget_();
	TextureHandle LoadTexture2DUncached_(const std::string& filePath, bool sRGB);
	TextureHandle LoadDDSTexture_(const std::string& unifiedPath, bool sRGB);
	struct TextureUpload;
	static bool DecodeTextureMips_(const std::string& unifiedPath, bool sRGB, TextureUpload& out);
	void UploadTextures_(std::vector<TextureUpload>& uploads);
	bool StageTextureUpload_(TextureUpload& upload) const;
	static bool DecodeTextureBase_(const std::string& unifiedPath, bool sRGB, TextureUpload& out);
	bool EnsureMipPipeline_();
	TextureHandle ReserveTexture_(const std::string& cacheKey);
	void SetTextureResource_(
	    TextureHandle handle, Microsoft::WRL::ComPtr<ID3D12Resource> tex, DXGI_FORMAT format, UINT mipCount);
	void FlushTextureBatch_();
	// 作成済みのテクスチャへ SRV を作り、キャッシュに登録する
	TextureHandle RegisterTexture_(
	    Microsoft::WRL::ComPtr<ID3D12Resource> tex, DXGI_FORMAT format, UINT mipCount, const std::string& cacheKey);
	static thread_local ID3D12GraphicsCommandList* tUiList_;
	static thread_local bool tUiThread_;

	struct LodJob;
	bool BuildDistanceLods_(LodJob& job) const;
	void FinishDistanceLods_(std::vector<LodJob>& jobs);
	uint32_t SelectDistanceLod(uint32_t mesh, const Matrix4x4& world);
	bool TooSmallOnScreen(uint32_t mesh, const Matrix4x4& world) const;
	bool SceneryVisible(uint32_t mesh, const Matrix4x4& world, const Matrix4x4& viewProjection) const;
};

} // namespace Engine
