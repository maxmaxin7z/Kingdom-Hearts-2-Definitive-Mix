#include "run_variants.hpp"
#include "pine_client.hpp"
#include "kh2_addresses.hpp"
#include <algorithm>
#include <fstream>
#include <map>
#include <sstream>
namespace kh2dm {
namespace {
std::map<std::string,std::string> read_ini(const std::filesystem::path& path) {
 std::map<std::string,std::string> values;std::ifstream in(path);std::string line;
 while(std::getline(in,line)){auto p=line.find('=');if(p!=std::string::npos)values[line.substr(0,p)]=line.substr(p+1);}
 return values;
}
bool write_ini(const std::filesystem::path& path,const std::map<std::string,std::string>& values) {
 std::error_code ec;if(!path.parent_path().empty())std::filesystem::create_directories(path.parent_path(),ec);if(ec)return false;
 std::ofstream out(path,std::ios::trunc);if(!out)return false;
 for(const auto& [key,value]:values)out<<key<<'='<<value<<'\n';
 return static_cast<bool>(out);
}
bool flag(const std::map<std::string,std::string>& m,const char* key,bool fallback=false) {
 auto it=m.find(key);return it==m.end()?fallback:(it->second=="1"||it->second=="true");
}
float number(const std::map<std::string,std::string>& m,const char* key,float fallback) {
 auto it=m.find(key);if(it==m.end())return fallback;
 try{return std::clamp(std::stof(it->second),0.1f,20.0f);}catch(...){return fallback;}
}
template<class T> void put(std::map<std::string,std::string>& m,const char* key,T value){m[key]=std::to_string(value);}
bool missing_offsets(std::string& error) {
 error="No verified SLUS-21005 memory offsets are installed. UI settings are saved, but live writes are disabled to avoid corrupting another revision.";
 return false;
}
}
bool load_run_variants(const std::filesystem::path& path,RunVariants& v) {
 const auto m=read_ini(path);
 v.character=static_cast<CharacterMode>(std::clamp(flag(m,"variant_roxas_only")?1:0,0,1));
 v.form=static_cast<FormLock>(std::clamp([&]{auto i=m.find("variant_form_lock");if(i==m.end())return 0;try{return std::stoi(i->second);}catch(...){return 0;}}(),0,6));
 v.roxasMagicReplacement=flag(m,"variant_roxas_magic");
 v.strengthMultiplier=number(m,"variant_strength_multiplier",1.0f);
 v.defenseMultiplier=number(m,"variant_defense_multiplier",1.0f);
 v.driveGaugeFull=flag(m,"variant_drive_gauge_full");
 v.preventFormRevert=flag(m,"variant_prevent_form_revert");
 v.dualWield=flag(m,"variant_dual_wield");
 v.antiSelectable=flag(m,"variant_anti_selectable");
 v.antiBuffed=flag(m,"variant_anti_buffed");
 v.antiAttackMultiplier=number(m,"variant_anti_attack_multiplier",1.0f);
 v.antiDefenseMultiplier=number(m,"variant_anti_defense_multiplier",1.0f);
 v.antiDurationMultiplier=number(m,"variant_anti_duration_multiplier",1.0f);
 v.antiAllowChestsItems=flag(m,"variant_anti_chests_items");
 v.antiAllowReactionCommands=flag(m,"variant_anti_reaction_commands");
 v.noCutscenes=flag(m,"time_no_cutscenes");
 v.unlockAllWorlds=flag(m,"time_unlock_all_worlds");
 return true;
}
bool save_run_variants(const std::filesystem::path& path,const RunVariants& v) {
 auto m=read_ini(path);
 m["variant_roxas_only"]=v.character==CharacterMode::RoxasOnly?"true":"false";
 put(m,"variant_form_lock",static_cast<int>(v.form));
 m["variant_roxas_magic"]=v.roxasMagicReplacement?"true":"false";
 put(m,"variant_strength_multiplier",v.strengthMultiplier);
 put(m,"variant_defense_multiplier",v.defenseMultiplier);
 m["variant_drive_gauge_full"]=v.driveGaugeFull?"true":"false";
 m["variant_prevent_form_revert"]=v.preventFormRevert?"true":"false";
 m["variant_dual_wield"]=v.dualWield?"true":"false";
 m["variant_anti_selectable"]=v.antiSelectable?"true":"false";
 m["variant_anti_buffed"]=v.antiBuffed?"true":"false";
 put(m,"variant_anti_attack_multiplier",v.antiAttackMultiplier);
 put(m,"variant_anti_defense_multiplier",v.antiDefenseMultiplier);
 put(m,"variant_anti_duration_multiplier",v.antiDurationMultiplier);
 m["variant_anti_chests_items"]=v.antiAllowChestsItems?"true":"false";
 m["variant_anti_reaction_commands"]=v.antiAllowReactionCommands?"true":"false";
 m["time_no_cutscenes"]=v.noCutscenes?"true":"false";
 m["time_unlock_all_worlds"]=v.unlockAllWorlds?"true":"false";
 return write_ini(path,m);
}
bool apply_run_variants(PineClient& pine,const RunVariants&,std::string& error) {
 if(!pine.connected()){error="PINE is not connected";return false;}
 return missing_offsets(error);
}
bool apply_time_skipper(PineClient& pine,const RunVariants&,std::string& error) {
 if(!pine.connected()){error="PINE is not connected";return false;}
 return missing_offsets(error);
}
}
