#include "platform/audio.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libswresample/swresample.h>
}

namespace platform {

namespace {
uint32_t be32(const uint8_t* p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }
uint16_t be16(const uint8_t* p) { return uint16_t(p[0] << 8 | p[1]); }

// 0x82540548: the effects' volumes (row k = cue "SE%02d"; the last row is SE84)
const float kFxVolume[83] = {
    0.65f, 0.95f, 0.6f, 0.6f, 0.6f, 0.6f, 0.6f, 0.65f, 0.55f, 0.6f, 0.57f, 0.95f, 1, 1, 1, 0.65f, 0.83f, 0.68f, 1, 0.9f,
    0.7f, 0.55f, 0.87f, 0.6f, 0.65f, 0.78f, 0.95f, 0.75f, 0.8f, 0.75f, 0.85f, 0.9f, 1, 1, 0.9f, 0.34f, 1, 0.65f, 0.85f, 0.01f,
    0.35f, 0.55f, 1, 0.5f, 0.45f, 0.35f, 0.75f, 0.85f, 0.85f, 0.55f, 0.45f, 0.8f, 0.01f, 0.7f, 0.65f, 0.7f, 0.6f, 0.01f, 0.7f, 0.85f,
    0.75f, 0.85f, 0.7f, 0.01f, 0.73f, 0.85f, 0.65f, 0.38f, 0.5f, 0.01f, 0.85f, 0.85f, 0.73f, 0.7f, 0.15f, 0.25f, 1, 0.65f, 0.85f, 0.85f,
    0.75f, 0.75f, 0.5f};

// 0x825401E8: music id -> Media/BGM file (all loop; volume 0.4, a few 0.38 / 0.45)
struct Track { int32_t id; const char* name; float vol; bool once = false; };
const Track kTracks[] = {
    {0, "BGM001_MIX_A", 0.4f}, {1, "BGM001_MIX_B", 0.4f}, {2, "BGM001_MIX_C", 0.4f}, {24, "BGM001_MIX_D", 0.4f}, {25, "BGM001_MIX_E", 0.4f},
    {3, "BGM002_MIX_A", 0.4f}, {4, "BGM002_MIX_B", 0.4f}, {5, "BGM002_MIX_C", 0.4f}, {26, "BGM002_MIX_D", 0.4f}, {27, "BGM002_MIX_E", 0.4f},
    {6, "BGM003_MIX_A", 0.4f}, {7, "BGM003_MIX_B", 0.4f}, {8, "BGM003_MIX_C", 0.4f}, {28, "BGM003_MIX_D", 0.4f}, {29, "BGM003_MIX_E", 0.4f},
    {9, "BGM004_MIX_A", 0.4f}, {10, "BGM004_MIX_B", 0.4f}, {11, "BGM004_MIX_C", 0.4f}, {30, "BGM004_MIX_D", 0.4f}, {31, "BGM004_MIX_E", 0.4f},
    {12, "BGM005_MIX_A", 0.4f}, {13, "BGM005_MIX_B", 0.4f}, {14, "BGM005_MIX_C", 0.4f}, {32, "BGM005_MIX_D", 0.4f}, {33, "BGM005_MIX_E", 0.4f},
    {15, "BGM006_MIX_A", 0.4f}, {16, "BGM006_MIX_B", 0.4f}, {17, "BGM006_MIX_C", 0.4f},
    {18, "BGM007_MIX_A", 0.4f}, {19, "BGM007_MIX_B", 0.4f}, {20, "BGM007_MIX_C", 0.4f},
    {21, "BGM008_MIX_A", 0.4f}, {22, "BGM008_MIX_B", 0.4f}, {23, "BGM008_MIX_C", 0.4f},
    {34, "BGM_BS07", 0.4f}, {35, "BGM_BS08", 0.4f}, {36, "BGM_BS09", 0.4f}, {37, "BGM_BS10", 0.4f}, {38, "BGM_BS11", 0.4f}, {39, "BGM_BS12", 0.4f},
    {40, "BGM_BS13", 0.4f}, {41, "BGM_BS14", 0.4f}, {42, "BGM_BS15", 0.4f}, {43, "BGM_BS16", 0.4f}, {44, "BGM_BS17", 0.4f}, {45, "BGM_BS18", 0.4f},
    {46, "BGM_EX01", 0.4f}, {47, "BGM_SE28", 0.38f}, {48, "BGM_SE33", 0.4f}, {49, "BGM_SE79", 0.45f}, {50, "BGM_SE80", 0.45f},
    {51, "BGM_007", 0.45f}, {52, "BGM_008", 0.45f}, {53, "BGM_XACT_SE33", 0.4f}};

// XACT's volume byte (dB, the usual fit: 0xB4 = 0 dB)
float xact_gain(uint8_t b) {
    double db = (-96.0 - 67.7385212334047) / (1 + std::pow(b / 80.1748600297963, 0.432254984608615)) + 67.7385212334047;
    return float(std::pow(10.0, db / 20.0));
}

// one BBX archive's entries (offset, size) as data/bbx.h reads them
std::vector<std::pair<uint32_t, uint32_t>> entries(const uint8_t* b, size_t n) {
    std::vector<std::pair<uint32_t, uint32_t>> r;
    if (n < 0x20 || memcmp(b + 1, "BBX", 3) != 0) return r;
    uint32_t c = be32(b + 4);
    for (uint32_t k = 0; k < c && 0x20 + 16 * k + 16 <= n; k++) r.push_back({be32(b + 0x20 + 16 * k), be32(b + 0x24 + 16 * k)});
    return r;
}

bool decode_xma(const uint8_t* p, uint32_t n, int32_t rate, int32_t ch, std::vector<float>& out) {
    const AVCodec* c = avcodec_find_decoder(AV_CODEC_ID_XMA2);
    if (!c) return false;
    AVCodecContext* x = avcodec_alloc_context3(c);
    x->sample_rate = rate;
    av_channel_layout_default(&x->ch_layout, ch);
    x->extradata = static_cast<uint8_t*>(av_mallocz(34 + AV_INPUT_BUFFER_PADDING_SIZE));
    x->extradata_size = 34;   // XMA2WAVEFORMATEX: one stream
    x->extradata[0] = 1;
    bool ok = avcodec_open2(x, c, nullptr) >= 0;
    AVPacket* pk = av_packet_alloc();
    AVFrame* fr = av_frame_alloc();
    auto drain = [&]() {
        while (avcodec_receive_frame(x, fr) == 0) {
            int nc = fr->ch_layout.nb_channels;
            for (int i = 0; i < fr->nb_samples; i++)
                for (int k = 0; k < ch; k++) out.push_back(reinterpret_cast<const float*>(fr->data[k < nc ? k : 0])[i]);
        }
    };
    for (uint32_t o = 0; ok && o + 2048 <= n; o += 2048) {
        if (av_new_packet(pk, 2048) < 0) break;
        memcpy(pk->data, p + o, 2048);
        avcodec_send_packet(x, pk);
        av_packet_unref(pk);
        drain();
    }
    if (ok) { avcodec_send_packet(x, nullptr); drain(); }
    av_frame_free(&fr);
    av_packet_free(&pk);
    avcodec_free_context(&x);
    return ok;
}
}  // namespace

// the music: one file streamed, decoded to 48 kHz stereo float
struct Audio::Music {
    AVFormatContext* fmt = nullptr;
    AVCodecContext* dec = nullptr;
    SwrContext* swr = nullptr;
    AVPacket* pk = nullptr;
    AVFrame* fr = nullptr;
    int stream = -1;
    bool loop = true, done = false;
    float vol = 0.4f;
    SDL_AudioStream* out = nullptr;
    ~Music() {
        if (out) SDL_DestroyAudioStream(out);
        av_frame_free(&fr);
        av_packet_free(&pk);
        swr_free(&swr);
        avcodec_free_context(&dec);
        avformat_close_input(&fmt);
    }
    bool open(const std::string& path) {
        if (avformat_open_input(&fmt, path.c_str(), nullptr, nullptr) < 0) return false;
        if (avformat_find_stream_info(fmt, nullptr) < 0) return false;
        stream = av_find_best_stream(fmt, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
        if (stream < 0) return false;
        const AVCodec* c = avcodec_find_decoder(fmt->streams[stream]->codecpar->codec_id);
        if (!c) return false;
        dec = avcodec_alloc_context3(c);
        avcodec_parameters_to_context(dec, fmt->streams[stream]->codecpar);
        if (avcodec_open2(dec, c, nullptr) < 0) return false;
        AVChannelLayout st = AV_CHANNEL_LAYOUT_STEREO;
        if (swr_alloc_set_opts2(&swr, &st, AV_SAMPLE_FMT_FLT, 48000, &dec->ch_layout, dec->sample_fmt, dec->sample_rate, 0, nullptr) < 0) return false;
        if (swr_init(swr) < 0) return false;
        pk = av_packet_alloc();
        fr = av_frame_alloc();
        return true;
    }
    // decode until about n seconds are queued
    void fill(float secs) {
        while (!done && SDL_GetAudioStreamQueued(out) < int(secs * 48000 * 8)) {
            int r = av_read_frame(fmt, pk);
            if (r < 0) {
                if (!loop) { done = true; break; }
                av_seek_frame(fmt, stream, 0, AVSEEK_FLAG_BACKWARD);
                avcodec_flush_buffers(dec);
                continue;
            }
            if (pk->stream_index == stream && avcodec_send_packet(dec, pk) >= 0) {
                while (avcodec_receive_frame(dec, fr) == 0) {
                    int max = swr_get_out_samples(swr, fr->nb_samples);
                    std::vector<float> buf(size_t(max) * 2);
                    uint8_t* o = reinterpret_cast<uint8_t*>(buf.data());
                    int got = swr_convert(swr, &o, max, const_cast<const uint8_t**>(fr->extended_data), fr->nb_samples);
                    if (got > 0) SDL_PutAudioStreamData(out, buf.data(), got * 8);
                }
            }
            av_packet_unref(pk);
        }
    }
};

Audio::Audio() {
    av_log_set_level(AV_LOG_ERROR);
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) return;
    SDL_AudioSpec spec{SDL_AUDIO_F32, 2, 48000};
    dev_ = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec);
    if (!dev_) return;
    voices_.resize(24);
}

