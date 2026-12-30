#include "iso_reader.hpp"
#include "archive_extractor.hpp"
#include "vfs.hpp"
#include "kh2dm_core.hpp"
#include "game_runtime.hpp"
#include "pine_client.hpp"
#include "run_variants.hpp"
#include "menu_tabs.hpp"
#include "kh2_addresses.hpp"
#include <Windows.h>
#include <shellapi.h>
#include <commdlg.h>
#include <d3d11.h>
#include <dxgi.h>
#include <filesystem>
#include <fstream>
#include <memory>
#include <chrono>
#include <string>
#include <cstdlib>
#include <algorithm>
#include <vector>
#include "imgui.h"
#include "backends/imgui_impl_win32.h"
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
#include "backends/imgui_impl_dx11.h"
#pragma comment(lib,"Comdlg32.lib")
#pragma comment(lib,"d3d11.lib")
#pragma comment(lib,"dxgi.lib")
namespace fs=std::filesystem;
#ifndef KH2DM_BUILD_SHA
#define KH2DM_BUILD_SHA "unknown"
#endif
#ifndef KH2DM_BUILD_TIMESTAMP
#define KH2DM_BUILD_TIMESTAMP "unknown"
#endif
namespace {
std::string active_menu_path() {
 static const char* tabs[]={"Settings","Enhancements","Dev Tools","Rando"};
 static const char* settings[]={"General","Graphics","Runtime","VFS / Assets"};
 static const char* enhancements[]={"Run Variants","Time Skipper","Camera","Cheats","Gameplay","Graphics","Items / Songs","Time Savers","Fixes","Restorations","Difficulty Options","HUD Editor","Cosmetic Editor","Time Splits","Audio Editor"};
 static const char* devtools[]={"General","Collision Viewer","Stats","Console","Gfx Debugger","Hook Debugger","Save Editor","Cheats","Actor Viewer","Event Log","DL Viewer","Message Viewer","Memory / Hook Debugger"};
 static const char* rando[]={"General","Seeds","Item Pools","Spoilers"};
 const int tab=std::clamp(menuShell.activeTab,0,3);
 const char* sub=settings[std::clamp(menuShell.activeSubTab[0],0,3)];
 if(tab==1)sub=enhancements[std::clamp(menuShell.activeSubTab[1],0,14)];
 else if(tab==2)sub=devtools[std::clamp(menuShell.activeSubTab[2],0,12)];
 else if(tab==3)sub=rando[std::clamp(menuShell.activeSubTab[3],0,3)];
 return std::string(tabs[tab])+" > "+sub;
}

HWND window{}; ID3D11Device* device{}; ID3D11DeviceContext* context{};
IDXGISwapChain* swap{}; ID3D11RenderTargetView* target{};
fs::path root,config,cache; std::string serial;
bool menuOpen=true,fullscreen=false,running=true; int activeTab=0; LONG_PTR oldStyle{};
WINDOWPLACEMENT oldPlacement{sizeof(WINDOWPLACEMENT)};
std::unique_ptr<kh2dm::Vfs> vfs;
kh2dm::GameRuntimeConfig runtimeConfig;
kh2dm::RunVariants runVariants;
kh2dm::MenuShellState menuShell;
kh2dm::PineClient pine;
std::string pineStatus="Disconnected";
struct BrowserEntry { std::string path; std::optional<kh2dm::VfsEntry> resolved; };
std::vector<BrowserEntry> mountedEntries;
std::string selectedEntry,rawPreviewStatus="No raw ISO slice loaded",launchStatus;
std::wstring widen(const std::string& value) {
 if(value.empty()) return {};
 int n=MultiByteToWideChar(CP_UTF8,0,value.c_str(),-1,nullptr,0);
 std::wstring out(n,L'\\0'); MultiByteToWideChar(CP_UTF8,0,value.c_str(),-1,out.data(),n); out.pop_back(); return out;
}
std::string narrow(const std::wstring& value) {
 if(value.empty()) return {};
 int n=WideCharToMultiByte(CP_UTF8,0,value.c_str(),-1,nullptr,0,nullptr,nullptr);
 std::string out(n,'\\0'); WideCharToMultiByte(CP_UTF8,0,value.c_str(),-1,out.data(),n,nullptr,nullptr); out.pop_back(); return out;
}
void log_error(const std::string& message) {
 std::error_code ec; fs::create_directories(root/"logs",ec);
 std::ofstream out(root/"logs"/kh2dm::error_log_filename(std::chrono::system_clock::now()),std::ios::app);
 out<<message<<"\n"; if(ec) out<<"Log directory error "<<ec.value()<<": "<<ec.message()<<"\n";
}
void save_settings() {
 if(!kh2dm::save_runtime_config(config/"kh2dm.ini",runtimeConfig)) log_error("Could not save config/kh2dm.ini");
 if(!kh2dm::save_run_variants(config/"kh2dm.ini",runVariants)) log_error("Could not save run variants to config/kh2dm.ini");
}
fs::path pick_file(const wchar_t* title,const wchar_t* filter) {
 wchar_t file[32768]{}; OPENFILENAMEW ofn{}; ofn.lStructSize=sizeof(ofn); ofn.hwndOwner=window;
 ofn.lpstrFilter=filter; ofn.lpstrFile=file; ofn.nMaxFile=32768; ofn.lpstrTitle=title;
 ofn.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
 return GetOpenFileNameW(&ofn)?fs::path(file):fs::path{};
}
fs::path pick_iso() { return pick_file(L"Select your legally obtained Kingdom Hearts II ISO",
 L"PlayStation 2 ISO (*.iso;*.bin)\0*.iso;*.bin\0All files\0*.*\0\0"); }
fs::path pick_runtime() { return pick_file(L"Select your PS2 runtime executable",
 L"Applications (*.exe)\0*.exe\0All files\0*.*\0\0"); }
void release_target(){if(target){target->Release();target=nullptr;}}
void create_target(){ID3D11Texture2D* back=nullptr;if(SUCCEEDED(swap->GetBuffer(0,IID_PPV_ARGS(&back)))){device->CreateRenderTargetView(back,nullptr,&target);back->Release();}}
void resize(UINT w,UINT h){if(!swap||!w||!h)return;context->OMSetRenderTargets(0,nullptr,nullptr);release_target();if(SUCCEEDED(swap->ResizeBuffers(0,w,h,DXGI_FORMAT_UNKNOWN,0)))create_target();}
bool init_d3d(){
 DXGI_SWAP_CHAIN_DESC d{};d.BufferCount=2;d.BufferDesc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;d.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
 d.OutputWindow=window;d.SampleDesc.Count=1;d.Windowed=TRUE;d.SwapEffect=DXGI_SWAP_EFFECT_DISCARD;
 D3D_FEATURE_LEVEL level{};const D3D_FEATURE_LEVEL levels[]={D3D_FEATURE_LEVEL_11_0,D3D_FEATURE_LEVEL_10_1};
 if(FAILED(D3D11CreateDeviceAndSwapChain(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,levels,2,D3D11_SDK_VERSION,&d,&swap,&device,&level,&context)))return false;
 create_target();return target!=nullptr;
}
void shutdown_d3d(){release_target();if(swap){swap->Release();swap=nullptr;}if(context){context->Release();context=nullptr;}if(device){device->Release();device=nullptr;}}
void refresh_mounted_entries(){
 mountedEntries.clear();if(!vfs)return;
 const auto names=vfs->list_entries();mountedEntries.reserve(names.size());
 for(const auto& name:names) mountedEntries.push_back({name,vfs->resolve(name)});
 if(!selectedEntry.empty()&&std::none_of(mountedEntries.begin(),mountedEntries.end(),[](const BrowserEntry& e){return e.path==selectedEntry;}))selectedEntry.clear();
}
bool import_iso(){
 const auto chosen=pick_iso();if(chosen.empty())return false;
 kh2dm::IsoReader reader;
 if(!reader.open(chosen)){MessageBoxW(window,L"This is not a readable ISO9660 image.",L"ISO error",MB_ICONERROR);return false;}
 const auto id=reader.system_serial();
 if(!id||*id!="SLUS-21005"){MessageBoxW(window,L"SYSTEM.CNF does not identify SLUS-21005 (Kingdom Hearts II).",L"Unsupported disc",MB_ICONERROR);return false;}
 kh2dm::ExtractResult result;std::string error;
 if(!kh2dm::extract_archive(reader,cache,result,error)){log_error(error);MessageBoxW(window,widen(error).c_str(),L"Extraction failed",MB_ICONERROR);return false;}
 runtimeConfig.iso_path=fs::absolute(chosen);serial=*id;
 vfs=std::make_unique<kh2dm::Vfs>(root);refresh_mounted_entries();save_settings();
 return true;
}
void toggle_fullscreen(){
 if(!fullscreen){oldPlacement.length=sizeof(oldPlacement);GetWindowPlacement(window,&oldPlacement);oldStyle=GetWindowLongPtrW(window,GWL_STYLE);
  MONITORINFO m{sizeof(m)};GetMonitorInfoW(MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST),&m);
  SetWindowLongPtrW(window,GWL_STYLE,oldStyle&~static_cast<LONG_PTR>(WS_OVERLAPPEDWINDOW));
  SetWindowPos(window,HWND_TOP,m.rcMonitor.left,m.rcMonitor.top,m.rcMonitor.right-m.rcMonitor.left,m.rcMonitor.bottom-m.rcMonitor.top,SWP_FRAMECHANGED);
 }else{SetWindowLongPtrW(window,GWL_STYLE,oldStyle);SetWindowPlacement(window,&oldPlacement);SetWindowPos(window,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_FRAMECHANGED);}
 fullscreen=!fullscreen;
}
LRESULT WINAPI wndproc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
 if(ImGui::GetCurrentContext()&&ImGui_ImplWin32_WndProcHandler(h,msg,wp,lp))return 1;
 switch(msg){
 case WM_SIZE:if(device&&wp!=SIZE_MINIMIZED)resize(LOWORD(lp),HIWORD(lp));return 0;
 case WM_SYSCOMMAND:if((wp&0xfff0)==SC_KEYMENU)return 0;break;
 case WM_HOTKEY:if(wp==1){menuOpen=!menuOpen;return 0;}if(wp==2){toggle_fullscreen();return 0;}break;
 case WM_DESTROY:PostQuitMessage(0);return 0;
 }return DefWindowProcW(h,msg,wp,lp);
}
void open_folder(const fs::path& path){std::error_code ec;fs::create_directories(path,ec);ShellExecuteW(window,L"open",path.c_str(),nullptr,nullptr,SW_SHOWNORMAL);}
const kh2dm::VfsEntry* selected_index_entry(){
 if(!vfs)return nullptr;
 for(const auto& e:vfs->packed_entries())if(e.path==selectedEntry&&e.path.rfind("hash/",0)==0)return &e;
 return nullptr;
}
void load_raw_slice(){
 const auto* entry=selected_index_entry();
 if(!entry){rawPreviewStatus="Select a packed KH2.IDX entry first";return;}
 if(runtimeConfig.iso_path.empty()){rawPreviewStatus="Import/select the source ISO first";return;}
 kh2dm::IsoReader reader;if(!reader.open(runtimeConfig.iso_path)){rawPreviewStatus="Could not open source ISO";return;}
 auto img=reader.find("KH2.IMG");if(!img){rawPreviewStatus="KH2.IMG missing from ISO";return;}
 constexpr size_t limit=4096;size_t amount=static_cast<size_t>(std::min<uint64_t>(entry->size,limit));
 std::vector<uint8_t> bytes(amount);
 if(!reader.read_entry_bytes(*img,entry->source_offset,bytes.data(),bytes.size())){rawPreviewStatus="ISO slice read failed: "+reader.last_error();return;}
 rawPreviewStatus="Read "+std::to_string(bytes.size())+" raw bytes at KH2.IDX offset "+std::to_string(entry->source_offset)+
  " (entry size "+std::to_string(entry->size)+")";
}
fs::path override_target(const char* layer) { return root/layer/fs::u8path(selectedEntry); }
void render_run_variants() {
 ImGui::Separator();
 ImGui::TextUnformatted("PINE Connection Status");
 ImGui::TextColored(pine.connected()?ImVec4(0.2f,0.9f,0.3f,1):ImVec4(0.95f,0.55f,0.2f,1),
  "%s",pine.connected()?"Connected to SLUS-21005":pineStatus.c_str());
 ImGui::SameLine();
 if(ImGui::Button("Reconnect")) {
  std::string error;
  if(pine.connect(runtimeConfig.pine_port,error))pineStatus="Connected to SLUS-21005";
  else pineStatus=error;
 }
 int port=runtimeConfig.pine_port;
 ImGui::SetNextItemWidth(110);
 if(ImGui::InputInt("PINE TCP Port",&port)) {
  runtimeConfig.pine_port=static_cast<std::uint16_t>(std::clamp(port,1,65535));
  save_settings();
 }
 ImGui::Separator();
 ImGui::TextUnformatted("Run Variants");
 ImGui::TextDisabled("Config-Only: options persist to kh2dm.ini; live gameplay hooks are not verified.");
 bool changed=false;
 int character=static_cast<int>(runVariants.character);
 const char* characters[]={"Standard (Sora)","Roxas-Only Run"};
 if(ImGui::Combo("Character / Outfit Mode",&character,characters,2)) {
  runVariants.character=static_cast<kh2dm::CharacterMode>(character);changed=true;
 }
 changed|=ImGui::Checkbox("Roxas Magic Replacement",&runVariants.roxasMagicReplacement);
 if(runVariants.roxasMagicReplacement) {
  changed|=ImGui::SliderFloat("Strength Boost",&runVariants.strengthMultiplier,0.1f,5.0f,"%.2fx");
  changed|=ImGui::SliderFloat("Defense Boost",&runVariants.defenseMultiplier,0.1f,5.0f,"%.2fx");
  ImGui::TextDisabled("Standard MP spells off; 0-MP Reversal hook requires verified game offsets.");
 }
 int form=static_cast<int>(runVariants.form);
 const char* forms[]={"Normal","Valor Only","Wisdom Only","Limit Only","Master Only","Final Only","Anti Form Only"};
 if(ImGui::Combo("Form Lock / Single-Form Run",&form,forms,7)){runVariants.form=static_cast<kh2dm::FormLock>(form);changed=true;}
 changed|=ImGui::Checkbox("Lock Drive Gauge Full",&runVariants.driveGaugeFull);
 changed|=ImGui::Checkbox("Prevent Automatic Form Revert",&runVariants.preventFormRevert);
 changed|=ImGui::Checkbox("Dual-Wield Form",&runVariants.dualWield);
 ImGui::Separator();
 ImGui::TextUnformatted("Anti Form Overhaul");
 changed|=ImGui::Checkbox("Selectable Anti Form",&runVariants.antiSelectable);
 changed|=ImGui::Checkbox("Buffed Anti Form",&runVariants.antiBuffed);
 if(runVariants.antiBuffed) {
  changed|=ImGui::SliderFloat("Anti Attack / Strength",&runVariants.antiAttackMultiplier,0.1f,8.0f,"%.2fx");
  changed|=ImGui::SliderFloat("Anti Defense",&runVariants.antiDefenseMultiplier,0.1f,8.0f,"%.2fx");
  changed|=ImGui::SliderFloat("Anti Drive Duration",&runVariants.antiDurationMultiplier,0.1f,8.0f,"%.2fx");
 }
 changed|=ImGui::Checkbox("Allow Chests / Items in Anti Form",&runVariants.antiAllowChestsItems);
 changed|=ImGui::Checkbox("Allow Reaction Commands in Anti Form",&runVariants.antiAllowReactionCommands);
 if(changed)save_settings();
 ImGui::BeginDisabled(true);ImGui::Button("Apply Run Variants: Unsupported / Locked");ImGui::EndDisabled();
 if(ImGui::IsItemHovered()){ImGui::BeginTooltip();ImGui::TextUnformatted("No verified SLUS-21005 offsets are available. Settings remain config-only.");ImGui::EndTooltip();}
 ImGui::Separator();
 ImGui::TextUnformatted("Time Skipper");
 if(ImGui::Checkbox("Skip Prologue",&runtimeConfig.skip_prologue)) {
  kh2dm::write_skip_prologue(config/"kh2dm.ini",runtimeConfig.skip_prologue);save_settings();
 }
 bool timeChanged=false;
 timeChanged|=ImGui::Checkbox("No Cutscenes",&runVariants.noCutscenes);
 timeChanged|=ImGui::Checkbox("Unlock All Worlds",&runVariants.unlockAllWorlds);
 if(timeChanged)save_settings();
 ImGui::BeginDisabled(true);ImGui::Button("Apply Time Skipper: Unsupported / Locked");ImGui::EndDisabled();
 if(ImGui::IsItemHovered()){ImGui::BeginTooltip();ImGui::TextUnformatted("No verified cutscene timer or world flag addresses are installed.");ImGui::EndTooltip();}
 ImGui::TextWrapped("Live memory writes require a verified SLUS-21005 address map. Unverified addresses are deliberately disabled.");
}

