#include "iso_reader.hpp"
#include "archive_extractor.hpp"
#include "vfs.hpp"
#include "kh2dm_core.hpp"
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
#include "imgui.h"
#include "backends/imgui_impl_win32.h"
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
#include "backends/imgui_impl_dx11.h"
#pragma comment(lib,"Comdlg32.lib")
#pragma comment(lib,"d3d11.lib")
#pragma comment(lib,"dxgi.lib")
namespace fs=std::filesystem;
namespace {
HWND window{};ID3D11Device* device{};ID3D11DeviceContext* context{};IDXGISwapChain* swap{};ID3D11RenderTargetView* target{};
fs::path root,config,cache,isoPath;std::string serial;bool menuOpen=true,fullscreen=false,running=true;
LONG_PTR oldStyle{};WINDOWPLACEMENT oldPlacement{sizeof(WINDOWPLACEMENT)};std::unique_ptr<kh2dm::Vfs> vfs;kh2dm::RuntimeState runtimeState{};
std::wstring widen(const std::string& s){if(s.empty())return {};int n=MultiByteToWideChar(CP_UTF8,0,s.c_str(),-1,nullptr,0);std::wstring o(n,L'\0');MultiByteToWideChar(CP_UTF8,0,s.c_str(),-1,o.data(),n);o.pop_back();return o;}
std::string narrow(const std::wstring& s){if(s.empty())return {};int n=WideCharToMultiByte(CP_UTF8,0,s.c_str(),-1,nullptr,0,nullptr,nullptr);std::string o(n,'\0');WideCharToMultiByte(CP_UTF8,0,s.c_str(),-1,o.data(),n,nullptr,nullptr);o.pop_back();return o;}
void log_error(const std::string& text){std::error_code ec;fs::create_directories(root/"logs",ec);std::ofstream out(root/"logs"/kh2dm::error_log_filename(std::chrono::system_clock::now()),std::ios::app);out<<text<<"\n";if(ec)out<<"Log directory error "<<ec.value()<<": "<<ec.message()<<"\n";}
void save_settings(){std::error_code ec;fs::create_directories(config,ec);std::ofstream out(config/"kh2dm.ini",std::ios::trunc);out<<"iso_path="<<narrow(isoPath.wstring())<<"\n"
 <<"disc_serial="<<serial<<"\n"
 <<"archive=cache/kh2.otr\n"
 <<"skip_prologue="<<(runtimeState.skip_prologue?"true":"false")<<"\n";}
fs::path pick_iso(){wchar_t file[32768]{};OPENFILENAMEW ofn{};ofn.lStructSize=sizeof(ofn);ofn.hwndOwner=window;ofn.lpstrFilter=L"PlayStation 2 ISO (*.iso;*.bin)\0*.iso;*.bin\0All files\0*.*\0\0";ofn.lpstrFile=file;ofn.nMaxFile=32768;ofn.lpstrTitle=L"Select your legally obtained Kingdom Hearts II ISO";ofn.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;return GetOpenFileNameW(&ofn)?fs::path(file):fs::path{};}
void release_target(){if(target){target->Release();target=nullptr;}}
void create_target(){ID3D11Texture2D* back=nullptr;if(SUCCEEDED(swap->GetBuffer(0,IID_PPV_ARGS(&back)))){device->CreateRenderTargetView(back,nullptr,&target);back->Release();}}
void resize(UINT w,UINT h){if(!swap||!w||!h)return;release_target();swap->ResizeBuffers(0,w,h,DXGI_FORMAT_UNKNOWN,0);create_target();}
bool init_d3d(){DXGI_SWAP_CHAIN_DESC sd{};sd.BufferCount=2;sd.BufferDesc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;sd.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;sd.OutputWindow=window;sd.SampleDesc.Count=1;sd.Windowed=TRUE;sd.SwapEffect=DXGI_SWAP_EFFECT_DISCARD;D3D_FEATURE_LEVEL level{};const D3D_FEATURE_LEVEL levels[]={D3D_FEATURE_LEVEL_11_0,D3D_FEATURE_LEVEL_10_1};HRESULT hr=D3D11CreateDeviceAndSwapChain(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,levels,2,D3D11_SDK_VERSION,&sd,&swap,&device,&level,&context);if(FAILED(hr))return false;create_target();return target!=nullptr;}
void shutdown_d3d(){release_target();if(swap){swap->Release();swap=nullptr;}if(context){context->Release();context=nullptr;}if(device){device->Release();device=nullptr;}}
bool import_iso(){auto chosen=pick_iso();if(chosen.empty())return false;kh2dm::IsoReader reader;if(!reader.open(chosen)){MessageBoxW(window,L"This is not a readable ISO9660 image.",L"ISO error",MB_ICONERROR);return false;}auto id=reader.system_serial();if(!id){MessageBoxW(window,L"SYSTEM.CNF does not contain a supported Kingdom Hearts II serial.",L"Unsupported disc",MB_ICONERROR);return false;}kh2dm::ExtractResult result;std::string error;if(!kh2dm::extract_archive(reader,cache,result,error)){log_error(error);MessageBoxW(window,widen(error).c_str(),L"Extraction failed",MB_ICONERROR);return false;}isoPath=fs::absolute(chosen);serial=*id;save_settings();return true;}
void toggle_fullscreen(){if(!fullscreen){oldPlacement.length=sizeof(oldPlacement);GetWindowPlacement(window,&oldPlacement);oldStyle=GetWindowLongPtrW(window,GWL_STYLE);MONITORINFO m{sizeof(m)};GetMonitorInfoW(MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST),&m);SetWindowLongPtrW(window,GWL_STYLE,oldStyle&~static_cast<LONG_PTR>(WS_OVERLAPPEDWINDOW));SetWindowPos(window,HWND_TOP,m.rcMonitor.left,m.rcMonitor.top,m.rcMonitor.right-m.rcMonitor.left,m.rcMonitor.bottom-m.rcMonitor.top,SWP_FRAMECHANGED);}else{SetWindowLongPtrW(window,GWL_STYLE,oldStyle);SetWindowPlacement(window,&oldPlacement);SetWindowPos(window,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_FRAMECHANGED);}fullscreen=!fullscreen;}
void relaunch_notice(){MessageBoxW(window,L"ISO imported and cache/kh2.otr built successfully. kh2dm will now close \u2014 please relaunch kh2dm.exe to play.",L"ISO import complete",MB_OK|MB_ICONINFORMATION);running=false;PostQuitMessage(0);}
LRESULT WINAPI wndproc(HWND w,UINT m,WPARAM wp,LPARAM lp){if(ImGui::GetCurrentContext()&&ImGui_ImplWin32_WndProcHandler(w,m,wp,lp))return 1;switch(m){case WM_SIZE:if(device&&wp!=SIZE_MINIMIZED)resize(LOWORD(lp),HIWORD(lp));return 0;case WM_SYSCOMMAND:if((wp&0xfff0)==SC_KEYMENU)return 0;break;case WM_HOTKEY:if(wp==1){menuOpen=!menuOpen;return 0;}if(wp==2){toggle_fullscreen();return 0;}break;case WM_DESTROY:PostQuitMessage(0);return 0;}return DefWindowProcW(w,m,wp,lp);}
void open_folder(const fs::path& p){std::error_code ec;fs::create_directories(p,ec);ShellExecuteW(window,L"open",p.c_str(),nullptr,nullptr,SW_SHOWNORMAL);}
void render_menu(){
 ImGui::SetNextWindowSize(ImVec2(620,560),ImGuiCond_FirstUseEver);
 if(ImGui::Begin("KH2DM MENU",&menuOpen)){
  ImGui::Text("Active disc serial: %s",serial.empty()?"Unknown":serial.c_str());
  ImGui::Text("Archive: %s",narrow(cache.wstring()).c_str());
  ImGui::Text("Mounted entries: %zu",vfs?vfs->list_entries().size():0);
  ImGui::Text("New Save Start: %s",runtimeState.skip_prologue?"Sora (Skip Prologue)":"Roxas (Play Prologue)");
  ImGui::Separator();ImGui::TextUnformatted("Mounted VFS / Asset Browser");
  ImGui::TextDisabled("Priority: kosmetics/ > mods/ > voices_en/ > cache/");
  if(ImGui::BeginChild("assets",ImVec2(0,300),true)){
   if(vfs)for(const auto& item:vfs->list_entries()){auto resolved=vfs->resolve(item);const char* layer=resolved?(resolved->packed?"cache/":(resolved->source.string().find("kosmetics")!=std::string::npos?"kosmetics/":resolved->source.string().find("mods")!=std::string::npos?"mods/":"voices_en/")):"unresolved";ImGui::BulletText("%s  [%s]",item.c_str(),layer);}
  }ImGui::EndChild();
  if(ImGui::Button("New Save"))ImGui::OpenPopup("Skip Prologue?");
  if(ImGui::BeginPopupModal("Skip Prologue?",nullptr,ImGuiWindowFlags_AlwaysAutoResize)){ImGui::TextWrapped("Skipping the prologue starts directly when you first take control of Sora.");
   if(ImGui::Button("Yes, Skip Prologue")){runtimeState.skip_prologue=true;kh2dm::write_skip_prologue(config/"kh2dm.ini",true);save_settings();ImGui::CloseCurrentPopup();}
   ImGui::SameLine();if(ImGui::Button("No, Play Prologue")){runtimeState.skip_prologue=false;kh2dm::write_skip_prologue(config/"kh2dm.ini",false);save_settings();ImGui::CloseCurrentPopup();}
   if(ImGui::Button("Cancel"))ImGui::CloseCurrentPopup();ImGui::EndPopup();}
  if(ImGui::Button("Import / Rebuild ISO Cache")){if(import_iso()){vfs=std::make_unique<kh2dm::Vfs>(root);relaunch_notice();}}
  ImGui::SameLine();if(ImGui::Button("Open Data Folder"))open_folder(root);
  if(ImGui::Button("Open Logs Folder"))open_folder(root/"logs");ImGui::SameLine();if(ImGui::Button("Close Menu"))menuOpen=false;
  if(ImGui::Button("Quit")){running=false;PostQuitMessage(0);}
 }ImGui::End();
}
}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,PWSTR,int show){
 wchar_t module[32768]{};GetModuleFileNameW(nullptr,module,32768);fs::path portable=fs::path(module).parent_path();
 auto writable=[](const fs::path& dir){std::error_code ec;fs::create_directories(dir,ec);if(ec)return false;fs::path probe=dir/L".kh2dm_write_test.tmp";HANDLE f=CreateFileW(probe.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_TEMPORARY,nullptr);if(f==INVALID_HANDLE_VALUE)return false;CloseHandle(f);DeleteFileW(probe.c_str());return true;};
 if(writable(portable))root=portable;else{wchar_t* local=nullptr;size_t len=0;if(_wdupenv_s(&local,&len,L"LOCALAPPDATA")!=0||!local||!*local){if(local)free(local);MessageBoxW(nullptr,L"Cannot find a writable application data directory.",L"KH2DM startup error",MB_ICONERROR);return 1;}root=fs::path(local)/L"kh2dm";free(local);if(!writable(root)){MessageBoxW(nullptr,L"Cannot create a writable KH2DM data directory under LocalAppData.",L"KH2DM startup error",MB_ICONERROR);return 1;}}
 config=root/"config";cache=root/"cache"/"kh2.otr";
 WNDCLASSEXW wc{sizeof(wc)};wc.lpfnWndProc=wndproc;wc.hInstance=h;wc.lpszClassName=L"KH2DM_DX11";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hbrBackground=nullptr;RegisterClassExW(&wc);
 window=CreateWindowW(wc.lpszClassName,L"Kingdom Hearts II Definitive Mix",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,1280,800,nullptr,nullptr,h,nullptr);if(!window)return 1;
 if(!init_d3d()){MessageBoxW(window,L"Direct3D 11 initialization failed.",L"KH2DM",MB_ICONERROR);DestroyWindow(window);return 1;}RegisterHotKey(window,1,MOD_NOREPEAT,VK_ESCAPE);RegisterHotKey(window,2,MOD_NOREPEAT,VK_F11);
 ShowWindow(window,show);UpdateWindow(window);
 IMGUI_CHECKVERSION();ImGui::CreateContext();ImGui::StyleColorsDark();ImGui_ImplWin32_Init(window);ImGui_ImplDX11_Init(device,context);
 std::ifstream in(config/"kh2dm.ini");std::string line;while(std::getline(in,line)){auto p=line.find('=');if(p!=std::string::npos&&line.substr(0,p)=="disc_serial")serial=line.substr(p+1);}
 if(!fs::is_regular_file(cache)){if(import_iso())relaunch_notice();else menuOpen=true;}else{vfs=std::make_unique<kh2dm::Vfs>(root);if(vfs->packed_entries().empty())log_error("Existing KH2 cache archive is invalid.");}
 runtimeState.skip_prologue=kh2dm::read_skip_prologue(config/"kh2dm.ini");
 MSG msg{};while(running){while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){if(msg.message==WM_QUIT){running=false;break;}TranslateMessage(&msg);DispatchMessageW(&msg);}if(!running)break;
  ImGui_ImplDX11_NewFrame();ImGui_ImplWin32_NewFrame();ImGui::NewFrame();
  ImGui::SetNextWindowPos(ImVec2(0,0),ImGuiCond_Always);ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize,ImGuiCond_Always);
  ImGui::Begin("KH2DM Viewport",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoBackground|ImGuiWindowFlags_NoInputs);ImGui::TextUnformatted("KH2DM native render viewport");ImGui::End();
  if(menuOpen)render_menu();
  ImGui::Render();const float clear[4]={0.035f,0.045f,0.065f,1.0f};context->OMSetRenderTargets(1,&target,nullptr);context->ClearRenderTargetView(target,clear);ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());swap->Present(1,0);
 }
 UnregisterHotKey(window,1);UnregisterHotKey(window,2);ImGui_ImplDX11_Shutdown();ImGui_ImplWin32_Shutdown();ImGui::DestroyContext();shutdown_d3d();if(IsWindow(window))DestroyWindow(window);return 0;
}