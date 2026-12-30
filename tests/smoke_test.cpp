#include "kh2dm_core.hpp"
#include "vfs.hpp"
#include "kh2_idx.hpp"
#include "run_variants.hpp"
#include "menu_tabs.hpp"
#include "kh2_addresses.hpp"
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
 auto root=std::filesystem::temp_directory_path()/"kh2dm-smoke-test";
 auto variantsPath=root/"config"/"kh2dm.ini";
 RunVariants defaults;
 assert(defaults.character==CharacterMode::StandardSora);
 assert(defaults.form==FormLock::Normal);
 assert(!defaults.roxasMagicReplacement && !defaults.dualWield && !defaults.noCutscenes);
 assert(save_run_variants(variantsPath,defaults));
 RunVariants loaded;
 assert(load_run_variants(variantsPath,loaded));
 assert(loaded.character==CharacterMode::StandardSora && loaded.form==FormLock::Normal);
 assert(!loaded.roxasMagicReplacement && !loaded.antiSelectable && !loaded.unlockAllWorlds);
 loaded.character=CharacterMode::RoxasOnly;
 loaded.form=FormLock::FinalOnly;
 loaded.roxasMagicReplacement=true;
 loaded.strengthMultiplier=2.5f;
 loaded.defenseMultiplier=1.75f;
 loaded.driveGaugeFull=true;
 loaded.preventFormRevert=true;
 loaded.dualWield=true;
 loaded.antiSelectable=true;
 loaded.antiBuffed=true;
 loaded.antiAttackMultiplier=3.0f;
 loaded.antiDefenseMultiplier=2.0f;
 loaded.antiDurationMultiplier=1.5f;
 loaded.antiAllowChestsItems=true;
 loaded.antiAllowReactionCommands=true;
 loaded.noCutscenes=true;
 loaded.unlockAllWorlds=true;
 assert(save_run_variants(variantsPath,loaded));
 RunVariants restored;
 assert(load_run_variants(variantsPath,restored));
 assert(restored.character==CharacterMode::RoxasOnly && restored.form==FormLock::FinalOnly);
 assert(restored.roxasMagicReplacement && restored.strengthMultiplier>2.49f && restored.defenseMultiplier>1.74f);
 assert(restored.driveGaugeFull && restored.preventFormRevert && restored.dualWield);
 assert(restored.antiSelectable && restored.antiBuffed && restored.antiAllowChestsItems && restored.antiAllowReactionCommands);
 assert(restored.noCutscenes && restored.unlockAllWorlds);
 auto configPath=root/"config"/"kh2dm.ini";
 MenuShellState shell; shell.activeTab=2; shell.activeSubTab[2]=6; shell.fillScreen=false; shell.uiScale=1.25f; shell.popoutDiagnostics=true;
 assert(save_menu_shell_state(configPath,shell)); MenuShellState shellLoaded; assert(load_menu_shell_state(configPath,shellLoaded));
 assert(shellLoaded.activeTab==2 && shellLoaded.activeSubTab[2]==6 && !shellLoaded.fillScreen && shellLoaded.uiScale>1.24f && shellLoaded.popoutDiagnostics);
 static_assert(addresses::slus_21005::addresses.hp.has_value()==false);
 static_assert(addresses::slus_21005::addresses.save_flags.has_value()==false);
 static_assert(capability_status.size()==25);
 assert(capability_status[0].state==SupportState::UnsupportedLocked);
 assert(capability_status[22].state==SupportState::DegradedFallback);
 assert(capability_status[23].state==SupportState::VerifiedActive);
 assert(!read_skip_prologue(configPath)); assert(write_skip_prologue(configPath,true)); assert(read_skip_prologue(configPath)); assert(write_skip_prologue(configPath,false)); assert(!read_skip_prologue(configPath));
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
