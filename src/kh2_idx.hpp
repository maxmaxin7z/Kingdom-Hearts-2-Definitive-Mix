#pragma once
#include <cstdint>
#include <istream>
#include <vector>
namespace kh2dm {
struct Kh2IdxEntry { uint32_t hash{}, offset{}, size{}, flags{}; };
bool parse_kh2_idx(std::istream& input,uint64_t img_size,std::vector<Kh2IdxEntry>& entries);
}