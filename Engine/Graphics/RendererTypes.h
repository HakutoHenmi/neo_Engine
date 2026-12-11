// RendererTypes.h
// Renderer が使うデータの型と定数 (メッシュ・テクスチャ・描画の呼び出し・光・ポストエフェクト・流体)。
#pragma once
#include <array>
#include <d3d12.h>
#include <string>
#include <vector>
#include <wrl/client.h>
#include "../Core/WindowDX.h"
#include "Model.h"
#include "../Math/Matrix4x4.h"

namespace Engine {
namespace RendererTypes {
// 定数バッファ用に 256 バイトへそろえた構造体があるので、そのための詰め物の警告を止める
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4324)
#endif

using MeshHandle = uint32_t;
using TextureHandle = uint32_t;

// スプライト 1 枚の描き方 (位置・大きさ・回転・色・UV)
struct SpriteDesc {
	float x = 0.0f;
	float y = 0.0f;
	float w = 64.0f;
	float h = 64.0f;
	float rotationRad = 0.0f;
	Vector4 color{1, 1, 1, 1};
	Vector4 uvScaleOffset{1.0f, 1.0f, 0.0f, 0.0f}; // UVスケール・オフセット
	int layer = 0;                                 // 描画レイヤー（大きいほど手前）
};

// GPU で調べる 2 つの物の当たり判定の依頼 (行列と OBB)
struct CollisionRequest {
	Matrix4x4 worldA;
	Matrix4x4 worldB;
	Vector3 obbCenter;
	float _pad0;
	Vector3 obbExtents;
	float _pad1;
	Vector3 obbAxisX;
	float _pad2;
	Vector3 obbAxisY;
	float _pad3;
	Vector3 obbAxisZ;
	float _pad4;
	uint32_t resultIndex;
	uint32_t numBvhNodes;
	uint32_t meshB; // グルーピング用
	uint32_t vertexCount;
	uint32_t indexCount;
	uint32_t bvhIndexCount;
	uint32_t _pad5;
	uint32_t _pad6;
};

// --- ライト構造体 ---
struct DirectionalLight {
	Vector3 direction{0, -1, 0};
	float _pad0;
	Vector3 color{1, 1, 1};
	float _pad1;
	uint32_t enabled = 0;
	float _pad2[3];
};

// 点光源 (シェーダーの定数バッファと同じ並び)
struct PointLight {
	Vector3 position{0, 0, 0};
	float _pad0;
	Vector3 color{1, 1, 1};
	float range = 10.0f;
	Vector3 atten{1.0f, 0.1f, 0.01f};
	float _pad1;
	uint32_t enabled = 0;
	float _pad2[3];
};

// スポットライト (シェーダーの定数バッファと同じ並び)
struct SpotLight {
	Vector3 position{0, 0, 0};
	float _pad0;
	Vector3 direction{0, -1, 0};
	float range = 20.0f;
	Vector3 color{1, 1, 1};
	float innerCos = 0.98f;
	Vector3 atten{1.0f, 0.1f, 0.01f};
	float outerCos = 0.90f;
	uint32_t enabled = 0;
	float _pad[3];
};

// 面光源 (シェーダーの定数バッファと同じ並び)
struct AreaLight {
	Vector3 position{0, 0, 0};
	float _pad0;
	Vector3 color{1, 1, 1};
	float range = 10.0f;
	Vector3 right{1, 0, 0};
	float halfWidth = 1.0f;
	Vector3 up{0, 1, 0};
	float halfHeight = 1.0f;
	Vector3 direction{0, 0, 1};
	float _pad1;
	Vector3 atten{1.0f, 0.1f, 0.01f};
	float _pad2;
	uint32_t enabled = 0;
	float _pad3[3];
};

inline constexpr int kMaxDirLights = 1;
inline constexpr int kMaxPointLights = 4;
inline constexpr int kMaxSpotLights = 4;
inline constexpr int kMaxAreaLights = 4;

// シェーダーへ渡すすべてのライトと環境光の定数バッファ
struct alignas(256) LightCB {
	Vector3 ambientColor{0.1f, 0.1f, 0.1f};
	float _pad0 = 0.0f;

