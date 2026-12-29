#include "messages.h"
#include "bbx.h"

namespace data {

namespace {
struct Lexer {
    const char* p;
    const char* e;
    std::string err;
    int line = 1;
    void skip() {
        for (;;) {
            while (p < e && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n' || *p == '\0')) { if (*p == '\n') line++; p++; }
            if (e - p >= 2 && p[0] == '/' && p[1] == '/') { while (p < e && *p != '\n') p++; continue; }
            if (e - p >= 2 && p[0] == '/' && p[1] == '*') {
                p += 2;
                while (e - p >= 2 && !(p[0] == '*' && p[1] == '/')) { if (*p == '\n') line++; p++; }
                p = e - p >= 2 ? p + 2 : e;
                continue;
            }
            if (p < e && *p == '#') { while (p < e && *p != '\n') p++; continue; }
            return;
        }
    }
    bool fail(const std::string& m) { err = "line " + std::to_string(line) + ": " + m; return false; }
    bool ident(std::string& out) {
        skip();
        const char* s = p;
        while (p < e && (*p == '_' || (*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') || (p > s && *p >= '0' && *p <= '9'))) p++;
        if (p == s) return fail("a name expected");
        out.assign(s, p);
        return true;
    }
    bool take(const char* tok) {
        skip();
        size_t n = 0;
        while (tok[n]) n++;
        if (size_t(e - p) < n) return false;
        for (size_t i = 0; i < n; i++) if (p[i] != tok[i]) return false;
        p += n;
        return true;
    }
    bool string(std::string& out) {   // after the opening quote (Squirrel's escapes)
        out.clear();
        while (p < e && *p != '"') {
            char c = *p++;
            if (c == '\n') return fail("a new line in a string");
            if (c != '\\') { out += c; continue; }
            if (p >= e) break;
            char x = *p++;
            switch (x) {
            case 't': out += '\t'; break;
            case 'a': out += '\a'; break;
            case 'b': out += '\b'; break;
            case 'n': out += '\n'; break;
            case 'r': out += '\r'; break;
            case 'v': out += '\v'; break;
            case 'f': out += '\f'; break;
            case '0': out += '\0'; break;
            case '\\': out += '\\'; break;
            case '"': out += '"'; break;
            case '\'': out += '\''; break;
            case 'x': {
                int v = 0, k = 0;
                for (; k < 2 && p < e; k++, p++) {
                    char h = *p;
                    int d = h >= '0' && h <= '9' ? h - '0' : h >= 'a' && h <= 'f' ? h - 'a' + 10 : h >= 'A' && h <= 'F' ? h - 'A' + 10 : -1;
                    if (d < 0) break;
                    v = v * 16 + d;
                }
                if (k == 0) return fail("hexadecimal number expected");
                out += char(v);
                break;
            }
            default: return fail("unrecognised escaper char");
            }
        }
        if (p >= e) return fail("unfinished string");
        p++;
        return true;
    }
};
}  // namespace

bool MessageTable::parse(const char* src, size_t n) {
    Lexer L{src, src + n, {}};
    for (;;) {
        L.skip();
        if (L.p >= L.e) return true;
        std::string name;
        if (!L.ident(name)) { error_ = L.err; return false; }
        if (!L.take("<-")) { error_ = "line " + std::to_string(L.line) + ": <- expected after " + name; return false; }
        if (!L.take("[")) { error_ = "line " + std::to_string(L.line) + ": [ expected after " + name; return false; }
        std::vector<std::string> items;
        for (;;) {
            if (L.take("]")) break;
            if (!L.take("\"")) { error_ = "line " + std::to_string(L.line) + ": a string expected in " + name; return false; }
            std::string s;
            if (!L.string(s)) { error_ = L.err; return false; }
            items.push_back(std::move(s));
            if (L.take(",")) continue;
            if (L.take("]")) break;
            error_ = "line " + std::to_string(L.line) + ": , or ] expected in " + name;
            return false;
        }
        L.take(";");
        table_[name] = std::move(items);   // (a second slot of the same name replaces the first)
    }
}

bool MessageTable::load_bbx(const uint8_t* bbx, size_t n, int32_t language) {
    if (n < 0x20 || bbx[0] != 1 || bbx[1] != 'B' || bbx[2] != 'B' || bbx[3] != 'X') { error_ = "not a BBX archive"; return false; }
    uint32_t count = be32(bbx + 4);
    if (language < 0 || uint32_t(language) >= count || 0x20 + 16 * size_t(count) > n) { error_ = "no such language"; return false; }
    const uint8_t* e = bbx + 0x20 + 16 * size_t(language);
    uint32_t off = be32(e), size = be32(e + 4);
    if (size_t(off) + size > n) { error_ = "the entry runs past the archive"; return false; }
    return parse(reinterpret_cast<const char*>(bbx + off), size);
}

const char* MessageTable::get(const char* name, int32_t index) const {
    auto it = table_.find(name);
    if (it == table_.end() || index < 0 || size_t(index) >= it->second.size()) return nullptr;
    return it->second[size_t(index)].c_str();
}

int32_t message_language(int32_t code) {
    static const int32_t kMap[6][2] = {{0, 10}, {1, 5}, {2, 7}, {3, 9}, {4, 8}, {5, 16}};
    for (const auto& m : kMap) if (m[1] == code) return m[0];
    return 1;
}

}  // namespace data
