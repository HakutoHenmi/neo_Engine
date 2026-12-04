// RendererTextures.cpp
// テクスチャの読み込み・アップロードと塗りのテクスチャ。
#include "RendererShared.h"

using Microsoft::WRL::ComPtr;
using namespace DirectX;

namespace Engine {

Renderer::TextureHandle
    Renderer::UpdatePaintTexture(const std::string& name, uint32_t width, uint32_t height, const uint8_t* pixels) {
	if (!pixels || !width || !height)
		return 0;
	const std::string key = "__paint/" + name;
	auto found = textureCache_.find(key);
	bool fresh = found == textureCache_.end();
	TextureHandle handle = fresh ? static_cast<TextureHandle>(textures_.size()) : found->second;
	ComPtr<ID3D12Resource> tex;
	if (fresh) {
		auto heap = CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_DEFAULT);
		auto desc = CD3DX12_RESOURCE_DESC::Tex2D(DXGI_FORMAT_R8G8B8A8_UNORM, width, height, 1, 1);
		if (FAILED(dev_->CreateCommittedResource(
		        &heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&tex))))
			return 0;
	} else {
		tex = textures_[handle].res;
		if (tex->GetDesc().Width != width || tex->GetDesc().Height != height)
			return 0;
	}
	if (!fresh) {
		for (auto& paint : pendingPaint_)
			if (paint.handle == handle) {
				paint.pixels.assign(pixels, pixels + size_t(width) * height * 4);
				return handle;
			}
		pendingPaint_.push_back(
		    {handle, width, height, std::vector<uint8_t>(pixels, pixels + size_t(width) * height * 4)});
		return handle;
	}
	// 最初の作成は BeginFrame より前に起こりうるので、独立した転送を使う。
	// シーンごとにアトラス 1 枚、転送は毎秒 10 回まで。塗りごとのリソースやディスクリプタは作らない。
	WaitGPU();
	auto desc = tex->GetDesc();
	UINT64 bytes = 0;
	dev_->GetCopyableFootprints(&desc, 0, 1, 0, nullptr, nullptr, nullptr, &bytes);
	ComPtr<ID3D12Resource> upload;
	auto heap = CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_UPLOAD);
	auto buffer = CD3DX12_RESOURCE_DESC::Buffer(bytes);
	if (FAILED(dev_->CreateCommittedResource(
	        &heap, D3D12_HEAP_FLAG_NONE, &buffer, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&upload))))
		return 0;
	ComPtr<ID3D12CommandAllocator> alloc;
	ComPtr<ID3D12GraphicsCommandList> list;
	if (FAILED(dev_->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&alloc))))
		return 0;
	if (FAILED(dev_->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, alloc.Get(), nullptr, IID_PPV_ARGS(&list))))
		return 0;
	if (!fresh) {
		auto barrier = CD3DX12_RESOURCE_BARRIER::Transition(
		    tex.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST);
		list->ResourceBarrier(1, &barrier);
	}
	D3D12_SUBRESOURCE_DATA sub{};
	sub.pData = pixels;
	sub.RowPitch = width * 4;
	sub.SlicePitch = width * height * 4;
	UpdateSubresources(list.Get(), tex.Get(), upload.Get(), 0, 0, 1, &sub);
	auto barrier = CD3DX12_RESOURCE_BARRIER::Transition(
	    tex.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
	list->ResourceBarrier(1, &barrier);
	list->Close();
	ID3D12CommandList* lists[] = {list.Get()};
	queue_->ExecuteCommandLists(1, lists);
	WaitGPU();
	if (fresh) {
		Texture t{};
		t.res = tex;
		auto index = AllocateSrvIndex();
		t.srvCpu = window_->SRV_CPU(index);
		t.srvCpuMaster = window_->SRV_CPU_Master(index);
		t.srvGpu = window_->SRV_GPU(index);
		D3D12_SHADER_RESOURCE_VIEW_DESC srv{};
		srv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
		srv.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		srv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
		srv.Texture2D.MipLevels = 1;
		dev_->CreateShaderResourceView(tex.Get(), &srv, t.srvCpu);
		dev_->CreateShaderResourceView(tex.Get(), &srv, t.srvCpuMaster);
		textures_.push_back(t);
		textureCache_[key] = handle;
	}
	return handle;
}

