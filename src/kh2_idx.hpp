#pragma once
#include "iso_reader.hpp"
#include <cstdint>
#include <vector>
namespace kh2dm {
struct Kh2IdxEntry { uint32_t hash{}, offset{}, size{}, flags{}; };
constexpr bool kh2_idx_entry_in_bounds(uint32_t offset,uint32_t size,uint64_t image_size){return uint64_t(offset)<=image_size&&uint64_t(size)<=image_size-uint64_t(offset);}
bool parse_kh2_idx(IsoReader& iso,const IsoEntry& idx,uint64_t img_size,std::vector<Kh2IdxEntry>& entries);
}