#pragma once
#include <cstdint>

// ============================================================
//  Shared/Protocol.h
//  클라이언트와 서버가 "똑같이" 알아야 하는 것만 여기에 둔다.
//  - DirectX, IOCP 구현, 렌더/게임플레이 전용 코드는 넣지 않는다.
//  - 여기를 한 번 고치면 클라·서버가 동시에 반영된다(단일 원본).
// ============================================================

namespace Shared {

// 네트워크 패킷 종류
enum class PacketType : uint16_t {
    None = 0,
    PlayerMove,
    PlayerFire,          // 클라 -> 서버 : 쐈다. 판정은 서버가 한다
    PlayerNeutralized,   // 서버 -> 클라 : 체력이 0 이 됐다 + 되살아날 자리

    Welcome,        // 서버 -> 클라 : 접속 직후 1회. 네 번호는 이것이다
    PlayerLeave,    // 서버 -> 클라 : 이 번호가 나갔다

    NpcState,       // 서버 -> 클라 : NPC 한 마리의 현재 위치

    PlayerHealth,   // 서버 -> 클라 : 이 플레이어의 남은 체력
    NpcDespawn,     // 서버 -> 클라 : 이 NPC 가 사라졌다 (쓰러짐)

    // ── B안(입력 기반, 2026-10-29) — 노션 「충돌 처리 ②」 3절. ★ 기존 번호가 안 바뀌게 끝에 붙인다 ──
    PlayerInput,    // 클라 -> 서버 : 고정 틱 하나의 입력(번호 · 이동 축 · 버튼 · 카메라 방향)
    PlayerState,    // 서버 -> 당사자 : 마지막으로 처리한 입력 번호 + 서버가 판정한 이동 상태

    // ── 맵 번호 (2026-11-01, 사용자 «맵번호 적용해줘») — Shared/World/WorldCatalog.h. ★ 끝에 붙인다 ──
    JoinWorld,      // 클라 -> 서버 : 이 맵으로 옮긴다(행성을 바꿀 때)
    WorldJoined,    // 서버 -> 당사자 : 그 맵에 넣었다(스폰 자리 · 방향) 또는 맵을 준비하지 못했다

    // ── 총 줍기 · 떨구기 (2026-11-15, Shared/GameLogic/WeaponPickup.h) — ★ 끝에 붙인다 ──
    WeaponPickup,        // 클라 -> 서버 : 이 총을 줍는다(공중 진열 자리 번호 또는 바닥 총 번호)
    WeaponDrop,          // 클라 -> 서버 : 든 총을 떨군다
    WeaponEquip,         // 서버 -> 같은 맵 : 이 플레이어가 든 총(빈손 = WeaponType::None)
    GroundWeaponSpawn,   // 서버 -> 같은 맵 : 바닥 총 하나(떨어지기 시작 자세 · 누운 자세 · 떨어지는 시간)
    GroundWeaponRemove,  // 서버 -> 같은 맵 : 이 바닥 총이 없어졌다(누가 주웠다 · 개수 상한)

    // ── NPC 명중 표시 (2026-11-16) — ★ 끝에 붙인다 ──
    NpcHit,              // 서버 -> 쏜 사람 : 네 발이 이 NPC 에 맞았다(쓰러뜨린 발 포함)

