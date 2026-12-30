#include "game_runtime.hpp"
#include <Windows.h>
#include <fstream>
#include <map>
#include <sstream>
#include <vector>
namespace kh2dm {
namespace {
std::wstring quote(const std::wstring& value) {
 std::wstring out=L"\""; unsigned slashes=0;
 for(wchar_t c:value) {
  if(c==L'\\') { ++slashes; continue; }
  if(c==L'\"') { out.append(slashes*2+1,L'\\'); out+=c; slashes=0; continue; }
  out.append(slashes,L'\\'); slashes=0; out+=c;
 }
 out.append(slashes*2,L'\\'); out+=L'\"'; return out;
}
std::wstring widen(const std::string& s) {
 if(s.empty()) return {};
 int n=MultiByteToWideChar(CP_UTF8,0,s.c_str(),-1,nullptr,0);
 std::wstring out(n,L'\0'); MultiByteToWideChar(CP_UTF8,0,s.c_str(),-1,out.data(),n); out.pop_back(); return out;
}
std::string narrow(const std::wstring& s) {
 if(s.empty()) return {};
 int n=WideCharToMultiByte(CP_UTF8,0,s.c_str(),-1,nullptr,0,nullptr,nullptr);
 std::string out(n,'\0'); WideCharToMultiByte(CP_UTF8,0,s.c_str(),-1,out.data(),n,nullptr,nullptr); out.pop_back(); return out;
}
void replace_all(std::wstring& s,const std::wstring& key,const std::wstring& value) {
 size_t p=0; while((p=s.find(key,p))!=std::wstring::npos){s.replace(p,key.size(),value);p+=value.size();}
}
}
bool load_runtime_config(const std::filesystem::path& file,GameRuntimeConfig& c) {
 std::ifstream in(file); std::string line;
 while(std::getline(in,line)) {
  auto p=line.find('='); if(p==std::string::npos) continue;
  auto k=line.substr(0,p),v=line.substr(p+1);
  if(k=="iso_path") c.iso_path=std::filesystem::u8path(v);
  else if(k=="runtime_exe") c.runtime_exe=std::filesystem::u8path(v);
  else if(k=="runtime_args") c.runtime_args=v;
  else if(k=="skip_prologue") c.skip_prologue=(v=="true"||v=="1");
 }
 return bool(in)||in.eof();
}
bool save_runtime_config(const std::filesystem::path& file,const GameRuntimeConfig& c) {
 std::error_code ec; std::filesystem::create_directories(file.parent_path(),ec);
 std::ofstream out(file,std::ios::trunc); if(!out) return false;
 out<<"iso_path="<<narrow(c.iso_path.wstring())<<"\n"
    <<"runtime_exe="<<narrow(c.runtime_exe.wstring())<<"\n"
    <<"runtime_args="<<c.runtime_args<<"\n"
    <<"archive=cache/kh2.otr\n"
    <<"disc_serial=SLUS-21005\n"
    <<"skip_prologue="<<(c.skip_prologue?"true":"false")<<"\n"
    <<"override_priority=kosmetics/,mods/,voices_en/,cache/\n";
 return bool(out);
}
bool launch_game_runtime(const GameRuntimeConfig& c,const std::filesystem::path& kosmetics,
 const std::filesystem::path& mods,const std::filesystem::path& voices,std::string& error) {
 if(c.runtime_exe.empty()||!std::filesystem::is_regular_file(c.runtime_exe)){error="Configure a valid PS2 runtime executable first.";return false;}
 if(c.iso_path.empty()||!std::filesystem::is_regular_file(c.iso_path)){error="Configure or import a valid ISO first.";return false;}
 std::wstring args=widen(c.runtime_args);
 replace_all(args,L"{iso}",quote(c.iso_path.wstring()));
 replace_all(args,L"{skip_prologue}",c.skip_prologue?L"1":L"0");
 replace_all(args,L"{kosmetics}",quote(kosmetics.wstring()));
 replace_all(args,L"{mods}",quote(mods.wstring()));
 replace_all(args,L"{voices_en}",quote(voices.wstring()));
 if(args.empty()) args=L"--iso "+quote(c.iso_path.wstring())+L" --skip-prologue "+(c.skip_prologue?L"1":L"0")
  +L" --override "+quote(kosmetics.wstring())+L" --override "+quote(mods.wstring())+L" --override "+quote(voices.wstring());
 std::wstring command=quote(c.runtime_exe.wstring())+L" "+args;
 std::vector<wchar_t> mutable_command(command.begin(),command.end()); mutable_command.push_back(L'\0');
 STARTUPINFOW si{}; si.cb=sizeof(si); PROCESS_INFORMATION pi{};
 if(!CreateProcessW(c.runtime_exe.c_str(),mutable_command.data(),nullptr,nullptr,FALSE,0,nullptr,
  c.runtime_exe.parent_path().c_str(),&si,&pi)) {
  error="Could not start PS2 runtime. Windows error "+std::to_string(GetLastError()); return false;
 }
 CloseHandle(pi.hThread); CloseHandle(pi.hProcess); return true;
}
}