void Renderer::FlushPaintUploads() {
	for (const auto& paint : pendingPaint_) {
		auto tex = textures_[paint.handle].res;
		auto width = paint.width, height = paint.height;
		const auto* pixels = paint.pixels.data();
		// 通常のグラフィックスキューで、フェンスで守ったアップロード用リングを使ってコピーする。
		// キューの順序が前の描画を守るので、塗るたびに CPU / GPU を同期させない。
		auto desc = tex->GetDesc();
		D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};
		UINT64 bytes = 0;
		dev_->GetCopyableFootprints(&desc, 0, 1, 0, &footprint, nullptr, nullptr, &bytes);
		auto& ring = upload_[window_->FrameIndex()];
		auto offset = ring.Allocate(static_cast<uint32_t>(bytes), D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT);
		if (offset == UINT32_MAX)
			continue;
		for (UINT y = 0; y < height; ++y)
			memcpy(ring.mapped + offset + y * footprint.Footprint.RowPitch, pixels + y * width * 4, width * 4);
		footprint.Offset = offset;
		D3D12_TEXTURE_COPY_LOCATION src{};
		src.pResource = ring.buffer.Get();
		src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
		src.PlacedFootprint = footprint;
		D3D12_TEXTURE_COPY_LOCATION dst{};
		dst.pResource = tex.Get();
		dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
		auto before = CD3DX12_RESOURCE_BARRIER::Transition(
		    tex.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST);
		list_->ResourceBarrier(1, &before);
		list_->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
		auto after = CD3DX12_RESOURCE_BARRIER::Transition(
		    tex.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
		list_->ResourceBarrier(1, &after);
		continue;
	}
	pendingPaint_.clear();
}
Renderer::TextureHandle Renderer::LoadTexture2D(const std::string& filePath, bool sRGB) {
	const std::string key = filePath + (sRGB ? "#srgb" : "#linear");
	// ロード用スレッドは読み込みをしない: 準備用フレームでキャッシュしたものだけを見る。
	if (tUiThread_) {
		auto found = uiTextures_.find(key);
		return found != uiTextures_.end() ? found->second : 0;
	}
	const TextureHandle handle = LoadTexture2DUncached_(filePath, sRGB);
	if (recordUITextures_ && handle)
		uiTextures_[key] = handle;
	return handle;
}

// CPU で作り終えたミップと、転送先のハンドル
struct Renderer::TextureUpload {
	TextureHandle handle = 0;
	DirectX::ScratchImage mips;
	DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN;
	bool ok = true;
	// StageTextureUpload_ の結果: 転送先と、全ミップを書き込んだアップロード用バッファ
	ComPtr<ID3D12Resource> texture, staging;
	std::vector<D3D12_PLACED_SUBRESOURCE_FOOTPRINT> layouts;
	UINT mipCount = 0;
	// true: mips には最上段だけが入っていて、残りの段は GPU で作る
	bool gpuMips = false;
};

// 画像を読み、RGBA8 の最上段だけを用意する (残りのミップは UploadTextures_ が GPU で作る)。複数スレッドから呼べる
bool Renderer::DecodeTextureBase_(const std::string& unifiedPath, bool sRGB, TextureUpload& out) {
	DirectX::ScratchImage img;
	if (FAILED(
	        DirectX::LoadFromWICFile(PathUtils::FromUTF8(unifiedPath).c_str(), DirectX::WIC_FLAGS_NONE, nullptr, img)))
		return false;
	const DirectX::Image* src = img.GetImage(0, 0, 0);
	if (!src)
		return false;
	if (src->format != DXGI_FORMAT_R8G8B8A8_UNORM && src->format != DXGI_FORMAT_R8G8B8A8_UNORM_SRGB) {
		if (FAILED(DirectX::Convert(
		        *src, DXGI_FORMAT_R8G8B8A8_UNORM, DirectX::TEX_FILTER_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT,
		        out.mips)))
			return false;
	} else if (FAILED(out.mips.InitializeFromImage(*src))) {
		return false;
	}
	out.format = sRGB ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM;
	out.gpuMips = true;
	return true;
}

