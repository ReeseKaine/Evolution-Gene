#include "data/sys_text.h"
#include "data/bbx.h"
#include <vector>

namespace data {

namespace {
std::vector<std::string> lines(const uint8_t* p, size_t n) {
    std::vector<std::string> r;
    std::string cur;
    for (size_t i = 0; i < n; i++) {
        char c = char(p[i]);
        if (c == '\r') continue;
        if (c == '\n') { r.push_back(cur); cur.clear(); continue; }
        cur += c;
    }
    if (!cur.empty()) r.push_back(cur);
    return r;
}
bool entry(const uint8_t* bbx, size_t n, int32_t k, const uint8_t*& p, size_t& size) {
    if (n < 0x20 || bbx[0] != 1 || bbx[1] != 'B' || bbx[2] != 'B' || bbx[3] != 'X') return false;
    uint32_t count = be32(bbx + 4);
    if (k < 0 || uint32_t(k) >= count || 0x20 + 16 * size_t(count) > n) return false;
    const uint8_t* e = bbx + 0x20 + 16 * size_t(k);
    uint32_t off = be32(e), sz = be32(e + 4);
    if (size_t(off) + sz > n) return false;
    p = bbx + off, size = sz;
    return true;
}
}  // namespace

bool SysText::load(const uint8_t* bbx, size_t n, int32_t lang) {
    const uint8_t *pn, *pl;
    size_t nn, nl;
    if (!entry(bbx, n, 0, pn, nn) || !entry(bbx, n, lang, pl, nl)) return false;
    std::vector<std::string> names = lines(pn, nn), text = lines(pl, nl);
    for (size_t k = 0; k < names.size() && k < text.size(); k++) table_[names[k]] = text[k];
    return true;
}

const char* SysText::get(const char* name) const {
    auto it = table_.find(name);
    return it == table_.end() ? nullptr : it->second.c_str();
}

}  // namespace data
