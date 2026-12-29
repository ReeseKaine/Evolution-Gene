#include <cctype>
#include "platform/package.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cstring>
#include <memory>
#include <vector>
#include <zlib.h>

namespace platform {
namespace {

constexpr uint32_t kTitle = 0x58410A4D;        // the game's title id
constexpr uint32_t kArcade = 0x000D0000;       // content type: Xbox Live Arcade game

struct Fail {
    std::string why;
};

struct File {
    SDL_IOStream* io = nullptr;
    explicit File(const std::string& path, const char* mode) : io(SDL_IOFromFile(path.c_str(), mode)) {}
    ~File() { if (io) SDL_CloseIO(io); }
    File(const File&) = delete;
    File& operator=(const File&) = delete;
    int64_t size() const { return SDL_GetIOSize(io); }
    bool read_at(uint64_t off, void* dst, size_t n) const {
        return SDL_SeekIO(io, int64_t(off), SDL_IO_SEEK_SET) >= 0 && SDL_ReadIO(io, dst, n) == n;
    }
    void write(const void* src, size_t n, const std::string& path) {
        if (n && SDL_WriteIO(io, src, n) != n) throw Fail{"Could not write " + path + " (is the disk full?)"};
    }
};

uint32_t be32(const uint8_t* b) { return uint32_t(b[0]) << 24 | b[1] << 16 | b[2] << 8 | b[3]; }
uint32_t le16(const uint8_t* b) { return b[0] | b[1] << 8; }
uint32_t le32(const uint8_t* b) { return le16(b) | le16(b + 2) << 16; }
uint32_t i24le(const uint8_t* b) { return b[0] | b[1] << 8 | b[2] << 16; }
uint32_t i24be(const uint8_t* b) { return b[0] << 16 | b[1] << 8 | b[2]; }

// What a file's first bytes say: 0 not a package, 1 this game, 2 another game, 3 one of this game's
// add-ons (or other extras)
int check_header(const uint8_t* h, size_t n) {
    if (n < 0x380 || !(!memcmp(h, "LIVE", 4) || !memcmp(h, "CON ", 4) || !memcmp(h, "PIRS", 4))) return 0;
    if (be32(h + 0x360) != kTitle) return 2;
    return be32(h + 0x344) == kArcade ? 1 : 3;
}
const char* const kAddOn = "That is one of the game's add-ons. Please choose the main game's package instead "
                           "(the big file, about 180 MB, in a folder named 000D0000).";

int check_file(const std::string& path) {
    File f(path, "rb");
    uint8_t h[0x380];
    return f.io && f.read_at(0, h, sizeof h) ? check_header(h, sizeof h) : 0;
}

// ---- STFS (the Xbox 360's package format), after tools/stfs_extract.py ----
struct Stfs {
    const File& f;
    uint64_t base = 0;
    int shift = 0;
    uint32_t ft_block = 0, ft_count = 0;

    explicit Stfs(const File& file) : f(file) {
        uint8_t h[0x3A0];
        if (!f.read_at(0, h, sizeof h)) throw Fail{"The package is too short: it may be damaged."};
        const uint8_t* vd = h + 0x379;
        shift = (vd[2] & 1) ? 0 : 1;
        ft_count = le16(vd + 3);
        ft_block = i24le(vd + 5);
        base = (uint64_t(be32(h + 0x340)) + 0xFFF) & ~uint64_t(0xFFF);
    }
    uint64_t data_block(uint32_t b) const {
        uint64_t r = (uint64_t((b + 0xAA) / 0xAA) << shift) + b;
        if (b >= 0xAA) {
            r += uint64_t((b + 0x70E4) / 0x70E4) << shift;
            if (b >= 0x70E4) r += uint64_t(1) << shift;
        }
        return base + (r << 12);
    }
    uint32_t next_block(uint32_t b) const {
        uint32_t step0 = shift == 0 ? 0xAB : 0xAC;
        uint64_t num = 0;
        if (b >= 0xAA) {
            num = uint64_t(b / 0xAA) * step0 + (uint64_t(b / 0x70E4 + 1) << shift);
            if (b / 0x70E4) num += uint64_t(1) << shift;
        }
        uint8_t e[0x18];
        if (!f.read_at(base + (num << 12) + (b % 0xAA) * 0x18, e, sizeof e)) throw Fail{"The package is damaged (a hash block is missing)."};
        return i24be(e + 0x15);
    }
    void read_block(uint32_t b, uint8_t* dst) const {
        if (!f.read_at(data_block(b), dst, 0x1000)) throw Fail{"The package is damaged or cut short."};
    }

