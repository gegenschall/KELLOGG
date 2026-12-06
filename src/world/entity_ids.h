#ifndef KELLOGG_WORLD_ENTITY_IDS_H_
#define KELLOGG_WORLD_ENTITY_IDS_H_

#include <cstdint>

namespace kellogg::world {

// Shared gameplay limits (kept in a lightweight header so game/run_state.h does
// not transitively pull in physics/collision headers).
inline constexpr int kPlayerMaxHealth = 12;
inline constexpr int kPlayerMinRespawnHealth = 6;
inline constexpr int kInitialTimerSeconds = 599;

// Canonical .ARE entity type IDs (Data6:0xc1e2).
inline constexpr std::uint8_t kEntityVanishingCloud = 40;
inline constexpr std::uint8_t kEntitySpringFlower = 41;
inline constexpr std::uint8_t kEntityPlatformFirst = 71;
inline constexpr std::uint8_t kEntityPlatformLast = 82;
inline constexpr std::uint8_t kEntityGiantFlake = 101;
inline constexpr std::uint8_t kEntityCerealBox = 102;
inline constexpr std::uint8_t kEntityFlake0 = 151;
inline constexpr std::uint8_t kEntityMilkBottle = 152;
inline constexpr std::uint8_t kEntityFlake1 = 153;
inline constexpr std::uint8_t kEntityFlake2 = 154;
inline constexpr std::uint8_t kEntityVitaminFirst = 157;
inline constexpr std::uint8_t kEntityVitaminLast = 162;
inline constexpr std::uint8_t kEntityMasterKey = 163;
inline constexpr std::uint8_t kEntityKey3 = 164;
inline constexpr std::uint8_t kEntityKey2 = 165;
inline constexpr std::uint8_t kEntityKey1 = 166;
inline constexpr std::uint8_t kEntityExitDoor = 194;
inline constexpr std::uint8_t kEntityLockedDoorFirst = 196;
inline constexpr std::uint8_t kEntityLockedDoorLast = 198;
inline constexpr std::uint8_t kEntitySwitchDoor = 199;
inline constexpr std::uint8_t kEntityUnlockedDoor = 200;

}  // namespace kellogg::world

#endif
