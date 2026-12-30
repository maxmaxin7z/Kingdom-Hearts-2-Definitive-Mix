#pragma once
#include <array>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <iomanip>
#include <fstream>
#include <vector>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
namespace kh2dm {
struct RuntimeState { bool skip_prologue=false; };
inline bool read_skip_prologue(const std::filesystem::path& ini) {
 std::ifstream in(ini); std::string line;
 while(std::getline(in,line)) if(line.rfind("skip_prologue=",0)==0) return line.substr(14)=="true" || line.substr(14)=="1";
 return false;
}
inline bool write_skip_prologue(const std::filesystem::path& ini,bool value) {
 std::vector<std::string> lines; std::ifstream in(ini); std::string line; bool replaced=false;
 while(std::getline(in,line)) {
  if(line.rfind("skip_prologue=",0)==0) { if(!replaced) lines.push_back(std::string("skip_prologue=")+(value?"true":"false")); replaced=true; }
  else lines.push_back(line);
 }
 if(!replaced) lines.push_back(std::string("skip_prologue=")+(value?"true":"false"));
 std::error_code ec; if(!ini.parent_path().empty()) std::filesystem::create_directories(ini.parent_path(),ec); if(ec)return false;
 std::ofstream out(ini,std::ios::trunc); if(!out)return false; for(const auto& item:lines)out<<item<<"\\n"; return static_cast<bool>(out);
}
inline constexpr std::array<std::string_view,6> allowed_serials{"SLUS-21005","SLPM-66675","SLES-54114","SLES-54232","SLES-54233","SLES-54234"};
inline constexpr std::array<std::string_view,4> vfs_priority{"kosmetics","mods","voices_en","cache"};
inline bool is_allowed_serial(std::string_view serial) noexcept {
 for(auto allowed:allowed_serials) if(serial==allowed) return true;
 return false;
}
inline std::optional<std::filesystem::path> resolve_vfs_file(const std::filesystem::path& root,const std::filesystem::path& relative) {
 if(relative.empty()||relative.is_absolute()) return std::nullopt;
 for(auto folder:vfs_priority) {
  auto candidate=root/folder/relative;
  if(std::filesystem::is_regular_file(candidate)) return candidate;
 }
 return std::nullopt;
}
inline std::string error_log_filename(std::chrono::system_clock::time_point now) {
 const std::time_t value=std::chrono::system_clock::to_time_t(now);
 std::tm local{};
#ifdef _WIN32
 localtime_s(&local,&value);
#else
 localtime_r(&value,&local);
#endif
 std::ostringstream name;
 name<<"kh2dm_error_log_"<<std::put_time(&local,"%m.%d.%y_%H.%M.%S")<<".log";
 return name.str();
}
}
