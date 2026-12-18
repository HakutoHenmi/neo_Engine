// FluidSimSetup.hlsli
// FluidSimCS.hlsl の前半: 粒子と格子のバッファ・定数バッファ・定数と補助の関数、
// 粒子を出す (Emit) カーネルと、離れた流体を扱うカーネル。

#include "FluidMaterial.hlsli"
struct Particle {
    float3 position; float density;
    float3 velocity; float pressure;
    float4 color;
    float type; float3 pad;
};

struct AABB {
    float3 min; float pad0;
    float3 max; float pad1;
};

RWStructuredBuffer<Particle> Particles : register(u0);
RWStructuredBuffer<uint> GridCount : register(u1);
RWStructuredBuffer<uint> GridOffset : register(u2);
RWStructuredBuffer<Particle> SortedParticles : register(u3);
RWStructuredBuffer<uint> OriginalIndices : register(u4);
RWStructuredBuffer<float4> PreviousPositions : register(u5);
RWStructuredBuffer<Particle> SolverOutput : register(u6);
StructuredBuffer<AABB> AABBs : register(t0);

cbuffer CBCompute : register(b0) {
    float dt;
    uint emitCursor;
    uint emitCount;
    uint maxParticles;
    float3 emitPos; float emitType;
    float3 emitDir; uint emitStartIndex;
    float4 emitColor;
    float3 corePos; float coreAttraction;
    uint emitEndIndex; float3 pad3;
    float3 coreScale; float coreFlowSpeed;
    float3 coreForward; float coreMode;
    uint aabbCount; float3 pad6;
    
    // デコイ用
    float3 decoyPos; float decoyAttraction;
    float3 decoyScale; float pad7;
    float3 decoyForward; float pad8;
}

#include "FluidMorph.hlsli"

// 疑似乱数ジェネレーター
float hash(uint n) {
    n = (n << 13U) ^ n;
    n = n * (n * n * 15731U + 789221U) + 1376312589U;
    return float(n & uint(0x7fffffffU)) / float(0x7fffffff);
}

// 消火栓の水が面に当たったとき。衝突で法線方向の勢いが、面に沿って扇形に
// 広がる薄い膜になり (かすめるときは狭い前向きの扇、正面からは円全体)、
// しずくの冠を跳ね上げる。
// すでに膜になっている水は、薄膜の抵抗を受けて滑るだけ。
float3 HydrantImpact(float3 velocity,float3 normal,uint seed,float step){
    float normalSpeed=-dot(velocity,normal);
    float3 tangent=velocity+normal*normalSpeed;
    float sliding=length(tangent);
    if(normalSpeed<3)return tangent*pow(.92f,step*60);
    float3 dir=sliding>.01f?tangent/sliding:normalize(cross(normal,abs(normal.y)<.9f?float3(0,1,0):float3(1,0,0)));
    float headOn=normalSpeed/(normalSpeed+sliding);
    float angle=(hash(seed)*2-1)*lerp(.5f,3.14159f,saturate(headOn*1.6f));
    float3 spread=dir*cos(angle)+cross(normal,dir)*sin(angle);
    float3 result=spread*(sliding*.4f+normalSpeed*.35f)*(.45f+.55f*hash(seed+1U));
    if(hash(seed+2U)<.2f)result+=normal*(normalSpeed*(.15f+.25f*hash(seed+3U))+1.5f);
    return result;
}

