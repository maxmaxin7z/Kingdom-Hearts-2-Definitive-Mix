#pragma once
#include <array>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <iomanip>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
namespace kh2dm {
inline constexpr std::array<std::string_view, 6> allowed_serials{
 "SLUS-21005", "SLPM-66675", "SLES-54114", "SLES-54232", "SLES-54233", "SLES-54234"
};
inline constexpr std::array<std::string_view, 4> vfs_priority{"kosmetics", "mods", "voices_en", "cache"};
inline bool is_allowed_serial(std::string_view serial) noexcept {
 for (const auto allowed : allowed_serials) if (serial == allowed) return true;
 return false;
}
inline std::optional<std::filesystem::path> resolve_vfs_file(const std::filesystem::path& root, const std::filesystem::path& relative) {
 if (relative.empty() || relative.is_absolute()) return std::nullopt;
 for (const auto folder : vfs_priority) {
  const auto candidate = root / folder / relative;
  if (std::filesystem::is_regular_file(candidate)) return candidate;
 }
 return std::nullopt;
}
inline std::string error_log_filename(const std::chrono::system_clock::time_point now) {
 const std::time_t value = std::chrono::system_clock::to_time_t(now);
 std::tm local{};
#ifdef _WIN32
 localtime_s(&local, &value);
#else
 localtime_r(&value, &local);
#endif
 std::ostringstream name;
 name << "kh2dm_error_log_" << std::put_time(&local, "%m.%d.%y_%H.%M.%S") << ".log";
 return name.str();
}
}
