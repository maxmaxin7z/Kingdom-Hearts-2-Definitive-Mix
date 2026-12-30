#include "vfs.hpp"
#include "kh2_idx.hpp"
#include <algorithm>
#include <fstream>
#include <array>
#include <limits>
namespace kh2dm {
namespace {
uint32_t get32(std::istream& in){uint32_t v=0;for(int i=0;i<4;i++){int c=in.get();if(c<0)return 0;v|=uint32_t(static_cast<uint8_t>(c))<<(i*8);}return v;}
uint16_t get16(std::istream& in){int a=in.get(),b=in.get();if(a<0||b<0)return 0;return uint16_t(a)|(uint16_t(b)<<8);}
uint64_t get64(std::istream& in){uint64_t v=0;for(int i=0;i<8;i++){int c=in.get();if(c<0)return 0;v|=uint64_t(static_cast<uint8_t>(c))<<(i*8);}return v;}
bool safe_relative(const std::filesystem::path& p){if(p.empty()||p.is_absolute())return false;for(auto& part:p)if(part==".."||part==".")return false;return true;}
}
Vfs::Vfs(std::filesystem::path root):root_(std::move(root)),archive_(root_/"cache"/"kh2.otr"){load_archive();}
bool Vfs::load_archive(){
 std::ifstream in(archive_,std::ios::binary);if(!in)return false;
 std::array<char,8> magic{};in.read(magic.data(),8);if(std::string(magic.data(),7)!="KH2OTR2"||get32(in)!=2)return false;
 uint32_t n=get32(in);if(n>64)return false;std::string serial(n,'\0');in.read(serial.data(),n);
 uint32_t count=get32(in);if(count>8)return false;in.seekg(0,std::ios::end);auto end=in.tellg();if(end<0)return false;uint64_t archive_size=static_cast<uint64_t>(end);
 in.seekg(8+4+4+n+4,std::ios::beg);uint64_t img_base=0,img_size=0;
 for(uint32_t i=0;i<count;i++){uint32_t len=get32(in);if(!len||len>1024)return false;std::string name(len,'\0');in.read(name.data(),len);auto off=get64(in),size=get64(in);if(!in||off>archive_size||size>archive_size-off)return false;if(name=="KH2.IMG"){img_base=off;img_size=size;}packed_.push_back({name,off,size,true,archive_});}
 if(!img_base)return false;uint32_t entries=get32(in);if(entries>4000000)return false;
 for(uint32_t i=0;i<entries;i++){uint32_t hash=get32(in);uint16_t hash16=get16(in),flags=get16(in);uint32_t off=get32(in),uncompressed=get32(in);uint64_t stored=kh2_idx_stored_size(flags);if(!kh2_idx_entry_in_bounds(off,stored,img_size))return false;
  packed_.push_back({"hash/"+std::to_string(hash)+"-"+std::to_string(hash16),img_base+off,stored,true,archive_,hash,hash16,flags,off});(void)uncompressed;
 }
 return bool(in);
}
std::optional<VfsEntry> Vfs::resolve(const std::string& name)const{
 std::filesystem::path rel=std::filesystem::u8path(name);if(!safe_relative(rel))return {};
 for(auto folder:{"kosmetics","mods","voices_en"}){auto p=root_/folder/rel;std::error_code ec;if(std::filesystem::is_regular_file(p,ec))return VfsEntry{name,0,std::filesystem::file_size(p,ec),false,p};}
 for(const auto& e:packed_)if(e.path==name)return e;return {};
}
std::optional<std::pair<std::vector<std::uint8_t>,std::string>> Vfs::read_file(const std::string& name,std::size_t max_bytes)const{
 auto entry=resolve(name);if(!entry||entry->size>max_bytes||entry->size>static_cast<uint64_t>((std::numeric_limits<std::size_t>::max)()))return {};
 std::vector<std::uint8_t> bytes(static_cast<std::size_t>(entry->size));
 std::ifstream in(entry->source,std::ios::binary);if(!in)return {};
 if(entry->packed)in.seekg(static_cast<std::streamoff>(entry->offset),std::ios::beg);
 if(!in||(!bytes.empty()&&!in.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()))))return {};
 std::string source=entry->source.generic_string();
 for(auto folder:{"kosmetics","mods","voices_en"}){auto prefix=(root_/folder).generic_string();if(source.rfind(prefix,0)==0){source=std::string(folder)+"/"+name;break;}}
 return std::make_pair(std::move(bytes),std::move(source));
}
std::vector<std::string> Vfs::list_entries()const{std::vector<std::string> out;for(const auto& e:packed_)if(e.path.rfind("hash/",0)==0)out.push_back(e.path);for(auto folder:{"kosmetics","mods","voices_en"}){std::error_code ec;auto dir=root_/folder;if(!std::filesystem::exists(dir,ec))continue;for(std::filesystem::recursive_directory_iterator it(dir,ec),end;it!=end&&!ec;it.increment(ec))if(it->is_regular_file())out.push_back(it->path().lexically_relative(dir).generic_string());}std::sort(out.begin(),out.end());out.erase(std::unique(out.begin(),out.end()),out.end());return out;}
}