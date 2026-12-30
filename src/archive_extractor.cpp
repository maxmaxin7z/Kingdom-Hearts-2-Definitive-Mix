#include "archive_extractor.hpp"
#include "kh2_idx.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <utility>
#include <Windows.h>
#include <sstream>
#include <cerrno>
namespace kh2dm {
namespace {void put32(std::ostream& o,uint32_t v){for(int i=0;i<4;i++)o.put(static_cast<char>((v>>(i*8))&255));}void put64(std::ostream& o,uint64_t v){for(int i=0;i<8;i++)o.put(static_cast<char>((v>>(i*8))&255));}}
bool extract_archive(IsoReader& iso,const std::filesystem::path& output,ExtractResult& result,std::string& error){
 auto serial=iso.system_serial();if(!serial){error="SYSTEM.CNF missing or unsupported serial";return false;}
 auto img=iso.find("KH2.IMG");if(!img){error="Missing KH2.IMG in ISO9660 directory tree (case-insensitive lookup with ;1 suffix removal). "+iso.last_error();return false;}
 auto idx=iso.find("KH2.IDX");if(!idx){error="Missing KH2.IDX in ISO9660 directory tree (case-insensitive lookup with ;1 suffix removal). "+iso.last_error();return false;}
 std::vector<Kh2IdxEntry> entries;if(!parse_kh2_idx(iso,*idx,img->size,entries,error))return false;
 std::error_code ec;const auto parent=output.parent_path();if(!parent.empty()){std::filesystem::create_directories(parent,ec);if(ec){error="Cannot create cache directory '"+parent.string()+"' ("+std::to_string(ec.value())+": "+ec.message()+")";return false;}}
 auto temp=output;temp+=L".tmp";std::ofstream out(temp,std::ios::binary|std::ios::trunc);
 if(!out){DWORD code=GetLastError();ec=std::error_code(errno,std::generic_category());error="Cannot create cache archive '"+temp.string()+"' (Win32 "+std::to_string(code)+", "+std::to_string(ec.value())+": "+ec.message()+")";return false;}
 constexpr char magic[8]={'K','H','2','O','T','R','2','\\0'};out.write(magic,8);put32(out,2);put32(out,static_cast<uint32_t>(serial->size()));out.write(serial->data(),static_cast<std::streamsize>(serial->size()));
 put32(out,2);uint64_t metadata_size=4+7+8+8+4+7+8+8+4+uint64_t(entries.size())*16;uint64_t payload_start=static_cast<uint64_t>(out.tellp())+metadata_size;uint64_t img_off=payload_start,idx_off=img_off+img->size;
 auto record=[&](const char* name,uint64_t off,uint64_t size){std::string n(name);put32(out,static_cast<uint32_t>(n.size()));out.write(n.data(),static_cast<std::streamsize>(n.size()));put64(out,off);put64(out,size);};
 record("KH2.IMG",img_off,img->size);record("KH2.IDX",idx_off,idx->size);put32(out,static_cast<uint32_t>(entries.size()));
 for(const auto& e:entries){put32(out,e.hash32);out.put(static_cast<char>(e.hash16&255));out.put(static_cast<char>(e.hash16>>8));out.put(static_cast<char>(e.flags&255));out.put(static_cast<char>(e.flags>>8));put32(out,e.offset);put32(out,e.uncompressed_size);}
 constexpr size_t chunk=1024*1024;std::vector<char> buffer(chunk);
 auto stream_entry=[&](const IsoEntry& entry,const char* label){uint64_t remaining=entry.size,offset=uint64_t(entry.extent)*2048;while(remaining){size_t take=static_cast<size_t>(std::min<uint64_t>(remaining,chunk));if(!iso.read_entry_bytes(entry,offset-uint64_t(entry.extent)*2048,buffer.data(),take)){error=std::string("ISO seek/read failed while streaming ")+label+": "+iso.last_error();return false;}out.write(buffer.data(),static_cast<std::streamsize>(take));if(!out){DWORD code=GetLastError();std::error_code write_ec(errno,std::generic_category());error=std::string("Disk/write error while streaming ")+label+" (Win32 "+std::to_string(code)+", "+std::to_string(write_ec.value())+": "+write_ec.message()+")";return false;}offset+=take;remaining-=take;}return true;};
 if(!stream_entry(*img,"KH2.IMG")||!stream_entry(*idx,"KH2.IDX")){out.close();std::filesystem::remove(temp,ec);return false;}
 out.flush();if(!out){DWORD code=GetLastError();std::error_code write_ec(errno,std::generic_category());out.close();std::filesystem::remove(temp,ec);error="Cache flush failed (Win32 "+std::to_string(code)+", "+std::to_string(write_ec.value())+": "+write_ec.message()+")";return false;}
 out.close();if(!out){std::filesystem::remove(temp,ec);error="Cache close failed";return false;}
 std::filesystem::remove(output,ec);ec.clear();std::filesystem::rename(temp,output,ec);if(ec){error="Could not finalize cache archive ("+std::to_string(ec.value())+": "+ec.message()+")";std::filesystem::remove(temp,ec);return false;}
 result.serial=*serial;result.entries=entries.size();result.has_img=true;result.has_idx=true;return true;
}
}