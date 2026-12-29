#include "data/files.h"
#include <cstdio>
#include <zlib.h>

namespace data {

std::vector<uint8_t> read_file(const std::string& path) {
    std::vector<uint8_t> b;
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return b;
    if (fseek(f, 0, SEEK_END) == 0) {
        long n = ftell(f);
        if (n > 0 && fseek(f, 0, SEEK_SET) == 0) {
            b.resize(size_t(n));
            if (fread(b.data(), 1, b.size(), f) != b.size()) b.clear();
        }
    }
    fclose(f);
    return b;
}

bool gunzip(const std::vector<uint8_t>& in, std::vector<uint8_t>& out) {
    z_stream z{};
    if (inflateInit2(&z, 16 + MAX_WBITS) != Z_OK) return false;
    out.clear();
    z.next_in = const_cast<Bytef*>(in.data());
    z.avail_in = uInt(in.size());
    uint8_t buf[1 << 16];
    int r = Z_OK;
    while (r == Z_OK) {
        z.next_out = buf;
        z.avail_out = sizeof buf;
        r = inflate(&z, Z_NO_FLUSH);
        if (r != Z_OK && r != Z_STREAM_END) break;
        out.insert(out.end(), buf, buf + (sizeof buf - z.avail_out));
    }
    inflateEnd(&z);
    return r == Z_STREAM_END;
}

std::vector<uint8_t> load_media(const std::string& dir, const std::string& base, std::string* err) {
    std::string stem = dir + "/" + base + ".bin";
    for (const char* ext : {"", ".gz", ".gz.sdat"}) {
        std::vector<uint8_t> b = read_file(stem + ext);
        if (b.empty()) continue;
        if (b.size() >= 2 && b[0] == 0x1F && b[1] == 0x8B) {
            std::vector<uint8_t> o;
            if (!gunzip(b, o)) {
                if (err) *err = stem + ext + ": not a whole gzip file";
                return {};
            }
            return o;
        }
        if (std::string(ext) == ".gz.sdat") {   // (the PS3's are encrypted: not read yet)
            if (err) *err = stem + ext + ": encrypted (the PlayStation 3 copy); use the Xbox 360 one";
            return {};
        }
        return b;
    }
    if (err) *err = stem + ": not found";
    return {};
}

}  // namespace data
