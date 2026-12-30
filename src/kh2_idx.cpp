#include "kh2_idx.hpp"
#include <array>
namespace kh2dm {
namespace { uint32_t u32(const uint8_t* p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);} }
bool parse_kh2_idx(std::istream& in,uint64_t img_size,std::vector<Kh2IdxEntry>& out){
 out.clear();in.clear();in.seekg(0,std::ios::end);auto end=in.tellg();if(end<0)return false;uint64_t bytes=static_cast<uint64_t>(end);
 if(bytes==0||bytes%16!=0||bytes/16>4000000)return false;
 in.seekg(0,std::ios::beg);std::array<uint8_t,16> rec{};
 while(in.read(reinterpret_cast<char*>(rec.data()),rec.size())){
  Kh2IdxEntry e{u32(rec.data()),u32(rec.data()+4),u32(rec.data()+8),u32(rec.data()+12)};
  // IDX offsets and sizes address the IMG byte stream; reject overflow and out-of-range records.
  if(uint64_t(e.offset)>img_size||uint64_t(e.size)>img_size-uint64_t(e.offset))return false;
  out.push_back(e);
 }
 return in.eof()&&out.size()==bytes/16;
}
}