// 坂の町の放水の地面の高さの表 (AABBs[aabbCount] が見出し: min = (原点 x, 原点 z, 1 マスの幅)、pad0 = 1 辺のマスの数。
// その後ろに高さを 8 個ずつ詰めてある)。高さはマスの中心の値で、その間は直線で補う。slope は高さの傾き
float HydrantTerrainCell(uint n,uint x,uint z){
    uint index=z*n+x;AABB e=AABBs[aabbCount+1+index/8];uint c=index%8;
    return c==0?e.min.x:c==1?e.min.y:c==2?e.min.z:c==3?e.pad0:c==4?e.max.x:c==5?e.max.y:c==6?e.max.z:e.pad1;
}
bool HydrantTerrain(float3 p,out float height,out float2 slope){
    height=0;slope=0;AABB head=AABBs[aabbCount];uint n=(uint)head.pad0;float cell=max(head.min.z,1e-3f);
    float2 g=(p.xz-head.min.xy)/cell-.5f;
    if(n<2||g.x<0||g.y<0||g.x>=float(n-1)||g.y>=float(n-1))return false;
    uint2 c=(uint2)g;float2 f=g-float2(c);
    float h00=HydrantTerrainCell(n,c.x,c.y),h10=HydrantTerrainCell(n,c.x+1,c.y),h01=HydrantTerrainCell(n,c.x,c.y+1),h11=HydrantTerrainCell(n,c.x+1,c.y+1);
    height=lerp(lerp(h00,h10,f.x),lerp(h01,h11,f.x),f.y);
    slope=float2(lerp(h10-h00,h11-h01,f.y),lerp(h01-h00,h11-h10,f.x))/cell;
    return true;
}

