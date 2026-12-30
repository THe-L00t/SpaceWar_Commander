#pragma once
#include <cstdint>
#include "Object.h"

// 명세 6.4 — 이동할 수 있고 화면에 표시되는 객체.
// 리소스와 렌더 데이터의 실물은 들지 않고 식별자만 들고 있다 (명세 6.11·6.12).
namespace Shared {

	// [SPACE] 우주선 클래스 자리 — DynamicObject 를 상속하는 새 파일(Shared/GameObject/). 새 .h/.cpp 는 vcxproj 에 등록할 것.
	//  · 명세 6.2 계층에 우주선이 없다. 만들 때 명세와 「명세 수정기록」 도 같이 고친다.
	//  · 필요한 것: 속도 벡터 · 탑승자 목록 · 조종사 · 상태(주차 · 이륙 · 비행 · 착륙 · 모선에 들어가 있음). 자세는 Object::rotation(쿼터니언)을 쓴다.
	//  · 모선 1 + 자선 3 이 한 팀이다(4명). 자선은 1인승이고 착륙은 모선만 한다. 속도는 둘 다 500 m/s. 자선은 소속 모선을 알고, 들어가 있는 동안에는 모선의 위치 · 회전을 따라간다.
	//    나올 때 모선의 속도를 이어받는지는 미결. 팀 수만큼 늘어난다 — 기획 25팀이면 우주선 100대.
	//  · Object::position 은 float(Vec3)다. 이동 계산은 MoveState 처럼 Vec3d 로 따로 들 것.
	class DynamicObject : public Object
	{
	public:
		~DynamicObject() override;

		// 식별자 0 의 유효/무효 규약은 Resource Manager 를 붙일 때 정한다.
		uint32_t meshIndex = 0;        // Resource Manager 의 Mesh
		uint32_t animationIndex = 0;   // Resource Manager 의 Animation
		uint32_t renderObjectId = 0;   // Render World 의 렌더 데이터

		float health = 0.0f;           // 명세 6.4.2 Health — 지금 체력
		// 2026-11-26 최대 체력 (사용자 «다이나믹 클래스에 체력 만들고 UI에 체력바 연동 시켜줘. 다른건 아직 건들지 마»)
		//  체력바 비율(health / maxHealth)의 분모. 0 = 아직 정하지 않음. 명세 6.4.2 에는 Health 하나뿐이라 명세 밖 칸이다.
		//  채우는 곳은 생성자 — Shared::Player 100(Shared::kMaxHealth, 2026-11-26 «플레이어 기본 100») ·
		//  Shared::NPC 200(Shared::kNpcMaxHealth, 2026-11-27 «몬스터는 200정도로»). OtherPlayer 는 아직 0, 서버 플레이어(Session)는 이 클래스를 쓰지 않는다.
		float maxHealth = 0.0f;
		float speed = 0.0f;            // m/s
	};

} // namespace Shared
