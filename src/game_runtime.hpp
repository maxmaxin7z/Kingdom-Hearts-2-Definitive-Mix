#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
namespace kh2dm {
struct GameRuntimeConfig {
 std::filesystem::path iso_path;
 std::filesystem::path runtime_exe;
 std::string runtime_args;
 bool skip_prologue{};
 std::uint16_t pine_port{28011};
};
bool load_runtime_config(const std::filesystem::path& file, GameRuntimeConfig& config);
bool save_runtime_config(const std::filesystem::path& file, const GameRuntimeConfig& config);
std::wstring resolved_runtime_command_line(const GameRuntimeConfig& config);
bool launch_game_runtime(const GameRuntimeConfig& config, const std::filesystem::path& kosmetics,
 const std::filesystem::path& mods, const std::filesystem::path& voices_en, std::string& error);
}
