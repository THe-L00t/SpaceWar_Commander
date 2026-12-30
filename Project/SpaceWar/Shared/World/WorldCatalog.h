#pragma once
// ★ Shared 안에서는 상대 경로로 include 한다 (PhysicsCalculator.h 머리 주석)
#include <cstddef>
#include <cstdint>
#include "../PlanetConst.h"

// ============================================================
//  Shared/World/WorldCatalog.h — 맵 번호 · 맵 파일 목록 (2026-11-01)
//
//  사용자 지시(2026-11-01): «맵번호 적용해줘».
//  근거: 노션 「충돌 처리 ②」 0절 사용자 결정 1번 «예시행성돠 게임맵 둘 다» · 4번 «B안으로 전면수정»,
//        같은 페이지 3절 계획(서버 맵 = 게임 맵 + 예시 행성 5개, 세션마다 맵 번호, JoinWorld(worldId)).
//
//  ★ 맵 번호 — 0 = 게임 맵, 1 ~ 5 = 예시 행성(클라 숫자키 1 ~ 5 = PlanetDebugScene 0 ~ 4)
//    서버는 세션마다 맵 번호를 들고, 같은 맵에 있는 사람끼리만 판정 · 송신한다(Server/main.cpp).
//    클라는 행성을 바꿀 때 JoinWorld(맵 번호)를 보내고, 서버의 WorldJoined 를 받은 뒤부터 입력을 보낸다.
//  ★ 파일 경로는 exe 옆 assets\ 기준이다. 클라(PlanetDebugScene)와 서버가 이 한 곳을 본다.
//    ★ Client.vcxproj CopyModelAssets · Server.vcxproj CopyPlanetSurfaceAsset 에도 적혀 있다 — 바꿀 때 세 곳.
//  ★ 모든 맵의 좌표 규약이 같다 — glb 원점 = 행성 중심, 기준 반경 650 m, 중심 (0, −R, 0)(PlanetConst.h).
//    그래서 맵마다 다른 것은 접지면 · 충돌체 · 스폰 방향뿐이다.
// ============================================================

// [SPACE] 맵 번호 → 우주 속 행성 목록
//  · 위 «모든 맵의 좌표 규약이 같다 — 중심 (0, −R, 0)» 이 깨진다. 행성마다 우주 좌표의 중심이 따로 필요하다.
//  · 중심은 랜덤이라 이 constexpr 표에 넣을 수 없다. 파일 목록은 여기 두고, 배치 결과(행성 번호 → 중심)는 실행 중 값으로 따로 둔다.
//  · 배치는 서버가 뽑아 클라에 보낸다(명세 18절 원칙 4). 판마다 새로, 중심끼리 최소 2 km · 우주 끝 벽에서 2 km 띄운다(PlanetConst.h).
//  · 우주에는 예시 행성 1 ~ 5 만 놓는다. 게임 맵(0)은 배치에서 뺀다 — 지금 접속하면 맵 0 에서 시작하지만, 앞으로는 우주의 모선 안에서 시작한다.
//  · glb · 배치 JSON · 충돌체는 행성 중심 기준이라 파일은 고치지 않아도 된다.
namespace Shared {

	inline constexpr uint32_t kWorldGameMap = 0;
	inline constexpr uint32_t kWorldCount = 6;
	inline constexpr uint32_t kNoWorld = 0xFFFFFFFFu;   // 아직 어느 맵에도 들어가지 않았다(들어가는 중 · 실패)

	// 예시 행성의 스폰 = 착륙 지점 L1 플랫폼 노드의 행성 중심 기준 방향(게임 맵은 kPlanetSpawnUp 상수).
	//  예시 행성은 L1 방향이 게임 맵과 달라 맵 노드에서 읽는다(resource fa6777c 커밋의 «주의»).
	inline constexpr const char* kWorldSpawnNode = "Landing_L1_Platform";