// ==========================================
// Pass 0: Emit (パーティクル放出)
// ==========================================
[numthreads(64, 1, 1)]
void Emit(uint3 DTid : SV_DispatchThreadID) {
    uint localIndex = DTid.x;
    if (localIndex >= emitCount) return;
    
    if (emitCount > 0) {
        uint range = emitEndIndex - emitStartIndex;
        if (range == 0) return;
        
        uint i = emitStartIndex + ((emitCursor - emitStartIndex + localIndex) % range);
        if (i < maxParticles) {
            Particle p = Particles[i];
            
            // 乱数で散らす (-1.0 ～ 1.0)
            float rx = (hash(i * 123) - 0.5f) * 2.0f;
            float ry = (hash(i * 456) - 0.5f) * 2.0f;
            float rz = (hash(i * 789) - 0.5f) * 2.0f;
            
            bool isLostSlime = (emitType > 2.5f && emitType < 3.5f);
            bool isSlime = (emitType < 0.5f || (emitType > 1.5f && emitType < 2.5f) || isLostSlime);
            
            // 同一座標の粒子で圧力が発散しないよう、初期位置をばらけさせる。
            float3 randVec = float3(rx, ry, rz);
            if (isSlime && length(randVec) > 0.01f) {
                // 密度の射影の前に、スライムを球の中に広げる。
                float rDist = pow(hash(i * 999), 0.3333f);
                randVec = normalize(randVec) * rDist;
                if (emitType<0.5f) {
                    // 立体角を一様にする: ランダムな立方体の点を正規化すると、
                    // 静止時の分布が対角方向に偏る。
                    float polar=1.0f-2.0f*hash(i*456U+19U);
                    float azimuth=6.283185307f*hash(i*123U+71U);
                    float ring=sqrt(max(0.0f,1-polar*polar));
                    randVec=float3(ring*cos(azimuth),polar,ring*sin(azimuth))*rDist;
                }
            }
            
            // プレイヤーの粒子数の 1.5 倍で、静止時の体積もおよそ 1.5 倍。
            float offsetScale = emitType<0.5f ? PLAYER_REST_RADIUS : (isSlime ? 1.5f : 0.4f);
            float3 localOffset = randVec * offsetScale;
            p.position = emitPos + localOffset;
            
            // 速度もランダムに
            float velScale = isSlime ? 5.0f : 2.0f;
            p.velocity = emitDir * 5.0f + randVec * velScale;
            if (!isSlime) {
                // 密集したランダムな球ではなく、粒子を並べた流れの板を放出する。個数を増やすと
                // 重なりや圧力が増えるのではなく、ノズルが広がる。
                float3 flow=emitDir*5.0f;
                float speed=length(flow);
                float3 along=speed>0.01f ? flow/speed : float3(0,-1,0);
                float3 across=normalize(cross(along,abs(along.y)<0.9f ? float3(0,1,0) : float3(1,0,0)));
                float3 tangent=cross(along,across);
                float slabLength=max(speed*max(dt,1e-4f),0.01f);
                uint side=max(1U,(uint)ceil(sqrt((float)emitCount*0.20f/slabLength)));
                uint perLayer=side*side;
                uint slot=emitCursor-emitStartIndex+localIndex,lane=slot%perLayer;
                // 粒子あたりの面積を保ったひまわり状の配置で、流れの断面を円盤にする。
                // 層ごとに回転させ、噴流に沿って渦巻きの腕が見えないようにする。
                float discRadius=(float)side*0.20f*0.5641896f;
                if(emitType>1.05f&&emitType<1.15f&&pad6.y>0)discRadius=pad6.y;
                float angle=(float)lane*2.399963f+(float)(slot/perLayer)*1.618034f;
                float2 plane=float2(cos(angle),sin(angle))*discRadius*sqrt(((float)lane+0.5f)/(float)perLayer);
                float travel=(emitCount-localIndex-0.5f)*slabLength/emitCount;
                // 消火栓のまとまりは、このフレームの積分より前に放出する。
                // 時刻を前にずらし、最新の水がノズルで終わるようにする
                // (手前に 1 フレーム分の空白を残さない)。
                if(emitType>1.05f&&emitType<1.25f)travel-=slabLength;
                p.position=emitPos+across*plane.x+tangent*plane.y+along*travel;
                p.velocity=flow;
            }
            p.color = emitColor;
            // インクの噴流は効果用のプールを使うが、材質はプレイヤーと共有する。
            // 粒子を 3x3 に並べたリボンは、離れる前に体と重なる。
            if(emitType>=4.0f){
                float3 along=normalize(emitDir+float3(0,0,1e-6f));
                float3 across=normalize(cross(along,abs(along.y)<.9f?float3(0,1,0):float3(1,0,0)));
                float3 up=cross(along,across);
                float axial=1-2*(localIndex+.5f)/emitCount,angle=localIndex*2.399963f;
                // pad6.y > 0 はしずくの大きさ (大きくなったスライムは比例して大きな液体を投げる)。
                // pad6.y < 0 は大きさ -pad6.y のしずくを正確に投げる: 速さのばらつきが無いので、CPU が
                // 予測した場所に落ちる (スライムの縄張りのインクがその場所と時刻に床へ印を付ける)。
                float size=pad6.y!=0?abs(pad6.y):1;
                float radius=sqrt(max(0,1-axial*axial))*.32f*size;
                p.position=emitPos+along*(axial*.8f*size)+across*(cos(angle)*radius)+up*(sin(angle)*radius);
                p.velocity=emitDir*5.0f;
                // 大きさ指定のしずくには粒子ごとに速さのばらつきを付け、流れが 1 つの固いカプセルとして
                // 飛ばずに、別々のしずくに分かれるようにする。
                if(pad6.y>0)p.velocity+=float3(rx,ry*.6f,rz)*(length(emitDir)*5.0f*.24f);
            }
            p.type = emitType;
            
            // 物理初期値
            p.density = 1.0f;
            p.pressure = 0.0f;
            
            if (emitType < 0.5f || isLostSlime) {
                p.pad = float3(0, 0, 0);
            } else if (isSlime) {
                // 分身は自分の形合わせのために静止時の位置を保つ。
                p.pad = localOffset; 
            } else {
                // 水飛沫の場合: タイマー初期化
                p.pad = float3(pad6.x>0.5f ? -1.0f : 0.0f, 0, 0);
                // 放物線を描くスライムは再構成のためにしずくの大きさを保つ (0 = 従来の決まった大きさ)。
                if(emitType>=4.0f&&emitType<8.0f)p.pad.y=abs(pad6.y);
                // 空中の消火栓の水は、接触でこの欄が支える面の高さに置き換わるまで
                // ノズルの幅を入れておく。
                if(emitType>1.05f&&emitType<1.25f){
                    p.pad.y=pad6.y;
                    // 霧のもや用の描画専用の種を、赤の 1000 分の 1 の桁に入れる。
                    // 水の色はこの欄ではなく相 (phase) の色から決まる。
                    p.color.r=floor(emitColor.r*1000.0f)/1000.0f+hash(i*313U+7U)*0.00099f;
                }
            }
            
            Particles[i] = p;
        }
    }
}

