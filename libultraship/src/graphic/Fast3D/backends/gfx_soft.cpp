#ifdef USE_SOFTRAST
#include "gfx_soft.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#if defined(__ARM_NEON)
#include <arm_neon.h>
#else
#include <tmmintrin.h>
#endif

namespace Fast {
using namespace Soft;

typedef int16_t s16x8 __attribute__((vector_size(16)));
typedef uint16_t u16x8 __attribute__((vector_size(16)));
typedef int32_t s32x4 __attribute__((vector_size(16)));
typedef float f32x4 __attribute__((vector_size(16)));

#define INL inline __attribute__((always_inline))

#if defined(__ARM_NEON)
static INL s16x8 MulQ(s16x8 a, s16x8 b) { return (s16x8)vqrdmulhq_s16((int16x8_t)a, (int16x8_t)b); }
static INL s16x8 AddS(s16x8 a, s16x8 b) { return (s16x8)vqaddq_s16((int16x8_t)a, (int16x8_t)b); }
static INL s16x8 SubS(s16x8 a, s16x8 b) { return (s16x8)vqsubq_s16((int16x8_t)a, (int16x8_t)b); }
static INL s16x8 Max(s16x8 a, s16x8 b) { return (s16x8)vmaxq_s16((int16x8_t)a, (int16x8_t)b); }
static INL s16x8 Min(s16x8 a, s16x8 b) { return (s16x8)vminq_s16((int16x8_t)a, (int16x8_t)b); }
static INL bool Any(u16x8 m) {
    uint64x2_t v = (uint64x2_t)m;
    return (vgetq_lane_u64(v, 0) | vgetq_lane_u64(v, 1)) != 0;
}
static INL s16x8 Dup(int16_t v) { return (s16x8)vdupq_n_s16(v); }
static INL s32x4 Dup32(int32_t v) { return (s32x4)vdupq_n_s32(v); }
static INL s32x4 Max32(s32x4 a, s32x4 b) { return (s32x4)vmaxq_s32((int32x4_t)a, (int32x4_t)b); }
static INL s32x4 Min32(s32x4 a, s32x4 b) { return (s32x4)vminq_s32((int32x4_t)a, (int32x4_t)b); }
static INL s16x8 HighHalves(s32x4 a, s32x4 b) {
    return (s16x8)vcombine_s16(vshrn_n_s32((int32x4_t)a, 16), vshrn_n_s32((int32x4_t)b, 16));
}
static INL s32x4 ToInt(f32x4 a) { return (s32x4)vcvtq_s32_f32((float32x4_t)a); }
static INL void Unpack8888(const uint32_t* px, s16x8 out[4]) {
    uint8x8x4_t p = vld4_u8((const uint8_t*)px);
    for (int i = 0; i < 4; i++) {
        // 0..255 -> 0..32767
        uint16x8_t w = vshll_n_u8(p.val[i], 7);
        out[i] = (s16x8)vorrq_u16(w, vshrq_n_u16(w, 8));
    }
}
#else
static INL s16x8 MulQ(s16x8 a, s16x8 b) { return (s16x8)_mm_mulhrs_epi16((__m128i)a, (__m128i)b); }
static INL s16x8 AddS(s16x8 a, s16x8 b) { return (s16x8)_mm_adds_epi16((__m128i)a, (__m128i)b); }
static INL s16x8 SubS(s16x8 a, s16x8 b) { return (s16x8)_mm_subs_epi16((__m128i)a, (__m128i)b); }
static INL s16x8 Max(s16x8 a, s16x8 b) { return (s16x8)_mm_max_epi16((__m128i)a, (__m128i)b); }
static INL s16x8 Min(s16x8 a, s16x8 b) { return (s16x8)_mm_min_epi16((__m128i)a, (__m128i)b); }
static INL bool Any(u16x8 m) { return _mm_movemask_epi8((__m128i)m) != 0; }
static INL s16x8 Dup(int16_t v) { return (s16x8)_mm_set1_epi16(v); }
static INL s32x4 Dup32(int32_t v) { return (s32x4)_mm_set1_epi32(v); }
static INL s32x4 Max32(s32x4 a, s32x4 b) { s32x4 m = a > b; return (a & m) | (b & ~m); }
static INL s32x4 Min32(s32x4 a, s32x4 b) { s32x4 m = a < b; return (a & m) | (b & ~m); }
static INL s16x8 HighHalves(s32x4 a, s32x4 b) {
    return (s16x8)_mm_packs_epi32(_mm_srai_epi32((__m128i)a, 16), _mm_srai_epi32((__m128i)b, 16));
}
static INL s32x4 ToInt(f32x4 a) { return (s32x4)_mm_cvttps_epi32((__m128)a); }
static INL void Unpack8888(const uint32_t* px, s16x8 out[4]) {
    const uint8_t* b = (const uint8_t*)px;
    for (int c = 0; c < 4; c++) {
        alignas(16) int16_t t[8];
        for (int i = 0; i < 8; i++) {
            int v = b[i * 4 + c];
            t[i] = (v << 7) | (v >> 1);
        }
        out[c] = *(s16x8*)t;
    }
}
#endif

static INL s16x8 Sel(u16x8 m, s16x8 a, s16x8 b) { return (s16x8)(((u16x8)a & m) | ((u16x8)b & ~m)); }
static INL s16x8 Load(const uint16_t* p) { s16x8 v; memcpy(&v, p, 16); return v; }
static INL void Store(uint16_t* p, s16x8 v) { memcpy(p, &v, 16); }

static uint64_t NowNs() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

// ---------------------------------------------------------------------------------------------------------------------
// Data shared between setup and rasterization

// sRGB transfer function as two small tables: 32 linear segments, and a finer table for the steep dark end
struct GammaTables {
    uint8_t base[32], slope[32], dark[32];
    GammaTables() {
        auto g = [](double x) { return 255.0 * (x < 0.0031308 ? 12.92 * x : 1.055 * std::pow(x, 1 / 2.4) - 0.055); };
        for (int i = 0; i < 32; i++) {
            base[i] = (uint8_t)std::lround(g(i / 32.0));
            slope[i] = (uint8_t)(std::lround(g((i + 1) / 32.0)) - base[i]);
            dark[i] = (uint8_t)std::lround(g((i + 0.5) / 1024.0));
        }
    }
};
static const GammaTables sGamma;
static bool sSrgb = false;

static INL s16x8 ToSrgb(s16x8 v) {
#if defined(__ARM_NEON)
    const uint8x8x4_t base = { { vld1_u8(sGamma.base), vld1_u8(sGamma.base + 8), vld1_u8(sGamma.base + 16), vld1_u8(sGamma.base + 24) } };
    const uint8x8x4_t slope = { { vld1_u8(sGamma.slope), vld1_u8(sGamma.slope + 8), vld1_u8(sGamma.slope + 16), vld1_u8(sGamma.slope + 24) } };
    const uint8x8x4_t dark = { { vld1_u8(sGamma.dark), vld1_u8(sGamma.dark + 8), vld1_u8(sGamma.dark + 16), vld1_u8(sGamma.dark + 24) } };
    const uint16x8_t x = (uint16x8_t)v;
    const uint8x8_t hi = vmovn_u16(vshrq_n_u16(x, 10)), frac = vshrn_n_u16(x, 2);
    uint8x8_t r = vadd_u8(vtbl4_u8(base, hi), vshrn_n_u16(vmull_u8(vtbl4_u8(slope, hi), frac), 8));
    r = vtbx4_u8(r, dark, vqmovn_u16(vshrq_n_u16(x, 5))); // indices above 31 keep r
    const uint16x8_t w = vshll_n_u8(r, 7);
    return (s16x8)vorrq_u16(w, vshrq_n_u16(w, 8));
#else
    for (int i = 0; i < 8; i++) {
        const int x = v[i];
        const int r = x < 1024 ? sGamma.dark[x >> 5] : sGamma.base[x >> 10] + ((sGamma.slope[x >> 10] * ((x >> 2) & 255)) >> 8);
        v[i] = (r << 7) | (r >> 1);
    }
    return v;
#endif
}

enum Src : uint8_t { S_ZERO, S_ONE, S_T0, S_T0A, S_T1, S_T1A, S_COMB, S_NOISE, S_IN0 };
enum Form : uint8_t { F_SINGLE, F_MUL, F_MIX, F_FULL };

} // namespace Fast

