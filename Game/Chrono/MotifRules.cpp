// MotifRules.cpp
// 3 つの物に合う姿の型紙を選び、型紙の場所に当てはめる。
#include "MotifRules.h"

namespace Game::Chrono {

MotifItem
    PrepareMotifItem(const std::vector<Motif>& motifs, const ItemProfile& profile, std::array<FuseTrait, 2> traits) {
	MotifItem item;
	item.profile = &profile;
	item.traits = traits;
	item.sensitive = std::find(profile.tags.begin(), profile.tags.end(), "配慮") != profile.tags.end();
	for (const auto& m : motifs) {
		float score = 0;
		for (const auto& t : profile.tags)
			if (auto found = m.tagFit.find(t); found != m.tagFit.end())
				score += found->second;
		item.tagScore.push_back(score);
	}
	return item;
}

float MotifSlotFit(const MotifSlot& slot, const ItemProfile& p, int sizeRank) {
	float fit = slot.shapeFit[size_t(p.shape)];
	if (p.Has(ItemHasHandle))
		fit += slot.handle;
	if (p.Has(ItemUpright))
		fit += slot.upright;
	if (p.Has(ItemHasHole))
		fit += slot.hole;
	return fit + MotifSizeWeight * (1 - float(std::abs(sizeRank - int(slot.size))) * .5f);
}

uint32_t MotifHash(uint32_t a, uint32_t b) {
	uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u + (a << 6) + (a >> 2));
	h ^= h >> 15;
	h *= 0x2C1B3C6Du;
	h ^= h >> 12;
	return h;
}

MotifChoice ChooseMotif(const std::vector<Motif>& motifs, const std::array<const MotifItem*, 3>& items, uint32_t seed) {
	// (作る画面で物がまだ 3 つそろっていないときは、無い物を nullptr で渡す。無い物は枠に入れず、減点もしない。
	//  型紙を使わない下限 MotifFallbackScore も使わない: 1 つ目から同じ作り方の形を見せて、物を足すたびに形が育つように)
	int present = 0;
	for (const auto* it : items)
		present += it != nullptr;
	// 3 つの中での大きさの順 (同じなら並べた順)
	std::array<int, 3> rank{};
	for (int i = 0; i < 3; ++i)
		for (int j = 0; j < 3; ++j)
			if (j != i && items[size_t(i)] && items[size_t(j)] &&
			    (items[size_t(j)]->profile->realSize < items[size_t(i)]->profile->realSize ||
			     (items[size_t(j)]->profile->realSize == items[size_t(i)]->profile->realSize && j < i)))
				++rank[size_t(i)];
	FuseLevels lv{};
	for (const auto* it : items)
		for (FuseTrait t : it ? it->traits : std::array<FuseTrait, 2>{FuseTrait::Count, FuseTrait::Count})
			if (t != FuseTrait::Count)
				++lv[size_t(t)];
	MotifChoice best;
	for (size_t m = 0; m < motifs.size(); ++m) {
		const auto& motif = motifs[m];
		float trait = 0, tag = 0;
		for (int t = 0; t < FuseTraitCount; ++t)
			trait += motif.traitFit[size_t(t)] * float(lv[size_t(t)]);
		trait /= 3;
		for (const auto* it : items)
			if (it)
				tag += it->tagScore[m];
		tag /= 3;
		const int slots = int(motif.slots.size());
		// 物ごとの枠の合い方
		std::array<std::array<float, 8>, 3> fit{};
		for (int i = 0; i < 3; ++i)
			for (int s = 0; s < std::min(slots, 8) && items[size_t(i)]; ++s)
				fit[size_t(i)][size_t(s)] =
				    MotifSlotFit(motif.slots[size_t(s)], *items[size_t(i)]->profile, rank[size_t(i)]);
		const float jitter = float(MotifHash(seed, uint32_t(m)) & 1023) / 1023.f * .01f;
		for (int a = -1; a < slots; ++a)
			for (int b = -1; b < slots; ++b)
				for (int c = -1; c < slots; ++c) {
					const std::array<int, 3> pick{a, b, c};
					if ((a >= 0 && (a == b || a == c)) || (b >= 0 && b == c))
						continue;
					float shape = 0;
					bool ok = true;
					std::array<bool, 8> used{};
					for (int i = 0; i < 3; ++i) {
						const int s = pick[size_t(i)];
						if (!items[size_t(i)]) {
							ok = s < 0;
							if (!ok)
								break;
							continue;
						}
						if (s < 0) {
							if (!items[size_t(i)]->sensitive)
								shape -= MotifUnusedPenalty;
							continue;
						}
						if (items[size_t(i)]->sensitive || s >= 8) {
							ok = false;
							break;
						}
						used[size_t(s)] = true;
						shape += fit[size_t(i)][size_t(s)];
						if (i == 0 && motif.slots[size_t(s)].main)
							shape += MotifOrderBonus;
					}
					if (!ok)
						continue;
					for (int s = 0; s < std::min(slots, 8); ++s)
						if (!used[size_t(s)])
							shape -= motif.slots[size_t(s)].emptyPenalty;
					const float score = shape + MotifTraitWeight * trait + MotifTagWeight * tag + jitter;
					if (score > best.score) {
						best.motif = int(m);
						best.slotOf = pick;
						best.score = score;
						best.shape = shape;
						best.trait = trait;
						best.tag = tag;
					}
				}
	}
	if (present == 3 && best.score < MotifFallbackScore)
		best.motif = -1;
	return best;
}

} // namespace Game::Chrono