// GPU でミップを作るコンピュートシェーダー (最初に使うときに作る)
bool Renderer::EnsureMipPipeline_() {
	// 作れなかったときも 1 回だけ試す (毎回コンパイルし直したり、エラーを何度も出したりしない)
	if (mipPipelineTried_)
		return mipPso_ != nullptr;
	mipPipelineTried_ = true;
	CD3DX12_DESCRIPTOR_RANGE ranges[2];
	ranges[0].Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 0);
	ranges[1].Init(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 1, 0);
	CD3DX12_ROOT_PARAMETER params[3];
	params[0].InitAsConstants(5, 0);
	params[1].InitAsDescriptorTable(1, &ranges[0]);
	params[2].InitAsDescriptorTable(1, &ranges[1]);
	CD3DX12_ROOT_SIGNATURE_DESC desc(3, params);
	ComPtr<ID3DBlob> blob, errors;
	if (FAILED(D3D12SerializeRootSignature(&desc, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &errors)) ||
	    FAILED(dev_->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&mipRoot_))))
		return false;
	auto cs = CompileShaderFromFile(L"Resources/Shaders/GenerateMipsCS.hlsl", "main", "cs_5_0");
	if (!cs)
		return false;
	D3D12_COMPUTE_PIPELINE_STATE_DESC pso{};
	pso.pRootSignature = mipRoot_.Get();
	pso.CS = {cs->GetBufferPointer(), cs->GetBufferSize()};
	return SUCCEEDED(dev_->CreateComputePipelineState(&pso, IID_PPV_ARGS(&mipPso_)));
}

// 転送先とアップロード用バッファを作り、全ミップを書き込む。デバイスは複数スレッドから使えるので、ワーカーで呼ぶ
bool Renderer::StageTextureUpload_(TextureUpload& u) const {
	const auto& meta = u.mips.GetMetadata();
	UINT fullChain = 1;
	for (size_t size = (std::max)(meta.width, meta.height); size > 1; size >>= 1)
		++fullChain;
	u.mipCount = u.gpuMips ? fullChain : UINT(meta.mipLevels);
	// GPU でミップを作るときは UAV で書けるよう型なしで作り、転送するのは最上段だけ
	const UINT uploadCount = u.gpuMips ? 1 : u.mipCount;
	CD3DX12_HEAP_PROPERTIES heapDefault(D3D12_HEAP_TYPE_DEFAULT), heapUpload(D3D12_HEAP_TYPE_UPLOAD);
	CD3DX12_RESOURCE_DESC texDesc = CD3DX12_RESOURCE_DESC::Tex2D(
	    u.gpuMips ? DXGI_FORMAT_R8G8B8A8_TYPELESS : u.format, UINT64(meta.width), UINT(meta.height), 1,
	    UINT16(u.mipCount), 1, 0,
	    u.gpuMips && u.mipCount > 1 ? D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS : D3D12_RESOURCE_FLAG_NONE);
	if (FAILED(dev_->CreateCommittedResource(
	        &heapDefault, D3D12_HEAP_FLAG_NONE, &texDesc, D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
	        IID_PPV_ARGS(&u.texture))))
		return false;
	u.layouts.resize(uploadCount);
	std::vector<UINT> rows(uploadCount);
	std::vector<UINT64> rowBytes(uploadCount);
	UINT64 total = 0;
	dev_->GetCopyableFootprints(&texDesc, 0, uploadCount, 0, u.layouts.data(), rows.data(), rowBytes.data(), &total);
	CD3DX12_RESOURCE_DESC upDesc = CD3DX12_RESOURCE_DESC::Buffer(total);
	if (FAILED(dev_->CreateCommittedResource(
	        &heapUpload, D3D12_HEAP_FLAG_NONE, &upDesc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
	        IID_PPV_ARGS(&u.staging))))
		return false;
	uint8_t* mapped = nullptr;
	D3D12_RANGE noRead{0, 0};
	if (FAILED(u.staging->Map(0, &noRead, reinterpret_cast<void**>(&mapped))))
		return false;
	for (UINT level = 0; level < uploadCount; ++level) {
		const auto* mip = u.mips.GetImage(level, 0, 0);
		for (UINT row = 0; row < rows[level]; ++row)
			memcpy(
			    mapped + u.layouts[level].Offset + UINT64(row) * u.layouts[level].Footprint.RowPitch,
			    mip->pixels + size_t(row) * mip->rowPitch, size_t(rowBytes[level]));
	}
	u.staging->Unmap(0, nullptr);
	// CPU 側の画像はもう要らない
	u.mips.Release();
	return true;
}

