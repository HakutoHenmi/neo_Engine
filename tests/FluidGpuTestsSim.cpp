// FluidGpuTestsSim.cpp
// GPU 流体のテスト: 粒子の動き・液体に戻る量・向きの対称・時の液体。
#define NOMINMAX
#include "FluidGpuTestsShared.h"

void TestPbf(Gpu& g) {
	const char* entries[] = {
	    "ClearOriginalIndices",  "ClearGridCount", "CountParticles", "PrefixSum",    "SortParticles",
	    "SortParticlesVelocity", "CalcDensity",    "CalcForce",      "SavePrevious", "CalcDeltaP",
	    "ApplyDeltaP",           "UpdateVelocity", "WriteBack"};
	for (auto e : entries)
		g.Kernel(e, true);
	std::vector<Particle> particles;
	for (int z = 0; z < 5; ++z)
		for (int y = 0; y < 5; ++y)
			for (int x = 0; x < 5; ++x)
				particles.push_back(MakeParticle(x * .12f, 2 + y * .12f, z * .12f, 1));
	particles.push_back(MakeParticle(4, 2, 0, 1));
	UINT count = (UINT)particles.size(), groups = (count + 63) / 64;
	auto p = g.MakeBuffer(count, 64, particles.data()), counts = g.MakeBuffer(65536, 4),
	     offsets = g.MakeBuffer(65536, 4), sorted = g.MakeBuffer(count, 64), indices = g.MakeBuffer(count, 4),
	     previous = g.MakeBuffer(count, 16), scratch = g.MakeBuffer(count, 64);
	XMFLOAT4 dummy[2]{};
	auto aabb = g.MakeBuffer(1, 32, dummy);
	std::array<UINT, 48> cb{};
	float dt = 1.0f / 300;
	memcpy(&cb[0], &dt, 4);
	cb[3] = count;
	cb[20] = count;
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
	g.Dispatch("SavePrevious", groups);
	grid();
	g.Dispatch("CalcDensity", groups);
	auto initial = g.Read<Particle>(sorted);
	double before = 0;
	bool isolated = false;
	for (auto& v : initial) {
		before += std::max(0.0f, v.density / 125 - 1);
		if (v.position.x > 3) {
			isolated = true;
			Require(
			    std::abs(v.density - 24.4794f) < .01f && v.pressure == 0,
			    "isolated particle is incorrectly pressurized");
		}
	}
	Require(isolated, "isolated particle lost");
	for (int i = 0; i < 3; ++i) {
		bind();
		grid();
		g.Dispatch("CalcDensity", groups);
		g.Dispatch("CalcDeltaP", groups);
		g.Dispatch("ApplyDeltaP", groups);
	}
	bind();
	grid(true);
	g.Dispatch("CalcDensity", groups);
	auto after = g.Read<Particle>(sorted);
	double error = 0;
	for (auto& v : after) {
		Require(std::isfinite(v.position.x) && v.position.y >= .2f, "non-finite or penetrating PBF particle");
		error += std::max(0.0f, v.density / 125 - 1);
	}
	Require(error < before * .6, "PBF density constraints did not converge");
	bind();
	g.Dispatch("UpdateVelocity", groups);
	g.Dispatch("WriteBack", groups);
	auto result = g.Read<Particle>(p);
	for (auto& v : result)
		Require(
		    std::isfinite(v.velocity.x) && XMVectorGetX(XMVector3Length(XMLoadFloat3(&v.velocity))) <= 30.01f,
		    "velocity violated CFL bound");
	printf(
	    "PASS PBF: mean compression %.4f -> %.4f; self density 24.4794; bounded finite velocity\n", before / count,
	    error / count);
	// One prediction step touching both the global floor and an AABB top.
	for (UINT i = 0; i < count; ++i)
		particles[i] = MakeParticle(i * 4.0f, .1f, 0, 1);
	particles[1].pad.x = 4.999f;
	g.Unbind();
	g.context->UpdateSubresource(p.resource.Get(), 0, nullptr, particles.data(), 0, 0);
	cb[32] = 1;
	g.context->UpdateSubresource(constants.Get(), 0, nullptr, cb.data(), 0, 0);
	bind();
	grid();
	g.Dispatch("CalcDensity", groups);
	g.Dispatch("CalcForce", groups);
	g.Dispatch("WriteBack", groups);
	auto contact = g.Read<Particle>(p);
	Require(
	    std::abs(contact[0].pad.x - dt) < 1e-5f && contact[0].pad.z > 0,
	    "contact age advanced twice or support metadata missing");
	Require(contact[1].position.y < -500 && contact[1].color.w == 0, "expired water survived its lifetime");
	puts("PASS contact: one age increment for floor + AABB, support metadata, five-second expiry");
	for (auto& particle : particles)
		particle = Particle{};
	particles[0] = MakeParticle(0, 2, 0, 0);
	particles[0].pad = {0, 1, 0};
	particles[1] = MakeParticle(.5f, .5f, 0, 0);
	particles[1].pad = {.5f, -.5f, 0};
	auto setFloat = [&](UINT index, float value) { memcpy(&cb[index], &value, 4); };
	cb[32] = 0;
	setFloat(17, 1);
	setFloat(19, 80);
	setFloat(24, 1);
	setFloat(25, 1);
	setFloat(26, 1);
	setFloat(30, 1);
	g.Unbind();
	g.context->UpdateSubresource(p.resource.Get(), 0, nullptr, particles.data(), 0, 0);
	g.context->UpdateSubresource(constants.Get(), 0, nullptr, cb.data(), 0, 0);
	bind();
	grid();
	g.Dispatch("CalcDensity", groups);
	g.Dispatch("CalcForce", groups);
	g.Dispatch("WriteBack", groups);
	auto dome = g.Read<Particle>(p);
	Require(
	    dome[0].velocity.y >= 0 && std::abs(dome[0].velocity.x) < 1e-4f,
	    "player crown is pushed sideways or collapses");
	puts("PASS crown response: upper particle is supported without lateral drift");
	auto predict = [&]() {
		g.Unbind();
		g.context->UpdateSubresource(p.resource.Get(), 0, nullptr, particles.data(), 0, 0);
		g.context->UpdateSubresource(constants.Get(), 0, nullptr, cb.data(), 0, 0);
		bind();
		grid();
		g.Dispatch("CalcDensity", groups);
		g.Dispatch("CalcForce", groups);
		g.Dispatch("WriteBack", groups);
		return g.Read<Particle>(p);
	};
	setFloat(30, -1);
	auto reversed = predict();
	for (UINT i = 0; i < 2; ++i) {
		Require(
		    std::abs(reversed[i].position.x - dome[i].position.x) < 1e-6f &&
		        std::abs(reversed[i].position.y - dome[i].position.y) < 1e-6f &&
		        std::abs(reversed[i].position.z - dome[i].position.z) < 1e-6f,
		    "heading reversal moved player rest identities");
	}
	// The same airborne body in a uniformly translating frame must have
	// identical deformation acceleration (including vertical jumps).
	setFloat(17, 5);
	for (UINT i = 0; i < 2; ++i)
		particles[i].position.y += 4;
	auto still = predict();
	setFloat(21, 4);
	setFloat(22, 6);
	for (UINT i = 0; i < 2; ++i)
		particles[i].velocity = {4, 6, 0};
	auto moving = predict();
	for (UINT i = 0; i < 2; ++i) {
		Require(
		    std::abs(moving[i].velocity.x - still[i].velocity.x - 4) < 1e-4f &&
		        std::abs(moving[i].velocity.y - still[i].velocity.y - 6) < 1e-4f,
		    "moving controller is damped against world velocity");
	}
	puts("PASS player motion: heading reversal invariance and translating/jumping frame damping");
}

