#pragma once
//
// Обёртка над miniaudio: загрузка, воспроизведение, позиция/длительность,
// плюс выдача моно-PCM для анализа волны.
//
#include <string>
#include <vector>
#include <memory>

namespace mil {

class Player {
public:
    Player();
    ~Player();

    Player(const Player&) = delete;
    Player& operator=(const Player&) = delete;

    // Загружает файл: декодирует моно-PCM для анализа и готовит воспроизведение.
    // Возвращает false при ошибке.
    bool load(const std::string& path);

    void play();          // старт/возобновление
    void pause();         // пауза (позиция сохраняется)
    void toggle();        // play <-> pause
    void seek(double sec);

    bool   isPlaying() const;
    bool   finished() const;       // трек доиграл до конца
    double position() const;       // секунды
    double duration() const;       // секунды

    void  setVolume(float v);      // 0..1
    float volume() const;

    // Моно-PCM всего трека (для analyze_waveform).
    const std::vector<float>& monoPCM() const;
    unsigned sampleRate() const;

private:
    struct Impl;
    std::unique_ptr<Impl> p_;
};

} // namespace mil