Audio::~Audio() {
    music_.reset();
    for (Voice& v : voices_)
        if (v.s) SDL_DestroyAudioStream(v.s);
    if (dev_) SDL_CloseAudioDevice(dev_);
}

bool Audio::load_effects(const std::vector<uint8_t>& bin, std::string* err) {
    auto fail = [&](const char* why) { if (err) *err = std::string("sound.bin: ") + why; return false; };
    auto top = entries(bin.data(), bin.size());
    if (top.size() < 2) return fail("not a sound archive");
    uint32_t sub = top[1].first;   // the XACT banks: the sound bank, then the wave bank
    auto banks = entries(bin.data() + sub, bin.size() - sub);
    if (banks.size() < 2) return fail("no XACT banks");
    const uint8_t* sb = bin.data() + sub + banks[0].first;
    const uint8_t* wb = bin.data() + sub + banks[1].first;
    if (memcmp(sb, "KBDS", 4) != 0 || memcmp(wb, "DNBW", 4) != 0) return fail("unknown XACT banks");
    // the wave bank: entries of 24 bytes (duration, format, play region); XMA mono / stereo
    uint32_t bank_data = be32(wb + 12), meta = be32(wb + 20), data = be32(wb + 12 + 32);
    uint32_t count = be32(wb + bank_data + 4), esize = be32(wb + bank_data + 72);
    waves_.assign(count, Wave{});
    for (uint32_t k = 0; k < count; k++) {
        const uint8_t* e = wb + meta + esize * k;
        uint32_t fmt = be32(e + 4), po = be32(e + 8), pl = be32(e + 12);
        if ((fmt & 3) != 1) continue;   // (all of the game's are XMA)
        Wave& w = waves_[k];
        w.loop_region = be32(e + 20) != 0;   // the entry's loop region (start, length): only these waves loop
        w.channels = int32_t((fmt >> 2) & 7);
        w.rate = int32_t((fmt >> 5) & 0x3FFFF);
        if (!decode_xma(wb + data + po, pl, w.rate, w.channels, w.pcm)) return fail("XMA decoder missing");
    }
    // the sound bank: complex cues (15 bytes) -> sounds (simple: the wave; complex: a play-wave event)
    uint16_t ncues = be16(sb + 0x15);
    uint32_t cues = be32(sb + 0x22 + 4), sounds_end = be32(sb + 0x22 + 4);
    (void)sounds_end;
    cues_.assign(ncues, Cue{});
    for (uint16_t k = 0; k < ncues; k++) {
        const uint8_t* c = sb + cues + 15 * k;
        Cue& q = cues_[k];
        q.limit = c[9] ? c[9] : 1;
        if (!(c[0] & 4)) continue;
        const uint8_t* s = sb + be32(c + 1);
        q.gain = xact_gain(s[3]);
        if (!(s[0] & 1)) {
            q.wave = be16(s + 9);
        } else {   // one track, one play-wave event: its wave and loop count (0xFF: for ever)
            uint16_t len = be16(s + 7);
            for (uint16_t i = 9; i + 4 < len; i++)
                if (s[i] == 0x0C && s[i + 3] == 0) { q.wave = be16(s + i + 1); q.loop = s[i + 4] == 0xFF; break; }
        }
        if (q.wave >= int32_t(waves_.size())) q.wave = -1;
        // every play-wave event says 0xFF ("for ever"); XACT repeats only a wave with a loop region
        // (cues 7, 49, 50, 54, 67, 68, 73, 78). The others play once (27, 32, 78 and 79 go to the music instead).
        if (q.wave >= 0 && !waves_[size_t(q.wave)].loop_region) q.loop = false;
        if (getenv("SI_SOUND_LOG") && q.wave >= 0)   // (testing)
            fprintf(stderr, "cue %d: wave %d, %.1f s%s\n", k, q.wave, double(waves_[size_t(q.wave)].pcm.size()) / waves_[size_t(q.wave)].channels / waves_[size_t(q.wave)].rate, q.loop ? ", loops" : "");
    }
    return true;
}

