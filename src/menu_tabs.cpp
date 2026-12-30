#include "menu_tabs.hpp"
#include "kh2_addresses.hpp"
#include "imgui.h"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <map>
#include <string>\n#include <utility>
namespace kh2dm {
namespace {
std::map<std::string,std::string> read_values(const std::filesystem::path& p) {
 std::map<std::string,std::string> m; std::ifstream in(p); std::string line;
 while(std::getline(in,line)){auto n=line.find('=');if(n!=std::string::npos)m[line.substr(0,n)]=line.substr(n+1);}
 return m;
}
bool flag(const std::map<std::string,std::string>& m,const char* k,bool d=false){auto i=m.find(k);return i==m.end()?d:(i->second=="1"||i->second=="true");}
int integer(const std::map<std::string,std::string>& m,const char* k,int d){auto i=m.find(k);if(i==m.end())return d;try{return std::stoi(i->second);}catch(...){return d;}}
float real(const std::map<std::string,std::string>& m,const char* k,float d){auto i=m.find(k);if(i==m.end())return d;try{return std::stof(i->second);}catch(...){return d;}}
bool matches(const char* q,const char* name,const char* category,const char* desc){
 if(!q||!*q)return true;std::string needle=q;std::transform(needle.begin(),needle.end(),needle.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});
 for(const char* v:{name,category,desc}){std::string s=v;std::transform(s.begin(),s.end(),s.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});if(s.find(needle)!=std::string::npos)return true;}return false;
}
struct SearchItem{const char* name;const char* category;const char* desc;};
constexpr const char* settings[]={"General","Graphics","Runtime","VFS / Assets"};
constexpr const char* enhancements[]={"Run Variants","Time Skipper","Camera","Cheats","Gameplay","Graphics","Items / Songs","Time Savers","Fixes","Restorations","Difficulty Options","HUD Editor","Cosmetic Editor","Time Splits","Audio Editor"};
constexpr const char* devtools[]={"General","Collision Viewer","Stats","Console","Gfx Debugger","Hook Debugger","Save Editor","Cheats","Actor Viewer","Event Log","DL Viewer","Message Viewer","Memory / Hook Debugger"};
constexpr const char* rando[]={"General","Seeds","Item Pools","Spoilers"};
constexpr SearchItem items[]={
 {"Resolution","Graphics","Presentation setting; applied only by a supported in-process renderer."},
 {"Aspect Ratio","Graphics","Automatic, 4:3, 16:9, or custom presentation ratio."},
 {"FPS Limit","Graphics","Continuous 30 to 240 FPS or unlimited presentation target."},
 {"Save Editor","Dev Tools","Slot, HP, MP, Munny, Drive, stats and flags are locked until verified save hooks exist."},
 {"Cheats","Dev Tools / Enhancements","Memory writes require verified SLUS-21005 addresses and a live host."},
 {"Camera","Enhancements","Camera category; live hooks are not verified."},
 {"Collision Viewer","Dev Tools","Requires an in-process game core and verified collision data."},
 {"Actor Viewer","Dev Tools","Requires an in-process game core and verified actor structures."},
 {"VFS Asset Browser","Settings","kosmetics, mods, voices_en, cache priority and cache/kh2.otr."},
 {"PCSX2 Runtime","Runtime","Legacy external PCSX2 plus PINE fallback."},
 {"Libretro Core Host","Runtime","Loads a compatible libretro core when one is selected."}
};
void locked(const char* reason){
 ImGui::Spacing();ImGui::BeginDisabled();ImGui::Button("Unsupported / Locked");ImGui::EndDisabled();
 if(ImGui::IsItemHovered()){ImGui::BeginTooltip();ImGui::TextWrapped("%s",reason);ImGui::EndTooltip();}
 ImGui::TextWrapped("%s",reason);
}
}
bool load_menu_shell_state(const std::filesystem::path& p,MenuShellState& s){
 auto m=read_values(p);s.activeTab=std::clamp(integer(m,"menu_active_tab",0),0,3);
 const int counts[]={4,15,13,4};
 for(int i=0;i<4;i++){const auto k="menu_subtab_"+std::to_string(i);s.activeSubTab[i]=std::clamp(integer(m,k.c_str(),0),0,counts[i]-1);}
 s.railCollapsed=flag(m,"menu_rail_collapsed");s.fillScreen=flag(m,"menu_fill_screen",true);s.uiScale=std::clamp(real(m,"menu_ui_scale",1.0f),0.75f,1.75f);
 s.resolution=std::clamp(integer(m,"gfx_resolution",2),0,4);s.aspectRatio=std::clamp(integer(m,"gfx_aspect_ratio",0),0,3);
 s.customAspect=std::clamp(real(m,"gfx_custom_aspect",16.0f/9.0f),0.5f,4.0f);s.fpsLimit=std::clamp(real(m,"gfx_fps_limit",60),30.0f,240.0f);
 s.unlimitedFps=flag(m,"gfx_unlimited_fps");s.popoutCosmetic=flag(m,"popout_cosmetic");s.popoutInput=flag(m,"popout_input");
 s.popoutMod=flag(m,"popout_mod");s.popoutAudio=flag(m,"popout_audio");s.popoutHud=flag(m,"popout_hud");s.popoutDiagnostics=flag(m,"popout_diagnostics");return true;
}
bool save_menu_shell_state(const std::filesystem::path& p,const MenuShellState& s){
 auto m=read_values(p);m["menu_active_tab"]=std::to_string(s.activeTab);
 for(int i=0;i<4;i++)m["menu_subtab_"+std::to_string(i)]=std::to_string(s.activeSubTab[i]);
 m["menu_rail_collapsed"]=s.railCollapsed?"true":"false";m["menu_fill_screen"]=s.fillScreen?"true":"false";m["menu_ui_scale"]=std::to_string(s.uiScale);
 m["gfx_resolution"]=std::to_string(s.resolution);m["gfx_aspect_ratio"]=std::to_string(s.aspectRatio);m["gfx_custom_aspect"]=std::to_string(s.customAspect);
 m["gfx_fps_limit"]=std::to_string(s.fpsLimit);m["gfx_unlimited_fps"]=s.unlimitedFps?"true":"false";
 m["popout_cosmetic"]=s.popoutCosmetic?"true":"false";m["popout_input"]=s.popoutInput?"true":"false";m["popout_mod"]=s.popoutMod?"true":"false";
 m["popout_audio"]=s.popoutAudio?"true":"false";m["popout_hud"]=s.popoutHud?"true":"false";m["popout_diagnostics"]=s.popoutDiagnostics?"true":"false";
 std::error_code ec;if(!p.parent_path().empty())std::filesystem::create_directories(p.parent_path(),ec);if(ec)return false;
 std::ofstream out(p,std::ios::trunc);if(!out)return false;for(const auto& [k,v]:m)out<<k<<'='<<v<<'\n';return static_cast<bool>(out);
}
bool begin_menu_shell(MenuShellState& s,const std::filesystem::path& ini){
 bool changed=false;const char* tabs[]={"Settings","Enhancements","Dev Tools","Rando"};
 ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding,5.0f);
 ImGui::BeginChild("kh2dm_topbar",ImVec2(0,44),false,ImGuiWindowFlags_NoScrollbar);
 const float available=ImGui::GetContentRegionAvail().x;const float searchWidth=std::min(260.0f,available*0.28f);
 for(int i=0;i<4;i++){const float w=std::max(88.0f,(available-searchWidth-48.0f)/4.0f);if(i)ImGui::SameLine(0,6);if(ImGui::Selectable(tabs[i],s.activeTab==i,0,ImVec2(w,32))){s.activeTab=i;changed=true;}}
 ImGui::SameLine();ImGui::SetNextItemWidth(searchWidth);if(ImGui::InputTextWithHint("##menu_search","Search...",s.search,sizeof(s.search)))changed=true;
 ImGui::EndChild();ImGui::Separator();
 const float railWidth=s.railCollapsed?58.0f:std::clamp(ImGui::GetContentRegionAvail().x*0.205f,190.0f,255.0f);
 ImGui::BeginChild("kh2dm_rail",ImVec2(railWidth,0),true);
 if(ImGui::Button(s.railCollapsed?">>":"Collapse",ImVec2(-1,0))){s.railCollapsed=!s.railCollapsed;changed=true;}
 const char* const* labels=settings;int count=4;if(s.activeTab==1){labels=enhancements;count=15;}else if(s.activeTab==2){labels=devtools;count=13;}else if(s.activeTab==3){labels=rando;count=4;}
 for(int i=0;i<count;i++){
  const std::string hiddenLabel="##rail_"+std::to_string(i);
  const char* label=s.railCollapsed?hiddenLabel.c_str():labels[i];
  if(ImGui::Selectable(label,s.activeSubTab[s.activeTab]==i,0,ImVec2(-1,ImGui::GetTextLineHeightWithSpacing()+5))){s.activeSubTab[s.activeTab]=i;changed=true;}
  if(s.railCollapsed&&ImGui::IsItemHovered())ImGui::SetTooltip("%s",labels[i]);
 }
 ImGui::EndChild();ImGui::SameLine();
 ImGui::BeginChild("kh2dm_content",ImVec2(0,0),false);
 if(s.search[0]){
  ImGui::TextUnformatted("Search results");int shown=0;
  for(const auto& it:items)if(matches(s.search,it.name,it.category,it.desc)){ImGui::BulletText("%s  [%s]",it.name,it.category);ImGui::TextDisabled("%s",it.desc);shown++;}
  if(!shown)ImGui::TextDisabled("No matching entries");
  ImGui::EndChild();ImGui::PopStyleVar();if(changed)save_menu_shell_state(ini,s);return false;
 }
 if(s.activeTab==0&&s.activeSubTab[0]==1){
  ImGui::TextUnformatted("Graphics presentation");const char* resolutions[]={"1280 x 720","1600 x 900","1920 x 1080","2560 x 1440","3840 x 2160"};
  changed|=ImGui::Combo("Resolution",&s.resolution,resolutions,5);
  const char* ratios[]={"Automatic","4:3","16:9","Custom"};changed|=ImGui::Combo("Aspect Ratio",&s.aspectRatio,ratios,4);
  if(s.aspectRatio==3)changed|=ImGui::SliderFloat("Custom Ratio",&s.customAspect,0.5f,4.0f,"%.3f");
  changed|=ImGui::SliderFloat("FPS Limit",&s.fpsLimit,30.0f,240.0f,"%.0f FPS");changed|=ImGui::Checkbox("Unlimited FPS",&s.unlimitedFps);
  ImGui::TextDisabled("Applied to the LibretroHost viewport only when a compatible core exposes the required presentation path.");
  ImGui::Separator();ImGui::TextUnformatted("Shell layout");changed|=ImGui::Checkbox("Fill Screen / Docked",&s.fillScreen);changed|=ImGui::SliderFloat("UI Scale",&s.uiScale,0.75f,1.75f,"%.2fx");
 } else if(s.activeTab==2&&s.activeSubTab[2]==6){
  ImGui::TextUnformatted("Save Editor");
  for(const char* field:{"Slot","HP","MP","Munny","Drive","Strength","Magic","Defense","AP","Flags"}){int value=0;ImGui::BeginDisabled();ImGui::InputInt(field,&value);ImGui::EndDisabled();}
  locked("Save editing is locked. No verified SLUS-21005 save structures or safe write/backup/restore implementation is installed. No values are changed.");
 } else if((s.activeTab==2&&s.activeSubTab[2]==7)||(s.activeTab==1&&s.activeSubTab[1]==3)){
  ImGui::TextUnformatted("Cheats");const char* cheats[]={"Moon Jump","Infinite HP","Infinite MP","Form Control","Munny","Crafting Materials","Keyblades","Hold to Frame Advance"};
  for(const char* cheat:cheats){bool enabled=false;ImGui::BeginDisabled();ImGui::Checkbox(cheat,&enabled);ImGui::EndDisabled();}
  locked("Cheat writes and frame advance require a loaded compatible core and verified SLUS-21005 RAM addresses. Unverified hooks are never written.");
 } else if(s.activeTab==2&&s.activeSubTab[2]==12){
  ImGui::TextUnformatted("Memory / Hook Debugger");
  ImGui::TextDisabled("Read-only scanner API is available for a future LibretroHost system_ram provider. No live RAM is currently exposed by this build.");
  ImGui::BeginDisabled();
  const char* scanTypes[]={"Exact Value","Increased","Decreased","Changed","Unchanged"}; static int scanType=0; static int valueType=2; static int exactValue=0; ImGui::Combo("Scan Type",&scanType,scanTypes,5); const char* valueTypes[]={"u8","u16","u32","float"}; ImGui::Combo("Value Type",&valueType,valueTypes,4); ImGui::InputInt("Exact Value",&exactValue); ImGui::Button("First Scan"); ImGui::SameLine(); ImGui::Button("Next Scan"); ImGui::EndDisabled();
  ImGui::TextUnformatted("Candidate export (always unverified)"); ImGui::InputText("Entry ID",s.candidateId,sizeof(s.candidateId)); ImGui::InputScalar("Candidate Address",ImGuiDataType_U32,&s.candidateAddress,nullptr,nullptr,"%08X",ImGuiInputTextFlags_CharsHexadecimal); ImGui::InputScalar("Size Bytes",ImGuiDataType_U32,&s.candidateSize,nullptr,nullptr,"%u");
  if(ImGui::Button("Export Candidate to addresses_slus_21005.ini")){ AddressRegistry registry; std::string error; const auto path=ini.parent_path()/"addresses_slus_21005.ini"; if(registry.load(path,error)){auto entry=make_unverified_candidate(s.candidateId,"Discovered", "Candidate exported from Memory / Hook Debugger",s.candidateAddress,s.candidateSize,ExpectedType::U32,"Requires revision validation and manual verification"); if(registry.upsert(std::move(entry),error)&&registry.save(path,error)) ImGui::OpenPopup("Candidate Exported");} if(ImGui::BeginPopupModal("Candidate Exported",nullptr,ImGuiWindowFlags_AlwaysAutoResize)){ImGui::TextUnformatted("Candidate saved with verified=false. It cannot authorize reads or writes.");if(ImGui::Button("Close"))ImGui::CloseCurrentPopup();ImGui::EndPopup();} if(!error.empty())ImGui::TextWrapped("Export error: %s",error.c_str()); }
  ImGui::TextDisabled("All imported candidates remain Unsupported / Locked until verified, serial-matched, CRC-checked when supplied, and in RAM bounds.");
 } else if(s.activeTab==2&&s.activeSubTab[2]!=0){
  ImGui::Text("%s",devtools[s.activeSubTab[2]]);
  locked("This diagnostic view is reserved. It needs verified in-process core data; the external PINE fallback remains available under General.");
 } else if(s.activeTab==1&&s.activeSubTab[1]>=2){
  ImGui::Text("%s",enhancements[s.activeSubTab[1]]);
  locked("This category is exposed in the menu but live behavior remains locked until a verified hook or supported renderer is available.");
 } else if(s.activeTab==3){
  ImGui::Text("%s",rando[s.activeSubTab[3]]);ImGui::TextDisabled("Randomizer integration is not implemented.");
 } else if(s.activeTab==0&&s.activeSubTab[0]==2){
  ImGui::TextUnformatted("Runtime > Backend Mode");
  ImGui::TextDisabled("Libretro Core Host (No PCSX2), VFS / Asset Preview Only, and legacy External PCSX2 + PINE are planned backend choices.");
  locked("The LibretroHost backend is not yet available in this build. External PCSX2 + PINE remains the working fallback.");
 }
 if(changed)save_menu_shell_state(ini,s);ImGui::PopStyleVar();return true;
}
void end_menu_shell(){ImGui::EndChild();}
void render_menu_popouts(MenuShellState& s,const std::filesystem::path& ini){
 const bool before[]={s.popoutCosmetic,s.popoutInput,s.popoutMod,s.popoutAudio,s.popoutHud,s.popoutDiagnostics};
 auto popup=[](const char* title,bool* open,const char* body){if(!*open)return;if(ImGui::Begin(title,open)){ImGui::TextWrapped("%s",body);ImGui::TextDisabled("Config-only until verified game hooks are available.");}ImGui::End();};
 popup("Cosmetic Editor",&s.popoutCosmetic,"Equipment appearance controls are not connected to live game assets yet.");
 popup("Input Viewer",&s.popoutInput,"Input telemetry is unavailable while an external runtime owns the game input loop.");
 popup("Mod Menu",&s.popoutMod,"Browse installed VFS overrides in Settings. Runtime injection is not provided.");
 popup("Audio Editor",&s.popoutAudio,"Audio routing and live patch controls are unsupported until a core audio path is active.");
 popup("HUD Editor",&s.popoutHud,"HUD layout values can be staged in configuration only.");
 popup("Developer Diagnostics",&s.popoutDiagnostics,"PINE port 28011, VFS cache, runtime path, and verified capability status.");
 const bool after[]={s.popoutCosmetic,s.popoutInput,s.popoutMod,s.popoutAudio,s.popoutHud,s.popoutDiagnostics};
 for(int i=0;i<6;i++)if(before[i]!=after[i]){save_menu_shell_state(ini,s);break;}
}
}