// 画像を読み、RGBA8 にそろえて全ミップを作る。GPU に触れないので複数のスレッドから同時に呼べる
bool Renderer::DecodeTextureMips_(const std::string& unifiedPath, bool sRGB, TextureUpload& out) {
	DirectX::ScratchImage img;
	if (FAILED(
	        DirectX::LoadFromWICFile(PathUtils::FromUTF8(unifiedPath).c_str(), DirectX::WIC_FLAGS_NONE, nullptr, img)))
		return false;
	const DirectX::Image* src = img.GetImage(0, 0, 0);
	if (!src)
		return false;
	DirectX::ScratchImage conv;
	if (src->format != DXGI_FORMAT_R8G8B8A8_UNORM && src->format != DXGI_FORMAT_R8G8B8A8_UNORM_SRGB) {
		if (FAILED(DirectX::Convert(
		        *src, DXGI_FORMAT_R8G8B8A8_UNORM, DirectX::TEX_FILTER_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, conv)))
			return false;
		src = conv.GetImage(0, 0, 0);
	}
	out.format = sRGB ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM;
	// 色のマップは線形空間で放射輝度を、PBR のマップはデータとして線形にフィルターする。
	DirectX::Image mipSource = *src;
	mipSource.format = out.format;
	const HRESULT hr = mipSource.width == 1 && mipSource.height == 1
	                       ? out.mips.InitializeFromImage(mipSource)
	                       : DirectX::GenerateMipMaps(mipSource, DirectX::TEX_FILTER_DEFAULT, 0, out.mips);
	if (FAILED(hr)) {
		OutputDebugStringA(("Texture mip generation failed: " + unifiedPath + "\n").c_str());
		return false;
	}
	return true;
}

Renderer::TextureHandle Renderer::LoadTexture2DUncached_(const std::string& filePath, bool sRGB) {
	if (filePath.empty())
		return 0;

	std::string unifiedPath = PathUtils::GetUnifiedPath(filePath);
	auto it = textureCache_.find(unifiedPath + (sRGB ? "#srgb" : "#linear"));
	if (it != textureCache_.end())
		return it->second;
	LoadProfile::Scope profile("texture", unifiedPath);
	// DDS はブロック圧縮 (BCn) のまま全ミップを転送する。CPU での展開やミップ生成はしない
	if (unifiedPath.size() > 4 && _stricmp(unifiedPath.c_str() + unifiedPath.size() - 4, ".dds") == 0)
		return LoadDDSTexture_(unifiedPath, sRGB);

	const std::string cacheKey = unifiedPath + (sRGB ? "#srgb" : "#linear");
	// まとめ読み中は場所だけ確保し、EndTextureBatch で並列に読み込む
	if (assetBatchDepth_ > 0) {
		const TextureHandle handle = ReserveTexture_(cacheKey);
		pendingTextures_.push_back({unifiedPath, sRGB, handle});
		return handle;
	}
	std::vector<TextureUpload> upload(1);
	if (!DecodeTextureMips_(unifiedPath, sRGB, upload[0]))
		return 0;
	upload[0].handle = ReserveTexture_(cacheKey);
	UploadTextures_(upload);
	return upload[0].handle;
}

void Renderer::EndAssetBatch() {
	if (assetBatchDepth_ == 0 || --assetBatchDepth_ > 0)
		return;
	// LOD: 簡略化 (CPU) を並列に行い、GPU への転送は 1 回の待ちにまとめる
	if (!pendingLods_.empty()) {
		LoadProfile::Scope profile("lod", "batch of " + std::to_string(pendingLods_.size()));
		auto requests = std::move(pendingLods_);
		pendingLods_.clear();
		std::vector<LodJob> jobs(requests.size());
		JobSystem::Dispatch(uint32_t(jobs.size()), 1, [&](uint32_t i) {
			jobs[i].mesh = requests[i].mesh;
			jobs[i].grassCards = requests[i].grassCards;
			jobs[i].authoredLeaves = requests[i].authoredLeaves;
			jobs[i].valid = BuildDistanceLods_(jobs[i]);
		});
		JobSystem::Wait();
		FinishDistanceLods_(jobs);
		LoadingScreen::Pump();
	}
	FlushTextureBatch_();
	if (!pendingMeshUploads_.empty()) {
		LoadProfile::Scope profile("mesh", "batch wait for " + std::to_string(pendingMeshUploads_.size()) + " uploads");
		WaitGPU();
		pendingMeshUploads_.clear();
	}
}