void Audio::feed(Voice& v) {
    const Cue& q = cues_[size_t(v.cue)];
    const Wave& w = waves_[size_t(q.wave)];
    float g = q.gain * kFxVolume[std::min<size_t>(size_t(v.cue), 82)] * fx_vol_;
    float l = g * std::min(1.0f, 1 - v.pan), r = g * std::min(1.0f, 1 + v.pan);
    size_t n = w.pcm.size() / size_t(w.channels);
    std::vector<float> st(n * 2);
    for (size_t i = 0; i < n; i++) {
        float a = w.pcm[i * size_t(w.channels)], b = w.channels > 1 ? w.pcm[i * size_t(w.channels) + 1] : a;
        st[2 * i] = a * l, st[2 * i + 1] = b * r;
    }
    SDL_PutAudioStreamData(v.s, st.data(), int(st.size() * sizeof(float)));
}

// 0x820021AC: four effect cues are played as music streams (0x820E4A00 -> 0x820E42C8 / 0x820E43D8), so
// they take the music's place instead of sounding over it: the title / results jingle (32) and three more.
// Like every music stream they loop (0x825401E8's loop byte is 1 for all): the title's jingle repeats
// until a menu's music takes over.
static int32_t music_for_cue(int32_t id) { return id == 27 ? 47 : id == 32 ? 48 : id == 78 ? 49 : id == 79 ? 50 : -1; }