void render_menu(){
 ImGui::GetIO().FontGlobalScale=menuShell.uiScale;
 if(menuShell.fillScreen){ImGui::SetNextWindowPos(ImVec2(0,0),ImGuiCond_Always);ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize,ImGuiCond_Always);}
 else ImGui::SetNextWindowSize(ImVec2(980,760),ImGuiCond_FirstUseEver);
 const ImGuiWindowFlags shellFlags=menuShell.fillScreen?(ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoResize|ImGuiWindowFlags_NoCollapse):0;
 if(ImGui::Begin("KH2DM MENU",&menuOpen,shellFlags)){
  if(!kh2dm::begin_menu_shell(menuShell,config/"kh2dm.ini")){ImGui::End();kh2dm::render_menu_popouts(menuShell,config/"kh2dm.ini");return;}
  activeTab=menuShell.activeTab;
  if(activeTab==0 && (menuShell.activeSubTab[0]==0 || menuShell.activeSubTab[0]==3)){
  ImGui::Text("Disc serial: %s",serial.empty()?"Unknown":serial.c_str());
  ImGui::Text("ISO: %s",runtimeConfig.iso_path.empty()?"Not configured":narrow(runtimeConfig.iso_path.wstring()).c_str());
  ImGui::Text("Index/cache: cache/kh2.otr");
  ImGui::Text("Mounted entries: %zu",mountedEntries.size());
  ImGui::Text("New Save Start: %s",runtimeConfig.skip_prologue?"Sora (Skip Prologue)":"Roxas (Play Prologue)");
  ImGui::Separator();
  ImGui::TextUnformatted("Mounted VFS / Asset Browser");
  ImGui::TextDisabled("Override priority: kosmetics/ > mods/ > voices_en/ > cache/");
  if(ImGui::BeginChild("assets",ImVec2(0,300),true)){
   ImGuiListClipper clipper;clipper.Begin(static_cast<int>(mountedEntries.size()));
   while(clipper.Step())for(int i=clipper.DisplayStart;i<clipper.DisplayEnd;i++){
    const auto& item=mountedEntries[static_cast<size_t>(i)];
    const char* layer="cache/";
    if(item.resolved&&!item.resolved->packed){
     const auto src=item.resolved->source.generic_string();
     if(src.find("/kosmetics/")!=std::string::npos)layer="kosmetics/";
     else if(src.find("/mods/")!=std::string::npos)layer="mods/";
     else if(src.find("/voices_en/")!=std::string::npos)layer="voices_en/";
    }
    const std::string label=item.path+"  ["+layer+"]";
    if(ImGui::Selectable(label.c_str(),selectedEntry==item.path))selectedEntry=item.path;
   }
  }
  ImGui::EndChild();
  if(!selectedEntry.empty()){
   ImGui::Separator();ImGui::Text("Selected: %s",selectedEntry.c_str());
   if(const auto* idx=selected_index_entry()){
    ImGui::Text("KH2.IDX hash32 0x%08X  hash16 0x%04X  flags 0x%04X",idx->hash32,idx->hash16,idx->flags);
    ImGui::Text("Raw KH2.IMG offset: 0x%08X (%u)  Stored size: %llu",idx->source_offset,idx->source_offset,static_cast<unsigned long long>(idx->size));
    if(ImGui::Button("Read Raw ISO Slice (first 4 KiB)"))load_raw_slice();
   }else ImGui::TextDisabled("This entry is an override-only file and has no KH2.IDX slice.");
   ImGui::TextWrapped("%s",rawPreviewStatus.c_str());
   ImGui::TextDisabled("Place a same-path replacement file in one of these folders:");
   for(const char* layer:{"kosmetics","mods","voices_en"}){
    const auto dest=override_target(layer);
    ImGui::Text("%s",narrow(dest.wstring()).c_str());
    const std::string button=std::string("Open ")+layer;
    if(ImGui::Button(button.c_str()))open_folder(dest.parent_path());
    ImGui::SameLine();
   }
   ImGui::NewLine();
  }
  }
  if(activeTab==1 && menuShell.activeSubTab[1]<2) render_run_variants();
  if(activeTab==2 && menuShell.activeSubTab[2]==0){
   ImGui::TextUnformatted("Developer Tools");
   ImGui::Separator();
   ImGui::Text("Build commit: %s",KH2DM_BUILD_SHA);
   ImGui::Text("Build timestamp: %s",KH2DM_BUILD_TIMESTAMP);
   ImGui::Text("Active menu: %s",active_menu_path().c_str());
   ImGui::Text("PINE: %s",pine.connected()?"Connected":"Disconnected");
   ImGui::Text("Target serial: %s",serial.c_str());
   ImGui::Text("PINE port: %u",static_cast<unsigned>(runtimeConfig.pine_port));
   ImGui::TextWrapped("Live memory writes remain disabled until SLUS-21005 addresses are verified. No offsets are guessed.");
   if(ImGui::Button("Reconnect PINE")){std::string error;if(pine.connect(runtimeConfig.pine_port,error))pineStatus="Connected to SLUS-21005";else pineStatus=error;}
   ImGui::TextWrapped("Status: %s",pineStatus.c_str());
   if(ImGui::Button("Open Logs Folder"))open_folder(root/"logs");
   ImGui::Separator();ImGui::TextUnformatted("Capability Status");
   for(const auto& capability:kh2dm::capability_status){
    const char* state="Unsupported / Locked";
    switch(capability.state){
     case kh2dm::SupportState::VerifiedActive: state="Verified Active"; break;
     case kh2dm::SupportState::ConfigOnly: state="Config-Only"; break;
     case kh2dm::SupportState::DegradedFallback: state="Degraded / Fallback"; break;
     case kh2dm::SupportState::UnsupportedLocked: state="Unsupported / Locked"; break;
    }
    ImGui::BulletText("%.*s: %s",static_cast<int>(capability.name.size()),capability.name.data(),state);
    if(ImGui::IsItemHovered()){ImGui::BeginTooltip();ImGui::Text("%.*s",static_cast<int>(capability.reason.size()),capability.reason.data());ImGui::EndTooltip();}
   }
   ImGui::TextDisabled("PCSX2 Qt remains the external game runtime. PINE port 28011 and the VFS remain active.");
  }
  if(activeTab==3){
   ImGui::TextUnformatted("Randomizer");
   ImGui::TextWrapped("Randomizer integration is not implemented in this build. This tab is reserved for seed settings, item pools, and spoiler controls.");
   ImGui::TextDisabled("No randomizer settings are applied to the game.");
  }
  if(activeTab==0 && menuShell.activeSubTab[0]==2){
  ImGui::Separator();
  if(ImGui::Button("New Save"))ImGui::OpenPopup("Skip Prologue?");
  if(ImGui::BeginPopupModal("Skip Prologue?",nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
   ImGui::TextWrapped("Skipping the prologue starts directly when you first take control of Sora.");
   if(ImGui::Button("Yes, Skip Prologue")){runtimeConfig.skip_prologue=true;kh2dm::write_skip_prologue(config/"kh2dm.ini",true);save_settings();ImGui::CloseCurrentPopup();}
   ImGui::SameLine();
   if(ImGui::Button("No, Play Prologue")){runtimeConfig.skip_prologue=false;kh2dm::write_skip_prologue(config/"kh2dm.ini",false);save_settings();ImGui::CloseCurrentPopup();}
   if(ImGui::Button("Cancel"))ImGui::CloseCurrentPopup();ImGui::EndPopup();
  }
  if(ImGui::Button("Import / Rebuild ISO Cache")){
   if(import_iso()){launchStatus="ISO imported and VFS snapshot refreshed";rawPreviewStatus="No raw ISO slice loaded";}
  }
  ImGui::SameLine();if(ImGui::Button("Set PS2 Runtime EXE")){auto p=pick_runtime();if(!p.empty()){runtimeConfig.runtime_exe=fs::absolute(p);save_settings();}}
  ImGui::SameLine();if(ImGui::Button("Launch ISO")){
   if(runtimeConfig.runtime_exe.empty()){auto picked=pick_runtime();if(!picked.empty())runtimeConfig.runtime_exe=fs::absolute(picked);}
   save_settings();
   const auto commandLine=kh2dm::resolved_runtime_command_line(runtimeConfig);
   log_error("Launch command line: "+narrow(commandLine));
   std::string error;
   if(kh2dm::launch_game_runtime(runtimeConfig,root/"kosmetics",root/"mods",root/"voices_en",error))launchStatus="PS2 runtime launched";
   else{launchStatus=error;log_error(error);MessageBoxW(window,widen(error).c_str(),L"Launch failed",MB_ICONERROR);}
  }
  ImGui::TextWrapped("Runtime: %s",runtimeConfig.runtime_exe.empty()?"Not configured":narrow(runtimeConfig.runtime_exe.wstring()).c_str());
  ImGui::TextDisabled("PCSX2 receives only the positional ISO path. runtime_args default: \"{iso}\".");
  ImGui::TextWrapped("%s",launchStatus.c_str());
  if(ImGui::Button("Open Data Folder"))open_folder(root);
  ImGui::SameLine();if(ImGui::Button("Open Logs Folder"))open_folder(root/"logs");
  ImGui::SameLine();if(ImGui::Button("Close Menu"))menuOpen=false;
  if(ImGui::Button("Quit")){running=false;PostQuitMessage(0);}
  }
  kh2dm::end_menu_shell();
 }
 ImGui::End();
 kh2dm::render_menu_popouts(menuShell,config/"kh2dm.ini");
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int show){
 CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
 wchar_t module[32768]{};GetModuleFileNameW(nullptr,module,32768);const fs::path portable=fs::path(module).parent_path();
 auto writable=[](const fs::path& dir){std::error_code ec;fs::create_directories(dir,ec);if(ec)return false;
  auto p=dir/L".kh2dm_write_test.tmp";HANDLE f=CreateFileW(p.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_TEMPORARY,nullptr);
  if(f==INVALID_HANDLE_VALUE)return false;CloseHandle(f);DeleteFileW(p.c_str());return true;};
 if(writable(portable))root=portable;else{wchar_t* local=nullptr;size_t len=0;
  if(_wdupenv_s(&local,&len,L"LOCALAPPDATA")!=0||!local||!*local){if(local)free(local);MessageBoxW(nullptr,L"Cannot find a writable application data directory.",L"KH2DM startup error",MB_ICONERROR);CoUninitialize();return 1;}
  root=fs::path(local)/L"kh2dm";free(local);if(!writable(root)){MessageBoxW(nullptr,L"Cannot create writable KH2DM data directory.",L"KH2DM startup error",MB_ICONERROR);CoUninitialize();return 1;}}
 config=root/"config";cache=root/"cache"/"kh2.otr";
 kh2dm::load_runtime_config(config/"kh2dm.ini",runtimeConfig);
 kh2dm::load_run_variants(config/"kh2dm.ini",runVariants);
 kh2dm::load_menu_shell_state(config/"kh2dm.ini",menuShell);
 WNDCLASSEXW wc{sizeof(wc)};wc.lpfnWndProc=wndproc;wc.hInstance=instance;wc.lpszClassName=L"KH2DM_LIVE_ISO";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);RegisterClassExW(&wc);
 window=CreateWindowW(wc.lpszClassName,L"Kingdom Hearts II Definitive Mix",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,1100,820,nullptr,nullptr,instance,nullptr);
 if(!window){CoUninitialize();return 1;}if(!init_d3d()){MessageBoxW(window,L"Direct3D 11 initialization failed.",L"KH2DM",MB_ICONERROR);DestroyWindow(window);CoUninitialize();return 1;}
 RegisterHotKey(window,1,MOD_NOREPEAT,VK_ESCAPE);RegisterHotKey(window,2,MOD_NOREPEAT,VK_F11);ShowWindow(window,show);UpdateWindow(window);
 IMGUI_CHECKVERSION();ImGui::CreateContext();ImGui::GetIO().ConfigFlags|=ImGuiConfigFlags_NavEnableKeyboard;ImGui::StyleColorsDark();ImGui_ImplWin32_Init(window);ImGui_ImplDX11_Init(device,context);
 serial="SLUS-21005";
 if(!fs::is_regular_file(cache)){if(import_iso())launchStatus="ISO imported and cache built";}
 else{vfs=std::make_unique<kh2dm::Vfs>(root);if(vfs->packed_entries().empty())log_error("Existing KH2 cache archive is invalid.");refresh_mounted_entries();}
 log_error(std::string("Build commit: ")+KH2DM_BUILD_SHA+" | Build timestamp: "+KH2DM_BUILD_TIMESTAMP+" | Active menu: "+active_menu_path());
 MSG msg{};while(running){while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){if(msg.message==WM_QUIT){running=false;break;}TranslateMessage(&msg);DispatchMessageW(&msg);}if(!running)break;
  ImGui_ImplDX11_NewFrame();ImGui_ImplWin32_NewFrame();ImGui::NewFrame();
  context->OMSetRenderTargets(1,&target,nullptr);const float clear[4]={0.025f,0.035f,0.055f,1.0f};context->ClearRenderTargetView(target,clear);
  if(menuOpen)render_menu();ImGui::Render();ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());swap->Present(1,0);
 }
 pine.disconnect();UnregisterHotKey(window,1);UnregisterHotKey(window,2);ImGui_ImplDX11_Shutdown();ImGui_ImplWin32_Shutdown();ImGui::DestroyContext();shutdown_d3d();if(IsWindow(window))DestroyWindow(window);CoUninitialize();return 0;
}
