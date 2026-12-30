#include "archive_extractor.hpp"
#include "kh2_idx.hpp"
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
}
bool extract_archive(IsoReader& iso,const std::filesystem::path& output,ExtractResult& result,std::string& error){
 auto serial=iso.system_serial();if(!serial){error="SYSTEM.CNF missing or unsupported serial";return false;}
 auto img=iso.find("KH2.IMG"),idx=iso.find("KH2.IDX");
 if(!img||!idx){error="KH2.IMG or KH2.IDX not found in ISO directory tree";return false;}
 std::vector<uint8_t> idx_bytes;if(!iso.read_file(*idx,idx_bytes)){error="Cannot read KH2.IDX";return false;}
 std::string idx_string(reinterpret_cast<const char*>(idx_bytes.data()),idx_bytes.size());
 std::istringstream idx_stream(idx_string,std::ios::binary);
 std::vector<Kh2IdxEntry> entries;
 if(!parse_kh2_idx(idx_stream,img->size,entries)){error="KH2.IDX has an invalid or unsupported 16-byte entry table";return false;}
 std::error_code ec;const auto parent=output.parent_path();
 if(!parent.empty()){
  std::filesystem::create_directories(parent,ec);
  if(ec){std::ostringstream msg;msg<<"Cannot create cache directory '"<<parent.string()<<"' ("<<ec.value()<<": "<<ec.message()<<")";error=msg.str();return false;}
  if(!CreateDirectoryW(parent.c_str(),nullptr)){DWORD code=GetLastError();if(code!=ERROR_ALREADY_EXISTS){ec=std::error_code(static_cast<int>(code),std::system_category());std::ostringstream msg;msg<<"CreateDirectoryW failed ("<<code<<": "<<ec.message()<<")";error=msg.str();return false;}}
 }
 auto temp=output;temp+=L".tmp";std::ofstream out(temp,std::ios::binary|std::ios::trunc);
 if(!out){DWORD code=GetLastError();ec=std::error_code(errno,std::generic_category());std::ostringstream msg;msg<<"Cannot create cache archive '"<<temp.string()<<"' (Win32 "<<code<<", "<<ec.value()<<": "<<ec.message()<<")";error=msg.str();return false;}
 constexpr char magic[8]={'K','H','2','O','T','R','2','\0'};out.write(magic,8);put32(out,2);
 put32(out,static_cast<uint32_t>(serial->size()));out.write(serial->data(),static_cast<std::streamsize>(serial->size()));
 put32(out,2);uint64_t metadata_size=4+4+7+8+8+4+7+8+8+4+uint64_t(entries.size())*16;
 uint64_t payload_start=static_cast<uint64_t>(out.tellp())+metadata_size;
 uint64_t img_off=payload_start,idx_off=img_off+img->size;
 auto record=[&](const char* name,uint64_t off,uint64_t size){std::string n(name);put32(out,static_cast<uint32_t>(n.size()));out.write(n.data(),static_cast<std::streamsize>(n.size()));put64(out,off);put64(out,size);};
 record("KH2.IMG",img_off,img->size);record("KH2.IDX",idx_off,idx->size);
 put32(out,static_cast<uint32_t>(entries.size()));
 for(const auto& e:entries){put32(out,e.hash);put32(out,e.offset);put32(out,e.size);put32(out,e.flags);}
 if(!iso.copy_file(*img,out)||!iso.copy_file(*idx,out)){out.close();std::filesystem::remove(temp,ec);error="Streaming KH2 IMG/IDX into cache failed";return false;}
 out.close();if(!out){std::filesystem::remove(temp,ec);error="Writing cache archive failed";return false;}
 std::filesystem::remove(output,ec);ec.clear();std::filesystem::rename(temp,output,ec);
 if(ec){std::ostringstream msg;msg<<"Could not finalize cache archive ("<<ec.value()<<": "<<ec.message()<<")";error=msg.str();std::filesystem::remove(temp,ec);return false;}
 result.serial=*serial;result.entries=entries.size();result.has_img=true;result.has_idx=true;return true;
}
}