// The browser supplies these; everything else compiles to native WebAssembly instructions.
#pragma once
extern "C" { float sinf(float); float cosf(float); float expf(float); float powf(float, float); float logf(float); }
static inline float fabsf(float x) { return __builtin_fabsf(x); }
static inline float sqrtf(float x) { return __builtin_sqrtf(x); }