void Audio::play_effect(int32_t id, int32_t x, int32_t y) {
    if (getenv("SI_SOUND_LOG")) fprintf(stderr, "sound: effect %d\n", id);   // (testing)
    if (int32_t m = music_for_cue(id); m >= 0) {
        music_stop();
        music_select(m);
        music_start();
        return;
    }
    (void)y;   // (0x820E4A00 takes it, but only the x pan reaches XACT)
    if (!dev_ || id < 0 || id >= int32_t(cues_.size()) || cues_[size_t(id)].wave < 0) return;
    const Cue& q = cues_[size_t(id)];
    const Wave& w = waves_[size_t(q.wave)];
    float pan = std::clamp(float(x - 213) * 0.0023419203f, -1.0f, 1.0f);
    // the cue's instance limit: the oldest one gives way
    int playing = 0;
    Voice* oldest = nullptr;
    Voice* free = nullptr;
    for (Voice& v : voices_) {
        bool busy = v.s && v.cue >= 0 && (cues_[size_t(v.cue)].loop || SDL_GetAudioStreamQueued(v.s) > 0);
        if (!busy) { if (!free) free = &v; continue; }
        if (v.cue == id) {
            playing++;
            if (!oldest || v.start < oldest->start) oldest = &v;
        }
    }
    Voice* v = playing >= q.limit ? oldest : free;
    if (!v) return;
    if (v->s && (v->rate != w.rate)) { SDL_DestroyAudioStream(v->s); v->s = nullptr; }
    if (!v->s) {
        SDL_AudioSpec src{SDL_AUDIO_F32, 2, w.rate}, dst{SDL_AUDIO_F32, 2, 48000};
        v->s = SDL_CreateAudioStream(&src, &dst);
        if (!v->s || !SDL_BindAudioStream(dev_, v->s)) return;
        v->rate = w.rate;
    }
    SDL_ClearAudioStream(v->s);
    v->cue = id;
    v->pan = pan;
    v->start = ++clock_;
    feed(*v);
}

