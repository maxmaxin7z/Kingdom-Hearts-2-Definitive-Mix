#include "kh2dm_core.hpp"
#include <Windows.h>
#include <commdlg.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <algorithm>
#include <cstdlib>

#pragma comment(lib, "Comdlg32.lib")

namespace fs = std::filesystem;
namespace {
constexpr int ID_CHANGE_ISO=101, ID_CHANGE_PC=102, ID_LAUNCH=103, ID_STATUS=104, ID_DETAILS=105;
HWND g_window{}, g_status{}, g_details{}, g_changeIso{}, g_changePc{}, g_launch{};
fs::path g_root, g_config, g_iso, g_pcsx2;
PROCESS_INFORMATION g_process{};
HWND g_gameWindow{};
bool g_menuOpen=true, g_fullscreen=false;
WINDOWPLACEMENT g_savedPlacement{sizeof(WINDOWPLACEMENT)};
LONG_PTR g_savedStyle{};

std::wstring widen(const std::string& s) {
 if(s.empty()) return {};
 int n=MultiByteToWideChar(CP_UTF8,0,s.c_str(),-1,nullptr,0);
 std::wstring out(static_cast<size_t>(n),L'\0');
 MultiByteToWideChar(CP_UTF8,0,s.c_str(),-1,out.data(),n);
 if(!out.empty()) out.pop_back();
 return out;
}
std::string narrow(const std::wstring& s) {
 if(s.empty()) return {};
 int n=WideCharToMultiByte(CP_UTF8,0,s.c_str(),-1,nullptr,0,nullptr,nullptr);
 std::string out(static_cast<size_t>(n),'\0');
 WideCharToMultiByte(CP_UTF8,0,s.c_str(),-1,out.data(),n,nullptr,nullptr);
 if(!out.empty()) out.pop_back();
 return out;
}
std::wstring quote(const std::wstring& value) {
 std::wstring out=L"\""; unsigned int slashes=0;
 for(wchar_t ch:value) {
  if(ch==L'\\') ++slashes;
  else if(ch==L'"') { out.append(slashes*2+1,L'\\'); out.push_back(ch); slashes=0; }
  else { out.append(slashes,L'\\'); slashes=0; out.push_back(ch); }
 }
 out.append(slashes*2,L'\\'); out.push_back(L'"'); return out;
}
void message(const std::wstring& text,const wchar_t* title=L"Kingdom Hearts Definitive Mix") {
 MessageBoxW(g_window,text.c_str(),title,MB_OK|MB_ICONINFORMATION);
}
bool serial_in_iso(const fs::path& path,std::string& found) {
 std::ifstream file(path,std::ios::binary);
 if(!file) return false;
 constexpr size_t chunk=1024*1024;
 std::vector<char> data(chunk+32);
 std::string carry;
 while(file) {
  file.read(data.data()+carry.size(),static_cast<std::streamsize>(chunk));
  auto got=static_cast<size_t>(file.gcount());
  std::copy(carry.begin(),carry.end(),data.begin());
  std::string_view view(data.data(),carry.size()+got);
  for(auto serial:kh2dm::allowed_serials) {
   // PS2 SYSTEM.CNF stores the disc ID as e.g. SLUS_210.05;
   // convert that on-disc form back to the public SLUS-21005 serial.
   std::string discId(serial.substr(0,4));
   discId.push_back('_');
   discId.append(serial.substr(5,3));
   discId.push_back('.');
   discId.append(serial.substr(8,2));
   if(view.find(serial)!=std::string_view::npos || view.find(discId)!=std::string_view::npos) {
    found=std::string(serial); return true;
   }
  }
  size_t keep=std::min<size_t>(32,view.size());
  carry.assign(view.substr(view.size()-keep));
 }
 return false;
}
bool validate_iso(const fs::path& path,std::string& serial) {
 if(!fs::is_regular_file(path)) return false;
 return serial_in_iso(path,serial);
}
fs::path detect_pcsx2() {
 wchar_t env[32768]{};
 DWORD n=GetEnvironmentVariableW(L"PCSX2_PATH",env,32768);
 if(n>0&&n<32768&&fs::is_regular_file(env)) return env;
 wchar_t found[32768]{};
 if(SearchPathW(nullptr,L"pcsx2-qt.exe",nullptr,32768,found,nullptr)>0) return found;
 std::vector<fs::path> candidates;
 if(const wchar_t* pf=_wgetenv(L"ProgramFiles")) candidates.emplace_back(fs::path(pf)/L"PCSX2"/L"pcsx2-qt.exe");
 if(const wchar_t* la=_wgetenv(L"LOCALAPPDATA")) candidates.emplace_back(fs::path(la)/L"Programs"/L"PCSX2"/L"pcsx2-qt.exe");
 for(const auto& p:candidates) if(fs::is_regular_file(p)) return p;
 return {};
}
void load_settings() {
 std::ifstream in(g_config/"kh2dm.ini");
 std::string line;
 while(std::getline(in,line)) {
  auto pos=line.find('=');
  if(pos==std::string::npos) continue;
  auto key=line.substr(0,pos), value=line.substr(pos+1);
  if(key=="iso_path") g_iso=widen(value);
  else if(key=="pcsx2_path") g_pcsx2=widen(value);
 }
}
void save_settings() {
 std::error_code ec; fs::create_directories(g_config,ec);
 std::ofstream out(g_config/"kh2dm.ini",std::ios::trunc);
 out<<"iso_path="<<narrow(g_iso.wstring())<<"\npcsx2_path="<<narrow(g_pcsx2.wstring())<<"\n";
}
fs::path browse_file(const wchar_t* filter,const wchar_t* title) {
 wchar_t path[32768]{};
 OPENFILENAMEW ofn{}; ofn.lStructSize=sizeof(ofn); ofn.hwndOwner=g_window;
 ofn.lpstrFilter=filter; ofn.lpstrFile=path; ofn.nMaxFile=32768;
 ofn.lpstrTitle=title; ofn.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
 return GetOpenFileNameW(&ofn)?fs::path(path):fs::path{};
}
bool choose_iso() {
 static constexpr wchar_t filter[]=L"PlayStation 2 ISO (*.iso;*.bin)\0*.iso;*.bin\0All files (*.*)\0*.*\0\0";
 auto path=browse_file(filter,L"Select your Kingdom Hearts II ISO");
 if(path.empty()) return false;
 std::string serial;
 if(!validate_iso(path,serial)) {
  message(L"That file does not contain one of the supported Kingdom Hearts II serials.\n\nSupported: SLUS-21005, SLPM-66675, SLES-54114, SLES-54232, SLES-54233, SLES-54234",L"Unsupported ISO");
  return false;
 }
 g_iso=fs::absolute(path); save_settings(); return true;
}
bool choose_pcsx2() {
 static constexpr wchar_t filter[]=L"PCSX2 executable (pcsx2-qt.exe)\0pcsx2-qt.exe\0Executables (*.exe)\0*.exe\0\0";
 auto path=browse_file(filter,L"Locate pcsx2-qt.exe");
 if(path.empty()) return false;
 if(_wcsicmp(path.filename().c_str(),L"pcsx2-qt.exe")!=0) { message(L"Please select pcsx2-qt.exe"); return false; }
 g_pcsx2=fs::absolute(path); save_settings(); return true;
}
HWND find_game_window(DWORD pid) {
 struct Search { DWORD pid; HWND hwnd; } s{pid,nullptr};
 EnumWindows([](HWND w,LPARAM p)->BOOL {
  auto* s=reinterpret_cast<Search*>(p); DWORD owner=0; GetWindowThreadProcessId(w,&owner);
  if(owner==s->pid&&IsWindowVisible(w)&&GetWindow(w,GW_OWNER)==nullptr) {s->hwnd=w;return FALSE;}
  return TRUE;
 },reinterpret_cast<LPARAM>(&s));
 return s.hwnd;
}
void launch_game() {
 if(!fs::is_regular_file(g_iso)) { message(L"Choose a valid Kingdom Hearts II ISO first."); return; }
 std::string serial;
 if(!validate_iso(g_iso,serial)) { message(L"The saved ISO failed serial validation. Please choose it again."); return; }
 if(!fs::is_regular_file(g_pcsx2)) {
  g_pcsx2=detect_pcsx2();
  if(g_pcsx2.empty()&&!choose_pcsx2()) return;
  save_settings();
 }
 if(g_process.hProcess&&WaitForSingleObject(g_process.hProcess,0)==WAIT_TIMEOUT) {
  TerminateProcess(g_process.hProcess,0);
  WaitForSingleObject(g_process.hProcess,3000);
  CloseHandle(g_process.hProcess); CloseHandle(g_process.hThread); g_process={};
 }
 std::wstring cmd=quote(g_pcsx2.wstring())+L" "+quote(g_iso.wstring());
 STARTUPINFOW si{}; si.cb=sizeof(si);
 if(!CreateProcessW(g_pcsx2.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_UNICODE_ENVIRONMENT,nullptr,g_pcsx2.parent_path().c_str(),&si,&g_process)) {
  message(L"Could not launch PCSX2. Check the saved PCSX2 path."); return;
 }
 g_gameWindow=nullptr; g_fullscreen=false;
}
void set_menu(bool open) {
 g_menuOpen=open;
 ShowWindow(g_changeIso,open?SW_SHOW:SW_HIDE);
 ShowWindow(g_changePc,open?SW_SHOW:SW_HIDE);
 ShowWindow(g_launch,open?SW_SHOW:SW_HIDE);
 ShowWindow(g_details,open?SW_SHOW:SW_HIDE);
}
void refresh() {
 std::string serial; bool valid=validate_iso(g_iso,serial);
 std::wstring status=L"PCSX2: "+(g_pcsx2.empty()?std::wstring(L"not configured"):g_pcsx2.wstring());
 SetWindowTextW(g_status,status.c_str());
 std::wstring details=L"ISO: "+(g_iso.empty()?std::wstring(L"not selected"):g_iso.wstring());
 details+=valid?L"\nSerial: "+widen(serial):L"\nSerial: missing or unsupported";
 details+=L"\nVFS priority: kosmetics/ > mods/ > voices_en/ > cache/";
 details+=L"\nError logs: kh2dm_error_log_MM.DD.YY_HH.MM.SS.log";
 SetWindowTextW(g_details,details.c_str());
}
void layout(HWND w) {
 CreateWindowW(L"STATIC",L"Kingdom Hearts Definitive Mix",WS_CHILD|WS_VISIBLE,20,16,600,32,w,nullptr,nullptr,nullptr);
 g_status=CreateWindowW(L"STATIC",L"",WS_CHILD|WS_VISIBLE,20,56,680,24,w,reinterpret_cast<HMENU>(ID_STATUS),nullptr,nullptr);
 g_details=CreateWindowW(L"STATIC",L"",WS_CHILD|WS_VISIBLE,20,90,680,112,w,reinterpret_cast<HMENU>(ID_DETAILS),nullptr,nullptr);
 g_changeIso=CreateWindowW(L"BUTTON",L"Change Kingdom Hearts ISO",WS_CHILD|WS_VISIBLE|WS_TABSTOP,20,220,220,34,w,reinterpret_cast<HMENU>(ID_CHANGE_ISO),nullptr,nullptr);
 g_changePc=CreateWindowW(L"BUTTON",L"Change PCSX2 Path",WS_CHILD|WS_VISIBLE|WS_TABSTOP,250,220,190,34,w,reinterpret_cast<HMENU>(ID_CHANGE_PC),nullptr,nullptr);
 g_launch=CreateWindowW(L"BUTTON",L"Launch / Restart KH2",WS_CHILD|WS_VISIBLE|WS_TABSTOP,450,220,190,34,w,reinterpret_cast<HMENU>(ID_LAUNCH),nullptr,nullptr);
}
LRESULT CALLBACK wndproc(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
 switch(msg) {
 case WM_CREATE: layout(w); RegisterHotKey(w,1,MOD_NOREPEAT,VK_ESCAPE); RegisterHotKey(w,2,MOD_NOREPEAT,VK_F11); return 0;
 case WM_COMMAND:
  if(LOWORD(wp)==ID_CHANGE_ISO) { if(choose_iso()) {refresh();launch_game();} }
  else if(LOWORD(wp)==ID_CHANGE_PC) { if(choose_pcsx2()) refresh(); }
  else if(LOWORD(wp)==ID_LAUNCH) launch_game();
  return 0;
 case WM_HOTKEY:
  if(wp==1) {set_menu(!g_menuOpen);return 0;}
  if(wp==2) { SendMessageW(w,WM_KEYDOWN,VK_F11,0); return 0; }
  return 0;
 case WM_KEYDOWN:
  if(wp==VK_ESCAPE) {set_menu(!g_menuOpen);return 0;}
  if(wp==VK_F11&&g_process.hProcess) {
   if(!g_gameWindow) g_gameWindow=find_game_window(g_process.dwProcessId);
   if(g_gameWindow&&IsWindow(g_gameWindow)) {
    if(!g_fullscreen) {
     g_savedPlacement.length=sizeof(g_savedPlacement); GetWindowPlacement(g_gameWindow,&g_savedPlacement);
     g_savedStyle=GetWindowLongPtrW(g_gameWindow,GWL_STYLE);
     MONITORINFO m{sizeof(m)}; GetMonitorInfoW(MonitorFromWindow(g_gameWindow,MONITOR_DEFAULTTONEAREST),&m);
     SetWindowLongPtrW(g_gameWindow,GWL_STYLE,g_savedStyle&~static_cast<LONG_PTR>(WS_OVERLAPPEDWINDOW));
     SetWindowPos(g_gameWindow,HWND_TOP,m.rcMonitor.left,m.rcMonitor.top,m.rcMonitor.right-m.rcMonitor.left,m.rcMonitor.bottom-m.rcMonitor.top,SWP_NOOWNERZORDER|SWP_FRAMECHANGED);
    } else {
     SetWindowLongPtrW(g_gameWindow,GWL_STYLE,g_savedStyle); SetWindowPlacement(g_gameWindow,&g_savedPlacement);
     SetWindowPos(g_gameWindow,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOOWNERZORDER|SWP_FRAMECHANGED);
    }
    g_fullscreen=!g_fullscreen;
   }
   return 0;
  }
  return 0;
 case WM_CLOSE: DestroyWindow(w); return 0;
 case WM_DESTROY: UnregisterHotKey(w,1); UnregisterHotKey(w,2); PostQuitMessage(0); return 0;
 }
 return DefWindowProcW(w,msg,wp,lp);
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE, PWSTR,int show) {
 wchar_t module[32768]{}; GetModuleFileNameW(nullptr,module,32768);
 g_root=fs::path(module).parent_path(); g_config=g_root/L"config";
 load_settings();
 WNDCLASSW wc{}; wc.lpfnWndProc=wndproc; wc.hInstance=instance; wc.lpszClassName=L"KH2DMMainWindow";
 wc.hCursor=LoadCursor(nullptr,IDC_ARROW); wc.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_WINDOW+1);
 RegisterClassW(&wc);
 g_window=CreateWindowW(wc.lpszClassName,L"Kingdom Hearts Definitive Mix",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX, CW_USEDEFAULT,CW_USEDEFAULT,720,320,nullptr,nullptr,instance,nullptr);
 if(!g_window) return 1;
 ShowWindow(g_window,show); UpdateWindow(g_window);
 if(g_pcsx2.empty()) g_pcsx2=detect_pcsx2();
 std::string serial;
 if(g_iso.empty()||!validate_iso(g_iso,serial)) {
  set_menu(true); refresh();
  message(L"First time setup: select your Kingdom Hearts II ISO. The ISO will be checked against the supported game serials.");
  if(!choose_iso()) { message(L"An approved Kingdom Hearts II ISO is required to continue."); }
 }
 if(!g_pcsx2.empty()&&!fs::is_regular_file(g_pcsx2)) g_pcsx2.clear();
 if(g_pcsx2.empty()) { if(choose_pcsx2()) save_settings(); }
 else save_settings();
 refresh();
 if(!g_iso.empty()&&!g_pcsx2.empty()) launch_game();
 MSG msg{};
 while(GetMessageW(&msg,nullptr,0,0)>0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
 if(g_process.hProcess) { CloseHandle(g_process.hProcess); CloseHandle(g_process.hThread); }
 return static_cast<int>(msg.wParam);
}