// ==========================================
// PBF の基本カーネルの調整 (粒子の質量 1)。変形の持ち主は世界の距離を
// この座標に換算する。従来の流体は世界の単位をそのまま使う。
// ==========================================
static const float SMOOTHING_RADIUS = 0.4f; // 近傍探索と圧力計算に使う半径 (ソルバー座標)
static const float PARTICLE_MASS = 1.0f;
// 粒子の質量 1: 0.2 間隔の格子の密度は 3 ではなく約 125 (自分の分は約 24.48)。
static const float REST_DENSITY = 125.0f;
static const float SLIME_SURFACE_TENSION = 18.0f;
static const float WATER_SURFACE_TENSION = 4.0f;
static const float GRAVITY = -20.0f;
static const float PI = 3.1415926535f;
static const uint NUM_GRID_CELLS = 65536;

// 定数の事前計算 (演算負荷の削減)
static const float H2 = 0.16f; // SMOOTHING_RADIUS^2
static const float H_POWER_6 = 0.004096f; // SMOOTHING_RADIUS^6
static const float H_POWER_9 = 0.000262144f; // SMOOTHING_RADIUS^9
static const float POLY6_COEFF = 315.0f / (64.0f * PI * H_POWER_9);
static const float SPIKY_COEFF = 45.0f / (PI * H_POWER_6);

float RestDensity(float type,uint original) {
    // 変形の密度 / 圧力は粒子間隔の座標で解く。世界空間の静止密度だと、
    // 粒子 1 個の自分の寄与を下回ることがある。
    if(type<.5f&&pad8>.5f)return 275.f;
    // 突撃の質量で変わるのは動いている粒子の数で、粒子 1 つの質量ではない。
    if(type<0.5f && coreMode>=4.0f) return FluidRestDensity(type);
    // 基準の質量を超えたら、粒子の予算は同じまま体積を大きくする。
    float volume = (type < 0.5f && coreMode >= 2.0f) ? (coreMode>=4.0f?clamp(coreFlowSpeed/100.0f,.05f,2.0f):max(1.0f, coreFlowSpeed / 100.0f)) : 1.0f;
    return FluidRestDensity(type) / volume;
}
// たまる水 (Renderer::kPoolWaterType) の粒の間隔の倍率。シミュレーションの間は emitColor.y が空いているので、
// Renderer::SetPoolWater の値をそこで受け取る (0 は倍率 1)。放出のパスでは色が入るので、ここを呼ばない
bool IsPoolWater(float type){return type>1.25f&&type<1.35f;}
float PoolWaterSpacing(){return emitColor.y>0?emitColor.y:1.f;}
float ParticleSpacing(float type,uint original){
    if(IsPoolWater(type))return PoolWaterSpacing();
    return type<.5f&&pad8>.5f?pow(275.f/max(MorphTargets[MorphData[8192+original].target].density,1e-6f),1.f/3.f):1.f;
}
float3 ChronoTransportVelocity() {
    if(coreMode>=4.0f) return pad3*float3(.9f,lerp(.9f,.65f,saturate(coreScale.y)),.9f);
    // 通常の歩きでは、従来の速度追従の力をそのまま使う。
    // 毎秒 30 単位のソルバーが追いつけない高速の分だけを運ぶ。
    return pad3 * saturate((length(pad3) - 20.0f) / 45.0f);
}
bool IsTetherParticle(uint index) {
    // 決まった割り当て: 質量が増減しても腕全体を割り当て直してはいけない。
    return coreMode >= 2.0f && index % 20U >= 13U && index < (uint)pad6.y;
}
// 柔らかい閉じ込め場はシミュレーション上の位置に働く。粒子に表面の枠は割り当てない:
// 圧力・粘性・衝突が自由に配り直せるようにしておく。
float3 SlimeSupportOrigin() {
    return corePos+float3(0,-1.25f+.8f*saturate(coreScale.y),0);
}
float3 SlimeFieldRadii() {
    float scale=pow(clamp(coreFlowSpeed/100.0f,.05f,2.0f),1.0f/3.0f);
    // どちらの姿勢でも体積は同じ。6600 粒子 / 静止密度 275 ≒ 24。
    float3 radii=lerp(coreMode>=5.0f?float3(4.2f,.66f,4.2f):float3(2.55f,1.8f,2.55f),float3(1.8f,1.8f,1.8f),saturate(coreScale.y));
    float aspect=coreScale.x>.1f?clamp(coreScale.x,.55f,1.6f):1.f;
    return radii*float3(rsqrt(aspect),aspect,rsqrt(aspect))*scale;
}
float3 SlimeMotionAxis(){return normalize(float3(coreForward.x,0,coreForward.z)+float3(0,0,1e-6f));}
float SlimeGroundHeight(float3 position){return emitDir.y+dot(position.xz-corePos.xz,emitDir.xz);}
// スライムの粒子の従来の安全な床 (y=0.2)。プレイヤーのスライム (coreMode>=4) は y=0 より下に立てるので、
// その床が自分の地面 (SlimeGroundHeight) より上に来ることはない。地面が 0 以上なら変わらない。
// 形の点を渡しているとき (pad8) は、粒子 original の持ち主の体が立つ地面 (MorphGround) に従う。接地しているかには頼らない:
// 空中の扱いのまま y=0 より下のくぼみへ入ると、液体だけが 0.2 の床に残って体に置いていかれる
float SlimeFloor(float3 position,float particleType,uint original){
    if(pad8>.5f&&particleType<.5f&&original<(uint)pad6.z)
        return min(.2f,MorphGround(position,MorphTargets[MorphData[8192+original].target])+.15f);
    if(coreMode>=4&&particleType<.5f&&emitStartIndex!=0)return min(.2f,SlimeGroundHeight(position)+.18f);
    return .2f;}
