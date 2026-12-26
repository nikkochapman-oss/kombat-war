// sin, cos, atan2 and pow are taken from fdlibm, as in V8, and cut down to what the rules need:
//
// ====================================================
// Copyright (C) 1993 by Sun Microsystems, Inc. All rights reserved.
//
// Developed at SunSoft, a Sun Microsystems, Inc. business.
// Permission to use, copy, modify, and distribute this
// software is freely granted, provided that this notice
// is preserved.
// ====================================================
//
// The names of the constants are those of the original, so that the two can be compared.
#include "ExactMath.h"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <limits>
#include <utility>

namespace kombat::math {
namespace {

std::int32_t highWord(double value) { return static_cast<std::int32_t>(std::bit_cast<std::uint64_t>(value) >> 32); }

double withHighWord(double value, std::int32_t high) {
    const std::uint64_t low = std::bit_cast<std::uint64_t>(value) & 0xFFFFFFFFu;
    return std::bit_cast<double>(static_cast<std::uint64_t>(static_cast<std::uint32_t>(high)) << 32 | low);
}

double withoutLowWord(double value) { return std::bit_cast<double>(std::bit_cast<std::uint64_t>(value) & ~std::uint64_t{0xFFFFFFFFu}); }

/** A number in two parts, for more digits than one holds. */
struct Split {
    double high = 0, low = 0;
};

// ── Sine and cosine ──

/** sin(x + y) for |x| up to pi / 4, where y is a small rest. */
double sinNearZero(double x, double y) {
    constexpr double S1 = -1.66666666666666324348e-01, S2 = 8.33333333332248946124e-03, S3 = -1.98412698298579493134e-04,
        S4 = 2.75573137070700676789e-06, S5 = -2.50507602534068634195e-08, S6 = 1.58969099521155010221e-10;
    if ((highWord(x) & 0x7FFFFFFF) < 0x3E400000) return x;
    const double z = x * x, v = z * x, r = S2 + z * (S3 + z * (S4 + z * (S5 + z * S6)));
    return y == 0 ? x + v * (S1 + z * r) : x - ((z * (.5 * y - v * r) - y) - v * S1);
}

/** cos(x + y) for |x| up to pi / 4, where y is a small rest. */
double cosNearZero(double x, double y) {
    constexpr double C1 = 4.16666666666666019037e-02, C2 = -1.38888888888741095749e-03, C3 = 2.48015872894767294178e-05,
        C4 = -2.75573143513906633035e-07, C5 = 2.08757232129817482790e-09, C6 = -1.13596475577881948265e-11;
    const std::int32_t size = highWord(x) & 0x7FFFFFFF;
    if (size < 0x3E400000) return 1;
    const double z = x * x, r = z * (C1 + z * (C2 + z * (C3 + z * (C4 + z * (C5 + z * C6)))));
    if (size < 0x3FD33333) return 1 - (.5 * z - (z * r - x * y));
    const double quarter = size > 0x3FE90000 ? .28125 : withHighWord(0, size - 0x00200000);
    const double rest = .5 * z - quarter, a = 1 - quarter;
    return a - (rest - (z * r - x * y));
}

struct Reduced {
    int quadrant = 0;
    Split rest;
};

/** Takes quarter turns off an angle until at most pi / 4 is left. The constants are pi / 2 in pieces of 33 bits. */
Reduced takeQuarterTurns(double angle) {
    constexpr double invpio2 = 6.36619772367581382433e-01, pio2_1 = 1.57079632673412561417e+00, pio2_1t = 6.07710050650619224932e-11,
        pio2_2 = 6.07710050630396597660e-11, pio2_2t = 2.02226624879595063154e-21, pio2_3 = 2.02226624871116645580e-21, pio2_3t = 8.47842766036889956997e-32;
    const auto count = static_cast<int>(std::abs(angle) * invpio2 + .5);
    const double turns = count;
    double r = std::abs(angle) - turns * pio2_1, w = turns * pio2_1t, high = r - w;
    // Each step takes in 33 more bits if too many were lost to cancellation in the one before.
    const auto bitsLost = [&] { return (highWord(angle) >> 20 & 0x7FF) - (highWord(high) >> 20 & 0x7FF); };
    const auto refine = [&](double piece, double tail) {
        const double t = r;
        w = turns * piece;
        r = t - w;
        w = turns * tail - ((t - r) - w);
        high = r - w;
    };
    if (bitsLost() > 16) refine(pio2_2, pio2_2t);
    if (bitsLost() > 49) refine(pio2_3, pio2_3t);
    const double low = (r - high) - w;
    return angle < 0 ? Reduced{-count & 3, {-high, -low}} : Reduced{count & 3, {high, low}};
}

/** Beyond this V8 reduces an angle with hundreds of digits of pi. No angle in the rules comes near it, so a simpler way will do. */
constexpr double HUGE_ANGLE = 800000;

/** The sine of an angle plus a number of quarter turns. */
double sinAfterTurns(double angle, int quarterTurns) {
    if (std::abs(angle) > HUGE_ANGLE) angle = std::fmod(angle, 2 * HALF_TURN);
    const bool isSmall = (highWord(angle) & 0x7FFFFFFF) <= 0x3FE921FB; // up to pi / 4
    const auto [quadrant, rest] = isSmall ? Reduced{0, {angle, 0}} : takeQuarterTurns(angle);
    switch ((quadrant + quarterTurns) & 3) {
        case 0: return sinNearZero(rest.high, rest.low);
        case 1: return cosNearZero(rest.high, rest.low);
        case 2: return -sinNearZero(rest.high, rest.low);
        default: return -cosNearZero(rest.high, rest.low);
    }
}

// ── Arc tangent ──

/** atan(x) for x from 0 up. */
double atanOfPositive(double x) {
    constexpr Split known[] = {
        {0, 0},
        {4.63647609000806093515e-01, 2.26987774529616870924e-17},
        {7.85398163397448278999e-01, 3.06161699786838301793e-17},
        {9.82793723247329054082e-01, 1.39033110312309984516e-17},
        {1.57079632679489655800e+00, 6.12323399573676603587e-17},
    };
    constexpr double aT[] = {3.33333333333329318027e-01, -1.99999999998764832476e-01, 1.42857142725034663711e-01, -1.11111104054623557880e-01,
        9.09088713343650656196e-02, -7.69187620504482999495e-02, 6.66107313738753120669e-02, -5.83357013379057348645e-02,
        4.97687799461593236017e-02, -3.65315727442169155270e-02, 1.62858201153657823623e-02};
    const std::int32_t size = highWord(x);
    if (size >= 0x44100000) return known[4].high + known[4].low;
    if (size < 0x3E200000) return x;
    // Start from the nearest of atan(0), atan(.5), atan(1), atan(1.5) and atan(infinity).
    const auto [start, t] = size < 0x3FDC0000 ? std::pair{0, x}
        : size < 0x3FE60000 ? std::pair{1, (2 * x - 1) / (2 + x)}
        : size < 0x3FF30000 ? std::pair{2, (x - 1) / (x + 1)}
        : size < 0x40038000 ? std::pair{3, (x - 1.5) / (1 + 1.5 * x)}
        : std::pair{4, -1 / x};
    const double z = t * t, w = z * z;
    const double s1 = z * (aT[0] + w * (aT[2] + w * (aT[4] + w * (aT[6] + w * (aT[8] + w * aT[10])))));
    const double s2 = w * (aT[1] + w * (aT[3] + w * (aT[5] + w * (aT[7] + w * aT[9]))));
    if (start == 0) return t - t * (s1 + s2);
    return known[start].high - ((t * (s1 + s2) - known[start].low) - t);
}

// ── Power ──

/** log2(x) for x above 0. */
Split log2Of(double x) {
    constexpr double L1 = 5.99999999999994648725e-01, L2 = 4.28571428578550184252e-01, L3 = 3.33333329818377432918e-01,
        L4 = 2.72728123808534006489e-01, L5 = 2.30660745775561754067e-01, L6 = 2.06975017800338417784e-01,
        cp = 9.61796693925975554329e-01, cp_h = 9.61796700954437255859e-01, cp_l = -7.02846165095275826516e-09;
    constexpr double bp[] = {1, 1.5};
    constexpr Split dp[] = {{0, 0}, {5.84962487220764160156e-01, 1.35003920212974897128e-08}};
    // x = 2^n * ax, with ax close to bp[k].
    const std::int32_t high = highWord(x), fraction = high & 0x000FFFFF;
    int n = (high >> 20) - 0x3FF, k = 0;
    std::int32_t ix = fraction | 0x3FF00000;
    if (fraction > 0x3988E && fraction < 0xBB67A) k = 1;
    else if (fraction >= 0xBB67A) { n++; ix -= 0x00100000; }
    const double ax = withHighWord(x, ix);

    // ss = s_h + s_l = (ax - bp) / (ax + bp)
    const double u = ax - bp[k], v = 1 / (ax + bp[k]), ss = u * v, s_h = withoutLowWord(ss);
    double t_h = withHighWord(0, ((ix >> 1) | 0x20000000) + 0x00080000 + (k << 18)), t_l = ax - (t_h - bp[k]);
    const double s_l = v * ((u - s_h * t_h) - s_h * t_l);

    // log(ax)
    const double ss2 = ss * ss, r = ss2 * ss2 * (L1 + ss2 * (L2 + ss2 * (L3 + ss2 * (L4 + ss2 * (L5 + ss2 * L6))))) + s_l * (s_h + ss), s2 = s_h * s_h;
    t_h = withoutLowWord(3 + s2 + r);
    t_l = r - ((t_h - 3) - s2);
    const double p = s_h * t_h, q = s_l * t_h + t_l * ss, p_h = withoutLowWord(p + q), p_l = q - (p_h - p);
    const double z_h = cp_h * p_h, z_l = cp_l * p_h + p_l * cp + dp[k].low;

    const double t = n, t1 = withoutLowWord(((z_h + z_l) + dp[k].high) + t);
    return {t1, z_l - (((t1 - t) - dp[k].high) - z_h)};
}

/** 2^(high + low). */
double exp2Of(Split exponent) {
    constexpr double P1 = 1.66666666666666019037e-01, P2 = -2.77777777770155933842e-03, P3 = 6.61375632143793436117e-05, P4 = -1.65339022054652515390e-06, P5 = 4.13813679705723846039e-08,
        lg2 = 6.93147180559945286227e-01, lg2_h = 6.93147182464599609375e-01, lg2_l = -1.90465429995776804525e-09;
    double whole = exponent.high;
    const double sum = exponent.low + exponent.high;
    int n = 0;
    if (std::abs(sum) > .5) { // take off the whole part: halves away from zero
        n = static_cast<int>(sum + (sum < 0 ? -.5 : .5));
        whole -= n;
    }
    const double t = withoutLowWord(exponent.low + whole), u = t * lg2_h, v = (exponent.low - (t - whole)) * lg2 + t * lg2_l;
    const double z = u + v, w = v - (z - u), t2 = z * z, t1 = z - t2 * (P1 + t2 * (P2 + t2 * (P3 + t2 * (P4 + t2 * P5))));
    // fdlibm has (z * t1) / (t1 - 2) - (w + z * w). V8 has moved a bracket, which changes the last bit now and then.
    const double r = (z * t1) / ((t1 - 2) - (w + z * w)), result = 1 - (r - z);
    return withHighWord(result, highWord(result) + n * 0x00100000);
}

} // namespace

double hypot(double x, double z) {
    const double largest = std::max(std::abs(x), std::abs(z));
    if (largest == 0) return 0;
    double sum = 0, compensation = 0; // Kahan's summation: carries along what rounding has lost
    for (const double part : {std::abs(x) / largest, std::abs(z) / largest}) {
        const double summand = part * part - compensation, preliminary = sum + summand;
        compensation = (preliminary - sum) - summand;
        sum = preliminary;
    }
    return std::sqrt(sum) * largest;
}

double sin(double angle) { return sinAfterTurns(angle, 0); }
double cos(double angle) { return sinAfterTurns(angle, 1); }

double atan2(double y, double x) {
    constexpr double pi_lo = 1.2246467991473531772e-16;
    if (y == 0) return std::signbit(x) ? std::copysign(HALF_TURN, y) : y;
    if (x == 0) return std::copysign(HALF_TURN / 2, y);
    const int exponent = (highWord(y) >> 20 & 0x7FF) - (highWord(x) >> 20 & 0x7FF);
    const double angle = exponent > 60 ? HALF_TURN / 2 + .5 * pi_lo : x < 0 && exponent < -60 ? 0 : atanOfPositive(std::abs(y / x));
    return std::copysign(x < 0 ? HALF_TURN - (angle - pi_lo) : angle, y);
}

double pow(double base, double exponent) {
    if (exponent == 0 || base == 1) return 1;
    if (base == 0) return exponent > 0 ? 0 : std::numeric_limits<double>::infinity();
    const Split log = log2Of(base);
    const double y1 = withoutLowWord(exponent);
    return exp2Of({y1 * log.high, (exponent - y1) * log.high + exponent * log.low});
}

} // namespace kombat::math
