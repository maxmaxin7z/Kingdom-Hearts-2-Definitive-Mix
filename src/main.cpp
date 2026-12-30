#include "kh2dm_core.hpp"
#include <Windows.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
namespace {
std::wstring quote(const std::wstring& value) {
 std::wstring out=L"\""; unsigned int slashes=0;
 for (wchar_t ch:value) {
  if(ch==L'\\') ++slashes;
  else if(ch==L'"') { out.append(slashes*2+1,L'\\'); out.push_back(ch); slashes=0; }
  else { out.append(slashes,L'\\'); slashes=0; out.push_back(ch); }
 }
 out.append(slashes*2,L'\\'); out.push_back(L'"'); return out;
}
std::filesystem::path find_pcsx2() {
 wchar_t value[32768]{};
 DWORD n=GetEnvironmentVariableW(L"PCSX2_PATH",value,32768);
 if(n>0 && n<32768 && std::filesystem::is_regular_file(value)) return value;
 wchar_t found[32768]{};
 if(SearchPathW(nullptr,L"pcsx2-qt.exe",nullptr,32768,found,nullptr)>0) return found;
 return {};
}
struct WindowSearch { DWORD pid; HWND hwnd; };
HWND find_window(DWORD pid) {
 WindowSearch s{pid,nullptr};
 EnumWindows([](HWND w, LPARAM p)->BOOL {
  auto* s=reinterpret_cast<WindowSearch*>(p); DWORD owner=0; GetWindowThreadProcessId(w,&owner);
  if(owner==s->pid && IsWindowVisible(w) && GetWindow(w,GW_OWNER)==nullptr) { s->hwnd=w; return FALSE; }
  return TRUE;
 },reinterpret_cast<LPARAM>(&s));
 return s.hwnd;
}
void fullscreen(HWND w,bool& active,WINDOWPLACEMENT& place,LONG_PTR& style) {
 if(!w || !IsWindow(w)) return;
 if(!active) {
  place.length=sizeof(place); GetWindowPlacement(w,&place); style=GetWindowLongPtrW(w,GWL_STYLE);
  MONITORINFO m{sizeof(m)}; GetMonitorInfoW(MonitorFromWindow(w,MONITOR_DEFAULTTONEAREST),&m);
  SetWindowLongPtrW(w,GWL_STYLE,style & ~static_cast<LONG_PTR>(WS_OVERLAPPEDWINDOW));
  SetWindowPos(w,HWND_TOP,m.rcMonitor.left,m.rcMonitor.top,m.rcMonitor.right-m.rcMonitor.left,m.rcMonitor.bottom-m.rcMonitor.top,SWP_NOOWNERZORDER|SWP_FRAMECHANGED);
 } else {
  SetWindowLongPtrW(w,GWL_STYLE,style); SetWindowPlacement(w,&place);
  SetWindowPos(w,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOOWNERZORDER|SWP_FRAMECHANGED);
 }
 active=!active;
}
int fail(const std::filesystem::path& root,const std::string& message) {
 std::error_code ec; auto dir=root/"logs"; std::filesystem::create_directories(dir,ec);
 std::ofstream log(dir/kh2dm::error_log_filename(std::chrono::system_clock::now()));
 if(log) log<<message<<'\n';
 std::cerr<<"kh2dm: "<<message<<'\n'; return 1;
}
}
int wmain(int argc,wchar_t* argv[]) {
 if(argc<2) { std::wcerr<<L"Usage: kh2dm.exe <game.iso>\nSet PCSX2_PATH or add pcsx2-qt.exe to PATH.\n"; return 2; }
 auto iso=std::filesystem::absolute(argv[1]);
 if(!std::filesystem::is_regular_file(iso)) return fail(std::filesystem::current_path(),"The supplied ISO path does not exist.");
 auto emulator=find_pcsx2();
 if(emulator.empty()) return fail(std::filesystem::current_path(),"pcsx2-qt.exe not found. Set PCSX2_PATH or add it to PATH.");
 std::wstring command=quote(emulator.wstring())+L" "+quote(iso.wstring());
 STARTUPINFOW si{}; si.cb=sizeof(si); PROCESS_INFORMATION pi{};
 if(!CreateProcessW(emulator.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_UNICODE_ENVIRONMENT,nullptr,nullptr,&si,&pi))
  return fail(std::filesystem::current_path(),"Could not launch pcsx2-qt.exe. Windows error "+std::to_string(GetLastError())+".");
 CloseHandle(pi.hThread);
 std::wcout<<L"PCSX2 launched with "<<iso.wstring()<<L"\nEsc toggles menu state; F11 toggles PCSX2 fullscreen.\n";
 bool menu=false,full=false,escWas=false,f11Was=false; WINDOWPLACEMENT place{}; LONG_PTR style=0; HWND window=nullptr;
 while(WaitForSingleObject(pi.hProcess,50)==WAIT_TIMEOUT) {
  bool esc=(GetAsyncKeyState(VK_ESCAPE)&0x8000)!=0, f11=(GetAsyncKeyState(VK_F11)&0x8000)!=0;
  if(esc&&!escWas) { menu=!menu; std::wcout<<(menu?L"Menu state: open\n":L"Menu state: closed\n"); }
  if(f11&&!f11Was) { if(!window) window=find_window(pi.dwProcessId); fullscreen(window,full,place,style); }
  escWas=esc; f11Was=f11;
 }
 DWORD code=0; GetExitCodeProcess(pi.hProcess,&code); CloseHandle(pi.hProcess); return static_cast<int>(code);
}
