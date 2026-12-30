#include "kh2_idx.hpp"
#include <array>
namespace kh2dm {
namespace {
uint16_t u16(const uint8_t* p){return uint16_t(p[0])|(uint16_t(p[1])<<8);}
uint32_t u32(const uint8_t* p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
}
bool parse_kh2_idx(IsoReader& iso,const IsoEntry& idx,uint64_t img_size,std::vector<Kh2IdxEntry>& out){
 out.clear();if(idx.size<4)return false;
 std::array<uint8_t,16> rec{};uint8_t header[4]{};
 if(!iso.read_entry_bytes(idx,0,header,sizeof(header)))return false;
 uint32_t count=u32(header);if(count>4000000||uint64_t(count)*16+4!=idx.size)return false;
 for(uint32_t i=0;i<count;i++){
  uint32_t pos=4+i*16;if(!iso.read_entry_bytes(idx,pos,rec.data(),rec.size()))return false;
  Kh2IdxEntry e{u32(rec.data()),u16(rec.data()+4),u16(rec.data()+6),u32(rec.data()+8),u32(rec.data()+12)};
  uint64_t stored=kh2_idx_stored_size(e.flags);
  if(e.offset>INT32_MAX||e.uncompressed_size>INT32_MAX||!kh2_idx_entry_in_bounds(e.offset,stored,img_size))return false;
  if(kh2_idx_is_streamed(e.flags)&&kh2_idx_is_compressed(e.flags))return false;
  out.push_back(e);
 }
 return true;
}
}