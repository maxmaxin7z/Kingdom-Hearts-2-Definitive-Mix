#pragma once
#include <array>
#include <string_view>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>
namespace kh2dm::addresses::slus_21005 {
inline constexpr std::string_view game_serial="SLUS-21005";
inline constexpr std::uint32_t expected_disc_crc=0;
struct AddressTable { std::optional<std::uint32_t> hp,mp,munny,drive_points,stats,save_slot,save_flags,frame_advance,moon_jump; };
inline constexpr AddressTable addresses{};
}
namespace kh2dm {
enum class SupportState { VerifiedActive, ConfigOnly, DegradedFallback, UnsupportedLocked, Supported=VerifiedActive };
struct Capability { std::string_view name; SupportState state; std::string_view reason; };
inline constexpr std::array<Capability,25> capability_status{{
 {"Libretro core lifecycle",SupportState::UnsupportedLocked,"No compatible core loaded."},
 {"RETRO_MEMORY_SYSTEM_RAM",SupportState::UnsupportedLocked,"No core RAM provider."},
 {"XRGB8888 / RGB565 video",SupportState::UnsupportedLocked,"No active core video."},
 {"Queued PCM audio",SupportState::UnsupportedLocked,"No active core audio."},
 {"Dynamic D3D11 texture upload",SupportState::UnsupportedLocked,"No active core frame."},
 {"HW_FRAME_BUFFER_VALID",SupportState::UnsupportedLocked,"No hardware framebuffer."},
 {"Resolution / aspect / FPS presentation",SupportState::ConfigOnly,"Presentation settings persist only."},
 {"SLUS-21005 address fingerprint",SupportState::UnsupportedLocked,"No verified executable fingerprint."},
 {"Save Editor",SupportState::UnsupportedLocked,"No verified save layout."},
 {"Cheats",SupportState::UnsupportedLocked,"No verified RAM offsets."},
 {"Hold-to-frame-advance",SupportState::UnsupportedLocked,"No verified frame hook."},
 {"Camera",SupportState::UnsupportedLocked,"No verified camera hooks."},
 {"Gameplay",SupportState::UnsupportedLocked,"No verified gameplay addresses."},
 {"Items / Songs",SupportState::UnsupportedLocked,"No verified item structures."},
 {"Time Savers",SupportState::UnsupportedLocked,"No verified hooks."},
 {"Fixes",SupportState::UnsupportedLocked,"No verified hooks."},
 {"Restorations",SupportState::UnsupportedLocked,"No verified hooks."},
 {"Difficulty Options",SupportState::UnsupportedLocked,"No verified hooks."},
 {"Time Splits",SupportState::ConfigOnly,"No game event source."},
 {"Cosmetics",SupportState::ConfigOnly,"VFS staging only."},
 {"Audio Editor",SupportState::ConfigOnly,"No core audio route."},
 {"HUD Editor",SupportState::ConfigOnly,"Configuration only."},
 {"PINE fallback",SupportState::DegradedFallback,"External PCSX2 + PINE retained."},
 {"VFS asset preview",SupportState::VerifiedActive,"VFS listing and resolution available."},
 {"Run Variants / Time Skipper live writes",SupportState::UnsupportedLocked,"Addresses are unverified."}
}};
enum class ExpectedType { U8, U16, U32, Float, Bytes };
struct AddressEntry { std::string id,category,description; std::uint32_t address=0,size_bytes=0; ExpectedType expected_type=ExpectedType::U8; std::vector<std::uint32_t> pointer_chain; std::string game_serial="SLUS-21005"; std::uint32_t game_crc=0; bool verified=false; std::string notes; };
struct RevisionInfo { std::string game_serial; std::uint32_t game_crc=0; std::size_t ram_size=0; };
struct AddressValidation { bool allowed=false; std::string reason; std::uint32_t resolved_address=0; };
class AddressRegistry { public: bool load(const std::filesystem::path&,std::string&); bool save(const std::filesystem::path&,std::string&) const; bool upsert(AddressEntry,std::string&); const std::vector<AddressEntry>& entries() const{return entries_;} const AddressEntry* find(std::string_view) const; AddressValidation validate(std::string_view,const RevisionInfo&) const; AddressValidation validate(const AddressEntry&,const RevisionInfo&) const; AddressValidation validate(const AddressEntry&,const RevisionInfo&,std::span<const std::byte> ram) const; private: std::vector<AddressEntry> entries_; };
enum class ScanType { ExactValue,Increased,Decreased,Changed,Unchanged };
struct ScanResult { std::uint32_t address=0,value=0; };
std::vector<ScanResult> scan_memory(std::span<const std::byte>,std::span<const std::byte>,std::size_t,ScanType,std::uint32_t exact_value=0);\nstd::vector<ScanResult> scan_memory(std::span<const std::byte>,std::span<const std::byte>,ExpectedType,ScanType,float exact_value=0.0f);
bool read_ram(std::span<const std::byte>,std::uint32_t,std::span<std::byte>);
bool write_ram(std::span<std::byte>,std::uint32_t,std::span<const std::byte>,bool,const AddressValidation&);
SupportState address_support_state(const AddressRegistry&,std::string_view,const RevisionInfo&);
AddressEntry make_unverified_candidate(std::string,std::string,std::string,std::uint32_t,std::uint32_t,ExpectedType,std::string notes={});
}
