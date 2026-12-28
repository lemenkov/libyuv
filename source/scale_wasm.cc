/*
 *  Copyright 2026 The LibYuv Project Authors. All rights reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS. All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#include "libyuv/row.h"
#include "libyuv/scale_row.h"

#if (!defined(LIBYUV_DISABLE_WASMSIMD) ||     \
     !defined(LIBYUV_DISABLE_RELAXEDSIMD)) && \
    defined(__wasm_simd128__)
#include <assert.h>
#include <wasm_simd128.h>

#ifdef __cplusplus
namespace libyuv {
#endif

// Arbitrary i8x16.shuffle masks are rematerialized on every use by V8, so
// shuffles that do not map to a single instruction use swizzle with masks
// loaded before the loop.  Mask indices of 128 produce 0.
template <bool kRelaxed>
static inline v128_t WasmSwizzle(v128_t a, v128_t b) {
#ifdef __wasm_relaxed_simd__
  if (kRelaxed) {
    return wasm_i8x16_relaxed_swizzle(a, b);
  }
#endif
  return wasm_i8x16_swizzle(a, b);
}

// Load a constant vector.  The empty asm hides the address so the compiler
// keeps the vector in a local instead of sinking a v128.const into the loop.
static inline v128_t LoadConst(const uint8_t* p) {
  asm("" : "+r"(p));
  return wasm_v128_load(p);
}

#ifdef HAS_SCALEROWDOWN2_WASMSIMD
// Point sample 32 pixels to 16, keeping the odd pixels.
void ScaleRowDown2_WASMSIMD(const uint8_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint8_t* dst_ptr,
                            int dst_width) {
  (void)src_stride;
  while (dst_width > 0) {
    v128_t a = wasm_u16x8_shr(wasm_v128_load(src_ptr), 8);
    v128_t b = wasm_u16x8_shr(wasm_v128_load(src_ptr + 16), 8);
    wasm_v128_store(dst_ptr, wasm_u8x16_narrow_i16x8(a, b));
    src_ptr += 32;
    dst_ptr += 16;
    dst_width -= 16;
  }
}

// Average 2x2 boxes: (s0 + s1 + t0 + t1 + 2) >> 2.
void ScaleRowDown2Box_WASMSIMD(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width) {
  const uint8_t* t = src_ptr + src_stride;
  const v128_t two = wasm_i16x8_const_splat(2);
  while (dst_width > 0) {
    v128_t a = wasm_i16x8_add(
        wasm_u16x8_extadd_pairwise_u8x16(wasm_v128_load(src_ptr)),
        wasm_u16x8_extadd_pairwise_u8x16(wasm_v128_load(t)));
    v128_t b = wasm_i16x8_add(
        wasm_u16x8_extadd_pairwise_u8x16(wasm_v128_load(src_ptr + 16)),
        wasm_u16x8_extadd_pairwise_u8x16(wasm_v128_load(t + 16)));
    a = wasm_u16x8_shr(wasm_i16x8_add(a, two), 2);
    b = wasm_u16x8_shr(wasm_i16x8_add(b, two), 2);
    wasm_v128_store(dst_ptr, wasm_u8x16_narrow_i16x8(a, b));
    src_ptr += 32;
    t += 32;
    dst_ptr += 16;
    dst_width -= 16;
  }
}
#endif  // HAS_SCALEROWDOWN2_WASMSIMD

#ifdef HAS_SCALEROWDOWN2_16_WASMSIMD
// Point sample 16 uint16 pixels to 8, keeping the odd pixels.
void ScaleRowDown2_16_WASMSIMD(const uint16_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint16_t* dst_ptr,
                               int dst_width) {
  (void)src_stride;
  while (dst_width > 0) {
    v128_t a = wasm_v128_load(src_ptr);
    v128_t b = wasm_v128_load(src_ptr + 8);
    wasm_v128_store(dst_ptr,
                    wasm_i16x8_shuffle(a, b, 1, 3, 5, 7, 9, 11, 13, 15));
    src_ptr += 16;
    dst_ptr += 8;
    dst_width -= 8;
  }
}

// Average 2x2 boxes of uint16: (s0 + s1 + t0 + t1 + 2) >> 2.
void ScaleRowDown2Box_16_WASMSIMD(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width) {
  const uint16_t* t = src_ptr + src_stride;
  const v128_t two = wasm_i32x4_const_splat(2);
  while (dst_width > 0) {
    v128_t a = wasm_i32x4_add(
        wasm_u32x4_extadd_pairwise_u16x8(wasm_v128_load(src_ptr)),
        wasm_u32x4_extadd_pairwise_u16x8(wasm_v128_load(t)));
    v128_t b = wasm_i32x4_add(
        wasm_u32x4_extadd_pairwise_u16x8(wasm_v128_load(src_ptr + 8)),
        wasm_u32x4_extadd_pairwise_u16x8(wasm_v128_load(t + 8)));
    a = wasm_u32x4_shr(wasm_i32x4_add(a, two), 2);
    b = wasm_u32x4_shr(wasm_i32x4_add(b, two), 2);
    wasm_v128_store(dst_ptr, wasm_u16x8_narrow_i32x4(a, b));
    src_ptr += 16;
    t += 16;
    dst_ptr += 8;
    dst_width -= 8;
  }
}
#endif  // HAS_SCALEROWDOWN2_16_WASMSIMD

#ifdef HAS_SCALEROWDOWN4_WASMSIMD
// Point sample 64 pixels to 16, keeping pixel 2 of every 4.  Odd 16 bit
// lanes then even bytes, which are unzips (uzp on Arm, pack on x86).
void ScaleRowDown4_WASMSIMD(const uint8_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint8_t* dst_ptr,
                            int dst_width) {
  const v128_t mask = wasm_i16x8_const_splat(0xff);
  (void)src_stride;
  while (dst_width > 0) {
    v128_t a = wasm_i16x8_shuffle(wasm_v128_load(src_ptr),
                                  wasm_v128_load(src_ptr + 16), 1, 3, 5, 7, 9,
                                  11, 13, 15);
    v128_t b = wasm_i16x8_shuffle(wasm_v128_load(src_ptr + 32),
                                  wasm_v128_load(src_ptr + 48), 1, 3, 5, 7, 9,
                                  11, 13, 15);
    wasm_v128_store(dst_ptr, wasm_u8x16_narrow_i16x8(wasm_v128_and(a, mask),
                                                     wasm_v128_and(b, mask)));
    src_ptr += 64;
    dst_ptr += 16;
    dst_width -= 16;
  }
}

// Average 4x4 boxes: (sum + 8) >> 4.  8 pixels per loop.
void ScaleRowDown4Box_WASMSIMD(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width) {
  const v128_t eight = wasm_i16x8_const_splat(8);
  while (dst_width > 0) {
    v128_t a = wasm_i16x8_const_splat(0);
    v128_t b = wasm_i16x8_const_splat(0);
    const uint8_t* s = src_ptr;
    for (int i = 0; i < 4; ++i) {
      a = wasm_i16x8_add(a,
                         wasm_u16x8_extadd_pairwise_u8x16(wasm_v128_load(s)));
      b = wasm_i16x8_add(
          b, wasm_u16x8_extadd_pairwise_u8x16(wasm_v128_load(s + 16)));
      s += src_stride;
    }
    a = wasm_u16x8_narrow_i32x4(wasm_u32x4_extadd_pairwise_u16x8(a),
                                wasm_u32x4_extadd_pairwise_u16x8(b));
    a = wasm_u16x8_shr(wasm_i16x8_add(a, eight), 4);
    wasm_v128_store64_lane(dst_ptr, wasm_u8x16_narrow_i16x8(a, a), 0);
    src_ptr += 32;
    dst_ptr += 8;
    dst_width -= 8;
  }
}
#endif  // HAS_SCALEROWDOWN4_WASMSIMD

#if defined(HAS_SCALEROWDOWN34_WASMSIMD) || \
    defined(HAS_SCALEROWDOWN34_RELAXEDSIMD)
static const uint8_t kShuf34[8][16] = {
    // ScaleRowDown34: 16 bytes from a, then b, then 8 bytes from b.
    {0, 1, 3, 4, 5, 7, 8, 9, 11, 12, 13, 15, 128, 128, 128, 128},
    {128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 0, 1, 3, 4},
    {5, 7, 8, 9, 11, 12, 13, 15, 128, 128, 128, 128, 128, 128, 128, 128},
    // Filter34: s0 s1 s3 and s0 s2 s2 of every 4.
    {0, 1, 3, 3, 4, 5, 7, 7, 8, 9, 11, 11, 12, 13, 15, 15},
    {0, 2, 2, 3, 4, 6, 6, 7, 8, 10, 10, 11, 12, 14, 14, 15},
    // Store34: bytes 0, 1, 2 of every 4 from a, then b, then 8 from b.
    {0, 1, 2, 4, 5, 6, 8, 9, 10, 12, 13, 14, 128, 128, 128, 128},
    {128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 0, 1, 2, 4},
    {5, 6, 8, 9, 10, 12, 13, 14, 128, 128, 128, 128, 128, 128, 128, 128},
};

// Point sample 32 pixels to 24, keeping pixels 0, 1 and 3 of every 4.
template <bool kRelaxed>
static inline void ScaleRowDown34_Wasm(const uint8_t* src_ptr,
                                       ptrdiff_t src_stride,
                                       uint8_t* dst_ptr,
                                       int dst_width) {
  const v128_t m0 = LoadConst(kShuf34[0]);
  const v128_t m1 = LoadConst(kShuf34[1]);
  const v128_t m2 = LoadConst(kShuf34[2]);
  (void)src_stride;
  while (dst_width > 0) {
    v128_t a = wasm_v128_load(src_ptr);
    v128_t b = wasm_v128_load(src_ptr + 16);
    wasm_v128_store(dst_ptr, wasm_v128_or(WasmSwizzle<kRelaxed>(a, m0),
                                          WasmSwizzle<kRelaxed>(b, m1)));
    wasm_v128_store64_lane(dst_ptr + 16, WasmSwizzle<kRelaxed>(b, m2), 0);
    src_ptr += 32;
    dst_ptr += 24;
    dst_width -= 24;
  }
}

// Rounding-down average: (a + b) >> 1.
static inline v128_t AvgFloor(v128_t a, v128_t b) {
  return wasm_i8x16_sub(
      wasm_u8x16_avgr(a, b),
      wasm_v128_and(wasm_v128_xor(a, b), wasm_i8x16_const_splat(1)));
}

// Horizontal 4 to 3 filter of 16 pixels.  Result bytes 4n+0..2 are
//   (3 * s0 + s1 + 2) >> 2, (s1 + s2 + 1) >> 1, (s2 + 3 * s3 + 2) >> 2
// using (3 * a + b + 2) >> 2 == avgr(a, (a + b) >> 1).  Byte 4n+3 is unused.
template <bool kRelaxed>
static inline v128_t Filter34(v128_t s, v128_t mp, v128_t ma) {
  v128_t p = WasmSwizzle<kRelaxed>(s, mp);  // s0 s1 s3
  v128_t a = WasmSwizzle<kRelaxed>(s, ma);  // s0 s2 s2
  v128_t b = wasm_u32x4_shr(s, 8);          // s1 s2 s3
  return wasm_u8x16_avgr(p, AvgFloor(a, b));
}

// Filter rows 1 and 2 together, 1 : 1
template <bool kRelaxed>
static inline void ScaleRowDown34_1_Box_Wasm(const uint8_t* src_ptr,
                                             ptrdiff_t src_stride,
                                             uint8_t* dst_ptr,
                                             int dst_width) {
  const uint8_t* t = src_ptr + src_stride;
  const v128_t mp = LoadConst(kShuf34[3]);
  const v128_t ma = LoadConst(kShuf34[4]);
  const v128_t m0 = LoadConst(kShuf34[5]);
  const v128_t m1 = LoadConst(kShuf34[6]);
  const v128_t m2 = LoadConst(kShuf34[7]);
  while (dst_width > 0) {
    v128_t a =
        wasm_u8x16_avgr(Filter34<kRelaxed>(wasm_v128_load(src_ptr), mp, ma),
                        Filter34<kRelaxed>(wasm_v128_load(t), mp, ma));
    v128_t b = wasm_u8x16_avgr(
        Filter34<kRelaxed>(wasm_v128_load(src_ptr + 16), mp, ma),
        Filter34<kRelaxed>(wasm_v128_load(t + 16), mp, ma));
    wasm_v128_store(dst_ptr, wasm_v128_or(WasmSwizzle<kRelaxed>(a, m0),
                                          WasmSwizzle<kRelaxed>(b, m1)));
    wasm_v128_store64_lane(dst_ptr + 16, WasmSwizzle<kRelaxed>(b, m2), 0);
    src_ptr += 32;
    t += 32;
    dst_ptr += 24;
    dst_width -= 24;
  }
}

// Filter rows 0 and 1 together, 3 : 1
template <bool kRelaxed>
static inline void ScaleRowDown34_0_Box_Wasm(const uint8_t* src_ptr,
                                             ptrdiff_t src_stride,
                                             uint8_t* dst_ptr,
                                             int dst_width) {
  const uint8_t* t = src_ptr + src_stride;
  const v128_t mp = LoadConst(kShuf34[3]);
  const v128_t ma = LoadConst(kShuf34[4]);
  const v128_t m0 = LoadConst(kShuf34[5]);
  const v128_t m1 = LoadConst(kShuf34[6]);
  const v128_t m2 = LoadConst(kShuf34[7]);
  while (dst_width > 0) {
    v128_t a0 = Filter34<kRelaxed>(wasm_v128_load(src_ptr), mp, ma);
    v128_t b0 = Filter34<kRelaxed>(wasm_v128_load(src_ptr + 16), mp, ma);
    v128_t a1 = Filter34<kRelaxed>(wasm_v128_load(t), mp, ma);
    v128_t b1 = Filter34<kRelaxed>(wasm_v128_load(t + 16), mp, ma);
    v128_t a = wasm_u8x16_avgr(a0, AvgFloor(a0, a1));
    v128_t b = wasm_u8x16_avgr(b0, AvgFloor(b0, b1));
    wasm_v128_store(dst_ptr, wasm_v128_or(WasmSwizzle<kRelaxed>(a, m0),
                                          WasmSwizzle<kRelaxed>(b, m1)));
    wasm_v128_store64_lane(dst_ptr + 16, WasmSwizzle<kRelaxed>(b, m2), 0);
    src_ptr += 32;
    t += 32;
    dst_ptr += 24;
    dst_width -= 24;
  }
}

#ifdef HAS_SCALEROWDOWN34_WASMSIMD
void ScaleRowDown34_WASMSIMD(const uint8_t* src_ptr,
                             ptrdiff_t src_stride,
                             uint8_t* dst_ptr,
                             int dst_width) {
  ScaleRowDown34_Wasm<false>(src_ptr, src_stride, dst_ptr, dst_width);
}
void ScaleRowDown34_1_Box_WASMSIMD(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   int dst_width) {
  ScaleRowDown34_1_Box_Wasm<false>(src_ptr, src_stride, dst_ptr, dst_width);
}
void ScaleRowDown34_0_Box_WASMSIMD(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   int dst_width) {
  ScaleRowDown34_0_Box_Wasm<false>(src_ptr, src_stride, dst_ptr, dst_width);
}
#endif  // HAS_SCALEROWDOWN34_WASMSIMD

#ifdef HAS_SCALEROWDOWN34_RELAXEDSIMD
void ScaleRowDown34_RELAXEDSIMD(const uint8_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint8_t* dst_ptr,
                                int dst_width) {
  ScaleRowDown34_Wasm<true>(src_ptr, src_stride, dst_ptr, dst_width);
}
void ScaleRowDown34_1_Box_RELAXEDSIMD(const uint8_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint8_t* dst_ptr,
                                      int dst_width) {
  ScaleRowDown34_1_Box_Wasm<true>(src_ptr, src_stride, dst_ptr, dst_width);
}
void ScaleRowDown34_0_Box_RELAXEDSIMD(const uint8_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint8_t* dst_ptr,
                                      int dst_width) {
  ScaleRowDown34_0_Box_Wasm<true>(src_ptr, src_stride, dst_ptr, dst_width);
}
#endif  // HAS_SCALEROWDOWN34_RELAXEDSIMD
#endif  // HAS_SCALEROWDOWN34_WASMSIMD || HAS_SCALEROWDOWN34_RELAXEDSIMD

#if defined(HAS_SCALEROWDOWN38_WASMSIMD) || \
    defined(HAS_SCALEROWDOWN38_RELAXEDSIMD)
static const uint8_t kShuf38[3][16] = {
    // ScaleRowDown38: 6 bytes from a, then 6 bytes from b.
    {0, 3, 6, 8, 11, 14, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128},
    {128, 128, 128, 128, 128, 128, 0, 3, 6, 8, 11, 14, 128, 128, 128, 128},
    // Store38: bytes 0, 1, 3 of every 4.
    {0, 1, 3, 4, 5, 7, 8, 9, 11, 12, 13, 15, 128, 128, 128, 128},
};

// Point sample 32 pixels to 12, keeping pixels 0, 3 and 6 of every 8.
template <bool kRelaxed>
static inline void ScaleRowDown38_Wasm(const uint8_t* src_ptr,
                                       ptrdiff_t src_stride,
                                       uint8_t* dst_ptr,
                                       int dst_width) {
  const v128_t m0 = LoadConst(kShuf38[0]);
  const v128_t m1 = LoadConst(kShuf38[1]);
  (void)src_stride;
  while (dst_width > 0) {
    v128_t d =
        wasm_v128_or(WasmSwizzle<kRelaxed>(wasm_v128_load(src_ptr), m0),
                     WasmSwizzle<kRelaxed>(wasm_v128_load(src_ptr + 16), m1));
    wasm_v128_store64_lane(dst_ptr, d, 0);
    wasm_v128_store32_lane(dst_ptr + 8, d, 2);
    src_ptr += 32;
    dst_ptr += 12;
    dst_width -= 12;
  }
}

// Sums of columns 0-2, 3-5 and 6-7 of 8 columns of u16 are scaled by the
// i16 factors in lanes 0, 3 and 6 of k.  Returns the high 16 bits of the
// products in 32 bit lanes 0, 1 and 3.
static inline v128_t Sum38(v128_t s, v128_t k) {
  const v128_t zero = wasm_i16x8_const_splat(0);
  v128_t s1 = wasm_i8x16_shuffle(s, zero, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12,
                                 13, 14, 15, 16, 17);
  v128_t s2 = wasm_i8x16_shuffle(s, zero, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14,
                                 15, 16, 17, 18, 19);
  s = wasm_i16x8_add(wasm_i16x8_add(s, s1), s2);
  return wasm_u32x4_shr(wasm_i32x4_dot_i16x8(s, k), 16);
}

// Pack 12 results from Sum38 and store them.
template <bool kRelaxed>
static inline void Store38(uint8_t* dst_ptr,
                           v128_t m,
                           v128_t a,
                           v128_t b,
                           v128_t c,
                           v128_t d) {
  v128_t r = wasm_u8x16_narrow_i16x8(wasm_u16x8_narrow_i32x4(a, b),
                                     wasm_u16x8_narrow_i32x4(c, d));
  r = WasmSwizzle<kRelaxed>(r, m);
  wasm_v128_store64_lane(dst_ptr, r, 0);
  wasm_v128_store32_lane(dst_ptr + 8, r, 2);
}

// 8x3 -> 3x1
template <bool kRelaxed>
static inline void ScaleRowDown38_3_Box_Wasm(const uint8_t* src_ptr,
                                             ptrdiff_t src_stride,
                                             uint8_t* dst_ptr,
                                             int dst_width) {
  const v128_t k =
      wasm_i16x8_const(65536 / 9, 0, 0, 65536 / 9, 0, 0, 65536 / 6, 0);
  const v128_t m = LoadConst(kShuf38[2]);
  while (dst_width > 0) {
    v128_t s[4];
    for (int i = 0; i < 4; ++i) {
      const uint8_t* p = src_ptr + i * 8;
      s[i] = wasm_i16x8_add(wasm_i16x8_add(wasm_u16x8_load8x8(p),
                                           wasm_u16x8_load8x8(p + src_stride)),
                            wasm_u16x8_load8x8(p + src_stride * 2));
    }
    Store38<kRelaxed>(dst_ptr, m, Sum38(s[0], k), Sum38(s[1], k),
                      Sum38(s[2], k), Sum38(s[3], k));
    src_ptr += 32;
    dst_ptr += 12;
    dst_width -= 12;
  }
}

// 8x2 -> 3x1
template <bool kRelaxed>
static inline void ScaleRowDown38_2_Box_Wasm(const uint8_t* src_ptr,
                                             ptrdiff_t src_stride,
                                             uint8_t* dst_ptr,
                                             int dst_width) {
  const v128_t k =
      wasm_i16x8_const(65536 / 6, 0, 0, 65536 / 6, 0, 0, 65536 / 4, 0);
  const v128_t m = LoadConst(kShuf38[2]);
  while (dst_width > 0) {
    v128_t s[4];
    for (int i = 0; i < 4; ++i) {
      const uint8_t* p = src_ptr + i * 8;
      s[i] = wasm_i16x8_add(wasm_u16x8_load8x8(p),
                            wasm_u16x8_load8x8(p + src_stride));
    }
    Store38<kRelaxed>(dst_ptr, m, Sum38(s[0], k), Sum38(s[1], k),
                      Sum38(s[2], k), Sum38(s[3], k));
    src_ptr += 32;
    dst_ptr += 12;
    dst_width -= 12;
  }
}

#ifdef HAS_SCALEROWDOWN38_WASMSIMD
void ScaleRowDown38_WASMSIMD(const uint8_t* src_ptr,
                             ptrdiff_t src_stride,
                             uint8_t* dst_ptr,
                             int dst_width) {
  ScaleRowDown38_Wasm<false>(src_ptr, src_stride, dst_ptr, dst_width);
}
void ScaleRowDown38_3_Box_WASMSIMD(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   int dst_width) {
  ScaleRowDown38_3_Box_Wasm<false>(src_ptr, src_stride, dst_ptr, dst_width);
}
void ScaleRowDown38_2_Box_WASMSIMD(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   int dst_width) {
  ScaleRowDown38_2_Box_Wasm<false>(src_ptr, src_stride, dst_ptr, dst_width);
}
#endif  // HAS_SCALEROWDOWN38_WASMSIMD

#ifdef HAS_SCALEROWDOWN38_RELAXEDSIMD
void ScaleRowDown38_RELAXEDSIMD(const uint8_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint8_t* dst_ptr,
                                int dst_width) {
  ScaleRowDown38_Wasm<true>(src_ptr, src_stride, dst_ptr, dst_width);
}
void ScaleRowDown38_3_Box_RELAXEDSIMD(const uint8_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint8_t* dst_ptr,
                                      int dst_width) {
  ScaleRowDown38_3_Box_Wasm<true>(src_ptr, src_stride, dst_ptr, dst_width);
}
void ScaleRowDown38_2_Box_RELAXEDSIMD(const uint8_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint8_t* dst_ptr,
                                      int dst_width) {
  ScaleRowDown38_2_Box_Wasm<true>(src_ptr, src_stride, dst_ptr, dst_width);
}
#endif  // HAS_SCALEROWDOWN38_RELAXEDSIMD
#endif  // HAS_SCALEROWDOWN38_WASMSIMD || HAS_SCALEROWDOWN38_RELAXEDSIMD

#ifdef HAS_SCALEFILTERCOLS_WASMSIMD
// Bilinear column filtering with 7 bit fractions, matching ScaleFilterCols_C:
//   a + ((f * (b - a) + 64) >> 7).  8 pixels per loop.  The fraction
// (x >> 9) & 0x7f only uses the low 16 bits of x, so x is tracked in 16 bit
// lanes.
void ScaleFilterCols_WASMSIMD(uint8_t* dst_ptr,
                              const uint8_t* src_ptr,
                              int dst_width,
                              int x,
                              int dx) {
  uint32_t ux = (uint32_t)x;
  const uint32_t udx = (uint32_t)dx;
  v128_t xv = wasm_i16x8_make((int16_t)ux, (int16_t)(ux + udx),
                              (int16_t)(ux + udx * 2), (int16_t)(ux + udx * 3),
                              (int16_t)(ux + udx * 4), (int16_t)(ux + udx * 5),
                              (int16_t)(ux + udx * 6), (int16_t)(ux + udx * 7));
  const v128_t dx8 = wasm_i16x8_splat((int16_t)(udx * 8));
  const v128_t maskff = wasm_i16x8_const_splat(0xff);
  const v128_t round = wasm_i16x8_const_splat(64);
  while (dst_width >= 8) {
    v128_t p = wasm_i16x8_const_splat(0);
    p = wasm_v128_load16_lane(src_ptr + ((int)ux >> 16), p, 0);
    ux += udx;
    p = wasm_v128_load16_lane(src_ptr + ((int)ux >> 16), p, 1);
    ux += udx;
    p = wasm_v128_load16_lane(src_ptr + ((int)ux >> 16), p, 2);
    ux += udx;
    p = wasm_v128_load16_lane(src_ptr + ((int)ux >> 16), p, 3);
    ux += udx;
    p = wasm_v128_load16_lane(src_ptr + ((int)ux >> 16), p, 4);
    ux += udx;
    p = wasm_v128_load16_lane(src_ptr + ((int)ux >> 16), p, 5);
    ux += udx;
    p = wasm_v128_load16_lane(src_ptr + ((int)ux >> 16), p, 6);
    ux += udx;
    p = wasm_v128_load16_lane(src_ptr + ((int)ux >> 16), p, 7);
    ux += udx;
    v128_t f = wasm_u16x8_shr(xv, 9);
    xv = wasm_i16x8_add(xv, dx8);
    v128_t a = wasm_v128_and(p, maskff);
    v128_t d = wasm_i16x8_sub(wasm_u16x8_shr(p, 8), a);
    d = wasm_i16x8_shr(wasm_i16x8_add(wasm_i16x8_mul(d, f), round), 7);
    d = wasm_i16x8_add(d, a);
    wasm_v128_store64_lane(dst_ptr, wasm_u8x16_narrow_i16x8(d, d), 0);
    dst_ptr += 8;
    dst_width -= 8;
  }
  if (dst_width > 0) {
    ScaleFilterCols_C(dst_ptr, src_ptr, dst_width, (int)ux, dx);
  }
}
#endif  // HAS_SCALEFILTERCOLS_WASMSIMD

#ifdef HAS_SCALEFILTERCOLS_16_WASMSIMD
void ScaleFilterCols_16_WASMSIMD(uint16_t* dst_ptr,
                                 const uint16_t* src_ptr,
                                 int dst_width,
                                 int x,
                                 int dx) {
  if (dst_width <= 0) {
    return;
  }
  int64_t x_last = (int64_t)x + (int64_t)(dst_width - 1) * (int64_t)dx;
  if (x < 0 || x_last < 0 || x_last > 0x7fff0000LL) {
    ScaleFilterCols_16_C(dst_ptr, src_ptr, dst_width, x, dx);
    return;
  }
  uint32_t ux = (uint32_t)x;
  const uint32_t udx = (uint32_t)dx;
  v128_t xv0 =
      wasm_i32x4_make((int32_t)ux, (int32_t)(ux + udx), (int32_t)(ux + udx * 2),
                      (int32_t)(ux + udx * 3));
  v128_t xv1 =
      wasm_i32x4_make((int32_t)(ux + udx * 4), (int32_t)(ux + udx * 5),
                      (int32_t)(ux + udx * 6), (int32_t)(ux + udx * 7));
  const v128_t dx8 = wasm_i32x4_splat((int32_t)(udx * 8));
  const v128_t mask_ffff = wasm_i32x4_const_splat(0xffff);
  const v128_t half = wasm_i32x4_const_splat(0x8000);
  if (dx > 0 && dx <= 0x20000) {
    const int max_src = (int)(x_last >> 16) + 2;
    const v128_t mul2 = wasm_i32x4_const_splat(0x02020202);
    const v128_t add0123 = wasm_i32x4_const_splat(0x03020100);
    while (dst_width >= 8 && (int)((ux + 4u * udx) >> 16) + 8 <= max_src) {
      uint32_t base0 = ux >> 16;
      uint32_t base1 = (ux + 4u * udx) >> 16;
      v128_t rel0 = wasm_i32x4_sub(wasm_u32x4_shr(xv0, 16),
                                   wasm_i32x4_splat((int32_t)base0));
      v128_t idx0 = wasm_i32x4_add(wasm_i32x4_mul(rel0, mul2), add0123);
      v128_t p0 = wasm_i8x16_swizzle(wasm_v128_load(src_ptr + base0), idx0);

      v128_t rel1 = wasm_i32x4_sub(wasm_u32x4_shr(xv1, 16),
                                   wasm_i32x4_splat((int32_t)base1));
      v128_t idx1 = wasm_i32x4_add(wasm_i32x4_mul(rel1, mul2), add0123);
      v128_t p1 = wasm_i8x16_swizzle(wasm_v128_load(src_ptr + base1), idx1);

      v128_t a0 = wasm_v128_and(p0, mask_ffff);
      v128_t b0 = wasm_u32x4_shr(p0, 16);
      v128_t f0 = wasm_v128_and(xv0, mask_ffff);
      xv0 = wasm_i32x4_add(xv0, dx8);
      v128_t s0 = wasm_i32x4_add(wasm_i32x4_add(wasm_i32x4_shl(a0, 16), half),
                                 wasm_i32x4_mul(wasm_i32x4_sub(b0, a0), f0));

      v128_t a1 = wasm_v128_and(p1, mask_ffff);
      v128_t b1 = wasm_u32x4_shr(p1, 16);
      v128_t f1 = wasm_v128_and(xv1, mask_ffff);
      xv1 = wasm_i32x4_add(xv1, dx8);
      v128_t s1 = wasm_i32x4_add(wasm_i32x4_add(wasm_i32x4_shl(a1, 16), half),
                                 wasm_i32x4_mul(wasm_i32x4_sub(b1, a1), f1));

      v128_t out = wasm_i16x8_shuffle(s0, s1, 1, 3, 5, 7, 9, 11, 13, 15);
      wasm_v128_store(dst_ptr, out);
      ux += udx * 8;
      dst_ptr += 8;
      dst_width -= 8;
    }
  }
  while (dst_width >= 8) {
    uint32_t q0, q1, q2, q3, q4, q5, q6, q7;
    __builtin_memcpy(&q0, src_ptr + (ux >> 16), 4);
    ux += udx;
    __builtin_memcpy(&q1, src_ptr + (ux >> 16), 4);
    ux += udx;
    __builtin_memcpy(&q2, src_ptr + (ux >> 16), 4);
    ux += udx;
    __builtin_memcpy(&q3, src_ptr + (ux >> 16), 4);
    ux += udx;
    __builtin_memcpy(&q4, src_ptr + (ux >> 16), 4);
    ux += udx;
    __builtin_memcpy(&q5, src_ptr + (ux >> 16), 4);
    ux += udx;
    __builtin_memcpy(&q6, src_ptr + (ux >> 16), 4);
    ux += udx;
    __builtin_memcpy(&q7, src_ptr + (ux >> 16), 4);
    ux += udx;
    v128_t p0 =
        wasm_i32x4_make((int32_t)q0, (int32_t)q1, (int32_t)q2, (int32_t)q3);
    v128_t p1 =
        wasm_i32x4_make((int32_t)q4, (int32_t)q5, (int32_t)q6, (int32_t)q7);

    v128_t a0 = wasm_v128_and(p0, mask_ffff);
    v128_t b0 = wasm_u32x4_shr(p0, 16);
    v128_t f0 = wasm_v128_and(xv0, mask_ffff);
    xv0 = wasm_i32x4_add(xv0, dx8);
    v128_t s0 = wasm_i32x4_add(wasm_i32x4_add(wasm_i32x4_shl(a0, 16), half),
                               wasm_i32x4_mul(wasm_i32x4_sub(b0, a0), f0));

    v128_t a1 = wasm_v128_and(p1, mask_ffff);
    v128_t b1 = wasm_u32x4_shr(p1, 16);
    v128_t f1 = wasm_v128_and(xv1, mask_ffff);
    xv1 = wasm_i32x4_add(xv1, dx8);
    v128_t s1 = wasm_i32x4_add(wasm_i32x4_add(wasm_i32x4_shl(a1, 16), half),
                               wasm_i32x4_mul(wasm_i32x4_sub(b1, a1), f1));

    v128_t out = wasm_i16x8_shuffle(s0, s1, 1, 3, 5, 7, 9, 11, 13, 15);
    wasm_v128_store(dst_ptr, out);
    dst_ptr += 8;
    dst_width -= 8;
  }
  if (dst_width > 0) {
    ScaleFilterCols_16_C(dst_ptr, src_ptr, dst_width, (int)ux, dx);
  }
}
#endif  // HAS_SCALEFILTERCOLS_16_WASMSIMD

#ifdef HAS_SCALEUVFILTERCOLS_WASMSIMD
void ScaleUVFilterCols_WASMSIMD(uint8_t* dst_uv,
                                const uint8_t* src_uv,
                                int dst_width,
                                int x,
                                int dx) {
  uint32_t ux = (uint32_t)x;
  const uint32_t udx = (uint32_t)dx;
  int16_t x0 = (int16_t)ux;
  int16_t x1 = (int16_t)(ux + udx);
  int16_t x2 = (int16_t)(ux + udx * 2);
  int16_t x3 = (int16_t)(ux + udx * 3);
  v128_t xv = wasm_i16x8_make(x0, x0, x1, x1, x2, x2, x3, x3);
  const v128_t dx4 = wasm_i16x8_splat((int16_t)(udx * 4));
  const v128_t round = wasm_i16x8_const_splat(64);
  while (dst_width >= 4) {
    v128_t p = wasm_v128_load32_zero(src_uv + ((int)ux >> 16) * 2);
    ux += udx;
    p = wasm_v128_load32_lane(src_uv + ((int)ux >> 16) * 2, p, 1);
    ux += udx;
    p = wasm_v128_load32_lane(src_uv + ((int)ux >> 16) * 2, p, 2);
    ux += udx;
    p = wasm_v128_load32_lane(src_uv + ((int)ux >> 16) * 2, p, 3);
    ux += udx;
    v128_t a = wasm_u16x8_extend_low_u8x16(
        wasm_i16x8_shuffle(p, p, 0, 2, 4, 6, 0, 2, 4, 6));
    v128_t b = wasm_u16x8_extend_low_u8x16(
        wasm_i16x8_shuffle(p, p, 1, 3, 5, 7, 1, 3, 5, 7));
    v128_t f = wasm_u16x8_shr(xv, 9);
    xv = wasm_i16x8_add(xv, dx4);
    v128_t d = wasm_i16x8_sub(b, a);
    d = wasm_i16x8_shr(wasm_i16x8_add(wasm_i16x8_mul(d, f), round), 7);
    v128_t r = wasm_i16x8_add(d, a);
    wasm_v128_store64_lane(dst_uv, wasm_u8x16_narrow_i16x8(r, r), 0);
    dst_uv += 8;
    dst_width -= 4;
  }
  if (dst_width > 0) {
    ScaleUVFilterCols_C(dst_uv, src_uv, dst_width, (int)ux, dx);
  }
}
#endif  // HAS_SCALEUVFILTERCOLS_WASMSIMD

#if defined(HAS_SCALEARGBROWDOWN2_WASMSIMD) || \
    defined(HAS_SCALEARGBROWDOWNEVEN_WASMSIMD)
// Average 2x2 boxes of ARGB pixels.  s0 s1 hold 4 pairs of pixels from row
// 0 and t0 t1 hold the same pairs from row 1.  Returns 4 pixels.
static inline v128_t BoxARGB(v128_t s0, v128_t s1, v128_t t0, v128_t t1) {
  v128_t se = wasm_i32x4_shuffle(s0, s1, 0, 2, 4, 6);
  v128_t so = wasm_i32x4_shuffle(s0, s1, 1, 3, 5, 7);
  v128_t te = wasm_i32x4_shuffle(t0, t1, 0, 2, 4, 6);
  v128_t to = wasm_i32x4_shuffle(t0, t1, 1, 3, 5, 7);
  // Interleave even and odd pixels so pairwise adds sum the same channel.
  v128_t a = wasm_i16x8_add(
      wasm_u16x8_extadd_pairwise_u8x16(wasm_i8x16_shuffle(
          se, so, 0, 16, 1, 17, 2, 18, 3, 19, 4, 20, 5, 21, 6, 22, 7, 23)),
      wasm_u16x8_extadd_pairwise_u8x16(wasm_i8x16_shuffle(
          te, to, 0, 16, 1, 17, 2, 18, 3, 19, 4, 20, 5, 21, 6, 22, 7, 23)));
  v128_t b = wasm_i16x8_add(wasm_u16x8_extadd_pairwise_u8x16(wasm_i8x16_shuffle(
                                se, so, 8, 24, 9, 25, 10, 26, 11, 27, 12, 28,
                                13, 29, 14, 30, 15, 31)),
                            wasm_u16x8_extadd_pairwise_u8x16(wasm_i8x16_shuffle(
                                te, to, 8, 24, 9, 25, 10, 26, 11, 27, 12, 28,
                                13, 29, 14, 30, 15, 31)));
  a = wasm_u16x8_shr(wasm_i16x8_add(a, wasm_i16x8_const_splat(2)), 2);
  b = wasm_u16x8_shr(wasm_i16x8_add(b, wasm_i16x8_const_splat(2)), 2);
  return wasm_u8x16_narrow_i16x8(a, b);
}
#endif

#ifdef HAS_SCALEARGBROWDOWN2_WASMSIMD
// Point sample 8 ARGB pixels to 4, keeping the odd pixels.
void ScaleARGBRowDown2_WASMSIMD(const uint8_t* src_argb,
                                ptrdiff_t src_stride,
                                uint8_t* dst_argb,
                                int dst_width) {
  (void)src_stride;
  while (dst_width > 0) {
    v128_t a = wasm_v128_load(src_argb);
    v128_t b = wasm_v128_load(src_argb + 16);
    wasm_v128_store(dst_argb, wasm_i32x4_shuffle(a, b, 1, 3, 5, 7));
    src_argb += 32;
    dst_argb += 16;
    dst_width -= 4;
  }
}

// Average 2x2 boxes of ARGB pixels.
void ScaleARGBRowDown2Box_WASMSIMD(const uint8_t* src_argb,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_argb,
                                   int dst_width) {
  const uint8_t* t = src_argb + src_stride;
  while (dst_width > 0) {
    wasm_v128_store(
        dst_argb,
        BoxARGB(wasm_v128_load(src_argb), wasm_v128_load(src_argb + 16),
                wasm_v128_load(t), wasm_v128_load(t + 16)));
    src_argb += 32;
    t += 32;
    dst_argb += 16;
    dst_width -= 4;
  }
}
#endif  // HAS_SCALEARGBROWDOWN2_WASMSIMD

#ifdef HAS_SCALEARGBROWDOWNEVEN_WASMSIMD
// Point sample ARGB pixels with an even step.  4 pixels per loop.
void ScaleARGBRowDownEven_WASMSIMD(const uint8_t* src_argb,
                                   ptrdiff_t src_stride,
                                   int src_stepx,
                                   uint8_t* dst_argb,
                                   int dst_width) {
  const ptrdiff_t step = (ptrdiff_t)src_stepx * 4;
  (void)src_stride;
  while (dst_width > 0) {
    v128_t v = wasm_v128_load32_zero(src_argb);
    v = wasm_v128_load32_lane(src_argb + step, v, 1);
    v = wasm_v128_load32_lane(src_argb + step * 2, v, 2);
    v = wasm_v128_load32_lane(src_argb + step * 3, v, 3);
    wasm_v128_store(dst_argb, v);
    src_argb += step * 4;
    dst_argb += 16;
    dst_width -= 4;
  }
}

// Average 2x2 boxes of ARGB pixels with an even step.  4 pixels per loop.
void ScaleARGBRowDownEvenBox_WASMSIMD(const uint8_t* src_argb,
                                      ptrdiff_t src_stride,
                                      int src_stepx,
                                      uint8_t* dst_argb,
                                      int dst_width) {
  const ptrdiff_t step = (ptrdiff_t)src_stepx * 4;
  while (dst_width > 0) {
    const uint8_t* t = src_argb + src_stride;
    v128_t s0 = wasm_v128_load64_zero(src_argb);
    v128_t t0 = wasm_v128_load64_zero(t);
    s0 = wasm_v128_load64_lane(src_argb + step, s0, 1);
    t0 = wasm_v128_load64_lane(t + step, t0, 1);
    v128_t s1 = wasm_v128_load64_zero(src_argb + step * 2);
    v128_t t1 = wasm_v128_load64_zero(t + step * 2);
    s1 = wasm_v128_load64_lane(src_argb + step * 3, s1, 1);
    t1 = wasm_v128_load64_lane(t + step * 3, t1, 1);
    wasm_v128_store(dst_argb, BoxARGB(s0, s1, t0, t1));
    src_argb += step * 4;
    dst_argb += 16;
    dst_width -= 4;
  }
}
#endif  // HAS_SCALEARGBROWDOWNEVEN_WASMSIMD

#ifdef HAS_SCALEARGBCOLS_WASMSIMD
// Point sample ARGB columns.  4 pixels per loop.
void ScaleARGBCols_WASMSIMD(uint8_t* dst_argb,
                            const uint8_t* src_argb,
                            int dst_width,
                            int x,
                            int dx) {
  uint32_t ux = (uint32_t)x;
  const uint32_t udx = (uint32_t)dx;
  while (dst_width > 0) {
    v128_t v = wasm_v128_load32_zero(src_argb + ((int)ux >> 16) * 4);
    ux += udx;
    v = wasm_v128_load32_lane(src_argb + ((int)ux >> 16) * 4, v, 1);
    ux += udx;
    v = wasm_v128_load32_lane(src_argb + ((int)ux >> 16) * 4, v, 2);
    ux += udx;
    v = wasm_v128_load32_lane(src_argb + ((int)ux >> 16) * 4, v, 3);
    ux += udx;
    wasm_v128_store(dst_argb, v);
    dst_argb += 16;
    dst_width -= 4;
  }
}
#endif  // HAS_SCALEARGBCOLS_WASMSIMD

#ifdef HAS_SCALEARGBFILTERCOLS_WASMSIMD
// Bilinear ARGB column filtering with 7 bit fractions, matching
// ScaleARGBFilterCols_C: (a * (127 - f) + b * f) >> 7.  4 pixels per loop.
// The fraction (x >> 9) & 0x7f only uses the low 16 bits of x, so x is
// tracked in 16 bit lanes, 4 per pixel to match the channels.
void ScaleARGBFilterCols_WASMSIMD(uint8_t* dst_argb,
                                  const uint8_t* src_argb,
                                  int dst_width,
                                  int x,
                                  int dx) {
  uint32_t ux = (uint32_t)x;
  const uint32_t udx = (uint32_t)dx;
  int16_t x0 = (int16_t)ux;
  int16_t x1 = (int16_t)(ux + udx);
  int16_t x2 = (int16_t)(ux + udx * 2);
  int16_t x3 = (int16_t)(ux + udx * 3);
  v128_t x01 = wasm_i16x8_make(x0, x0, x0, x0, x1, x1, x1, x1);
  v128_t x23 = wasm_i16x8_make(x2, x2, x2, x2, x3, x3, x3, x3);
  const v128_t dx4 = wasm_i16x8_splat((int16_t)(udx * 4));
  const v128_t k7f = wasm_i16x8_const_splat(0x7f);
  while (dst_width >= 4) {
    // Load pixel pairs (a, b) for 4 pixels.
    v128_t p0 = wasm_v128_load64_zero(src_argb + ((int)ux >> 16) * 4);
    ux += udx;
    p0 = wasm_v128_load64_lane(src_argb + ((int)ux >> 16) * 4, p0, 1);
    ux += udx;
    v128_t p1 = wasm_v128_load64_zero(src_argb + ((int)ux >> 16) * 4);
    ux += udx;
    p1 = wasm_v128_load64_lane(src_argb + ((int)ux >> 16) * 4, p1, 1);
    ux += udx;
    v128_t a = wasm_i32x4_shuffle(p0, p1, 0, 2, 4, 6);  // a0 a1 a2 a3
    v128_t b = wasm_i32x4_shuffle(p0, p1, 1, 3, 5, 7);  // b0 b1 b2 b3
    v128_t f01 = wasm_u16x8_shr(x01, 9);
    v128_t f23 = wasm_u16x8_shr(x23, 9);
    x01 = wasm_i16x8_add(x01, dx4);
    x23 = wasm_i16x8_add(x23, dx4);
    v128_t r0 = wasm_i16x8_add(
        wasm_i16x8_mul(wasm_u16x8_extend_low_u8x16(a), wasm_v128_xor(f01, k7f)),
        wasm_i16x8_mul(wasm_u16x8_extend_low_u8x16(b), f01));
    v128_t r1 =
        wasm_i16x8_add(wasm_i16x8_mul(wasm_u16x8_extend_high_u8x16(a),
                                      wasm_v128_xor(f23, k7f)),
                       wasm_i16x8_mul(wasm_u16x8_extend_high_u8x16(b), f23));
    wasm_v128_store(dst_argb, wasm_u8x16_narrow_i16x8(wasm_u16x8_shr(r0, 7),
                                                      wasm_u16x8_shr(r1, 7)));
    dst_argb += 16;
    dst_width -= 4;
  }
  if (dst_width > 0) {
    ScaleARGBFilterCols_C(dst_argb, src_argb, dst_width, (int)ux, dx);
  }
}
#endif  // HAS_SCALEARGBFILTERCOLS_WASMSIMD

#ifdef HAS_SCALEARGBCOLSUP2_WASMSIMD
// Point sample ARGB up by 2x.  8 pixels per loop, with inline tail.
void ScaleARGBColsUp2_WASMSIMD(uint8_t* dst_argb,
                               const uint8_t* src_argb,
                               int dst_width,
                               int x,
                               int dx) {
  (void)x;
  (void)dx;
  while (dst_width >= 8) {
    // V8 lowers an Arm zip of a vector with itself to several instructions,
    // so zip with copies of the pixels loaded by load64_splat instead.
    v128_t s = wasm_v128_load(src_argb);
    v128_t t = wasm_v128_load64_splat(src_argb);
    v128_t u = wasm_v128_load64_splat(src_argb + 8);
    wasm_v128_store(dst_argb, wasm_i32x4_shuffle(s, t, 0, 4, 1, 5));
    wasm_v128_store(dst_argb + 16, wasm_i32x4_shuffle(s, u, 2, 6, 3, 7));
    src_argb += 16;
    dst_argb += 32;
    dst_width -= 8;
  }
  while (dst_width >= 2) {
    uint32_t p;
    __builtin_memcpy(&p, src_argb, 4);
    __builtin_memcpy(dst_argb, &p, 4);
    __builtin_memcpy(dst_argb + 4, &p, 4);
    src_argb += 4;
    dst_argb += 8;
    dst_width -= 2;
  }
  if (dst_width > 0) {
    __builtin_memcpy(dst_argb, src_argb, 4);
  }
}
#endif  // HAS_SCALEARGBCOLSUP2_WASMSIMD

#ifdef HAS_SCALEADDROW_WASMSIMD
// Reads 16 bytes and accumulates to 16 shorts at a time.
void ScaleAddRow_WASMSIMD(const uint8_t* src_ptr,
                          uint16_t* dst_ptr,
                          int src_width) {
  while (src_width > 0) {
    v128_t s = wasm_v128_load(src_ptr);
    v128_t d0 = wasm_v128_load(dst_ptr);
    v128_t d1 = wasm_v128_load(dst_ptr + 8);
    d0 = wasm_i16x8_add(d0, wasm_u16x8_extend_low_u8x16(s));
    d1 = wasm_i16x8_add(d1, wasm_u16x8_extend_high_u8x16(s));
    wasm_v128_store(dst_ptr, d0);
    wasm_v128_store(dst_ptr + 8, d1);
    src_ptr += 16;
    dst_ptr += 16;
    src_width -= 16;
  }
}
#endif  // HAS_SCALEADDROW_WASMSIMD

#ifdef HAS_SCALEADDROW_16_WASMSIMD
// Reads 16 shorts (32 bytes) per main loop iteration (with 8-short tail) and
// accumulates to uint32_t.
void ScaleAddRow_16_WASMSIMD(const uint16_t* src_ptr,
                             uint32_t* dst_ptr,
                             int src_width) {
  while (src_width >= 16) {
    v128_t s0 = wasm_v128_load(src_ptr);
    v128_t s1 = wasm_v128_load(src_ptr + 8);
    v128_t d0 = wasm_v128_load(dst_ptr);
    v128_t d1 = wasm_v128_load(dst_ptr + 4);
    v128_t d2 = wasm_v128_load(dst_ptr + 8);
    v128_t d3 = wasm_v128_load(dst_ptr + 12);
    wasm_v128_store(dst_ptr,
                    wasm_i32x4_add(d0, wasm_u32x4_extend_low_u16x8(s0)));
    wasm_v128_store(dst_ptr + 4,
                    wasm_i32x4_add(d1, wasm_u32x4_extend_high_u16x8(s0)));
    wasm_v128_store(dst_ptr + 8,
                    wasm_i32x4_add(d2, wasm_u32x4_extend_low_u16x8(s1)));
    wasm_v128_store(dst_ptr + 12,
                    wasm_i32x4_add(d3, wasm_u32x4_extend_high_u16x8(s1)));
    src_ptr += 16;
    dst_ptr += 16;
    src_width -= 16;
  }
  if (src_width > 0) {
    v128_t s = wasm_v128_load(src_ptr);
    v128_t d0 = wasm_v128_load(dst_ptr);
    v128_t d1 = wasm_v128_load(dst_ptr + 4);
    wasm_v128_store(dst_ptr,
                    wasm_i32x4_add(d0, wasm_u32x4_extend_low_u16x8(s)));
    wasm_v128_store(dst_ptr + 4,
                    wasm_i32x4_add(d1, wasm_u32x4_extend_high_u16x8(s)));
  }
}
#endif  // HAS_SCALEADDROW_16_WASMSIMD

#ifdef HAS_SCALEUVADDCOLS3_WASMSIMD
// Reads 24 UV pixels (48 uint16_t) and writes 8 UV pixels (16 bytes).
void ScaleUVAddCols3_WASMSIMD(int dst_width,
                              int scaleval,
                              const uint16_t* src_uv,
                              uint8_t* dst_uv) {
  const v128_t scale = wasm_i16x8_splat((int16_t)scaleval);
  while (dst_width > 0) {
    v128_t s0 = wasm_v128_load(src_uv);
    v128_t s1 = wasm_v128_load(src_uv + 8);
    v128_t s2 = wasm_v128_load(src_uv + 16);
    v128_t s3 = wasm_v128_load(src_uv + 24);
    v128_t s4 = wasm_v128_load(src_uv + 32);
    v128_t s5 = wasm_v128_load(src_uv + 40);
    src_uv += 48;

    // Group 0..3 of 3 UV pairs from s0, s1, s2 (dwords 0..11)
    v128_t a0 = wasm_i32x4_shuffle(s0, s1, 0, 3, 6, 1);
    v128_t b0 = wasm_i32x4_shuffle(s0, s1, 1, 4, 7, 2);
    v128_t c0 = wasm_i32x4_shuffle(s0, s1, 2, 5, 0, 3);
    a0 = wasm_i32x4_shuffle(a0, s2, 0, 1, 2, 5);
    b0 = wasm_i32x4_shuffle(b0, s2, 0, 1, 2, 6);
    c0 = wasm_i32x4_shuffle(c0, s2, 0, 1, 4, 7);
    v128_t sum0 = wasm_i16x8_add(wasm_i16x8_add(a0, b0), c0);

    // Group 4..7 of 3 UV pairs from s3, s4, s5 (dwords 0..11)
    v128_t a1 = wasm_i32x4_shuffle(s3, s4, 0, 3, 6, 1);
    v128_t b1 = wasm_i32x4_shuffle(s3, s4, 1, 4, 7, 2);
    v128_t c1 = wasm_i32x4_shuffle(s3, s4, 2, 5, 0, 3);
    a1 = wasm_i32x4_shuffle(a1, s5, 0, 1, 2, 5);
    b1 = wasm_i32x4_shuffle(b1, s5, 0, 1, 2, 6);
    c1 = wasm_i32x4_shuffle(c1, s5, 0, 1, 4, 7);
    v128_t sum1 = wasm_i16x8_add(wasm_i16x8_add(a1, b1), c1);

    // Multiply unsigned 16-bit sums by scaleval and shift right by 16.
    v128_t lo0 = wasm_u32x4_shr(wasm_u32x4_extmul_low_u16x8(sum0, scale), 16);
    v128_t hi0 = wasm_u32x4_shr(wasm_u32x4_extmul_high_u16x8(sum0, scale), 16);
    v128_t lo1 = wasm_u32x4_shr(wasm_u32x4_extmul_low_u16x8(sum1, scale), 16);
    v128_t hi1 = wasm_u32x4_shr(wasm_u32x4_extmul_high_u16x8(sum1, scale), 16);
    v128_t p0 = wasm_i16x8_narrow_i32x4(lo0, hi0);
    v128_t p1 = wasm_i16x8_narrow_i32x4(lo1, hi1);
    wasm_v128_store(dst_uv, wasm_u8x16_narrow_i16x8(p0, p1));
    dst_uv += 16;
    dst_width -= 8;
  }
}
#endif  // HAS_SCALEUVADDCOLS3_WASMSIMD

#ifdef HAS_SCALEUVROWDOWN2BOX_WASMSIMD
void ScaleUVRowDown2Box_WASMSIMD(const uint8_t* src_uv,
                                 ptrdiff_t src_stride,
                                 uint8_t* dst_uv,
                                 int dst_width) {
  int x;
  const uint8_t* t_uv = src_uv + src_stride;
  const v128_t kTwo = wasm_i16x8_splat(2);
  for (x = 0; x < dst_width - 7; x += 8) {
    const v128_t s0 = wasm_v128_load(src_uv);
    const v128_t s1 = wasm_v128_load(src_uv + 16);
    const v128_t t0 = wasm_v128_load(t_uv);
    const v128_t t1 = wasm_v128_load(t_uv + 16);
    src_uv += 32;
    t_uv += 32;
    const v128_t s_even = wasm_i16x8_shuffle(s0, s1, 0, 2, 4, 6, 8, 10, 12, 14);
    const v128_t s_odd = wasm_i16x8_shuffle(s0, s1, 1, 3, 5, 7, 9, 11, 13, 15);
    const v128_t t_even = wasm_i16x8_shuffle(t0, t1, 0, 2, 4, 6, 8, 10, 12, 14);
    const v128_t t_odd = wasm_i16x8_shuffle(t0, t1, 1, 3, 5, 7, 9, 11, 13, 15);
    const v128_t sum_lo =
        wasm_i16x8_add(wasm_i16x8_add(wasm_u16x8_extend_low_u8x16(s_even),
                                      wasm_u16x8_extend_low_u8x16(s_odd)),
                       wasm_i16x8_add(wasm_u16x8_extend_low_u8x16(t_even),
                                      wasm_u16x8_extend_low_u8x16(t_odd)));
    const v128_t sum_hi =
        wasm_i16x8_add(wasm_i16x8_add(wasm_u16x8_extend_high_u8x16(s_even),
                                      wasm_u16x8_extend_high_u8x16(s_odd)),
                       wasm_i16x8_add(wasm_u16x8_extend_high_u8x16(t_even),
                                      wasm_u16x8_extend_high_u8x16(t_odd)));
    const v128_t avg_lo = wasm_u16x8_shr(wasm_i16x8_add(sum_lo, kTwo), 2);
    const v128_t avg_hi = wasm_u16x8_shr(wasm_i16x8_add(sum_hi, kTwo), 2);
    wasm_v128_store(dst_uv, wasm_u8x16_narrow_i16x8(avg_lo, avg_hi));
    dst_uv += 16;
  }
}
#endif  // HAS_SCALEUVROWDOWN2BOX_WASMSIMD

#ifdef HAS_SCALEUVROWDOWNEVEN_WASMSIMD
void ScaleUVRowDownEven_WASMSIMD(const uint8_t* src_uv,
                                 ptrdiff_t src_stride,
                                 int src_stepx,
                                 uint8_t* dst_uv,
                                 int dst_width) {
  int x;
  const ptrdiff_t step = (ptrdiff_t)src_stepx * 2;
  (void)src_stride;
  v128_t v = wasm_i32x4_splat(0);
  for (x = 0; x < dst_width - 3; x += 4) {
    v = wasm_v128_load16_lane(src_uv, v, 0);
    v = wasm_v128_load16_lane(src_uv + step, v, 1);
    v = wasm_v128_load16_lane(src_uv + step * 2, v, 2);
    v = wasm_v128_load16_lane(src_uv + step * 3, v, 3);
    wasm_v128_store64_lane(dst_uv, v, 0);
    src_uv += step * 4;
    dst_uv += 8;
  }
}
#endif  // HAS_SCALEUVROWDOWNEVEN_WASMSIMD

#if defined(HAS_SCALEROWUP2_LINEAR_WASMSIMD) || \
    defined(HAS_SCALEROWUP2_BILINEAR_WASMSIMD)
static inline void ScaleRowUp2Madd31_Wasm(const uint8_t* src,
                                          v128_t* out_lo,
                                          v128_t* out_hi) {
  const v128_t s0 = wasm_u16x8_load8x8(src);
  const v128_t s1 = wasm_u16x8_load8x8(src + 1);
  const v128_t near_lo = wasm_i16x8_shuffle(s0, s1, 0, 8, 1, 9, 2, 10, 3, 11);
  const v128_t far_lo = wasm_i16x8_shuffle(s0, s1, 8, 0, 9, 1, 10, 2, 11, 3);
  const v128_t near_hi = wasm_i16x8_shuffle(s0, s1, 4, 12, 5, 13, 6, 14, 7, 15);
  const v128_t far_hi = wasm_i16x8_shuffle(s0, s1, 12, 4, 13, 5, 14, 6, 15, 7);
  *out_lo = wasm_i16x8_add(wasm_i16x8_add(wasm_i16x8_shl(near_lo, 1), near_lo),
                           far_lo);
  *out_hi = wasm_i16x8_add(wasm_i16x8_add(wasm_i16x8_shl(near_hi, 1), near_hi),
                           far_hi);
}
#endif  // HAS_SCALEROWUP2_LINEAR_WASMSIMD || HAS_SCALEROWUP2_BILINEAR_WASMSIMD

#if defined(HAS_SCALEROWUP2_LINEAR_RELAXEDSIMD) || \
    defined(HAS_SCALEROWUP2_BILINEAR_RELAXEDSIMD)
static inline void ScaleRowUp2Madd31_Relaxed(const uint8_t* src,
                                             v128_t* out_lo,
                                             v128_t* out_hi) {
  const v128_t kBias80 = wasm_i8x16_splat(-128);
  const v128_t kMadd31 =
      wasm_i8x16_const(3, 1, 1, 3, 3, 1, 1, 3, 3, 1, 1, 3, 3, 1, 1, 3);
  const v128_t s0 = wasm_v128_xor(wasm_v128_load64_zero(src), kBias80);
  const v128_t s1 = wasm_v128_xor(wasm_v128_load64_zero(src + 1), kBias80);
  const v128_t lo = wasm_i8x16_shuffle(s0, s1, 0, 16, 0, 16, 1, 17, 1, 17, 2,
                                       18, 2, 18, 3, 19, 3, 19);
  const v128_t hi = wasm_i8x16_shuffle(s0, s1, 4, 20, 4, 20, 5, 21, 5, 21, 6,
                                       22, 6, 22, 7, 23, 7, 23);
  *out_lo = wasm_i16x8_relaxed_dot_i8x16_i7x16(lo, kMadd31);
  *out_hi = wasm_i16x8_relaxed_dot_i8x16_i7x16(hi, kMadd31);
}
#endif  // HAS_SCALEROWUP2_LINEAR_RELAXEDSIMD ||
        // HAS_SCALEROWUP2_BILINEAR_RELAXEDSIMD

#ifdef HAS_SCALEROWUP2_LINEAR_WASMSIMD
void ScaleRowUp2_Linear_WASMSIMD(const uint8_t* src_ptr,
                                 uint8_t* dst_ptr,
                                 int dst_width) {
  int x;
  const v128_t kTwo = wasm_i16x8_splat(2);
  for (x = 0; x < dst_width - 15; x += 16) {
    v128_t lo, hi;
    ScaleRowUp2Madd31_Wasm(src_ptr, &lo, &hi);
    src_ptr += 8;
    lo = wasm_u16x8_shr(wasm_i16x8_add(lo, kTwo), 2);
    hi = wasm_u16x8_shr(wasm_i16x8_add(hi, kTwo), 2);
    wasm_v128_store(dst_ptr, wasm_u8x16_narrow_i16x8(lo, hi));
    dst_ptr += 16;
  }
}
#endif  // HAS_SCALEROWUP2_LINEAR_WASMSIMD

#ifdef HAS_SCALEROWUP2_LINEAR_RELAXEDSIMD
void ScaleRowUp2_Linear_RELAXEDSIMD(const uint8_t* src_ptr,
                                    uint8_t* dst_ptr,
                                    int dst_width) {
  int x;
  const v128_t kBias514 = wasm_i16x8_splat(512 + 2);
  for (x = 0; x < dst_width - 15; x += 16) {
    v128_t lo, hi;
    ScaleRowUp2Madd31_Relaxed(src_ptr, &lo, &hi);
    src_ptr += 8;
    lo = wasm_u16x8_shr(wasm_i16x8_add(lo, kBias514), 2);
    hi = wasm_u16x8_shr(wasm_i16x8_add(hi, kBias514), 2);
    wasm_v128_store(dst_ptr, wasm_u8x16_narrow_i16x8(lo, hi));
    dst_ptr += 16;
  }
}
#endif  // HAS_SCALEROWUP2_LINEAR_RELAXEDSIMD

#ifdef HAS_SCALEROWUP2_BILINEAR_WASMSIMD
void ScaleRowUp2_Bilinear_WASMSIMD(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   ptrdiff_t dst_stride,
                                   int dst_width) {
  int x;
  const uint8_t* s = src_ptr;
  const uint8_t* t = src_ptr + src_stride;
  uint8_t* d = dst_ptr;
  uint8_t* e = dst_ptr + dst_stride;
  const v128_t kEight = wasm_i16x8_splat(8);
  for (x = 0; x < dst_width - 15; x += 16) {
    v128_t s_lo, s_hi, t_lo, t_hi;
    ScaleRowUp2Madd31_Wasm(s, &s_lo, &s_hi);
    ScaleRowUp2Madd31_Wasm(t, &t_lo, &t_hi);
    s += 8;
    t += 8;
    const v128_t d_lo = wasm_u16x8_shr(
        wasm_i16x8_add(wasm_i16x8_add(wasm_i16x8_shl(s_lo, 1), s_lo),
                       wasm_i16x8_add(t_lo, kEight)),
        4);
    const v128_t d_hi = wasm_u16x8_shr(
        wasm_i16x8_add(wasm_i16x8_add(wasm_i16x8_shl(s_hi, 1), s_hi),
                       wasm_i16x8_add(t_hi, kEight)),
        4);
    const v128_t e_lo = wasm_u16x8_shr(
        wasm_i16x8_add(wasm_i16x8_add(wasm_i16x8_shl(t_lo, 1), t_lo),
                       wasm_i16x8_add(s_lo, kEight)),
        4);
    const v128_t e_hi = wasm_u16x8_shr(
        wasm_i16x8_add(wasm_i16x8_add(wasm_i16x8_shl(t_hi, 1), t_hi),
                       wasm_i16x8_add(s_hi, kEight)),
        4);
    wasm_v128_store(d, wasm_u8x16_narrow_i16x8(d_lo, d_hi));
    wasm_v128_store(e, wasm_u8x16_narrow_i16x8(e_lo, e_hi));
    d += 16;
    e += 16;
  }
}
#endif  // HAS_SCALEROWUP2_BILINEAR_WASMSIMD

#ifdef HAS_SCALEROWUP2_BILINEAR_RELAXEDSIMD
void ScaleRowUp2_Bilinear_RELAXEDSIMD(const uint8_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint8_t* dst_ptr,
                                      ptrdiff_t dst_stride,
                                      int dst_width) {
  int x;
  const uint8_t* s = src_ptr;
  const uint8_t* t = src_ptr + src_stride;
  uint8_t* d = dst_ptr;
  uint8_t* e = dst_ptr + dst_stride;
  const v128_t kBias2056 = wasm_i16x8_splat(2048 + 8);
  for (x = 0; x < dst_width - 15; x += 16) {
    v128_t s_lo, s_hi, t_lo, t_hi;
    ScaleRowUp2Madd31_Relaxed(s, &s_lo, &s_hi);
    ScaleRowUp2Madd31_Relaxed(t, &t_lo, &t_hi);
    s += 8;
    t += 8;
    const v128_t d_lo = wasm_u16x8_shr(
        wasm_i16x8_add(wasm_i16x8_add(wasm_i16x8_shl(s_lo, 1), s_lo),
                       wasm_i16x8_add(t_lo, kBias2056)),
        4);
    const v128_t d_hi = wasm_u16x8_shr(
        wasm_i16x8_add(wasm_i16x8_add(wasm_i16x8_shl(s_hi, 1), s_hi),
                       wasm_i16x8_add(t_hi, kBias2056)),
        4);
    const v128_t e_lo = wasm_u16x8_shr(
        wasm_i16x8_add(wasm_i16x8_add(wasm_i16x8_shl(t_lo, 1), t_lo),
                       wasm_i16x8_add(s_lo, kBias2056)),
        4);
    const v128_t e_hi = wasm_u16x8_shr(
        wasm_i16x8_add(wasm_i16x8_add(wasm_i16x8_shl(t_hi, 1), t_hi),
                       wasm_i16x8_add(s_hi, kBias2056)),
        4);
    wasm_v128_store(d, wasm_u8x16_narrow_i16x8(d_lo, d_hi));
    wasm_v128_store(e, wasm_u8x16_narrow_i16x8(e_lo, e_hi));
    d += 16;
    e += 16;
  }
}
#endif  // HAS_SCALEROWUP2_BILINEAR_RELAXEDSIMD

#if defined(HAS_SCALEUVROWUP2_LINEAR_WASMSIMD) || \
    defined(HAS_SCALEUVROWUP2_BILINEAR_WASMSIMD)
static inline void ScaleUVRowUp2Madd31_Wasm(const uint8_t* src,
                                            v128_t* out_lo,
                                            v128_t* out_hi) {
  const v128_t s0 = wasm_u16x8_load8x8(src);
  const v128_t s1 = wasm_u16x8_load8x8(src + 2);
  const v128_t near_lo = wasm_i16x8_shuffle(s0, s1, 0, 1, 8, 9, 2, 3, 10, 11);
  const v128_t far_lo = wasm_i16x8_shuffle(s0, s1, 8, 9, 0, 1, 10, 11, 2, 3);
  const v128_t near_hi = wasm_i16x8_shuffle(s0, s1, 4, 5, 12, 13, 6, 7, 14, 15);
  const v128_t far_hi = wasm_i16x8_shuffle(s0, s1, 12, 13, 4, 5, 14, 15, 6, 7);
  *out_lo = wasm_i16x8_add(wasm_i16x8_add(wasm_i16x8_shl(near_lo, 1), near_lo),
                           far_lo);
  *out_hi = wasm_i16x8_add(wasm_i16x8_add(wasm_i16x8_shl(near_hi, 1), near_hi),
                           far_hi);
}
#endif  // HAS_SCALEUVROWUP2_LINEAR_WASMSIMD ||
        // HAS_SCALEUVROWUP2_BILINEAR_WASMSIMD

#if defined(HAS_SCALEUVROWUP2_LINEAR_RELAXEDSIMD) || \
    defined(HAS_SCALEUVROWUP2_BILINEAR_RELAXEDSIMD)
static inline void ScaleUVRowUp2Madd31_Relaxed(const uint8_t* src,
                                               v128_t* out_lo,
                                               v128_t* out_hi) {
  const v128_t kBias80 = wasm_i8x16_splat(-128);
  const v128_t kUVMadd31 =
      wasm_i8x16_const(3, 1, 3, 1, 1, 3, 1, 3, 3, 1, 3, 1, 1, 3, 1, 3);
  const v128_t s0 = wasm_v128_xor(wasm_v128_load64_zero(src), kBias80);
  const v128_t s1 = wasm_v128_xor(wasm_v128_load64_zero(src + 2), kBias80);
  const v128_t lo = wasm_i8x16_shuffle(s0, s1, 0, 16, 1, 17, 0, 16, 1, 17, 2,
                                       18, 3, 19, 2, 18, 3, 19);
  const v128_t hi = wasm_i8x16_shuffle(s0, s1, 4, 20, 5, 21, 4, 20, 5, 21, 6,
                                       22, 7, 23, 6, 22, 7, 23);
  *out_lo = wasm_i16x8_relaxed_dot_i8x16_i7x16(lo, kUVMadd31);
  *out_hi = wasm_i16x8_relaxed_dot_i8x16_i7x16(hi, kUVMadd31);
}
#endif  // HAS_SCALEUVROWUP2_LINEAR_RELAXEDSIMD ||
        // HAS_SCALEUVROWUP2_BILINEAR_RELAXEDSIMD

#ifdef HAS_SCALEUVROWUP2_LINEAR_WASMSIMD
void ScaleUVRowUp2_Linear_WASMSIMD(const uint8_t* src_ptr,
                                   uint8_t* dst_ptr,
                                   int dst_width) {
  int x;
  const v128_t kTwo = wasm_i16x8_splat(2);
  for (x = 0; x < dst_width - 7; x += 8) {
    v128_t lo, hi;
    ScaleUVRowUp2Madd31_Wasm(src_ptr, &lo, &hi);
    src_ptr += 8;
    lo = wasm_u16x8_shr(wasm_i16x8_add(lo, kTwo), 2);
    hi = wasm_u16x8_shr(wasm_i16x8_add(hi, kTwo), 2);
    wasm_v128_store(dst_ptr, wasm_u8x16_narrow_i16x8(lo, hi));
    dst_ptr += 16;
  }
}
#endif  // HAS_SCALEUVROWUP2_LINEAR_WASMSIMD

#ifdef HAS_SCALEUVROWUP2_LINEAR_RELAXEDSIMD
void ScaleUVRowUp2_Linear_RELAXEDSIMD(const uint8_t* src_ptr,
                                      uint8_t* dst_ptr,
                                      int dst_width) {
  int x;
  const v128_t kBias514 = wasm_i16x8_splat(512 + 2);
  for (x = 0; x < dst_width - 7; x += 8) {
    v128_t lo, hi;
    ScaleUVRowUp2Madd31_Relaxed(src_ptr, &lo, &hi);
    src_ptr += 8;
    lo = wasm_u16x8_shr(wasm_i16x8_add(lo, kBias514), 2);
    hi = wasm_u16x8_shr(wasm_i16x8_add(hi, kBias514), 2);
    wasm_v128_store(dst_ptr, wasm_u8x16_narrow_i16x8(lo, hi));
    dst_ptr += 16;
  }
}
#endif  // HAS_SCALEUVROWUP2_LINEAR_RELAXEDSIMD

#ifdef HAS_SCALEUVROWUP2_BILINEAR_WASMSIMD
void ScaleUVRowUp2_Bilinear_WASMSIMD(const uint8_t* src_ptr,
                                     ptrdiff_t src_stride,
                                     uint8_t* dst_ptr,
                                     ptrdiff_t dst_stride,
                                     int dst_width) {
  int x;
  const uint8_t* s = src_ptr;
  const uint8_t* t = src_ptr + src_stride;
  uint8_t* d = dst_ptr;
  uint8_t* e = dst_ptr + dst_stride;
  const v128_t kEight = wasm_i16x8_splat(8);
  for (x = 0; x < dst_width - 7; x += 8) {
    v128_t s_lo, s_hi, t_lo, t_hi;
    ScaleUVRowUp2Madd31_Wasm(s, &s_lo, &s_hi);
    ScaleUVRowUp2Madd31_Wasm(t, &t_lo, &t_hi);
    s += 8;
    t += 8;
    const v128_t d_lo = wasm_u16x8_shr(
        wasm_i16x8_add(wasm_i16x8_add(wasm_i16x8_shl(s_lo, 1), s_lo),
                       wasm_i16x8_add(t_lo, kEight)),
        4);
    const v128_t d_hi = wasm_u16x8_shr(
        wasm_i16x8_add(wasm_i16x8_add(wasm_i16x8_shl(s_hi, 1), s_hi),
                       wasm_i16x8_add(t_hi, kEight)),
        4);
    const v128_t e_lo = wasm_u16x8_shr(
        wasm_i16x8_add(wasm_i16x8_add(wasm_i16x8_shl(t_lo, 1), t_lo),
                       wasm_i16x8_add(s_lo, kEight)),
        4);
    const v128_t e_hi = wasm_u16x8_shr(
        wasm_i16x8_add(wasm_i16x8_add(wasm_i16x8_shl(t_hi, 1), t_hi),
                       wasm_i16x8_add(s_hi, kEight)),
        4);
    wasm_v128_store(d, wasm_u8x16_narrow_i16x8(d_lo, d_hi));
    wasm_v128_store(e, wasm_u8x16_narrow_i16x8(e_lo, e_hi));
    d += 16;
    e += 16;
  }
}
#endif  // HAS_SCALEUVROWUP2_BILINEAR_WASMSIMD

#ifdef HAS_SCALEUVROWUP2_BILINEAR_RELAXEDSIMD
void ScaleUVRowUp2_Bilinear_RELAXEDSIMD(const uint8_t* src_ptr,
                                        ptrdiff_t src_stride,
                                        uint8_t* dst_ptr,
                                        ptrdiff_t dst_stride,
                                        int dst_width) {
  int x;
  const uint8_t* s = src_ptr;
  const uint8_t* t = src_ptr + src_stride;
  uint8_t* d = dst_ptr;
  uint8_t* e = dst_ptr + dst_stride;
  const v128_t kBias2056 = wasm_i16x8_splat(2048 + 8);
  for (x = 0; x < dst_width - 7; x += 8) {
    v128_t s_lo, s_hi, t_lo, t_hi;
    ScaleUVRowUp2Madd31_Relaxed(s, &s_lo, &s_hi);
    ScaleUVRowUp2Madd31_Relaxed(t, &t_lo, &t_hi);
    s += 8;
    t += 8;
    const v128_t d_lo = wasm_u16x8_shr(
        wasm_i16x8_add(wasm_i16x8_add(wasm_i16x8_shl(s_lo, 1), s_lo),
                       wasm_i16x8_add(t_lo, kBias2056)),
        4);
    const v128_t d_hi = wasm_u16x8_shr(
        wasm_i16x8_add(wasm_i16x8_add(wasm_i16x8_shl(s_hi, 1), s_hi),
                       wasm_i16x8_add(t_hi, kBias2056)),
        4);
    const v128_t e_lo = wasm_u16x8_shr(
        wasm_i16x8_add(wasm_i16x8_add(wasm_i16x8_shl(t_lo, 1), t_lo),
                       wasm_i16x8_add(s_lo, kBias2056)),
        4);
    const v128_t e_hi = wasm_u16x8_shr(
        wasm_i16x8_add(wasm_i16x8_add(wasm_i16x8_shl(t_hi, 1), t_hi),
                       wasm_i16x8_add(s_hi, kBias2056)),
        4);
    wasm_v128_store(d, wasm_u8x16_narrow_i16x8(d_lo, d_hi));
    wasm_v128_store(e, wasm_u8x16_narrow_i16x8(e_lo, e_hi));
    d += 16;
    e += 16;
  }
}
#endif  // HAS_SCALEUVROWUP2_BILINEAR_RELAXEDSIMD

// Rounding-down 16-bit unsigned average: (a + b) >> 1.
#if defined(HAS_SCALEROWDOWN34_16_WASMSIMD) ||     \
    defined(HAS_SCALEROWUP2_LINEAR_16_WASMSIMD) || \
    defined(HAS_SCALEUVROWUP2_LINEAR_16_WASMSIMD)
static inline v128_t AvgFloor16(v128_t a, v128_t b) {
  return wasm_i16x8_sub(
      wasm_u16x8_avgr(a, b),
      wasm_v128_and(wasm_v128_xor(a, b), wasm_i16x8_const_splat(1)));
}
#endif

#ifdef HAS_SCALEROWDOWN4_16_WASMSIMD
// Point sample 32 uint16 pixels to 8, keeping pixel 2 of every 4.
void ScaleRowDown4_16_WASMSIMD(const uint16_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint16_t* dst_ptr,
                               int dst_width) {
  (void)src_stride;
  while (dst_width > 0) {
    v128_t a =
        wasm_i16x8_shuffle(wasm_v128_load(src_ptr), wasm_v128_load(src_ptr + 8),
                           2, 6, 10, 14, 0, 0, 0, 0);
    v128_t b = wasm_i16x8_shuffle(wasm_v128_load(src_ptr + 16),
                                  wasm_v128_load(src_ptr + 24), 2, 6, 10, 14, 0,
                                  0, 0, 0);
    wasm_v128_store(dst_ptr, wasm_i64x2_shuffle(a, b, 0, 2));
    src_ptr += 32;
    dst_ptr += 8;
    dst_width -= 8;
  }
}

// Average 4x4 boxes of uint16: (sum + 8) >> 4.  4 pixels per loop.
void ScaleRowDown4Box_16_WASMSIMD(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width) {
  const v128_t eight = wasm_i32x4_const_splat(8);
  while (dst_width > 0) {
    v128_t a = wasm_i32x4_const_splat(0);
    v128_t b = wasm_i32x4_const_splat(0);
    const uint16_t* s = src_ptr;
    for (int i = 0; i < 4; ++i) {
      a = wasm_i32x4_add(a,
                         wasm_u32x4_extadd_pairwise_u16x8(wasm_v128_load(s)));
      b = wasm_i32x4_add(
          b, wasm_u32x4_extadd_pairwise_u16x8(wasm_v128_load(s + 8)));
      s += src_stride;
    }
    v128_t sum = wasm_i32x4_add(wasm_i32x4_shuffle(a, b, 0, 2, 4, 6),
                                wasm_i32x4_shuffle(a, b, 1, 3, 5, 7));
    v128_t avg = wasm_u32x4_shr(wasm_i32x4_add(sum, eight), 4);
    wasm_v128_store64_lane(dst_ptr, wasm_u16x8_narrow_i32x4(avg, avg), 0);
    src_ptr += 16;
    dst_ptr += 4;
    dst_width -= 4;
  }
}
#endif  // HAS_SCALEROWDOWN4_16_WASMSIMD

#ifdef HAS_SCALEROWDOWN34_16_WASMSIMD
// Point sample 8 uint16 pixels to 6, keeping pixels 0, 1 and 3 of every 4.
void ScaleRowDown34_16_WASMSIMD(const uint16_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint16_t* dst_ptr,
                                int dst_width) {
  (void)src_stride;
  while (dst_width > 0) {
    v128_t s = wasm_v128_load(src_ptr);
    v128_t d = wasm_i16x8_shuffle(s, s, 0, 1, 3, 4, 5, 7, 0, 0);
    wasm_v128_store64_lane(dst_ptr, d, 0);
    wasm_v128_store32_lane(dst_ptr + 4, d, 2);
    src_ptr += 8;
    dst_ptr += 6;
    dst_width -= 6;
  }
}

// Horizontal 4-to-3 filter of 8 uint16 pixels packed directly into lanes 0..5.
static inline v128_t Filter34_16(v128_t s) {
  v128_t p = wasm_i16x8_shuffle(s, s, 0, 1, 3, 4, 5, 7, 0, 0);
  v128_t a = wasm_i16x8_shuffle(s, s, 0, 2, 2, 4, 6, 6, 0, 0);
  v128_t b = wasm_i16x8_shuffle(s, s, 1, 2, 3, 5, 6, 7, 0, 0);
  return wasm_u16x8_avgr(p, AvgFloor16(a, b));
}

void ScaleRowDown34_0_Box_16_WASMSIMD(const uint16_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint16_t* dst_ptr,
                                      int dst_width) {
  const uint16_t* t = src_ptr + src_stride;
  while (dst_width > 0) {
    v128_t f0 = Filter34_16(wasm_v128_load(src_ptr));
    v128_t f1 = Filter34_16(wasm_v128_load(t));
    v128_t d = wasm_u16x8_avgr(f0, AvgFloor16(f0, f1));
    wasm_v128_store64_lane(dst_ptr, d, 0);
    wasm_v128_store32_lane(dst_ptr + 4, d, 2);
    src_ptr += 8;
    t += 8;
    dst_ptr += 6;
    dst_width -= 6;
  }
}

void ScaleRowDown34_1_Box_16_WASMSIMD(const uint16_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint16_t* dst_ptr,
                                      int dst_width) {
  const uint16_t* t = src_ptr + src_stride;
  while (dst_width > 0) {
    v128_t f0 = Filter34_16(wasm_v128_load(src_ptr));
    v128_t f1 = Filter34_16(wasm_v128_load(t));
    v128_t d = wasm_u16x8_avgr(f0, f1);
    wasm_v128_store64_lane(dst_ptr, d, 0);
    wasm_v128_store32_lane(dst_ptr + 4, d, 2);
    src_ptr += 8;
    t += 8;
    dst_ptr += 6;
    dst_width -= 6;
  }
}
#endif  // HAS_SCALEROWDOWN34_16_WASMSIMD

#ifdef HAS_SCALEROWDOWN38_16_WASMSIMD
// Point sample 16 uint16 pixels to 6, keeping pixels 0, 3 and 6 of every 8.
void ScaleRowDown38_16_WASMSIMD(const uint16_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint16_t* dst_ptr,
                                int dst_width) {
  (void)src_stride;
  while (dst_width > 0) {
    v128_t d =
        wasm_i16x8_shuffle(wasm_v128_load(src_ptr), wasm_v128_load(src_ptr + 8),
                           0, 3, 6, 8, 11, 14, 0, 0);
    wasm_v128_store64_lane(dst_ptr, d, 0);
    wasm_v128_store32_lane(dst_ptr + 4, d, 2);
    src_ptr += 16;
    dst_ptr += 6;
    dst_width -= 6;
  }
}

// Horizontal 8-to-3 sum of u32 column sums (lo = cols 0..3, hi = cols 4..7),
// scaled by k in lanes 0..2 (lane 3 of k is 0).
static inline v128_t Sum38_16(v128_t lo, v128_t hi, v128_t k) {
  v128_t v0 = wasm_i32x4_shuffle(lo, hi, 0, 3, 6, 6);
  v128_t v1 = wasm_i32x4_shuffle(lo, hi, 1, 4, 7, 7);
  v128_t v2 =
      wasm_i32x4_replace_lane(wasm_i32x4_shuffle(lo, hi, 2, 5, 0, 0), 2, 0);
  v128_t sum = wasm_i32x4_add(wasm_i32x4_add(v0, v1), v2);
  return wasm_u32x4_shr(wasm_i32x4_mul(sum, k), 16);
}

static inline void Store38_16(uint16_t* dst_ptr, v128_t r0, v128_t r1) {
  v128_t p = wasm_u16x8_narrow_i32x4(r0, r1);
  v128_t d = wasm_i16x8_shuffle(p, p, 0, 1, 2, 4, 5, 6, 0, 0);
  wasm_v128_store64_lane(dst_ptr, d, 0);
  wasm_v128_store32_lane(dst_ptr + 4, d, 2);
}

void ScaleRowDown38_3_Box_16_WASMSIMD(const uint16_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint16_t* dst_ptr,
                                      int dst_width) {
  const v128_t k = wasm_i32x4_const(65536 / 9, 65536 / 9, 65536 / 6, 0);
  while (dst_width > 0) {
    v128_t r[2];
    for (int g = 0; g < 2; ++g) {
      const uint16_t* p = src_ptr + g * 8;
      v128_t s0 = wasm_v128_load(p);
      v128_t s1 = wasm_v128_load(p + src_stride);
      v128_t s2 = wasm_v128_load(p + src_stride * 2);
      v128_t lo =
          wasm_i32x4_add(wasm_i32x4_add(wasm_u32x4_extend_low_u16x8(s0),
                                        wasm_u32x4_extend_low_u16x8(s1)),
                         wasm_u32x4_extend_low_u16x8(s2));
      v128_t hi =
          wasm_i32x4_add(wasm_i32x4_add(wasm_u32x4_extend_high_u16x8(s0),
                                        wasm_u32x4_extend_high_u16x8(s1)),
                         wasm_u32x4_extend_high_u16x8(s2));
      r[g] = Sum38_16(lo, hi, k);
    }
    Store38_16(dst_ptr, r[0], r[1]);
    src_ptr += 16;
    dst_ptr += 6;
    dst_width -= 6;
  }
}

void ScaleRowDown38_2_Box_16_WASMSIMD(const uint16_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint16_t* dst_ptr,
                                      int dst_width) {
  const v128_t k = wasm_i32x4_const(65536 / 6, 65536 / 6, 65536 / 4, 0);
  while (dst_width > 0) {
    v128_t r[2];
    for (int g = 0; g < 2; ++g) {
      const uint16_t* p = src_ptr + g * 8;
      v128_t s0 = wasm_v128_load(p);
      v128_t s1 = wasm_v128_load(p + src_stride);
      v128_t lo = wasm_i32x4_add(wasm_u32x4_extend_low_u16x8(s0),
                                 wasm_u32x4_extend_low_u16x8(s1));
      v128_t hi = wasm_i32x4_add(wasm_u32x4_extend_high_u16x8(s0),
                                 wasm_u32x4_extend_high_u16x8(s1));
      r[g] = Sum38_16(lo, hi, k);
    }
    Store38_16(dst_ptr, r[0], r[1]);
    src_ptr += 16;
    dst_ptr += 6;
    dst_width -= 6;
  }
}
#endif  // HAS_SCALEROWDOWN38_16_WASMSIMD

#ifdef HAS_SCALEROWUP2_LINEAR_16_WASMSIMD
void ScaleRowUp2_Linear_16_WASMSIMD(const uint16_t* src_ptr,
                                    uint16_t* dst_ptr,
                                    int dst_width) {
  while (dst_width >= 8) {
    v128_t s0 = wasm_v128_load64_zero(src_ptr);
    v128_t s1 = wasm_v128_load64_zero(src_ptr + 1);
    v128_t near = wasm_i16x8_shuffle(s0, s1, 0, 8, 1, 9, 2, 10, 3, 11);
    v128_t far = wasm_i16x8_shuffle(s0, s1, 8, 0, 9, 1, 10, 2, 11, 3);
    wasm_v128_store(dst_ptr, wasm_u16x8_avgr(near, AvgFloor16(near, far)));
    src_ptr += 4;
    dst_ptr += 8;
    dst_width -= 8;
  }
}
#endif  // HAS_SCALEROWUP2_LINEAR_16_WASMSIMD

#ifdef HAS_SCALEROWUP2_BILINEAR_16_WASMSIMD
static inline void ScaleRowUp2Madd31_16_Wasm(const uint16_t* src,
                                             v128_t* out_lo,
                                             v128_t* out_hi) {
  v128_t s0 = wasm_u32x4_load16x4(src);
  v128_t s1 = wasm_u32x4_load16x4(src + 1);
  v128_t near_lo = wasm_i32x4_shuffle(s0, s1, 0, 4, 1, 5);
  v128_t far_lo = wasm_i32x4_shuffle(s0, s1, 4, 0, 5, 1);
  v128_t near_hi = wasm_i32x4_shuffle(s0, s1, 2, 6, 3, 7);
  v128_t far_hi = wasm_i32x4_shuffle(s0, s1, 6, 2, 7, 3);
  *out_lo = wasm_i32x4_add(wasm_i32x4_add(wasm_i32x4_shl(near_lo, 1), near_lo),
                           far_lo);
  *out_hi = wasm_i32x4_add(wasm_i32x4_add(wasm_i32x4_shl(near_hi, 1), near_hi),
                           far_hi);
}

void ScaleRowUp2_Bilinear_16_WASMSIMD(const uint16_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint16_t* dst_ptr,
                                      ptrdiff_t dst_stride,
                                      int dst_width) {
  const uint16_t* s = src_ptr;
  const uint16_t* t = src_ptr + src_stride;
  uint16_t* d = dst_ptr;
  uint16_t* e = dst_ptr + dst_stride;
  const v128_t kEight = wasm_i32x4_const_splat(8);
  while (dst_width >= 8) {
    v128_t s_lo, s_hi, t_lo, t_hi;
    ScaleRowUp2Madd31_16_Wasm(s, &s_lo, &s_hi);
    ScaleRowUp2Madd31_16_Wasm(t, &t_lo, &t_hi);
    s += 4;
    t += 4;
    v128_t d_lo = wasm_u32x4_shr(
        wasm_i32x4_add(wasm_i32x4_add(wasm_i32x4_shl(s_lo, 1), s_lo),
                       wasm_i32x4_add(t_lo, kEight)),
        4);
    v128_t d_hi = wasm_u32x4_shr(
        wasm_i32x4_add(wasm_i32x4_add(wasm_i32x4_shl(s_hi, 1), s_hi),
                       wasm_i32x4_add(t_hi, kEight)),
        4);
    v128_t e_lo = wasm_u32x4_shr(
        wasm_i32x4_add(wasm_i32x4_add(wasm_i32x4_shl(t_lo, 1), t_lo),
                       wasm_i32x4_add(s_lo, kEight)),
        4);
    v128_t e_hi = wasm_u32x4_shr(
        wasm_i32x4_add(wasm_i32x4_add(wasm_i32x4_shl(t_hi, 1), t_hi),
                       wasm_i32x4_add(s_hi, kEight)),
        4);
    wasm_v128_store(d, wasm_u16x8_narrow_i32x4(d_lo, d_hi));
    wasm_v128_store(e, wasm_u16x8_narrow_i32x4(e_lo, e_hi));
    d += 8;
    e += 8;
    dst_width -= 8;
  }
}
#endif  // HAS_SCALEROWUP2_BILINEAR_16_WASMSIMD

#ifdef HAS_SCALEUVROWUP2_LINEAR_16_WASMSIMD
void ScaleUVRowUp2_Linear_16_WASMSIMD(const uint16_t* src_ptr,
                                      uint16_t* dst_ptr,
                                      int dst_width) {
  while (dst_width >= 4) {
    v128_t s0 = wasm_v128_load64_zero(src_ptr);
    v128_t s1 = wasm_v128_load64_zero(src_ptr + 2);
    v128_t near = wasm_i16x8_shuffle(s0, s1, 0, 1, 8, 9, 2, 3, 10, 11);
    v128_t far = wasm_i16x8_shuffle(s0, s1, 8, 9, 0, 1, 10, 11, 2, 3);
    wasm_v128_store(dst_ptr, wasm_u16x8_avgr(near, AvgFloor16(near, far)));
    src_ptr += 4;
    dst_ptr += 8;
    dst_width -= 4;
  }
}
#endif  // HAS_SCALEUVROWUP2_LINEAR_16_WASMSIMD

#ifdef HAS_SCALEUVROWUP2_BILINEAR_16_WASMSIMD
static inline void ScaleUVRowUp2Madd31_16_Wasm(const uint16_t* src,
                                               v128_t* out_lo,
                                               v128_t* out_hi) {
  v128_t s0 = wasm_u32x4_load16x4(src);
  v128_t s1 = wasm_u32x4_load16x4(src + 2);
  v128_t near_lo = wasm_i32x4_shuffle(s0, s1, 0, 1, 4, 5);
  v128_t far_lo = wasm_i32x4_shuffle(s0, s1, 4, 5, 0, 1);
  v128_t near_hi = wasm_i32x4_shuffle(s0, s1, 2, 3, 6, 7);
  v128_t far_hi = wasm_i32x4_shuffle(s0, s1, 6, 7, 2, 3);
  *out_lo = wasm_i32x4_add(wasm_i32x4_add(wasm_i32x4_shl(near_lo, 1), near_lo),
                           far_lo);
  *out_hi = wasm_i32x4_add(wasm_i32x4_add(wasm_i32x4_shl(near_hi, 1), near_hi),
                           far_hi);
}

void ScaleUVRowUp2_Bilinear_16_WASMSIMD(const uint16_t* src_ptr,
                                        ptrdiff_t src_stride,
                                        uint16_t* dst_ptr,
                                        ptrdiff_t dst_stride,
                                        int dst_width) {
  const uint16_t* s = src_ptr;
  const uint16_t* t = src_ptr + src_stride;
  uint16_t* d = dst_ptr;
  uint16_t* e = dst_ptr + dst_stride;
  const v128_t kEight = wasm_i32x4_const_splat(8);
  while (dst_width >= 4) {
    v128_t s_lo, s_hi, t_lo, t_hi;
    ScaleUVRowUp2Madd31_16_Wasm(s, &s_lo, &s_hi);
    ScaleUVRowUp2Madd31_16_Wasm(t, &t_lo, &t_hi);
    s += 4;
    t += 4;
    v128_t d_lo = wasm_u32x4_shr(
        wasm_i32x4_add(wasm_i32x4_add(wasm_i32x4_shl(s_lo, 1), s_lo),
                       wasm_i32x4_add(t_lo, kEight)),
        4);
    v128_t d_hi = wasm_u32x4_shr(
        wasm_i32x4_add(wasm_i32x4_add(wasm_i32x4_shl(s_hi, 1), s_hi),
                       wasm_i32x4_add(t_hi, kEight)),
        4);
    v128_t e_lo = wasm_u32x4_shr(
        wasm_i32x4_add(wasm_i32x4_add(wasm_i32x4_shl(t_lo, 1), t_lo),
                       wasm_i32x4_add(s_lo, kEight)),
        4);
    v128_t e_hi = wasm_u32x4_shr(
        wasm_i32x4_add(wasm_i32x4_add(wasm_i32x4_shl(t_hi, 1), t_hi),
                       wasm_i32x4_add(s_hi, kEight)),
        4);
    wasm_v128_store(d, wasm_u16x8_narrow_i32x4(d_lo, d_hi));
    wasm_v128_store(e, wasm_u16x8_narrow_i32x4(e_lo, e_hi));
    d += 8;
    e += 8;
    dst_width -= 4;
  }
}
#endif  // HAS_SCALEUVROWUP2_BILINEAR_16_WASMSIMD

#ifdef HAS_SCALECOLS_WASMSIMD
void ScaleCols_WASMSIMD(uint8_t* dst_ptr,
                        const uint8_t* src_ptr,
                        int dst_width,
                        int x,
                        int dx) {
  int64_t x64 = (int64_t)x;
  v128_t v = wasm_i8x16_const_splat(0);
  while (dst_width >= 16) {
    v = wasm_v128_load8_lane(src_ptr + (x64 >> 16), v, 0);
    x64 += dx;
    v = wasm_v128_load8_lane(src_ptr + (x64 >> 16), v, 1);
    x64 += dx;
    v = wasm_v128_load8_lane(src_ptr + (x64 >> 16), v, 2);
    x64 += dx;
    v = wasm_v128_load8_lane(src_ptr + (x64 >> 16), v, 3);
    x64 += dx;
    v = wasm_v128_load8_lane(src_ptr + (x64 >> 16), v, 4);
    x64 += dx;
    v = wasm_v128_load8_lane(src_ptr + (x64 >> 16), v, 5);
    x64 += dx;
    v = wasm_v128_load8_lane(src_ptr + (x64 >> 16), v, 6);
    x64 += dx;
    v = wasm_v128_load8_lane(src_ptr + (x64 >> 16), v, 7);
    x64 += dx;
    v = wasm_v128_load8_lane(src_ptr + (x64 >> 16), v, 8);
    x64 += dx;
    v = wasm_v128_load8_lane(src_ptr + (x64 >> 16), v, 9);
    x64 += dx;
    v = wasm_v128_load8_lane(src_ptr + (x64 >> 16), v, 10);
    x64 += dx;
    v = wasm_v128_load8_lane(src_ptr + (x64 >> 16), v, 11);
    x64 += dx;
    v = wasm_v128_load8_lane(src_ptr + (x64 >> 16), v, 12);
    x64 += dx;
    v = wasm_v128_load8_lane(src_ptr + (x64 >> 16), v, 13);
    x64 += dx;
    v = wasm_v128_load8_lane(src_ptr + (x64 >> 16), v, 14);
    x64 += dx;
    v = wasm_v128_load8_lane(src_ptr + (x64 >> 16), v, 15);
    x64 += dx;
    wasm_v128_store(dst_ptr, v);
    dst_ptr += 16;
    dst_width -= 16;
  }
  while (dst_width > 0) {
    *dst_ptr++ = src_ptr[x64 >> 16];
    x64 += dx;
    --dst_width;
  }
}
#endif  // HAS_SCALECOLS_WASMSIMD

#ifdef HAS_SCALECOLS_16_WASMSIMD
void ScaleCols_16_WASMSIMD(uint16_t* dst_ptr,
                           const uint16_t* src_ptr,
                           int dst_width,
                           int x,
                           int dx) {
  int64_t x64 = (int64_t)x;
  v128_t v = wasm_i16x8_const_splat(0);
  while (dst_width >= 8) {
    v = wasm_v128_load16_lane(src_ptr + (x64 >> 16), v, 0);
    x64 += dx;
    v = wasm_v128_load16_lane(src_ptr + (x64 >> 16), v, 1);
    x64 += dx;
    v = wasm_v128_load16_lane(src_ptr + (x64 >> 16), v, 2);
    x64 += dx;
    v = wasm_v128_load16_lane(src_ptr + (x64 >> 16), v, 3);
    x64 += dx;
    v = wasm_v128_load16_lane(src_ptr + (x64 >> 16), v, 4);
    x64 += dx;
    v = wasm_v128_load16_lane(src_ptr + (x64 >> 16), v, 5);
    x64 += dx;
    v = wasm_v128_load16_lane(src_ptr + (x64 >> 16), v, 6);
    x64 += dx;
    v = wasm_v128_load16_lane(src_ptr + (x64 >> 16), v, 7);
    x64 += dx;
    wasm_v128_store(dst_ptr, v);
    dst_ptr += 8;
    dst_width -= 8;
  }
  while (dst_width > 0) {
    *dst_ptr++ = src_ptr[x64 >> 16];
    x64 += dx;
    --dst_width;
  }
}
#endif  // HAS_SCALECOLS_16_WASMSIMD

#ifdef HAS_SCALECOLSUP2_WASMSIMD
void ScaleColsUp2_WASMSIMD(uint8_t* dst_ptr,
                           const uint8_t* src_ptr,
                           int dst_width,
                           int x,
                           int dx) {
  (void)x;
  (void)dx;
  while (dst_width >= 16) {
    v128_t s = wasm_v128_load64_zero(src_ptr);
    v128_t t = wasm_v128_load64_splat(src_ptr);
    wasm_v128_store(
        dst_ptr, wasm_i8x16_shuffle(s, t, 0, 16, 1, 17, 2, 18, 3, 19, 4, 20, 5,
                                    21, 6, 22, 7, 23));
    src_ptr += 8;
    dst_ptr += 16;
    dst_width -= 16;
  }
  while (dst_width >= 2) {
    uint8_t p = *src_ptr++;
    dst_ptr[0] = p;
    dst_ptr[1] = p;
    dst_ptr += 2;
    dst_width -= 2;
  }
  if (dst_width > 0) {
    dst_ptr[0] = src_ptr[0];
  }
}
#endif  // HAS_SCALECOLSUP2_WASMSIMD

#ifdef HAS_SCALECOLSUP2_16_WASMSIMD
void ScaleColsUp2_16_WASMSIMD(uint16_t* dst_ptr,
                              const uint16_t* src_ptr,
                              int dst_width,
                              int x,
                              int dx) {
  (void)x;
  (void)dx;
  while (dst_width >= 8) {
    v128_t s = wasm_v128_load64_zero(src_ptr);
    v128_t t = wasm_v128_load64_splat(src_ptr);
    wasm_v128_store(dst_ptr,
                    wasm_i16x8_shuffle(s, t, 0, 8, 1, 9, 2, 10, 3, 11));
    src_ptr += 4;
    dst_ptr += 8;
    dst_width -= 8;
  }
  while (dst_width >= 2) {
    uint16_t p = *src_ptr++;
    dst_ptr[0] = p;
    dst_ptr[1] = p;
    dst_ptr += 2;
    dst_width -= 2;
  }
  if (dst_width > 0) {
    dst_ptr[0] = src_ptr[0];
  }
}
#endif  // HAS_SCALECOLSUP2_16_WASMSIMD

#ifdef HAS_SCALEUVROWDOWNEVENBOX_WASMSIMD
void ScaleUVRowDownEvenBox_WASMSIMD(const uint8_t* src_uv,
                                    ptrdiff_t src_stride,
                                    int src_stepx,
                                    uint8_t* dst_uv,
                                    int dst_width) {
  const ptrdiff_t step = (ptrdiff_t)src_stepx * 2;
  const uint8_t* t_uv = src_uv + src_stride;
  const v128_t kTwo = wasm_i16x8_const_splat(2);
  while (dst_width >= 4) {
    v128_t s = wasm_v128_load32_zero(src_uv);
    s = wasm_v128_load32_lane(src_uv + step, s, 1);
    s = wasm_v128_load32_lane(src_uv + step * 2, s, 2);
    s = wasm_v128_load32_lane(src_uv + step * 3, s, 3);
    v128_t t = wasm_v128_load32_zero(t_uv);
    t = wasm_v128_load32_lane(t_uv + step, t, 1);
    t = wasm_v128_load32_lane(t_uv + step * 2, t, 2);
    t = wasm_v128_load32_lane(t_uv + step * 3, t, 3);
    v128_t sa = wasm_u16x8_extend_low_u8x16(
        wasm_i16x8_shuffle(s, s, 0, 2, 4, 6, 0, 2, 4, 6));
    v128_t sb = wasm_u16x8_extend_low_u8x16(
        wasm_i16x8_shuffle(s, s, 1, 3, 5, 7, 1, 3, 5, 7));
    v128_t ta = wasm_u16x8_extend_low_u8x16(
        wasm_i16x8_shuffle(t, t, 0, 2, 4, 6, 0, 2, 4, 6));
    v128_t tb = wasm_u16x8_extend_low_u8x16(
        wasm_i16x8_shuffle(t, t, 1, 3, 5, 7, 1, 3, 5, 7));
    v128_t sum = wasm_i16x8_add(wasm_i16x8_add(sa, sb), wasm_i16x8_add(ta, tb));
    v128_t avg = wasm_u16x8_shr(wasm_i16x8_add(sum, kTwo), 2);
    wasm_v128_store64_lane(dst_uv, wasm_u8x16_narrow_i16x8(avg, avg), 0);
    src_uv += step * 4;
    t_uv += step * 4;
    dst_uv += 8;
    dst_width -= 4;
  }
}
#endif  // HAS_SCALEUVROWDOWNEVENBOX_WASMSIMD

#if defined(HAS_SCALEADDCOLS1_16_WASMSIMD) || \
    defined(HAS_SCALEADDCOLS2_16_WASMSIMD)
static inline uint32_t SumU32_Wasm(const uint32_t* p, int n) {
  v128_t acc = wasm_i32x4_const_splat(0);
  while (n >= 4) {
    acc = wasm_i32x4_add(acc, wasm_v128_load(p));
    p += 4;
    n -= 4;
  }
  acc = wasm_i32x4_add(acc, wasm_i32x4_shuffle(acc, acc, 2, 3, 0, 1));
  uint32_t sum = (uint32_t)wasm_i32x4_extract_lane(acc, 0) +
                 (uint32_t)wasm_i32x4_extract_lane(acc, 1);
  while (n > 0) {
    sum += *p++;
    --n;
  }
  return sum;
}
#endif

#if defined(HAS_SCALEADDCOLS3_WASMSIMD) || defined(HAS_SCALEADDCOLS4_WASMSIMD)
static inline v128_t MulHiScaleU16x8_Wasm(v128_t sum, v128_t scalev) {
  v128_t lo = wasm_u32x4_extmul_low_u16x8(sum, scalev);
  v128_t hi = wasm_u32x4_extmul_high_u16x8(sum, scalev);
  return wasm_i8x16_shuffle(lo, hi, 2, 6, 10, 14, 18, 22, 26, 30, 0, 0, 0, 0, 0,
                            0, 0, 0);
}
#endif

#if defined(HAS_SCALEADDCOLS1_WASMSIMD) || defined(HAS_SCALEADDCOLS2_WASMSIMD)
static inline uint32_t SumU16_Wasm(const uint16_t* p, int n) {
  v128_t acc = wasm_i16x8_const_splat(0);
  while (n >= 8) {
    acc = wasm_i16x8_add(acc, wasm_v128_load(p));
    p += 8;
    n -= 8;
  }
  v128_t s32 = wasm_u32x4_extadd_pairwise_u16x8(acc);
  s32 = wasm_i32x4_add(s32, wasm_i32x4_shuffle(s32, s32, 2, 3, 0, 1));
  uint32_t sum = (uint32_t)wasm_i32x4_extract_lane(s32, 0) +
                 (uint32_t)wasm_i32x4_extract_lane(s32, 1);
  while (n > 0) {
    sum += *p++;
    --n;
  }
  return sum;
}
#endif

#ifdef HAS_SCALEADDCOLS3_WASMSIMD
void ScaleAddCols3_WASMSIMD(int dst_width,
                            int scaleval,
                            const uint16_t* src_ptr,
                            uint8_t* dst_ptr) {
  const v128_t scalev = wasm_i16x8_splat((int16_t)scaleval);
  while (dst_width > 0) {
    v128_t s0 = wasm_v128_load(src_ptr);
    v128_t s1 = wasm_v128_load(src_ptr + 8);
    v128_t s2 = wasm_v128_load(src_ptr + 16);
    v128_t a =
        wasm_i16x8_shuffle(wasm_i16x8_shuffle(s0, s1, 0, 3, 6, 9, 12, 15, 0, 0),
                           s2, 0, 1, 2, 3, 4, 5, 10, 13);
    v128_t b =
        wasm_i16x8_shuffle(wasm_i16x8_shuffle(s0, s1, 1, 4, 7, 10, 13, 0, 0, 0),
                           s2, 0, 1, 2, 3, 4, 8, 11, 14);
    v128_t c =
        wasm_i16x8_shuffle(wasm_i16x8_shuffle(s0, s1, 2, 5, 8, 11, 14, 0, 0, 0),
                           s2, 0, 1, 2, 3, 4, 9, 12, 15);
    v128_t sum = wasm_i16x8_add(wasm_i16x8_add(a, b), c);
    wasm_v128_store64_lane(dst_ptr, MulHiScaleU16x8_Wasm(sum, scalev), 0);
    src_ptr += 24;
    dst_ptr += 8;
    dst_width -= 8;
  }
}
#endif  // HAS_SCALEADDCOLS3_WASMSIMD

#ifdef HAS_SCALEADDCOLS4_WASMSIMD
void ScaleAddCols4_WASMSIMD(int dst_width,
                            int scaleval,
                            const uint16_t* src_ptr,
                            uint8_t* dst_ptr) {
  const v128_t scalev = wasm_i16x8_splat((int16_t)scaleval);
  while (dst_width > 0) {
    v128_t s0 = wasm_v128_load(src_ptr);
    v128_t s1 = wasm_v128_load(src_ptr + 8);
    v128_t s2 = wasm_v128_load(src_ptr + 16);
    v128_t s3 = wasm_v128_load(src_ptr + 24);
    v128_t p0 =
        wasm_i16x8_add(wasm_i16x8_shuffle(s0, s1, 0, 2, 4, 6, 8, 10, 12, 14),
                       wasm_i16x8_shuffle(s0, s1, 1, 3, 5, 7, 9, 11, 13, 15));
    v128_t p1 =
        wasm_i16x8_add(wasm_i16x8_shuffle(s2, s3, 0, 2, 4, 6, 8, 10, 12, 14),
                       wasm_i16x8_shuffle(s2, s3, 1, 3, 5, 7, 9, 11, 13, 15));
    v128_t sum =
        wasm_i16x8_add(wasm_i16x8_shuffle(p0, p1, 0, 2, 4, 6, 8, 10, 12, 14),
                       wasm_i16x8_shuffle(p0, p1, 1, 3, 5, 7, 9, 11, 13, 15));
    wasm_v128_store64_lane(dst_ptr, MulHiScaleU16x8_Wasm(sum, scalev), 0);
    src_ptr += 32;
    dst_ptr += 8;
    dst_width -= 8;
  }
}
#endif  // HAS_SCALEADDCOLS4_WASMSIMD

#ifdef HAS_SCALEADDCOLS1_WASMSIMD
void ScaleAddCols1_WASMSIMD(int dst_width,
                            int boxheight,
                            int x,
                            int dx,
                            const uint16_t* src_ptr,
                            uint8_t* dst_ptr) {
  int boxwidth = dx >> 16;
  uint32_t scaleval = 65536u / (uint32_t)(boxwidth * boxheight);
  const uint16_t* s = src_ptr + (x >> 16);
  if (boxwidth <= 8) {
    uint16_t mask_arr[8] = {0xffff, 0xffff, 0xffff, 0xffff, 0, 0, 0, 0};
    for (int k = 4; k < boxwidth; ++k) {
      mask_arr[k] = 0xffff;
    }
    v128_t mask = wasm_v128_load(mask_arr);
    v128_t scalev = wasm_i32x4_splat((int32_t)scaleval);
    while (dst_width > 0) {
      v128_t a = wasm_u32x4_extadd_pairwise_u16x8(
          wasm_v128_and(wasm_v128_load(s), mask));
      v128_t b = wasm_u32x4_extadd_pairwise_u16x8(
          wasm_v128_and(wasm_v128_load(s + boxwidth), mask));
      v128_t c = wasm_u32x4_extadd_pairwise_u16x8(
          wasm_v128_and(wasm_v128_load(s + boxwidth * 2), mask));
      v128_t d = wasm_u32x4_extadd_pairwise_u16x8(
          wasm_v128_and(wasm_v128_load(s + boxwidth * 3), mask));
      v128_t ab = wasm_i32x4_add(wasm_i32x4_shuffle(a, b, 0, 2, 4, 6),
                                 wasm_i32x4_shuffle(a, b, 1, 3, 5, 7));
      v128_t cd = wasm_i32x4_add(wasm_i32x4_shuffle(c, d, 0, 2, 4, 6),
                                 wasm_i32x4_shuffle(c, d, 1, 3, 5, 7));
      v128_t sum = wasm_i32x4_add(wasm_i32x4_shuffle(ab, cd, 0, 2, 4, 6),
                                  wasm_i32x4_shuffle(ab, cd, 1, 3, 5, 7));
      v128_t res = wasm_i32x4_mul(sum, scalev);
      v128_t out = wasm_i8x16_shuffle(res, res, 2, 6, 10, 14, 0, 0, 0, 0, 0, 0,
                                      0, 0, 0, 0, 0, 0);
      wasm_v128_store32_lane(dst_ptr, out, 0);
      s += boxwidth * 4;
      dst_ptr += 4;
      dst_width -= 4;
    }
  } else {
    while (dst_width > 0) {
      *dst_ptr++ = (uint8_t)((SumU16_Wasm(s, boxwidth) * scaleval) >> 16);
      s += boxwidth;
      --dst_width;
    }
  }
}
#endif  // HAS_SCALEADDCOLS1_WASMSIMD

#ifdef HAS_SCALEADDCOLS2_WASMSIMD
void ScaleAddCols2_WASMSIMD(int dst_width,
                            int boxheight,
                            int x,
                            int dx,
                            const uint16_t* src_ptr,
                            uint8_t* dst_ptr) {
  int minboxwidth = dx >> 16;
  uint32_t s0 = 65536u / (uint32_t)(minboxwidth * boxheight);
  uint32_t s1 = 65536u / (uint32_t)((minboxwidth + 1) * boxheight);
  uint64_t x64 = (uint32_t)x;
  uint64_t dx64 = (uint32_t)dx;
  if (minboxwidth <= 3) {
    uint64_t m0 = (1ULL << (minboxwidth * 16)) - 1;
    uint64_t m1 =
        (minboxwidth == 3) ? ~0ULL : ((1ULL << ((minboxwidth + 1) * 16)) - 1);
    while (dst_width > 0) {
      uint64_t i0 = x64 >> 16;
      x64 += dx64;
      uint64_t i1 = x64 >> 16;
      x64 += dx64;
      uint64_t i2 = x64 >> 16;
      x64 += dx64;
      uint64_t i3 = x64 >> 16;
      x64 += dx64;
      uint64_t i4 = x64 >> 16;
      int f0 = (int)(i1 - i0) > minboxwidth;
      int f1 = (int)(i2 - i1) > minboxwidth;
      int f2 = (int)(i3 - i2) > minboxwidth;
      int f3 = (int)(i4 - i3) > minboxwidth;
      v128_t v0 = wasm_v128_load64_lane(src_ptr + i1,
                                        wasm_v128_load64_zero(src_ptr + i0), 1);
      v128_t v1 = wasm_v128_load64_lane(src_ptr + i3,
                                        wasm_v128_load64_zero(src_ptr + i2), 1);
      v0 = wasm_v128_and(v0, wasm_i64x2_make((int64_t)(f0 ? m1 : m0),
                                             (int64_t)(f1 ? m1 : m0)));
      v1 = wasm_v128_and(v1, wasm_i64x2_make((int64_t)(f2 ? m1 : m0),
                                             (int64_t)(f3 ? m1 : m0)));
      v128_t p0 = wasm_u32x4_extadd_pairwise_u16x8(v0);
      v128_t p1 = wasm_u32x4_extadd_pairwise_u16x8(v1);
      v128_t sum = wasm_i32x4_add(wasm_i32x4_shuffle(p0, p1, 0, 2, 4, 6),
                                  wasm_i32x4_shuffle(p0, p1, 1, 3, 5, 7));
      v128_t sv =
          wasm_i32x4_make((int32_t)(f0 ? s1 : s0), (int32_t)(f1 ? s1 : s0),
                          (int32_t)(f2 ? s1 : s0), (int32_t)(f3 ? s1 : s0));
      v128_t res = wasm_i32x4_mul(sum, sv);
      v128_t out = wasm_i8x16_shuffle(res, res, 2, 6, 10, 14, 0, 0, 0, 0, 0, 0,
                                      0, 0, 0, 0, 0, 0);
      wasm_v128_store32_lane(dst_ptr, out, 0);
      dst_ptr += 4;
      dst_width -= 4;
    }
  } else if (minboxwidth <= 7) {
    uint16_t ma0[8] = {0}, ma1[8] = {0};
    for (int k = 0; k < minboxwidth; ++k) {
      ma0[k] = 0xffff;
      ma1[k] = 0xffff;
    }
    ma1[minboxwidth] = 0xffff;
    v128_t mv0 = wasm_v128_load(ma0);
    v128_t mv1 = wasm_v128_load(ma1);
    while (dst_width > 0) {
      uint64_t i0 = x64 >> 16;
      x64 += dx64;
      uint64_t i1 = x64 >> 16;
      x64 += dx64;
      uint64_t i2 = x64 >> 16;
      x64 += dx64;
      uint64_t i3 = x64 >> 16;
      x64 += dx64;
      uint64_t i4 = x64 >> 16;
      int f0 = (int)(i1 - i0) > minboxwidth;
      int f1 = (int)(i2 - i1) > minboxwidth;
      int f2 = (int)(i3 - i2) > minboxwidth;
      int f3 = (int)(i4 - i3) > minboxwidth;
      v128_t a = wasm_u32x4_extadd_pairwise_u16x8(
          wasm_v128_and(wasm_v128_load(src_ptr + i0), f0 ? mv1 : mv0));
      v128_t b = wasm_u32x4_extadd_pairwise_u16x8(
          wasm_v128_and(wasm_v128_load(src_ptr + i1), f1 ? mv1 : mv0));
      v128_t c = wasm_u32x4_extadd_pairwise_u16x8(
          wasm_v128_and(wasm_v128_load(src_ptr + i2), f2 ? mv1 : mv0));
      v128_t d = wasm_u32x4_extadd_pairwise_u16x8(
          wasm_v128_and(wasm_v128_load(src_ptr + i3), f3 ? mv1 : mv0));
      v128_t ab = wasm_i32x4_add(wasm_i32x4_shuffle(a, b, 0, 2, 4, 6),
                                 wasm_i32x4_shuffle(a, b, 1, 3, 5, 7));
      v128_t cd = wasm_i32x4_add(wasm_i32x4_shuffle(c, d, 0, 2, 4, 6),
                                 wasm_i32x4_shuffle(c, d, 1, 3, 5, 7));
      v128_t sum = wasm_i32x4_add(wasm_i32x4_shuffle(ab, cd, 0, 2, 4, 6),
                                  wasm_i32x4_shuffle(ab, cd, 1, 3, 5, 7));
      v128_t sv =
          wasm_i32x4_make((int32_t)(f0 ? s1 : s0), (int32_t)(f1 ? s1 : s0),
                          (int32_t)(f2 ? s1 : s0), (int32_t)(f3 ? s1 : s0));
      v128_t res = wasm_i32x4_mul(sum, sv);
      v128_t out = wasm_i8x16_shuffle(res, res, 2, 6, 10, 14, 0, 0, 0, 0, 0, 0,
                                      0, 0, 0, 0, 0, 0);
      wasm_v128_store32_lane(dst_ptr, out, 0);
      dst_ptr += 4;
      dst_width -= 4;
    }
  } else {
    while (dst_width > 0) {
      uint64_t ix = x64 >> 16;
      x64 += dx64;
      int bw = (int)((x64 >> 16) - ix);
      uint32_t sv = (bw == minboxwidth) ? s0 : s1;
      *dst_ptr++ = (uint8_t)((SumU16_Wasm(src_ptr + ix, bw) * sv) >> 16);
      --dst_width;
    }
  }
}
#endif  // HAS_SCALEADDCOLS2_WASMSIMD

#ifdef HAS_SCALEADDCOLS1_16_WASMSIMD
void ScaleAddCols1_16_WASMSIMD(int dst_width,
                               int boxheight,
                               int x,
                               int dx,
                               const uint32_t* src_ptr,
                               uint16_t* dst_ptr) {
  int boxwidth = (dx >> 16) < 1 ? 1 : (dx >> 16);
  uint32_t scaleval = 65536u / (uint32_t)(boxwidth * boxheight);
  const v128_t scalev = wasm_i32x4_splat((int32_t)scaleval);
  const uint32_t* s = src_ptr + (x >> 16);
  if (boxwidth == 3) {
    while (dst_width >= 4) {
      v128_t s0 = wasm_v128_load(s);
      v128_t s1 = wasm_v128_load(s + 4);
      v128_t s2 = wasm_v128_load(s + 8);
      v128_t a = wasm_i32x4_shuffle(wasm_i32x4_shuffle(s0, s1, 0, 3, 6, 0), s2,
                                    0, 1, 2, 5);
      v128_t b = wasm_i32x4_shuffle(wasm_i32x4_shuffle(s0, s1, 1, 4, 7, 0), s2,
                                    0, 1, 2, 6);
      v128_t c = wasm_i32x4_shuffle(wasm_i32x4_shuffle(s0, s1, 2, 5, 0, 0), s2,
                                    0, 1, 4, 7);
      v128_t sum = wasm_i32x4_add(wasm_i32x4_add(a, b), c);
      v128_t res = wasm_u32x4_shr(wasm_i32x4_mul(sum, scalev), 16);
      wasm_v128_store64_lane(dst_ptr, wasm_u16x8_narrow_i32x4(res, res), 0);
      s += 12;
      dst_ptr += 4;
      dst_width -= 4;
    }
    while (dst_width > 0) {
      uint32_t sum = s[0] + s[1] + s[2];
      *dst_ptr++ = (uint16_t)((sum * scaleval) >> 16);
      s += 3;
      --dst_width;
    }
    return;
  }
  while (dst_width >= 4) {
    uint32_t s0 = SumU32_Wasm(s, boxwidth);
    s += boxwidth;
    uint32_t s1 = SumU32_Wasm(s, boxwidth);
    s += boxwidth;
    uint32_t s2 = SumU32_Wasm(s, boxwidth);
    s += boxwidth;
    uint32_t s3 = SumU32_Wasm(s, boxwidth);
    s += boxwidth;
    v128_t sum =
        wasm_i32x4_make((int32_t)s0, (int32_t)s1, (int32_t)s2, (int32_t)s3);
    v128_t res = wasm_u32x4_shr(wasm_i32x4_mul(sum, scalev), 16);
    wasm_v128_store64_lane(dst_ptr, wasm_u16x8_narrow_i32x4(res, res), 0);
    dst_ptr += 4;
    dst_width -= 4;
  }
  while (dst_width > 0) {
    *dst_ptr++ = (uint16_t)((SumU32_Wasm(s, boxwidth) * scaleval) >> 16);
    s += boxwidth;
    --dst_width;
  }
}
#endif  // HAS_SCALEADDCOLS1_16_WASMSIMD

#ifdef HAS_SCALEADDCOLS2_16_WASMSIMD
void ScaleAddCols2_16_WASMSIMD(int dst_width,
                               int boxheight,
                               int x,
                               int dx,
                               const uint32_t* src_ptr,
                               uint16_t* dst_ptr) {
  int minboxwidth = dx >> 16;
  int w0 = minboxwidth < 1 ? 1 : minboxwidth;
  int w1 = (minboxwidth + 1) < 1 ? 1 : (minboxwidth + 1);
  uint32_t scaletbl[2];
  scaletbl[0] = 65536u / (uint32_t)(w0 * boxheight);
  scaletbl[1] = 65536u / (uint32_t)(w1 * boxheight);
  while (dst_width >= 4) {
    uint32_t sums[4];
    uint32_t scales[4];
    for (int k = 0; k < 4; ++k) {
      int ix = x >> 16;
      x += dx;
      int bw = (x >> 16) - ix;
      bw = bw < 1 ? 1 : bw;
      sums[k] = SumU32_Wasm(src_ptr + ix, bw);
      scales[k] = scaletbl[bw - minboxwidth];
    }
    v128_t sumv = wasm_v128_load(sums);
    v128_t scalev = wasm_v128_load(scales);
    v128_t res = wasm_u32x4_shr(wasm_i32x4_mul(sumv, scalev), 16);
    wasm_v128_store64_lane(dst_ptr, wasm_u16x8_narrow_i32x4(res, res), 0);
    dst_ptr += 4;
    dst_width -= 4;
  }
  while (dst_width > 0) {
    int ix = x >> 16;
    x += dx;
    int bw = (x >> 16) - ix;
    bw = bw < 1 ? 1 : bw;
    *dst_ptr++ = (uint16_t)((SumU32_Wasm(src_ptr + ix, bw) *
                             scaletbl[bw - minboxwidth]) >>
                            16);
    --dst_width;
  }
}
#endif  // HAS_SCALEADDCOLS2_16_WASMSIMD

#if defined(HAS_SCALEADDCOLS_LARGE_WASMSIMD) || \
    defined(HAS_SCALEADDCOLS_LARGE_16_WASMSIMD)
static inline uint64_t SumU64_1_Wasm(const uint32_t* p, int n) {
  v128_t acc = wasm_i64x2_const_splat(0);
  while (n >= 4) {
    v128_t v = wasm_v128_load(p);
    acc = wasm_i64x2_add(acc, wasm_u64x2_extend_low_u32x4(v));
    acc = wasm_i64x2_add(acc, wasm_u64x2_extend_high_u32x4(v));
    p += 4;
    n -= 4;
  }
  uint64_t sum = (uint64_t)wasm_i64x2_extract_lane(acc, 0) +
                 (uint64_t)wasm_i64x2_extract_lane(acc, 1);
  while (n > 0) {
    sum += *p++;
    --n;
  }
  return sum;
}

static inline void SumU64_2_Wasm(const uint32_t* p,
                                 int n,
                                 uint64_t* sum0,
                                 uint64_t* sum1) {
  v128_t acc = wasm_i64x2_const_splat(0);
  while (n >= 2) {
    v128_t v = wasm_v128_load(p);
    acc = wasm_i64x2_add(acc, wasm_u64x2_extend_low_u32x4(v));
    acc = wasm_i64x2_add(acc, wasm_u64x2_extend_high_u32x4(v));
    p += 4;
    n -= 2;
  }
  uint64_t s0 = (uint64_t)wasm_i64x2_extract_lane(acc, 0);
  uint64_t s1 = (uint64_t)wasm_i64x2_extract_lane(acc, 1);
  if (n > 0) {
    s0 += p[0];
    s1 += p[1];
  }
  *sum0 = s0;
  *sum1 = s1;
}
#endif

#ifdef HAS_SCALEADDCOLS_LARGE_WASMSIMD
void ScaleAddCols_Large_WASMSIMD(int dst_width,
                                 int boxheight,
                                 int x,
                                 int dx,
                                 int channels,
                                 const uint32_t* src_ptr,
                                 uint8_t* dst_ptr) {
  assert(channels == 1 || channels == 2);
  uint64_t ux = (uint32_t)x;
  uint64_t udx = (uint32_t)dx;
  if (channels == 1) {
    for (int i = 0; i < dst_width; ++i) {
      int ix = (int)(ux >> 16);
      ux += udx;
      int bw = (int)(ux >> 16) - ix;
      bw = bw < 1 ? 1 : bw;
      uint64_t area = (uint64_t)bw * boxheight;
      uint64_t half = area >> 1;
      *dst_ptr++ = (uint8_t)((SumU64_1_Wasm(src_ptr + ix, bw) + half) / area);
    }
  } else {
    for (int i = 0; i < dst_width; ++i) {
      int ix = (int)(ux >> 16);
      ux += udx;
      int bw = (int)(ux >> 16) - ix;
      bw = bw < 1 ? 1 : bw;
      uint64_t area = (uint64_t)bw * boxheight;
      uint64_t half = area >> 1;
      uint64_t s0, s1;
      SumU64_2_Wasm(src_ptr + (ptrdiff_t)ix * 2, bw, &s0, &s1);
      dst_ptr[0] = (uint8_t)((s0 + half) / area);
      dst_ptr[1] = (uint8_t)((s1 + half) / area);
      dst_ptr += 2;
    }
  }
}
#endif  // HAS_SCALEADDCOLS_LARGE_WASMSIMD

#ifdef HAS_SCALEADDCOLS_LARGE_16_WASMSIMD
void ScaleAddCols_Large_16_WASMSIMD(int dst_width,
                                    int boxheight,
                                    int x,
                                    int dx,
                                    int channels,
                                    const uint32_t* src_ptr,
                                    uint16_t* dst_ptr) {
  assert(channels == 1 || channels == 2);
  uint64_t ux = (uint32_t)x;
  uint64_t udx = (uint32_t)dx;
  if (channels == 1) {
    for (int i = 0; i < dst_width; ++i) {
      int ix = (int)(ux >> 16);
      ux += udx;
      int bw = (int)(ux >> 16) - ix;
      bw = bw < 1 ? 1 : bw;
      uint64_t area = (uint64_t)bw * boxheight;
      uint64_t half = area >> 1;
      *dst_ptr++ = (uint16_t)((SumU64_1_Wasm(src_ptr + ix, bw) + half) / area);
    }
  } else {
    for (int i = 0; i < dst_width; ++i) {
      int ix = (int)(ux >> 16);
      ux += udx;
      int bw = (int)(ux >> 16) - ix;
      bw = bw < 1 ? 1 : bw;
      uint64_t area = (uint64_t)bw * boxheight;
      uint64_t half = area >> 1;
      uint64_t s0, s1;
      SumU64_2_Wasm(src_ptr + (ptrdiff_t)ix * 2, bw, &s0, &s1);
      dst_ptr[0] = (uint16_t)((s0 + half) / area);
      dst_ptr[1] = (uint16_t)((s1 + half) / area);
      dst_ptr += 2;
    }
  }
}
#endif  // HAS_SCALEADDCOLS_LARGE_16_WASMSIMD

#ifdef HAS_SCALEARGBROWDOWN4BOX_WASMSIMD
void ScaleARGBRowDown4Box_WASMSIMD(const uint8_t* src_argb,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_argb,
                                   int dst_width) {
  const v128_t round8 = wasm_i16x8_const_splat(8);
  while (dst_width > 0) {
    v128_t a0 = wasm_i16x8_const_splat(0);
    v128_t a1 = wasm_i16x8_const_splat(0);
    const uint8_t* s = src_argb;
    for (int r = 0; r < 4; ++r) {
      v128_t v0 = wasm_v128_load(s);
      v128_t v1 = wasm_v128_load(s + 16);
      a0 = wasm_i16x8_add(a0, wasm_i16x8_add(wasm_u16x8_extend_low_u8x16(v0),
                                             wasm_u16x8_extend_high_u8x16(v0)));
      a1 = wasm_i16x8_add(a1, wasm_i16x8_add(wasm_u16x8_extend_low_u8x16(v1),
                                             wasm_u16x8_extend_high_u8x16(v1)));
      s += src_stride;
    }
    v128_t sum = wasm_i16x8_add(wasm_i64x2_shuffle(a0, a1, 0, 2),
                                wasm_i64x2_shuffle(a0, a1, 1, 3));
    sum = wasm_u16x8_shr(wasm_i16x8_add(sum, round8), 4);
    wasm_v128_store64_lane(dst_argb, wasm_u8x16_narrow_i16x8(sum, sum), 0);
    src_argb += 32;
    dst_argb += 8;
    dst_width -= 2;
  }
}
#endif  // HAS_SCALEARGBROWDOWN4BOX_WASMSIMD

#ifdef HAS_SCALEUVROWDOWN4BOX_WASMSIMD
void ScaleUVRowDown4Box_WASMSIMD(const uint8_t* src_uv,
                                 ptrdiff_t src_stride,
                                 uint8_t* dst_uv,
                                 int dst_width) {
  const v128_t round8 = wasm_i16x8_const_splat(8);
  while (dst_width > 0) {
    v128_t a0 = wasm_i16x8_const_splat(0);
    v128_t a1 = wasm_i16x8_const_splat(0);
    v128_t a2 = wasm_i16x8_const_splat(0);
    v128_t a3 = wasm_i16x8_const_splat(0);
    const uint8_t* s = src_uv;
    for (int r = 0; r < 4; ++r) {
      v128_t v0 = wasm_v128_load(s);
      v128_t v1 = wasm_v128_load(s + 16);
      a0 = wasm_i16x8_add(a0, wasm_u16x8_extend_low_u8x16(v0));
      a1 = wasm_i16x8_add(a1, wasm_u16x8_extend_high_u8x16(v0));
      a2 = wasm_i16x8_add(a2, wasm_u16x8_extend_low_u8x16(v1));
      a3 = wasm_i16x8_add(a3, wasm_u16x8_extend_high_u8x16(v1));
      s += src_stride;
    }
    v128_t s01 = wasm_i16x8_add(wasm_i64x2_shuffle(a0, a1, 0, 2),
                                wasm_i64x2_shuffle(a0, a1, 1, 3));
    v128_t s23 = wasm_i16x8_add(wasm_i64x2_shuffle(a2, a3, 0, 2),
                                wasm_i64x2_shuffle(a2, a3, 1, 3));
    v128_t sum = wasm_i16x8_add(wasm_i32x4_shuffle(s01, s23, 0, 2, 4, 6),
                                wasm_i32x4_shuffle(s01, s23, 1, 3, 5, 7));
    sum = wasm_u16x8_shr(wasm_i16x8_add(sum, round8), 4);
    wasm_v128_store64_lane(dst_uv, wasm_u8x16_narrow_i16x8(sum, sum), 0);
    src_uv += 32;
    dst_uv += 8;
    dst_width -= 4;
  }
}
#endif  // HAS_SCALEUVROWDOWN4BOX_WASMSIMD

#ifdef HAS_SCALEUVROWDOWN4BOX_16_WASMSIMD
void ScaleUVRowDown4Box_16_WASMSIMD(const uint16_t* src_uv,
                                    ptrdiff_t src_stride,
                                    uint16_t* dst_uv,
                                    int dst_width) {
  const v128_t round8 = wasm_i32x4_const_splat(8);
  while (dst_width > 0) {
    v128_t a0 = wasm_i32x4_const_splat(0);
    v128_t a1 = wasm_i32x4_const_splat(0);
    const uint16_t* s = src_uv;
    for (int r = 0; r < 4; ++r) {
      v128_t v0 = wasm_v128_load(s);
      v128_t v1 = wasm_v128_load(s + 8);
      a0 = wasm_i32x4_add(a0, wasm_i32x4_add(wasm_u32x4_extend_low_u16x8(v0),
                                             wasm_u32x4_extend_high_u16x8(v0)));
      a1 = wasm_i32x4_add(a1, wasm_i32x4_add(wasm_u32x4_extend_low_u16x8(v1),
                                             wasm_u32x4_extend_high_u16x8(v1)));
      s += src_stride;
    }
    v128_t sum = wasm_i32x4_add(wasm_i64x2_shuffle(a0, a1, 0, 2),
                                wasm_i64x2_shuffle(a0, a1, 1, 3));
    sum = wasm_u32x4_shr(wasm_i32x4_add(sum, round8), 4);
    wasm_v128_store64_lane(dst_uv, wasm_u16x8_narrow_i32x4(sum, sum), 0);
    src_uv += 16;
    dst_uv += 4;
    dst_width -= 2;
  }
}
#endif  // HAS_SCALEUVROWDOWN4BOX_16_WASMSIMD

#ifdef HAS_SCALEUVROWDOWNEVENBOX_16_WASMSIMD
void ScaleUVRowDownEvenBox_16_WASMSIMD(const uint16_t* src_uv,
                                       ptrdiff_t src_stride,
                                       int src_stepx,
                                       uint16_t* dst_uv,
                                       int dst_width) {
  const ptrdiff_t step = (ptrdiff_t)src_stepx * 2;
  const uint16_t* src_uv1 = src_uv + src_stride;
  const v128_t two = wasm_i32x4_const_splat(2);
  while (dst_width >= 2) {
    v128_t a0 = wasm_v128_load64_zero(src_uv);
    v128_t a1 = wasm_v128_load64_zero(src_uv1);
    v128_t s = wasm_i32x4_add(wasm_u32x4_extend_low_u16x8(a0),
                              wasm_u32x4_extend_low_u16x8(a1));
    v128_t b0 = wasm_v128_load64_zero(src_uv + step);
    v128_t b1 = wasm_v128_load64_zero(src_uv1 + step);
    v128_t t = wasm_i32x4_add(wasm_u32x4_extend_low_u16x8(b0),
                              wasm_u32x4_extend_low_u16x8(b1));
    v128_t u_lo = wasm_i64x2_shuffle(s, t, 0, 2);
    v128_t u_hi = wasm_i64x2_shuffle(s, t, 1, 3);
    v128_t sum =
        wasm_u32x4_shr(wasm_i32x4_add(wasm_i32x4_add(u_lo, u_hi), two), 2);
    wasm_v128_store64_lane(dst_uv, wasm_u16x8_narrow_i32x4(sum, sum), 0);
    src_uv += step * 2;
    src_uv1 += step * 2;
    dst_uv += 4;
    dst_width -= 2;
  }
}
#endif  // HAS_SCALEUVROWDOWNEVENBOX_16_WASMSIMD

#ifdef HAS_SCALEROWDOWN4BILINEAR_WASMSIMD
void ScaleRowDown4Bilinear_WASMSIMD(const uint8_t* src_ptr,
                                    ptrdiff_t src_stride,
                                    uint8_t* dst_ptr,
                                    int dst_width) {
  const uint8_t* t = src_ptr + src_stride;
  while (dst_width >= 8) {
    v128_t v0 = wasm_u8x16_avgr(wasm_v128_load(src_ptr), wasm_v128_load(t));
    v128_t v1 =
        wasm_u8x16_avgr(wasm_v128_load(src_ptr + 16), wasm_v128_load(t + 16));
    v128_t a = wasm_i8x16_shuffle(v0, v1, 1, 5, 9, 13, 17, 21, 25, 29, 0, 0, 0,
                                  0, 0, 0, 0, 0);
    v128_t b = wasm_i8x16_shuffle(v0, v1, 2, 6, 10, 14, 18, 22, 26, 30, 0, 0, 0,
                                  0, 0, 0, 0, 0);
    wasm_v128_store64_lane(dst_ptr, wasm_u8x16_avgr(a, b), 0);
    src_ptr += 32;
    t += 32;
    dst_ptr += 8;
    dst_width -= 8;
  }
}
#endif  // HAS_SCALEROWDOWN4BILINEAR_WASMSIMD

#ifdef HAS_SCALEROWDOWN4BILINEAR_16_WASMSIMD
void ScaleRowDown4Bilinear_16_WASMSIMD(const uint16_t* src_ptr,
                                       ptrdiff_t src_stride,
                                       uint16_t* dst_ptr,
                                       int dst_width) {
  const uint16_t* t = src_ptr + src_stride;
  while (dst_width >= 4) {
    v128_t v0 = wasm_u16x8_avgr(wasm_v128_load(src_ptr), wasm_v128_load(t));
    v128_t v1 =
        wasm_u16x8_avgr(wasm_v128_load(src_ptr + 8), wasm_v128_load(t + 8));
    v128_t a = wasm_i16x8_shuffle(v0, v1, 1, 5, 9, 13, 0, 0, 0, 0);
    v128_t b = wasm_i16x8_shuffle(v0, v1, 2, 6, 10, 14, 0, 0, 0, 0);
    wasm_v128_store64_lane(dst_ptr, wasm_u16x8_avgr(a, b), 0);
    src_ptr += 16;
    t += 16;
    dst_ptr += 4;
    dst_width -= 4;
  }
}
#endif  // HAS_SCALEROWDOWN4BILINEAR_16_WASMSIMD

#if defined(HAS_SCALEUVADDCOLS_WASMSIMD) || \
    defined(HAS_SCALEUVADDCOLS_16_WASMSIMD)
static const uint32_t kScaleUVAddMask[5][4] = {
    {0u, 0u, 0u, 0u},
    {0xffffffffu, 0u, 0u, 0u},
    {0xffffffffu, 0xffffffffu, 0u, 0u},
    {0xffffffffu, 0xffffffffu, 0xffffffffu, 0u},
    {0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu},
};
#endif

#ifdef HAS_SCALEUVADDCOLS_WASMSIMD
void ScaleUVAddCols_WASMSIMD(int dst_width,
                             int boxheight,
                             int x,
                             int dx,
                             const uint16_t* src_uv,
                             uint8_t* dst_uv) {
  if (dst_width <= 0) {
    return;
  }
  const int minbw = dx >> 16;
  if (x < 0 || dx <= 0 || minbw < 1) {
    ScaleUVAddCols_C(dst_width, boxheight, x, dx, src_uv, dst_uv);
    return;
  }
  const uint32_t sc0 = 65536u / ((uint32_t)minbw * (uint32_t)boxheight);
  const uint32_t sc1 = 65536u / ((uint32_t)(minbw + 1) * (uint32_t)boxheight);
  const v128_t scalev0 = wasm_i32x4_splat((int32_t)sc0);
  const v128_t scalev1 = wasm_i32x4_splat((int32_t)sc1);
  int64_t x64 = x;
  const int64_t x_end_fp = x64 + (int64_t)dst_width * dx;
  if (minbw <= 3 && x_end_fp <= 0x7fffffffLL) {
    const int64_t x_end = x_end_fp >> 16;
    const v128_t mask0 = wasm_v128_load(kScaleUVAddMask[minbw]);
    const v128_t mask1 = wasm_v128_load(kScaleUVAddMask[minbw + 1]);
    int i = 0;
    for (; i < dst_width; ++i) {
      int64_t ix = x64 >> 16;
      if (ix + 4 > x_end) {
        break;
      }
      x64 += dx;
      int sel = (int)((x64 >> 16) - ix) - minbw;
      v128_t v = wasm_v128_and(wasm_v128_load(src_uv + (ptrdiff_t)ix * 2),
                               sel ? mask1 : mask0);
      v128_t s = wasm_i32x4_add(wasm_u32x4_extend_low_u16x8(v),
                                wasm_u32x4_extend_high_u16x8(v));
      s = wasm_i32x4_add(s, wasm_i64x2_shuffle(s, s, 1, 0));
      s = wasm_u32x4_shr(wasm_i32x4_mul(s, sel ? scalev1 : scalev0), 16);
      dst_uv[0] = (uint8_t)wasm_i32x4_extract_lane(s, 0);
      dst_uv[1] = (uint8_t)wasm_i32x4_extract_lane(s, 1);
      dst_uv += 2;
    }
    if (i < dst_width) {
      ScaleUVAddCols_C(dst_width - i, boxheight, (int)x64, dx, src_uv, dst_uv);
    }
    return;
  }
  const v128_t zero = wasm_i32x4_const_splat(0);
  for (int i = 0; i < dst_width; ++i) {
    int64_t ix = x64 >> 16;
    x64 += dx;
    int bw = (int)((x64 >> 16) - ix);
    uint32_t scaleval = (bw == minbw) ? sc0 : sc1;
    const uint16_t* p = src_uv + (ptrdiff_t)ix * 2;
    v128_t acc = zero;
    while (bw >= 4) {
      v128_t v = wasm_v128_load(p);
      acc = wasm_i32x4_add(acc, wasm_u32x4_extend_low_u16x8(v));
      acc = wasm_i32x4_add(acc, wasm_u32x4_extend_high_u16x8(v));
      p += 8;
      bw -= 4;
    }
    acc = wasm_i32x4_add(acc, wasm_i64x2_shuffle(acc, acc, 1, 0));
    uint32_t u = (uint32_t)wasm_i32x4_extract_lane(acc, 0);
    uint32_t v = (uint32_t)wasm_i32x4_extract_lane(acc, 1);
    while (bw > 0) {
      u += p[0];
      v += p[1];
      p += 2;
      --bw;
    }
    dst_uv[0] = (uint8_t)((u * scaleval) >> 16);
    dst_uv[1] = (uint8_t)((v * scaleval) >> 16);
    dst_uv += 2;
  }
}
#endif  // HAS_SCALEUVADDCOLS_WASMSIMD

#ifdef HAS_SCALEUVADDCOLS_16_WASMSIMD
void ScaleUVAddCols_16_WASMSIMD(int dst_width,
                                int boxheight,
                                int x,
                                int dx,
                                const uint32_t* src_uv,
                                uint16_t* dst_uv) {
  if (dst_width <= 0) {
    return;
  }
  const int minbw = dx >> 16;
  if (x < 0 || dx <= 0 || minbw < 1) {
    ScaleUVAddCols_16_C(dst_width, boxheight, x, dx, src_uv, dst_uv);
    return;
  }
  const uint32_t sc0 = 65536u / ((uint32_t)minbw * (uint32_t)boxheight);
  const uint32_t sc1 = 65536u / ((uint32_t)(minbw + 1) * (uint32_t)boxheight);
  const v128_t scalev0 = wasm_i32x4_splat((int32_t)sc0);
  const v128_t scalev1 = wasm_i32x4_splat((int32_t)sc1);
  int64_t x64 = x;
  const int64_t x_end_fp = x64 + (int64_t)dst_width * dx;
  if (minbw <= 3 && x_end_fp <= 0x7fffffffLL) {
    const int64_t x_end = x_end_fp >> 16;
    const v128_t mask0_0 = wasm_v128_load(kScaleUVAddMask[minbw == 1 ? 2 : 4]);
    const v128_t mask0_1 = wasm_v128_load(kScaleUVAddMask[4]);
    const v128_t mask1_0 =
        wasm_v128_load(kScaleUVAddMask[minbw <= 2 ? 0 : (minbw - 2) * 2]);
    const v128_t mask1_1 =
        wasm_v128_load(kScaleUVAddMask[minbw == 1 ? 0 : (minbw - 1) * 2]);
    int i = 0;
    for (; i < dst_width; ++i) {
      int64_t ix = x64 >> 16;
      if (ix + 4 > x_end) {
        break;
      }
      x64 += dx;
      int sel = (int)((x64 >> 16) - ix) - minbw;
      const uint32_t* p = src_uv + (ptrdiff_t)ix * 2;
      v128_t s0 = wasm_v128_and(wasm_v128_load(p), sel ? mask0_1 : mask0_0);
      v128_t s1 = wasm_v128_and(wasm_v128_load(p + 4), sel ? mask1_1 : mask1_0);
      v128_t s = wasm_i32x4_add(s0, s1);
      s = wasm_i32x4_add(s, wasm_i64x2_shuffle(s, s, 1, 0));
      s = wasm_u32x4_shr(wasm_i32x4_mul(s, sel ? scalev1 : scalev0), 16);
      wasm_v128_store32_lane(dst_uv, wasm_u16x8_narrow_i32x4(s, s), 0);
      dst_uv += 2;
    }
    if (i < dst_width) {
      ScaleUVAddCols_16_C(dst_width - i, boxheight, (int)x64, dx, src_uv,
                          dst_uv);
    }
    return;
  }
  const v128_t zero = wasm_i32x4_const_splat(0);
  for (int i = 0; i < dst_width; ++i) {
    int64_t ix = x64 >> 16;
    x64 += dx;
    int bw = (int)((x64 >> 16) - ix);
    v128_t scalev = (bw == minbw) ? scalev0 : scalev1;
    const uint32_t* p = src_uv + (ptrdiff_t)ix * 2;
    v128_t acc = zero;
    while (bw >= 2) {
      acc = wasm_i32x4_add(acc, wasm_v128_load(p));
      p += 4;
      bw -= 2;
    }
    if (bw > 0) {
      acc = wasm_i32x4_add(acc, wasm_v128_load64_zero(p));
    }
    acc = wasm_i32x4_add(acc, wasm_i64x2_shuffle(acc, acc, 1, 0));
    acc = wasm_u32x4_shr(wasm_i32x4_mul(acc, scalev), 16);
    wasm_v128_store32_lane(dst_uv, wasm_u16x8_narrow_i32x4(acc, acc), 0);
    dst_uv += 2;
  }
}
#endif  // HAS_SCALEUVADDCOLS_16_WASMSIMD

#ifdef __cplusplus
}  // namespace libyuv
#endif

#endif  // !defined(LIBYUV_DISABLE_WASM) && defined(__wasm_simd128__)
