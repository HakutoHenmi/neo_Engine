// RendererState.h
// Renderer が持つデータ (GPU の資源・設定・毎フレームの状態)。Renderer はこれを継いで使う。
#pragma once
#include <atomic>
#include <d3d12.h>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>
#include <wrl/client.h>
#include "RendererTypes.h"
#include "DynamicGlyphCache.h"

namespace Game {
struct ContactInfo;
} // namespace Game

namespace Engine {
namespace RendererTypes {

#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4324)
#endif
// Renderer が持つ DirectX 12 のオブジェクトと描画の状態をまとめた構造体
struct RendererState {
	WindowDX* window_ = nullptr;
	ID3D12Device* dev_ = nullptr;
	ID3D12GraphicsCommandList* list_ = nullptr;
	ID3D12CommandQueue* queue_ = nullptr;
	ID3D12DescriptorHeap* srvHeap_ = nullptr;
	uint32_t srvInc_ = 0;
	uint32_t srvCursor_ = 10;
	uint32_t srvDynamicCursor_ = 0;
	uint32_t srvDynamicEnd_ = 0;
	// RTV割り当て用
	uint32_t rtvCursor_ = 1; // 0番目は finalSceneColor_ 用
	uint32_t dsvCursor_ = 1; // 0番目は shadowMap_ 用
	UploadRing upload_[kFrameCount]{};
	UploadRing uiUpload_[kFrameCount]{};
	Microsoft::WRL::ComPtr<ID3D12QueryHeap> fluidProfilerQueries_;
	Microsoft::WRL::ComPtr<ID3D12Resource> fluidProfilerReadback_[kFrameCount];
	FluidProfileFrame fluidProfilerFrames_[kFrameCount]{};
	std::array<FluidProfileSample, 120> fluidProfilerHistory_{};
	uint32_t fluidProfilerHistoryCount_ = 0;
	uint64_t fluidProfilerFrequency_ = 0;
	bool fluidProfilerAvailable_ = false;
	bool fluidProfilerEnabled_ = false;
	FluidProfileStats fluidProfileStats_{};
	Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSig3D_;
	Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSigTerrain_; // 地形用
	Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSigDistortion_;
	Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSigPP_;
	// コンピュート用
	Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSigCompute_;
	Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSigSkinningCS_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoSkinningCS_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoCollision_;
	Microsoft::WRL::ComPtr<ID3D12Resource> collisionResultBuffer_[kFrameCount];
	Microsoft::WRL::ComPtr<ID3D12Resource> collisionReadbackBuffer_[kFrameCount];
	Microsoft::WRL::ComPtr<ID3D12Resource> collisionRequestBuffer_[kFrameCount];
	Game::ContactInfo* collisionReadbackMapped_[kFrameCount]{};
	uint32_t collisionResultCount_[kFrameCount]{};
	uint32_t collisionDispatchCount_ = 0;
	uint32_t collisionMaxPairs_ = 0;
	std::vector<CollisionRequest> collisionRequests_; // バッチ用
	std::unordered_map<std::string, Microsoft::WRL::ComPtr<ID3D12PipelineState>> pipelines_;
	std::vector<std::string> shaderNames_;
	Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSig2D_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> pso2D_;
	// テキスト描画用 (複数フォント対応)
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoText_;
	std::unordered_map<std::string, std::unique_ptr<DynamicGlyphCache>> glyphCaches_;
	// フォントパスごとに頂点を蓄積
	std::unordered_map<std::string, std::vector<TextVertex>> textVerticesMap_;
	// 3Dライン描画用
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoLine3D_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoLine3DXRay_;
	std::vector<LineVertex> lineVertices_;
	std::vector<LineVertex> lineVerticesXRay_;
	D3D12_VIEWPORT viewport_{};
	D3D12_RECT scissor_{};
	bool ppEnabled_ = true;
	PostProcessParams ppParams_{};
	GraphicsSettings graphicsSettings_{};
	Matrix4x4 previousPostViewProjection_{};
	Vector3 previousPostCamera_{};
	bool postHistoryValid_ = false;
	TextureHandle cinematicLut_ = 0;
	BloomTarget bloomDown_[kBloomLevels], bloomUp_[kBloomLevels - 1];
	BloomTarget gtaoTarget_;
	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> bloomRtvHeap_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoBloomDown_, psoBloomUp_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoGtao_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoOcclusionComposite_;
	TextureHandle neutralNormal_ = 0;
	UINT sceneWidth_ = WindowDX::kW, sceneHeight_ = WindowDX::kH;
	bool dlssActive_ = false;
	uint32_t temporalFrame_ = 0;
	uint32_t dlssEvaluatedFrames_ = 0;
	bool dlssHistoryValid_ = false;
	bool sceneCameraSet_ = false;
	uint32_t dlssHistoryResets_ = 0;
	Matrix4x4 unjitteredProjection_{}, unjitteredViewProjection_{}, previousTemporalViewProjection_{};
	Vector2 temporalJitter_{};
	Vector3 previousTemporalForward_{};
	float previousTemporalFov_ = 0;
	BloomTarget temporalMotion_, temporalDepth_, dlssOutput_, temporalExposure_;
	D3D12_GPU_DESCRIPTOR_HANDLE postColorSrv_{};
	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> temporalRtvHeap_;
	Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSigTemporal_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoTemporalPrepare_, psoTemporalObjects_;
	std::unordered_map<uint64_t, Matrix4x4> temporalWorlds_;
	std::vector<MotionJob> temporalJobs_;
	std::unordered_map<MeshHandle, RtGeometry> rtGeometry_;
	std::vector<RtInstance> rtInstances_;
	RtFrame rtFrames_[kFrameCount];
	BloomTarget rtShadowTarget_;
	D3D12_GPU_DESCRIPTOR_HANDLE rtShadowUav_{};
	Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSigRtShadow_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoRtShadow_;
	uint32_t rtShadowFrames_ = 0, rtShadowPixels_ = 0, rtLitPixels_ = 0;
	bool rtShadowRendered_ = false;
	std::vector<RtTriangle> rtTriangles_;
	BloomTarget rtReflectionTarget_, rtIndirectTarget_;
	D3D12_GPU_DESCRIPTOR_HANDLE rtReflectionUav_{}, rtIndirectUav_{};
	Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSigRtLighting_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoRtLighting_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoRtLightingComposite_;
	Microsoft::WRL::ComPtr<ID3D12Resource> rtLightingHdr_;
	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> rtLightingRtvHeap_;
	uint32_t rtLightingFrames_ = 0, rtReflectionPixels_ = 0, rtIndirectPixels_ = 0;
	uint32_t rtReflectionHits_ = 0, rtIndirectHits_ = 0;
	bool rtLightingRendered_ = false;
	BloomTarget rtFilteredReflection_[2], rtFilteredIndirect_[2];
	D3D12_GPU_DESCRIPTOR_HANDLE rtFilteredReflectionUav_[2]{}, rtFilteredIndirectUav_[2]{};
	Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSigRtDenoise_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoRtDenoise_;
	Matrix4x4 previousRtViewProjection_{};
	Vector3 previousRtCamera_{};
	uint32_t rtHistoryIndex_ = 0, rtHistoryMask_ = 0;
	bool rtLightingHistoryValid_ = false;
	Microsoft::WRL::ComPtr<ID3D12Resource> ppSceneColor_;
	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> ppRtvHeap_;
	D3D12_CPU_DESCRIPTOR_HANDLE ppRtv_{};
	D3D12_GPU_DESCRIPTOR_HANDLE ppSrvGpu_{};
	D3D12_RESOURCE_STATES ppSceneState_ = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
	// カスタムレンダーターゲットのトラッキング
	const CustomRenderTarget* currentCustomTarget_ = nullptr;
	// 最終描画先(エディタで表示、または画面にコピーする用)
	Microsoft::WRL::ComPtr<ID3D12Resource> finalSceneColor_;
	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> finalRtvHeap_;
	D3D12_CPU_DESCRIPTOR_HANDLE finalRtv_{};
	D3D12_GPU_DESCRIPTOR_HANDLE finalSrvGpu_{};
	D3D12_RESOURCE_STATES finalSceneState_ = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
	Microsoft::WRL::ComPtr<ID3D12Resource> backdropColor_;
	D3D12_CPU_DESCRIPTOR_HANDLE backdropRtv_{};
	D3D12_CPU_DESCRIPTOR_HANDLE backdropSrvCpu_{};
	D3D12_CPU_DESCRIPTOR_HANDLE backdropSrvCpuMaster_{};
	D3D12_GPU_DESCRIPTOR_HANDLE backdropSrv_{};
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoPP_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoPPDefault_; // デフォルトPSOバックアップ
	// 最終テクスチャをバックバッファにそのままコピーして映すパイプライン
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoCopy_;
	// シャドウマップ用リソース
	Microsoft::WRL::ComPtr<ID3D12Resource> shadowMap_;
	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> shadowDsvHeap_;
	D3D12_CPU_DESCRIPTOR_HANDLE shadowDsv_{};
	D3D12_GPU_DESCRIPTOR_HANDLE shadowSrv_{};
	Microsoft::WRL::ComPtr<ID3D12PipelineState> shadowPso_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> shadowSkinPso_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> shadowInstancedPso_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> shadowCutoutPso_, shadowInstancedCutoutPso_;
	// Skybox / 環境マップ
	Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSigSkybox_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> psoSkybox_;
	Microsoft::WRL::ComPtr<ID3D12Resource> skyboxVB_;
	Microsoft::WRL::ComPtr<ID3D12Resource> skyboxIB_;
	D3D12_VERTEX_BUFFER_VIEW skyboxVBV_{};
	D3D12_INDEX_BUFFER_VIEW skyboxIBV_{};
	uint32_t skyboxIndexCount_ = 0;
	TextureHandle skyboxCubeMapHandle_ = 0;
	D3D12_GPU_DESCRIPTOR_HANDLE envMapSrvGpu_{}; // 環境マップSRV (3D描画時バインド用)
	CBFrame cbFrame_{};
	LightCB lightCB_{};
	D3D12_GPU_VIRTUAL_ADDRESS cbFrameAddr_ = 0;
	D3D12_GPU_VIRTUAL_ADDRESS cbLightAddr_ = 0;
	bool framePPEnabled_ = false;
	bool backBufferBarrierState_ = false;
	std::vector<DrawCall> drawCalls_; // ドローコールバッファ
	// 高速化のためのキャッシュ
	int lastIDCIndex_ = -1;
	std::vector<InstancedDrawCall> instancedDrawCalls_;         // インスタンスドローコール
	std::vector<InstancedDrawCall> instancedParticleDrawCalls_; // パーティクル用
	std::vector<InstancedDrawCall> liquidParticleDrawCalls_;    // 液体パーティクル用
	std::vector<SpriteDrawCall> spriteDrawCalls_;               // スプライト用
	std::vector<SpriteDrawCall> overlaySprites_;
	std::unordered_map<std::string, std::vector<TextVertex>> overlayText_;
	// 重ねる待ち行列のさらに上 (シーン切り替えの幕)。最前面の UI の文字も幕の下に隠れるように、別に描く
	std::vector<SpriteDrawCall> topSprites_;
	std::unordered_map<std::string, std::vector<TextVertex>> topText_;
	bool topQueue_ = false;
	bool overlayQueue_ = false;
	bool editorPresented_ = false, preserveEditorLoading_ = false;
	D3D12_VIEWPORT editorLoadingViewport_{};
	Microsoft::WRL::ComPtr<ID3D12Resource> editorLoadingBackground_;
	Microsoft::WRL::ComPtr<ID3D12RootSignature> mipRoot_;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> mipPso_;
	bool mipPipelineTried_ = false;
	std::vector<PendingTexture> pendingTextures_;
	int assetBatchDepth_ = 0;
	// アセットのまとめ読み中に記録したメッシュのアップロード: EndAssetBatch で 1 回 GPU を待つまで保持する
	// (メッシュごとに待つと、ロード画面の表示中は 1 回あたり約 1 フレームかかる)。
	std::vector<
	    std::pair<Microsoft::WRL::ComPtr<ID3D12CommandAllocator>, Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList>>>
	    pendingMeshUploads_;
	Microsoft::WRL::ComPtr<ID3D12CommandAllocator> uiAlloc_[2];
	Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> uiList_;
	std::atomic<bool> uiThreadActive_{false};
	bool recordUITextures_ = false;
	bool ready3D_ = false;
	std::unordered_map<std::string, TextureHandle> uiTextures_;
	std::recursive_mutex textMutex_;
	std::mutex srvMutex_;
	// モデルは共有ポインタで保持し、描画やキャッシュと寿命を共有する。
	std::vector<std::shared_ptr<Model>> models_;
	std::unordered_map<uint32_t, SceneryLods> sceneryLods_;
	std::vector<PendingLod> pendingLods_;
	bool distanceLodEnabled_ = true;
	SceneryLodStats sceneryLodStats_{}, lastSceneryLodStats_{};
	bool sceneryOptimized_ = true;
	uint32_t rtTlasBuilds_ = 0;
	std::vector<Texture> textures_;
	std::unordered_map<std::string, TextureHandle> textureCache_;
	std::unordered_map<std::string, MeshHandle> meshCache_;
	// コリジョン同期用
	TextureHandle sumiEPaperTex_ = 0;
	TextureHandle sumiEVignetteTex_ = 0;
	// ポストプロセス用G-Buffer
	Microsoft::WRL::ComPtr<ID3D12Resource> ppSceneDepth_;
	D3D12_GPU_DESCRIPTOR_HANDLE ppDepthSrvGpu_{};
	D3D12_CPU_DESCRIPTOR_HANDLE ppDepthDsv_{};
	D3D12_RESOURCE_STATES ppDepthState_ = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> ppDepthDsvHeap_;
};
#ifdef _MSC_VER
#pragma warning(pop)
#endif

} // namespace RendererTypes
} // namespace Engine
