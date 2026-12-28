/*
 *  Copyright 2026 The LibYuv Project Authors. All rights reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS. All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#include "libyuv/scale_row.h"

#ifdef __cplusplus
namespace libyuv {
extern "C" {
#endif

// Note: every register written by an inline asm block (vector, general
// purpose, mask/predicate, "cc" for flags and "memory" for stores) must be
// listed in its clobber list, even when the ABI treats it as caller-saved.
// With LTO/LTCG the compiler may keep values live in any register across the
// asm statement, and other OS ABIs (e.g. Windows) differ in which registers
// are callee-saved. List "memory" first, then "cc", then registers.

#if !defined(LIBYUV_DISABLE_SVE) && defined(__aarch64__)

#if defined(__clang__)
#pragma clang attribute push( \
    __attribute__((target("arch=armv8.5-a+i8mm+sve2"))), apply_to = function)
#elif defined(__GNUC__)
#pragma GCC push_options
#pragma GCC target("arch=armv8.5-a+i8mm+sve2")
#endif

// clang-format off
#define SCALEADDCOLS3_SVE(P0, P1)                          \
  "ld3h     {z0.h, z1.h, z2.h}, " P0 "/z, [%[src]]     \n" \
  "incb     %[src], all, mul #3                        \n" \
  "ld3h     {z3.h, z4.h, z5.h}, " P1 "/z, [%[src]]     \n" \
  "incb     %[src], all, mul #3                        \n" \
  "add      z0.h, z0.h, z1.h                           \n" \
  "add      z3.h, z3.h, z4.h                           \n" \
  "add      z0.h, z0.h, z2.h                           \n" \
  "add      z3.h, z3.h, z5.h                           \n" \
  "umulh    z0.h, z0.h, z6.h                           \n" \
  "umulh    z3.h, z3.h, z6.h                           \n" \
  "st1b     {z0.h}, " P0 ", [%[dst]]                   \n" \
  "st1b     {z3.h}, " P1 ", [%[dst], #1, mul vl]       \n" \
  "incb     %[dst]                                     \n"
// clang-format on

void ScaleAddCols3_SVE2(int dst_width,
                        int scaleval,
                        const uint16_t* src_ptr,
                        uint8_t* dst_ptr) {
  int vl, vl_h;
  asm volatile(
      "cntb     %x[vl]                                     \n"
      "cnth     %x[vl_h]                                   \n"
      "dup      z6.h, %w[scaleval]                         \n"
      "subs     %w[w], %w[w], %w[vl]                       \n"
      "b.lt     2f                                         \n"
      "ptrue    p0.b                                       \n"
      "1:                                                  \n"  //
      SCALEADDCOLS3_SVE("p0", "p0")
      "subs     %w[w], %w[w], %w[vl]                       \n"
      "b.ge     1b                                         \n"
      "2:                                                  \n"
      "adds     %w[w], %w[w], %w[vl]                       \n"
      "b.le     99f                                        \n"
      "whilelt  p1.h, wzr, %w[w]                           \n"
      "whilelt  p2.h, %w[vl_h], %w[w]                      \n"  //
      SCALEADDCOLS3_SVE("p1", "p2")
      "99:                                                 \n"
      : [src] "+r"(src_ptr), [dst] "+r"(dst_ptr), [w] "+r"(dst_width),
        [vl] "=&r"(vl), [vl_h] "=&r"(vl_h)
      : [scaleval] "r"(scaleval)
      : "memory", "cc", "z0", "z1", "z2", "z3", "z4", "z5", "z6", "p0", "p1",
        "p2");
}

#undef SCALEADDCOLS3_SVE

void ScaleAddCols4_SVE2(int dst_width,
                        int scaleval,
                        const uint16_t* src_ptr,
                        uint8_t* dst_ptr) {
  int64_t vl_h, eight;
  asm volatile(
      "cnth     %x[vl_h]                                   \n"
      "dup      z16.h, %w[scaleval]                        \n"
      "subs     %w[w], %w[w], #16                          \n"
      "b.lt     2f                                         \n"
      "ptrue    p0.h, vl8                                  \n"
      "mov      %[eight], #8                               \n"
      // Main loop: 16 px/iter using NEON ldp+addp and SVE umulh + narrowing
      // stores (VL-agnostic via p0=vl8 and byte offset 8).
      "1:                                                  \n"
      "ldp      q0, q1, [%[src]], #32                      \n"
      "ldp      q2, q3, [%[src]], #32                      \n"
      "addp     v0.8h, v0.8h, v1.8h                        \n"
      "addp     v2.8h, v2.8h, v3.8h                        \n"
      "ldp      q4, q5, [%[src]], #32                      \n"
      "ldp      q6, q7, [%[src]], #32                      \n"
      "addp     v0.8h, v0.8h, v2.8h                        \n"
      "addp     v4.8h, v4.8h, v5.8h                        \n"
      "addp     v6.8h, v6.8h, v7.8h                        \n"
      "subs     %w[w], %w[w], #16                          \n"
      "addp     v4.8h, v4.8h, v6.8h                        \n"
      "umulh    z0.h, z0.h, z16.h                          \n"
      "umulh    z4.h, z4.h, z16.h                          \n"
      "st1b     {z0.h}, p0, [%[dst]]                       \n"
      "st1b     {z4.h}, p0, [%[dst], %[eight]]             \n"
      "add      %[dst], %[dst], #16                        \n"
      "b.ge     1b                                         \n"
      "2:                                                  \n"
      "adds     %w[w], %w[w], #16                          \n"
      "b.le     99f                                        \n"
      // Predicated tail (1..15 pixels, safe at any SVE VL >= 128).
      "whilelt  p1.h, wzr, %w[w]                           \n"
      "whilelt  p2.h, %w[vl_h], %w[w]                      \n"
      "ld4h     {z0.h, z1.h, z2.h, z3.h}, p1/z, [%[src]]   \n"
      "incb     %[src], all, mul #4                        \n"
      "ld4h     {z4.h, z5.h, z6.h, z7.h}, p2/z, [%[src]]   \n"
      "add      z0.h, z0.h, z1.h                           \n"
      "add      z2.h, z2.h, z3.h                           \n"
      "add      z4.h, z4.h, z5.h                           \n"
      "add      z6.h, z6.h, z7.h                           \n"
      "add      z0.h, z0.h, z2.h                           \n"
      "add      z4.h, z4.h, z6.h                           \n"
      "umulh    z0.h, z0.h, z16.h                          \n"
      "umulh    z4.h, z4.h, z16.h                          \n"
      "st1b     {z0.h}, p1, [%[dst]]                       \n"
      "st1b     {z4.h}, p2, [%[dst], #1, mul vl]           \n"
      "99:                                                 \n"
      : [src] "+r"(src_ptr), [dst] "+r"(dst_ptr), [w] "+r"(dst_width),
        [vl_h] "=&r"(vl_h), [eight] "=&r"(eight)
      : [scaleval] "r"(scaleval)
      : "memory", "cc", "z0", "z1", "z2", "z3", "z4", "z5", "z6", "z7", "z16",
        "p0", "p1", "p2");
}

void ScaleAddCols1_SVE2(int dst_width,
                        int boxheight,
                        int x,
                        int dx,
                        const uint16_t* src_ptr,
                        uint8_t* dst_ptr) {
  int64_t bw, bw2, bw3;
  uint64_t t;
  uint32_t sv;
  asm volatile(
      "cmp      %w[w], #0                                  \n"
      "b.le     99f                                        \n"
      "lsr      %w[bw], %w[dx], #16                        \n"
      "mul      %w[sv], %w[bw], %w[bh]                     \n"
      "mov      %w[t], #0x10000                            \n"
      "udiv     %w[sv], %w[t], %w[sv]                      \n"
      "lsr      %w[t], %w[x], #16                          \n"
      "add      %[s], %[s], %[t], lsl #1                   \n"
      "dup      z7.h, %w[sv]                               \n"
      "ptrue    p3.b                                       \n"
      "ptrue    p2.h, vl4                                  \n"
      "cmp      %w[bw], #8                                 \n"
      "b.gt     2f                                         \n"
      // Path 1: 1 <= bw <= 8 (predicated ld1h + addp + umulh + narrowing st1b).
      "whilelt  p0.h, wzr, %w[bw]                          \n"
      "lsl      %[bw2], %[bw], #1                          \n"
      "add      %[bw3], %[bw2], %[bw]                      \n"
      "subs     %w[w], %w[w], #4                           \n"
      "b.lt     15f                                        \n"
      "1:                                                  \n"
      "ld1h     {z0.h}, p0/z, [%[s]]                       \n"
      "ld1h     {z1.h}, p0/z, [%[s], %[bw], lsl #1]        \n"
      "ld1h     {z2.h}, p0/z, [%[s], %[bw2], lsl #1]       \n"
      "ld1h     {z3.h}, p0/z, [%[s], %[bw3], lsl #1]       \n"
      "add      %[s], %[s], %[bw], lsl #3                  \n"
      "addp     v0.8h, v0.8h, v1.8h                        \n"
      "addp     v2.8h, v2.8h, v3.8h                        \n"
      "addp     v0.8h, v0.8h, v2.8h                        \n"
      "addp     v0.8h, v0.8h, v0.8h                        \n"
      "umulh    z0.h, z0.h, z7.h                           \n"
      "subs     %w[w], %w[w], #4                           \n"
      "st1b     {z0.h}, p2, [%[dst]]                       \n"
      "add      %[dst], %[dst], #4                         \n"
      "b.ge     1b                                         \n"
      "15:                                                 \n"
      "adds     %w[w], %w[w], #4                           \n"
      "b.le     99f                                        \n"
      "16:                                                 \n"
      "ld1h     {z0.h}, p0/z, [%[s]]                       \n"
      "add      %[s], %[s], %[bw], lsl #1                  \n"
      "uaddv    d0, p3, z0.h                               \n"
      "fmov     %x[t], d0                                  \n"
      "mul      %w[t], %w[t], %w[sv]                       \n"
      "lsr      %w[t], %w[t], #16                          \n"
      "strb     %w[t], [%[dst]], #1                        \n"
      "subs     %w[w], %w[w], #1                           \n"
      "b.gt     16b                                        \n"
      "b        99f                                        \n"
      // Path 2: 9 <= bw <= 16 on VL=128 (2 predicated loads/px, 4 px/iter).
      "2:                                                  \n"
      "cnth     %x[bw2]                                    \n"
      "cmp      %w[bw2], #8                                \n"
      "b.ne     5f                                         \n"
      "cmp      %w[bw], #16                                \n"
      "b.gt     5f                                         \n"
      "mov      %w[t], #8                                  \n"
      "whilelt  p1.h, %w[t], %w[bw]                        \n"
      "lsl      %[bw2], %[bw], #1                          \n"
      "subs     %w[w], %w[w], #4                           \n"
      "b.lt     25f                                        \n"
      "21:                                                 \n"
      "ld1h     {z0.h}, p3/z, [%[s]]                       \n"
      "ld1h     {z4.h}, p1/z, [%[s], #1, mul vl]           \n"
      "add      %[s], %[s], %[bw2]                         \n"
      "ld1h     {z1.h}, p3/z, [%[s]]                       \n"
      "ld1h     {z5.h}, p1/z, [%[s], #1, mul vl]           \n"
      "add      %[s], %[s], %[bw2]                         \n"
      "ld1h     {z2.h}, p3/z, [%[s]]                       \n"
      "ld1h     {z6.h}, p1/z, [%[s], #1, mul vl]           \n"
      "add      %[s], %[s], %[bw2]                         \n"
      "ld1h     {z3.h}, p3/z, [%[s]]                       \n"
      "ld1h     {z16.h}, p1/z, [%[s], #1, mul vl]          \n"
      "add      %[s], %[s], %[bw2]                         \n"
      "add      v0.8h, v0.8h, v4.8h                        \n"
      "add      v1.8h, v1.8h, v5.8h                        \n"
      "add      v2.8h, v2.8h, v6.8h                        \n"
      "add      v3.8h, v3.8h, v16.8h                       \n"
      "addp     v0.8h, v0.8h, v1.8h                        \n"
      "addp     v2.8h, v2.8h, v3.8h                        \n"
      "addp     v0.8h, v0.8h, v2.8h                        \n"
      "addp     v0.8h, v0.8h, v0.8h                        \n"
      "umulh    z0.h, z0.h, z7.h                           \n"
      "subs     %w[w], %w[w], #4                           \n"
      "st1b     {z0.h}, p2, [%[dst]]                       \n"
      "add      %[dst], %[dst], #4                         \n"
      "b.ge     21b                                        \n"
      "25:                                                 \n"
      "adds     %w[w], %w[w], #4                           \n"
      "b.le     99f                                        \n"
      // Path 3: general bw > 16 (or VL > 128) VL-agnostic predicated loop.
      "5:                                                  \n"
      "mov      z0.h, #0                                   \n"
      "mov      %[bw2], #0                                 \n"
      "whilelt  p0.h, %x[bw2], %x[bw]                      \n"
      "6:                                                  \n"
      "ld1h     {z1.h}, p0/z, [%[s], %[bw2], lsl #1]       \n"
      "add      z0.h, z0.h, z1.h                           \n"
      "inch     %x[bw2]                                    \n"
      "whilelt  p0.h, %x[bw2], %x[bw]                      \n"
      "b.first  6b                                         \n"
      "add      %[s], %[s], %[bw], lsl #1                  \n"
      "uaddv    d0, p3, z0.h                               \n"
      "fmov     %x[bw3], d0                                \n"
      "mul      %w[bw3], %w[bw3], %w[sv]                   \n"
      "lsr      %w[bw3], %w[bw3], #16                      \n"
      "strb     %w[bw3], [%[dst]], #1                      \n"
      "subs     %w[w], %w[w], #1                           \n"
      "b.gt     5b                                         \n"
      "99:                                                 \n"
      : [s] "+r"(src_ptr), [dst] "+r"(dst_ptr), [w] "+r"(dst_width),
        [bw] "=&r"(bw), [bw2] "=&r"(bw2), [bw3] "=&r"(bw3), [t] "=&r"(t),
        [sv] "=&r"(sv)
      : [bh] "r"(boxheight), [x] "r"(x), [dx] "r"(dx)
      : "memory", "cc", "z0", "z1", "z2", "z3", "z4", "z5", "z6", "z7", "z16",
        "p0", "p1", "p2", "p3");
}

void ScaleAddCols2_SVE2(int dst_width,
                        int boxheight,
                        int x,
                        int dx,
                        const uint16_t* src_ptr,
                        uint8_t* dst_ptr) {
  int64_t mb, x64, dx64, i0, i1, i2, i3, i4;
  uint64_t t;
  uint32_t s0, s1, sv;
  asm volatile(
      "cmp      %w[w], #0                                  \n"
      "b.le     99f                                        \n"
      "mov      %w[x], %w[xin]                             \n"
      "mov      %w[dx], %w[dxin]                           \n"
      "lsr      %w[mb], %w[dx], #16                        \n"
      "mul      %w[t], %w[mb], %w[bh]                      \n"
      "mov      %w[sv], #0x10000                           \n"
      "udiv     %w[s0], %w[sv], %w[t]                      \n"
      "add      %w[t], %w[t], %w[bh]                       \n"
      "udiv     %w[s1], %w[sv], %w[t]                      \n"
      "ptrue    p3.b                                       \n"
      // Fast path: 8 <= minbw <= 15 on VL=128 (2 predicated loads/px, 4/iter).
      "cmp      %w[mb], #8                                 \n"
      "b.lt     5f                                         \n"
      "cmp      %w[mb], #15                                \n"
      "b.gt     5f                                         \n"
      "cnth     %x[i0]                                     \n"
      "cmp      %w[i0], #8                                 \n"
      "b.ne     5f                                         \n"
      "subs     %w[w], %w[w], #4                           \n"
      "b.lt     25f                                        \n"
      "ptrue    p5.h, vl4                                  \n"
      "dup      v16.4s, %w[x]                              \n"
      "dup      v18.4s, %w[dx]                             \n"
      "index    z17.s, #0, #1                              \n"
      "mla      v16.4s, v17.4s, v18.4s                     \n"
      "shl      v19.4s, v18.4s, #2                         \n"
      "dup      v20.4s, %w[mb]                             \n"
      "dup      v23.4h, %w[s0]                             \n"
      "dup      v24.4h, %w[s1]                             \n"
      "mov      %w[sv], #8                                 \n"
      "lsr      %[i0], %[x], #16                           \n"
      "21:                                                 \n"
      "add      %[i1], %[x], %[dx]                         \n"
      "add      %[i2], %[x], %[dx], lsl #1                 \n"
      "add      %[x], %[x], %[dx], lsl #2                  \n"
      "add      %[i3], %[i2], %[dx]                        \n"
      "lsr      %[i1], %[i1], #16                          \n"
      "lsr      %[i2], %[i2], #16                          \n"
      "lsr      %[i3], %[i3], #16                          \n"
      "lsr      %[i4], %[x], #16                           \n"
      "sub      %w[t], %w[i1], %w[i0]                      \n"
      "whilelt  p0.h, %w[sv], %w[t]                        \n"
      "add      %[i0], %[src], %[i0], lsl #1               \n"
      "sub      %w[t], %w[i2], %w[i1]                      \n"
      "whilelt  p1.h, %w[sv], %w[t]                        \n"
      "add      %[i1], %[src], %[i1], lsl #1               \n"
      "sub      %w[t], %w[i3], %w[i2]                      \n"
      "whilelt  p2.h, %w[sv], %w[t]                        \n"
      "add      %[i2], %[src], %[i2], lsl #1               \n"
      "sub      %w[t], %w[i4], %w[i3]                      \n"
      "whilelt  p4.h, %w[sv], %w[t]                        \n"
      "add      %[i3], %[src], %[i3], lsl #1               \n"
      "ld1h     {z0.h}, p3/z, [%[i0]]                      \n"
      "ld1h     {z4.h}, p0/z, [%[i0], #1, mul vl]          \n"
      "ld1h     {z1.h}, p3/z, [%[i1]]                      \n"
      "ld1h     {z5.h}, p1/z, [%[i1], #1, mul vl]          \n"
      "ld1h     {z2.h}, p3/z, [%[i2]]                      \n"
      "ld1h     {z6.h}, p2/z, [%[i2], #1, mul vl]          \n"
      "ld1h     {z3.h}, p3/z, [%[i3]]                      \n"
      "ld1h     {z7.h}, p4/z, [%[i3], #1, mul vl]          \n"
      "mov      %[i0], %[i4]                               \n"
      "add      v0.8h, v0.8h, v4.8h                        \n"
      "add      v1.8h, v1.8h, v5.8h                        \n"
      "add      v2.8h, v2.8h, v6.8h                        \n"
      "add      v3.8h, v3.8h, v7.8h                        \n"
      "add      v4.4s, v16.4s, v18.4s                      \n"
      "ushr     v5.4s, v16.4s, #16                         \n"
      "ushr     v4.4s, v4.4s, #16                          \n"
      "add      v16.4s, v16.4s, v19.4s                     \n"
      "sub      v4.4s, v4.4s, v5.4s                        \n"
      "cmgt     v4.4s, v4.4s, v20.4s                       \n"
      "addp     v0.8h, v0.8h, v1.8h                        \n"
      "addp     v2.8h, v2.8h, v3.8h                        \n"
      "addp     v0.8h, v0.8h, v2.8h                        \n"
      "addp     v0.8h, v0.8h, v0.8h                        \n"
      "xtn      v4.4h, v4.4s                               \n"
      "bsl      v4.8b, v24.8b, v23.8b                      \n"
      "umulh    z0.h, z0.h, z4.h                           \n"
      "subs     %w[w], %w[w], #4                           \n"
      "st1b     {z0.h}, p5, [%[dst]]                       \n"
      "add      %[dst], %[dst], #4                         \n"
      "b.ge     21b                                        \n"
      "25:                                                 \n"
      "adds     %w[w], %w[w], #4                           \n"
      "b.le     99f                                        \n"
      // General VL-agnostic predicated loop (also handles 1..3 px tail).
      "5:                                                  \n"
      "lsr      %[i0], %[x], #16                           \n"
      "add      %[x], %[x], %[dx]                          \n"
      "lsr      %[i1], %[x], #16                           \n"
      "sub      %w[i1], %w[i1], %w[i0]                     \n"
      "cmp      %w[i1], %w[mb]                             \n"
      "csel     %w[sv], %w[s0], %w[s1], eq                 \n"
      "add      %[i2], %[src], %[i0], lsl #1               \n"
      "mov      z0.h, #0                                   \n"
      "mov      %[i3], #0                                  \n"
      "whilelt  p0.h, %x[i3], %x[i1]                       \n"
      "6:                                                  \n"
      "ld1h     {z1.h}, p0/z, [%[i2], %[i3], lsl #1]       \n"
      "add      z0.h, z0.h, z1.h                           \n"
      "inch     %x[i3]                                     \n"
      "whilelt  p0.h, %x[i3], %x[i1]                       \n"
      "b.first  6b                                         \n"
      "uaddv    d0, p3, z0.h                               \n"
      "fmov     %x[t], d0                                  \n"
      "mul      %w[t], %w[t], %w[sv]                       \n"
      "lsr      %w[t], %w[t], #16                          \n"
      "strb     %w[t], [%[dst]], #1                        \n"
      "subs     %w[w], %w[w], #1                           \n"
      "b.gt     5b                                         \n"
      "99:                                                 \n"
      : [dst] "+r"(dst_ptr), [w] "+r"(dst_width), [x] "=&r"(x64),
        [dx] "=&r"(dx64), [mb] "=&r"(mb), [s0] "=&r"(s0), [s1] "=&r"(s1),
        [sv] "=&r"(sv), [t] "=&r"(t), [i0] "=&r"(i0), [i1] "=&r"(i1),
        [i2] "=&r"(i2), [i3] "=&r"(i3), [i4] "=&r"(i4)
      : [src] "r"(src_ptr), [bh] "r"(boxheight), [xin] "r"(x), [dxin] "r"(dx)
      : "memory", "cc", "z0", "z1", "z2", "z3", "z4", "z5", "z6", "z7", "z16",
        "z17", "z18", "z19", "z20", "z23", "z24", "p0", "p1", "p2", "p3", "p4",
        "p5");
}

// clang-format off
#define SCALEUVADDCOLS3_SVE(LP0, LP1, SP0, SP1)               \
  "ld3w     {z0.s, z1.s, z2.s}, " LP0 "/z, [%[src_uv]]    \n" \
  "incb     %[src_uv], all, mul #3                        \n" \
  "ld3w     {z3.s, z4.s, z5.s}, " LP1 "/z, [%[src_uv]]    \n" \
  "incb     %[src_uv], all, mul #3                        \n" \
  "add      z0.h, z0.h, z1.h                              \n" \
  "add      z3.h, z3.h, z4.h                              \n" \
  "add      z0.h, z0.h, z2.h                              \n" \
  "add      z3.h, z3.h, z5.h                              \n" \
  "umulh    z0.h, z0.h, z6.h                              \n" \
  "umulh    z3.h, z3.h, z6.h                              \n" \
  "st1b     {z0.h}, " SP0 ", [%[dst_uv]]                  \n" \
  "st1b     {z3.h}, " SP1 ", [%[dst_uv], #1, mul vl]      \n" \
  "incb     %[dst_uv]                                     \n"
// clang-format on

// Scale UV columns by 3 box filter using SVE2.
void ScaleUVAddCols3_SVE2(int dst_width,
                          int scaleval,
                          const uint16_t* src_uv,
                          uint8_t* dst_uv) {
  int vl, vl_w;
  asm volatile(
      "cnth     %x[vl]                                        \n"
      "cntw     %x[vl_w]                                      \n"
      "dup      z6.h, %w[scaleval]                            \n"
      "subs     %w[dst_width], %w[dst_width], %w[vl]          \n"
      "b.lt     2f                                            \n"

      "ptrue    p0.b                                          \n"
      "1:                                                     \n"  //
      SCALEUVADDCOLS3_SVE("p0", "p0", "p0", "p0")
      "subs     %w[dst_width], %w[dst_width], %w[vl]          \n"
      "b.ge     1b                                            \n"

      "2:                                                     \n"
      "adds     %w[dst_width], %w[dst_width], %w[vl]          \n"
      "b.le     99f                                           \n"

      "whilelt  p1.s, wzr, %w[dst_width]                      \n"
      "whilelt  p2.s, %w[vl_w], %w[dst_width]                 \n"
      "lsl      %w[dst_width], %w[dst_width], #1              \n"
      "whilelt  p3.h, wzr, %w[dst_width]                      \n"
      "whilelt  p4.h, %w[vl], %w[dst_width]                   \n"  //
      SCALEUVADDCOLS3_SVE("p1", "p2", "p3", "p4")

      "99:                                                    \n"
      : [src_uv] "+r"(src_uv), [dst_uv] "+r"(dst_uv),
        [dst_width] "+r"(dst_width), [vl] "=&r"(vl), [vl_w] "=&r"(vl_w)
      : [scaleval] "r"(scaleval)
      : "memory", "cc", "z0", "z1", "z2", "z3", "z4", "z5", "z6", "p0", "p1",
        "p2", "p3", "p4");
}

#undef SCALEUVADDCOLS3_SVE

#if defined(__clang__)
#pragma clang attribute pop
#elif defined(__GNUC__)
#pragma GCC pop_options
#endif

#endif  // !defined(LIBYUV_DISABLE_SVE) && defined(__aarch64__)

#ifdef __cplusplus
}  // extern "C"
}  // namespace libyuv
#endif
