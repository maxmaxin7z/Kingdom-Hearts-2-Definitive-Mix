#pragma once
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>
namespace kh2dm {
enum class SupportState { VerifiedActive, ConfigOnly, DegradedFallback, UnsupportedLocked, Supported=VerifiedActive };
enum class ExpectedType { U8, U16, U32, Float, Bytes };
struct AddressEntry { std::string id,category,description; std::uint32_t address=0,size_bytes=0; ExpectedType expected_type=ExpectedType::U8; std::vector<std::uint32_t> pointer_chain; std::string game_serial="SLUS-21005"; std::uint32_t game_crc=0; bool verified=false; std::string notes; };
struct RevisionInfo { std::string game_serial; std::uint32_t game_crc=0; std::size_t ram_size=0; };
struct AddressValidation { bool allowed=false; std::string reason; std::uint32_t resolved_address=0; };
class AddressRegistry { public: bool load(const std::filesystem::path&,std::string&); bool save(const std::filesystem::path&,std::string&) const; bool upsert(AddressEntry,std::string&); const std::vector<AddressEntry>& entries() const{return entries_;} const AddressEntry* find(std::string_view) const; AddressValidation validate(std::string_view,const RevisionInfo&) const; AddressValidation validate(const AddressEntry&,const RevisionInfo&) const; private: std::vector<AddressEntry> entries_; };
enum class ScanType { ExactValue,Increased,Decreased,Changed,Unchanged };
struct ScanResult { std::uint32_t address=0,value=0; };
std::vector<ScanResult> scan_memory(std::span<const std::byte>,std::span<const std::byte>,std::size_t,ScanType,std::uint32_t exact_value=0);
bool read_ram(std::span<const std::byte>,std::uint32_t,std::span<std::byte>);
bool write_ram(std::span<std::byte>,std::uint32_t,std::span<const std::byte>,bool,const AddressValidation&);
AddressEntry make_unverified_candidate(std::string,std::string,std::string,std::uint32_t,std::uint32_t,ExpectedType,std::string notes={});
}
