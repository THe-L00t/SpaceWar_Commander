// ============================================================
//  Volumetric.hlsl — [5b] 볼륨 안개 · 갓레이 (컴퓨트 cs_6_6 · 바인드리스 · 인라인 RayQuery, 2026-11-25 시험 브랜치)
//
//  ★ 이 브랜치(test/godray-mix) = ② 섞어 쓰기 — 해 가시도를 월드 겹에서 읽는다(SunVisibilityAt · CSWorldGridUpdate).
//    11-25 예측 조건: 겹 갱신은 칸마다 흔든 점 1(kGridSamples) · 비동기 컴퓨트 큐(TLAS 빌드 뒤). 칸 채우기 · 줄 더하기 · 얹기는 [5b] 직접 큐.
//  사용자(2026-11-25): «테스트붙인 브랜치 두개를 현재 커밋에서 새로 파서 두 방식 각각 적용하고 렌더링 이미지 찍어줘»
//    두 방식 = ① froxel 그대로(칸마다 해 레이) · ② 섞어 쓰기(1 m 월드 겹에서 해 가시도를 읽어 froxel 칸을 채움).
//    이 파일 = 두 방식이 같이 쓰는 froxel 칸 · 줄 더하기 · 화면에 얹기. 해 가시도를 어디서 가져오나(SunVisibilityAt)만 다르다.
//  ★ froxel = 화면 160 × 90 타일 × 깊이 64 겹(kNear ~ kFar 지수). 칸 = (rgb 산란 빛 · a 소멸 계수), 해 가시도 칸 따로(연기가 읽는다).
//    칸 안 점을 프레임마다 흔들어 재고 지난 값과 섞는다(카메라가 그대로일 때만 — 시험용, 재투영 없음).
//  ★ 루트 = 컴퓨트 공용(computeRootSig): b0 VolumetricCB · t0 TLAS · t1 재질 표 · t2 인스턴스 표 · s2 선형 고정.
// ============================================================

#include "GBuffer.hlsli"      // ReconstructWorldPosition
#include "Sky.hlsli"          // SampleSkyIrradiance
#include "Probes.hlsli"       // ProbeVolume · SampleProbeLayers
#include "RtCommon.hlsli"     // RtMaterial · RtInstance · TraceSunVisibility · PcgHash
#include "ParticleRt.hlsli"   // ParticleTransmittance(파티클이 공기 속 빛을 가리는 몫)

static const uint  kFX = 160, kFY = 90, kFZ = 64;   // GRenderer.cpp Impl::kFroxelX · Y · Z
static const float kPi_ = 3.14159265;

// GRenderer.cpp 의 VolumetricConstants 와 같은 배치
cbuffer VolumetricCB : register(b0)
{
	float4x4 gInvViewProj;                                   // 카메라 기준 역행렬(ReconstructWorldPosition — eye 를 더해 월드로)
	float3   gEyePos;          float gNear;
	float3   gSunDir;          float gFar;                   // 해 → 장면 방향(빛 = −gSunDir)
	float3   gSunIlluminance;  float gExtinction;            // 안개 소멸 계수(1/m)
	float3   gPlanetUp;        float gAlbedo;
	float    gPhaseG;          float gAmbientScale;   uint gFrameIndex;   uint gHistoryValid;
	uint     gWidth;           uint  gHeight;         uint gDepthSrv;     uint gHdrUav;
	uint     gScatterUav;      uint  gScatterHistorySrv;  uint gScatterSrv;  uint gIntegratedUav;
	uint     gIntegratedSrv;   uint  gVisUav;         uint gVisHistorySrv;   uint gSkyIrradianceSrv;
	uint     gProbeIrradianceSrv; uint gProbeDistanceSrv; uint gProbeStateSrv; uint gWorldGridSrv;   // gWorldGridSrv = ② 만
	float    gMaxDistance;     float gHistoryBlend;   uint gWorldGridUav;    uint gWorldGridPhase;   // ② 만(아래 셋)
	ProbeVolume gProbeVolume;
	ProbeVolume gProbeVolumeFar;
	float4   gGridAxisX;  float4 gGridAxisY;  float4 gGridAxisZ;      // ② 월드 겹 축(지면에 맞춘 프로브 축)
	int4     gGridBase[3];                                           // ② 겹마다 맨 앞 칸(xyz) · w = 버퍼 안 시작 번호
	int4     gGridDims[3];                                           // ② 겹마다 칸 수(xyz) · w = 1 이면 이번에 전부 갱신
	float4   gGridSpacing;                                           // ② 겹마다 간격(m)
};

