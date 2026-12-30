#include "kh2_idx.hpp"
#include <array>
#include <sstream>
namespace kh2dm {
namespace {uint16_t u16(const uint8_t* p){return uint16_t(p[0])|(uint16_t(p[1])<<8);}uint32_t u32(const uint8_t* p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}}
bool parse_kh2_idx(IsoReader& iso,const IsoEntry& idx,uint64_t img_size,std::vector<Kh2IdxEntry>& out,std::string& error){
 out.clear();if(idx.size<4){std::ostringstream s;s<<"KH2.IDX short header: file_size="<<idx.size<<" bytes, required_at_least=4 bytes";error=s.str();return false;}
 std::array<uint8_t,16> rec{};uint8_t header[4]{};if(!iso.read_entry_bytes(idx,0,header,sizeof(header))){error="KH2.IDX header short read: "+iso.last_error();return false;}
 uint32_t count=u32(header);uint64_t available=(uint64_t(idx.size)-4)/16;
 if(count==0||uint64_t(count)>available||count>4000000){std::ostringstream s;s<<"Invalid KH2.IDX entry count: count="<<count<<" entries (header bytes="<<unsigned(header[0])<<","<<unsigned(header[1])<<","<<unsigned(header[2])<<","<<unsigned(header[3])<<"), available_entries="<<available<<", IDX_size="<<idx.size<<" bytes";error=s.str();return false;}
 for(uint32_t i=0;i<count;i++){uint64_t pos=4+uint64_t(i)*16;if(!iso.read_entry_bytes(idx,pos,rec.data(),rec.size())){error="KH2.IDX entry short read at byte "+std::to_string(pos)+": "+iso.last_error();return false;}
  Kh2IdxEntry e{u32(rec.data()),u16(rec.data()+4),u16(rec.data()+6),u32(rec.data()+8),u32(rec.data()+12)};
  uint64_t stored=kh2_idx_stored_size(e.flags);
  if(!kh2_idx_entry_in_bounds(e.offset,stored,img_size)){std::ostringstream s;s<<"KH2.IDX entry "<<i<<" offset exceeds KH2.IMG: offset="<<e.offset<<" bytes stored_size="<<stored<<" bytes IMG_size="<<img_size<<" bytes";error=s.str();return false;}
  out.push_back(e);
 }
 return true;
}
}