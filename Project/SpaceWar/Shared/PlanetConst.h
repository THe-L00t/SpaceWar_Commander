#pragma once

// ============================================================
//  Shared/PlanetConst.h — 공통 맵 기하 상수
//
//  ★ 좌표계 규약 (Client/Planet.h 와 같은 것)
//     GLB의 미터 단위를 유지하며 구면 중심은 (0,-R,0)이다.
//     ★ 파서(Shared/Model)는 glTF 좌표를 변환하지 않는다(Readers/GltfReader.cpp 머리 주석).
//       client2 의 GlbDocument 는 Z 를 반전했으므로, 그쪽에서 잰 좌표의 Z 는 부호를 뒤집어 옮겼다.
//
//  Shared 에 두는 이유:
//    서버의 접지·NPC·위치 판정과 클라이언트 렌더·이동이 같은
//    파일, 반지름, 중심, 시작 지점을 사용해야 한다.
// ============================================================

// ============================================================
//  [SPACE] 우주 구현 — 수정 예정 표시 (2026-12-30 사용자 지시, 아직 구현 없음 · 주석만)
//   이 태그로 검색하면 고칠 자리가 전부 나온다: [SPACE]
//
//  ■ 지시 (2026-12-30 원문: «우주의 크기는 20km**3 · 행성은 우주 공간에 랜덤 배치 · 우주선 또한 같이 구현 예정, 일단 속도는 우주에서 500m/s»)
//    1. 우주 크기 = 20 km × 20 km × 20 km (한 변 20 km 정육면체 — 사용자 확인)
//    2. 행성 = 우주 공간에 랜덤 배치. 예시 행성 5개만 놓는다(게임 맵 0 은 안 놓는다). 판마다 새로 뽑는다.
//       행성 중심끼리 최소 2 km(표면 사이 최소 700 m), 우주 끝 벽에서 2 km(중심 기준으로 읽음 → 중심은 각 축 ±8 km 안).
//    3. 우주선도 같이 구현. 속도 = 우주에서 500 m/s («일단» — 임시 값). 모선 · 자선 같다.
//    4. 우주선 = 한 팀 4명이 모선에 탄다. 모선에서 자선 3대가 나오고, 자선은 들어왔다 나갔다 한다.
//       자선은 1인승. 행성에는 모선만 착륙한다. 판은 우주에 떠 있는 모선 안에서 시작한다.
//    5. 우주 끝 = 더 나아갈 수 없다(벽으로 막는다). 막는 표현은 정해졌다 — 로직 원문은 Client/Engine/Engine.cpp 맨 끝.
//       벽을 민 만큼 되감아야 떨어지는 것은 의도한 동작이다(범위 밖으로 나가 보려는 것을 막으려고 — 2027-01-02 사용자).
//    6. 우주 ↔ 행성 = 씬 전환 없이 바로 착륙한다. 행성 구간은 지표(반지름 650 m)에서 300 m 정도 위까지 = 중심에서 약 950 m.
//       나갈 때도 같다 — 행성에서 바로 우주로 나간다(2027-01-02 사용자). 나가고 들어온 판정과 행성 배치는 서버가 한다(Server/main.cpp).
//  ■ 함께 지킬 기획 (docs/기획안 본발표 15쪽 · 이태형팀.txt 2026-12-01)
//    · 행성 5개, 반지름 650 m. 행성에서 우주선을 타고 텔레포트 없이 우주로 나간다. 착륙해서 다시 내린다.
//  ■ 값에서 나오는 것 (계산)
//    · 한 변 횡단 40 s, 대각선 34.6 km · 약 69 s. 행성 지름 1.3 km 는 2.6 s 에 지나간다.
//    · 1/60 s 틱마다 8.3 m, 서버 틱(33 ms)마다 약 16.5 m 움직인다 → 점 겹침 검사로는 뚫고 지나간다.
//    · float 간격: 좌표 10 km 에서 약 1 mm, 20 km 에서 약 2 mm → 원점을 우주 가운데(±10 km)에 두는 편이 유리하다.
//  ■ 미결 (사용자 결정 대기 — 정하지 않고 만들지 말 것)
//    · 행성 구간(300 m 안)에서의 속도 — 사용자 «나중에 정할게»
//    · 항성 위치 — 사용자 «아직 고민중이야»(2027-01-02). 크기 · 행성과의 거리도 그 뒤에 정한다. 경계 로직 원문은 우주 한가운데로 본다.
//    · 자선이 행성에 다가갔을 때 처리(착륙은 못 한다) · 자선이 나가 있을 때 모선이 착륙할 수 있는지
//    · 행성에 내린 팀원이 남아 있을 때 모선이 이륙할 수 있는지
//    · 판을 시작할 때 팀별 모선의 자리(서로 · 행성과의 거리)
//
//  ■ 이 파일에서 고칠 것
//    · 우주 한 변 · 우주선 속도 상수를 둘 자리(서버 · 클라 공용).
//    · kPlanetCenterX/Y/Z 는 «모든 행성이 같은 자리» 라는 뜻의 상수다. 행성마다 다른 값(서버가 정한 배치)으로 바뀌고,
//      이 상수를 직접 읽는 곳을 모두 없앤다: Client/Planet.h · PlayerMovement.h(MoveWorld) · PhysicsCalculator.cpp ·
//      Server/main.cpp(SpawnPoint) · Server/AI/NpcWorld.cpp(PlanetCenter).
// ============================================================
namespace Shared {