    // ── 탄 · 장전 (2026-11-27, Shared/GameObject/Weapon.h) — ★ 끝에 붙인다 ──
    WeaponReload,        // 클라 -> 서버 : 장전한다(장전 키)
    WeaponAmmo,          // 서버 -> 당사자 : 내 든 총의 현재 탄수 · 장전 남은 시간
};

// [SPACE] 새 패킷 자리 — ★ 위 enum 의 끝에 붙이고, 아래 static_assert 도 같이 단다
//  · 서버 -> 클라 : 우주 배치(행성 번호 · 중심). 판마다 새로 뽑으므로 판이 시작될 때마다, 늦게 들어온 사람에게도.
//  · 클라 -> 서버 : 우주선 조종 입력(좌표가 아니라 입력 — B안과 같은 원칙), 탑승 · 하차 · 착륙(모선만) · 자선 출격 · 귀환 요청.
//  · 서버 -> 클라 : 우주선 상태(번호 · 모선/자선 · 소속 모선 · 위치 · 속도 · 회전 쿼터니언 · 누가 타고 있나), 탑승 · 하차 · 착륙 결과.
//  · 좌표는 지금 float pos[3] 이다. 원점이 우주 가운데면 10 km 에서 약 1 mm 간격이라 전송에는 쓸 만하다.
//    행성 기준 좌표로 보낼지(행성 번호 + 로컬), 우주 좌표로 통일할지는 미결 — 기존 패킷 전부에 영향이 있다.
//  · JoinWorld · WorldJoined(맵 바꾸기 = 스폰 자리로 순간이동)는 텔레포트 없는 착륙과 맞지 않는다. 디버그용으로만 남길지 정할 것.
// 모든 패킷 공통 헤더
//
// ★ size 를 반드시 채워서 보내야 한다
//   패킷 종류마다 크기가 다르므로, 받는 쪽은 이 값을 보고 잘라야 한다.
//   크기를 고정으로 가정하면 종류가 섞이는 순간 스트림 전체가 어긋난다.
struct PacketHeader {
    uint16_t   size;   // 패킷 전체 바이트 수 (헤더 포함)
    PacketType type;   // 패킷 종류
};

// 예시: 플레이어 이동 패킷 (클라·서버 동일 구조)
//
// 클라 -> 서버 : playerId 는 0 으로 두고 보낸다 (번호는 서버가 안다)
// 서버 -> 클라 : 누가 움직였는지 playerId 를 채워서 전원에게 보낸다
struct PlayerMovePacket {
    PacketHeader header;
    uint32_t     playerId;
    float        pos[3];        // 구체 표면 위 위치
    float        velocity[3];
};

// 서버 -> 클라 : 접속 직후 한 번. 내 번호를 알려준다.
//
// ★ 이게 없으면 브로드캐스트를 받아도 어느 것이 나인지 구분할 수 없다.
//   내 위치까지 원격 플레이어로 그려서 큐브가 겹쳐 보이게 된다.
struct WelcomePacket {
    PacketHeader header;
    uint32_t     playerId;
};

// 서버 -> 클라 : 이 플레이어가 나갔다. 화면에서 지우라는 뜻.
struct PlayerLeavePacket {
    PacketHeader header;
    uint32_t     playerId;
};

// 서버 -> 클라 : NPC 한 마리의 현재 위치.
//
// ★ 행동 계산은 서버가 한다. 클라는 받은 위치를 보간해서 그리기만 한다
//   (아키텍처 명세서 6.13 — 판정은 언제나 서버).
//   별도의 스폰/퇴장 패킷을 두지 않았다. 처음 보는 npcId 가 오면 그때 만들고,
//   원격 플레이어와 같은 방식으로 다룬다.
struct NpcStatePacket {
    PacketHeader header;
    uint32_t     npcId;
    float        pos[3];
};

// 클라 -> 서버 : 좌클릭으로 한 발 쐈다.
//
// ★ 판정은 서버가 한다 (아키텍처 명세서 18절 원칙 4)
//   클라는 «어디서 어디로 쐈는지» 만 보내고, 누가 맞았는지는 말하지 않는다.
//   서버가 저장해 둔 위치와 origin 이 너무 벌어지면 서버 위치로 바꿔 쏜다.
// ★ playerId 는 0 으로 두고 보낸다. 번호는 서버가 안다.
struct PlayerFirePacket {
    PacketHeader header;
    uint32_t     playerId;
    float        origin[3];     // 총구 위치 (지금은 몸통 중심)
    float        direction[3];  // 단위 방향 벡터
};

// 서버 -> 클라 : 이 플레이어의 남은 체력.
//
// 맞은 사람과 쏜 사람 양쪽이 알아야 하므로 전원에게 뿌린다.
// 접속 직후에도 한 번 보내 클라가 시작 체력을 알게 한다.
struct PlayerHealthPacket {
    PacketHeader header;
    uint32_t     playerId;
    uint32_t     attackerId;    // 0 = 피해가 아닌 알림(접속 직후 등)
    float        health;
};

// 서버 -> 클라 : 체력이 0 이 됐다.
//
// ★ 되살아날 자리를 같이 싣는다
//   교수님 지시가 «HP 0 이면 시작 위치로 텔레포트 + HP 만땅» 이라 쓰러진 상태가 따로 없다.
//   당사자는 이 좌표로 즉시 옮겨가고, 나머지는 그 자리에 그린다.
struct PlayerNeutralizedPacket {
    PacketHeader header;
    uint32_t     playerId;
    uint32_t     attackerId;
    float        pos[3];        // 되살아나는 위치 (서버가 정한다)
    float        health;        // 회복된 체력
};

// 서버 -> 클라 : 이 NPC 가 사라졌다.
//
// ★ 이 패킷이 없으면 쓰러진 NPC 가 화면에 영원히 서 있는다
//   클라는 마지막으로 받은 좌표를 계속 그리기 때문이다. PlayerLeave 와 같은 이유다.
//   다시 살아나면 서버가 NpcState 를 다시 보내고, 클라는 처음 보는 번호처럼 만든다.
struct NpcDespawnPacket {
    PacketHeader header;
    uint32_t     npcId;
};

// 클라 -> 서버 : 고정 틱(1/60 s) 하나의 입력. Shared::MoveCommand 를 그대로 싣는다(Shared/GameLogic/PlayerMovement.h).
//
// ★ 좌표가 아니라 입력을 보낸다 (명세 6.13 ② «같은 입력을 서버로», B안)
//   서버가 같은 이동 코드(PlayerMovement::Step) · 같은 충돌체로 판정한다. 클라가 위치를 정하지 않는다(18절 원칙 4).
// ★ 틱마다 하나씩 보낸다(초당 60개 × 24 B). seq 는 1 부터 늘어난다.
struct PlayerInputPacket {
    PacketHeader header;
    uint32_t     seq;
    int8_t       moveX;         // −1 · 0 · 1
    int8_t       moveZ;         // −1 · 0 · 1
    uint8_t      buttons;       // Shared::kMoveButton*
    uint8_t      pad;
    float        look[3];       // 카메라 앞 방향(월드, 단위)
};

// PlayerStatePacket::flags
inline constexpr uint8_t kMoveStateGrounded  = 1u << 0;
inline constexpr uint8_t kMoveStateOnObject  = 1u << 1;
inline constexpr uint8_t kMoveStateSprinting = 1u << 2;

// 서버 -> 당사자 : 서버가 판정한 내 이동 상태. 서버 틱(30 Hz)마다.
//
// ★ 클라는 lastSeq 를 처리한 뒤의 자기 예측과 비교해, 어긋났으면 이 상태로 되감고
//   그 뒤 입력을 다시 적용한다 (명세 6.13 ③ · 멀티스레딩 명세 §3.2 ②).
//   다른 사람에게는 지금처럼 PlayerMove(위치 · 속도)를 뿌린다.
struct PlayerStatePacket {
    PacketHeader header;
    uint32_t     lastSeq;       // 마지막으로 처리한 입력 번호 (0 = 아직 없음)
    float        pos[3];        // 몸통 중심(월드)
    float        velocity[3];
    float        facing[3];
    float        verticalSpeed;
    uint8_t      flags;         // kMoveState*
    uint8_t      pad[3];
};

// 클라 -> 서버 : 이 맵으로 옮긴다 (2026-11-01 맵 번호, Shared/World/WorldCatalog.h).
//
// ★ 서버는 세션을 그 맵에 넣을 때까지(처음이면 맵을 읽는 동안) 어느 맵에도 두지 않는다
//   — 판정하지 않고, 아무에게도 보이지 않고, 맵 패킷을 보내지 않는다. 다 되면 WorldJoined 로 알린다.
// ★ 이 패킷 앞에 쌓인 입력은 옛 맵의 것이라 서버가 버린다. 클라는 WorldJoined 를 받은 뒤부터 입력을 보낸다.
struct JoinWorldPacket {
    PacketHeader header;
    uint32_t     worldId;       // 0 = 게임 맵, 1 ~ 5 = 예시 행성
};

// 서버 -> 당사자 : 맵에 넣었다(ok = 1) · 맵을 준비하지 못했다(ok = 0).
//
// ★ 넣었으면 서버가 정한 스폰 자리 · 몸 방향을 싣는다 — 클라는 여기에 다시 서서(되감기 기록을 끊고) 입력을 보내기 시작한다.
//   이 패킷 뒤로 오는 PlayerMove · NpcState · PlayerState 는 모두 새 맵 것이다(TCP 순서).
struct WorldJoinedPacket {
    PacketHeader header;
    uint32_t     worldId;
    uint8_t      ok;
    uint8_t      pad[3];
    float        pos[3];        // 몸통 중심(월드) — ok 일 때만
    float        facing[3];     // 몸 방향(접평면 단위 벡터) — ok 일 때만
};

// ── 총 줍기 · 떨구기 (2026-11-15) ────────────────────────────────
//  ★ 서버 권위 — 클라는 «이것을 줍겠다 · 떨구겠다» 만 보내고, 든 총 · 바닥 총은 서버가 정해 같은 맵 전원에게 알린다.
//    서버는 거리(Shared::kWeaponPickupRange + kWeaponPickupSlack)를 다시 재고, 이미 들고 있으면 그 총을 떨군 뒤 바꿔 든다.

// WeaponPickupPacket::source
inline constexpr uint8_t kPickupFromShowcase = 0;   // 공중 진열(게임 맵) — id = 진열 자리 번호(0 ~ 5). 주워도 진열은 그대로다
inline constexpr uint8_t kPickupFromGround   = 1;   // 바닥 총 — id = GroundWeaponSpawnPacket::groundId

// 클라 -> 서버 : 이 총을 줍는다.
struct WeaponPickupPacket {
    PacketHeader header;
    uint8_t      source;        // kPickupFrom*
    uint8_t      pad[3];
    uint32_t     id;
};

// 클라 -> 서버 : 든 총을 떨군다(G 키). 손 자리에서 떨어져 바로 아래 지면에 눕는다.
struct WeaponDropPacket {
    PacketHeader header;
    uint32_t     reserved;
};

// 서버 -> 같은 맵 : 이 플레이어가 든 총. 바뀔 때마다 · 그 맵에 새로 들어온 사람에게 한 번씩.
struct WeaponEquipPacket {
    PacketHeader header;
    uint32_t     playerId;
    uint8_t      weaponType;    // Shared::WeaponType (0xFF = 빈손)
    uint8_t      pad[3];
};

// 서버 -> 같은 맵 : 바닥 총 하나. 자세 = 위치 + 총의 Y(위) · Z(총구) 축(X = Y × Z). 월드 좌표.
//  떨군 순간에는 start(손) → rest(누움)를 fallSeconds 동안 옮겨 그린다. 그 맵에 새로 들어온 사람에게는 fallSeconds = 0 으로 보낸다.
struct GroundWeaponSpawnPacket {
    PacketHeader header;
    uint32_t     groundId;      // 1 부터. 맵마다 따로 센다
    uint8_t      weaponType;
    uint8_t      pad[3];
    float        startPos[3];
    float        startAxisY[3];
    float        startAxisZ[3];
    float        restPos[3];
    float        restAxisY[3];
    float        restAxisZ[3];
    float        fallSeconds;
};

// 서버 -> 같은 맵 : 이 바닥 총이 없어졌다.
struct GroundWeaponRemovePacket {
    PacketHeader header;
    uint32_t     groundId;
};

// 서버 -> 쏜 사람 : 네 발이 이 NPC 에 맞았다 (2026-11-16 사용자 «플레이어가 쏜 총이 NPC를 맞추면 x표시로 크로스헤어 주변에 표시해줘»).
//
// ★ 맞았는지는 서버가 정한다 (명세 18절 원칙 4) — 클라는 이 패킷을 받아야 크로스헤어 둘레에 X 를 띄운다(Engine kHitMarker*).
//   쏜 사람 한 명에게만 보낸다. 쓰러뜨린 발도 맞은 발이라 보낸다(쓰러짐은 따로 NpcDespawn 이 같은 맵 전원에게 간다).
//   이 번호를 모르는 옛 클라는 크기만큼 건너뛴다(ProcessPackets default).
struct NpcHitPacket {
    PacketHeader header;
    uint32_t     npcId;
};

// ── 탄 · 장전 (2026-11-27, 사용자 «무기에 현재 탄수를 추가해서 장전과 UI 연결을 구현해줘») ──────
//  ★ 서버 권위 — 한 발마다 탄을 빼고(빈 탄창 · 장전 중이면 그 발을 버린다) 장전 시간을 재는 것은 서버다(명세 18절 원칙 4).
//    클라는 장전 키를 «요청» 만 하고, 받은 탄 수로 HUD 를 그리고 빈 탄창이면 쏘지 않는다. 규칙 = Shared::Weapon(Weapon.h).

// 클라 -> 서버 : 장전한다. 서버가 Weapon::StartReload 로 되는지 본다(탄창이 가득 · 이미 장전 중 · 빈손이면 무시 — 예비탄은 없다).
struct WeaponReloadPacket {
    PacketHeader header;
    uint32_t     reserved;
};

// 서버 -> 당사자 : 내 든 총의 탄 상태. 바뀔 때마다 — 받아 준 발 · 장전 시작 · 장전 끝 · 줍기 · 떨구기 · 맵에 들어올 때.
//  weaponType 이 지금 든 총(WeaponEquip)과 다르면 앞 총의 것이다 — 클라는 같은 총일 때만 쓴다.
//  장전 남은 시간은 보낸 순간의 값이다. 클라는 받은 뒤 흐른 시간만큼 줄여 진행률을 그리고, 끝은 서버의 다음 알림으로 안다.
//  ★ 예비탄 칸은 2026-11-27 뺐다(사용자 «클래스에서도 예비탄 부분 빼») — 16 B → 12 B. 최대 장탄수는 총 종류 표(WeaponSpec::magazineSize)에 있다.
struct WeaponAmmoPacket {
    PacketHeader header;
    uint8_t      weaponType;    // Shared::WeaponType (0xFF = 빈손)
    uint8_t      pad0;
    uint16_t     magazine;      // 현재 탄수(탄창에 남은 탄)
    float        reloadLeft;    // 장전 남은 시간 (s). 0 = 장전 중 아님
};

// ── 크기 확인 ────────────────────────────────────────────────
//  구조체를 그대로 바이트로 보내므로 크기가 어긋나면 좌표가 통째로 깨진다.
//  런타임에 이상한 값이 나오는 것보다 컴파일이 실패하는 편이 낫다.
static_assert(sizeof(PacketHeader)      ==  4, "PacketHeader 크기 변경됨");
static_assert(sizeof(PlayerMovePacket)  == 32, "PlayerMovePacket 크기 변경됨");
static_assert(sizeof(WelcomePacket)     ==  8, "WelcomePacket 크기 변경됨");
static_assert(sizeof(PlayerLeavePacket) ==  8, "PlayerLeavePacket 크기 변경됨");
static_assert(sizeof(NpcStatePacket)    == 20, "NpcStatePacket 크기 변경됨");
static_assert(sizeof(PlayerFirePacket)        == 32, "PlayerFirePacket 크기 변경됨");
static_assert(sizeof(PlayerHealthPacket)      == 16, "PlayerHealthPacket 크기 변경됨");
static_assert(sizeof(PlayerNeutralizedPacket) == 28, "PlayerNeutralizedPacket 크기 변경됨");
static_assert(sizeof(NpcDespawnPacket)        ==  8, "NpcDespawnPacket 크기 변경됨");
static_assert(sizeof(PlayerInputPacket)       == 24, "PlayerInputPacket 크기 변경됨");
static_assert(sizeof(PlayerStatePacket)       == 52, "PlayerStatePacket 크기 변경됨");
static_assert(sizeof(JoinWorldPacket)         ==  8, "JoinWorldPacket 크기 변경됨");
static_assert(sizeof(WorldJoinedPacket)       == 36, "WorldJoinedPacket 크기 변경됨");
static_assert(sizeof(WeaponPickupPacket)      == 12, "WeaponPickupPacket 크기 변경됨");
static_assert(sizeof(WeaponDropPacket)        ==  8, "WeaponDropPacket 크기 변경됨");
static_assert(sizeof(WeaponEquipPacket)       == 12, "WeaponEquipPacket 크기 변경됨");
static_assert(sizeof(GroundWeaponSpawnPacket) == 88, "GroundWeaponSpawnPacket 크기 변경됨");
static_assert(sizeof(GroundWeaponRemovePacket) == 8, "GroundWeaponRemovePacket 크기 변경됨");
static_assert(sizeof(NpcHitPacket)            ==  8, "NpcHitPacket 크기 변경됨");
static_assert(sizeof(WeaponReloadPacket)      ==  8, "WeaponReloadPacket 크기 변경됨");
static_assert(sizeof(WeaponAmmoPacket)        == 12, "WeaponAmmoPacket 크기 변경됨");

} // namespace Shared
