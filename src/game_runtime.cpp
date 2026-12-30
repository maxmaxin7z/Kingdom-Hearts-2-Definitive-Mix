#include "game_runtime.hpp"
#include <Windows.h>
#include <fstream>
#include <map>
#include <string>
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
std::map<std::string,std::string> read_ini(const std::filesystem::path& file) {
 std::map<std::string,std::string> values;std::ifstream in(file);std::string line;
 while(std::getline(in,line)){auto p=line.find('=');if(p!=std::string::npos)values[line.substr(0,p)]=line.substr(p+1);}
 return values;
}
bool write_ini(const std::filesystem::path& file,const std::map<std::string,std::string>& values) {
 std::error_code ec;if(!file.parent_path().empty())std::filesystem::create_directories(file.parent_path(),ec);if(ec)return false;
 std::ofstream out(file,std::ios::trunc);if(!out)return false;
 for(const auto& [key,value]:values)out<<key<<'='<<value<<'\n';
 return static_cast<bool>(out);
}
}
bool load_runtime_config(const std::filesystem::path& file,GameRuntimeConfig& c) {
 const auto values=read_ini(file);
 if(auto i=values.find("iso_path");i!=values.end())c.iso_path=std::filesystem::u8path(i->second);
 if(auto i=values.find("runtime_exe");i!=values.end())c.runtime_exe=std::filesystem::u8path(i->second);
 if(auto i=values.find("runtime_args");i!=values.end())c.runtime_args=i->second;else c.runtime_args="\"{iso}\"";
 if(auto i=values.find("skip_prologue");i!=values.end())c.skip_prologue=(i->second=="true"||i->second=="1");
 if(auto i=values.find("pine_port");i!=values.end()){try{auto port=std::stoul(i->second);if(port>0&&port<=65535)c.pine_port=static_cast<std::uint16_t>(port);}catch(...){}}
 return true;
}
bool save_runtime_config(const std::filesystem::path& file,const GameRuntimeConfig& c) {
 auto values=read_ini(file);
 values["iso_path"]=narrow(c.iso_path.wstring());
 values["runtime_exe"]=narrow(c.runtime_exe.wstring());
 values["runtime_args"]="\"{iso}\"";
 values["archive"]="cache/kh2.otr";
 values["disc_serial"]="SLUS-21005";
 values["skip_prologue"]=c.skip_prologue?"true":"false";
 values["override_priority"]="kosmetics/,mods/,voices_en/,cache/";
 values["pine_port"]=std::to_string(c.pine_port);
 return write_ini(file,values);
}
std::wstring resolved_runtime_command_line(const GameRuntimeConfig& c) {
 return quote(c.runtime_exe.wstring())+L" "+quote(c.iso_path.wstring());
}
bool launch_game_runtime(const GameRuntimeConfig& c,const std::filesystem::path&,
 const std::filesystem::path&,const std::filesystem::path&,std::string& error) {
 if(c.runtime_exe.empty()||!std::filesystem::is_regular_file(c.runtime_exe)){error="Configure a valid PS2 runtime executable first.";return false;}
 if(c.iso_path.empty()||!std::filesystem::is_regular_file(c.iso_path)){error="Configure or import a valid ISO first.";return false;}
 // PCSX2 Qt accepts the disc image as a positional argument. Do not append
 // application-specific KH2DM flags to the emulator command line.
 const std::wstring command=resolved_runtime_command_line(c);
 std::vector<wchar_t> mutable_command(command.begin(),command.end());mutable_command.push_back(L'\0');
 STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
 if(!CreateProcessW(c.runtime_exe.c_str(),mutable_command.data(),nullptr,nullptr,FALSE,0,nullptr,
  c.runtime_exe.parent_path().c_str(),&si,&pi)) {
  error="Could not start PS2 runtime. Windows error "+std::to_string(GetLastError());return false;
 }
 CloseHandle(pi.hThread);CloseHandle(pi.hProcess);error.clear();return true;
}
}
