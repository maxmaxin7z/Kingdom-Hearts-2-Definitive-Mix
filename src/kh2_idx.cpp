#include "kh2_idx.hpp"
#include <array>
namespace kh2dm {
namespace {uint32_t u32(const uint8_t* p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}}
bool parse_kh2_idx(IsoReader& iso,const IsoEntry& idx,uint64_t img_size,std::vector<Kh2IdxEntry>& out){
 out.clear();if(idx.size==0||idx.size%16!=0||idx.size/16>4000000)return false;
 std::array<uint8_t,16> rec{};
 for(uint32_t pos=0;pos<idx.size;pos+=16){
  if(!iso.read_entry_bytes(idx,pos,rec.data(),rec.size()))return false;
  Kh2IdxEntry e{u32(rec.data()),u32(rec.data()+4),u32(rec.data()+8),u32(rec.data()+12)};
  if(uint64_t(e.offset)>img_size||uint64_t(e.size)>img_size-uint64_t(e.offset))return false;
  out.push_back(e);
 }
 return true;
}
}