	DirectionalLight dirLights[kMaxDirLights];
	PointLight pointLights[kMaxPointLights];
	SpotLight spotLights[kMaxSpotLights];
	AreaLight areaLights[kMaxAreaLights];

	Matrix4x4 shadowMatrix; // シャドウマッピング用行列
};

// ポストエフェクトの強さ (ノイズ・歪み・色ずれ・周辺減光など)
struct PostProcessParams {
	float time = 0.0f;
	float noiseStrength = 0.0f;
	float distortion = 0.0f;
	float chromaShift = 0.0f;
	float vignette = 0.0f;
	float scanline = 0.0f;
	float san = 0.0f;
	float grow = 0.0f; // 大きい物を飲んで育っている強さ (ChronoFocus の鼓動の膨らみと金色の縁)
	float dofFocus = 30.f, dofRange = 30.f, dofStrength = 0.f, dofBossDepth = -1000.f;
	bool cinematicCamera = false;
};

// グラフィック設定の画面で変える映像効果の強さと、DLSS・レイトレーシングの有無
struct GraphicsSettings {
	float bloom = .16f, lensFlare = .035f, grading = .55f, ambientOcclusion = .5f, motionBlur = .2f, dof = 1.f,
	      exposure = 1.05f;
	bool dlssQuality = false, rtShadows = false, rtReflections = false, rtIndirect = false;
};

// 背景物の LOD で減らした三角形の数と、影の描画の回数 (計測用)
struct SceneryLodStats {
	uint64_t originalIndices = 0, selectedIndices = 0, originalVertices = 0, selectedVertices = 0, visibleIndices = 0,
	         shadowIndices = 0;
	std::array<uint32_t, 3> instances{};
	// 影のパスで描いた数 (1 つずつの描画・インスタンスの描画の呼び出し・インスタンスの数) と、その三角形の頂点番号の数
	uint32_t shadowDraws = 0, shadowInstancedCalls = 0, shadowInstances = 0;
	uint64_t shadowAllIndices = 0;
};

inline constexpr uint32_t kFluidProfileStageCount = 16;

enum FluidProfileStage : uint32_t {
	FluidSimulation,
	FluidShapes,
	FluidSplat,
	FluidFiltering,
	FluidRaymarch,
	FluidImpostors,
	FluidShadow,
	SceneRender,
	SceneryShadow,
	RtAcceleration,
	RtTrace,
	RtDenoise,
	DlssPrepare,
	DlssUpscale,
	RtComposite,
	FluidScreenWater
};

// GPU 流体の 1 フレームの計測結果 (粒子数・サブステップ・各段階の時間)
struct FluidProfileStats {
	bool available = false;
	bool valid = false;
	uint32_t framesSinceSample = 0;
	uint32_t particleSlots = 0;
	uint32_t substeps = 0;
	float simulatedDtMs = 0;
	float cpuSimulationMs = 0;
	float cpuVolumeMs = 0;
	std::array<float, kFluidProfileStageCount> lastMs{};
	std::array<bool, kFluidProfileStageCount> sampledStages{};
	std::array<float, kFluidProfileStageCount> averageMs{};
	std::array<float, kFluidProfileStageCount> peakMs{};
	float totalMs = 0;
	std::array<float, 120> totalHistory{};
	uint32_t historyCount = 0;
};

// 外部（ParticleEditorなど）用のカスタムレンダーターゲット
struct CustomRenderTarget {
	Microsoft::WRL::ComPtr<ID3D12Resource> texture;
	Microsoft::WRL::ComPtr<ID3D12Resource> depth;
	D3D12_CPU_DESCRIPTOR_HANDLE rtv{};
	D3D12_CPU_DESCRIPTOR_HANDLE dsv{};
	D3D12_GPU_DESCRIPTOR_HANDLE srvGpu{};
	uint32_t width = 0;
	uint32_t height = 0;
};

// GPU のテクスチャへ書き込む予定の絵 (ハンドル・大きさ・画素)
struct PendingPaint {
	TextureHandle handle;
	uint32_t width, height;
	std::vector<uint8_t> pixels;
};

// GPU流体パーティクルシステム
struct GPUFluidParticle {
	Vector3 position;
	float pad0;
	Vector3 velocity;
	float pad1;
	Vector4 color;
	float type;
	Vector3 pad2; // 0=プレイヤー, 1=水しぶき
};

// 目標はフレーム中は変えない。割り当ては GPU 上で元の粒子の枠ごとに持つ。
// 液体の体 (shape.w=1) の blend: 動きの量 (0〜1) と、足元の傾き (体の右・前の向きに 1 進むごとの高さ、-1〜1) を
// 1 つの数にまとめる (各 101 段階)。まとめた値は kLiquidBlendPacked 以上 (最大約 203 万で float に正確に入る) で、
// それより小さい値は今まで通り動きの量そのもの (傾きなし) として扱う。GPU では FluidMorph.hlsli の MorphSlope で戻す。
// 1 粒子 128 バイトの目標とルート定数 (64 DWORD の上限まであと 1) に空きが無いため、液体では使っていない精度を使う
inline constexpr float kLiquidBlendPacked = 1000000.f;

// 流体の粒子を引き寄せる変形の目標 (形の中の位置・混ぜ具合・向き)
struct FluidMorphTarget {
	Vector3 local;
	float blend;
	Vector3 origin;
	float density;
	Vector3 forward;
	float omega;
	Vector4 color;
	Vector4 material; // 減衰, 粘性, 表面張力, 地面の高さ
	Vector4 motion;   // 速度 xyz, 空中の混ざり具合
	Vector4 shape;    // 半径 xyz。w: 1=自由な液体, 0=包み込み, -2/-3/-4=武器のばね
	Vector4 reserved; // 128 バイトの間隔は、アップロード用リングの 256 バイトの境界を割り切る。
};

// 掃いた液体の表面は、シミュレーションする体の密度場と光学的な性質を共有する。
struct FluidTendril {
	Vector3 start;
	float radius;
	Vector3 end;
	float endRadius;
};

inline constexpr size_t kFluidMorphBodyCount = 16;
inline constexpr uint32_t kFluidMorphAllBodies = (1u << kFluidMorphBodyCount) - 1;
inline constexpr uint32_t kFrameCount = 2;
inline constexpr uint32_t kPlayerFluidParticles = 6600;

// ゲーム中の接触の塗りに使う、フェンスで守ったスナップショット (GPU を決して止めない)。
struct FluidBodySnapshot {
	std::vector<Vector3> offsets;
	Vector3 core{};
	uint64_t serial = 0;
};

// 消火栓の水の 1 粒の位置と速さ (GPU から読み戻した値)
struct HydrantWaterSample {
	Vector3 at{}, velocity{};
	float type = 0, contactAge = 0;
};

// 消火栓の水の粒をまとめて読み戻した結果 (番号つき)
struct HydrantWaterSnapshot {
	std::vector<HydrantWaterSample> particles;
	uint64_t serial = 0;
};

inline constexpr uint32_t kEffectFluidEnd = 28000;
inline constexpr float kPoolWaterType = 1.3f;

// 平行光源のシャドウマップの解像度。シェーダーも PCF のテクセルの大きさに同じ値を使う。
inline constexpr uint32_t kShadowMapSize = 4096;

// 流体シミュレーション用のAABBコリジョン
struct FluidAABB {
	Vector3 min;
	float pad0;
	Vector3 max;
	float pad1;
};

// スプライト描画
struct SpriteDrawCall {
	TextureHandle tex;
	SpriteDesc desc;
};

// 枠を伸ばさずに描く 9 分割スプライトの描き方 (位置・枠の幅・色)
struct Sprite9SliceDesc {
	float x = 0.0f, y = 0.0f, w = 64.0f, h = 64.0f;
	float left = 0.0f, right = 0.0f, top = 0.0f, bottom = 0.0f; // ピクセル単位の枠の幅
	Vector4 color{1, 1, 1, 1};
	float rotationRad = 0.0f;
	int layer = 0; // 描画レイヤー

