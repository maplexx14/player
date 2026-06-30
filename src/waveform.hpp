#pragma once
//
// Построение "волны" трека в стиле SoundCloud.
// Трек делится на columns равных кусков. Для каждого куска считается
// спектральная энергия через БПФ, затем энергия переводится в уровень
// от 0.0 до 1.0 (нормировка по максимуму, логарифм сжимает динамику).
// Renderer сам отображает уровни в высоту столбика.
//
#include <vector>
#include <cstdint>

namespace mil {

// Возвращает вектор уровней длиной columns, значения в [0, 1].
//   mono       — моно-PCM сигнал (float, диапазон ~[-1, 1])
//   sampleRate — частота дискретизации (зарезервировано для расширений)
//   columns    — сколько столбиков анализировать (= ширина волны)
std::vector<float> analyze_waveform(const std::vector<float>& mono,
                                    unsigned sampleRate,
                                    int columns);

} // namespace mil
