// ModelShared.h
// モデルの読み込み (Model*.cpp) で使う、画像の読み込みとスキンの重みの正規化。
#pragma once
#include "Model.h"
#include "StaticLod.h"
#include "Renderer.h"
#include "../Core/WindowDX.h"
#include "../Core/PathUtils.h"
#include <fstream>
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <map>
#include <vector>

#include "d3dx12.h"
#include <DirectXTex.h>
#include "../Core/NetworkProfiler.h"

// Assimp のヘッダー
#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

#include <ufbx.h>

namespace Engine {

// モデルの色の画像を読む。隣に同じ名前の .dds (Release パッケージで BCn に圧縮した物) があればそちらを使う。
// 16 ビットの PNG は 8 ビットにして、ほかの画像と同じく sRGB として扱う
bool LoadModelImage(const std::filesystem::path& path, ScratchImage& out);
// スキンの重みを頂点ごとに合計 1 にする (読み込みの最後に呼ぶ。中身は ModelUfbx.cpp)
void NormalizeSkinWeights(ModelData& modelData);

} // namespace Engine