	Sprite9SliceDesc() : x(0), y(0), w(64), h(64), left(0), right(0), top(0), bottom(0), rotationRad(0), layer(0) {}
};

// GPU に置いた 1 つのメッシュ (頂点バッファ・インデックスバッファ)
struct Mesh {
	Microsoft::WRL::ComPtr<ID3D12Resource> vb;
	Microsoft::WRL::ComPtr<ID3D12Resource> ib;
	D3D12_VERTEX_BUFFER_VIEW vbView{};
	D3D12_INDEX_BUFFER_VIEW ibView{};
	uint32_t indexCount = 0;
};

// 1 回の描画の依頼 (メッシュ・テクスチャ・行列・色・シェーダー)
struct DrawCall {
	MeshHandle mesh;
	TextureHandle tex;
	std::vector<TextureHandle> extraTex; // 地形用の追加テクスチャ
	Matrix4x4 worldMatrix;
	Vector4 color;
	std::string shaderName;
	bool isSkinned = false;
	std::vector<Matrix4x4> bones;
	bool isParticle = false;
	Vector4 uvScaleOffset;
	float reflectivity = 0.5f;
	bool useCubemap = false;
	bool useSkinnedVb = false; // ComputeShaderでスキン済みの場合
};

// インスタンス描画の 1 つ分の行列・色・UV
struct InstanceData {
	Matrix4x4 world;
	Vector4 color = {1, 1, 1, 1};
	Vector4 uvScaleOffset = {1, 1, 0, 0}; // UVスケール・オフセット用
};

// 同じメッシュをまとめて描くインスタンス描画の依頼
struct InstancedDrawCall {
	MeshHandle mesh = 0;
	TextureHandle tex = 0;
	std::vector<TextureHandle> extraTex;
	std::string shaderName;
	std::vector<InstanceData> instances;
};

// GPU に置いた 1 枚のテクスチャとそのディスクリプタ
struct Texture {
	Microsoft::WRL::ComPtr<ID3D12Resource> res;
	D3D12_CPU_DESCRIPTOR_HANDLE srvCpu{};
	D3D12_CPU_DESCRIPTOR_HANDLE srvCpuMaster{}; // 非ShaderVisible
	D3D12_GPU_DESCRIPTOR_HANDLE srvGpu{};
};

// 毎フレーム先頭から使い直す、アップロード用のリングバッファ
struct UploadRing {
	Microsoft::WRL::ComPtr<ID3D12Resource> buffer;
	uint8_t* mapped = nullptr;
	uint32_t sizeBytes = 0;
	uint32_t offset = 0;

