#pragma once
#include <cstdint>
#include <array>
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

namespace kh2dm {
enum class SupportState { Supported, ConfigOnly, UnsupportedLocked };
struct Capability { std::string_view name; SupportState state; std::string_view reason; };
inline constexpr std::array<Capability,10> capability_status{{
 {"LibretroHost RAM/core hooks",SupportState::UnsupportedLocked,"No LibretroHost exists in this repository."},
 {"SuperHeart",SupportState::UnsupportedLocked,"No verified hook or address."},
 {"Hyper Enemies",SupportState::UnsupportedLocked,"No verified hook or address."},
 {"10x boss HP",SupportState::UnsupportedLocked,"No verified hook or address."},
 {"Delete File on Death",SupportState::UnsupportedLocked,"No verified safe-save hook."},
 {"D-pad Keyblade swap",SupportState::UnsupportedLocked,"No verified input/game-state hook."},
 {"Cross-gear / magic overrides",SupportState::UnsupportedLocked,"No verified gameplay addresses."},
 {"Cosmetic live patches",SupportState::ConfigOnly,"UI/config only; no live asset patcher."},
 {"Audio live patches",SupportState::ConfigOnly,"UI/config only; external runtime owns audio."},
 {"HUD live patches",SupportState::ConfigOnly,"UI/config only; no verified HUD hooks."}
}};
}
