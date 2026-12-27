#pragma once
#define FLT_EPSILON 1.192092896e-7F
#define FLT_MAX 3.402823466e+38F
#define FLT_MIN 1.175494351e-38F
extern "C" int _finite(double);
extern "C" __declspec(dllimport) int _isnan(double);
