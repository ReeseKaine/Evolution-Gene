// First-run setup: the game's Media folder unpacked from the player's own Xbox 360 package.
// The package (an STFS "LIVE"/"CON " file, title 58410A4D, content type 000D0000: Xbox Live Arcade)
// keeps its files unencrypted, so no keys are needed. It is accepted as the file itself, as a .zip
// holding it (how game dumps are usually kept), or as a folder to search (where the player copied
// the game to).
#pragma once
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>

namespace platform {

struct UnpackProgress {
    std::atomic<int> step{0};          // 0 looking, 1 unzipping, 2 unpacking, 3 done
    std::atomic<uint64_t> done{0}, total{0};
    std::atomic<bool> finished{false}, ok{false};
    std::mutex m;
    std::string error;                 // (when !ok; read after finished)
};

// Finds the package at `source` (file, zip or folder) and unpacks its Media folder to root + "Media"
// (root ends in a path separator). A half-done unpack never takes the name "Media". Runs on any thread.
void unpack_media(const std::string& source, const std::string& root, UnpackProgress& p);

// Looks for the game (its package, or a .zip holding it) in `folder` and up to `depth` folders down,
// without unpacking anything; "" if none. Stops early when `stop` turns true. Runs on any thread.
std::string find_package(const std::string& folder, int depth, const std::atomic<bool>& stop);

}  // namespace platform