    struct Entry {
        std::string name;
        bool dir, contig;
        uint32_t blocks, start, size;
        int parent;
    };
    std::vector<Entry> entries() const {
        std::vector<Entry> out;
        std::vector<uint8_t> blk(0x1000);
        uint32_t b = ft_block;
        for (uint32_t i = 0; i < ft_count; i++) {
            read_block(b, blk.data());
            for (int k = 0; k < 0x1000; k += 0x40) {
                const uint8_t* e = blk.data() + k;
                if (e[0] == 0) {   // (kept so the parent numbers still count right)
                    out.push_back({"", false, false, 0, 0, 0, -2});
                    continue;
                }
                uint8_t fl = e[0x28];
                out.push_back({std::string(reinterpret_cast<const char*>(e), fl & 0x3F), (fl & 0x80) != 0, (fl & 0x40) != 0,
                               i24le(e + 0x29), i24le(e + 0x2F), be32(e + 0x34), int(int16_t(e[0x32] << 8 | e[0x33]))});
            }
            b = next_block(b);
        }
        return out;
    }
};

// The path inside the package ("Media/BGM/x.wma"), or "" if it can't be followed.
std::string path_of(const std::vector<Stfs::Entry>& es, size_t i) {
    std::string p = es[i].name;
    int parent = es[i].parent;
    for (int guard = 0; parent != -1; guard++) {
        if (parent < 0 || size_t(parent) >= es.size() || guard > 64) return "";
        p = es[size_t(parent)].name + "/" + p;
        parent = es[size_t(parent)].parent;
    }
    return p;
}

bool safe_name(const std::string& s) {   // (no "..", no drive letters, nothing odd in a file name)
    if (s.empty() || s == "." || s == "..") return false;
    for (char c : s) if (c == '\\' || c == ':' || uint8_t(c) < 0x20) return false;
    return true;
}

void unpack_stfs(const std::string& pkg, const std::string& out, UnpackProgress& p) {
    File f(pkg, "rb");
    if (!f.io) throw Fail{"Could not open " + pkg};
    Stfs s(f);
    std::vector<Stfs::Entry> es = s.entries();
    std::vector<std::pair<size_t, std::string>> files;
    uint64_t total = 0;
    for (size_t i = 0; i < es.size(); i++) {
        if (es[i].parent == -2) continue;
        std::string path = path_of(es, i);
        if (path.rfind("Media/", 0) != 0) continue;
        std::string rel = path.substr(6);
        size_t a = 0;
        for (size_t b; a <= rel.size(); a = b + 1) {
            b = rel.find('/', a);
            if (b == std::string::npos) b = rel.size();
            if (!safe_name(rel.substr(a, b - a))) throw Fail{"The package has an odd file name: it may be damaged."};
        }
        if (es[i].dir) {
            if (!SDL_CreateDirectory((out + rel).c_str())) throw Fail{"Could not make the folder " + out + rel};
        } else {
            files.push_back({i, rel});
            total += es[i].size;
        }
    }
    if (files.empty()) throw Fail{"The package has no Media folder: it may be damaged."};
    p.total = total;
    p.done = 0;
    p.step = 2;
    std::vector<uint8_t> blk(0x1000);
    for (auto& [i, rel] : files) {
        const Stfs::Entry& e = es[i];
        std::string dst = out + rel;
        size_t slash = dst.find_last_of('/');
        if (slash != std::string::npos) SDL_CreateDirectory(dst.substr(0, slash).c_str());
        File o(dst, "wb");
        if (!o.io) throw Fail{"Could not write " + dst};
        uint32_t b = e.start, left = e.size;
        for (uint32_t n = 0; n < e.blocks && left; n++) {
            s.read_block(b, blk.data());
            uint32_t k = std::min<uint32_t>(left, 0x1000);
            o.write(blk.data(), k, dst);
            left -= k;
            p.done += k;
            if (left) b = e.contig ? b + 1 : s.next_block(b);
        }
        if (left) throw Fail{"The package is damaged (" + rel + " is cut short)."};
    }
}

// ---- zip: the package inside a .zip (stored or deflated) ----
// Writes the zip's package to `tmp`. Returns false if the file is not a zip.
bool unzip_package(const std::string& zip, const std::string& tmp, UnpackProgress& p) {
    File f(zip, "rb");
    if (!f.io) throw Fail{"Could not open " + zip};
    uint8_t sig[4];
    if (!f.read_at(0, sig, 4) || be32(sig) != 0x504B0304) return false;
    int64_t n = f.size();
    size_t tail = size_t(std::min<int64_t>(n, 0x10000 + 22));
    std::vector<uint8_t> t(tail);
    if (!f.read_at(uint64_t(n) - tail, t.data(), tail)) throw Fail{"The zip file is damaged."};
    size_t eocd = std::string::npos;
    for (size_t i = tail - 22 + 1; i-- > 0;)
        if (le32(&t[i]) == 0x06054B50) { eocd = i; break; }
    if (eocd == std::string::npos) throw Fail{"The zip file is damaged (no directory at its end)."};
    uint32_t count = le16(&t[eocd + 10]), cd_size = le32(&t[eocd + 12]), cd_off = le32(&t[eocd + 16]);
    std::vector<uint8_t> cd(cd_size);
    if (!f.read_at(cd_off, cd.data(), cd_size)) throw Fail{"The zip file is damaged."};
    struct Z { std::string name; uint32_t method, csize, usize, local; };
    std::vector<Z> zs;
    for (size_t i = 0, k = 0; k < count && i + 46 <= cd.size() && le32(&cd[i]) == 0x02014B50; k++) {
        uint32_t nl = le16(&cd[i + 28]), xl = le16(&cd[i + 30]), cl = le16(&cd[i + 32]);
        if (i + 46 + nl > cd.size()) break;
        zs.push_back({std::string(reinterpret_cast<char*>(&cd[i + 46]), nl), le16(&cd[i + 10]), le32(&cd[i + 20]),
                      le32(&cd[i + 24]), le32(&cd[i + 42])});
        i += 46 + nl + xl + cl;
    }
    // the game's package: in a 58410A4D/000D0000 folder, else the biggest file
    std::sort(zs.begin(), zs.end(), [](const Z& a, const Z& b) {
        bool ga = a.name.find("000D0000/") != std::string::npos, gb = b.name.find("000D0000/") != std::string::npos;
        return ga != gb ? ga : a.usize > b.usize;
    });
    if (zs.empty() || zs[0].usize < 0x1000) throw Fail{"The zip file holds no game package."};
    const Z& z = zs[0];
    if (z.method != 0 && z.method != 8) throw Fail{"The zip file is packed in a way Evolution Gene can't read: unzip it first, then choose the file inside."};
    uint8_t lh[30];
    if (!f.read_at(z.local, lh, 30) || le32(lh) != 0x04034B50) throw Fail{"The zip file is damaged."};
    uint64_t pos = uint64_t(z.local) + 30 + le16(lh + 26) + le16(lh + 28);
    p.step = 1;
    p.total = z.usize;
    p.done = 0;
    File o(tmp, "wb");
    if (!o.io) throw Fail{"Could not write " + tmp};
    std::vector<uint8_t> in(1 << 16), out(1 << 16);
    uint64_t left = z.csize;
    bool checked = false;
    auto put = [&](const uint8_t* d, size_t k) {
        if (!checked && k) {   // (stop early if it is some other file)
            checked = true;
            int c = check_header(d, k);
            if (c == 3) throw Fail{kAddOn};
            if (c != 1) throw Fail{"The zip file doesn't hold Space Invaders Infinity Gene's Xbox 360 package."};
        }
        o.write(d, k, tmp);
        p.done += k;
    };
    if (z.method == 0) {
        while (left) {
            size_t k = size_t(std::min<uint64_t>(left, in.size()));
            if (!f.read_at(pos, in.data(), k)) throw Fail{"The zip file is cut short."};
            put(in.data(), k);
            pos += k, left -= k;
        }
        return true;
    }
    z_stream zs2{};
    if (inflateInit2(&zs2, -MAX_WBITS) != Z_OK) throw Fail{"Out of memory."};
    std::unique_ptr<z_stream, void (*)(z_stream*)> guard(&zs2, [](z_stream* s) { inflateEnd(s); });
    int r = Z_OK;
    while (r != Z_STREAM_END) {
        if (zs2.avail_in == 0) {
            if (!left) throw Fail{"The zip file is cut short."};
            size_t k = size_t(std::min<uint64_t>(left, in.size()));
            if (!f.read_at(pos, in.data(), k)) throw Fail{"The zip file is cut short."};
            pos += k, left -= k;
            zs2.next_in = in.data();
            zs2.avail_in = uInt(k);
        }
        zs2.next_out = out.data();
        zs2.avail_out = uInt(out.size());
        r = inflate(&zs2, Z_NO_FLUSH);
        if (r != Z_OK && r != Z_STREAM_END) throw Fail{"The zip file is damaged."};
        put(out.data(), out.size() - zs2.avail_out);
    }
    return true;
}

// ---- a folder: search it for the package ----
struct Search {
    std::string found;
    int other = 0, seen = 0;
};

SDL_EnumerationResult SDLCALL visit(void* ud, const char* dir, const char* name) {
    auto* s = static_cast<std::pair<Search*, int>*>(ud);
    if (++s->first->seen > 20000) return SDL_ENUM_FAILURE;   // (a whole disk: enough)
    std::string path = std::string(dir) + name;
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(path.c_str(), &info)) return SDL_ENUM_CONTINUE;
    if (info.type == SDL_PATHTYPE_DIRECTORY) {
        if (s->second < 8) {
            std::pair<Search*, int> sub{s->first, s->second + 1};
            SDL_EnumerateDirectory(path.c_str(), visit, &sub);
        }
    } else if (info.type == SDL_PATHTYPE_FILE && info.size >= 0x100000) {
        int c = check_file(path);
        if (c == 1) {
            s->first->found = path;
            return SDL_ENUM_SUCCESS;
        }
        if (c >= 2) s->first->other++;
    }
    return s->first->found.empty() ? SDL_ENUM_CONTINUE : SDL_ENUM_SUCCESS;
}

void remove_tree(const std::string& path) {   // (only ever our own half-done folder)
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(path.c_str(), &info)) return;
    if (info.type == SDL_PATHTYPE_DIRECTORY) {
        int n = 0;
        char** names = SDL_GlobDirectory(path.c_str(), nullptr, 0, &n);
        for (int i = 0; names && i < n; i++) remove_tree(path + "/" + names[i]);
        SDL_free(names);
    }
    SDL_RemovePath(path.c_str());
}

