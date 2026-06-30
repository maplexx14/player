#include "waveform.hpp"
#include "fft.hpp"
#include <cmath>
#include <algorithm>

namespace mil {

namespace {

// Максимальный размер окна БПФ на один столбик.
// Ограничивает стоимость анализа на длинных треках.
constexpr std::size_t kMaxWindow = 2048;

// Считает спектральную энергию одного куска сигнала [begin, end).
float bucket_energy(const std::vector<float>& mono,
                    std::size_t begin,
                    std::size_t end) {
    const std::size_t count = end - begin;
    if (count == 0) return 0.0f;

    // Берём не больше kMaxWindow отсчётов из центра куска.
    std::size_t window = std::min(count, kMaxWindow);
    std::size_t n = next_pow2(window);

    std::vector<Complex> buf(n, Complex(0.0f, 0.0f));
    std::size_t offset = begin + (count - window) / 2;
    for (std::size_t i = 0; i < window; ++i) {
        // Окно Хэннинга — убирает спектральные утечки на краях.
        float w = 0.5f * (1.0f - std::cos(2.0f * 3.14159265358979f * i /
                                          static_cast<float>(window - 1)));
        buf[i] = Complex(mono[offset + i] * w, 0.0f);
    }

    fft(buf);

    // Энергия = сумма модулей по первой половине спектра (вторая зеркальна).
    float energy = 0.0f;
    for (std::size_t k = 0; k < n / 2; ++k) {
        energy += std::abs(buf[k]);
    }
    return energy;
}

} // namespace

std::vector<float> analyze_waveform(const std::vector<float>& mono,
                                    unsigned /*sampleRate*/,
                                    int columns) {
    std::vector<float> levels(columns, 0.0f);
    if (mono.empty() || columns <= 0) return levels;

    // 1. Сырая энергия по каждому столбику.
    std::vector<float> raw(columns, 0.0f);
    const double bucket = static_cast<double>(mono.size()) / columns;
    for (int c = 0; c < columns; ++c) {
        std::size_t begin = static_cast<std::size_t>(c * bucket);
        std::size_t end = static_cast<std::size_t>((c + 1) * bucket);
        end = std::min(end, mono.size());
        // Логарифм сжимает динамический диапазон — тихие места не исчезают.
        raw[c] = std::log1p(bucket_energy(mono, begin, end));
    }

    // 2. Нормировка по максимуму → уровень 0..1.
    float maxv = *std::max_element(raw.begin(), raw.end());
    if (maxv <= 0.0f) return levels;
    for (int c = 0; c < columns; ++c) {
        float lvl = raw[c] / maxv;            // 0..1
        if (lvl < 0.0f) lvl = 0.0f;
        if (lvl > 1.0f) lvl = 1.0f;
        levels[c] = lvl;
    }
    return levels;
}

} // namespace mil