namespace Fast {
// Everything the pixel loop needs to know about a shader. Usable as template argument.
struct Desc {
    uint8_t src[2][2][4]; // [cycle][rgb/alpha][A B C D]
    uint8_t form[2][2];
    bool twoCycle;
    bool reads[2]; // textures that are really sampled
    uint8_t numInputs;
    bool alpha, edge, noise, threshold, invisible;
    constexpr bool operator==(const Desc&) const = default;
};
} // namespace Fast

struct Fast::ShaderProgram : Fast::Desc {
    CCFeatures cc;
    bool solid, special; // candidates for the specialized pixel loops
    int texOfs[2], clampOfs[2][2], fogOfs, inOfs[7];
    int stride;
};

namespace Fast {
struct Plane { // value at v0 plus screen space derivatives
    float v, dx, dy;
};
struct Plane4 {
    f32x4 v, dx, dy;
};

struct State {
    const ShaderProgram* prog;
    TexData tex[2];
    int32_t clampMax[2][2]; // highest texel allowed by shader clamping, -1 if unused
    uint8_t cm[2][2];
    int16_t x0, y0, x1, y1; // scissor, top left origin
    bool zTest, zWrite, decal, blend;
};

enum : uint8_t { T_AFFINE = 1, T_FOG = 2, T_FOGCONST = 4 };

struct alignas(16) Tri {
    uint32_t state;
    int16_t y0, y1; // [y0, y1)
    int16_t yMid;
    bool longLeft;
    uint8_t flags;
    uint8_t varying; // bit per input
    float ox, oy;
    float xl, ml;             // long edge
    float xa, ya, ma, xb, yb, mb; // short edges
    Plane z, w, uv[2][2];
    Plane fog;
    s16x8 fogColor;     // r g b fogconst
    uint32_t inputs;    // index into Frame::planes (varying: v,dx,dy ; constant: v only)
};

struct Soft::Frame {
    std::vector<State> states;
    std::vector<Tri> tris;
    std::vector<Plane4> planes;
    std::vector<uint32_t> bins[64];
    std::vector<uint32_t*> retired;
    uint16_t* color = nullptr;
    bool ownColor = false;
    std::atomic<int> next{ 0 };
    std::atomic<int> done{ 0 };
    int numBands = 0, w = 0, h = 0, stride = 0;
    uint32_t seed = 0;

