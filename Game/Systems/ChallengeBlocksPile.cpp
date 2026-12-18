// ChallengeBlocksPile.cpp
// こわした積み木の山 (結果の画面) の積み上げと描画。
#include "ChallengeBlocksShared.h"

namespace Game {

namespace {
// 景色の模様 (決まった乱数・値のノイズ・何段も重ねたノイズ)。長さは m
uint32_t PileHash(uint32_t v) {
	v ^= v >> 16;
	v *= 0x7feb352du;
	v ^= v >> 15;
	v *= 0x846ca68bu;
	return v ^ (v >> 16);
}
float PileRand(uint32_t& s) {
	s = PileHash(s + 0x9e3779b9u);
	return float(s >> 8) / 16777216.f;
}
float PileLattice(int64_t x, int64_t z, uint32_t seed) {
	return float(
	           PileHash(uint32_t(x) * 73856093u ^ uint32_t(z) * 19349663u ^ uint32_t(x >> 32) * 83492791u ^ seed) >>
	           8) /
	       16777216.f;
}
// (-1〜1)
float PileNoise(double x, double z, uint32_t seed) {
	const double fx = std::floor(x), fz = std::floor(z);
	const int64_t ix = int64_t(fx), iz = int64_t(fz);
	float tx = float(x - fx), tz = float(z - fz);
	tx = tx * tx * (3 - 2 * tx);
	tz = tz * tz * (3 - 2 * tz);
	const float a = PileLattice(ix, iz, seed), b = PileLattice(ix + 1, iz, seed), c = PileLattice(ix, iz + 1, seed),
	            d = PileLattice(ix + 1, iz + 1, seed);
	return (a + (b - a) * tx + (c - a) * tz + (a - b - c + d) * tx * tz) * 2 - 1;
}
// 波の長さ longest から shortest まで、半分ずつ (細かい段ほど弱い)
float PileFbm(double x, double z, double longest, double shortest, uint32_t seed) {
	float sum = 0, amp = 1;
	for (double wl = longest; wl >= shortest; wl *= .5) {
		sum += amp * PileNoise(x / wl, z / wl, seed);
		amp *= .55f;
		seed = PileHash(seed);
	}
	return sum;
}
float PileSmooth(float a, float b, float v) {
	const float t = std::clamp((v - a) / (b - a), 0.f, 1.f);
	return t * t * (3 - 2 * t);
}
Vec PileMix(Vec a, Vec b, float t) {
	return a + (b - a) * t;
}
// 地球の絵の範囲: 真ん中 (場の真ん中) から PileEarthNear (m) ~ 地球の 4 分の 1 周まで。縦は距離の対数、横は向き
constexpr int PileEarthW = 2048, PileEarthH = 2048;
constexpr double PileEarthRadius = 6371000;
double PileEarthFar() {
	return PileEarthRadius * 1.5707963;
}
// 地球の絵の 1 点の色 (r は真ん中からの距離 m、x・z は位置 m、t はこの点の絵の 1 マスの大きさ m)。
// どの大きさで見ても模様があるように、その大きさまでのノイズを重ねる: 大陸と海・森と草原と乾いた土地と山・畑のつぎはぎとあぜ・川・町
Vec PileEarthColor(double r, double x, double z, double t) {
	const double fine = std::max(3 * t, 1.);
	// 裏側: 真ん中から広げた位置のままだと、反対の極で模様が引き伸ばされるので、極から測った位置 (bx・bz) の模様へ赤道のあたりで混ぜながら移る
	const double back = std::max(PileEarthRadius * 3.1415927 - r, 0.), turn = back / std::max(r, 1.),
	             bx = x * turn + 3.1e7, bz = z * turn - 1.7e7;
	const float beyond = PileSmooth(1.2f, 1.9f, float(r / PileEarthRadius));
	auto noise = [&](double longest, double shortest, uint32_t seed) {
		const float a = beyond < 1 ? PileFbm(x, z, longest, shortest, seed) : 0.f,
		            b = beyond > 0 ? PileFbm(bx, bz, longest, shortest, seed) : 0.f;
		return a + (b - a) * beyond;
	};
	// 海 (近くは陸。遠くは大陸の形のノイズ。海岸は細かい所まで入り組む)
	bool water = false;
	float coast = 1;
	// (山のまわりの大陸は、遠くへ行くほどなめらかに海へ変わる。境目の丸が見えないように、近くでも同じノイズを使う)
	{
		const float m = noise(5e6, std::max(fine, 200.), 11) + 2.4f * float(std::exp(-std::pow(r / 1.1e6, 2))) - .1f;
		water = m < 0;
		coast = std::abs(m);
	}
	if (water) {
		const Vec deep{.07f, .22f, .48f}, shallow{.2f, .5f, .68f};
		return PileMix(shallow, deep, PileSmooth(0, .35f, coast));
	}
	// 湖 (真ん中のすぐそばには作らない)
	if (r > 900 && noise(24000, std::max(fine, 30.), 23) > .78f)
		return {.22f, .48f, .7f};
	// 川 (ノイズの尾根。陸の上を細く曲がる)
	if (r > 600 && std::abs(noise(300000, std::max(fine, 30.), 37)) < .012f)
		return {.26f, .5f, .72f};
	// 地方の色: 草原・森・乾いた土地・砂漠・山 (雪)
	const Vec meadow{.44f, .64f, .3f}, forest{.2f, .42f, .2f}, dry{.7f, .64f, .4f}, sand{.86f, .75f, .52f},
	    rock{.52f, .47f, .41f}, snow{.94f, .95f, .97f};
	const float wet = noise(3e6, std::max(fine, 5000.), 41) + .8f * float(std::exp(-std::pow(r / 2e6, 2))),
	            wood = noise(250000, std::max(fine, 8.), 43);
	Vec c = PileMix(meadow, forest, PileSmooth(-.1f, .45f, wood));
	c = PileMix(c, dry, PileSmooth(-.2f, -.55f, wet));
	c = PileMix(c, sand, PileSmooth(-.55f, -.85f, wet));
	const float ridge = 1 - std::abs(noise(800000, std::max(fine, 400.), 47));
	c = PileMix(c, rock, PileSmooth(.82f, .93f, ridge) * (r > 30000 ? 1.f : 0.f));
	c = PileMix(c, snow, PileSmooth(.95f, .99f, ridge) * (r > 30000 ? 1.f : 0.f));
	// 畑のつぎはぎ (近いほど多い)。区切りの大きさごとに、見える大きさ (絵のマスの 4 倍) 以上なら描く。区切りの境目はあぜ (濃い緑)
	const float farm = PileSmooth(120, 400, float(r)) *
	                   std::clamp(1.1f - float(r) / 40000.f + noise(60000, 15000, 53) * .5f, 0.f, 1.f) *
	                   (1 - PileSmooth(.2f, .5f, wood)) * (1 - PileSmooth(-.3f, -.6f, wet));
	if (farm > 0) {
		static const Vec crops[] = {{.82f, .76f, .42f}, {.58f, .76f, .36f}, {.36f, .58f, .27f},
		                            {.56f, .46f, .32f}, {.46f, .68f, .3f},  {.66f, .8f, .4f}};
		const double cells[] = {2400, 600, 150, 40};
		for (int n = 0; n < 4; ++n) {
			const double cell = cells[n];
			const float see = PileSmooth(float(4 * t), float(10 * t), float(cell));
			if (see <= 0)
				continue;
			const double ang = .5 + n * 1.1, ca = std::cos(ang), sa = std::sin(ang);
			const double u = (x * ca - z * sa) / cell, v = (x * sa + z * ca) / cell * 1.7;
			const double fu = std::floor(u), fv = std::floor(v);
			const uint32_t h =
			    PileHash(uint32_t(int64_t(fu)) * 9781u ^ uint32_t(int64_t(fv)) * 6271u ^ uint32_t(n) * 131u);
			c = PileMix(c, crops[h % 6], see * farm * .8f);
			const double edge = std::min({u - fu, 1 - (u - fu), (v - fv) / 1.7, (1 - (v - fv)) / 1.7}) * cell;
			if (edge < t * .8 && cell > 12 * t)
				c = PileMix(c, Vec{.24f, .4f, .2f}, see * farm * .7f);
		}
	}
	// 町 (区切り 3km に 1 つくらい・大きな街は 60km に 1 つくらい。屋根の色が混ざる)
	auto town = [&](double cell, float chance, double radius, uint32_t seed) {
		const double fx = std::floor(x / cell), fz = std::floor(z / cell);
		const uint32_t h = PileHash(uint32_t(int64_t(fx)) * 7919u ^ uint32_t(int64_t(fz)) * 104729u ^ seed);
		if (float(h & 0xffff) / 65536.f > chance)
			return;
		const double cx = (fx + .25 + .5 * double((h >> 16) & 255) / 255) * cell,
		             cz = (fz + .25 + .5 * double((h >> 24) & 255) / 255) * cell;
		const double d =
		    std::hypot(x - cx, z - cz) / radius + PileNoise(x / (radius * .3), z / (radius * .3), seed) * .3;
		if (d > 1 || radius < 2 * t)
			return;
		const float roof = PileNoise(x / std::max(t * 2, radius * .02), z / std::max(t * 2, radius * .02), seed + 7);
		const Vec city{.74f, .71f, .66f}, red{.72f, .36f, .3f}, gray{.55f, .55f, .56f};
		c = PileMix(PileMix(city, gray, float(d)), red, PileSmooth(.3f, .7f, roof));
	};
	if (r > 400)
		town(3000, .22f, 420, 61);
	if (r > 8000)
		town(60000, .3f, 7000, 67);
	// 細かいむら (近くの草)
	const float grain = noise(30, std::max(fine, .3), 71);
	return c * (1 + grain * .08f);
}
// 地球の絵の 1 マス (絵は色をそのまま読むので、明るさの線形の値で入れる)
void PileEarthPixel(uint8_t* px, Vec c) {
	px[0] = uint8_t(std::clamp(std::pow(c.x, 2.2f), 0.f, 1.f) * 255 + .5f);
	px[1] = uint8_t(std::clamp(std::pow(c.y, 2.2f), 0.f, 1.f) * 255 + .5f);
	px[2] = uint8_t(std::clamp(std::pow(c.z, 2.2f), 0.f, 1.f) * 255 + .5f);
	px[3] = 255;
}
// 地球の裏側 (下の半球) の絵: 遠くからしか見ないので、縦は赤道から反対の極までを同じ間隔で分ける。横は表側と同じ向き
constexpr int PileEarthBackW = 1024, PileEarthBackH = 512;
std::vector<uint8_t> PileEarthBackPaint() {
	std::vector<uint8_t> pixels(size_t(PileEarthBackW) * PileEarthBackH * 4);
	for (int j = 0; j < PileEarthBackH; ++j) {
		const double r = PileEarthFar() * (1 + (double(j) + .5) / PileEarthBackH), t = PileEarthFar() / PileEarthBackH;
		for (int i = 0; i < PileEarthBackW; ++i) {
			const double ph = 6.2831853 * (double(i) + .5) / PileEarthBackW;
			PileEarthPixel(
			    &pixels[(size_t(j) * PileEarthBackW + size_t(i)) * 4],
			    PileEarthColor(r, r * std::cos(ph), r * std::sin(ph), t));
		}
	}
	return pixels;
}
// 地球の絵を描く (重いので、結果が始まったときに別の糸で。描き終わるまでは野原の色だけ)
std::vector<uint8_t> PileEarthPaint() {
	const double nearM =
	                 double(ChallengeBlocksHalf) * ChallengePileBlockCm / 100 / (ChallengeBlockSize * BlocksPileScale),
	             span = std::log(PileEarthFar() / nearM);
	std::vector<uint8_t> pixels(size_t(PileEarthW) * PileEarthH * 4);
	// (行を 2 つの糸に分けて描く。全部の糸を使うと、遊んでいる間のフレームが遅れる)
	const int workers = 2;
	std::vector<std::thread> threads;
	for (int w = 0; w < workers; ++w)
		threads.emplace_back([&, w] {
			for (int j = w; j < PileEarthH; j += workers) {
				const double r = nearM * std::exp((double(j) + .5) / PileEarthH * span);
				const double t = std::max(r * 6.2831853 / PileEarthW, r * span / PileEarthH);
				for (int i = 0; i < PileEarthW; ++i) {
					const double ph = 6.2831853 * (double(i) + .5) / PileEarthW;
					PileEarthPixel(
					    &pixels[(size_t(j) * PileEarthW + size_t(i)) * 4],
					    PileEarthColor(r, r * std::cos(ph), r * std::sin(ph), t));
				}
			}
		});
	for (auto& t : threads)
		t.join();
	return pixels;
}
// 月の絵 (PileMoonW x PileMoonH の緯度経度): 灰色の地 (細かいでこぼこ)・暗い海 (大きなまだら)・クレーター (大小たくさん。
// 底は暗く片側が影、縁は明るい輪、まわりに飛び散った明るい土。大きく新しいものは長い光条)。明るさは線形で入れる
constexpr int PileMoonW = 1024, PileMoonH = 512;
std::vector<uint8_t> PileMoonPaint() {
	constexpr int w = PileMoonW, h = PileMoonH;
	auto dirOf = [](double ph, double th) {
		return std::array<double, 3>{std::sin(th) * std::cos(ph), std::cos(th), std::sin(th) * std::sin(ph)};
	};
	// 地と海
	std::vector<float> shade(size_t(w) * h), sea(size_t(w) * h);
	for (int j = 0; j < h; ++j)
		for (int i = 0; i < w; ++i) {
			const double ph = 6.2831853 * (i + .5) / w, th = 3.1415927 * (j + .5) / h;
			const auto d = dirOf(ph, th);
			const double x = d[0] * 8, y = d[1] * 8, z = d[2] * 8;
			const float grain =
			    PileFbm(x + y * .7, z - y * .3, 2, .01, 91) * .06f + PileNoise(x * 60, z * 60 + y * 40, 95) * .03f;
			const float maria = PileSmooth(.12f, .38f, PileFbm(x * .45 + 3, z * .45 - y * .4, 3, .25, 93));
			sea[size_t(j) * w + i] = maria;
			shade[size_t(j) * w + i] = .74f + grain - maria * .26f;
		}
	// クレーター: 小さいものほど多い。緯度経度の範囲だけ塗る
	uint32_t seed = 4242;
	constexpr int craters = 2200;
	for (int n = 0; n < craters; ++n) {
		const float u = PileRand(seed);
		const double r = .0035 * std::pow(.16 / .0035, std::pow(double(u), 3.5));
		const double cz = PileRand(seed) * 2 - 1, cph = PileRand(seed) * 6.2831853, cth = std::acos(cz);
		const auto c = dirOf(cph, cth);
		const bool rays = r > .045 && PileRand(seed) < .35f;
		const float rayTurn = PileRand(seed) * 6.28f, depth = .14f + PileRand(seed) * .1f;
		// (クレーターのまわりの向き: 東と北)
		const std::array<double, 3> east{-std::sin(cph), 0, std::cos(cph)},
		    north{-std::cos(cth) * std::cos(cph), std::sin(cth), -std::cos(cth) * std::sin(cph)};
		const double reach = r * (rays ? 7 : 2.3);
		const int j0 = std::max(0, int((cth - reach) / 3.1415927 * h)),
		          j1 = std::min(h - 1, int((cth + reach) / 3.1415927 * h) + 1);
		for (int j = j0; j <= j1; ++j) {
			const double th = 3.1415927 * (j + .5) / h, ring = std::max(std::sin(th), 1e-3);
			const double spanPh = std::min(3.1415927, reach / ring);
			const int di = int(spanPh / 6.2831853 * w) + 1, ic = int(cph / 6.2831853 * w);
			for (int k = -di; k <= di; ++k) {
				const int i = ((ic + k) % w + w) % w;
				const double ph = 6.2831853 * (i + .5) / w;
				const auto d = dirOf(ph, th);
				const double dot = std::clamp(d[0] * c[0] + d[1] * c[1] + d[2] * c[2], -1.0, 1.0),
				             dist = std::acos(dot);
				if (dist > reach)
					continue;
				const float t = float(dist / r);
				// (中心からの向き: 東を 1 とした角度と、光の来る向き (左上) への傾き)
				const double ex = d[0] * east[0] + d[2] * east[2],
				             ny = d[0] * north[0] + d[1] * north[1] + d[2] * north[2];
				const float ang = float(std::atan2(ny, ex)),
				            side = float((ex - ny) / std::max(1e-6, std::hypot(ex, ny)));
				float v = 0;
				if (t < 1)
					v -= depth * (1 - t * t * .6f) + side * .08f * t;
				v += .16f * std::exp(-std::pow((t - 1) / .1f, 2.f));
				if (t > 1 && t < 2.3f)
					v += .05f * (1 - (t - 1) / 1.3f);
				if (rays && t > 1) {
					const float ray =
					    std::pow(std::max(0.f, std::cos(ang * 7 + rayTurn + std::sin(ang * 3) * 1.5f)), 18.f);
					v += .12f * ray * (1 - (t - 1) / 6);
				}
				shade[size_t(j) * w + i] += v * (1 - sea[size_t(j) * w + i] * .35f);
			}
		}
	}
	std::vector<uint8_t> pixels(size_t(w) * h * 4);
	for (size_t k = 0; k < shade.size(); ++k) {
		const float v = std::clamp(shade[k], .05f, 1.f), m = sea[k];
		// (地は少し暖かい灰色、海は少し青い灰色)
		const float rgb[3] = {v * (1.02f - m * .05f), v * (1.f - m * .02f), v * (.96f + m * .04f)};
		uint8_t* px = &pixels[k * 4];
		for (int c = 0; c < 3; ++c)
			px[c] = uint8_t(std::clamp(std::pow(rgb[c], 2.2f), 0.f, 1.f) * 255);
		px[3] = 255;
	}
	return pixels;
}
// 地球の形 (半径 1 の半球。てっぺんが原点。真ん中から外へ、距離の対数で輪を分ける。絵の縦と同じ割合)
struct PileEarthShape {
	std::vector<Engine::VertexData> vertices;
	std::vector<uint32_t> indices;
};
// back なら下の半球 (赤道から反対の極まで、同じ間隔の輪。上の半球と輪の頂点をそろえて、つなぎ目にすき間を作らない)
PileEarthShape PileEarthBuild(bool back) {
	PileEarthShape out;
	auto& vertices = out.vertices;
	auto& indices = out.indices;
	const double nearM =
	                 double(ChallengeBlocksHalf) * ChallengePileBlockCm / 100 / (ChallengeBlockSize * BlocksPileScale),
	             span = std::log(PileEarthFar() / nearM);
	constexpr int slices = 256;
	const int rings = back ? 96 : 256;
	for (int k = 0; k <= rings; ++k) {
		const double th = back ? PileEarthFar() * (1 + double(k) / rings) / PileEarthRadius
		                       : nearM * std::exp(double(k) / rings * span) / PileEarthRadius;
		for (int j = 0; j <= slices; ++j) {
			const double ph = 6.2831853 * double(j) / slices;
			Engine::VertexData v{};
			const double s = std::sin(th), half = std::sin(th * .5);
			v.position = {float(s * std::cos(ph)), float(-2 * half * half), float(s * std::sin(ph)), 1};
			v.normal = {float(s * std::cos(ph)), float(std::cos(th)), float(s * std::sin(ph))};
			// (絵の上と下の端が混ざらないよう、半マス内側まで)
			const float edge = .5f / float(back ? PileEarthBackH : PileEarthH), down = float(k) / float(rings);
			v.texcoord = {float(j) / float(slices), std::clamp(down, edge, 1 - edge)};
			vertices.push_back(v);
		}
	}
	// (表の向き: CityBuilder と同じく、cross(p1-p0, p2-p0) が外向きになる順)
	auto tri = [&](uint32_t a, uint32_t b, uint32_t c) {
		const auto &pa = vertices[a].position, &pb = vertices[b].position, &pc = vertices[c].position;
		const Vec e1{pb.x - pa.x, pb.y - pa.y, pb.z - pa.z}, e2{pc.x - pa.x, pc.y - pa.y, pc.z - pa.z};
		const Vec n{vertices[a].normal.x, vertices[a].normal.y, vertices[a].normal.z};
		if (Dot(SwarmCross(e1, e2), n) >= 0)
			indices.insert(indices.end(), {a, b, c});
		else
			indices.insert(indices.end(), {a, c, b});
	};
	for (int k = 0; k < rings; ++k)
		for (int j = 0; j < slices; ++j) {
			const uint32_t a = uint32_t(k * (slices + 1) + j), b = a + 1, c = a + uint32_t(slices + 1), d = c + 1;
			tri(a, c, b);
			tri(b, c, d);
		}
	return out;
}
// 惑星の絵 (月と同じ 256 x 128 の緯度経度): 0 火星 (赤い地に暗いもようと白い極)・1 木星 (しまと大赤斑)・2 土星 (淡いしま)・3 金星 (クリーム色のうず)
std::vector<uint8_t> PilePlanetPaint(int kind) {
	constexpr int w = 256, h = 128;
	std::vector<uint8_t> pixels(size_t(w) * h * 4);
	for (int j = 0; j < h; ++j)
		for (int i = 0; i < w; ++i) {
			const double ph = 6.2831853 * i / w, th = 3.1415927 * (j + .5) / h;
			const double x = std::sin(th) * std::cos(ph) * 6, y = std::cos(th) * 6, z = std::sin(th) * std::sin(ph) * 6;
			const float lat = float(std::cos(th)), n = PileFbm(x + y * .6, z - y * .4, 3, .05, 101 + kind);
			Vec c;
			if (kind == 0) {
				c = PileMix(Vec{.78f, .40f, .22f}, Vec{.50f, .25f, .15f}, PileSmooth(.1f, .5f, n));
				c = PileMix(c, Vec{.95f, .93f, .92f}, PileSmooth(.82f, .9f, std::abs(lat) + n * .05f));
			} else if (kind == 1) {
				static const Vec bands[] = {
				    {.93f, .87f, .74f}, {.80f, .62f, .44f}, {.90f, .80f, .64f}, {.62f, .44f, .32f}};
				const float b = (lat + 1) * 5.5f + n * .35f;
				const int k = int(std::floor(b));
				c = PileMix(bands[size_t(k & 3)], bands[size_t((k + 1) & 3)], PileSmooth(.7f, 1, b - float(k)));
				const float spot = std::hypot(float(std::remainder(ph - 1.2, 6.2831853)) * 2.2f, (lat + .38f) * 9);
				c = PileMix(c, Vec{.80f, .38f, .28f}, 1 - PileSmooth(.5f, .75f, spot));
			} else if (kind == 2) {
				const float b = (lat + 1) * 4 + n * .2f;
				c = PileMix(Vec{.94f, .86f, .64f}, Vec{.84f, .72f, .50f}, .5f + .5f * std::sin(b * 3.1415927f));
			} else {
				c = PileMix(Vec{.96f, .90f, .72f}, Vec{.86f, .74f, .52f}, PileSmooth(-.2f, .6f, n));
			}
			uint8_t* px = &pixels[(size_t(j) * w + size_t(i)) * 4];
			px[0] = uint8_t(std::clamp(std::pow(c.x, 2.2f), 0.f, 1.f) * 255);
			px[1] = uint8_t(std::clamp(std::pow(c.y, 2.2f), 0.f, 1.f) * 255);
			px[2] = uint8_t(std::clamp(std::pow(c.z, 2.2f), 0.f, 1.f) * 255);
			px[3] = 255;
		}
	return pixels;
}
// 土星の輪 (xz の平らな輪。半径 1 の惑星に対して内側 1.3・外側 2.3。両面)
uint32_t PileRingMesh() {
	std::vector<Engine::VertexData> v;
	std::vector<uint32_t> idx;
	constexpr int n = 96;
	for (int i = 0; i <= n; ++i) {
		const float a = 6.2831853f * float(i) / n, c = std::cos(a), sn = std::sin(a);
		for (const float r : {1.3f, 2.3f}) {
			Engine::VertexData d{};
			d.position = {c * r, 0, sn * r, 1};
			d.normal = {0, 1, 0};
			d.texcoord = {r < 2 ? 0.f : 1.f, float(i) / n};
			v.push_back(d);
		}
	}
	for (uint32_t i = 0; i < uint32_t(n); ++i) {
		const uint32_t a = i * 2, b = a + 1, c = a + 2, d = a + 3;
		idx.insert(idx.end(), {a, c, b, b, c, d, a, b, c, b, d, c});
	}
	return Engine::Renderer::GetInstance()->CreateDynamicMesh(v, idx);
}
// 月へ伸びる塔の月の球 (半径 .5。球のモデルと同じ大きさ): とても大きく映すので、縁がかくかくしないよう細かく分ける。
// (どちら向きの巻きでも見えるよう、両面)
uint32_t PileMoonMesh() {
	std::vector<Engine::VertexData> v;
	std::vector<uint32_t> idx;
	constexpr int around = 192, rows = 96;
	for (int j = 0; j <= rows; ++j) {
		const float lat = 3.1415927f * float(j) / rows, y = std::cos(lat), ring = std::sin(lat);
		for (int i = 0; i <= around; ++i) {
			const float lon = 6.2831853f * float(i) / around;
			Engine::VertexData d{};
			const float x = std::cos(lon) * ring, z = std::sin(lon) * ring;
			d.position = {x * .5f, y * .5f, z * .5f, 1};
			d.normal = {x, y, z};
			d.texcoord = {float(i) / around, float(j) / rows};
			v.push_back(d);
		}
	}
	for (int j = 0; j < rows; ++j)
		for (int i = 0; i < around; ++i) {
			const uint32_t a = uint32_t(j * (around + 1) + i), b = a + 1, c = a + around + 1, d = c + 1;
			idx.insert(idx.end(), {a, c, b, b, c, d, a, b, c, b, d, c});
		}
	return Engine::Renderer::GetInstance()->CreateDynamicMesh(v, idx);
}
// 描いた地球の絵 (スノードームの村の雪の絵を作るのに取っておく)
std::vector<uint8_t>& PileEarthPixels() {
	static std::vector<uint8_t> pixels;
	return pixels;
}
// 地球の絵に雪を積もらせる (絵を描き直さず、色から決める): 陸は雪 (森は濃い緑が少し透ける)・湖と川と浅い海は氷・深い海はそのまま。
// 絵は明るさの線形の値なので、見た目の色に直して混ぜ、線形に戻す
std::vector<uint8_t> PileEarthSnow(const std::vector<uint8_t>& src) {
	std::array<float, 256> toSeen{};
	for (int i = 0; i < 256; ++i)
		toSeen[size_t(i)] = std::pow(float(i) / 255, 1 / 2.2f);
	std::array<uint8_t, 1024> toLinear{};
	for (int i = 0; i < 1024; ++i)
		toLinear[size_t(i)] = uint8_t(std::pow(float(i) / 1023, 2.2f) * 255 + .5f);
	auto store = [&](float v) { return toLinear[size_t(std::clamp(v, 0.f, 1.f) * 1023 + .5f)]; };
	std::vector<uint8_t> out(src.size());
	for (size_t k = 0; k + 3 < src.size(); k += 4) {
		const Vec c{toSeen[src[k]], toSeen[src[k + 1]], toSeen[src[k + 2]]};
		const float lum = c.x * .3f + c.y * .59f + c.z * .11f;
		Vec o;
		if (c.z > c.x + .15f && c.z > c.y + .04f) {
			// 水: 明るい所 (湖・川・浅い海) は氷、暗い深い海は少し冷たい色
			o = lum > .33f ? PileMix(c, Vec{.80f, .90f, .97f}, .75f) : PileMix(c, Vec{.10f, .22f, .40f}, .2f);
		} else {
			const float forest =
			    std::clamp((c.y - std::max(c.x, c.z)) * 4, 0.f, 1.f) * std::clamp((.55f - lum) * 3, 0.f, 1.f);
			const Vec snow = Vec{.93f, .95f, .99f} * (.9f + .1f * lum);
			o = PileMix(snow, PileMix(c, Vec{.16f, .30f, .22f}, .5f), forest * .45f);
		}
		out[k] = store(o.x);
		out[k + 1] = store(o.y);
		out[k + 2] = store(o.z);
		out[k + 3] = src[k + 3];
	}
	return out;
}
std::future<std::vector<uint8_t>>& PileEarthJob() {
	static std::future<std::vector<uint8_t>> job;
	return job;
}
std::future<std::vector<uint8_t>>& PileEarthBackJob() {
	static std::future<std::vector<uint8_t>> job;
	return job;
}
std::future<std::vector<uint8_t>>& PileMoonJob() {
	static std::future<std::vector<uint8_t>> job;
	return job;
}
std::future<PileEarthShape>& PileShapeJob() {
	static std::future<PileEarthShape> job;
	return job;
}
template<class T> bool PileReady(std::future<T>& job, bool wait) {
	return job.valid() && (wait || job.wait_for(std::chrono::seconds(0)) == std::future_status::ready);
}
} // namespace

// 結果の積み木の山: こわした積み木が積み木の街の広場 (スタートの近く) に 1 個ずつ降って、立体の山になる (山の形は ChallengePileLayout)。
// 積み木 1 個の大きさは場の積み木の BlocksPileScale 倍。スライムは山のてっぺんに乗って一緒に上る。カメラは BlocksPileCamera。
// 積み終わったら、そのまま同じ積み木を積み続けて、山をひと回りずつ包む殻にする (ChallengePileShells。宇宙まで)。
// 景色: 街は地球の上の野原に置いたおもちゃ。まわりには、遠いほど大きいおもちゃの街・木・池 (遠くでは本物の町や森に見える) と雲。地面は地球の絵
void ChronoSystem::TickBlocksPile(float dt) {
	auto& p = pile_;
	const int count = BlocksPileCount();
	if (!p.active) {
		p = {};
		p.active = true;
		// (始めの山はこわした数の一部 (1 個 1 m)。残りは山をひと回りずつ包む殻 (積むほど積み木が大きくなる))
		p.slots = ChallengePileLayout(UI::Scale::PileCore(count));
		BlocksPileBlocks(p.colors, p.gold);
		// (積み木 1 個は、始めは 1 m (場の積み木の BlocksPileScale 倍)。積もるにつれて大きくなる: 下の「積み木の大きさ」)
		p.block = p.blockBase = battle_.unit * ChallengeBlockSize * BlocksPileScale;
		p.at = ArenaPoint(BlocksPileX, BlocksPileZ);
		for (const auto& sl : p.slots)
			p.slotHalf = std::max({p.slotHalf, std::abs(sl.x), std::abs(sl.z)});
		p.reach = p.cover = (p.slotHalf + 1) * p.block;
		const auto& shells = UI::Scale::PileShells(count);
		for (int k = 0; k < int(shells.size()); ++k) {
			BlocksPileShell sh;
			sh.shape = shells[size_t(k)];
			sh.at = UI::Scale::PileShellAt(count, k);
			sh.slots = ChallengePileShellLayout(sh.shape, PileHash(uint32_t(k) + 17));
			p.shells.push_back(std::move(sh));
		}
		// (1 m の場の長さ: 始めの積み木 1 個 (1 m) から)
		p.meter = p.blockBase / (ChallengePileBlockCm / 100);
		p.earth = float(PileEarthRadius) * p.meter;
		// (地面は場の床の板の下の面。すり鉢の底より下)
		p.groundY = p.at.y - battle_.unit * BlocksPileGroundDrop;
		p.top = std::max(p.block, 1e-3f);
		p.span = p.reach;
		p.height = 1e-4f;
		// 月へ伸びる塔 (地球がまるく見える数を越えたとき)
		p.spire = UI::Scale::PileSpireOf(count);
		p.spireAt = UI::Scale::PileSpireAt(count);
		p.spireTime = UI::Scale::PileSpireTime(count);
		// 景色の物 (Blender で作ったローポリのモデル。scripts/lowpoly): 場の真ん中から、距離の対数でまんべんなく (遠い物ほど大きい)。
		// 場の板の上には置かない。近くは野原に転がるおもちゃと木と積み木の塔、遠くは家と林 (遠くでは町と森に見える)。空には雲のモデル
		{
			if (lowPalette_ == 0) {
				auto* render = Engine::Renderer::GetInstance();
				lowPalette_ = render->LoadTexture2D("Resources/Textures/Lowpoly/palette.png");
				lowMaps_ = {render->LoadTexture2D("Resources/Textures/PBR/NeutralNormal.png", false), white_, white_};
			}
			const V center = battle_.arenaAt;
			const float board = (ChallengeBlocksHalf + 3) * battle_.unit;
			uint32_t seed = 12345;
			// 地球の面の上の所と上向き: 場の真ん中から横に at だけ離れた所 (弧の長さ) の、面から lift の高さ。
			// (地球は場の真ん中の下に中心がある球。遠い物 (雲は 3000km 先まで) も、丸みに沿って面の上に置き、上向きに傾けて立てる)
			const V earthCenter{center.x, p.groundY - p.earth, center.z};
			auto onEarth = [&](V at, float lift, V& up) {
				const V flat{at.x - center.x, 0, at.z - center.z};
				const float d = Length(flat), th = d / p.earth;
				const V dir = d > 1e-4f ? flat * (1 / d) : V{1, 0, 0};
				up = V{dir.x * std::sin(th), std::cos(th), dir.z * std::sin(th)};
				return earthCenter + up * (p.earth + lift);
			};
			// モデルを置く (width は横の大きさ。底を地面から lift の高さに付ける。squash は縦の割合)
			auto place = [&](const char* id, V at, float width, float lift = 0, float squash = 1, bool cloud = false) {
				const auto& m = LowModelOf(id);
				const float s = width / std::max({m.hi.x - m.lo.x, m.hi.z - m.lo.z, 1e-4f});
				BlocksPileDecor d;
				d.mesh = m.mesh;
				d.half = V{s, s * squash, s};
				d.yaw = PileRand(seed) * 6.2831853f;
				d.at = onEarth(at, lift - m.lo.y * s * squash, d.up);
				d.size = std::max({m.hi.x - m.lo.x, (m.hi.y - m.lo.y) * squash, m.hi.z - m.lo.z}) * s * .5f;
				d.cloud = cloud;
				p.decor.push_back(d);
			};
			auto block = [&](V at, float half, Vec color) {
				BlocksPileDecor d;
				d.at = onEarth(at, at.y, d.up);
				d.half = V{half, half, half};
				d.size = half;
				d.color = Engine::Vector4{color.x, color.y, color.z, 1};
				p.decor.push_back(d);
			};
			auto pick = [&](std::initializer_list<const char*> ids) {
				return ids.begin()[PileHash(seed++) % ids.size()];
			};
			// (街のまわりの景色 (StageScenery) の外から置く)
			const float nearM = StageSceneryFar * battle_.unit / p.meter, farM = 6000;
			const int objects = 340;
			for (int n = 0; n < objects; ++n) {
				const float rm = nearM * std::pow(farM / nearM, (float(n) + PileRand(seed)) / float(objects)),
				            ang = PileRand(seed) * 6.2831853f, size = rm * .16f * p.meter;
				const V at = center + V{std::cos(ang), 0, std::sin(ang)} * (rm * p.meter);
				if (std::abs(at.x - center.x) < board + size && std::abs(at.z - center.z) < board + size)
					continue;
				const bool distant = rm > 150;
				const float roll = PileRand(seed);
				auto spot = [&](float spread) {
					const float a = PileRand(seed) * 6.2831853f, d = std::sqrt(PileRand(seed)) * spread;
					return at + V{std::cos(a) * d, 0, std::sin(a) * d};
				};
				if (roll < (distant ? .4f : .15f)) {
					// 家 (遠くでは村や町)
					const int houses = distant ? 3 + int(PileRand(seed) * 7) : 1;
					for (int b = 0; b < houses; ++b)
						place(
						    distant ? pick(
						                  {"house_hiraya", "house_kawara", "house_tin", "my_house", "apartment",
						                   "danchi", "dagashiya"})
						            : pick({"house_hiraya", "house_kawara", "my_house"}),
						    spot(size * .5f), size * (.16f + PileRand(seed) * .1f));
				} else if (roll < (distant ? .85f : .55f)) {
					// 木 (遠くでは林)
					const int trees = distant ? 5 + int(PileRand(seed) * 10) : 2 + int(PileRand(seed) * 4);
					for (int b = 0; b < trees; ++b)
						place(
						    distant ? pick({"sugi", "ki_maru", "matsu", "sugi"})
						            : pick({"kaki_no_ki", "sakura", "ki_maru", "matsu", "ki_maru"}),
						    spot(size * .45f), size * (.09f + PileRand(seed) * .06f));
				} else if (roll < (distant ? .93f : .82f)) {
					// 野原に転がるおもちゃ (遠くでは大きなおもちゃ)
					place(
					    pick(
					        {"toybox", "minicar", "toy_ball", "daruma", "nuigurumi", "rc_car", "toy_plane",
					         "bowling_pin", "kei_car"}),
					    at, size * (.18f + PileRand(seed) * .12f));
				} else {
					// 積み木の塔 (山と同じおもちゃの積み木)
					const int levels = 3 + int(PileRand(seed) * 5);
					const float w = size * (.05f + PileRand(seed) * .04f);
					for (int b = 0; b < levels; ++b) {
						const auto c = BlockColor(BlockType::Normal, PileHash(seed++));
						block(
						    V{at.x + (PileRand(seed) - .5f) * w * .3f, (float(b) * 2 + 1) * w,
						      at.z + (PileRand(seed) - .5f) * w * .3f},
						    w, Vec{c.x, c.y, c.z});
					}
				}
			}
			// 富士山 (A ランクと S ランク。地球の面が見える高さから、山の奥の右に見える): 積み木の段々の山。
			// 升ごとに 1 本の柱 (地面から、その升の高さまで)。裾はゆるく、上は急な富士山の形で、てっぺんに火口。
			// 色は富士山の青 (下ほど濃い) で、雪の線 (少しぎざぎざ) より上は白
			if (ChallengePileRankIndex(count) >= 2) {
				// (カメラは積み終わるまで山のまわりを回るので、積み終わったときの向きで置く)
				const float yaw =
				    BlocksPileYaw +
				    BlocksPileOrbit * std::max(0.f, UI::Scale::PileEnd(count) - UI::Scale::PileCompareAt(count));
				const V ahead{-std::sin(yaw), 0, std::cos(yaw)}, right{ahead.z, 0, -ahead.x};
				// (S ランクの山は裾が何十 km もあるので、富士山を山の裾の外へ出し、山に負けないよう大きくする)
				float half = 0;
				for (const auto& sh : p.shells)
					half = std::max(half, sh.shape.Width() * .5f);
				// (山の真後ろだと山に隠れるので、裾の外の右へずらす)
				const float grow = std::clamp(half / (PileFujiAhead / 3), 1.f, 3.f), radius = PileFujiRadius * grow,
				            height = PileFujiHeight * grow, cell = PileFujiBlock * grow;
				const float away = std::max(PileFujiAhead, half + radius),
				            side = std::max(PileFujiRight, (half + radius) * 1.4f);
				const V fuji = center + (ahead * away + right * side) * p.meter;
				const int cells = int(radius / cell);
				for (int i = -cells; i <= cells; ++i)
					for (int j = -cells; j <= cells; ++j) {
						const float r = std::hypot(float(i), float(j)) * cell;
						if (r > radius)
							continue;
						float hm = height * std::pow(1 - r / radius, 1.5f);
						if (r < cell * 1.2f)
							hm -= cell * .5f;
						hm = std::round(hm / (cell * .5f)) * cell * .5f;
						if (hm < cell * .5f)
							continue;
						const uint32_t hash = PileHash(uint32_t(i * 7919 + j * 104729 + 31));
						const float jag = float(hash & 255) / 255.f, f = hm / height;
						const Vec blue =
						    PileMix(Vec{.30f, .40f, .66f}, Vec{.48f, .60f, .86f}, std::clamp(f * 1.4f, 0.f, 1.f)) *
						    (.94f + .1f * jag);
						const Vec c = f > .55f + .14f * jag ? Vec{.97f, .98f, 1.f} : blue;
						BlocksPileDecor d;
						const V at = fuji + V{float(i), 0, float(j)} * (cell * p.meter);
						const float sink = 60 * p.meter, tall = hm * p.meter + sink;
						d.at = onEarth(at, tall * .5f - sink, d.up);
						d.half = V{cell * .49f * p.meter, tall * .5f, cell * .49f * p.meter};
						// (見えるかは山全体の大きさで決める。積み木 1 個ずつだと、遠くで消えて山が欠ける)
						d.size = radius * p.meter;
						d.color = Engine::Vector4{c.x, c.y, c.z, 1};
						p.decor.push_back(d);
					}
			}
			// 雲のモデル: もこもこの雲 (高さ 1.2〜2.8km) と、宇宙から見える広い雲 (高さ 6km。平たくして大きく並べる)
			for (int n = 0; n < 150; ++n) {
				const float rm = 700 * std::pow(250000.f / 700, (float(n) + PileRand(seed)) / 150.f),
				            ang = PileRand(seed) * 6.2831853f;
				const V at = center + V{std::cos(ang), 0, std::sin(ang)} * (rm * p.meter);
				const float w = (700 + PileRand(seed) * 1100) * (1 + rm / 60000) * p.meter;
				place(
				    pick({"kumo_a", "kumo_b", "kumo_c", "kumo_a"}), at, w, (1200 + PileRand(seed) * 1600) * p.meter, 1,
				    true);
			}
			for (int n = 0; n < 180; ++n) {
				const float rm = 60000 * std::pow(3e6f / 60000, (float(n) + PileRand(seed)) / 180.f),
				            ang = PileRand(seed) * 6.2831853f;
				const V at = center + V{std::cos(ang), 0, std::sin(ang)} * (rm * p.meter);
				place(
				    pick({"kumo_a", "kumo_c"}), at, rm * (.06f + PileRand(seed) * .08f) * p.meter, 6000 * p.meter, .12f,
				    true);
			}
			// (地球の全体が映るときの、残りの面の雲。球の面にむらなく散らす)
			if (p.spire.blocks > 0)
				for (int n = 0; n < 130; ++n) {
					const float up = std::cos(.5f) + (-1 - std::cos(.5f)) * (float(n) + PileRand(seed)) / 130.f,
					            rm = float(PileEarthRadius) * std::acos(std::clamp(up, -1.f, 1.f)),
					            ang = PileRand(seed) * 6.2831853f;
					place(
					    pick({"kumo_a", "kumo_c"}), center + V{std::cos(ang), 0, std::sin(ang)} * (rm * p.meter),
					    (3e5f + PileRand(seed) * 5e5f) * p.meter, 20000 * p.meter, .12f, true);
				}
		}
		// (体を山のふもとへ移すので、粒子も置き直す)
		lifeReseed_ = true;
	}
	// 積もった高さ (本当の山と、着いた殻の積み木のてっぺん) と、映す裾の広さ (殻は、積み始める少し前から広げる)・隠れた広さ
	float top = 0, span = p.reach;
	for (int i = 0; i < int(p.slots.size()) && finishAge_ >= UI::Scale::PileLand(i, count); ++i)
		top = std::max(top, float(p.slots[size_t(i)].row + 1) * p.block);
	for (int k = 0; k < int(p.shells.size()); ++k) {
		const auto& sh = p.shells[size_t(k)];
		if (finishAge_ < sh.at - 1.f)
			break;
		span = std::max(span, sh.shape.Width() * p.block * .6f);
		if (finishAge_ < sh.at)
			break;
		const int landed = UI::Scale::PileShellLanded(sh.at, k, sh.shape.blocks, finishAge_);
		top = std::max(top, ChallengePileShellTop(sh.shape, landed) * p.block);
		if (landed >= sh.shape.blocks)
			p.cover = std::max(p.cover, sh.shape.Width() * p.block * .5f);
	}
	// (何倍にも変わるので、対数でなめらかに追う)
	auto follow = [&](float& value, float target, float rate) {
		value = std::exp(
		    std::log(std::max(value, 1e-4f)) +
		    (std::log(std::max(target, 1e-4f)) - std::log(std::max(value, 1e-4f))) * (1 - std::exp(-rate * dt)));
	};
	// 月へ伸びる塔のてっぺん (山のてっぺんより上。カメラは積み始めてから 1 秒かけて塔の先を追うようになる)
	if (p.spire.blocks > 0 && finishAge_ >= p.spireAt) {
		// (カメラが追う高さは、段ごとに跳ねないよう、端数も含めたなめらかな高さ)
		const float tip = p.spire.BottomAt(UI::Scale::PileSpireLandedSmooth(count, finishAge_)) * p.blockBase;
		p.tip =
		    p.tip > 0 ? std::exp(std::log(p.tip) + (std::log(tip) - std::log(p.tip)) * (1 - std::exp(-30 * dt))) : tip;
		const float k = std::clamp((finishAge_ - p.spireAt) / 1.f, 0.f, 1.f);
		p.follow = k * k * (3 - 2 * k);
		top = std::max(top, tip);
		// 速さの演出: だんだん速くなる間に強くなる。月へゆっくり近づく間は弱め、積み終わったら (月にめり込んだら) すっと消える
		auto smooth = [](float x) {
			x = std::clamp(x, 0.f, 1.f);
			return x * x * (3 - 2 * x);
		};
		const float f = (finishAge_ - p.spireAt) / p.spireTime,
		            tail = p.spire.moon ? UI::Scale::PileSpireTail / p.spireTime : 0, fast = 1 - tail;
		float rush = smooth((f / fast - .08f) / .6f);
		if (tail > 0 && f > fast)
			rush *= 1 - .45f * smooth((f - fast) / tail);
		if (f >= 1)
			rush = 0;
		p.rush += (rush - p.rush) * (1 - std::exp(-(rush < p.rush ? 10.f : 4.f) * dt));
	}
	follow(p.height, std::max(top, 1e-4f), 10);
	// カメラ: 殻を積む間は、積み木が着くたびの高さではなく、予定の高さと広さ (殻が積み終わる時刻ごとの高さと次の殻の広さを、
	// 対数でつないだ線) を追う。殻が速くなっても、カメラは段のたびに止まったり跳ねたりせず、なめらかに上る
	if (!p.shells.empty() && finishAge_ >= p.shells[0].at - .3f) {
		float t0 = p.shells[0].at - .3f,
		      h0 = std::log(std::max(float(ChallengePileRows(p.slots)) * p.block, p.block * 2)),
		      s0 = std::log(p.shells[0].shape.Width() * p.block * .6f);
		float hNow = h0, sNow = s0;
		for (int k = 0; k < int(p.shells.size()); ++k) {
			const auto& sh = p.shells[size_t(k)];
			const float t1 = sh.at + UI::Scale::PileShellTime(k) * .85f, h1 = std::log(sh.shape.Height() * p.block),
			            s1 = std::log(
			                p.shells[size_t(std::min(k + 1, int(p.shells.size()) - 1))].shape.Width() * p.block * .6f);
			hNow = h1;
			sNow = s1;
			if (finishAge_ < t1) {
				const float f = std::clamp((finishAge_ - t0) / std::max(t1 - t0, 1e-3f), 0.f, 1.f);
				hNow = h0 + (h1 - h0) * f;
				sNow = s0 + (s1 - s0) * f;
				break;
			}
			t0 = t1;
			h0 = h1;
			s0 = s1;
		}
		follow(p.top, std::exp(hNow), 5);
		follow(p.span, std::exp(sNow), 5);
	} else {
		follow(p.top, std::max(p.height, p.block * 2), 3);
		follow(p.span, span, 4);
	}
	// 空から宇宙へ: 積もった高さが 10km から 100km へ上がるにつれて、空を星空に変える (S ランク (約 3000 個) で 100km の宇宙にとどく)
	{
		const float meters = std::max(p.top, p.tip) / p.meter;
		p.space = std::clamp((std::log10(std::max(meters, 1.f)) - std::log10(10000.f)) / 1.f, 0.f, 1.f);
	}
	auto& body = life_.bodies[0];
	body.at = p.at + V{0, p.height + ChallengeBodyGround, 0};
	body.velocity = {};
	body.forward = Unit(V{-.35f, 0, -1});
}

// 景色の地球の形・地球の絵・月の絵を作る (重いので、チャレンジが始まるときに別の糸で作り始める。できたら GPU へ送る。wait なら待つ)
void ChronoSystem::PreparePileWorld(bool wait) {
	auto* render = Engine::Renderer::GetInstance();
	// (絵と形は別の糸で作り、できたものから GPU へ送る)
	if (earthTex_ == 0 && !PileEarthJob().valid())
		PileEarthJob() = std::async(std::launch::async, PileEarthPaint);
	if (moonTex_ == 0 && !PileMoonJob().valid())
		PileMoonJob() = std::async(std::launch::async, PileMoonPaint);
	if (earthMesh_ == 0 && !PileShapeJob().valid())
		PileShapeJob() = std::async(std::launch::async, PileEarthBuild, false);
	if (earthTex_ == 0 && PileReady(PileEarthJob(), wait)) {
		PileEarthPixels() = PileEarthJob().get();
		earthTex_ = render->UpdatePaintTexture("pile_earth", PileEarthW, PileEarthH, PileEarthPixels().data());
	}
	// (スノードームの村の雪の地球は、そのステージになったときに 1 回だけ作る)
	if (earthSnowTex_ == 0 && CurrentBlocksLand() == BlocksLandKind::Snow && !PileEarthPixels().empty()) {
		const auto snow = PileEarthSnow(PileEarthPixels());
		earthSnowTex_ = render->UpdatePaintTexture("pile_earth_snow", PileEarthW, PileEarthH, snow.data());
	}
	if (moonTex_ == 0 && PileReady(PileMoonJob(), wait)) {
		const auto pixels = PileMoonJob().get();
		moonTex_ = render->UpdatePaintTexture("pile_moon", PileMoonW, PileMoonH, pixels.data());
	}
	// (地球の裏側: 地球の全体が映る、月へ伸びる塔の結果でだけ使う。結果が始まったら別の糸で描く)
	if (pile_.active && pile_.spire.blocks > 0 && earthBackTex_ == 0) {
		if (!PileEarthBackJob().valid())
			PileEarthBackJob() = std::async(std::launch::async, PileEarthBackPaint);
		else if (PileReady(PileEarthBackJob(), wait)) {
			const auto pixels = PileEarthBackJob().get();
			earthBackTex_ =
			    render->UpdatePaintTexture("pile_earth_back", PileEarthBackW, PileEarthBackH, pixels.data());
			const auto snow = PileEarthSnow(pixels);
			earthBackSnowTex_ =
			    render->UpdatePaintTexture("pile_earth_back_snow", PileEarthBackW, PileEarthBackH, snow.data());
			const auto shape = PileEarthBuild(true);
			earthBackMesh_ = render->CreateDynamicMesh(shape.vertices, shape.indices);
		}
	}
	// (惑星の絵と土星の輪は小さいので、月へ伸びる塔の結果になったときにその場で作る)
	if (pile_.active && pile_.spire.blocks > 0 && ringMesh_ == 0) {
		for (int k = 0; k < 4; ++k) {
			const auto pixels = PilePlanetPaint(k);
			planetTex_[size_t(k)] =
			    render->UpdatePaintTexture("pile_planet" + std::to_string(k), 256, 128, pixels.data());
		}
		ringMesh_ = PileRingMesh();
		moonMesh_ = PileMoonMesh();
		render->CreateShaderPipelineTransparent(
		    "PileMeteor", L"Resources/Shaders/InstancedObjVS.hlsl", L"Resources/Shaders/PileMeteorPS.hlsl", true, true);
	}
	if (earthMesh_ == 0 && PileReady(PileShapeJob(), wait)) {
		const auto shape = PileShapeJob().get();
		earthMesh_ = render->CreateDynamicMesh(shape.vertices, shape.indices);
	}
}

uint32_t ChronoSystem::EarthTexture() const {
	return CurrentBlocksLand() == BlocksLandKind::Snow && earthSnowTex_ ? earthSnowTex_ : earthTex_;
}

// 景色: 地球 (場の真ん中を中心にした半球。絵は真ん中からの距離の対数で描いてあるので、どの高さから見ても細かい)・地面の物と雲 (小さく見える物は描かない)・
// 宇宙に出たら月
void ChronoSystem::DrawPileWorld(GameContext& ctx) {
	auto& p = pile_;
	PreparePileWorld(false);
	if (earthMesh_ == 0)
		return;
	auto lin = [](Vec c) { return Engine::Vector4{std::pow(c.x, 2.2f), std::pow(c.y, 2.2f), std::pow(c.z, 2.2f), 1}; };
	// 地球 (真ん中は場の板の下に隠れる穴)
	{
		Engine::Transform t;
		const V center = battle_.arenaAt;
		t.translate = EV(V{center.x, p.groundY, center.z});
		t.scale = {p.earth, p.earth, p.earth};
		const uint32_t tex = EarthTexture();
		ctx.renderer->DrawMeshInstanced(
		    earthMesh_, tex ? tex : white_, t,
		    tex                                           ? Engine::Vector4{1, 1, 1, 1}
		    : CurrentBlocksLand() == BlocksLandKind::Snow ? lin(Vec{.93f, .95f, .99f})
		                                                  : lin(Vec{.44f, .64f, .3f}));
		// (地球の全体が映るときの、下の半球)
		if (earthBackMesh_ != 0 && p.spire.blocks > 0)
			ctx.renderer->DrawMeshInstanced(
			    earthBackMesh_, CurrentBlocksLand() == BlocksLandKind::Snow ? earthBackSnowTex_ : earthBackTex_, t,
			    Engine::Vector4{1, 1, 1, 1});
	}
	// 地面の物と雲 (画面で 1.5 点より小さい物と、カメラの奥の限りより遠い物は描かない)
	const float scale = ctx.viewportSize.y / (2 * std::tan(.45f));
	// (カメラの後ろの物と、画面で 3 点より小さく見える物と、奥の限りより遠い物は描かない)
	const V forward = Unit(p.cameraLook - p.cameraAt);
	// (山を見る線: カメラから山の真ん中の高さへ。雲がこの線のまわり (山の大きさの円すい) の手前にあると、山が隠れるので描かない)
	const V mountain = p.at + V{0, p.top * .5f, 0} - p.cameraAt;
	const float toMountain = Length(mountain), mountainRadius = std::max(p.span / .6f * .5f, p.top * .5f) * 1.4f;
	const V axis = mountain * (1 / std::max(toMountain, 1e-4f));
	for (const auto& d : p.decor) {
		const V to = d.at - p.cameraAt;
		const float dist = Length(to);
		if (d.size * 2 * scale < dist * 3 || dist - d.size > p.farClip || Dot(to, forward) < -d.size)
			continue;
		if (d.cloud) {
			const float along = Dot(to, axis);
			if (along > 0 && along < toMountain + mountainRadius &&
			    Length(to - axis * along) < mountainRadius * along / std::max(toMountain, 1e-4f) + d.size)
				continue;
		}
		// 向き: 上向き (地球の丸みに沿う) のまわりに yaw だけ回す
		const V right0{std::cos(d.yaw), 0, -std::sin(d.yaw)}, front0{std::sin(d.yaw), 0, std::cos(d.yaw)};
		V right = right0, front = front0;
		if (d.up.y < .99999f) {
			// (真上から上向きへ傾ける回し方: 軸は 真上 x 上向き、角度は 2 つの向きの間)
			const V tilt = Unit(V{d.up.z, 0, -d.up.x});
			const float ang = std::acos(std::clamp(d.up.y, -1.f, 1.f)), cs = std::cos(ang), sn = std::sin(ang);
			auto turn = [&](V v) {
				const V cross{tilt.y * v.z - tilt.z * v.y, tilt.z * v.x - tilt.x * v.z, tilt.x * v.y - tilt.y * v.x};
				return v * cs + cross * sn + tilt * (Dot(tilt, v) * (1 - cs));
			};
			right = turn(right0);
			front = turn(front0);
		}
		Engine::Matrix4x4 m{};
		const V rows[3] = {right * d.half.x, d.up * d.half.y, front * d.half.z};
		for (int a = 0; a < 3; ++a) {
			m.m[a][0] = rows[a].x;
			m.m[a][1] = rows[a].y;
			m.m[a][2] = rows[a].z;
			m.m[a][3] = 0;
		}
		m.m[3][0] = d.at.x;
		m.m[3][1] = d.at.y;
		m.m[3][2] = d.at.z;
		m.m[3][3] = 1;
		if (d.mesh)
			// (スノードームの村では、雲のほかは上を向いた面に雪を積もらせる。EnvironmentSurfacePS.hlsl)
			ctx.renderer->DrawMeshInstanced(
			    d.mesh, lowPalette_, m,
			    !d.cloud && CurrentBlocksLand() == BlocksLandKind::Snow ? Engine::Vector4{10, 1, .15f, 1}
			                                                            : Engine::Vector4{1, 1, 1, 1},
			    "LowpolySurface", lowMaps_);
		else
			ctx.renderer->DrawMeshInstanced(cube_, white_, m, lin(Vec{d.color.x, d.color.y, d.color.z}));
	}
	// 月へ伸びる塔があるとき: 本当の場所の月 (塔のてっぺんの真上。月にとどく数なら、てっぺんがちょうど月の下の面に着く) と、
	// 途中の惑星 (塔の先がその高さを通るとき、カメラの奥に見える。本当の場所ではなく、見せるための置き方)
	if (p.spire.blocks > 0) {
		const V center = battle_.arenaAt;
		const float moonR = BlocksPileMoonRadiusM * p.meter;
		{
			Engine::Transform t;
			// (月にとどく数なら、塔の先が月にめり込むように置く)
			const float topBlock = p.spire.Size(p.spire.Layers() - 1) * p.blockBase;
			float moonY = p.spire.moon
			                  ? p.spire.Top(p.spire.blocks) * p.blockBase - topBlock * BlocksPileMoonSink + moonR
			                  : ChallengePileMoonM * p.meter + moonR;
			// (ささった瞬間、月がぐっと押し上げられて、ゆれながら戻る)
			const float hit = finishAge_ - (p.spireAt + p.spireTime);
			if (p.spire.moon && hit > 0)
				moonY += topBlock * BlocksPileImpactBounce * std::exp(-hit * 3.5f) * std::sin(hit * 13);
			t.translate = EV(V{p.at.x, p.at.y + moonY, p.at.z});
			// (球のメッシュは半径 .5)
			t.scale = {moonR * 2, moonR * 2, moonR * 2};
			// (絵の極 (縮んだ所) が塔のささる下を向かないよう、横に倒す)
			t.rotate = {1.5708f, 0, .4f};
			ctx.renderer->DrawMeshInstanced(
			    moonMesh_ ? moonMesh_ : sphere_, moonTex_ ? moonTex_ : white_, t, Engine::Vector4{1, 1, .97f, 1});
		}
		// 惑星: 塔の先がその高さの 1/3 から 3 倍まで上る間、画面の上から下へ流れていく (カメラから見た向きで置く。
		// 本当の場所ではなく、見せるための置き方。塔の奥の、カメラの距離の 8 倍の所)
		const V ahead = Unit(p.cameraLook - p.cameraAt), side = Unit(V{ahead.z, 0, -ahead.x}),
		        lift = Unit(SwarmCross(side, ahead) * -1.f);
		// 高さ (m)・横の向き (+ は右)・見える大きさ (直径の角度。球のメッシュは半径 .5)・絵・輪
		struct Planet {
			float meters, side, size;
			int tex;
			bool ring;
		};
		static constexpr Planet planets[] = {
		    {1.2e7f, .50f, .08f, 0, false},
		    {3.5e7f, .52f, .17f, 1, false},
		    {8e7f, .48f, .11f, 2, true},
		    {1.6e8f, .50f, .08f, 3, false}};
		const float tipM = p.tip / p.meter, away = Length(p.cameraLook - p.cameraAt) * BlocksPilePlanetAhead;
		// (月にとどく前にカメラが離れたら、月だけを見せるので惑星は小さくして消す)
		const float show = 1 - p.approach;
		for (const auto& pl : planets) {
			if (show < .02f)
				break;
			const float u = std::log(std::max(tipM, 1.f) / pl.meters) / std::log(3.f);
			if (std::abs(u) > 1.1f)
				continue;
			const V dir = Unit(ahead + lift * std::tan(-u * .38f + .05f) + side * std::tan(pl.side));
			const V at = p.cameraAt + dir * away;
			const float r = away * pl.size * show;
			Engine::Transform t;
			t.translate = EV(at);
			t.scale = {r, r, r};
			t.rotate = {.2f, 0, .1f};
			const uint32_t tex = planetTex_[size_t(pl.tex)];
			ctx.renderer->DrawMeshInstanced(sphere_, tex ? tex : white_, t, Engine::Vector4{1, 1, 1, 1});
			if (pl.ring && ringMesh_) {
				t.rotate = {.45f, .3f, .25f};
				ctx.renderer->DrawMeshInstanced(ringMesh_, white_, t, lin(Vec{.86f, .78f, .58f}));
			}
		}
	}
	// 月 (宇宙に出たら。山の向こうの空の高い所。遠くの物なので、カメラから同じ割合の距離に置く。月へ伸びる塔があるときは本当の場所の月だけ)
	if (p.space > .02f && p.spire.blocks == 0) {
		const float d = Length(p.cameraLook - p.cameraAt), yaw = BlocksPileYaw + .55f;
		const V dir = Unit(V{-std::sin(yaw), .55f, std::cos(yaw)});
		Engine::Transform t;
		t.translate = EV(p.cameraAt + dir * (d * 30));
		const float r = d * 30 * .075f;
		t.scale = {r, r, r};
		const float k = p.space;
		ctx.renderer->DrawMeshInstanced(sphere_, moonTex_ ? moonTex_ : white_, t, Engine::Vector4{k, k, k * .97f, 1});
	}
}

// 結果の積み木の山を描く: 景色・本当の山 (最初の殻が積み終わるまで)・殻 (次の殻が積み終わるまで。中は隠れるので外側の殻だけ)
void ChronoSystem::DrawBlocksPile(GameContext& ctx) {
	const auto& p = pile_;
	if (!p.active || cube_ == 0)
		return;
	DrawPileWorld(ctx);
	// (遊んでいる間の、街のまわりの木と家と遠くの板も、そのまま見せる)
	DrawStageScenery(ctx, false);
	const int count = BlocksPileCount(), core = int(p.slots.size());
	auto cube = [&](V at, V half, Engine::Vector4 c) {
		Engine::Transform t;
		t.translate = EV(at);
		t.scale = EV(half);
		ctx.renderer->DrawMeshInstanced(
		    cube_, white_, t, Engine::Vector4{std::pow(c.x, 2.2f), std::pow(c.y, 2.2f), std::pow(c.z, 2.2f), 1});
	};
	auto covered = [&](int k) {
		// (積みかけの殻は中を隠さない)
		return k < int(p.shells.size()) && p.shells[size_t(k)].shape.Complete() &&
		       finishAge_ >= p.shells[size_t(k)].at + UI::Scale::PileShellTime(k) + .05f;
	};
	// 塔を画面で BlocksPileSpireThin 点より細くしないときの太さ (カメラからの距離 1 あたり)
	const float thin = BlocksPileSpireThin * 2 * std::tan(.45f) / ctx.viewportSize.y;
	// 地球が見えるまで離れたら、山 (細かい段々のピラミッド) を、塔と同じ太さの積み木の柱に置き換える
	// (小さな山の上に大きな積み木が乗って見えないように)。離れるほど、山の形のすそが細くなって塔の太さにそろい、
	// 段の数も減って、地球の全体が見えるころには積み木 1 個になる
	bool merged = false;
	if (p.spire.blocks > 0 && p.tip > 0 && !p.shells.empty()) {
		const float foot = p.spire.base * p.blockBase, cap = p.spire.size * p.blockBase,
		            wide = p.shells.back().shape.Width() * p.block,
		            least = std::max(Length(p.at + V{0, foot, 0} - p.cameraAt) * thin, cap);
		merged = least > cap * 2;
		if (merged) {
			const float slim =
			    std::clamp(std::log(least / (cap * 2)) / std::log(std::max(wide * .6f / (cap * 2), 1.1f)), 0.f, 1.f);
			const int levels = std::max(1, int(std::round(foot / least)));
			for (int i = 0; i < levels; ++i) {
				const float low = i ? foot * float(i) / float(levels) : p.groundY - p.at.y,
				            high = foot * float(i + 1) / float(levels),
				            slope = wide + (cap - wide) * (float(i) + .5f) / float(levels),
				            width = least + std::max(0.f, slope - least) * (1 - slim);
				cube(
				    p.at + V{0, (low + high) * .5f, 0}, V{width * .48f, (high - low) * .48f, width * .48f},
				    BlockColor(BlockType::Normal, uint32_t(i)));
			}
		}
	}
	// こわした積み木 (着く少し前に上から落ちてくる)
	if (!merged && !covered(0)) {
		const float half = p.block * .48f;
		for (int i = 0; i < core; ++i) {
			const float start = UI::Scale::PileLand(i, count) - UI::Scale::PileDrop;
			if (finishAge_ < start)
				break;
			const float k = std::clamp((finishAge_ - start) / UI::Scale::PileDrop, 0.f, 1.f);
			const float lift = BlocksPileFall * (1 - k * k);
			const auto& sl = p.slots[size_t(i)];
			cube(
			    p.at + V{sl.x * p.block, (float(sl.row) + .5f + lift) * p.block, sl.z * p.block}, V{half, half, half},
			    p.colors[size_t(i)]);
		}
	}
	// 殻: 始めの山に積まなかった、こわした積み木を、下の段から積む (色はその積み木の色。積むほど積み木が大きい)。
	// 一番下の段は地面まで伸ばす (街の板の外で浮かないように)
	int first = core;
	for (int k = 0; !merged && k < int(p.shells.size()); first += p.shells[size_t(k)].shape.blocks, ++k) {
		const auto& sh = p.shells[size_t(k)];
		const float drop = std::min(UI::Scale::PileDrop, UI::Scale::PileShellTime(k) * .5f + .08f);
		if (finishAge_ < sh.at - drop)
			break;
		if (covered(k + 1))
			continue;
		const float size = sh.shape.size * p.block, half = size * .48f;
		for (int i = 0; i < sh.shape.blocks; ++i) {
			const float start = UI::Scale::PileShellLand(sh.at, k, i, sh.shape.blocks) - drop;
			if (finishAge_ < start)
				break;
			const float f = std::clamp((finishAge_ - start) / drop, 0.f, 1.f);
			const float lift = BlocksPileFall * (1 - f * f);
			const auto& sl = sh.slots[size_t(i)];
			const size_t index = size_t(first + i);
			const Engine::Vector4 color =
			    index < p.colors.size() ? p.colors[index] : BlockColor(BlockType::Normal, uint32_t(index));
			V at = p.at + V{sl.x * size, (float(sl.row) + .5f + lift) * size, sl.z * size};
			V halfSize{half, half, half};
			if (sl.row == 0 && lift <= 0) {
				const float bottom = p.groundY, topY = p.at.y + size * .98f;
				at.y = (bottom + topY) * .5f;
				halfSize.y = (topY - bottom) * .5f;
			}
			cube(at, halfSize, color);
		}
	}
	// 月へ伸びる塔: 山のてっぺんから 1 個ずつ真上へ (段ごとに積み木が大きくなる)。画面で小さすぎる段は描かない
	if (p.spire.blocks > 0 && finishAge_ >= p.spireAt - UI::Scale::PileDrop) {
		const auto& sp = p.spire;
		// (塔の積み木の色は、殻に積んだ積み木の次から)
		int spireFirst = core;
		for (const auto& sh : p.shells)
			spireFirst += sh.shape.blocks;
		// (地球の全体を映すときは 1 段が 1 点より細いので、画面で小さい段は 2・4・8... 段をまとめて 1 個の大きな積み木に見せる)
		for (int i = 0; i < sp.blocks;) {
			// (とても速く積むので、落ちてくる途中は描かず、着いた積み木だけ。伸びていくことが動き)
			if (finishAge_ < UI::Scale::PileSpireLand(p.spireAt, p.spireTime, i, sp.blocks, sp.moon))
				break;
			const float bottom = sp.Bottom(i) * p.blockBase, single = sp.Size(i) * p.blockBase,
			            least = Length(p.at + V{0, bottom, 0} - p.cameraAt) * thin;
			int group = 1;
			while (float(group) * single < least && group < 256 && i % (group * 2) == 0)
				group *= 2;
			const int last = std::min(i + group, sp.blocks);
			const float high = sp.Bottom(last) * p.blockBase - bottom,
			            size = std::max(single, std::min(least, high * 2));
			const size_t index = size_t(spireFirst + i);
			const Engine::Vector4 color =
			    index < p.colors.size() ? p.colors[index] : BlockColor(BlockType::Normal, uint32_t(index));
			cube(p.at + V{0, bottom + high * .5f, 0}, V{size * .48f, high * .48f, size * .48f}, color);
			i = last;
		}
		// 隕石の炎: 速くなる間、塔の先が燃えながら上る隕石になる。先の上に白く熱い頭、下へ流れる黄色から赤の尾と火の粉 (加算で光る)
		if (p.rush > .01f && ringMesh_) {
			const int landed = UI::Scale::PileSpireLanded(count, finishAge_);
			if (landed > 0) {
				const float topY = sp.Top(landed) * p.blockBase,
				            w = std::max(
				                sp.Size(landed - 1) * .6f * p.blockBase,
				                Length(p.at + V{0, topY, 0} - p.cameraAt) * thin * .7f),
				            k = p.rush, now = finishAge_, length = BlocksPileMeteorTail * w * 2 * k;
				const V tipAt = p.at + V{0, topY, 0};
				auto glow = [&](V at, V radius, Vec color, float alpha) {
					Engine::Transform t;
					t.translate = EV(at);
					// (球のメッシュは半径 .5)
					t.scale = {radius.x * 2, radius.y * 2, radius.z * 2};
					ctx.renderer->DrawMeshInstanced(
					    sphere_, white_, t, Engine::Vector4{color.x, color.y, color.z, alpha}, "PileMeteor");
				};
				// (頭: 進む向き (上) の先が一番熱い)
				const float pulse = 1 + .08f * std::sin(now * 31);
				glow(tipAt + V{0, w * .3f, 0}, V{w * 1.4f, w * 1.f, w * 1.4f} * pulse, Vec{2.2f, 1.8f, 1.2f}, .55f * k);
				glow(tipAt + V{0, w * .1f, 0}, V{w * 2.f, w * 1.6f, w * 2.f} * pulse, Vec{1.8f, .8f, .25f}, .35f * k);
				// (尾: 下へ流れて細くなり、黄色から赤へ。少しずつ揺れる)
				for (int n = 0; n < BlocksPileMeteorPuffs; ++n) {
					const float u = (float(n) + std::fmod(now * 6, 1.f)) / float(BlocksPileMeteorPuffs);
					const float sway = w * .35f * u;
					const V at = tipAt + V{std::sin(now * 13 + float(n) * 1.7f) * sway, -u * length,
					                       std::cos(now * 11 + float(n) * 2.3f) * sway};
					const float r = w * (1.6f - .8f * u);
					const Vec c = PileMix(Vec{1.9f, 1.f, .3f}, Vec{1.2f, .2f, .06f}, u);
					glow(at, V{r, length / float(BlocksPileMeteorPuffs) * 1.6f + r * .5f, r}, c, .16f * k * (1 - u));
				}
				// (火の粉: 先のまわりから外と下へ飛び散る)
				for (int n = 0; n < BlocksPileMeteorSparks; ++n) {
					const float seedA = float(PileHash(uint32_t(n) * 31 + 7) & 1023) / 1023.f,
					            seedB = float(PileHash(uint32_t(n) * 57 + 3) & 1023) / 1023.f;
					const float phase = std::fmod(now * (1.4f + seedB) + seedA, 1.f),
					            ang = seedA * 6.2831853f + now * .3f;
					const V out{std::cos(ang), 0, std::sin(ang)};
					const V at = tipAt + out * (w * (1.4f + 3.5f * phase)) - V{0, phase * length * .8f, 0};
					const float r = w * .28f * (1 - phase);
					glow(at, V{r, r * 1.8f, r}, Vec{2.4f, 1.1f, .3f}, .8f * k * (1 - phase));
				}
			}
		}
		// 月にささったときの手ごたえ: まぶしい光・月の面に沿って広がる土けむりの輪・飛び散る月の岩と塔のかけら (2.5 秒で消える)
		const float hit = finishAge_ - (p.spireAt + p.spireTime);
		if (sp.moon && hit > 0 && hit < 2.5f && ringMesh_) {
			auto glow = [&](V at, V radius, Vec color, float alpha) {
				Engine::Transform t;
				t.translate = EV(at);
				t.scale = {radius.x * 2, radius.y * 2, radius.z * 2};
				ctx.renderer->DrawMeshInstanced(
				    sphere_, white_, t, Engine::Vector4{color.x, color.y, color.z, alpha}, "PileMeteor");
			};
			const float w = sp.Size(sp.Layers() - 1) * p.blockBase, moonR = BlocksPileMoonRadiusM * p.meter;
			const float contactY = sp.Top(sp.blocks) * p.blockBase - w * BlocksPileMoonSink;
			const V contact = p.at + V{0, contactY, 0};
			// (光: 一瞬大きく光って、すぐ消える)
			if (hit < .6f) {
				const float k = 1 - hit / .6f;
				glow(contact, V{1, .7f, 1} * (w * (2.5f + 9 * hit)), Vec{4.f, 3.6f, 3.f}, k * k);
			}
			// (土けむり: 月の下の面に沿って (遠いほど上がる)、ぶつかった所から外へ広がる)
			for (int n = 0; n < BlocksPileImpactDust; ++n) {
				const float ang = 6.2831853f * (float(n) + .5f) / float(BlocksPileImpactDust),
				            spread = w * (1.5f + 14 * std::pow(std::min(hit, 2.f) / 2, .55f)) *
				                     (.85f + .3f * float(PileHash(uint32_t(n) + 5) & 255) / 255.f);
				const V at = contact +
				             V{std::cos(ang) * spread, spread * spread / (2 * moonR) - w * .2f, std::sin(ang) * spread};
				const float r = w * (.9f + hit * 1.2f);
				glow(at, V{r, r * .6f, r}, Vec{1.1f, 1.f, .92f}, .38f * (1 - hit / 2.5f));
			}
			// (かけら: 外へ、月から離れる向き (下) へ飛ぶ。だんだん遅くなり、小さくなって消える)
			for (int n = 0; n < BlocksPileImpactChunks; ++n) {
				uint32_t s = PileHash(uint32_t(n) * 977 + 13);
				const float ang = PileRand(s) * 6.2831853f, out = .6f + PileRand(s) * 1.4f,
				            down = .2f + PileRand(s) * 1.1f, speed = w * (6 + PileRand(s) * 10),
				            size = w * (.12f + PileRand(s) * .25f);
				const float travel = speed * (1 - std::exp(-hit * 1.8f)) / 1.8f;
				const V dir = Unit(V{std::cos(ang) * out, -down, std::sin(ang) * out});
				const V at = contact + dir * travel;
				const float half = size * std::max(0.f, 1 - hit / 2.5f);
				const bool block = n % 4 == 0;
				const Engine::Vector4 c = block ? BlockColor(BlockType::Normal, uint32_t(n) * 7)
				                                : Engine::Vector4{.62f + PileRand(s) * .12f, .61f, .6f, 1};
				cube(at, V{half, half * (.7f + PileRand(s) * .6f), half}, c);
			}
		}
	}
}

// 結果のカメラ: 山の南西から、山の上の方を見る。山が高くなるほど離れて上る (積み木の街の塔や橋や丘が下へ遠ざかる)。
// 山は画面の右寄り (左に記録の札があるので)。積み終わったら、ゆっくり山のまわりを回る
void ChronoSystem::BlocksPileCamera(float dt, V& wanted, V& view) {
	auto& p = pile_;
	if (!p.active)
		return;
	const int count = BlocksPileCount();
	if (finishAge_ > UI::Scale::PileCompareAt(count))
		p.orbit += dt * BlocksPileOrbit;
	// (高さ・裾の広さは TickBlocksPile でなめらかにしてある。大きさが何倍にも変わるので、位置ではなくこれらから作る)
	// (殻を積む間は、山全体が画面に収まるまで離れる。近いと大きな積み木が次々に動いて目が疲れる)
	float away = 1;
	if (!p.shells.empty()) {
		const float k = std::clamp((finishAge_ - p.shells[0].at + .5f) / 1.5f, 0.f, 1.f);
		away = 1 + BlocksPileShellAway * k * k * (3 - 2 * k);
	}
	float d = (p.span * BlocksPileNear + p.top * BlocksPileAway) * away;
	const float yaw = BlocksPileYaw + p.orbit;
	V look = p.at + V{0, p.top * .55f, 0};
	float rise = BlocksPileRise, shift = BlocksPileShift;
	// (地球を映す引きの始まりに使う、山のカメラ)
	struct Shot {
		float d;
		V look;
		float rise, shift;
	};
	const Shot base{d, look, rise, shift};
	// (月へ伸びる塔を積む間は、塔の先を追う。離れ方は先の高さに比べた割合で、何倍にも変わるので対数でつなぐ)
	if (p.follow > 0 && p.tip > 0) {
		const float tipD = std::max(d * .5f, p.tip * BlocksPileTipAway);
		d = std::exp(std::log(d) + (std::log(tipD) - std::log(d)) * p.follow);
		// (塔の先 (隕石の頭) を画面の真ん中より少し上に。見下ろしを浅くして、下へ流れる尾も映す)
		look = look + (p.at + V{0, p.tip + tipD * .2f, 0} - look) * p.follow;
		rise += (.16f - rise) * p.follow;
		if (p.spire.moon) {
			auto smooth = [](float k) {
				k = std::clamp(k, 0.f, 1.f);
				return k * k * (3 - 2 * k);
			};
			const float end = p.spireAt + p.spireTime, topBlock = p.spire.Size(p.spire.Layers() - 1) * p.blockBase,
			            moonView = BlocksPileMoonRadiusM * p.meter * BlocksPileMoonView;
			// (月にとどく前: 塔の先と月の下の面の間が画面に収まるまで離れる。月の下の面が上から近づいてくる)
			const float bottom = p.spire.Top(p.spire.blocks) * p.blockBase - topBlock * BlocksPileMoonSink,
			            gap = std::max(0.f, bottom - p.tip),
			            a = smooth(
			                std::log(BlocksPileMoonApproach * moonView / std::max(gap, 1.f)) / std::log(4.f) + 1);
			// (横から見る。上から見下ろすと月が画面の上へ外れる)
			d = std::exp(std::log(d) + (std::log(gap * 1.3f + moonView) - std::log(d)) * a);
			look = look + (p.at + V{0, p.tip + gap * .55f, 0} - look) * a;
			rise += (.04f - rise) * a;
			p.approach = a;
			// (とどいたら: 塔が月にささる所を真横から。月の下の面の弧が画面の真ん中より少し上、その上を月が埋める。塔は画面のまん中)
			const float m = smooth((finishAge_ - end + .2f) / 1.2f);
			d = std::exp(std::log(d) + (std::log(moonView) - std::log(d)) * m);
			look = look + (p.at + V{0, bottom - moonView * .1f, 0} - look) * m;
			rise += (0 - rise) * m;
			shift += (0 - shift) * m;
			// (ささった瞬間、カメラがどんと揺れて、すぐおさまる)
			const float hit = finishAge_ - end;
			if (hit > 0) {
				const float amp = d * BlocksPileImpactShake * std::exp(-hit * 5);
				const V shake{std::sin(hit * 53), std::sin(hit * 41 + 1) * 1.3f, std::cos(hit * 47)};
				look = look + shake * amp;
			}
		}
	}
	// 地球を映す引き: 塔が伸びるのと一緒に、山のカメラ (base) から地球のほぼ全体が見える所 (whole) まで離れていき、
	// 見えそうになったら、止まらずに塔の先を追うカメラへ寄る。どれも塔の先の高さで決めるので、伸びる速さとカメラがそろう
	if (p.spire.blocks > 0 && p.tip > 0) {
		// (対数で、高さ from から to までのどこか)
		auto along = [&](float from, float to) {
			return std::clamp(std::log(p.tip / p.meter / from) / std::log(to / from), 0.f, 1.f);
		};
		// 距離は対数で、見る所は離れた距離と同じ割合で移す (見る所だけ先に動くと、山や塔の先が画面から外れる)
		auto blend = [](const Shot& x, const Shot& y, float k) {
			const float at = std::exp(std::log(x.d) + (std::log(y.d) - std::log(x.d)) * k),
			            share = std::abs(y.d - x.d) > 1e-3f * x.d ? (at - x.d) / (y.d - x.d) : k;
			return Shot{
			    at, x.look + (y.look - x.look) * share, x.rise + (y.rise - x.rise) * k,
			    x.shift + (y.shift - x.shift) * k};
		};
		const float foot = p.spire.base * p.blockBase, out = along(foot / p.meter, BlocksPileEarthFull),
		            in = along(BlocksPileEarthLeave[0], BlocksPileEarthLeave[1]),
		            // (遠くまで伸びない塔は、寄らずに地球と塔の全体を映したまま終わる: 「地球がまるく見えた！」)
		    last = p.spire.Top(p.spire.blocks) * p.blockBase / p.meter,
		            close = last > BlocksPileEarthStay ? in * in * (3 - 2 * in) : 0.f;
		if (close < 1) {
			// (一番近い所から映す: 塔の先を画面の上の決めた所に、地球の下の端を画面の下の決めた所に置く。
			// 寄っていく塔では、地球の下の端が少し切れるまで近づく)
			// (塔の先を置く所は、限り (BlocksPileEarthTip) より少し下から始める。限りちょうどにすると、伸び始めに一気に引いてしまう)
			const float tipY = p.at.y + p.tip, low = BlocksPileEarthLow[last > BlocksPileEarthStay ? 1 : 0],
			            tipAt = BlocksPileEarthTip * (.45f + .4f * out),
			            whole = (tipY - (p.groundY - p.earth * 2)) / (tipAt + low);
			const V globe{battle_.arenaAt.x, tipY - whole * tipAt, battle_.arenaAt.z};
			const Shot full{whole, globe, BlocksPileEarthRise, BlocksPileEarthShift};
			// (塔の先が上の帯の文字に隠れないよう、足りなければ早めに引く。始まりは山のカメラのまま (跳ねない))
			auto high = [&](const Shot& shot, float tip) { return (p.at.y + tip - shot.look.y) / shot.d; };
			const float most = BlocksPileEarthTip + std::max(0.f, high(base, foot) - BlocksPileEarthTip) * (1 - out);
			float pull = out;
			if (high(blend(base, full, pull), p.tip) > most) {
				float hi = 1;
				for (int i = 0; i < 14; ++i) {
					const float mid = (pull + hi) * .5f;
					(high(blend(base, full, mid), p.tip) > most ? pull : hi) = mid;
				}
				pull = hi;
			}
			const Shot shot = blend(blend(base, full, pull), Shot{d, look, rise, shift}, close);
			d = shot.d;
			look = shot.look;
			rise = shot.rise;
			shift = shot.shift;
		}
	}
	p.nearClip = std::max(.05f, d * .01f);
	// (奥の限りは遠くの雲や地球の丸みまで。奥行きの細かさは手前の面でほぼ決まる)
	p.farClip = std::max(2000.f, d * 3000);
	const V dir = Unit(V{std::sin(yaw), rise, -std::cos(yaw)});
	V cam = look + dir * d;
	const V forward = Unit(look - cam), right = Unit(V{forward.z, 0, -forward.x});
	look = look - right * (d * shift);
	cam = cam - right * (d * shift);
	p.cameraAt = cam;
	p.cameraLook = look;
	p.cameraReady = true;
	wanted = p.cameraAt;
	view = Unit(p.cameraLook - p.cameraAt);
}

} // namespace Game