void TestLiquefyRetention(Gpu& g) {
	for (const char* entry :
	     {"ClearOriginalIndices", "ClearGridCount", "CountParticles", "PrefixSum", "SortParticles", "CalcDensity",
	      "CalcForce", "WriteBack"})
		g.Kernel(entry, true);
	// The real action locks the core and begins with up to 14 m/s of momentum.
	Particle initial = MakeParticle(.5f, .25f, 0, 0);
	initial.velocity = {0, 0, 14};
	auto p = g.MakeBuffer(1, 64, &initial), counts = g.MakeBuffer(65536, 4), offsets = g.MakeBuffer(65536, 4);
	auto sorted = g.MakeBuffer(1, 64), indices = g.MakeBuffer(1, 4), previous = g.MakeBuffer(1, 16),
	     scratch = g.MakeBuffer(1, 64);
	XMFLOAT4 dummy[2]{};
	auto aabb = g.MakeBuffer(1, 32, dummy);
	std::array<UINT, 48> cb{};
	auto setFloat = [&](UINT index, float value) { memcpy(&cb[index], &value, 4); };
	const float dt = 1.0f / 120.0f;
	setFloat(0, dt);
	cb[3] = 1;
	cb[20] = 1;
	setFloat(17, .5f);
	setFloat(19, 1);
	setFloat(24, 4);
	setFloat(25, .1f);
	setFloat(26, 4);
	setFloat(30, 1);
	setFloat(31, 1);
	auto constants = g.Constant(192);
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
	g.context->UpdateSubresource(constants.Get(), 0, nullptr, cb.data(), 0, 0);
	bind();
	g.Dispatch("ClearOriginalIndices", 1);
	g.Dispatch("ClearGridCount", 1024);
	g.Dispatch("CountParticles", 1);
	g.Dispatch("PrefixSum", 1);
	g.Dispatch("SortParticles", 1);
	// One particle has no neighbours, so its grid does not affect subsequent
	// force steps. This isolates the liquefy controller from density tuning.
	for (UINT step = 0; step < 180; ++step) {
		setFloat(27, 14.0f * std::exp(-8.0f * step * dt));
		g.Unbind();
		g.context->UpdateSubresource(constants.Get(), 0, nullptr, cb.data(), 0, 0);
		bind();
		g.Dispatch("CalcDensity", 1);
		g.Dispatch("CalcForce", 1);
		g.Dispatch("WriteBack", 1);
	}
	auto puddle = g.Read<Particle>(p);
	float drift = std::hypot(puddle[0].position.x, puddle[0].position.z);
	float speed = std::hypot(puddle[0].velocity.x, puddle[0].velocity.z);
	Require(drift < 3.25f && speed < .5f, "liquefied player slid away from its anchored core");
	printf("PASS liquefy retention: drift %.3f, planar speed %.3f after 1.5 s\n", drift, speed);
}

