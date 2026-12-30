#pragma once
#include "iso_reader.hpp"
#include <cstdint>
#include <string>
#include <vector>
namespace kh2dm {
struct Kh2IdxEntry { uint32_t hash32{}; uint16_t hash16{},flags{}; uint32_t offset{},uncompressed_size{}; };
constexpr uint64_t kh2_idx_stored_size(uint16_t flags){return (uint64_t(flags&0x3FFFu)+1u)*2048u;}
constexpr bool kh2_idx_entry_in_bounds(uint32_t offset,uint64_t stored_size,uint64_t image_size){return uint64_t(offset)<=image_size&&stored_size<=image_size-uint64_t(offset);}
constexpr bool kh2_idx_is_compressed(uint16_t flags){return (flags&0x4000u)!=0;}
constexpr bool kh2_idx_is_streamed(uint16_t flags){return (flags&0x8000u)!=0;}
bool parse_kh2_idx(IsoReader& iso,const IsoEntry& idx,uint64_t img_size,std::vector<Kh2IdxEntry>& entries,std::string& error);
}