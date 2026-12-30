#pragma once
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ostream>
#include <optional>
#include <string>
#include <vector>
namespace kh2dm {
struct IsoEntry { std::string name; uint32_t extent{}; uint32_t size{}; uint8_t flags{}; };
class IsoReader {
 std::filesystem::path path_; std::ifstream file_; uint64_t image_size_{}; std::string last_error_;
 bool read_at(uint64_t offset,void* data,size_t size);
 bool read_dir(uint32_t extent,uint32_t size,std::vector<IsoEntry>& out,unsigned depth);
public:
 bool open(const std::filesystem::path& path);
 bool valid() const noexcept { return file_.is_open(); }
 const std::string& last_error() const noexcept { return last_error_; }
 uint64_t image_size() const noexcept { return image_size_; }
 std::optional<IsoEntry> find(std::string name);
 std::optional<std::string> system_serial();
 bool read_file(const IsoEntry& entry,std::vector<uint8_t>& out);
 bool copy_file(const IsoEntry& entry,std::ostream& out);
 bool read_entry_bytes(const IsoEntry& entry,uint64_t relative_offset,void* data,size_t size);
 bool read_range(uint32_t extent,uint32_t size,std::vector<uint8_t>& out);
 const std::filesystem::path& path() const noexcept { return path_; }
};
}