float SlimeMotionAmount(){return saturate(coreScale.z)*(1-.75f*saturate(coreScale.y));}
float3 SlimeToField(float3 local){
    local.y-=dot(local.xz,emitDir.xz)*(1-saturate(coreScale.y));
    float3 forward=SlimeMotionAxis(),side=float3(forward.z,0,-forward.x);
    float motion=SlimeMotionAmount(),stretch=1+.55f*motion;
    float along=dot(local,forward)/stretch;
    float width=1+motion*.26f*clamp(along/max(SlimeFieldRadii().z,.1f),-1.f,1.f);
    // 進む前面は広く、後ろは細くすぼめて引きずる。横方向に絞って
    // 軸方向の伸びを打ち消しつつ、粒子は場の中を流れられる。
    return float3(dot(local,side)*sqrt(stretch)/width,local.y*sqrt(stretch)/width,along);
}
float3 SlimeFromField(float3 local){
    float3 forward=SlimeMotionAxis(),side=float3(forward.z,0,-forward.x);
    float motion=SlimeMotionAmount(),stretch=1+.55f*motion;
    float width=1+motion*.26f*clamp(local.z/max(SlimeFieldRadii().z,.1f),-1.f,1.f);
    float3 world=side*(local.x*width/sqrt(stretch))+float3(0,local.y*width/sqrt(stretch),0)+forward*(local.z*stretch);
    world.y+=dot(world.xz,emitDir.xz)*(1-saturate(coreScale.y));return world;
}
float TetherParameter(uint index) {
    uint lane = (index / 20U) * 7U + index % 20U - 13U;
    return frac((lane + 0.5f) * 0.61803398875f);
}
float3 TetherGuide(uint index) {
    if (!IsTetherParticle(index)) return 0;
    float t = TetherParameter(index);
    float3 span = (emitPos - corePos) * emitType;
    float sag = min(length(span) * 0.035f, 0.45f) * sin(t * PI);
    return span * t - float3(0, sag, 0);
}
bool TetherControlled(uint index) { return IsTetherParticle(index) && emitType > 0.001f; }
float TetherShapeWeight() { return smoothstep(1.5f, 6.0f, length(emitPos - corePos) * emitType); }
float3 TetherGoal(uint index, float3 rest) {
    float3 span = (emitPos - corePos) * emitType;
    float distance = length(span), t = TetherParameter(index);
    float3 axis = distance > 1e-5f ? span / distance : float3(0,0,1);
    float3 across = normalize(cross(axis, abs(axis.y) < 0.9f ? float3(0,1,0) : float3(1,0,0)));
    float angle = hash(index * 123U + 71U) * 2 * PI;
    float massScale = pow(max(0.1f, coreFlowSpeed / 100.0f), 1.0f / 3.0f);
    float radius = lerp(0.70f, 0.32f, t) * massScale * sqrt(hash(index * 999U + 3U));
    float3 section = (across * cos(angle) + cross(axis, across) * sin(angle)) * radius;
    // 材質の目標は絶対的なもの。ソルバーの出力を逆に伸ばしたものでは決してない。
    // 手を縮めると、同じ液体が取り込んだ体の形へ混ざって戻る。
    return corePos + lerp(rest, TetherGuide(index) + section, smoothstep(0.0f, 6.0f, distance));
}
float3 ConstrainTether(float3 position, uint index, float3 rest) {
    if (!TetherControlled(index)) return position;
    float3 goal = TetherGoal(index, rest), residual = position - goal;
    float distance = length(residual);
    float3 constrained = goal + residual * min(1.0f, 0.12f / max(distance, 1e-5f));
    return lerp(position, constrained, TetherShapeWeight());
}
float3 KernelGradient(float3 d) {
    float r = length(d);
    if (r < 1e-5f || r >= SMOOTHING_RADIUS) return 0;
    return -SPIKY_COEFF * (SMOOTHING_RADIUS-r) * (SMOOTHING_RADIUS-r) * d/r;
}
float Kernel(float3 d) {
    float w = max(0.0f, H2-dot(d,d));
    return POLY6_COEFF*w*w*w;
}

