// The system font's text (text.bin): a BBX archive in mode 3; entry 0 the names, one a line; entries
// 1..6 the languages (1 Japanese, 2 English, 3 French, 4 Italian, 5 German, 6 Spanish), line k the
// text of name k, UTF-8. The game looks a name up with 0x8215D308. "\n" in the text is the two
// characters: the system font's layout starts a new line there.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>

namespace data {

class SysText {
public:
    bool load(const uint8_t* bbx, size_t n, int32_t entry);
    const char* get(const char* name) const;   // null if none
    const std::unordered_map<std::string, std::string>& all() const { return table_; }
    void set(const std::string& name, const std::string& text) { table_[name] = text; }   // (the port's own lines)
    size_t size() const { return table_.size(); }

private:
    std::unordered_map<std::string, std::string> table_;
};

}  // namespace data
