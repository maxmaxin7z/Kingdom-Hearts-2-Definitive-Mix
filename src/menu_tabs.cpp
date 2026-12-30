#include "menu_tabs.hpp"
#include "imgui.h"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <map>
#include <sstream>
#include <vector>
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
constexpr SearchItem items[]={
 {"Resolution","Graphics","Display resolution selector config only"},
 {"Aspect Ratio","Graphics","Automatic 4:3 16:9 custom ratio config only"},
 {"FPS Limit","Graphics","Continuous 30 to 240 FPS cap and unlimited toggle"},
 {"Cosmetic Editor","Popouts","Equipment cosmetics are config only until verified hooks exist"},
 {"Input Viewer","Popouts","Input diagnostics window"},
 {"Mod Menu","Popouts","Installed mod controls"},
 {"Audio Editor","Popouts","Audio overrides are config only"},
 {"HUD Editor","Popouts","HUD layout options are config only"},
 {"Developer Diagnostics","Dev Tools","PINE VFS support and capability status"},
 {"Run Variants","Enhancements","Character form and time skipper config"},
 {"Time Skipper","Enhancements","Cutscene and world unlock settings"},
 {"ISO Import","Settings","Import an ISO and rebuild cache/kh2.otr"},
 {"PCSX2 Runtime","Settings","External pcsx2-qt.exe path and launch controls"},
 {"VFS Asset Browser","Settings","kosmetics mods voices_en and cache override priority"},
 {"PINE Connection","Dev Tools","TCP connection on port 28011"},
 {"Randomizer","Rando","Randomizer interface is not implemented"}
};
}
bool load_menu_shell_state(const std::filesystem::path& p,MenuShellState& s){
 auto m=read_values(p);s.activeTab=std::clamp(integer(m,"menu_active_tab",0),0,3);
 for(int i=0;i<4;i++){const auto k="menu_subtab_"+std::to_string(i);s.activeSubTab[i]=std::max(0,integer(m,k.c_str(),0));}
 s.railCollapsed=flag(m,"menu_rail_collapsed");s.resolution=std::clamp(integer(m,"gfx_resolution",2),0,4);
 s.aspectRatio=std::clamp(integer(m,"gfx_aspect_ratio",0),0,3);s.customAspect=std::clamp(real(m,"gfx_custom_aspect",16.0f/9.0f),0.5f,4.0f);
 s.fpsLimit=std::clamp(real(m,"gfx_fps_limit",60),30.0f,240.0f);s.unlimitedFps=flag(m,"gfx_unlimited_fps");
 s.popoutCosmetic=flag(m,"popout_cosmetic");s.popoutInput=flag(m,"popout_input");s.popoutMod=flag(m,"popout_mod");
 s.popoutAudio=flag(m,"popout_audio");s.popoutHud=flag(m,"popout_hud");s.popoutDiagnostics=flag(m,"popout_diagnostics");return true;
}
bool save_menu_shell_state(const std::filesystem::path& p,const MenuShellState& s){
 auto m=read_values(p);m["menu_active_tab"]=std::to_string(s.activeTab);
 for(int i=0;i<4;i++)m["menu_subtab_"+std::to_string(i)]=std::to_string(s.activeSubTab[i]);
 m["menu_rail_collapsed"]=s.railCollapsed?"true":"false";m["gfx_resolution"]=std::to_string(s.resolution);
 m["gfx_aspect_ratio"]=std::to_string(s.aspectRatio);m["gfx_custom_aspect"]=std::to_string(s.customAspect);
 m["gfx_fps_limit"]=std::to_string(s.fpsLimit);m["gfx_unlimited_fps"]=s.unlimitedFps?"true":"false";
 m["popout_cosmetic"]=s.popoutCosmetic?"true":"false";m["popout_input"]=s.popoutInput?"true":"false";m["popout_mod"]=s.popoutMod?"true":"false";
 m["popout_audio"]=s.popoutAudio?"true":"false";m["popout_hud"]=s.popoutHud?"true":"false";m["popout_diagnostics"]=s.popoutDiagnostics?"true":"false";
 std::error_code ec;if(!p.parent_path().empty())std::filesystem::create_directories(p.parent_path(),ec);if(ec)return false;
 std::ofstream out(p,std::ios::trunc);if(!out)return false;for(const auto& [k,v]:m)out<<k<<'='<<v<<'\n';return static_cast<bool>(out);
}
bool begin_menu_shell(MenuShellState& s,const std::filesystem::path& ini){
 bool changed=false;const char* tabs[]={"Settings","Enhancements","Dev Tools","Rando"};
 ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding,5.0f);
 ImGui::BeginChild("kh2dm_topbar",ImVec2(0,48),false,ImGuiWindowFlags_NoScrollbar);
 for(int i=0;i<4;i++){if(i)ImGui::SameLine(0,8);if(ImGui::Selectable(tabs[i],s.activeTab==i,0,ImVec2(112,32))){s.activeTab=i;changed=true;}}
 ImGui::SameLine();ImGui::SetNextItemWidth(240);if(ImGui::InputTextWithHint("##menu_search","Search...",s.search,sizeof(s.search)))changed=true;
 ImGui::EndChild();ImGui::Separator();
 ImGui::BeginChild("kh2dm_rail",s.railCollapsed?ImVec2(54,0):ImVec2(178,0),true);
 if(ImGui::Button(s.railCollapsed?">>":"Collapse")){s.railCollapsed=!s.railCollapsed;changed=true;}
 const char* labels[4][3]={{"General","Graphics","Runtime"},{"Run Variants","Time Skipper","Cosmetics"},{"Diagnostics","PINE","VFS"},{"Seeds","Item Pools","Spoilers"}};
 const int counts[]={3,3,3,3};
 for(int i=0;i<counts[s.activeTab];i++){if(ImGui::Selectable(s.railCollapsed?("##rail"+std::to_string(i)).c_str():labels[s.activeTab][i],s.activeSubTab[s.activeTab]==i)){s.activeSubTab[s.activeTab]=i;changed=true;}}
 ImGui::EndChild();ImGui::SameLine();
 ImGui::BeginChild("kh2dm_content",ImVec2(0,0),false);
 if(s.search[0]){
  ImGui::Text("Search results");int shown=0;
  for(const auto& it:items)if(matches(s.search,it.name,it.category,it.desc)){ImGui::BulletText("%s  [%s]",it.name,it.category);ImGui::TextDisabled("%s",it.desc);shown++;}
  if(!shown)ImGui::TextDisabled("No matching entries");
  ImGui::EndChild();ImGui::PopStyleVar();if(changed)save_menu_shell_state(ini,s);return false;
 }
 if(s.activeTab==0 && s.activeSubTab[0]==1){
  ImGui::TextUnformatted("Graphics");
  const char* resolutions[]={"1280 x 720","1600 x 900","1920 x 1080","2560 x 1440","3840 x 2160"};
  changed|=ImGui::Combo("Resolution",&s.resolution,resolutions,5);
  if(ImGui::IsItemHovered()){ImGui::BeginTooltip();ImGui::TextUnformatted("Saved to config only. PCSX2 owns the actual display mode.");ImGui::EndTooltip();}
  const char* ratios[]={"Automatic","4:3","16:9","Custom"};changed|=ImGui::Combo("Aspect Ratio",&s.aspectRatio,ratios,4);
  if(s.aspectRatio==3)changed|=ImGui::SliderFloat("Custom Ratio",&s.customAspect,0.5f,4.0f,"%.3f");
  changed|=ImGui::SliderFloat("FPS Limit",&s.fpsLimit,30.0f,240.0f,"%.0f FPS");
  if(ImGui::IsItemHovered()){ImGui::BeginTooltip();ImGui::TextUnformatted("Config-only until a supported PCSX2 integration can apply frame pacing.");ImGui::EndTooltip();}
  changed|=ImGui::Checkbox("Unlimited FPS",&s.unlimitedFps);
  ImGui::TextDisabled("Config-only: the external PCSX2 runtime owns actual rendering and frame pacing.");
  ImGui::Separator();ImGui::TextUnformatted("Popout Windows");
  changed|=ImGui::Checkbox("Cosmetic Editor",&s.popoutCosmetic);ImGui::SameLine();changed|=ImGui::Checkbox("Input Viewer",&s.popoutInput);
  changed|=ImGui::Checkbox("Mod Menu",&s.popoutMod);ImGui::SameLine();changed|=ImGui::Checkbox("Audio Editor",&s.popoutAudio);
  changed|=ImGui::Checkbox("HUD Editor",&s.popoutHud);ImGui::SameLine();changed|=ImGui::Checkbox("Developer Diagnostics",&s.popoutDiagnostics);
 }
 if(changed)save_menu_shell_state(ini,s);ImGui::PopStyleVar();return true;
}
void end_menu_shell(){ImGui::EndChild();}
void render_menu_popouts(MenuShellState& s,const std::filesystem::path& ini){
 const bool before[]={s.popoutCosmetic,s.popoutInput,s.popoutMod,s.popoutAudio,s.popoutHud,s.popoutDiagnostics};
 auto popup=[](const char* title,bool* open,const char* body){if(!*open)return;if(ImGui::Begin(title,open)){ImGui::TextWrapped("%s",body);ImGui::TextDisabled("Config-only until verified game hooks are available.");}ImGui::End();};
 popup("Cosmetic Editor",&s.popoutCosmetic,"Equipment appearance controls are not connected to live game assets yet.");
 popup("Input Viewer",&s.popoutInput,"Input telemetry is unavailable while PCSX2 owns the game input loop.");
 popup("Mod Menu",&s.popoutMod,"Browse installed VFS overrides in Settings. Runtime injection is not provided.");
 popup("Audio Editor",&s.popoutAudio,"Audio routing and live patch controls are unsupported in the external-runtime architecture.");
 popup("HUD Editor",&s.popoutHud,"HUD layout values can be staged in configuration only.");
 popup("Developer Diagnostics",&s.popoutDiagnostics,"PINE port 28011, VFS cache, runtime path, and verified capability status.");
 const bool after[]={s.popoutCosmetic,s.popoutInput,s.popoutMod,s.popoutAudio,s.popoutHud,s.popoutDiagnostics};
 for(int i=0;i<6;i++)if(before[i]!=after[i]){save_menu_shell_state(ini,s);break;}
}
}