void Audio::stop_effects() {
    if (getenv("SI_SOUND_LOG")) fprintf(stderr, "sound: stop effects\n");   // (testing)
    for (Voice& v : voices_)
        if (v.s) SDL_ClearAudioStream(v.s), v.cue = -1;
}

void Audio::stop_effect(int32_t id) {
    if (getenv("SI_SOUND_LOG")) fprintf(stderr, "sound: stop effect %d\n", id);   // (testing)
    if (music_for_cue(id) >= 0 && music_id_ == music_for_cue(id) && !song_on_) { music_stop(); return; }
    for (Voice& v : voices_)
        if (v.s && v.cue == id) SDL_ClearAudioStream(v.s), v.cue = -1;
}

void Audio::music_select(int32_t id) {
    music_.reset();
    music_id_ = id;
}

void Audio::music_start(float volume) {
    if (getenv("SI_SOUND_LOG")) fprintf(stderr, "sound: music start %d\n", music_id_);   // (testing)
    music_.reset();
    song_on_ = false;
    if (!dev_) return;
    const Track* t = nullptr;
    for (const Track& k : kTracks)
        if (k.id == music_id_) t = &k;
    if (!t) return;
    auto m = std::make_unique<Music>();
    if (!m->open(bgm_dir_ + "/" + t->name + ".wma")) return;
    SDL_AudioSpec spec{SDL_AUDIO_F32, 2, 48000};
    m->out = SDL_CreateAudioStream(&spec, &spec);
    if (!m->out || !SDL_BindAudioStream(dev_, m->out)) return;
    m->vol = t->vol * volume;
    m->loop = !t->once;
    SDL_SetAudioStreamGain(m->out, m->vol * music_vol_);
    m->fill(0.5f);
    music_ = std::move(m);
}

