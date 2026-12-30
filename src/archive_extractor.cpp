#include "archive_extractor.hpp"
#include <array>
#include <cstdint>
#include <fstream>
#include <utility>
#include <Windows.h>
#include <sstream>
#include <cerrno>

namespace kh2dm {
namespace {
void put32(std::ostream& o,uint32_t v){for(int i=0;i<4;i++)o.put(static_cast<char>((v>>(i*8))&255));}
void put64(std::ostream& o,uint64_t v){for(int i=0;i<8;i++)o.put(static_cast<char>((v>>(i*8))&255));}
struct Record{std::string name;uint64_t offset{};uint64_t size{};};
}
bool extract_archive(IsoReader& iso,const std::filesystem::path& output,ExtractResult& result,std::string& error){
 auto serial=iso.system_serial();if(!serial){error="SYSTEM.CNF missing or unsupported serial";return false;}
 auto img=iso.find("KH2.IMG"),idx=iso.find("KH2.IDX");
 if(!img||!idx){error="KH2.IMG or KH2.IDX not found in ISO root tree";return false;}

 std::error_code ec;
 const auto parent=output.parent_path();
 if(!parent.empty()){
  if(!CreateDirectoryW(parent.c_str(),nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS){
   const DWORD code=GetLastError();ec=std::error_code(static_cast<int>(code),std::system_category());
   std::ostringstream msg;msg<<"Cannot create cache directory '"<<parent.string()<<"' (Win32 "<<code<<": "<<ec.message()<<")";error=msg.str();return false;
  }
  std::filesystem::create_directories(parent,ec);
  if(ec){std::ostringstream msg;msg<<"Cannot create cache directory '"<<parent.string()<<"' (error "<<ec.value()<<": "<<ec.message()<<")";error=msg.str();return false;}
 }
 auto temp=output;temp+=L".tmp";
 std::ofstream out(temp,std::ios::binary|std::ios::trunc);
 if(!out){DWORD code=GetLastError();ec=std::error_code(errno,std::generic_category());std::ostringstream msg;msg<<"Cannot create cache archive '"<<temp.string()<<"' (Win32 "<<code<<", system "<<ec.value()<<": "<<ec.message()<<")";error=msg.str();return false;}
 constexpr char magic[8]={'K','H','2','O','T','R','1','\0'};out.write(magic,8);put32(out,1);
 put32(out,static_cast<uint32_t>(serial->size()));out.write(serial->data(),static_cast<std::streamsize>(serial->size()));
 put32(out,2);uint64_t table_start=static_cast<uint64_t>(out.tellp());uint64_t payload_start=table_start+2*(4+7+8+8);
 uint64_t img_off=payload_start,idx_off=img_off+img->size;
 for(const auto& item:std::array<std::pair<std::string,uint64_t>,2>{{{"KH2.IMG",img_off},{"KH2.IDX",idx_off}}}){
  put32(out,static_cast<uint32_t>(item.first.size()));out.write(item.first.data(),static_cast<std::streamsize>(item.first.size()));
  put64(out,item.second);put64(out,item.first=="KH2.IMG"?img->size:idx->size);
 }
 if(!iso.copy_file(*img,out)||!iso.copy_file(*idx,out)){out.close();std::filesystem::remove(temp,ec);error="Streaming KH2 archive data failed";return false;}out.close();
 if(!out){std::filesystem::remove(temp,ec);error="Writing cache archive failed";return false;}
 std::filesystem::remove(output,ec);std::filesystem::rename(temp,output,ec);
 if(ec){error="Could not finalize cache archive";std::filesystem::remove(temp,ec);return false;}
 result.serial=*serial;result.entries=2;result.has_img=true;result.has_idx=true;return true;
}
}