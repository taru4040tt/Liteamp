#pragma once
#include <algorithm>
#include <cmath>

namespace lite
{
// 安価で十分に滑らかな tanh 近似（有理関数）。|x|>=3 で ±1 に張り付く。
inline float fastTanh (float x) noexcept
{
    x = std::max (-3.0f, std::min (3.0f, x));
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

// RBJ Audio-EQ-Cookbook ベースの Biquad (Transposed Direct Form II, double精度)
// 係数計算でメモリ確保をしないので、オーディオスレッドから安全に呼べる。
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    void reset() noexcept { z1 = z2 = 0; }

    inline float process (float xf) noexcept
    {
        const double x = xf;
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return (float) y;
    }

    void set (double B0, double B1, double B2, double A0, double A1, double A2) noexcept
    {
        const double i = 1.0 / A0;
        b0 = B0 * i; b1 = B1 * i; b2 = B2 * i; a1 = A1 * i; a2 = A2 * i;
    }

    static constexpr double kPi = 3.14159265358979323846;

    void lowpass (double fs, double f, double q) noexcept
    {
        f = std::clamp (f, 10.0, 0.49 * fs);
        const double w = 2 * kPi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }

    void highpass (double fs, double f, double q) noexcept
    {
        f = std::clamp (f, 10.0, 0.49 * fs);
        const double w = 2 * kPi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }

    void peak (double fs, double f, double q, double gainDb) noexcept
    {
        f = std::clamp (f, 10.0, 0.49 * fs);
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w = 2 * kPi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        set (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }

    void lowShelf (double fs, double f, double q, double gainDb) noexcept
    {
        f = std::clamp (f, 10.0, 0.49 * fs);
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w = 2 * kPi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        const double beta = 2 * std::sqrt (A) * al;
        set (A * ((A + 1) - (A - 1) * c + beta),
             2 * A * ((A - 1) - (A + 1) * c),
             A * ((A + 1) - (A - 1) * c - beta),
             (A + 1) + (A - 1) * c + beta,
             -2 * ((A - 1) + (A + 1) * c),
             (A + 1) + (A - 1) * c - beta);
    }

    void highShelf (double fs, double f, double q, double gainDb) noexcept
    {
        f = std::clamp (f, 10.0, 0.49 * fs);
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w = 2 * kPi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        const double beta = 2 * std::sqrt (A) * al;
        set (A * ((A + 1) + (A - 1) * c + beta),
             -2 * A * ((A - 1) + (A + 1) * c),
             A * ((A + 1) + (A - 1) * c - beta),
             (A + 1) - (A - 1) * c + beta,
             2 * ((A - 1) - (A + 1) * c),
             (A + 1) - (A - 1) * c - beta);
    }
};
} // namespace lite
