// The platform's sound: the game's effects (the XACT banks in sound.bin: 83 XMA waves, decoded once
// with FFmpeg) and its music (Media/BGM/*.wma, streamed), mixed by SDL3 audio streams. The game's
// own sound engine (0x82567A78) works the same way through XACT: cue "SE%02d" by name (the table
// 0x82540548: name, volume, plays while paused), the music by the table 0x825401E8 (file, loop, volume).
#pragma once
#include <SDL3/SDL.h>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace platform {

class Audio {
public:
    Audio();
    ~Audio();
    Audio(const Audio&) = delete;
    Audio& operator=(const Audio&) = delete;
    bool ok() const { return dev_ != 0; }
    // sound.bin (its bytes); false and err if its banks cannot be read
    bool load_effects(const std::vector<uint8_t>& sound_bin, std::string* err);
    void set_music_dir(const std::string& dir) { bgm_dir_ = dir; }   // Media/BGM
    void set_volumes(float effects, float music) { fx_vol_ = effects, music_vol_ = music; }

    // 0x821A64B8: effect id (0x82540548's row) at playfield x, y (213, 120: the middle)
    void play_effect(int32_t id, int32_t x, int32_t y);
    void stop_effects();                 // 0x821A6598: every cue
    void stop_effect(int32_t id);        // one cue (its looping ones)
    void music_select(int32_t id);       // 0x820E42C8: the music by id (0x825401E8)
    void music_start(float volume = 1);  // 0x820E43D8
    void music_stop();                   // 0x820E3EF0
    void music_pause(bool on);           // the pause (0x821A6A38): the music holds its place
    int32_t music_current() const { return music_id_; }   // 0x820E3D78: the music chosen last
    // the music mode: the player's own song (any file FFmpeg reads), once or looping
    bool song_start(const std::string& path, bool loop);
    bool song_on() const { return song_on_; }
    bool song_playing() const;           // still sounding (0x821A6AA0's "playing")
    void song_stop();
    // a song's title, artist and length (its tags; false: not a sound file)
    static bool song_info(const std::string& path, std::u16string& title, std::u16string& artist, uint32_t& length_ms);
    void update();                       // each frame: keeps the music and the loops fed

private:
    struct Wave { std::vector<float> pcm; int32_t rate = 44100, channels = 1; bool loop_region = false; };
    struct Cue { int32_t wave = -1; float gain = 1; bool loop = false; int32_t limit = 1; };
    struct Voice { SDL_AudioStream* s = nullptr; int32_t cue = -1, rate = 0, channels = 0; float pan = 0; uint64_t start = 0; };
    struct Music;
    SDL_AudioDeviceID dev_ = 0;
    std::vector<Wave> waves_;
    std::vector<Cue> cues_;
    std::vector<Voice> voices_;
    std::unique_ptr<Music> music_;
    std::string bgm_dir_;
    bool song_on_ = false;
    int32_t music_id_ = -1;
    float fx_vol_ = 1, music_vol_ = 1;
    bool music_paused_ = false;
    uint64_t clock_ = 0;
    void feed(Voice& v);
};

}  // namespace platform