void Renderer::FlushTextureBatch_() {
	if (pendingTextures_.empty())
		return;
	LoadProfile::Scope profile("texture", "batch of " + std::to_string(pendingTextures_.size()));
	auto pending = std::move(pendingTextures_);
	pendingTextures_.clear();
	// 2K の RGBA8 は全ミップで約 22MB。CPU とアップロード用のメモリを抑えるため 12 枚ずつ処理し、
	// ワーカーが次の組を展開している間に、メインスレッドが今の組を GPU へ送る
	constexpr size_t kChunk = 12;
	auto decode = [&](size_t first, std::vector<TextureUpload>& uploads) {
		uploads.clear();
		uploads.resize((std::min)(kChunk, pending.size() - first));
		JobSystem::Dispatch(uint32_t(uploads.size()), 1, [this, &pending, &uploads, first](uint32_t i) {
			const auto& request = pending[first + i];
			uploads[i].handle = request.handle;
			uploads[i].ok =
			    DecodeTextureBase_(request.path, request.sRGB, uploads[i]) && StageTextureUpload_(uploads[i]);
		});
	};
	std::vector<TextureUpload> current, next;
	if (!pending.empty()) {
		decode(0, current);
		JobSystem::Wait();
	}
	for (size_t first = 0; first < pending.size(); first += kChunk) {
		if (first + kChunk < pending.size())
			decode(first + kChunk, next);
		UploadTextures_(current);
		LoadingScreen::Pump();
		JobSystem::Wait();
		std::swap(current, next);
	}
}

Renderer::TextureHandle Renderer::ReserveTexture_(const std::string& cacheKey) {
	const uint32_t idx = AllocateSrvIndex();
	Texture t{};
	t.srvCpu = window_->SRV_CPU((int)idx);
	t.srvCpuMaster = window_->SRV_CPU_Master((int)idx);
	t.srvGpu = window_->SRV_GPU((int)idx);
	const TextureHandle handle = (TextureHandle)textures_.size();
	textures_.push_back(t);
	textureCache_[cacheKey] = handle;
	return handle;
}

void Renderer::SetTextureResource_(
    TextureHandle handle, ComPtr<ID3D12Resource> tex, DXGI_FORMAT format, UINT mipCount) {
	auto& t = textures_[handle];
	D3D12_SHADER_RESOURCE_VIEW_DESC srv{};
	srv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
	srv.Format = format;
	srv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
	srv.Texture2D.MipLevels = mipCount;
	dev_->CreateShaderResourceView(tex.Get(), &srv, t.srvCpu);
	dev_->CreateShaderResourceView(tex.Get(), &srv, t.srvCpuMaster);
	t.res = tex;
}

