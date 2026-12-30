#pragma once
#include <cstdint>
#include <optional>
#include <string_view>
namespace kh2dm::addresses::slus_21005 {
// Kingdom Hearts II NTSC-U SLUS-21005 EE RAM map.
// Addresses remain unset until verified against a matching executable/CRC.
// Never substitute offsets from another region or revision.
inline constexpr std::string_view game_serial = "SLUS-21005";
inline constexpr std::uint32_t expected_disc_crc = 0; // 0 means not pinned
struct AddressTable {
 std::optional<std::uint32_t> character_mode;
 std::optional<std::uint32_t> outfit_lock;
 std::optional<std::uint32_t> magic_disable;
 std::optional<std::uint32_t> reversal_command;
 std::optional<std::uint32_t> strength_multiplier;
 std::optional<std::uint32_t> defense_multiplier;
 std::optional<std::uint32_t> drive_form;
 std::optional<std::uint32_t> drive_gauge;
 std::optional<std::uint32_t> drive_revert_lock;
 std::optional<std::uint32_t> dual_wield;
 std::optional<std::uint32_t> anti_form_selectable;
 std::optional<std::uint32_t> anti_attack_multiplier;
 std::optional<std::uint32_t> anti_defense_multiplier;
 std::optional<std::uint32_t> anti_duration_multiplier;
 std::optional<std::uint32_t> anti_chests_items;
 std::optional<std::uint32_t> anti_reaction_commands;
 std::optional<std::uint32_t> cutscene_timer;
 std::optional<std::uint32_t> world_unlock_flags;
};
inline constexpr AddressTable addresses{};
}
