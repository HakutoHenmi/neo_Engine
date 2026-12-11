// FluidGpuTestsVolume.cpp
// GPU 流体のテスト: 粒子を出す・止まったプレイヤー・体積の描画。
#define NOMINMAX
#include "FluidGpuTestsShared.h"

void TestStreamEmission(Gpu& g) {
	g.Kernel("Emit", true);
	for (UINT batch : {80U, 160U}) {
		UINT count = batch * 2, groups = (count + 63) / 64;
		std::vector<Particle> empty(count);
		auto p = g.MakeBuffer(count, 64, empty.data()), counts = g.MakeBuffer(65536, 4),
		     offsets = g.MakeBuffer(65536, 4);
		auto sorted = g.MakeBuffer(count, 64), indices = g.MakeBuffer(count, 4);
		std::array<UINT, 48> cb{};
		auto setFloat = [&](UINT i, float value) { memcpy(&cb[i], &value, 4); };
		setFloat(0, 1.0f / 60);
		cb[2] = batch;
		cb[3] = count;
		cb[20] = count;
		setFloat(5, 8);
		setFloat(7, 1);
		setFloat(9, -5);
		setFloat(15, 1);
		auto constants = g.Constant(192);
		auto bind = [&]() {
			g.Unbind();
			g.context->UpdateSubresource(constants.Get(), 0, nullptr, cb.data(), 0, 0);
			auto c = constants.Get();
			g.context->CSSetConstantBuffers(0, 1, &c);
			ID3D11UnorderedAccessView* u[] = {
			    p.uav.Get(), counts.uav.Get(), offsets.uav.Get(), sorted.uav.Get(), indices.uav.Get()};
			g.context->CSSetUnorderedAccessViews(0, 5, u, nullptr);
		};
		bind();
		g.Dispatch("Emit", (batch + 63) / 64);
		auto first = g.Read<Particle>(p);
		for (UINT i = 0; i < batch; ++i) {
			Require(
			    first[i].velocity.x == 0 && first[i].velocity.z == 0 && first[i].velocity.y == -25,
			    "stream injected radial velocity");
			first[i].position.y -= 25.0f / 60;
		}
		g.Unbind();
		g.context->UpdateSubresource(p.resource.Get(), 0, nullptr, first.data(), 0, 0);
		cb[1] = batch;
		bind();
		g.Dispatch("Emit", (batch + 63) / 64);
		g.Dispatch("ClearOriginalIndices", groups);
		g.Dispatch("ClearGridCount", 1024);
		g.Dispatch("CountParticles", groups);
		g.Dispatch("PrefixSum", 1);
		g.Dispatch("SortParticles", groups);
		g.Dispatch("CalcDensity", groups);
		auto result = g.Read<Particle>(sorted);
		float peak = 0;
		for (auto particle : result)
			peak = std::max(peak, particle.density);
		Require(peak < 125.0f * 1.1f, "stream nozzle created excessive compression");
		printf(
		    "PASS stream emission: %u/frame, two consecutive slabs, peak density %.3f, no radial velocity\n", batch,
		    peak);
	}
}

