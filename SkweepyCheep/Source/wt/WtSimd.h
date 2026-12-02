// Skweepy Wavetable: a four-lane float vector, so one instruction does four lanes of work.
// SSE on Intel/AMD, NEON on Apple Silicon and other ARM chips, plain floats anywhere else.
#pragma once

#if defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
 #include <emmintrin.h>
 #define SKWT_SSE 1
#elif defined(__ARM_NEON) || defined(__ARM_NEON__) || defined(_M_ARM64)
 #include <arm_neon.h>
 #define SKWT_NEON 1
#endif

namespace skweepy::wt
{

struct V4
{
#if SKWT_SSE
    __m128 v;
    static V4 load (const float* p)                    { return { _mm_loadu_ps (p) }; }
    static V4 splat (float x)                          { return { _mm_set1_ps (x) }; }
    static V4 set (float a, float b, float c, float d) { return { _mm_setr_ps (a, b, c, d) }; }
    friend V4 operator+ (V4 a, V4 b)                   { return { _mm_add_ps (a.v, b.v) }; }
    friend V4 operator- (V4 a, V4 b)                   { return { _mm_sub_ps (a.v, b.v) }; }
    friend V4 operator* (V4 a, V4 b)                   { return { _mm_mul_ps (a.v, b.v) }; }
    float sum() const
    {
        const __m128 s = _mm_add_ps (v, _mm_movehl_ps (v, v));
        return _mm_cvtss_f32 (_mm_add_ss (s, _mm_shuffle_ps (s, s, 1)));
    }
#elif SKWT_NEON
    float32x4_t v;
    static V4 load (const float* p)                    { return { vld1q_f32 (p) }; }
    static V4 splat (float x)                          { return { vdupq_n_f32 (x) }; }
    static V4 set (float a, float b, float c, float d) { const float t[4] = { a, b, c, d }; return { vld1q_f32 (t) }; }
    friend V4 operator+ (V4 a, V4 b)                   { return { vaddq_f32 (a.v, b.v) }; }
    friend V4 operator- (V4 a, V4 b)                   { return { vsubq_f32 (a.v, b.v) }; }
    friend V4 operator* (V4 a, V4 b)                   { return { vmulq_f32 (a.v, b.v) }; }
    float sum() const
    {
        const float32x2_t s = vadd_f32 (vget_low_f32 (v), vget_high_f32 (v));
        return vget_lane_f32 (vpadd_f32 (s, s), 0);
    }
#else
    float v[4];
    static V4 load (const float* p)                    { return { { p[0], p[1], p[2], p[3] } }; }
    static V4 splat (float x)                          { return { { x, x, x, x } }; }
    static V4 set (float a, float b, float c, float d) { return { { a, b, c, d } }; }
    friend V4 operator+ (V4 a, V4 b)                   { return { { a.v[0] + b.v[0], a.v[1] + b.v[1], a.v[2] + b.v[2], a.v[3] + b.v[3] } }; }
    friend V4 operator- (V4 a, V4 b)                   { return { { a.v[0] - b.v[0], a.v[1] - b.v[1], a.v[2] - b.v[2], a.v[3] - b.v[3] } }; }
    friend V4 operator* (V4 a, V4 b)                   { return { { a.v[0] * b.v[0], a.v[1] * b.v[1], a.v[2] * b.v[2], a.v[3] * b.v[3] } }; }
    float sum() const                                  { return (v[0] + v[1]) + (v[2] + v[3]); }
#endif
};

} // namespace skweepy::wt