// a .zip whose directory names a file in the game's own folder (58410A4D/000D0000/)
bool zip_has_game(const std::string& zip) {
    File f(zip, "rb");
    uint8_t sig[4];
    if (!f.io || !f.read_at(0, sig, 4) || be32(sig) != 0x504B0304) return false;
    int64_t n = f.size();
    size_t tail = size_t(std::min<int64_t>(n, 0x10000 + 22));
    std::vector<uint8_t> t(tail);
    if (tail < 22 || !f.read_at(uint64_t(n) - tail, t.data(), tail)) return false;
    size_t eocd = std::string::npos;
    for (size_t i = tail - 22 + 1; i-- > 0;)
        if (le32(&t[i]) == 0x06054B50) { eocd = i; break; }
    if (eocd == std::string::npos) return false;
    uint32_t count = le16(&t[eocd + 10]), cd_size = le32(&t[eocd + 12]), cd_off = le32(&t[eocd + 16]);
    if (cd_size > (64u << 20)) return false;
    std::vector<uint8_t> cd(cd_size);
    if (!f.read_at(cd_off, cd.data(), cd_size)) return false;
    for (size_t i = 0, k = 0; k < count && i + 46 <= cd.size() && le32(&cd[i]) == 0x02014B50; k++) {
        uint32_t nl = le16(&cd[i + 28]), xl = le16(&cd[i + 30]), cl = le16(&cd[i + 32]);
        if (i + 46 + nl > cd.size()) break;
        std::string name(reinterpret_cast<char*>(&cd[i + 46]), nl);
        for (char& ch : name) ch = char(toupper(static_cast<unsigned char>(ch)));
        if (name.find("58410A4D/000D0000/") != std::string::npos) return true;
        i += 46 + nl + xl + cl;
    }
    return false;
}

