#include "iso_reader.hpp"
#include "archive_extractor.hpp"
#include "vfs.hpp"
#include "kh2dm_core.hpp"
#include <Windows.h>
#include <commdlg.h>
#include <filesystem>
#include <fstream>
#include <memory>
#include <chrono>
#include <string>
#include <sstream>
#include <system_error>
#include <cstdlib>
#pragma comment(lib,"Comdlg32.lib")
namespace fs=std::filesystem;
namespace {
HWND window{},status{},menuPanel{},rebuildButton{},closeButton{};
fs::path root,config,cache,isoPath;
std::string serial;
bool menuOpen=true,fullscreen=false;
LONG_PTR oldStyle{};WINDOWPLACEMENT oldPlacement{sizeof(WINDOWPLACEMENT)};
std::unique_ptr<kh2dm::Vfs> vfs;
std::wstring widen(const std::string& s){if(s.empty())return {};int n=MultiByteToWideChar(CP_UTF8,0,s.c_str(),-1,nullptr,0);std::wstring o(n,L'\0');MultiByteToWideChar(CP_UTF8,0,s.c_str(),-1,o.data(),n);o.pop_back();return o;}
std::string narrow(const std::wstring& s){if(s.empty())return {};int n=WideCharToMultiByte(CP_UTF8,0,s.c_str(),-1,nullptr,0,nullptr,nullptr);std::string o(n,'\0');WideCharToMultiByte(CP_UTF8,0,s.c_str(),-1,o.data(),n,nullptr,nullptr);o.pop_back();return o;}
void log_error(const std::string& text){std::error_code ec;fs::create_directories(root/"logs",ec);std::ofstream out(root/"logs"/kh2dm::error_log_filename(std::chrono::system_clock::now()),std::ios::app);out<<text<<"\n";if(ec)out<<"Log directory error "<<ec.value()<<": "<<ec.message()<<"\n";if(!out)OutputDebugStringA("KH2DM: unable to write error log.\n");}
void save_settings(){std::error_code ec;fs::create_directories(config,ec);std::ofstream out(config/"kh2dm.ini",std::ios::trunc);out<<"iso_path="<<narrow(isoPath.wstring())<<"\ndisc_serial="<<serial<<"\narchive=cache/kh2.otr\n";}
fs::path pick_iso(){wchar_t file[32768]{};OPENFILENAMEW ofn{};ofn.lStructSize=sizeof(ofn);ofn.hwndOwner=window;ofn.lpstrFilter=L"PlayStation 2 ISO (*.iso;*.bin)\0*.iso;*.bin\0All files\0*.*\0\0";ofn.lpstrFile=file;ofn.nMaxFile=32768;ofn.lpstrTitle=L"Select your legally obtained Kingdom Hearts II ISO";ofn.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;return GetOpenFileNameW(&ofn)?fs::path(file):fs::path{};}
bool import_iso(){auto chosen=pick_iso();if(chosen.empty())return false;kh2dm::IsoReader reader;if(!reader.open(chosen)){MessageBoxW(window,L"This is not a readable ISO9660 image.",L"ISO error",MB_ICONERROR);return false;}auto id=reader.system_serial();if(!id){MessageBoxW(window,L"SYSTEM.CNF does not contain a supported Kingdom Hearts II serial.",L"Unsupported disc",MB_ICONERROR);return false;}kh2dm::ExtractResult result;std::string error;if(!kh2dm::extract_archive(reader,cache,result,error)){log_error(error);MessageBoxW(window,widen(error).c_str(),L"Extraction failed",MB_ICONERROR);return false;}isoPath=fs::absolute(chosen);serial=*id;save_settings();vfs=std::make_unique<kh2dm::Vfs>(root);return true;}
void refresh(){std::wstring text=L"Native KH2 asset runtime\nDisc serial: "+widen(serial.empty()?"not imported":serial)+L"\nArchive: "+(fs::is_regular_file(cache)?L"cache\\kh2.otr ready":L"not extracted")+L"\nVFS: kosmetics > mods > voices_en > cache\nMounted entries: "+std::to_wstring(vfs?vfs->list_entries().size():0)+L"\nError logs: logs\\kh2dm_error_log_MM.DD.YY_HH.MM.SS.log";SetWindowTextW(status,text.c_str());}
void show_menu(bool show){menuOpen=show;ShowWindow(menuPanel,show?SW_SHOW:SW_HIDE);ShowWindow(rebuildButton,show?SW_SHOW:SW_HIDE);ShowWindow(closeButton,show?SW_SHOW:SW_HIDE);InvalidateRect(window,nullptr,TRUE);}
void toggle_fullscreen(){if(!fullscreen){oldPlacement.length=sizeof(oldPlacement);GetWindowPlacement(window,&oldPlacement);oldStyle=GetWindowLongPtrW(window,GWL_STYLE);MONITORINFO m{sizeof(m)};GetMonitorInfoW(MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST),&m);SetWindowLongPtrW(window,GWL_STYLE,oldStyle&~static_cast<LONG_PTR>(WS_OVERLAPPEDWINDOW));SetWindowPos(window,HWND_TOP,m.rcMonitor.left,m.rcMonitor.top,m.rcMonitor.right-m.rcMonitor.left,m.rcMonitor.bottom-m.rcMonitor.top,SWP_FRAMECHANGED);}else{SetWindowLongPtrW(window,GWL_STYLE,oldStyle);SetWindowPlacement(window,&oldPlacement);SetWindowPos(window,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_FRAMECHANGED);}fullscreen=!fullscreen;}
LRESULT CALLBACK proc(HWND w,UINT m,WPARAM wp,LPARAM lp){switch(m){
case WM_CREATE:
 status=CreateWindowW(L"STATIC",L"",WS_CHILD|WS_VISIBLE,32,40,680,190,w,nullptr,nullptr,nullptr);
 menuPanel=CreateWindowW(L"STATIC",L"KH2DM MENU",WS_CHILD|WS_VISIBLE|SS_CENTER,32,245,680,40,w,nullptr,nullptr,nullptr);
 rebuildButton=CreateWindowW(L"BUTTON",L"Import / Rebuild ISO Cache",WS_CHILD|WS_VISIBLE|WS_TABSTOP,40,295,250,38,w,reinterpret_cast<HMENU>(101),nullptr,nullptr);
 closeButton=CreateWindowW(L"BUTTON",L"Close Menu",WS_CHILD|WS_VISIBLE|WS_TABSTOP,310,295,160,38,w,reinterpret_cast<HMENU>(102),nullptr,nullptr);
 RegisterHotKey(w,1,MOD_NOREPEAT,VK_ESCAPE);RegisterHotKey(w,2,MOD_NOREPEAT,VK_F11);return 0;
case WM_COMMAND:if(LOWORD(wp)==101){if(import_iso())refresh();}else if(LOWORD(wp)==102)show_menu(false);return 0;
case WM_HOTKEY:if(wp==1)show_menu(!menuOpen);else if(wp==2)toggle_fullscreen();return 0;
case WM_KEYDOWN:if(wp==VK_ESCAPE)show_menu(!menuOpen);else if(wp==VK_F11)toggle_fullscreen();return 0;
case WM_CLOSE:DestroyWindow(w);return 0;
case WM_DESTROY:UnregisterHotKey(w,1);UnregisterHotKey(w,2);PostQuitMessage(0);return 0;
}return DefWindowProcW(w,m,wp,lp);}
}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,PWSTR,int show){
 wchar_t module[32768]{};GetModuleFileNameW(nullptr,module,32768);fs::path portable=fs::path(module).parent_path();
 auto writable=[](const fs::path& dir){std::error_code ec;fs::create_directories(dir,ec);if(ec)return false;fs::path probe=dir/L".kh2dm_write_test.tmp";HANDLE h=CreateFileW(probe.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_TEMPORARY,nullptr);if(h==INVALID_HANDLE_VALUE)return false;CloseHandle(h);DeleteFileW(probe.c_str());return true;};
 if(writable(portable))root=portable;else{wchar_t* local=nullptr;size_t len=0;if(_wdupenv_s(&local,&len,L"LOCALAPPDATA")!=0||!local||!*local){if(local)free(local);MessageBoxW(nullptr,L"Cannot find a writable application data directory.",L"KH2DM startup error",MB_ICONERROR);return 1;}root=fs::path(local)/L"kh2dm";free(local);if(!writable(root)){MessageBoxW(nullptr,L"Cannot create a writable KH2DM data directory under LocalAppData.",L"KH2DM startup error",MB_ICONERROR);return 1;}}
 config=root/"config";cache=root/"cache"/"kh2.otr";
 std::ifstream in(config/"kh2dm.ini");std::string line;while(std::getline(in,line)){auto p=line.find('=');if(p==std::string::npos)continue;if(line.substr(0,p)=="iso_path")isoPath=widen(line.substr(p+1));if(line.substr(0,p)=="disc_serial")serial=line.substr(p+1);}
 WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=h;wc.lpszClassName=L"KH2DMNativeWindow";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_WINDOW+1);RegisterClassW(&wc);
 window=CreateWindowW(wc.lpszClassName,L"Kingdom Hearts II Definitive Mix",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,760,430,nullptr,nullptr,h,nullptr);if(!window)return 1;
 ShowWindow(window,show);UpdateWindow(window);
 if(!fs::is_regular_file(cache)){show_menu(true);if(!import_iso())MessageBoxW(window,L"Choose Import / Rebuild ISO Cache from the menu when ready.",L"Setup required",MB_ICONINFORMATION);}
 else{vfs=std::make_unique<kh2dm::Vfs>(root);if(vfs->packed_entries().empty()){log_error("Existing KH2 cache archive is invalid.");show_menu(true);}}
 refresh();MSG msg{};while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}return static_cast<int>(msg.wParam);
}