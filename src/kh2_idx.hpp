#pragma once
#include "iso_reader.hpp"
#include <cstdint>
#include <vector>
namespace kh2dm {
struct Kh2IdxEntry { uint32_t hash{}, offset{}, size{}, flags{}; };
bool parse_kh2_idx(IsoReader& iso,const IsoEntry& idx,uint64_t img_size,std::vector<Kh2IdxEntry>& entries);
}