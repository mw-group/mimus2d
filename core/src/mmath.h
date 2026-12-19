// 核心自带的少量数学函数：不依赖标准库，各平台结果一致。
#ifndef MIMUS_MMATH_H
#define MIMUS_MMATH_H

namespace mimus {

inline float msqrt(float x) { return __builtin_sqrtf(x); }

// 角度（度）→ sin、cos。误差约 1e-7。
inline void sincos_deg(float deg, float* s, float* c) {
    const double kPi = 3.14159265358979323846;
    double x = (double)deg * (kPi / 180.0);
    if (!(x > -1.0e6 && x < 1.0e6)) x = 0.0;   // 过大或 NaN：当作 0
    auto sin_reduced = [](double v) {
        // 先约到 [-π/2, π/2]：v = k·π + r，sin(v) = (−1)^k · sin(r)
        const double kPi2 = 3.14159265358979323846;
        double q = v / kPi2;
        long long k = (long long)(q >= 0 ? q + 0.5 : q - 0.5);
        double r = v - (double)k * kPi2;
        double r2 = r * r;
        double p = r * (1.0 + r2 * (-1.0 / 6 + r2 * (1.0 / 120 + r2 * (-1.0 / 5040 +
                   r2 * (1.0 / 362880 + r2 * (-1.0 / 39916800 + r2 * (1.0 / 6227020800.0)))))));
        return (k & 1) ? -p : p;
    };
    *s = (float)sin_reduced(x);
    *c = (float)sin_reduced(x + kPi / 2);
}

}  // namespace mimus
#endif
