// Matrix4x4.h
#pragma once
#include <DirectXMath.h>
#include <cmath>
using namespace DirectX;

namespace Engine {

// 2 次元のベクトル
struct Vector2 {
	float x, y;
};

// 3 次元のベクトル (足し算・引き算・掛け算の演算子つき)
struct Vector3 {
	float x, y, z;

	// 加算
	Vector3 operator+(const Vector3& v) const {
		return {x + v.x, y + v.y, z + v.z};
	}
	Vector3& operator+=(const Vector3& v);

	// 減算
	Vector3 operator-(const Vector3& v) const {
		return {x - v.x, y - v.y, z - v.z};
	}
	Vector3& operator-=(const Vector3& v);

	// スカラー倍
	Vector3 operator*(float s) const {
		return {x * s, y * s, z * s};
	}
	Vector3& operator*=(float s);

	// スカラー除算
	Vector3 operator/(float s) const {
		return {x / s, y / s, z / s};
	}
};

// 4 次元のベクトル (色や同次座標に使う)
struct Vector4 {
	float x, y, z, w;
};

// 4x4 の行列と、拡大・回転・移動・射影の行列を作る関数
class Matrix4x4 {
public:
	float m[4][4]{};

	static Matrix4x4 Identity();

	static Matrix4x4 MakeScaleMatrix(const Vector3& s);

	static Matrix4x4 MakeTranslateMatrix(const Vector3& t);

	static Matrix4x4 MakeRotateXYZMatrix(const Vector3& r);

	static Matrix4x4 Multiply(const Matrix4x4& a, const Matrix4x4& b);

	static Matrix4x4 PerspectiveFov(float fovY, float aspect, float nearZ, float farZ) {
		return FromXM(XMMatrixPerspectiveFovLH(fovY, aspect, nearZ, farZ));
	}

	static Matrix4x4 MakeAffineMatrix(const Vector3& s, const Vector3& r, const Vector3& t);

	static Matrix4x4 Inverse(const Matrix4x4& m);

private:
	static Matrix4x4 FromXM(FXMMATRIX xm);
	static XMMATRIX ToXM(const Matrix4x4& m) {
		return XMLoadFloat4x4(reinterpret_cast<const XMFLOAT4X4*>(&m));
	}
};

// ========================================
// Vector3用のNormalize関数（非メンバ関数）
// ========================================
Vector3 Normalize(const Vector3& v);

//線形補間
inline Vector3 Lerp(const Vector3& a, const Vector3& b, float t) {
	return Vector3{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
}

// プリズム反射（Reflect＋45度方向ずらす例）
Vector3 Prizm(const Vector3& dir, const Vector3& normal);

// 内積
inline float Dot(const Vector3& a, const Vector3& b) {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline Vector3 Cross(const Vector3& a, const Vector3& b) {
	return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

Matrix4x4 MakeRotateAxisAngle(const Vector3& axis, float angle);

Vector3 TransformNormal(const Vector3& v, const Matrix4x4& m);

Vector3 TransformCoord(const Vector3& v, const Matrix4x4& m);

// 方向ベクトルからオイラー角（X,Y,Z軸回転）を計算する（Z軸が正面の場合）
Vector3 LookRotation(const Vector3& direction, const Vector3& up = {0.0f, 1.0f, 0.0f});

} // namespace Engine