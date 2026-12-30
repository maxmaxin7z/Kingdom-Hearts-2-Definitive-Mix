#pragma once
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>
namespace kh2dm {
struct VfsEntry { std::string path; uint64_t offset{}; uint64_t size{}; bool packed{}; std::filesystem::path source; };
class Vfs {
 std::filesystem::path root_,archive_;
 std::vector<VfsEntry> packed_;
 bool load_archive();
public:
 explicit Vfs(std::filesystem::path root);
 std::optional<VfsEntry> resolve(const std::string& virtual_path) const;
 std::vector<std::string> list_entries() const;
 const std::vector<VfsEntry>& packed_entries() const noexcept{return packed_;}
};
}