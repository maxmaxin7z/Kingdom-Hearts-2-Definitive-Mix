#include "archive_extractor.hpp"
#include <array>
#include <cstdint>
#include <fstream>
#include <vector>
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
 std::vector<uint8_t> img_data,idx_data;
 if(!iso.read_file(*img,img_data)||!iso.read_file(*idx,idx_data)){error="Could not read KH2 archive files";return false;}
 std::error_code ec;std::filesystem::create_directories(output.parent_path(),ec);
 auto temp=output;temp+=L".tmp";
 std::ofstream out(temp,std::ios::binary|std::ios::trunc);if(!out){error="Cannot create cache archive";return false;}
 constexpr char magic[8]={'K','H','2','O','T','R','1','\0'};out.write(magic,8);put32(out,1);
 put32(out,static_cast<uint32_t>(serial->size()));out.write(serial->data(),static_cast<std::streamsize>(serial->size()));
 put32(out,2);uint64_t table_start=static_cast<uint64_t>(out.tellp());uint64_t payload_start=table_start+2*(4+7+8+8);
 uint64_t img_off=payload_start,idx_off=img_off+img_data.size();
 for(const auto& item:std::array<std::pair<std::string,uint64_t>,2>{{{"KH2.IMG",img_off},{"KH2.IDX",idx_off}}}){
  put32(out,static_cast<uint32_t>(item.first.size()));out.write(item.first.data(),static_cast<std::streamsize>(item.first.size()));
  put64(out,item.second);put64(out,item.first=="KH2.IMG"?img_data.size():idx_data.size());
 }
 out.write(reinterpret_cast<const char*>(img_data.data()),static_cast<std::streamsize>(img_data.size()));
 out.write(reinterpret_cast<const char*>(idx_data.data()),static_cast<std::streamsize>(idx_data.size()));out.close();
 if(!out){std::filesystem::remove(temp,ec);error="Writing cache archive failed";return false;}
 std::filesystem::remove(output,ec);std::filesystem::rename(temp,output,ec);
 if(ec){error="Could not finalize cache archive";std::filesystem::remove(temp,ec);return false;}
 result.serial=*serial;result.entries=2;result.has_img=true;result.has_idx=true;return true;
}
}