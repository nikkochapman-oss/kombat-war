// The mathematics of the rules, written out so that every compiler and processor gives the same last digit.
//
// A battle is played again from its orders on another machine, and compared with JavaScript in the tests. The functions of
// the C++ library may differ in the last bit from one library to the next, and one bit can turn a hit into a miss.
// So these follow V8, the JavaScript engine of Chrome and Node, bit by bit. Everything else that the rules calculate
// (+ - * / and square roots) is exact by the standard, as long as the compiler does not take liberties. Every source file
// of the rules includes this one, so the two safeguards below hold for all of them.
#pragma once

#include <cmath>

#if defined(__FAST_MATH__) || defined(_M_FP_FAST) || defined(_M_FP_CONTRACT)
#error "The rules need exact floating point. In KombatRules.Build.cs set FPSemantics = FPSemanticsMode.Precise;"
#endif

// Where the processor can, Clang joins a multiplication and an addition into one step, which rounds differently.
#if defined(__clang__)
#pragma STDC FP_CONTRACT OFF
#endif

namespace kombat::math {

inline constexpr double HALF_TURN = 3.141592653589793; // pi. Unreal has a macro of that name

/** Length of the vector (x, z). */
double hypot(double x, double z);
double sin(double angle);
double cos(double angle);
double atan2(double y, double x);
/** base to the power of exponent, for a base from 0 up and results that are ordinary numbers. */
double pow(double base, double exponent);

/** The nearest whole number; halves go up, as in JavaScript. */
inline double round(double value) {
    const double up = std::ceil(value);
    return up - .5 > value ? up - 1 : up;
}

} // namespace kombat::math
