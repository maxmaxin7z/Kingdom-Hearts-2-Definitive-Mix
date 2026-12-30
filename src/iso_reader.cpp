#include "iso_reader.hpp"
#include "kh2dm_core.hpp"
#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <limits>
#include <sstream>
namespace kh2dm {
namespace {
constexpr uint64_t sector=2048;
uint32_t le32(const uint8_t* p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
std::string clean_name(std::string s){auto semi=s.find(';');if(semi!=std::string::npos)s.resize(semi);if(s.size()>1&&s.back()=='.')s.pop_back();for(char& c:s)c=static_cast<char>(std::toupper(static_cast<unsigned char>(c)));return s;}
std::optional<std::string> serial_from_config(const std::string& text){
 auto pos=text.find("BOOT2"); if(pos==std::string::npos)pos=text.find("BOOT"); if(pos==std::string::npos)return {};
 auto slash=text.find('\\',pos);if(slash==std::string::npos)return {};
 auto end=text.find(';',slash);if(end==std::string::npos)end=text.find_first_of("\r\n \t",slash);if(end==std::string::npos)end=text.size();
 auto id=text.substr(slash+1,end-slash-1);auto underscore=id.find('_');if(underscore==std::string::npos)return {};auto dot=id.find('.',underscore);if(dot==std::string::npos)return {};
 std::string serial=id.substr(0,underscore)+"-"+id.substr(underscore+1,dot-underscore-1)+id.substr(dot+1,2);
 return is_allowed_serial(serial)?std::optional<std::string>(serial):std::nullopt;
}
}
bool IsoReader::read_at(uint64_t offset,void* data,size_t size){
 if(!file_.is_open()){last_error_="ISO file is not open";return false;}
 if(offset>image_size_||uint64_t(size)>image_size_-offset){std::ostringstream s;s<<"ISO range out of bounds: offset="<<offset<<" bytes size="<<size<<" bytes file_size="<<image_size_<<" bytes";last_error_=s.str();return false;}
 if(offset>uint64_t((std::numeric_limits<std::streamoff>::max)())){last_error_="ISO seek offset exceeds 64-bit streamoff";return false;}
 file_.clear();file_.seekg(static_cast<std::streamoff>(offset),std::ios::beg);
 if(!file_){std::ostringstream s;s<<"ISO seek failed at byte offset "<<offset;last_error_=s.str();return false;}
 file_.read(static_cast<char*>(data),static_cast<std::streamsize>(size));
 if(file_.gcount()!=static_cast<std::streamsize>(size)){std::ostringstream s;s<<"ISO short read at byte offset "<<offset<<": requested "<<size<<" bytes, received "<<file_.gcount()<<" bytes";last_error_=s.str();return false;}
 return true;
}
bool IsoReader::open(const std::filesystem::path& path){
 path_=path;file_.open(path,std::ios::binary);if(!file_){last_error_="Could not open ISO file";return false;}
 file_.seekg(0,std::ios::end);std::streamoff n=file_.tellg();if(!file_||n<static_cast<std::streamoff>(sector*17)){last_error_="ISO is too small or file-size seek failed";return false;}
 image_size_=static_cast<uint64_t>(n);
 std::array<uint8_t,sector> pvd{};if(!read_at(sector*16,pvd.data(),pvd.size()))return false;
 if(pvd[0]!=1||std::memcmp(pvd.data()+1,"CD001",5)!=0||pvd[6]!=1){last_error_="ISO9660 primary volume descriptor is invalid";return false;}return true;
}
bool IsoReader::read_dir(uint32_t extent,uint32_t size,std::vector<IsoEntry>& out,unsigned depth){
 if(depth>8)return true;std::vector<uint8_t> bytes;if(!read_range(extent,size,bytes))return false;size_t p=0;
 while(p<bytes.size()){uint8_t len=bytes[p];if(!len){p=((p/sector)+1)*sector;continue;}if(len<34||p+len>bytes.size())return false;
 const uint8_t* r=bytes.data()+p;uint8_t name_len=r[32];if(33u+name_len>len)return false;
 if(!(name_len==1&&(r[33]==0||r[33]==1))){IsoEntry e;e.extent=le32(r+2);e.size=le32(r+10);e.flags=r[25];e.name=clean_name(std::string(reinterpret_cast<const char*>(r+33),name_len));out.push_back(e);if((e.flags&2)&&e.name!="."&&e.name!=".."&&!read_dir(e.extent,e.size,out,depth+1))return false;}p+=len;}
 return true;
}
std::optional<IsoEntry> IsoReader::find(std::string name){
 std::array<uint8_t,sector> pvd{};if(!read_at(sector*16,pvd.data(),pvd.size()))return {};const uint8_t* r=pvd.data()+156;if(r[0]<34)return {};
 uint32_t extent=le32(r+2),size=le32(r+10);std::vector<IsoEntry> entries;if(!read_dir(extent,size,entries,0))return {};
 name=clean_name(std::move(name));for(auto& e:entries)if(e.name==name)return e;return {};
}
std::optional<std::string> IsoReader::system_serial(){auto entry=find("SYSTEM.CNF");if(!entry)return {};std::vector<uint8_t> data;if(!read_file(*entry,data))return {};return serial_from_config(std::string(data.begin(),data.end()));}
bool IsoReader::read_range(uint32_t extent,uint32_t size,std::vector<uint8_t>& out){uint64_t offset=uint64_t(extent)*sector;if(offset>image_size_||uint64_t(size)>image_size_-offset){std::ostringstream s;s<<"ISO file extent out of bounds: LBA="<<extent<<" size="<<size<<" bytes image_size="<<image_size_<<" bytes";last_error_=s.str();return false;}out.resize(size);return read_at(offset,out.data(),out.size());}
bool IsoReader::read_file(const IsoEntry& entry,std::vector<uint8_t>& out){return read_range(entry.extent,entry.size,out);}
bool IsoReader::read_entry_bytes(const IsoEntry& entry,uint64_t relative_offset,void* data,size_t size){if(relative_offset>entry.size||uint64_t(size)>uint64_t(entry.size)-relative_offset){std::ostringstream s;s<<"IDX read outside file: relative_offset="<<relative_offset<<" bytes size="<<size<<" bytes file_size="<<entry.size<<" bytes";last_error_=s.str();return false;}return read_at(uint64_t(entry.extent)*sector+relative_offset,data,size);}
bool IsoReader::copy_file(const IsoEntry& entry,std::ostream& out){
 constexpr size_t chunk=1024*1024;std::vector<char> buffer(chunk);uint64_t remaining=entry.size,offset=uint64_t(entry.extent)*sector;
 while(remaining){size_t take=static_cast<size_t>(std::min<uint64_t>(remaining,chunk));if(!read_at(offset,buffer.data(),take))return false;out.write(buffer.data(),static_cast<std::streamsize>(take));if(!out){last_error_="Cache stream write failed while copying ISO data";return false;}offset+=take;remaining-=take;}return true;
}
}