struct Find {
    std::string found;
    int seen = 0;
    const std::atomic<bool>* stop;
};

void find_in(Find& s, const std::string& dir, int depth) {
    int n = 0;
    char** names = SDL_GlobDirectory(dir.c_str(), nullptr, 0, &n);
    for (int i = 0; names && i < n && s.found.empty() && !*s.stop && ++s.seen < 6000; i++) {
        std::string name = names[i], path = dir + name;
        if (name == "Media" || name == "Media.unpacking" || name.rfind("Media.old", 0) == 0) continue;   // (our own)
        SDL_PathInfo info;
        if (!SDL_GetPathInfo(path.c_str(), &info)) continue;
        if (info.type == SDL_PATHTYPE_DIRECTORY) {
            if (depth > 0) find_in(s, path + "/", depth - 1);
        } else if (info.type == SDL_PATHTYPE_FILE && info.size >= (32u << 20)) {   // (the game is ~180 MB)
            if (check_file(path) == 1 || zip_has_game(path)) s.found = path;
        }
    }
    SDL_free(names);
}

}  // namespace

std::string find_package(const std::string& folder, int depth, const std::atomic<bool>& stop) {
    if (folder.empty()) return "";
    Find s;
    s.stop = &stop;
    std::string d = folder;
    if (d.back() != '/' && d.back() != '\\') d += '/';
    find_in(s, d, depth);
    return s.found;
}