void Audio::music_stop() { if (getenv("SI_SOUND_LOG")) fprintf(stderr, "sound: music stop\n");   music_.reset(); music_paused_ = false; song_on_ = false; }

bool Audio::song_start(const std::string& path, bool loop) {
    if (getenv("SI_SOUND_LOG")) fprintf(stderr, "sound: song start loop %d\n", int(loop));   // (testing)
    music_.reset();
    music_paused_ = false;
    song_on_ = false;
    if (!dev_) return false;
    auto m = std::make_unique<Music>();
    if (!m->open(path)) return false;
    SDL_AudioSpec spec{SDL_AUDIO_F32, 2, 48000};
    m->out = SDL_CreateAudioStream(&spec, &spec);
    if (!m->out || !SDL_BindAudioStream(dev_, m->out)) return false;
    m->loop = loop;
    m->vol = 1.0f;
    SDL_SetAudioStreamGain(m->out, m->vol * music_vol_);
    m->fill(0.5f);
    music_ = std::move(m);
    song_on_ = true;
    return true;
}

bool Audio::song_playing() const {
    if (!song_on_ || !music_) return false;
    return !music_->done || SDL_GetAudioStreamQueued(music_->out) > 0;
}

void Audio::song_stop() {
    if (song_on_) music_.reset();
    song_on_ = false;
    music_paused_ = false;
}

namespace {
std::u16string utf16(const char* s) {   // UTF-8 tag text to UTF-16
    std::u16string o;
    if (!s) return o;
    const unsigned char* p = reinterpret_cast<const unsigned char*>(s);
    while (*p) {
        uint32_t c = *p++;
        int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
        if (more) c &= 0x3F >> more;
        for (; more && (*p & 0xC0) == 0x80; more--) c = (c << 6) | (*p++ & 0x3F);
        if (c >= 0x10000) {
            c -= 0x10000;
            o += char16_t(0xD800 + (c >> 10));
            o += char16_t(0xDC00 + (c & 0x3FF));
        } else {
            o += char16_t(c);
        }
    }
    return o;
}
}  // namespace

bool Audio::song_info(const std::string& path, std::u16string& title, std::u16string& artist, uint32_t& length_ms) {
    AVFormatContext* fmt = nullptr;
    if (avformat_open_input(&fmt, path.c_str(), nullptr, nullptr) < 0) return false;
    bool ok = avformat_find_stream_info(fmt, nullptr) >= 0 && av_find_best_stream(fmt, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0) >= 0;
    if (ok) {
        auto tag = [&](const char* k) -> const char* {
            const AVDictionaryEntry* e = av_dict_get(fmt->metadata, k, nullptr, 0);
            if (!e)
                for (unsigned i = 0; i < fmt->nb_streams && !e; i++) e = av_dict_get(fmt->streams[i]->metadata, k, nullptr, 0);
            return e ? e->value : nullptr;
        };
        title = utf16(tag("title"));
        artist = utf16(tag("artist"));
        int64_t d = fmt->duration;
        length_ms = d > 0 ? uint32_t(d / (AV_TIME_BASE / 1000)) : 0;
    }
    avformat_close_input(&fmt);
    return ok;
}

void Audio::music_pause(bool on) {
    if (!music_ || !music_->out || on == music_paused_) return;
    music_paused_ = on;
    if (on) SDL_UnbindAudioStream(music_->out);
    else SDL_BindAudioStream(dev_, music_->out);
}

void Audio::update() {
    if (music_ && !music_paused_) {
        SDL_SetAudioStreamGain(music_->out, music_->vol * music_vol_);
        music_->fill(0.5f);
    }
    for (Voice& v : voices_)   // the looping cues: one more turn before this one runs out
        if (v.s && v.cue >= 0 && cues_[size_t(v.cue)].loop && SDL_GetAudioStreamQueued(v.s) < 48000 * 8 / 5) feed(v);
}

}  // namespace platform
