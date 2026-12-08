// 結果の積み木の山: 月へ伸びる塔の先の隕石の炎 (ChallengeBlocksPile.cpp)。球を加算で重ね、縁ほど薄くしてぼんやり光らせる。
// 色は頂点の色 (HDR。1 より明るいとブルームで光る)、濃さは a
cbuffer CBFrame : register(b0) {
    row_major float4x4 view; row_major float4x4 proj; row_major float4x4 viewProj;
    float3 cameraPos; float time;
};
struct PSIn {
    float4 pos : SV_POSITION; float3 worldPos : TEXCOORD0;
    float3 normal : TEXCOORD1; float2 uv : TEXCOORD2; float4 color : COLOR0;
};
float4 main(PSIn i) : SV_TARGET {
    float facing = saturate(abs(dot(normalize(i.normal), normalize(cameraPos - i.worldPos))));
    // (ちらつき: 球の上下で波打つ)
    float flicker = .82 + .18 * sin(time * 37 + i.uv.y * 23 + i.uv.x * 11);
    return float4(i.color.rgb, pow(facing, 1.8) * i.color.a * flicker);
}