std::vector<Particle> TestSettledPlayer(Gpu& g) {
	const UINT count = 3000, groups = (count + 63) / 64;
	std::vector<Particle> initial(count);
	auto p = g.MakeBuffer(count, 64, initial.data()), counts = g.MakeBuffer(65536, 4), offsets = g.MakeBuffer(65536, 4);
	auto sorted = g.MakeBuffer(count, 64), indices = g.MakeBuffer(count, 4), previous = g.MakeBuffer(count, 16),
	     scratch = g.MakeBuffer(count, 64);
	XMFLOAT4 dummy[2]{};
	auto aabb = g.MakeBuffer(1, 32, dummy);
	std::array<UINT, 48> cb{};
	auto f = [&](UINT i, float value) { memcpy(&cb[i], &value, 4); };
	f(0, 1.0f / 300);
	cb[2] = count;
	cb[3] = count;
	cb[20] = count;
	f(15, 1);
	f(17, .55f);
	f(19, 32);
	f(24, 1.2f);
	f(25, .8f);
	f(26, 1.2f);
	f(30, 1);
	auto constants = g.Constant(192);
	g.context->UpdateSubresource(constants.Get(), 0, nullptr, cb.data(), 0, 0);
	auto bind = [&]() {
		g.Unbind();
		auto c = constants.Get();
		g.context->CSSetConstantBuffers(0, 1, &c);
		ID3D11UnorderedAccessView* u[] = {p.uav.Get(),       counts.uav.Get(),   offsets.uav.Get(), sorted.uav.Get(),
		                                  indices.uav.Get(), previous.uav.Get(), scratch.uav.Get()};
		g.context->CSSetUnorderedAccessViews(0, 7, u, nullptr);
		auto a = aabb.srv.Get();
		g.context->CSSetShaderResources(0, 1, &a);
	};
	auto grid = [&](bool prepareVelocity = false) {
		g.Dispatch("ClearOriginalIndices", groups);
		g.Dispatch("ClearGridCount", 1024);
		g.Dispatch("CountParticles", groups);
		g.Dispatch("PrefixSum", 1);
		g.Dispatch(prepareVelocity ? "SortParticlesVelocity" : "SortParticles", groups);
	};
	bind();
	g.Dispatch("Emit", groups);
	initial = g.Read<Particle>(p);
	// Start from a diffuse mound; player particles no longer carry rest targets.
	for (auto& particle : initial) {
		particle.color = {.1f, .8f, .1f, 1};
		particle.position = {
		    particle.position.x * .85f, .2f + std::abs(particle.position.y) * .9f, particle.position.z * .85f};
		particle.velocity = {0, 0, 0};
	}
	g.Unbind();
	g.context->UpdateSubresource(p.resource.Get(), 0, nullptr, initial.data(), 0, 0);
	bind();
	for (UINT step = 0; step < 300; ++step) {
		g.Dispatch("SavePrevious", groups);
		grid();
		g.Dispatch("CalcDensity", groups);
		g.Dispatch("CalcForce", groups);
		g.Dispatch("WriteBack", groups);
		for (UINT iteration = 0; iteration < 3; ++iteration) {
			grid();
			g.Dispatch("CalcDensity", groups);
			g.Dispatch("CalcDeltaP", groups);
			g.Dispatch("ApplyDeltaP", groups);
		}
		grid(true);
		g.Dispatch("UpdateVelocity", groups);
		g.Dispatch("WriteBack", groups);
	}
	grid();
	g.Dispatch("CalcDensity", groups);
	auto result = g.Read<Particle>(sorted);
	float centerTop = 0, shoulderTop = 0, minX = 100, maxX = -100;
	std::vector<float> centerHeights, shoulderHeights;
	for (auto particle : result) {
		Require(std::isfinite(particle.position.y) && particle.position.y >= .199f, "settled player penetrated ground");
		float radial = std::sqrt(particle.position.x * particle.position.x + particle.position.z * particle.position.z);
		if (radial < .7f) {
			centerTop = std::max(centerTop, particle.position.y);
			centerHeights.push_back(particle.position.y);
		}
		if (radial > 1.0f && radial < 1.4f) {
			shoulderTop = std::max(shoulderTop, particle.position.y);
			shoulderHeights.push_back(particle.position.y);
		}
		minX = std::min(minX, particle.position.x);
		maxX = std::max(maxX, particle.position.x);
	}
	printf("PLAYER settled: width %.3f, center top %.3f, shoulder top %.3f\n", maxX - minX, centerTop, shoulderTop);
	fflush(stdout);
	auto percentile = [](std::vector<float>& heights) {
		Require(!heights.empty(), "settled player has an empty crown or shoulder");
		const size_t index = static_cast<size_t>(0.9f * (heights.size() - 1));
		std::nth_element(heights.begin(), heights.begin() + index, heights.end());
		return heights[index];
	};
	const float crown90 = percentile(centerHeights), shoulder90 = percentile(shoulderHeights);
	printf("PLAYER bulk crown: center %.3f, shoulder %.3f\n", crown90, shoulder90);
	fflush(stdout);
	Require(maxX - minX > 2.5f, "settled player collapsed into the core");
	Require(
	    crown90 > shoulder90 + .15f && centerTop > shoulderTop + .15f && centerTop > 1.2f,
	    "player developed a depressed crown");
	const float motionSpeed = 15.0f;
	const UINT motionSteps = 90;
	f(21, motionSpeed);
	for (UINT step = 0; step < motionSteps; ++step) {
		f(16, motionSpeed * (step + 1) / 300.0f);
		g.Unbind();
		g.context->UpdateSubresource(constants.Get(), 0, nullptr, cb.data(), 0, 0);
		bind();
		g.Dispatch("SavePrevious", groups);
		grid();
		g.Dispatch("CalcDensity", groups);
		g.Dispatch("CalcForce", groups);
		g.Dispatch("WriteBack", groups);
		for (UINT iteration = 0; iteration < 3; ++iteration) {
			grid();
			g.Dispatch("CalcDensity", groups);
			g.Dispatch("CalcDeltaP", groups);
			g.Dispatch("ApplyDeltaP", groups);
		}
		grid(true);
		g.Dispatch("UpdateVelocity", groups);
		g.Dispatch("WriteBack", groups);
	}
	auto moved = g.Read<Particle>(p);
	double meanX = 0;
	for (const auto& particle : moved)
		meanX += particle.position.x;
	meanX /= count;
	const float coreX = motionSpeed * motionSteps / 300.0f;
	printf("PLAYER motion: core %.3f, fluid center %.3f, lag %.3f\n", coreX, meanX, coreX - meanX);
	fflush(stdout);
	Require(coreX - meanX < 1.75f, "player fluid separated too far from a fast moving core");
	f(21, 0.0f);
	g.Unbind();
	g.context->UpdateSubresource(constants.Get(), 0, nullptr, cb.data(), 0, 0);
	bind();
	for (UINT step = 0; step < 240; ++step) {
		g.Dispatch("SavePrevious", groups);
		grid();
		g.Dispatch("CalcDensity", groups);
		g.Dispatch("CalcForce", groups);
		g.Dispatch("WriteBack", groups);
		for (UINT iteration = 0; iteration < 3; ++iteration) {
			grid();
			g.Dispatch("CalcDensity", groups);
			g.Dispatch("CalcDeltaP", groups);
			g.Dispatch("ApplyDeltaP", groups);
		}
		grid(true);
		g.Dispatch("UpdateVelocity", groups);
		g.Dispatch("WriteBack", groups);
	}
	auto recovered = g.Read<Particle>(p);
	double recoveredX = 0, recoveredVx = 0;
	for (const auto& particle : recovered) {
		recoveredX += particle.position.x;
		recoveredVx += particle.velocity.x;
	}
	recoveredX /= count;
	recoveredVx /= count;
	printf("PLAYER recovery: core %.3f, fluid center %.3f, mean vx %.3f\n", coreX, recoveredX, recoveredVx);
	fflush(stdout);
	Require(std::abs(coreX - recoveredX) < 0.7f, "player fluid did not regroup after stopping");
	return result;
}

