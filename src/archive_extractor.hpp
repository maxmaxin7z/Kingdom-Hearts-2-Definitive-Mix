#pragma once
#include "iso_reader.hpp"
#include <filesystem>
#include <string>
namespace kh2dm {
struct ExtractResult { std::string serial; size_t entries{}; bool has_img{}; bool has_idx{}; };
bool extract_archive(IsoReader& iso,const std::filesystem::path& output,ExtractResult& result,std::string& error);
}