uint GetFluidPhase(float type) {
    // プレイヤーと、そこから離れた塊は同じ材質。分身と水は
    // 別の相 (phase) なので、密度・圧力・粘性を共有してはいけない。
    if(type>=4.0f)return 3U; // 独立した投射物の物理。
    if (type < 0.5f || (type > 2.5f && type < 3.5f)) return 0U;
    if (type > 1.5f && type < 2.5f) return 1U;
    return 2U;
}

bool CanFluidsInteract(float typeA, float typeB) {
    return GetFluidPhase(typeA) == GetFluidPhase(typeB);
}
bool CanParticlePairInteract(uint i,uint j,float a,float b){
    if(!CanFluidsInteract(a,b))return false;
    if(pad8>.5f&&a<.5f&&b<.5f)return MorphData[8192+OriginalIndices[i]].owner==MorphData[8192+OriginalIndices[j]].owner;
    return true;
}

// ==========================================
// 空間ハッシュグリッド用関数群
// ==========================================
[numthreads(64, 1, 1)]
void ExtractLostFluid(uint3 DTid : SV_DispatchThreadID) {
    uint localIndex = DTid.x;
    if (localIndex >= emitCount) return;

    uint range = emitEndIndex - emitStartIndex;
    if (range == 0) return;

    uint i = emitStartIndex + ((emitCursor - emitStartIndex + localIndex) % range);
    if (i >= maxParticles) return;

    Particle p = Particles[i];
    if (p.color.a < 0.01f || p.position.y < -500.0f || p.type > 0.5f) return;

    uint groupIndex = localIndex / 10;
    uint memberIndex = localIndex - groupIndex * 10;

    float groupCount = max(1.0f, ceil((float)emitCount / 10.0f));
    float groupAngle = ((float)groupIndex / groupCount) * (PI * 2.0f) + (hash(groupIndex * 193 + 7) - 0.5f) * 0.75f;
    float groupLift = 0.22f + hash(groupIndex * 271 + 11) * 0.32f;
    float groupDist = 0.45f + hash(groupIndex * 313 + 17) * 0.35f;
    float3 groupOut = normalize(float3(cos(groupAngle), groupLift, sin(groupAngle)));

    float3 right = cross(float3(0.0f, 1.0f, 0.0f), groupOut);
    if (length(right) < 0.01f) {
        right = float3(1.0f, 0.0f, 0.0f);
    } else {
        right = normalize(right);
    }
    float3 tangent = normalize(cross(groupOut, right));

    float memberAngle = ((float)memberIndex / 10.0f) * (PI * 2.0f) + hash(i * 37 + 5) * 0.55f;
    float memberRadius = 0.10f + hash(i * 67 + 3) * 0.10f;
    float3 memberOffset =
        right * cos(memberAngle) * memberRadius +
        tangent * sin(memberAngle) * memberRadius +
        groupOut * ((hash(i * 97 + 23) - 0.5f) * 0.06f);

    p.position = emitPos + groupOut * groupDist + memberOffset;
    p.velocity = emitDir * 2.4f + groupOut * (7.5f + hash(groupIndex * 401 + 29) * 2.5f) + memberOffset * 3.0f;
    p.color = emitColor;
    p.type = 3.0f;
    p.pad = float3(0, (float)(i / 10U), 0);
    p.density = 1.0f;
    p.pressure = 0.0f;

    Particles[i] = p;
}

