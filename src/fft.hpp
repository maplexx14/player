#pragma once
//
// Минимальная реализация быстрого преобразования Фурье (БПФ).
// Используется итеративный алгоритм Кули-Тьюки (radix-2),
// поэтому размер входного массива должен быть степенью двойки.
//
#include <vector>
#include <complex>
#include <cstddef>

namespace mil {

using Complex = std::complex<float>;

// Округляет n вверх до ближайшей степени двойки (1,2,4,8,...).
std::size_t next_pow2(std::size_t n);

// БПФ "на месте". Размер a должен быть степенью двойки.
// После вызова a[k] содержит k-ю частотную составляющую.
void fft(std::vector<Complex>& a);

} // namespace mil