RaytracingAccelerationStructure gScene       : register(t0);
StructuredBuffer<RtMaterial>    gRtMaterials : register(t1);
StructuredBuffer<RtInstance>    gRtInstances : register(t2);
SamplerState                    gWrapSampler  : register(s0);
SamplerState                    gSkySampler   : register(s1);   // 등장방형(U 반복 · V 고정)
SamplerState                    gClampSampler : register(s2);

// 겹 k(0 ~ kFZ, 소수 가능)의 거리(m) — 지수 나눔
float SliceDistance(float k)
{
	return gNear * pow(gFar / gNear, k / float(kFZ));
}

// froxel 안 화면 좌표(0 ~ 1) → 월드 단위 시선 방향
float3 ViewDirection(float2 uv)
{
	const float4 ndc = float4(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, 0.5, 1.0);
	const float4 w = mul(ndc, gInvViewProj);
	return normalize(w.xyz / w.w);
}

float PhaseHG(float cosTheta, float g)
{
	return (1.0 - g * g) / (4.0 * kPi_ * pow(max(1.0 + g * g - 2.0 * g * cosTheta, 1e-4), 1.5));
}

float3 AmbientAt(float3 P)
{
	float weight = 0.0;
	float3 e = float3(0.0, 0.0, 0.0);
	if (gProbeVolume.enabled != 0 || gProbeVolumeFar.enabled != 0)
	{
		Texture2D<float4>      irradiance = ResourceDescriptorHeap[gProbeIrradianceSrv];
		Texture2D<float2>      distance   = ResourceDescriptorHeap[gProbeDistanceSrv];
		StructuredBuffer<int4> states     = ResourceDescriptorHeap[gProbeStateSrv];
		uint layer;
		e = SampleProbeLayers(irradiance, distance, states, gClampSampler, gProbeVolume, gProbeVolumeFar, P, gPlanetUp, gPlanetUp, weight, layer);
	}
	if (weight <= 0.0)
	{
		Texture2D<float4> sky = ResourceDescriptorHeap[gSkyIrradianceSrv];
		e = SampleSkyIrradiance(sky, gSkySampler, gPlanetUp);
	}
	return e * gAmbientScale;
}

// ── 해 가시도(0 ~ 1) — 방식마다 다른 곳 ──
//  해 쪽 레이 하나(본 TLAS — [4a] 와 같은 투과 · 알파 마스크 규칙) × 파티클 TLAS. 월드 겹 갱신이 쓴다.
float TraceSunAt(float3 P)
{
	const float3 toSun = -gSunDir;
	const float3 v = TraceSunVisibility(gScene, gRtMaterials, gRtInstances, gWrapSampler, P, toSun, gMaxDistance);
	return dot(v, float3(0.2126, 0.7152, 0.0722)) * ParticleTransmittance(P, toSun, gMaxDistance);
}

//  ② 섞어 쓰기(2026-11-25 test/godray-mix): froxel 칸은 레이를 쏘지 않고 월드 겹(1 m → 4 m → 16 m, 지면에 맞춘 프로브 축 ·
//    카메라 칸 가운데)을 삼선형으로 읽는다. 칸 값 = 칸 안 흔든 점들의 해 가시도를 시간으로 섞은 것(CSWorldGridUpdate).
//    점이 1 m 겹 밖이면 4 m, 그 밖이면 16 m, 다 밖이면 해가 닿는다(1)고 본다.
float SunVisibilityAt(float3 P)
{
	StructuredBuffer<float> grid = ResourceDescriptorHeap[gWorldGridSrv];
	const float3 gp = float3(dot(P, gGridAxisX.xyz), dot(P, gGridAxisY.xyz), dot(P, gGridAxisZ.xyz));
	[unroll]
	for (uint l = 0; l < 3; ++l)
	{
		const float sp   = gGridSpacing[l];
		const int3  dims = gGridDims[l].xyz;
		const float3 g   = gp / sp - float3(gGridBase[l].xyz) - 0.5;   // 칸 가운데 = 정수
		const int3  i0   = int3(floor(g));
		if (any(i0 < 0) || any(i0 + 1 > dims - 1))
			continue;
		const float3 f = g - float3(i0);
		const uint base = uint(gGridBase[l].w);
		float v = 0.0;
		[unroll]
		for (uint c = 0; c < 8; ++c)
		{
			const int3 o = int3(c & 1, (c >> 1) & 1, (c >> 2) & 1);
			const int3 q = i0 + o;
			const float w = (o.x ? f.x : 1.0 - f.x) * (o.y ? f.y : 1.0 - f.y) * (o.z ? f.z : 1.0 - f.z);
			v += grid[base + uint(q.x + dims.x * (q.y + dims.y * q.z))] * w;
		}
		return v;
	}
	return 1.0;
}

