#pragma once
#include <algorithm>
#include <cmath>
namespace Engine {
// 保存された個数は従来どおり 60 Hz あたりの意味を保つ。ソルバーの時間の上限に合わせる。
int AccumulateFluidEmission(int referenceCount, float dt, float& remainder);
int LimitFluidEmission(int count, int limit, int& emitted);
} // namespace Engine