    void Reset() {
        states.clear();
        tris.clear();
        planes.clear();
        for (auto& b : bins) {
            b.clear();
        }
        for (auto* p : retired) {
            free(p);
        }
        retired.clear();
    }
};

static PresentFn sPresent = nullptr;
static uint16_t* sColorBuffers[2] = {};
static Stats sStats;
static std::atomic<uint64_t> sRasterNs{ 0 };
void Soft::SetPresentCallback(PresentFn fn) { sPresent = fn; }
void Soft::SetColorBuffers(uint16_t* a, uint16_t* b) { sColorBuffers[0] = a; sColorBuffers[1] = b; }
Stats Soft::TakeStats() {
    Stats s = sStats;
    s.rasterNs = sRasterNs.exchange(0);
    sStats = {};
    return s;
}

// ---------------------------------------------------------------------------------------------------------------------
// Rasterizer

static const s16x8 kRamp = { 0, 1, 2, 3, 4, 5, 6, 7 };
static const s32x4 kRampLo = { 0, 1, 2, 3 }, kRampHi = { 4, 5, 6, 7 };
static const u16x8 kLaneMask[9] = {
    { 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0xFFFF, 0, 0, 0, 0, 0, 0, 0 },
    { 0xFFFF, 0xFFFF, 0, 0, 0, 0, 0, 0 },
    { 0xFFFF, 0xFFFF, 0xFFFF, 0, 0, 0, 0, 0 },
    { 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0, 0, 0, 0 },
    { 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0, 0, 0 },
    { 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0, 0 },
    { 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0 },
    { 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF },
};

static INL int32_t FixClamp(float v) { // texel coordinate to 16.16
    return (int32_t)(std::min(std::max(v, -32000.0f), 32000.0f) * 65536.0f);
}

// Scalar wrap for textures whose size is not a power of two
static int WrapSlow(int s, int size, int cm) {
    if (cm & G_TX_CLAMP) {
        return std::clamp(s, 0, size - 1);
    }
    if (cm & G_TX_MIRROR) {
        int m = s % (size * 2);
        if (m < 0) {
            m += size * 2;
        }
        return m < size ? m : size * 2 - 1 - m;
    }
    int m = s % size;
    return m < 0 ? m + size : m;
}

static INL s32x4 Wrap(s32x4 s, int size, uint8_t cm, int32_t clampMax) {
    const s32x4 zero = Dup32(0);
    if (clampMax >= 0) {
        s = Min32(Max32(s, zero), Dup32(clampMax));
    }
    if (cm & G_TX_CLAMP) {
        return Min32(Max32(s, zero), Dup32(size - 1));
    }
    if (cm & G_TX_MIRROR) {
        s32x4 flip = (s32x4)((s & Dup32(size)) != zero);
        s ^= flip;
    }
    return s & Dup32(size - 1);
}

static INL void Sample(const State& st, int t, int32_t s0, int32_t t0, int32_t ds, int32_t dt, s16x8 out[4]) {
    const TexData& tex = st.tex[t];
    s32x4 sl = (Dup32(s0) + Dup32(ds) * kRampLo) >> 16, sh = (Dup32(s0) + Dup32(ds) * kRampHi) >> 16;
    s32x4 tl = (Dup32(t0) + Dup32(dt) * kRampLo) >> 16, th = (Dup32(t0) + Dup32(dt) * kRampHi) >> 16;
    alignas(16) uint32_t px[8];
    const uint32_t* data = tex.texels;
    const int w = tex.w, h = tex.h;
    const bool pot = !(w & (w - 1)) && !(h & (h - 1));
    if (pot || ((st.cm[t][0] & st.cm[t][1]) & G_TX_CLAMP)) {
        s32x4 il = Wrap(tl, h, st.cm[t][1], st.clampMax[t][1]) * Dup32(w) + Wrap(sl, w, st.cm[t][0], st.clampMax[t][0]);
        s32x4 ih = Wrap(th, h, st.cm[t][1], st.clampMax[t][1]) * Dup32(w) + Wrap(sh, w, st.cm[t][0], st.clampMax[t][0]);
        px[0] = data[il[0]]; px[1] = data[il[1]]; px[2] = data[il[2]]; px[3] = data[il[3]];
        px[4] = data[ih[0]]; px[5] = data[ih[1]]; px[6] = data[ih[2]]; px[7] = data[ih[3]];
    } else {
        for (int i = 0; i < 8; i++) {
            int s = i < 4 ? sl[i] : sh[i - 4], v = i < 4 ? tl[i] : th[i - 4];
            if (st.clampMax[t][0] >= 0) {
                s = std::clamp(s, 0, st.clampMax[t][0]);
            }
            if (st.clampMax[t][1] >= 0) {
                v = std::clamp(v, 0, st.clampMax[t][1]);
            }
            px[i] = data[WrapSlow(v, h, st.cm[t][1]) * w + WrapSlow(s, w, st.cm[t][0])];
        }
    }
    Unpack8888(px, out);
}

static INL s16x8 Combine(uint8_t form, s16x8 a, s16x8 b, s16x8 c, s16x8 d) {
    switch (form) {
        case F_SINGLE:
            return d;
        case F_MUL:
            return MulQ(a, c);
        case F_MIX:
        default:
            return AddS(MulQ(SubS(a, b), c), d);
    }
}

struct InputSpan {
    f32x4 v, step8;
    s16x8 step[4];
};

#ifdef SOFT_PROFILE
#include <cstdio>
// Counts the blocks of 8 pixels per shader and state
struct Profile {
    std::mutex mutex;
    std::map<std::pair<const ShaderProgram*, int>, uint64_t> blocks;
    void Add(const ShaderProgram* p, int state, uint64_t n) {
        std::lock_guard<std::mutex> lk(mutex);
        blocks[{ p, state }] += n;
    }
    void Print() {
        for (const auto& [k, n] : blocks) {
            const ShaderProgram& p = *k.first;
            fprintf(stderr, "[prof] %llu fog%d blend%d affine%d zt%d zw%d |in%d a%d edge%d noise%d thr%d inv%d 2c%d t%d%d", (unsigned long long)n,
                    k.second & 1, k.second >> 1 & 1, k.second >> 2 & 1, k.second >> 3 & 1, k.second >> 4 & 1, p.cc.numInputs, p.cc.opt_alpha,
                    p.cc.opt_texture_edge, p.cc.opt_noise, p.cc.opt_alpha_threshold, p.cc.opt_invisible, p.twoCycle, p.reads[0], p.reads[1]);
            for (int c = 0; c <= p.twoCycle; c++) {
                for (int h = 0; h < 2; h++) {
                    fprintf(stderr, " %d:%d,%d,%d,%d", p.form[c][h], p.src[c][h][0], p.src[c][h][1], p.src[c][h][2], p.src[c][h][3]);
                }
            }
            fprintf(stderr, "\n");
        }
    }
};
static Profile sProfile;
#endif

struct Mode {
    bool fog, blend, affine, zTest, zWrite;
    constexpr bool operator==(const Mode&) const = default;
};

// With constant d and m the compiler removes everything that a shader does not need
static INL void RasterBody(const Frame& fr, const Tri& tr, int by0, int by1, uint16_t* zband, uint32_t& rng,
                           const Desc d, const Mode m) {
    const State& st = fr.states[tr.state];
    const int yStart = std::max<int>(tr.y0, by0), yEnd = std::min<int>(tr.y1, by1);
    const int numInputs = d.numInputs;
    const Plane4* planes = fr.planes.data() + tr.inputs;
    const s16x8 one = Dup(32767), zero = Dup(0);

    s16x8 in[kMaxInputs][4];
    InputSpan isp[kMaxInputs];
    const Plane4* inPlane[kMaxInputs];
    for (int i = 0; i < numInputs; i++) {
        inPlane[i] = planes;
        if (tr.varying & (1 << i)) {
            const f32x4 stepF = planes[1].v;
            isp[i].step8 = stepF * 8.0f;
            for (int c = 0; c < 4; c++) {
                isp[i].step[c] = Dup((int16_t)std::clamp(stepF[c], -32767.0f, 32767.0f)) * kRamp;
            }
            planes += 3;
        } else {
            for (int c = 0; c < 4; c++) {
                in[i][c] = Dup((int16_t)planes[0].v[c]);
            }
            planes += 1;
        }
    }

    const bool fogOn = m.fog, fogConst = tr.flags & T_FOGCONST;
    s16x8 fogV = Dup(tr.fogColor[3]);
    const s16x8 fogC[3] = { Dup(tr.fogColor[0]), Dup(tr.fogColor[1]), Dup(tr.fogColor[2]) };
    const s16x8 fogStep = Dup((int16_t)std::clamp(tr.fog.dx, -32767.0f, 32767.0f)) * kRamp;
    const bool useAlpha = d.alpha;
    const bool affine = m.affine;
    const bool anyTex = d.reads[0] || d.reads[1];
    const bool zAny = m.zTest || m.zWrite;
    // 1.0 in depth is 65535 << 14
    const float zScale = 65535.0f * 16384.0f;
    const int32_t dz = (int32_t)std::clamp(tr.z.dx * zScale, -1.0e9f, 1.0e9f);
    const s32x4 dzLo = Dup32(dz) * kRampLo, dzHi = Dup32(dz) * kRampHi;
    float zBias = 0;
    if (st.decal) {
        zBias = -2.0f * std::max(std::fabs(tr.z.dx), std::fabs(tr.z.dy)) - 2.0f / 65535.0f;
    }

#ifdef SOFT_PROFILE
    uint64_t profBlocks = 0;
#endif
    for (int y = yStart; y < yEnd; y++) {
        const float fy = y + 0.5f;
        const float xLong = tr.xl + (fy - tr.oy) * tr.ml;
        const float xShort = y < tr.yMid ? tr.xa + (fy - tr.ya) * tr.ma : tr.xb + (fy - tr.yb) * tr.mb;
        const float fl = tr.longLeft ? xLong : xShort, frr = tr.longLeft ? xShort : xLong;
        const int x0 = std::max<int>(st.x0, (int)std::ceil(std::max(fl, -1.0f) - 0.5f));
        const int x1 = std::min<int>(st.x1, (int)std::ceil(std::min(frr, 10000.0f) - 0.5f));
        if (x0 >= x1) {
            continue;
        }
#ifdef SOFT_PROFILE
        profBlocks += (x1 - x0 + 7) >> 3;
#endif
        const float rx = x0 + 0.5f - tr.ox, ry = fy - tr.oy;
        float z = tr.z.v + rx * tr.z.dx + ry * tr.z.dy + zBias;
        float w = tr.w.v + rx * tr.w.dx + ry * tr.w.dy;
        float u[2], v[2];
        int32_t us[2] = {}, vs[2] = {};
        float iw = affine ? 1.0f : 1.0f / w;
        for (int t = 0; anyTex && t < 2; t++) {
            if (!d.reads[t]) {
                continue;
            }
            u[t] = tr.uv[t][0].v + rx * tr.uv[t][0].dx + ry * tr.uv[t][0].dy;
            v[t] = tr.uv[t][1].v + rx * tr.uv[t][1].dx + ry * tr.uv[t][1].dy;
            us[t] = FixClamp(u[t] * iw);
            vs[t] = FixClamp(v[t] * iw);
        }
        for (int i = 0; i < numInputs; i++) {
            if (tr.varying & (1 << i)) {
                isp[i].v = inPlane[i][0].v + inPlane[i][1].v * rx + inPlane[i][2].v * ry;
            }
        }
        float fog = fogOn && !fogConst ? tr.fog.v + rx * tr.fog.dx + ry * tr.fog.dy : 0;

        uint16_t* cp = fr.color + (size_t)y * fr.stride + x0;
        uint16_t* zp = zband + (size_t)(y - by0) * fr.stride + x0;
        for (int n = x1 - x0; n > 0; n -= 8, cp += 8, zp += 8) {
            u16x8 mask = kLaneMask[std::min(n, 8)];
            s16x8 zv = zero;
            if (zAny) {
                const s32x4 zb = Dup32((int32_t)(std::min(std::max(z, 0.0f), 1.0f) * zScale));
                const s32x4 zMax = Dup32(0x3FFFC000);
                s32x4 lo = Min32(Max32(zb + dzLo, Dup32(0)), zMax) << 2, hi = Min32(Max32(zb + dzHi, Dup32(0)), zMax) << 2;
                zv = HighHalves((s32x4)lo, (s32x4)hi);
                if (m.zTest) {
                    const u16x8 zo = (u16x8)Load(zp), zn = (u16x8)zv;
                    mask &= st.decal ? (u16x8)(zn <= zo) : (u16x8)(zn < zo);
                }
            }
            const bool more = n > 8;
            int32_t us1[2], vs1[2];
            if (anyTex) {
                // perspective correct every 8 pixels, affine in between
                if (!affine) {
                    const float k = more ? 8.0f : (float)std::max(n - 1, 1);
                    const float iw1 = 1.0f / (w + tr.w.dx * k);
                    for (int t = 0; t < 2; t++) {
                        if (d.reads[t]) {
                            us1[t] = FixClamp((u[t] + tr.uv[t][0].dx * k) * iw1);
                            vs1[t] = FixClamp((v[t] + tr.uv[t][1].dx * k) * iw1);
                        }
                    }
                }
            }
            if (Any(mask)) {
                s16x8 texel[2][4];
                for (int t = 0; anyTex && t < 2; t++) {
                    if (!d.reads[t]) {
                        continue;
                    }
                    int32_t ds, dt;
                    if (affine) {
                        ds = (int32_t)(tr.uv[t][0].dx * 65536.0f);
                        dt = (int32_t)(tr.uv[t][1].dx * 65536.0f);
                    } else if (more) {
                        ds = (us1[t] - us[t]) >> 3;
                        dt = (vs1[t] - vs[t]) >> 3;
                    } else {
                        const int k = std::max(n - 1, 1);
                        ds = (us1[t] - us[t]) / k;
                        dt = (vs1[t] - vs[t]) / k;
                    }
                    Sample(st, t, us[t], vs[t], ds, dt, texel[t]);
                }
                for (int i = 0; i < numInputs; i++) {
                    if (tr.varying & (1 << i)) {
                        const s32x4 iv = ToInt(isp[i].v);
                        const s16x8 lim = Dup(16383);
                        for (int c = 0; c < (useAlpha ? 4 : 3); c++) {
                            s16x8 q = Dup((int16_t)iv[c]) + isp[i].step[c];
                            q = Min(Max(q, zero), lim);
                            in[i][c] = q + q;
                        }
                    }
                }
                s16x8 noise = zero;
                if (d.noise) {
                    alignas(16) uint16_t r[8];
                    for (auto& e : r) {
                        rng ^= rng << 13;
                        rng ^= rng >> 17;
                        rng ^= rng << 5;
                        e = rng & 0x7FFF;
                    }
                    noise = Load(r);
                }
                s16x8 comb[4] = { zero, zero, zero, one };
                for (int cyc = 0; cyc <= (d.twoCycle ? 1 : 0); cyc++) {
                    s16x8 res[4];
                    const uint8_t* s = d.src[cyc][0];
                    const uint8_t form = d.form[cyc][0];
                    auto fetch = [&](uint8_t src, int c) -> s16x8 {
                        switch (src) {
                            case S_ZERO: return zero;
                            case S_ONE: return one;
                            case S_T0: return texel[0][c];
                            case S_T0A: return texel[0][3];
                            case S_T1: return texel[1][c];
                            case S_T1A: return texel[1][3];
                            case S_COMB: return comb[c];
                            case S_NOISE: return noise;
                            default: return in[src - S_IN0][c];
                        }
                    };
                    for (int c = 0; c < 3; c++) {
                        switch (form) {
                            case F_SINGLE: res[c] = fetch(s[3], c); break;
                            case F_MUL: res[c] = MulQ(fetch(s[0], c), fetch(s[2], c)); break;
                            default: res[c] = Combine(form, fetch(s[0], c), fetch(s[1], c), fetch(s[2], c), fetch(s[3], c));
                        }
                    }
                    if (useAlpha) {
                        s = d.src[cyc][1];
                        res[3] = Combine(d.form[cyc][1], fetch(s[0], 3), fetch(s[1], 3), fetch(s[2], 3), fetch(s[3], 3));
                    } else {
                        res[3] = one;
                    }
                    memcpy(comb, res, sizeof(comb));
                }
                for (int c = 0; c < 4; c++) {
                    comb[c] = Max(comb[c], zero);
                }
                if (fogOn) {
                    if (!fogConst) {
                        s16x8 q = Dup((int16_t)fog) + fogStep;
                        q = Min(Max(q, zero), Dup(16383));
                        fogV = q + q;
                    }
                    for (int c = 0; c < 3; c++) {
                        comb[c] = AddS(comb[c], MulQ(SubS(fogC[c], comb[c]), fogV));
                    }
                }
                if (useAlpha) {
                    if (d.edge) {
                        mask &= (u16x8)(comb[3] > Dup(6226)); // 0.19
                        comb[3] = one;
                    }
                    if (d.noise) {
                        mask &= (u16x8)(comb[3] > noise);
                    }
                    if (d.threshold) {
                        mask &= (u16x8)(comb[3] >= Dup(1024)); // 8 / 256
                    }
                }
                if (Any(mask)) {
                    const s16x8 dst = Load(cp);
                    if (!d.invisible) {
                        if (sSrgb) {
                            for (int c = 0; c < 3; c++) {
                                comb[c] = ToSrgb(comb[c]);
                            }
                        }
                        if (m.blend) {
                            const u16x8 du = (u16x8)dst;
                            s16x8 dr = (s16x8)((du >> 1) & 0x7C00), dg = (s16x8)((du << 4) & 0x7E00),
                                  db = (s16x8)((du << 10) & 0x7C00);
                            dr |= dr >> 5; dg |= dg >> 6; db |= db >> 5;
                            comb[0] = AddS(dr, MulQ(SubS(comb[0], dr), comb[3]));
                            comb[1] = AddS(dg, MulQ(SubS(comb[1], dg), comb[3]));
                            comb[2] = AddS(db, MulQ(SubS(comb[2], db), comb[3]));
                        }
                        const u16x8 r = (u16x8)comb[0], g = (u16x8)comb[1], b = (u16x8)comb[2];
                        const u16x8 out = ((r << 1) & 0xF800) | ((g >> 4) & 0x07E0) | (b >> 10);
                        Store(cp, Sel(mask, (s16x8)out, dst));
                    }
                    if (m.zWrite) {
                        Store(zp, Sel(mask, zv, Load(zp)));
                    }
                }
            }
            z += tr.z.dx * 8.0f;
            if (anyTex) {
                for (int t = 0; t < 2; t++) {
                    if (!d.reads[t]) {
                        continue;
                    }
                    if (affine) {
                        us[t] += (int32_t)(tr.uv[t][0].dx * 524288.0f);
                        vs[t] += (int32_t)(tr.uv[t][1].dx * 524288.0f);
                    } else {
                        u[t] += tr.uv[t][0].dx * 8.0f;
                        v[t] += tr.uv[t][1].dx * 8.0f;
                        us[t] = us1[t];
                        vs[t] = vs1[t];
                    }
                }
                w += tr.w.dx * 8.0f;
            }
            for (int i = 0; i < numInputs; i++) {
                if (tr.varying & (1 << i)) {
                    isp[i].v += isp[i].step8;
                }
            }
            fog += tr.fog.dx * 8.0f;
        }
    }
#ifdef SOFT_PROFILE
    sProfile.Add(st.prog, fogOn | m.blend << 1 | affine << 2 | m.zTest << 3 | m.zWrite << 4, profBlocks);
#endif
}

template <Desc D, Mode M>
static void RasterSpecial(const Frame& fr, const Tri& tr, int by0, int by1, uint16_t* zband, uint32_t& rng) {
    RasterBody(fr, tr, by0, by1, zband, rng, D, M);
}

// Constant color without depth or blending: clears and backgrounds, about a third of all pixels
static void RasterSolid(const Frame& fr, const Tri& tr, int by0, int by1) {
    const State& st = fr.states[tr.state];
    const f32x4 v = fr.planes[tr.inputs].v;
    s16x8 c[3] = { Dup((int16_t)v[0]), Dup((int16_t)v[1]), Dup((int16_t)v[2]) };
    if (sSrgb) {
        for (auto& e : c) {
            e = ToSrgb(e);
        }
    }
    const u16x8 packed = (((u16x8)c[0] << 1) & 0xF800) | (((u16x8)c[1] >> 4) & 0x07E0) | ((u16x8)c[2] >> 10);
    const int yStart = std::max<int>(tr.y0, by0), yEnd = std::min<int>(tr.y1, by1);
    for (int y = yStart; y < yEnd; y++) {
        const float fy = y + 0.5f;
        const float xLong = tr.xl + (fy - tr.oy) * tr.ml;
        const float xShort = y < tr.yMid ? tr.xa + (fy - tr.ya) * tr.ma : tr.xb + (fy - tr.yb) * tr.mb;
        const float fl = tr.longLeft ? xLong : xShort, frr = tr.longLeft ? xShort : xLong;
        const int x0 = std::max<int>(st.x0, (int)std::ceil(std::max(fl, -1.0f) - 0.5f));
        const int x1 = std::min<int>(st.x1, (int)std::ceil(std::min(frr, 10000.0f) - 0.5f));
        if (x0 < x1) {
            std::fill(fr.color + (size_t)y * fr.stride + x0, fr.color + (size_t)y * fr.stride + x1, packed[0]);
        }
    }
}

// The combiners that cover nearly the whole screen in practice (measured over several levels)
constexpr uint8_t I0 = S_IN0, I1 = S_IN0 + 1;
constexpr Desc MakeDesc(uint8_t formRgb, std::array<uint8_t, 4> rgb, uint8_t formA, std::array<uint8_t, 4> a, bool tex, uint8_t inputs, bool alpha) {
    Desc d{};
    d.form[0][0] = formRgb;
    d.form[0][1] = formA;
    for (int i = 0; i < 4; i++) {
        d.src[0][0][i] = rgb[i];
        d.src[0][1][i] = a[i];
    }
    d.reads[0] = tex;
    d.numInputs = inputs;
    d.alpha = alpha;
    return d;
}
constexpr Desc kSolid = MakeDesc(F_SINGLE, { 0, 0, 0, I0 }, 0, {}, false, 1, false);
constexpr Desc kTexture = MakeDesc(F_SINGLE, { 0, 0, 0, S_T0 }, 0, {}, true, 0, false);
constexpr Desc kModulate = MakeDesc(F_MUL, { S_T0, 0, I0, 0 }, 0, {}, true, 1, false);
constexpr Desc kModulateA = MakeDesc(F_MUL, { S_T0, 0, I0, 0 }, F_MUL, { S_T0, 0, I0, 0 }, true, 1, true);
constexpr Desc kSolidA = MakeDesc(F_SINGLE, { 0, 0, 0, I0 }, F_SINGLE, { 0, 0, 0, I0 }, false, 1, true);
constexpr Desc kMixMixA = MakeDesc(F_MIX, { I0, I1, S_T0, I1 }, F_MIX, { I0, I1, S_T0, I1 }, true, 2, true);
constexpr Desc kMixModA = MakeDesc(F_MIX, { I0, I1, S_T0, I1 }, F_MUL, { S_T0, 0, I0, 0 }, true, 2, true);
constexpr Desc kTextureA = MakeDesc(F_SINGLE, { 0, 0, 0, S_T0 }, F_SINGLE, { 0, 0, 0, S_T0 }, true, 0, true);

struct Special {
    Desc desc;
    Mode mode;
    void (*fn)(const Frame&, const Tri&, int, int, uint16_t*, uint32_t&);
};
#define SPECIAL(D, ...) { D, Mode{ __VA_ARGS__ }, RasterSpecial<D, Mode{ __VA_ARGS__ }> }
static const Special kSpecials[] = {
    // fog, blend, affine, zTest, zWrite
    SPECIAL(kTexture, false, false, true, false, false),
    SPECIAL(kModulate, false, false, false, true, true),
    SPECIAL(kModulate, true, false, false, true, true),
    SPECIAL(kModulate, false, false, true, true, true),
    SPECIAL(kModulate, true, false, true, true, true),
    SPECIAL(kModulateA, false, true, true, true, false),
    SPECIAL(kModulateA, false, true, true, false, false),
    SPECIAL(kModulateA, false, true, false, true, false),
    SPECIAL(kSolidA, false, true, false, false, false),
    SPECIAL(kMixMixA, false, true, true, true, false),
    SPECIAL(kMixModA, false, true, true, true, false),
    SPECIAL(kMixModA, false, true, false, true, false),
    SPECIAL(kTextureA, false, true, true, false, false),
};

static void RasterTri(const Frame& fr, const Tri& tr, int by0, int by1, uint16_t* zband, uint32_t& rng) {
    const State& st = fr.states[tr.state];
    const ShaderProgram& pg = *st.prog;
    const Mode m = { (tr.flags & T_FOG) != 0, st.blend && pg.alpha && !pg.edge, (tr.flags & T_AFFINE) != 0, st.zTest, st.zWrite };
    if (pg.solid && !m.fog && !m.zTest && !m.zWrite && !tr.varying) {
        RasterSolid(fr, tr, by0, by1);
        return;
    }
    if (pg.special) {
        for (const auto& s : kSpecials) {
            if (s.mode == m && s.desc == static_cast<const Desc&>(pg)) {
                s.fn(fr, tr, by0, by1, zband, rng);
                return;
            }
        }
    }
    RasterBody(fr, tr, by0, by1, zband, rng, pg, m);
}

// Returns true if this call completed the last band.
static bool RunBands(Frame& fr) {
    thread_local std::vector<uint16_t> zband;
    zband.resize((size_t)fr.stride * kBandHeight + 16);
    bool last = false;
    for (;;) {
        const int b = fr.next.fetch_add(1);
        if (b >= fr.numBands) {
            break;
        }
        const uint64_t t0 = NowNs();
        const int y0 = b * kBandHeight, y1 = std::min(fr.h, y0 + kBandHeight);
        memset(zband.data(), 0xFF, zband.size() * 2);
        memset(fr.color + (size_t)y0 * fr.stride, 0, (size_t)(y1 - y0) * fr.stride * 2);
        uint32_t rng = 0x9E3779B9u ^ (fr.seed * 7919u + b * 104729u + 1);
        for (uint32_t i : fr.bins[b]) {
            RasterTri(fr, fr.tris[i], y0, y1, zband.data(), rng);
        }
        sRasterNs += NowNs() - t0;
        if (fr.done.fetch_add(1) + 1 == fr.numBands) {
            last = true;
        }
    }
    return last;
}

void GfxRenderingAPISoft::WorkerMain() {
    for (;;) {
        Frame* fr;
        {
            std::unique_lock<std::mutex> lk(mMutex);
            mCvWork.wait(lk, [&] { return mQuit || (mPending && mPending->next.load() < mPending->numBands); });
            if (mQuit) {
                return;
            }
            fr = mPending;
        }
        if (RunBands(*fr)) {
            if (sPresent) {
                sPresent(fr->color, fr->w, fr->h, fr->stride);
            }
            std::lock_guard<std::mutex> lk(mMutex);
            mPending = nullptr;
            mCvDone.notify_all();
        }
    }
}

void GfxRenderingAPISoft::HelpUntilDone() {
    Frame* fr;
    {
        std::lock_guard<std::mutex> lk(mMutex);
        fr = mPending;
    }
    if (!fr) {
        return;
    }
    if (RunBands(*fr)) {
        if (sPresent) {
            sPresent(fr->color, fr->w, fr->h, fr->stride);
        }
        std::lock_guard<std::mutex> lk(mMutex);
        mPending = nullptr;
        return;
    }
    const uint64_t t0 = NowNs();
    std::unique_lock<std::mutex> lk(mMutex);
    mCvDone.wait(lk, [&] { return mPending == nullptr; });
    sStats.waitNs += NowNs() - t0;
}

// ---------------------------------------------------------------------------------------------------------------------
// Triangle setup

uint32_t GfxRenderingAPISoft::CurrentState() {
    Frame& fr = *mFrames[mBuild];
    State s{};
    s.prog = mShader;
    for (int t = 0; t < 2; t++) {
        s.clampMax[t][0] = s.clampMax[t][1] = -1;
        if (mShader->reads[t] && mSelected[t] < mTextures.size()) {
            const Tex& tx = mTextures[mSelected[t]];
            s.tex[t] = tx.data;
            s.cm[t][0] = tx.cms;
            s.cm[t][1] = tx.cmt;
        }
        if (!s.tex[t].texels) {
            static uint32_t dummy = 0;
            s.tex[t] = { &dummy, 1, 1 };
        }
    }
    s.x0 = std::clamp(mSc[0], 0, mWidth);
    s.x1 = std::clamp(mSc[0] + mSc[2], 0, mWidth);
    s.y0 = std::clamp(mHeight - (mSc[1] + mSc[3]), 0, mHeight);
    s.y1 = std::clamp(mHeight - mSc[1], 0, mHeight);
    s.zTest = mCurrentDepthTest;
    s.zWrite = mCurrentDepthMask;
    s.decal = mCurrentZmodeDecal;
    s.blend = mUseAlpha;
    fr.states.push_back(s);
    return fr.states.size() - 1;
}

void GfxRenderingAPISoft::EmitTriangle(const float* a, const float* b, const float* c, uint32_t stateIdx) {
    Frame& fr = *mFrames[mBuild];
    const State& st = fr.states[stateIdx];
    const ShaderProgram& pg = *mShader;
    const float* vtx[3] = { a, b, c };
    float sx[3], sy[3], iw[3];
    for (int i = 0; i < 3; i++) {
        iw[i] = 1.0f / vtx[i][3];
        sx[i] = mVpX + (vtx[i][0] * iw[i] + 1.0f) * 0.5f * mVpW;
        sy[i] = mHeight - (mVpY + (vtx[i][1] * iw[i] + 1.0f) * 0.5f * mVpH);
    }
    const float minX = std::min({ sx[0], sx[1], sx[2] }), maxX = std::max({ sx[0], sx[1], sx[2] });
    if (!(maxX > st.x0) || !(minX < st.x1)) {
        return;
    }
    int o[3] = { 0, 1, 2 };
    if (sy[o[0]] > sy[o[1]]) std::swap(o[0], o[1]);
    if (sy[o[1]] > sy[o[2]]) std::swap(o[1], o[2]);
    if (sy[o[0]] > sy[o[1]]) std::swap(o[0], o[1]);
    const float x0 = sx[o[0]], y0 = sy[o[0]], x1 = sx[o[1]], y1 = sy[o[1]], x2 = sx[o[2]], y2 = sy[o[2]];
    const int iy0 = std::max<int>(st.y0, (int)std::ceil(std::max(y0, -1.0f) - 0.5f));
    const int iy2 = std::min<int>(st.y1, (int)std::ceil(std::min(y2, 10000.0f) - 0.5f));
    if (iy0 >= iy2) {
        return;
    }
    const float ax = x1 - x0, ay = y1 - y0, bx = x2 - x0, by = y2 - y0;
    const float area = ax * by - bx * ay;
    if (!(std::fabs(area) > 1e-4f)) {
        return;
    }
    const float inv = 1.0f / area;

    Tri tr;
    tr.state = stateIdx;
    tr.y0 = iy0;
    tr.y1 = iy2;
    tr.yMid = (int)std::ceil(std::clamp(y1, -1.0f, 10000.0f) - 0.5f);
    tr.longLeft = area > 0;
    tr.ox = x0;
    tr.oy = y0;
    tr.xl = x0;
    tr.ml = bx / by;
    tr.xa = x0;
    tr.ya = y0;
    tr.ma = ay > 0 ? ax / ay : 0;
    tr.xb = x1;
    tr.yb = y1;
    tr.mb = y2 > y1 ? (x2 - x1) / (y2 - y1) : 0;
    tr.flags = 0;
    tr.varying = 0;
    const float *p0 = vtx[o[0]], *p1 = vtx[o[1]], *p2 = vtx[o[2]];
    const float w0 = iw[o[0]], w1 = iw[o[1]], w2 = iw[o[2]];
    auto plane = [&](float v0, float v1, float v2) {
        const float d1 = v1 - v0, d2 = v2 - v0;
        return Plane{ v0, (d1 * by - d2 * ay) * inv, (d2 * ax - d1 * bx) * inv };
    };
    tr.z = plane(p0[2] * w0, p1[2] * w1, p2[2] * w2);
    if (pg.reads[0] || pg.reads[1]) {
        const float wMin = std::min({ w0, w1, w2 }), wMax = std::max({ w0, w1, w2 });
        const bool affine = wMax - wMin <= wMax * 0.002f;
        if (affine) {
            tr.flags |= T_AFFINE;
            tr.w = { 1, 0, 0 };
        } else {
            tr.w = plane(w0, w1, w2);
        }
        for (int t = 0; t < 2; t++) {
            if (!pg.reads[t]) {
                continue;
            }
            const float dim[2] = { (float)st.tex[t].w, (float)st.tex[t].h };
            for (int k = 0; k < 2; k++) {
                const int of = pg.texOfs[t] + k;
                if (affine) {
                    tr.uv[t][k] = plane(p0[of] * dim[k], p1[of] * dim[k], p2[of] * dim[k]);
                } else {
                    tr.uv[t][k] = plane(p0[of] * dim[k] * w0, p1[of] * dim[k] * w1, p2[of] * dim[k] * w2);
                }
            }
        }
    }
    tr.fog = { 0, 0, 0 };
    if (pg.fogOfs >= 0) {
        const int f = pg.fogOfs;
        const float f0 = p0[f + 3], f1 = p1[f + 3], f2 = p2[f + 3];
        if (f0 > 0.002f || f1 > 0.002f || f2 > 0.002f) {
            tr.flags |= T_FOG;
            tr.fogColor = Dup(0);
            for (int k = 0; k < 3; k++) {
                tr.fogColor[k] = (int16_t)(p0[f + k] * 32767.0f);
            }
            if (std::fabs(f0 - f1) < 0.004f && std::fabs(f0 - f2) < 0.004f) {
                tr.flags |= T_FOGCONST;
                tr.fogColor[3] = (int16_t)(std::clamp(f0, 0.0f, 1.0f) * 32767.0f);
            } else {
                tr.fog = plane(f0 * 16383.0f, f1 * 16383.0f, f2 * 16383.0f);
            }
        }
    }
    tr.inputs = fr.planes.size();
    const int nc = pg.cc.opt_alpha ? 4 : 3;
    for (int i = 0; i < std::min(pg.cc.numInputs, kMaxInputs); i++) {
        const float *i0 = p0 + pg.inOfs[i], *i1 = p1 + pg.inOfs[i], *i2 = p2 + pg.inOfs[i];
        const f32x4 v0 = { i0[0], i0[1], i0[2], nc == 4 ? i0[3] : 1.0f };
        const f32x4 v1 = { i1[0], i1[1], i1[2], nc == 4 ? i1[3] : 1.0f };
        const f32x4 v2 = { i2[0], i2[1], i2[2], nc == 4 ? i2[3] : 1.0f };
        if (!memcmp(&v0, &v1, 16) && !memcmp(&v0, &v2, 16)) {
            fr.planes.push_back({ v0 * 32767.0f, v0, v0 });
        } else {
            tr.varying |= 1 << i;
            const f32x4 d1 = (v1 - v0) * 16383.0f, d2 = (v2 - v0) * 16383.0f;
            const f32x4 dx = (d1 * by - d2 * ay) * inv, dy = (d2 * ax - d1 * bx) * inv;
            fr.planes.push_back({ v0 * 16383.0f, v0, v0 });
            fr.planes.push_back({ dx, dx, dx });
            fr.planes.push_back({ dy, dy, dy });
        }
    }
    const uint32_t idx = fr.tris.size();
    fr.tris.push_back(tr);
    for (int b = iy0 / kBandHeight; b <= (iy2 - 1) / kBandHeight; b++) {
        fr.bins[b].push_back(idx);
    }
}

void GfxRenderingAPISoft::DrawTriangles(float buf[], size_t len, size_t numTris) {
    if (!mShader || mCurFb != 0 || numTris == 0 || mWidth == 0) {
        return;
    }
    const uint64_t t0 = NowNs();
    const int stride = len / (numTris * 3);
    uint32_t state = CurrentState();
    for (size_t i = 0; i < numTris; i++) {
        const float* v[3] = { buf + i * 3 * stride, buf + (i * 3 + 1) * stride, buf + (i * 3 + 2) * stride };
        // Shader clamp limits are vertex attributes, but constant per triangle
        for (int t = 0; t < 2; t++) {
            for (int k = 0; k < 2; k++) {
                if (mShader->reads[t] && mShader->clampOfs[t][k] >= 0) {
                    const State& cur = mFrames[mBuild]->states[state];
                    const int dim = k ? cur.tex[t].h : cur.tex[t].w;
                    const int m = std::clamp((int)(v[0][mShader->clampOfs[t][k]] * dim), 0, 32000);
                    if (cur.clampMax[t][k] != m) {
                        State copy = cur;
                        copy.clampMax[t][k] = m;
                        mFrames[mBuild]->states.push_back(copy);
                        state = mFrames[mBuild]->states.size() - 1;
                    }
                }
            }
        }
        // Clip against w > 0 and a generous guard band
        constexpr float kGuard = 6.0f, kMinW = 0.05f;
        auto dist = [&](const float* p, int pl) {
            switch (pl) {
                case 0: return p[3] - kMinW;
                case 1: return kGuard * p[3] - p[0];
                case 2: return kGuard * p[3] + p[0];
                case 3: return kGuard * p[3] - p[1];
                default: return kGuard * p[3] + p[1];
            }
        };
        int planes = 0;
        bool reject = false;
        for (int pl = 0; pl < 5; pl++) {
            const int out = (dist(v[0], pl) < 0) + (dist(v[1], pl) < 0) + (dist(v[2], pl) < 0);
            if (out == 3) {
                reject = true;
                break;
            }
            if (out) {
                planes |= 1 << pl;
            }
        }
        if (reject) {
            continue;
        }
        if (!planes) {
            EmitTriangle(v[0], v[1], v[2], state);
            continue;
        }
        float poly[2][12][64];
        int n = 3, cur = 0;
        for (int k = 0; k < 3; k++) {
            memcpy(poly[0][k], v[k], stride * sizeof(float));
        }
        for (int pl = 0; pl < 5 && n >= 3; pl++) {
            if (!(planes & (1 << pl)) && pl == 0) {
                continue;
            }
            int m = 0;
            for (int k = 0; k < n; k++) {
                const float *p = poly[cur][k], *q = poly[cur][(k + 1) % n];
                const float dp = dist(p, pl), dq = dist(q, pl);
                if (dp >= 0) {
                    memcpy(poly[!cur][m++], p, stride * sizeof(float));
                }
                if ((dp < 0) != (dq < 0)) {
                    const float t = dp / (dp - dq);
                    for (int f = 0; f < stride; f++) {
                        poly[!cur][m][f] = p[f] + (q[f] - p[f]) * t;
                    }
                    m++;
                }
            }
            n = m;
            cur = !cur;
        }
        for (int k = 2; k < n; k++) {
            EmitTriangle(poly[cur][0], poly[cur][k - 1], poly[cur][k], state);
        }
    }
    sStats.tris += numTris;
    sStats.setupNs += NowNs() - t0;
}

// ---------------------------------------------------------------------------------------------------------------------
// Interface

static GfxRenderingAPISoft* sInstance = nullptr;

GfxRenderingAPISoft::GfxRenderingAPISoft() { sInstance = this; }

void Soft::WaitIdle() {
    if (sInstance) {
        sInstance->HelpUntilDone();
    }
#ifdef SOFT_PROFILE
    sProfile.Print();
#endif
}

GfxRenderingAPISoft::~GfxRenderingAPISoft() {
    HelpUntilDone();
    {
        std::lock_guard<std::mutex> lk(mMutex);
        mQuit = true;
    }
    mCvWork.notify_all();
    if (mWorker.joinable()) {
        mWorker.join();
    }
    for (auto& t : mTextures) {
        free(t.data.texels);
    }
    for (auto& f : mFrames) {
        if (f) {
            f->Reset();
            if (f->ownColor) {
                free(f->color);
            }
        }
    }
}

const char* GfxRenderingAPISoft::GetName() { return "Software"; }
int GfxRenderingAPISoft::GetMaxTextureSize() { return 1024; }
GfxClipParameters GfxRenderingAPISoft::GetClipParameters() { return { true, false }; }
void GfxRenderingAPISoft::UnloadShader(ShaderProgram*) {}
void GfxRenderingAPISoft::LoadShader(ShaderProgram* p) { mShader = p; }

ShaderProgram* GfxRenderingAPISoft::CreateAndLoadNewShader(uint64_t id0, uint32_t id1) {
    auto p = std::make_unique<ShaderProgram>(); // zeroed
    gfx_cc_get_features(id0, id1, &p->cc);
    const CCFeatures& cc = p->cc;
    int of = 4;
    for (int t = 0; t < 2; t++) {
        p->texOfs[t] = p->clampOfs[t][0] = p->clampOfs[t][1] = -1;
        p->reads[t] = false;
        if (cc.usedTextures[t]) {
            p->texOfs[t] = of;
            of += 2;
            for (int k = 0; k < 2; k++) {
                if (cc.clamp[t][k]) {
                    p->clampOfs[t][k] = of++;
                }
            }
        }
    }
    p->fogOfs = -1;
    if (cc.opt_fog) {
        p->fogOfs = of;
        of += 4;
    }
    if (cc.opt_grayscale) {
        of += 4;
    }
    for (int i = 0; i < 7; i++) {
        p->inOfs[i] = of + i * (cc.opt_alpha ? 4 : 3);
    }
    p->stride = of + cc.numInputs * (cc.opt_alpha ? 4 : 3);
    p->twoCycle = cc.opt_2cyc;
    auto uses = [&](int cyc, int ch, int k) {
        switch (p->form[cyc][ch]) {
            case F_SINGLE: return k == 3;
            case F_MUL: return k == 0 || k == 2;
            default: return true;
        }
    };
    for (int cyc = 0; cyc < 2; cyc++) {
        for (int ch = 0; ch < 2; ch++) {
            p->form[cyc][ch] = cc.do_single[cyc][ch]     ? F_SINGLE
                               : cc.do_multiply[cyc][ch] ? F_MUL
                               : cc.do_mix[cyc][ch]      ? F_MIX
                                                         : F_FULL;
            for (int k = 0; k < 4; k++) {
                uint8_t s = S_ZERO;
                switch (cc.c[cyc][ch][k]) {
                    case SHADER_0: s = S_ZERO; break;
                    case SHADER_1: s = S_ONE; break;
                    // The second cycle sees the textures swapped
                    case SHADER_TEXEL0: s = cyc ? S_T1 : S_T0; break;
                    case SHADER_TEXEL0A: s = cyc ? S_T1A : S_T0A; break;
                    case SHADER_TEXEL1: s = cyc ? S_T0 : S_T1; break;
                    case SHADER_TEXEL1A: s = cyc ? S_T0A : S_T1A; break;
                    case SHADER_COMBINED: s = S_COMB; break;
                    case SHADER_NOISE: s = S_NOISE; break;
                    default: s = S_IN0 + cc.c[cyc][ch][k] - SHADER_INPUT_1; break;
                }
                p->src[cyc][ch][k] = s;
                if ((cyc == 0 || cc.opt_2cyc) && (ch == 0 || cc.opt_alpha) && uses(cyc, ch, k)) {
                    p->reads[0] |= s == S_T0 || s == S_T0A;
                    p->reads[1] |= s == S_T1 || s == S_T1A;
                }
            }
        }
    }
    p->numInputs = std::min(cc.numInputs, kMaxInputs);
    p->alpha = cc.opt_alpha;
    p->edge = cc.opt_texture_edge;
    p->noise = cc.opt_noise;
    p->threshold = cc.opt_alpha_threshold;
    p->invisible = cc.opt_invisible;
    // A second cycle that only passes on the result of the first one is common
    auto passes = [&](int ch) { return p->form[1][ch] == F_SINGLE && p->src[1][ch][3] == S_COMB; };
    if (p->twoCycle && passes(0) && (!p->alpha || passes(1))) {
        p->twoCycle = false;
    }
    // Clear what is not used, so that equal shaders compare as equal
    for (int cyc = 0; cyc < 2; cyc++) {
        for (int ch = 0; ch < 2; ch++) {
            const bool used = (cyc == 0 || p->twoCycle) && (ch == 0 || p->alpha);
            for (int k = 0; k < 4; k++) {
                if (!used || !uses(cyc, ch, k)) {
                    p->src[cyc][ch][k] = 0;
                }
            }
        }
        for (int ch = 0; ch < 2; ch++) {
            if (!((cyc == 0 || p->twoCycle) && (ch == 0 || p->alpha))) {
                p->form[cyc][ch] = 0;
            }
        }
    }
    p->solid = static_cast<const Desc&>(*p) == kSolid;
    p->special = false;
    static const bool generic = std::getenv("SOFT_GENERIC") != nullptr; // for comparisons
    p->solid &= !generic;
    for (const auto& s : kSpecials) {
        p->special |= !generic && s.desc == static_cast<const Desc&>(*p);
    }
    if (std::getenv("SOFT_LOG_SHADERS")) {
        fprintf(stderr, "shader %016llx %08x in=%d a=%d fog=%d edge=%d 2c=%d tex=%d%d\n", (unsigned long long)id0, id1,
                cc.numInputs, cc.opt_alpha, cc.opt_fog, cc.opt_texture_edge, cc.opt_2cyc, p->reads[0], p->reads[1]);
    }
    return mShader = (mShaders[{ id0, id1 }] = std::move(p)).get();
}

ShaderProgram* GfxRenderingAPISoft::LookupShader(uint64_t id0, uint32_t id1) {
    auto it = mShaders.find({ id0, id1 });
    return it == mShaders.end() ? nullptr : it->second.get();
}

void GfxRenderingAPISoft::ShaderGetInfo(ShaderProgram* p, uint8_t* numInputs, bool used[2]) {
    *numInputs = p->cc.numInputs;
    used[0] = p->cc.usedTextures[0];
    used[1] = p->cc.usedTextures[1];
}

uint32_t GfxRenderingAPISoft::NewTexture() {
    mTextures.push_back({});
    return mTextures.size() - 1;
}

void GfxRenderingAPISoft::SelectTexture(int tile, uint32_t id) {
    mActiveTile = tile;
    mSelected[tile] = id;
}

void GfxRenderingAPISoft::UploadTexture(const uint8_t* rgba, uint32_t w, uint32_t h) {
    Tex& t = mTextures[mSelected[mActiveTile]];
    if (t.data.texels) {
        mFrames[mBuild]->retired.push_back(t.data.texels); // may still be referenced by queued triangles
        t.data.texels = nullptr;
    }
    if (w == 0 || h == 0) {
        t.data = {};
        return;
    }
    t.data.texels = (uint32_t*)malloc((size_t)w * h * 4);
    memcpy(t.data.texels, rgba, (size_t)w * h * 4);
    t.data.w = w;
    t.data.h = h;
}

void GfxRenderingAPISoft::SetSamplerParameters(int tile, bool, uint32_t cms, uint32_t cmt) {
    if (mSelected[tile] < mTextures.size()) {
        mTextures[mSelected[tile]].cms = cms;
        mTextures[mSelected[tile]].cmt = cmt;
    }
}

void GfxRenderingAPISoft::SetDepthTestAndMask(bool test, bool upd) {
    mCurrentDepthTest = test;
    mCurrentDepthMask = upd;
}
void GfxRenderingAPISoft::SetZmodeDecal(bool decal) { mCurrentZmodeDecal = decal; }
void GfxRenderingAPISoft::SetViewport(int x, int y, int w, int h) {
    mVpX = x;
    mVpY = y;
    mVpW = w;
    mVpH = h;
}
void GfxRenderingAPISoft::SetScissor(int x, int y, int w, int h) {
    mSc[0] = x;
    mSc[1] = y;
    mSc[2] = w;
    mSc[3] = h;
}
void GfxRenderingAPISoft::SetUseAlpha(bool a) { mUseAlpha = a; }

void GfxRenderingAPISoft::Init() {
    mFrames[0] = std::make_unique<Frame>();
    mFrames[1] = std::make_unique<Frame>();
    mWorker = std::thread(&GfxRenderingAPISoft::WorkerMain, this);
}

void GfxRenderingAPISoft::Resize(int w, int h) {
    if (w == mWidth && h == mHeight) {
        return;
    }
    HelpUntilDone();
    mWidth = w;
    mHeight = std::min(h, 64 * kBandHeight);
    for (int i = 0; i < 2; i++) {
        Frame& f = *mFrames[i];
        if (f.ownColor) {
            free(f.color);
        }
        f.w = mWidth;
        f.h = mHeight;
        f.stride = (mWidth + kStridePad + 15) & ~15;
        f.numBands = (mHeight + kBandHeight - 1) / kBandHeight;
        f.ownColor = sColorBuffers[i] == nullptr;
        f.color = f.ownColor ? (uint16_t*)calloc((size_t)f.stride * mHeight + 16, 2) : sColorBuffers[i];
        f.Reset();
    }
}

void GfxRenderingAPISoft::OnResize() {}
void GfxRenderingAPISoft::StartFrame() {}

void GfxRenderingAPISoft::EndFrame() {
    if (mWidth == 0) {
        return;
    }
    HelpUntilDone(); // previous frame
    Frame& fr = *mFrames[mBuild];
    fr.seed++;
    fr.done = 0;
    fr.next = 0;
    {
        std::lock_guard<std::mutex> lk(mMutex);
        mPending = &fr;
    }
    mCvWork.notify_one();
    mBuild ^= 1;
    mFrames[mBuild]->Reset(); // finished above, so nothing references it anymore
    mFrames[mBuild]->next = 1 << 20;
    sStats.frames++;
}

void GfxRenderingAPISoft::FinishRender() {}
int GfxRenderingAPISoft::CreateFramebuffer() { return mNumFb++; }

void GfxRenderingAPISoft::UpdateFramebufferParameters(int id, uint32_t w, uint32_t h, uint32_t, bool, bool, bool, bool) {
    if (id == 0) {
        Resize(w, h);
    }
}

void GfxRenderingAPISoft::StartDrawToFramebuffer(int id, float) { mCurFb = id; }
void GfxRenderingAPISoft::CopyFramebuffer(int, int, int, int, int, int, int, int, int, int) {}
void GfxRenderingAPISoft::ClearFramebuffer(bool, bool) {} // every band is cleared before it is drawn
void GfxRenderingAPISoft::ReadFramebufferToCPU(int, uint32_t w, uint32_t h, uint16_t* out) {
    memset(out, 0, (size_t)w * h * 2);
}
void GfxRenderingAPISoft::ResolveMSAAColorBuffer(int, int) {}

std::unordered_map<std::pair<float, float>, uint16_t, hash_pair_ff>
GfxRenderingAPISoft::GetPixelDepth(int, const std::set<std::pair<float, float>>& coords) {
    std::unordered_map<std::pair<float, float>, uint16_t, hash_pair_ff> res;
    for (const auto& c : coords) {
        res.emplace(c, 0xFFFC);
    }
    return res;
}

void* GfxRenderingAPISoft::GetFramebufferTextureId(int) { return nullptr; }
void GfxRenderingAPISoft::SelectTextureFb(int) {}

void GfxRenderingAPISoft::DeleteTexture(uint32_t id) {
    if (id < mTextures.size() && mTextures[id].data.texels) {
        mFrames[mBuild]->retired.push_back(mTextures[id].data.texels);
        mTextures[id].data = {};
    }
}

void GfxRenderingAPISoft::SetTextureFilter(FilteringMode mode) { mFilter = mode; }
FilteringMode GfxRenderingAPISoft::GetTextureFilter() { return mFilter; }
void GfxRenderingAPISoft::SetSrgbMode() { mSrgbMode = sSrgb = true; }
ImTextureID GfxRenderingAPISoft::GetTextureById(int id) { return (ImTextureID)(intptr_t)id; }
} // namespace Fast
#endif
