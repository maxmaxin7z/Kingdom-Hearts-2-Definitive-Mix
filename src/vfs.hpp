#pragma once
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>
namespace kh2dm {
struct VfsEntry {
 std::string path;
 uint64_t offset{};
 uint64_t size{};
 bool packed{};
 std::filesystem::path source;
 uint32_t hash32{};
 uint16_t hash16{};
 uint16_t flags{};
 uint32_t source_offset{};
};
class Vfs {
 std::filesystem::path root_,archive_;
 std::vector<VfsEntry> packed_;
 bool load_archive();
public:
 explicit Vfs(std::filesystem::path root);
 std::optional<VfsEntry> resolve(const std::string& virtual_path) const;
 std::optional<std::pair<std::vector<std::uint8_t>,std::string>> read_file(const std::string& virtual_path,std::size_t max_bytes=64u*1024u*1024u) const;
 std::vector<std::string> list_entries() const;
 const std::vector<VfsEntry>& packed_entries() const noexcept{return packed_;}
};
}