[numthreads(64, 1, 1)]
void SyncLostFluidGroup(uint3 DTid : SV_DispatchThreadID) {
    uint localIndex = DTid.x;
    if (localIndex >= 10U) return;

    uint groupId = (uint)(pad3.x + 0.5f);
    uint i = groupId * 10U + localIndex;
    if (i >= maxParticles) return;

    Particle p = Particles[i];
    if (!(p.type > 2.5f && p.type < 3.5f)) return;

    float memberAngle = ((float)localIndex / 10.0f) * (PI * 2.0f) + hash(i * 37 + 5) * 0.35f;
    float memberRadius = (localIndex < 6U) ? 0.18f : 0.10f;
    float memberHeight = (localIndex < 6U) ? 0.02f : 0.18f;
    float3 memberOffset = float3(cos(memberAngle) * memberRadius, memberHeight, sin(memberAngle) * memberRadius);

    p.position = emitPos + memberOffset;
    p.velocity = float3(0.0f, 0.0f, 0.0f);
    p.pad.x = max(p.pad.x, 0.9f);
    p.pad.y = (float)groupId;
    p.color.a = 1.0f;

    Particles[i] = p;
}

[numthreads(64, 1, 1)]
void AbsorbLostFluidGroup(uint3 DTid : SV_DispatchThreadID) {
    uint localIndex = DTid.x;
    if (localIndex >= 10U) return;

    uint groupId = (uint)(pad3.x + 0.5f);
    uint i = groupId * 10U + localIndex;
    if (i >= maxParticles) return;

    Particle p = Particles[i];
    if (!(p.type > 2.5f && p.type < 3.5f)) return;

    float memberAngle = ((float)localIndex / 10.0f) * (PI * 2.0f);
    float memberRadius = (localIndex < 6U) ? 0.18f : 0.10f;
    float memberHeight = (localIndex < 6U) ? 0.02f : 0.18f;
    float3 memberOffset = float3(cos(memberAngle) * memberRadius, memberHeight, sin(memberAngle) * memberRadius);

    p.position = corePos + memberOffset;
    p.velocity = float3(0.0f, 0.0f, 0.0f);
    p.type = 0.0f;
    p.color = float4(0.35f, 0.95f, 0.20f, 1.0f);
    p.pad = float3(0.0f, 0.0f, 0.0f);

    Particles[i] = p;
}

int3 GetCell(float3 pos,float spacing) {
    return int3(floor(pos / (SMOOTHING_RADIUS*spacing)));
}
uint GridSalt(float type,uint original){
    return pad8>.5f&&type<.5f?(MorphData[8192+original].owner+1)*2654435761U:0;
}
uint GetGridHash(int3 cell,uint salt) {
    uint h = (uint(cell.x) * 73856093U) ^ (uint(cell.y) * 19349663U) ^ (uint(cell.z) * 83492791U);
    return (h^salt) & (pad8>.5f?8191U:NUM_GRID_CELLS-1);
}
