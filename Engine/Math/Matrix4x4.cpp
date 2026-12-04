// Matrix4x4.cpp
// 行列の基本の計算 (単位行列・逆行列・拡大・回転・移動・アフィン変換・向き)。
#include "Matrix4x4.h"

namespace Engine {

auto Vector3::operator+=(const Vector3& v) -> Vector3& {
	x += v.x;
	y += v.y;
	z += v.z;
	return *this;
}

auto Vector3::operator-=(const Vector3& v) -> Vector3& {
	x -= v.x;
	y -= v.y;
	z -= v.z;
	return *this;
}

auto Vector3::operator*=(float s) -> Vector3& {
	x *= s;
	y *= s;
	z *= s;
	return *this;
}

auto Matrix4x4::Identity() -> Matrix4x4 {
	Matrix4x4 mat{};
	for (int i = 0; i < 4; i++)
		mat.m[i][i] = 1.0f;
	return mat;
}

auto Matrix4x4::MakeScaleMatrix(const Vector3& s) -> Matrix4x4 {
	XMMATRIX xm = XMMatrixScaling(s.x, s.y, s.z);
	return FromXM(xm);
}

auto Matrix4x4::MakeTranslateMatrix(const Vector3& t) -> Matrix4x4 {
	XMMATRIX xm = XMMatrixTranslation(t.x, t.y, t.z);
	return FromXM(xm);
}

auto Matrix4x4::MakeRotateXYZMatrix(const Vector3& r) -> Matrix4x4 {
	XMMATRIX xm = XMMatrixRotationRollPitchYaw(r.x, r.y, r.z);
	return FromXM(xm);
}

auto Matrix4x4::Multiply(const Matrix4x4& a, const Matrix4x4& b) -> Matrix4x4 {
	XMMATRIX ma = ToXM(a);
	XMMATRIX mb = ToXM(b);
	return FromXM(XMMatrixMultiply(ma, mb));
}

auto Matrix4x4::MakeAffineMatrix(const Vector3& s, const Vector3& r, const Vector3& t) -> Matrix4x4 {
	XMMATRIX xm = XMMatrixScaling(s.x, s.y, s.z) * XMMatrixRotationRollPitchYaw(r.x, r.y, r.z) *
	              XMMatrixTranslation(t.x, t.y, t.z);
	return FromXM(xm);
}

auto Matrix4x4::Inverse(const Matrix4x4& m) -> Matrix4x4 {
	XMMATRIX xm = ToXM(m);
	XMVECTOR det;
	return FromXM(XMMatrixInverse(&det, xm));
}

auto Matrix4x4::FromXM(FXMMATRIX xm) -> Matrix4x4 {
	Matrix4x4 out;
	XMStoreFloat4x4(reinterpret_cast<XMFLOAT4X4*>(&out), xm);
	return out;
}

Vector3 Normalize(const Vector3& v) {
	float mag = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
	if (mag > 0.0001f) {
		return {v.x / mag, v.y / mag, v.z / mag};
	}
	return {0, 0, 0};
}

Vector3 Prizm(const Vector3& dir, const Vector3& normal) {
	// まず通常の反射
	float dot = dir.x * normal.x + dir.y * normal.y + dir.z * normal.z;
	Vector3 r = {dir.x - 2 * dot * normal.x, dir.y - 2 * dot * normal.y, dir.z - 2 * dot * normal.z};

	// Y軸方向に45度回転
	float s = std::sin(XMConvertToRadians(45.0f));
	float c = std::cos(XMConvertToRadians(45.0f));
	Vector3 rotated = {r.x * c - r.z * s, r.y, r.x * s + r.z * c};
	return Normalize(rotated);
}

Matrix4x4 MakeRotateAxisAngle(const Vector3& axis, float angle) {
	using namespace DirectX;
	// 正規化した軸で回転行列を作る
	XMVECTOR ax = XMVector3Normalize(XMLoadFloat3(reinterpret_cast<const XMFLOAT3*>(&axis)));
	XMMATRIX xm = XMMatrixRotationAxis(ax, angle);
	Matrix4x4 out{};
	XMStoreFloat4x4(reinterpret_cast<XMFLOAT4X4*>(&out), xm);
	return out;
}

Vector3 TransformNormal(const Vector3& v, const Matrix4x4& m) {
	// 平行移動成分は加えない（法線／方向ベクトル用）
	return {
	    v.x * m.m[0][0] + v.y * m.m[1][0] + v.z * m.m[2][0], v.x * m.m[0][1] + v.y * m.m[1][1] + v.z * m.m[2][1],
	    v.x * m.m[0][2] + v.y * m.m[1][2] + v.z * m.m[2][2]};
}

Vector3 TransformCoord(const Vector3& v, const Matrix4x4& m) {
	float w = v.x * m.m[0][3] + v.y * m.m[1][3] + v.z * m.m[2][3] + m.m[3][3];
	return {
	    (v.x * m.m[0][0] + v.y * m.m[1][0] + v.z * m.m[2][0] + m.m[3][0]) / w,
	    (v.x * m.m[0][1] + v.y * m.m[1][1] + v.z * m.m[2][1] + m.m[3][1]) / w,
	    (v.x * m.m[0][2] + v.y * m.m[1][2] + v.z * m.m[2][2] + m.m[3][2]) / w};
}

Vector3 LookRotation(const Vector3& direction, const Vector3& up) {
	using namespace DirectX;
	XMVECTOR dir = XMVector3Normalize(XMLoadFloat3(reinterpret_cast<const XMFLOAT3*>(&direction)));
	if (XMVectorGetX(XMVector3LengthSq(dir)) < 1e-6f)
		return {0, 0, 0};

	XMVECTOR upVec = XMVector3Normalize(XMLoadFloat3(reinterpret_cast<const XMFLOAT3*>(&up)));

	// もし方向ベクトルが真上や真下を向いている場合の特例処理
	if (std::abs(XMVectorGetX(XMVector3Dot(dir, upVec))) > 0.999f) {
		upVec = XMVectorSet(0.0f, 0.0f, 1.0f, 0.0f); // 上方向の代わり
	}

	XMVECTOR right = XMVector3Normalize(XMVector3Cross(upVec, dir));
	XMVECTOR realUp = XMVector3Normalize(XMVector3Cross(dir, right));

	XMFLOAT4X4 rotMat;
	XMStoreFloat4x4(&rotMat, XMMatrixIdentity());
	rotMat._11 = XMVectorGetX(right);
	rotMat._12 = XMVectorGetY(right);
	rotMat._13 = XMVectorGetZ(right);
	rotMat._21 = XMVectorGetX(realUp);
	rotMat._22 = XMVectorGetY(realUp);
	rotMat._23 = XMVectorGetZ(realUp);
	rotMat._31 = XMVectorGetX(dir);
	rotMat._32 = XMVectorGetY(dir);
	rotMat._33 = XMVectorGetZ(dir);

	// 回転テンソルからオイラー角（Pitch, Yaw, Roll）への変換
	float pitch = std::asin(-rotMat._32);
	float yaw = 0.0f;
	float roll = 0.0f;

	if (std::cos(pitch) > 1e-4f) {
		yaw = std::atan2(rotMat._31, rotMat._33);
		roll = std::atan2(rotMat._12, rotMat._22);
	} else {
		yaw = std::atan2(-rotMat._13, rotMat._11);
		roll = 0.0f;
	}

	return {pitch, yaw, roll};
}

} // namespace Engine
