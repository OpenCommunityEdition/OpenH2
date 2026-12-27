#pragma once
extern "C" {
#define MCC_UNARY(fn) double fn(double); float fn##f(float);
#define MCC_BINARY(fn) double fn(double, double); float fn##f(float, float);
MCC_UNARY(fabs)
MCC_UNARY(sqrt)
MCC_UNARY(exp)
MCC_UNARY(log)
MCC_UNARY(log10)
MCC_UNARY(sin)
MCC_UNARY(cos)
MCC_UNARY(tan)
MCC_UNARY(asin)
MCC_UNARY(acos)
MCC_UNARY(atan)
MCC_UNARY(floor)
MCC_UNARY(ceil)
MCC_BINARY(fmod)
MCC_BINARY(pow)
MCC_BINARY(atan2)
#undef MCC_UNARY
#undef MCC_BINARY
}
inline float abs(float f) { return fabsf(f); }
inline double abs(double d) { return fabs(d); }
