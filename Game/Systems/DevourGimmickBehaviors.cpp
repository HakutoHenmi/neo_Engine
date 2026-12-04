// DevourGimmickBehaviors.cpp
// ギミックに乗り終わるときの、体を置く位置。
#include "DevourGimmickBehaviors.h"

namespace Game {

auto ChronoSystem::GimmickRideStep::Settle(V to) const -> V {
	V at = Lerp(ride.from, to, form);
	at.y = to.y + 1.25f;
	return at;
}

} // namespace Game