// ── ② 월드 겹 갱신 ──  스레드 하나 = 칸 하나. gGridDims[0].w = 1 이면 이번에 전부(겹이 옮겨졌을 때), 아니면 ¼(번호 % 4 == gWorldGridPhase).
//  칸 안 흔든 점 kGridSamples 곳에서 해 쪽 레이 → 평균 → 지난 값과 섞는다(전부 갱신이면 덮어쓴다).
//  ★ 2026-11-25 예측 조건(사용자 «예측대로 코드 수정하면 퀄리티는 어떻게 변해?»): 칸마다 흔든 점 1 = 해 레이 1 + 파티클 TLAS 레이 1.
//    74cdd13 까지는 4(레이 8). 비동기 컴퓨트 큐 TLAS 빌드 뒤에서 돈다(GRenderer.cpp RecordWorldGrid).
static const uint kGridSamples = 1;
[numthreads(64, 1, 1)]
void CSWorldGridUpdate(uint3 id : SV_DispatchThreadID)
{
	const uint total = uint(gGridBase[2].w) + uint(gGridDims[2].x * gGridDims[2].y * gGridDims[2].z);
	const bool full = gGridDims[0].w != 0;
	const uint cell = full ? id.x : id.x * 4 + gWorldGridPhase;
	if (cell >= total) return;
	const uint l = cell >= uint(gGridBase[2].w) ? 2u : (cell >= uint(gGridBase[1].w) ? 1u : 0u);
	const int3 dims  = gGridDims[l].xyz;
	const uint local = cell - uint(gGridBase[l].w);
	const int3 c = int3(local % uint(dims.x), (local / uint(dims.x)) % uint(dims.y), local / uint(dims.x * dims.y));
	float V = 0.0;
	uint h = PcgHash(cell + PcgHash(gFrameIndex));
	[unroll]
	for (uint s = 0; s < kGridSamples; ++s)
	{
		const uint h1 = PcgHash(h), h2 = PcgHash(h1), h3 = PcgHash(h2);
		h = h3;
		const float3 r = float3(h1 >> 8, h2 >> 8, h3 >> 8) * (1.0 / 16777216.0);
		const float3 g = (float3(gGridBase[l].xyz + c) + r) * gGridSpacing[l];   // 격자 좌표(m)
		const float3 P = gGridAxisX.xyz * g.x + gGridAxisY.xyz * g.y + gGridAxisZ.xyz * g.z;
		V += TraceSunAt(P);
	}
	V *= 1.0 / float(kGridSamples);
	RWStructuredBuffer<float> grid = ResourceDescriptorHeap[gWorldGridUav];
	grid[cell] = full ? V : lerp(grid[cell], V, 0.5);
}