void TestReversalSymmetry(Gpu& g) {
	for (const char* entry :
	     {"ClearOriginalIndices", "ClearGridCount", "CountParticles", "PrefixSum", "SortParticles", "CalcDensity",
	      "CalcForce", "WriteBack"})
		g.Kernel(entry, true);
	Particle initial[2] = {MakeParticle(-1.5f, 1.0f, 0, 0), MakeParticle(1.5f, 1.0f, 0, 0)};
	initial[0].velocity = {15, 0, 0};
	initial[1].velocity = initial[0].velocity;
	auto p = g.MakeBuffer(2, 64, initial), counts = g.MakeBuffer(65536, 4), offsets = g.MakeBuffer(65536, 4);
	auto sorted = g.MakeBuffer(2, 64), indices = g.MakeBuffer(2, 4), previous = g.MakeBuffer(2, 16),
	     scratch = g.MakeBuffer(2, 64);
	XMFLOAT4 dummy[2]{};
	auto aabb = g.MakeBuffer(1, 32, dummy);
	std::array<UINT, 48> cb{};
	auto setFloat = [&](UINT index, float value) { memcpy(&cb[index], &value, 4); };
	setFloat(0, 1.0f / 120.0f);
	cb[3] = 2;
	cb[20] = 2;
	setFloat(17, 1.0f);
	setFloat(19, 32.0f);
	setFloat(24, 1.2f);
	setFloat(25, .9f);
	setFloat(26, 1.2f);
	auto constants = g.Constant(192);
	auto step = [&](float coreVelocity) {
		setFloat(21, coreVelocity);
		g.Unbind();
		g.context->UpdateSubresource(p.resource.Get(), 0, nullptr, initial, 0, 0);
		g.context->UpdateSubresource(constants.Get(), 0, nullptr, cb.data(), 0, 0);
		auto c = constants.Get();
		g.context->CSSetConstantBuffers(0, 1, &c);
		ID3D11UnorderedAccessView* u[] = {p.uav.Get(),       counts.uav.Get(),   offsets.uav.Get(), sorted.uav.Get(),
		                                  indices.uav.Get(), previous.uav.Get(), scratch.uav.Get()};
		g.context->CSSetUnorderedAccessViews(0, 7, u, nullptr);
		auto a = aabb.srv.Get();
		g.context->CSSetShaderResources(0, 1, &a);
		g.Dispatch("ClearOriginalIndices", 1);
		g.Dispatch("ClearGridCount", 1024);
		g.Dispatch("CountParticles", 1);
		g.Dispatch("PrefixSum", 1);
		g.Dispatch("SortParticles", 1);
		g.Dispatch("CalcDensity", 1);
		g.Dispatch("CalcForce", 1);
		g.Dispatch("WriteBack", 1);
		return g.Read<Particle>(p);
	};
	auto still = step(0), reversed = step(-15);
	float left = reversed[0].velocity.x - still[0].velocity.x;
	float right = reversed[1].velocity.x - still[1].velocity.x;
	Require(std::abs(left - right) < .001f, "direction reversal applies different follow on opposite sides");
	printf("PASS reversal symmetry: left %.4f, right %.4f velocity response\n", left, right);
}