void WritePng(ID3D11Device* device, ID3D11DeviceContext* context, ID3D11Texture2D* source, const wchar_t* path) {
	D3D11_TEXTURE2D_DESC d;
	source->GetDesc(&d);
	d.BindFlags = 0;
	d.Usage = D3D11_USAGE_STAGING;
	d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
	ComPtr<ID3D11Texture2D> stage;
	Check(device->CreateTexture2D(&d, nullptr, &stage));
	context->CopyResource(stage.Get(), source);
	D3D11_MAPPED_SUBRESOURCE m{};
	Check(context->Map(stage.Get(), 0, D3D11_MAP_READ, 0, &m));
	ComPtr<IWICImagingFactory> factory;
	Check(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)));
	ComPtr<IWICStream> stream;
	Check(factory->CreateStream(&stream));
	Check(stream->InitializeFromFilename(path, GENERIC_WRITE));
	ComPtr<IWICBitmapEncoder> encoder;
	Check(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder));
	Check(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache));
	ComPtr<IWICBitmapFrameEncode> frame;
	Check(encoder->CreateNewFrame(&frame, nullptr));
	Check(frame->Initialize(nullptr));
	Check(frame->SetSize(d.Width, d.Height));
	WICPixelFormatGUID format = GUID_WICPixelFormat32bppRGBA;
	Check(frame->SetPixelFormat(&format));
	// WIC may negotiate BGRA for PNG even when RGBA was requested.
	if (format == GUID_WICPixelFormat32bppBGRA && d.Format == DXGI_FORMAT_R8G8B8A8_UNORM) {
		std::vector<BYTE> converted(d.Width * d.Height * 4);
		for (UINT y = 0; y < d.Height; ++y)
			for (UINT x = 0; x < d.Width; ++x) {
				auto src = static_cast<const BYTE*>(m.pData) + y * m.RowPitch + x * 4;
				auto dst = converted.data() + (y * d.Width + x) * 4;
				dst[0] = src[2];
				dst[1] = src[1];
				dst[2] = src[0];
				dst[3] = src[3];
			}
		Check(frame->WritePixels(d.Height, d.Width * 4, static_cast<UINT>(converted.size()), converted.data()));
	} else
		Check(frame->WritePixels(d.Height, m.RowPitch, m.RowPitch * d.Height, (BYTE*)m.pData));
	Check(frame->Commit());
	Check(encoder->Commit());
	context->Unmap(stage.Get(), 0);
}

