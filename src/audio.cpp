#include "audio.hpp"
#include "miniaudio.h"   // только декларации; реализация в miniaudio_impl.cpp

#include <cstdio>

namespace mil {

struct Player::Impl {
    ma_engine engine{};
    bool      engineReady = false;

    ma_sound  sound{};
    bool      soundReady = false;
    bool      playing = false;

    std::vector<float> mono;   // моно-PCM всего трека
    unsigned           rate = 0;

    ~Impl() {
        if (soundReady)  ma_sound_uninit(&sound);
        if (engineReady) ma_engine_uninit(&engine);
    }
};

Player::Player() : p_(std::make_unique<Impl>()) {
    if (ma_engine_init(nullptr, &p_->engine) == MA_SUCCESS) {
        p_->engineReady = true;
    }
}

Player::~Player() = default;

// Декодирует весь файл в моно f32 — используется для построения волны.
static bool decode_mono(const std::string& path,
                        std::vector<float>& out,
                        unsigned& rate) {
    ma_decoder_config cfg = ma_decoder_config_init(ma_format_f32, 1, 0);
    ma_decoder dec;
    if (ma_decoder_init_file(path.c_str(), &cfg, &dec) != MA_SUCCESS) {
        return false;
    }
    rate = dec.outputSampleRate;

    out.clear();
    constexpr ma_uint64 kChunk = 4096;
    std::vector<float> buf(kChunk);
    for (;;) {
        ma_uint64 read = 0;
        ma_result r = ma_decoder_read_pcm_frames(&dec, buf.data(), kChunk, &read);
        if (read > 0) out.insert(out.end(), buf.begin(), buf.begin() + read);
        if (r != MA_SUCCESS || read == 0) break;
    }
    ma_decoder_uninit(&dec);
    return !out.empty();
}

bool Player::load(const std::string& path) {
    if (!p_->engineReady) return false;

    // Сбросить предыдущий трек.
    if (p_->soundReady) {
        ma_sound_uninit(&p_->sound);
        p_->soundReady = false;
        p_->playing = false;
    }

    if (!decode_mono(path, p_->mono, p_->rate)) {
        std::fprintf(stderr, "Не удалось декодировать: %s\n", path.c_str());
        return false;
    }

    // MA_SOUND_FLAG_DECODE — декодировать заранее, без задержек при старте.
    ma_result r = ma_sound_init_from_file(&p_->engine, path.c_str(),
                                          MA_SOUND_FLAG_DECODE,
                                          nullptr, nullptr, &p_->sound);
    if (r != MA_SUCCESS) {
        std::fprintf(stderr, "Не удалось открыть: %s\n", path.c_str());
        return false;
    }
    p_->soundReady = true;
    return true;
}

void Player::play() {
    if (!p_->soundReady) return;
    ma_sound_start(&p_->sound);
    p_->playing = true;
}

void Player::pause() {
    if (!p_->soundReady) return;
    ma_sound_stop(&p_->sound);   // позиция курсора сохраняется
    p_->playing = false;
}

void Player::toggle() {
    if (p_->playing) pause();
    else             play();
}

void Player::seek(double sec) {
    if (!p_->soundReady) return;
    if (sec < 0) sec = 0;
    ma_uint32 rate = ma_engine_get_sample_rate(&p_->engine);
    ma_sound_seek_to_pcm_frame(&p_->sound,
                               static_cast<ma_uint64>(sec * rate));
}

bool Player::isPlaying() const {
    return p_->playing;
}

bool Player::finished() const {
    if (!p_->soundReady) return false;
    return ma_sound_at_end(&p_->sound) == MA_TRUE;
}

double Player::position() const {
    if (!p_->soundReady) return 0.0;
    float sec = 0.0f;
    ma_sound_get_cursor_in_seconds(&p_->sound, &sec);
    return sec;
}

double Player::duration() const {
    if (!p_->soundReady) return 0.0;
    float sec = 0.0f;
    ma_sound_get_length_in_seconds(&p_->sound, &sec);
    return sec;
}

void Player::setVolume(float v) {
    if (!p_->soundReady) return;
    if (v < 0) v = 0;
    if (v > 1) v = 1;
    ma_sound_set_volume(&p_->sound, v);
}

float Player::volume() const {
    if (!p_->soundReady) return 0.0f;
    return ma_sound_get_volume(&p_->sound);
}

const std::vector<float>& Player::monoPCM() const { return p_->mono; }
unsigned Player::sampleRate() const { return p_->rate; }

} // namespace mil