void unpack_media(const std::string& source, const std::string& root, UnpackProgress& p) {
    std::string work = root + "Media.unpacking", tmp = root + "package.unpacking";
    try {
        p.step = 0;
        std::string pkg = source;
        SDL_PathInfo info;
        if (!SDL_GetPathInfo(source.c_str(), &info)) throw Fail{"Could not find " + source};
        if (info.type == SDL_PATHTYPE_DIRECTORY) {
            Search s;
            std::pair<Search*, int> top{&s, 0};
            std::string d = source;
            if (d.back() != '/' && d.back() != '\\') d += '/';
            SDL_EnumerateDirectory(d.c_str(), visit, &top);
            if (s.found.empty())
                throw Fail{s.other ? "That folder has Xbox 360 packages, but not Space Invaders Infinity Gene's."
                                   : "No Space Invaders Infinity Gene package was found in that folder."};
            pkg = s.found;
        } else {
            int c = check_file(source);
            if (c == 3) throw Fail{kAddOn};
            if (c == 2) throw Fail{"That is an Xbox 360 package, but not Space Invaders Infinity Gene's (title 58410A4D)."};
            if (c == 0) {
                if (!unzip_package(source, tmp, p))
                    throw Fail{"That file is not an Xbox 360 game package or a .zip holding one."};
                pkg = tmp;
            }
        }
        remove_tree(work);
        if (!SDL_CreateDirectory(work.c_str())) throw Fail{"Could not make the folder " + work};
        unpack_stfs(pkg, work + "/", p);
        if (pkg == tmp) SDL_RemovePath(tmp.c_str());
        std::string media = root + "Media";
        if (SDL_GetPathInfo(media.c_str(), &info)) {   // (an old, incomplete one: kept aside, not deleted)
            std::string old = root + "Media.old";
            for (int i = 2; SDL_GetPathInfo(old.c_str(), &info); i++) old = root + "Media.old" + std::to_string(i);
            if (!SDL_RenamePath(media.c_str(), old.c_str())) throw Fail{"Could not move the old Media folder aside: " + media};
        }
        if (!SDL_RenamePath(work.c_str(), media.c_str())) throw Fail{"Could not name the new folder " + media};
        p.step = 3;
        p.ok = true;
    } catch (const Fail& f) {
        remove_tree(work);
        SDL_RemovePath(tmp.c_str());
        std::lock_guard<std::mutex> l(p.m);
        p.error = f.why;
    }
    p.finished = true;
}

}  // namespace platform
