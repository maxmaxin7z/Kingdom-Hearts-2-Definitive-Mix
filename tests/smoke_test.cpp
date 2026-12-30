#include "kh2dm_core.hpp"
#include "vfs.hpp"
#include "kh2_idx.hpp"
#include <cassert>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
int main() {
 using namespace kh2dm;
 assert(kh2_idx_entry_in_bounds(0,0,100)); assert(kh2_idx_entry_in_bounds(90,10,100)); assert(!kh2_idx_entry_in_bounds(91,10,100)); assert(!kh2_idx_entry_in_bounds(0,101,100));
 assert(kh2_idx_stored_size(0)==2048); assert(kh2_idx_stored_size(3)==8192); assert(kh2_idx_is_compressed(0x4000)); assert(kh2_idx_is_streamed(0x8000)); assert(!kh2_idx_is_compressed(0x8000));
 assert(is_allowed_serial("SLUS-21005")); assert(is_allowed_serial("SLPM-66675"));
 assert(is_allowed_serial("SLES-54114")); assert(is_allowed_serial("SLES-54232"));
 assert(is_allowed_serial("SLES-54233")); assert(is_allowed_serial("SLES-54234"));
 assert(!is_allowed_serial("SLUS-00000")); assert(!is_allowed_serial(""));
 auto root=std::filesystem::temp_directory_path()/"kh2dm-smoke-test";\n auto configPath=root/"config"/"kh2dm.ini"; assert(!read_skip_prologue(configPath)); assert(write_skip_prologue(configPath,true)); assert(read_skip_prologue(configPath)); assert(write_skip_prologue(configPath,false)); assert(!read_skip_prologue(configPath));
 std::filesystem::remove_all(root); std::filesystem::create_directories(root/"mods"); std::filesystem::create_directories(root/"kosmetics");
 std::ofstream(root/"mods"/"sample.txt")<<"mod"; std::ofstream(root/"kosmetics"/"sample.txt")<<"kosmetic";
 auto selected=resolve_vfs_file(root,"sample.txt"); assert(selected); assert(selected->parent_path().filename()=="kosmetics");
 assert(!resolve_vfs_file(root,"../outside.txt")); assert(!resolve_vfs_file(root,std::filesystem::path("C:/absolute.txt")));
 Vfs mounted(root);
 auto resolved=mounted.resolve("sample.txt"); assert(resolved); assert(!resolved->packed); assert(resolved->source.parent_path().filename()=="kosmetics");
 auto entries=mounted.list_entries(); assert(!entries.empty());
 auto filename=error_log_filename(std::chrono::system_clock::from_time_t(0));
 assert(filename.rfind("kh2dm_error_log_",0)==0);
 assert(filename.size()==std::string("kh2dm_error_log_MM.DD.YY_HH.MM.SS.log").size()); assert(filename.ends_with(".log"));
 std::filesystem::remove_all(root); return 0;
}
