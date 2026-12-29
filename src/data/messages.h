// The game's message text (message.bin): a BBX archive in mode 3 with one entry per language, each the
// Squirrel source of the root table's arrays (STR_EMERGENCY <- ["EMERGENCY", "..."], ...). The original
// compiles and runs it in its Squirrel VM; the files use only `NAME <- [ "string", ... ]` with \" in
// strings, which is what this reads (Squirrel's string escapes and comments are accepted too).
// Languages (0x8215CC68's table): 0 English (the Japanese system's), 1 English, 2 French, 3 Italian,
// 4 German, 5 Spanish. Accented letters are written as lower-case letters: the font's accented glyphs.
#pragma once
#include "game/text.h"
#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace data {

class MessageTable : public game::TextSource {
public:
    // false (and error() says why) if the source has anything else
    bool parse(const char* src, size_t n);
    // language entry of a message.bin archive (decompressed)
    bool load_bbx(const uint8_t* bbx, size_t n, int32_t language);
    const char* get(const char* name, int32_t index) const override;   // null past the end
    size_t size() const { return table_.size(); }
    const std::string& error() const { return error_; }

private:
    std::unordered_map<std::string, std::vector<std::string>> table_;
    std::string error_;
};

// 0x8215CC68: the system's language code -> the entry (anything else: 1)
int32_t message_language(int32_t system_code);

}  // namespace data
