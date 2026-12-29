// The game's data files, read from the player's own copy (the Xbox 360 game's Media folder): a
// name such as "script" is found as script.bin, script.bin.gz or script.bin.gz.sdat (on Xbox the
// .sdat ones are plain gzip too), and unpacked.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace data {

std::vector<uint8_t> read_file(const std::string& path);          // empty if missing
bool gunzip(const std::vector<uint8_t>& in, std::vector<uint8_t>& out);
// base without ".bin"; empty if not found or not readable (err says why)
std::vector<uint8_t> load_media(const std::string& dir, const std::string& base, std::string* err = nullptr);

}  // namespace data