	// Ruins Enhanced / Separated Planet 원본의 기준 반경. 표시와 접지 배율은 1이다.
	inline constexpr double kPlanetRadius = 650.0;   // m
	inline constexpr double kPlanetModelReferenceRadius = 650.0;

	inline constexpr bool kUsePlanarMap = false;
	// 평면 모드에서 사용하는 월드 X/Z 시작 좌표. (client2 값 Z=-63 의 부호를 뒤집었다)
	inline constexpr double kMapSpawnX = -102.0;
	inline constexpr double kMapSpawnZ = 63.0;
	// Landing L1 방향. GLB 원본 좌표 그대로의 단위 벡터다.
	// (client2 는 Z 를 반전해 -0.2259165190 — 우리 파서는 반전하지 않으므로 +)
	inline constexpr double kPlanetSpawnUpX = -0.3261576291;
	inline constexpr double kPlanetSpawnUpY = 0.9179231599;
	inline constexpr double kPlanetSpawnUpZ = 0.2259165190;

	inline constexpr const wchar_t* kPlanetModelAsset =
		L"model\\map\\future_ruins_planet_separated.glb";
	inline constexpr const char* kPlanetSurfaceNode = "COL_Expedition_Planet_Terrain";

	// 정적 오브젝트 충돌체 묶음 (2026-10-29, Shared/Physics/CollisionWorld.h) — 맵 glb 옆.
	//  Resource_Work/_tools/collision/col_build.py 가 만든다. ★ Client.vcxproj CopyModelAssets 에도 적혀 있다 — 바꿀 때 두 곳.
	inline constexpr const wchar_t* kPlanetCollisionAsset =
		L"model\\map\\future_ruins_planet_separated_Collision.glb";
	inline constexpr const wchar_t* kPlanetCollisionManifestAsset =
		L"model\\map\\future_ruins_planet_separated_Collision.json";

	inline constexpr double kPlanetCenterX = 0.0;
	inline constexpr double kPlanetCenterY = kUsePlanarMap ? 0.0 : -kPlanetRadius;
	inline constexpr double kPlanetCenterZ = 0.0;

	// 몸통 중심에서 발까지의 높이. 클라이언트·서버 접지가 공유한다.
	inline constexpr double kGroundOffset = 1.0;

	// 플레이어 중력 (m/s²) — 물리값 0.18 은 소행성 수준이라 게임이 안 됨.
	//  2026-10-29 Client/Planet.h 에서 옮겼다 — 이동을 서버도 같이 계산한다(Shared/GameLogic/PlayerMovement.h).
	inline constexpr double kPlanetGravity = 18.0;

} // namespace Shared