void TestVolume(
    Gpu& g, int waterLayers, float waterOffset, bool draw, float spacing, bool expandedSlime,
    const std::vector<Particle>* player, float voxelSize) {
	const UINT size = 48;
	std::vector<Particle> p;
	int extent = static_cast<int>(2.0f / spacing);
	for (int z = -extent; z <= extent; ++z)
		for (int x = -extent; x <= extent; ++x)
			for (int y = 0; y < waterLayers; ++y) {
				auto particle = MakeParticle(x * spacing, .25f + y * .2f + waterOffset, z * spacing, 1);
				if (spacing >= .4f)
					particle.density = 24.4794f;
				p.push_back(particle);
			}
	float slimeStep = expandedSlime ? .25f : .15f;
	for (int z = -5; z <= 5 && !player; ++z)
		for (int y = -5; y <= 5; ++y)
			for (int x = -5; x <= 5; ++x)
				if (x * x + y * y + z * z < 26) {
					auto particle = MakeParticle(x * slimeStep, 1.5f + y * slimeStep, z * slimeStep, 0);
					if (expandedSlime)
						particle.density = 64.0f;
					p.push_back(particle);
				}
	if (player)
		p.insert(p.end(), player->begin(), player->end());
	p.push_back(MakeParticle(4, 1, 0, 1));
	std::sort(
	    p.begin(), p.end(), [](const Particle& a, const Particle& b) { return Hash(a.position) < Hash(b.position); });
	std::vector<UINT> counts(65536), offsets(65536), indices(p.size());
	UINT sparseIndex = 0;
	for (UINT i = 0; i < p.size(); ++i) {
		++counts[Hash(p[i].position)];
		indices[i] = i;
		if (p[i].type == 1 && p[i].position.x > 3)
			sparseIndex = i;
	}
	for (UINT i = 1; i < 65536; ++i)
		offsets[i] = offsets[i - 1] + counts[i - 1];
	auto particles = g.MakeBuffer((UINT)p.size(), 64, p.data()),
	     original = g.MakeBuffer((UINT)p.size(), 4, indices.data()), gridCount = g.MakeBuffer(65536, 4, counts.data()),
	     gridOffset = g.MakeBuffer(65536, 4, offsets.data());
	auto accum = g.MakeBuffer(size * size * size, 16), momentum = g.MakeBuffer(size * size * size, 16),
	     shapes = g.MakeBuffer((UINT)p.size(), 64);
	Texture textures[] = {g.MakeTexture(size), g.MakeTexture(size), g.MakeTexture(size),
	                      g.MakeTexture(size), g.MakeTexture(size), g.MakeTexture(size / 4)};
	const char* entries[] = {"ClearVolume",   "BuildShapes",     "SplatDensity",  "ResolveDensity",
	                         "SmoothDensity", "TemporalDensity", "BuildOccupancy"};
	for (auto entry : entries)
		g.Kernel(entry);
	VolumeCB cb{
	    {-6, -2, -6},
	    voxelSize,
	    {size, size, size},
	    (UINT)p.size(),
	    {-6, -2, -6},
	    0,
	    1.0f / 60,
	    .25f,
	    0,
	    0,
	    {{.05f, .8f, .05f, 1}, {1, .9f, .1f, 1}, {.1f, .65f, 1, 1}}};
	auto constants = g.Constant(sizeof(cb));
	auto bind = [&](UINT input, UINT output) {
		g.Unbind();
		g.context->UpdateSubresource(constants.Get(), 0, nullptr, &cb, 0, 0);
		auto c = constants.Get();
		g.context->CSSetConstantBuffers(1, 1, &c);
		ID3D11ShaderResourceView* s[] = {particles.srv.Get(),  original.srv.Get(),        gridCount.srv.Get(),
		                                 gridOffset.srv.Get(), textures[input].srv.Get(), textures[2].srv.Get(),
		                                 textures[4].srv.Get()};
		// Resolve writes velocity; binding it as SRV at the same time is invalid.
		if (output == 0 && input == 1)
			s[6] = nullptr;
		g.context->CSSetShaderResources(0, 7, s);
		ID3D11UnorderedAccessView* u[] = {
		    accum.uav.Get(), momentum.uav.Get(), shapes.uav.Get(), textures[output].uav.Get(), nullptr};
		g.context->CSSetUnorderedAccessViews(0, 5, u, nullptr);
	};
	bind(1, 0);
	g.Dispatch("ClearVolume", size / 4, size / 4, size / 4);
	g.Dispatch("BuildShapes", (cb.count + 63) / 64);
	g.Dispatch("SplatDensity", (cb.count + 63) / 64);
	auto shapeData = g.Read<Shape>(shapes);
	Require(
	    shapeData[sparseIndex].info.x == 0 && shapeData[sparseIndex].info.z > .04f &&
	        shapeData[sparseIndex].info.z < .05f,
	    "isolated water did not become a small spray");
	for (UINT i = 0; i < p.size(); ++i)
		if (p[i].type == 1 && p[i].position.y <= .4f)
			Require(shapeData[i].info.x > 0 && shapeData[i].info.z == 0, "contact film was classified as spray");
	auto resolve = [&]() {
		bind(1, 0);
		auto velocity = textures[4].uav.Get();
		g.context->CSSetUnorderedAccessViews(4, 1, &velocity, nullptr);
		g.Dispatch("ResolveDensity", size / 4, size / 4, size / 4);
	};
	resolve();
	auto raw = g.Read(textures[0]);
	double rawSum = 0;
	for (auto v : raw)
		rawSum += v.x + v.z;
	for (UINT axis = 0; axis < 3; ++axis) {
		cb.axis = (float)axis;
		bind(axis % 2, 1 - axis % 2);
		g.Dispatch("SmoothDensity", size / 4, size / 4, size / 4);
	}
	bind(1, 3);
	g.Dispatch("TemporalDensity", size / 4, size / 4, size / 4);
	auto density = g.Read(textures[3]);
	double smoothSum = 0;
	float maxGreen = 0, maxWater = 0;
	for (auto v : density) {
		Require(std::isfinite(v.x) && v.x >= 0 && v.z >= 0, "invalid density");
		Require(v.y == 0, "material phases contaminated");
		smoothSum += v.x + v.z;
		maxGreen = std::max(maxGreen, v.x);
		maxWater = std::max(maxWater, v.z);
	}
	Require(maxGreen > cb.iso && maxWater > cb.iso, "a bulk phase disappeared");
	if (expandedSlime) {
		float outerDensity = 0;
		for (UINT z = 23; z <= 24; ++z)
			for (UINT y = 13; y <= 14; ++y)
				outerDensity = std::max(outerDensity, density[(z * size + y) * size + 27].x);
		Require(outerDensity > cb.iso, "expanded player lost its outer body");
	}
	float minimumColumnPeak = 1000;
	const UINT columnBegin = static_cast<UINT>(std::ceil((6.0f - .45f) / voxelSize));
	const UINT columnEnd = static_cast<UINT>(std::floor((6.0f + .45f) / voxelSize)) + 1;
	for (UINT z = columnBegin; z < columnEnd; ++z)
		for (UINT x = columnBegin; x < columnEnd; ++x) {
			float peak = 0;
			for (UINT y = 0; y < size; ++y)
				peak = std::max(peak, density[(z * size + y) * size + x].z);
			minimumColumnPeak = std::min(minimumColumnPeak, peak);
		}
	Require(minimumColumnPeak > cb.iso * 1.15f, "thin sheet has holes or insufficient isosurface margin");
	Require(std::abs(rawSum - smoothSum) < rawSum * .005, "spatial filter changed total density mass");
	bind(3, 5);
	g.Dispatch("BuildOccupancy", size / 16, size / 16, size / 16);
	auto occupancy = g.Read(textures[5]);
	for (UINT z = 0; z < size; ++z)
		for (UINT y = 0; y < size; ++y)
			for (UINT x = 0; x < size; ++x) {
				auto v = density[(z * size + y) * size + x];
				auto o = occupancy[((z / 4) * (size / 4) + y / 4) * (size / 4) + x / 4];
				Require(o.x >= v.x && o.z >= v.z, "empty-space acceleration is not conservative");
			}
	printf(
	    "PASS volume (%d layers, spacing %.2f, cell %.2f, y offset %.4f, expanded slime %d): water peak %.3f, slime peak %.3f; filter mass error %.5f%%; separate spray; conservative occupancy\n",
	    waterLayers, spacing, voxelSize, waterOffset, expandedSlime, maxWater, maxGreen,
	    100 * std::abs(rawSum - smoothSum) / rawSum);
	printf("  minimum interior column peak %.3f (iso %.2f)\n", minimumColumnPeak, cb.iso);

	// Offscreen render using the production perspective raymarch shader.
	if (draw) {
		const UINT w = 480, h = 320;
		D3D11_TEXTURE2D_DESC td{};
		td.Width = w;
		td.Height = h;
		td.MipLevels = td.ArraySize = 1;
		td.SampleDesc.Count = 1;
		td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
		ComPtr<ID3D11Texture2D> color, background, depth, surface;
		Check(g.device->CreateTexture2D(&td, nullptr, &color));
		std::vector<UINT> checker(w * h);
		for (UINT y = 0; y < h; ++y)
			for (UINT x = 0; x < w; ++x)
				checker[y * w + x] = ((x / 24 + y / 24) % 2) ? 0xffb0a080 : 0xff806040;
		D3D11_SUBRESOURCE_DATA data{checker.data(), w * 4, w * h * 4};
		Check(g.device->CreateTexture2D(&td, &data, &background));
		td.Format = DXGI_FORMAT_R32_FLOAT;
		std::vector<float> depths(w * h, 1);
		data = {depths.data(), w * 4, w * h * 4};
		Check(g.device->CreateTexture2D(&td, &data, &depth));
		Check(g.device->CreateTexture2D(&td, nullptr, &surface));
		ComPtr<ID3D11RenderTargetView> colorRtv, depthRtv;
		Check(g.device->CreateRenderTargetView(color.Get(), nullptr, &colorRtv));
		Check(g.device->CreateRenderTargetView(surface.Get(), nullptr, &depthRtv));
		ComPtr<ID3D11ShaderResourceView> bgSrv, depthSrv;
		Check(g.device->CreateShaderResourceView(background.Get(), nullptr, &bgSrv));
		Check(g.device->CreateShaderResourceView(depth.Get(), nullptr, &depthSrv));
		auto vsCode = g.Compile(L"Resources/Shaders/FluidCompositeVS.hlsl", "main", "vs_5_0"),
		     psCode = g.Compile(L"Resources/Shaders/FluidRaymarch.hlsl", "RaymarchPS", "ps_5_0");
		ComPtr<ID3D11VertexShader> vs;
		ComPtr<ID3D11PixelShader> ps;
		Check(g.device->CreateVertexShader(vsCode->GetBufferPointer(), vsCode->GetBufferSize(), nullptr, &vs));
		Check(g.device->CreatePixelShader(psCode->GetBufferPointer(), psCode->GetBufferSize(), nullptr, &ps));
		// テストで描くカメラの定数 (行列・位置・時間)
		struct Camera {
			XMFLOAT4X4 view, proj, vp;
			XMFLOAT3 pos;
			float time;
		} camera{};
		camera.pos = {4, 3, -6};
		auto view = XMMatrixLookAtLH(XMLoadFloat3(&camera.pos), XMVectorSet(0, .5f, 0, 1), XMVectorSet(0, 1, 0, 0));
		auto proj = XMMatrixPerspectiveFovLH(XM_PIDIV4, (float)w / h, .1f, 100);
		XMStoreFloat4x4(&camera.view, view);
		XMStoreFloat4x4(&camera.proj, proj);
		XMStoreFloat4x4(&camera.vp, view * proj);
		auto cameraCb = g.Constant(sizeof(camera));
		g.context->UpdateSubresource(cameraCb.Get(), 0, nullptr, &camera, 0, 0);
		D3D11_RASTERIZER_DESC rd{};
		rd.FillMode = D3D11_FILL_SOLID;
		rd.CullMode = D3D11_CULL_NONE;
		rd.DepthClipEnable = TRUE;
		ComPtr<ID3D11RasterizerState> rs;
		Check(g.device->CreateRasterizerState(&rd, &rs));
		D3D11_DEPTH_STENCIL_DESC dd{};
		dd.DepthEnable = FALSE;
		ComPtr<ID3D11DepthStencilState> ds;
		Check(g.device->CreateDepthStencilState(&dd, &ds));
		auto render = [&](float mode, const wchar_t* name) {
			g.Unbind();
			cb.debug = mode;
			g.context->UpdateSubresource(constants.Get(), 0, nullptr, &cb, 0, 0);
			ID3D11Buffer* c[] = {cameraCb.Get(), constants.Get()};
			g.context->VSSetConstantBuffers(0, 2, c);
			g.context->PSSetConstantBuffers(0, 2, c);
			ID3D11ShaderResourceView* s[] = {
			    textures[3].srv.Get(), bgSrv.Get(), depthSrv.Get(), nullptr, nullptr, nullptr, nullptr,
			    textures[5].srv.Get()};
			g.context->PSSetShaderResources(0, 8, s);
			ID3D11RenderTargetView* targets[] = {colorRtv.Get(), depthRtv.Get()};
			g.context->OMSetRenderTargets(2, targets, nullptr);
			g.context->OMSetDepthStencilState(ds.Get(), 0);
			g.context->RSSetState(rs.Get());
			D3D11_VIEWPORT vp{0, 0, (float)w, (float)h, 0, 1};
			g.context->RSSetViewports(1, &vp);
			g.context->VSSetShader(vs.Get(), nullptr, 0);
			g.context->PSSetShader(ps.Get(), nullptr, 0);
			g.context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
			g.context->Draw(3, 0);
			g.Unbind();
			WritePng(g.device.Get(), g.context.Get(), color.Get(), name);
		};
		render(0, L"tests/out/fluid-material.png");
		render(2, L"tests/out/fluid-normals.png");
		render(3, L"tests/out/fluid-thickness.png");
		auto visiblePixels = [&]() {
			D3D11_TEXTURE2D_DESC desc;
			surface->GetDesc(&desc);
			desc.BindFlags = 0;
			desc.Usage = D3D11_USAGE_STAGING;
			desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
			ComPtr<ID3D11Texture2D> stage;
			Check(g.device->CreateTexture2D(&desc, nullptr, &stage));
			g.context->CopyResource(stage.Get(), surface.Get());
			D3D11_MAPPED_SUBRESOURCE mapped{};
			Check(g.context->Map(stage.Get(), 0, D3D11_MAP_READ, 0, &mapped));
			UINT visible = 0;
			for (UINT y = 0; y < h; ++y)
				for (UINT x = 0; x < w; ++x) {
					float z = ((float*)((char*)mapped.pData + y * mapped.RowPitch))[x];
					Require(std::isfinite(z) && z >= 0, "invalid reconstructed view depth");
					if (z > 0)
						++visible;
				}
			g.context->Unmap(stage.Get(), 0);
			return visible;
		};
		Require(visiblePixels() > 1000, "raymarch did not render fluid surfaces");
		// Put an opaque plane on the near clip plane. No liquid may leak through.
		std::fill(depths.begin(), depths.end(), 0.0f);
		g.context->UpdateSubresource(depth.Get(), 0, nullptr, depths.data(), w * 4, w * h * 4);
		render(0, L"tests/out/fluid-occluded.png");
		Require(visiblePixels() == 0, "fluid ignored opaque scene depth");
		puts("PASS raymarch: finite surface depths, visible bulk, opaque foreground occlusion");
		// Move the near grid away: live bulk must still render via the distant LOD.
		cb.origin = {50, -2, 50};
		g.context->UpdateSubresource(constants.Get(), 0, nullptr, &cb, 0, 0);
		auto farVsCode = g.Compile(L"Resources/Shaders/FluidRaymarch.hlsl", "SprayVS", "vs_5_0");
		auto farPsCode = g.Compile(L"Resources/Shaders/FluidRaymarch.hlsl", "SprayPS", "ps_5_0");
		ComPtr<ID3D11VertexShader> farVs;
		ComPtr<ID3D11PixelShader> farPs;
		Check(g.device->CreateVertexShader(farVsCode->GetBufferPointer(), farVsCode->GetBufferSize(), nullptr, &farVs));
		Check(g.device->CreatePixelShader(farPsCode->GetBufferPointer(), farPsCode->GetBufferSize(), nullptr, &farPs));
		auto farDraw = [&](float opaqueDepth) {
			g.Unbind();
			std::fill(depths.begin(), depths.end(), opaqueDepth);
			g.context->UpdateSubresource(depth.Get(), 0, nullptr, depths.data(), w * 4, w * h * 4);
			float clear[4] = {};
			g.context->ClearRenderTargetView(colorRtv.Get(), clear);
			auto target = colorRtv.Get();
			g.context->OMSetRenderTargets(1, &target, nullptr);
			ID3D11ShaderResourceView* inputs[] = {nullptr,          bgSrv.Get(),         depthSrv.Get(), nullptr,
			                                      shapes.srv.Get(), particles.srv.Get(), nullptr};
			g.context->VSSetShaderResources(0, 7, inputs);
			g.context->PSSetShaderResources(0, 7, inputs);
			g.context->VSSetShader(farVs.Get(), nullptr, 0);
			g.context->PSSetShader(farPs.Get(), nullptr, 0);
			g.context->DrawInstanced(6, cb.count, 0, 0);
			g.Unbind();
			D3D11_TEXTURE2D_DESC desc;
			color->GetDesc(&desc);
			desc.BindFlags = 0;
			desc.Usage = D3D11_USAGE_STAGING;
			desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
			ComPtr<ID3D11Texture2D> stage;
			Check(g.device->CreateTexture2D(&desc, nullptr, &stage));
			g.context->CopyResource(stage.Get(), color.Get());
			D3D11_MAPPED_SUBRESOURCE mapped{};
			Check(g.context->Map(stage.Get(), 0, D3D11_MAP_READ, 0, &mapped));
			UINT pixels = 0;
			for (UINT y = 0; y < h; ++y)
				for (UINT x = 0; x < w; ++x)
					if (((BYTE*)mapped.pData)[y * mapped.RowPitch + x * 4 + 3])
						++pixels;
			g.context->Unmap(stage.Get(), 0);
			return pixels;
		};
		Require(farDraw(1) > 1000, "bulk disappeared outside the near volume");
		WritePng(g.device.Get(), g.context.Get(), color.Get(), L"tests/out/fluid-distant.png");
		Require(farDraw(0) == 0, "distant bulk ignored opaque foreground");
		cb.origin = {-6, -2, -6};
		puts("PASS distant LOD: live bulk outside near grid, opaque foreground occlusion");
	}
	// A current zero field must not resurrect yesterday's fluid.
	g.context->CopyResource(textures[2].resource.Get(), textures[3].resource.Get());
	bind(1, 0);
	g.Dispatch("ClearVolume", size / 4, size / 4, size / 4);
	resolve();
	cb.history = 1;
	bind(0, 3);
	g.Dispatch("TemporalDensity", size / 4, size / 4, size / 4);
	auto vanished = g.Read(textures[3]);
	for (auto v : vanished)
		Require(v.x == 0 && v.y == 0 && v.z == 0, "temporal ghost after clear");
	printf("PASS temporal: zero-support rejection\n");
}