	void Reset() {
		offset = 0;
	}
	uint32_t Allocate(uint32_t bytes, uint32_t alignment);
};

inline constexpr uint32_t kSrvStaticMax = WindowDX::kSrvStaticCount;

// 流体の計測で、GPU の結果を待っている 1 フレーム分の情報
struct FluidProfileFrame {
	bool pending = false;
	std::array<bool, kFluidProfileStageCount> used{};
	uint32_t particleSlots = 0;
	uint32_t substeps = 0;
	float simulatedDtMs = 0;
	float cpuSimulationMs = 0;
	float cpuVolumeMs = 0;
};

// 流体の計測で読み戻した各段階の時間 (ミリ秒)
struct FluidProfileSample {
	std::array<float, kFluidProfileStageCount> ms{};
	float totalMs = 0;
};

// 文字を描くときの 1 つの頂点 (位置・UV・色)
struct TextVertex {
	float x, y;       // 位置 (NDC)
	float u, v;       // テクスチャ座標
	float r, g, b, a; // 色
};

// デバッグ用の線を描くときの 1 つの頂点 (位置・色)
struct LineVertex {
	float x, y, z;    // 位置
	float r, g, b, a; // 色
};

inline constexpr uint32_t kMaxLineVertices = 65536;
inline constexpr UINT kBloomLevels = 6;

// ブルームの縮小バッファ 1 段分 (リソース・RTV・SRV・大きさ)
struct BloomTarget {
	Microsoft::WRL::ComPtr<ID3D12Resource> resource;
	D3D12_CPU_DESCRIPTOR_HANDLE rtv{};
	D3D12_GPU_DESCRIPTOR_HANDLE srv{};
	UINT width = 0, height = 0;
};

// モーションブラー用の速度を書く物 1 つ (メッシュと行列)
struct MotionJob {
	uint64_t id;
	MeshHandle mesh;
	TextureHandle texture;
	Matrix4x4 world;
};

// レイトレーシングでシェーダーが読む三角形 1 つ (位置と法線)
struct RtTriangle {
	Vector4 p[3], n[3];
}; // 位置 / u と法線 / v、96 バイト

// メッシュ 1 つのレイトレーシング用の加速構造 (BLAS)
struct RtGeometry {
	Microsoft::WRL::ComPtr<ID3D12Resource> blas, scratch;
	uint32_t triangleOffset = 0;
};

// レイトレーシングの場面に置く物 1 つ (メッシュ・行列・マテリアル)
struct RtInstance {
	MeshHandle mesh;
	Matrix4x4 world;
	TextureHandle albedo, normal, roughness;
	Vector4 color;
	bool ground;
};

// レイトレーシングの 1 フレーム分のリソース (TLAS・三角形・読み戻し)
struct RtFrame {
	Microsoft::WRL::ComPtr<ID3D12Resource> tlas, scratch, instances, readback, triangles, triangleUpload, materials,
	    lightingReadback, lightingCounters;
	std::vector<D3D12_RAYTRACING_INSTANCE_DESC> builtInstances;
	size_t triangleCount = 0;
	bool pending = false, lightingPending = false;
};

// フレームごとにシェーダーへ渡す定数 (ビュー・射影行列・カメラ位置・時間)
struct alignas(256) CBFrame {
	Matrix4x4 view;
	Matrix4x4 proj;
	Matrix4x4 viewProj;
	Vector3 cameraPos;
	float time = 0.0f;
	Vector4 windParams = {1.0f, 0.0f, 0.5f, 0.2f}; // x,y:方向, z:速度, w:強さ
	Vector3 playerPos = {0.0f, 0.0f, 0.0f};
	uint32_t useCubemapBackground = 1; // 背景も環境マップを使うか
	// かすみ (EnvironmentSurfacePS の CityFog): x は距離の倍率 (かすみの距離を x 倍に伸ばす。1 が街の大きさ)
	Vector4 fogParams = {1.0f, 0.0f, 0.0f, 0.0f};
};

// あとで読み込むテクスチャの依頼 (パス・sRGB か・ハンドル)
struct PendingTexture {
	std::string path;
	bool sRGB;
	TextureHandle handle;
};

// 背景物 1 つの 3 段階の LOD メッシュと、選ぶときに使う範囲
struct SceneryLods {
	std::array<uint32_t, 3> meshes{};
	Vector3 center{};
	float radius = 1;
	bool foliage = false;
};

// あとで作る LOD の依頼 (元のメッシュと葉の扱い)
struct PendingLod {
	uint32_t mesh;
	bool grassCards, authoredLeaves;
};

#ifdef _MSC_VER
#pragma warning(pop)
#endif

} // namespace RendererTypes
} // namespace Engine
