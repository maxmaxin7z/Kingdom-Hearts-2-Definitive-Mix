#pragma once
#include <cstdint>
#include <array>
#include <optional>
#include <string_view>
namespace kh2dm::addresses::slus_21005 {
inline constexpr std::string_view game_serial="SLUS-21005";
inline constexpr std::uint32_t expected_disc_crc=0; // 0 means no verified executable fingerprint
struct AddressTable {
 std::optional<std::uint32_t> character_mode,outfit_lock,magic_disable,reversal_command;
 std::optional<std::uint32_t> strength_multiplier,defense_multiplier,drive_form,drive_gauge,drive_revert_lock,dual_wield;
 std::optional<std::uint32_t> anti_form_selectable,anti_attack_multiplier,anti_defense_multiplier,anti_duration_multiplier;
 std::optional<std::uint32_t> anti_chests_items,anti_reaction_commands,cutscene_timer,world_unlock_flags;
 std::optional<std::uint32_t> hp,mp,munny,drive_points,stats,save_slot,save_flags,frame_advance,moon_jump;
};
inline constexpr AddressTable addresses{};
}
namespace kh2dm {
enum class SupportState {
 VerifiedActive,
 ConfigOnly,
 DegradedFallback,
 UnsupportedLocked,
 Supported=VerifiedActive
};
struct Capability { std::string_view name; SupportState state; std::string_view reason; };
inline constexpr std::array<Capability,25> capability_status{{
 {"Libretro core lifecycle",SupportState::UnsupportedLocked,"No compatible core is installed or loaded; the external PCSX2 + PINE fallback remains available."},
 {"RETRO_MEMORY_SYSTEM_RAM",SupportState::UnsupportedLocked,"No loaded core exposes verified system RAM to KH2DM."},
 {"XRGB8888 / RGB565 video",SupportState::UnsupportedLocked,"No active libretro core is providing video frames."},
 {"Queued PCM audio",SupportState::UnsupportedLocked,"No active libretro core is providing PCM audio."},
 {"Dynamic D3D11 texture upload",SupportState::UnsupportedLocked,"No active core video frame is available to upload."},
 {"HW_FRAME_BUFFER_VALID",SupportState::UnsupportedLocked,"No active core exposes a hardware framebuffer."},
 {"Resolution / aspect / FPS presentation",SupportState::ConfigOnly,"Values persist in config; runtime application requires an active compatible core."},
 {"SLUS-21005 address fingerprint",SupportState::UnsupportedLocked,"Expected disc CRC is not pinned and the address table is intentionally empty."},
 {"Save Editor",SupportState::UnsupportedLocked,"Save slot, HP, MP, Munny, Drive, stats and flags lack verified layouts and guarded backup/restore support."},
 {"Cheats",SupportState::UnsupportedLocked,"Moon jump, infinite HP/MP, forms, Munny, materials and Keyblades require verified RAM offsets."},
 {"Hold-to-frame-advance",SupportState::UnsupportedLocked,"Requires a loaded core and a verified frame-advance hook."},
 {"Camera",SupportState::UnsupportedLocked,"No verified camera structures or hooks."},
 {"Gameplay",SupportState::UnsupportedLocked,"No verified gameplay addresses."},
 {"Items / Songs",SupportState::UnsupportedLocked,"No verified item or music structures."},
 {"Time Savers",SupportState::UnsupportedLocked,"No verified time-saver hooks."},
 {"Fixes",SupportState::UnsupportedLocked,"No verified fix hooks."},
 {"Restorations",SupportState::UnsupportedLocked,"No verified restoration hooks."},
 {"Difficulty Options",SupportState::UnsupportedLocked,"No verified difficulty hooks."},
 {"Time Splits",SupportState::ConfigOnly,"Category is UI-only; no game event source is connected."},
 {"Cosmetics",SupportState::ConfigOnly,"VFS cosmetics can be staged; live patching is not implemented."},
 {"Audio Editor",SupportState::ConfigOnly,"Audio editor is UI-only until a supported core audio route is active."},
 {"HUD Editor",SupportState::ConfigOnly,"HUD values are UI/config-only without verified game hooks."},
 {"PINE fallback",SupportState::DegradedFallback,"External PCSX2 + PINE is retained; unsupported live writes remain disabled."},
 {"VFS asset preview",SupportState::VerifiedActive,"Mounted VFS asset listing and override resolution are available."},
 {"Run Variants / Time Skipper live writes",SupportState::UnsupportedLocked,"SLUS-21005 addresses are unverified; PINE writes are intentionally blocked."}
}};
}
