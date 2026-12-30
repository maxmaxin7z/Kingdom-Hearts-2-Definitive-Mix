#include "kh2dm_core.hpp"
#include "vfs.hpp"
#include "kh2_idx.hpp"
#include "run_variants.hpp"
#include "menu_tabs.hpp"
#include "kh2_addresses.hpp"
#include <array>\n#include <bit>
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
 auto registryPath=root/"config"/"addresses_slus_21005.ini";
 AddressRegistry registry; std::string registryError; assert(registry.load(registryPath,registryError));
 auto candidate=make_unverified_candidate("HP","Cheats","Candidate HP",0x100,4,ExpectedType::U32); assert(registry.upsert(candidate,registryError)); assert(registry.save(registryPath,registryError));
 AddressRegistry reloaded; assert(reloaded.load(registryPath,registryError)); assert(reloaded.find("HP")&&!reloaded.find("HP")->verified);
 RevisionInfo rev{"SLUS-21005",0x12345678,0x1000}; assert(!reloaded.validate("HP",rev).allowed);
 auto verified=candidate; verified.verified=true; verified.address=0x100; verified.game_crc=0x12345678; assert(reloaded.validate(verified,rev).allowed);
 verified.game_serial="SLES-00000"; assert(!reloaded.validate(verified,rev).allowed); verified.game_serial="SLUS-21005"; verified.game_crc=0x87654321; assert(!reloaded.validate(verified,rev).allowed); verified.game_crc=0x12345678; verified.address=0xFFF; verified.size_bytes=4; assert(!reloaded.validate(verified,rev).allowed);
 auto invalidPath=root/"config"/"invalid_offsets.ini"; {std::ofstream bad(invalidPath);bad<<"[DUP]"<<'\n'<<"address=0x10"<<'\n'<<"[DUP]"<<'\n'<<"address=0x20"<<'\n';} AddressRegistry invalidRegistry; assert(!invalidRegistry.load(invalidPath,registryError));
 std::array<std::byte,0x1000> ram{}; ram[0x10]=std::byte{0x40}; auto chain=verified; chain.address=0x10; chain.size_bytes=4; chain.pointer_chain={0}; auto chainResult=reloaded.validate(chain,rev,ram); assert(chainResult.allowed&&chainResult.resolved_address==0x40);
 std::array<std::byte,4> readback{}; assert(read_ram(ram,0x10,readback)); assert(!read_ram(ram,0xFFF,readback)); std::array<std::byte,4> writeValue{std::byte{1},std::byte{2},std::byte{3},std::byte{4}}; auto direct=verified; direct.address=0x100; direct.pointer_chain.clear(); auto gate=reloaded.validate(direct,rev); assert(gate.allowed); assert(!write_ram(ram,0x100,writeValue,false,gate)); assert(write_ram(ram,0x100,writeValue,true,gate));
 verified.address=0x100; verified.size_bytes=4; registry.upsert(verified,registryError); assert(address_support_state(registry,"HP",rev)==SupportState::VerifiedActive);

 std::array<std::byte,8> before{},after{}; before[2]=std::byte{1}; after[2]=std::byte{2}; after[4]=std::byte{3}; auto exact=scan_memory(after,before,1,ScanType::ExactValue,2); assert(exact.size()==1&&exact[0].address==2); auto changed=scan_memory(after,before,1,ScanType::Changed); assert(changed.size()==2); auto increased=scan_memory(after,before,1,ScanType::Increased); assert(increased.size()==2); float f0=1.0f,f1=2.0f; std::array<std::byte,4> fb{},fa{}; auto b0=std::bit_cast<std::uint32_t>(f0),b1=std::bit_cast<std::uint32_t>(f1); for(int j=0;j<4;++j){fb[j]=std::byte((b0>>(j*8))&255);fa[j]=std::byte((b1>>(j*8))&255);} auto floats=scan_memory(fa,fb,ExpectedType::Float,ScanType::Increased); assert(floats.size()==1&&floats[0].address==0);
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