void Renderer::UploadTextures_(std::vector<TextureUpload>& uploads) {
	ComPtr<ID3D12CommandAllocator> alloc;
	ComPtr<ID3D12GraphicsCommandList> cl;
	dev_->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&alloc));
	dev_->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, alloc.Get(), nullptr, IID_PPV_ARGS(&cl));
	// メインスレッドはコピー命令を積むだけ (資源の作成と書き込みは StageTextureUpload_ で済ませる)
	UINT mipDescriptors = 0;
	for (auto& u : uploads) {
		if (!u.ok)
			continue;
		if (!u.texture && !StageTextureUpload_(u)) {
			u.ok = false;
			continue;
		}
		if (u.gpuMips && u.mipCount > 1)
			mipDescriptors += 2 * (u.mipCount - 1);
	}
	ComPtr<ID3D12DescriptorHeap> mipHeap;
	if (mipDescriptors > 0) {
		D3D12_DESCRIPTOR_HEAP_DESC hd{
		    D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, mipDescriptors, D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE, 0};
		if (!EnsureMipPipeline_() || FAILED(dev_->CreateDescriptorHeap(&hd, IID_PPV_ARGS(&mipHeap)))) {
			// GPU でミップを作れないときは、最上段だけのまま描く (落とさない)
			for (auto& u : uploads)
				if (u.gpuMips)
					u.gpuMips = false, u.mipCount = 1;
			mipDescriptors = 0;
		} else {
			ID3D12DescriptorHeap* heaps[] = {mipHeap.Get()};
			cl->SetDescriptorHeaps(1, heaps);
			cl->SetComputeRootSignature(mipRoot_.Get());
			cl->SetPipelineState(mipPso_.Get());
		}
	}
	const UINT inc = dev_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
	UINT descriptor = 0;
	for (auto& u : uploads) {
		if (!u.ok)
			continue;
		for (UINT level = 0; level < UINT(u.layouts.size()); ++level) {
			auto dst = CD3DX12_TEXTURE_COPY_LOCATION(u.texture.Get(), level),
			     src = CD3DX12_TEXTURE_COPY_LOCATION(u.staging.Get(), u.layouts[level]);
			cl->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
		}
		if (!u.gpuMips || u.mipCount <= 1 || !mipHeap) {
			auto barrier = CD3DX12_RESOURCE_BARRIER::Transition(
			    u.texture.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
			cl->ResourceBarrier(1, &barrier);
			continue;
		}
		// 段ごとに「前の段を読み、次の段へ書く」。読む段は NON_PIXEL、書く段は UAV にする
		const auto desc = u.texture->GetDesc();
		const UINT srgb = u.format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB ? 1u : 0u;
		for (UINT level = 1; level < u.mipCount; ++level) {
			D3D12_RESOURCE_BARRIER before[2] = {
			    CD3DX12_RESOURCE_BARRIER::Transition(
			        u.texture.Get(),
			        level == 1 ? D3D12_RESOURCE_STATE_COPY_DEST : D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
			        D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, level - 1),
			    CD3DX12_RESOURCE_BARRIER::Transition(
			        u.texture.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, level)};
			cl->ResourceBarrier(2, before);
			CD3DX12_CPU_DESCRIPTOR_HANDLE cpu(mipHeap->GetCPUDescriptorHandleForHeapStart(), int(descriptor), inc);
			CD3DX12_GPU_DESCRIPTOR_HANDLE gpu(mipHeap->GetGPUDescriptorHandleForHeapStart(), int(descriptor), inc);
			D3D12_SHADER_RESOURCE_VIEW_DESC srv{};
			srv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
			srv.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
			srv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
			srv.Texture2D.MostDetailedMip = level - 1;
			srv.Texture2D.MipLevels = 1;
			dev_->CreateShaderResourceView(u.texture.Get(), &srv, cpu);
			D3D12_UNORDERED_ACCESS_VIEW_DESC uav{};
			uav.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
			uav.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
			uav.Texture2D.MipSlice = level;
			dev_->CreateUnorderedAccessView(u.texture.Get(), nullptr, &uav, CD3DX12_CPU_DESCRIPTOR_HANDLE(cpu, 1, inc));
			const UINT srcW = (std::max)(1u, UINT(desc.Width) >> (level - 1)),
			           srcH = (std::max)(1u, desc.Height >> (level - 1));
			const UINT dstW = (std::max)(1u, UINT(desc.Width) >> level), dstH = (std::max)(1u, desc.Height >> level);
			const UINT constants[5] = {srcW, srcH, dstW, dstH, srgb};
			cl->SetComputeRoot32BitConstants(0, 5, constants, 0);
			cl->SetComputeRootDescriptorTable(1, gpu);
			cl->SetComputeRootDescriptorTable(2, CD3DX12_GPU_DESCRIPTOR_HANDLE(gpu, 1, inc));
			cl->Dispatch((dstW + 7) / 8, (dstH + 7) / 8, 1);
			descriptor += 2;
		}
		// 最後の段も読み取り用にそろえ、全体を描画で読める状態にする
		D3D12_RESOURCE_BARRIER last = CD3DX12_RESOURCE_BARRIER::Transition(
		    u.texture.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,
		    u.mipCount - 1);
		cl->ResourceBarrier(1, &last);
		D3D12_RESOURCE_BARRIER all = CD3DX12_RESOURCE_BARRIER::Transition(
		    u.texture.Get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,
		    D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
		cl->ResourceBarrier(1, &all);
	}
	cl->Close();
	ID3D12CommandList* lists[] = {cl.Get()};
	queue_->ExecuteCommandLists(1, lists);
	// 複数のテクスチャ転送の完了を、一度の GPU 待機で確認する。
	WaitGPU();
	for (size_t i = 0; i < uploads.size(); ++i) {
		auto& u = uploads[i];
		if (u.ok) {
			SetTextureResource_(u.handle, u.texture, u.format, u.mipCount);
			u.staging.Reset();
			continue;
		}
		// 読めなかった画像は、従来どおりハンドル 0 のテクスチャとして描く
		if (u.handle == 0 || textures_.empty())
			continue;
		auto& t = textures_[u.handle];
		t.res = textures_[0].res;
		dev_->CopyDescriptorsSimple(1, t.srvCpu, textures_[0].srvCpuMaster, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
		dev_->CopyDescriptorsSimple(
		    1, t.srvCpuMaster, textures_[0].srvCpuMaster, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
	}
}

Renderer::TextureHandle Renderer::LoadDDSTexture_(const std::string& unifiedPath, bool sRGB) {
	DirectX::ScratchImage img;
	if (FAILED(
	        DirectX::LoadFromDDSFile(PathUtils::FromUTF8(unifiedPath).c_str(), DirectX::DDS_FLAGS_NONE, nullptr, img)))
		return 0;
	const auto& meta = img.GetMetadata();
	if (meta.dimension != DirectX::TEX_DIMENSION_TEXTURE2D || meta.arraySize != 1)
		return 0;
	// 色のマップは sRGB として読む。法線などのデータは DDS の形式のまま
	const DXGI_FORMAT fmt = sRGB ? DirectX::MakeSRGB(meta.format) : meta.format;
	const UINT mipCount = UINT(meta.mipLevels);
	ComPtr<ID3D12Resource> tex, upload;
	CD3DX12_HEAP_PROPERTIES heapDefault(D3D12_HEAP_TYPE_DEFAULT), heapUpload(D3D12_HEAP_TYPE_UPLOAD);
	CD3DX12_RESOURCE_DESC texDesc =
	    CD3DX12_RESOURCE_DESC::Tex2D(fmt, UINT64(meta.width), UINT(meta.height), 1, UINT16(mipCount));
	if (FAILED(dev_->CreateCommittedResource(
	        &heapDefault, D3D12_HEAP_FLAG_NONE, &texDesc, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&tex))))
		return 0;
	CD3DX12_RESOURCE_DESC upDesc = CD3DX12_RESOURCE_DESC::Buffer(GetRequiredIntermediateSize(tex.Get(), 0, mipCount));
	if (FAILED(dev_->CreateCommittedResource(
	        &heapUpload, D3D12_HEAP_FLAG_NONE, &upDesc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
	        IID_PPV_ARGS(&upload))))
		return 0;
	ComPtr<ID3D12CommandAllocator> alloc;
	ComPtr<ID3D12GraphicsCommandList> cl;
	dev_->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&alloc));
	dev_->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, alloc.Get(), nullptr, IID_PPV_ARGS(&cl));
	std::vector<D3D12_SUBRESOURCE_DATA> sub(mipCount);
	for (UINT level = 0; level < mipCount; ++level) {
		auto* mip = img.GetImage(level, 0, 0);
		sub[level] = {mip->pixels, LONG_PTR(mip->rowPitch), LONG_PTR(mip->slicePitch)};
	}
	UpdateSubresources(cl.Get(), tex.Get(), upload.Get(), 0, 0, mipCount, sub.data());
	auto barrier = CD3DX12_RESOURCE_BARRIER::Transition(
	    tex.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
	cl->ResourceBarrier(1, &barrier);
	cl->Close();
	ID3D12CommandList* lists[] = {cl.Get()};
	queue_->ExecuteCommandLists(1, lists);
	WaitGPU();
	return RegisterTexture_(tex, fmt, mipCount, unifiedPath + (sRGB ? "#srgb" : "#linear"));
}

Renderer::TextureHandle Renderer::RegisterTexture_(
    ComPtr<ID3D12Resource> tex, DXGI_FORMAT format, UINT mipCount, const std::string& cacheKey) {
	const TextureHandle handle = ReserveTexture_(cacheKey);
	SetTextureResource_(handle, tex, format, mipCount);
	return handle;
}

} // namespace Engine
