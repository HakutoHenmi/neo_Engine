// Engine/UnicodeUtils.h
// UTF-8 文字列から Unicode コードポイントへの変換ユーティリティ
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace Engine {

// UTF-8 文字列から次の1文字（コードポイント）を取得する
// str: UTF-8 文字列の先頭ポインタ
// end: 文字列の終端ポインタ
// outCodepoint: 取得したコードポイントを格納
// 戻り値: 次の文字の先頭ポインタ
const char* Utf8NextCodepoint(const char* str, const char* end, uint32_t& outCodepoint);

// UTF-8 文字列を全コードポイントのベクタに変換
std::vector<uint32_t> Utf8ToCodepoints(const std::string& utf8);

} // namespace Engine