// ── ① 칸 채우기 ──  칸마다: 흔든 점 하나 → (산란 빛, 소멸) · 해 가시도, 카메라가 그대로면 지난 값과 섞는다.
[numthreads(8, 8, 1)]
void CSFroxelFill(uint3 id : SV_DispatchThreadID)
{
	if (id.x >= kFX || id.y >= kFY || id.z >= kFZ) return;
	const uint h0 = PcgHash(id.x + kFX * (id.y + kFY * id.z) + PcgHash(gFrameIndex));
	const uint h1 = PcgHash(h0), h2 = PcgHash(h1);
	const float3 r = float3(h0 >> 8, h1 >> 8, h2 >> 8) * (1.0 / 16777216.0);
	const float2 uv  = (float2(id.xy) + r.xy) / float2(kFX, kFY);
	const float  t   = SliceDistance(float(id.z) + r.z);
	const float3 dir = ViewDirection(uv);
	const float3 P   = gEyePos + dir * t;

	const float sigmaT = gExtinction;
	const float sigmaS = sigmaT * gAlbedo;
	float V = SunVisibilityAt(P);
	const float phase = PhaseHG(dot(dir, -gSunDir), gPhaseG);
	float3 S = sigmaS * (phase * gSunIlluminance * V + AmbientAt(P));

	RWTexture3D<float4> scatter = ResourceDescriptorHeap[gScatterUav];
	RWTexture3D<float>  vis     = ResourceDescriptorHeap[gVisUav];
	if (gHistoryValid != 0)
	{
		Texture3D<float4> scatterHistory = ResourceDescriptorHeap[gScatterHistorySrv];
		Texture3D<float>  visHistory     = ResourceDescriptorHeap[gVisHistorySrv];
		S = lerp(scatterHistory[id].rgb, S, gHistoryBlend);
		V = lerp(visHistory[id], V, gHistoryBlend);
	}
	scatter[id] = float4(S, sigmaT);
	vis[id] = V;
}

// ── ② 줄 더하기 ──  타일마다 앞에서 뒤로: 빛 += 남는 빛 × 칸 빛 × (1 − e^(−σΔt)) / σ, 남는 빛 ×= e^(−σΔt). 겹 끝 값을 칸에 쓴다.
[numthreads(8, 8, 1)]
void CSFroxelIntegrate(uint3 id : SV_DispatchThreadID)
{
	if (id.x >= kFX || id.y >= kFY) return;
	Texture3D<float4>   scatter    = ResourceDescriptorHeap[gScatterSrv];
	RWTexture3D<float4> integrated = ResourceDescriptorHeap[gIntegratedUav];
	float3 L = float3(0.0, 0.0, 0.0);
	float  T = 1.0;
	for (uint k = 0; k < kFZ; ++k)
	{
		const float4 s  = scatter[uint3(id.xy, k)];
		const float  dt = SliceDistance(float(k + 1)) - SliceDistance(float(k));
		const float  st = max(s.a, 1e-6);
		const float  tr = exp(-st * dt);
		L += T * s.rgb * (1.0 - tr) / st;
		T *= tr;
		integrated[uint3(id.xy, k)] = float4(L, T);
	}
}

// 화면 좌표 uv · 거리 t 까지의 (빛, 남는 빛). 칸 k 의 값 = 겹 k 끝(연속 겹 좌표 k + 1).
float4 FogAt(Texture3D<float4> integrated, float2 uv, float t)
{
	if (t <= gNear) return float4(0.0, 0.0, 0.0, 1.0);
	const float s = log(min(t, gFar) / gNear) / log(gFar / gNear) * float(kFZ);
	return integrated.SampleLevel(gClampSampler, float3(uv, (s - 0.5) / float(kFZ)), 0);
}

// ── ③ 화면에 얹기 ──  불투명 · 하늘 픽셀: HDR = HDR × 남는 빛 + 빛 (하늘은 kFar 까지)
[numthreads(8, 8, 1)]
void CSFogApply(uint3 id : SV_DispatchThreadID)
{
	if (id.x >= gWidth || id.y >= gHeight) return;
	Texture2D<float>    depthTex   = ResourceDescriptorHeap[gDepthSrv];
	Texture3D<float4>   integrated = ResourceDescriptorHeap[gIntegratedSrv];
	RWTexture2D<float4> hdr        = ResourceDescriptorHeap[gHdrUav];
	const uint2 size = uint2(gWidth, gHeight);
	const float d = depthTex[id.xy];
	float t = gFar;
	if (d < 1.0)
		t = length(ReconstructWorldPosition(id.xy, d, size, gInvViewProj, gEyePos) - gEyePos);
	const float2 uv = (float2(id.xy) + 0.5) / float2(size);
	const float4 fog = FogAt(integrated, uv, t);
	const float4 c = hdr[id.xy];
	hdr[id.xy] = float4(c.rgb * fog.a + fog.rgb, c.a);
}