void TestChronoLiquid(Gpu& g) {
	for (const char* entry :
	     {"ClearOriginalIndices", "ClearGridCount", "CountParticles", "PrefixSum", "SortParticles",
	      "SortParticlesVelocity", "CalcDensity", "CalcForce", "SavePrevious", "WriteBack", "CalcDeltaP", "ApplyDeltaP",
	      "UpdateVelocity"})
		g.Kernel(entry, true);
	constexpr UINT count = 6600, groups = (count + 63) / 64;
	std::vector<Particle> initial;
	for (UINT i = 0; i < count; ++i) {
		float polar = 1 - 2 * (i + .5f) / count, angle = i * 2.39996323f, ring = std::sqrt(1 - polar * polar);
		float radius = 2.8f * std::cbrt(std::fmod((i + .5f) * .754877666f, 1.f));
		auto v = MakeParticle(ring * std::cos(angle) * radius, 20 + polar * radius, ring * std::sin(angle) * radius, 0);
		v.velocity = {-2, 1, 3};
		initial.push_back(v);
	}
	auto p = g.MakeBuffer(count, 64, initial.data()), counts = g.MakeBuffer(65536, 4), offsets = g.MakeBuffer(65536, 4);
	auto sorted = g.MakeBuffer(count, 64), indices = g.MakeBuffer(count, 4), previous = g.MakeBuffer(count, 16),
	     scratch = g.MakeBuffer(count, 64);
	XMFLOAT4 dummy[2]{};
	auto aabb = g.MakeBuffer(1, 32, dummy);
	std::array<UINT, 48> cb{};
	auto f = [&](UINT index, float value) { memcpy(&cb[index], &value, 4); };
	cb[3] = count;
	cb[20] = count;
	f(0, 1.f / 120);
	f(17, 20);
	f(19, 32);
	f(24, 1);
	f(25, 1);
	f(26, 1);
	f(27, 100);
	f(21, 15);
	f(30, 1);
	auto constants = g.Constant(192);
	auto bind = [&]() {
		g.Unbind();
		g.context->UpdateSubresource(constants.Get(), 0, nullptr, cb.data(), 0, 0);
		auto c = constants.Get();
		g.context->CSSetConstantBuffers(0, 1, &c);
		ID3D11UnorderedAccessView* u[] = {p.uav.Get(),       counts.uav.Get(),   offsets.uav.Get(), sorted.uav.Get(),
		                                  indices.uav.Get(), previous.uav.Get(), scratch.uav.Get()};
		g.context->CSSetUnorderedAccessViews(0, 7, u, nullptr);
		auto a = aabb.srv.Get();
		g.context->CSSetShaderResources(0, 1, &a);
	};
	auto reset = [&]() {
		g.Unbind();
		g.context->UpdateSubresource(p.resource.Get(), 0, nullptr, initial.data(), 0, 0);
	};
	auto grid = [&](bool velocity = false) {
		g.Dispatch("ClearOriginalIndices", groups);
		g.Dispatch("ClearGridCount", 1024);
		g.Dispatch("CountParticles", groups);
		g.Dispatch("PrefixSum", 1);
		g.Dispatch(velocity ? "SortParticlesVelocity" : "SortParticles", groups);
	};
	auto solve = [&]() {
		bind();
		g.Dispatch("ClearOriginalIndices", groups);
		g.Dispatch("ClearGridCount", 1024);
		g.Dispatch("CountParticles", groups);
		g.Dispatch("PrefixSum", 1);
		g.Dispatch("SortParticles", groups);
		g.Dispatch("CalcDensity", groups);
		g.Dispatch("CalcForce", groups);
		g.Dispatch("WriteBack", groups);
	};
	// Both modes must retain the same dynamic response at baseline mass.
	solve();
	auto legacy = g.Read<Particle>(p);
	reset();
	f(31, 2);
	f(33, 1);
	f(34, count);
	f(35, count);
	bind();
	g.Dispatch("SavePrevious", groups);
	auto walking = g.Read<Particle>(p);
	for (UINT i = 0; i < count; ++i)
		Require(
		    std::abs(walking[i].position.x - initial[i].position.x) < 1e-6f,
		    "ordinary walking rigidly transports the liquid");
	solve();
	auto chrono = g.Read<Particle>(p);
	for (UINT i = 0; i < count; ++i) {
		auto a = XMLoadFloat3(&legacy[i].velocity), b = XMLoadFloat3(&chrono[i].velocity);
		Require(
		    XMVectorGetX(XMVector3Length(a - b)) < .0001f, "Chrono baseline response differs from the other scenes");
	}
	// Landing compression must push the crown down, with finite outward spread.
	reset();
	f(25, .7f);
	solve();
	auto compressed = g.Read<Particle>(p);
	float crownDelta = 0;
	unsigned crownCount = 0;
	for (UINT i = 0; i < count; ++i)
		if (initial[i].position.y > 21) {
			crownDelta += compressed[i].velocity.y - chrono[i].velocity.y;
			++crownCount;
			Require(std::isfinite(compressed[i].velocity.x), "landing deformation produced invalid velocity");
		}
	Require(crownCount > 0 && crownDelta / crownCount < -.02f, "landing force does not compress the crown");
	f(25, 1);
	// Use the production shader to stretch the body down and sideways, then retract.
	reset();
	f(21, 0);
	f(4, 12);
	f(5, 12);
	f(7, 1);
	bind();
	g.Dispatch("SavePrevious", groups);
	auto stretched = g.Read<Particle>(p);
	unsigned extended = 0, live = 0;
	for (UINT i = 0; i < count; ++i) {
		if (stretched[i].color.w > 0)
			++live;
		if (stretched[i].position.x > 8 && stretched[i].position.y < 16)
			++extended;
		if (i % 20 < 13)
			Require(
			    std::abs(stretched[i].position.x - initial[i].position.x) < .0001f,
			    "extension moves the whole body instead of part of its liquid");
	}
	Require(live == count && extended > 50, "body particles do not form a downward liquid extension");
	reset();
	// Production PBF loop, maximum body mass, rapid reversals, shortening and
	// repeated attacks. Finite values alone did not catch the exploding silhouette.
	float widest = 0;
	f(24, std::cbrt(1.85f));
	f(25, std::cbrt(1.85f));
	f(26, std::cbrt(1.85f));
	for (unsigned step = 0; step < 72; ++step) {
		float sign = (step / 12) % 2 ? 1.f : -1.f;
		float reach = step % 12 < 8 ? 22.f : 2.f;
		f(4, sign * reach);
		f(5, 20);
		f(7, 1);
		f(27, 185);
		bind();
		g.Dispatch("SavePrevious", groups);
		solve();
		for (int iteration = 0; iteration < 3; ++iteration) {
			bind();
			grid();
			g.Dispatch("CalcDensity", groups);
			g.Dispatch("CalcDeltaP", groups);
			g.Dispatch("ApplyDeltaP", groups);
		}
		bind();
		grid(true);
		g.Dispatch("UpdateVelocity", groups);
		g.Dispatch("WriteBack", groups);
		auto state = g.Read<Particle>(p);
		std::array<unsigned, 10> sections{};
		for (UINT i = 0; i < count; ++i) {
			const auto& v = state[i];
			Require(std::isfinite(v.position.x) && std::isfinite(v.velocity.y), "chain solver became non-finite");
			if (i % 20 < 13)
				continue;
			float along = sign * v.position.x;
			float radial = std::hypot(v.position.y - 20, v.position.z);
			if (reach > 10) {
				widest = std::max(widest, radial);
				Require(
				    radial < 1.6f && along > -.2f && along < reach + .2f,
				    "liquid arm bursts outside its narrow corridor");
				if (along >= 0 && along < reach)
					++sections[std::min(9, int(along / reach * 10))];
			}
		}
		if (reach > 10)
			for (auto occupants : sections)
				Require(occupants > 50, "liquid arm breaks into disconnected clumps");
	}
	auto simulated = g.Read<Particle>(p);
	for (auto& v : simulated)
		Require(
		    std::isfinite(v.position.x) && std::isfinite(v.position.y) && std::isfinite(v.velocity.z) && v.color.w > 0,
		    "liquid chain simulation loses or invalidates body particles");
	// Retract at the actual hand's exponential rate, then allow the released
	// particles to settle. Include the whole body in the explosion check.
	f(4, 22);
	for (unsigned step = 0; step < 180; ++step) {
		f(7, step < 70 ? std::exp(-25.f * step / 120.f) : 0.f);
		bind();
		g.Dispatch("SavePrevious", groups);
		solve();
		for (int iteration = 0; iteration < 3; ++iteration) {
			bind();
			grid();
			g.Dispatch("CalcDensity", groups);
			g.Dispatch("CalcDeltaP", groups);
			g.Dispatch("ApplyDeltaP", groups);
		}
		bind();
		grid(true);
		g.Dispatch("UpdateVelocity", groups);
		g.Dispatch("WriteBack", groups);
	}
	auto recovered = g.Read<Particle>(p);
	for (const auto& v : recovered)
		Require(
		    std::sqrt(
		        v.position.x * v.position.x + (v.position.y - 20) * (v.position.y - 20) + v.position.z * v.position.z) <
		        5.f,
		    "chain retraction scatters body particles");
	reset();
	f(7, 0);
	f(21, 85);
	bind();
	g.Dispatch("SavePrevious", groups);
	auto fast = g.Read<Particle>(p);
	Require(fast[0].position.x - initial[0].position.x > .5f, "fast pull leaves the body behind");
	printf(
	    "PASS Chrono liquid: legacy walk response, %u reused particles, %u at extended tip, 72 full PBF steps with reversals at mass 185, connected narrow arm (max radius %.3f), retraction, fast pull\n",
	    live, extended, widest);
}