	struct WorldInfo
	{
		const char*    name;                // 로그용 이름
		const wchar_t* map;                 // 맵 glb (접지면 · 스폰 노드)
		const wchar_t* placement;           // 배치 JSON — 예시 행성만. 게임 맵은 nullptr(오브젝트가 맵 glb 안에 있다)
		const wchar_t* collision;           // 정적 오브젝트 충돌체 묶음 glb (Resource_Work/_tools/collision/col_build.py)
		const wchar_t* collisionManifest;   // 그 설명 JSON
		// 이 맵 NPC 의 모델 glb (2026-11-19, 사용자 «NPC모델은 행성에 소속 시켜서 행성 로드할때만 로드하고 … 행성 해제 하는 경우는
		//  그래픽 메모리에서 빼줘») — 클라만 읽는다(서버는 좌표만). 게임 맵은 nullptr = 캐릭터 모델을 같이 쓴다(전과 같다).
		//  예시 행성 = resource 58c74e1 의 몬스터(행성 생태 짝: Verdant = Rootstalker · Neon = Neuro · Ruin = Rubble · Volcanic = Cinder · Glacier = Frost).
		//  ★ Client.vcxproj CopyModelAssets 가 assets\model\monster\**\*.glb 를 복사한다.
		const wchar_t* npcModel;
	};

	inline constexpr WorldInfo kWorlds[kWorldCount] = {
		{ "GameMap",  kPlanetModelAsset, nullptr, kPlanetCollisionAsset, kPlanetCollisionManifestAsset, nullptr },
		{ "Verdant",  L"model\\map\\Verdant_Planet\\Verdant_Planet.glb",   L"model\\map\\Verdant_Planet\\Verdant_Planet_Placement.json",
		              L"model\\map\\Verdant_Planet\\Verdant_Planet_Collision.glb",   L"model\\map\\Verdant_Planet\\Verdant_Planet_Collision.json",
		              L"model\\monster\\Nature_Rootstalker\\Nature_Rootstalker.glb" },
		{ "Neon",     L"model\\map\\Neon_Planet\\Neon_Planet.glb",         L"model\\map\\Neon_Planet\\Neon_Planet_Placement.json",
		              L"model\\map\\Neon_Planet\\Neon_Planet_Collision.glb",         L"model\\map\\Neon_Planet\\Neon_Planet_Collision.json",
		              L"model\\monster\\Neuro_Ripper\\Neuro_Ripper.glb" },
		{ "Ruin",     L"model\\map\\Ruin_Planet\\Ruin_Planet.glb",         L"model\\map\\Ruin_Planet\\Ruin_Planet_Placement.json",
		              L"model\\map\\Ruin_Planet\\Ruin_Planet_Collision.glb",         L"model\\map\\Ruin_Planet\\Ruin_Planet_Collision.json",
		              L"model\\monster\\Rubble_Mauler\\Rubble_Mauler.glb" },
		{ "Volcanic", L"model\\map\\Volcanic_Planet\\Volcanic_Planet.glb", L"model\\map\\Volcanic_Planet\\Volcanic_Planet_Placement.json",
		              L"model\\map\\Volcanic_Planet\\Volcanic_Planet_Collision.glb", L"model\\map\\Volcanic_Planet\\Volcanic_Planet_Collision.json",
		              L"model\\monster\\Cinder_Ram\\Cinder_Ram.glb" },
		{ "Glacier",  L"model\\map\\Glacier_Planet\\Glacier_Planet.glb",   L"model\\map\\Glacier_Planet\\Glacier_Planet_Placement.json",
		              L"model\\map\\Glacier_Planet\\Glacier_Planet_Collision.glb",   L"model\\map\\Glacier_Planet\\Glacier_Planet_Collision.json",
		              L"model\\monster\\Frost_Grappler\\Frost_Grappler.glb" },
	};

	// 예시 행성 디버그 씬 번호(0 ~ 4) → 맵 번호(1 ~ 5). 범위 밖이면 kNoWorld.
	inline constexpr uint32_t WorldOfDebugPlanet(size_t index)
	{
		return index + 1 < kWorldCount ? static_cast<uint32_t>(index + 1) : kNoWorld;
	}

	inline constexpr const char* WorldName(uint32_t world)
	{
		return world < kWorldCount ? kWorlds[world].name : "None";
	}

} // namespace Shared
