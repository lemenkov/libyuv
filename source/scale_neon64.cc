/*
 *  Copyright 2014 The LibYuv Project Authors. All rights reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS. All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#include <assert.h>

#include "libyuv/row.h"
#include "libyuv/scale.h"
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

// This module is for GCC Neon armv8 64 bit.
#if !defined(LIBYUV_DISABLE_NEON) && defined(__aarch64__)

// Read 128x1 throw away even pixels, and write 64x1 (with 16x1 tail).
void ScaleRowDown2_NEON(const uint8_t* src_ptr,
                        ptrdiff_t src_stride,
                        uint8_t* dst,
                        int dst_width) {
  (void)src_stride;
  asm volatile(
      "subs        %w[dst_width], %w[dst_width], #64 \n"
      "b.lt        2f                                \n"

      "1:                                            \n"
      "ldp         q0, q1, [%[src_ptr]]              \n"
      "ldp         q2, q3, [%[src_ptr], #32]         \n"
      "ldp         q4, q5, [%[src_ptr], #64]         \n"
      "ldp         q6, q7, [%[src_ptr], #96]         \n"
      "add         %[src_ptr], %[src_ptr], #128      \n"
      "uzp2        v0.16b, v0.16b, v1.16b            \n"
      "uzp2        v1.16b, v2.16b, v3.16b            \n"
      "uzp2        v2.16b, v4.16b, v5.16b            \n"
      "uzp2        v3.16b, v6.16b, v7.16b            \n"
      "subs        %w[dst_width], %w[dst_width], #64 \n"
      "stp         q0, q1, [%[dst_ptr]]              \n"
      "stp         q2, q3, [%[dst_ptr], #32]         \n"
      "add         %[dst_ptr], %[dst_ptr], #64       \n"
      "b.ge        1b                                \n"

      "2:                                            \n"
      "adds        %w[dst_width], %w[dst_width], #64 \n"
      "b.le        99f                               \n"

      "3:                                            \n"
      "ldp         q0, q1, [%[src_ptr]], #32         \n"
      "subs        %w[dst_width], %w[dst_width], #16 \n"
      "uzp2        v0.16b, v0.16b, v1.16b            \n"
      "str         q0, [%[dst_ptr]], #16             \n"
      "b.gt        3b                                \n"

      "99:                                           \n"
      : [src_ptr] "+r"(src_ptr),     // %[src_ptr]
        [dst_ptr] "+r"(dst),         // %[dst_ptr]
        [dst_width] "+r"(dst_width)  // %[dst_width]
      :
      : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7");
}

// Read 32x2 average down and write 16x1.
void ScaleRowDown2Box_NEON(const uint8_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint8_t* dst,
                           int dst_width) {
  asm volatile(
      // change the stride to row 2 pointer
      "add         %1, %1, %0                    \n"
      "1:          \n"
      "ldp         q0, q1, [%0], #32             \n"  // load row 1 and post inc
      "ldp         q2, q3, [%1], #32             \n"  // load row 2 and post inc
      "subs        %w3, %w3, #16                 \n"  // 16 processed per loop
      "uaddlp      v0.8h, v0.16b                 \n"  // row 1 add adjacent
      "prfm        pldl1keep, [%0, 448]          \n"  // prefetch 7 lines ahead
      "uaddlp      v1.8h, v1.16b                 \n"
      "prfm        pldl1keep, [%1, 448]          \n"
      "uadalp      v0.8h, v2.16b                 \n"  // += row 2 add adjacent
      "uadalp      v1.8h, v3.16b                 \n"
      "rshrn       v0.8b, v0.8h, #2              \n"  // round and pack
      "rshrn       v1.8b, v1.8h, #2              \n"
      "stp         d0, d1, [%2], #16             \n"
      "b.gt        1b                            \n"
      : "+r"(src_ptr),     // %0
        "+r"(src_stride),  // %1
        "+r"(dst),         // %2
        "+r"(dst_width)    // %3
      :
      : "memory", "cc", "v0", "v1", "v2", "v3"  // Clobber List
  );
}

void ScaleRowDown4_NEON(const uint8_t* src_ptr,
                        ptrdiff_t src_stride,
                        uint8_t* dst_ptr,
                        int dst_width) {
  (void)src_stride;
  asm volatile(
      "1:          \n"
      "ldp         q0, q1, [%0]                  \n"
      "ldp         q2, q3, [%0, #32]             \n"
      "add         %0, %0, #64                   \n"
      "subs        %w2, %w2, #16                 \n"  // 16 processed per loop
      "uzp2        v0.8h, v0.8h, v1.8h           \n"
      "uzp2        v2.8h, v2.8h, v3.8h           \n"
      "uzp1        v2.16b, v0.16b, v2.16b        \n"
      "prfm        pldl1keep, [%0, 448]          \n"  // prefetch 7 lines ahead
      "str         q2, [%1], #16                 \n"
      "b.gt        1b                            \n"
      : "+r"(src_ptr),   // %0
        "+r"(dst_ptr),   // %1
        "+r"(dst_width)  // %2
      :
      : "memory", "cc", "v0", "v1", "v2", "v3");
}

void ScaleRowDown4Box_NEON(const uint8_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint8_t* dst_ptr,
                           int dst_width) {
  const uint8_t* src_ptr1 = src_ptr + src_stride;
  const uint8_t* src_ptr2 = src_ptr + src_stride * 2;
  const uint8_t* src_ptr3 = src_ptr + src_stride * 3;
  asm volatile(
      "1:          \n"
      "ldp         q0, q4, [%0], #32             \n"  // load up 16x8
      "ldp         q1, q5, [%2], #32             \n"
      "ldp         q2, q6, [%3], #32             \n"
      "ldp         q3, q7, [%4], #32             \n"
      "subs        %w5, %w5, #8                  \n"
      "uaddlp      v0.8h, v0.16b                 \n"
      "uaddlp      v4.8h, v4.16b                 \n"
      "prfm        pldl1keep, [%0, 448]          \n"  // prefetch 7 lines ahead
      "uaddlp      v2.8h, v2.16b                 \n"
      "uaddlp      v6.8h, v6.16b                 \n"
      "prfm        pldl1keep, [%2, 448]          \n"
      "uadalp      v0.8h, v1.16b                 \n"
      "uadalp      v4.8h, v5.16b                 \n"
      "prfm        pldl1keep, [%3, 448]          \n"
      "uadalp      v2.8h, v3.16b                 \n"
      "uadalp      v6.8h, v7.16b                 \n"
      "prfm        pldl1keep, [%4, 448]          \n"
      "add         v0.8h, v0.8h, v2.8h           \n"
      "add         v4.8h, v4.8h, v6.8h           \n"
      "addp        v0.8h, v0.8h, v4.8h           \n"
      "rshrn       v0.8b, v0.8h, #4              \n"  // divide by 16 w/rounding
      "str         d0, [%1], #8                  \n"
      "b.gt        1b                            \n"
      : "+r"(src_ptr),   // %0
        "+r"(dst_ptr),   // %1
        "+r"(src_ptr1),  // %2
        "+r"(src_ptr2),  // %3
        "+r"(src_ptr3),  // %4
        "+r"(dst_width)  // %5
      :
      : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7");
}

static const uvec8 kShuf34_0 = {
    0, 1, 3, 4, 5, 7, 8, 9, 11, 12, 13, 15, 16, 17, 19, 20,
};
static const uvec8 kShuf34_1 = {
    5, 7, 8, 9, 11, 12, 13, 15, 16, 17, 19, 20, 21, 23, 24, 25,
};
static const uvec8 kShuf34_2 = {
    11, 12, 13, 15, 16, 17, 19, 20, 21, 23, 24, 25, 27, 28, 29, 31,
};

// Down scale from 4 to 3 pixels. Point samples 64 pixels to 48 pixels.
void ScaleRowDown34_NEON(const uint8_t* src_ptr,
                         ptrdiff_t src_stride,
                         uint8_t* dst_ptr,
                         int dst_width) {
  (void)src_stride;
  asm volatile(
      "ld1         {v29.16b}, [%[kShuf34_0]]     \n"
      "ld1         {v30.16b}, [%[kShuf34_1]]     \n"
      "ld1         {v31.16b}, [%[kShuf34_2]]     \n"
      "1:          \n"
      "ld1         {v0.16b,v1.16b,v2.16b,v3.16b}, [%[src_ptr]], #64 \n"
      "subs        %w[width], %w[width], #48     \n"
      "tbl         v0.16b, {v0.16b, v1.16b}, v29.16b \n"
      "prfm        pldl1keep, [%[src_ptr], 448]  \n"
      "tbl         v1.16b, {v1.16b, v2.16b}, v30.16b \n"
      "tbl         v2.16b, {v2.16b, v3.16b}, v31.16b \n"
      "st1         {v0.16b,v1.16b,v2.16b}, [%[dst_ptr]], #48 \n"
      "b.gt        1b                            \n"
      : [src_ptr] "+r"(src_ptr),      // %[src_ptr]
        [dst_ptr] "+r"(dst_ptr),      // %[dst_ptr]
        [width] "+r"(dst_width)       // %[width]
      : [kShuf34_0] "r"(&kShuf34_0),  // %[kShuf34_0]
        [kShuf34_1] "r"(&kShuf34_1),  // %[kShuf34_1]
        [kShuf34_2] "r"(&kShuf34_2)   // %[kShuf34_2]
      : "memory", "cc", "v0", "v1", "v2", "v3", "v29", "v30", "v31");
}

#if !defined(LIBYUV_USE_ST3)
static const uvec8 kShuf34Interleave[3] = {
    {0, 16, 32, 1, 17, 33, 2, 18, 34, 3, 19, 35, 4, 20, 36, 5},
    {21, 37, 6, 22, 38, 7, 23, 39, 8, 24, 40, 9, 25, 41, 10, 26},
    {42, 11, 27, 43, 12, 28, 44, 13, 29, 45, 14, 30, 46, 15, 31, 47}};
#endif

void ScaleRowDown34_0_Box_NEON(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width) {
  asm volatile(
#if !defined(LIBYUV_USE_ST3)
      "ld1         {v29.16b,v30.16b,v31.16b}, [%[kShuf]] \n"
#endif
      "movi        v24.16b, #3                   \n"
      "add         %3, %3, %0                    \n"

      "1:          \n"
      "ldp         q0, q1, [%0]                  \n"  // src line 0
      "ldp         q2, q3, [%0, #32]             \n"
      "add         %0, %0, #64                   \n"
      "ldp         q4, q5, [%3]                  \n"  // src line 1
      "ldp         q6, q7, [%3, #32]             \n"
      "add         %3, %3, #64                   \n"
      "subs        %w2, %w2, #48                 \n"

      // filter src line 0 with src line 1: (3 * line_0 + line_1 + 2) >> 2
      "ushll       v16.8h, v4.8b, #0             \n"
      "ushll       v17.8h, v5.8b, #0             \n"
      "ushll       v18.8h, v6.8b, #0             \n"
      "ushll       v19.8h, v7.8b, #0             \n"
      "ushll2      v20.8h, v4.16b, #0            \n"
      "ushll2      v21.8h, v5.16b, #0            \n"
      "ushll2      v22.8h, v6.16b, #0            \n"
      "ushll2      v23.8h, v7.16b, #0            \n"

      "umlal       v16.8h, v0.8b, v24.8b         \n"
      "umlal       v17.8h, v1.8b, v24.8b         \n"
      "umlal       v18.8h, v2.8b, v24.8b         \n"
      "umlal       v19.8h, v3.8b, v24.8b         \n"
      "umlal2      v20.8h, v0.16b, v24.16b       \n"
      "umlal2      v21.8h, v1.16b, v24.16b       \n"
      "umlal2      v22.8h, v2.16b, v24.16b       \n"
      "umlal2      v23.8h, v3.16b, v24.16b       \n"
      "prfm        pldl1keep, [%0, 448]          \n"  // prefetch 7 lines ahead

      "uqrshrn     v4.8b, v16.8h, #2             \n"
      "uqrshrn     v5.8b, v17.8h, #2             \n"
      "uqrshrn     v6.8b, v18.8h, #2             \n"
      "uqrshrn     v7.8b, v19.8h, #2             \n"
      "uqrshrn2    v4.16b, v20.8h, #2            \n"
      "uqrshrn2    v5.16b, v21.8h, #2            \n"
      "uqrshrn2    v6.16b, v22.8h, #2            \n"
      "uqrshrn2    v7.16b, v23.8h, #2            \n"
      "prfm        pldl1keep, [%3, 448]          \n"

      // Deinterleave 64 bytes in v4..v7 into 4 streams v0..v3
      "uzp1        v16.16b, v4.16b, v5.16b       \n"
      "uzp2        v17.16b, v4.16b, v5.16b       \n"
      "uzp1        v18.16b, v6.16b, v7.16b       \n"
      "uzp2        v19.16b, v6.16b, v7.16b       \n"
      "uzp1        v0.16b, v16.16b, v18.16b      \n"
      "uzp2        v2.16b, v16.16b, v18.16b      \n"
      "uzp1        v1.16b, v17.16b, v19.16b      \n"
      "uzp2        v3.16b, v17.16b, v19.16b      \n"

      // a0 = (src[0] * 3 + s[1] * 1 + 2) >> 2
      "ushll       v16.8h, v1.8b, #0             \n"
      "ushll2      v17.8h, v1.16b, #0            \n"
      "umlal       v16.8h, v0.8b, v24.8b         \n"
      "umlal2      v17.8h, v0.16b, v24.16b       \n"
      "uqrshrn     v0.8b, v16.8h, #2             \n"
      "uqrshrn2    v0.16b, v17.8h, #2            \n"

      // a1 = (src[1] * 1 + s[2] * 1 + 1) >> 1
      "urhadd      v1.16b, v1.16b, v2.16b        \n"

      // a2 = (src[2] * 1 + s[3] * 3 + 2) >> 2
      "ushll       v16.8h, v2.8b, #0             \n"
      "ushll2      v17.8h, v2.16b, #0            \n"
      "umlal       v16.8h, v3.8b, v24.8b         \n"
      "umlal2      v17.8h, v3.16b, v24.16b       \n"
      "uqrshrn     v2.8b, v16.8h, #2             \n"
      "uqrshrn2    v2.16b, v17.8h, #2            \n"

#if defined(LIBYUV_USE_ST3)
      "st3         {v0.16b,v1.16b,v2.16b}, [%1], #48 \n"
#else
      "tbl         v4.16b, {v0.16b,v1.16b,v2.16b}, v29.16b \n"
      "tbl         v5.16b, {v0.16b,v1.16b,v2.16b}, v30.16b \n"
      "tbl         v6.16b, {v0.16b,v1.16b,v2.16b}, v31.16b \n"
      "stp         q4, q5, [%1], #32             \n"
      "str         q6, [%1], #16                 \n"
#endif

      "b.gt        1b                            \n"
      : "+r"(src_ptr),    // %0
        "+r"(dst_ptr),    // %1
        "+r"(dst_width),  // %2
        "+r"(src_stride)  // %3
      :
#if !defined(LIBYUV_USE_ST3)
      [kShuf] "r"(&kShuf34Interleave)
#endif
      : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7", "v16",
        "v17", "v18", "v19", "v20", "v21", "v22", "v23", "v24"
#if !defined(LIBYUV_USE_ST3)
        ,
        "v29", "v30", "v31"
#endif
  );
}

void ScaleRowDown34_1_Box_NEON(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width) {
  asm volatile(
#if !defined(LIBYUV_USE_ST3)
      "ld1         {v29.16b,v30.16b,v31.16b}, [%[kShuf]] \n"
#endif
      "movi        v20.16b, #3                   \n"
      "add         %3, %3, %0                    \n"

      "1:          \n"
      "ldp         q0, q1, [%0]                  \n"  // src line 0
      "ldp         q2, q3, [%0, #32]             \n"
      "add         %0, %0, #64                   \n"
      "ldp         q4, q5, [%3]                  \n"  // src line 1
      "ldp         q6, q7, [%3, #32]             \n"
      "add         %3, %3, #64                   \n"
      "subs        %w2, %w2, #48                 \n"
      // average src line 0 with src line 1
      "urhadd      v4.16b, v0.16b, v4.16b        \n"
      "urhadd      v5.16b, v1.16b, v5.16b        \n"
      "urhadd      v6.16b, v2.16b, v6.16b        \n"
      "urhadd      v7.16b, v3.16b, v7.16b        \n"
      "prfm        pldl1keep, [%0, 448]          \n"  // prefetch 7 lines ahead

      // Deinterleave 64 bytes in v4..v7 into 4 streams v0..v3
      "uzp1        v16.16b, v4.16b, v5.16b       \n"
      "uzp2        v17.16b, v4.16b, v5.16b       \n"
      "uzp1        v18.16b, v6.16b, v7.16b       \n"
      "uzp2        v19.16b, v6.16b, v7.16b       \n"
      "uzp1        v0.16b, v16.16b, v18.16b      \n"
      "uzp2        v2.16b, v16.16b, v18.16b      \n"
      "uzp1        v1.16b, v17.16b, v19.16b      \n"
      "uzp2        v3.16b, v17.16b, v19.16b      \n"

      // a0 = (src[0] * 3 + s[1] * 1 + 2) >> 2
      "ushll       v4.8h, v1.8b, #0              \n"
      "ushll2      v5.8h, v1.16b, #0             \n"
      "umlal       v4.8h, v0.8b, v20.8b          \n"
      "umlal2      v5.8h, v0.16b, v20.16b        \n"
      "uqrshrn     v0.8b, v4.8h, #2              \n"
      "uqrshrn2    v0.16b, v5.8h, #2             \n"
      "prfm        pldl1keep, [%3, 448]          \n"

      // a1 = (src[1] * 1 + s[2] * 1 + 1) >> 1
      "urhadd      v1.16b, v1.16b, v2.16b        \n"

      // a2 = (src[2] * 1 + s[3] * 3 + 2) >> 2
      "ushll       v4.8h, v2.8b, #0              \n"
      "ushll2      v5.8h, v2.16b, #0             \n"
      "umlal       v4.8h, v3.8b, v20.8b          \n"
      "umlal2      v5.8h, v3.16b, v20.16b        \n"
      "uqrshrn     v2.8b, v4.8h, #2              \n"
      "uqrshrn2    v2.16b, v5.8h, #2             \n"

#if defined(LIBYUV_USE_ST3)
      "st3         {v0.16b,v1.16b,v2.16b}, [%1], #48 \n"
#else
      "tbl         v4.16b, {v0.16b,v1.16b,v2.16b}, v29.16b \n"
      "tbl         v5.16b, {v0.16b,v1.16b,v2.16b}, v30.16b \n"
      "tbl         v6.16b, {v0.16b,v1.16b,v2.16b}, v31.16b \n"
      "stp         q4, q5, [%1], #32             \n"
      "str         q6, [%1], #16                 \n"
#endif
      "b.gt        1b                            \n"
      : "+r"(src_ptr),    // %0
        "+r"(dst_ptr),    // %1
        "+r"(dst_width),  // %2
        "+r"(src_stride)  // %3
      :
#if !defined(LIBYUV_USE_ST3)
      [kShuf] "r"(&kShuf34Interleave)
#endif
      : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7", "v16",
        "v17", "v18", "v19", "v20"
#if !defined(LIBYUV_USE_ST3)
        ,
        "v29", "v30", "v31"
#endif
  );
}

static const uvec8 kShuf38 = {0,  3,  6,  8,  11, 14, 16, 19,
                              22, 24, 27, 30, 0,  0,  0,  0};
static const vec16 kMult38_Div664 = {
    65536 / 12, 65536 / 12, 65536 / 8, 65536 / 12, 65536 / 12, 65536 / 8, 0, 0};
static const vec16 kMult38_Div996 = {65536 / 18, 65536 / 18, 65536 / 12,
                                     65536 / 18, 65536 / 18, 65536 / 12,
                                     0,          0};

// 32 -> 12
void ScaleRowDown38_NEON(const uint8_t* src_ptr,
                         ptrdiff_t src_stride,
                         uint8_t* dst_ptr,
                         int dst_width) {
  (void)src_stride;
  asm volatile(
      "ld1         {v3.16b}, [%[kShuf38]]        \n"
      "subs        %w[width], %w[width], #12     \n"
      "b.eq        2f                            \n"

      "1:          \n"
      "ldp         q0, q1, [%[src_ptr]], #32     \n"
      "subs        %w[width], %w[width], #12     \n"
      "tbl         v2.16b, {v0.16b, v1.16b}, v3.16b \n"
      "prfm        pldl1keep, [%[src_ptr], 448]  \n"  // prefetch 7 lines ahead
      "str         q2, [%[dst_ptr]]              \n"
      "add         %[dst_ptr], %[dst_ptr], #12   \n"
      "b.gt        1b                            \n"

      // Store exactly 12 bytes on the final iteration to avoid writing past
      // the end of the array.
      "2:          \n"
      "ldp         q0, q1, [%[src_ptr]]          \n"
      "tbl         v2.16b, {v0.16b, v1.16b}, v3.16b \n"
      "st1         {v2.8b}, [%[dst_ptr]], #8     \n"
      "st1         {v2.s}[2], [%[dst_ptr]]       \n"
      : [src_ptr] "+r"(src_ptr),  // %[src_ptr]
        [dst_ptr] "+r"(dst_ptr),  // %[dst_ptr]
        [width] "+r"(dst_width)   // %[width]
      : [kShuf38] "r"(&kShuf38)   // %[kShuf38]
      : "memory", "cc", "v0", "v1", "v2", "v3");
}

static const uvec8 kScaleRowDown38_3_BoxIndices1[] = {
    0, 1, 6, 7, 12, 13, 16, 17, 22, 23, 28, 29, 255, 255, 255, 255};
static const uvec8 kScaleRowDown38_3_BoxIndices2[] = {
    2, 3, 8, 9, 14, 15, 18, 19, 24, 25, 30, 31, 255, 255, 255, 255};
static const uvec8 kScaleRowDown38_3_BoxIndices3[] = {
    4, 5, 10, 11, 255, 255, 20, 21, 26, 27, 255, 255, 255, 255, 255, 255};
static const uvec8 kScaleRowDown38_NarrowIndices[] = {
    0, 2, 4, 6, 8, 10, 16, 18, 20, 22, 24, 26, 255, 255, 255, 255};

void ScaleRowDown38_3_Box_NEON(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width) {
  const uint8_t* src_ptr1 = src_ptr + src_stride;
  const uint8_t* src_ptr2 = src_ptr + src_stride * 2;
  asm volatile(
      "ld1         {v27.16b}, [%[tblArray1]]     \n"
      "ld1         {v28.16b}, [%[tblArray2]]     \n"
      "ld1         {v29.16b}, [%[tblArray3]]     \n"
      "ld1         {v31.16b}, [%[tblArray4]]     \n"
      "ld1         {v30.16b}, [%[div996]]        \n"

      "1:          \n"
      "ldp         q20, q0, [%[src_ptr]], #32    \n"
      "ldp         q21, q1, [%[src_ptr1]], #32   \n"
      "ldp         q22, q2, [%[src_ptr2]], #32   \n"

      "subs        %w[width], %w[width], #12     \n"

      // Add across strided rows first.
      "uaddl       v23.8h, v20.8b, v21.8b        \n"
      "uaddl       v3.8h, v0.8b, v1.8b           \n"
      "uaddl2      v24.8h, v20.16b, v21.16b      \n"
      "uaddl2      v4.8h, v0.16b, v1.16b         \n"

      "uaddw       v23.8h, v23.8h, v22.8b        \n"
      "uaddw       v3.8h, v3.8h, v2.8b           \n"
      "uaddw2      v24.8h, v24.8h, v22.16b       \n"  // abcdefgh ...
      "uaddw2      v4.8h, v4.8h, v2.16b          \n"

      // Permute groups of {three,three,two} into separate vectors to sum.
      "tbl         v20.16b, {v23.16b, v24.16b}, v27.16b \n"  // a d g ...
      "tbl         v0.16b, {v3.16b, v4.16b}, v27.16b \n"
      "tbl         v21.16b, {v23.16b, v24.16b}, v28.16b \n"  // b e h ...
      "tbl         v1.16b, {v3.16b, v4.16b}, v28.16b \n"
      "tbl         v22.16b, {v23.16b, v24.16b}, v29.16b \n"  // c f 0...
      "tbl         v2.16b, {v3.16b, v4.16b}, v29.16b \n"

      "add         v23.8h, v20.8h, v21.8h        \n"
      "add         v3.8h, v0.8h, v1.8h           \n"
      "add         v24.8h, v23.8h, v22.8h        \n"  // a+b+c d+e+f g+h
      "add         v4.8h, v3.8h, v2.8h           \n"

      "sqrdmulh    v24.8h, v24.8h, v30.8h        \n"  // v /= {9,9,6}
      "sqrdmulh    v25.8h, v4.8h, v30.8h         \n"
      "tbl         v21.16b, {v24.16b, v25.16b}, v31.16b \n"  // Narrow.
      "st1         {v21.d}[0], [%[dst_ptr]], #8  \n"
      "st1         {v21.s}[2], [%[dst_ptr]], #4  \n"
      "b.gt        1b                            \n"
      : [src_ptr] "+r"(src_ptr),                         // %[src_ptr]
        [dst_ptr] "+r"(dst_ptr),                         // %[dst_ptr]
        [src_ptr1] "+r"(src_ptr1),                       // %[src_ptr1]
        [src_ptr2] "+r"(src_ptr2),                       // %[src_ptr2]
        [width] "+r"(dst_width)                          // %[width]
      : [div996] "r"(&kMult38_Div996),                   // %[div996]
        [tblArray1] "r"(kScaleRowDown38_3_BoxIndices1),  // %[tblArray1]
        [tblArray2] "r"(kScaleRowDown38_3_BoxIndices2),  // %[tblArray2]
        [tblArray3] "r"(kScaleRowDown38_3_BoxIndices3),  // %[tblArray3]
        [tblArray4] "r"(kScaleRowDown38_NarrowIndices)   // %[tblArray4]
      : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v20", "v21", "v22",
        "v23", "v24", "v25", "v27", "v28", "v29", "v30", "v31");
}

static const uvec8 kScaleRowDown38_2_BoxIndices1[] = {
    0, 1, 3, 4, 6, 7, 8, 9, 11, 12, 14, 15, 255, 255, 255, 255};
static const uvec8 kScaleRowDown38_2_BoxIndices2[] = {
    2, 18, 5, 21, 255, 255, 10, 26, 13, 29, 255, 255, 255, 255, 255, 255};

void ScaleRowDown38_2_Box_NEON(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width) {
  const uint8_t* src_ptr1 = src_ptr + src_stride;
  asm volatile(
      "ld1         {v28.16b}, [%[tblArray1]]     \n"
      "ld1         {v29.16b}, [%[tblArray2]]     \n"
      "ld1         {v31.16b}, [%[tblArray3]]     \n"
      "ld1         {v30.8h}, [%[div664]]         \n"

      "1:          \n"
      "ldp         q20, q0, [%[src_ptr]], #32    \n"  // abcdefgh ...
      "ldp         q21, q1, [%[src_ptr1]], #32   \n"  // ijklmnop ...
      "subs        %w[width], %w[width], #12     \n"

      // Permute into groups of six values (three pairs) to be summed.
      "tbl         v22.16b, {v20.16b}, v28.16b   \n"  // abdegh ...
      "tbl         v2.16b, {v0.16b}, v28.16b     \n"
      "tbl         v23.16b, {v21.16b}, v28.16b   \n"  // ijlmop ...
      "tbl         v3.16b, {v1.16b}, v28.16b     \n"
      "tbl         v24.16b, {v20.16b, v21.16b}, v29.16b \n"  // ckfn00 ...
      "tbl         v4.16b, {v0.16b, v1.16b}, v29.16b \n"

      "uaddlp      v22.8h, v22.16b               \n"  // a+b d+e g+h ...
      "uaddlp      v2.8h, v2.16b                 \n"
      "uaddlp      v23.8h, v23.16b               \n"  // i+j l+m o+p ...
      "uaddlp      v3.8h, v3.16b                 \n"
      "uaddlp      v24.8h, v24.16b               \n"  // c+k f+n   0 ...
      "uaddlp      v4.8h, v4.16b                 \n"
      "add         v20.8h, v22.8h, v23.8h        \n"
      "add         v0.8h, v2.8h, v3.8h           \n"
      "add         v21.8h, v20.8h, v24.8h        \n"  // a+b+i+j+c+k ...
      "add         v1.8h, v0.8h, v4.8h           \n"

      "sqrdmulh    v21.8h, v21.8h, v30.8h        \n"  // v /= {6,6,4}
      "sqrdmulh    v22.8h, v1.8h, v30.8h         \n"
      "tbl         v21.16b, {v21.16b, v22.16b}, v31.16b \n"  // Narrow.
      "st1         {v21.d}[0], [%[dst_ptr]], #8  \n"
      "st1         {v21.s}[2], [%[dst_ptr]], #4  \n"
      "b.gt        1b                            \n"
      : [src_ptr] "+r"(src_ptr),                         // %[src_ptr]
        [dst_ptr] "+r"(dst_ptr),                         // %[dst_ptr]
        [src_ptr1] "+r"(src_ptr1),                       // %[src_ptr1]
        [width] "+r"(dst_width)                          // %[width]
      : [div664] "r"(&kMult38_Div664),                   // %[div664]
        [tblArray1] "r"(kScaleRowDown38_2_BoxIndices1),  // %[tblArray1]
        [tblArray2] "r"(kScaleRowDown38_2_BoxIndices2),  // %[tblArray2]
        [tblArray3] "r"(kScaleRowDown38_NarrowIndices)   // %[tblArray3]
      : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v20", "v21", "v22",
        "v23", "v24", "v28", "v29", "v30", "v31");
}

void ScaleRowUp2_Linear_NEON(const uint8_t* src_ptr,
                             uint8_t* dst_ptr,
                             int dst_width) {
  const uint8_t* src_temp = src_ptr + 1;
  asm volatile(
      "movi        v31.16b, #3                   \n"

      "1:          \n"
      "ldr         q0, [%0], #16                 \n"  // 0123456789abcdef
      "ldr         q1, [%1], #16                 \n"  // 123456789abcdefg
      "prfm        pldl1keep, [%0, 448]          \n"  // prefetch 7 lines ahead

      "ushll       v2.8h, v0.8b, #0              \n"  // 01234567 (16b)
      "ushll       v3.8h, v1.8b, #0              \n"  // 12345678 (16b)
      "ushll2      v4.8h, v0.16b, #0             \n"  // 89abcdef (16b)
      "ushll2      v5.8h, v1.16b, #0             \n"  // 9abcdefg (16b)

      "umlal       v2.8h, v1.8b, v31.8b          \n"  // 3*near+far (odd)
      "umlal       v3.8h, v0.8b, v31.8b          \n"  // 3*near+far (even)
      "umlal2      v4.8h, v1.16b, v31.16b        \n"  // 3*near+far (odd)
      "umlal2      v5.8h, v0.16b, v31.16b        \n"  // 3*near+far (even)

      "rshrn       v2.8b, v2.8h, #2              \n"  // 3/4*near+1/4*far (odd)
      "rshrn       v1.8b, v3.8h, #2              \n"  // 3/4*near+1/4*far (even)
      "rshrn2      v2.16b, v4.8h, #2             \n"  // 3/4*near+1/4*far (odd)
      "rshrn2      v1.16b, v5.8h, #2             \n"  // 3/4*near+1/4*far (even)

      "st2         {v1.16b, v2.16b}, [%2], #32   \n"
      "subs        %w3, %w3, #32                 \n"
      "b.gt        1b                            \n"
      : "+r"(src_ptr),   // %0
        "+r"(src_temp),  // %1
        "+r"(dst_ptr),   // %2
        "+r"(dst_width)  // %3
      :
      : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5",
        "v31"  // Clobber List
  );
}

void ScaleRowUp2_Bilinear_NEON(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               ptrdiff_t dst_stride,
                               int dst_width) {
  const uint8_t* src_ptr1 = src_ptr + src_stride;
  uint8_t* dst_ptr1 = dst_ptr + dst_stride;
  const uint8_t* src_temp = src_ptr + 1;
  const uint8_t* src_temp1 = src_ptr1 + 1;

  asm volatile(
      "movi        v31.8b, #3                    \n"
      "movi        v30.8h, #3                    \n"

      "1:          \n"
      "ldr         d0, [%0], #8                  \n"  // 01234567
      "ldr         d1, [%2], #8                  \n"  // 12345678
      "prfm        pldl1keep, [%0, 448]          \n"  // prefetch 7 lines ahead

      "ushll       v2.8h, v0.8b, #0              \n"  // 01234567 (16b)
      "ushll       v3.8h, v1.8b, #0              \n"  // 12345678 (16b)
      "umlal       v2.8h, v1.8b, v31.8b          \n"  // 3*near+far (1, odd)
      "umlal       v3.8h, v0.8b, v31.8b          \n"  // 3*near+far (1, even)

      "ldr         d0, [%1], #8                  \n"
      "ldr         d1, [%3], #8                  \n"
      "prfm        pldl1keep, [%1, 448]          \n"  // prefetch 7 lines ahead

      "ushll       v4.8h, v0.8b, #0              \n"  // 01234567 (16b)
      "ushll       v5.8h, v1.8b, #0              \n"  // 12345678 (16b)
      "umlal       v4.8h, v1.8b, v31.8b          \n"  // 3*near+far (2, odd)
      "umlal       v5.8h, v0.8b, v31.8b          \n"  // 3*near+far (2, even)

      "mov         v0.16b, v4.16b                \n"
      "mov         v1.16b, v5.16b                \n"
      "mla         v4.8h, v2.8h, v30.8h          \n"  // 9 3 3 1 (1, odd)
      "mla         v5.8h, v3.8h, v30.8h          \n"  // 9 3 3 1 (1, even)
      "mla         v2.8h, v0.8h, v30.8h          \n"  // 9 3 3 1 (2, odd)
      "mla         v3.8h, v1.8h, v30.8h          \n"  // 9 3 3 1 (2, even)

      "rshrn       v2.8b, v2.8h, #4              \n"  // 2, odd
      "rshrn       v1.8b, v3.8h, #4              \n"  // 2, even
      "rshrn       v4.8b, v4.8h, #4              \n"  // 1, odd
      "rshrn       v3.8b, v5.8h, #4              \n"  // 1, even

      "st2         {v1.8b, v2.8b}, [%5], #16     \n"  // store 1
      "st2         {v3.8b, v4.8b}, [%4], #16     \n"  // store 2
      "subs        %w6, %w6, #16                 \n"  // 8 sample -> 16 sample
      "b.gt        1b                            \n"
      : "+r"(src_ptr),    // %0
        "+r"(src_ptr1),   // %1
        "+r"(src_temp),   // %2
        "+r"(src_temp1),  // %3
        "+r"(dst_ptr),    // %4
        "+r"(dst_ptr1),   // %5
        "+r"(dst_width)   // %6
      :
      : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v30",
        "v31"  // Clobber List
  );
}

void ScaleRowUp2_Linear_12_NEON(const uint16_t* src_ptr,
                                uint16_t* dst_ptr,
                                int dst_width) {
  const uint16_t* src_temp = src_ptr + 1;
  asm volatile(
      "movi        v31.8h, #3                    \n"

      "1:          \n"
      "ld1         {v0.8h}, [%0], #16            \n"  // 01234567 (16b)
      "ld1         {v1.8h}, [%1], #16            \n"  // 12345678 (16b)
      "prfm        pldl1keep, [%0, 448]          \n"  // prefetch 7 lines ahead

      "mov         v2.16b, v0.16b                \n"
      "mla         v0.8h, v1.8h, v31.8h          \n"  // 3*near+far (odd)
      "mla         v1.8h, v2.8h, v31.8h          \n"  // 3*near+far (even)

      "urshr       v2.8h, v0.8h, #2              \n"  // 3/4*near+1/4*far (odd)
      "urshr       v1.8h, v1.8h, #2              \n"  // 3/4*near+1/4*far (even)

      "st2         {v1.8h, v2.8h}, [%2], #32     \n"  // store
      "subs        %w3, %w3, #16                 \n"  // 8 sample -> 16 sample
      "b.gt        1b                            \n"
      : "+r"(src_ptr),   // %0
        "+r"(src_temp),  // %1
        "+r"(dst_ptr),   // %2
        "+r"(dst_width)  // %3
      :
      : "memory", "cc", "v0", "v1", "v2", "v31"  // Clobber List
  );
}

void ScaleRowUp2_Bilinear_12_NEON(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  ptrdiff_t dst_stride,
                                  int dst_width) {
  const uint16_t* src_ptr1 = src_ptr + src_stride;
  uint16_t* dst_ptr1 = dst_ptr + dst_stride;
  const uint16_t* src_temp = src_ptr + 1;
  const uint16_t* src_temp1 = src_ptr1 + 1;

  asm volatile(
      "movi        v31.8h, #3                    \n"

      "1:          \n"
      "ld1         {v2.8h}, [%0], #16            \n"  // 01234567 (16b)
      "ld1         {v3.8h}, [%2], #16            \n"  // 12345678 (16b)
      "prfm        pldl1keep, [%0, 448]          \n"  // prefetch 7 lines ahead

      "mov         v0.16b, v2.16b                \n"
      "mla         v2.8h, v3.8h, v31.8h          \n"  // 3*near+far (odd)
      "mla         v3.8h, v0.8h, v31.8h          \n"  // 3*near+far (even)

      "ld1         {v4.8h}, [%1], #16            \n"  // 01234567 (16b)
      "ld1         {v5.8h}, [%3], #16            \n"  // 12345678 (16b)
      "prfm        pldl1keep, [%1, 448]          \n"  // prefetch 7 lines ahead

      "mov         v0.16b, v4.16b                \n"
      "mla         v4.8h, v5.8h, v31.8h          \n"  // 3*near+far (odd)
      "mla         v5.8h, v0.8h, v31.8h          \n"  // 3*near+far (even)

      "mov         v0.16b, v4.16b                \n"
      "mov         v1.16b, v5.16b                \n"
      "mla         v4.8h, v2.8h, v31.8h          \n"  // 9 3 3 1 (1, odd)
      "mla         v5.8h, v3.8h, v31.8h          \n"  // 9 3 3 1 (1, even)
      "mla         v2.8h, v0.8h, v31.8h          \n"  // 9 3 3 1 (2, odd)
      "mla         v3.8h, v1.8h, v31.8h          \n"  // 9 3 3 1 (2, even)

      "urshr       v2.8h, v2.8h, #4              \n"  // 2, odd
      "urshr       v1.8h, v3.8h, #4              \n"  // 2, even
      "urshr       v4.8h, v4.8h, #4              \n"  // 1, odd
      "urshr       v3.8h, v5.8h, #4              \n"  // 1, even

      "st2         {v3.8h, v4.8h}, [%4], #32     \n"  // store 1
      "st2         {v1.8h, v2.8h}, [%5], #32     \n"  // store 2

      "subs        %w6, %w6, #16                 \n"  // 8 sample -> 16 sample
      "b.gt        1b                            \n"
      : "+r"(src_ptr),    // %0
        "+r"(src_ptr1),   // %1
        "+r"(src_temp),   // %2
        "+r"(src_temp1),  // %3
        "+r"(dst_ptr),    // %4
        "+r"(dst_ptr1),   // %5
        "+r"(dst_width)   // %6
      :
      : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5",
        "v31"  // Clobber List
  );
}

void ScaleRowUp2_Linear_16_NEON(const uint16_t* src_ptr,
                                uint16_t* dst_ptr,
                                int dst_width) {
  const uint16_t* src_temp = src_ptr + 1;
  asm volatile(
      "movi        v31.8h, #3                    \n"

      "1:          \n"
      "ld1         {v0.8h}, [%0], #16            \n"  // 01234567 (16b)
      "ld1         {v1.8h}, [%1], #16            \n"  // 12345678 (16b)
      "prfm        pldl1keep, [%0, 448]          \n"  // prefetch 7 lines ahead

      "ushll       v2.4s, v0.4h, #0              \n"  // 0123 (32b)
      "ushll2      v3.4s, v0.8h, #0              \n"  // 4567 (32b)
      "ushll       v4.4s, v1.4h, #0              \n"  // 1234 (32b)
      "ushll2      v5.4s, v1.8h, #0              \n"  // 5678 (32b)

      "umlal       v2.4s, v1.4h, v31.4h          \n"  // 3*near+far (1, odd)
      "umlal2      v3.4s, v1.8h, v31.8h          \n"  // 3*near+far (2, odd)
      "umlal       v4.4s, v0.4h, v31.4h          \n"  // 3*near+far (1, even)
      "umlal2      v5.4s, v0.8h, v31.8h          \n"  // 3*near+far (2, even)

      "rshrn       v0.4h, v4.4s, #2              \n"  // 3/4*near+1/4*far
      "rshrn2      v0.8h, v5.4s, #2              \n"  // 3/4*near+1/4*far (even)
      "rshrn       v1.4h, v2.4s, #2              \n"  // 3/4*near+1/4*far
      "rshrn2      v1.8h, v3.4s, #2              \n"  // 3/4*near+1/4*far (odd)

      "st2         {v0.8h, v1.8h}, [%2], #32     \n"  // store
      "subs        %w3, %w3, #16                 \n"  // 8 sample -> 16 sample
      "b.gt        1b                            \n"
      : "+r"(src_ptr),   // %0
        "+r"(src_temp),  // %1
        "+r"(dst_ptr),   // %2
        "+r"(dst_width)  // %3
      :
      : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v31"  // Clobber List
  );
}

void ScaleRowUp2_Bilinear_16_NEON(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  ptrdiff_t dst_stride,
                                  int dst_width) {
  const uint16_t* src_ptr1 = src_ptr + src_stride;
  uint16_t* dst_ptr1 = dst_ptr + dst_stride;
  const uint16_t* src_temp = src_ptr + 1;
  const uint16_t* src_temp1 = src_ptr1 + 1;

  asm volatile(
      "movi        v31.4h, #3                    \n"
      "movi        v30.4s, #3                    \n"

      "1:          \n"
      "ldr         d0, [%0], #8                  \n"  // 0123 (16b)
      "ldr         d1, [%2], #8                  \n"  // 1234 (16b)
      "prfm        pldl1keep, [%0, 448]          \n"  // prefetch 7 lines ahead
      "ushll       v2.4s, v0.4h, #0              \n"  // 0123 (32b)
      "ushll       v3.4s, v1.4h, #0              \n"  // 1234 (32b)
      "umlal       v2.4s, v1.4h, v31.4h          \n"  // 3*near+far (1, odd)
      "umlal       v3.4s, v0.4h, v31.4h          \n"  // 3*near+far (1, even)

      "ldr         d0, [%1], #8                  \n"  // 0123 (16b)
      "ldr         d1, [%3], #8                  \n"  // 1234 (16b)
      "prfm        pldl1keep, [%1, 448]          \n"  // prefetch 7 lines ahead
      "ushll       v4.4s, v0.4h, #0              \n"  // 0123 (32b)
      "ushll       v5.4s, v1.4h, #0              \n"  // 1234 (32b)
      "umlal       v4.4s, v1.4h, v31.4h          \n"  // 3*near+far (2, odd)
      "umlal       v5.4s, v0.4h, v31.4h          \n"  // 3*near+far (2, even)

      "mov         v0.16b, v4.16b                \n"
      "mov         v1.16b, v5.16b                \n"
      "mla         v4.4s, v2.4s, v30.4s          \n"  // 9 3 3 1 (1, odd)
      "mla         v5.4s, v3.4s, v30.4s          \n"  // 9 3 3 1 (1, even)
      "mla         v2.4s, v0.4s, v30.4s          \n"  // 9 3 3 1 (2, odd)
      "mla         v3.4s, v1.4s, v30.4s          \n"  // 9 3 3 1 (2, even)

      "rshrn       v1.4h, v4.4s, #4              \n"  // 3/4*near+1/4*far
      "rshrn       v0.4h, v5.4s, #4              \n"  // 3/4*near+1/4*far
      "rshrn       v5.4h, v2.4s, #4              \n"  // 3/4*near+1/4*far
      "rshrn       v4.4h, v3.4s, #4              \n"  // 3/4*near+1/4*far

      "st2         {v0.4h, v1.4h}, [%4], #16     \n"  // store 1
      "st2         {v4.4h, v5.4h}, [%5], #16     \n"  // store 2

      "subs        %w6, %w6, #8                  \n"  // 4 sample -> 8 sample
      "b.gt        1b                            \n"
      : "+r"(src_ptr),    // %0
        "+r"(src_ptr1),   // %1
        "+r"(src_temp),   // %2
        "+r"(src_temp1),  // %3
        "+r"(dst_ptr),    // %4
        "+r"(dst_ptr1),   // %5
        "+r"(dst_width)   // %6
      :
      : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v30",
        "v31"  // Clobber List
  );
}

void ScaleUVRowUp2_Linear_NEON(const uint8_t* src_ptr,
                               uint8_t* dst_ptr,
                               int dst_width) {
  const uint8_t* src_temp = src_ptr + 2;
  asm volatile(
      "movi        v31.8b, #3                    \n"

      "1:          \n"
      "ldr         d0, [%0], #8                  \n"  // 00112233 (1u1v)
      "ldr         d1, [%1], #8                  \n"  // 11223344 (1u1v)
      "prfm        pldl1keep, [%0, 448]          \n"  // prefetch 7 lines ahead

      "ushll       v2.8h, v0.8b, #0              \n"  // 00112233 (1u1v, 16b)
      "ushll       v3.8h, v1.8b, #0              \n"  // 11223344 (1u1v, 16b)

      "umlal       v2.8h, v1.8b, v31.8b          \n"  // 3*near+far (odd)
      "umlal       v3.8h, v0.8b, v31.8b          \n"  // 3*near+far (even)

      "rshrn       v2.8b, v2.8h, #2              \n"  // 3/4*near+1/4*far (odd)
      "rshrn       v1.8b, v3.8h, #2              \n"  // 3/4*near+1/4*far (even)

      "st2         {v1.4h, v2.4h}, [%2], #16     \n"  // store
      "subs        %w3, %w3, #8                  \n"  // 4 uv -> 8 uv
      "b.gt        1b                            \n"
      : "+r"(src_ptr),   // %0
        "+r"(src_temp),  // %1
        "+r"(dst_ptr),   // %2
        "+r"(dst_width)  // %3
      :
      : "memory", "cc", "v0", "v1", "v2", "v3", "v31"  // Clobber List
  );
}

void ScaleUVRowUp2_Bilinear_NEON(const uint8_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint8_t* dst_ptr,
                                 ptrdiff_t dst_stride,
                                 int dst_width) {
  const uint8_t* src_ptr1 = src_ptr + src_stride;
  uint8_t* dst_ptr1 = dst_ptr + dst_stride;
  const uint8_t* src_temp = src_ptr + 2;
  const uint8_t* src_temp1 = src_ptr1 + 2;

  asm volatile(
      "movi        v31.8b, #3                    \n"
      "movi        v30.8h, #3                    \n"

      "1:          \n"
      "ldr         d0, [%0], #8                  \n"
      "ldr         d1, [%2], #8                  \n"
      "prfm        pldl1keep, [%0, 448]          \n"  // prefetch 7 lines ahead

      "ushll       v2.8h, v0.8b, #0              \n"
      "ushll       v3.8h, v1.8b, #0              \n"
      "umlal       v2.8h, v1.8b, v31.8b          \n"  // 3*near+far (1, odd)
      "umlal       v3.8h, v0.8b, v31.8b          \n"  // 3*near+far (1, even)

      "ldr         d0, [%1], #8                  \n"
      "ldr         d1, [%3], #8                  \n"
      "prfm        pldl1keep, [%1, 448]          \n"  // prefetch 7 lines ahead

      "ushll       v4.8h, v0.8b, #0              \n"
      "ushll       v5.8h, v1.8b, #0              \n"
      "umlal       v4.8h, v1.8b, v31.8b          \n"  // 3*near+far (2, odd)
      "umlal       v5.8h, v0.8b, v31.8b          \n"  // 3*near+far (2, even)

      "mov         v0.16b, v4.16b                \n"
      "mov         v1.16b, v5.16b                \n"
      "mla         v4.8h, v2.8h, v30.8h          \n"  // 9 3 3 1 (1, odd)
      "mla         v5.8h, v3.8h, v30.8h          \n"  // 9 3 3 1 (1, even)
      "mla         v2.8h, v0.8h, v30.8h          \n"  // 9 3 3 1 (2, odd)
      "mla         v3.8h, v1.8h, v30.8h          \n"  // 9 3 3 1 (2, even)

      "rshrn       v2.8b, v2.8h, #4              \n"  // 2, odd
      "rshrn       v1.8b, v3.8h, #4              \n"  // 2, even
      "rshrn       v4.8b, v4.8h, #4              \n"  // 1, odd
      "rshrn       v3.8b, v5.8h, #4              \n"  // 1, even

      "st2         {v1.4h, v2.4h}, [%5], #16     \n"  // store 2
      "st2         {v3.4h, v4.4h}, [%4], #16     \n"  // store 1
      "subs        %w6, %w6, #8                  \n"  // 4 uv -> 8 uv
      "b.gt        1b                            \n"
      : "+r"(src_ptr),    // %0
        "+r"(src_ptr1),   // %1
        "+r"(src_temp),   // %2
        "+r"(src_temp1),  // %3
        "+r"(dst_ptr),    // %4
        "+r"(dst_ptr1),   // %5
        "+r"(dst_width)   // %6
      :
      : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v30",
        "v31"  // Clobber List
  );
}

void ScaleUVRowUp2_Linear_16_NEON(const uint16_t* src_ptr,
                                  uint16_t* dst_ptr,
                                  int dst_width) {
  const uint16_t* src_temp = src_ptr + 2;
  asm volatile(
      "movi        v31.8h, #3                    \n"

      "1:          \n"
      "ld1         {v0.8h}, [%0], #16            \n"  // 01234567 (16b)
      "ld1         {v1.8h}, [%1], #16            \n"  // 12345678 (16b)
      "prfm        pldl1keep, [%0, 448]          \n"  // prefetch 7 lines ahead

      "ushll       v2.4s, v0.4h, #0              \n"  // 0011 (1u1v, 32b)
      "ushll       v3.4s, v1.4h, #0              \n"  // 1122 (1u1v, 32b)
      "ushll2      v4.4s, v0.8h, #0              \n"  // 2233 (1u1v, 32b)
      "ushll2      v5.4s, v1.8h, #0              \n"  // 3344 (1u1v, 32b)

      "umlal       v2.4s, v1.4h, v31.4h          \n"  // 3*near+far (odd)
      "umlal       v3.4s, v0.4h, v31.4h          \n"  // 3*near+far (even)
      "umlal2      v4.4s, v1.8h, v31.8h          \n"  // 3*near+far (odd)
      "umlal2      v5.4s, v0.8h, v31.8h          \n"  // 3*near+far (even)

      "rshrn       v2.4h, v2.4s, #2              \n"  // 3/4*near+1/4*far (odd)
      "rshrn       v1.4h, v3.4s, #2              \n"  // 3/4*near+1/4*far (even)
      "rshrn       v4.4h, v4.4s, #2              \n"  // 3/4*near+1/4*far (odd)
      "rshrn       v3.4h, v5.4s, #2              \n"  // 3/4*near+1/4*far (even)

      "st2         {v1.2s, v2.2s}, [%2], #16     \n"  // store
      "st2         {v3.2s, v4.2s}, [%2], #16     \n"  // store
      "subs        %w3, %w3, #8                  \n"  // 4 uv -> 8 uv
      "b.gt        1b                            \n"
      : "+r"(src_ptr),   // %0
        "+r"(src_temp),  // %1
        "+r"(dst_ptr),   // %2
        "+r"(dst_width)  // %3
      :
      : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5",
        "v31"  // Clobber List
  );
}

void ScaleUVRowUp2_Bilinear_16_NEON(const uint16_t* src_ptr,
                                    ptrdiff_t src_stride,
                                    uint16_t* dst_ptr,
                                    ptrdiff_t dst_stride,
                                    int dst_width) {
  const uint16_t* src_ptr1 = src_ptr + src_stride;
  uint16_t* dst_ptr1 = dst_ptr + dst_stride;
  const uint16_t* src_temp = src_ptr + 2;
  const uint16_t* src_temp1 = src_ptr1 + 2;

  asm volatile(
      "movi        v31.4h, #3                    \n"
      "movi        v30.4s, #3                    \n"

      "1:          \n"
      "ldr         d0, [%0], #8                  \n"
      "ldr         d1, [%2], #8                  \n"
      "prfm        pldl1keep, [%0, 448]          \n"  // prefetch 7 lines ahead
      "ushll       v2.4s, v0.4h, #0              \n"  // 0011 (1u1v, 32b)
      "ushll       v3.4s, v1.4h, #0              \n"  // 1122 (1u1v, 32b)
      "umlal       v2.4s, v1.4h, v31.4h          \n"  // 3*near+far (1, odd)
      "umlal       v3.4s, v0.4h, v31.4h          \n"  // 3*near+far (1, even)

      "ldr         d0, [%1], #8                  \n"
      "ldr         d1, [%3], #8                  \n"
      "prfm        pldl1keep, [%1, 448]          \n"  // prefetch 7 lines ahead
      "ushll       v4.4s, v0.4h, #0              \n"  // 0011 (1u1v, 32b)
      "ushll       v5.4s, v1.4h, #0              \n"  // 1122 (1u1v, 32b)
      "umlal       v4.4s, v1.4h, v31.4h          \n"  // 3*near+far (2, odd)
      "umlal       v5.4s, v0.4h, v31.4h          \n"  // 3*near+far (2, even)

      "mov         v0.16b, v4.16b                \n"
      "mov         v1.16b, v5.16b                \n"
      "mla         v4.4s, v2.4s, v30.4s          \n"  // 9 3 3 1 (1, odd)
      "mla         v5.4s, v3.4s, v30.4s          \n"  // 9 3 3 1 (1, even)
      "mla         v2.4s, v0.4s, v30.4s          \n"  // 9 3 3 1 (2, odd)
      "mla         v3.4s, v1.4s, v30.4s          \n"  // 9 3 3 1 (2, even)

      "rshrn       v1.4h, v2.4s, #4              \n"  // 2, odd
      "rshrn       v0.4h, v3.4s, #4              \n"  // 2, even
      "rshrn       v3.4h, v4.4s, #4              \n"  // 1, odd
      "rshrn       v2.4h, v5.4s, #4              \n"  // 1, even

      "st2         {v0.2s, v1.2s}, [%5], #16     \n"  // store 2
      "st2         {v2.2s, v3.2s}, [%4], #16     \n"  // store 1
      "subs        %w6, %w6, #4                  \n"  // 2 uv -> 4 uv
      "b.gt        1b                            \n"
      : "+r"(src_ptr),    // %0
        "+r"(src_ptr1),   // %1
        "+r"(src_temp),   // %2
        "+r"(src_temp1),  // %3
        "+r"(dst_ptr),    // %4
        "+r"(dst_ptr1),   // %5
        "+r"(dst_width)   // %6
      :
      : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v30",
        "v31"  // Clobber List
  );
}

// Add a row of bytes to a row of shorts.  Used for box filter.
// Reads 16 bytes and accumulates to 16 shorts at a time.
void ScaleAddRow_NEON(const uint8_t* src_ptr,
                      uint16_t* dst_ptr,
                      int src_width) {
  asm volatile(
      "1:          \n"
      "ld1         {v1.8h, v2.8h}, [%1]          \n"  // load accumulator
      "ld1         {v0.16b}, [%0], #16           \n"  // load 16 bytes
      "uaddw2      v2.8h, v2.8h, v0.16b          \n"  // add
      "prfm        pldl1keep, [%0, 448]          \n"  // prefetch 7 lines ahead
      "uaddw       v1.8h, v1.8h, v0.8b           \n"
      "st1         {v1.8h, v2.8h}, [%1], #32     \n"  // store accumulator
      "subs        %w2, %w2, #16                 \n"  // 16 processed per loop
      "b.gt        1b                            \n"
      : "+r"(src_ptr),   // %0
        "+r"(dst_ptr),   // %1
        "+r"(src_width)  // %2
      :
      : "memory", "cc", "v0", "v1", "v2"  // Clobber List
  );
}

// Add a row of uint16_t to a row of uint32_t.  Used for 16-bit box filter.
// Processes 16 pixels per iteration (32B src -> 64B dst) with an 8-pixel tail.
void ScaleAddRow_16_NEON(const uint16_t* src_ptr,
                         uint32_t* dst_ptr,
                         int src_width) {
  asm volatile(
      "subs        %w2, %w2, #16                 \n"
      "b.lt        2f                            \n"

      // 16 pixel loop (single post-index per pointer to avoid AGU stalls).
      "1:          \n"
      "ldp         q0, q1, [%0], #32             \n"  // load 16 shorts
      "ldp         q4, q5, [%1, #32]             \n"  // load acc[8..15]
      "ldp         q2, q3, [%1]                  \n"  // load acc[0..7]
      "uaddw2      v5.4s, v5.4s, v1.8h           \n"
      "uaddw       v4.4s, v4.4s, v1.4h           \n"
      "uaddw2      v3.4s, v3.4s, v0.8h           \n"
      "uaddw       v2.4s, v2.4s, v0.4h           \n"
      "stp         q4, q5, [%1, #32]             \n"
      "stp         q2, q3, [%1], #64             \n"
      "subs        %w2, %w2, #16                 \n"
      "b.ge        1b                            \n"

      "2:          \n"
      "adds        %w2, %w2, #16                 \n"
      "b.eq        3f                            \n"
      "ldr         q0, [%0], #16                 \n"  // load 8 shorts
      "ldp         q2, q3, [%1]                  \n"  // load acc[0..7]
      "uaddw       v2.4s, v2.4s, v0.4h           \n"
      "uaddw2      v3.4s, v3.4s, v0.8h           \n"
      "stp         q2, q3, [%1], #32             \n"

      "3:          \n"
      : "+r"(src_ptr),   // %0
        "+r"(dst_ptr),   // %1
        "+r"(src_width)  // %2
      :
      : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5"  // Clobber List
  );
}

#define SCALE_FILTER_COLS_STEP_ADDR                         \
  "sbfx       %[tmp_offset], %x[x], #16, #16            \n" \
  "add        %[tmp_ptr], %[src_ptr], %[tmp_offset]     \n" \
  "add        %w[x], %w[x], %w[dx]                      \n"

// The Neon version matches ScaleFilterCols_C:
// xf = (x >> 9) & 0x7f
// a + (((xf * (b - a)) + 0x40) >> 7)

void ScaleFilterCols_NEON(uint8_t* dst_ptr,
                          const uint8_t* src_ptr,
                          int dst_width,
                          int x,
                          int dx) {
  if (dst_width >= 16 && dx > 0 && dx <= 0x20000 && x >= 0) {
    int64_t x_last = (int64_t)x + (int64_t)(dst_width - 1) * (int64_t)dx;
    if (x_last < 0x7f000000LL) {
      int max_valid_end = (int)(x_last >> 16) + 2;
      int64_t limit = ((int64_t)(max_valid_end - 31) << 16) - 1;
      if ((int64_t)x <= limit) {
        int64_t max_iters = (limit - (int64_t)x) / (16LL * dx) + 1;
        int fast_iters = dst_width >> 4;
        if (max_iters < fast_iters) {
          fast_iters = (int)max_iters;
        }
        if (fast_iters > 0) {
          static const int32_t kStep0_3[4] = {0, 1, 2, 3};
          int iters = fast_iters;
          int dx16 = dx << 4;
          int64_t tmp_offset;
          const uint8_t* tmp_ptr;
          asm volatile(
              "dup         v24.4s, %w[x]                 \n"
              "dup         v28.4s, %w[dx]                \n"
              "ld1         {v0.4s}, [%[kStep]]           \n"
              "shl         v1.4s, v28.4s, #2             \n"  // 4 * dx
              "mul         v0.4s, v0.4s, v28.4s          \n"
              "add         v24.4s, v24.4s, v0.4s         \n"  // x + [0..3]*dx
              "add         v25.4s, v24.4s, v1.4s         \n"  // x + [4..7]*dx
              "add         v26.4s, v25.4s, v1.4s         \n"  // x + [8..11]*dx
              "add         v27.4s, v26.4s, v1.4s         \n"  // x + [12..15]*dx
              "shl         v28.4s, v28.4s, #4            \n"  // 16 * dx
              "movi        v29.16b, #1                   \n"

              "1:          \n"
              "asr         %w[tmp_offset], %w[x], #16    \n"
              "add         %[tmp_ptr], %[src_ptr], %w[tmp_offset], sxtw \n"
              "add         %w[x], %w[x], %w[dx16]        \n"
              "ldp         q0, q1, [%[tmp_ptr]]          \n"
              "uzp2        v2.8h, v24.8h, v25.8h         \n"  // xi[0..7]
              "uzp2        v3.8h, v26.8h, v27.8h         \n"  // xi[8..15]
              "uzp1        v6.8h, v24.8h, v25.8h         \n"  // xf[0..7]
              "uzp1        v7.8h, v26.8h, v27.8h         \n"  // xf[8..15]
              "add         v24.4s, v24.4s, v28.4s        \n"
              "add         v25.4s, v25.4s, v28.4s        \n"
              "add         v26.4s, v26.4s, v28.4s        \n"
              "add         v27.4s, v27.4s, v28.4s        \n"
              "dup         v4.8h, v2.h[0]                \n"     // base
              "sub         v2.8h, v2.8h, v4.8h           \n"     // rel_a[0..7]
              "sub         v3.8h, v3.8h, v4.8h           \n"     // rel_a[8..15]
              "uzp1        v2.16b, v2.16b, v3.16b        \n"     // rel_a[0..15]
              "add         v3.16b, v2.16b, v29.16b       \n"     // rel_b[0..15]
              "tbl         v4.16b, {v0.16b, v1.16b}, v2.16b \n"  // a[0..15]
              "tbl         v5.16b, {v0.16b, v1.16b}, v3.16b \n"  // b[0..15]
              "ushr        v6.8h, v6.8h, #9              \n"     // frac[0..7]
              "ushr        v7.8h, v7.8h, #9              \n"     // frac[8..15]
              "usubl       v16.8h, v5.8b, v4.8b          \n"     // b - a (lo)
              "usubl2      v17.8h, v5.16b, v4.16b        \n"     // b - a (hi)
              "mul         v16.8h, v16.8h, v6.8h         \n"
              "mul         v17.8h, v17.8h, v7.8h         \n"
              "srshr       v16.8h, v16.8h, #7            \n"
              "srshr       v17.8h, v17.8h, #7            \n"
              "uaddw       v16.8h, v16.8h, v4.8b         \n"
              "uaddw2      v17.8h, v17.8h, v4.16b        \n"
              "xtn         v4.8b, v16.8h                 \n"
              "xtn2        v4.16b, v17.8h                \n"
              "str         q4, [%[dst_ptr]], #16         \n"
              "subs        %w[iters], %w[iters], #1      \n"
              "b.gt        1b                            \n"
              : [dst_ptr] "+r"(dst_ptr), [iters] "+r"(iters), [x] "+r"(x),
                [tmp_offset] "=&r"(tmp_offset), [tmp_ptr] "=&r"(tmp_ptr)
              : [src_ptr] "r"(src_ptr), [dx] "r"(dx), [dx16] "r"(dx16),
                [kStep] "r"(kStep0_3)
              : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7",
                "v16", "v17", "v24", "v25", "v26", "v27", "v28", "v29");
          dst_width -= fast_iters * 16;
        }
      }
    }
  }
  if (dst_width >= 8) {
    int dx_offset[4] = {0, 1, 2, 3};
    int64_t tmp_offset;
    uint8_t* tmp_ptr;
    asm volatile(
        "dup         v0.4s, %w[x]                  \n"
        "dup         v1.4s, %w[dx]                 \n"
        "ld1         {v2.4s}, [%[dx_offset]]       \n"  // 0 1 2 3
        "shl         v3.4s, v1.4s, #2              \n"  // 4 * dx
        "shl         v22.4s, v1.4s, #3             \n"  // 8 * dx

        "mul         v1.4s, v1.4s, v2.4s           \n"
        // x         , x + 1 * dx, x + 2 * dx, x + 3 * dx
        "add         v1.4s, v1.4s, v0.4s           \n"
        // x + 4 * dx, x + 5 * dx, x + 6 * dx, x + 7 * dx
        "add         v2.4s, v1.4s, v3.4s           \n"

        "movi        v0.8h, #0                     \n"
        "uzp1        v20.8h, v1.8h, v2.8h          \n"  // u0..u7 (uint16_t)
        "dup         v22.8h, v22.h[0]              \n"  // 8 * dx (uint16_t)
        "subs        %w[width], %w[width], #8      \n"

        "1:          \n" SCALE_FILTER_COLS_STEP_ADDR
        "ldr         h6, [%[tmp_ptr]]              \n" SCALE_FILTER_COLS_STEP_ADDR
        "ld1         {v6.h}[1], [%[tmp_ptr]]       \n" SCALE_FILTER_COLS_STEP_ADDR
        "ld1         {v6.h}[2], [%[tmp_ptr]]       \n" SCALE_FILTER_COLS_STEP_ADDR
        "ld1         {v6.h}[3], [%[tmp_ptr]]       \n" SCALE_FILTER_COLS_STEP_ADDR
        "ld1         {v6.h}[4], [%[tmp_ptr]]       \n" SCALE_FILTER_COLS_STEP_ADDR
        "ld1         {v6.h}[5], [%[tmp_ptr]]       \n" SCALE_FILTER_COLS_STEP_ADDR
        "ld1         {v6.h}[6], [%[tmp_ptr]]       \n" SCALE_FILTER_COLS_STEP_ADDR
        "ld1         {v6.h}[7], [%[tmp_ptr]]       \n"

        "ushr        v21.8h, v20.8h, #9            \n"  // xf = (x >> 9) & 0x7f
        "trn1        v4.16b, v6.16b, v0.16b        \n"  // a
        "trn2        v5.16b, v6.16b, v0.16b        \n"  // b
        "sub         v5.8h, v5.8h, v4.8h           \n"  // b - a
        "mul         v5.8h, v5.8h, v21.8h          \n"  // (b - a) * xf
        "srshr       v5.8h, v5.8h, #7              \n"  // ((b - a) * xf + 64) >> 7
        "add         v4.8h, v4.8h, v5.8h           \n"  // + a
        "xtn         v4.8b, v4.8h                  \n"
        "add         v20.8h, v20.8h, v22.8h        \n"

        "st1         {v4.8b}, [%[dst_ptr]], #8     \n"  // store pixels
        "subs        %w[width], %w[width], #8      \n"  // 8 processed per loop
        "b.ge        1b                            \n"
        "adds        %w[width], %w[width], #8      \n"
        : [src_ptr] "+r"(src_ptr),         // %[src_ptr]
          [dst_ptr] "+r"(dst_ptr),         // %[dst_ptr]
          [width] "+r"(dst_width),         // %[width]
          [x] "+r"(x),                     // %[x]
          [dx] "+r"(dx),                   // %[dx]
          [tmp_offset] "=&r"(tmp_offset),  // %[tmp_offset]
          [tmp_ptr] "=&r"(tmp_ptr)         // %[tmp_ptr]
        : [dx_offset] "r"(dx_offset)       // %[dx_offset]
        : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v20",
          "v21", "v22");
  }
  for (int j = 0; j < dst_width; ++j) {
    int xi = x >> 16;
    int xf = (x >> 9) & 0x7f;
    int a = src_ptr[xi];
    int b = src_ptr[xi + 1];
    *dst_ptr++ = (uint8_t)(a + (((xf * (b - a)) + 0x40) >> 7));
    x += dx;
  }
}

#undef SCALE_FILTER_COLS_STEP_ADDR

#define SCALE_FILTER_COLS_16_STEP_ADDR                          \
  "sbfx       %[tmp_offset], %x[x], #16, #16                \n" \
  "add        %[tmp_ptr], %[src_ptr], %[tmp_offset], lsl #1 \n" \
  "add        %w[x], %w[x], %w[dx]                          \n"

void ScaleFilterCols_16_NEON(uint16_t* dst_ptr,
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
  if (dst_width >= 8 && dx > 0 && dx <= 0x20000) {
    int max_valid_end = (int)(x_last >> 16) + 2;
    int64_t limit = ((int64_t)(max_valid_end - 15) << 16) - 1;
    if ((int64_t)x <= limit) {
      int64_t max_iters = (limit - (int64_t)x) / (8LL * dx) + 1;
      int fast_iters = dst_width >> 3;
      if (max_iters < fast_iters) {
        fast_iters = (int)max_iters;
      }
      if (fast_iters > 0) {
        static const int32_t kStep0_3[4] = {0, 1, 2, 3};
        static const uint8_t kIdxAB[32] = {0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0,
                                           1, 0, 1, 0, 1, 2, 3, 2, 3, 2, 3,
                                           2, 3, 2, 3, 2, 3, 2, 3, 2, 3};
        int iters = fast_iters;
        int dx8 = dx << 3;
        int64_t tmp_offset;
        const uint16_t* tmp_ptr;
        asm volatile(
            "dup         v24.4s, %w[x]                 \n"
            "dup         v28.4s, %w[dx]                \n"
            "ld1         {v0.4s}, [%[kStep]]           \n"
            "shl         v1.4s, v28.4s, #2             \n"  // 4 * dx
            "mul         v0.4s, v0.4s, v28.4s          \n"
            "add         v24.4s, v24.4s, v0.4s         \n"  // x + [0..3]*dx
            "add         v25.4s, v24.4s, v1.4s         \n"  // x + [4..7]*dx
            "shl         v28.4s, v28.4s, #3            \n"  // 8 * dx
            "uzp1        v6.8h, v24.8h, v25.8h         \n"  // xf[0..7]
            "dup         v27.8h, v28.h[0]              \n"  // 8 * dx (low 16)
            "ldp         q29, q30, [%[kIdxAB]]         \n"

            "1:                                        \n"
            "asr         %w[tmp_offset], %w[x], #16    \n"
            "add         %[tmp_ptr], %[src_ptr], %w[tmp_offset], sxtw #1 \n"
            "add         %w[x], %w[x], %w[dx8]         \n"
            "ldp         q0, q1, [%[tmp_ptr]]          \n"
            "uzp2        v2.8h, v24.8h, v25.8h         \n"  // xi[0..7]
            "dup         v4.8h, v24.h[1]               \n"  // base = xi[0]
            "add         v24.4s, v24.4s, v28.4s        \n"
            "add         v25.4s, v25.4s, v28.4s        \n"
            "sub         v2.8h, v2.8h, v4.8h           \n"     // rel[0..7]
            "shl         v2.8h, v2.8h, #1              \n"     // 2 * rel
            "trn1        v3.16b, v2.16b, v2.16b        \n"     // dup even bytes
            "add         v4.16b, v3.16b, v29.16b       \n"     // idx_a
            "add         v5.16b, v3.16b, v30.16b       \n"     // idx_b
            "tbl         v2.16b, {v0.16b, v1.16b}, v4.16b \n"  // a[0..7]
            "tbl         v3.16b, {v0.16b, v1.16b}, v5.16b \n"  // b[0..7]
            "shll        v18.4s, v2.4h, #16            \n"     // a << 16 (lo)
            "shll2       v19.4s, v2.8h, #16            \n"     // a << 16 (hi)
            "umlsl       v18.4s, v2.4h, v6.4h          \n"     // - a * f (lo)
            "umlsl2      v19.4s, v2.8h, v6.8h          \n"     // - a * f (hi)
            "umlal       v18.4s, v3.4h, v6.4h          \n"     // + b * f (lo)
            "umlal2      v19.4s, v3.8h, v6.8h          \n"     // + b * f (hi)
            "add         v6.8h, v6.8h, v27.8h          \n"     // xf += 8 * dx
            "rshrn       v0.4h, v18.4s, #16            \n"  // (+ 0x8000) >> 16
            "rshrn2      v0.8h, v19.4s, #16            \n"
            "str         q0, [%[dst_ptr]], #16         \n"
            "subs        %w[iters], %w[iters], #1      \n"
            "b.gt        1b                            \n"
            : [dst_ptr] "+r"(dst_ptr), [iters] "+r"(iters), [x] "+r"(x),
              [tmp_offset] "=&r"(tmp_offset), [tmp_ptr] "=&r"(tmp_ptr)
            : [src_ptr] "r"(src_ptr), [dx] "r"(dx), [dx8] "r"(dx8),
              [kStep] "r"(kStep0_3), [kIdxAB] "r"(kIdxAB)
            : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v18",
              "v19", "v24", "v25", "v27", "v28", "v29", "v30");
        dst_width -= fast_iters * 8;
      }
    }
  }
  if (dst_width >= 4) {
    static const int32_t kStep0_3[4] = {0, 1, 2, 3};
    int64_t tmp_offset;
    const uint16_t* tmp_ptr;
    asm volatile(
        "dup         v0.4s, %w[x]                  \n"
        "dup         v1.4s, %w[dx]                 \n"
        "ld1         {v2.4s}, [%[kStep]]           \n"
        "shl         v22.4s, v1.4s, #2             \n"  // 4 * dx
        "mul         v1.4s, v1.4s, v2.4s           \n"
        "add         v1.4s, v1.4s, v0.4s           \n"  // x + [0..3]*dx
        "uzp1        v20.8h, v1.8h, v1.8h          \n"  // xf[0..3]
        "dup         v22.4h, v22.h[0]              \n"  // 4 * dx (low 16)
        "subs        %w[width], %w[width], #4      \n"

        "1:                                        "
        "\n" SCALE_FILTER_COLS_16_STEP_ADDR
        "ldr         s6, [%[tmp_ptr]]              "
        "\n" SCALE_FILTER_COLS_16_STEP_ADDR
        "ld1         {v6.s}[1], [%[tmp_ptr]]       "
        "\n" SCALE_FILTER_COLS_16_STEP_ADDR
        "ldr         s7, [%[tmp_ptr]]              "
        "\n" SCALE_FILTER_COLS_16_STEP_ADDR
        "ld1         {v7.s}[1], [%[tmp_ptr]]       \n"
        "uzp1        v3.4h, v6.4h, v7.4h           \n"  // a[0..3]
        "uzp2        v4.4h, v6.4h, v7.4h           \n"  // b[0..3]
        "shll        v5.4s, v3.4h, #16             \n"  // a << 16
        "umlsl       v5.4s, v3.4h, v20.4h          \n"  // - a * f
        "umlal       v5.4s, v4.4h, v20.4h          \n"  // + b * f
        "rshrn       v5.4h, v5.4s, #16             \n"  // (+ 0x8000) >> 16
        "add         v20.4h, v20.4h, v22.4h        \n"
        "str         d5, [%[dst_ptr]], #8          \n"
        "subs        %w[width], %w[width], #4      \n"
        "b.ge        1b                            \n"
        "adds        %w[width], %w[width], #4      \n"
        : [dst_ptr] "+r"(dst_ptr), [width] "+r"(dst_width), [x] "+r"(x),
          [tmp_offset] "=&r"(tmp_offset), [tmp_ptr] "=&r"(tmp_ptr)
        : [src_ptr] "r"(src_ptr), [dx] "r"(dx), [kStep] "r"(kStep0_3)
        : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7", "v20",
          "v22");
  }
  if (dst_width > 0) {
    ScaleFilterCols_16_C(dst_ptr, src_ptr, dst_width, x, dx);
  }
}

#undef SCALE_FILTER_COLS_16_STEP_ADDR

#define SCALE_UV_FILTER_COLS_STEP_ADDR                         \
  "sbfx       %[tmp_offset], %x[x], #16, #16               \n" \
  "add        %[tmp_ptr], %[src_uv], %[tmp_offset], lsl #1 \n" \
  "add        %w[x], %w[x], %w[dx]                         \n"

void ScaleUVFilterCols_NEON(uint8_t* dst_uv,
                            const uint8_t* src_uv,
                            int dst_width,
                            int x,
                            int dx) {
  if (dst_width >= 4) {
    int dx_offset[4] = {0, 1, 2, 3};
    int64_t tmp_offset;
    uint8_t* tmp_ptr;
    asm volatile(
        "dup         v0.4s, %w[x]                  \n"
        "dup         v1.4s, %w[dx]                 \n"
        "ld1         {v2.4s}, [%[dx_offset]]       \n"  // 0 1 2 3
        "shl         v22.4s, v1.4s, #2             \n"  // 4 * dx
        "mul         v1.4s, v1.4s, v2.4s           \n"
        "add         v1.4s, v1.4s, v0.4s           \n"  // x + [0..3] * dx
        "xtn         v1.4h, v1.4s                  \n"  // u0 u1 u2 u3
        "zip1        v20.8h, v1.8h, v1.8h          \n"  // u0 u0 u1 u1 u2 u2 u3 u3
        "dup         v22.8h, v22.h[0]              \n"  // 4 * dx (uint16_t)
        "subs        %w[width], %w[width], #4      \n"

        "1:          \n" SCALE_UV_FILTER_COLS_STEP_ADDR
        "ldr         s6, [%[tmp_ptr]]              \n" SCALE_UV_FILTER_COLS_STEP_ADDR
        "ld1         {v6.s}[1], [%[tmp_ptr]]       \n" SCALE_UV_FILTER_COLS_STEP_ADDR
        "ld1         {v6.s}[2], [%[tmp_ptr]]       \n" SCALE_UV_FILTER_COLS_STEP_ADDR
        "ld1         {v6.s}[3], [%[tmp_ptr]]       \n"

        "ushr        v21.8h, v20.8h, #9            \n"  // xf = (x >> 9) & 0x7f
        "uzp1        v4.8h, v6.8h, v6.8h           \n"  // a
        "uzp2        v5.8h, v6.8h, v6.8h           \n"  // b
        "usubl       v16.8h, v5.8b, v4.8b          \n"  // b - a
        "mul         v16.8h, v16.8h, v21.8h        \n"  // (b - a) * xf
        "srshr       v16.8h, v16.8h, #7            \n"  // ((b - a) * xf + 64) >> 7
        "uaddw       v16.8h, v16.8h, v4.8b         \n"  // + a
        "xtn         v4.8b, v16.8h                 \n"
        "add         v20.8h, v20.8h, v22.8h        \n"

        "st1         {v4.8b}, [%[dst_uv]], #8      \n"  // store 4 UV pixels
        "subs        %w[width], %w[width], #4      \n"  // 4 processed per loop
        "b.ge        1b                            \n"
        "adds        %w[width], %w[width], #4      \n"
        : [src_uv] "+r"(src_uv),           // %[src_uv]
          [dst_uv] "+r"(dst_uv),           // %[dst_uv]
          [width] "+r"(dst_width),         // %[width]
          [x] "+r"(x),                     // %[x]
          [dx] "+r"(dx),                   // %[dx]
          [tmp_offset] "=&r"(tmp_offset),  // %[tmp_offset]
          [tmp_ptr] "=&r"(tmp_ptr)         // %[tmp_ptr]
        : [dx_offset] "r"(dx_offset)       // %[dx_offset]
        : "memory", "cc", "v0", "v1", "v2", "v4", "v5", "v6", "v16", "v20",
          "v21", "v22");
  }
  for (int j = 0; j < dst_width; ++j) {
    int xi = (x >> 16) * 2;
    int xf = (x >> 9) & 0x7f;
    dst_uv[0] = (uint8_t)(src_uv[xi] +
                          (((xf * (src_uv[xi + 2] - src_uv[xi])) + 0x40) >> 7));
    dst_uv[1] =
        (uint8_t)(src_uv[xi + 1] +
                  (((xf * (src_uv[xi + 3] - src_uv[xi + 1])) + 0x40) >> 7));
    dst_uv += 2;
    x += dx;
  }
}

#undef SCALE_UV_FILTER_COLS_STEP_ADDR

void ScaleARGBRowDown2_NEON(const uint8_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint8_t* dst,
                            int dst_width) {
  (void)src_stride;
  asm volatile(
      "1:          \n"
      "ld1         {v0.4s, v1.4s, v2.4s, v3.4s}, [%[src]], #64 \n"
      "subs        %w[width], %w[width], #8      \n"
      "prfm        pldl1keep, [%[src], 448]      \n"
      "uzp2        v0.4s, v0.4s, v1.4s           \n"
      "uzp2        v1.4s, v2.4s, v3.4s           \n"
      "st1         {v0.4s, v1.4s}, [%[dst]], #32 \n"
      "b.gt        1b                            \n"
      : [src] "+r"(src_ptr),     // %[src]
        [dst] "+r"(dst),         // %[dst]
        [width] "+r"(dst_width)  // %[width]
      :
      : "memory", "cc", "v0", "v1", "v2", "v3");
}

void ScaleARGBRowDown2Box_NEON(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst,
                               int dst_width) {
  const uint8_t* src_ptr1 = src_ptr + src_stride;
  asm volatile(
      "1:          \n"
      "ldp         q0, q1, [%[src]], #32         \n"
      "ldp         q20, q21, [%[src1]], #32      \n"
      "uaddl       v2.8h, v0.8b, v20.8b          \n"
      "uaddl2      v3.8h, v0.16b, v20.16b        \n"
      "uaddl       v22.8h, v1.8b, v21.8b         \n"
      "uaddl2      v23.8h, v1.16b, v21.16b       \n"
      // Each 16-bit lane is <= 510 (sum <= 1020), so addp.2d cannot carry.
      "addp        v0.2d, v2.2d, v3.2d           \n"
      "addp        v1.2d, v22.2d, v23.2d         \n"
      "rshrn       v0.8b, v0.8h, #2              \n"
      "rshrn       v1.8b, v1.8h, #2              \n"
      "subs        %w[width], %w[width], #4      \n"
      "stp         d0, d1, [%[dst]], #16         \n"
      "b.gt        1b                            \n"
      : [src] "+r"(src_ptr), [src1] "+r"(src_ptr1), [dst] "+r"(dst),
        [width] "+r"(dst_width)
      :
      : "memory", "cc", "v0", "v1", "v2", "v3", "v20", "v21", "v22", "v23");
}

void ScaleARGBRowDownEven_NEON(const uint8_t* src_argb,
                               ptrdiff_t src_stride,
                               int src_stepx,
                               uint8_t* dst_argb,
                               int dst_width) {
  const uint8_t* src_argb1 = src_argb + src_stepx * 4;
  const uint8_t* src_argb2 = src_argb + src_stepx * 8;
  const uint8_t* src_argb3 = src_argb + src_stepx * 12;
  int64_t i = 0;
  (void)src_stride;
  asm volatile(
      "1:          \n"
      "ldr         w10, [%[src], %[i]]           \n"
      "ldr         w11, [%[src1], %[i]]          \n"
      "ldr         w12, [%[src2], %[i]]          \n"
      "ldr         w13, [%[src3], %[i]]          \n"
      "add         %[i], %[i], %[step]           \n"
      "subs        %w[width], %w[width], #4      \n"
      "prfm        pldl1keep, [%[src], 448]      \n"
      "stp         w10, w11, [%[dst]], #8        \n"
      "stp         w12, w13, [%[dst]], #8        \n"
      "b.gt        1b                            \n"
      : [src] "+r"(src_argb), [src1] "+r"(src_argb1), [src2] "+r"(src_argb2),
        [src3] "+r"(src_argb3), [dst] "+r"(dst_argb), [width] "+r"(dst_width),
        [i] "+r"(i)
      : [step] "r"((int64_t)(src_stepx * 16))
      : "memory", "cc", "w10", "w11", "w12", "w13");
}

// Reads 4 pixels at a time.
// Alignment requirement: src_argb 4 byte aligned.
// TODO(Yang Zhang): Might be worth another optimization pass in future.
// It could be upgraded to 8 pixels at a time to start with.
void ScaleARGBRowDownEvenBox_NEON(const uint8_t* src_argb,
                                  ptrdiff_t src_stride,
                                  int src_stepx,
                                  uint8_t* dst_argb,
                                  int dst_width) {
  asm volatile(
      "add         %1, %1, %0                    \n"
      "1:          \n"
      "ld1         {v0.8b}, [%0], %4             \n"  // Read 4 2x2 -> 2x1
      "ld1         {v1.8b}, [%1], %4             \n"
      "ld1         {v2.8b}, [%0], %4             \n"
      "ld1         {v3.8b}, [%1], %4             \n"
      "ld1         {v4.8b}, [%0], %4             \n"
      "ld1         {v5.8b}, [%1], %4             \n"
      "ld1         {v6.8b}, [%0], %4             \n"
      "ld1         {v7.8b}, [%1], %4             \n"
      "uaddl       v0.8h, v0.8b, v1.8b           \n"
      "uaddl       v2.8h, v2.8b, v3.8b           \n"
      "uaddl       v4.8h, v4.8b, v5.8b           \n"
      "uaddl       v6.8h, v6.8b, v7.8b           \n"
      "prfm        pldl1keep, [%0, 448]          \n"  // prefetch 7 lines ahead
      // Each 16-bit lane is <= 510 (sum <= 1020), so addp.2d cannot carry.
      "addp        v0.2d, v0.2d, v2.2d           \n"  // (a+b)_(c+d)
      "addp        v4.2d, v4.2d, v6.2d           \n"  // (e+f)_(g+h)
      "prfm        pldl1keep, [%1, 448]          \n"
      "rshrn       v0.8b, v0.8h, #2              \n"  // first 2 pixels.
      "rshrn       v1.8b, v4.8h, #2              \n"  // next 2 pixels.
      "subs        %w3, %w3, #4                  \n"  // 4 pixels per loop.
      "stp         d0, d1, [%2], #16             \n"
      "b.gt        1b                            \n"
      : "+r"(src_argb),                // %0
        "+r"(src_stride),              // %1
        "+r"(dst_argb),                // %2
        "+r"(dst_width)                // %3
      : "r"((int64_t)(src_stepx * 4))  // %4
      : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7");
}

// TODO(Yang Zhang): Investigate less load instructions for
// the x/dx stepping
#define LOAD1_DATA32_LANE(vn, n)                 \
  "asr        %5, %3, #16                    \n" \
  "add        %6, %1, %5, lsl #2             \n" \
  "add        %3, %3, %4                     \n" \
  "ld1        {" #vn ".s}[" #n "], [%6]      \n"

void ScaleARGBCols_NEON(uint8_t* dst_argb,
                        const uint8_t* src_argb,
                        int dst_width,
                        int x,
                        int dx) {
  const uint8_t* src_tmp = src_argb;
  int64_t x64 = (int64_t)x;    // NOLINT
  int64_t dx64 = (int64_t)dx;  // NOLINT
  int64_t tmp64;
  asm volatile (
      "1:          \n"
      // clang-format off
      LOAD1_DATA32_LANE(v0, 0)
      LOAD1_DATA32_LANE(v0, 1)
      LOAD1_DATA32_LANE(v0, 2)
      LOAD1_DATA32_LANE(v0, 3)
      LOAD1_DATA32_LANE(v1, 0)
      LOAD1_DATA32_LANE(v1, 1)
      LOAD1_DATA32_LANE(v1, 2)
      LOAD1_DATA32_LANE(v1, 3)
      "prfm        pldl1keep, [%1, 448]          \n"  // prefetch 7 lines ahead
      // clang-format on
      "st1         {v0.4s, v1.4s}, [%0], #32     \n"  // store pixels
      "subs        %w2, %w2, #8                  \n"  // 8 processed per loop
      "b.gt        1b                            \n"
      : "+r"(dst_argb),   // %0
        "+r"(src_argb),   // %1
        "+r"(dst_width),  // %2
        "+r"(x64),        // %3
        "+r"(dx64),       // %4
        "=&r"(tmp64),     // %5
        "+r"(src_tmp)     // %6
      :
      : "memory", "cc", "v0", "v1");
}

#undef LOAD1_DATA32_LANE

static const uvec8 kScaleARGBFilterColsShuffleIndices = {
    0, 0, 0, 0, 2, 2, 2, 2, 4, 4, 4, 4, 6, 6, 6, 6,
};

#define SCALE_ARGB_FILTER_COLS_STEP_ADDR         \
  "sbfx       %5, %x3, #16, #16              \n" \
  "add        %6, %1, %5, lsl #2             \n" \
  "add        %w3, %w3, %w4                  \n"

void ScaleARGBFilterCols_NEON(uint8_t* dst_argb,
                              const uint8_t* src_argb,
                              int dst_width,
                              int x,
                              int dx) {
  if (dst_width >= 4) {
    int dx_offset[4] = {0, 1, 2, 3};
    int64_t tmp;
    const uint8_t* src_tmp = src_argb;
    asm volatile(
        "dup         v0.4s, %w3                    \n"
        "dup         v1.4s, %w4                    \n"
        "ld1         {v2.4s}, [%[kOffsets]]        \n"
        "shl         v6.4s, v1.4s, #2              \n"
        "mul         v1.4s, v1.4s, v2.4s           \n"
        "movi        v3.16b, #0x7f                 \n"

        "add         v5.4s, v1.4s, v0.4s           \n"
        "ldr         q18, [%[kIndices]]            \n"
        "subs        %w2, %w2, #4                  \n"

        "1:          \n"  //
        SCALE_ARGB_FILTER_COLS_STEP_ADDR
        "ldr         d1, [%6]                      \n"  //
        SCALE_ARGB_FILTER_COLS_STEP_ADDR
        "ldr         d2, [%6]                      \n"
        "shrn        v4.4h, v5.4s, #9              \n"  //
        SCALE_ARGB_FILTER_COLS_STEP_ADDR
        "ld1         {v1.d}[1], [%6]               \n"  //
        SCALE_ARGB_FILTER_COLS_STEP_ADDR
        "ld1         {v2.d}[1], [%6]               \n"

        "and         v4.8b, v4.8b, v3.8b           \n"
        "trn1        v0.4s, v1.4s, v2.4s           \n"
        "tbl         v4.16b, {v4.16b}, v18.16b     \n"  // f
        "trn2        v1.4s, v1.4s, v2.4s           \n"
        "eor         v7.16b, v4.16b, v3.16b        \n"  // 0x7f ^ f

        "umull       v16.8h, v1.8b, v4.8b          \n"
        "umull2      v17.8h, v1.16b, v4.16b        \n"
        "umlal       v16.8h, v0.8b, v7.8b          \n"
        "umlal2      v17.8h, v0.16b, v7.16b        \n"

        "prfm        pldl1keep, [%1, 448]          \n"  // prefetch 7 lines ahead
        "shrn        v0.8b, v16.8h, #7             \n"
        "shrn        v1.8b, v17.8h, #7             \n"
        "add         v5.4s, v5.4s, v6.4s           \n"
        "stp         d0, d1, [%0], #16             \n"  // store pixels
        "subs        %w2, %w2, #4                  \n"  // 4 processed per loop
        "b.ge        1b                            \n"
        "adds        %w2, %w2, #4                  \n"
        : "+r"(dst_argb),                                       // %0
          "+r"(src_argb),                                       // %1
          "+r"(dst_width),                                      // %2
          "+r"(x),                                              // %3
          "+r"(dx),                                             // %4
          "=&r"(tmp),                                           // %5
          "+r"(src_tmp)                                         // %6
        : [kIndices] "r"(&kScaleARGBFilterColsShuffleIndices),  // %[kIndices]
          [kOffsets] "r"(dx_offset)                             // %[kOffsets]
        : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7", "v16",
          "v17", "v18");
  }
  for (int j = 0; j < dst_width; ++j) {
    int xi = x >> 16;
    int xf = (x >> 9) & 0x7f;
    int xf0 = 0x7f ^ xf;
    const uint8_t* a = src_argb + xi * 4;
    const uint8_t* b = a + 4;
    dst_argb[0] = (uint8_t)((a[0] * xf0 + b[0] * xf) >> 7);
    dst_argb[1] = (uint8_t)((a[1] * xf0 + b[1] * xf) >> 7);
    dst_argb[2] = (uint8_t)((a[2] * xf0 + b[2] * xf) >> 7);
    dst_argb[3] = (uint8_t)((a[3] * xf0 + b[3] * xf) >> 7);
    dst_argb += 4;
    x += dx;
  }
}

#undef SCALE_ARGB_FILTER_COLS_STEP_ADDR

void ScaleRowDown2_16_NEON(const uint16_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint16_t* dst,
                           int dst_width) {
  (void)src_stride;
  asm volatile(
      "subs        %w[dst_width], %w[dst_width], #32 \n"
      "b.lt        2f                            \n"

      "1:          \n"
      "ldp         q0, q1, [%[src_ptr]]          \n"
      "ldp         q2, q3, [%[src_ptr], #32]     \n"
      "ldp         q4, q5, [%[src_ptr], #64]     \n"
      "ldp         q6, q7, [%[src_ptr], #96]     \n"
      "add         %[src_ptr], %[src_ptr], #128  \n"
      "uzp2        v0.8h, v0.8h, v1.8h           \n"
      "uzp2        v1.8h, v2.8h, v3.8h           \n"
      "uzp2        v2.8h, v4.8h, v5.8h           \n"
      "uzp2        v3.8h, v6.8h, v7.8h           \n"
      "subs        %w[dst_width], %w[dst_width], #32 \n"  // 32 elems per
                                                          // iteration.
      "stp         q0, q1, [%[dst_ptr]]          \n"
      "stp         q2, q3, [%[dst_ptr], #32]     \n"
      "add         %[dst_ptr], %[dst_ptr], #64   \n"
      "b.ge        1b                            \n"

      "2:          \n"
      "adds        %w[dst_width], %w[dst_width], #32 \n"
      "b.eq        99f                           \n"

      "ldp         q0, q1, [%[src_ptr]]          \n"
      "ldp         q2, q3, [%[src_ptr], #32]     \n"
      "uzp2        v0.8h, v0.8h, v1.8h           \n"
      "uzp2        v1.8h, v2.8h, v3.8h           \n"
      "stp         q0, q1, [%[dst_ptr]]          \n"

      "99:         \n"
      : [src_ptr] "+r"(src_ptr),     // %[src_ptr]
        [dst_ptr] "+r"(dst),         // %[dst_ptr]
        [dst_width] "+r"(dst_width)  // %[dst_width]
      :
      : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7");
}

// Read 16x2 average down and write 8x1.
void ScaleRowDown2Box_16_NEON(const uint16_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint16_t* dst,
                              int dst_width) {
  asm volatile(
      // change the stride to row 2 pointer
      "add         %1, %0, %1, lsl #1            \n"  // ptr + stide * 2
      "1:          \n"
      "ldp         q0, q1, [%0], #32             \n"  // load row 1 and post inc
      "ldp         q2, q3, [%1], #32             \n"  // load row 2 and post inc
      "subs        %w3, %w3, #8                  \n"  // 8 processed per loop
      "uaddlp      v0.4s, v0.8h                  \n"  // row 1 add adjacent
      "uaddlp      v1.4s, v1.8h                  \n"
      "prfm        pldl1keep, [%0, 448]          \n"  // prefetch 7 lines ahead
      "uadalp      v0.4s, v2.8h                  \n"  // +row 2 add adjacent
      "uadalp      v1.4s, v3.8h                  \n"
      "prfm        pldl1keep, [%1, 448]          \n"
      "rshrn       v0.4h, v0.4s, #2              \n"  // round and pack
      "rshrn       v1.4h, v1.4s, #2              \n"
      "stp         d0, d1, [%2], #16             \n"
      "b.gt        1b                            \n"
      : "+r"(src_ptr),     // %0
        "+r"(src_stride),  // %1
        "+r"(dst),         // %2
        "+r"(dst_width)    // %3
      :
      : "memory", "cc", "v0", "v1", "v2", "v3"  // Clobber List
  );
}

void ScaleUVRowDown2Box_NEON(const uint8_t* src_ptr,
                             ptrdiff_t src_stride,
                             uint8_t* dst,
                             int dst_width) {
  asm volatile(
      // change the stride to row 2 pointer
      "add         %1, %1, %0                    \n"
      "1:          \n"
      "ldp         q0, q1, [%0], #32             \n"  // load 16 UV
      "ldp         q16, q17, [%1], #32           \n"  // load 16 UV
      "subs        %w3, %w3, #8                  \n"  // 8 processed per loop.
      "uzp1        v2.16b, v0.16b, v1.16b        \n"
      "uzp2        v1.16b, v0.16b, v1.16b        \n"
      "uzp1        v18.16b, v16.16b, v17.16b     \n"
      "uzp2        v17.16b, v16.16b, v17.16b     \n"
      "uaddlp      v0.8h, v2.16b                 \n"  // U 16 bytes -> 8 shorts.
      "uaddlp      v1.8h, v1.16b                 \n"  // V 16 bytes -> 8 shorts.
      "uadalp      v0.8h, v18.16b                \n"  // U 16 bytes -> 8 shorts.
      "uadalp      v1.8h, v17.16b                \n"  // V 16 bytes -> 8 shorts.
      "prfm        pldl1keep, [%0, 448]          \n"  // prefetch 7 lines ahead
      "rshrn       v0.8b, v0.8h, #2              \n"  // round and pack
      "prfm        pldl1keep, [%1, 448]          \n"
      "rshrn       v1.8b, v1.8h, #2              \n"
      "zip1        v0.16b, v0.16b, v1.16b        \n"
      "str         q0, [%2], #16                 \n"
      "b.gt        1b                            \n"
      : "+r"(src_ptr),     // %0
        "+r"(src_stride),  // %1
        "+r"(dst),         // %2
        "+r"(dst_width)    // %3
      :
      : "memory", "cc", "v0", "v1", "v2", "v16", "v17", "v18");
}

// Reads 4 pixels at a time.
void ScaleUVRowDownEven_NEON(const uint8_t* src_ptr,
                             ptrdiff_t src_stride,
                             int src_stepx,  // pixel step
                             uint8_t* dst_ptr,
                             int dst_width) {
  const uint8_t* src1_ptr = src_ptr + src_stepx * 2;
  const uint8_t* src2_ptr = src_ptr + src_stepx * 4;
  const uint8_t* src3_ptr = src_ptr + src_stepx * 6;
  (void)src_stride;
  asm volatile(
      "1:          \n"
      "ldr         h0, [%0]                      \n"
      "ldr         h1, [%2]                      \n"
      "add         %0, %0, %6                    \n"
      "add         %2, %2, %6                    \n"
      "ld1         {v0.h}[1], [%1], %6           \n"
      "ld1         {v1.h}[1], [%3], %6           \n"
      "subs        %w5, %w5, #4                  \n"  // 4 pixels per loop.
      "ins         v0.s[1], v1.s[0]              \n"
      "str         d0, [%4], #8                  \n"
      "b.gt        1b                            \n"
      : "+r"(src_ptr),                 // %0
        "+r"(src1_ptr),                // %1
        "+r"(src2_ptr),                // %2
        "+r"(src3_ptr),                // %3
        "+r"(dst_ptr),                 // %4
        "+r"(dst_width)                // %5
      : "r"((int64_t)(src_stepx * 8))  // %6
      : "memory", "cc", "v0", "v1");
}

// Scale UV columns by 3 box filter.
// Reads 96 bytes (24 UV pixels) and writes 16 bytes (8 UV pixels) per loop.
void ScaleUVAddCols3_NEON(int dst_width,
                          int scaleval,
                          const uint16_t* src_uv,
                          uint8_t* dst_uv) {
  asm volatile(
      "dup         v6.8h, %w[scaleval]           \n"
      "1:                                        \n"
      "ld3         {v0.4s, v1.4s, v2.4s}, [%[src_uv]], #48 \n"
      "ld3         {v3.4s, v4.4s, v5.4s}, [%[src_uv]], #48 \n"
      "subs        %w[dst_width], %w[dst_width], #8 \n"
      "add         v0.8h, v0.8h, v1.8h           \n"
      "add         v3.8h, v3.8h, v4.8h           \n"
      "add         v0.8h, v0.8h, v2.8h           \n"
      "add         v3.8h, v3.8h, v5.8h           \n"
      "umull       v1.4s, v0.4h, v6.4h           \n"
      "umull2      v2.4s, v0.8h, v6.8h           \n"
      "umull       v4.4s, v3.4h, v6.4h           \n"
      "umull2      v5.4s, v3.8h, v6.8h           \n"
      "uzp2        v0.8h, v1.8h, v2.8h           \n"
      "uzp2        v3.8h, v4.8h, v5.8h           \n"
      "uzp1        v0.16b, v0.16b, v3.16b        \n"
      "st1         {v0.16b}, [%[dst_uv]], #16    \n"
      "b.gt        1b                            \n"
      : [src_uv] "+r"(src_uv),       // %[src_uv]
        [dst_uv] "+r"(dst_uv),       // %[dst_uv]
        [dst_width] "+r"(dst_width)  // %[dst_width]
      : [scaleval] "r"(scaleval)     // %[scaleval]
      : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v6");
}

void ScaleRowDown4_16_NEON(const uint16_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint16_t* dst_ptr,
                           int dst_width) {
  (void)src_stride;
  asm volatile(
      "1:                                        \n"
      "ldp         q0, q1, [%[src]], #32         \n"
      "ldp         q2, q3, [%[src]], #32         \n"
      "subs        %w[w], %w[w], #8              \n"
      "uzp2        v0.4s, v0.4s, v1.4s           \n"
      "uzp2        v2.4s, v2.4s, v3.4s           \n"
      "uzp1        v0.8h, v0.8h, v2.8h           \n"
      "str         q0, [%[dst]], #16             \n"
      "b.gt        1b                            \n"
      : [src] "+r"(src_ptr), [dst] "+r"(dst_ptr), [w] "+r"(dst_width)
      :
      : "memory", "cc", "v0", "v1", "v2", "v3");
}

void ScaleRowDown4Box_16_NEON(const uint16_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint16_t* dst_ptr,
                              int dst_width) {
  const uint16_t* src_ptr1 = src_ptr + src_stride;
  const uint16_t* src_ptr2 = src_ptr + src_stride * 2;
  const uint16_t* src_ptr3 = src_ptr + src_stride * 3;
  asm volatile(
      "subs        %w[w], %w[w], #8              \n"
      "b.lt        2f                            \n"
      "1:                                        \n"
      "ldp         q0, q4, [%[src0]], #32        \n"
      "ldp         q1, q5, [%[src1]], #32        \n"
      "ldp         q2, q6, [%[src2]], #32        \n"
      "ldp         q3, q7, [%[src3]], #32        \n"
      "uaddlp      v16.4s, v0.8h                 \n"
      "uaddlp      v17.4s, v4.8h                 \n"
      "uaddlp      v18.4s, v2.8h                 \n"
      "uaddlp      v19.4s, v6.8h                 \n"
      "uadalp      v16.4s, v1.8h                 \n"
      "uadalp      v17.4s, v5.8h                 \n"
      "uadalp      v18.4s, v3.8h                 \n"
      "uadalp      v19.4s, v7.8h                 \n"
      "ldp         q0, q4, [%[src0]], #32        \n"
      "ldp         q1, q5, [%[src1]], #32        \n"
      "ldp         q2, q6, [%[src2]], #32        \n"
      "ldp         q3, q7, [%[src3]], #32        \n"
      "add         v16.4s, v16.4s, v18.4s        \n"
      "add         v17.4s, v17.4s, v19.4s        \n"
      "prfm        pldl1keep, [%[src0], 448]     \n"
      "uaddlp      v0.4s, v0.8h                  \n"
      "uaddlp      v4.4s, v4.8h                  \n"
      "prfm        pldl1keep, [%[src1], 448]     \n"
      "uaddlp      v2.4s, v2.8h                  \n"
      "uaddlp      v6.4s, v6.8h                  \n"
      "prfm        pldl1keep, [%[src2], 448]     \n"
      "uadalp      v0.4s, v1.8h                  \n"
      "uadalp      v4.4s, v5.8h                  \n"
      "prfm        pldl1keep, [%[src3], 448]     \n"
      "uadalp      v2.4s, v3.8h                  \n"
      "uadalp      v6.4s, v7.8h                  \n"
      "add         v0.4s, v0.4s, v2.4s           \n"
      "add         v4.4s, v4.4s, v6.4s           \n"
      "addp        v16.4s, v16.4s, v17.4s        \n"
      "addp        v0.4s, v0.4s, v4.4s           \n"
      "rshrn       v16.4h, v16.4s, #4            \n"
      "rshrn2      v16.8h, v0.4s, #4             \n"
      "subs        %w[w], %w[w], #8              \n"
      "str         q16, [%[dst]], #16            \n"
      "b.ge        1b                            \n"
      "2:                                        \n"
      "adds        %w[w], %w[w], #4              \n"
      "b.lt        3f                            \n"
      "ldp         q0, q4, [%[src0]], #32        \n"
      "ldp         q1, q5, [%[src1]], #32        \n"
      "ldp         q2, q6, [%[src2]], #32        \n"
      "ldp         q3, q7, [%[src3]], #32        \n"
      "uaddlp      v0.4s, v0.8h                  \n"
      "uaddlp      v4.4s, v4.8h                  \n"
      "uaddlp      v2.4s, v2.8h                  \n"
      "uaddlp      v6.4s, v6.8h                  \n"
      "uadalp      v0.4s, v1.8h                  \n"
      "uadalp      v4.4s, v5.8h                  \n"
      "uadalp      v2.4s, v3.8h                  \n"
      "uadalp      v6.4s, v7.8h                  \n"
      "add         v0.4s, v0.4s, v2.4s           \n"
      "add         v4.4s, v4.4s, v6.4s           \n"
      "addp        v0.4s, v0.4s, v4.4s           \n"
      "rshrn       v0.4h, v0.4s, #4              \n"
      "str         d0, [%[dst]], #8              \n"
      "3:                                        \n"
      : [src0] "+r"(src_ptr), [src1] "+r"(src_ptr1), [src2] "+r"(src_ptr2),
        [src3] "+r"(src_ptr3), [dst] "+r"(dst_ptr), [w] "+r"(dst_width)
      :
      : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7", "v16",
        "v17", "v18", "v19");
}

static const uvec8 kShufDown34_16_0 = {0,  1,  2,  3,  6,  7,  8,  9,
                                       10, 11, 14, 15, 16, 17, 18, 19};
static const uvec8 kShufDown34_16_1 = {6, 7, 8, 9, 10, 11, 14, 15,
                                       0, 0, 0, 0, 0,  0,  0,  0};
static const uvec8 kShufPack3_16_0 = {0,  1,  8,  9,  16, 17, 2,  3,
                                      10, 11, 18, 19, 4,  5,  12, 13};
static const uvec8 kShufPack3_16_1 = {20, 21, 6, 7, 14, 15, 22, 23,
                                      0,  0,  0, 0, 0,  0,  0,  0};

void ScaleRowDown34_16_NEON(const uint16_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint16_t* dst_ptr,
                            int dst_width) {
  (void)src_stride;
  asm volatile(
      "ldr         q30, [%[s0]]                  \n"
      "ldr         d31, [%[s1]]                  \n"
      "1:                                        \n"
      "ldp         q0, q1, [%[src]], #32         \n"
      "subs        %w[w], %w[w], #12             \n"
      "tbl         v2.16b, {v0.16b, v1.16b}, v30.16b \n"
      "tbl         v3.8b, {v1.16b}, v31.8b       \n"
      "str         q2, [%[dst]], #16             \n"
      "str         d3, [%[dst]], #8              \n"
      "b.gt        1b                            \n"
      : [src] "+r"(src_ptr), [dst] "+r"(dst_ptr), [w] "+r"(dst_width)
      : [s0] "r"(&kShufDown34_16_0), [s1] "r"(&kShufDown34_16_1)
      : "memory", "cc", "v0", "v1", "v2", "v3", "v30", "v31");
}

void ScaleRowDown34_0_Box_16_NEON(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width) {
  const uint16_t* src_ptr1 = src_ptr + src_stride;
  asm volatile(
      "movi        v24.8h, #3                    \n"
      "ldr         q30, [%[p0]]                  \n"
      "ldr         d31, [%[p1]]                  \n"
      "1:                                        \n"
      "ldp         q0, q1, [%[src0]], #32        \n"
      "ldp         q4, q5, [%[src1]], #32        \n"
      "subs        %w[w], %w[w], #12             \n"
      // Deinterleave both rows into full 8h lanes (low 4h = row 0, high 4h =
      // row 1) without ld4.
      "uzp1        v2.8h, v0.8h, v1.8h           \n"
      "uzp2        v3.8h, v0.8h, v1.8h           \n"
      "uzp1        v6.8h, v4.8h, v5.8h           \n"
      "uzp2        v7.8h, v4.8h, v5.8h           \n"
      "uzp1        v0.8h, v2.8h, v6.8h           \n"  // p0 (r0, r1)
      "uzp2        v2.8h, v2.8h, v6.8h           \n"  // p2 (r0, r1)
      "uzp1        v1.8h, v3.8h, v7.8h           \n"  // p1 (r0, r1)
      "uzp2        v3.8h, v3.8h, v7.8h           \n"  // p3 (r0, r1)
      // Horizontal filter both rows at once -> v4, v5, v6.
      "ushll       v16.4s, v1.4h, #0             \n"
      "ushll2      v17.4s, v1.8h, #0             \n"
      "umlal       v16.4s, v0.4h, v24.4h         \n"
      "umlal2      v17.4s, v0.8h, v24.8h         \n"
      "rshrn       v4.4h, v16.4s, #2             \n"
      "rshrn2      v4.8h, v17.4s, #2             \n"
      "urhadd      v5.8h, v1.8h, v2.8h           \n"
      "ushll       v16.4s, v2.4h, #0             \n"
      "ushll2      v17.4s, v2.8h, #0             \n"
      "umlal       v16.4s, v3.4h, v24.4h         \n"
      "umlal2      v17.4s, v3.8h, v24.8h         \n"
      "rshrn       v6.4h, v16.4s, #2             \n"
      "rshrn2      v6.8h, v17.4s, #2             \n"
      // Vertical 3:1 filter -> v0.4h, v1.4h, v2.4h.
      "ushll2      v16.4s, v4.8h, #0             \n"
      "umlal       v16.4s, v4.4h, v24.4h         \n"
      "rshrn       v0.4h, v16.4s, #2             \n"
      "ushll2      v17.4s, v5.8h, #0             \n"
      "umlal       v17.4s, v5.4h, v24.4h         \n"
      "rshrn       v1.4h, v17.4s, #2             \n"
      "ushll2      v18.4s, v6.8h, #0             \n"
      "umlal       v18.4s, v6.4h, v24.4h         \n"
      "rshrn       v2.4h, v18.4s, #2             \n"
      // Interleave 3x4h into 24 bytes via 2-reg tbl without st3.
      "ins         v0.d[1], v1.d[0]              \n"
      "mov         v1.8b, v2.8b                  \n"
      "tbl         v2.16b, {v0.16b, v1.16b}, v30.16b \n"
      "tbl         v3.8b, {v0.16b, v1.16b}, v31.8b \n"
      "str         q2, [%[dst]], #16             \n"
      "str         d3, [%[dst]], #8              \n"
      "b.gt        1b                            \n"
      : [src0] "+r"(src_ptr), [src1] "+r"(src_ptr1), [dst] "+r"(dst_ptr),
        [w] "+r"(dst_width)
      : [p0] "r"(&kShufPack3_16_0), [p1] "r"(&kShufPack3_16_1)
      : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7", "v16",
        "v17", "v18", "v24", "v30", "v31");
}

void ScaleRowDown34_1_Box_16_NEON(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width) {
  const uint16_t* src_ptr1 = src_ptr + src_stride;
  asm volatile(
      "movi        v24.8h, #3                    \n"
      "ldr         q30, [%[p0]]                  \n"
      "ldr         d31, [%[p1]]                  \n"
      "1:                                        \n"
      "ldp         q0, q1, [%[src0]], #32        \n"
      "ldp         q4, q5, [%[src1]], #32        \n"
      "subs        %w[w], %w[w], #12             \n"
      "uzp1        v2.8h, v0.8h, v1.8h           \n"
      "uzp2        v3.8h, v0.8h, v1.8h           \n"
      "uzp1        v6.8h, v4.8h, v5.8h           \n"
      "uzp2        v7.8h, v4.8h, v5.8h           \n"
      "uzp1        v0.8h, v2.8h, v6.8h           \n"
      "uzp2        v2.8h, v2.8h, v6.8h           \n"
      "uzp1        v1.8h, v3.8h, v7.8h           \n"
      "uzp2        v3.8h, v3.8h, v7.8h           \n"
      "ushll       v16.4s, v1.4h, #0             \n"
      "ushll2      v17.4s, v1.8h, #0             \n"
      "umlal       v16.4s, v0.4h, v24.4h         \n"
      "umlal2      v17.4s, v0.8h, v24.8h         \n"
      "rshrn       v4.4h, v16.4s, #2             \n"
      "rshrn2      v4.8h, v17.4s, #2             \n"
      "urhadd      v5.8h, v1.8h, v2.8h           \n"
      "ushll       v16.4s, v2.4h, #0             \n"
      "ushll2      v17.4s, v2.8h, #0             \n"
      "umlal       v16.4s, v3.4h, v24.4h         \n"
      "umlal2      v17.4s, v3.8h, v24.8h         \n"
      "rshrn       v6.4h, v16.4s, #2             \n"
      "rshrn2      v6.8h, v17.4s, #2             \n"
      // Vertical 1:1 filter -> v0.4h, v1.4h, v2.4h.
      "ext         v7.16b, v4.16b, v4.16b, #8    \n"
      "urhadd      v0.4h, v4.4h, v7.4h           \n"
      "ext         v7.16b, v5.16b, v5.16b, #8    \n"
      "urhadd      v1.4h, v5.4h, v7.4h           \n"
      "ext         v7.16b, v6.16b, v6.16b, #8    \n"
      "urhadd      v2.4h, v6.4h, v7.4h           \n"
      "ins         v0.d[1], v1.d[0]              \n"
      "mov         v1.8b, v2.8b                  \n"
      "tbl         v2.16b, {v0.16b, v1.16b}, v30.16b \n"
      "tbl         v3.8b, {v0.16b, v1.16b}, v31.8b \n"
      "str         q2, [%[dst]], #16             \n"
      "str         d3, [%[dst]], #8              \n"
      "b.gt        1b                            \n"
      : [src0] "+r"(src_ptr), [src1] "+r"(src_ptr1), [dst] "+r"(dst_ptr),
        [w] "+r"(dst_width)
      : [p0] "r"(&kShufPack3_16_0), [p1] "r"(&kShufPack3_16_1)
      : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7", "v16",
        "v17", "v24", "v30", "v31");
}

static const uvec8 kShufDown38_16_0 = {0,  1,  6,  7,  12,  13,  16,  17,
                                       22, 23, 28, 29, 255, 255, 255, 255};
static const uvec8 kShufDown38_16_1 = {255, 255, 255, 255, 255, 255, 255, 255,
                                       255, 255, 255, 255, 0,   1,   6,   7};
static const uvec8 kShufDown38_16_2 = {12, 13, 16, 17, 22, 23, 28, 29,
                                       0,  0,  0,  0,  0,  0,  0,  0};

void ScaleRowDown38_16_NEON(const uint16_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint16_t* dst_ptr,
                            int dst_width) {
  (void)src_stride;
  asm volatile(
      "ldr         q29, [%[s0]]                  \n"
      "ldr         q30, [%[s1]]                  \n"
      "ldr         d31, [%[s2]]                  \n"
      "subs        %w[w], %w[w], #12             \n"
      "b.lt        2f                            \n"
      "1:                                        \n"
      "ldp         q0, q1, [%[src]]              \n"
      "ldp         q2, q3, [%[src], #32]         \n"
      "add         %[src], %[src], #64           \n"
      "tbl         v4.16b, {v0.16b, v1.16b}, v29.16b \n"
      "tbl         v5.16b, {v2.16b, v3.16b}, v30.16b \n"
      "tbl         v6.8b, {v2.16b, v3.16b}, v31.8b \n"
      "orr         v4.16b, v4.16b, v5.16b        \n"
      "str         q4, [%[dst]], #16             \n"
      "str         d6, [%[dst]], #8              \n"
      "subs        %w[w], %w[w], #12             \n"
      "b.ge        1b                            \n"
      "2:                                        \n"
      "adds        %w[w], %w[w], #12             \n"
      "b.le        99f                           \n"
      "3:                                        \n"
      "ldr         q0, [%[src]], #16             \n"
      "tbl         v1.8b, {v0.16b}, v29.8b       \n"
      "str         s1, [%[dst]], #4              \n"
      "st1         {v1.h}[2], [%[dst]], #2       \n"
      "subs        %w[w], %w[w], #3              \n"
      "b.gt        3b                            \n"
      "99:                                       \n"
      : [src] "+r"(src_ptr), [dst] "+r"(dst_ptr), [w] "+r"(dst_width)
      : [s0] "r"(&kShufDown38_16_0), [s1] "r"(&kShufDown38_16_1),
        [s2] "r"(&kShufDown38_16_2)
      : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v29", "v30",
        "v31");
}

static const uvec8 kShuf38_16_Box[3] = {
    {0, 1, 2, 3, 12, 13, 14, 15, 24, 25, 26, 27, 255, 255, 255, 255},
    {4, 5, 6, 7, 16, 17, 18, 19, 28, 29, 30, 31, 255, 255, 255, 255},
    {8, 9, 10, 11, 20, 21, 22, 23, 255, 255, 255, 255, 255, 255, 255, 255},
};
static const uvec8 kShuf38_16_Pack6 = {0,  1,  2,  3,  4,   5,   8,   9,
                                       10, 11, 12, 13, 255, 255, 255, 255};
static const uint32_t kMult38_16_Div996[4] = {65536u / 9u, 65536u / 9u,
                                              65536u / 6u, 0u};
static const uint32_t kMult38_16_Div664[4] = {65536u / 6u, 65536u / 6u,
                                              65536u / 4u, 0u};

void ScaleRowDown38_3_Box_16_NEON(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width) {
  const uint16_t* src_ptr1 = src_ptr + src_stride;
  const uint16_t* src_ptr2 = src_ptr + src_stride * 2;
  asm volatile(
      "ld1         {v28.16b, v29.16b, v30.16b}, [%[tbl]] \n"
      "ldr         q27, [%[pack6]]               \n"
      "ldr         q31, [%[mul]]                 \n"
      "subs        %w[w], %w[w], #6              \n"
      "b.lt        2f                            \n"
      "1:                                        \n"
      "ldp         q0, q5, [%[src0]], #32        \n"
      "ldp         q1, q6, [%[src1]], #32        \n"
      "ldp         q2, q7, [%[src2]], #32        \n"
      "uaddl       v3.4s, v0.4h, v1.4h           \n"
      "uaddl2      v4.4s, v0.8h, v1.8h           \n"
      "uaddw       v3.4s, v3.4s, v2.4h           \n"
      "uaddw2      v4.4s, v4.4s, v2.8h           \n"
      "uaddl       v16.4s, v5.4h, v6.4h          \n"
      "uaddl2      v17.4s, v5.8h, v6.8h          \n"
      "uaddw       v16.4s, v16.4s, v7.4h         \n"
      "uaddw2      v17.4s, v17.4s, v7.8h         \n"
      "tbl         v0.16b, {v3.16b, v4.16b}, v28.16b \n"
      "tbl         v1.16b, {v3.16b, v4.16b}, v29.16b \n"
      "tbl         v2.16b, {v3.16b, v4.16b}, v30.16b \n"
      "tbl         v5.16b, {v16.16b, v17.16b}, v28.16b \n"
      "tbl         v6.16b, {v16.16b, v17.16b}, v29.16b \n"
      "tbl         v7.16b, {v16.16b, v17.16b}, v30.16b \n"
      "add         v0.4s, v0.4s, v1.4s           \n"
      "add         v5.4s, v5.4s, v6.4s           \n"
      "add         v0.4s, v0.4s, v2.4s           \n"
      "add         v5.4s, v5.4s, v7.4s           \n"
      "mul         v0.4s, v0.4s, v31.4s          \n"
      "mul         v5.4s, v5.4s, v31.4s          \n"
      "shrn        v0.4h, v0.4s, #16             \n"
      "shrn2       v0.8h, v5.4s, #16             \n"
      "tbl         v0.16b, {v0.16b}, v27.16b     \n"
      "str         d0, [%[dst]], #8              \n"
      "st1         {v0.s}[2], [%[dst]], #4       \n"
      "subs        %w[w], %w[w], #6              \n"
      "b.ge        1b                            \n"
      "2:                                        \n"
      "adds        %w[w], %w[w], #6              \n"
      "b.le        99f                           \n"
      "ldr         q0, [%[src0]], #16            \n"
      "ldr         q1, [%[src1]], #16            \n"
      "ldr         q2, [%[src2]], #16            \n"
      "uaddl       v3.4s, v0.4h, v1.4h           \n"
      "uaddl2      v4.4s, v0.8h, v1.8h           \n"
      "uaddw       v3.4s, v3.4s, v2.4h           \n"
      "uaddw2      v4.4s, v4.4s, v2.8h           \n"
      "tbl         v0.16b, {v3.16b, v4.16b}, v28.16b \n"
      "tbl         v1.16b, {v3.16b, v4.16b}, v29.16b \n"
      "tbl         v2.16b, {v3.16b, v4.16b}, v30.16b \n"
      "add         v0.4s, v0.4s, v1.4s           \n"
      "add         v0.4s, v0.4s, v2.4s           \n"
      "mul         v0.4s, v0.4s, v31.4s          \n"
      "shrn        v0.4h, v0.4s, #16             \n"
      "str         s0, [%[dst]], #4              \n"
      "st1         {v0.h}[2], [%[dst]], #2       \n"
      "99:                                       \n"
      : [src0] "+r"(src_ptr), [src1] "+r"(src_ptr1), [src2] "+r"(src_ptr2),
        [dst] "+r"(dst_ptr), [w] "+r"(dst_width)
      : [tbl] "r"(kShuf38_16_Box), [pack6] "r"(&kShuf38_16_Pack6),
        [mul] "r"(kMult38_16_Div996)
      : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7", "v16",
        "v17", "v27", "v28", "v29", "v30", "v31");
}

void ScaleRowDown38_2_Box_16_NEON(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width) {
  const uint16_t* src_ptr1 = src_ptr + src_stride;
  asm volatile(
      "ld1         {v28.16b, v29.16b, v30.16b}, [%[tbl]] \n"
      "ldr         q27, [%[pack6]]               \n"
      "ldr         q31, [%[mul]]                 \n"
      "subs        %w[w], %w[w], #6              \n"
      "b.lt        2f                            \n"
      "1:                                        \n"
      "ldp         q0, q5, [%[src0]], #32        \n"
      "ldp         q1, q6, [%[src1]], #32        \n"
      "uaddl       v3.4s, v0.4h, v1.4h           \n"
      "uaddl2      v4.4s, v0.8h, v1.8h           \n"
      "uaddl       v16.4s, v5.4h, v6.4h          \n"
      "uaddl2      v17.4s, v5.8h, v6.8h          \n"
      "tbl         v0.16b, {v3.16b, v4.16b}, v28.16b \n"
      "tbl         v1.16b, {v3.16b, v4.16b}, v29.16b \n"
      "tbl         v2.16b, {v3.16b, v4.16b}, v30.16b \n"
      "tbl         v5.16b, {v16.16b, v17.16b}, v28.16b \n"
      "tbl         v6.16b, {v16.16b, v17.16b}, v29.16b \n"
      "tbl         v7.16b, {v16.16b, v17.16b}, v30.16b \n"
      "add         v0.4s, v0.4s, v1.4s           \n"
      "add         v5.4s, v5.4s, v6.4s           \n"
      "add         v0.4s, v0.4s, v2.4s           \n"
      "add         v5.4s, v5.4s, v7.4s           \n"
      "mul         v0.4s, v0.4s, v31.4s          \n"
      "mul         v5.4s, v5.4s, v31.4s          \n"
      "shrn        v0.4h, v0.4s, #16             \n"
      "shrn2       v0.8h, v5.4s, #16             \n"
      "tbl         v0.16b, {v0.16b}, v27.16b     \n"
      "str         d0, [%[dst]], #8              \n"
      "st1         {v0.s}[2], [%[dst]], #4       \n"
      "subs        %w[w], %w[w], #6              \n"
      "b.ge        1b                            \n"
      "2:                                        \n"
      "adds        %w[w], %w[w], #6              \n"
      "b.le        99f                           \n"
      "ldr         q0, [%[src0]], #16            \n"
      "ldr         q1, [%[src1]], #16            \n"
      "uaddl       v3.4s, v0.4h, v1.4h           \n"
      "uaddl2      v4.4s, v0.8h, v1.8h           \n"
      "tbl         v0.16b, {v3.16b, v4.16b}, v28.16b \n"
      "tbl         v1.16b, {v3.16b, v4.16b}, v29.16b \n"
      "tbl         v2.16b, {v3.16b, v4.16b}, v30.16b \n"
      "add         v0.4s, v0.4s, v1.4s           \n"
      "add         v0.4s, v0.4s, v2.4s           \n"
      "mul         v0.4s, v0.4s, v31.4s          \n"
      "shrn        v0.4h, v0.4s, #16             \n"
      "str         s0, [%[dst]], #4              \n"
      "st1         {v0.h}[2], [%[dst]], #2       \n"
      "99:                                       \n"
      : [src0] "+r"(src_ptr), [src1] "+r"(src_ptr1), [dst] "+r"(dst_ptr),
        [w] "+r"(dst_width)
      : [tbl] "r"(kShuf38_16_Box), [pack6] "r"(&kShuf38_16_Pack6),
        [mul] "r"(kMult38_16_Div664)
      : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7", "v16",
        "v17", "v27", "v28", "v29", "v30", "v31");
}

static const uint32_t kRamp0123[4] = {0, 1, 2, 3};
static const uint32_t kRamp4567[4] = {4, 5, 6, 7};
static const uint32_t kRamp89AB[4] = {8, 9, 10, 11};
static const uint32_t kRampCDEF[4] = {12, 13, 14, 15};
static const uvec8 kBytePair01 = {0, 1, 0, 1, 0, 1, 0, 1,
                                  0, 1, 0, 1, 0, 1, 0, 1};

void ScaleCols_NEON(uint8_t* dst_ptr,
                    const uint8_t* src_ptr,
                    int dst_width,
                    int x,
                    int dx) {
  int64_t x64 = x;
  int64_t dx64 = dx;
  int64_t x_last = x64 + (int64_t)(dst_width - 1) * dx64;
  if (dx > 0 && dx <= 0x20000 && x64 >= 0 && x_last <= 0x7fff0000LL &&
      dst_width >= 16) {
    int64_t max_base = (x_last >> 16) - 31;
    int64_t dx16 = dx64 * 16;
    int64_t base;
    const uint8_t* p;
    asm volatile(
        "dup         v24.4s, %w[x]                 \n"
        "dup         v25.4s, %w[x]                 \n"
        "dup         v26.4s, %w[x]                 \n"
        "dup         v27.4s, %w[x]                 \n"
        "dup         v30.4s, %w[dx]                \n"
        "ldr         q20, [%[r0]]                  \n"
        "ldr         q21, [%[r4]]                  \n"
        "ldr         q22, [%[r8]]                  \n"
        "ldr         q23, [%[r12]]                 \n"
        "mla         v24.4s, v20.4s, v30.4s        \n"
        "mla         v25.4s, v21.4s, v30.4s        \n"
        "mla         v26.4s, v22.4s, v30.4s        \n"
        "mla         v27.4s, v23.4s, v30.4s        \n"
        "shl         v30.4s, v30.4s, #4            \n"
        "1:                                        \n"
        "cmp         %w[w], #16                    \n"
        "b.lt        2f                            \n"
        "asr         %[base], %[x], #16            \n"
        "cmp         %[base], %[max_base]          \n"
        "b.gt        2f                            \n"
        "add         %[p], %[src], %[base]         \n"
        "ldp         q0, q1, [%[p]]                \n"
        "sshr        v2.4s, v24.4s, #16            \n"
        "sshr        v3.4s, v25.4s, #16            \n"
        "sshr        v4.4s, v26.4s, #16            \n"
        "sshr        v5.4s, v27.4s, #16            \n"
        "dup         v6.4s, v2.s[0]                \n"
        "sub         v2.4s, v2.4s, v6.4s           \n"
        "sub         v3.4s, v3.4s, v6.4s           \n"
        "sub         v4.4s, v4.4s, v6.4s           \n"
        "sub         v5.4s, v5.4s, v6.4s           \n"
        "uzp1        v2.8h, v2.8h, v3.8h           \n"
        "uzp1        v4.8h, v4.8h, v5.8h           \n"
        "uzp1        v2.16b, v2.16b, v4.16b        \n"
        "tbl         v2.16b, {v0.16b, v1.16b}, v2.16b \n"
        "str         q2, [%[dst]], #16             \n"
        "add         v24.4s, v24.4s, v30.4s        \n"
        "add         v25.4s, v25.4s, v30.4s        \n"
        "add         v26.4s, v26.4s, v30.4s        \n"
        "add         v27.4s, v27.4s, v30.4s        \n"
        "add         %[x], %[x], %[dx16]           \n"
        "sub         %w[w], %w[w], #16             \n"
        "b           1b                            \n"
        "2:                                        \n"
        : [dst] "+r"(dst_ptr), [w] "+r"(dst_width), [x] "+r"(x64),
          [base] "=&r"(base), [p] "=&r"(p)
        : [src] "r"(src_ptr), [dx] "r"(dx), [dx16] "r"(dx16),
          [max_base] "r"(max_base), [r0] "r"(kRamp0123), [r4] "r"(kRamp4567),
          [r8] "r"(kRamp89AB), [r12] "r"(kRampCDEF)
        : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v20",
          "v21", "v22", "v23", "v24", "v25", "v26", "v27", "v30");
  }
  int64_t t0, t1, t2, t3;
  asm volatile(
      "subs        %w[w], %w[w], #4              \n"
      "b.lt        2f                            \n"
      "1:                                        \n"
      "asr         %[t0], %[x], #16              \n"
      "add         %[x], %[x], %[dx]             \n"
      "asr         %[t1], %[x], #16              \n"
      "add         %[x], %[x], %[dx]             \n"
      "asr         %[t2], %[x], #16              \n"
      "add         %[x], %[x], %[dx]             \n"
      "asr         %[t3], %[x], #16              \n"
      "add         %[x], %[x], %[dx]             \n"
      "ldrb        %w[t0], [%[src], %[t0]]       \n"
      "ldrb        %w[t1], [%[src], %[t1]]       \n"
      "ldrb        %w[t2], [%[src], %[t2]]       \n"
      "ldrb        %w[t3], [%[src], %[t3]]       \n"
      "orr         %w[t0], %w[t0], %w[t1], lsl #8 \n"
      "orr         %w[t2], %w[t2], %w[t3], lsl #8 \n"
      "orr         %w[t0], %w[t0], %w[t2], lsl #16 \n"
      "str         %w[t0], [%[dst]], #4          \n"
      "subs        %w[w], %w[w], #4              \n"
      "b.ge        1b                            \n"
      "2:                                        \n"
      "adds        %w[w], %w[w], #4              \n"
      "b.le        99f                           \n"
      "3:                                        \n"
      "asr         %[t0], %[x], #16              \n"
      "ldrb        %w[t0], [%[src], %[t0]]       \n"
      "add         %[x], %[x], %[dx]             \n"
      "strb        %w[t0], [%[dst]], #1          \n"
      "subs        %w[w], %w[w], #1              \n"
      "b.gt        3b                            \n"
      "99:                                       \n"
      : [dst] "+r"(dst_ptr), [w] "+r"(dst_width), [x] "+r"(x64), [t0] "=&r"(t0),
        [t1] "=&r"(t1), [t2] "=&r"(t2), [t3] "=&r"(t3)
      : [src] "r"(src_ptr), [dx] "r"(dx64)
      : "memory", "cc");
}

void ScaleCols_16_NEON(uint16_t* dst_ptr,
                       const uint16_t* src_ptr,
                       int dst_width,
                       int x,
                       int dx) {
  int64_t x64 = x;
  int64_t dx64 = dx;
  int64_t x_last = x64 + (int64_t)(dst_width - 1) * dx64;
  if (dx > 0 && dx <= 0x20000 && x64 >= 0 && x_last <= 0x7fff0000LL &&
      dst_width >= 8) {
    int64_t max_base = (x_last >> 16) - 15;
    int64_t dx8 = dx64 * 8;
    int64_t base;
    const uint16_t* p;
    asm volatile(
        "dup         v28.4s, %w[x]                 \n"
        "dup         v29.4s, %w[x]                 \n"
        "dup         v30.4s, %w[dx]                \n"
        "ldr         q26, [%[r0]]                  \n"
        "ldr         q27, [%[r4]]                  \n"
        "ldr         q31, [%[pair01]]              \n"
        "mla         v28.4s, v26.4s, v30.4s        \n"
        "mla         v29.4s, v27.4s, v30.4s        \n"
        "shl         v30.4s, v30.4s, #3            \n"
        "1:                                        \n"
        "cmp         %w[w], #8                     \n"
        "b.lt        2f                            \n"
        "asr         %[base], %[x], #16            \n"
        "cmp         %[base], %[max_base]          \n"
        "b.gt        2f                            \n"
        "add         %[p], %[src], %[base], lsl #1 \n"
        "ldp         q0, q1, [%[p]]                \n"
        "sshr        v3.4s, v28.4s, #16            \n"
        "sshr        v4.4s, v29.4s, #16            \n"
        "dup         v2.4s, v3.s[0]                \n"
        "sub         v3.4s, v3.4s, v2.4s           \n"
        "sub         v4.4s, v4.4s, v2.4s           \n"
        "uzp1        v3.8h, v3.8h, v4.8h           \n"
        "shl         v3.8h, v3.8h, #1              \n"
        "xtn         v3.8b, v3.8h                  \n"
        "zip1        v3.16b, v3.16b, v3.16b        \n"
        "add         v3.16b, v3.16b, v31.16b       \n"
        "tbl         v3.16b, {v0.16b, v1.16b}, v3.16b \n"
        "str         q3, [%[dst]], #16             \n"
        "add         v28.4s, v28.4s, v30.4s        \n"
        "add         v29.4s, v29.4s, v30.4s        \n"
        "add         %[x], %[x], %[dx8]            \n"
        "sub         %w[w], %w[w], #8              \n"
        "b           1b                            \n"
        "2:                                        \n"
        : [dst] "+r"(dst_ptr), [w] "+r"(dst_width), [x] "+r"(x64),
          [base] "=&r"(base), [p] "=&r"(p)
        : [src] "r"(src_ptr), [dx] "r"(dx), [dx8] "r"(dx8),
          [max_base] "r"(max_base), [r0] "r"(kRamp0123), [r4] "r"(kRamp4567),
          [pair01] "r"(&kBytePair01)
        : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v26", "v27", "v28",
          "v29", "v30", "v31");
  }
  int64_t t0, t1, t2, t3;
  asm volatile(
      "subs        %w[w], %w[w], #4              \n"
      "b.lt        2f                            \n"
      "1:                                        \n"
      "asr         %[t0], %[x], #16              \n"
      "add         %[x], %[x], %[dx]             \n"
      "asr         %[t1], %[x], #16              \n"
      "add         %[x], %[x], %[dx]             \n"
      "asr         %[t2], %[x], #16              \n"
      "add         %[x], %[x], %[dx]             \n"
      "asr         %[t3], %[x], #16              \n"
      "add         %[x], %[x], %[dx]             \n"
      "ldrh        %w[t0], [%[src], %[t0], lsl #1] \n"
      "ldrh        %w[t1], [%[src], %[t1], lsl #1] \n"
      "ldrh        %w[t2], [%[src], %[t2], lsl #1] \n"
      "ldrh        %w[t3], [%[src], %[t3], lsl #1] \n"
      "orr         %[t0], %[t0], %[t1], lsl #16  \n"
      "orr         %[t2], %[t2], %[t3], lsl #16  \n"
      "orr         %[t0], %[t0], %[t2], lsl #32  \n"
      "str         %[t0], [%[dst]], #8           \n"
      "subs        %w[w], %w[w], #4              \n"
      "b.ge        1b                            \n"
      "2:                                        \n"
      "adds        %w[w], %w[w], #4              \n"
      "b.le        99f                           \n"
      "3:                                        \n"
      "asr         %[t0], %[x], #16              \n"
      "ldrh        %w[t0], [%[src], %[t0], lsl #1] \n"
      "add         %[x], %[x], %[dx]             \n"
      "strh        %w[t0], [%[dst]], #2          \n"
      "subs        %w[w], %w[w], #1              \n"
      "b.gt        3b                            \n"
      "99:                                       \n"
      : [dst] "+r"(dst_ptr), [w] "+r"(dst_width), [x] "+r"(x64), [t0] "=&r"(t0),
        [t1] "=&r"(t1), [t2] "=&r"(t2), [t3] "=&r"(t3)
      : [src] "r"(src_ptr), [dx] "r"(dx64)
      : "memory", "cc");
}

void ScaleColsUp2_NEON(uint8_t* dst_ptr,
                       const uint8_t* src_ptr,
                       int dst_width,
                       int x,
                       int dx) {
  int tmp;
  (void)x;
  (void)dx;
  asm volatile(
      "subs        %w[w], %w[w], #32             \n"
      "b.lt        2f                            \n"
      "1:                                        \n"
      "ldr         q0, [%[src]], #16             \n"
      "zip1        v1.16b, v0.16b, v0.16b        \n"
      "zip2        v2.16b, v0.16b, v0.16b        \n"
      "stp         q1, q2, [%[dst]], #32         \n"
      "subs        %w[w], %w[w], #32             \n"
      "b.ge        1b                            \n"
      "2:                                        \n"
      "adds        %w[w], %w[w], #32             \n"
      "b.le        99f                           \n"
      "subs        %w[w], %w[w], #2              \n"
      "b.lt        4f                            \n"
      "3:                                        \n"
      "ldrb        %w[tmp], [%[src]], #1         \n"
      "strb        %w[tmp], [%[dst]], #1         \n"
      "strb        %w[tmp], [%[dst]], #1         \n"
      "subs        %w[w], %w[w], #2              \n"
      "b.ge        3b                            \n"
      "4:                                        \n"
      "tst         %w[w], #1                     \n"
      "b.eq        99f                           \n"
      "ldrb        %w[tmp], [%[src]]             \n"
      "strb        %w[tmp], [%[dst]]             \n"
      "99:                                       \n"
      : [dst] "+r"(dst_ptr), [src] "+r"(src_ptr), [w] "+r"(dst_width),
        [tmp] "=&r"(tmp)
      :
      : "memory", "cc", "v0", "v1", "v2");
}

void ScaleColsUp2_16_NEON(uint16_t* dst_ptr,
                          const uint16_t* src_ptr,
                          int dst_width,
                          int x,
                          int dx) {
  int tmp;
  (void)x;
  (void)dx;
  asm volatile(
      "subs        %w[w], %w[w], #16             \n"
      "b.lt        2f                            \n"
      "1:                                        \n"
      "ldr         q0, [%[src]], #16             \n"
      "zip1        v1.8h, v0.8h, v0.8h           \n"
      "zip2        v2.8h, v0.8h, v0.8h           \n"
      "stp         q1, q2, [%[dst]], #32         \n"
      "subs        %w[w], %w[w], #16             \n"
      "b.ge        1b                            \n"
      "2:                                        \n"
      "adds        %w[w], %w[w], #16             \n"
      "b.le        99f                           \n"
      "subs        %w[w], %w[w], #2              \n"
      "b.lt        4f                            \n"
      "3:                                        \n"
      "ldrh        %w[tmp], [%[src]], #2         \n"
      "strh        %w[tmp], [%[dst]], #2         \n"
      "strh        %w[tmp], [%[dst]], #2         \n"
      "subs        %w[w], %w[w], #2              \n"
      "b.ge        3b                            \n"
      "4:                                        \n"
      "tst         %w[w], #1                     \n"
      "b.eq        99f                           \n"
      "ldrh        %w[tmp], [%[src]]             \n"
      "strh        %w[tmp], [%[dst]]             \n"
      "99:                                       \n"
      : [dst] "+r"(dst_ptr), [src] "+r"(src_ptr), [w] "+r"(dst_width),
        [tmp] "=&r"(tmp)
      :
      : "memory", "cc", "v0", "v1", "v2");
}

void ScaleARGBColsUp2_NEON(uint8_t* dst_argb,
                           const uint8_t* src_argb,
                           int dst_width,
                           int x,
                           int dx) {
  int tmp;
  (void)x;
  (void)dx;
  asm volatile(
      "subs        %w[w], %w[w], #8              \n"
      "b.lt        2f                            \n"
      "1:                                        \n"
      "ldr         q0, [%[src]], #16             \n"
      "zip1        v1.4s, v0.4s, v0.4s           \n"
      "zip2        v2.4s, v0.4s, v0.4s           \n"
      "stp         q1, q2, [%[dst]], #32         \n"
      "subs        %w[w], %w[w], #8              \n"
      "b.ge        1b                            \n"
      "2:                                        \n"
      "adds        %w[w], %w[w], #8              \n"
      "b.le        99f                           \n"
      "subs        %w[w], %w[w], #2              \n"
      "b.lt        4f                            \n"
      "3:                                        \n"
      "ldr         %w[tmp], [%[src]], #4         \n"
      "str         %w[tmp], [%[dst]], #4         \n"
      "str         %w[tmp], [%[dst]], #4         \n"
      "subs        %w[w], %w[w], #2              \n"
      "b.ge        3b                            \n"
      "4:                                        \n"
      "tst         %w[w], #1                     \n"
      "b.eq        99f                           \n"
      "ldr         %w[tmp], [%[src]]             \n"
      "str         %w[tmp], [%[dst]]             \n"
      "99:                                       \n"
      : [dst] "+r"(dst_argb), [src] "+r"(src_argb), [w] "+r"(dst_width),
        [tmp] "=&r"(tmp)
      :
      : "memory", "cc", "v0", "v1", "v2");
}

static const uint16_t kBoxMask8Neon[9][8] = {
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0xffff, 0, 0, 0, 0, 0, 0, 0},
    {0xffff, 0xffff, 0, 0, 0, 0, 0, 0},
    {0xffff, 0xffff, 0xffff, 0, 0, 0, 0, 0},
    {0xffff, 0xffff, 0xffff, 0xffff, 0, 0, 0, 0},
    {0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0, 0, 0},
    {0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0, 0},
    {0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0},
    {0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff},
};

static const uint32_t kRamp0123Neon[4] = {0, 1, 2, 3};

void ScaleAddCols3_NEON(int dst_width,
                        int scaleval,
                        const uint16_t* src_ptr,
                        uint8_t* dst_ptr) {
  asm volatile(
      "fmov        s7, %w[scaleval]              \n"
      "1:                                        \n"
      "ld3         {v0.8h, v1.8h, v2.8h}, [%[src]], #48 \n"
      "ld3         {v3.8h, v4.8h, v5.8h}, [%[src]], #48 \n"
      "subs        %w[w], %w[w], #16             \n"
      "add         v0.8h, v0.8h, v1.8h           \n"
      "add         v3.8h, v3.8h, v4.8h           \n"
      "add         v0.8h, v0.8h, v2.8h           \n"
      "add         v3.8h, v3.8h, v5.8h           \n"
      "umull       v1.4s, v0.4h, v7.h[0]         \n"
      "umull2      v0.4s, v0.8h, v7.h[0]         \n"
      "umull       v4.4s, v3.4h, v7.h[0]         \n"
      "umull2      v3.4s, v3.8h, v7.h[0]         \n"
      "uzp2        v0.8h, v1.8h, v0.8h           \n"
      "uzp2        v3.8h, v4.8h, v3.8h           \n"
      "uzp1        v0.16b, v0.16b, v3.16b        \n"
      "str         q0, [%[dst]], #16             \n"
      "b.gt        1b                            \n"
      : [src] "+r"(src_ptr), [dst] "+r"(dst_ptr), [w] "+r"(dst_width)
      : [scaleval] "r"(scaleval)
      : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v7");
}

void ScaleAddCols4_NEON(int dst_width,
                        int scaleval,
                        const uint16_t* src_ptr,
                        uint8_t* dst_ptr) {
  asm volatile(
      "fmov        s7, %w[scaleval]              \n"
      "1:                                        \n"
      "ldp         q0, q1, [%[src]], #32         \n"
      "ldp         q2, q3, [%[src]], #32         \n"
      "addp        v0.8h, v0.8h, v1.8h           \n"
      "addp        v2.8h, v2.8h, v3.8h           \n"
      "ldp         q4, q5, [%[src]], #32         \n"
      "ldp         q6, q16, [%[src]], #32        \n"
      "addp        v0.8h, v0.8h, v2.8h           \n"
      "addp        v4.8h, v4.8h, v5.8h           \n"
      "addp        v6.8h, v6.8h, v16.8h          \n"
      "subs        %w[w], %w[w], #16             \n"
      "addp        v4.8h, v4.8h, v6.8h           \n"
      "umull       v1.4s, v0.4h, v7.h[0]         \n"
      "umull2      v0.4s, v0.8h, v7.h[0]         \n"
      "umull       v5.4s, v4.4h, v7.h[0]         \n"
      "umull2      v4.4s, v4.8h, v7.h[0]         \n"
      "uzp2        v0.8h, v1.8h, v0.8h           \n"
      "uzp2        v4.8h, v5.8h, v4.8h           \n"
      "uzp1        v0.16b, v0.16b, v4.16b        \n"
      "str         q0, [%[dst]], #16             \n"
      "b.gt        1b                            \n"
      : [src] "+r"(src_ptr), [dst] "+r"(dst_ptr), [w] "+r"(dst_width)
      : [scaleval] "r"(scaleval)
      : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7", "v16");
}

void ScaleAddCols1_NEON(int dst_width,
                        int boxheight,
                        int x,
                        int dx,
                        const uint16_t* src_ptr,
                        uint8_t* dst_ptr) {
  int64_t boxwidth, cnt;
  uint64_t sum, t;
  uint32_t scaleval;
  asm volatile(
      "lsr         %w[bw], %w[dx], #16           \n"
      "mul         %w[sv], %w[bw], %w[bh]        \n"
      "mov         %w[t], #0x10000               \n"
      "udiv        %w[sv], %w[t], %w[sv]         \n"
      "lsr         %w[t], %w[x], #16             \n"
      "add         %[s], %[s], %[t], lsl #1      \n"
      "cmp         %w[bw], #8                    \n"
      "b.gt        5f                            \n"
      // 5 <= boxwidth <= 8 (4 px/iter masked, edge trimmed by _Any_).
      "add         %[t], %[tbl], %[bw], lsl #4   \n"
      "ldr         q6, [%[t]]                    \n"
      "fmov        s7, %w[sv]                    \n"
      "movz        %w[t], #0x0602                \n"
      "movk        %w[t], #0x0e0a, lsl #16       \n"
      "fmov        s5, %w[t]                     \n"
      "lsl         %[cnt], %[bw], #1             \n"
      "1:                                        \n"
      "ld1         {v0.8h}, [%[s]], %[cnt]       \n"
      "ld1         {v1.8h}, [%[s]], %[cnt]       \n"
      "ld1         {v2.8h}, [%[s]], %[cnt]       \n"
      "ld1         {v3.8h}, [%[s]], %[cnt]       \n"
      "and         v0.16b, v0.16b, v6.16b        \n"
      "and         v1.16b, v1.16b, v6.16b        \n"
      "and         v2.16b, v2.16b, v6.16b        \n"
      "and         v3.16b, v3.16b, v6.16b        \n"
      "addp        v0.8h, v0.8h, v1.8h           \n"
      "addp        v2.8h, v2.8h, v3.8h           \n"
      "addp        v0.8h, v0.8h, v2.8h           \n"
      "addp        v0.8h, v0.8h, v0.8h           \n"
      "umull       v0.4s, v0.4h, v7.h[0]         \n"
      "tbl         v0.8b, {v0.16b}, v5.8b        \n"
      "subs        %w[w], %w[w], #4              \n"
      "str         s0, [%[dst]], #4              \n"
      "b.gt        1b                            \n"
      "b           9f                            \n"
      // boxwidth >= 9 (8-word reduction + scalar tail per pixel).
      "5:                                        \n"
      "movi        v0.8h, #0                     \n"
      "mov         %w[cnt], %w[bw]               \n"
      "6:                                        \n"
      "ldr         q1, [%[s]], #16               \n"
      "add         v0.8h, v0.8h, v1.8h           \n"
      "sub         %w[cnt], %w[cnt], #8          \n"
      "cmp         %w[cnt], #8                   \n"
      "b.ge        6b                            \n"
      "addv        h0, v0.8h                     \n"
      "umov        %w[sum], v0.h[0]              \n"
      "cbz         %w[cnt], 8f                   \n"
      "7:                                        \n"
      "ldrh        %w[t], [%[s]], #2             \n"
      "add         %w[sum], %w[sum], %w[t]       \n"
      "subs        %w[cnt], %w[cnt], #1          \n"
      "b.gt        7b                            \n"
      "8:                                        \n"
      "mul         %w[sum], %w[sum], %w[sv]      \n"
      "lsr         %w[sum], %w[sum], #16         \n"
      "strb        %w[sum], [%[dst]], #1         \n"
      "subs        %w[w], %w[w], #1              \n"
      "b.gt        5b                            \n"
      "9:                                        \n"
      : [s] "+r"(src_ptr), [dst] "+r"(dst_ptr), [w] "+r"(dst_width),
        [bw] "=&r"(boxwidth), [cnt] "=&r"(cnt), [sum] "=&r"(sum), [t] "=&r"(t),
        [sv] "=&r"(scaleval)
      : [bh] "r"(boxheight), [x] "r"(x), [dx] "r"(dx), [tbl] "r"(kBoxMask8Neon)
      : "memory", "cc", "v0", "v1", "v2", "v3", "v5", "v6", "v7");
}

void ScaleAddCols2_NEON(int dst_width,
                        int boxheight,
                        int x,
                        int dx,
                        const uint16_t* src_ptr,
                        uint8_t* dst_ptr) {
  int64_t minboxwidth, x64, dx64, i0, i1, i2, i3;
  uint32_t s0, s1, sv, t;
  asm volatile(
      "mov         %w[x], %w[xin]                \n"
      "mov         %w[dx], %w[dxin]              \n"
      "lsr         %w[mb], %w[dx], #16           \n"
      "mul         %w[t], %w[mb], %w[bh]         \n"
      "mov         %w[sv], #0x10000              \n"
      "udiv        %w[s0], %w[sv], %w[t]         \n"
      "add         %w[t], %w[t], %w[bh]          \n"
      "udiv        %w[s1], %w[sv], %w[t]         \n"
      "cmp         %w[mb], #7                    \n"
      "b.gt        5f                            \n"
      "dup         v16.4s, %w[x]                 \n"
      "dup         v18.4s, %w[dx]                \n"
      "ldr         q17, [%[ramp]]                \n"
      "mla         v16.4s, v17.4s, v18.4s        \n"
      "shl         v19.4s, v18.4s, #2            \n"
      "dup         v20.4s, %w[mb]                \n"
      "dup         v23.4s, %w[s0]                \n"
      "dup         v24.4s, %w[s1]                \n"
      "movz        %w[t], #0x0602                \n"
      "movk        %w[t], #0x0e0a, lsl #16       \n"
      "fmov        s5, %w[t]                     \n"
      "add         %[i0], %[tbl], %[mb], lsl #4  \n"
      "cmp         %w[mb], #3                    \n"
      "b.gt        2f                            \n"
      // 2 <= minboxwidth <= 3 (4 px/iter, mask hi 32b only, uaddlp + tbl,
      // trimmed by _Any_).
      "add         %[i0], %[i0], #4              \n"
      "ld1r        {v21.4s}, [%[i0]]             \n"
      "add         %[i0], %[i0], #16             \n"
      "ld1r        {v22.4s}, [%[i0]]             \n"
      "1:                                        \n"
      "lsr         %[i0], %[x], #16              \n"
      "add         %[x], %[x], %[dx]             \n"
      "lsr         %[i1], %[x], #16              \n"
      "add         %[x], %[x], %[dx]             \n"
      "lsr         %[i2], %[x], #16              \n"
      "add         %[x], %[x], %[dx]             \n"
      "lsr         %[i3], %[x], #16              \n"
      "add         %[x], %[x], %[dx]             \n"
      "add         v2.4s, v16.4s, v18.4s         \n"
      "ushr        v3.4s, v16.4s, #16            \n"
      "ushr        v2.4s, v2.4s, #16             \n"
      "add         v16.4s, v16.4s, v19.4s        \n"
      "sub         v2.4s, v2.4s, v3.4s           \n"
      "cmgt        v2.4s, v2.4s, v20.4s          \n"
      "add         %[i0], %[src], %[i0], lsl #1  \n"
      "add         %[i1], %[src], %[i1], lsl #1  \n"
      "add         %[i2], %[src], %[i2], lsl #1  \n"
      "add         %[i3], %[src], %[i3], lsl #1  \n"
      "ldr         d0, [%[i0]]                   \n"
      "ldr         d4, [%[i1]]                   \n"
      "ldr         d1, [%[i2]]                   \n"
      "ldr         d6, [%[i3]]                   \n"
      "zip1        v0.2d, v0.2d, v4.2d           \n"
      "zip1        v1.2d, v1.2d, v6.2d           \n"
      "uzp1        v3.4s, v0.4s, v1.4s           \n"
      "uzp2        v1.4s, v0.4s, v1.4s           \n"
      "orr         v4.16b, v2.16b, v21.16b       \n"
      "and         v1.16b, v1.16b, v22.16b       \n"
      "and         v1.16b, v1.16b, v4.16b        \n"
      "add         v0.8h, v3.8h, v1.8h           \n"
      "uaddlp      v0.4s, v0.8h                  \n"
      "bsl         v2.16b, v24.16b, v23.16b      \n"
      "mul         v0.4s, v0.4s, v2.4s           \n"
      "tbl         v0.8b, {v0.16b}, v5.8b        \n"
      "subs        %w[w], %w[w], #4              \n"
      "str         s0, [%[dst]], #4              \n"
      "b.gt        1b                            \n"
      "b           9f                            \n"
      // 4 <= minboxwidth <= 7 (4 px/iter, mask hi 64b only, uaddlp + tbl,
      // trimmed by _Any_).
      "2:                                        \n"
      "add         %[i0], %[i0], #8              \n"
      "ld1r        {v21.2d}, [%[i0]]             \n"
      "add         %[i0], %[i0], #16             \n"
      "ld1r        {v22.2d}, [%[i0]]             \n"
      "3:                                        \n"
      "lsr         %[i0], %[x], #16              \n"
      "add         %[x], %[x], %[dx]             \n"
      "lsr         %[i1], %[x], #16              \n"
      "add         %[x], %[x], %[dx]             \n"
      "lsr         %[i2], %[x], #16              \n"
      "add         %[x], %[x], %[dx]             \n"
      "lsr         %[i3], %[x], #16              \n"
      "add         %[x], %[x], %[dx]             \n"
      "add         v25.4s, v16.4s, v18.4s        \n"
      "ushr        v26.4s, v16.4s, #16           \n"
      "ushr        v25.4s, v25.4s, #16           \n"
      "add         v16.4s, v16.4s, v19.4s        \n"
      "sub         v25.4s, v25.4s, v26.4s        \n"
      "cmgt        v25.4s, v25.4s, v20.4s        \n"
      "add         %[i0], %[src], %[i0], lsl #1  \n"
      "add         %[i1], %[src], %[i1], lsl #1  \n"
      "add         %[i2], %[src], %[i2], lsl #1  \n"
      "add         %[i3], %[src], %[i3], lsl #1  \n"
      "ldr         q0, [%[i0]]                   \n"
      "ldr         q1, [%[i1]]                   \n"
      "ldr         q2, [%[i2]]                   \n"
      "ldr         q3, [%[i3]]                   \n"
      "zip1        v4.2d, v0.2d, v1.2d           \n"
      "zip2        v0.2d, v0.2d, v1.2d           \n"
      "zip1        v6.2d, v2.2d, v3.2d           \n"
      "zip2        v2.2d, v2.2d, v3.2d           \n"
      "sxtl        v1.2d, v25.2s                 \n"
      "sxtl2       v3.2d, v25.4s                 \n"
      "bsl         v1.16b, v22.16b, v21.16b      \n"
      "bsl         v3.16b, v22.16b, v21.16b      \n"
      "and         v0.16b, v0.16b, v1.16b        \n"
      "and         v2.16b, v2.16b, v3.16b        \n"
      "add         v0.8h, v0.8h, v4.8h           \n"
      "add         v2.8h, v2.8h, v6.8h           \n"
      "addp        v0.8h, v0.8h, v2.8h           \n"
      "uaddlp      v0.4s, v0.8h                  \n"
      "bsl         v25.16b, v24.16b, v23.16b     \n"
      "mul         v0.4s, v0.4s, v25.4s          \n"
      "tbl         v0.8b, {v0.16b}, v5.8b        \n"
      "subs        %w[w], %w[w], #4              \n"
      "str         s0, [%[dst]], #4              \n"
      "b.gt        3b                            \n"
      "b           9f                            \n"
      // minboxwidth >= 8 (8-word reduction + scalar tail per pixel).
      "5:                                        \n"
      "lsr         %[i0], %[x], #16              \n"
      "add         %[x], %[x], %[dx]             \n"
      "lsr         %[i1], %[x], #16              \n"
      "sub         %[i1], %[i1], %[i0]           \n"
      "cmp         %w[i1], %w[mb]                \n"
      "csel        %w[sv], %w[s0], %w[s1], eq    \n"
      "add         %[i2], %[src], %[i0], lsl #1  \n"
      "movi        v0.8h, #0                     \n"
      "6:                                        \n"
      "ldr         q1, [%[i2]], #16              \n"
      "add         v0.8h, v0.8h, v1.8h           \n"
      "sub         %w[i1], %w[i1], #8            \n"
      "cmp         %w[i1], #8                    \n"
      "b.ge        6b                            \n"
      "addv        h0, v0.8h                     \n"
      "umov        %w[i3], v0.h[0]               \n"
      "cbz         %w[i1], 8f                    \n"
      "7:                                        \n"
      "ldrh        %w[t], [%[i2]], #2            \n"
      "add         %w[i3], %w[i3], %w[t]         \n"
      "subs        %w[i1], %w[i1], #1            \n"
      "b.gt        7b                            \n"
      "8:                                        \n"
      "mul         %w[i3], %w[i3], %w[sv]        \n"
      "lsr         %w[i3], %w[i3], #16           \n"
      "strb        %w[i3], [%[dst]], #1          \n"
      "subs        %w[w], %w[w], #1              \n"
      "b.gt        5b                            \n"
      "9:                                        \n"
      : [dst] "+r"(dst_ptr), [w] "+r"(dst_width), [x] "=&r"(x64),
        [dx] "=&r"(dx64), [mb] "=&r"(minboxwidth), [s0] "=&r"(s0),
        [s1] "=&r"(s1), [i0] "=&r"(i0), [i1] "=&r"(i1), [i2] "=&r"(i2),
        [i3] "=&r"(i3), [sv] "=&r"(sv), [t] "=&r"(t)
      : [src] "r"(src_ptr), [bh] "r"(boxheight), [xin] "r"(x), [dxin] "r"(dx),
        [ramp] "r"(kRamp0123Neon), [tbl] "r"(kBoxMask8Neon)
      : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v16", "v17",
        "v18", "v19", "v20", "v21", "v22", "v23", "v24", "v25", "v26");
}

void ScaleAddCols1_16_NEON(int dst_width,
                           int boxheight,
                           int x,
                           int dx,
                           const uint32_t* src_ptr,
                           uint16_t* dst_ptr) {
  int boxwidth = (dx >> 16) < 1 ? 1 : (dx >> 16);
  uint32_t scaleval = 65536u / (uint32_t)(boxwidth * boxheight);
  const uint32_t* s = src_ptr + (x >> 16);
  int cnt;
  uint32_t sum, t, t2;
  asm volatile(
      "cmp         %w[w], #0                     \n"
      "b.le        99f                           \n"
      "cmp         %w[bw], #3                    \n"
      "b.ne        3f                            \n"
      "fmov        s3, %w[sv]                    \n"
      "subs        %w[w], %w[w], #16             \n"
      "b.lt        15f                           \n"
      "1:                                        \n"
      "ld3         {v0.4s, v1.4s, v2.4s}, [%[s]], #48 \n"
      "ld3         {v4.4s, v5.4s, v6.4s}, [%[s]], #48 \n"
      "ld3         {v16.4s, v17.4s, v18.4s}, [%[s]], #48 \n"
      "ld3         {v19.4s, v20.4s, v21.4s}, [%[s]], #48 \n"
      "add         v0.4s, v0.4s, v1.4s           \n"
      "add         v4.4s, v4.4s, v5.4s           \n"
      "add         v16.4s, v16.4s, v17.4s        \n"
      "add         v19.4s, v19.4s, v20.4s        \n"
      "add         v0.4s, v0.4s, v2.4s           \n"
      "add         v4.4s, v4.4s, v6.4s           \n"
      "add         v16.4s, v16.4s, v18.4s        \n"
      "add         v19.4s, v19.4s, v21.4s        \n"
      "mul         v0.4s, v0.4s, v3.s[0]         \n"
      "mul         v4.4s, v4.4s, v3.s[0]         \n"
      "mul         v16.4s, v16.4s, v3.s[0]       \n"
      "mul         v19.4s, v19.4s, v3.s[0]       \n"
      "uzp2        v0.8h, v0.8h, v4.8h           \n"
      "uzp2        v16.8h, v16.8h, v19.8h        \n"
      "stp         q0, q16, [%[dst]], #32        \n"
      "subs        %w[w], %w[w], #16             \n"
      "b.ge        1b                            \n"
      "15:                                       \n"
      "adds        %w[w], %w[w], #16             \n"
      "b.le        99f                           \n"
      "subs        %w[w], %w[w], #4              \n"
      "b.lt        2f                            \n"
      "16:                                       \n"
      "ld3         {v0.4s, v1.4s, v2.4s}, [%[s]], #48 \n"
      "add         v0.4s, v0.4s, v1.4s           \n"
      "add         v0.4s, v0.4s, v2.4s           \n"
      "mul         v0.4s, v0.4s, v3.s[0]         \n"
      "shrn        v0.4h, v0.4s, #16             \n"
      "str         d0, [%[dst]], #8              \n"
      "subs        %w[w], %w[w], #4              \n"
      "b.ge        16b                           \n"
      "2:                                        \n"
      "adds        %w[w], %w[w], #4              \n"
      "b.le        99f                           \n"
      "3:                                        \n"
      "mov         %w[sum], #0                   \n"
      "mov         %w[cnt], %w[bw]               \n"
      "cmp         %w[cnt], #8                   \n"
      "b.lt        5f                            \n"
      "movi        v0.4s, #0                     \n"
      "4:                                        \n"
      "ldp         q1, q2, [%[s]], #32           \n"
      "add         v0.4s, v0.4s, v1.4s           \n"
      "add         v0.4s, v0.4s, v2.4s           \n"
      "sub         %w[cnt], %w[cnt], #8          \n"
      "cmp         %w[cnt], #8                   \n"
      "b.ge        4b                            \n"
      "addv        s0, v0.4s                     \n"
      "fmov        %w[sum], s0                   \n"
      "5:                                        \n"
      "subs        %w[cnt], %w[cnt], #2          \n"
      "b.lt        6f                            \n"
      "51:                                       \n"
      "ldp         %w[t], %w[t2], [%[s]], #8     \n"
      "add         %w[sum], %w[sum], %w[t]       \n"
      "add         %w[sum], %w[sum], %w[t2]      \n"
      "subs        %w[cnt], %w[cnt], #2          \n"
      "b.ge        51b                           \n"
      "6:                                        \n"
      "adds        %w[cnt], %w[cnt], #2          \n"
      "b.le        7f                            \n"
      "ldr         %w[t], [%[s]], #4             \n"
      "add         %w[sum], %w[sum], %w[t]       \n"
      "7:                                        \n"
      "mul         %w[sum], %w[sum], %w[sv]      \n"
      "lsr         %w[sum], %w[sum], #16         \n"
      "strh        %w[sum], [%[dst]], #2         \n"
      "subs        %w[w], %w[w], #1              \n"
      "b.gt        3b                            \n"
      "99:                                       \n"
      : [s] "+r"(s), [dst] "+r"(dst_ptr), [w] "+r"(dst_width), [cnt] "=&r"(cnt),
        [sum] "=&r"(sum), [t] "=&r"(t), [t2] "=&r"(t2)
      : [bw] "r"(boxwidth), [sv] "r"(scaleval)
      : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v16", "v17",
        "v18", "v19", "v20", "v21");
}

void ScaleAddCols2_16_NEON(int dst_width,
                           int boxheight,
                           int x,
                           int dx,
                           const uint32_t* src_ptr,
                           uint16_t* dst_ptr) {
  int minboxwidth = dx >> 16;
  int w0 = minboxwidth < 1 ? 1 : minboxwidth;
  int w1 = (minboxwidth + 1) < 1 ? 1 : (minboxwidth + 1);
  uint32_t scale0 = 65536u / (uint32_t)(w0 * boxheight);
  uint32_t scale1 = 65536u / (uint32_t)(w1 * boxheight);
  const uint32_t* s;
  int ix, bw, cnt;
  uint32_t sum, sv, t, t2;
  asm volatile(
      "cmp         %w[w], #0                     \n"
      "b.le        99f                           \n"
      "1:                                        \n"
      "asr         %w[ix], %w[x], #16            \n"
      "add         %w[x], %w[x], %w[dx]          \n"
      "asr         %w[bw], %w[x], #16            \n"
      "sub         %w[bw], %w[bw], %w[ix]        \n"
      "cmp         %w[bw], #1                    \n"
      "b.ge        2f                            \n"
      "mov         %w[bw], #1                    \n"
      "2:                                        \n"
      "cmp         %w[bw], %w[minbw]             \n"
      "csel        %w[sv], %w[s0], %w[s1], eq    \n"
      "add         %[s], %[src], %w[ix], sxtw #2 \n"
      "mov         %w[sum], #0                   \n"
      "mov         %w[cnt], %w[bw]               \n"
      "cmp         %w[cnt], #8                   \n"
      "b.lt        4f                            \n"
      "movi        v0.4s, #0                     \n"
      "3:                                        \n"
      "ldp         q1, q2, [%[s]], #32           \n"
      "add         v0.4s, v0.4s, v1.4s           \n"
      "add         v0.4s, v0.4s, v2.4s           \n"
      "sub         %w[cnt], %w[cnt], #8          \n"
      "cmp         %w[cnt], #8                   \n"
      "b.ge        3b                            \n"
      "addv        s0, v0.4s                     \n"
      "fmov        %w[sum], s0                   \n"
      "4:                                        \n"
      "subs        %w[cnt], %w[cnt], #2          \n"
      "b.lt        5f                            \n"
      "41:                                       \n"
      "ldp         %w[t], %w[t2], [%[s]], #8     \n"
      "add         %w[sum], %w[sum], %w[t]       \n"
      "add         %w[sum], %w[sum], %w[t2]      \n"
      "subs        %w[cnt], %w[cnt], #2          \n"
      "b.ge        41b                           \n"
      "5:                                        \n"
      "adds        %w[cnt], %w[cnt], #2          \n"
      "b.le        6f                            \n"
      "ldr         %w[t], [%[s]], #4             \n"
      "add         %w[sum], %w[sum], %w[t]       \n"
      "6:                                        \n"
      "mul         %w[sum], %w[sum], %w[sv]      \n"
      "lsr         %w[sum], %w[sum], #16         \n"
      "strh        %w[sum], [%[dst]], #2         \n"
      "subs        %w[w], %w[w], #1              \n"
      "b.gt        1b                            \n"
      "99:                                       \n"
      : [dst] "+r"(dst_ptr), [w] "+r"(dst_width), [x] "+r"(x), [s] "=&r"(s),
        [ix] "=&r"(ix), [bw] "=&r"(bw), [cnt] "=&r"(cnt), [sum] "=&r"(sum),
        [sv] "=&r"(sv), [t] "=&r"(t), [t2] "=&r"(t2)
      : [src] "r"(src_ptr), [dx] "r"(dx), [minbw] "r"(minboxwidth),
        [s0] "r"(scale0), [s1] "r"(scale1)
      : "memory", "cc", "v0", "v1", "v2");
}

void ScaleAddCols_Large_NEON(int dst_width,
                             int boxheight,
                             int x,
                             int dx,
                             int channels,
                             const uint32_t* src_ptr,
                             uint8_t* dst_ptr) {
  assert(channels == 1 || channels == 2);
  uint64_t ux = (uint32_t)x;
  uint64_t udx = (uint32_t)dx;
  uint64_t bh = (uint64_t)boxheight;
  uintptr_t p;
  int64_t bw;
  uint64_t area, sum0, sum1, t0, t1;
  asm volatile(
      "cmp         %w[ch], #1                    \n"
      "b.ne        20f                           \n"

      // channels == 1
      "10:                                       \n"
      "lsr         %[p], %[ux], #16              \n"
      "add         %[ux], %[ux], %[udx]          \n"
      "lsr         %[bw], %[ux], #16             \n"
      "sub         %[bw], %[bw], %[p]            \n"
      "cmp         %[bw], #1                     \n"
      "csinc       %[bw], %[bw], xzr, ge         \n"
      "mul         %[area], %[bw], %[bh]         \n"
      "add         %[p], %[src], %[p], lsl #2    \n"
      "movi        v0.16b, #0                    \n"
      "subs        %w[bw], %w[bw], #4            \n"
      "b.lt        12f                           \n"
      "11:                                       \n"
      "ldr         q1, [%[p]], #16               \n"
      "uadalp      v0.2d, v1.4s                  \n"
      "subs        %w[bw], %w[bw], #4            \n"
      "b.ge        11b                           \n"
      "12:                                       \n"
      "addp        d0, v0.2d                     \n"
      "fmov        %[sum0], d0                   \n"
      "adds        %w[bw], %w[bw], #4            \n"
      "b.le        14f                           \n"
      "13:                                       \n"
      "ldr         %w[t0], [%[p]], #4            \n"
      "add         %[sum0], %[sum0], %[t0]       \n"
      "subs        %w[bw], %w[bw], #1            \n"
      "b.gt        13b                           \n"
      "14:                                       \n"
      "add         %[sum0], %[sum0], %[area], lsr #1 \n"
      "udiv        %[sum0], %[sum0], %[area]     \n"
      "strb        %w[sum0], [%[dst]], #1        \n"
      "subs        %w[w], %w[w], #1              \n"
      "b.gt        10b                           \n"
      "b           99f                           \n"

      // channels == 2 (interleaved UV)
      "20:                                       \n"
      "lsr         %[p], %[ux], #16              \n"
      "add         %[ux], %[ux], %[udx]          \n"
      "lsr         %[bw], %[ux], #16             \n"
      "sub         %[bw], %[bw], %[p]            \n"
      "cmp         %[bw], #1                     \n"
      "csinc       %[bw], %[bw], xzr, ge         \n"
      "mul         %[area], %[bw], %[bh]         \n"
      "add         %[p], %[src], %[p], lsl #3    \n"
      "movi        v0.16b, #0                    \n"
      "subs        %w[bw], %w[bw], #2            \n"
      "b.lt        22f                           \n"
      "21:                                       \n"
      "ldr         q1, [%[p]], #16               \n"
      "uaddw       v0.2d, v0.2d, v1.2s           \n"
      "uaddw2      v0.2d, v0.2d, v1.4s           \n"
      "subs        %w[bw], %w[bw], #2            \n"
      "b.ge        21b                           \n"
      "22:                                       \n"
      "fmov        %[sum0], d0                   \n"
      "mov         %[sum1], v0.d[1]              \n"
      "adds        %w[bw], %w[bw], #2            \n"
      "b.le        23f                           \n"
      "ldp         %w[t0], %w[t1], [%[p]]        \n"
      "add         %[sum0], %[sum0], %[t0]       \n"
      "add         %[sum1], %[sum1], %[t1]       \n"
      "23:                                       \n"
      "add         %[sum0], %[sum0], %[area], lsr #1 \n"
      "udiv        %[sum0], %[sum0], %[area]     \n"
      "add         %[sum1], %[sum1], %[area], lsr #1 \n"
      "udiv        %[sum1], %[sum1], %[area]     \n"
      "strb        %w[sum0], [%[dst]], #1        \n"
      "strb        %w[sum1], [%[dst]], #1        \n"
      "subs        %w[w], %w[w], #1              \n"
      "b.gt        20b                           \n"

      "99:                                       \n"
      : [dst] "+r"(dst_ptr), [w] "+r"(dst_width), [ux] "+r"(ux), [p] "=&r"(p),
        [bw] "=&r"(bw), [area] "=&r"(area), [sum0] "=&r"(sum0),
        [sum1] "=&r"(sum1), [t0] "=&r"(t0), [t1] "=&r"(t1)
      : [src] "r"(src_ptr), [udx] "r"(udx), [bh] "r"(bh), [ch] "r"(channels)
      : "memory", "cc", "v0", "v1");
}

void ScaleAddCols_Large_16_NEON(int dst_width,
                                int boxheight,
                                int x,
                                int dx,
                                int channels,
                                const uint32_t* src_ptr,
                                uint16_t* dst_ptr) {
  assert(channels == 1 || channels == 2);
  uint64_t ux = (uint32_t)x;
  uint64_t udx = (uint32_t)dx;
  uint64_t bh = (uint64_t)boxheight;
  uintptr_t p;
  int64_t bw;
  uint64_t area, sum0, sum1, t0, t1;
  asm volatile(
      "cmp         %w[ch], #1                    \n"
      "b.ne        20f                           \n"

      // channels == 1
      "10:                                       \n"
      "lsr         %[p], %[ux], #16              \n"
      "add         %[ux], %[ux], %[udx]          \n"
      "lsr         %[bw], %[ux], #16             \n"
      "sub         %[bw], %[bw], %[p]            \n"
      "cmp         %[bw], #1                     \n"
      "csinc       %[bw], %[bw], xzr, ge         \n"
      "mul         %[area], %[bw], %[bh]         \n"
      "add         %[p], %[src], %[p], lsl #2    \n"
      "movi        v0.16b, #0                    \n"
      "subs        %w[bw], %w[bw], #4            \n"
      "b.lt        12f                           \n"
      "11:                                       \n"
      "ldr         q1, [%[p]], #16               \n"
      "uadalp      v0.2d, v1.4s                  \n"
      "subs        %w[bw], %w[bw], #4            \n"
      "b.ge        11b                           \n"
      "12:                                       \n"
      "addp        d0, v0.2d                     \n"
      "fmov        %[sum0], d0                   \n"
      "adds        %w[bw], %w[bw], #4            \n"
      "b.le        14f                           \n"
      "13:                                       \n"
      "ldr         %w[t0], [%[p]], #4            \n"
      "add         %[sum0], %[sum0], %[t0]       \n"
      "subs        %w[bw], %w[bw], #1            \n"
      "b.gt        13b                           \n"
      "14:                                       \n"
      "add         %[sum0], %[sum0], %[area], lsr #1 \n"
      "udiv        %[sum0], %[sum0], %[area]     \n"
      "strh        %w[sum0], [%[dst]], #2        \n"
      "subs        %w[w], %w[w], #1              \n"
      "b.gt        10b                           \n"
      "b           99f                           \n"

      // channels == 2 (interleaved UV)
      "20:                                       \n"
      "lsr         %[p], %[ux], #16              \n"
      "add         %[ux], %[ux], %[udx]          \n"
      "lsr         %[bw], %[ux], #16             \n"
      "sub         %[bw], %[bw], %[p]            \n"
      "cmp         %[bw], #1                     \n"
      "csinc       %[bw], %[bw], xzr, ge         \n"
      "mul         %[area], %[bw], %[bh]         \n"
      "add         %[p], %[src], %[p], lsl #3    \n"
      "movi        v0.16b, #0                    \n"
      "subs        %w[bw], %w[bw], #2            \n"
      "b.lt        22f                           \n"
      "21:                                       \n"
      "ldr         q1, [%[p]], #16               \n"
      "uaddw       v0.2d, v0.2d, v1.2s           \n"
      "uaddw2      v0.2d, v0.2d, v1.4s           \n"
      "subs        %w[bw], %w[bw], #2            \n"
      "b.ge        21b                           \n"
      "22:                                       \n"
      "fmov        %[sum0], d0                   \n"
      "mov         %[sum1], v0.d[1]              \n"
      "adds        %w[bw], %w[bw], #2            \n"
      "b.le        23f                           \n"
      "ldp         %w[t0], %w[t1], [%[p]]        \n"
      "add         %[sum0], %[sum0], %[t0]       \n"
      "add         %[sum1], %[sum1], %[t1]       \n"
      "23:                                       \n"
      "add         %[sum0], %[sum0], %[area], lsr #1 \n"
      "udiv        %[sum0], %[sum0], %[area]     \n"
      "add         %[sum1], %[sum1], %[area], lsr #1 \n"
      "udiv        %[sum1], %[sum1], %[area]     \n"
      "strh        %w[sum0], [%[dst]], #2        \n"
      "strh        %w[sum1], [%[dst]], #2        \n"
      "subs        %w[w], %w[w], #1              \n"
      "b.gt        20b                           \n"

      "99:                                       \n"
      : [dst] "+r"(dst_ptr), [w] "+r"(dst_width), [ux] "+r"(ux), [p] "=&r"(p),
        [bw] "=&r"(bw), [area] "=&r"(area), [sum0] "=&r"(sum0),
        [sum1] "=&r"(sum1), [t0] "=&r"(t0), [t1] "=&r"(t1)
      : [src] "r"(src_ptr), [udx] "r"(udx), [bh] "r"(bh), [ch] "r"(channels)
      : "memory", "cc", "v0", "v1");
}

void ScaleUVRowDownEvenBox_NEON(const uint8_t* src_uv,
                                ptrdiff_t src_stride,
                                int src_stepx,
                                uint8_t* dst_uv,
                                int dst_width) {
  const uint8_t* src_uv1 = src_uv + src_stride;
  asm volatile(
      "1:                                        \n"
      "ld1         {v0.s}[0], [%[src0]], %[step] \n"
      "ld1         {v1.s}[0], [%[src1]], %[step] \n"
      "ld1         {v0.s}[1], [%[src0]], %[step] \n"
      "ld1         {v1.s}[1], [%[src1]], %[step] \n"
      "ld1         {v0.s}[2], [%[src0]], %[step] \n"
      "ld1         {v1.s}[2], [%[src1]], %[step] \n"
      "ld1         {v0.s}[3], [%[src0]], %[step] \n"
      "ld1         {v1.s}[3], [%[src1]], %[step] \n"
      "uaddl       v2.8h, v0.8b, v1.8b           \n"
      "uaddl2      v3.8h, v0.16b, v1.16b         \n"
      // Each 16-bit lane is <= 510 (sum <= 1020), so addp.4s cannot carry.
      "addp        v0.4s, v2.4s, v3.4s           \n"
      "rshrn       v0.8b, v0.8h, #2              \n"
      "str         d0, [%[dst]], #8              \n"
      "subs        %w[w], %w[w], #4              \n"
      "b.gt        1b                            \n"
      : [src0] "+r"(src_uv), [src1] "+r"(src_uv1), [dst] "+r"(dst_uv),
        [w] "+r"(dst_width)
      : [step] "r"((int64_t)src_stepx * 2)
      : "memory", "cc", "v0", "v1", "v2", "v3");
}

void ScaleARGBRowDown4Box_NEON(const uint8_t* src_argb,
                               ptrdiff_t src_stride,
                               uint8_t* dst_argb,
                               int dst_width) {
  const uint8_t* src1 = src_argb + src_stride;
  const uint8_t* src2 = src1 + src_stride;
  const uint8_t* src3 = src2 + src_stride;
  asm volatile(
      "subs        %w[w], %w[w], #4              \n"
      "b.lt        2f                            \n"
      "1:                                        \n"
      // First 2 dst ARGB pixels (32 bytes/row)
      "ldp         q0, q4, [%[src0]], #32        \n"
      "ldp         q1, q5, [%[src1]], #32        \n"
      "ldp         q2, q6, [%[src2]], #32        \n"
      "ldp         q3, q7, [%[src3]], #32        \n"
      "uaddl       v16.8h, v0.8b, v1.8b          \n"
      "uaddl2      v17.8h, v0.16b, v1.16b        \n"
      "uaddl       v18.8h, v2.8b, v3.8b          \n"
      "uaddl2      v19.8h, v2.16b, v3.16b        \n"
      "uaddl       v20.8h, v4.8b, v5.8b          \n"
      "uaddl2      v21.8h, v4.16b, v5.16b        \n"
      "uaddl       v22.8h, v6.8b, v7.8b          \n"
      "uaddl2      v23.8h, v6.16b, v7.16b        \n"
      "add         v16.8h, v16.8h, v17.8h        \n"
      "add         v18.8h, v18.8h, v19.8h        \n"
      "add         v20.8h, v20.8h, v21.8h        \n"
      "add         v22.8h, v22.8h, v23.8h        \n"
      "add         v16.8h, v16.8h, v18.8h        \n"
      "add         v20.8h, v20.8h, v22.8h        \n"
      // Each 16-bit lane is <= 2040 (sum <= 4080), so addp.2d cannot carry.
      "addp        v24.2d, v16.2d, v20.2d        \n"
      // Second 2 dst ARGB pixels (next 32 bytes/row -> full 64B cache line)
      "ldp         q0, q4, [%[src0]], #32        \n"
      "ldp         q1, q5, [%[src1]], #32        \n"
      "ldp         q2, q6, [%[src2]], #32        \n"
      "ldp         q3, q7, [%[src3]], #32        \n"
      "prfm        pldl1keep, [%[src0], 448]     \n"
      "uaddl       v16.8h, v0.8b, v1.8b          \n"
      "uaddl2      v17.8h, v0.16b, v1.16b        \n"
      "prfm        pldl1keep, [%[src1], 448]     \n"
      "uaddl       v18.8h, v2.8b, v3.8b          \n"
      "uaddl2      v19.8h, v2.16b, v3.16b        \n"
      "prfm        pldl1keep, [%[src2], 448]     \n"
      "uaddl       v20.8h, v4.8b, v5.8b          \n"
      "uaddl2      v21.8h, v4.16b, v5.16b        \n"
      "prfm        pldl1keep, [%[src3], 448]     \n"
      "uaddl       v22.8h, v6.8b, v7.8b          \n"
      "uaddl2      v23.8h, v6.16b, v7.16b        \n"
      "add         v16.8h, v16.8h, v17.8h        \n"
      "add         v18.8h, v18.8h, v19.8h        \n"
      "add         v20.8h, v20.8h, v21.8h        \n"
      "add         v22.8h, v22.8h, v23.8h        \n"
      "add         v16.8h, v16.8h, v18.8h        \n"
      "add         v20.8h, v20.8h, v22.8h        \n"
      "addp        v0.2d, v16.2d, v20.2d         \n"
      "rshrn       v24.8b, v24.8h, #4            \n"
      "rshrn2      v24.16b, v0.8h, #4            \n"
      "subs        %w[w], %w[w], #4              \n"
      "str         q24, [%[dst]], #16            \n"
      "b.ge        1b                            \n"
      "2:                                        \n"
      "adds        %w[w], %w[w], #2              \n"
      "b.lt        3f                            \n"
      "ldp         q0, q4, [%[src0]], #32        \n"
      "ldp         q1, q5, [%[src1]], #32        \n"
      "ldp         q2, q6, [%[src2]], #32        \n"
      "ldp         q3, q7, [%[src3]], #32        \n"
      "uaddl       v16.8h, v0.8b, v1.8b          \n"
      "uaddl2      v17.8h, v0.16b, v1.16b        \n"
      "uaddl       v18.8h, v2.8b, v3.8b          \n"
      "uaddl2      v19.8h, v2.16b, v3.16b        \n"
      "uaddl       v20.8h, v4.8b, v5.8b          \n"
      "uaddl2      v21.8h, v4.16b, v5.16b        \n"
      "uaddl       v22.8h, v6.8b, v7.8b          \n"
      "uaddl2      v23.8h, v6.16b, v7.16b        \n"
      "add         v16.8h, v16.8h, v17.8h        \n"
      "add         v18.8h, v18.8h, v19.8h        \n"
      "add         v20.8h, v20.8h, v21.8h        \n"
      "add         v22.8h, v22.8h, v23.8h        \n"
      "add         v16.8h, v16.8h, v18.8h        \n"
      "add         v20.8h, v20.8h, v22.8h        \n"
      "addp        v0.2d, v16.2d, v20.2d         \n"
      "rshrn       v0.8b, v0.8h, #4              \n"
      "str         d0, [%[dst]], #8              \n"
      "3:                                        \n"
      : [src0] "+r"(src_argb), [src1] "+r"(src1), [src2] "+r"(src2),
        [src3] "+r"(src3), [dst] "+r"(dst_argb), [w] "+r"(dst_width)
      :
      : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7", "v16",
        "v17", "v18", "v19", "v20", "v21", "v22", "v23", "v24");
}

void ScaleUVRowDown4Box_NEON(const uint8_t* src_uv,
                             ptrdiff_t src_stride,
                             uint8_t* dst_uv,
                             int dst_width) {
  const uint8_t* src1 = src_uv + src_stride;
  const uint8_t* src2 = src1 + src_stride;
  const uint8_t* src3 = src2 + src_stride;
  asm volatile(
      "1:                                        \n"
      // First 4 UV boxes (32 bytes/row)
      "ld2         {v0.16b, v1.16b}, [%[src0]], #32 \n"
      "ld2         {v2.16b, v3.16b}, [%[src1]], #32 \n"
      "uaddlp      v16.8h, v0.16b                \n"
      "uaddlp      v17.8h, v1.16b                \n"
      "uadalp      v16.8h, v2.16b                \n"
      "uadalp      v17.8h, v3.16b                \n"
      "ld2         {v0.16b, v1.16b}, [%[src2]], #32 \n"
      "ld2         {v2.16b, v3.16b}, [%[src3]], #32 \n"
      "uadalp      v16.8h, v0.16b                \n"
      "uadalp      v17.8h, v1.16b                \n"
      "uadalp      v16.8h, v2.16b                \n"
      "uadalp      v17.8h, v3.16b                \n"
      // Second 4 UV boxes (32 bytes/row)
      "ld2         {v0.16b, v1.16b}, [%[src0]], #32 \n"
      "ld2         {v2.16b, v3.16b}, [%[src1]], #32 \n"
      "uaddlp      v18.8h, v0.16b                \n"
      "uaddlp      v19.8h, v1.16b                \n"
      "uadalp      v18.8h, v2.16b                \n"
      "uadalp      v19.8h, v3.16b                \n"
      "ld2         {v0.16b, v1.16b}, [%[src2]], #32 \n"
      "ld2         {v2.16b, v3.16b}, [%[src3]], #32 \n"
      "subs        %w[w], %w[w], #8              \n"
      "prfm        pldl1keep, [%[src0], 448]     \n"
      "uadalp      v18.8h, v0.16b                \n"
      "prfm        pldl1keep, [%[src1], 448]     \n"
      "uadalp      v19.8h, v1.16b                \n"
      "prfm        pldl1keep, [%[src2], 448]     \n"
      "uadalp      v18.8h, v2.16b                \n"
      "prfm        pldl1keep, [%[src3], 448]     \n"
      "uadalp      v19.8h, v3.16b                \n"
      // Horizontal pair add + round >> 4 + interleave UV.
      "addp        v16.8h, v16.8h, v18.8h        \n"
      "addp        v17.8h, v17.8h, v19.8h        \n"
      "rshrn       v16.8b, v16.8h, #4            \n"
      "rshrn       v17.8b, v17.8h, #4            \n"
      "zip1        v0.16b, v16.16b, v17.16b      \n"
      "str         q0, [%[dst]], #16             \n"
      "b.gt        1b                            \n"
      : [src0] "+r"(src_uv), [src1] "+r"(src1), [src2] "+r"(src2),
        [src3] "+r"(src3), [dst] "+r"(dst_uv), [w] "+r"(dst_width)
      :
      : "memory", "cc", "v0", "v1", "v2", "v3", "v16", "v17", "v18", "v19");
}

void ScaleUVRowDown4Box_16_NEON(const uint16_t* src_uv,
                                ptrdiff_t src_stride,
                                uint16_t* dst_uv,
                                int dst_width) {
  const uint16_t* src1 = src_uv + src_stride;
  const uint16_t* src2 = src1 + src_stride;
  const uint16_t* src3 = src2 + src_stride;
  asm volatile(
      "1:                                        \n"
      // First 2 UV_16 boxes (32 bytes/row)
      "ld2         {v0.8h, v1.8h}, [%[src0]], #32 \n"
      "ld2         {v2.8h, v3.8h}, [%[src1]], #32 \n"
      "uaddlp      v16.4s, v0.8h                 \n"
      "uaddlp      v17.4s, v1.8h                 \n"
      "uadalp      v16.4s, v2.8h                 \n"
      "uadalp      v17.4s, v3.8h                 \n"
      "ld2         {v0.8h, v1.8h}, [%[src2]], #32 \n"
      "ld2         {v2.8h, v3.8h}, [%[src3]], #32 \n"
      "uadalp      v16.4s, v0.8h                 \n"
      "uadalp      v17.4s, v1.8h                 \n"
      "uadalp      v16.4s, v2.8h                 \n"
      "uadalp      v17.4s, v3.8h                 \n"
      // Second 2 UV_16 boxes (32 bytes/row)
      "ld2         {v0.8h, v1.8h}, [%[src0]], #32 \n"
      "ld2         {v2.8h, v3.8h}, [%[src1]], #32 \n"
      "uaddlp      v18.4s, v0.8h                 \n"
      "uaddlp      v19.4s, v1.8h                 \n"
      "uadalp      v18.4s, v2.8h                 \n"
      "uadalp      v19.4s, v3.8h                 \n"
      "ld2         {v0.8h, v1.8h}, [%[src2]], #32 \n"
      "ld2         {v2.8h, v3.8h}, [%[src3]], #32 \n"
      "subs        %w[w], %w[w], #4              \n"
      "prfm        pldl1keep, [%[src0], 448]     \n"
      "uadalp      v18.4s, v0.8h                 \n"
      "prfm        pldl1keep, [%[src1], 448]     \n"
      "uadalp      v19.4s, v1.8h                 \n"
      "prfm        pldl1keep, [%[src2], 448]     \n"
      "uadalp      v18.4s, v2.8h                 \n"
      "prfm        pldl1keep, [%[src3], 448]     \n"
      "uadalp      v19.4s, v3.8h                 \n"
      // Horizontal pair add + round >> 4 + interleave UV_16.
      "addp        v16.4s, v16.4s, v18.4s        \n"
      "addp        v17.4s, v17.4s, v19.4s        \n"
      "rshrn       v16.4h, v16.4s, #4            \n"
      "rshrn       v17.4h, v17.4s, #4            \n"
      "zip1        v0.8h, v16.8h, v17.8h         \n"
      "str         q0, [%[dst]], #16             \n"
      "b.gt        1b                            \n"
      : [src0] "+r"(src_uv), [src1] "+r"(src1), [src2] "+r"(src2),
        [src3] "+r"(src3), [dst] "+r"(dst_uv), [w] "+r"(dst_width)
      :
      : "memory", "cc", "v0", "v1", "v2", "v3", "v16", "v17", "v18", "v19");
}

#ifdef HAS_SCALEUVROWDOWNEVENBOX_16_NEON
void ScaleUVRowDownEvenBox_16_NEON(const uint16_t* src_uv,
                                   ptrdiff_t src_stride,
                                   int src_stepx,
                                   uint16_t* dst_uv,
                                   int dst_width) {
  if (dst_width <= 0) {
    return;
  }
  const uint16_t* src_uv1 = src_uv + src_stride;
  int64_t step = (int64_t)src_stepx * 4;
  asm volatile(
      "1:                                        \n"
      "ld1         {v0.4h}, [%[src0]], %[step]   \n"
      "ld1         {v1.4h}, [%[src1]], %[step]   \n"
      "ld1         {v2.4h}, [%[src0]], %[step]   \n"
      "ld1         {v3.4h}, [%[src1]], %[step]   \n"
      "uaddl       v0.4s, v0.4h, v1.4h           \n"
      "uaddl       v1.4s, v2.4h, v3.4h           \n"
      "ld1         {v4.4h}, [%[src0]], %[step]   \n"
      "ld1         {v5.4h}, [%[src1]], %[step]   \n"
      "ld1         {v6.4h}, [%[src0]], %[step]   \n"
      "ld1         {v7.4h}, [%[src1]], %[step]   \n"
      "uaddl       v4.4s, v4.4h, v5.4h           \n"
      "uaddl       v5.4s, v6.4h, v7.4h           \n"
      // Each 32-bit lane is <= 0x1fffe (sum <= 0x3fffc), so addp.2d cannot
      // carry across lanes.
      "addp        v0.2d, v0.2d, v1.2d           \n"
      "addp        v4.2d, v4.2d, v5.2d           \n"
      "rshrn       v0.4h, v0.4s, #2              \n"
      "rshrn       v4.4h, v4.4s, #2              \n"
      "stp         d0, d4, [%[dst]], #16         \n"
      "subs        %w[w], %w[w], #4              \n"
      "b.gt        1b                            \n"
      : [src0] "+r"(src_uv), [src1] "+r"(src_uv1), [dst] "+r"(dst_uv),
        [w] "+r"(dst_width)
      : [step] "r"(step)
      : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7");
}
#endif

#ifdef HAS_SCALEROWDOWN4BILINEAR_NEON
void ScaleRowDown4Bilinear_NEON(const uint8_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint8_t* dst_ptr,
                                int dst_width) {
  if (dst_width <= 0) {
    return;
  }
  const uint8_t* src_ptr1 = src_ptr + src_stride;
  asm volatile(
      "1:                                        \n"
      "ldp         q0, q1, [%[src0]], #32        \n"
      "ldp         q2, q3, [%[src1]], #32        \n"
      "ldp         q4, q5, [%[src0]], #32        \n"
      "ldp         q6, q7, [%[src1]], #32        \n"
      "urhadd      v0.16b, v0.16b, v2.16b        \n"
      "urhadd      v1.16b, v1.16b, v3.16b        \n"
      "urhadd      v4.16b, v4.16b, v6.16b        \n"
      "urhadd      v5.16b, v5.16b, v7.16b        \n"
      "uzp1        v3.8h, v0.8h, v1.8h           \n"
      "uzp2        v2.8h, v0.8h, v1.8h           \n"
      "uzp1        v7.8h, v4.8h, v5.8h           \n"
      "uzp2        v6.8h, v4.8h, v5.8h           \n"
      "uzp2        v0.16b, v3.16b, v7.16b        \n"
      "uzp1        v1.16b, v2.16b, v6.16b        \n"
      "urhadd      v0.16b, v0.16b, v1.16b        \n"
      "str         q0, [%[dst]], #16             \n"
      "subs        %w[w], %w[w], #16             \n"
      "b.gt        1b                            \n"
      : [src0] "+r"(src_ptr), [src1] "+r"(src_ptr1), [dst] "+r"(dst_ptr),
        [w] "+r"(dst_width)
      :
      : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7");
}
#endif

#ifdef HAS_SCALEROWDOWN4BILINEAR_16_NEON
void ScaleRowDown4Bilinear_16_NEON(const uint16_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint16_t* dst_ptr,
                                   int dst_width) {
  if (dst_width <= 0) {
    return;
  }
  const uint16_t* src_ptr1 = src_ptr + src_stride;
  asm volatile(
      "1:                                        \n"
      "ldp         q0, q1, [%[src0]], #32        \n"
      "ldp         q2, q3, [%[src1]], #32        \n"
      "ldp         q4, q5, [%[src0]], #32        \n"
      "ldp         q6, q7, [%[src1]], #32        \n"
      "urhadd      v0.8h, v0.8h, v2.8h           \n"
      "urhadd      v1.8h, v1.8h, v3.8h           \n"
      "urhadd      v4.8h, v4.8h, v6.8h           \n"
      "urhadd      v5.8h, v5.8h, v7.8h           \n"
      "uzp1        v3.4s, v0.4s, v1.4s           \n"
      "uzp2        v2.4s, v0.4s, v1.4s           \n"
      "uzp1        v7.4s, v4.4s, v5.4s           \n"
      "uzp2        v6.4s, v4.4s, v5.4s           \n"
      "uzp2        v0.8h, v3.8h, v7.8h           \n"
      "uzp1        v1.8h, v2.8h, v6.8h           \n"
      "urhadd      v0.8h, v0.8h, v1.8h           \n"
      "str         q0, [%[dst]], #16             \n"
      "subs        %w[w], %w[w], #8              \n"
      "b.gt        1b                            \n"
      : [src0] "+r"(src_ptr), [src1] "+r"(src_ptr1), [dst] "+r"(dst_ptr),
        [w] "+r"(dst_width)
      :
      : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7");
}
#endif

#ifdef HAS_SCALEUVADDCOLS_NEON
void ScaleUVAddCols_NEON(int dst_width,
                         int boxheight,
                         int x,
                         int dx,
                         const uint16_t* src_uv,
                         uint8_t* dst_uv) {
  if (dst_width <= 0) {
    return;
  }
  int minbw = dx >> 16;
  if (x < 0 || dx <= 0 || minbw < 1) {
    ScaleUVAddCols_C(dst_width, boxheight, x, dx, src_uv, dst_uv);
    return;
  }
  uint32_t scale0 = 65536u / (uint32_t)(minbw * boxheight);
  uint32_t scale1 = 65536u / (uint32_t)((minbw + 1) * boxheight);
  int64_t x64 = x;
  int64_t dx64 = dx;
  int64_t ix, bw;
  uint32_t sv;
  const uint16_t* p;
  if (minbw <= 3) {
    static const uint32_t kUvMask8[7] = {
        0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0u, 0u, 0u};
    const uint32_t* mask_end = kUvMask8 + 4;
    int64_t x_end = (x64 + (int64_t)dst_width * dx64) >> 16;
    int64_t x_limit = x_end - 4;
    if ((x64 >> 16) <= x_limit) {
      const uint32_t* mp;
      asm volatile(
          "mov         %w[sv], #0x0602               \n"
          "fmov        s2, %w[sv]                    \n"
          "1:                                        \n"
          "asr         %[ix], %[x64], #16            \n"
          "cmp         %[ix], %[x_limit]             \n"
          "b.gt        2f                            \n"
          "add         %[x64], %[x64], %[dx64]       \n"
          "asr         %[bw], %[x64], #16            \n"
          "sub         %[bw], %[bw], %[ix]           \n"
          "cmp         %w[bw], %w[minbw]             \n"
          "csel        %w[sv], %w[s0], %w[s1], eq    \n"
          "add         %[p], %[src], %[ix], lsl #2   \n"
          "sub         %[mp], %[mask_end], %[bw], lsl #2 \n"
          "ldr         q0, [%[p]]                    \n"
          "ldr         q1, [%[mp]]                   \n"
          "and         v0.16b, v0.16b, v1.16b        \n"
          "ext         v1.16b, v0.16b, v0.16b, #8    \n"
          "uaddl       v0.4s, v0.4h, v1.4h           \n"
          // Sum of <= 4 uint16_t lanes (<= 0x3fffc), so addp d0 cannot carry.
          "addp        d0, v0.2d                     \n"
          "fmov        s1, %w[sv]                    \n"
          "mul         v0.2s, v0.2s, v1.s[0]         \n"
          "tbl         v0.8b, {v0.16b}, v2.8b        \n"
          "str         h0, [%[dst]], #2              \n"
          "subs        %w[w], %w[w], #1              \n"
          "b.gt        1b                            \n"
          "2:                                        \n"
          : [dst] "+r"(dst_uv), [w] "+r"(dst_width), [x64] "+r"(x64),
            [ix] "=&r"(ix), [bw] "=&r"(bw), [sv] "=&r"(sv), [p] "=&r"(p),
            [mp] "=&r"(mp)
          : [src] "r"(src_uv), [dx64] "r"(dx64), [x_limit] "r"(x_limit),
            [minbw] "r"(minbw), [s0] "r"(scale0), [s1] "r"(scale1),
            [mask_end] "r"(mask_end)
          : "memory", "cc", "v0", "v1", "v2");
    }
    if (dst_width > 0) {
      ScaleUVAddCols_C(dst_width, boxheight, (int)(x64 & 0xffff), dx,
                       src_uv + (ptrdiff_t)(x64 >> 16) * 2, dst_uv);
    }
  } else {
    asm volatile(
        "mov         %w[sv], #0x0602               \n"
        "fmov        s2, %w[sv]                    \n"
        "1:                                        \n"
        "asr         %[ix], %[x64], #16            \n"
        "add         %[x64], %[x64], %[dx64]       \n"
        "asr         %[bw], %[x64], #16            \n"
        "sub         %[bw], %[bw], %[ix]           \n"
        "cmp         %w[bw], %w[minbw]             \n"
        "csel        %w[sv], %w[s0], %w[s1], eq    \n"
        "add         %[p], %[src], %[ix], lsl #2   \n"
        "movi        v0.4s, #0                     \n"
        "subs        %w[bw], %w[bw], #4            \n"
        "2:                                        \n"
        "ldr         q1, [%[p]], #16               \n"
        "uaddw       v0.4s, v0.4s, v1.4h           \n"
        "uaddw2      v0.4s, v0.4s, v1.8h           \n"
        "subs        %w[bw], %w[bw], #4            \n"
        "b.ge        2b                            \n"
        "adds        %w[bw], %w[bw], #4            \n"
        "tbz         %w[bw], #1, 3f                \n"
        "ldr         d1, [%[p]], #8                \n"
        "uaddw       v0.4s, v0.4s, v1.4h           \n"
        "3:                                        \n"
        "tbz         %w[bw], #0, 4f                \n"
        "ldr         s1, [%[p]], #4                \n"
        "uaddw       v0.4s, v0.4s, v1.4h           \n"
        "4:                                        \n"
        // !ScaleBoxIsLarge (bw * bh <= 256), so sum fits well inside uint32_t.
        "addp        d0, v0.2d                     \n"
        "fmov        s1, %w[sv]                    \n"
        "mul         v0.2s, v0.2s, v1.s[0]         \n"
        "tbl         v0.8b, {v0.16b}, v2.8b        \n"
        "str         h0, [%[dst]], #2              \n"
        "subs        %w[w], %w[w], #1              \n"
        "b.gt        1b                            \n"
        : [dst] "+r"(dst_uv), [w] "+r"(dst_width), [x64] "+r"(x64),
          [ix] "=&r"(ix), [bw] "=&r"(bw), [sv] "=&r"(sv), [p] "=&r"(p)
        : [src] "r"(src_uv), [dx64] "r"(dx64), [minbw] "r"(minbw),
          [s0] "r"(scale0), [s1] "r"(scale1)
        : "memory", "cc", "v0", "v1", "v2");
  }
}
#endif

#ifdef HAS_SCALEUVADDCOLS_16_NEON
void ScaleUVAddCols_16_NEON(int dst_width,
                            int boxheight,
                            int x,
                            int dx,
                            const uint32_t* src_uv,
                            uint16_t* dst_uv) {
  if (dst_width <= 0) {
    return;
  }
  int minbw = dx >> 16;
  if (x < 0 || dx <= 0 || minbw < 1) {
    ScaleUVAddCols_16_C(dst_width, boxheight, x, dx, src_uv, dst_uv);
    return;
  }
  uint32_t scale0 = 65536u / (uint32_t)(minbw * boxheight);
  uint32_t scale1 = 65536u / (uint32_t)((minbw + 1) * boxheight);
  int64_t x64 = x;
  int64_t dx64 = dx;
  int64_t ix, bw;
  uint32_t sv;
  const uint32_t* p;
  if (minbw <= 3) {
    static const uint64_t kUvMask16[7] = {0xffffffffffffffffULL,
                                          0xffffffffffffffffULL,
                                          0xffffffffffffffffULL,
                                          0xffffffffffffffffULL,
                                          0ULL,
                                          0ULL,
                                          0ULL};
    const uint64_t* mask_end = kUvMask16 + 4;
    int64_t x_end = (x64 + (int64_t)dst_width * dx64) >> 16;
    int64_t x_limit = x_end - 4;
    if ((x64 >> 16) <= x_limit) {
      const uint64_t* mp;
      asm volatile(
          "1:                                        \n"
          "asr         %[ix], %[x64], #16            \n"
          "cmp         %[ix], %[x_limit]             \n"
          "b.gt        2f                            \n"
          "add         %[x64], %[x64], %[dx64]       \n"
          "asr         %[bw], %[x64], #16            \n"
          "sub         %[bw], %[bw], %[ix]           \n"
          "cmp         %w[bw], %w[minbw]             \n"
          "csel        %w[sv], %w[s0], %w[s1], eq    \n"
          "add         %[p], %[src], %[ix], lsl #3   \n"
          "sub         %[mp], %[mask_end], %[bw], lsl #3 \n"
          "ldp         q0, q1, [%[p]]                \n"
          "ldp         q2, q3, [%[mp]]               \n"
          "and         v0.16b, v0.16b, v2.16b        \n"
          "and         v1.16b, v1.16b, v3.16b        \n"
          "add         v0.4s, v0.4s, v1.4s           \n"
          // !ScaleBoxIsLarge (bw * bh <= 256), so sum <= 0x00ffff00 (no carry).
          "addp        d0, v0.2d                     \n"
          "fmov        s1, %w[sv]                    \n"
          "mul         v0.2s, v0.2s, v1.s[0]         \n"
          "uzp2        v0.4h, v0.4h, v0.4h           \n"
          "str         s0, [%[dst]], #4              \n"
          "subs        %w[w], %w[w], #1              \n"
          "b.gt        1b                            \n"
          "2:                                        \n"
          : [dst] "+r"(dst_uv), [w] "+r"(dst_width), [x64] "+r"(x64),
            [ix] "=&r"(ix), [bw] "=&r"(bw), [sv] "=&r"(sv), [p] "=&r"(p),
            [mp] "=&r"(mp)
          : [src] "r"(src_uv), [dx64] "r"(dx64), [x_limit] "r"(x_limit),
            [minbw] "r"(minbw), [s0] "r"(scale0), [s1] "r"(scale1),
            [mask_end] "r"(mask_end)
          : "memory", "cc", "v0", "v1", "v2", "v3");
    }
    if (dst_width > 0) {
      ScaleUVAddCols_16_C(dst_width, boxheight, (int)(x64 & 0xffff), dx,
                          src_uv + (ptrdiff_t)(x64 >> 16) * 2, dst_uv);
    }
  } else {
    asm volatile(
        "1:                                        \n"
        "asr         %[ix], %[x64], #16            \n"
        "add         %[x64], %[x64], %[dx64]       \n"
        "asr         %[bw], %[x64], #16            \n"
        "sub         %[bw], %[bw], %[ix]           \n"
        "cmp         %w[bw], %w[minbw]             \n"
        "csel        %w[sv], %w[s0], %w[s1], eq    \n"
        "add         %[p], %[src], %[ix], lsl #3   \n"
        "movi        v0.4s, #0                     \n"
        "subs        %w[bw], %w[bw], #2            \n"
        "2:                                        \n"
        "ldr         q1, [%[p]], #16               \n"
        "add         v0.4s, v0.4s, v1.4s           \n"
        "subs        %w[bw], %w[bw], #2            \n"
        "b.ge        2b                            \n"
        "tbz         %w[bw], #0, 3f                \n"  // -1 if odd, -2 if even
        "ldr         d1, [%[p]]                    \n"
        "add         v0.4s, v0.4s, v1.4s           \n"
        "3:                                        \n"
        // !ScaleBoxIsLarge (bw * bh <= 256), so sum <= 0x00ffff00 (no carry).
        "addp        d0, v0.2d                     \n"
        "fmov        s1, %w[sv]                    \n"
        "mul         v0.2s, v0.2s, v1.s[0]         \n"
        "uzp2        v0.4h, v0.4h, v0.4h           \n"
        "str         s0, [%[dst]], #4              \n"
        "subs        %w[w], %w[w], #1              \n"
        "b.gt        1b                            \n"
        : [dst] "+r"(dst_uv), [w] "+r"(dst_width), [x64] "+r"(x64),
          [ix] "=&r"(ix), [bw] "=&r"(bw), [sv] "=&r"(sv), [p] "=&r"(p)
        : [src] "r"(src_uv), [dx64] "r"(dx64), [minbw] "r"(minbw),
          [s0] "r"(scale0), [s1] "r"(scale1)
        : "memory", "cc", "v0", "v1");
  }
}
#endif

#if defined(__clang__)
#pragma clang attribute push(__attribute__((target("dotprod"))), \
                             apply_to = function)
#elif defined(__GNUC__)
#pragma GCC push_options
#pragma GCC target("+dotprod")
#endif

void ScaleRowDown4Box_NEON_DotProd(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   int dst_width) {
  const uint8_t* src_ptr1 = src_ptr + src_stride;
  const uint8_t* src_ptr2 = src_ptr1 + src_stride;
  const uint8_t* src_ptr3 = src_ptr2 + src_stride;
  asm volatile(
      "movi        v16.16b, #1                   \n"
      "1:                                        \n"
      "ldp         q0, q4, [%[src0]], #32        \n"
      "ldp         q1, q5, [%[src1]], #32        \n"
      "ldp         q2, q6, [%[src2]], #32        \n"
      "ldp         q3, q7, [%[src3]], #32        \n"
      "movi        v17.4s, #0                    \n"
      "movi        v18.4s, #0                    \n"
      "subs        %w[w], %w[w], #8              \n"
      "udot        v17.4s, v0.16b, v16.16b       \n"
      "udot        v18.4s, v4.16b, v16.16b       \n"
      "prfm        pldl1keep, [%[src0], 448]     \n"
      "udot        v17.4s, v1.16b, v16.16b       \n"
      "udot        v18.4s, v5.16b, v16.16b       \n"
      "prfm        pldl1keep, [%[src1], 448]     \n"
      "udot        v17.4s, v2.16b, v16.16b       \n"
      "udot        v18.4s, v6.16b, v16.16b       \n"
      "prfm        pldl1keep, [%[src2], 448]     \n"
      "udot        v17.4s, v3.16b, v16.16b       \n"
      "udot        v18.4s, v7.16b, v16.16b       \n"
      "prfm        pldl1keep, [%[src3], 448]     \n"
      "uzp1        v17.8h, v17.8h, v18.8h        \n"
      "rshrn       v17.8b, v17.8h, #4            \n"
      "str         d17, [%[dst]], #8             \n"
      "b.gt        1b                            \n"
      : [src0] "+r"(src_ptr), [src1] "+r"(src_ptr1), [src2] "+r"(src_ptr2),
        [src3] "+r"(src_ptr3), [dst] "+r"(dst_ptr), [w] "+r"(dst_width)
      :
      : "memory", "cc", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7", "v16",
        "v17", "v18");
}

void ScaleUVRowDown4Box_NEON_DotProd(const uint8_t* src_uv,
                                     ptrdiff_t src_stride,
                                     uint8_t* dst_uv,
                                     int dst_width) {
  const uint8_t* src1 = src_uv + src_stride;
  const uint8_t* src2 = src1 + src_stride;
  const uint8_t* src3 = src2 + src_stride;
  asm volatile(
      "movi        v20.16b, #1                   \n"
      "1:                                        \n"
      "movi        v16.4s, #0                    \n"
      "movi        v17.4s, #0                    \n"
      "movi        v18.4s, #0                    \n"
      "movi        v19.4s, #0                    \n"
      // First 4 UV boxes (32 bytes/row)
      "ld2         {v0.16b, v1.16b}, [%[src0]], #32 \n"
      "ld2         {v2.16b, v3.16b}, [%[src1]], #32 \n"
      "udot        v16.4s, v0.16b, v20.16b       \n"
      "udot        v17.4s, v1.16b, v20.16b       \n"
      "udot        v16.4s, v2.16b, v20.16b       \n"
      "udot        v17.4s, v3.16b, v20.16b       \n"
      "ld2         {v0.16b, v1.16b}, [%[src2]], #32 \n"
      "ld2         {v2.16b, v3.16b}, [%[src3]], #32 \n"
      "udot        v16.4s, v0.16b, v20.16b       \n"
      "udot        v17.4s, v1.16b, v20.16b       \n"
      "udot        v16.4s, v2.16b, v20.16b       \n"
      "udot        v17.4s, v3.16b, v20.16b       \n"
      // Second 4 UV boxes (32 bytes/row)
      "ld2         {v0.16b, v1.16b}, [%[src0]], #32 \n"
      "ld2         {v2.16b, v3.16b}, [%[src1]], #32 \n"
      "udot        v18.4s, v0.16b, v20.16b       \n"
      "udot        v19.4s, v1.16b, v20.16b       \n"
      "udot        v18.4s, v2.16b, v20.16b       \n"
      "udot        v19.4s, v3.16b, v20.16b       \n"
      "ld2         {v0.16b, v1.16b}, [%[src2]], #32 \n"
      "ld2         {v2.16b, v3.16b}, [%[src3]], #32 \n"
      "subs        %w[w], %w[w], #8              \n"
      "prfm        pldl1keep, [%[src0], 448]     \n"
      "udot        v18.4s, v0.16b, v20.16b       \n"
      "prfm        pldl1keep, [%[src1], 448]     \n"
      "udot        v19.4s, v1.16b, v20.16b       \n"
      "prfm        pldl1keep, [%[src2], 448]     \n"
      "udot        v18.4s, v2.16b, v20.16b       \n"
      "prfm        pldl1keep, [%[src3], 448]     \n"
      "udot        v19.4s, v3.16b, v20.16b       \n"
      "uzp1        v16.8h, v16.8h, v18.8h        \n"
      "uzp1        v17.8h, v17.8h, v19.8h        \n"
      "rshrn       v16.8b, v16.8h, #4            \n"
      "rshrn       v17.8b, v17.8h, #4            \n"
      "zip1        v0.16b, v16.16b, v17.16b      \n"
      "str         q0, [%[dst]], #16             \n"
      "b.gt        1b                            \n"
      : [src0] "+r"(src_uv), [src1] "+r"(src1), [src2] "+r"(src2),
        [src3] "+r"(src3), [dst] "+r"(dst_uv), [w] "+r"(dst_width)
      :
      : "memory", "cc", "v0", "v1", "v2", "v3", "v16", "v17", "v18", "v19",
        "v20");
}

#if defined(__clang__)
#pragma clang attribute pop
#elif defined(__GNUC__)
#pragma GCC pop_options
#endif

#endif  // !defined(LIBYUV_DISABLE_NEON) && defined(__aarch64__)

#ifdef __cplusplus
}  // extern "C"
}  // namespace libyuv
#endif
