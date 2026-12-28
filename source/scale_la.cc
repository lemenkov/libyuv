/*
 *  Copyright 2022 The LibYuv Project Authors. All rights reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS. All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#include "libyuv/row.h"
#include "libyuv/scale_row.h"

// Note: every register written by an inline asm block (vector, general
// purpose, mask/predicate, "cc" for flags and "memory" for stores) must be
// listed in its clobber list, even when the ABI treats it as caller-saved.
// With LTO/LTCG the compiler may keep values live in any register across the
// asm statement, and other OS ABIs (e.g. Windows) differ in which registers
// are callee-saved. List "memory" first, then "cc", then registers.

#if (!defined(LIBYUV_DISABLE_LSX) || !defined(LIBYUV_DISABLE_LASX)) && \
    defined(__loongarch_lp64)
#include <assert.h>

#ifdef __cplusplus
namespace libyuv {
extern "C" {
#endif

#ifdef HAS_SCALEARGBROWDOWN2_LSX
void ScaleARGBRowDown2_LSX(const uint8_t* src_argb,
                           ptrdiff_t src_stride,
                           uint8_t* dst_argb,
                           int dst_width) {
  (void)src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 2                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "vld              $vr0, %[src], 0                \n"
      "vld              $vr1, %[src], 16               \n"
      "vpickod.w        $vr0, $vr1, $vr0               \n"
      "vst              $vr0, %[dst], 0                \n"
      "addi.d           %[src], %[src], 32             \n"
      "addi.d           %[dst], %[dst], 16             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [src] "+r"(src_argb),  // %[src]
        [dst] "+r"(dst_argb),  // %[dst]
        [w] "+r"(dst_width)    // %[w]
      :
      : "memory", "$vr0", "$vr1");
}

void ScaleARGBRowDown2Box_LSX(const uint8_t* src_argb,
                              ptrdiff_t src_stride,
                              uint8_t* dst_argb,
                              int dst_width) {
  const uint8_t* t = src_argb + src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 2                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "vld              $vr0, %[s], 0                  \n"
      "vld              $vr1, %[s], 16                 \n"
      "vld              $vr2, %[t], 0                  \n"
      "vld              $vr3, %[t], 16                 \n"
      "vpickev.w        $vr4, $vr1, $vr0               \n"
      "vpickod.w        $vr5, $vr1, $vr0               \n"
      "vpickev.w        $vr6, $vr3, $vr2               \n"
      "vpickod.w        $vr7, $vr3, $vr2               \n"
      "vaddwev.h.bu     $vr0, $vr4, $vr5               \n"
      "vaddwod.h.bu     $vr1, $vr4, $vr5               \n"
      "vaddwev.h.bu     $vr2, $vr6, $vr7               \n"
      "vaddwod.h.bu     $vr3, $vr6, $vr7               \n"
      "vadd.h           $vr0, $vr0, $vr2               \n"
      "vadd.h           $vr1, $vr1, $vr3               \n"
      "vsrari.h         $vr0, $vr0, 2                  \n"
      "vsrari.h         $vr1, $vr1, 2                  \n"
      "vpackev.b        $vr0, $vr1, $vr0               \n"
      "vst              $vr0, %[dst], 0                \n"
      "addi.d           %[s], %[s], 32                 \n"
      "addi.d           %[t], %[t], 32                 \n"
      "addi.d           %[dst], %[dst], 16             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [s] "+r"(src_argb),    // %[s]
        [t] "+r"(t),           // %[t]
        [dst] "+r"(dst_argb),  // %[dst]
        [w] "+r"(dst_width)    // %[w]
      :
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5", "$vr6",
        "$vr7");
}
#endif  // HAS_SCALEARGBROWDOWN2_LSX

#ifdef HAS_SCALEARGBROWDOWNEVEN_LSX
void ScaleARGBRowDownEven_LSX(const uint8_t* src_argb,
                              ptrdiff_t src_stride,
                              int32_t src_stepx,
                              uint8_t* dst_argb,
                              int dst_width) {
  const ptrdiff_t step = (ptrdiff_t)src_stepx * 4;
  uint32_t r0, r1;
  (void)src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 2                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "ld.w             %[r0], %[src], 0               \n"
      "add.d            %[src], %[src], %[step]        \n"
      "ld.w             %[r1], %[src], 0               \n"
      "add.d            %[src], %[src], %[step]        \n"
      "vinsgr2vr.w      $vr0, %[r0], 0                 \n"
      "vinsgr2vr.w      $vr0, %[r1], 1                 \n"
      "ld.w             %[r0], %[src], 0               \n"
      "add.d            %[src], %[src], %[step]        \n"
      "ld.w             %[r1], %[src], 0               \n"
      "add.d            %[src], %[src], %[step]        \n"
      "vinsgr2vr.w      $vr0, %[r0], 2                 \n"
      "vinsgr2vr.w      $vr0, %[r1], 3                 \n"
      "vst              $vr0, %[dst], 0                \n"
      "addi.d           %[dst], %[dst], 16             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [src] "+r"(src_argb),  // %[src]
        [dst] "+r"(dst_argb),  // %[dst]
        [w] "+r"(dst_width),   // %[w]
        [r0] "=&r"(r0),        // %[r0]
        [r1] "=&r"(r1)         // %[r1]
      : [step] "r"(step)       // %[step]
      : "memory", "$vr0");
}

void ScaleARGBRowDownEvenBox_LSX(const uint8_t* src_argb,
                                 ptrdiff_t src_stride,
                                 int src_stepx,
                                 uint8_t* dst_argb,
                                 int dst_width) {
  const ptrdiff_t step = (ptrdiff_t)src_stepx * 4;
  const uint8_t* next_argb = src_argb + src_stride;
  uint64_t r0, r1;
  asm volatile(
      "srai.w           %[w], %[w], 2                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "ld.d             %[r0], %[s], 0                 \n"
      "add.d            %[s], %[s], %[step]            \n"
      "ld.d             %[r1], %[s], 0                 \n"
      "add.d            %[s], %[s], %[step]            \n"
      "vinsgr2vr.d      $vr0, %[r0], 0                 \n"
      "vinsgr2vr.d      $vr0, %[r1], 1                 \n"
      "ld.d             %[r0], %[s], 0                 \n"
      "add.d            %[s], %[s], %[step]            \n"
      "ld.d             %[r1], %[s], 0                 \n"
      "add.d            %[s], %[s], %[step]            \n"
      "vinsgr2vr.d      $vr1, %[r0], 0                 \n"
      "vinsgr2vr.d      $vr1, %[r1], 1                 \n"

      "ld.d             %[r0], %[t], 0                 \n"
      "add.d            %[t], %[t], %[step]            \n"
      "ld.d             %[r1], %[t], 0                 \n"
      "add.d            %[t], %[t], %[step]            \n"
      "vinsgr2vr.d      $vr2, %[r0], 0                 \n"
      "vinsgr2vr.d      $vr2, %[r1], 1                 \n"
      "ld.d             %[r0], %[t], 0                 \n"
      "add.d            %[t], %[t], %[step]            \n"
      "ld.d             %[r1], %[t], 0                 \n"
      "add.d            %[t], %[t], %[step]            \n"
      "vinsgr2vr.d      $vr3, %[r0], 0                 \n"
      "vinsgr2vr.d      $vr3, %[r1], 1                 \n"

      "vpickev.w        $vr4, $vr1, $vr0               \n"
      "vpickod.w        $vr5, $vr1, $vr0               \n"
      "vpickev.w        $vr6, $vr3, $vr2               \n"
      "vpickod.w        $vr7, $vr3, $vr2               \n"
      "vaddwev.h.bu     $vr0, $vr4, $vr5               \n"
      "vaddwod.h.bu     $vr1, $vr4, $vr5               \n"
      "vaddwev.h.bu     $vr2, $vr6, $vr7               \n"
      "vaddwod.h.bu     $vr3, $vr6, $vr7               \n"
      "vadd.h           $vr0, $vr0, $vr2               \n"
      "vadd.h           $vr1, $vr1, $vr3               \n"
      "vsrari.h         $vr0, $vr0, 2                  \n"
      "vsrari.h         $vr1, $vr1, 2                  \n"
      "vpackev.b        $vr0, $vr1, $vr0               \n"
      "vst              $vr0, %[dst], 0                \n"
      "addi.d           %[dst], %[dst], 16             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [s] "+r"(src_argb),    // %[s]
        [t] "+r"(next_argb),   // %[t]
        [dst] "+r"(dst_argb),  // %[dst]
        [w] "+r"(dst_width),   // %[w]
        [r0] "=&r"(r0),        // %[r0]
        [r1] "=&r"(r1)         // %[r1]
      : [step] "r"(step)       // %[step]
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5", "$vr6",
        "$vr7");
}
#endif  // HAS_SCALEARGBROWDOWNEVEN_LSX

#ifdef HAS_SCALEROWDOWN2_LSX
void ScaleRowDown2_LSX(const uint8_t* src_ptr,
                       ptrdiff_t src_stride,
                       uint8_t* dst,
                       int dst_width) {
  (void)src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 4                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "vld              $vr0, %[src], 0                \n"
      "vld              $vr1, %[src], 16               \n"
      "vpickod.b        $vr0, $vr1, $vr0               \n"
      "vst              $vr0, %[dst], 0                \n"
      "addi.d           %[src], %[src], 32             \n"
      "addi.d           %[dst], %[dst], 16             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),  // %[src]
        [dst] "+r"(dst),      // %[dst]
        [w] "+r"(dst_width)   // %[w]
      :
      : "memory", "$vr0", "$vr1");
}

void ScaleRowDown2Box_LSX(const uint8_t* src_ptr,
                          ptrdiff_t src_stride,
                          uint8_t* dst,
                          int dst_width) {
  const uint8_t* src_nex = src_ptr + src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 4                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "vld              $vr0, %[src], 0                \n"
      "vld              $vr1, %[src], 16               \n"
      "vld              $vr2, %[nex], 0                \n"
      "vld              $vr3, %[nex], 16               \n"
      "vaddwev.h.bu     $vr4, $vr0, $vr2               \n"
      "vaddwod.h.bu     $vr5, $vr0, $vr2               \n"
      "vaddwev.h.bu     $vr6, $vr1, $vr3               \n"
      "vaddwod.h.bu     $vr7, $vr1, $vr3               \n"
      "vadd.h           $vr4, $vr4, $vr5               \n"
      "vadd.h           $vr6, $vr6, $vr7               \n"
      "vsrarni.b.h      $vr6, $vr4, 2                  \n"
      "vst              $vr6, %[dst], 0                \n"
      "addi.d           %[src], %[src], 32             \n"
      "addi.d           %[nex], %[nex], 32             \n"
      "addi.d           %[dst], %[dst], 16             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),  // %[src]
        [nex] "+r"(src_nex),  // %[nex]
        [dst] "+r"(dst),      // %[dst]
        [w] "+r"(dst_width)   // %[w]
      :
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5", "$vr6",
        "$vr7");
}
#endif  // HAS_SCALEROWDOWN2_LSX

#ifdef HAS_SCALEROWDOWN2_16_LSX
void ScaleRowDown2_16_LSX(const uint16_t* src_ptr,
                          ptrdiff_t src_stride,
                          uint16_t* dst,
                          int dst_width) {
  (void)src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 3                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "vld              $vr0, %[src], 0                \n"
      "vld              $vr1, %[src], 16               \n"
      "vpickod.h        $vr0, $vr1, $vr0               \n"
      "vst              $vr0, %[dst], 0                \n"
      "addi.d           %[src], %[src], 32             \n"
      "addi.d           %[dst], %[dst], 16             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),  // %[src]
        [dst] "+r"(dst),      // %[dst]
        [w] "+r"(dst_width)   // %[w]
      :
      : "memory", "$vr0", "$vr1");
}

void ScaleRowDown2Box_16_LSX(const uint16_t* src_ptr,
                             ptrdiff_t src_stride,
                             uint16_t* dst,
                             int dst_width) {
  const uint16_t* src_nex = src_ptr + src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 3                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "vld              $vr0, %[src], 0                \n"
      "vld              $vr1, %[src], 16               \n"
      "vld              $vr2, %[nex], 0                \n"
      "vld              $vr3, %[nex], 16               \n"
      "vaddwev.w.hu     $vr4, $vr0, $vr2               \n"
      "vaddwod.w.hu     $vr5, $vr0, $vr2               \n"
      "vaddwev.w.hu     $vr6, $vr1, $vr3               \n"
      "vaddwod.w.hu     $vr7, $vr1, $vr3               \n"
      "vadd.w           $vr4, $vr4, $vr5               \n"
      "vadd.w           $vr6, $vr6, $vr7               \n"
      "vsrarni.h.w      $vr6, $vr4, 2                  \n"
      "vst              $vr6, %[dst], 0                \n"
      "addi.d           %[src], %[src], 32             \n"
      "addi.d           %[nex], %[nex], 32             \n"
      "addi.d           %[dst], %[dst], 16             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),  // %[src]
        [nex] "+r"(src_nex),  // %[nex]
        [dst] "+r"(dst),      // %[dst]
        [w] "+r"(dst_width)   // %[w]
      :
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5", "$vr6",
        "$vr7");
}
#endif  // HAS_SCALEROWDOWN2_16_LSX

#ifdef HAS_SCALEROWDOWN4_LSX
void ScaleRowDown4_LSX(const uint8_t* src_ptr,
                       ptrdiff_t src_stride,
                       uint8_t* dst,
                       int dst_width) {
  (void)src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 3                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "vld              $vr0, %[src], 0                \n"
      "vld              $vr1, %[src], 16               \n"
      "vpickev.b        $vr0, $vr1, $vr0               \n"
      "vpickod.b        $vr0, $vr0, $vr0               \n"
      "vstelm.d         $vr0, %[dst], 0, 0             \n"
      "addi.d           %[src], %[src], 32             \n"
      "addi.d           %[dst], %[dst], 8              \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),  // %[src]
        [dst] "+r"(dst),      // %[dst]
        [w] "+r"(dst_width)   // %[w]
      :
      : "memory", "$vr0", "$vr1");
}

void ScaleRowDown4Box_LSX(const uint8_t* src_ptr,
                          ptrdiff_t src_stride,
                          uint8_t* dst,
                          int dst_width) {
  const uint8_t* ptr1 = src_ptr + src_stride;
  const uint8_t* ptr2 = ptr1 + src_stride;
  const uint8_t* ptr3 = ptr2 + src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 3                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "vld              $vr0, %[p0], 0                 \n"
      "vld              $vr1, %[p0], 16                \n"
      "vld              $vr2, %[p1], 0                 \n"
      "vld              $vr3, %[p1], 16                \n"
      "vld              $vr4, %[p2], 0                 \n"
      "vld              $vr5, %[p2], 16                \n"
      "vld              $vr6, %[p3], 0                 \n"
      "vld              $vr7, %[p3], 16                \n"
      "vhaddw.hu.bu     $vr0, $vr0, $vr0               \n"
      "vhaddw.hu.bu     $vr1, $vr1, $vr1               \n"
      "vhaddw.hu.bu     $vr2, $vr2, $vr2               \n"
      "vhaddw.hu.bu     $vr3, $vr3, $vr3               \n"
      "vhaddw.hu.bu     $vr4, $vr4, $vr4               \n"
      "vhaddw.hu.bu     $vr5, $vr5, $vr5               \n"
      "vhaddw.hu.bu     $vr6, $vr6, $vr6               \n"
      "vhaddw.hu.bu     $vr7, $vr7, $vr7               \n"
      "vadd.h           $vr0, $vr0, $vr2               \n"
      "vadd.h           $vr1, $vr1, $vr3               \n"
      "vadd.h           $vr4, $vr4, $vr6               \n"
      "vadd.h           $vr5, $vr5, $vr7               \n"
      "vadd.h           $vr0, $vr0, $vr4               \n"
      "vadd.h           $vr1, $vr1, $vr5               \n"
      "vhaddw.wu.hu     $vr0, $vr0, $vr0               \n"
      "vhaddw.wu.hu     $vr1, $vr1, $vr1               \n"
      "vsrarni.h.w      $vr1, $vr0, 4                  \n"
      "vsrlni.b.h       $vr1, $vr1, 0                  \n"
      "vstelm.d         $vr1, %[dst], 0, 0             \n"
      "addi.d           %[p0], %[p0], 32               \n"
      "addi.d           %[p1], %[p1], 32               \n"
      "addi.d           %[p2], %[p2], 32               \n"
      "addi.d           %[p3], %[p3], 32               \n"
      "addi.d           %[dst], %[dst], 8              \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [p0] "+r"(src_ptr),  // %[p0]
        [p1] "+r"(ptr1),     // %[p1]
        [p2] "+r"(ptr2),     // %[p2]
        [p3] "+r"(ptr3),     // %[p3]
        [dst] "+r"(dst),     // %[dst]
        [w] "+r"(dst_width)  // %[w]
      :
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5", "$vr6",
        "$vr7");
}
#endif  // HAS_SCALEROWDOWN4_LSX

#if defined(HAS_SCALEROWDOWN38_LSX) || defined(HAS_SCALEROWDOWN38_LASX)
static const uint64_t kScale38Shuf[2] = {0x13100e0b08060300ULL,
                                         0x000000001e1b1816ULL};
static const uint64_t kScale38BoxShuf[2] = {0x0a08160604120200ULL,
                                            0x000000001e0e0c1aULL};
#endif

#ifdef HAS_SCALEROWDOWN38_LSX

void ScaleRowDown38_LSX(const uint8_t* src_ptr,
                        ptrdiff_t src_stride,
                        uint8_t* dst,
                        int dst_width) {
  int count = dst_width / 12;
  (void)src_stride;
  asm volatile(
      "blez             %[cnt], 2f                     \n"
      "vld              $vr2, %[shuf], 0               \n"

      "1:                                              \n"
      "vld              $vr0, %[src], 0                \n"
      "vld              $vr1, %[src], 16               \n"
      "vshuf.b          $vr0, $vr1, $vr0, $vr2         \n"
      "vstelm.d         $vr0, %[dst], 0, 0             \n"
      "vstelm.w         $vr0, %[dst], 8, 2             \n"
      "addi.d           %[src], %[src], 32             \n"
      "addi.d           %[dst], %[dst], 12             \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),      // %[src]
        [dst] "+r"(dst),          // %[dst]
        [cnt] "+r"(count)         // %[cnt]
      : [shuf] "r"(kScale38Shuf)  // %[shuf]
      : "memory", "$vr0", "$vr1", "$vr2");
}

void ScaleRowDown38_2_Box_LSX(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* dst_ptr,
                              int dst_width) {
  const uint8_t* src_nex = src_ptr + src_stride;
  int count = dst_width / 12;
  int c2aaa = 0x2aaa;
  int c4000 = 0x4000;
  asm volatile(
      "blez             %[cnt], 2f                     \n"
      "vld              $vr8, %[shuf], 0               \n"
      "vreplgr2vr.h     $vr9, %[c2aaa]                 \n"
      "vreplgr2vr.w     $vr10, %[c4000]                \n"

      "1:                                              \n"
      "vld              $vr0, %[src], 0                \n"
      "vld              $vr1, %[src], 16               \n"
      "vld              $vr2, %[nex], 0                \n"
      "vld              $vr3, %[nex], 16               \n"
      "vaddwev.h.bu     $vr4, $vr0, $vr2               \n"
      "vaddwod.h.bu     $vr5, $vr0, $vr2               \n"
      "vaddwev.h.bu     $vr6, $vr1, $vr3               \n"
      "vaddwod.h.bu     $vr7, $vr1, $vr3               \n"
      "vpickev.h        $vr0, $vr6, $vr4               \n"
      "vpickev.h        $vr1, $vr7, $vr5               \n"
      "vpackod.h        $vr2, $vr5, $vr4               \n"
      "vpackod.h        $vr3, $vr7, $vr6               \n"
      "vpickev.w        $vr4, $vr3, $vr2               \n"
      "vadd.h           $vr0, $vr0, $vr1               \n"
      "vadd.h           $vr0, $vr0, $vr4               \n"
      "vmuh.h           $vr0, $vr0, $vr9               \n"
      "vpickod.w        $vr2, $vr3, $vr2               \n"
      "vhaddw.wu.hu     $vr2, $vr2, $vr2               \n"
      "vmul.w           $vr2, $vr2, $vr10              \n"
      "vshuf.b          $vr0, $vr2, $vr0, $vr8         \n"
      "vstelm.d         $vr0, %[dst], 0, 0             \n"
      "vstelm.w         $vr0, %[dst], 8, 2             \n"
      "addi.d           %[src], %[src], 32             \n"
      "addi.d           %[nex], %[nex], 32             \n"
      "addi.d           %[dst], %[dst], 12             \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),          // %[src]
        [nex] "+r"(src_nex),          // %[nex]
        [dst] "+r"(dst_ptr),          // %[dst]
        [cnt] "+r"(count)             // %[cnt]
      : [shuf] "r"(kScale38BoxShuf),  // %[shuf]
        [c2aaa] "r"(c2aaa),           // %[c2aaa]
        [c4000] "r"(c4000)            // %[c4000]
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5", "$vr6",
        "$vr7", "$vr8", "$vr9", "$vr10");
}

void ScaleRowDown38_3_Box_LSX(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* dst_ptr,
                              int dst_width) {
  const uint8_t* ptr1 = src_ptr + src_stride;
  const uint8_t* ptr2 = ptr1 + src_stride;
  int count = dst_width / 12;
  int c1c71 = 0x1c71;
  int c2aaa = 0x2aaa;
  asm volatile(
      "blez             %[cnt], 2f                     \n"
      "vldi             $vr11, 0                       \n"
      "vld              $vr8, %[shuf], 0               \n"
      "vreplgr2vr.h     $vr9, %[c1c71]                 \n"
      "vreplgr2vr.w     $vr10, %[c2aaa]                \n"

      "1:                                              \n"
      "vld              $vr0, %[p0], 0                 \n"
      "vld              $vr1, %[p0], 16                \n"
      "vld              $vr2, %[p1], 0                 \n"
      "vld              $vr3, %[p1], 16                \n"
      "vaddwev.h.bu     $vr4, $vr0, $vr2               \n"
      "vaddwod.h.bu     $vr5, $vr0, $vr2               \n"
      "vaddwev.h.bu     $vr6, $vr1, $vr3               \n"
      "vaddwod.h.bu     $vr7, $vr1, $vr3               \n"
      "vld              $vr0, %[p2], 0                 \n"
      "vld              $vr1, %[p2], 16                \n"
      "vpackev.b        $vr2, $vr11, $vr0              \n"
      "vpackod.b        $vr3, $vr11, $vr0              \n"
      "vadd.h           $vr4, $vr4, $vr2               \n"
      "vadd.h           $vr5, $vr5, $vr3               \n"
      "vpackev.b        $vr2, $vr11, $vr1              \n"
      "vpackod.b        $vr3, $vr11, $vr1              \n"
      "vadd.h           $vr6, $vr6, $vr2               \n"
      "vadd.h           $vr7, $vr7, $vr3               \n"
      "vpickev.h        $vr0, $vr6, $vr4               \n"
      "vpickev.h        $vr1, $vr7, $vr5               \n"
      "vpackod.h        $vr2, $vr5, $vr4               \n"
      "vpackod.h        $vr3, $vr7, $vr6               \n"
      "vpickev.w        $vr4, $vr3, $vr2               \n"
      "vadd.h           $vr0, $vr0, $vr1               \n"
      "vadd.h           $vr0, $vr0, $vr4               \n"
      "vmuh.h           $vr0, $vr0, $vr9               \n"
      "vpickod.w        $vr2, $vr3, $vr2               \n"
      "vhaddw.wu.hu     $vr2, $vr2, $vr2               \n"
      "vmul.w           $vr2, $vr2, $vr10              \n"
      "vshuf.b          $vr0, $vr2, $vr0, $vr8         \n"
      "vstelm.d         $vr0, %[dst], 0, 0             \n"
      "vstelm.w         $vr0, %[dst], 8, 2             \n"
      "addi.d           %[p0], %[p0], 32               \n"
      "addi.d           %[p1], %[p1], 32               \n"
      "addi.d           %[p2], %[p2], 32               \n"
      "addi.d           %[dst], %[dst], 12             \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"

      "2:                                              \n"
      : [p0] "+r"(src_ptr),           // %[p0]
        [p1] "+r"(ptr1),              // %[p1]
        [p2] "+r"(ptr2),              // %[p2]
        [dst] "+r"(dst_ptr),          // %[dst]
        [cnt] "+r"(count)             // %[cnt]
      : [shuf] "r"(kScale38BoxShuf),  // %[shuf]
        [c1c71] "r"(c1c71),           // %[c1c71]
        [c2aaa] "r"(c2aaa)            // %[c2aaa]
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5", "$vr6",
        "$vr7", "$vr8", "$vr9", "$vr10", "$vr11");
}
#endif  // HAS_SCALEROWDOWN38_LSX

#ifdef HAS_SCALEADDROW_LSX
void ScaleAddRow_LSX(const uint8_t* src_ptr, uint16_t* dst_ptr, int src_width) {
  asm volatile(
      "srai.w           %[w], %[w], 4                  \n"
      "blez             %[w], 2f                       \n"
      "vldi             $vr0, 0                        \n"

      "1:                                              \n"
      "vld              $vr1, %[src], 0                \n"
      "vld              $vr2, %[dst], 0                \n"
      "vld              $vr3, %[dst], 16               \n"
      "vilvl.b          $vr4, $vr0, $vr1               \n"
      "vilvh.b          $vr5, $vr0, $vr1               \n"
      "vadd.h           $vr2, $vr2, $vr4               \n"
      "vadd.h           $vr3, $vr3, $vr5               \n"
      "vst              $vr2, %[dst], 0                \n"
      "vst              $vr3, %[dst], 16               \n"
      "addi.d           %[src], %[src], 16             \n"
      "addi.d           %[dst], %[dst], 32             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),  // %[src]
        [dst] "+r"(dst_ptr),  // %[dst]
        [w] "+r"(src_width)   // %[w]
      :
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5");
}
#endif  // HAS_SCALEADDROW_LSX

#ifdef HAS_SCALEADDROW_16_LSX
void ScaleAddRow_16_LSX(const uint16_t* src_ptr,
                        uint32_t* dst_ptr,
                        int src_width) {
  asm volatile(
      "srai.w           %[w], %[w], 3                  \n"
      "blez             %[w], 2f                       \n"
      "vldi             $vr0, 0                        \n"

      "1:                                              \n"
      "vld              $vr1, %[src], 0                \n"
      "vld              $vr2, %[dst], 0                \n"
      "vld              $vr3, %[dst], 16               \n"
      "vilvl.h          $vr4, $vr0, $vr1               \n"
      "vilvh.h          $vr5, $vr0, $vr1               \n"
      "vadd.w           $vr2, $vr2, $vr4               \n"
      "vadd.w           $vr3, $vr3, $vr5               \n"
      "vst              $vr2, %[dst], 0                \n"
      "vst              $vr3, %[dst], 16               \n"
      "addi.d           %[src], %[src], 16             \n"
      "addi.d           %[dst], %[dst], 32             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),  // %[src]
        [dst] "+r"(dst_ptr),  // %[dst]
        [w] "+r"(src_width)   // %[w]
      :
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5");
}
#endif  // HAS_SCALEADDROW_16_LSX

#if defined(HAS_SCALEADDCOLS3_LSX) || defined(HAS_SCALEADDCOLS3_LASX)
static const uint8_t kScaleAddCols3Shuf16[] = {
    0, 1, 6,  7,  12, 13, 18, 19, 24, 25, 30, 31, 0,  0,  0,  0,
    2, 3, 8,  9,  14, 15, 20, 21, 26, 27, 0,  0,  0,  0,  0,  0,
    4, 5, 10, 11, 16, 17, 22, 23, 28, 29, 0,  0,  0,  0,  0,  0,
    0, 1, 2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 20, 21, 26, 27,
    0, 1, 2,  3,  4,  5,  6,  7,  8,  9,  16, 17, 22, 23, 28, 29,
    0, 1, 2,  3,  4,  5,  6,  7,  8,  9,  18, 19, 24, 25, 30, 31,
};
#endif

#if defined(HAS_SCALEUVADDCOLS3_LSX) || defined(HAS_SCALEUVADDCOLS3_LASX) || \
    defined(HAS_SCALEADDCOLS1_16_LSX) || defined(HAS_SCALEADDCOLS1_16_LASX)
static const uint8_t kScaleUVAddCols3Shuf[] = {
    0, 1, 2,  3,  12, 13, 14, 15, 24, 25, 26, 27, 4,  5,  6,  7,
    4, 5, 6,  7,  16, 17, 18, 19, 28, 29, 30, 31, 8,  9,  10, 11,
    8, 9, 10, 11, 20, 21, 22, 23, 0,  1,  2,  3,  12, 13, 14, 15,
    0, 1, 2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 20, 21, 22, 23,
    0, 1, 2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 24, 25, 26, 27,
    0, 1, 2,  3,  4,  5,  6,  7,  16, 17, 18, 19, 28, 29, 30, 31,
};
#endif

#ifdef HAS_SCALEUVADDCOLS3_LSX

void ScaleUVAddCols3_LSX(int dst_width,
                         int scaleval,
                         const uint16_t* src_uv,
                         uint8_t* dst_uv) {
  asm volatile(
      "vld              $vr6, %[shuf], 0               \n"
      "vld              $vr7, %[shuf], 16              \n"
      "vld              $vr8, %[shuf], 32              \n"
      "vld              $vr9, %[shuf], 48              \n"
      "vld              $vr10, %[shuf], 64             \n"
      "vld              $vr11, %[shuf], 80             \n"
      "vreplgr2vr.h     $vr12, %[scaleval]             \n"

      "1:                                              \n"
      "vld              $vr0, %[src_uv], 0             \n"
      "vld              $vr1, %[src_uv], 16            \n"
      "vld              $vr2, %[src_uv], 32            \n"
      "vshuf.b          $vr3, $vr1, $vr0, $vr6         \n"
      "vshuf.b          $vr4, $vr1, $vr0, $vr7         \n"
      "vshuf.b          $vr5, $vr1, $vr0, $vr8         \n"
      "vshuf.b          $vr3, $vr2, $vr3, $vr9         \n"
      "vshuf.b          $vr4, $vr2, $vr4, $vr10        \n"
      "vshuf.b          $vr5, $vr2, $vr5, $vr11        \n"
      "vadd.h           $vr3, $vr3, $vr4               \n"
      "vadd.h           $vr3, $vr3, $vr5               \n"
      "vmuh.hu          $vr3, $vr3, $vr12              \n"
      "vld              $vr0, %[src_uv], 48            \n"
      "vld              $vr1, %[src_uv], 64            \n"
      "vld              $vr2, %[src_uv], 80            \n"
      "addi.d           %[src_uv], %[src_uv], 96       \n"
      "vshuf.b          $vr13, $vr1, $vr0, $vr6        \n"
      "vshuf.b          $vr4, $vr1, $vr0, $vr7         \n"
      "vshuf.b          $vr5, $vr1, $vr0, $vr8         \n"
      "vshuf.b          $vr13, $vr2, $vr13, $vr9       \n"
      "vshuf.b          $vr4, $vr2, $vr4, $vr10        \n"
      "vshuf.b          $vr5, $vr2, $vr5, $vr11        \n"
      "vadd.h           $vr13, $vr13, $vr4             \n"
      "vadd.h           $vr13, $vr13, $vr5             \n"
      "vmuh.hu          $vr13, $vr13, $vr12            \n"
      "vpickev.b        $vr0, $vr13, $vr3              \n"
      "vst              $vr0, %[dst_uv], 0             \n"
      "addi.d           %[dst_uv], %[dst_uv], 16       \n"
      "addi.w           %[dst_width], %[dst_width], -8 \n"
      "bgtz             %[dst_width], 1b               \n"
      : [src_uv] "+r"(src_uv),            // %[src_uv]
        [dst_uv] "+r"(dst_uv),            // %[dst_uv]
        [dst_width] "+r"(dst_width)       // %[dst_width]
      : [scaleval] "r"(scaleval),         // %[scaleval]
        [shuf] "r"(kScaleUVAddCols3Shuf)  // %[shuf]
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5", "$vr6",
        "$vr7", "$vr8", "$vr9", "$vr10", "$vr11", "$vr12", "$vr13");
}
#endif  // HAS_SCALEUVADDCOLS3_LSX

#if defined(HAS_SCALEFILTERCOLS_LSX) || defined(HAS_SCALEFILTERCOLS_16_LSX) || \
    defined(HAS_SCALEARGBCOLS_LSX) || defined(HAS_SCALEARGBFILTERCOLS_LSX) ||  \
    defined(HAS_SCALEUVFILTERCOLS_LSX)
static const uint64_t kRamp0123[2] = {0x0000000100000000ULL,
                                      0x0000000300000002ULL};
#endif

#ifdef HAS_SCALEFILTERCOLS_LSX
void ScaleFilterCols_LSX(uint8_t* dst_ptr,
                         const uint8_t* src_ptr,
                         int dst_width,
                         int x,
                         int dx) {
  if (dst_width <= 0) {
    return;
  }
  ptrdiff_t np = dst_width & ~3;
  int rem = dst_width & 3;
  ptrdiff_t i0, i1, i2, i3;
  uint32_t p0, p1;
  asm volatile(
      "srai.w           %[w], %[w], 2                  \n"
      "blez             %[w], 2f                       \n"
      "vld              $vr0, %[ramp], 0               \n"
      "vreplgr2vr.w     $vr1, %[dx]                    \n"
      "vreplgr2vr.w     $vr2, %[x]                     \n"
      "vmul.w           $vr0, $vr1, $vr0               \n"
      "vslli.w          $vr1, $vr1, 2                  \n"
      "vadd.w           $vr2, $vr2, $vr0               \n"
      "vldi             $vr3, 0x7f                     \n"
      "vsrli.w          $vr3, $vr3, 24                 \n"
      "vaddi.wu         $vr4, $vr3, 1                  \n"

      "1:                                              \n"
      "vsrai.w          $vr5, $vr2, 16                 \n"
      "vsrai.w          $vr6, $vr2, 9                  \n"
      "vand.v           $vr6, $vr6, $vr3               \n"
      "vsub.w           $vr7, $vr4, $vr6               \n"
      "vslli.w          $vr6, $vr6, 8                  \n"
      "vor.v            $vr6, $vr6, $vr7               \n"
      "vadd.w           $vr2, $vr2, $vr1               \n"
      "vpickve2gr.w     %[i0], $vr5, 0                 \n"
      "vpickve2gr.w     %[i1], $vr5, 1                 \n"
      "vpickve2gr.w     %[i2], $vr5, 2                 \n"
      "vpickve2gr.w     %[i3], $vr5, 3                 \n"
      "ldx.h            %[p0], %[src], %[i0]           \n"
      "ldx.h            %[p1], %[src], %[i1]           \n"
      "vinsgr2vr.h      $vr5, %[p0], 0                 \n"
      "vinsgr2vr.h      $vr5, %[p1], 2                 \n"
      "ldx.h            %[p0], %[src], %[i2]           \n"
      "ldx.h            %[p1], %[src], %[i3]           \n"
      "vinsgr2vr.h      $vr5, %[p0], 4                 \n"
      "vinsgr2vr.h      $vr5, %[p1], 6                 \n"
      "vmulwev.h.bu     $vr7, $vr5, $vr6               \n"
      "vmaddwod.h.bu    $vr7, $vr5, $vr6               \n"
      "vsrari.h         $vr5, $vr7, 7                  \n"
      "vpickev.b        $vr5, $vr5, $vr5               \n"
      "vpickev.b        $vr5, $vr5, $vr5               \n"
      "vstelm.w         $vr5, %[dst], 0, 0             \n"
      "addi.d           %[dst], %[dst], 4              \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [dst] "+r"(dst_ptr),   // %[dst]
        [w] "+r"(dst_width),   // %[w]
        [i0] "=&r"(i0),        // %[i0]
        [i1] "=&r"(i1),        // %[i1]
        [i2] "=&r"(i2),        // %[i2]
        [i3] "=&r"(i3),        // %[i3]
        [p0] "=&r"(p0),        // %[p0]
        [p1] "=&r"(p1)         // %[p1]
      : [src] "r"(src_ptr),    // %[src]
        [x] "r"(x),            // %[x]
        [dx] "r"(dx),          // %[dx]
        [ramp] "r"(kRamp0123)  // %[ramp]
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5", "$vr6",
        "$vr7");
  if (rem) {
    ScaleFilterCols_C(dst_ptr, src_ptr, rem, (int)(x + np * dx), dx);
  }
}
#endif  // HAS_SCALEFILTERCOLS_LSX

#ifdef HAS_SCALEFILTERCOLS_16_LSX
void ScaleFilterCols_16_LSX(uint16_t* dst_ptr,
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
  int c_ffff = 0xffff;
  int c_8000 = 0x8000;
  if (dx > 0 && dx <= 0x20000) {
    uint32_t max_src = (uint32_t)(x_last >> 16) + 2u;
    int fast_w = dst_width >> 2;
    if (fast_w > 0 && max_src >= 8u) {
      uint64_t limit = max_src - 8u;
      uint64_t base;
      int c_mul2 = 0x02020202;
      int c_add = 0x03020100;
      asm volatile(
          "vld              $vr0, %[ramp], 0               \n"
          "vreplgr2vr.w     $vr1, %[dx]                    \n"
          "vreplgr2vr.w     $vr2, %[x]                     \n"
          "vmul.w           $vr0, $vr1, $vr0               \n"
          "vslli.w          $vr1, $vr1, 2                  \n"
          "vadd.w           $vr2, $vr2, $vr0               \n"
          "vreplgr2vr.w     $vr3, %[c_ffff]                \n"
          "vreplgr2vr.w     $vr4, %[c_8000]                \n"
          "vreplgr2vr.w     $vr8, %[c_mul2]                \n"
          "vreplgr2vr.w     $vr9, %[c_add]                 \n"

          "1:                                              \n"
          "vsrli.w          $vr5, $vr2, 16                 \n"
          "vpickve2gr.wu    %[base], $vr5, 0               \n"
          "bltu             %[limit], %[base], 2f          \n"
          "slli.d           %[base], %[base], 1            \n"
          "vldx             $vr0, %[src], %[base]          \n"
          "vshuf4i.w        $vr7, $vr5, 0x00               \n"
          "vsub.w           $vr5, $vr5, $vr7               \n"
          "vmul.w           $vr5, $vr5, $vr8               \n"
          "vadd.w           $vr5, $vr5, $vr9               \n"
          "vshuf.b          $vr7, $vr0, $vr0, $vr5         \n"
          "vand.v           $vr6, $vr2, $vr3               \n"
          "vadd.w           $vr2, $vr2, $vr1               \n"
          "vand.v           $vr0, $vr7, $vr3               \n"  // a
          "vsrli.w          $vr5, $vr7, 16                 \n"  // b
          "vsub.w           $vr5, $vr5, $vr0               \n"  // b - a
          "vslli.w          $vr0, $vr0, 16                 \n"  // a << 16
          "vadd.w           $vr0, $vr0, $vr4               \n"  // + 0x8000
          "vmadd.w          $vr0, $vr5, $vr6               \n"  // + (b - a) * f
          "vpickod.h        $vr0, $vr0, $vr0               \n"  // >> 16 & pack
          "vstelm.d         $vr0, %[dst], 0, 0             \n"
          "addi.d           %[dst], %[dst], 8              \n"
          "addi.w           %[fw], %[fw], -1               \n"
          "bnez             %[fw], 1b                      \n"

          "2:                                              \n"
          : [dst] "+r"(dst_ptr), [fw] "+r"(fast_w), [base] "=&r"(base)
          : [src] "r"(src_ptr), [x] "r"(x), [dx] "r"(dx), [c_ffff] "r"(c_ffff),
            [c_8000] "r"(c_8000), [c_mul2] "r"(c_mul2), [c_add] "r"(c_add),
            [limit] "r"(limit), [ramp] "r"(kRamp0123)
          : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5", "$vr6",
            "$vr7", "$vr8", "$vr9");
      int done = ((dst_width >> 2) - fast_w) * 4;
      dst_width -= done;
      x = (int)((uint32_t)x + (uint32_t)done * (uint32_t)dx);
    }
  }
  ptrdiff_t np = dst_width & ~3;
  int rem = dst_width & 3;
  ptrdiff_t i0, i1, i2, i3;
  uint32_t p0, p1;
  asm volatile(
      "srai.w           %[w], %[w], 2                  \n"
      "blez             %[w], 2f                       \n"
      "vld              $vr0, %[ramp], 0               \n"
      "vreplgr2vr.w     $vr1, %[dx]                    \n"
      "vreplgr2vr.w     $vr2, %[x]                     \n"
      "vmul.w           $vr0, $vr1, $vr0               \n"
      "vslli.w          $vr1, $vr1, 2                  \n"
      "vadd.w           $vr2, $vr2, $vr0               \n"
      "vreplgr2vr.w     $vr3, %[c_ffff]                \n"
      "vreplgr2vr.w     $vr4, %[c_8000]                \n"

      "1:                                              \n"
      "vsrli.w          $vr5, $vr2, 16                 \n"
      "vslli.w          $vr5, $vr5, 1                  \n"
      "vand.v           $vr6, $vr2, $vr3               \n"
      "vadd.w           $vr2, $vr2, $vr1               \n"
      "vpickve2gr.w     %[i0], $vr5, 0                 \n"
      "vpickve2gr.w     %[i1], $vr5, 1                 \n"
      "vpickve2gr.w     %[i2], $vr5, 2                 \n"
      "vpickve2gr.w     %[i3], $vr5, 3                 \n"
      "ldx.w            %[p0], %[src], %[i0]           \n"
      "ldx.w            %[p1], %[src], %[i1]           \n"
      "vinsgr2vr.w      $vr5, %[p0], 0                 \n"
      "vinsgr2vr.w      $vr5, %[p1], 1                 \n"
      "ldx.w            %[p0], %[src], %[i2]           \n"
      "ldx.w            %[p1], %[src], %[i3]           \n"
      "vinsgr2vr.w      $vr5, %[p0], 2                 \n"
      "vinsgr2vr.w      $vr5, %[p1], 3                 \n"
      "vand.v           $vr0, $vr5, $vr3               \n"  // a
      "vsrli.w          $vr5, $vr5, 16                 \n"  // b
      "vsub.w           $vr5, $vr5, $vr0               \n"  // b - a
      "vslli.w          $vr0, $vr0, 16                 \n"  // a << 16
      "vadd.w           $vr0, $vr0, $vr4               \n"  // + 0x8000
      "vmadd.w          $vr0, $vr5, $vr6               \n"  // + (b - a) * f
      "vpickod.h        $vr0, $vr0, $vr0               \n"  // >> 16 & pack
      "vstelm.d         $vr0, %[dst], 0, 0             \n"
      "addi.d           %[dst], %[dst], 8              \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [dst] "+r"(dst_ptr), [w] "+r"(dst_width), [i0] "=&r"(i0),
        [i1] "=&r"(i1), [i2] "=&r"(i2), [i3] "=&r"(i3), [p0] "=&r"(p0),
        [p1] "=&r"(p1)
      : [src] "r"(src_ptr), [x] "r"(x), [dx] "r"(dx), [c_ffff] "r"(c_ffff),
        [c_8000] "r"(c_8000), [ramp] "r"(kRamp0123)
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5", "$vr6");
  if (rem) {
    ScaleFilterCols_16_C(dst_ptr, src_ptr, rem,
                         (int)((uint32_t)x + (uint32_t)np * (uint32_t)dx), dx);
  }
}
#endif  // HAS_SCALEFILTERCOLS_16_LSX

#ifdef HAS_SCALEARGBCOLS_LSX
void ScaleARGBCols_LSX(uint8_t* dst_argb,
                       const uint8_t* src_argb,
                       int dst_width,
                       int x,
                       int dx) {
  ptrdiff_t i0, i1, i2, i3;
  uint32_t p0, p1;
  asm volatile(
      "srai.w           %[w], %[w], 2                  \n"
      "blez             %[w], 2f                       \n"
      "vld              $vr0, %[ramp], 0               \n"
      "vreplgr2vr.w     $vr1, %[dx]                    \n"
      "vreplgr2vr.w     $vr2, %[x]                     \n"
      "vmul.w           $vr0, $vr1, $vr0               \n"
      "vslli.w          $vr1, $vr1, 2                  \n"
      "vadd.w           $vr2, $vr2, $vr0               \n"

      "1:                                              \n"
      "vsrai.w          $vr3, $vr2, 16                 \n"
      "vslli.w          $vr3, $vr3, 2                  \n"
      "vadd.w           $vr2, $vr2, $vr1               \n"
      "vpickve2gr.w     %[i0], $vr3, 0                 \n"
      "vpickve2gr.w     %[i1], $vr3, 1                 \n"
      "vpickve2gr.w     %[i2], $vr3, 2                 \n"
      "vpickve2gr.w     %[i3], $vr3, 3                 \n"
      "ldx.w            %[p0], %[src], %[i0]           \n"
      "ldx.w            %[p1], %[src], %[i1]           \n"
      "vinsgr2vr.w      $vr0, %[p0], 0                 \n"
      "vinsgr2vr.w      $vr0, %[p1], 1                 \n"
      "ldx.w            %[p0], %[src], %[i2]           \n"
      "ldx.w            %[p1], %[src], %[i3]           \n"
      "vinsgr2vr.w      $vr0, %[p0], 2                 \n"
      "vinsgr2vr.w      $vr0, %[p1], 3                 \n"
      "vst              $vr0, %[dst], 0                \n"
      "addi.d           %[dst], %[dst], 16             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [dst] "+r"(dst_argb),  // %[dst]
        [w] "+r"(dst_width),   // %[w]
        [i0] "=&r"(i0),        // %[i0]
        [i1] "=&r"(i1),        // %[i1]
        [i2] "=&r"(i2),        // %[i2]
        [i3] "=&r"(i3),        // %[i3]
        [p0] "=&r"(p0),        // %[p0]
        [p1] "=&r"(p1)         // %[p1]
      : [src] "r"(src_argb),   // %[src]
        [x] "r"(x),            // %[x]
        [dx] "r"(dx),          // %[dx]
        [ramp] "r"(kRamp0123)  // %[ramp]
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3");
}
#endif  // HAS_SCALEARGBCOLS_LSX

#ifdef HAS_SCALEARGBFILTERCOLS_LSX
void ScaleARGBFilterCols_LSX(uint8_t* dst_argb,
                             const uint8_t* src_argb,
                             int dst_width,
                             int x,
                             int dx) {
  if (dst_width <= 0) {
    return;
  }
  ptrdiff_t np = dst_width & ~3;
  int rem = dst_width & 3;
  ptrdiff_t i0, i1, i2, i3;
  uint64_t p0, p1;
  asm volatile(
      "srai.w           %[w], %[w], 2                  \n"
      "blez             %[w], 2f                       \n"
      "vld              $vr0, %[ramp], 0               \n"
      "vreplgr2vr.w     $vr1, %[dx]                    \n"
      "vreplgr2vr.w     $vr2, %[x]                     \n"
      "vmul.w           $vr0, $vr1, $vr0               \n"
      "vslli.w          $vr1, $vr1, 2                  \n"
      "vadd.w           $vr2, $vr2, $vr0               \n"
      "vldi             $vr3, 0x7f                     \n"

      "1:                                              \n"
      "vsrai.w          $vr4, $vr2, 16                 \n"
      "vslli.w          $vr4, $vr4, 2                  \n"
      "vsrai.w          $vr5, $vr2, 9                  \n"
      "vadd.w           $vr2, $vr2, $vr1               \n"
      "vand.v           $vr5, $vr5, $vr3               \n"
      "vshuf4i.b        $vr5, $vr5, 0x00               \n"
      "vxor.v           $vr6, $vr5, $vr3               \n"
      "vilvl.b          $vr7, $vr5, $vr6               \n"
      "vilvh.b          $vr8, $vr5, $vr6               \n"
      "vpickve2gr.w     %[i0], $vr4, 0                 \n"
      "vpickve2gr.w     %[i1], $vr4, 1                 \n"
      "vpickve2gr.w     %[i2], $vr4, 2                 \n"
      "vpickve2gr.w     %[i3], $vr4, 3                 \n"
      "ldx.d            %[p0], %[src], %[i0]           \n"
      "ldx.d            %[p1], %[src], %[i1]           \n"
      "vinsgr2vr.d      $vr4, %[p0], 0                 \n"
      "vinsgr2vr.d      $vr4, %[p1], 1                 \n"
      "ldx.d            %[p0], %[src], %[i2]           \n"
      "ldx.d            %[p1], %[src], %[i3]           \n"
      "vinsgr2vr.d      $vr5, %[p0], 0                 \n"
      "vinsgr2vr.d      $vr5, %[p1], 1                 \n"
      "vpickev.w        $vr6, $vr5, $vr4               \n"
      "vpickod.w        $vr4, $vr5, $vr4               \n"
      "vilvl.b          $vr5, $vr4, $vr6               \n"
      "vilvh.b          $vr4, $vr4, $vr6               \n"
      "vmulwev.h.bu     $vr6, $vr5, $vr7               \n"
      "vmaddwod.h.bu    $vr6, $vr5, $vr7               \n"
      "vmulwev.h.bu     $vr7, $vr4, $vr8               \n"
      "vmaddwod.h.bu    $vr7, $vr4, $vr8               \n"
      "vsrani.b.h       $vr7, $vr6, 7                  \n"
      "vst              $vr7, %[dst], 0                \n"
      "addi.d           %[dst], %[dst], 16             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [dst] "+r"(dst_argb),  // %[dst]
        [w] "+r"(dst_width),   // %[w]
        [i0] "=&r"(i0),        // %[i0]
        [i1] "=&r"(i1),        // %[i1]
        [i2] "=&r"(i2),        // %[i2]
        [i3] "=&r"(i3),        // %[i3]
        [p0] "=&r"(p0),        // %[p0]
        [p1] "=&r"(p1)         // %[p1]
      : [src] "r"(src_argb),   // %[src]
        [x] "r"(x),            // %[x]
        [dx] "r"(dx),          // %[dx]
        [ramp] "r"(kRamp0123)  // %[ramp]
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5", "$vr6",
        "$vr7", "$vr8");
  if (rem) {
    ScaleARGBFilterCols_C(dst_argb, src_argb, rem, (int)(x + np * dx), dx);
  }
}
#endif  // HAS_SCALEARGBFILTERCOLS_LSX

#ifdef HAS_SCALEUVFILTERCOLS_LSX
void ScaleUVFilterCols_LSX(uint8_t* dst_uv,
                           const uint8_t* src_uv,
                           int dst_width,
                           int x,
                           int dx) {
  if (dst_width <= 0) {
    return;
  }
  ptrdiff_t np = dst_width & ~3;
  int rem = dst_width & 3;
  ptrdiff_t i0, i1, i2, i3;
  uint32_t p0, p1;
  asm volatile(
      "srai.w           %[w], %[w], 2                  \n"
      "blez             %[w], 2f                       \n"
      "vld              $vr0, %[ramp], 0               \n"
      "vreplgr2vr.w     $vr1, %[dx]                    \n"
      "vreplgr2vr.w     $vr2, %[x]                     \n"
      "vmul.w           $vr0, $vr1, $vr0               \n"
      "vslli.w          $vr1, $vr1, 2                  \n"
      "vadd.w           $vr2, $vr2, $vr0               \n"
      "vldi             $vr3, 0x7f                     \n"
      "vsrli.w          $vr3, $vr3, 24                 \n"
      "vaddi.wu         $vr4, $vr3, 1                  \n"

      "1:                                              \n"
      "vsrai.w          $vr5, $vr2, 16                 \n"
      "vslli.w          $vr5, $vr5, 1                  \n"
      "vsrai.w          $vr6, $vr2, 9                  \n"
      "vand.v           $vr6, $vr6, $vr3               \n"
      "vsub.w           $vr7, $vr4, $vr6               \n"
      "vslli.w          $vr6, $vr6, 8                  \n"
      "vor.v            $vr6, $vr6, $vr7               \n"
      "vshuf4i.b        $vr6, $vr6, 0x44               \n"
      "vadd.w           $vr2, $vr2, $vr1               \n"
      "vpickve2gr.w     %[i0], $vr5, 0                 \n"
      "vpickve2gr.w     %[i1], $vr5, 1                 \n"
      "vpickve2gr.w     %[i2], $vr5, 2                 \n"
      "vpickve2gr.w     %[i3], $vr5, 3                 \n"
      "ldx.w            %[p0], %[src], %[i0]           \n"
      "ldx.w            %[p1], %[src], %[i1]           \n"
      "vinsgr2vr.w      $vr5, %[p0], 0                 \n"
      "vinsgr2vr.w      $vr5, %[p1], 1                 \n"
      "ldx.w            %[p0], %[src], %[i2]           \n"
      "ldx.w            %[p1], %[src], %[i3]           \n"
      "vinsgr2vr.w      $vr5, %[p0], 2                 \n"
      "vinsgr2vr.w      $vr5, %[p1], 3                 \n"
      "vshuf4i.b        $vr5, $vr5, 0xd8               \n"
      "vmulwev.h.bu     $vr7, $vr5, $vr6               \n"
      "vmaddwod.h.bu    $vr7, $vr5, $vr6               \n"
      "vsrari.h         $vr5, $vr7, 7                  \n"
      "vpickev.b        $vr5, $vr5, $vr5               \n"
      "vstelm.d         $vr5, %[dst], 0, 0             \n"
      "addi.d           %[dst], %[dst], 8              \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [dst] "+r"(dst_uv),    // %[dst]
        [w] "+r"(dst_width),   // %[w]
        [i0] "=&r"(i0),        // %[i0]
        [i1] "=&r"(i1),        // %[i1]
        [i2] "=&r"(i2),        // %[i2]
        [i3] "=&r"(i3),        // %[i3]
        [p0] "=&r"(p0),        // %[p0]
        [p1] "=&r"(p1)         // %[p1]
      : [src] "r"(src_uv),     // %[src]
        [x] "r"(x),            // %[x]
        [dx] "r"(dx),          // %[dx]
        [ramp] "r"(kRamp0123)  // %[ramp]
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5", "$vr6",
        "$vr7");
  if (rem) {
    ScaleUVFilterCols_C(dst_uv, src_uv, rem, (int)(x + np * dx), dx);
  }
}
#endif  // HAS_SCALEUVFILTERCOLS_LSX

#if defined(HAS_SCALEROWDOWN34_LSX) || defined(HAS_SCALEROWDOWN34_LASX)
static const uint64_t kScale34Shuf[2] = {0x0908070504030100ULL,
                                         0x000000000f0d0c0bULL};
static const uint64_t kScale34BoxLo[2] = {0x0504030202010100ULL,
                                          0x0000000007060605ULL};
static const uint64_t kScale34BoxHi[2] = {0x0d0c0b0a0a090908ULL,
                                          0x000000000f0e0e0dULL};
static const uint64_t kScale34BoxWt[2] = {0x0103030102020103ULL,
                                          0x0000000003010202ULL};
static const uint64_t kScale34Pack12[2] = {0x0908050403020100ULL,
                                           0x000000000d0c0b0aULL};
#endif

#ifdef HAS_SCALEROWDOWN34_LSX

void ScaleRowDown34_LSX(const uint8_t* src_ptr,
                        ptrdiff_t src_stride,
                        uint8_t* dst,
                        int dst_width) {
  int count = dst_width / 12;
  (void)src_stride;
  asm volatile(
      "blez             %[cnt], 2f                     \n"
      "vld              $vr1, %[shuf], 0               \n"

      "1:                                              \n"
      "vld              $vr0, %[src], 0                \n"
      "vshuf.b          $vr0, $vr0, $vr0, $vr1         \n"
      "vstelm.d         $vr0, %[dst], 0, 0             \n"
      "vstelm.w         $vr0, %[dst], 8, 2             \n"
      "addi.d           %[src], %[src], 16             \n"
      "addi.d           %[dst], %[dst], 12             \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),      // %[src]
        [dst] "+r"(dst),          // %[dst]
        [cnt] "+r"(count)         // %[cnt]
      : [shuf] "r"(kScale34Shuf)  // %[shuf]
      : "memory", "$vr0", "$vr1");
}

void ScaleRowDown34_0_Box_LSX(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* d,
                              int dst_width) {
  const uint8_t* src_nex = src_ptr + src_stride;
  int count = dst_width / 12;
  asm volatile(
      "blez             %[cnt], 2f                     \n"
      "vld              $vr0, %[lo], 0                 \n"
      "vld              $vr1, %[hi], 0                 \n"
      "vld              $vr2, %[wt], 0                 \n"
      "vld              $vr3, %[pack], 0               \n"

      "1:                                              \n"
      "vld              $vr4, %[src], 0                \n"
      "vld              $vr5, %[nex], 0                \n"
      "vshuf.b          $vr6, $vr4, $vr4, $vr0         \n"
      "vshuf.b          $vr7, $vr4, $vr4, $vr1         \n"
      "vshuf.b          $vr8, $vr5, $vr5, $vr0         \n"
      "vshuf.b          $vr9, $vr5, $vr5, $vr1         \n"
      "vmulwev.h.bu     $vr4, $vr6, $vr2               \n"
      "vmaddwod.h.bu    $vr4, $vr6, $vr2               \n"
      "vmulwev.h.bu     $vr5, $vr7, $vr2               \n"
      "vmaddwod.h.bu    $vr5, $vr7, $vr2               \n"
      "vmulwev.h.bu     $vr6, $vr8, $vr2               \n"
      "vmaddwod.h.bu    $vr6, $vr8, $vr2               \n"
      "vmulwev.h.bu     $vr7, $vr9, $vr2               \n"
      "vmaddwod.h.bu    $vr7, $vr9, $vr2               \n"
      "vsrari.h         $vr4, $vr4, 2                  \n"
      "vsrari.h         $vr5, $vr5, 2                  \n"
      "vsrari.h         $vr6, $vr6, 2                  \n"
      "vsrari.h         $vr7, $vr7, 2                  \n"
      "vslli.h          $vr8, $vr4, 1                  \n"
      "vslli.h          $vr9, $vr5, 1                  \n"
      "vadd.h           $vr4, $vr4, $vr8               \n"
      "vadd.h           $vr5, $vr5, $vr9               \n"
      "vadd.h           $vr4, $vr4, $vr6               \n"
      "vadd.h           $vr5, $vr5, $vr7               \n"
      "vsrarni.b.h      $vr5, $vr4, 2                  \n"
      "vshuf.b          $vr5, $vr5, $vr5, $vr3         \n"
      "vstelm.d         $vr5, %[dst], 0, 0             \n"
      "vstelm.w         $vr5, %[dst], 8, 2             \n"
      "addi.d           %[src], %[src], 16             \n"
      "addi.d           %[nex], %[nex], 16             \n"
      "addi.d           %[dst], %[dst], 12             \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),        // %[src]
        [nex] "+r"(src_nex),        // %[nex]
        [dst] "+r"(d),              // %[dst]
        [cnt] "+r"(count)           // %[cnt]
      : [lo] "r"(kScale34BoxLo),    // %[lo]
        [hi] "r"(kScale34BoxHi),    // %[hi]
        [wt] "r"(kScale34BoxWt),    // %[wt]
        [pack] "r"(kScale34Pack12)  // %[pack]
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5", "$vr6",
        "$vr7", "$vr8", "$vr9");
}

void ScaleRowDown34_1_Box_LSX(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* d,
                              int dst_width) {
  const uint8_t* src_nex = src_ptr + src_stride;
  int count = dst_width / 12;
  asm volatile(
      "blez             %[cnt], 2f                     \n"
      "vld              $vr0, %[lo], 0                 \n"
      "vld              $vr1, %[hi], 0                 \n"
      "vld              $vr2, %[wt], 0                 \n"
      "vld              $vr3, %[pack], 0               \n"

      "1:                                              \n"
      "vld              $vr4, %[src], 0                \n"
      "vld              $vr5, %[nex], 0                \n"
      "vshuf.b          $vr6, $vr4, $vr4, $vr0         \n"
      "vshuf.b          $vr7, $vr4, $vr4, $vr1         \n"
      "vshuf.b          $vr8, $vr5, $vr5, $vr0         \n"
      "vshuf.b          $vr9, $vr5, $vr5, $vr1         \n"
      "vmulwev.h.bu     $vr4, $vr6, $vr2               \n"
      "vmaddwod.h.bu    $vr4, $vr6, $vr2               \n"
      "vmulwev.h.bu     $vr5, $vr7, $vr2               \n"
      "vmaddwod.h.bu    $vr5, $vr7, $vr2               \n"
      "vmulwev.h.bu     $vr6, $vr8, $vr2               \n"
      "vmaddwod.h.bu    $vr6, $vr8, $vr2               \n"
      "vmulwev.h.bu     $vr7, $vr9, $vr2               \n"
      "vmaddwod.h.bu    $vr7, $vr9, $vr2               \n"
      "vsrari.h         $vr4, $vr4, 2                  \n"
      "vsrari.h         $vr5, $vr5, 2                  \n"
      "vsrari.h         $vr6, $vr6, 2                  \n"
      "vsrari.h         $vr7, $vr7, 2                  \n"
      "vadd.h           $vr4, $vr4, $vr6               \n"
      "vadd.h           $vr5, $vr5, $vr7               \n"
      "vsrarni.b.h      $vr5, $vr4, 1                  \n"
      "vshuf.b          $vr5, $vr5, $vr5, $vr3         \n"
      "vstelm.d         $vr5, %[dst], 0, 0             \n"
      "vstelm.w         $vr5, %[dst], 8, 2             \n"
      "addi.d           %[src], %[src], 16             \n"
      "addi.d           %[nex], %[nex], 16             \n"
      "addi.d           %[dst], %[dst], 12             \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),        // %[src]
        [nex] "+r"(src_nex),        // %[nex]
        [dst] "+r"(d),              // %[dst]
        [cnt] "+r"(count)           // %[cnt]
      : [lo] "r"(kScale34BoxLo),    // %[lo]
        [hi] "r"(kScale34BoxHi),    // %[hi]
        [wt] "r"(kScale34BoxWt),    // %[wt]
        [pack] "r"(kScale34Pack12)  // %[pack]
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5", "$vr6",
        "$vr7", "$vr8", "$vr9");
}
#endif  // HAS_SCALEROWDOWN34_LSX

#ifdef HAS_SCALEROWDOWN4_16_LSX
void ScaleRowDown4_16_LSX(const uint16_t* src_ptr,
                          ptrdiff_t src_stride,
                          uint16_t* dst,
                          int dst_width) {
  (void)src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 2                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "vld              $vr0, %[src], 0                \n"
      "vld              $vr1, %[src], 16               \n"
      "vpickev.h        $vr0, $vr1, $vr0               \n"
      "vpickod.h        $vr0, $vr0, $vr0               \n"
      "vstelm.d         $vr0, %[dst], 0, 0             \n"
      "addi.d           %[src], %[src], 32             \n"
      "addi.d           %[dst], %[dst], 8              \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),  // %[src]
        [dst] "+r"(dst),      // %[dst]
        [w] "+r"(dst_width)   // %[w]
      :
      : "memory", "$vr0", "$vr1");
}

void ScaleRowDown4Box_16_LSX(const uint16_t* src_ptr,
                             ptrdiff_t src_stride,
                             uint16_t* dst,
                             int dst_width) {
  const uint16_t* ptr1 = src_ptr + src_stride;
  const uint16_t* ptr2 = ptr1 + src_stride;
  const uint16_t* ptr3 = ptr2 + src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 2                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "vld              $vr0, %[p0], 0                 \n"
      "vld              $vr1, %[p0], 16                \n"
      "vld              $vr2, %[p1], 0                 \n"
      "vld              $vr3, %[p1], 16                \n"
      "vld              $vr4, %[p2], 0                 \n"
      "vld              $vr5, %[p2], 16                \n"
      "vld              $vr6, %[p3], 0                 \n"
      "vld              $vr7, %[p3], 16                \n"
      "vhaddw.wu.hu     $vr0, $vr0, $vr0               \n"
      "vhaddw.wu.hu     $vr1, $vr1, $vr1               \n"
      "vhaddw.wu.hu     $vr2, $vr2, $vr2               \n"
      "vhaddw.wu.hu     $vr3, $vr3, $vr3               \n"
      "vhaddw.wu.hu     $vr4, $vr4, $vr4               \n"
      "vhaddw.wu.hu     $vr5, $vr5, $vr5               \n"
      "vhaddw.wu.hu     $vr6, $vr6, $vr6               \n"
      "vhaddw.wu.hu     $vr7, $vr7, $vr7               \n"
      "vadd.w           $vr0, $vr0, $vr2               \n"
      "vadd.w           $vr1, $vr1, $vr3               \n"
      "vadd.w           $vr4, $vr4, $vr6               \n"
      "vadd.w           $vr5, $vr5, $vr7               \n"
      "vadd.w           $vr0, $vr0, $vr4               \n"
      "vadd.w           $vr1, $vr1, $vr5               \n"
      "vpickev.w        $vr2, $vr1, $vr0               \n"
      "vpickod.w        $vr3, $vr1, $vr0               \n"
      "vadd.w           $vr0, $vr2, $vr3               \n"
      "vsrlrni.h.w      $vr0, $vr0, 4                  \n"
      "vstelm.d         $vr0, %[dst], 0, 0             \n"
      "addi.d           %[p0], %[p0], 32               \n"
      "addi.d           %[p1], %[p1], 32               \n"
      "addi.d           %[p2], %[p2], 32               \n"
      "addi.d           %[p3], %[p3], 32               \n"
      "addi.d           %[dst], %[dst], 8              \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [p0] "+r"(src_ptr),  // %[p0]
        [p1] "+r"(ptr1),     // %[p1]
        [p2] "+r"(ptr2),     // %[p2]
        [p3] "+r"(ptr3),     // %[p3]
        [dst] "+r"(dst),     // %[dst]
        [w] "+r"(dst_width)  // %[w]
      :
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5", "$vr6",
        "$vr7");
}
#endif  // HAS_SCALEROWDOWN4_16_LSX

#if defined(HAS_SCALEROWDOWN34_16_LSX) || defined(HAS_SCALEROWDOWN34_16_LASX)
static const uint8_t kScale34_16ShufA[16] = {0,  1,  2,  3,  6, 7, 8, 9,
                                             10, 11, 14, 15, 0, 0, 0, 0};
static const uint8_t kScale34_16ShufB[16] = {2,  3,  4,  5,  4, 5, 10, 11,
                                             12, 13, 12, 13, 0, 0, 0,  0};
static const uint8_t kScale34_16ShufC[16] = {0,  1,  4,  5,  6, 7, 8, 9,
                                             12, 13, 14, 15, 0, 0, 0, 0};
#endif

#ifdef HAS_SCALEROWDOWN34_16_LSX
void ScaleRowDown34_16_LSX(const uint16_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint16_t* dst,
                           int dst_width) {
  int count = dst_width / 6;
  (void)src_stride;
  asm volatile(
      "blez             %[cnt], 2f                     \n"
      "vld              $vr1, %[shuf], 0               \n"

      "1:                                              \n"
      "vld              $vr0, %[src], 0                \n"
      "vshuf.b          $vr0, $vr0, $vr0, $vr1         \n"
      "vstelm.d         $vr0, %[dst], 0, 0             \n"
      "vstelm.w         $vr0, %[dst], 8, 2             \n"
      "addi.d           %[src], %[src], 16             \n"
      "addi.d           %[dst], %[dst], 12             \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),          // %[src]
        [dst] "+r"(dst),              // %[dst]
        [cnt] "+r"(count)             // %[cnt]
      : [shuf] "r"(kScale34_16ShufA)  // %[shuf]
      : "memory", "$vr0", "$vr1");
}

void ScaleRowDown34_0_Box_16_LSX(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* d,
                                 int dst_width) {
  const uint16_t* src_nex = src_ptr + src_stride;
  int count = dst_width / 6;
  asm volatile(
      "blez             %[cnt], 2f                     \n"
      "vld              $vr0, %[sa], 0                 \n"
      "vld              $vr1, %[sb], 0                 \n"
      "vld              $vr2, %[sc], 0                 \n"

      "1:                                              \n"
      "vld              $vr3, %[src], 0                \n"
      "vld              $vr4, %[nex], 0                \n"
      "vshuf.b          $vr5, $vr3, $vr3, $vr0         \n"
      "vshuf.b          $vr6, $vr3, $vr3, $vr1         \n"
      "vshuf.b          $vr7, $vr3, $vr3, $vr2         \n"
      "vavg.hu          $vr6, $vr7, $vr6               \n"
      "vavgr.hu         $vr5, $vr5, $vr6               \n"
      "vshuf.b          $vr6, $vr4, $vr4, $vr0         \n"
      "vshuf.b          $vr7, $vr4, $vr4, $vr1         \n"
      "vshuf.b          $vr8, $vr4, $vr4, $vr2         \n"
      "vavg.hu          $vr7, $vr8, $vr7               \n"
      "vavgr.hu         $vr6, $vr6, $vr7               \n"
      "vavg.hu          $vr7, $vr5, $vr6               \n"
      "vavgr.hu         $vr5, $vr5, $vr7               \n"
      "vstelm.d         $vr5, %[dst], 0, 0             \n"
      "vstelm.w         $vr5, %[dst], 8, 2             \n"
      "addi.d           %[src], %[src], 16             \n"
      "addi.d           %[nex], %[nex], 16             \n"
      "addi.d           %[dst], %[dst], 12             \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),         // %[src]
        [nex] "+r"(src_nex),         // %[nex]
        [dst] "+r"(d),               // %[dst]
        [cnt] "+r"(count)            // %[cnt]
      : [sa] "r"(kScale34_16ShufA),  // %[sa]
        [sb] "r"(kScale34_16ShufB),  // %[sb]
        [sc] "r"(kScale34_16ShufC)   // %[sc]
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5", "$vr6",
        "$vr7", "$vr8");
}

void ScaleRowDown34_1_Box_16_LSX(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* d,
                                 int dst_width) {
  const uint16_t* src_nex = src_ptr + src_stride;
  int count = dst_width / 6;
  asm volatile(
      "blez             %[cnt], 2f                     \n"
      "vld              $vr0, %[sa], 0                 \n"
      "vld              $vr1, %[sb], 0                 \n"
      "vld              $vr2, %[sc], 0                 \n"

      "1:                                              \n"
      "vld              $vr3, %[src], 0                \n"
      "vld              $vr4, %[nex], 0                \n"
      "vshuf.b          $vr5, $vr3, $vr3, $vr0         \n"
      "vshuf.b          $vr6, $vr3, $vr3, $vr1         \n"
      "vshuf.b          $vr7, $vr3, $vr3, $vr2         \n"
      "vavg.hu          $vr6, $vr7, $vr6               \n"
      "vavgr.hu         $vr5, $vr5, $vr6               \n"
      "vshuf.b          $vr6, $vr4, $vr4, $vr0         \n"
      "vshuf.b          $vr7, $vr4, $vr4, $vr1         \n"
      "vshuf.b          $vr8, $vr4, $vr4, $vr2         \n"
      "vavg.hu          $vr7, $vr8, $vr7               \n"
      "vavgr.hu         $vr6, $vr6, $vr7               \n"
      "vavgr.hu         $vr5, $vr5, $vr6               \n"
      "vstelm.d         $vr5, %[dst], 0, 0             \n"
      "vstelm.w         $vr5, %[dst], 8, 2             \n"
      "addi.d           %[src], %[src], 16             \n"
      "addi.d           %[nex], %[nex], 16             \n"
      "addi.d           %[dst], %[dst], 12             \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),         // %[src]
        [nex] "+r"(src_nex),         // %[nex]
        [dst] "+r"(d),               // %[dst]
        [cnt] "+r"(count)            // %[cnt]
      : [sa] "r"(kScale34_16ShufA),  // %[sa]
        [sb] "r"(kScale34_16ShufB),  // %[sb]
        [sc] "r"(kScale34_16ShufC)   // %[sc]
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5", "$vr6",
        "$vr7", "$vr8");
}
#endif  // HAS_SCALEROWDOWN34_16_LSX

#if defined(HAS_SCALEROWDOWN38_16_LSX) || defined(HAS_SCALEROWDOWN38_16_LASX)
static const uint8_t kScale38_16Shuf[16] = {0,  1,  6,  7,  12, 13, 16, 17,
                                            22, 23, 28, 29, 0,  0,  0,  0};
static const uint32_t kScale38_2Box16Mul[4] = {65536u / 6u, 65536u / 6u,
                                               65536u / 4u, 0};
static const uint32_t kScale38_3Box16Mul[4] = {65536u / 9u, 65536u / 9u,
                                               65536u / 6u, 0};
#endif

#ifdef HAS_SCALEROWDOWN38_16_LSX
void ScaleRowDown38_16_LSX(const uint16_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint16_t* dst,
                           int dst_width) {
  int count = dst_width / 6;
  (void)src_stride;
  asm volatile(
      "blez             %[cnt], 2f                     \n"
      "vld              $vr2, %[shuf], 0               \n"

      "1:                                              \n"
      "vld              $vr0, %[src], 0                \n"
      "vld              $vr1, %[src], 16               \n"
      "vshuf.b          $vr0, $vr1, $vr0, $vr2         \n"
      "vstelm.d         $vr0, %[dst], 0, 0             \n"
      "vstelm.w         $vr0, %[dst], 8, 2             \n"
      "addi.d           %[src], %[src], 32             \n"
      "addi.d           %[dst], %[dst], 12             \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),         // %[src]
        [dst] "+r"(dst),             // %[dst]
        [cnt] "+r"(count)            // %[cnt]
      : [shuf] "r"(kScale38_16Shuf)  // %[shuf]
      : "memory", "$vr0", "$vr1", "$vr2");
}

void ScaleRowDown38_2_Box_16_LSX(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* dst_ptr,
                                 int dst_width) {
  const uint16_t* src_nex = src_ptr + src_stride;
  int count = dst_width / 3;
  asm volatile(
      "blez             %[cnt], 2f                     \n"
      "vld              $vr6, %[mul], 0                \n"

      "1:                                              \n"
      "vld              $vr0, %[src], 0                \n"
      "vld              $vr1, %[nex], 0                \n"
      "vaddwev.w.hu     $vr2, $vr0, $vr1               \n"
      "vaddwod.w.hu     $vr3, $vr0, $vr1               \n"
      "vadd.w           $vr4, $vr2, $vr3               \n"
      "vshuf4i.w        $vr4, $vr4, 0x38               \n"
      "vilvl.w          $vr5, $vr3, $vr2               \n"
      "vbsrl.v          $vr5, $vr5, 8                  \n"
      "vadd.w           $vr4, $vr4, $vr5               \n"
      "vmul.w           $vr4, $vr4, $vr6               \n"
      "vsrlni.h.w       $vr4, $vr4, 16                 \n"
      "vstelm.w         $vr4, %[dst], 0, 0             \n"
      "vstelm.h         $vr4, %[dst], 4, 2             \n"
      "addi.d           %[src], %[src], 16             \n"
      "addi.d           %[nex], %[nex], 16             \n"
      "addi.d           %[dst], %[dst], 6              \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),           // %[src]
        [nex] "+r"(src_nex),           // %[nex]
        [dst] "+r"(dst_ptr),           // %[dst]
        [cnt] "+r"(count)              // %[cnt]
      : [mul] "r"(kScale38_2Box16Mul)  // %[mul]
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5", "$vr6");
}

void ScaleRowDown38_3_Box_16_LSX(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* dst_ptr,
                                 int dst_width) {
  const uint16_t* ptr1 = src_ptr + src_stride;
  const uint16_t* ptr2 = ptr1 + src_stride;
  int count = dst_width / 3;
  asm volatile(
      "blez             %[cnt], 2f                     \n"
      "vld              $vr7, %[mul], 0                \n"
      "vldi             $vr8, 0                        \n"

      "1:                                              \n"
      "vld              $vr0, %[p0], 0                 \n"
      "vld              $vr1, %[p1], 0                 \n"
      "vld              $vr4, %[p2], 0                 \n"
      "vaddwev.w.hu     $vr2, $vr0, $vr1               \n"
      "vaddwod.w.hu     $vr3, $vr0, $vr1               \n"
      "vaddwev.w.hu     $vr5, $vr4, $vr8               \n"
      "vaddwod.w.hu     $vr6, $vr4, $vr8               \n"
      "vadd.w           $vr2, $vr2, $vr5               \n"
      "vadd.w           $vr3, $vr3, $vr6               \n"
      "vadd.w           $vr4, $vr2, $vr3               \n"
      "vshuf4i.w        $vr4, $vr4, 0x38               \n"
      "vilvl.w          $vr5, $vr3, $vr2               \n"
      "vbsrl.v          $vr5, $vr5, 8                  \n"
      "vadd.w           $vr4, $vr4, $vr5               \n"
      "vmul.w           $vr4, $vr4, $vr7               \n"
      "vsrlni.h.w       $vr4, $vr4, 16                 \n"
      "vstelm.w         $vr4, %[dst], 0, 0             \n"
      "vstelm.h         $vr4, %[dst], 4, 2             \n"
      "addi.d           %[p0], %[p0], 16               \n"
      "addi.d           %[p1], %[p1], 16               \n"
      "addi.d           %[p2], %[p2], 16               \n"
      "addi.d           %[dst], %[dst], 6              \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"

      "2:                                              \n"
      : [p0] "+r"(src_ptr),            // %[p0]
        [p1] "+r"(ptr1),               // %[p1]
        [p2] "+r"(ptr2),               // %[p2]
        [dst] "+r"(dst_ptr),           // %[dst]
        [cnt] "+r"(count)              // %[cnt]
      : [mul] "r"(kScale38_3Box16Mul)  // %[mul]
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5", "$vr6",
        "$vr7", "$vr8");
}
#endif  // HAS_SCALEROWDOWN38_16_LSX

#ifdef HAS_SCALEROWUP2_LINEAR_LSX
void ScaleRowUp2_Linear_LSX(const uint8_t* src_ptr,
                            uint8_t* dst_ptr,
                            int dst_width) {
  asm volatile(
      "srai.w           %[w], %[w], 5                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "vld              $vr0, %[src], 0                \n"
      "vld              $vr1, %[src], 1                \n"
      "vavg.bu          $vr2, $vr0, $vr1               \n"
      "vavgr.bu         $vr0, $vr0, $vr2               \n"
      "vavgr.bu         $vr1, $vr1, $vr2               \n"
      "vilvl.b          $vr2, $vr1, $vr0               \n"
      "vilvh.b          $vr3, $vr1, $vr0               \n"
      "vst              $vr2, %[dst], 0                \n"
      "vst              $vr3, %[dst], 16               \n"
      "addi.d           %[src], %[src], 16             \n"
      "addi.d           %[dst], %[dst], 32             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),  // %[src]
        [dst] "+r"(dst_ptr),  // %[dst]
        [w] "+r"(dst_width)   // %[w]
      :
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3");
}
#endif  // HAS_SCALEROWUP2_LINEAR_LSX

#ifdef HAS_SCALEROWUP2_BILINEAR_LSX
void ScaleRowUp2_Bilinear_LSX(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* dst_ptr,
                              ptrdiff_t dst_stride,
                              int dst_width) {
  const uint8_t* src_nex = src_ptr + src_stride;
  uint8_t* dst_nex = dst_ptr + dst_stride;
  uint64_t r0, r1;
  asm volatile(
      "srai.w           %[w], %[w], 4                  \n"
      "blez             %[w], 2f                       \n"
      "vldi             $vr6, 0                        \n"

      "1:                                              \n"
      "ld.d             %[r0], %[s], 0                 \n"
      "ld.d             %[r1], %[s], 1                 \n"
      "vinsgr2vr.d      $vr0, %[r0], 0                 \n"
      "vinsgr2vr.d      $vr1, %[r1], 0                 \n"
      "ld.d             %[r0], %[t], 0                 \n"
      "ld.d             %[r1], %[t], 1                 \n"
      "vinsgr2vr.d      $vr2, %[r0], 0                 \n"
      "vinsgr2vr.d      $vr3, %[r1], 0                 \n"
      "vilvl.b          $vr0, $vr6, $vr0               \n"
      "vilvl.b          $vr1, $vr6, $vr1               \n"
      "vilvl.b          $vr2, $vr6, $vr2               \n"
      "vilvl.b          $vr3, $vr6, $vr3               \n"
      "vadd.h           $vr4, $vr0, $vr2               \n"
      "vadd.h           $vr5, $vr1, $vr3               \n"
      "vslli.h          $vr0, $vr0, 1                  \n"
      "vadd.h           $vr0, $vr0, $vr4               \n"
      "vslli.h          $vr1, $vr1, 1                  \n"
      "vadd.h           $vr1, $vr1, $vr5               \n"
      "vslli.h          $vr2, $vr2, 1                  \n"
      "vadd.h           $vr2, $vr2, $vr4               \n"
      "vslli.h          $vr3, $vr3, 1                  \n"
      "vadd.h           $vr3, $vr3, $vr5               \n"
      "vadd.h           $vr4, $vr0, $vr1               \n"
      "vslli.h          $vr0, $vr0, 1                  \n"
      "vadd.h           $vr0, $vr0, $vr4               \n"
      "vslli.h          $vr1, $vr1, 1                  \n"
      "vadd.h           $vr1, $vr1, $vr4               \n"
      "vsrlri.h         $vr0, $vr0, 4                  \n"
      "vsrlri.h         $vr1, $vr1, 4                  \n"
      "vpackev.b        $vr0, $vr1, $vr0               \n"
      "vst              $vr0, %[d], 0                  \n"
      "vadd.h           $vr4, $vr2, $vr3               \n"
      "vslli.h          $vr2, $vr2, 1                  \n"
      "vadd.h           $vr2, $vr2, $vr4               \n"
      "vslli.h          $vr3, $vr3, 1                  \n"
      "vadd.h           $vr3, $vr3, $vr4               \n"
      "vsrlri.h         $vr2, $vr2, 4                  \n"
      "vsrlri.h         $vr3, $vr3, 4                  \n"
      "vpackev.b        $vr2, $vr3, $vr2               \n"
      "vst              $vr2, %[e], 0                  \n"
      "addi.d           %[s], %[s], 8                  \n"
      "addi.d           %[t], %[t], 8                  \n"
      "addi.d           %[d], %[d], 16                 \n"
      "addi.d           %[e], %[e], 16                 \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [s] "+r"(src_ptr),    // %[s]
        [t] "+r"(src_nex),    // %[t]
        [d] "+r"(dst_ptr),    // %[d]
        [e] "+r"(dst_nex),    // %[e]
        [w] "+r"(dst_width),  // %[w]
        [r0] "=&r"(r0),       // %[r0]
        [r1] "=&r"(r1)        // %[r1]
      :
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5", "$vr6");
}
#endif  // HAS_SCALEROWUP2_BILINEAR_LSX

#ifdef HAS_SCALEROWUP2_LINEAR_16_LSX
void ScaleRowUp2_Linear_16_LSX(const uint16_t* src_ptr,
                               uint16_t* dst_ptr,
                               int dst_width) {
  asm volatile(
      "srai.w           %[w], %[w], 4                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "vld              $vr0, %[src], 0                \n"
      "vld              $vr1, %[src], 2                \n"
      "vavg.hu          $vr2, $vr0, $vr1               \n"
      "vavgr.hu         $vr0, $vr0, $vr2               \n"
      "vavgr.hu         $vr1, $vr1, $vr2               \n"
      "vilvl.h          $vr2, $vr1, $vr0               \n"
      "vilvh.h          $vr3, $vr1, $vr0               \n"
      "vst              $vr2, %[dst], 0                \n"
      "vst              $vr3, %[dst], 16               \n"
      "addi.d           %[src], %[src], 16             \n"
      "addi.d           %[dst], %[dst], 32             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),  // %[src]
        [dst] "+r"(dst_ptr),  // %[dst]
        [w] "+r"(dst_width)   // %[w]
      :
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3");
}
#endif  // HAS_SCALEROWUP2_LINEAR_16_LSX

#ifdef HAS_SCALEROWUP2_BILINEAR_16_LSX
void ScaleRowUp2_Bilinear_16_LSX(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* dst_ptr,
                                 ptrdiff_t dst_stride,
                                 int dst_width) {
  const uint16_t* src_nex = src_ptr + src_stride;
  uint16_t* dst_nex = dst_ptr + dst_stride;
  uint64_t r0, r1;
  asm volatile(
      "srai.w           %[w], %[w], 3                  \n"
      "blez             %[w], 2f                       \n"
      "vldi             $vr6, 0                        \n"

      "1:                                              \n"
      "ld.d             %[r0], %[s], 0                 \n"
      "ld.d             %[r1], %[s], 2                 \n"
      "vinsgr2vr.d      $vr0, %[r0], 0                 \n"
      "vinsgr2vr.d      $vr1, %[r1], 0                 \n"
      "ld.d             %[r0], %[t], 0                 \n"
      "ld.d             %[r1], %[t], 2                 \n"
      "vinsgr2vr.d      $vr2, %[r0], 0                 \n"
      "vinsgr2vr.d      $vr3, %[r1], 0                 \n"
      "vilvl.h          $vr0, $vr6, $vr0               \n"
      "vilvl.h          $vr1, $vr6, $vr1               \n"
      "vilvl.h          $vr2, $vr6, $vr2               \n"
      "vilvl.h          $vr3, $vr6, $vr3               \n"
      "vadd.w           $vr4, $vr0, $vr2               \n"
      "vadd.w           $vr5, $vr1, $vr3               \n"
      "vslli.w          $vr0, $vr0, 1                  \n"
      "vadd.w           $vr0, $vr0, $vr4               \n"
      "vslli.w          $vr1, $vr1, 1                  \n"
      "vadd.w           $vr1, $vr1, $vr5               \n"
      "vslli.w          $vr2, $vr2, 1                  \n"
      "vadd.w           $vr2, $vr2, $vr4               \n"
      "vslli.w          $vr3, $vr3, 1                  \n"
      "vadd.w           $vr3, $vr3, $vr5               \n"
      "vadd.w           $vr4, $vr0, $vr1               \n"
      "vslli.w          $vr0, $vr0, 1                  \n"
      "vadd.w           $vr0, $vr0, $vr4               \n"
      "vslli.w          $vr1, $vr1, 1                  \n"
      "vadd.w           $vr1, $vr1, $vr4               \n"
      "vsrlri.w         $vr0, $vr0, 4                  \n"
      "vsrlri.w         $vr1, $vr1, 4                  \n"
      "vpackev.h        $vr0, $vr1, $vr0               \n"
      "vst              $vr0, %[d], 0                  \n"
      "vadd.w           $vr4, $vr2, $vr3               \n"
      "vslli.w          $vr2, $vr2, 1                  \n"
      "vadd.w           $vr2, $vr2, $vr4               \n"
      "vslli.w          $vr3, $vr3, 1                  \n"
      "vadd.w           $vr3, $vr3, $vr4               \n"
      "vsrlri.w         $vr2, $vr2, 4                  \n"
      "vsrlri.w         $vr3, $vr3, 4                  \n"
      "vpackev.h        $vr2, $vr3, $vr2               \n"
      "vst              $vr2, %[e], 0                  \n"
      "addi.d           %[s], %[s], 8                  \n"
      "addi.d           %[t], %[t], 8                  \n"
      "addi.d           %[d], %[d], 16                 \n"
      "addi.d           %[e], %[e], 16                 \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [s] "+r"(src_ptr),    // %[s]
        [t] "+r"(src_nex),    // %[t]
        [d] "+r"(dst_ptr),    // %[d]
        [e] "+r"(dst_nex),    // %[e]
        [w] "+r"(dst_width),  // %[w]
        [r0] "=&r"(r0),       // %[r0]
        [r1] "=&r"(r1)        // %[r1]
      :
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5", "$vr6");
}
#endif  // HAS_SCALEROWUP2_BILINEAR_16_LSX

#ifdef HAS_SCALEUVROWUP2_LINEAR_LSX
void ScaleUVRowUp2_Linear_LSX(const uint8_t* src_ptr,
                              uint8_t* dst_ptr,
                              int dst_width) {
  asm volatile(
      "srai.w           %[w], %[w], 4                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "vld              $vr0, %[src], 0                \n"
      "vld              $vr1, %[src], 2                \n"
      "vavg.bu          $vr2, $vr0, $vr1               \n"
      "vavgr.bu         $vr0, $vr0, $vr2               \n"
      "vavgr.bu         $vr1, $vr1, $vr2               \n"
      "vilvl.h          $vr2, $vr1, $vr0               \n"
      "vilvh.h          $vr3, $vr1, $vr0               \n"
      "vst              $vr2, %[dst], 0                \n"
      "vst              $vr3, %[dst], 16               \n"
      "addi.d           %[src], %[src], 16             \n"
      "addi.d           %[dst], %[dst], 32             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),  // %[src]
        [dst] "+r"(dst_ptr),  // %[dst]
        [w] "+r"(dst_width)   // %[w]
      :
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3");
}
#endif  // HAS_SCALEUVROWUP2_LINEAR_LSX

#ifdef HAS_SCALEUVROWUP2_BILINEAR_LSX
void ScaleUVRowUp2_Bilinear_LSX(const uint8_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint8_t* dst_ptr,
                                ptrdiff_t dst_stride,
                                int dst_width) {
  const uint8_t* src_nex = src_ptr + src_stride;
  uint8_t* dst_nex = dst_ptr + dst_stride;
  uint64_t r0, r1;
  asm volatile(
      "srai.w           %[w], %[w], 3                  \n"
      "blez             %[w], 2f                       \n"
      "vldi             $vr6, 0                        \n"

      "1:                                              \n"
      "ld.d             %[r0], %[s], 0                 \n"
      "ld.d             %[r1], %[s], 2                 \n"
      "vinsgr2vr.d      $vr0, %[r0], 0                 \n"
      "vinsgr2vr.d      $vr1, %[r1], 0                 \n"
      "ld.d             %[r0], %[t], 0                 \n"
      "ld.d             %[r1], %[t], 2                 \n"
      "vinsgr2vr.d      $vr2, %[r0], 0                 \n"
      "vinsgr2vr.d      $vr3, %[r1], 0                 \n"
      "vilvl.b          $vr0, $vr6, $vr0               \n"
      "vilvl.b          $vr1, $vr6, $vr1               \n"
      "vilvl.b          $vr2, $vr6, $vr2               \n"
      "vilvl.b          $vr3, $vr6, $vr3               \n"
      "vadd.h           $vr4, $vr0, $vr2               \n"
      "vadd.h           $vr5, $vr1, $vr3               \n"
      "vslli.h          $vr0, $vr0, 1                  \n"
      "vadd.h           $vr0, $vr0, $vr4               \n"
      "vslli.h          $vr1, $vr1, 1                  \n"
      "vadd.h           $vr1, $vr1, $vr5               \n"
      "vslli.h          $vr2, $vr2, 1                  \n"
      "vadd.h           $vr2, $vr2, $vr4               \n"
      "vslli.h          $vr3, $vr3, 1                  \n"
      "vadd.h           $vr3, $vr3, $vr5               \n"
      "vadd.h           $vr4, $vr0, $vr1               \n"
      "vslli.h          $vr0, $vr0, 1                  \n"
      "vadd.h           $vr0, $vr0, $vr4               \n"
      "vslli.h          $vr1, $vr1, 1                  \n"
      "vadd.h           $vr1, $vr1, $vr4               \n"
      "vsrlri.h         $vr0, $vr0, 4                  \n"
      "vsrlri.h         $vr1, $vr1, 4                  \n"
      "vpickev.b        $vr0, $vr0, $vr0               \n"
      "vpickev.b        $vr1, $vr1, $vr1               \n"
      "vilvl.h          $vr0, $vr1, $vr0               \n"
      "vst              $vr0, %[d], 0                  \n"
      "vadd.h           $vr4, $vr2, $vr3               \n"
      "vslli.h          $vr2, $vr2, 1                  \n"
      "vadd.h           $vr2, $vr2, $vr4               \n"
      "vslli.h          $vr3, $vr3, 1                  \n"
      "vadd.h           $vr3, $vr3, $vr4               \n"
      "vsrlri.h         $vr2, $vr2, 4                  \n"
      "vsrlri.h         $vr3, $vr3, 4                  \n"
      "vpickev.b        $vr2, $vr2, $vr2               \n"
      "vpickev.b        $vr3, $vr3, $vr3               \n"
      "vilvl.h          $vr2, $vr3, $vr2               \n"
      "vst              $vr2, %[e], 0                  \n"
      "addi.d           %[s], %[s], 8                  \n"
      "addi.d           %[t], %[t], 8                  \n"
      "addi.d           %[d], %[d], 16                 \n"
      "addi.d           %[e], %[e], 16                 \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [s] "+r"(src_ptr),    // %[s]
        [t] "+r"(src_nex),    // %[t]
        [d] "+r"(dst_ptr),    // %[d]
        [e] "+r"(dst_nex),    // %[e]
        [w] "+r"(dst_width),  // %[w]
        [r0] "=&r"(r0),       // %[r0]
        [r1] "=&r"(r1)        // %[r1]
      :
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5", "$vr6");
}
#endif  // HAS_SCALEUVROWUP2_BILINEAR_LSX

#ifdef HAS_SCALEUVROWUP2_LINEAR_16_LSX
void ScaleUVRowUp2_Linear_16_LSX(const uint16_t* src_ptr,
                                 uint16_t* dst_ptr,
                                 int dst_width) {
  asm volatile(
      "srai.w           %[w], %[w], 3                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "vld              $vr0, %[src], 0                \n"
      "vld              $vr1, %[src], 4                \n"
      "vavg.hu          $vr2, $vr0, $vr1               \n"
      "vavgr.hu         $vr0, $vr0, $vr2               \n"
      "vavgr.hu         $vr1, $vr1, $vr2               \n"
      "vilvl.w          $vr2, $vr1, $vr0               \n"
      "vilvh.w          $vr3, $vr1, $vr0               \n"
      "vst              $vr2, %[dst], 0                \n"
      "vst              $vr3, %[dst], 16               \n"
      "addi.d           %[src], %[src], 16             \n"
      "addi.d           %[dst], %[dst], 32             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),  // %[src]
        [dst] "+r"(dst_ptr),  // %[dst]
        [w] "+r"(dst_width)   // %[w]
      :
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3");
}
#endif  // HAS_SCALEUVROWUP2_LINEAR_16_LSX

#ifdef HAS_SCALEUVROWUP2_BILINEAR_16_LSX
void ScaleUVRowUp2_Bilinear_16_LSX(const uint16_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint16_t* dst_ptr,
                                   ptrdiff_t dst_stride,
                                   int dst_width) {
  const uint16_t* src_nex = src_ptr + src_stride;
  uint16_t* dst_nex = dst_ptr + dst_stride;
  uint64_t r0, r1;
  asm volatile(
      "srai.w           %[w], %[w], 2                  \n"
      "blez             %[w], 2f                       \n"
      "vldi             $vr6, 0                        \n"

      "1:                                              \n"
      "ld.d             %[r0], %[s], 0                 \n"
      "ld.d             %[r1], %[s], 4                 \n"
      "vinsgr2vr.d      $vr0, %[r0], 0                 \n"
      "vinsgr2vr.d      $vr1, %[r1], 0                 \n"
      "ld.d             %[r0], %[t], 0                 \n"
      "ld.d             %[r1], %[t], 4                 \n"
      "vinsgr2vr.d      $vr2, %[r0], 0                 \n"
      "vinsgr2vr.d      $vr3, %[r1], 0                 \n"
      "vilvl.h          $vr0, $vr6, $vr0               \n"
      "vilvl.h          $vr1, $vr6, $vr1               \n"
      "vilvl.h          $vr2, $vr6, $vr2               \n"
      "vilvl.h          $vr3, $vr6, $vr3               \n"
      "vadd.w           $vr4, $vr0, $vr2               \n"
      "vadd.w           $vr5, $vr1, $vr3               \n"
      "vslli.w          $vr0, $vr0, 1                  \n"
      "vadd.w           $vr0, $vr0, $vr4               \n"
      "vslli.w          $vr1, $vr1, 1                  \n"
      "vadd.w           $vr1, $vr1, $vr5               \n"
      "vslli.w          $vr2, $vr2, 1                  \n"
      "vadd.w           $vr2, $vr2, $vr4               \n"
      "vslli.w          $vr3, $vr3, 1                  \n"
      "vadd.w           $vr3, $vr3, $vr5               \n"
      "vadd.w           $vr4, $vr0, $vr1               \n"
      "vslli.w          $vr0, $vr0, 1                  \n"
      "vadd.w           $vr0, $vr0, $vr4               \n"
      "vslli.w          $vr1, $vr1, 1                  \n"
      "vadd.w           $vr1, $vr1, $vr4               \n"
      "vsrlri.w         $vr0, $vr0, 4                  \n"
      "vsrlri.w         $vr1, $vr1, 4                  \n"
      "vpickev.h        $vr0, $vr0, $vr0               \n"
      "vpickev.h        $vr1, $vr1, $vr1               \n"
      "vilvl.w          $vr0, $vr1, $vr0               \n"
      "vst              $vr0, %[d], 0                  \n"
      "vadd.w           $vr4, $vr2, $vr3               \n"
      "vslli.w          $vr2, $vr2, 1                  \n"
      "vadd.w           $vr2, $vr2, $vr4               \n"
      "vslli.w          $vr3, $vr3, 1                  \n"
      "vadd.w           $vr3, $vr3, $vr4               \n"
      "vsrlri.w         $vr2, $vr2, 4                  \n"
      "vsrlri.w         $vr3, $vr3, 4                  \n"
      "vpickev.h        $vr2, $vr2, $vr2               \n"
      "vpickev.h        $vr3, $vr3, $vr3               \n"
      "vilvl.w          $vr2, $vr3, $vr2               \n"
      "vst              $vr2, %[e], 0                  \n"
      "addi.d           %[s], %[s], 8                  \n"
      "addi.d           %[t], %[t], 8                  \n"
      "addi.d           %[d], %[d], 16                 \n"
      "addi.d           %[e], %[e], 16                 \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [s] "+r"(src_ptr),    // %[s]
        [t] "+r"(src_nex),    // %[t]
        [d] "+r"(dst_ptr),    // %[d]
        [e] "+r"(dst_nex),    // %[e]
        [w] "+r"(dst_width),  // %[w]
        [r0] "=&r"(r0),       // %[r0]
        [r1] "=&r"(r1)        // %[r1]
      :
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5", "$vr6");
}
#endif  // HAS_SCALEUVROWUP2_BILINEAR_16_LSX

#ifdef HAS_SCALECOLS_LSX
void ScaleCols_LSX(uint8_t* dst_ptr,
                   const uint8_t* src_ptr,
                   int dst_width,
                   int x,
                   int dx) {
  int64_t x64 = (int64_t)x;
  int64_t dx64 = (int64_t)dx;
  int64_t i0, i1;
  uint64_t p0, p1;
  int cnt;
  asm volatile(
      "blez             %[w], 4f                       \n"
      "srai.w           %[cnt], %[w], 3                \n"
      "beqz             %[cnt], 2f                     \n"
      "add.d            %[i0], %[x], %[dx]             \n"
      "slli.d           %[i1], %[dx], 1                \n"
      "vinsgr2vr.d      $vr1, %[x], 0                  \n"
      "vinsgr2vr.d      $vr1, %[i0], 1                 \n"
      "vreplgr2vr.d     $vr2, %[i1]                    \n"

      "1:                                              \n"
      "vsrai.d          $vr3, $vr1, 16                 \n"
      "vadd.d           $vr1, $vr1, $vr2               \n"
      "vpickve2gr.d     %[i0], $vr3, 0                 \n"
      "vpickve2gr.d     %[i1], $vr3, 1                 \n"
      "ldx.bu           %[p0], %[src], %[i0]           \n"
      "ldx.bu           %[p1], %[src], %[i1]           \n"
      "vinsgr2vr.b      $vr0, %[p0], 0                 \n"
      "vinsgr2vr.b      $vr0, %[p1], 1                 \n"
      "vsrai.d          $vr3, $vr1, 16                 \n"
      "vadd.d           $vr1, $vr1, $vr2               \n"
      "vpickve2gr.d     %[i0], $vr3, 0                 \n"
      "vpickve2gr.d     %[i1], $vr3, 1                 \n"
      "ldx.bu           %[p0], %[src], %[i0]           \n"
      "ldx.bu           %[p1], %[src], %[i1]           \n"
      "vinsgr2vr.b      $vr0, %[p0], 2                 \n"
      "vinsgr2vr.b      $vr0, %[p1], 3                 \n"
      "vsrai.d          $vr3, $vr1, 16                 \n"
      "vadd.d           $vr1, $vr1, $vr2               \n"
      "vpickve2gr.d     %[i0], $vr3, 0                 \n"
      "vpickve2gr.d     %[i1], $vr3, 1                 \n"
      "ldx.bu           %[p0], %[src], %[i0]           \n"
      "ldx.bu           %[p1], %[src], %[i1]           \n"
      "vinsgr2vr.b      $vr0, %[p0], 4                 \n"
      "vinsgr2vr.b      $vr0, %[p1], 5                 \n"
      "vsrai.d          $vr3, $vr1, 16                 \n"
      "vadd.d           $vr1, $vr1, $vr2               \n"
      "vpickve2gr.d     %[i0], $vr3, 0                 \n"
      "vpickve2gr.d     %[i1], $vr3, 1                 \n"
      "ldx.bu           %[p0], %[src], %[i0]           \n"
      "ldx.bu           %[p1], %[src], %[i1]           \n"
      "vinsgr2vr.b      $vr0, %[p0], 6                 \n"
      "vinsgr2vr.b      $vr0, %[p1], 7                 \n"
      "vstelm.d         $vr0, %[dst], 0, 0             \n"
      "addi.d           %[dst], %[dst], 8              \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"
      "vpickve2gr.d     %[x], $vr1, 0                  \n"
      "andi             %[w], %[w], 7                  \n"
      "beqz             %[w], 4f                       \n"

      "2:                                              \n"
      "srai.d           %[i0], %[x], 16                \n"
      "ldx.bu           %[p0], %[src], %[i0]           \n"
      "st.b             %[p0], %[dst], 0               \n"
      "add.d            %[x], %[x], %[dx]              \n"
      "addi.d           %[dst], %[dst], 1              \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 2b                       \n"

      "4:                                              \n"
      : [dst] "+r"(dst_ptr),  // %[dst]
        [w] "+r"(dst_width),  // %[w]
        [x] "+r"(x64),        // %[x]
        [cnt] "=&r"(cnt),     // %[cnt]
        [i0] "=&r"(i0),       // %[i0]
        [i1] "=&r"(i1),       // %[i1]
        [p0] "=&r"(p0),       // %[p0]
        [p1] "=&r"(p1)        // %[p1]
      : [src] "r"(src_ptr),   // %[src]
        [dx] "r"(dx64)        // %[dx]
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3");
}
#endif  // HAS_SCALECOLS_LSX

#ifdef HAS_SCALECOLS_16_LSX
void ScaleCols_16_LSX(uint16_t* dst_ptr,
                      const uint16_t* src_ptr,
                      int dst_width,
                      int x,
                      int dx) {
  int64_t x64 = (int64_t)x;
  int64_t dx64 = (int64_t)dx;
  int64_t i0, i1;
  uint64_t p0, p1;
  int cnt;
  asm volatile(
      "blez             %[w], 4f                       \n"
      "srai.w           %[cnt], %[w], 2                \n"
      "beqz             %[cnt], 2f                     \n"
      "add.d            %[i0], %[x], %[dx]             \n"
      "slli.d           %[i1], %[dx], 1                \n"
      "vinsgr2vr.d      $vr1, %[x], 0                  \n"
      "vinsgr2vr.d      $vr1, %[i0], 1                 \n"
      "vreplgr2vr.d     $vr2, %[i1]                    \n"

      "1:                                              \n"
      "vsrai.d          $vr3, $vr1, 16                 \n"
      "vslli.d          $vr3, $vr3, 1                  \n"
      "vadd.d           $vr1, $vr1, $vr2               \n"
      "vpickve2gr.d     %[i0], $vr3, 0                 \n"
      "vpickve2gr.d     %[i1], $vr3, 1                 \n"
      "ldx.hu           %[p0], %[src], %[i0]           \n"
      "ldx.hu           %[p1], %[src], %[i1]           \n"
      "vinsgr2vr.h      $vr0, %[p0], 0                 \n"
      "vinsgr2vr.h      $vr0, %[p1], 1                 \n"
      "vsrai.d          $vr3, $vr1, 16                 \n"
      "vslli.d          $vr3, $vr3, 1                  \n"
      "vadd.d           $vr1, $vr1, $vr2               \n"
      "vpickve2gr.d     %[i0], $vr3, 0                 \n"
      "vpickve2gr.d     %[i1], $vr3, 1                 \n"
      "ldx.hu           %[p0], %[src], %[i0]           \n"
      "ldx.hu           %[p1], %[src], %[i1]           \n"
      "vinsgr2vr.h      $vr0, %[p0], 2                 \n"
      "vinsgr2vr.h      $vr0, %[p1], 3                 \n"
      "vstelm.d         $vr0, %[dst], 0, 0             \n"
      "addi.d           %[dst], %[dst], 8              \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"
      "vpickve2gr.d     %[x], $vr1, 0                  \n"
      "andi             %[w], %[w], 3                  \n"
      "beqz             %[w], 4f                       \n"

      "2:                                              \n"
      "srai.d           %[i0], %[x], 16                \n"
      "slli.d           %[i0], %[i0], 1                \n"
      "ldx.hu           %[p0], %[src], %[i0]           \n"
      "st.h             %[p0], %[dst], 0               \n"
      "add.d            %[x], %[x], %[dx]              \n"
      "addi.d           %[dst], %[dst], 2              \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 2b                       \n"

      "4:                                              \n"
      : [dst] "+r"(dst_ptr),  // %[dst]
        [w] "+r"(dst_width),  // %[w]
        [x] "+r"(x64),        // %[x]
        [cnt] "=&r"(cnt),     // %[cnt]
        [i0] "=&r"(i0),       // %[i0]
        [i1] "=&r"(i1),       // %[i1]
        [p0] "=&r"(p0),       // %[p0]
        [p1] "=&r"(p1)        // %[p1]
      : [src] "r"(src_ptr),   // %[src]
        [dx] "r"(dx64)        // %[dx]
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3");
}
#endif  // HAS_SCALECOLS_16_LSX

#ifdef HAS_SCALECOLSUP2_LSX
void ScaleColsUp2_LSX(uint8_t* dst_ptr,
                      const uint8_t* src_ptr,
                      int dst_width,
                      int x,
                      int dx) {
  int cnt;
  uint64_t p0;
  (void)x;
  (void)dx;
  asm volatile(
      "blez             %[w], 4f                       \n"
      "srai.w           %[cnt], %[w], 5                \n"
      "beqz             %[cnt], 2f                     \n"

      "1:                                              \n"
      "vld              $vr0, %[src], 0                \n"
      "vilvl.b          $vr1, $vr0, $vr0               \n"
      "vilvh.b          $vr2, $vr0, $vr0               \n"
      "vst              $vr1, %[dst], 0                \n"
      "vst              $vr2, %[dst], 16               \n"
      "addi.d           %[src], %[src], 16             \n"
      "addi.d           %[dst], %[dst], 32             \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"
      "andi             %[w], %[w], 31                 \n"

      "2:                                              \n"
      "addi.w           %[cnt], %[w], -2               \n"
      "bltz             %[cnt], 3f                     \n"
      "ld.bu            %[p0], %[src], 0               \n"
      "st.b             %[p0], %[dst], 0               \n"
      "st.b             %[p0], %[dst], 1               \n"
      "addi.d           %[src], %[src], 1              \n"
      "addi.d           %[dst], %[dst], 2              \n"
      "addi.w           %[w], %[w], -2                 \n"
      "b                2b                             \n"

      "3:                                              \n"
      "blez             %[w], 4f                       \n"
      "ld.bu            %[p0], %[src], 0               \n"
      "st.b             %[p0], %[dst], 0               \n"

      "4:                                              \n"
      : [src] "+r"(src_ptr),  // %[src]
        [dst] "+r"(dst_ptr),  // %[dst]
        [w] "+r"(dst_width),  // %[w]
        [cnt] "=&r"(cnt),     // %[cnt]
        [p0] "=&r"(p0)        // %[p0]
      :
      : "memory", "$vr0", "$vr1", "$vr2");
}
#endif  // HAS_SCALECOLSUP2_LSX

#ifdef HAS_SCALECOLSUP2_16_LSX
void ScaleColsUp2_16_LSX(uint16_t* dst_ptr,
                         const uint16_t* src_ptr,
                         int dst_width,
                         int x,
                         int dx) {
  int cnt;
  uint64_t p0;
  (void)x;
  (void)dx;
  asm volatile(
      "blez             %[w], 4f                       \n"
      "srai.w           %[cnt], %[w], 4                \n"
      "beqz             %[cnt], 2f                     \n"

      "1:                                              \n"
      "vld              $vr0, %[src], 0                \n"
      "vilvl.h          $vr1, $vr0, $vr0               \n"
      "vilvh.h          $vr2, $vr0, $vr0               \n"
      "vst              $vr1, %[dst], 0                \n"
      "vst              $vr2, %[dst], 16               \n"
      "addi.d           %[src], %[src], 16             \n"
      "addi.d           %[dst], %[dst], 32             \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"
      "andi             %[w], %[w], 15                 \n"

      "2:                                              \n"
      "addi.w           %[cnt], %[w], -2               \n"
      "bltz             %[cnt], 3f                     \n"
      "ld.hu            %[p0], %[src], 0               \n"
      "st.h             %[p0], %[dst], 0               \n"
      "st.h             %[p0], %[dst], 2               \n"
      "addi.d           %[src], %[src], 2              \n"
      "addi.d           %[dst], %[dst], 4              \n"
      "addi.w           %[w], %[w], -2                 \n"
      "b                2b                             \n"

      "3:                                              \n"
      "blez             %[w], 4f                       \n"
      "ld.hu            %[p0], %[src], 0               \n"
      "st.h             %[p0], %[dst], 0               \n"

      "4:                                              \n"
      : [src] "+r"(src_ptr),  // %[src]
        [dst] "+r"(dst_ptr),  // %[dst]
        [w] "+r"(dst_width),  // %[w]
        [cnt] "=&r"(cnt),     // %[cnt]
        [p0] "=&r"(p0)        // %[p0]
      :
      : "memory", "$vr0", "$vr1", "$vr2");
}
#endif  // HAS_SCALECOLSUP2_16_LSX

#ifdef HAS_SCALEARGBCOLSUP2_LSX
void ScaleARGBColsUp2_LSX(uint8_t* dst_argb,
                          const uint8_t* src_argb,
                          int dst_width,
                          int x,
                          int dx) {
  int cnt;
  uint32_t p0;
  (void)x;
  (void)dx;
  asm volatile(
      "blez             %[w], 4f                       \n"
      "srai.w           %[cnt], %[w], 3                \n"
      "beqz             %[cnt], 2f                     \n"

      "1:                                              \n"
      "vld              $vr0, %[src], 0                \n"
      "vilvl.w          $vr1, $vr0, $vr0               \n"
      "vilvh.w          $vr2, $vr0, $vr0               \n"
      "vst              $vr1, %[dst], 0                \n"
      "vst              $vr2, %[dst], 16               \n"
      "addi.d           %[src], %[src], 16             \n"
      "addi.d           %[dst], %[dst], 32             \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"
      "andi             %[w], %[w], 7                  \n"

      "2:                                              \n"
      "addi.w           %[cnt], %[w], -2               \n"
      "bltz             %[cnt], 3f                     \n"
      "ld.w             %[p0], %[src], 0               \n"
      "st.w             %[p0], %[dst], 0               \n"
      "st.w             %[p0], %[dst], 4               \n"
      "addi.d           %[src], %[src], 4              \n"
      "addi.d           %[dst], %[dst], 8              \n"
      "addi.w           %[w], %[w], -2                 \n"
      "b                2b                             \n"

      "3:                                              \n"
      "blez             %[w], 4f                       \n"
      "ld.w             %[p0], %[src], 0               \n"
      "st.w             %[p0], %[dst], 0               \n"

      "4:                                              \n"
      : [src] "+r"(src_argb),  // %[src]
        [dst] "+r"(dst_argb),  // %[dst]
        [w] "+r"(dst_width),   // %[w]
        [cnt] "=&r"(cnt),      // %[cnt]
        [p0] "=&r"(p0)         // %[p0]
      :
      : "memory", "$vr0", "$vr1", "$vr2");
}
#endif  // HAS_SCALEARGBCOLSUP2_LSX

#ifdef HAS_SCALEUVROWDOWN2BOX_LSX
void ScaleUVRowDown2Box_LSX(const uint8_t* src_uv,
                            ptrdiff_t src_stride,
                            uint8_t* dst_uv,
                            int dst_width) {
  const uint8_t* src_nex = src_uv + src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 3                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "vld              $vr0, %[s], 0                  \n"
      "vld              $vr1, %[s], 16                 \n"
      "vld              $vr2, %[t], 0                  \n"
      "vld              $vr3, %[t], 16                 \n"
      "vpickev.h        $vr4, $vr1, $vr0               \n"
      "vpickod.h        $vr5, $vr1, $vr0               \n"
      "vpickev.h        $vr6, $vr3, $vr2               \n"
      "vpickod.h        $vr7, $vr3, $vr2               \n"
      "vaddwev.h.bu     $vr0, $vr4, $vr5               \n"
      "vaddwod.h.bu     $vr1, $vr4, $vr5               \n"
      "vaddwev.h.bu     $vr2, $vr6, $vr7               \n"
      "vaddwod.h.bu     $vr3, $vr6, $vr7               \n"
      "vadd.h           $vr0, $vr0, $vr2               \n"
      "vadd.h           $vr1, $vr1, $vr3               \n"
      "vsrlri.h         $vr0, $vr0, 2                  \n"
      "vsrlri.h         $vr1, $vr1, 2                  \n"
      "vpackev.b        $vr0, $vr1, $vr0               \n"
      "vst              $vr0, %[dst], 0                \n"
      "addi.d           %[s], %[s], 32                 \n"
      "addi.d           %[t], %[t], 32                 \n"
      "addi.d           %[dst], %[dst], 16             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [s] "+r"(src_uv),    // %[s]
        [t] "+r"(src_nex),   // %[t]
        [dst] "+r"(dst_uv),  // %[dst]
        [w] "+r"(dst_width)  // %[w]
      :
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5", "$vr6",
        "$vr7");
}
#endif  // HAS_SCALEUVROWDOWN2BOX_LSX

#ifdef HAS_SCALEUVROWDOWNEVEN_LSX
void ScaleUVRowDownEven_LSX(const uint8_t* src_uv,
                            ptrdiff_t src_stride,
                            int src_stepx,
                            uint8_t* dst_uv,
                            int dst_width) {
  const ptrdiff_t step = (ptrdiff_t)src_stepx * 2;
  uint32_t r0, r1, r2, r3;
  (void)src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 2                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "ld.hu            %[r0], %[src], 0               \n"
      "add.d            %[src], %[src], %[step]        \n"
      "ld.hu            %[r1], %[src], 0               \n"
      "add.d            %[src], %[src], %[step]        \n"
      "ld.hu            %[r2], %[src], 0               \n"
      "add.d            %[src], %[src], %[step]        \n"
      "ld.hu            %[r3], %[src], 0               \n"
      "add.d            %[src], %[src], %[step]        \n"
      "vinsgr2vr.h      $vr0, %[r0], 0                 \n"
      "vinsgr2vr.h      $vr0, %[r1], 1                 \n"
      "vinsgr2vr.h      $vr0, %[r2], 2                 \n"
      "vinsgr2vr.h      $vr0, %[r3], 3                 \n"
      "vstelm.d         $vr0, %[dst], 0, 0             \n"
      "addi.d           %[dst], %[dst], 8              \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [src] "+r"(src_uv),   // %[src]
        [dst] "+r"(dst_uv),   // %[dst]
        [w] "+r"(dst_width),  // %[w]
        [r0] "=&r"(r0),       // %[r0]
        [r1] "=&r"(r1),       // %[r1]
        [r2] "=&r"(r2),       // %[r2]
        [r3] "=&r"(r3)        // %[r3]
      : [step] "r"(step)      // %[step]
      : "memory", "$vr0");
}
#endif  // HAS_SCALEUVROWDOWNEVEN_LSX

#ifdef HAS_SCALEUVROWDOWNEVENBOX_LSX
void ScaleUVRowDownEvenBox_LSX(const uint8_t* src_uv,
                               ptrdiff_t src_stride,
                               int src_stepx,
                               uint8_t* dst_uv,
                               int dst_width) {
  const ptrdiff_t step = (ptrdiff_t)src_stepx * 2;
  const uint8_t* next_uv = src_uv + src_stride;
  uint32_t r0, r1, r2, r3;
  asm volatile(
      "srai.w           %[w], %[w], 2                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "ld.w             %[r0], %[s], 0                 \n"
      "add.d            %[s], %[s], %[step]            \n"
      "ld.w             %[r1], %[s], 0                 \n"
      "add.d            %[s], %[s], %[step]            \n"
      "ld.w             %[r2], %[s], 0                 \n"
      "add.d            %[s], %[s], %[step]            \n"
      "ld.w             %[r3], %[s], 0                 \n"
      "add.d            %[s], %[s], %[step]            \n"
      "vinsgr2vr.w      $vr0, %[r0], 0                 \n"
      "vinsgr2vr.w      $vr0, %[r1], 1                 \n"
      "vinsgr2vr.w      $vr0, %[r2], 2                 \n"
      "vinsgr2vr.w      $vr0, %[r3], 3                 \n"
      "ld.w             %[r0], %[t], 0                 \n"
      "add.d            %[t], %[t], %[step]            \n"
      "ld.w             %[r1], %[t], 0                 \n"
      "add.d            %[t], %[t], %[step]            \n"
      "ld.w             %[r2], %[t], 0                 \n"
      "add.d            %[t], %[t], %[step]            \n"
      "ld.w             %[r3], %[t], 0                 \n"
      "add.d            %[t], %[t], %[step]            \n"
      "vinsgr2vr.w      $vr1, %[r0], 0                 \n"
      "vinsgr2vr.w      $vr1, %[r1], 1                 \n"
      "vinsgr2vr.w      $vr1, %[r2], 2                 \n"
      "vinsgr2vr.w      $vr1, %[r3], 3                 \n"
      "vpickev.h        $vr2, $vr1, $vr0               \n"
      "vpickod.h        $vr3, $vr1, $vr0               \n"
      "vaddwev.h.bu     $vr0, $vr2, $vr3               \n"
      "vaddwod.h.bu     $vr1, $vr2, $vr3               \n"
      "vbsrl.v          $vr2, $vr0, 8                  \n"
      "vbsrl.v          $vr3, $vr1, 8                  \n"
      "vadd.h           $vr0, $vr0, $vr2               \n"
      "vadd.h           $vr1, $vr1, $vr3               \n"
      "vsrlri.h         $vr0, $vr0, 2                  \n"
      "vsrlri.h         $vr1, $vr1, 2                  \n"
      "vpackev.b        $vr0, $vr1, $vr0               \n"
      "vstelm.d         $vr0, %[dst], 0, 0             \n"
      "addi.d           %[dst], %[dst], 8              \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [s] "+r"(src_uv),     // %[s]
        [t] "+r"(next_uv),    // %[t]
        [dst] "+r"(dst_uv),   // %[dst]
        [w] "+r"(dst_width),  // %[w]
        [r0] "=&r"(r0),       // %[r0]
        [r1] "=&r"(r1),       // %[r1]
        [r2] "=&r"(r2),       // %[r2]
        [r3] "=&r"(r3)        // %[r3]
      : [step] "r"(step)      // %[step]
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3");
}
#endif  // HAS_SCALEUVROWDOWNEVENBOX_LSX

#ifdef HAS_SCALEADDCOLS3_LSX
void ScaleAddCols3_LSX(int dst_width,
                       int scaleval,
                       const uint16_t* src_ptr,
                       uint8_t* dst_ptr) {
  asm volatile(
      "vld              $vr6, %[shuf], 0             \n"
      "vld              $vr7, %[shuf], 16            \n"
      "vld              $vr8, %[shuf], 32            \n"
      "vld              $vr9, %[shuf], 48            \n"
      "vld              $vr10, %[shuf], 64           \n"
      "vld              $vr11, %[shuf], 80           \n"
      "vreplgr2vr.h     $vr12, %[scaleval]           \n"
      "1:                                            \n"
      "vld              $vr0, %[src], 0              \n"
      "vld              $vr1, %[src], 16             \n"
      "vld              $vr2, %[src], 32             \n"
      "addi.d           %[src], %[src], 48           \n"
      "vshuf.b          $vr3, $vr1, $vr0, $vr6       \n"
      "vshuf.b          $vr4, $vr1, $vr0, $vr7       \n"
      "vshuf.b          $vr5, $vr1, $vr0, $vr8       \n"
      "vshuf.b          $vr3, $vr2, $vr3, $vr9       \n"
      "vshuf.b          $vr4, $vr2, $vr4, $vr10      \n"
      "vshuf.b          $vr5, $vr2, $vr5, $vr11      \n"
      "vadd.h           $vr3, $vr3, $vr4             \n"
      "vadd.h           $vr3, $vr3, $vr5             \n"
      "vmuh.hu          $vr3, $vr3, $vr12            \n"
      "vpickev.b        $vr3, $vr3, $vr3             \n"
      "vstelm.d         $vr3, %[dst], 0, 0           \n"
      "addi.d           %[dst], %[dst], 8            \n"
      "addi.w           %[w], %[w], -8               \n"
      "bnez             %[w], 1b                     \n"
      : [src] "+r"(src_ptr), [dst] "+r"(dst_ptr), [w] "+r"(dst_width)
      : [scaleval] "r"(scaleval), [shuf] "r"(kScaleAddCols3Shuf16)
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5", "$vr6",
        "$vr7", "$vr8", "$vr9", "$vr10", "$vr11", "$vr12");
}
#endif  // HAS_SCALEADDCOLS3_LSX

#ifdef HAS_SCALEADDCOLS4_LSX
void ScaleAddCols4_LSX(int dst_width,
                       int scaleval,
                       const uint16_t* src_ptr,
                       uint8_t* dst_ptr) {
  asm volatile(
      "vreplgr2vr.h     $vr12, %[scaleval]           \n"
      "1:                                            \n"
      "vld              $vr0, %[src], 0              \n"
      "vld              $vr1, %[src], 16             \n"
      "vld              $vr2, %[src], 32             \n"
      "vld              $vr3, %[src], 48             \n"
      "addi.d           %[src], %[src], 64           \n"
      "vpickev.h        $vr4, $vr1, $vr0             \n"
      "vpickod.h        $vr5, $vr1, $vr0             \n"
      "vadd.h           $vr0, $vr4, $vr5             \n"
      "vpickev.h        $vr4, $vr3, $vr2             \n"
      "vpickod.h        $vr5, $vr3, $vr2             \n"
      "vadd.h           $vr1, $vr4, $vr5             \n"
      "vpickev.h        $vr4, $vr1, $vr0             \n"
      "vpickod.h        $vr5, $vr1, $vr0             \n"
      "vadd.h           $vr0, $vr4, $vr5             \n"
      "vmuh.hu          $vr0, $vr0, $vr12            \n"
      "vpickev.b        $vr0, $vr0, $vr0             \n"
      "vstelm.d         $vr0, %[dst], 0, 0           \n"
      "addi.d           %[dst], %[dst], 8            \n"
      "addi.w           %[w], %[w], -8               \n"
      "bnez             %[w], 1b                     \n"
      : [src] "+r"(src_ptr), [dst] "+r"(dst_ptr), [w] "+r"(dst_width)
      : [scaleval] "r"(scaleval)
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5", "$vr12");
}
#endif  // HAS_SCALEADDCOLS4_LSX

#ifdef HAS_SCALEADDCOLS1_LSX
void ScaleAddCols1_LSX(int dst_width,
                       int boxheight,
                       int x,
                       int dx,
                       const uint16_t* src_ptr,
                       uint8_t* dst_ptr) {
  int boxwidth, cnt, rem;
  uint32_t scaleval, sum, val;
  asm volatile(
      "srai.w           %[bw], %[dx], 16             \n"
      "mul.w            %[scaleval], %[bw], %[bh]    \n"
      "lu12i.w          %[val], 16                   \n"
      "div.wu           %[scaleval], %[val], %[scaleval] \n"
      "bstrpick.d       %[val], %[x], 31, 16         \n"
      "alsl.d           %[s], %[val], %[s], 1        \n"
      "1:                                            \n"
      "vldi             $vr0, 0                      \n"
      "srai.w           %[cnt], %[bw], 3             \n"
      "2:                                            \n"
      "vld              $vr1, %[s], 0                \n"
      "vadd.h           $vr0, $vr0, $vr1             \n"
      "addi.d           %[s], %[s], 16               \n"
      "addi.w           %[cnt], %[cnt], -1           \n"
      "bnez             %[cnt], 2b                   \n"
      "vbsrl.v          $vr1, $vr0, 8                \n"
      "vadd.h           $vr0, $vr0, $vr1             \n"
      "vbsrl.v          $vr1, $vr0, 4                \n"
      "vadd.h           $vr0, $vr0, $vr1             \n"
      "vbsrl.v          $vr1, $vr0, 2                \n"
      "vadd.h           $vr0, $vr0, $vr1             \n"
      "vpickve2gr.hu    %[sum], $vr0, 0              \n"
      "andi             %[rem], %[bw], 7             \n"
      "beqz             %[rem], 4f                   \n"
      "3:                                            \n"
      "ld.hu            %[val], %[s], 0              \n"
      "add.w            %[sum], %[sum], %[val]       \n"
      "addi.d           %[s], %[s], 2                \n"
      "addi.w           %[rem], %[rem], -1           \n"
      "bnez             %[rem], 3b                   \n"
      "4:                                            \n"
      "mul.w            %[sum], %[sum], %[scaleval]  \n"
      "srli.w           %[sum], %[sum], 16           \n"
      "st.b             %[sum], %[dst], 0            \n"
      "addi.d           %[dst], %[dst], 1            \n"
      "addi.w           %[w], %[w], -1               \n"
      "bnez             %[w], 1b                     \n"
      : [s] "+r"(src_ptr), [dst] "+r"(dst_ptr), [w] "+r"(dst_width),
        [bw] "=&r"(boxwidth), [cnt] "=&r"(cnt), [rem] "=&r"(rem),
        [scaleval] "=&r"(scaleval), [sum] "=&r"(sum), [val] "=&r"(val)
      : [bh] "r"(boxheight), [x] "r"(x), [dx] "r"(dx)
      : "memory", "$vr0", "$vr1");
}
#endif  // HAS_SCALEADDCOLS1_LSX

#ifdef HAS_SCALEADDCOLS2_LSX
static const uint64_t kBoxMask4La[4] = {
    0xffffULL,
    0xffffffffULL,
    0xffffffffffffULL,
    0xffffffffffffffffULL,
};

void ScaleAddCols2_LSX(int dst_width,
                       int boxheight,
                       int x,
                       int dx,
                       const uint16_t* src_ptr,
                       uint8_t* dst_ptr) {
  int64_t minboxwidth, x64, dx64;
  uint64_t sc0, sc1, ix, bw, t0, t1, t2, m0, m1;
  const uint16_t* s;
  asm volatile(
      "bstrpick.d       %[x], %[xin], 31, 0          \n"
      "bstrpick.d       %[dx], %[dxin], 31, 0        \n"
      "srli.d           %[mb], %[dx], 16             \n"
      "mul.w            %[t0], %[mb], %[bh]          \n"
      "lu12i.w          %[t1], 16                    \n"
      "div.wu           %[s0], %[t1], %[t0]          \n"
      "add.w            %[t0], %[t0], %[bh]          \n"
      "div.wu           %[s1], %[t1], %[t0]          \n"
      "slti             %[t0], %[mb], 4              \n"
      "beqz             %[t0], 5f                    \n"
      // 1 <= minboxwidth <= 3 (4 px/iter masked, edge trimmed by _Any_).
      "addi.d           %[t0], %[mb], -1             \n"
      "slli.d           %[t0], %[t0], 3              \n"
      "add.d            %[t0], %[tbl], %[t0]         \n"
      "ld.d             %[m0], %[t0], 0              \n"
      "ld.d             %[m1], %[t0], 8              \n"
      "1:                                            \n"
      "srli.d           %[ix], %[x], 16              \n"
      "add.d            %[x], %[x], %[dx]            \n"
      "srli.d           %[bw], %[x], 16              \n"
      "slli.d           %[t0], %[ix], 1              \n"
      "ldx.d            %[t1], %[src], %[t0]         \n"
      "sub.d            %[bw], %[bw], %[ix]          \n"
      "sub.d            %[bw], %[bw], %[mb]          \n"
      "masknez          %[t0], %[m0], %[bw]          \n"
      "maskeqz          %[t2], %[m1], %[bw]          \n"
      "or               %[t0], %[t0], %[t2]          \n"
      "and              %[t1], %[t1], %[t0]          \n"
      "vinsgr2vr.d      $vr0, %[t1], 0               \n"
      "masknez          %[t0], %[s0], %[bw]          \n"
      "maskeqz          %[t2], %[s1], %[bw]          \n"
      "or               %[t0], %[t0], %[t2]          \n"
      "vinsgr2vr.h      $vr4, %[t0], 0               \n"
      "srli.d           %[ix], %[x], 16              \n"
      "add.d            %[x], %[x], %[dx]            \n"
      "srli.d           %[bw], %[x], 16              \n"
      "slli.d           %[t0], %[ix], 1              \n"
      "ldx.d            %[t1], %[src], %[t0]         \n"
      "sub.d            %[bw], %[bw], %[ix]          \n"
      "sub.d            %[bw], %[bw], %[mb]          \n"
      "masknez          %[t0], %[m0], %[bw]          \n"
      "maskeqz          %[t2], %[m1], %[bw]          \n"
      "or               %[t0], %[t0], %[t2]          \n"
      "and              %[t1], %[t1], %[t0]          \n"
      "vinsgr2vr.d      $vr0, %[t1], 1               \n"
      "masknez          %[t0], %[s0], %[bw]          \n"
      "maskeqz          %[t2], %[s1], %[bw]          \n"
      "or               %[t0], %[t0], %[t2]          \n"
      "vinsgr2vr.h      $vr4, %[t0], 1               \n"
      "srli.d           %[ix], %[x], 16              \n"
      "add.d            %[x], %[x], %[dx]            \n"
      "srli.d           %[bw], %[x], 16              \n"
      "slli.d           %[t0], %[ix], 1              \n"
      "ldx.d            %[t1], %[src], %[t0]         \n"
      "sub.d            %[bw], %[bw], %[ix]          \n"
      "sub.d            %[bw], %[bw], %[mb]          \n"
      "masknez          %[t0], %[m0], %[bw]          \n"
      "maskeqz          %[t2], %[m1], %[bw]          \n"
      "or               %[t0], %[t0], %[t2]          \n"
      "and              %[t1], %[t1], %[t0]          \n"
      "vinsgr2vr.d      $vr1, %[t1], 0               \n"
      "masknez          %[t0], %[s0], %[bw]          \n"
      "maskeqz          %[t2], %[s1], %[bw]          \n"
      "or               %[t0], %[t0], %[t2]          \n"
      "vinsgr2vr.h      $vr4, %[t0], 2               \n"
      "srli.d           %[ix], %[x], 16              \n"
      "add.d            %[x], %[x], %[dx]            \n"
      "srli.d           %[bw], %[x], 16              \n"
      "slli.d           %[t0], %[ix], 1              \n"
      "ldx.d            %[t1], %[src], %[t0]         \n"
      "sub.d            %[bw], %[bw], %[ix]          \n"
      "sub.d            %[bw], %[bw], %[mb]          \n"
      "masknez          %[t0], %[m0], %[bw]          \n"
      "maskeqz          %[t2], %[m1], %[bw]          \n"
      "or               %[t0], %[t0], %[t2]          \n"
      "and              %[t1], %[t1], %[t0]          \n"
      "vinsgr2vr.d      $vr1, %[t1], 1               \n"
      "masknez          %[t0], %[s0], %[bw]          \n"
      "maskeqz          %[t2], %[s1], %[bw]          \n"
      "or               %[t0], %[t0], %[t2]          \n"
      "vinsgr2vr.h      $vr4, %[t0], 3               \n"
      "vpickev.h        $vr2, $vr1, $vr0             \n"
      "vpickod.h        $vr3, $vr1, $vr0             \n"
      "vadd.h           $vr0, $vr2, $vr3             \n"
      "vpickev.h        $vr2, $vr0, $vr0             \n"
      "vpickod.h        $vr3, $vr0, $vr0             \n"
      "vadd.h           $vr0, $vr2, $vr3             \n"
      "vmuh.hu          $vr0, $vr0, $vr4             \n"
      "vpickev.b        $vr0, $vr0, $vr0             \n"
      "vstelm.w         $vr0, %[dst], 0, 0           \n"
      "addi.d           %[dst], %[dst], 4            \n"
      "addi.w           %[w], %[w], -4               \n"
      "bnez             %[w], 1b                     \n"
      "b                9f                           \n"
      // minboxwidth >= 8 (8-word reduction + scalar tail per pixel).
      "5:                                            \n"
      "srli.d           %[ix], %[x], 16              \n"
      "add.d            %[x], %[x], %[dx]            \n"
      "srli.d           %[bw], %[x], 16              \n"
      "sub.d            %[bw], %[bw], %[ix]          \n"
      "slli.d           %[s], %[ix], 1               \n"
      "add.d            %[s], %[src], %[s]           \n"
      "vldi             $vr0, 0                      \n"
      "srli.d           %[t0], %[bw], 3              \n"
      "6:                                            \n"
      "vld              $vr1, %[s], 0                \n"
      "vadd.h           $vr0, $vr0, $vr1             \n"
      "addi.d           %[s], %[s], 16               \n"
      "addi.d           %[t0], %[t0], -1             \n"
      "bnez             %[t0], 6b                    \n"
      "vbsrl.v          $vr1, $vr0, 8                \n"
      "vadd.h           $vr0, $vr0, $vr1             \n"
      "vbsrl.v          $vr1, $vr0, 4                \n"
      "vadd.h           $vr0, $vr0, $vr1             \n"
      "vbsrl.v          $vr1, $vr0, 2                \n"
      "vadd.h           $vr0, $vr0, $vr1             \n"
      "vpickve2gr.hu    %[t1], $vr0, 0               \n"
      "andi             %[t0], %[bw], 7              \n"
      "beqz             %[t0], 8f                    \n"
      "7:                                            \n"
      "ld.hu            %[t2], %[s], 0               \n"
      "add.w            %[t1], %[t1], %[t2]          \n"
      "addi.d           %[s], %[s], 2                \n"
      "addi.d           %[t0], %[t0], -1             \n"
      "bnez             %[t0], 7b                    \n"
      "8:                                            \n"
      "sub.d            %[t0], %[bw], %[mb]          \n"
      "masknez          %[t2], %[s0], %[t0]          \n"
      "maskeqz          %[t0], %[s1], %[t0]          \n"
      "or               %[t2], %[t2], %[t0]          \n"
      "mul.w            %[t1], %[t1], %[t2]          \n"
      "srli.w           %[t1], %[t1], 16             \n"
      "st.b             %[t1], %[dst], 0             \n"
      "addi.d           %[dst], %[dst], 1            \n"
      "addi.w           %[w], %[w], -1               \n"
      "bnez             %[w], 5b                     \n"
      "9:                                            \n"
      : [dst] "+r"(dst_ptr), [w] "+r"(dst_width), [x] "=&r"(x64),
        [dx] "=&r"(dx64), [mb] "=&r"(minboxwidth), [s0] "=&r"(sc0),
        [s1] "=&r"(sc1), [ix] "=&r"(ix), [bw] "=&r"(bw), [t0] "=&r"(t0),
        [t1] "=&r"(t1), [t2] "=&r"(t2), [m0] "=&r"(m0), [m1] "=&r"(m1),
        [s] "=&r"(s)
      : [src] "r"(src_ptr), [bh] "r"(boxheight), [xin] "r"(x), [dxin] "r"(dx),
        [tbl] "r"(kBoxMask4La)
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4");
}
#endif  // HAS_SCALEADDCOLS2_LSX

#ifdef HAS_SCALEADDCOLS1_16_LSX
void ScaleAddCols1_16_LSX(int dst_width,
                          int boxheight,
                          int x,
                          int dx,
                          const uint32_t* src_ptr,
                          uint16_t* dst_ptr) {
  int boxwidth = (dx >> 16) < 1 ? 1 : (dx >> 16);
  uint32_t scaleval = 65536u / (uint32_t)(boxwidth * boxheight);
  const uint32_t* s = src_ptr + (x >> 16);
  if (boxwidth == 3) {
    int cnt;
    uint32_t t0, t1, t2;
    asm volatile(
        "srai.w           %[cnt], %[w], 2              \n"
        "beqz             %[cnt], 2f                   \n"
        "vld              $vr6, %[shuf], 0             \n"
        "vld              $vr7, %[shuf], 16            \n"
        "vld              $vr8, %[shuf], 32            \n"
        "vld              $vr9, %[shuf], 48            \n"
        "vld              $vr10, %[shuf], 64           \n"
        "vld              $vr11, %[shuf], 80           \n"
        "vreplgr2vr.w     $vr12, %[scaleval]           \n"

        "1:                                            \n"
        "vld              $vr0, %[s], 0                \n"
        "vld              $vr1, %[s], 16               \n"
        "vld              $vr2, %[s], 32               \n"
        "addi.d           %[s], %[s], 48               \n"
        "vshuf.b          $vr3, $vr1, $vr0, $vr6       \n"
        "vshuf.b          $vr4, $vr1, $vr0, $vr7       \n"
        "vshuf.b          $vr5, $vr1, $vr0, $vr8       \n"
        "vshuf.b          $vr3, $vr2, $vr3, $vr9       \n"
        "vshuf.b          $vr4, $vr2, $vr4, $vr10      \n"
        "vshuf.b          $vr5, $vr2, $vr5, $vr11      \n"
        "vadd.w           $vr3, $vr3, $vr4             \n"
        "vadd.w           $vr3, $vr3, $vr5             \n"
        "vmul.w           $vr3, $vr3, $vr12            \n"
        "vsrlni.h.w       $vr3, $vr3, 16               \n"
        "vstelm.d         $vr3, %[dst], 0, 0           \n"
        "addi.d           %[dst], %[dst], 8            \n"
        "addi.w           %[cnt], %[cnt], -1           \n"
        "bnez             %[cnt], 1b                   \n"
        "andi             %[w], %[w], 3                \n"
        "beqz             %[w], 3f                     \n"

        "2:                                            \n"
        "ld.wu            %[t0], %[s], 0               \n"
        "ld.wu            %[t1], %[s], 4               \n"
        "ld.wu            %[t2], %[s], 8               \n"
        "addi.d           %[s], %[s], 12               \n"
        "add.w            %[t0], %[t0], %[t1]          \n"
        "add.w            %[t0], %[t0], %[t2]          \n"
        "mul.w            %[t0], %[t0], %[scaleval]    \n"
        "srli.w           %[t0], %[t0], 16             \n"
        "st.h             %[t0], %[dst], 0             \n"
        "addi.d           %[dst], %[dst], 2            \n"
        "addi.w           %[w], %[w], -1               \n"
        "bnez             %[w], 2b                     \n"

        "3:                                            \n"
        : [s] "+r"(s),                      // %[s]
          [dst] "+r"(dst_ptr),              // %[dst]
          [w] "+r"(dst_width),              // %[w]
          [cnt] "=&r"(cnt),                 // %[cnt]
          [t0] "=&r"(t0),                   // %[t0]
          [t1] "=&r"(t1),                   // %[t1]
          [t2] "=&r"(t2)                    // %[t2]
        : [scaleval] "r"(scaleval),         // %[scaleval]
          [shuf] "r"(kScaleUVAddCols3Shuf)  // %[shuf]
        : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5", "$vr6",
          "$vr7", "$vr8", "$vr9", "$vr10", "$vr11", "$vr12");
    return;
  }
  int cnt, rem;
  uint32_t sum, val;
  asm volatile(
      "1:                                              \n"
      "move             %[sum], $zero                  \n"
      "srai.w           %[cnt], %[bw], 2               \n"
      "beqz             %[cnt], 3f                     \n"
      "vldi             $vr0, 0                        \n"

      "2:                                              \n"
      "vld              $vr1, %[s], 0                  \n"
      "vadd.w           $vr0, $vr0, $vr1               \n"
      "addi.d           %[s], %[s], 16                 \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 2b                     \n"

      "vbsrl.v          $vr1, $vr0, 8                  \n"
      "vadd.w           $vr0, $vr0, $vr1               \n"
      "vbsrl.v          $vr1, $vr0, 4                  \n"
      "vadd.w           $vr0, $vr0, $vr1               \n"
      "vpickve2gr.wu    %[sum], $vr0, 0                \n"

      "3:                                              \n"
      "andi             %[rem], %[bw], 3               \n"
      "beqz             %[rem], 5f                     \n"

      "4:                                              \n"
      "ld.wu            %[val], %[s], 0                \n"
      "add.w            %[sum], %[sum], %[val]         \n"
      "addi.d           %[s], %[s], 4                  \n"
      "addi.w           %[rem], %[rem], -1             \n"
      "bnez             %[rem], 4b                     \n"

      "5:                                              \n"
      "mul.w            %[sum], %[sum], %[scaleval]    \n"
      "srli.w           %[sum], %[sum], 16             \n"
      "st.h             %[sum], %[dst], 0              \n"
      "addi.d           %[dst], %[dst], 2              \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"
      : [s] "+r"(s),              // %[s]
        [dst] "+r"(dst_ptr),      // %[dst]
        [w] "+r"(dst_width),      // %[w]
        [cnt] "=&r"(cnt),         // %[cnt]
        [rem] "=&r"(rem),         // %[rem]
        [sum] "=&r"(sum),         // %[sum]
        [val] "=&r"(val)          // %[val]
      : [bw] "r"(boxwidth),       // %[bw]
        [scaleval] "r"(scaleval)  // %[scaleval]
      : "memory", "$vr0", "$vr1");
}
#endif  // HAS_SCALEADDCOLS1_16_LSX

#ifdef HAS_SCALEADDCOLS2_16_LSX
void ScaleAddCols2_16_LSX(int dst_width,
                          int boxheight,
                          int x,
                          int dx,
                          const uint32_t* src_ptr,
                          uint16_t* dst_ptr) {
  int minboxwidth = dx >> 16;
  int w0 = minboxwidth < 1 ? 1 : minboxwidth;
  int w1 = (minboxwidth + 1) < 1 ? 1 : (minboxwidth + 1);
  uint32_t sc0 = 65536u / (uint32_t)(w0 * boxheight);
  uint32_t sc1 = 65536u / (uint32_t)(w1 * boxheight);
  int ix, bw, cnt;
  const uint32_t* s;
  uint32_t sum, val;
  asm volatile(
      "1:                                              \n"
      "srai.w           %[ix], %[x], 16                \n"
      "add.w            %[x], %[x], %[dx]              \n"
      "srai.w           %[bw], %[x], 16                \n"
      "sub.w            %[bw], %[bw], %[ix]            \n"
      "slti             %[cnt], %[bw], 1               \n"
      "masknez          %[bw], %[bw], %[cnt]           \n"
      "or               %[bw], %[bw], %[cnt]           \n"

      "slli.d           %[s], %[ix], 2                 \n"
      "add.d            %[s], %[src], %[s]             \n"
      "move             %[sum], $zero                  \n"
      "srai.w           %[cnt], %[bw], 2               \n"
      "beqz             %[cnt], 4f                     \n"
      "vldi             $vr0, 0                        \n"

      "3:                                              \n"
      "vld              $vr1, %[s], 0                  \n"
      "vadd.w           $vr0, $vr0, $vr1               \n"
      "addi.d           %[s], %[s], 16                 \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 3b                     \n"

      "vbsrl.v          $vr1, $vr0, 8                  \n"
      "vadd.w           $vr0, $vr0, $vr1               \n"
      "vbsrl.v          $vr1, $vr0, 4                  \n"
      "vadd.w           $vr0, $vr0, $vr1               \n"
      "vpickve2gr.wu    %[sum], $vr0, 0                \n"

      "4:                                              \n"
      "andi             %[cnt], %[bw], 3               \n"
      "beqz             %[cnt], 6f                     \n"

      "5:                                              \n"
      "ld.wu            %[val], %[s], 0                \n"
      "add.w            %[sum], %[sum], %[val]         \n"
      "addi.d           %[s], %[s], 4                  \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 5b                     \n"

      "6:                                              \n"
      "sub.w            %[cnt], %[bw], %[minbw]        \n"
      "masknez          %[val], %[sc0], %[cnt]         \n"
      "maskeqz          %[cnt], %[sc1], %[cnt]         \n"
      "or               %[val], %[val], %[cnt]         \n"

      "mul.w            %[sum], %[sum], %[val]         \n"
      "srli.w           %[sum], %[sum], 16             \n"
      "st.h             %[sum], %[dst], 0              \n"
      "addi.d           %[dst], %[dst], 2              \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"
      : [dst] "+r"(dst_ptr),       // %[dst]
        [w] "+r"(dst_width),       // %[w]
        [x] "+r"(x),               // %[x]
        [ix] "=&r"(ix),            // %[ix]
        [bw] "=&r"(bw),            // %[bw]
        [cnt] "=&r"(cnt),          // %[cnt]
        [s] "=&r"(s),              // %[s]
        [sum] "=&r"(sum),          // %[sum]
        [val] "=&r"(val)           // %[val]
      : [src] "r"(src_ptr),        // %[src]
        [dx] "r"(dx),              // %[dx]
        [minbw] "r"(minboxwidth),  // %[minbw]
        [sc0] "r"(sc0),            // %[sc0]
        [sc1] "r"(sc1)             // %[sc1]
      : "memory", "$vr0", "$vr1");
}
#endif  // HAS_SCALEADDCOLS2_16_LSX

#ifdef HAS_SCALEADDCOLS_LARGE_LSX
void ScaleAddCols_Large_LSX(int dst_width,
                            int boxheight,
                            int x,
                            int dx,
                            int channels,
                            const uint32_t* src_ptr,
                            uint8_t* dst_ptr) {
  assert(channels == 1 || channels == 2);
  uint64_t ux = (uint32_t)x;
  uint64_t udx = (uint32_t)dx;
  uint64_t bh = (uint64_t)(uint32_t)boxheight;
  if (channels == 1) {
    int64_t ix, bw, cnt;
    const uint32_t* s;
    uint64_t sum, area, val;
    asm volatile(
        "1:                                            \n"
        "srli.d           %[ix], %[ux], 16             \n"
        "add.d            %[ux], %[ux], %[udx]         \n"
        "srli.d           %[bw], %[ux], 16             \n"
        "sub.d            %[bw], %[bw], %[ix]          \n"
        "slti             %[cnt], %[bw], 1             \n"
        "masknez          %[bw], %[bw], %[cnt]         \n"
        "or               %[bw], %[bw], %[cnt]         \n"

        "slli.d           %[s], %[ix], 2               \n"
        "add.d            %[s], %[src], %[s]           \n"
        "move             %[sum], $zero                \n"
        "srli.d           %[cnt], %[bw], 2             \n"
        "beqz             %[cnt], 4f                   \n"
        "vldi             $vr0, 0                      \n"

        "3:                                            \n"
        "vld              $vr1, %[s], 0                \n"
        "vhaddw.du.wu     $vr2, $vr1, $vr1             \n"
        "vadd.d           $vr0, $vr0, $vr2             \n"
        "addi.d           %[s], %[s], 16               \n"
        "addi.d           %[cnt], %[cnt], -1           \n"
        "bnez             %[cnt], 3b                   \n"

        "vpickve2gr.du    %[sum], $vr0, 0              \n"
        "vpickve2gr.du    %[val], $vr0, 1              \n"
        "add.d            %[sum], %[sum], %[val]       \n"

        "4:                                            \n"
        "andi             %[cnt], %[bw], 3             \n"
        "beqz             %[cnt], 6f                   \n"

        "5:                                            \n"
        "ld.wu            %[val], %[s], 0              \n"
        "add.d            %[sum], %[sum], %[val]       \n"
        "addi.d           %[s], %[s], 4                \n"
        "addi.d           %[cnt], %[cnt], -1           \n"
        "bnez             %[cnt], 5b                   \n"

        "6:                                            \n"
        "mul.d            %[area], %[bw], %[bh]        \n"
        "srli.d           %[val], %[area], 1           \n"
        "add.d            %[sum], %[sum], %[val]       \n"
        "div.du           %[sum], %[sum], %[area]      \n"
        "st.b             %[sum], %[dst], 0            \n"
        "addi.d           %[dst], %[dst], 1            \n"
        "addi.w           %[w], %[w], -1               \n"
        "bnez             %[w], 1b                     \n"
        : [dst] "+r"(dst_ptr),  // %[dst]
          [w] "+r"(dst_width),  // %[w]
          [ux] "+r"(ux),        // %[ux]
          [ix] "=&r"(ix),       // %[ix]
          [bw] "=&r"(bw),       // %[bw]
          [cnt] "=&r"(cnt),     // %[cnt]
          [s] "=&r"(s),         // %[s]
          [sum] "=&r"(sum),     // %[sum]
          [area] "=&r"(area),   // %[area]
          [val] "=&r"(val)      // %[val]
        : [src] "r"(src_ptr),   // %[src]
          [udx] "r"(udx),       // %[udx]
          [bh] "r"(bh)          // %[bh]
        : "memory", "$vr0", "$vr1", "$vr2");
  } else {
    int64_t ix, bw, cnt;
    const uint32_t* s;
    uint64_t sum0, sum1, area, val;
    asm volatile(
        "vldi             $vr3, 0                      \n"

        "1:                                            \n"
        "srli.d           %[ix], %[ux], 16             \n"
        "add.d            %[ux], %[ux], %[udx]         \n"
        "srli.d           %[bw], %[ux], 16             \n"
        "sub.d            %[bw], %[bw], %[ix]          \n"
        "slti             %[cnt], %[bw], 1             \n"
        "masknez          %[bw], %[bw], %[cnt]         \n"
        "or               %[bw], %[bw], %[cnt]         \n"

        "slli.d           %[s], %[ix], 3               \n"
        "add.d            %[s], %[src], %[s]           \n"
        "move             %[sum0], $zero               \n"
        "move             %[sum1], $zero               \n"
        "srli.d           %[cnt], %[bw], 1             \n"
        "beqz             %[cnt], 4f                   \n"
        "vldi             $vr0, 0                      \n"
        "vldi             $vr1, 0                      \n"

        "3:                                            \n"
        "vld              $vr2, %[s], 0                \n"
        "vaddwev.d.wu     $vr4, $vr2, $vr3             \n"
        "vaddwod.d.wu     $vr5, $vr2, $vr3             \n"
        "vadd.d           $vr0, $vr0, $vr4             \n"
        "vadd.d           $vr1, $vr1, $vr5             \n"
        "addi.d           %[s], %[s], 16               \n"
        "addi.d           %[cnt], %[cnt], -1           \n"
        "bnez             %[cnt], 3b                   \n"

        "vpickve2gr.du    %[sum0], $vr0, 0             \n"
        "vpickve2gr.du    %[val], $vr0, 1              \n"
        "add.d            %[sum0], %[sum0], %[val]     \n"
        "vpickve2gr.du    %[sum1], $vr1, 0             \n"
        "vpickve2gr.du    %[val], $vr1, 1              \n"
        "add.d            %[sum1], %[sum1], %[val]     \n"

        "4:                                            \n"
        "andi             %[cnt], %[bw], 1             \n"
        "beqz             %[cnt], 5f                   \n"
        "ld.wu            %[val], %[s], 0              \n"
        "add.d            %[sum0], %[sum0], %[val]     \n"
        "ld.wu            %[val], %[s], 4              \n"
        "add.d            %[sum1], %[sum1], %[val]     \n"

        "5:                                            \n"
        "mul.d            %[area], %[bw], %[bh]        \n"
        "srli.d           %[val], %[area], 1           \n"
        "add.d            %[sum0], %[sum0], %[val]     \n"
        "add.d            %[sum1], %[sum1], %[val]     \n"
        "div.du           %[sum0], %[sum0], %[area]    \n"
        "div.du           %[sum1], %[sum1], %[area]    \n"
        "st.b             %[sum0], %[dst], 0           \n"
        "st.b             %[sum1], %[dst], 1           \n"
        "addi.d           %[dst], %[dst], 2            \n"
        "addi.w           %[w], %[w], -1               \n"
        "bnez             %[w], 1b                     \n"
        : [dst] "+r"(dst_ptr),  // %[dst]
          [w] "+r"(dst_width),  // %[w]
          [ux] "+r"(ux),        // %[ux]
          [ix] "=&r"(ix),       // %[ix]
          [bw] "=&r"(bw),       // %[bw]
          [cnt] "=&r"(cnt),     // %[cnt]
          [s] "=&r"(s),         // %[s]
          [sum0] "=&r"(sum0),   // %[sum0]
          [sum1] "=&r"(sum1),   // %[sum1]
          [area] "=&r"(area),   // %[area]
          [val] "=&r"(val)      // %[val]
        : [src] "r"(src_ptr),   // %[src]
          [udx] "r"(udx),       // %[udx]
          [bh] "r"(bh)          // %[bh]
        : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5");
  }
}
#endif  // HAS_SCALEADDCOLS_LARGE_LSX

#ifdef HAS_SCALEADDCOLS_LARGE_16_LSX
void ScaleAddCols_Large_16_LSX(int dst_width,
                               int boxheight,
                               int x,
                               int dx,
                               int channels,
                               const uint32_t* src_ptr,
                               uint16_t* dst_ptr) {
  assert(channels == 1 || channels == 2);
  uint64_t ux = (uint32_t)x;
  uint64_t udx = (uint32_t)dx;
  uint64_t bh = (uint64_t)(uint32_t)boxheight;
  if (channels == 1) {
    int64_t ix, bw, cnt;
    const uint32_t* s;
    uint64_t sum, area, val;
    asm volatile(
        "1:                                            \n"
        "srli.d           %[ix], %[ux], 16             \n"
        "add.d            %[ux], %[ux], %[udx]         \n"
        "srli.d           %[bw], %[ux], 16             \n"
        "sub.d            %[bw], %[bw], %[ix]          \n"
        "slti             %[cnt], %[bw], 1             \n"
        "masknez          %[bw], %[bw], %[cnt]         \n"
        "or               %[bw], %[bw], %[cnt]         \n"

        "slli.d           %[s], %[ix], 2               \n"
        "add.d            %[s], %[src], %[s]           \n"
        "move             %[sum], $zero                \n"
        "srli.d           %[cnt], %[bw], 2             \n"
        "beqz             %[cnt], 4f                   \n"
        "vldi             $vr0, 0                      \n"

        "3:                                            \n"
        "vld              $vr1, %[s], 0                \n"
        "vhaddw.du.wu     $vr2, $vr1, $vr1             \n"
        "vadd.d           $vr0, $vr0, $vr2             \n"
        "addi.d           %[s], %[s], 16               \n"
        "addi.d           %[cnt], %[cnt], -1           \n"
        "bnez             %[cnt], 3b                   \n"

        "vpickve2gr.du    %[sum], $vr0, 0              \n"
        "vpickve2gr.du    %[val], $vr0, 1              \n"
        "add.d            %[sum], %[sum], %[val]       \n"

        "4:                                            \n"
        "andi             %[cnt], %[bw], 3             \n"
        "beqz             %[cnt], 6f                   \n"

        "5:                                            \n"
        "ld.wu            %[val], %[s], 0              \n"
        "add.d            %[sum], %[sum], %[val]       \n"
        "addi.d           %[s], %[s], 4                \n"
        "addi.d           %[cnt], %[cnt], -1           \n"
        "bnez             %[cnt], 5b                   \n"

        "6:                                            \n"
        "mul.d            %[area], %[bw], %[bh]        \n"
        "srli.d           %[val], %[area], 1           \n"
        "add.d            %[sum], %[sum], %[val]       \n"
        "div.du           %[sum], %[sum], %[area]      \n"
        "st.h             %[sum], %[dst], 0            \n"
        "addi.d           %[dst], %[dst], 2            \n"
        "addi.w           %[w], %[w], -1               \n"
        "bnez             %[w], 1b                     \n"
        : [dst] "+r"(dst_ptr),  // %[dst]
          [w] "+r"(dst_width),  // %[w]
          [ux] "+r"(ux),        // %[ux]
          [ix] "=&r"(ix),       // %[ix]
          [bw] "=&r"(bw),       // %[bw]
          [cnt] "=&r"(cnt),     // %[cnt]
          [s] "=&r"(s),         // %[s]
          [sum] "=&r"(sum),     // %[sum]
          [area] "=&r"(area),   // %[area]
          [val] "=&r"(val)      // %[val]
        : [src] "r"(src_ptr),   // %[src]
          [udx] "r"(udx),       // %[udx]
          [bh] "r"(bh)          // %[bh]
        : "memory", "$vr0", "$vr1", "$vr2");
  } else {
    int64_t ix, bw, cnt;
    const uint32_t* s;
    uint64_t sum0, sum1, area, val;
    asm volatile(
        "vldi             $vr3, 0                      \n"

        "1:                                            \n"
        "srli.d           %[ix], %[ux], 16             \n"
        "add.d            %[ux], %[ux], %[udx]         \n"
        "srli.d           %[bw], %[ux], 16             \n"
        "sub.d            %[bw], %[bw], %[ix]          \n"
        "slti             %[cnt], %[bw], 1             \n"
        "masknez          %[bw], %[bw], %[cnt]         \n"
        "or               %[bw], %[bw], %[cnt]         \n"

        "slli.d           %[s], %[ix], 3               \n"
        "add.d            %[s], %[src], %[s]           \n"
        "move             %[sum0], $zero               \n"
        "move             %[sum1], $zero               \n"
        "srli.d           %[cnt], %[bw], 1             \n"
        "beqz             %[cnt], 4f                   \n"
        "vldi             $vr0, 0                      \n"
        "vldi             $vr1, 0                      \n"

        "3:                                            \n"
        "vld              $vr2, %[s], 0                \n"
        "vaddwev.d.wu     $vr4, $vr2, $vr3             \n"
        "vaddwod.d.wu     $vr5, $vr2, $vr3             \n"
        "vadd.d           $vr0, $vr0, $vr4             \n"
        "vadd.d           $vr1, $vr1, $vr5             \n"
        "addi.d           %[s], %[s], 16               \n"
        "addi.d           %[cnt], %[cnt], -1           \n"
        "bnez             %[cnt], 3b                   \n"

        "vpickve2gr.du    %[sum0], $vr0, 0             \n"
        "vpickve2gr.du    %[val], $vr0, 1              \n"
        "add.d            %[sum0], %[sum0], %[val]     \n"
        "vpickve2gr.du    %[sum1], $vr1, 0             \n"
        "vpickve2gr.du    %[val], $vr1, 1              \n"
        "add.d            %[sum1], %[sum1], %[val]     \n"

        "4:                                            \n"
        "andi             %[cnt], %[bw], 1             \n"
        "beqz             %[cnt], 5f                   \n"
        "ld.wu            %[val], %[s], 0              \n"
        "add.d            %[sum0], %[sum0], %[val]     \n"
        "ld.wu            %[val], %[s], 4              \n"
        "add.d            %[sum1], %[sum1], %[val]     \n"

        "5:                                            \n"
        "mul.d            %[area], %[bw], %[bh]        \n"
        "srli.d           %[val], %[area], 1           \n"
        "add.d            %[sum0], %[sum0], %[val]     \n"
        "add.d            %[sum1], %[sum1], %[val]     \n"
        "div.du           %[sum0], %[sum0], %[area]    \n"
        "div.du           %[sum1], %[sum1], %[area]    \n"
        "st.h             %[sum0], %[dst], 0           \n"
        "st.h             %[sum1], %[dst], 2           \n"
        "addi.d           %[dst], %[dst], 4            \n"
        "addi.w           %[w], %[w], -1               \n"
        "bnez             %[w], 1b                     \n"
        : [dst] "+r"(dst_ptr),  // %[dst]
          [w] "+r"(dst_width),  // %[w]
          [ux] "+r"(ux),        // %[ux]
          [ix] "=&r"(ix),       // %[ix]
          [bw] "=&r"(bw),       // %[bw]
          [cnt] "=&r"(cnt),     // %[cnt]
          [s] "=&r"(s),         // %[s]
          [sum0] "=&r"(sum0),   // %[sum0]
          [sum1] "=&r"(sum1),   // %[sum1]
          [area] "=&r"(area),   // %[area]
          [val] "=&r"(val)      // %[val]
        : [src] "r"(src_ptr),   // %[src]
          [udx] "r"(udx),       // %[udx]
          [bh] "r"(bh)          // %[bh]
        : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5");
  }
}
#endif  // HAS_SCALEADDCOLS_LARGE_16_LSX

#ifdef HAS_SCALEARGBROWDOWN2_LASX
void ScaleARGBRowDown2_LASX(const uint8_t* src_argb,
                            ptrdiff_t src_stride,
                            uint8_t* dst_argb,
                            int dst_width) {
  (void)src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 3                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "xvld             $xr0, %[src], 0                \n"
      "xvld             $xr1, %[src], 32               \n"
      "xvpickod.w       $xr0, $xr1, $xr0               \n"
      "xvpermi.d        $xr0, $xr0, 0xd8               \n"
      "xvst             $xr0, %[dst], 0                \n"
      "addi.d           %[src], %[src], 64             \n"
      "addi.d           %[dst], %[dst], 32             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [src] "+r"(src_argb),  // %[src]
        [dst] "+r"(dst_argb),  // %[dst]
        [w] "+r"(dst_width)    // %[w]
      :
      : "memory", "$xr0", "$xr1");
}

void ScaleARGBRowDown2Box_LASX(const uint8_t* src_argb,
                               ptrdiff_t src_stride,
                               uint8_t* dst_argb,
                               int dst_width) {
  const uint8_t* t = src_argb + src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 3                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "xvld             $xr0, %[s], 0                  \n"
      "xvld             $xr1, %[s], 32                 \n"
      "xvld             $xr2, %[t], 0                  \n"
      "xvld             $xr3, %[t], 32                 \n"
      "xvpickev.w       $xr4, $xr1, $xr0               \n"
      "xvpickod.w       $xr5, $xr1, $xr0               \n"
      "xvpickev.w       $xr6, $xr3, $xr2               \n"
      "xvpickod.w       $xr7, $xr3, $xr2               \n"
      "xvaddwev.h.bu    $xr0, $xr4, $xr5               \n"
      "xvaddwod.h.bu    $xr1, $xr4, $xr5               \n"
      "xvaddwev.h.bu    $xr2, $xr6, $xr7               \n"
      "xvaddwod.h.bu    $xr3, $xr6, $xr7               \n"
      "xvadd.h          $xr0, $xr0, $xr2               \n"
      "xvadd.h          $xr1, $xr1, $xr3               \n"
      "xvsrari.h        $xr0, $xr0, 2                  \n"
      "xvsrari.h        $xr1, $xr1, 2                  \n"
      "xvpackev.b       $xr0, $xr1, $xr0               \n"
      "xvpermi.d        $xr0, $xr0, 0xd8               \n"
      "xvst             $xr0, %[dst], 0                \n"
      "addi.d           %[s], %[s], 64                 \n"
      "addi.d           %[t], %[t], 64                 \n"
      "addi.d           %[dst], %[dst], 32             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [s] "+r"(src_argb),    // %[s]
        [t] "+r"(t),           // %[t]
        [dst] "+r"(dst_argb),  // %[dst]
        [w] "+r"(dst_width)    // %[w]
      :
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5", "$xr6",
        "$xr7");
}
#endif  // HAS_SCALEARGBROWDOWN2_LASX

#ifdef HAS_SCALEARGBROWDOWNEVEN_LASX
void ScaleARGBRowDownEven_LASX(const uint8_t* src_argb,
                               ptrdiff_t src_stride,
                               int32_t src_stepx,
                               uint8_t* dst_argb,
                               int dst_width) {
  const ptrdiff_t step = (ptrdiff_t)src_stepx * 4;
  uint32_t r0, r1, r2, r3;
  (void)src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 3                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "ld.w             %[r0], %[src], 0               \n"
      "add.d            %[src], %[src], %[step]        \n"
      "ld.w             %[r1], %[src], 0               \n"
      "add.d            %[src], %[src], %[step]        \n"
      "ld.w             %[r2], %[src], 0               \n"
      "add.d            %[src], %[src], %[step]        \n"
      "ld.w             %[r3], %[src], 0               \n"
      "add.d            %[src], %[src], %[step]        \n"
      "xvinsgr2vr.w     $xr0, %[r0], 0                 \n"
      "xvinsgr2vr.w     $xr0, %[r1], 1                 \n"
      "xvinsgr2vr.w     $xr0, %[r2], 2                 \n"
      "xvinsgr2vr.w     $xr0, %[r3], 3                 \n"
      "ld.w             %[r0], %[src], 0               \n"
      "add.d            %[src], %[src], %[step]        \n"
      "ld.w             %[r1], %[src], 0               \n"
      "add.d            %[src], %[src], %[step]        \n"
      "ld.w             %[r2], %[src], 0               \n"
      "add.d            %[src], %[src], %[step]        \n"
      "ld.w             %[r3], %[src], 0               \n"
      "add.d            %[src], %[src], %[step]        \n"
      "xvinsgr2vr.w     $xr0, %[r0], 4                 \n"
      "xvinsgr2vr.w     $xr0, %[r1], 5                 \n"
      "xvinsgr2vr.w     $xr0, %[r2], 6                 \n"
      "xvinsgr2vr.w     $xr0, %[r3], 7                 \n"
      "xvst             $xr0, %[dst], 0                \n"
      "addi.d           %[dst], %[dst], 32             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [src] "+r"(src_argb),  // %[src]
        [dst] "+r"(dst_argb),  // %[dst]
        [w] "+r"(dst_width),   // %[w]
        [r0] "=&r"(r0),        // %[r0]
        [r1] "=&r"(r1),        // %[r1]
        [r2] "=&r"(r2),        // %[r2]
        [r3] "=&r"(r3)         // %[r3]
      : [step] "r"(step)       // %[step]
      : "memory", "$xr0");
}

void ScaleARGBRowDownEvenBox_LASX(const uint8_t* src_argb,
                                  ptrdiff_t src_stride,
                                  int src_stepx,
                                  uint8_t* dst_argb,
                                  int dst_width) {
  const ptrdiff_t step = (ptrdiff_t)src_stepx * 4;
  const uint8_t* next_argb = src_argb + src_stride;
  uint64_t r0, r1;
  asm volatile(
      "srai.w           %[w], %[w], 3                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "ld.d             %[r0], %[s], 0                 \n"
      "add.d            %[s], %[s], %[step]            \n"
      "ld.d             %[r1], %[s], 0                 \n"
      "add.d            %[s], %[s], %[step]            \n"
      "xvinsgr2vr.d     $xr0, %[r0], 0                 \n"
      "xvinsgr2vr.d     $xr0, %[r1], 1                 \n"
      "ld.d             %[r0], %[s], 0                 \n"
      "add.d            %[s], %[s], %[step]            \n"
      "ld.d             %[r1], %[s], 0                 \n"
      "add.d            %[s], %[s], %[step]            \n"
      "xvinsgr2vr.d     $xr1, %[r0], 0                 \n"
      "xvinsgr2vr.d     $xr1, %[r1], 1                 \n"
      "ld.d             %[r0], %[s], 0                 \n"
      "add.d            %[s], %[s], %[step]            \n"
      "ld.d             %[r1], %[s], 0                 \n"
      "add.d            %[s], %[s], %[step]            \n"
      "xvinsgr2vr.d     $xr0, %[r0], 2                 \n"
      "xvinsgr2vr.d     $xr0, %[r1], 3                 \n"
      "ld.d             %[r0], %[s], 0                 \n"
      "add.d            %[s], %[s], %[step]            \n"
      "ld.d             %[r1], %[s], 0                 \n"
      "add.d            %[s], %[s], %[step]            \n"
      "xvinsgr2vr.d     $xr1, %[r0], 2                 \n"
      "xvinsgr2vr.d     $xr1, %[r1], 3                 \n"

      "ld.d             %[r0], %[t], 0                 \n"
      "add.d            %[t], %[t], %[step]            \n"
      "ld.d             %[r1], %[t], 0                 \n"
      "add.d            %[t], %[t], %[step]            \n"
      "xvinsgr2vr.d     $xr2, %[r0], 0                 \n"
      "xvinsgr2vr.d     $xr2, %[r1], 1                 \n"
      "ld.d             %[r0], %[t], 0                 \n"
      "add.d            %[t], %[t], %[step]            \n"
      "ld.d             %[r1], %[t], 0                 \n"
      "add.d            %[t], %[t], %[step]            \n"
      "xvinsgr2vr.d     $xr3, %[r0], 0                 \n"
      "xvinsgr2vr.d     $xr3, %[r1], 1                 \n"
      "ld.d             %[r0], %[t], 0                 \n"
      "add.d            %[t], %[t], %[step]            \n"
      "ld.d             %[r1], %[t], 0                 \n"
      "add.d            %[t], %[t], %[step]            \n"
      "xvinsgr2vr.d     $xr2, %[r0], 2                 \n"
      "xvinsgr2vr.d     $xr2, %[r1], 3                 \n"
      "ld.d             %[r0], %[t], 0                 \n"
      "add.d            %[t], %[t], %[step]            \n"
      "ld.d             %[r1], %[t], 0                 \n"
      "add.d            %[t], %[t], %[step]            \n"
      "xvinsgr2vr.d     $xr3, %[r0], 2                 \n"
      "xvinsgr2vr.d     $xr3, %[r1], 3                 \n"

      "xvpickev.w       $xr4, $xr1, $xr0               \n"
      "xvpickod.w       $xr5, $xr1, $xr0               \n"
      "xvpickev.w       $xr6, $xr3, $xr2               \n"
      "xvpickod.w       $xr7, $xr3, $xr2               \n"
      "xvaddwev.h.bu    $xr0, $xr4, $xr5               \n"
      "xvaddwod.h.bu    $xr1, $xr4, $xr5               \n"
      "xvaddwev.h.bu    $xr2, $xr6, $xr7               \n"
      "xvaddwod.h.bu    $xr3, $xr6, $xr7               \n"
      "xvadd.h          $xr0, $xr0, $xr2               \n"
      "xvadd.h          $xr1, $xr1, $xr3               \n"
      "xvsrari.h        $xr0, $xr0, 2                  \n"
      "xvsrari.h        $xr1, $xr1, 2                  \n"
      "xvpackev.b       $xr0, $xr1, $xr0               \n"
      "xvst             $xr0, %[dst], 0                \n"
      "addi.d           %[dst], %[dst], 32             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [s] "+r"(src_argb),    // %[s]
        [t] "+r"(next_argb),   // %[t]
        [dst] "+r"(dst_argb),  // %[dst]
        [w] "+r"(dst_width),   // %[w]
        [r0] "=&r"(r0),        // %[r0]
        [r1] "=&r"(r1)         // %[r1]
      : [step] "r"(step)       // %[step]
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5", "$xr6",
        "$xr7");
}
#endif  // HAS_SCALEARGBROWDOWNEVEN_LASX

#ifdef HAS_SCALEROWDOWN2_LASX
void ScaleRowDown2_LASX(const uint8_t* src_ptr,
                        ptrdiff_t src_stride,
                        uint8_t* dst,
                        int dst_width) {
  (void)src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 5                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "xvld             $xr0, %[src], 0                \n"
      "xvld             $xr1, %[src], 32               \n"
      "xvpickod.b       $xr0, $xr1, $xr0               \n"
      "xvpermi.d        $xr0, $xr0, 0xd8               \n"
      "xvst             $xr0, %[dst], 0                \n"
      "addi.d           %[src], %[src], 64             \n"
      "addi.d           %[dst], %[dst], 32             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),  // %[src]
        [dst] "+r"(dst),      // %[dst]
        [w] "+r"(dst_width)   // %[w]
      :
      : "memory", "$xr0", "$xr1");
}

void ScaleRowDown2Box_LASX(const uint8_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint8_t* dst,
                           int dst_width) {
  const uint8_t* src_nex = src_ptr + src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 5                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "xvld             $xr0, %[src], 0                \n"
      "xvld             $xr1, %[src], 32               \n"
      "xvld             $xr2, %[nex], 0                \n"
      "xvld             $xr3, %[nex], 32               \n"
      "xvaddwev.h.bu    $xr4, $xr0, $xr2               \n"
      "xvaddwod.h.bu    $xr5, $xr0, $xr2               \n"
      "xvaddwev.h.bu    $xr6, $xr1, $xr3               \n"
      "xvaddwod.h.bu    $xr7, $xr1, $xr3               \n"
      "xvadd.h          $xr4, $xr4, $xr5               \n"
      "xvadd.h          $xr6, $xr6, $xr7               \n"
      "xvsrarni.b.h     $xr6, $xr4, 2                  \n"
      "xvpermi.d        $xr6, $xr6, 0xd8               \n"
      "xvst             $xr6, %[dst], 0                \n"
      "addi.d           %[src], %[src], 64             \n"
      "addi.d           %[nex], %[nex], 64             \n"
      "addi.d           %[dst], %[dst], 32             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),  // %[src]
        [nex] "+r"(src_nex),  // %[nex]
        [dst] "+r"(dst),      // %[dst]
        [w] "+r"(dst_width)   // %[w]
      :
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5", "$xr6",
        "$xr7");
}
#endif  // HAS_SCALEROWDOWN2_LASX

#ifdef HAS_SCALEROWDOWN2_16_LASX
void ScaleRowDown2_16_LASX(const uint16_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint16_t* dst,
                           int dst_width) {
  (void)src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 4                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "xvld             $xr0, %[src], 0                \n"
      "xvld             $xr1, %[src], 32               \n"
      "xvpickod.h       $xr0, $xr1, $xr0               \n"
      "xvpermi.d        $xr0, $xr0, 0xd8               \n"
      "xvst             $xr0, %[dst], 0                \n"
      "addi.d           %[src], %[src], 64             \n"
      "addi.d           %[dst], %[dst], 32             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),  // %[src]
        [dst] "+r"(dst),      // %[dst]
        [w] "+r"(dst_width)   // %[w]
      :
      : "memory", "$xr0", "$xr1");
}

void ScaleRowDown2Box_16_LASX(const uint16_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint16_t* dst,
                              int dst_width) {
  const uint16_t* src_nex = src_ptr + src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 4                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "xvld             $xr0, %[src], 0                \n"
      "xvld             $xr1, %[src], 32               \n"
      "xvld             $xr2, %[nex], 0                \n"
      "xvld             $xr3, %[nex], 32               \n"
      "xvaddwev.w.hu    $xr4, $xr0, $xr2               \n"
      "xvaddwod.w.hu    $xr5, $xr0, $xr2               \n"
      "xvaddwev.w.hu    $xr6, $xr1, $xr3               \n"
      "xvaddwod.w.hu    $xr7, $xr1, $xr3               \n"
      "xvadd.w          $xr4, $xr4, $xr5               \n"
      "xvadd.w          $xr6, $xr6, $xr7               \n"
      "xvsrarni.h.w     $xr6, $xr4, 2                  \n"
      "xvpermi.d        $xr6, $xr6, 0xd8               \n"
      "xvst             $xr6, %[dst], 0                \n"
      "addi.d           %[src], %[src], 64             \n"
      "addi.d           %[nex], %[nex], 64             \n"
      "addi.d           %[dst], %[dst], 32             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),  // %[src]
        [nex] "+r"(src_nex),  // %[nex]
        [dst] "+r"(dst),      // %[dst]
        [w] "+r"(dst_width)   // %[w]
      :
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5", "$xr6",
        "$xr7");
}
#endif  // HAS_SCALEROWDOWN2_16_LASX

#ifdef HAS_SCALEROWDOWN4_LASX
void ScaleRowDown4_LASX(const uint8_t* src_ptr,
                        ptrdiff_t src_stride,
                        uint8_t* dst,
                        int dst_width) {
  (void)src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 4                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "xvld             $xr0, %[src], 0                \n"
      "xvld             $xr1, %[src], 32               \n"
      "xvpickev.b       $xr0, $xr1, $xr0               \n"
      "xvpermi.d        $xr0, $xr0, 0xd8               \n"
      "xvpickod.b       $xr0, $xr0, $xr0               \n"
      "xvstelm.d        $xr0, %[dst], 0, 0             \n"
      "xvstelm.d        $xr0, %[dst], 8, 2             \n"
      "addi.d           %[src], %[src], 64             \n"
      "addi.d           %[dst], %[dst], 16             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),  // %[src]
        [dst] "+r"(dst),      // %[dst]
        [w] "+r"(dst_width)   // %[w]
      :
      : "memory", "$xr0", "$xr1");
}

void ScaleRowDown4Box_LASX(const uint8_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint8_t* dst,
                           int dst_width) {
  const uint8_t* ptr1 = src_ptr + src_stride;
  const uint8_t* ptr2 = ptr1 + src_stride;
  const uint8_t* ptr3 = ptr2 + src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 4                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "xvld             $xr0, %[p0], 0                 \n"
      "xvld             $xr1, %[p0], 32                \n"
      "xvld             $xr2, %[p1], 0                 \n"
      "xvld             $xr3, %[p1], 32                \n"
      "xvld             $xr4, %[p2], 0                 \n"
      "xvld             $xr5, %[p2], 32                \n"
      "xvld             $xr6, %[p3], 0                 \n"
      "xvld             $xr7, %[p3], 32                \n"
      "xvhaddw.hu.bu    $xr0, $xr0, $xr0               \n"
      "xvhaddw.hu.bu    $xr1, $xr1, $xr1               \n"
      "xvhaddw.hu.bu    $xr2, $xr2, $xr2               \n"
      "xvhaddw.hu.bu    $xr3, $xr3, $xr3               \n"
      "xvhaddw.hu.bu    $xr4, $xr4, $xr4               \n"
      "xvhaddw.hu.bu    $xr5, $xr5, $xr5               \n"
      "xvhaddw.hu.bu    $xr6, $xr6, $xr6               \n"
      "xvhaddw.hu.bu    $xr7, $xr7, $xr7               \n"
      "xvadd.h          $xr0, $xr0, $xr2               \n"
      "xvadd.h          $xr1, $xr1, $xr3               \n"
      "xvadd.h          $xr4, $xr4, $xr6               \n"
      "xvadd.h          $xr5, $xr5, $xr7               \n"
      "xvadd.h          $xr0, $xr0, $xr4               \n"
      "xvadd.h          $xr1, $xr1, $xr5               \n"
      "xvhaddw.wu.hu    $xr0, $xr0, $xr0               \n"
      "xvhaddw.wu.hu    $xr1, $xr1, $xr1               \n"
      "xvsrarni.h.w     $xr1, $xr0, 4                  \n"
      "xvpermi.d        $xr1, $xr1, 0xd8               \n"
      "xvsrlni.b.h      $xr1, $xr1, 0                  \n"
      "xvstelm.d        $xr1, %[dst], 0, 0             \n"
      "xvstelm.d        $xr1, %[dst], 8, 2             \n"
      "addi.d           %[p0], %[p0], 64               \n"
      "addi.d           %[p1], %[p1], 64               \n"
      "addi.d           %[p2], %[p2], 64               \n"
      "addi.d           %[p3], %[p3], 64               \n"
      "addi.d           %[dst], %[dst], 16             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [p0] "+r"(src_ptr),  // %[p0]
        [p1] "+r"(ptr1),     // %[p1]
        [p2] "+r"(ptr2),     // %[p2]
        [p3] "+r"(ptr3),     // %[p3]
        [dst] "+r"(dst),     // %[dst]
        [w] "+r"(dst_width)  // %[w]
      :
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5", "$xr6",
        "$xr7");
}
#endif  // HAS_SCALEROWDOWN4_LASX

#ifdef HAS_SCALEROWDOWN38_LASX
void ScaleRowDown38_LASX(const uint8_t* src_ptr,
                         ptrdiff_t src_stride,
                         uint8_t* dst,
                         int dst_width) {
  int count = dst_width / 12;
  (void)src_stride;
  asm volatile(
      "blez             %[cnt], 2f                     \n"
      "vld              $vr2, %[shuf], 0               \n"

      "1:                                              \n"
      "xvld             $xr0, %[src], 0                \n"
      "xvpermi.d        $xr1, $xr0, 0x4e               \n"
      "vshuf.b          $vr0, $vr1, $vr0, $vr2         \n"
      "vstelm.d         $vr0, %[dst], 0, 0             \n"
      "vstelm.w         $vr0, %[dst], 8, 2             \n"
      "addi.d           %[src], %[src], 32             \n"
      "addi.d           %[dst], %[dst], 12             \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),      // %[src]
        [dst] "+r"(dst),          // %[dst]
        [cnt] "+r"(count)         // %[cnt]
      : [shuf] "r"(kScale38Shuf)  // %[shuf]
      : "memory", "$xr0", "$xr1", "$xr2");
}

void ScaleRowDown38_2_Box_LASX(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width) {
  const uint8_t* src_nex = src_ptr + src_stride;
  int count = dst_width / 12;
  int c2aaa = 0x2aaa;
  int c4000 = 0x4000;
  asm volatile(
      "blez             %[cnt], 2f                     \n"
      "vld              $vr8, %[shuf], 0               \n"
      "vreplgr2vr.h     $vr9, %[c2aaa]                 \n"
      "vreplgr2vr.w     $vr10, %[c4000]                \n"

      "1:                                              \n"
      "xvld             $xr0, %[src], 0                \n"
      "xvld             $xr2, %[nex], 0                \n"
      "xvaddwev.h.bu    $xr4, $xr0, $xr2               \n"
      "xvaddwod.h.bu    $xr5, $xr0, $xr2               \n"
      "xvpermi.d        $xr6, $xr4, 0x4e               \n"
      "xvpermi.d        $xr7, $xr5, 0x4e               \n"
      "vpickev.h        $vr0, $vr6, $vr4               \n"
      "vpickev.h        $vr1, $vr7, $vr5               \n"
      "vpackod.h        $vr2, $vr5, $vr4               \n"
      "vpackod.h        $vr3, $vr7, $vr6               \n"
      "vpickev.w        $vr4, $vr3, $vr2               \n"
      "vadd.h           $vr0, $vr0, $vr1               \n"
      "vadd.h           $vr0, $vr0, $vr4               \n"
      "vmuh.h           $vr0, $vr0, $vr9               \n"
      "vpickod.w        $vr2, $vr3, $vr2               \n"
      "vhaddw.wu.hu     $vr2, $vr2, $vr2               \n"
      "vmul.w           $vr2, $vr2, $vr10              \n"
      "vshuf.b          $vr0, $vr2, $vr0, $vr8         \n"
      "vstelm.d         $vr0, %[dst], 0, 0             \n"
      "vstelm.w         $vr0, %[dst], 8, 2             \n"
      "addi.d           %[src], %[src], 32             \n"
      "addi.d           %[nex], %[nex], 32             \n"
      "addi.d           %[dst], %[dst], 12             \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),          // %[src]
        [nex] "+r"(src_nex),          // %[nex]
        [dst] "+r"(dst_ptr),          // %[dst]
        [cnt] "+r"(count)             // %[cnt]
      : [shuf] "r"(kScale38BoxShuf),  // %[shuf]
        [c2aaa] "r"(c2aaa),           // %[c2aaa]
        [c4000] "r"(c4000)            // %[c4000]
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5", "$xr6",
        "$xr7", "$xr8", "$xr9", "$xr10");
}

void ScaleRowDown38_3_Box_LASX(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width) {
  const uint8_t* ptr1 = src_ptr + src_stride;
  const uint8_t* ptr2 = ptr1 + src_stride;
  int count = dst_width / 12;
  int c1c71 = 0x1c71;
  int c2aaa = 0x2aaa;
  asm volatile(
      "blez             %[cnt], 2f                     \n"
      "xvldi            $xr11, 0                       \n"
      "vld              $vr8, %[shuf], 0               \n"
      "vreplgr2vr.h     $vr9, %[c1c71]                 \n"
      "vreplgr2vr.w     $vr10, %[c2aaa]                \n"

      "1:                                              \n"
      "xvld             $xr0, %[p0], 0                 \n"
      "xvld             $xr2, %[p1], 0                 \n"
      "xvaddwev.h.bu    $xr4, $xr0, $xr2               \n"
      "xvaddwod.h.bu    $xr5, $xr0, $xr2               \n"
      "xvld             $xr0, %[p2], 0                 \n"
      "xvpackev.b       $xr2, $xr11, $xr0              \n"
      "xvpackod.b       $xr3, $xr11, $xr0              \n"
      "xvadd.h          $xr4, $xr4, $xr2               \n"
      "xvadd.h          $xr5, $xr5, $xr3               \n"
      "xvpermi.d        $xr6, $xr4, 0x4e               \n"
      "xvpermi.d        $xr7, $xr5, 0x4e               \n"
      "vpickev.h        $vr0, $vr6, $vr4               \n"
      "vpickev.h        $vr1, $vr7, $vr5               \n"
      "vpackod.h        $vr2, $vr5, $vr4               \n"
      "vpackod.h        $vr3, $vr7, $vr6               \n"
      "vpickev.w        $vr4, $vr3, $vr2               \n"
      "vadd.h           $vr0, $vr0, $vr1               \n"
      "vadd.h           $vr0, $vr0, $vr4               \n"
      "vmuh.h           $vr0, $vr0, $vr9               \n"
      "vpickod.w        $vr2, $vr3, $vr2               \n"
      "vhaddw.wu.hu     $vr2, $vr2, $vr2               \n"
      "vmul.w           $vr2, $vr2, $vr10              \n"
      "vshuf.b          $vr0, $vr2, $vr0, $vr8         \n"
      "vstelm.d         $vr0, %[dst], 0, 0             \n"
      "vstelm.w         $vr0, %[dst], 8, 2             \n"
      "addi.d           %[p0], %[p0], 32               \n"
      "addi.d           %[p1], %[p1], 32               \n"
      "addi.d           %[p2], %[p2], 32               \n"
      "addi.d           %[dst], %[dst], 12             \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"

      "2:                                              \n"
      : [p0] "+r"(src_ptr),           // %[p0]
        [p1] "+r"(ptr1),              // %[p1]
        [p2] "+r"(ptr2),              // %[p2]
        [dst] "+r"(dst_ptr),          // %[dst]
        [cnt] "+r"(count)             // %[cnt]
      : [shuf] "r"(kScale38BoxShuf),  // %[shuf]
        [c1c71] "r"(c1c71),           // %[c1c71]
        [c2aaa] "r"(c2aaa)            // %[c2aaa]
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5", "$xr6",
        "$xr7", "$xr8", "$xr9", "$xr10", "$xr11");
}
#endif  // HAS_SCALEROWDOWN38_LASX

#ifdef HAS_SCALEADDROW_LASX
void ScaleAddRow_LASX(const uint8_t* src_ptr,
                      uint16_t* dst_ptr,
                      int src_width) {
  asm volatile(
      "srai.w           %[w], %[w], 5                  \n"
      "blez             %[w], 2f                       \n"
      "xvldi            $xr0, 0                        \n"

      "1:                                              \n"
      "xvld             $xr1, %[src], 0                \n"
      "xvld             $xr2, %[dst], 0                \n"
      "xvld             $xr3, %[dst], 32               \n"
      "xvpermi.d        $xr1, $xr1, 0xd8               \n"
      "xvilvl.b         $xr4, $xr0, $xr1               \n"
      "xvilvh.b         $xr5, $xr0, $xr1               \n"
      "xvadd.h          $xr2, $xr2, $xr4               \n"
      "xvadd.h          $xr3, $xr3, $xr5               \n"
      "xvst             $xr2, %[dst], 0                \n"
      "xvst             $xr3, %[dst], 32               \n"
      "addi.d           %[src], %[src], 32             \n"
      "addi.d           %[dst], %[dst], 64             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),  // %[src]
        [dst] "+r"(dst_ptr),  // %[dst]
        [w] "+r"(src_width)   // %[w]
      :
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5");
}
#endif  // HAS_SCALEADDROW_LASX

#ifdef HAS_SCALEADDROW_16_LASX
void ScaleAddRow_16_LASX(const uint16_t* src_ptr,
                         uint32_t* dst_ptr,
                         int src_width) {
  asm volatile(
      "srai.w           %[w], %[w], 4                  \n"
      "blez             %[w], 2f                       \n"
      "xvldi            $xr0, 0                        \n"

      "1:                                              \n"
      "xvld             $xr1, %[src], 0                \n"
      "xvld             $xr2, %[dst], 0                \n"
      "xvld             $xr3, %[dst], 32               \n"
      "xvpermi.d        $xr1, $xr1, 0xd8               \n"
      "xvilvl.h         $xr4, $xr0, $xr1               \n"
      "xvilvh.h         $xr5, $xr0, $xr1               \n"
      "xvadd.w          $xr2, $xr2, $xr4               \n"
      "xvadd.w          $xr3, $xr3, $xr5               \n"
      "xvst             $xr2, %[dst], 0                \n"
      "xvst             $xr3, %[dst], 32               \n"
      "addi.d           %[src], %[src], 32             \n"
      "addi.d           %[dst], %[dst], 64             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),  // %[src]
        [dst] "+r"(dst_ptr),  // %[dst]
        [w] "+r"(src_width)   // %[w]
      :
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5");
}
#endif  // HAS_SCALEADDROW_16_LASX

#ifdef HAS_SCALEUVADDCOLS3_LASX
void ScaleUVAddCols3_LASX(int dst_width,
                          int scaleval,
                          const uint16_t* src_uv,
                          uint8_t* dst_uv) {
  asm volatile(
      "vld              $vr6, %[shuf], 0               \n"
      "vld              $vr7, %[shuf], 16              \n"
      "vld              $vr8, %[shuf], 32              \n"
      "vld              $vr9, %[shuf], 48              \n"
      "vld              $vr10, %[shuf], 64             \n"
      "vld              $vr11, %[shuf], 80             \n"
      "xvpermi.d        $xr6, $xr6, 0x44               \n"
      "xvpermi.d        $xr7, $xr7, 0x44               \n"
      "xvpermi.d        $xr8, $xr8, 0x44               \n"
      "xvpermi.d        $xr9, $xr9, 0x44               \n"
      "xvpermi.d        $xr10, $xr10, 0x44             \n"
      "xvpermi.d        $xr11, $xr11, 0x44             \n"
      "xvreplgr2vr.h    $xr12, %[scaleval]             \n"

      "1:                                              \n"
      "vld              $vr0, %[src_uv], 0             \n"
      "vld              $vr1, %[src_uv], 16            \n"
      "vld              $vr2, %[src_uv], 32            \n"
      "vld              $vr3, %[src_uv], 48            \n"
      "vld              $vr4, %[src_uv], 64            \n"
      "vld              $vr5, %[src_uv], 80            \n"
      "addi.d           %[src_uv], %[src_uv], 96       \n"
      "xvpermi.q        $xr0, $xr3, 0x02               \n"
      "xvpermi.q        $xr1, $xr4, 0x02               \n"
      "xvpermi.q        $xr2, $xr5, 0x02               \n"
      "xvshuf.b         $xr3, $xr1, $xr0, $xr6         \n"
      "xvshuf.b         $xr4, $xr1, $xr0, $xr7         \n"
      "xvshuf.b         $xr5, $xr1, $xr0, $xr8         \n"
      "xvshuf.b         $xr3, $xr2, $xr3, $xr9         \n"
      "xvshuf.b         $xr4, $xr2, $xr4, $xr10        \n"
      "xvshuf.b         $xr5, $xr2, $xr5, $xr11        \n"
      "xvadd.h          $xr3, $xr3, $xr4               \n"
      "xvadd.h          $xr3, $xr3, $xr5               \n"
      "xvmuh.hu         $xr3, $xr3, $xr12              \n"
      "xvpermi.d        $xr4, $xr3, 0x4e               \n"
      "vpickev.b        $vr0, $vr4, $vr3               \n"
      "vst              $vr0, %[dst_uv], 0             \n"
      "addi.d           %[dst_uv], %[dst_uv], 16       \n"
      "addi.w           %[dst_width], %[dst_width], -8 \n"
      "bgtz             %[dst_width], 1b               \n"
      : [src_uv] "+r"(src_uv),            // %[src_uv]
        [dst_uv] "+r"(dst_uv),            // %[dst_uv]
        [dst_width] "+r"(dst_width)       // %[dst_width]
      : [scaleval] "r"(scaleval),         // %[scaleval]
        [shuf] "r"(kScaleUVAddCols3Shuf)  // %[shuf]
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5", "$xr6",
        "$xr7", "$xr8", "$xr9", "$xr10", "$xr11", "$xr12");
}
#endif  // HAS_SCALEUVADDCOLS3_LASX

#if defined(HAS_SCALEFILTERCOLS_LASX) ||                                       \
    defined(HAS_SCALEFILTERCOLS_16_LASX) || defined(HAS_SCALEARGBCOLS_LASX) || \
    defined(HAS_SCALEARGBFILTERCOLS_LASX) ||                                   \
    defined(HAS_SCALEUVFILTERCOLS_LASX)
static const uint64_t kRamp01234567[4] = {
    0x0000000100000000ULL, 0x0000000300000002ULL, 0x0000000500000004ULL,
    0x0000000700000006ULL};
#endif

#ifdef HAS_SCALEFILTERCOLS_LASX
void ScaleFilterCols_LASX(uint8_t* dst_ptr,
                          const uint8_t* src_ptr,
                          int dst_width,
                          int x,
                          int dx) {
  ptrdiff_t np = dst_width & ~7;
  int rem = dst_width & 7;
  ptrdiff_t i0, i1, i2, i3;
  uint32_t p0, p1;
  asm volatile(
      "srai.w           %[w], %[w], 3                  \n"
      "blez             %[w], 2f                       \n"
      "xvld             $xr0, %[ramp], 0               \n"
      "xvreplgr2vr.w    $xr1, %[dx]                    \n"
      "xvreplgr2vr.w    $xr2, %[x]                     \n"
      "xvmul.w          $xr0, $xr1, $xr0               \n"
      "xvslli.w         $xr1, $xr1, 3                  \n"
      "xvadd.w          $xr2, $xr2, $xr0               \n"
      "xvldi            $xr3, 0x7f                     \n"
      "xvsrli.w         $xr3, $xr3, 24                 \n"
      "xvaddi.wu        $xr4, $xr3, 1                  \n"

      "1:                                              \n"
      "xvsrai.w         $xr5, $xr2, 16                 \n"
      "xvsrai.w         $xr6, $xr2, 9                  \n"
      "xvand.v          $xr6, $xr6, $xr3               \n"
      "xvsub.w          $xr7, $xr4, $xr6               \n"
      "xvslli.w         $xr6, $xr6, 8                  \n"
      "xvor.v           $xr6, $xr6, $xr7               \n"
      "xvadd.w          $xr2, $xr2, $xr1               \n"
      "xvpickve2gr.w    %[i0], $xr5, 0                 \n"
      "xvpickve2gr.w    %[i1], $xr5, 1                 \n"
      "xvpickve2gr.w    %[i2], $xr5, 2                 \n"
      "xvpickve2gr.w    %[i3], $xr5, 3                 \n"
      "ldx.h            %[p0], %[src], %[i0]           \n"
      "ldx.h            %[p1], %[src], %[i1]           \n"
      "xvinsgr2vr.w     $xr0, %[p0], 0                 \n"
      "xvinsgr2vr.w     $xr0, %[p1], 1                 \n"
      "ldx.h            %[p0], %[src], %[i2]           \n"
      "ldx.h            %[p1], %[src], %[i3]           \n"
      "xvinsgr2vr.w     $xr0, %[p0], 2                 \n"
      "xvinsgr2vr.w     $xr0, %[p1], 3                 \n"
      "xvpickve2gr.w    %[i0], $xr5, 4                 \n"
      "xvpickve2gr.w    %[i1], $xr5, 5                 \n"
      "xvpickve2gr.w    %[i2], $xr5, 6                 \n"
      "xvpickve2gr.w    %[i3], $xr5, 7                 \n"
      "ldx.h            %[p0], %[src], %[i0]           \n"
      "ldx.h            %[p1], %[src], %[i1]           \n"
      "xvinsgr2vr.w     $xr0, %[p0], 4                 \n"
      "xvinsgr2vr.w     $xr0, %[p1], 5                 \n"
      "ldx.h            %[p0], %[src], %[i2]           \n"
      "ldx.h            %[p1], %[src], %[i3]           \n"
      "xvinsgr2vr.w     $xr0, %[p0], 6                 \n"
      "xvinsgr2vr.w     $xr0, %[p1], 7                 \n"
      "xvmulwev.h.bu    $xr7, $xr0, $xr6               \n"
      "xvmaddwod.h.bu   $xr7, $xr0, $xr6               \n"
      "xvsrari.h        $xr5, $xr7, 7                  \n"
      "xvpickev.b       $xr5, $xr5, $xr5               \n"
      "xvpickev.b       $xr5, $xr5, $xr5               \n"
      "xvstelm.w        $xr5, %[dst], 0, 0             \n"
      "xvstelm.w        $xr5, %[dst], 4, 4             \n"
      "addi.d           %[dst], %[dst], 8              \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [dst] "+r"(dst_ptr),       // %[dst]
        [w] "+r"(dst_width),       // %[w]
        [i0] "=&r"(i0),            // %[i0]
        [i1] "=&r"(i1),            // %[i1]
        [i2] "=&r"(i2),            // %[i2]
        [i3] "=&r"(i3),            // %[i3]
        [p0] "=&r"(p0),            // %[p0]
        [p1] "=&r"(p1)             // %[p1]
      : [src] "r"(src_ptr),        // %[src]
        [x] "r"(x),                // %[x]
        [dx] "r"(dx),              // %[dx]
        [ramp] "r"(kRamp01234567)  // %[ramp]
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5", "$xr6",
        "$xr7");
  if (rem) {
    ScaleFilterCols_C(dst_ptr, src_ptr, rem, (int)(x + np * dx), dx);
  }
}
#endif  // HAS_SCALEFILTERCOLS_LASX

#ifdef HAS_SCALEFILTERCOLS_16_LASX
void ScaleFilterCols_16_LASX(uint16_t* dst_ptr,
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
  int c_ffff = 0xffff;
  int c_8000 = 0x8000;
  if (dx > 0 && dx <= 0x20000) {
    uint32_t max_src = (uint32_t)(x_last >> 16) + 2u;
    int fast_w = dst_width >> 3;
    if (fast_w > 0 && max_src >= 8u) {
      uint64_t limit = max_src - 8u;
      uint64_t base0, base1;
      int c_mul2 = 0x02020202;
      int c_add = 0x03020100;
      asm volatile(
          "xvld             $xr0, %[ramp], 0               \n"
          "xvreplgr2vr.w    $xr1, %[dx]                    \n"
          "xvreplgr2vr.w    $xr2, %[x]                     \n"
          "xvmul.w          $xr0, $xr1, $xr0               \n"
          "xvslli.w         $xr1, $xr1, 3                  \n"
          "xvadd.w          $xr2, $xr2, $xr0               \n"
          "xvreplgr2vr.w    $xr3, %[c_ffff]                \n"
          "xvreplgr2vr.w    $xr4, %[c_8000]                \n"
          "xvreplgr2vr.w    $xr8, %[c_mul2]                \n"
          "xvreplgr2vr.w    $xr9, %[c_add]                 \n"

          "1:                                              \n"
          "xvsrli.w         $xr5, $xr2, 16                 \n"
          "xvpickve2gr.wu   %[base0], $xr5, 0              \n"
          "xvpickve2gr.wu   %[base1], $xr5, 4              \n"
          "bltu             %[limit], %[base1], 2f         \n"
          "slli.d           %[base0], %[base0], 1          \n"
          "slli.d           %[base1], %[base1], 1          \n"
          "vldx             $vr0, %[src], %[base0]         \n"
          "vldx             $vr7, %[src], %[base1]         \n"
          "xvpermi.q        $xr0, $xr7, 0x02               \n"
          "xvshuf4i.w       $xr7, $xr5, 0x00               \n"
          "xvsub.w          $xr5, $xr5, $xr7               \n"
          "xvmul.w          $xr5, $xr5, $xr8               \n"
          "xvadd.w          $xr5, $xr5, $xr9               \n"
          "xvshuf.b         $xr0, $xr0, $xr0, $xr5         \n"
          "xvand.v          $xr6, $xr2, $xr3               \n"
          "xvadd.w          $xr2, $xr2, $xr1               \n"
          "xvand.v          $xr5, $xr0, $xr3               \n"  // a
          "xvsrli.w         $xr0, $xr0, 16                 \n"  // b
          "xvsub.w          $xr0, $xr0, $xr5               \n"  // b - a
          "xvslli.w         $xr5, $xr5, 16                 \n"  // a << 16
          "xvadd.w          $xr5, $xr5, $xr4               \n"  // + 0x8000
          "xvmadd.w         $xr5, $xr0, $xr6               \n"  // + (b - a) * f
          "xvpickod.h       $xr5, $xr5, $xr5               \n"  // >> 16 & pack
          "xvstelm.d        $xr5, %[dst], 0, 0             \n"
          "xvstelm.d        $xr5, %[dst], 8, 2             \n"
          "addi.d           %[dst], %[dst], 16             \n"
          "addi.w           %[fw], %[fw], -1               \n"
          "bnez             %[fw], 1b                      \n"

          "2:                                              \n"
          : [dst] "+r"(dst_ptr), [fw] "+r"(fast_w), [base0] "=&r"(base0),
            [base1] "=&r"(base1)
          : [src] "r"(src_ptr), [x] "r"(x), [dx] "r"(dx), [c_ffff] "r"(c_ffff),
            [c_8000] "r"(c_8000), [c_mul2] "r"(c_mul2), [c_add] "r"(c_add),
            [limit] "r"(limit), [ramp] "r"(kRamp01234567)
          : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5", "$xr6",
            "$xr7", "$xr8", "$xr9");
      int done = ((dst_width >> 3) - fast_w) * 8;
      dst_width -= done;
      x = (int)((uint32_t)x + (uint32_t)done * (uint32_t)dx);
    }
  }
  ptrdiff_t np = dst_width & ~7;
  int rem = dst_width & 7;
  ptrdiff_t i0, i1, i2, i3;
  uint32_t p0, p1;
  asm volatile(
      "srai.w           %[w], %[w], 3                  \n"
      "blez             %[w], 2f                       \n"
      "xvld             $xr0, %[ramp], 0               \n"
      "xvreplgr2vr.w    $xr1, %[dx]                    \n"
      "xvreplgr2vr.w    $xr2, %[x]                     \n"
      "xvmul.w          $xr0, $xr1, $xr0               \n"
      "xvslli.w         $xr1, $xr1, 3                  \n"
      "xvadd.w          $xr2, $xr2, $xr0               \n"
      "xvreplgr2vr.w    $xr3, %[c_ffff]                \n"
      "xvreplgr2vr.w    $xr4, %[c_8000]                \n"

      "1:                                              \n"
      "xvsrli.w         $xr5, $xr2, 16                 \n"
      "xvslli.w         $xr5, $xr5, 1                  \n"
      "xvand.v          $xr6, $xr2, $xr3               \n"
      "xvadd.w          $xr2, $xr2, $xr1               \n"
      "xvpickve2gr.w    %[i0], $xr5, 0                 \n"
      "xvpickve2gr.w    %[i1], $xr5, 1                 \n"
      "xvpickve2gr.w    %[i2], $xr5, 2                 \n"
      "xvpickve2gr.w    %[i3], $xr5, 3                 \n"
      "ldx.w            %[p0], %[src], %[i0]           \n"
      "ldx.w            %[p1], %[src], %[i1]           \n"
      "xvinsgr2vr.w     $xr0, %[p0], 0                 \n"
      "xvinsgr2vr.w     $xr0, %[p1], 1                 \n"
      "ldx.w            %[p0], %[src], %[i2]           \n"
      "ldx.w            %[p1], %[src], %[i3]           \n"
      "xvinsgr2vr.w     $xr0, %[p0], 2                 \n"
      "xvinsgr2vr.w     $xr0, %[p1], 3                 \n"
      "xvpickve2gr.w    %[i0], $xr5, 4                 \n"
      "xvpickve2gr.w    %[i1], $xr5, 5                 \n"
      "xvpickve2gr.w    %[i2], $xr5, 6                 \n"
      "xvpickve2gr.w    %[i3], $xr5, 7                 \n"
      "ldx.w            %[p0], %[src], %[i0]           \n"
      "ldx.w            %[p1], %[src], %[i1]           \n"
      "xvinsgr2vr.w     $xr0, %[p0], 4                 \n"
      "xvinsgr2vr.w     $xr0, %[p1], 5                 \n"
      "ldx.w            %[p0], %[src], %[i2]           \n"
      "ldx.w            %[p1], %[src], %[i3]           \n"
      "xvinsgr2vr.w     $xr0, %[p0], 6                 \n"
      "xvinsgr2vr.w     $xr0, %[p1], 7                 \n"
      "xvand.v          $xr5, $xr0, $xr3               \n"  // a
      "xvsrli.w         $xr0, $xr0, 16                 \n"  // b
      "xvsub.w          $xr0, $xr0, $xr5               \n"  // b - a
      "xvslli.w         $xr5, $xr5, 16                 \n"  // a << 16
      "xvadd.w          $xr5, $xr5, $xr4               \n"  // + 0x8000
      "xvmadd.w         $xr5, $xr0, $xr6               \n"  // + (b - a) * f
      "xvpickod.h       $xr5, $xr5, $xr5               \n"  // >> 16 & pack
      "xvstelm.d        $xr5, %[dst], 0, 0             \n"
      "xvstelm.d        $xr5, %[dst], 8, 2             \n"
      "addi.d           %[dst], %[dst], 16             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [dst] "+r"(dst_ptr), [w] "+r"(dst_width), [i0] "=&r"(i0),
        [i1] "=&r"(i1), [i2] "=&r"(i2), [i3] "=&r"(i3), [p0] "=&r"(p0),
        [p1] "=&r"(p1)
      : [src] "r"(src_ptr), [x] "r"(x), [dx] "r"(dx), [c_ffff] "r"(c_ffff),
        [c_8000] "r"(c_8000), [ramp] "r"(kRamp01234567)
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5", "$xr6");
  if (rem) {
    ScaleFilterCols_16_C(dst_ptr, src_ptr, rem,
                         (int)((uint32_t)x + (uint32_t)np * (uint32_t)dx), dx);
  }
}
#endif  // HAS_SCALEFILTERCOLS_16_LASX

#ifdef HAS_SCALEARGBCOLS_LASX
void ScaleARGBCols_LASX(uint8_t* dst_argb,
                        const uint8_t* src_argb,
                        int dst_width,
                        int x,
                        int dx) {
  ptrdiff_t i0, i1, i2, i3;
  uint32_t p0, p1;
  asm volatile(
      "srai.w           %[w], %[w], 3                  \n"
      "blez             %[w], 2f                       \n"
      "xvld             $xr0, %[ramp], 0               \n"
      "xvreplgr2vr.w    $xr1, %[dx]                    \n"
      "xvreplgr2vr.w    $xr2, %[x]                     \n"
      "xvmul.w          $xr0, $xr1, $xr0               \n"
      "xvslli.w         $xr1, $xr1, 3                  \n"
      "xvadd.w          $xr2, $xr2, $xr0               \n"

      "1:                                              \n"
      "xvsrai.w         $xr3, $xr2, 16                 \n"
      "xvslli.w         $xr3, $xr3, 2                  \n"
      "xvadd.w          $xr2, $xr2, $xr1               \n"
      "xvpickve2gr.w    %[i0], $xr3, 0                 \n"
      "xvpickve2gr.w    %[i1], $xr3, 1                 \n"
      "xvpickve2gr.w    %[i2], $xr3, 2                 \n"
      "xvpickve2gr.w    %[i3], $xr3, 3                 \n"
      "ldx.w            %[p0], %[src], %[i0]           \n"
      "ldx.w            %[p1], %[src], %[i1]           \n"
      "xvinsgr2vr.w     $xr0, %[p0], 0                 \n"
      "xvinsgr2vr.w     $xr0, %[p1], 1                 \n"
      "ldx.w            %[p0], %[src], %[i2]           \n"
      "ldx.w            %[p1], %[src], %[i3]           \n"
      "xvinsgr2vr.w     $xr0, %[p0], 2                 \n"
      "xvinsgr2vr.w     $xr0, %[p1], 3                 \n"
      "xvpickve2gr.w    %[i0], $xr3, 4                 \n"
      "xvpickve2gr.w    %[i1], $xr3, 5                 \n"
      "xvpickve2gr.w    %[i2], $xr3, 6                 \n"
      "xvpickve2gr.w    %[i3], $xr3, 7                 \n"
      "ldx.w            %[p0], %[src], %[i0]           \n"
      "ldx.w            %[p1], %[src], %[i1]           \n"
      "xvinsgr2vr.w     $xr0, %[p0], 4                 \n"
      "xvinsgr2vr.w     $xr0, %[p1], 5                 \n"
      "ldx.w            %[p0], %[src], %[i2]           \n"
      "ldx.w            %[p1], %[src], %[i3]           \n"
      "xvinsgr2vr.w     $xr0, %[p0], 6                 \n"
      "xvinsgr2vr.w     $xr0, %[p1], 7                 \n"
      "xvst             $xr0, %[dst], 0                \n"
      "addi.d           %[dst], %[dst], 32             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [dst] "+r"(dst_argb),      // %[dst]
        [w] "+r"(dst_width),       // %[w]
        [i0] "=&r"(i0),            // %[i0]
        [i1] "=&r"(i1),            // %[i1]
        [i2] "=&r"(i2),            // %[i2]
        [i3] "=&r"(i3),            // %[i3]
        [p0] "=&r"(p0),            // %[p0]
        [p1] "=&r"(p1)             // %[p1]
      : [src] "r"(src_argb),       // %[src]
        [x] "r"(x),                // %[x]
        [dx] "r"(dx),              // %[dx]
        [ramp] "r"(kRamp01234567)  // %[ramp]
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3");
}
#endif  // HAS_SCALEARGBCOLS_LASX

#ifdef HAS_SCALEARGBFILTERCOLS_LASX
void ScaleARGBFilterCols_LASX(uint8_t* dst_argb,
                              const uint8_t* src_argb,
                              int dst_width,
                              int x,
                              int dx) {
  ptrdiff_t np = dst_width & ~7;
  int rem = dst_width & 7;
  ptrdiff_t i0, i1, i2, i3;
  uint64_t p0, p1;
  asm volatile(
      "srai.w           %[w], %[w], 3                  \n"
      "blez             %[w], 2f                       \n"
      "xvld             $xr0, %[ramp], 0               \n"
      "xvreplgr2vr.w    $xr1, %[dx]                    \n"
      "xvreplgr2vr.w    $xr2, %[x]                     \n"
      "xvmul.w          $xr0, $xr1, $xr0               \n"
      "xvslli.w         $xr1, $xr1, 3                  \n"
      "xvadd.w          $xr2, $xr2, $xr0               \n"
      "xvldi            $xr3, 0x7f                     \n"

      "1:                                              \n"
      "xvsrai.w         $xr0, $xr2, 16                 \n"
      "xvslli.w         $xr0, $xr0, 2                  \n"
      "xvsrai.w         $xr5, $xr2, 9                  \n"
      "xvadd.w          $xr2, $xr2, $xr1               \n"
      "xvand.v          $xr5, $xr5, $xr3               \n"
      "xvshuf4i.b       $xr5, $xr5, 0x00               \n"
      "xvxor.v          $xr6, $xr5, $xr3               \n"
      "xvilvl.b         $xr7, $xr5, $xr6               \n"
      "xvilvh.b         $xr8, $xr5, $xr6               \n"
      "xvpickve2gr.w    %[i0], $xr0, 0                 \n"
      "xvpickve2gr.w    %[i1], $xr0, 1                 \n"
      "xvpickve2gr.w    %[i2], $xr0, 2                 \n"
      "xvpickve2gr.w    %[i3], $xr0, 3                 \n"
      "ldx.d            %[p0], %[src], %[i0]           \n"
      "ldx.d            %[p1], %[src], %[i1]           \n"
      "xvinsgr2vr.d     $xr4, %[p0], 0                 \n"
      "xvinsgr2vr.d     $xr4, %[p1], 1                 \n"
      "ldx.d            %[p0], %[src], %[i2]           \n"
      "ldx.d            %[p1], %[src], %[i3]           \n"
      "xvinsgr2vr.d     $xr5, %[p0], 0                 \n"
      "xvinsgr2vr.d     $xr5, %[p1], 1                 \n"
      "xvpickve2gr.w    %[i0], $xr0, 4                 \n"
      "xvpickve2gr.w    %[i1], $xr0, 5                 \n"
      "xvpickve2gr.w    %[i2], $xr0, 6                 \n"
      "xvpickve2gr.w    %[i3], $xr0, 7                 \n"
      "ldx.d            %[p0], %[src], %[i0]           \n"
      "ldx.d            %[p1], %[src], %[i1]           \n"
      "xvinsgr2vr.d     $xr4, %[p0], 2                 \n"
      "xvinsgr2vr.d     $xr4, %[p1], 3                 \n"
      "ldx.d            %[p0], %[src], %[i2]           \n"
      "ldx.d            %[p1], %[src], %[i3]           \n"
      "xvinsgr2vr.d     $xr5, %[p0], 2                 \n"
      "xvinsgr2vr.d     $xr5, %[p1], 3                 \n"
      "xvpickev.w       $xr6, $xr5, $xr4               \n"
      "xvpickod.w       $xr4, $xr5, $xr4               \n"
      "xvilvl.b         $xr5, $xr4, $xr6               \n"
      "xvilvh.b         $xr4, $xr4, $xr6               \n"
      "xvmulwev.h.bu    $xr6, $xr5, $xr7               \n"
      "xvmaddwod.h.bu   $xr6, $xr5, $xr7               \n"
      "xvmulwev.h.bu    $xr7, $xr4, $xr8               \n"
      "xvmaddwod.h.bu   $xr7, $xr4, $xr8               \n"
      "xvsrani.b.h      $xr7, $xr6, 7                  \n"
      "xvst             $xr7, %[dst], 0                \n"
      "addi.d           %[dst], %[dst], 32             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [dst] "+r"(dst_argb),      // %[dst]
        [w] "+r"(dst_width),       // %[w]
        [i0] "=&r"(i0),            // %[i0]
        [i1] "=&r"(i1),            // %[i1]
        [i2] "=&r"(i2),            // %[i2]
        [i3] "=&r"(i3),            // %[i3]
        [p0] "=&r"(p0),            // %[p0]
        [p1] "=&r"(p1)             // %[p1]
      : [src] "r"(src_argb),       // %[src]
        [x] "r"(x),                // %[x]
        [dx] "r"(dx),              // %[dx]
        [ramp] "r"(kRamp01234567)  // %[ramp]
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5", "$xr6",
        "$xr7", "$xr8");
  if (rem) {
    ScaleARGBFilterCols_C(dst_argb, src_argb, rem, (int)(x + np * dx), dx);
  }
}
#endif  // HAS_SCALEARGBFILTERCOLS_LASX

#ifdef HAS_SCALEUVFILTERCOLS_LASX
void ScaleUVFilterCols_LASX(uint8_t* dst_uv,
                            const uint8_t* src_uv,
                            int dst_width,
                            int x,
                            int dx) {
  ptrdiff_t np = dst_width & ~7;
  int rem = dst_width & 7;
  ptrdiff_t i0, i1, i2, i3;
  uint32_t p0, p1;
  asm volatile(
      "srai.w           %[w], %[w], 3                  \n"
      "blez             %[w], 2f                       \n"
      "xvld             $xr0, %[ramp], 0               \n"
      "xvreplgr2vr.w    $xr1, %[dx]                    \n"
      "xvreplgr2vr.w    $xr2, %[x]                     \n"
      "xvmul.w          $xr0, $xr1, $xr0               \n"
      "xvslli.w         $xr1, $xr1, 3                  \n"
      "xvadd.w          $xr2, $xr2, $xr0               \n"
      "xvldi            $xr3, 0x7f                     \n"
      "xvsrli.w         $xr3, $xr3, 24                 \n"
      "xvaddi.wu        $xr4, $xr3, 1                  \n"

      "1:                                              \n"
      "xvsrai.w         $xr5, $xr2, 16                 \n"
      "xvslli.w         $xr5, $xr5, 1                  \n"
      "xvsrai.w         $xr6, $xr2, 9                  \n"
      "xvand.v          $xr6, $xr6, $xr3               \n"
      "xvsub.w          $xr7, $xr4, $xr6               \n"
      "xvslli.w         $xr6, $xr6, 8                  \n"
      "xvor.v           $xr6, $xr6, $xr7               \n"
      "xvshuf4i.b       $xr6, $xr6, 0x44               \n"
      "xvadd.w          $xr2, $xr2, $xr1               \n"
      "xvpickve2gr.w    %[i0], $xr5, 0                 \n"
      "xvpickve2gr.w    %[i1], $xr5, 1                 \n"
      "xvpickve2gr.w    %[i2], $xr5, 2                 \n"
      "xvpickve2gr.w    %[i3], $xr5, 3                 \n"
      "ldx.w            %[p0], %[src], %[i0]           \n"
      "ldx.w            %[p1], %[src], %[i1]           \n"
      "xvinsgr2vr.w     $xr0, %[p0], 0                 \n"
      "xvinsgr2vr.w     $xr0, %[p1], 1                 \n"
      "ldx.w            %[p0], %[src], %[i2]           \n"
      "ldx.w            %[p1], %[src], %[i3]           \n"
      "xvinsgr2vr.w     $xr0, %[p0], 2                 \n"
      "xvinsgr2vr.w     $xr0, %[p1], 3                 \n"
      "xvpickve2gr.w    %[i0], $xr5, 4                 \n"
      "xvpickve2gr.w    %[i1], $xr5, 5                 \n"
      "xvpickve2gr.w    %[i2], $xr5, 6                 \n"
      "xvpickve2gr.w    %[i3], $xr5, 7                 \n"
      "ldx.w            %[p0], %[src], %[i0]           \n"
      "ldx.w            %[p1], %[src], %[i1]           \n"
      "xvinsgr2vr.w     $xr0, %[p0], 4                 \n"
      "xvinsgr2vr.w     $xr0, %[p1], 5                 \n"
      "ldx.w            %[p0], %[src], %[i2]           \n"
      "ldx.w            %[p1], %[src], %[i3]           \n"
      "xvinsgr2vr.w     $xr0, %[p0], 6                 \n"
      "xvinsgr2vr.w     $xr0, %[p1], 7                 \n"
      "xvshuf4i.b       $xr0, $xr0, 0xd8               \n"
      "xvmulwev.h.bu    $xr7, $xr0, $xr6               \n"
      "xvmaddwod.h.bu   $xr7, $xr0, $xr6               \n"
      "xvsrari.h        $xr5, $xr7, 7                  \n"
      "xvpickev.b       $xr5, $xr5, $xr5               \n"
      "xvstelm.d        $xr5, %[dst], 0, 0             \n"
      "xvstelm.d        $xr5, %[dst], 8, 2             \n"
      "addi.d           %[dst], %[dst], 16             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [dst] "+r"(dst_uv),        // %[dst]
        [w] "+r"(dst_width),       // %[w]
        [i0] "=&r"(i0),            // %[i0]
        [i1] "=&r"(i1),            // %[i1]
        [i2] "=&r"(i2),            // %[i2]
        [i3] "=&r"(i3),            // %[i3]
        [p0] "=&r"(p0),            // %[p0]
        [p1] "=&r"(p1)             // %[p1]
      : [src] "r"(src_uv),         // %[src]
        [x] "r"(x),                // %[x]
        [dx] "r"(dx),              // %[dx]
        [ramp] "r"(kRamp01234567)  // %[ramp]
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5", "$xr6",
        "$xr7");
  if (rem) {
    ScaleUVFilterCols_C(dst_uv, src_uv, rem, (int)(x + np * dx), dx);
  }
}
#endif  // HAS_SCALEUVFILTERCOLS_LASX

#ifdef HAS_SCALEROWDOWN34_LASX
void ScaleRowDown34_LASX(const uint8_t* src_ptr,
                         ptrdiff_t src_stride,
                         uint8_t* dst,
                         int dst_width) {
  int count = dst_width / 24;
  (void)src_stride;
  asm volatile(
      "blez             %[cnt], 2f                     \n"
      "vld              $vr1, %[shuf], 0               \n"
      "xvpermi.d        $xr1, $xr1, 0x44               \n"

      "1:                                              \n"
      "xvld             $xr0, %[src], 0                \n"
      "xvshuf.b         $xr0, $xr0, $xr0, $xr1         \n"
      "xvstelm.d        $xr0, %[dst], 0, 0             \n"
      "xvstelm.w        $xr0, %[dst], 8, 2             \n"
      "addi.d           %[dst], %[dst], 12             \n"
      "xvstelm.d        $xr0, %[dst], 0, 2             \n"
      "xvstelm.w        $xr0, %[dst], 8, 6             \n"
      "addi.d           %[src], %[src], 32             \n"
      "addi.d           %[dst], %[dst], 12             \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),      // %[src]
        [dst] "+r"(dst),          // %[dst]
        [cnt] "+r"(count)         // %[cnt]
      : [shuf] "r"(kScale34Shuf)  // %[shuf]
      : "memory", "$xr0", "$xr1");
}

void ScaleRowDown34_0_Box_LASX(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* d,
                               int dst_width) {
  const uint8_t* src_nex = src_ptr + src_stride;
  int count = dst_width / 24;
  asm volatile(
      "blez             %[cnt], 2f                     \n"
      "vld              $vr0, %[lo], 0                 \n"
      "vld              $vr1, %[hi], 0                 \n"
      "vld              $vr2, %[wt], 0                 \n"
      "vld              $vr3, %[pack], 0               \n"
      "xvpermi.d        $xr0, $xr0, 0x44               \n"
      "xvpermi.d        $xr1, $xr1, 0x44               \n"
      "xvpermi.d        $xr2, $xr2, 0x44               \n"
      "xvpermi.d        $xr3, $xr3, 0x44               \n"

      "1:                                              \n"
      "xvld             $xr4, %[src], 0                \n"
      "xvld             $xr5, %[nex], 0                \n"
      "xvshuf.b         $xr6, $xr4, $xr4, $xr0         \n"
      "xvshuf.b         $xr7, $xr4, $xr4, $xr1         \n"
      "xvshuf.b         $xr8, $xr5, $xr5, $xr0         \n"
      "xvshuf.b         $xr9, $xr5, $xr5, $xr1         \n"
      "xvmulwev.h.bu    $xr4, $xr6, $xr2               \n"
      "xvmaddwod.h.bu   $xr4, $xr6, $xr2               \n"
      "xvmulwev.h.bu    $xr5, $xr7, $xr2               \n"
      "xvmaddwod.h.bu   $xr5, $xr7, $xr2               \n"
      "xvmulwev.h.bu    $xr6, $xr8, $xr2               \n"
      "xvmaddwod.h.bu   $xr6, $xr8, $xr2               \n"
      "xvmulwev.h.bu    $xr7, $xr9, $xr2               \n"
      "xvmaddwod.h.bu   $xr7, $xr9, $xr2               \n"
      "xvsrari.h        $xr4, $xr4, 2                  \n"
      "xvsrari.h        $xr5, $xr5, 2                  \n"
      "xvsrari.h        $xr6, $xr6, 2                  \n"
      "xvsrari.h        $xr7, $xr7, 2                  \n"
      "xvslli.h         $xr8, $xr4, 1                  \n"
      "xvslli.h         $xr9, $xr5, 1                  \n"
      "xvadd.h          $xr4, $xr4, $xr8               \n"
      "xvadd.h          $xr5, $xr5, $xr9               \n"
      "xvadd.h          $xr4, $xr4, $xr6               \n"
      "xvadd.h          $xr5, $xr5, $xr7               \n"
      "xvsrarni.b.h     $xr5, $xr4, 2                  \n"
      "xvshuf.b         $xr5, $xr5, $xr5, $xr3         \n"
      "xvstelm.d        $xr5, %[dst], 0, 0             \n"
      "xvstelm.w        $xr5, %[dst], 8, 2             \n"
      "addi.d           %[dst], %[dst], 12             \n"
      "xvstelm.d        $xr5, %[dst], 0, 2             \n"
      "xvstelm.w        $xr5, %[dst], 8, 6             \n"
      "addi.d           %[src], %[src], 32             \n"
      "addi.d           %[nex], %[nex], 32             \n"
      "addi.d           %[dst], %[dst], 12             \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),        // %[src]
        [nex] "+r"(src_nex),        // %[nex]
        [dst] "+r"(d),              // %[dst]
        [cnt] "+r"(count)           // %[cnt]
      : [lo] "r"(kScale34BoxLo),    // %[lo]
        [hi] "r"(kScale34BoxHi),    // %[hi]
        [wt] "r"(kScale34BoxWt),    // %[wt]
        [pack] "r"(kScale34Pack12)  // %[pack]
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5", "$xr6",
        "$xr7", "$xr8", "$xr9");
}

void ScaleRowDown34_1_Box_LASX(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* d,
                               int dst_width) {
  const uint8_t* src_nex = src_ptr + src_stride;
  int count = dst_width / 24;
  asm volatile(
      "blez             %[cnt], 2f                     \n"
      "vld              $vr0, %[lo], 0                 \n"
      "vld              $vr1, %[hi], 0                 \n"
      "vld              $vr2, %[wt], 0                 \n"
      "vld              $vr3, %[pack], 0               \n"
      "xvpermi.d        $xr0, $xr0, 0x44               \n"
      "xvpermi.d        $xr1, $xr1, 0x44               \n"
      "xvpermi.d        $xr2, $xr2, 0x44               \n"
      "xvpermi.d        $xr3, $xr3, 0x44               \n"

      "1:                                              \n"
      "xvld             $xr4, %[src], 0                \n"
      "xvld             $xr5, %[nex], 0                \n"
      "xvshuf.b         $xr6, $xr4, $xr4, $xr0         \n"
      "xvshuf.b         $xr7, $xr4, $xr4, $xr1         \n"
      "xvshuf.b         $xr8, $xr5, $xr5, $xr0         \n"
      "xvshuf.b         $xr9, $xr5, $xr5, $xr1         \n"
      "xvmulwev.h.bu    $xr4, $xr6, $xr2               \n"
      "xvmaddwod.h.bu   $xr4, $xr6, $xr2               \n"
      "xvmulwev.h.bu    $xr5, $xr7, $xr2               \n"
      "xvmaddwod.h.bu   $xr5, $xr7, $xr2               \n"
      "xvmulwev.h.bu    $xr6, $xr8, $xr2               \n"
      "xvmaddwod.h.bu   $xr6, $xr8, $xr2               \n"
      "xvmulwev.h.bu    $xr7, $xr9, $xr2               \n"
      "xvmaddwod.h.bu   $xr7, $xr9, $xr2               \n"
      "xvsrari.h        $xr4, $xr4, 2                  \n"
      "xvsrari.h        $xr5, $xr5, 2                  \n"
      "xvsrari.h        $xr6, $xr6, 2                  \n"
      "xvsrari.h        $xr7, $xr7, 2                  \n"
      "xvadd.h          $xr4, $xr4, $xr6               \n"
      "xvadd.h          $xr5, $xr5, $xr7               \n"
      "xvsrarni.b.h     $xr5, $xr4, 1                  \n"
      "xvshuf.b         $xr5, $xr5, $xr5, $xr3         \n"
      "xvstelm.d        $xr5, %[dst], 0, 0             \n"
      "xvstelm.w        $xr5, %[dst], 8, 2             \n"
      "addi.d           %[dst], %[dst], 12             \n"
      "xvstelm.d        $xr5, %[dst], 0, 2             \n"
      "xvstelm.w        $xr5, %[dst], 8, 6             \n"
      "addi.d           %[src], %[src], 32             \n"
      "addi.d           %[nex], %[nex], 32             \n"
      "addi.d           %[dst], %[dst], 12             \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),        // %[src]
        [nex] "+r"(src_nex),        // %[nex]
        [dst] "+r"(d),              // %[dst]
        [cnt] "+r"(count)           // %[cnt]
      : [lo] "r"(kScale34BoxLo),    // %[lo]
        [hi] "r"(kScale34BoxHi),    // %[hi]
        [wt] "r"(kScale34BoxWt),    // %[wt]
        [pack] "r"(kScale34Pack12)  // %[pack]
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5", "$xr6",
        "$xr7", "$xr8", "$xr9");
}
#endif  // HAS_SCALEROWDOWN34_LASX

#ifdef HAS_SCALEROWDOWN4_16_LASX
void ScaleRowDown4_16_LASX(const uint16_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint16_t* dst,
                           int dst_width) {
  (void)src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 3                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "xvld             $xr0, %[src], 0                \n"
      "xvld             $xr1, %[src], 32               \n"
      "xvpickev.h       $xr0, $xr1, $xr0               \n"
      "xvpermi.d        $xr0, $xr0, 0xd8               \n"
      "xvpickod.h       $xr0, $xr0, $xr0               \n"
      "xvpermi.d        $xr0, $xr0, 0xd8               \n"
      "vst              $vr0, %[dst], 0                \n"
      "addi.d           %[src], %[src], 64             \n"
      "addi.d           %[dst], %[dst], 16             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),  // %[src]
        [dst] "+r"(dst),      // %[dst]
        [w] "+r"(dst_width)   // %[w]
      :
      : "memory", "$xr0", "$xr1");
}

void ScaleRowDown4Box_16_LASX(const uint16_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint16_t* dst,
                              int dst_width) {
  const uint16_t* ptr1 = src_ptr + src_stride;
  const uint16_t* ptr2 = ptr1 + src_stride;
  const uint16_t* ptr3 = ptr2 + src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 3                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "xvld             $xr0, %[p0], 0                 \n"
      "xvld             $xr1, %[p0], 32                \n"
      "xvld             $xr2, %[p1], 0                 \n"
      "xvld             $xr3, %[p1], 32                \n"
      "xvld             $xr4, %[p2], 0                 \n"
      "xvld             $xr5, %[p2], 32                \n"
      "xvld             $xr6, %[p3], 0                 \n"
      "xvld             $xr7, %[p3], 32                \n"
      "xvhaddw.wu.hu    $xr0, $xr0, $xr0               \n"
      "xvhaddw.wu.hu    $xr1, $xr1, $xr1               \n"
      "xvhaddw.wu.hu    $xr2, $xr2, $xr2               \n"
      "xvhaddw.wu.hu    $xr3, $xr3, $xr3               \n"
      "xvhaddw.wu.hu    $xr4, $xr4, $xr4               \n"
      "xvhaddw.wu.hu    $xr5, $xr5, $xr5               \n"
      "xvhaddw.wu.hu    $xr6, $xr6, $xr6               \n"
      "xvhaddw.wu.hu    $xr7, $xr7, $xr7               \n"
      "xvadd.w          $xr0, $xr0, $xr2               \n"
      "xvadd.w          $xr1, $xr1, $xr3               \n"
      "xvadd.w          $xr4, $xr4, $xr6               \n"
      "xvadd.w          $xr5, $xr5, $xr7               \n"
      "xvadd.w          $xr0, $xr0, $xr4               \n"
      "xvadd.w          $xr1, $xr1, $xr5               \n"
      "xvpickev.w       $xr2, $xr1, $xr0               \n"
      "xvpickod.w       $xr3, $xr1, $xr0               \n"
      "xvadd.w          $xr0, $xr2, $xr3               \n"
      "xvpermi.d        $xr0, $xr0, 0xd8               \n"
      "xvsrlrni.h.w     $xr0, $xr0, 4                  \n"
      "xvpermi.d        $xr0, $xr0, 0xd8               \n"
      "vst              $vr0, %[dst], 0                \n"
      "addi.d           %[p0], %[p0], 64               \n"
      "addi.d           %[p1], %[p1], 64               \n"
      "addi.d           %[p2], %[p2], 64               \n"
      "addi.d           %[p3], %[p3], 64               \n"
      "addi.d           %[dst], %[dst], 16             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [p0] "+r"(src_ptr),  // %[p0]
        [p1] "+r"(ptr1),     // %[p1]
        [p2] "+r"(ptr2),     // %[p2]
        [p3] "+r"(ptr3),     // %[p3]
        [dst] "+r"(dst),     // %[dst]
        [w] "+r"(dst_width)  // %[w]
      :
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5", "$xr6",
        "$xr7");
}
#endif  // HAS_SCALEROWDOWN4_16_LASX

#ifdef HAS_SCALEROWDOWN34_16_LASX
void ScaleRowDown34_16_LASX(const uint16_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint16_t* dst,
                            int dst_width) {
  int count = dst_width / 12;
  (void)src_stride;
  asm volatile(
      "blez             %[cnt], 2f                     \n"
      "vld              $vr1, %[shuf], 0               \n"
      "xvpermi.d        $xr1, $xr1, 0x44               \n"

      "1:                                              \n"
      "xvld             $xr0, %[src], 0                \n"
      "xvshuf.b         $xr0, $xr0, $xr0, $xr1         \n"
      "xvstelm.d        $xr0, %[dst], 0, 0             \n"
      "xvstelm.w        $xr0, %[dst], 8, 2             \n"
      "addi.d           %[dst], %[dst], 12             \n"
      "xvstelm.d        $xr0, %[dst], 0, 2             \n"
      "xvstelm.w        $xr0, %[dst], 8, 6             \n"
      "addi.d           %[src], %[src], 32             \n"
      "addi.d           %[dst], %[dst], 12             \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),          // %[src]
        [dst] "+r"(dst),              // %[dst]
        [cnt] "+r"(count)             // %[cnt]
      : [shuf] "r"(kScale34_16ShufA)  // %[shuf]
      : "memory", "$xr0", "$xr1");
}

void ScaleRowDown34_0_Box_16_LASX(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* d,
                                  int dst_width) {
  const uint16_t* src_nex = src_ptr + src_stride;
  int count = dst_width / 12;
  asm volatile(
      "blez             %[cnt], 2f                     \n"
      "vld              $vr0, %[sa], 0                 \n"
      "vld              $vr1, %[sb], 0                 \n"
      "vld              $vr2, %[sc], 0                 \n"
      "xvpermi.d        $xr0, $xr0, 0x44               \n"
      "xvpermi.d        $xr1, $xr1, 0x44               \n"
      "xvpermi.d        $xr2, $xr2, 0x44               \n"

      "1:                                              \n"
      "xvld             $xr3, %[src], 0                \n"
      "xvld             $xr4, %[nex], 0                \n"
      "xvshuf.b         $xr5, $xr3, $xr3, $xr0         \n"
      "xvshuf.b         $xr6, $xr3, $xr3, $xr1         \n"
      "xvshuf.b         $xr7, $xr3, $xr3, $xr2         \n"
      "xvavg.hu         $xr6, $xr7, $xr6               \n"
      "xvavgr.hu        $xr5, $xr5, $xr6               \n"
      "xvshuf.b         $xr6, $xr4, $xr4, $xr0         \n"
      "xvshuf.b         $xr7, $xr4, $xr4, $xr1         \n"
      "xvshuf.b         $xr8, $xr4, $xr4, $xr2         \n"
      "xvavg.hu         $xr7, $xr8, $xr7               \n"
      "xvavgr.hu        $xr6, $xr6, $xr7               \n"
      "xvavg.hu         $xr7, $xr5, $xr6               \n"
      "xvavgr.hu        $xr5, $xr5, $xr7               \n"
      "xvstelm.d        $xr5, %[dst], 0, 0             \n"
      "xvstelm.w        $xr5, %[dst], 8, 2             \n"
      "addi.d           %[dst], %[dst], 12             \n"
      "xvstelm.d        $xr5, %[dst], 0, 2             \n"
      "xvstelm.w        $xr5, %[dst], 8, 6             \n"
      "addi.d           %[src], %[src], 32             \n"
      "addi.d           %[nex], %[nex], 32             \n"
      "addi.d           %[dst], %[dst], 12             \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),         // %[src]
        [nex] "+r"(src_nex),         // %[nex]
        [dst] "+r"(d),               // %[dst]
        [cnt] "+r"(count)            // %[cnt]
      : [sa] "r"(kScale34_16ShufA),  // %[sa]
        [sb] "r"(kScale34_16ShufB),  // %[sb]
        [sc] "r"(kScale34_16ShufC)   // %[sc]
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5", "$xr6",
        "$xr7", "$xr8");
}

void ScaleRowDown34_1_Box_16_LASX(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* d,
                                  int dst_width) {
  const uint16_t* src_nex = src_ptr + src_stride;
  int count = dst_width / 12;
  asm volatile(
      "blez             %[cnt], 2f                     \n"
      "vld              $vr0, %[sa], 0                 \n"
      "vld              $vr1, %[sb], 0                 \n"
      "vld              $vr2, %[sc], 0                 \n"
      "xvpermi.d        $xr0, $xr0, 0x44               \n"
      "xvpermi.d        $xr1, $xr1, 0x44               \n"
      "xvpermi.d        $xr2, $xr2, 0x44               \n"

      "1:                                              \n"
      "xvld             $xr3, %[src], 0                \n"
      "xvld             $xr4, %[nex], 0                \n"
      "xvshuf.b         $xr5, $xr3, $xr3, $xr0         \n"
      "xvshuf.b         $xr6, $xr3, $xr3, $xr1         \n"
      "xvshuf.b         $xr7, $xr3, $xr3, $xr2         \n"
      "xvavg.hu         $xr6, $xr7, $xr6               \n"
      "xvavgr.hu        $xr5, $xr5, $xr6               \n"
      "xvshuf.b         $xr6, $xr4, $xr4, $xr0         \n"
      "xvshuf.b         $xr7, $xr4, $xr4, $xr1         \n"
      "xvshuf.b         $xr8, $xr4, $xr4, $xr2         \n"
      "xvavg.hu         $xr7, $xr8, $xr7               \n"
      "xvavgr.hu        $xr6, $xr6, $xr7               \n"
      "xvavgr.hu        $xr5, $xr5, $xr6               \n"
      "xvstelm.d        $xr5, %[dst], 0, 0             \n"
      "xvstelm.w        $xr5, %[dst], 8, 2             \n"
      "addi.d           %[dst], %[dst], 12             \n"
      "xvstelm.d        $xr5, %[dst], 0, 2             \n"
      "xvstelm.w        $xr5, %[dst], 8, 6             \n"
      "addi.d           %[src], %[src], 32             \n"
      "addi.d           %[nex], %[nex], 32             \n"
      "addi.d           %[dst], %[dst], 12             \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),         // %[src]
        [nex] "+r"(src_nex),         // %[nex]
        [dst] "+r"(d),               // %[dst]
        [cnt] "+r"(count)            // %[cnt]
      : [sa] "r"(kScale34_16ShufA),  // %[sa]
        [sb] "r"(kScale34_16ShufB),  // %[sb]
        [sc] "r"(kScale34_16ShufC)   // %[sc]
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5", "$xr6",
        "$xr7", "$xr8");
}
#endif  // HAS_SCALEROWDOWN34_16_LASX

#ifdef HAS_SCALEROWDOWN38_16_LASX
void ScaleRowDown38_16_LASX(const uint16_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint16_t* dst,
                            int dst_width) {
  int count = dst_width / 12;
  (void)src_stride;
  asm volatile(
      "blez             %[cnt], 2f                     \n"
      "vld              $vr2, %[shuf], 0               \n"
      "xvpermi.d        $xr2, $xr2, 0x44               \n"

      "1:                                              \n"
      "xvld             $xr0, %[src], 0                \n"
      "xvld             $xr1, %[src], 32               \n"
      "xvori.b          $xr3, $xr0, 0                  \n"
      "xvpermi.q        $xr3, $xr1, 0x02               \n"
      "xvpermi.q        $xr0, $xr1, 0x13               \n"
      "xvshuf.b         $xr0, $xr0, $xr3, $xr2         \n"
      "xvstelm.d        $xr0, %[dst], 0, 0             \n"
      "xvstelm.w        $xr0, %[dst], 8, 2             \n"
      "addi.d           %[dst], %[dst], 12             \n"
      "xvstelm.d        $xr0, %[dst], 0, 2             \n"
      "xvstelm.w        $xr0, %[dst], 8, 6             \n"
      "addi.d           %[src], %[src], 64             \n"
      "addi.d           %[dst], %[dst], 12             \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),         // %[src]
        [dst] "+r"(dst),             // %[dst]
        [cnt] "+r"(count)            // %[cnt]
      : [shuf] "r"(kScale38_16Shuf)  // %[shuf]
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3");
}

void ScaleRowDown38_2_Box_16_LASX(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width) {
  const uint16_t* src_nex = src_ptr + src_stride;
  int count = dst_width / 6;
  asm volatile(
      "blez             %[cnt], 2f                     \n"
      "vld              $vr6, %[mul], 0                \n"
      "xvpermi.d        $xr6, $xr6, 0x44               \n"

      "1:                                              \n"
      "xvld             $xr0, %[src], 0                \n"
      "xvld             $xr1, %[nex], 0                \n"
      "xvaddwev.w.hu    $xr2, $xr0, $xr1               \n"
      "xvaddwod.w.hu    $xr3, $xr0, $xr1               \n"
      "xvadd.w          $xr4, $xr2, $xr3               \n"
      "xvshuf4i.w       $xr4, $xr4, 0x38               \n"
      "xvilvl.w         $xr5, $xr3, $xr2               \n"
      "xvbsrl.v         $xr5, $xr5, 8                  \n"
      "xvadd.w          $xr4, $xr4, $xr5               \n"
      "xvmul.w          $xr4, $xr4, $xr6               \n"
      "xvsrlni.h.w      $xr4, $xr4, 16                 \n"
      "xvstelm.w        $xr4, %[dst], 0, 0             \n"
      "xvstelm.h        $xr4, %[dst], 4, 2             \n"
      "addi.d           %[dst], %[dst], 6              \n"
      "xvstelm.w        $xr4, %[dst], 0, 4             \n"
      "xvstelm.h        $xr4, %[dst], 4, 10            \n"
      "addi.d           %[src], %[src], 32             \n"
      "addi.d           %[nex], %[nex], 32             \n"
      "addi.d           %[dst], %[dst], 6              \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),           // %[src]
        [nex] "+r"(src_nex),           // %[nex]
        [dst] "+r"(dst_ptr),           // %[dst]
        [cnt] "+r"(count)              // %[cnt]
      : [mul] "r"(kScale38_2Box16Mul)  // %[mul]
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5", "$xr6");
}

void ScaleRowDown38_3_Box_16_LASX(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width) {
  const uint16_t* ptr1 = src_ptr + src_stride;
  const uint16_t* ptr2 = ptr1 + src_stride;
  int count = dst_width / 6;
  asm volatile(
      "blez             %[cnt], 2f                     \n"
      "vld              $vr7, %[mul], 0                \n"
      "xvpermi.d        $xr7, $xr7, 0x44               \n"
      "xvldi            $xr8, 0                        \n"

      "1:                                              \n"
      "xvld             $xr0, %[p0], 0                 \n"
      "xvld             $xr1, %[p1], 0                 \n"
      "xvld             $xr4, %[p2], 0                 \n"
      "xvaddwev.w.hu    $xr2, $xr0, $xr1               \n"
      "xvaddwod.w.hu    $xr3, $xr0, $xr1               \n"
      "xvaddwev.w.hu    $xr5, $xr4, $xr8               \n"
      "xvaddwod.w.hu    $xr6, $xr4, $xr8               \n"
      "xvadd.w          $xr2, $xr2, $xr5               \n"
      "xvadd.w          $xr3, $xr3, $xr6               \n"
      "xvadd.w          $xr4, $xr2, $xr3               \n"
      "xvshuf4i.w       $xr4, $xr4, 0x38               \n"
      "xvilvl.w         $xr5, $xr3, $xr2               \n"
      "xvbsrl.v         $xr5, $xr5, 8                  \n"
      "xvadd.w          $xr4, $xr4, $xr5               \n"
      "xvmul.w          $xr4, $xr4, $xr7               \n"
      "xvsrlni.h.w      $xr4, $xr4, 16                 \n"
      "xvstelm.w        $xr4, %[dst], 0, 0             \n"
      "xvstelm.h        $xr4, %[dst], 4, 2             \n"
      "addi.d           %[dst], %[dst], 6              \n"
      "xvstelm.w        $xr4, %[dst], 0, 4             \n"
      "xvstelm.h        $xr4, %[dst], 4, 10            \n"
      "addi.d           %[p0], %[p0], 32               \n"
      "addi.d           %[p1], %[p1], 32               \n"
      "addi.d           %[p2], %[p2], 32               \n"
      "addi.d           %[dst], %[dst], 6              \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"

      "2:                                              \n"
      : [p0] "+r"(src_ptr),            // %[p0]
        [p1] "+r"(ptr1),               // %[p1]
        [p2] "+r"(ptr2),               // %[p2]
        [dst] "+r"(dst_ptr),           // %[dst]
        [cnt] "+r"(count)              // %[cnt]
      : [mul] "r"(kScale38_3Box16Mul)  // %[mul]
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5", "$xr6",
        "$xr7", "$xr8");
}
#endif  // HAS_SCALEROWDOWN38_16_LASX

#ifdef HAS_SCALEROWUP2_LINEAR_LASX
void ScaleRowUp2_Linear_LASX(const uint8_t* src_ptr,
                             uint8_t* dst_ptr,
                             int dst_width) {
  asm volatile(
      "srai.w           %[w], %[w], 6                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "xvld             $xr0, %[src], 0                \n"
      "xvld             $xr1, %[src], 1                \n"
      "xvavg.bu         $xr2, $xr0, $xr1               \n"
      "xvavgr.bu        $xr0, $xr0, $xr2               \n"
      "xvavgr.bu        $xr1, $xr1, $xr2               \n"
      "xvilvl.b         $xr2, $xr1, $xr0               \n"
      "xvilvh.b         $xr3, $xr1, $xr0               \n"
      "xvori.b          $xr4, $xr2, 0                  \n"
      "xvpermi.q        $xr4, $xr3, 0x02               \n"
      "xvpermi.q        $xr2, $xr3, 0x13               \n"
      "xvst             $xr4, %[dst], 0                \n"
      "xvst             $xr2, %[dst], 32               \n"
      "addi.d           %[src], %[src], 32             \n"
      "addi.d           %[dst], %[dst], 64             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),  // %[src]
        [dst] "+r"(dst_ptr),  // %[dst]
        [w] "+r"(dst_width)   // %[w]
      :
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4");
}
#endif  // HAS_SCALEROWUP2_LINEAR_LASX

#ifdef HAS_SCALEROWUP2_BILINEAR_LASX
void ScaleRowUp2_Bilinear_LASX(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               ptrdiff_t dst_stride,
                               int dst_width) {
  const uint8_t* src_nex = src_ptr + src_stride;
  uint8_t* dst_nex = dst_ptr + dst_stride;
  asm volatile(
      "srai.w           %[w], %[w], 5                  \n"
      "blez             %[w], 2f                       \n"
      "xvldi            $xr6, 0                        \n"

      "1:                                              \n"
      "vld              $vr0, %[s], 0                  \n"
      "vld              $vr1, %[s], 1                  \n"
      "vld              $vr2, %[t], 0                  \n"
      "vld              $vr3, %[t], 1                  \n"
      "xvpermi.d        $xr0, $xr0, 0x50               \n"
      "xvpermi.d        $xr1, $xr1, 0x50               \n"
      "xvpermi.d        $xr2, $xr2, 0x50               \n"
      "xvpermi.d        $xr3, $xr3, 0x50               \n"
      "xvilvl.b         $xr0, $xr6, $xr0               \n"
      "xvilvl.b         $xr1, $xr6, $xr1               \n"
      "xvilvl.b         $xr2, $xr6, $xr2               \n"
      "xvilvl.b         $xr3, $xr6, $xr3               \n"
      "xvadd.h          $xr4, $xr0, $xr2               \n"
      "xvadd.h          $xr5, $xr1, $xr3               \n"
      "xvslli.h         $xr0, $xr0, 1                  \n"
      "xvadd.h          $xr0, $xr0, $xr4               \n"
      "xvslli.h         $xr1, $xr1, 1                  \n"
      "xvadd.h          $xr1, $xr1, $xr5               \n"
      "xvslli.h         $xr2, $xr2, 1                  \n"
      "xvadd.h          $xr2, $xr2, $xr4               \n"
      "xvslli.h         $xr3, $xr3, 1                  \n"
      "xvadd.h          $xr3, $xr3, $xr5               \n"
      "xvadd.h          $xr4, $xr0, $xr1               \n"
      "xvslli.h         $xr0, $xr0, 1                  \n"
      "xvadd.h          $xr0, $xr0, $xr4               \n"
      "xvslli.h         $xr1, $xr1, 1                  \n"
      "xvadd.h          $xr1, $xr1, $xr4               \n"
      "xvsrlri.h        $xr0, $xr0, 4                  \n"
      "xvsrlri.h        $xr1, $xr1, 4                  \n"
      "xvpackev.b       $xr0, $xr1, $xr0               \n"
      "xvst             $xr0, %[d], 0                  \n"
      "xvadd.h          $xr4, $xr2, $xr3               \n"
      "xvslli.h         $xr2, $xr2, 1                  \n"
      "xvadd.h          $xr2, $xr2, $xr4               \n"
      "xvslli.h         $xr3, $xr3, 1                  \n"
      "xvadd.h          $xr3, $xr3, $xr4               \n"
      "xvsrlri.h        $xr2, $xr2, 4                  \n"
      "xvsrlri.h        $xr3, $xr3, 4                  \n"
      "xvpackev.b       $xr2, $xr3, $xr2               \n"
      "xvst             $xr2, %[e], 0                  \n"
      "addi.d           %[s], %[s], 16                 \n"
      "addi.d           %[t], %[t], 16                 \n"
      "addi.d           %[d], %[d], 32                 \n"
      "addi.d           %[e], %[e], 32                 \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [s] "+r"(src_ptr),   // %[s]
        [t] "+r"(src_nex),   // %[t]
        [d] "+r"(dst_ptr),   // %[d]
        [e] "+r"(dst_nex),   // %[e]
        [w] "+r"(dst_width)  // %[w]
      :
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5", "$xr6");
}
#endif  // HAS_SCALEROWUP2_BILINEAR_LASX

#ifdef HAS_SCALEROWUP2_LINEAR_16_LASX
void ScaleRowUp2_Linear_16_LASX(const uint16_t* src_ptr,
                                uint16_t* dst_ptr,
                                int dst_width) {
  asm volatile(
      "srai.w           %[w], %[w], 5                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "xvld             $xr0, %[src], 0                \n"
      "xvld             $xr1, %[src], 2                \n"
      "xvavg.hu         $xr2, $xr0, $xr1               \n"
      "xvavgr.hu        $xr0, $xr0, $xr2               \n"
      "xvavgr.hu        $xr1, $xr1, $xr2               \n"
      "xvilvl.h         $xr2, $xr1, $xr0               \n"
      "xvilvh.h         $xr3, $xr1, $xr0               \n"
      "xvori.b          $xr4, $xr2, 0                  \n"
      "xvpermi.q        $xr4, $xr3, 0x02               \n"
      "xvpermi.q        $xr2, $xr3, 0x13               \n"
      "xvst             $xr4, %[dst], 0                \n"
      "xvst             $xr2, %[dst], 32               \n"
      "addi.d           %[src], %[src], 32             \n"
      "addi.d           %[dst], %[dst], 64             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),  // %[src]
        [dst] "+r"(dst_ptr),  // %[dst]
        [w] "+r"(dst_width)   // %[w]
      :
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4");
}
#endif  // HAS_SCALEROWUP2_LINEAR_16_LASX

#ifdef HAS_SCALEROWUP2_BILINEAR_16_LASX
void ScaleRowUp2_Bilinear_16_LASX(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  ptrdiff_t dst_stride,
                                  int dst_width) {
  const uint16_t* src_nex = src_ptr + src_stride;
  uint16_t* dst_nex = dst_ptr + dst_stride;
  asm volatile(
      "srai.w           %[w], %[w], 4                  \n"
      "blez             %[w], 2f                       \n"
      "xvldi            $xr6, 0                        \n"

      "1:                                              \n"
      "vld              $vr0, %[s], 0                  \n"
      "vld              $vr1, %[s], 2                  \n"
      "vld              $vr2, %[t], 0                  \n"
      "vld              $vr3, %[t], 2                  \n"
      "xvpermi.d        $xr0, $xr0, 0x50               \n"
      "xvpermi.d        $xr1, $xr1, 0x50               \n"
      "xvpermi.d        $xr2, $xr2, 0x50               \n"
      "xvpermi.d        $xr3, $xr3, 0x50               \n"
      "xvilvl.h         $xr0, $xr6, $xr0               \n"
      "xvilvl.h         $xr1, $xr6, $xr1               \n"
      "xvilvl.h         $xr2, $xr6, $xr2               \n"
      "xvilvl.h         $xr3, $xr6, $xr3               \n"
      "xvadd.w          $xr4, $xr0, $xr2               \n"
      "xvadd.w          $xr5, $xr1, $xr3               \n"
      "xvslli.w         $xr0, $xr0, 1                  \n"
      "xvadd.w          $xr0, $xr0, $xr4               \n"
      "xvslli.w         $xr1, $xr1, 1                  \n"
      "xvadd.w          $xr1, $xr1, $xr5               \n"
      "xvslli.w         $xr2, $xr2, 1                  \n"
      "xvadd.w          $xr2, $xr2, $xr4               \n"
      "xvslli.w         $xr3, $xr3, 1                  \n"
      "xvadd.w          $xr3, $xr3, $xr5               \n"
      "xvadd.w          $xr4, $xr0, $xr1               \n"
      "xvslli.w         $xr0, $xr0, 1                  \n"
      "xvadd.w          $xr0, $xr0, $xr4               \n"
      "xvslli.w         $xr1, $xr1, 1                  \n"
      "xvadd.w          $xr1, $xr1, $xr4               \n"
      "xvsrlri.w        $xr0, $xr0, 4                  \n"
      "xvsrlri.w        $xr1, $xr1, 4                  \n"
      "xvpackev.h       $xr0, $xr1, $xr0               \n"
      "xvst             $xr0, %[d], 0                  \n"
      "xvadd.w          $xr4, $xr2, $xr3               \n"
      "xvslli.w         $xr2, $xr2, 1                  \n"
      "xvadd.w          $xr2, $xr2, $xr4               \n"
      "xvslli.w         $xr3, $xr3, 1                  \n"
      "xvadd.w          $xr3, $xr3, $xr4               \n"
      "xvsrlri.w        $xr2, $xr2, 4                  \n"
      "xvsrlri.w        $xr3, $xr3, 4                  \n"
      "xvpackev.h       $xr2, $xr3, $xr2               \n"
      "xvst             $xr2, %[e], 0                  \n"
      "addi.d           %[s], %[s], 16                 \n"
      "addi.d           %[t], %[t], 16                 \n"
      "addi.d           %[d], %[d], 32                 \n"
      "addi.d           %[e], %[e], 32                 \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [s] "+r"(src_ptr),   // %[s]
        [t] "+r"(src_nex),   // %[t]
        [d] "+r"(dst_ptr),   // %[d]
        [e] "+r"(dst_nex),   // %[e]
        [w] "+r"(dst_width)  // %[w]
      :
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5", "$xr6");
}
#endif  // HAS_SCALEROWUP2_BILINEAR_16_LASX

#ifdef HAS_SCALEUVROWUP2_LINEAR_LASX
void ScaleUVRowUp2_Linear_LASX(const uint8_t* src_ptr,
                               uint8_t* dst_ptr,
                               int dst_width) {
  asm volatile(
      "srai.w           %[w], %[w], 5                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "xvld             $xr0, %[src], 0                \n"
      "xvld             $xr1, %[src], 2                \n"
      "xvavg.bu         $xr2, $xr0, $xr1               \n"
      "xvavgr.bu        $xr0, $xr0, $xr2               \n"
      "xvavgr.bu        $xr1, $xr1, $xr2               \n"
      "xvilvl.h         $xr2, $xr1, $xr0               \n"
      "xvilvh.h         $xr3, $xr1, $xr0               \n"
      "xvori.b          $xr4, $xr2, 0                  \n"
      "xvpermi.q        $xr4, $xr3, 0x02               \n"
      "xvpermi.q        $xr2, $xr3, 0x13               \n"
      "xvst             $xr4, %[dst], 0                \n"
      "xvst             $xr2, %[dst], 32               \n"
      "addi.d           %[src], %[src], 32             \n"
      "addi.d           %[dst], %[dst], 64             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),  // %[src]
        [dst] "+r"(dst_ptr),  // %[dst]
        [w] "+r"(dst_width)   // %[w]
      :
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4");
}
#endif  // HAS_SCALEUVROWUP2_LINEAR_LASX

#ifdef HAS_SCALEUVROWUP2_BILINEAR_LASX
void ScaleUVRowUp2_Bilinear_LASX(const uint8_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint8_t* dst_ptr,
                                 ptrdiff_t dst_stride,
                                 int dst_width) {
  const uint8_t* src_nex = src_ptr + src_stride;
  uint8_t* dst_nex = dst_ptr + dst_stride;
  asm volatile(
      "srai.w           %[w], %[w], 4                  \n"
      "blez             %[w], 2f                       \n"
      "xvldi            $xr6, 0                        \n"

      "1:                                              \n"
      "vld              $vr0, %[s], 0                  \n"
      "vld              $vr1, %[s], 2                  \n"
      "vld              $vr2, %[t], 0                  \n"
      "vld              $vr3, %[t], 2                  \n"
      "xvpermi.d        $xr0, $xr0, 0x50               \n"
      "xvpermi.d        $xr1, $xr1, 0x50               \n"
      "xvpermi.d        $xr2, $xr2, 0x50               \n"
      "xvpermi.d        $xr3, $xr3, 0x50               \n"
      "xvilvl.b         $xr0, $xr6, $xr0               \n"
      "xvilvl.b         $xr1, $xr6, $xr1               \n"
      "xvilvl.b         $xr2, $xr6, $xr2               \n"
      "xvilvl.b         $xr3, $xr6, $xr3               \n"
      "xvadd.h          $xr4, $xr0, $xr2               \n"
      "xvadd.h          $xr5, $xr1, $xr3               \n"
      "xvslli.h         $xr0, $xr0, 1                  \n"
      "xvadd.h          $xr0, $xr0, $xr4               \n"
      "xvslli.h         $xr1, $xr1, 1                  \n"
      "xvadd.h          $xr1, $xr1, $xr5               \n"
      "xvslli.h         $xr2, $xr2, 1                  \n"
      "xvadd.h          $xr2, $xr2, $xr4               \n"
      "xvslli.h         $xr3, $xr3, 1                  \n"
      "xvadd.h          $xr3, $xr3, $xr5               \n"
      "xvadd.h          $xr4, $xr0, $xr1               \n"
      "xvslli.h         $xr0, $xr0, 1                  \n"
      "xvadd.h          $xr0, $xr0, $xr4               \n"
      "xvslli.h         $xr1, $xr1, 1                  \n"
      "xvadd.h          $xr1, $xr1, $xr4               \n"
      "xvsrlri.h        $xr0, $xr0, 4                  \n"
      "xvsrlri.h        $xr1, $xr1, 4                  \n"
      "xvpickev.b       $xr0, $xr0, $xr0               \n"
      "xvpickev.b       $xr1, $xr1, $xr1               \n"
      "xvilvl.h         $xr0, $xr1, $xr0               \n"
      "xvst             $xr0, %[d], 0                  \n"
      "xvadd.h          $xr4, $xr2, $xr3               \n"
      "xvslli.h         $xr2, $xr2, 1                  \n"
      "xvadd.h          $xr2, $xr2, $xr4               \n"
      "xvslli.h         $xr3, $xr3, 1                  \n"
      "xvadd.h          $xr3, $xr3, $xr4               \n"
      "xvsrlri.h        $xr2, $xr2, 4                  \n"
      "xvsrlri.h        $xr3, $xr3, 4                  \n"
      "xvpickev.b       $xr2, $xr2, $xr2               \n"
      "xvpickev.b       $xr3, $xr3, $xr3               \n"
      "xvilvl.h         $xr2, $xr3, $xr2               \n"
      "xvst             $xr2, %[e], 0                  \n"
      "addi.d           %[s], %[s], 16                 \n"
      "addi.d           %[t], %[t], 16                 \n"
      "addi.d           %[d], %[d], 32                 \n"
      "addi.d           %[e], %[e], 32                 \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [s] "+r"(src_ptr),   // %[s]
        [t] "+r"(src_nex),   // %[t]
        [d] "+r"(dst_ptr),   // %[d]
        [e] "+r"(dst_nex),   // %[e]
        [w] "+r"(dst_width)  // %[w]
      :
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5", "$xr6");
}
#endif  // HAS_SCALEUVROWUP2_BILINEAR_LASX

#ifdef HAS_SCALEUVROWUP2_LINEAR_16_LASX
void ScaleUVRowUp2_Linear_16_LASX(const uint16_t* src_ptr,
                                  uint16_t* dst_ptr,
                                  int dst_width) {
  asm volatile(
      "srai.w           %[w], %[w], 4                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "xvld             $xr0, %[src], 0                \n"
      "xvld             $xr1, %[src], 4                \n"
      "xvavg.hu         $xr2, $xr0, $xr1               \n"
      "xvavgr.hu        $xr0, $xr0, $xr2               \n"
      "xvavgr.hu        $xr1, $xr1, $xr2               \n"
      "xvilvl.w         $xr2, $xr1, $xr0               \n"
      "xvilvh.w         $xr3, $xr1, $xr0               \n"
      "xvori.b          $xr4, $xr2, 0                  \n"
      "xvpermi.q        $xr4, $xr3, 0x02               \n"
      "xvpermi.q        $xr2, $xr3, 0x13               \n"
      "xvst             $xr4, %[dst], 0                \n"
      "xvst             $xr2, %[dst], 32               \n"
      "addi.d           %[src], %[src], 32             \n"
      "addi.d           %[dst], %[dst], 64             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [src] "+r"(src_ptr),  // %[src]
        [dst] "+r"(dst_ptr),  // %[dst]
        [w] "+r"(dst_width)   // %[w]
      :
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4");
}
#endif  // HAS_SCALEUVROWUP2_LINEAR_16_LASX

#ifdef HAS_SCALEUVROWUP2_BILINEAR_16_LASX
void ScaleUVRowUp2_Bilinear_16_LASX(const uint16_t* src_ptr,
                                    ptrdiff_t src_stride,
                                    uint16_t* dst_ptr,
                                    ptrdiff_t dst_stride,
                                    int dst_width) {
  const uint16_t* src_nex = src_ptr + src_stride;
  uint16_t* dst_nex = dst_ptr + dst_stride;
  asm volatile(
      "srai.w           %[w], %[w], 3                  \n"
      "blez             %[w], 2f                       \n"
      "xvldi            $xr6, 0                        \n"

      "1:                                              \n"
      "vld              $vr0, %[s], 0                  \n"
      "vld              $vr1, %[s], 4                  \n"
      "vld              $vr2, %[t], 0                  \n"
      "vld              $vr3, %[t], 4                  \n"
      "xvpermi.d        $xr0, $xr0, 0x50               \n"
      "xvpermi.d        $xr1, $xr1, 0x50               \n"
      "xvpermi.d        $xr2, $xr2, 0x50               \n"
      "xvpermi.d        $xr3, $xr3, 0x50               \n"
      "xvilvl.h         $xr0, $xr6, $xr0               \n"
      "xvilvl.h         $xr1, $xr6, $xr1               \n"
      "xvilvl.h         $xr2, $xr6, $xr2               \n"
      "xvilvl.h         $xr3, $xr6, $xr3               \n"
      "xvadd.w          $xr4, $xr0, $xr2               \n"
      "xvadd.w          $xr5, $xr1, $xr3               \n"
      "xvslli.w         $xr0, $xr0, 1                  \n"
      "xvadd.w          $xr0, $xr0, $xr4               \n"
      "xvslli.w         $xr1, $xr1, 1                  \n"
      "xvadd.w          $xr1, $xr1, $xr5               \n"
      "xvslli.w         $xr2, $xr2, 1                  \n"
      "xvadd.w          $xr2, $xr2, $xr4               \n"
      "xvslli.w         $xr3, $xr3, 1                  \n"
      "xvadd.w          $xr3, $xr3, $xr5               \n"
      "xvadd.w          $xr4, $xr0, $xr1               \n"
      "xvslli.w         $xr0, $xr0, 1                  \n"
      "xvadd.w          $xr0, $xr0, $xr4               \n"
      "xvslli.w         $xr1, $xr1, 1                  \n"
      "xvadd.w          $xr1, $xr1, $xr4               \n"
      "xvsrlri.w        $xr0, $xr0, 4                  \n"
      "xvsrlri.w        $xr1, $xr1, 4                  \n"
      "xvpickev.h       $xr0, $xr0, $xr0               \n"
      "xvpickev.h       $xr1, $xr1, $xr1               \n"
      "xvilvl.w         $xr0, $xr1, $xr0               \n"
      "xvst             $xr0, %[d], 0                  \n"
      "xvadd.w          $xr4, $xr2, $xr3               \n"
      "xvslli.w         $xr2, $xr2, 1                  \n"
      "xvadd.w          $xr2, $xr2, $xr4               \n"
      "xvslli.w         $xr3, $xr3, 1                  \n"
      "xvadd.w          $xr3, $xr3, $xr4               \n"
      "xvsrlri.w        $xr2, $xr2, 4                  \n"
      "xvsrlri.w        $xr3, $xr3, 4                  \n"
      "xvpickev.h       $xr2, $xr2, $xr2               \n"
      "xvpickev.h       $xr3, $xr3, $xr3               \n"
      "xvilvl.w         $xr2, $xr3, $xr2               \n"
      "xvst             $xr2, %[e], 0                  \n"
      "addi.d           %[s], %[s], 16                 \n"
      "addi.d           %[t], %[t], 16                 \n"
      "addi.d           %[d], %[d], 32                 \n"
      "addi.d           %[e], %[e], 32                 \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [s] "+r"(src_ptr),   // %[s]
        [t] "+r"(src_nex),   // %[t]
        [d] "+r"(dst_ptr),   // %[d]
        [e] "+r"(dst_nex),   // %[e]
        [w] "+r"(dst_width)  // %[w]
      :
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5", "$xr6");
}
#endif  // HAS_SCALEUVROWUP2_BILINEAR_16_LASX

#ifdef HAS_SCALECOLS_LASX
void ScaleCols_LASX(uint8_t* dst_ptr,
                    const uint8_t* src_ptr,
                    int dst_width,
                    int x,
                    int dx) {
  int64_t x64 = (int64_t)x;
  int64_t dx64 = (int64_t)dx;
  int64_t i0, i1, i2, i3;
  uint64_t p0, p1;
  int cnt;
  asm volatile(
      "blez             %[w], 4f                       \n"
      "srai.w           %[cnt], %[w], 4                \n"
      "beqz             %[cnt], 2f                     \n"
      "add.d            %[i1], %[x], %[dx]             \n"
      "add.d            %[i2], %[i1], %[dx]            \n"
      "add.d            %[i3], %[i2], %[dx]            \n"
      "slli.d           %[i0], %[dx], 2                \n"
      "xvinsgr2vr.d     $xr1, %[x], 0                  \n"
      "xvinsgr2vr.d     $xr1, %[i1], 1                 \n"
      "xvinsgr2vr.d     $xr1, %[i2], 2                 \n"
      "xvinsgr2vr.d     $xr1, %[i3], 3                 \n"
      "xvreplgr2vr.d    $xr2, %[i0]                    \n"

      "1:                                              \n"
      "xvsrai.d         $xr3, $xr1, 16                 \n"
      "xvadd.d          $xr1, $xr1, $xr2               \n"
      "xvpickve2gr.d    %[i0], $xr3, 0                 \n"
      "xvpickve2gr.d    %[i1], $xr3, 1                 \n"
      "xvpickve2gr.d    %[i2], $xr3, 2                 \n"
      "xvpickve2gr.d    %[i3], $xr3, 3                 \n"
      "ldx.bu           %[p0], %[src], %[i0]           \n"
      "ldx.bu           %[p1], %[src], %[i1]           \n"
      "vinsgr2vr.b      $vr0, %[p0], 0                 \n"
      "vinsgr2vr.b      $vr0, %[p1], 1                 \n"
      "ldx.bu           %[p0], %[src], %[i2]           \n"
      "ldx.bu           %[p1], %[src], %[i3]           \n"
      "vinsgr2vr.b      $vr0, %[p0], 2                 \n"
      "vinsgr2vr.b      $vr0, %[p1], 3                 \n"
      "xvsrai.d         $xr3, $xr1, 16                 \n"
      "xvadd.d          $xr1, $xr1, $xr2               \n"
      "xvpickve2gr.d    %[i0], $xr3, 0                 \n"
      "xvpickve2gr.d    %[i1], $xr3, 1                 \n"
      "xvpickve2gr.d    %[i2], $xr3, 2                 \n"
      "xvpickve2gr.d    %[i3], $xr3, 3                 \n"
      "ldx.bu           %[p0], %[src], %[i0]           \n"
      "ldx.bu           %[p1], %[src], %[i1]           \n"
      "vinsgr2vr.b      $vr0, %[p0], 4                 \n"
      "vinsgr2vr.b      $vr0, %[p1], 5                 \n"
      "ldx.bu           %[p0], %[src], %[i2]           \n"
      "ldx.bu           %[p1], %[src], %[i3]           \n"
      "vinsgr2vr.b      $vr0, %[p0], 6                 \n"
      "vinsgr2vr.b      $vr0, %[p1], 7                 \n"
      "xvsrai.d         $xr3, $xr1, 16                 \n"
      "xvadd.d          $xr1, $xr1, $xr2               \n"
      "xvpickve2gr.d    %[i0], $xr3, 0                 \n"
      "xvpickve2gr.d    %[i1], $xr3, 1                 \n"
      "xvpickve2gr.d    %[i2], $xr3, 2                 \n"
      "xvpickve2gr.d    %[i3], $xr3, 3                 \n"
      "ldx.bu           %[p0], %[src], %[i0]           \n"
      "ldx.bu           %[p1], %[src], %[i1]           \n"
      "vinsgr2vr.b      $vr0, %[p0], 8                 \n"
      "vinsgr2vr.b      $vr0, %[p1], 9                 \n"
      "ldx.bu           %[p0], %[src], %[i2]           \n"
      "ldx.bu           %[p1], %[src], %[i3]           \n"
      "vinsgr2vr.b      $vr0, %[p0], 10                \n"
      "vinsgr2vr.b      $vr0, %[p1], 11                \n"
      "xvsrai.d         $xr3, $xr1, 16                 \n"
      "xvadd.d          $xr1, $xr1, $xr2               \n"
      "xvpickve2gr.d    %[i0], $xr3, 0                 \n"
      "xvpickve2gr.d    %[i1], $xr3, 1                 \n"
      "xvpickve2gr.d    %[i2], $xr3, 2                 \n"
      "xvpickve2gr.d    %[i3], $xr3, 3                 \n"
      "ldx.bu           %[p0], %[src], %[i0]           \n"
      "ldx.bu           %[p1], %[src], %[i1]           \n"
      "vinsgr2vr.b      $vr0, %[p0], 12                \n"
      "vinsgr2vr.b      $vr0, %[p1], 13                \n"
      "ldx.bu           %[p0], %[src], %[i2]           \n"
      "ldx.bu           %[p1], %[src], %[i3]           \n"
      "vinsgr2vr.b      $vr0, %[p0], 14                \n"
      "vinsgr2vr.b      $vr0, %[p1], 15                \n"
      "vst              $vr0, %[dst], 0                \n"
      "addi.d           %[dst], %[dst], 16             \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"
      "xvpickve2gr.d    %[x], $xr1, 0                  \n"
      "andi             %[w], %[w], 15                 \n"
      "beqz             %[w], 4f                       \n"

      "2:                                              \n"
      "srai.d           %[i0], %[x], 16                \n"
      "ldx.bu           %[p0], %[src], %[i0]           \n"
      "st.b             %[p0], %[dst], 0               \n"
      "add.d            %[x], %[x], %[dx]              \n"
      "addi.d           %[dst], %[dst], 1              \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 2b                       \n"

      "4:                                              \n"
      : [dst] "+r"(dst_ptr),  // %[dst]
        [w] "+r"(dst_width),  // %[w]
        [x] "+r"(x64),        // %[x]
        [cnt] "=&r"(cnt),     // %[cnt]
        [i0] "=&r"(i0),       // %[i0]
        [i1] "=&r"(i1),       // %[i1]
        [i2] "=&r"(i2),       // %[i2]
        [i3] "=&r"(i3),       // %[i3]
        [p0] "=&r"(p0),       // %[p0]
        [p1] "=&r"(p1)        // %[p1]
      : [src] "r"(src_ptr),   // %[src]
        [dx] "r"(dx64)        // %[dx]
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3");
}
#endif  // HAS_SCALECOLS_LASX

#ifdef HAS_SCALECOLS_16_LASX
void ScaleCols_16_LASX(uint16_t* dst_ptr,
                       const uint16_t* src_ptr,
                       int dst_width,
                       int x,
                       int dx) {
  int64_t x64 = (int64_t)x;
  int64_t dx64 = (int64_t)dx;
  int64_t i0, i1, i2, i3;
  uint64_t p0, p1;
  int cnt;
  asm volatile(
      "blez             %[w], 4f                       \n"
      "srai.w           %[cnt], %[w], 3                \n"
      "beqz             %[cnt], 2f                     \n"
      "add.d            %[i1], %[x], %[dx]             \n"
      "add.d            %[i2], %[i1], %[dx]            \n"
      "add.d            %[i3], %[i2], %[dx]            \n"
      "slli.d           %[i0], %[dx], 2                \n"
      "xvinsgr2vr.d     $xr1, %[x], 0                  \n"
      "xvinsgr2vr.d     $xr1, %[i1], 1                 \n"
      "xvinsgr2vr.d     $xr1, %[i2], 2                 \n"
      "xvinsgr2vr.d     $xr1, %[i3], 3                 \n"
      "xvreplgr2vr.d    $xr2, %[i0]                    \n"

      "1:                                              \n"
      "xvsrai.d         $xr3, $xr1, 16                 \n"
      "xvslli.d         $xr3, $xr3, 1                  \n"
      "xvadd.d          $xr1, $xr1, $xr2               \n"
      "xvpickve2gr.d    %[i0], $xr3, 0                 \n"
      "xvpickve2gr.d    %[i1], $xr3, 1                 \n"
      "xvpickve2gr.d    %[i2], $xr3, 2                 \n"
      "xvpickve2gr.d    %[i3], $xr3, 3                 \n"
      "ldx.hu           %[p0], %[src], %[i0]           \n"
      "ldx.hu           %[p1], %[src], %[i1]           \n"
      "vinsgr2vr.h      $vr0, %[p0], 0                 \n"
      "vinsgr2vr.h      $vr0, %[p1], 1                 \n"
      "ldx.hu           %[p0], %[src], %[i2]           \n"
      "ldx.hu           %[p1], %[src], %[i3]           \n"
      "vinsgr2vr.h      $vr0, %[p0], 2                 \n"
      "vinsgr2vr.h      $vr0, %[p1], 3                 \n"
      "xvsrai.d         $xr3, $xr1, 16                 \n"
      "xvslli.d         $xr3, $xr3, 1                  \n"
      "xvadd.d          $xr1, $xr1, $xr2               \n"
      "xvpickve2gr.d    %[i0], $xr3, 0                 \n"
      "xvpickve2gr.d    %[i1], $xr3, 1                 \n"
      "xvpickve2gr.d    %[i2], $xr3, 2                 \n"
      "xvpickve2gr.d    %[i3], $xr3, 3                 \n"
      "ldx.hu           %[p0], %[src], %[i0]           \n"
      "ldx.hu           %[p1], %[src], %[i1]           \n"
      "vinsgr2vr.h      $vr0, %[p0], 4                 \n"
      "vinsgr2vr.h      $vr0, %[p1], 5                 \n"
      "ldx.hu           %[p0], %[src], %[i2]           \n"
      "ldx.hu           %[p1], %[src], %[i3]           \n"
      "vinsgr2vr.h      $vr0, %[p0], 6                 \n"
      "vinsgr2vr.h      $vr0, %[p1], 7                 \n"
      "vst              $vr0, %[dst], 0                \n"
      "addi.d           %[dst], %[dst], 16             \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"
      "xvpickve2gr.d    %[x], $xr1, 0                  \n"
      "andi             %[w], %[w], 7                  \n"
      "beqz             %[w], 4f                       \n"

      "2:                                              \n"
      "srai.d           %[i0], %[x], 16                \n"
      "slli.d           %[i0], %[i0], 1                \n"
      "ldx.hu           %[p0], %[src], %[i0]           \n"
      "st.h             %[p0], %[dst], 0               \n"
      "add.d            %[x], %[x], %[dx]              \n"
      "addi.d           %[dst], %[dst], 2              \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 2b                       \n"

      "4:                                              \n"
      : [dst] "+r"(dst_ptr),  // %[dst]
        [w] "+r"(dst_width),  // %[w]
        [x] "+r"(x64),        // %[x]
        [cnt] "=&r"(cnt),     // %[cnt]
        [i0] "=&r"(i0),       // %[i0]
        [i1] "=&r"(i1),       // %[i1]
        [i2] "=&r"(i2),       // %[i2]
        [i3] "=&r"(i3),       // %[i3]
        [p0] "=&r"(p0),       // %[p0]
        [p1] "=&r"(p1)        // %[p1]
      : [src] "r"(src_ptr),   // %[src]
        [dx] "r"(dx64)        // %[dx]
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3");
}
#endif  // HAS_SCALECOLS_16_LASX

#ifdef HAS_SCALECOLSUP2_LASX
void ScaleColsUp2_LASX(uint8_t* dst_ptr,
                       const uint8_t* src_ptr,
                       int dst_width,
                       int x,
                       int dx) {
  int cnt;
  uint64_t p0;
  (void)x;
  (void)dx;
  asm volatile(
      "blez             %[w], 4f                       \n"
      "srai.w           %[cnt], %[w], 6                \n"
      "beqz             %[cnt], 2f                     \n"

      "1:                                              \n"
      "xvld             $xr0, %[src], 0                \n"
      "xvilvl.b         $xr1, $xr0, $xr0               \n"
      "xvilvh.b         $xr2, $xr0, $xr0               \n"
      "xvori.b          $xr3, $xr1, 0                  \n"
      "xvpermi.q        $xr3, $xr2, 0x02               \n"
      "xvpermi.q        $xr1, $xr2, 0x13               \n"
      "xvst             $xr3, %[dst], 0                \n"
      "xvst             $xr1, %[dst], 32               \n"
      "addi.d           %[src], %[src], 32             \n"
      "addi.d           %[dst], %[dst], 64             \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"
      "andi             %[w], %[w], 63                 \n"

      "2:                                              \n"
      "addi.w           %[cnt], %[w], -2               \n"
      "bltz             %[cnt], 3f                     \n"
      "ld.bu            %[p0], %[src], 0               \n"
      "st.b             %[p0], %[dst], 0               \n"
      "st.b             %[p0], %[dst], 1               \n"
      "addi.d           %[src], %[src], 1              \n"
      "addi.d           %[dst], %[dst], 2              \n"
      "addi.w           %[w], %[w], -2                 \n"
      "b                2b                             \n"

      "3:                                              \n"
      "blez             %[w], 4f                       \n"
      "ld.bu            %[p0], %[src], 0               \n"
      "st.b             %[p0], %[dst], 0               \n"

      "4:                                              \n"
      : [src] "+r"(src_ptr),  // %[src]
        [dst] "+r"(dst_ptr),  // %[dst]
        [w] "+r"(dst_width),  // %[w]
        [cnt] "=&r"(cnt),     // %[cnt]
        [p0] "=&r"(p0)        // %[p0]
      :
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3");
}
#endif  // HAS_SCALECOLSUP2_LASX

#ifdef HAS_SCALECOLSUP2_16_LASX
void ScaleColsUp2_16_LASX(uint16_t* dst_ptr,
                          const uint16_t* src_ptr,
                          int dst_width,
                          int x,
                          int dx) {
  int cnt;
  uint64_t p0;
  (void)x;
  (void)dx;
  asm volatile(
      "blez             %[w], 4f                       \n"
      "srai.w           %[cnt], %[w], 5                \n"
      "beqz             %[cnt], 2f                     \n"

      "1:                                              \n"
      "xvld             $xr0, %[src], 0                \n"
      "xvilvl.h         $xr1, $xr0, $xr0               \n"
      "xvilvh.h         $xr2, $xr0, $xr0               \n"
      "xvori.b          $xr3, $xr1, 0                  \n"
      "xvpermi.q        $xr3, $xr2, 0x02               \n"
      "xvpermi.q        $xr1, $xr2, 0x13               \n"
      "xvst             $xr3, %[dst], 0                \n"
      "xvst             $xr1, %[dst], 32               \n"
      "addi.d           %[src], %[src], 32             \n"
      "addi.d           %[dst], %[dst], 64             \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"
      "andi             %[w], %[w], 31                 \n"

      "2:                                              \n"
      "addi.w           %[cnt], %[w], -2               \n"
      "bltz             %[cnt], 3f                     \n"
      "ld.hu            %[p0], %[src], 0               \n"
      "st.h             %[p0], %[dst], 0               \n"
      "st.h             %[p0], %[dst], 2               \n"
      "addi.d           %[src], %[src], 2              \n"
      "addi.d           %[dst], %[dst], 4              \n"
      "addi.w           %[w], %[w], -2                 \n"
      "b                2b                             \n"

      "3:                                              \n"
      "blez             %[w], 4f                       \n"
      "ld.hu            %[p0], %[src], 0               \n"
      "st.h             %[p0], %[dst], 0               \n"

      "4:                                              \n"
      : [src] "+r"(src_ptr),  // %[src]
        [dst] "+r"(dst_ptr),  // %[dst]
        [w] "+r"(dst_width),  // %[w]
        [cnt] "=&r"(cnt),     // %[cnt]
        [p0] "=&r"(p0)        // %[p0]
      :
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3");
}
#endif  // HAS_SCALECOLSUP2_16_LASX

#ifdef HAS_SCALEARGBCOLSUP2_LASX
void ScaleARGBColsUp2_LASX(uint8_t* dst_argb,
                           const uint8_t* src_argb,
                           int dst_width,
                           int x,
                           int dx) {
  int cnt;
  uint32_t p0;
  (void)x;
  (void)dx;
  asm volatile(
      "blez             %[w], 4f                       \n"
      "srai.w           %[cnt], %[w], 4                \n"
      "beqz             %[cnt], 2f                     \n"

      "1:                                              \n"
      "xvld             $xr0, %[src], 0                \n"
      "xvilvl.w         $xr1, $xr0, $xr0               \n"
      "xvilvh.w         $xr2, $xr0, $xr0               \n"
      "xvori.b          $xr3, $xr1, 0                  \n"
      "xvpermi.q        $xr3, $xr2, 0x02               \n"
      "xvpermi.q        $xr1, $xr2, 0x13               \n"
      "xvst             $xr3, %[dst], 0                \n"
      "xvst             $xr1, %[dst], 32               \n"
      "addi.d           %[src], %[src], 32             \n"
      "addi.d           %[dst], %[dst], 64             \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 1b                     \n"
      "andi             %[w], %[w], 15                 \n"

      "2:                                              \n"
      "addi.w           %[cnt], %[w], -2               \n"
      "bltz             %[cnt], 3f                     \n"
      "ld.w             %[p0], %[src], 0               \n"
      "st.w             %[p0], %[dst], 0               \n"
      "st.w             %[p0], %[dst], 4               \n"
      "addi.d           %[src], %[src], 4              \n"
      "addi.d           %[dst], %[dst], 8              \n"
      "addi.w           %[w], %[w], -2                 \n"
      "b                2b                             \n"

      "3:                                              \n"
      "blez             %[w], 4f                       \n"
      "ld.w             %[p0], %[src], 0               \n"
      "st.w             %[p0], %[dst], 0               \n"

      "4:                                              \n"
      : [src] "+r"(src_argb),  // %[src]
        [dst] "+r"(dst_argb),  // %[dst]
        [w] "+r"(dst_width),   // %[w]
        [cnt] "=&r"(cnt),      // %[cnt]
        [p0] "=&r"(p0)         // %[p0]
      :
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3");
}
#endif  // HAS_SCALEARGBCOLSUP2_LASX

#ifdef HAS_SCALEUVROWDOWN2BOX_LASX
void ScaleUVRowDown2Box_LASX(const uint8_t* src_uv,
                             ptrdiff_t src_stride,
                             uint8_t* dst_uv,
                             int dst_width) {
  const uint8_t* src_nex = src_uv + src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 4                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "xvld             $xr0, %[s], 0                  \n"
      "xvld             $xr1, %[s], 32                 \n"
      "xvld             $xr2, %[t], 0                  \n"
      "xvld             $xr3, %[t], 32                 \n"
      "xvpickev.h       $xr4, $xr1, $xr0               \n"
      "xvpickod.h       $xr5, $xr1, $xr0               \n"
      "xvpickev.h       $xr6, $xr3, $xr2               \n"
      "xvpickod.h       $xr7, $xr3, $xr2               \n"
      "xvaddwev.h.bu    $xr0, $xr4, $xr5               \n"
      "xvaddwod.h.bu    $xr1, $xr4, $xr5               \n"
      "xvaddwev.h.bu    $xr2, $xr6, $xr7               \n"
      "xvaddwod.h.bu    $xr3, $xr6, $xr7               \n"
      "xvadd.h          $xr0, $xr0, $xr2               \n"
      "xvadd.h          $xr1, $xr1, $xr3               \n"
      "xvsrlri.h        $xr0, $xr0, 2                  \n"
      "xvsrlri.h        $xr1, $xr1, 2                  \n"
      "xvpackev.b       $xr0, $xr1, $xr0               \n"
      "xvpermi.d        $xr0, $xr0, 0xd8               \n"
      "xvst             $xr0, %[dst], 0                \n"
      "addi.d           %[s], %[s], 64                 \n"
      "addi.d           %[t], %[t], 64                 \n"
      "addi.d           %[dst], %[dst], 32             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [s] "+r"(src_uv),    // %[s]
        [t] "+r"(src_nex),   // %[t]
        [dst] "+r"(dst_uv),  // %[dst]
        [w] "+r"(dst_width)  // %[w]
      :
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5", "$xr6",
        "$xr7");
}
#endif  // HAS_SCALEUVROWDOWN2BOX_LASX

#ifdef HAS_SCALEUVROWDOWNEVEN_LASX
void ScaleUVRowDownEven_LASX(const uint8_t* src_uv,
                             ptrdiff_t src_stride,
                             int src_stepx,
                             uint8_t* dst_uv,
                             int dst_width) {
  const ptrdiff_t step = (ptrdiff_t)src_stepx * 2;
  uint32_t r0, r1, r2, r3;
  (void)src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 4                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "ld.hu            %[r0], %[src], 0               \n"
      "add.d            %[src], %[src], %[step]        \n"
      "ld.hu            %[r1], %[src], 0               \n"
      "add.d            %[src], %[src], %[step]        \n"
      "ld.hu            %[r2], %[src], 0               \n"
      "add.d            %[src], %[src], %[step]        \n"
      "ld.hu            %[r3], %[src], 0               \n"
      "add.d            %[src], %[src], %[step]        \n"
      "vinsgr2vr.h      $vr0, %[r0], 0                 \n"
      "vinsgr2vr.h      $vr0, %[r1], 1                 \n"
      "vinsgr2vr.h      $vr0, %[r2], 2                 \n"
      "vinsgr2vr.h      $vr0, %[r3], 3                 \n"
      "ld.hu            %[r0], %[src], 0               \n"
      "add.d            %[src], %[src], %[step]        \n"
      "ld.hu            %[r1], %[src], 0               \n"
      "add.d            %[src], %[src], %[step]        \n"
      "ld.hu            %[r2], %[src], 0               \n"
      "add.d            %[src], %[src], %[step]        \n"
      "ld.hu            %[r3], %[src], 0               \n"
      "add.d            %[src], %[src], %[step]        \n"
      "vinsgr2vr.h      $vr0, %[r0], 4                 \n"
      "vinsgr2vr.h      $vr0, %[r1], 5                 \n"
      "vinsgr2vr.h      $vr0, %[r2], 6                 \n"
      "vinsgr2vr.h      $vr0, %[r3], 7                 \n"
      "ld.hu            %[r0], %[src], 0               \n"
      "add.d            %[src], %[src], %[step]        \n"
      "ld.hu            %[r1], %[src], 0               \n"
      "add.d            %[src], %[src], %[step]        \n"
      "ld.hu            %[r2], %[src], 0               \n"
      "add.d            %[src], %[src], %[step]        \n"
      "ld.hu            %[r3], %[src], 0               \n"
      "add.d            %[src], %[src], %[step]        \n"
      "vinsgr2vr.h      $vr1, %[r0], 0                 \n"
      "vinsgr2vr.h      $vr1, %[r1], 1                 \n"
      "vinsgr2vr.h      $vr1, %[r2], 2                 \n"
      "vinsgr2vr.h      $vr1, %[r3], 3                 \n"
      "ld.hu            %[r0], %[src], 0               \n"
      "add.d            %[src], %[src], %[step]        \n"
      "ld.hu            %[r1], %[src], 0               \n"
      "add.d            %[src], %[src], %[step]        \n"
      "ld.hu            %[r2], %[src], 0               \n"
      "add.d            %[src], %[src], %[step]        \n"
      "ld.hu            %[r3], %[src], 0               \n"
      "add.d            %[src], %[src], %[step]        \n"
      "vinsgr2vr.h      $vr1, %[r0], 4                 \n"
      "vinsgr2vr.h      $vr1, %[r1], 5                 \n"
      "vinsgr2vr.h      $vr1, %[r2], 6                 \n"
      "vinsgr2vr.h      $vr1, %[r3], 7                 \n"
      "xvpermi.q        $xr0, $xr1, 0x02               \n"
      "xvst             $xr0, %[dst], 0                \n"
      "addi.d           %[dst], %[dst], 32             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [src] "+r"(src_uv),   // %[src]
        [dst] "+r"(dst_uv),   // %[dst]
        [w] "+r"(dst_width),  // %[w]
        [r0] "=&r"(r0),       // %[r0]
        [r1] "=&r"(r1),       // %[r1]
        [r2] "=&r"(r2),       // %[r2]
        [r3] "=&r"(r3)        // %[r3]
      : [step] "r"(step)      // %[step]
      : "memory", "$xr0", "$xr1");
}
#endif  // HAS_SCALEUVROWDOWNEVEN_LASX

#ifdef HAS_SCALEUVROWDOWNEVENBOX_LASX
void ScaleUVRowDownEvenBox_LASX(const uint8_t* src_uv,
                                ptrdiff_t src_stride,
                                int src_stepx,
                                uint8_t* dst_uv,
                                int dst_width) {
  const ptrdiff_t step = (ptrdiff_t)src_stepx * 2;
  const uint8_t* next_uv = src_uv + src_stride;
  uint32_t r0, r1, r2, r3;
  asm volatile(
      "srai.w           %[w], %[w], 3                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "ld.w             %[r0], %[s], 0                 \n"
      "add.d            %[s], %[s], %[step]            \n"
      "ld.w             %[r1], %[s], 0                 \n"
      "add.d            %[s], %[s], %[step]            \n"
      "ld.w             %[r2], %[s], 0                 \n"
      "add.d            %[s], %[s], %[step]            \n"
      "ld.w             %[r3], %[s], 0                 \n"
      "add.d            %[s], %[s], %[step]            \n"
      "xvinsgr2vr.w     $xr0, %[r0], 0                 \n"
      "xvinsgr2vr.w     $xr0, %[r1], 1                 \n"
      "xvinsgr2vr.w     $xr0, %[r2], 2                 \n"
      "xvinsgr2vr.w     $xr0, %[r3], 3                 \n"
      "ld.w             %[r0], %[s], 0                 \n"
      "add.d            %[s], %[s], %[step]            \n"
      "ld.w             %[r1], %[s], 0                 \n"
      "add.d            %[s], %[s], %[step]            \n"
      "ld.w             %[r2], %[s], 0                 \n"
      "add.d            %[s], %[s], %[step]            \n"
      "ld.w             %[r3], %[s], 0                 \n"
      "add.d            %[s], %[s], %[step]            \n"
      "xvinsgr2vr.w     $xr0, %[r0], 4                 \n"
      "xvinsgr2vr.w     $xr0, %[r1], 5                 \n"
      "xvinsgr2vr.w     $xr0, %[r2], 6                 \n"
      "xvinsgr2vr.w     $xr0, %[r3], 7                 \n"
      "ld.w             %[r0], %[t], 0                 \n"
      "add.d            %[t], %[t], %[step]            \n"
      "ld.w             %[r1], %[t], 0                 \n"
      "add.d            %[t], %[t], %[step]            \n"
      "ld.w             %[r2], %[t], 0                 \n"
      "add.d            %[t], %[t], %[step]            \n"
      "ld.w             %[r3], %[t], 0                 \n"
      "add.d            %[t], %[t], %[step]            \n"
      "xvinsgr2vr.w     $xr1, %[r0], 0                 \n"
      "xvinsgr2vr.w     $xr1, %[r1], 1                 \n"
      "xvinsgr2vr.w     $xr1, %[r2], 2                 \n"
      "xvinsgr2vr.w     $xr1, %[r3], 3                 \n"
      "ld.w             %[r0], %[t], 0                 \n"
      "add.d            %[t], %[t], %[step]            \n"
      "ld.w             %[r1], %[t], 0                 \n"
      "add.d            %[t], %[t], %[step]            \n"
      "ld.w             %[r2], %[t], 0                 \n"
      "add.d            %[t], %[t], %[step]            \n"
      "ld.w             %[r3], %[t], 0                 \n"
      "add.d            %[t], %[t], %[step]            \n"
      "xvinsgr2vr.w     $xr1, %[r0], 4                 \n"
      "xvinsgr2vr.w     $xr1, %[r1], 5                 \n"
      "xvinsgr2vr.w     $xr1, %[r2], 6                 \n"
      "xvinsgr2vr.w     $xr1, %[r3], 7                 \n"
      "xvpickev.h       $xr2, $xr1, $xr0               \n"
      "xvpickod.h       $xr3, $xr1, $xr0               \n"
      "xvaddwev.h.bu    $xr0, $xr2, $xr3               \n"
      "xvaddwod.h.bu    $xr1, $xr2, $xr3               \n"
      "xvbsrl.v         $xr2, $xr0, 8                  \n"
      "xvbsrl.v         $xr3, $xr1, 8                  \n"
      "xvadd.h          $xr0, $xr0, $xr2               \n"
      "xvadd.h          $xr1, $xr1, $xr3               \n"
      "xvsrlri.h        $xr0, $xr0, 2                  \n"
      "xvsrlri.h        $xr1, $xr1, 2                  \n"
      "xvpackev.b       $xr0, $xr1, $xr0               \n"
      "xvstelm.d        $xr0, %[dst], 0, 0             \n"
      "xvstelm.d        $xr0, %[dst], 8, 2             \n"
      "addi.d           %[dst], %[dst], 16             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [s] "+r"(src_uv),     // %[s]
        [t] "+r"(next_uv),    // %[t]
        [dst] "+r"(dst_uv),   // %[dst]
        [w] "+r"(dst_width),  // %[w]
        [r0] "=&r"(r0),       // %[r0]
        [r1] "=&r"(r1),       // %[r1]
        [r2] "=&r"(r2),       // %[r2]
        [r3] "=&r"(r3)        // %[r3]
      : [step] "r"(step)      // %[step]
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3");
}
#endif  // HAS_SCALEUVROWDOWNEVENBOX_LASX

#ifdef HAS_SCALEADDCOLS3_LASX
void ScaleAddCols3_LASX(int dst_width,
                        int scaleval,
                        const uint16_t* src_ptr,
                        uint8_t* dst_ptr) {
  asm volatile(
      "vld              $vr6, %[shuf], 0             \n"
      "vld              $vr7, %[shuf], 16            \n"
      "vld              $vr8, %[shuf], 32            \n"
      "vld              $vr9, %[shuf], 48            \n"
      "vld              $vr10, %[shuf], 64           \n"
      "vld              $vr11, %[shuf], 80           \n"
      "xvpermi.d        $xr6, $xr6, 0x44             \n"
      "xvpermi.d        $xr7, $xr7, 0x44             \n"
      "xvpermi.d        $xr8, $xr8, 0x44             \n"
      "xvpermi.d        $xr9, $xr9, 0x44             \n"
      "xvpermi.d        $xr10, $xr10, 0x44           \n"
      "xvpermi.d        $xr11, $xr11, 0x44           \n"
      "xvreplgr2vr.h    $xr12, %[scaleval]           \n"
      "1:                                            \n"
      "vld              $vr0, %[src], 0              \n"
      "vld              $vr1, %[src], 16             \n"
      "vld              $vr2, %[src], 32             \n"
      "vld              $vr3, %[src], 48             \n"
      "vld              $vr4, %[src], 64             \n"
      "vld              $vr5, %[src], 80             \n"
      "addi.d           %[src], %[src], 96           \n"
      "xvpermi.q        $xr0, $xr3, 0x02             \n"
      "xvpermi.q        $xr1, $xr4, 0x02             \n"
      "xvpermi.q        $xr2, $xr5, 0x02             \n"
      "xvshuf.b         $xr3, $xr1, $xr0, $xr6       \n"
      "xvshuf.b         $xr4, $xr1, $xr0, $xr7       \n"
      "xvshuf.b         $xr5, $xr1, $xr0, $xr8       \n"
      "xvshuf.b         $xr3, $xr2, $xr3, $xr9       \n"
      "xvshuf.b         $xr4, $xr2, $xr4, $xr10      \n"
      "xvshuf.b         $xr5, $xr2, $xr5, $xr11      \n"
      "xvadd.h          $xr3, $xr3, $xr4             \n"
      "xvadd.h          $xr3, $xr3, $xr5             \n"
      "xvmuh.hu         $xr3, $xr3, $xr12            \n"
      "xvpickev.b       $xr3, $xr3, $xr3             \n"
      "xvpermi.d        $xr3, $xr3, 0xd8             \n"
      "vst              $vr3, %[dst], 0              \n"
      "addi.d           %[dst], %[dst], 16           \n"
      "addi.w           %[w], %[w], -16              \n"
      "bnez             %[w], 1b                     \n"
      : [src] "+r"(src_ptr), [dst] "+r"(dst_ptr), [w] "+r"(dst_width)
      : [scaleval] "r"(scaleval), [shuf] "r"(kScaleAddCols3Shuf16)
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5", "$xr6",
        "$xr7", "$xr8", "$xr9", "$xr10", "$xr11", "$xr12");
}
#endif  // HAS_SCALEADDCOLS3_LASX

#ifdef HAS_SCALEADDCOLS4_LASX
void ScaleAddCols4_LASX(int dst_width,
                        int scaleval,
                        const uint16_t* src_ptr,
                        uint8_t* dst_ptr) {
  asm volatile(
      "xvreplgr2vr.h    $xr12, %[scaleval]           \n"
      "1:                                            \n"
      "xvld             $xr0, %[src], 0              \n"
      "xvld             $xr1, %[src], 32             \n"
      "xvld             $xr2, %[src], 64             \n"
      "xvld             $xr3, %[src], 96             \n"
      "addi.d           %[src], %[src], 128          \n"
      "xvpickev.h       $xr4, $xr1, $xr0             \n"
      "xvpickod.h       $xr5, $xr1, $xr0             \n"
      "xvadd.h          $xr0, $xr4, $xr5             \n"
      "xvpermi.d        $xr0, $xr0, 0xd8             \n"
      "xvpickev.h       $xr4, $xr3, $xr2             \n"
      "xvpickod.h       $xr5, $xr3, $xr2             \n"
      "xvadd.h          $xr1, $xr4, $xr5             \n"
      "xvpermi.d        $xr1, $xr1, 0xd8             \n"
      "xvpickev.h       $xr4, $xr1, $xr0             \n"
      "xvpickod.h       $xr5, $xr1, $xr0             \n"
      "xvadd.h          $xr0, $xr4, $xr5             \n"
      "xvmuh.hu         $xr0, $xr0, $xr12            \n"
      "xvpermi.d        $xr0, $xr0, 0xd8             \n"
      "xvpickev.b       $xr0, $xr0, $xr0             \n"
      "xvpermi.d        $xr0, $xr0, 0xd8             \n"
      "vst              $vr0, %[dst], 0              \n"
      "addi.d           %[dst], %[dst], 16           \n"
      "addi.w           %[w], %[w], -16              \n"
      "bnez             %[w], 1b                     \n"
      : [src] "+r"(src_ptr), [dst] "+r"(dst_ptr), [w] "+r"(dst_width)
      : [scaleval] "r"(scaleval)
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5", "$xr12");
}
#endif  // HAS_SCALEADDCOLS4_LASX

#ifdef HAS_SCALEADDCOLS1_LASX
void ScaleAddCols1_LASX(int dst_width,
                        int boxheight,
                        int x,
                        int dx,
                        const uint16_t* src_ptr,
                        uint8_t* dst_ptr) {
  int boxwidth, cnt, rem;
  uint32_t scaleval, sum, val;
  asm volatile(
      "srai.w           %[bw], %[dx], 16             \n"
      "mul.w            %[scaleval], %[bw], %[bh]    \n"
      "lu12i.w          %[val], 16                   \n"
      "div.wu           %[scaleval], %[val], %[scaleval] \n"
      "bstrpick.d       %[val], %[x], 31, 16         \n"
      "alsl.d           %[s], %[val], %[s], 1        \n"
      "1:                                            \n"
      "xvldi            $xr0, 0                      \n"
      "srai.w           %[cnt], %[bw], 4             \n"
      "2:                                            \n"
      "xvld             $xr1, %[s], 0                \n"
      "xvadd.h          $xr0, $xr0, $xr1             \n"
      "addi.d           %[s], %[s], 32               \n"
      "addi.w           %[cnt], %[cnt], -1           \n"
      "bnez             %[cnt], 2b                   \n"
      "xvpermi.d        $xr1, $xr0, 0x4e             \n"
      "vadd.h           $vr0, $vr0, $vr1             \n"
      "vbsrl.v          $vr1, $vr0, 8                \n"
      "vadd.h           $vr0, $vr0, $vr1             \n"
      "vbsrl.v          $vr1, $vr0, 4                \n"
      "vadd.h           $vr0, $vr0, $vr1             \n"
      "vbsrl.v          $vr1, $vr0, 2                \n"
      "vadd.h           $vr0, $vr0, $vr1             \n"
      "vpickve2gr.hu    %[sum], $vr0, 0              \n"
      "andi             %[rem], %[bw], 15            \n"
      "beqz             %[rem], 4f                   \n"
      "3:                                            \n"
      "ld.hu            %[val], %[s], 0              \n"
      "add.w            %[sum], %[sum], %[val]       \n"
      "addi.d           %[s], %[s], 2                \n"
      "addi.w           %[rem], %[rem], -1           \n"
      "bnez             %[rem], 3b                   \n"
      "4:                                            \n"
      "mul.w            %[sum], %[sum], %[scaleval]  \n"
      "srli.w           %[sum], %[sum], 16           \n"
      "st.b             %[sum], %[dst], 0            \n"
      "addi.d           %[dst], %[dst], 1            \n"
      "addi.w           %[w], %[w], -1               \n"
      "bnez             %[w], 1b                     \n"
      : [s] "+r"(src_ptr), [dst] "+r"(dst_ptr), [w] "+r"(dst_width),
        [bw] "=&r"(boxwidth), [cnt] "=&r"(cnt), [rem] "=&r"(rem),
        [scaleval] "=&r"(scaleval), [sum] "=&r"(sum), [val] "=&r"(val)
      : [bh] "r"(boxheight), [x] "r"(x), [dx] "r"(dx)
      : "memory", "$xr0", "$xr1");
}
#endif  // HAS_SCALEADDCOLS1_LASX

#ifdef HAS_SCALEADDCOLS2_LASX
void ScaleAddCols2_LASX(int dst_width,
                        int boxheight,
                        int x,
                        int dx,
                        const uint16_t* src_ptr,
                        uint8_t* dst_ptr) {
  int64_t minboxwidth, x64, dx64, ix, bw, cnt;
  const uint16_t* s;
  uint32_t sc0, sc1, sum, val;
  asm volatile(
      "bstrpick.d       %[x], %[xin], 31, 0          \n"
      "bstrpick.d       %[dx], %[dxin], 31, 0        \n"
      "srli.d           %[minbw], %[dx], 16          \n"
      "mul.w            %[cnt], %[minbw], %[bh]      \n"
      "lu12i.w          %[val], 16                   \n"
      "div.wu           %[sc0], %[val], %[cnt]       \n"
      "add.w            %[cnt], %[cnt], %[bh]        \n"
      "div.wu           %[sc1], %[val], %[cnt]       \n"
      "1:                                            \n"
      "srli.d           %[ix], %[x], 16              \n"
      "add.d            %[x], %[x], %[dx]            \n"
      "srli.d           %[bw], %[x], 16              \n"
      "sub.d            %[bw], %[bw], %[ix]          \n"
      "slli.d           %[s], %[ix], 1               \n"
      "add.d            %[s], %[src], %[s]           \n"
      "xvldi            $xr0, 0                      \n"
      "srli.d           %[cnt], %[bw], 4             \n"
      "2:                                            \n"
      "xvld             $xr1, %[s], 0                \n"
      "xvadd.h          $xr0, $xr0, $xr1             \n"
      "addi.d           %[s], %[s], 32               \n"
      "addi.d           %[cnt], %[cnt], -1           \n"
      "bnez             %[cnt], 2b                   \n"
      "xvpermi.d        $xr1, $xr0, 0x4e             \n"
      "vadd.h           $vr0, $vr0, $vr1             \n"
      "vbsrl.v          $vr1, $vr0, 8                \n"
      "vadd.h           $vr0, $vr0, $vr1             \n"
      "vbsrl.v          $vr1, $vr0, 4                \n"
      "vadd.h           $vr0, $vr0, $vr1             \n"
      "vbsrl.v          $vr1, $vr0, 2                \n"
      "vadd.h           $vr0, $vr0, $vr1             \n"
      "vpickve2gr.hu    %[sum], $vr0, 0              \n"
      "andi             %[cnt], %[bw], 15            \n"
      "beqz             %[cnt], 4f                   \n"
      "3:                                            \n"
      "ld.hu            %[val], %[s], 0              \n"
      "add.w            %[sum], %[sum], %[val]       \n"
      "addi.d           %[s], %[s], 2                \n"
      "addi.d           %[cnt], %[cnt], -1           \n"
      "bnez             %[cnt], 3b                   \n"
      "4:                                            \n"
      "sub.d            %[cnt], %[bw], %[minbw]      \n"
      "masknez          %[val], %[sc0], %[cnt]       \n"
      "maskeqz          %[cnt], %[sc1], %[cnt]       \n"
      "or               %[val], %[val], %[cnt]       \n"
      "mul.w            %[sum], %[sum], %[val]       \n"
      "srli.w           %[sum], %[sum], 16           \n"
      "st.b             %[sum], %[dst], 0            \n"
      "addi.d           %[dst], %[dst], 1            \n"
      "addi.w           %[w], %[w], -1               \n"
      "bnez             %[w], 1b                     \n"
      : [dst] "+r"(dst_ptr), [w] "+r"(dst_width), [x] "=&r"(x64),
        [dx] "=&r"(dx64), [minbw] "=&r"(minboxwidth), [sc0] "=&r"(sc0),
        [sc1] "=&r"(sc1), [ix] "=&r"(ix), [bw] "=&r"(bw), [cnt] "=&r"(cnt),
        [s] "=&r"(s), [sum] "=&r"(sum), [val] "=&r"(val)
      : [src] "r"(src_ptr), [bh] "r"(boxheight), [xin] "r"(x), [dxin] "r"(dx)
      : "memory", "$xr0", "$xr1");
}
#endif  // HAS_SCALEADDCOLS2_LASX

#ifdef HAS_SCALEADDCOLS1_16_LASX
void ScaleAddCols1_16_LASX(int dst_width,
                           int boxheight,
                           int x,
                           int dx,
                           const uint32_t* src_ptr,
                           uint16_t* dst_ptr) {
  int boxwidth = (dx >> 16) < 1 ? 1 : (dx >> 16);
  uint32_t scaleval = 65536u / (uint32_t)(boxwidth * boxheight);
  const uint32_t* s = src_ptr + (x >> 16);
  if (boxwidth == 3) {
    int cnt;
    uint32_t t0, t1, t2;
    asm volatile(
        "srai.w           %[cnt], %[w], 3              \n"
        "beqz             %[cnt], 2f                   \n"
        "vld              $vr6, %[shuf], 0             \n"
        "vld              $vr7, %[shuf], 16            \n"
        "vld              $vr8, %[shuf], 32            \n"
        "vld              $vr9, %[shuf], 48            \n"
        "vld              $vr10, %[shuf], 64           \n"
        "vld              $vr11, %[shuf], 80           \n"
        "xvpermi.d        $xr6, $xr6, 0x44             \n"
        "xvpermi.d        $xr7, $xr7, 0x44             \n"
        "xvpermi.d        $xr8, $xr8, 0x44             \n"
        "xvpermi.d        $xr9, $xr9, 0x44             \n"
        "xvpermi.d        $xr10, $xr10, 0x44           \n"
        "xvpermi.d        $xr11, $xr11, 0x44           \n"
        "xvreplgr2vr.w    $xr12, %[scaleval]           \n"

        "1:                                            \n"
        "vld              $vr0, %[s], 0                \n"
        "vld              $vr1, %[s], 16               \n"
        "vld              $vr2, %[s], 32               \n"
        "vld              $vr3, %[s], 48               \n"
        "vld              $vr4, %[s], 64               \n"
        "vld              $vr5, %[s], 80               \n"
        "addi.d           %[s], %[s], 96               \n"
        "xvpermi.q        $xr0, $xr3, 0x02             \n"
        "xvpermi.q        $xr1, $xr4, 0x02             \n"
        "xvpermi.q        $xr2, $xr5, 0x02             \n"
        "xvshuf.b         $xr3, $xr1, $xr0, $xr6       \n"
        "xvshuf.b         $xr4, $xr1, $xr0, $xr7       \n"
        "xvshuf.b         $xr5, $xr1, $xr0, $xr8       \n"
        "xvshuf.b         $xr3, $xr2, $xr3, $xr9       \n"
        "xvshuf.b         $xr4, $xr2, $xr4, $xr10      \n"
        "xvshuf.b         $xr5, $xr2, $xr5, $xr11      \n"
        "xvadd.w          $xr3, $xr3, $xr4             \n"
        "xvadd.w          $xr3, $xr3, $xr5             \n"
        "xvmul.w          $xr3, $xr3, $xr12            \n"
        "xvsrlni.h.w      $xr3, $xr3, 16               \n"
        "xvpermi.d        $xr3, $xr3, 0xd8             \n"
        "vst              $vr3, %[dst], 0              \n"
        "addi.d           %[dst], %[dst], 16           \n"
        "addi.w           %[cnt], %[cnt], -1           \n"
        "bnez             %[cnt], 1b                   \n"
        "andi             %[w], %[w], 7                \n"
        "beqz             %[w], 3f                     \n"

        "2:                                            \n"
        "ld.wu            %[t0], %[s], 0               \n"
        "ld.wu            %[t1], %[s], 4               \n"
        "ld.wu            %[t2], %[s], 8               \n"
        "addi.d           %[s], %[s], 12               \n"
        "add.w            %[t0], %[t0], %[t1]          \n"
        "add.w            %[t0], %[t0], %[t2]          \n"
        "mul.w            %[t0], %[t0], %[scaleval]    \n"
        "srli.w           %[t0], %[t0], 16             \n"
        "st.h             %[t0], %[dst], 0             \n"
        "addi.d           %[dst], %[dst], 2            \n"
        "addi.w           %[w], %[w], -1               \n"
        "bnez             %[w], 2b                     \n"

        "3:                                            \n"
        : [s] "+r"(s),                      // %[s]
          [dst] "+r"(dst_ptr),              // %[dst]
          [w] "+r"(dst_width),              // %[w]
          [cnt] "=&r"(cnt),                 // %[cnt]
          [t0] "=&r"(t0),                   // %[t0]
          [t1] "=&r"(t1),                   // %[t1]
          [t2] "=&r"(t2)                    // %[t2]
        : [scaleval] "r"(scaleval),         // %[scaleval]
          [shuf] "r"(kScaleUVAddCols3Shuf)  // %[shuf]
        : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5", "$xr6",
          "$xr7", "$xr8", "$xr9", "$xr10", "$xr11", "$xr12");
    return;
  }
  int cnt, rem;
  uint32_t sum, val;
  asm volatile(
      "1:                                              \n"
      "move             %[sum], $zero                  \n"
      "srai.w           %[cnt], %[bw], 3               \n"
      "beqz             %[cnt], 3f                     \n"
      "xvldi            $xr0, 0                        \n"

      "2:                                              \n"
      "xvld             $xr1, %[s], 0                  \n"
      "xvadd.w          $xr0, $xr0, $xr1               \n"
      "addi.d           %[s], %[s], 32                 \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 2b                     \n"

      "xvpermi.d        $xr1, $xr0, 0x4e               \n"
      "vadd.w           $vr0, $vr0, $vr1               \n"
      "vbsrl.v          $vr1, $vr0, 8                  \n"
      "vadd.w           $vr0, $vr0, $vr1               \n"
      "vbsrl.v          $vr1, $vr0, 4                  \n"
      "vadd.w           $vr0, $vr0, $vr1               \n"
      "vpickve2gr.wu    %[sum], $vr0, 0                \n"

      "3:                                              \n"
      "andi             %[rem], %[bw], 7               \n"
      "beqz             %[rem], 5f                     \n"

      "4:                                              \n"
      "ld.wu            %[val], %[s], 0                \n"
      "add.w            %[sum], %[sum], %[val]         \n"
      "addi.d           %[s], %[s], 4                  \n"
      "addi.w           %[rem], %[rem], -1             \n"
      "bnez             %[rem], 4b                     \n"

      "5:                                              \n"
      "mul.w            %[sum], %[sum], %[scaleval]    \n"
      "srli.w           %[sum], %[sum], 16             \n"
      "st.h             %[sum], %[dst], 0              \n"
      "addi.d           %[dst], %[dst], 2              \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"
      : [s] "+r"(s),              // %[s]
        [dst] "+r"(dst_ptr),      // %[dst]
        [w] "+r"(dst_width),      // %[w]
        [cnt] "=&r"(cnt),         // %[cnt]
        [rem] "=&r"(rem),         // %[rem]
        [sum] "=&r"(sum),         // %[sum]
        [val] "=&r"(val)          // %[val]
      : [bw] "r"(boxwidth),       // %[bw]
        [scaleval] "r"(scaleval)  // %[scaleval]
      : "memory", "$xr0", "$xr1");
}
#endif  // HAS_SCALEADDCOLS1_16_LASX

#ifdef HAS_SCALEADDCOLS2_16_LASX
void ScaleAddCols2_16_LASX(int dst_width,
                           int boxheight,
                           int x,
                           int dx,
                           const uint32_t* src_ptr,
                           uint16_t* dst_ptr) {
  int minboxwidth = dx >> 16;
  int w0 = minboxwidth < 1 ? 1 : minboxwidth;
  int w1 = (minboxwidth + 1) < 1 ? 1 : (minboxwidth + 1);
  uint32_t sc0 = 65536u / (uint32_t)(w0 * boxheight);
  uint32_t sc1 = 65536u / (uint32_t)(w1 * boxheight);
  int ix, bw, cnt;
  const uint32_t* s;
  uint32_t sum, val;
  asm volatile(
      "1:                                              \n"
      "srai.w           %[ix], %[x], 16                \n"
      "add.w            %[x], %[x], %[dx]              \n"
      "srai.w           %[bw], %[x], 16                \n"
      "sub.w            %[bw], %[bw], %[ix]            \n"
      "slti             %[cnt], %[bw], 1               \n"
      "masknez          %[bw], %[bw], %[cnt]           \n"
      "or               %[bw], %[bw], %[cnt]           \n"

      "slli.d           %[s], %[ix], 2                 \n"
      "add.d            %[s], %[src], %[s]             \n"
      "move             %[sum], $zero                  \n"
      "srai.w           %[cnt], %[bw], 3               \n"
      "beqz             %[cnt], 4f                     \n"
      "xvldi            $xr0, 0                        \n"

      "3:                                              \n"
      "xvld             $xr1, %[s], 0                  \n"
      "xvadd.w          $xr0, $xr0, $xr1               \n"
      "addi.d           %[s], %[s], 32                 \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 3b                     \n"

      "xvpermi.d        $xr1, $xr0, 0x4e               \n"
      "vadd.w           $vr0, $vr0, $vr1               \n"
      "vbsrl.v          $vr1, $vr0, 8                  \n"
      "vadd.w           $vr0, $vr0, $vr1               \n"
      "vbsrl.v          $vr1, $vr0, 4                  \n"
      "vadd.w           $vr0, $vr0, $vr1               \n"
      "vpickve2gr.wu    %[sum], $vr0, 0                \n"

      "4:                                              \n"
      "andi             %[cnt], %[bw], 7               \n"
      "beqz             %[cnt], 6f                     \n"

      "5:                                              \n"
      "ld.wu            %[val], %[s], 0                \n"
      "add.w            %[sum], %[sum], %[val]         \n"
      "addi.d           %[s], %[s], 4                  \n"
      "addi.w           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 5b                     \n"

      "6:                                              \n"
      "sub.w            %[cnt], %[bw], %[minbw]        \n"
      "masknez          %[val], %[sc0], %[cnt]         \n"
      "maskeqz          %[cnt], %[sc1], %[cnt]         \n"
      "or               %[val], %[val], %[cnt]         \n"

      "mul.w            %[sum], %[sum], %[val]         \n"
      "srli.w           %[sum], %[sum], 16             \n"
      "st.h             %[sum], %[dst], 0              \n"
      "addi.d           %[dst], %[dst], 2              \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"
      : [dst] "+r"(dst_ptr),       // %[dst]
        [w] "+r"(dst_width),       // %[w]
        [x] "+r"(x),               // %[x]
        [ix] "=&r"(ix),            // %[ix]
        [bw] "=&r"(bw),            // %[bw]
        [cnt] "=&r"(cnt),          // %[cnt]
        [s] "=&r"(s),              // %[s]
        [sum] "=&r"(sum),          // %[sum]
        [val] "=&r"(val)           // %[val]
      : [src] "r"(src_ptr),        // %[src]
        [dx] "r"(dx),              // %[dx]
        [minbw] "r"(minboxwidth),  // %[minbw]
        [sc0] "r"(sc0),            // %[sc0]
        [sc1] "r"(sc1)             // %[sc1]
      : "memory", "$xr0", "$xr1");
}
#endif  // HAS_SCALEADDCOLS2_16_LASX

#ifdef HAS_SCALEADDCOLS_LARGE_LASX
void ScaleAddCols_Large_LASX(int dst_width,
                             int boxheight,
                             int x,
                             int dx,
                             int channels,
                             const uint32_t* src_ptr,
                             uint8_t* dst_ptr) {
  assert(channels == 1 || channels == 2);
  uint64_t ux = (uint32_t)x;
  uint64_t udx = (uint32_t)dx;
  uint64_t bh = (uint64_t)(uint32_t)boxheight;
  if (channels == 1) {
    int64_t ix, bw, cnt;
    const uint32_t* s;
    uint64_t sum, area, val;
    asm volatile(
        "1:                                            \n"
        "srli.d           %[ix], %[ux], 16             \n"
        "add.d            %[ux], %[ux], %[udx]         \n"
        "srli.d           %[bw], %[ux], 16             \n"
        "sub.d            %[bw], %[bw], %[ix]          \n"
        "slti             %[cnt], %[bw], 1             \n"
        "masknez          %[bw], %[bw], %[cnt]         \n"
        "or               %[bw], %[bw], %[cnt]         \n"

        "slli.d           %[s], %[ix], 2               \n"
        "add.d            %[s], %[src], %[s]           \n"
        "move             %[sum], $zero                \n"
        "srli.d           %[cnt], %[bw], 3             \n"
        "beqz             %[cnt], 4f                   \n"
        "xvldi            $xr0, 0                      \n"

        "3:                                            \n"
        "xvld             $xr1, %[s], 0                \n"
        "xvhaddw.du.wu    $xr2, $xr1, $xr1             \n"
        "xvadd.d          $xr0, $xr0, $xr2             \n"
        "addi.d           %[s], %[s], 32               \n"
        "addi.d           %[cnt], %[cnt], -1           \n"
        "bnez             %[cnt], 3b                   \n"

        "xvpermi.d        $xr1, $xr0, 0x4e             \n"
        "vadd.d           $vr0, $vr0, $vr1             \n"
        "vpickve2gr.du    %[sum], $vr0, 0              \n"
        "vpickve2gr.du    %[val], $vr0, 1              \n"
        "add.d            %[sum], %[sum], %[val]       \n"

        "4:                                            \n"
        "andi             %[cnt], %[bw], 7             \n"
        "beqz             %[cnt], 6f                   \n"

        "5:                                            \n"
        "ld.wu            %[val], %[s], 0              \n"
        "add.d            %[sum], %[sum], %[val]       \n"
        "addi.d           %[s], %[s], 4                \n"
        "addi.d           %[cnt], %[cnt], -1           \n"
        "bnez             %[cnt], 5b                   \n"

        "6:                                            \n"
        "mul.d            %[area], %[bw], %[bh]        \n"
        "srli.d           %[val], %[area], 1           \n"
        "add.d            %[sum], %[sum], %[val]       \n"
        "div.du           %[sum], %[sum], %[area]      \n"
        "st.b             %[sum], %[dst], 0            \n"
        "addi.d           %[dst], %[dst], 1            \n"
        "addi.w           %[w], %[w], -1               \n"
        "bnez             %[w], 1b                     \n"
        : [dst] "+r"(dst_ptr),  // %[dst]
          [w] "+r"(dst_width),  // %[w]
          [ux] "+r"(ux),        // %[ux]
          [ix] "=&r"(ix),       // %[ix]
          [bw] "=&r"(bw),       // %[bw]
          [cnt] "=&r"(cnt),     // %[cnt]
          [s] "=&r"(s),         // %[s]
          [sum] "=&r"(sum),     // %[sum]
          [area] "=&r"(area),   // %[area]
          [val] "=&r"(val)      // %[val]
        : [src] "r"(src_ptr),   // %[src]
          [udx] "r"(udx),       // %[udx]
          [bh] "r"(bh)          // %[bh]
        : "memory", "$xr0", "$xr1", "$xr2");
  } else {
    int64_t ix, bw, cnt;
    const uint32_t* s;
    uint64_t sum0, sum1, area, val;
    asm volatile(
        "xvldi            $xr3, 0                      \n"

        "1:                                            \n"
        "srli.d           %[ix], %[ux], 16             \n"
        "add.d            %[ux], %[ux], %[udx]         \n"
        "srli.d           %[bw], %[ux], 16             \n"
        "sub.d            %[bw], %[bw], %[ix]          \n"
        "slti             %[cnt], %[bw], 1             \n"
        "masknez          %[bw], %[bw], %[cnt]         \n"
        "or               %[bw], %[bw], %[cnt]         \n"

        "slli.d           %[s], %[ix], 3               \n"
        "add.d            %[s], %[src], %[s]           \n"
        "move             %[sum0], $zero               \n"
        "move             %[sum1], $zero               \n"
        "srli.d           %[cnt], %[bw], 2             \n"
        "beqz             %[cnt], 4f                   \n"
        "xvldi            $xr0, 0                      \n"
        "xvldi            $xr1, 0                      \n"

        "3:                                            \n"
        "xvld             $xr2, %[s], 0                \n"
        "xvaddwev.d.wu    $xr4, $xr2, $xr3             \n"
        "xvaddwod.d.wu    $xr5, $xr2, $xr3             \n"
        "xvadd.d          $xr0, $xr0, $xr4             \n"
        "xvadd.d          $xr1, $xr1, $xr5             \n"
        "addi.d           %[s], %[s], 32               \n"
        "addi.d           %[cnt], %[cnt], -1           \n"
        "bnez             %[cnt], 3b                   \n"

        "xvpermi.d        $xr2, $xr0, 0x4e             \n"
        "vadd.d           $vr0, $vr0, $vr2             \n"
        "vpickve2gr.du    %[sum0], $vr0, 0             \n"
        "vpickve2gr.du    %[val], $vr0, 1              \n"
        "add.d            %[sum0], %[sum0], %[val]     \n"
        "xvpermi.d        $xr2, $xr1, 0x4e             \n"
        "vadd.d           $vr1, $vr1, $vr2             \n"
        "vpickve2gr.du    %[sum1], $vr1, 0             \n"
        "vpickve2gr.du    %[val], $vr1, 1              \n"
        "add.d            %[sum1], %[sum1], %[val]     \n"

        "4:                                            \n"
        "andi             %[cnt], %[bw], 3             \n"
        "beqz             %[cnt], 6f                   \n"

        "5:                                            \n"
        "ld.wu            %[val], %[s], 0              \n"
        "add.d            %[sum0], %[sum0], %[val]     \n"
        "ld.wu            %[val], %[s], 4              \n"
        "add.d            %[sum1], %[sum1], %[val]     \n"
        "addi.d           %[s], %[s], 8                \n"
        "addi.d           %[cnt], %[cnt], -1           \n"
        "bnez             %[cnt], 5b                   \n"

        "6:                                            \n"
        "mul.d            %[area], %[bw], %[bh]        \n"
        "srli.d           %[val], %[area], 1           \n"
        "add.d            %[sum0], %[sum0], %[val]     \n"
        "add.d            %[sum1], %[sum1], %[val]     \n"
        "div.du           %[sum0], %[sum0], %[area]    \n"
        "div.du           %[sum1], %[sum1], %[area]    \n"
        "st.b             %[sum0], %[dst], 0           \n"
        "st.b             %[sum1], %[dst], 1           \n"
        "addi.d           %[dst], %[dst], 2            \n"
        "addi.w           %[w], %[w], -1               \n"
        "bnez             %[w], 1b                     \n"
        : [dst] "+r"(dst_ptr),  // %[dst]
          [w] "+r"(dst_width),  // %[w]
          [ux] "+r"(ux),        // %[ux]
          [ix] "=&r"(ix),       // %[ix]
          [bw] "=&r"(bw),       // %[bw]
          [cnt] "=&r"(cnt),     // %[cnt]
          [s] "=&r"(s),         // %[s]
          [sum0] "=&r"(sum0),   // %[sum0]
          [sum1] "=&r"(sum1),   // %[sum1]
          [area] "=&r"(area),   // %[area]
          [val] "=&r"(val)      // %[val]
        : [src] "r"(src_ptr),   // %[src]
          [udx] "r"(udx),       // %[udx]
          [bh] "r"(bh)          // %[bh]
        : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5");
  }
}
#endif  // HAS_SCALEADDCOLS_LARGE_LASX

#ifdef HAS_SCALEADDCOLS_LARGE_16_LASX
void ScaleAddCols_Large_16_LASX(int dst_width,
                                int boxheight,
                                int x,
                                int dx,
                                int channels,
                                const uint32_t* src_ptr,
                                uint16_t* dst_ptr) {
  assert(channels == 1 || channels == 2);
  uint64_t ux = (uint32_t)x;
  uint64_t udx = (uint32_t)dx;
  uint64_t bh = (uint64_t)(uint32_t)boxheight;
  if (channels == 1) {
    int64_t ix, bw, cnt;
    const uint32_t* s;
    uint64_t sum, area, val;
    asm volatile(
        "1:                                            \n"
        "srli.d           %[ix], %[ux], 16             \n"
        "add.d            %[ux], %[ux], %[udx]         \n"
        "srli.d           %[bw], %[ux], 16             \n"
        "sub.d            %[bw], %[bw], %[ix]          \n"
        "slti             %[cnt], %[bw], 1             \n"
        "masknez          %[bw], %[bw], %[cnt]         \n"
        "or               %[bw], %[bw], %[cnt]         \n"

        "slli.d           %[s], %[ix], 2               \n"
        "add.d            %[s], %[src], %[s]           \n"
        "move             %[sum], $zero                \n"
        "srli.d           %[cnt], %[bw], 3             \n"
        "beqz             %[cnt], 4f                   \n"
        "xvldi            $xr0, 0                      \n"

        "3:                                            \n"
        "xvld             $xr1, %[s], 0                \n"
        "xvhaddw.du.wu    $xr2, $xr1, $xr1             \n"
        "xvadd.d          $xr0, $xr0, $xr2             \n"
        "addi.d           %[s], %[s], 32               \n"
        "addi.d           %[cnt], %[cnt], -1           \n"
        "bnez             %[cnt], 3b                   \n"

        "xvpermi.d        $xr1, $xr0, 0x4e             \n"
        "vadd.d           $vr0, $vr0, $vr1             \n"
        "vpickve2gr.du    %[sum], $vr0, 0              \n"
        "vpickve2gr.du    %[val], $vr0, 1              \n"
        "add.d            %[sum], %[sum], %[val]       \n"

        "4:                                            \n"
        "andi             %[cnt], %[bw], 7             \n"
        "beqz             %[cnt], 6f                   \n"

        "5:                                            \n"
        "ld.wu            %[val], %[s], 0              \n"
        "add.d            %[sum], %[sum], %[val]       \n"
        "addi.d           %[s], %[s], 4                \n"
        "addi.d           %[cnt], %[cnt], -1           \n"
        "bnez             %[cnt], 5b                   \n"

        "6:                                            \n"
        "mul.d            %[area], %[bw], %[bh]        \n"
        "srli.d           %[val], %[area], 1           \n"
        "add.d            %[sum], %[sum], %[val]       \n"
        "div.du           %[sum], %[sum], %[area]      \n"
        "st.h             %[sum], %[dst], 0            \n"
        "addi.d           %[dst], %[dst], 2            \n"
        "addi.w           %[w], %[w], -1               \n"
        "bnez             %[w], 1b                     \n"
        : [dst] "+r"(dst_ptr),  // %[dst]
          [w] "+r"(dst_width),  // %[w]
          [ux] "+r"(ux),        // %[ux]
          [ix] "=&r"(ix),       // %[ix]
          [bw] "=&r"(bw),       // %[bw]
          [cnt] "=&r"(cnt),     // %[cnt]
          [s] "=&r"(s),         // %[s]
          [sum] "=&r"(sum),     // %[sum]
          [area] "=&r"(area),   // %[area]
          [val] "=&r"(val)      // %[val]
        : [src] "r"(src_ptr),   // %[src]
          [udx] "r"(udx),       // %[udx]
          [bh] "r"(bh)          // %[bh]
        : "memory", "$xr0", "$xr1", "$xr2");
  } else {
    int64_t ix, bw, cnt;
    const uint32_t* s;
    uint64_t sum0, sum1, area, val;
    asm volatile(
        "xvldi            $xr3, 0                      \n"

        "1:                                            \n"
        "srli.d           %[ix], %[ux], 16             \n"
        "add.d            %[ux], %[ux], %[udx]         \n"
        "srli.d           %[bw], %[ux], 16             \n"
        "sub.d            %[bw], %[bw], %[ix]          \n"
        "slti             %[cnt], %[bw], 1             \n"
        "masknez          %[bw], %[bw], %[cnt]         \n"
        "or               %[bw], %[bw], %[cnt]         \n"

        "slli.d           %[s], %[ix], 3               \n"
        "add.d            %[s], %[src], %[s]           \n"
        "move             %[sum0], $zero               \n"
        "move             %[sum1], $zero               \n"
        "srli.d           %[cnt], %[bw], 2             \n"
        "beqz             %[cnt], 4f                   \n"
        "xvldi            $xr0, 0                      \n"
        "xvldi            $xr1, 0                      \n"

        "3:                                            \n"
        "xvld             $xr2, %[s], 0                \n"
        "xvaddwev.d.wu    $xr4, $xr2, $xr3             \n"
        "xvaddwod.d.wu    $xr5, $xr2, $xr3             \n"
        "xvadd.d          $xr0, $xr0, $xr4             \n"
        "xvadd.d          $xr1, $xr1, $xr5             \n"
        "addi.d           %[s], %[s], 32               \n"
        "addi.d           %[cnt], %[cnt], -1           \n"
        "bnez             %[cnt], 3b                   \n"

        "xvpermi.d        $xr2, $xr0, 0x4e             \n"
        "vadd.d           $vr0, $vr0, $vr2             \n"
        "vpickve2gr.du    %[sum0], $vr0, 0             \n"
        "vpickve2gr.du    %[val], $vr0, 1              \n"
        "add.d            %[sum0], %[sum0], %[val]     \n"
        "xvpermi.d        $xr2, $xr1, 0x4e             \n"
        "vadd.d           $vr1, $vr1, $vr2             \n"
        "vpickve2gr.du    %[sum1], $vr1, 0             \n"
        "vpickve2gr.du    %[val], $vr1, 1              \n"
        "add.d            %[sum1], %[sum1], %[val]     \n"

        "4:                                            \n"
        "andi             %[cnt], %[bw], 3             \n"
        "beqz             %[cnt], 6f                   \n"

        "5:                                            \n"
        "ld.wu            %[val], %[s], 0              \n"
        "add.d            %[sum0], %[sum0], %[val]     \n"
        "ld.wu            %[val], %[s], 4              \n"
        "add.d            %[sum1], %[sum1], %[val]     \n"
        "addi.d           %[s], %[s], 8                \n"
        "addi.d           %[cnt], %[cnt], -1           \n"
        "bnez             %[cnt], 5b                   \n"

        "6:                                            \n"
        "mul.d            %[area], %[bw], %[bh]        \n"
        "srli.d           %[val], %[area], 1           \n"
        "add.d            %[sum0], %[sum0], %[val]     \n"
        "add.d            %[sum1], %[sum1], %[val]     \n"
        "div.du           %[sum0], %[sum0], %[area]    \n"
        "div.du           %[sum1], %[sum1], %[area]    \n"
        "st.h             %[sum0], %[dst], 0           \n"
        "st.h             %[sum1], %[dst], 2           \n"
        "addi.d           %[dst], %[dst], 4            \n"
        "addi.w           %[w], %[w], -1               \n"
        "bnez             %[w], 1b                     \n"
        : [dst] "+r"(dst_ptr),  // %[dst]
          [w] "+r"(dst_width),  // %[w]
          [ux] "+r"(ux),        // %[ux]
          [ix] "=&r"(ix),       // %[ix]
          [bw] "=&r"(bw),       // %[bw]
          [cnt] "=&r"(cnt),     // %[cnt]
          [s] "=&r"(s),         // %[s]
          [sum0] "=&r"(sum0),   // %[sum0]
          [sum1] "=&r"(sum1),   // %[sum1]
          [area] "=&r"(area),   // %[area]
          [val] "=&r"(val)      // %[val]
        : [src] "r"(src_ptr),   // %[src]
          [udx] "r"(udx),       // %[udx]
          [bh] "r"(bh)          // %[bh]
        : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5");
  }
}
#endif  // HAS_SCALEADDCOLS_LARGE_16_LASX

#ifdef HAS_SCALEARGBROWDOWN4BOX_LSX
void ScaleARGBRowDown4Box_LSX(const uint8_t* src_argb,
                              ptrdiff_t src_stride,
                              uint8_t* dst_argb,
                              int dst_width) {
  const uint8_t* p1 = src_argb + src_stride;
  const uint8_t* p2 = p1 + src_stride;
  const uint8_t* p3 = p2 + src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 2                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      // Accumulate 4 rows vertically per 16B chunk, then fold horizontally once.
      "vld              $vr0, %[p0], 0                 \n"
      "vld              $vr1, %[p1], 0                 \n"
      "vld              $vr2, %[p2], 0                 \n"
      "vld              $vr3, %[p3], 0                 \n"
      "vaddwev.h.bu     $vr8, $vr0, $vr1               \n"
      "vaddwod.h.bu     $vr9, $vr0, $vr1               \n"
      "vaddwev.h.bu     $vr4, $vr2, $vr3               \n"
      "vaddwod.h.bu     $vr5, $vr2, $vr3               \n"
      "vadd.h           $vr8, $vr8, $vr4               \n"
      "vadd.h           $vr9, $vr9, $vr5               \n"
      "vld              $vr0, %[p0], 16                \n"
      "vld              $vr1, %[p1], 16                \n"
      "vld              $vr2, %[p2], 16                \n"
      "vld              $vr3, %[p3], 16                \n"
      "vaddwev.h.bu     $vr10, $vr0, $vr1              \n"
      "vaddwod.h.bu     $vr11, $vr0, $vr1              \n"
      "vaddwev.h.bu     $vr4, $vr2, $vr3               \n"
      "vaddwod.h.bu     $vr5, $vr2, $vr3               \n"
      "vadd.h           $vr10, $vr10, $vr4             \n"
      "vadd.h           $vr11, $vr11, $vr5             \n"
      "vld              $vr0, %[p0], 32                \n"
      "vld              $vr1, %[p1], 32                \n"
      "vld              $vr2, %[p2], 32                \n"
      "vld              $vr3, %[p3], 32                \n"
      "vaddwev.h.bu     $vr12, $vr0, $vr1              \n"
      "vaddwod.h.bu     $vr13, $vr0, $vr1              \n"
      "vaddwev.h.bu     $vr4, $vr2, $vr3               \n"
      "vaddwod.h.bu     $vr5, $vr2, $vr3               \n"
      "vadd.h           $vr12, $vr12, $vr4             \n"
      "vadd.h           $vr13, $vr13, $vr5             \n"
      "vld              $vr0, %[p0], 48                \n"
      "vld              $vr1, %[p1], 48                \n"
      "vld              $vr2, %[p2], 48                \n"
      "vld              $vr3, %[p3], 48                \n"
      "vaddwev.h.bu     $vr14, $vr0, $vr1              \n"
      "vaddwod.h.bu     $vr15, $vr0, $vr1              \n"
      "vaddwev.h.bu     $vr4, $vr2, $vr3               \n"
      "vaddwod.h.bu     $vr5, $vr2, $vr3               \n"
      "vadd.h           $vr14, $vr14, $vr4             \n"
      "vadd.h           $vr15, $vr15, $vr5             \n"
      // Fold BR ($vr8,$vr10,$vr12,$vr14) -> $vr8
      "vpickev.w        $vr0, $vr10, $vr8              \n"
      "vpickod.w        $vr1, $vr10, $vr8              \n"
      "vadd.h           $vr0, $vr0, $vr1               \n"
      "vpickev.w        $vr2, $vr14, $vr12             \n"
      "vpickod.w        $vr3, $vr14, $vr12             \n"
      "vadd.h           $vr2, $vr2, $vr3               \n"
      "vpickev.w        $vr4, $vr2, $vr0               \n"
      "vpickod.w        $vr5, $vr2, $vr0               \n"
      "vadd.h           $vr8, $vr4, $vr5               \n"
      // Fold GA ($vr9,$vr11,$vr13,$vr15) -> $vr9
      "vpickev.w        $vr0, $vr11, $vr9              \n"
      "vpickod.w        $vr1, $vr11, $vr9              \n"
      "vadd.h           $vr0, $vr0, $vr1               \n"
      "vpickev.w        $vr2, $vr15, $vr13             \n"
      "vpickod.w        $vr3, $vr15, $vr13             \n"
      "vadd.h           $vr2, $vr2, $vr3               \n"
      "vpickev.w        $vr4, $vr2, $vr0               \n"
      "vpickod.w        $vr5, $vr2, $vr0               \n"
      "vadd.h           $vr9, $vr4, $vr5               \n"
      "vsrlri.h         $vr8, $vr8, 4                  \n"
      "vsrlri.h         $vr9, $vr9, 4                  \n"
      "vpackev.b        $vr8, $vr9, $vr8               \n"
      "vst              $vr8, %[dst], 0                \n"
      "addi.d           %[p0], %[p0], 64               \n"
      "addi.d           %[p1], %[p1], 64               \n"
      "addi.d           %[p2], %[p2], 64               \n"
      "addi.d           %[p3], %[p3], 64               \n"
      "addi.d           %[dst], %[dst], 16             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [p0] "+r"(src_argb), [p1] "+r"(p1), [p2] "+r"(p2), [p3] "+r"(p3),
        [dst] "+r"(dst_argb), [w] "+r"(dst_width)
      :
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5", "$vr8",
        "$vr9", "$vr10", "$vr11", "$vr12", "$vr13", "$vr14", "$vr15");
}
#endif  // HAS_SCALEARGBROWDOWN4BOX_LSX

#ifdef HAS_SCALEUVROWDOWN4BOX_LSX
void ScaleUVRowDown4Box_LSX(const uint8_t* src_uv,
                            ptrdiff_t src_stride,
                            uint8_t* dst_uv,
                            int dst_width) {
  const uint8_t* p1 = src_uv + src_stride;
  const uint8_t* p2 = p1 + src_stride;
  const uint8_t* p3 = p2 + src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 3                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      // Accumulate 4 rows vertically per 16B chunk, then fold horizontally once.
      "vld              $vr0, %[p0], 0                 \n"
      "vld              $vr1, %[p1], 0                 \n"
      "vld              $vr2, %[p2], 0                 \n"
      "vld              $vr3, %[p3], 0                 \n"
      "vaddwev.h.bu     $vr8, $vr0, $vr1               \n"
      "vaddwod.h.bu     $vr9, $vr0, $vr1               \n"
      "vaddwev.h.bu     $vr4, $vr2, $vr3               \n"
      "vaddwod.h.bu     $vr5, $vr2, $vr3               \n"
      "vadd.h           $vr8, $vr8, $vr4               \n"
      "vadd.h           $vr9, $vr9, $vr5               \n"
      "vld              $vr0, %[p0], 16                \n"
      "vld              $vr1, %[p1], 16                \n"
      "vld              $vr2, %[p2], 16                \n"
      "vld              $vr3, %[p3], 16                \n"
      "vaddwev.h.bu     $vr10, $vr0, $vr1              \n"
      "vaddwod.h.bu     $vr11, $vr0, $vr1              \n"
      "vaddwev.h.bu     $vr4, $vr2, $vr3               \n"
      "vaddwod.h.bu     $vr5, $vr2, $vr3               \n"
      "vadd.h           $vr10, $vr10, $vr4             \n"
      "vadd.h           $vr11, $vr11, $vr5             \n"
      "vld              $vr0, %[p0], 32                \n"
      "vld              $vr1, %[p1], 32                \n"
      "vld              $vr2, %[p2], 32                \n"
      "vld              $vr3, %[p3], 32                \n"
      "vaddwev.h.bu     $vr12, $vr0, $vr1              \n"
      "vaddwod.h.bu     $vr13, $vr0, $vr1              \n"
      "vaddwev.h.bu     $vr4, $vr2, $vr3               \n"
      "vaddwod.h.bu     $vr5, $vr2, $vr3               \n"
      "vadd.h           $vr12, $vr12, $vr4             \n"
      "vadd.h           $vr13, $vr13, $vr5             \n"
      "vld              $vr0, %[p0], 48                \n"
      "vld              $vr1, %[p1], 48                \n"
      "vld              $vr2, %[p2], 48                \n"
      "vld              $vr3, %[p3], 48                \n"
      "vaddwev.h.bu     $vr14, $vr0, $vr1              \n"
      "vaddwod.h.bu     $vr15, $vr0, $vr1              \n"
      "vaddwev.h.bu     $vr4, $vr2, $vr3               \n"
      "vaddwod.h.bu     $vr5, $vr2, $vr3               \n"
      "vadd.h           $vr14, $vr14, $vr4             \n"
      "vadd.h           $vr15, $vr15, $vr5             \n"
      // Fold U ($vr8,$vr10,$vr12,$vr14) -> $vr8
      "vpickev.h        $vr0, $vr10, $vr8              \n"
      "vpickod.h        $vr1, $vr10, $vr8              \n"
      "vadd.h           $vr0, $vr0, $vr1               \n"
      "vpickev.h        $vr2, $vr14, $vr12             \n"
      "vpickod.h        $vr3, $vr14, $vr12             \n"
      "vadd.h           $vr2, $vr2, $vr3               \n"
      "vpickev.h        $vr4, $vr2, $vr0               \n"
      "vpickod.h        $vr5, $vr2, $vr0               \n"
      "vadd.h           $vr8, $vr4, $vr5               \n"
      // Fold V ($vr9,$vr11,$vr13,$vr15) -> $vr9
      "vpickev.h        $vr0, $vr11, $vr9              \n"
      "vpickod.h        $vr1, $vr11, $vr9              \n"
      "vadd.h           $vr0, $vr0, $vr1               \n"
      "vpickev.h        $vr2, $vr15, $vr13             \n"
      "vpickod.h        $vr3, $vr15, $vr13             \n"
      "vadd.h           $vr2, $vr2, $vr3               \n"
      "vpickev.h        $vr4, $vr2, $vr0               \n"
      "vpickod.h        $vr5, $vr2, $vr0               \n"
      "vadd.h           $vr9, $vr4, $vr5               \n"
      "vsrlri.h         $vr8, $vr8, 4                  \n"
      "vsrlri.h         $vr9, $vr9, 4                  \n"
      "vpackev.b        $vr8, $vr9, $vr8               \n"
      "vst              $vr8, %[dst], 0                \n"
      "addi.d           %[p0], %[p0], 64               \n"
      "addi.d           %[p1], %[p1], 64               \n"
      "addi.d           %[p2], %[p2], 64               \n"
      "addi.d           %[p3], %[p3], 64               \n"
      "addi.d           %[dst], %[dst], 16             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [p0] "+r"(src_uv), [p1] "+r"(p1), [p2] "+r"(p2), [p3] "+r"(p3),
        [dst] "+r"(dst_uv), [w] "+r"(dst_width)
      :
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5", "$vr8",
        "$vr9", "$vr10", "$vr11", "$vr12", "$vr13", "$vr14", "$vr15");
}
#endif  // HAS_SCALEUVROWDOWN4BOX_LSX

#ifdef HAS_SCALEUVROWDOWN4BOX_16_LSX
void ScaleUVRowDown4Box_16_LSX(const uint16_t* src_uv,
                               ptrdiff_t src_stride,
                               uint16_t* dst_uv,
                               int dst_width) {
  const uint16_t* p1 = src_uv + src_stride;
  const uint16_t* p2 = p1 + src_stride;
  const uint16_t* p3 = p2 + src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 2                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      // Accumulate 4 rows vertically per 16B chunk, then fold horizontally once.
      "vld              $vr0, %[p0], 0                 \n"
      "vld              $vr1, %[p1], 0                 \n"
      "vld              $vr2, %[p2], 0                 \n"
      "vld              $vr3, %[p3], 0                 \n"
      "vaddwev.w.hu     $vr8, $vr0, $vr1               \n"
      "vaddwod.w.hu     $vr9, $vr0, $vr1               \n"
      "vaddwev.w.hu     $vr4, $vr2, $vr3               \n"
      "vaddwod.w.hu     $vr5, $vr2, $vr3               \n"
      "vadd.w           $vr8, $vr8, $vr4               \n"
      "vadd.w           $vr9, $vr9, $vr5               \n"
      "vld              $vr0, %[p0], 16                \n"
      "vld              $vr1, %[p1], 16                \n"
      "vld              $vr2, %[p2], 16                \n"
      "vld              $vr3, %[p3], 16                \n"
      "vaddwev.w.hu     $vr10, $vr0, $vr1              \n"
      "vaddwod.w.hu     $vr11, $vr0, $vr1              \n"
      "vaddwev.w.hu     $vr4, $vr2, $vr3               \n"
      "vaddwod.w.hu     $vr5, $vr2, $vr3               \n"
      "vadd.w           $vr10, $vr10, $vr4             \n"
      "vadd.w           $vr11, $vr11, $vr5             \n"
      "vld              $vr0, %[p0], 32                \n"
      "vld              $vr1, %[p1], 32                \n"
      "vld              $vr2, %[p2], 32                \n"
      "vld              $vr3, %[p3], 32                \n"
      "vaddwev.w.hu     $vr12, $vr0, $vr1              \n"
      "vaddwod.w.hu     $vr13, $vr0, $vr1              \n"
      "vaddwev.w.hu     $vr4, $vr2, $vr3               \n"
      "vaddwod.w.hu     $vr5, $vr2, $vr3               \n"
      "vadd.w           $vr12, $vr12, $vr4             \n"
      "vadd.w           $vr13, $vr13, $vr5             \n"
      "vld              $vr0, %[p0], 48                \n"
      "vld              $vr1, %[p1], 48                \n"
      "vld              $vr2, %[p2], 48                \n"
      "vld              $vr3, %[p3], 48                \n"
      "vaddwev.w.hu     $vr14, $vr0, $vr1              \n"
      "vaddwod.w.hu     $vr15, $vr0, $vr1              \n"
      "vaddwev.w.hu     $vr4, $vr2, $vr3               \n"
      "vaddwod.w.hu     $vr5, $vr2, $vr3               \n"
      "vadd.w           $vr14, $vr14, $vr4             \n"
      "vadd.w           $vr15, $vr15, $vr5             \n"
      // Fold U ($vr8,$vr10,$vr12,$vr14) -> $vr8
      "vpickev.w        $vr0, $vr10, $vr8              \n"
      "vpickod.w        $vr1, $vr10, $vr8              \n"
      "vadd.w           $vr0, $vr0, $vr1               \n"
      "vpickev.w        $vr2, $vr14, $vr12             \n"
      "vpickod.w        $vr3, $vr14, $vr12             \n"
      "vadd.w           $vr2, $vr2, $vr3               \n"
      "vpickev.w        $vr4, $vr2, $vr0               \n"
      "vpickod.w        $vr5, $vr2, $vr0               \n"
      "vadd.w           $vr8, $vr4, $vr5               \n"
      // Fold V ($vr9,$vr11,$vr13,$vr15) -> $vr9
      "vpickev.w        $vr0, $vr11, $vr9              \n"
      "vpickod.w        $vr1, $vr11, $vr9              \n"
      "vadd.w           $vr0, $vr0, $vr1               \n"
      "vpickev.w        $vr2, $vr15, $vr13             \n"
      "vpickod.w        $vr3, $vr15, $vr13             \n"
      "vadd.w           $vr2, $vr2, $vr3               \n"
      "vpickev.w        $vr4, $vr2, $vr0               \n"
      "vpickod.w        $vr5, $vr2, $vr0               \n"
      "vadd.w           $vr9, $vr4, $vr5               \n"
      "vsrlri.w         $vr8, $vr8, 4                  \n"
      "vsrlri.w         $vr9, $vr9, 4                  \n"
      "vpackev.h        $vr8, $vr9, $vr8               \n"
      "vst              $vr8, %[dst], 0                \n"
      "addi.d           %[p0], %[p0], 64               \n"
      "addi.d           %[p1], %[p1], 64               \n"
      "addi.d           %[p2], %[p2], 64               \n"
      "addi.d           %[p3], %[p3], 64               \n"
      "addi.d           %[dst], %[dst], 16             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [p0] "+r"(src_uv), [p1] "+r"(p1), [p2] "+r"(p2), [p3] "+r"(p3),
        [dst] "+r"(dst_uv), [w] "+r"(dst_width)
      :
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5", "$vr8",
        "$vr9", "$vr10", "$vr11", "$vr12", "$vr13", "$vr14", "$vr15");
}
#endif  // HAS_SCALEUVROWDOWN4BOX_16_LSX

#ifdef HAS_SCALEARGBROWDOWN4BOX_LASX
void ScaleARGBRowDown4Box_LASX(const uint8_t* src_argb,
                               ptrdiff_t src_stride,
                               uint8_t* dst_argb,
                               int dst_width) {
  const uint8_t* p1 = src_argb + src_stride;
  const uint8_t* p2 = p1 + src_stride;
  const uint8_t* p3 = p2 + src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 3                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      // Accumulate 4 rows vertically per 32B chunk, then fold horizontally once.
      "xvld             $xr0, %[p0], 0                 \n"
      "xvld             $xr1, %[p1], 0                 \n"
      "xvld             $xr2, %[p2], 0                 \n"
      "xvld             $xr3, %[p3], 0                 \n"
      "xvaddwev.h.bu    $xr8, $xr0, $xr1               \n"
      "xvaddwod.h.bu    $xr9, $xr0, $xr1               \n"
      "xvaddwev.h.bu    $xr4, $xr2, $xr3               \n"
      "xvaddwod.h.bu    $xr5, $xr2, $xr3               \n"
      "xvadd.h          $xr8, $xr8, $xr4               \n"
      "xvadd.h          $xr9, $xr9, $xr5               \n"
      "xvld             $xr0, %[p0], 32                \n"
      "xvld             $xr1, %[p1], 32                \n"
      "xvld             $xr2, %[p2], 32                \n"
      "xvld             $xr3, %[p3], 32                \n"
      "xvaddwev.h.bu    $xr10, $xr0, $xr1              \n"
      "xvaddwod.h.bu    $xr11, $xr0, $xr1              \n"
      "xvaddwev.h.bu    $xr4, $xr2, $xr3               \n"
      "xvaddwod.h.bu    $xr5, $xr2, $xr3               \n"
      "xvadd.h          $xr10, $xr10, $xr4             \n"
      "xvadd.h          $xr11, $xr11, $xr5             \n"
      "xvld             $xr0, %[p0], 64                \n"
      "xvld             $xr1, %[p1], 64                \n"
      "xvld             $xr2, %[p2], 64                \n"
      "xvld             $xr3, %[p3], 64                \n"
      "xvaddwev.h.bu    $xr12, $xr0, $xr1              \n"
      "xvaddwod.h.bu    $xr13, $xr0, $xr1              \n"
      "xvaddwev.h.bu    $xr4, $xr2, $xr3               \n"
      "xvaddwod.h.bu    $xr5, $xr2, $xr3               \n"
      "xvadd.h          $xr12, $xr12, $xr4             \n"
      "xvadd.h          $xr13, $xr13, $xr5             \n"
      "xvld             $xr0, %[p0], 96                \n"
      "xvld             $xr1, %[p1], 96                \n"
      "xvld             $xr2, %[p2], 96                \n"
      "xvld             $xr3, %[p3], 96                \n"
      "xvaddwev.h.bu    $xr14, $xr0, $xr1              \n"
      "xvaddwod.h.bu    $xr15, $xr0, $xr1              \n"
      "xvaddwev.h.bu    $xr4, $xr2, $xr3               \n"
      "xvaddwod.h.bu    $xr5, $xr2, $xr3               \n"
      "xvadd.h          $xr14, $xr14, $xr4             \n"
      "xvadd.h          $xr15, $xr15, $xr5             \n"
      // Fold BR ($xr8,$xr10,$xr12,$xr14) -> $xr8
      "xvpickev.w       $xr0, $xr10, $xr8              \n"
      "xvpickod.w       $xr1, $xr10, $xr8              \n"
      "xvadd.h          $xr0, $xr0, $xr1               \n"
      "xvpickev.w       $xr2, $xr14, $xr12             \n"
      "xvpickod.w       $xr3, $xr14, $xr12             \n"
      "xvadd.h          $xr2, $xr2, $xr3               \n"
      "xvpickev.w       $xr4, $xr2, $xr0               \n"
      "xvpickod.w       $xr5, $xr2, $xr0               \n"
      "xvadd.h          $xr8, $xr4, $xr5               \n"
      // Fold GA ($xr9,$xr11,$xr13,$xr15) -> $xr9
      "xvpickev.w       $xr0, $xr11, $xr9              \n"
      "xvpickod.w       $xr1, $xr11, $xr9              \n"
      "xvadd.h          $xr0, $xr0, $xr1               \n"
      "xvpickev.w       $xr2, $xr15, $xr13             \n"
      "xvpickod.w       $xr3, $xr15, $xr13             \n"
      "xvadd.h          $xr2, $xr2, $xr3               \n"
      "xvpickev.w       $xr4, $xr2, $xr0               \n"
      "xvpickod.w       $xr5, $xr2, $xr0               \n"
      "xvadd.h          $xr9, $xr4, $xr5               \n"
      "xvsrlri.h        $xr8, $xr8, 4                  \n"
      "xvsrlri.h        $xr9, $xr9, 4                  \n"
      "xvpackev.b       $xr8, $xr9, $xr8               \n"
      "xvpermi.d        $xr8, $xr8, 0xd8               \n"
      "xvshuf4i.w       $xr8, $xr8, 0xd8               \n"
      "xvst             $xr8, %[dst], 0                \n"
      "addi.d           %[p0], %[p0], 128              \n"
      "addi.d           %[p1], %[p1], 128              \n"
      "addi.d           %[p2], %[p2], 128              \n"
      "addi.d           %[p3], %[p3], 128              \n"
      "addi.d           %[dst], %[dst], 32             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [p0] "+r"(src_argb), [p1] "+r"(p1), [p2] "+r"(p2), [p3] "+r"(p3),
        [dst] "+r"(dst_argb), [w] "+r"(dst_width)
      :
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5", "$xr8",
        "$xr9", "$xr10", "$xr11", "$xr12", "$xr13", "$xr14", "$xr15");
}
#endif  // HAS_SCALEARGBROWDOWN4BOX_LASX

#ifdef HAS_SCALEUVROWDOWN4BOX_LASX
void ScaleUVRowDown4Box_LASX(const uint8_t* src_uv,
                             ptrdiff_t src_stride,
                             uint8_t* dst_uv,
                             int dst_width) {
  const uint8_t* p1 = src_uv + src_stride;
  const uint8_t* p2 = p1 + src_stride;
  const uint8_t* p3 = p2 + src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 4                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      // Accumulate 4 rows vertically per 32B chunk, then fold horizontally once.
      "xvld             $xr0, %[p0], 0                 \n"
      "xvld             $xr1, %[p1], 0                 \n"
      "xvld             $xr2, %[p2], 0                 \n"
      "xvld             $xr3, %[p3], 0                 \n"
      "xvaddwev.h.bu    $xr8, $xr0, $xr1               \n"
      "xvaddwod.h.bu    $xr9, $xr0, $xr1               \n"
      "xvaddwev.h.bu    $xr4, $xr2, $xr3               \n"
      "xvaddwod.h.bu    $xr5, $xr2, $xr3               \n"
      "xvadd.h          $xr8, $xr8, $xr4               \n"
      "xvadd.h          $xr9, $xr9, $xr5               \n"
      "xvld             $xr0, %[p0], 32                \n"
      "xvld             $xr1, %[p1], 32                \n"
      "xvld             $xr2, %[p2], 32                \n"
      "xvld             $xr3, %[p3], 32                \n"
      "xvaddwev.h.bu    $xr10, $xr0, $xr1              \n"
      "xvaddwod.h.bu    $xr11, $xr0, $xr1              \n"
      "xvaddwev.h.bu    $xr4, $xr2, $xr3               \n"
      "xvaddwod.h.bu    $xr5, $xr2, $xr3               \n"
      "xvadd.h          $xr10, $xr10, $xr4             \n"
      "xvadd.h          $xr11, $xr11, $xr5             \n"
      "xvld             $xr0, %[p0], 64                \n"
      "xvld             $xr1, %[p1], 64                \n"
      "xvld             $xr2, %[p2], 64                \n"
      "xvld             $xr3, %[p3], 64                \n"
      "xvaddwev.h.bu    $xr12, $xr0, $xr1              \n"
      "xvaddwod.h.bu    $xr13, $xr0, $xr1              \n"
      "xvaddwev.h.bu    $xr4, $xr2, $xr3               \n"
      "xvaddwod.h.bu    $xr5, $xr2, $xr3               \n"
      "xvadd.h          $xr12, $xr12, $xr4             \n"
      "xvadd.h          $xr13, $xr13, $xr5             \n"
      "xvld             $xr0, %[p0], 96                \n"
      "xvld             $xr1, %[p1], 96                \n"
      "xvld             $xr2, %[p2], 96                \n"
      "xvld             $xr3, %[p3], 96                \n"
      "xvaddwev.h.bu    $xr14, $xr0, $xr1              \n"
      "xvaddwod.h.bu    $xr15, $xr0, $xr1              \n"
      "xvaddwev.h.bu    $xr4, $xr2, $xr3               \n"
      "xvaddwod.h.bu    $xr5, $xr2, $xr3               \n"
      "xvadd.h          $xr14, $xr14, $xr4             \n"
      "xvadd.h          $xr15, $xr15, $xr5             \n"
      // Fold U ($xr8,$xr10,$xr12,$xr14) -> $xr8
      "xvpickev.h       $xr0, $xr10, $xr8              \n"
      "xvpickod.h       $xr1, $xr10, $xr8              \n"
      "xvadd.h          $xr0, $xr0, $xr1               \n"
      "xvpickev.h       $xr2, $xr14, $xr12             \n"
      "xvpickod.h       $xr3, $xr14, $xr12             \n"
      "xvadd.h          $xr2, $xr2, $xr3               \n"
      "xvpickev.h       $xr4, $xr2, $xr0               \n"
      "xvpickod.h       $xr5, $xr2, $xr0               \n"
      "xvadd.h          $xr8, $xr4, $xr5               \n"
      // Fold V ($xr9,$xr11,$xr13,$xr15) -> $xr9
      "xvpickev.h       $xr0, $xr11, $xr9              \n"
      "xvpickod.h       $xr1, $xr11, $xr9              \n"
      "xvadd.h          $xr0, $xr0, $xr1               \n"
      "xvpickev.h       $xr2, $xr15, $xr13             \n"
      "xvpickod.h       $xr3, $xr15, $xr13             \n"
      "xvadd.h          $xr2, $xr2, $xr3               \n"
      "xvpickev.h       $xr4, $xr2, $xr0               \n"
      "xvpickod.h       $xr5, $xr2, $xr0               \n"
      "xvadd.h          $xr9, $xr4, $xr5               \n"
      "xvsrlri.h        $xr8, $xr8, 4                  \n"
      "xvsrlri.h        $xr9, $xr9, 4                  \n"
      "xvpackev.b       $xr8, $xr9, $xr8               \n"
      "xvpermi.d        $xr8, $xr8, 0xd8               \n"
      "xvshuf4i.w       $xr8, $xr8, 0xd8               \n"
      "xvst             $xr8, %[dst], 0                \n"
      "addi.d           %[p0], %[p0], 128              \n"
      "addi.d           %[p1], %[p1], 128              \n"
      "addi.d           %[p2], %[p2], 128              \n"
      "addi.d           %[p3], %[p3], 128              \n"
      "addi.d           %[dst], %[dst], 32             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [p0] "+r"(src_uv), [p1] "+r"(p1), [p2] "+r"(p2), [p3] "+r"(p3),
        [dst] "+r"(dst_uv), [w] "+r"(dst_width)
      :
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5", "$xr8",
        "$xr9", "$xr10", "$xr11", "$xr12", "$xr13", "$xr14", "$xr15");
}
#endif  // HAS_SCALEUVROWDOWN4BOX_LASX

#ifdef HAS_SCALEUVROWDOWN4BOX_16_LASX
void ScaleUVRowDown4Box_16_LASX(const uint16_t* src_uv,
                                ptrdiff_t src_stride,
                                uint16_t* dst_uv,
                                int dst_width) {
  const uint16_t* p1 = src_uv + src_stride;
  const uint16_t* p2 = p1 + src_stride;
  const uint16_t* p3 = p2 + src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 3                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      // Accumulate 4 rows vertically per 32B chunk, then fold horizontally once.
      "xvld             $xr0, %[p0], 0                 \n"
      "xvld             $xr1, %[p1], 0                 \n"
      "xvld             $xr2, %[p2], 0                 \n"
      "xvld             $xr3, %[p3], 0                 \n"
      "xvaddwev.w.hu    $xr8, $xr0, $xr1               \n"
      "xvaddwod.w.hu    $xr9, $xr0, $xr1               \n"
      "xvaddwev.w.hu    $xr4, $xr2, $xr3               \n"
      "xvaddwod.w.hu    $xr5, $xr2, $xr3               \n"
      "xvadd.w          $xr8, $xr8, $xr4               \n"
      "xvadd.w          $xr9, $xr9, $xr5               \n"
      "xvld             $xr0, %[p0], 32                \n"
      "xvld             $xr1, %[p1], 32                \n"
      "xvld             $xr2, %[p2], 32                \n"
      "xvld             $xr3, %[p3], 32                \n"
      "xvaddwev.w.hu    $xr10, $xr0, $xr1              \n"
      "xvaddwod.w.hu    $xr11, $xr0, $xr1              \n"
      "xvaddwev.w.hu    $xr4, $xr2, $xr3               \n"
      "xvaddwod.w.hu    $xr5, $xr2, $xr3               \n"
      "xvadd.w          $xr10, $xr10, $xr4             \n"
      "xvadd.w          $xr11, $xr11, $xr5             \n"
      "xvld             $xr0, %[p0], 64                \n"
      "xvld             $xr1, %[p1], 64                \n"
      "xvld             $xr2, %[p2], 64                \n"
      "xvld             $xr3, %[p3], 64                \n"
      "xvaddwev.w.hu    $xr12, $xr0, $xr1              \n"
      "xvaddwod.w.hu    $xr13, $xr0, $xr1              \n"
      "xvaddwev.w.hu    $xr4, $xr2, $xr3               \n"
      "xvaddwod.w.hu    $xr5, $xr2, $xr3               \n"
      "xvadd.w          $xr12, $xr12, $xr4             \n"
      "xvadd.w          $xr13, $xr13, $xr5             \n"
      "xvld             $xr0, %[p0], 96                \n"
      "xvld             $xr1, %[p1], 96                \n"
      "xvld             $xr2, %[p2], 96                \n"
      "xvld             $xr3, %[p3], 96                \n"
      "xvaddwev.w.hu    $xr14, $xr0, $xr1              \n"
      "xvaddwod.w.hu    $xr15, $xr0, $xr1              \n"
      "xvaddwev.w.hu    $xr4, $xr2, $xr3               \n"
      "xvaddwod.w.hu    $xr5, $xr2, $xr3               \n"
      "xvadd.w          $xr14, $xr14, $xr4             \n"
      "xvadd.w          $xr15, $xr15, $xr5             \n"
      // Fold U ($xr8,$xr10,$xr12,$xr14) -> $xr8
      "xvpickev.w       $xr0, $xr10, $xr8              \n"
      "xvpickod.w       $xr1, $xr10, $xr8              \n"
      "xvadd.w          $xr0, $xr0, $xr1               \n"
      "xvpickev.w       $xr2, $xr14, $xr12             \n"
      "xvpickod.w       $xr3, $xr14, $xr12             \n"
      "xvadd.w          $xr2, $xr2, $xr3               \n"
      "xvpickev.w       $xr4, $xr2, $xr0               \n"
      "xvpickod.w       $xr5, $xr2, $xr0               \n"
      "xvadd.w          $xr8, $xr4, $xr5               \n"
      // Fold V ($xr9,$xr11,$xr13,$xr15) -> $xr9
      "xvpickev.w       $xr0, $xr11, $xr9              \n"
      "xvpickod.w       $xr1, $xr11, $xr9              \n"
      "xvadd.w          $xr0, $xr0, $xr1               \n"
      "xvpickev.w       $xr2, $xr15, $xr13             \n"
      "xvpickod.w       $xr3, $xr15, $xr13             \n"
      "xvadd.w          $xr2, $xr2, $xr3               \n"
      "xvpickev.w       $xr4, $xr2, $xr0               \n"
      "xvpickod.w       $xr5, $xr2, $xr0               \n"
      "xvadd.w          $xr9, $xr4, $xr5               \n"
      "xvsrlri.w        $xr8, $xr8, 4                  \n"
      "xvsrlri.w        $xr9, $xr9, 4                  \n"
      "xvpackev.h       $xr8, $xr9, $xr8               \n"
      "xvpermi.d        $xr8, $xr8, 0xd8               \n"
      "xvshuf4i.w       $xr8, $xr8, 0xd8               \n"
      "xvst             $xr8, %[dst], 0                \n"
      "addi.d           %[p0], %[p0], 128              \n"
      "addi.d           %[p1], %[p1], 128              \n"
      "addi.d           %[p2], %[p2], 128              \n"
      "addi.d           %[p3], %[p3], 128              \n"
      "addi.d           %[dst], %[dst], 32             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [p0] "+r"(src_uv), [p1] "+r"(p1), [p2] "+r"(p2), [p3] "+r"(p3),
        [dst] "+r"(dst_uv), [w] "+r"(dst_width)
      :
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5", "$xr8",
        "$xr9", "$xr10", "$xr11", "$xr12", "$xr13", "$xr14", "$xr15");
}
#endif  // HAS_SCALEUVROWDOWN4BOX_16_LASX

#ifdef HAS_SCALEUVROWDOWNEVENBOX_16_LSX
void ScaleUVRowDownEvenBox_16_LSX(const uint16_t* src_uv,
                                  ptrdiff_t src_stride,
                                  int src_stepx,
                                  uint16_t* dst_uv,
                                  int dst_width) {
  const ptrdiff_t step = (ptrdiff_t)src_stepx * 4;
  const uint16_t* next_uv = src_uv + src_stride;
  uint64_t r0, r1;
  asm volatile(
      "srai.w           %[w], %[w], 1                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "ld.d             %[r0], %[s], 0                 \n"
      "add.d            %[s], %[s], %[step]            \n"
      "ld.d             %[r1], %[s], 0                 \n"
      "add.d            %[s], %[s], %[step]            \n"
      "vinsgr2vr.d      $vr0, %[r0], 0                 \n"
      "vinsgr2vr.d      $vr0, %[r1], 1                 \n"
      "ld.d             %[r0], %[t], 0                 \n"
      "add.d            %[t], %[t], %[step]            \n"
      "ld.d             %[r1], %[t], 0                 \n"
      "add.d            %[t], %[t], %[step]            \n"
      "vinsgr2vr.d      $vr1, %[r0], 0                 \n"
      "vinsgr2vr.d      $vr1, %[r1], 1                 \n"
      "vaddwev.w.hu     $vr2, $vr0, $vr1               \n"
      "vaddwod.w.hu     $vr3, $vr0, $vr1               \n"
      "vpickev.w        $vr0, $vr3, $vr2               \n"
      "vpickod.w        $vr1, $vr3, $vr2               \n"
      "vadd.w           $vr0, $vr0, $vr1               \n"
      "vsrlri.w         $vr0, $vr0, 2                  \n"
      "vshuf4i.w        $vr0, $vr0, 0xd8               \n"
      "vpickev.h        $vr0, $vr0, $vr0               \n"
      "vstelm.d         $vr0, %[dst], 0, 0             \n"
      "addi.d           %[dst], %[dst], 8              \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [s] "+r"(src_uv),     // %[s]
        [t] "+r"(next_uv),    // %[t]
        [dst] "+r"(dst_uv),   // %[dst]
        [w] "+r"(dst_width),  // %[w]
        [r0] "=&r"(r0),       // %[r0]
        [r1] "=&r"(r1)        // %[r1]
      : [step] "r"(step)      // %[step]
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3");
}
#endif  // HAS_SCALEUVROWDOWNEVENBOX_16_LSX

#ifdef HAS_SCALEUVROWDOWNEVENBOX_16_LASX
void ScaleUVRowDownEvenBox_16_LASX(const uint16_t* src_uv,
                                   ptrdiff_t src_stride,
                                   int src_stepx,
                                   uint16_t* dst_uv,
                                   int dst_width) {
  const ptrdiff_t step = (ptrdiff_t)src_stepx * 4;
  const uint16_t* next_uv = src_uv + src_stride;
  uint64_t r0, r1, r2, r3;
  asm volatile(
      "srai.w           %[w], %[w], 2                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "ld.d             %[r0], %[s], 0                 \n"
      "add.d            %[s], %[s], %[step]            \n"
      "ld.d             %[r1], %[s], 0                 \n"
      "add.d            %[s], %[s], %[step]            \n"
      "ld.d             %[r2], %[s], 0                 \n"
      "add.d            %[s], %[s], %[step]            \n"
      "ld.d             %[r3], %[s], 0                 \n"
      "add.d            %[s], %[s], %[step]            \n"
      "xvinsgr2vr.d     $xr0, %[r0], 0                 \n"
      "xvinsgr2vr.d     $xr0, %[r1], 1                 \n"
      "xvinsgr2vr.d     $xr0, %[r2], 2                 \n"
      "xvinsgr2vr.d     $xr0, %[r3], 3                 \n"
      "ld.d             %[r0], %[t], 0                 \n"
      "add.d            %[t], %[t], %[step]            \n"
      "ld.d             %[r1], %[t], 0                 \n"
      "add.d            %[t], %[t], %[step]            \n"
      "ld.d             %[r2], %[t], 0                 \n"
      "add.d            %[t], %[t], %[step]            \n"
      "ld.d             %[r3], %[t], 0                 \n"
      "add.d            %[t], %[t], %[step]            \n"
      "xvinsgr2vr.d     $xr1, %[r0], 0                 \n"
      "xvinsgr2vr.d     $xr1, %[r1], 1                 \n"
      "xvinsgr2vr.d     $xr1, %[r2], 2                 \n"
      "xvinsgr2vr.d     $xr1, %[r3], 3                 \n"
      "xvaddwev.w.hu    $xr2, $xr0, $xr1               \n"
      "xvaddwod.w.hu    $xr3, $xr0, $xr1               \n"
      "xvpickev.w       $xr0, $xr3, $xr2               \n"
      "xvpickod.w       $xr1, $xr3, $xr2               \n"
      "xvadd.w          $xr0, $xr0, $xr1               \n"
      "xvsrlri.w        $xr0, $xr0, 2                  \n"
      "xvshuf4i.w       $xr0, $xr0, 0xd8               \n"
      "xvpickev.h       $xr0, $xr0, $xr0               \n"
      "xvstelm.d        $xr0, %[dst], 0, 0             \n"
      "xvstelm.d        $xr0, %[dst], 8, 2             \n"
      "addi.d           %[dst], %[dst], 16             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [s] "+r"(src_uv),     // %[s]
        [t] "+r"(next_uv),    // %[t]
        [dst] "+r"(dst_uv),   // %[dst]
        [w] "+r"(dst_width),  // %[w]
        [r0] "=&r"(r0),       // %[r0]
        [r1] "=&r"(r1),       // %[r1]
        [r2] "=&r"(r2),       // %[r2]
        [r3] "=&r"(r3)        // %[r3]
      : [step] "r"(step)      // %[step]
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3");
}
#endif  // HAS_SCALEUVROWDOWNEVENBOX_16_LASX

#ifdef HAS_SCALEROWDOWN4BILINEAR_LSX
void ScaleRowDown4Bilinear_LSX(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width) {
  const uint8_t* ptr1 = src_ptr + src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 3                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "vld              $vr0, %[p0], 0                 \n"
      "vld              $vr1, %[p0], 16                \n"
      "vld              $vr2, %[p1], 0                 \n"
      "vld              $vr3, %[p1], 16                \n"
      "vavgr.bu         $vr0, $vr0, $vr2               \n"
      "vavgr.bu         $vr1, $vr1, $vr3               \n"
      "vpickod.b        $vr2, $vr1, $vr0               \n"
      "vpickev.b        $vr3, $vr1, $vr0               \n"
      "vpickev.b        $vr2, $vr2, $vr2               \n"
      "vpickod.b        $vr3, $vr3, $vr3               \n"
      "vavgr.bu         $vr0, $vr2, $vr3               \n"
      "vstelm.d         $vr0, %[dst], 0, 0             \n"
      "addi.d           %[p0], %[p0], 32               \n"
      "addi.d           %[p1], %[p1], 32               \n"
      "addi.d           %[dst], %[dst], 8              \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [p0] "+r"(src_ptr),   // %[p0]
        [p1] "+r"(ptr1),      // %[p1]
        [dst] "+r"(dst_ptr),  // %[dst]
        [w] "+r"(dst_width)   // %[w]
      :
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3");
}
#endif  // HAS_SCALEROWDOWN4BILINEAR_LSX

#ifdef HAS_SCALEROWDOWN4BILINEAR_LASX
void ScaleRowDown4Bilinear_LASX(const uint8_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint8_t* dst_ptr,
                                int dst_width) {
  const uint8_t* ptr1 = src_ptr + src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 4                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "xvld             $xr0, %[p0], 0                 \n"
      "xvld             $xr1, %[p0], 32                \n"
      "xvld             $xr2, %[p1], 0                 \n"
      "xvld             $xr3, %[p1], 32                \n"
      "xvavgr.bu        $xr0, $xr0, $xr2               \n"
      "xvavgr.bu        $xr1, $xr1, $xr3               \n"
      "xvpickod.b       $xr2, $xr1, $xr0               \n"
      "xvpickev.b       $xr3, $xr1, $xr0               \n"
      "xvpickev.b       $xr2, $xr2, $xr2               \n"
      "xvpickod.b       $xr3, $xr3, $xr3               \n"
      "xvavgr.bu        $xr0, $xr2, $xr3               \n"
      "xvpermi.d        $xr0, $xr0, 0xd8               \n"
      "vshuf4i.w        $vr0, $vr0, 0xd8               \n"
      "vst              $vr0, %[dst], 0                \n"
      "addi.d           %[p0], %[p0], 64               \n"
      "addi.d           %[p1], %[p1], 64               \n"
      "addi.d           %[dst], %[dst], 16             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [p0] "+r"(src_ptr),   // %[p0]
        [p1] "+r"(ptr1),      // %[p1]
        [dst] "+r"(dst_ptr),  // %[dst]
        [w] "+r"(dst_width)   // %[w]
      :
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3");
}
#endif  // HAS_SCALEROWDOWN4BILINEAR_LASX

#ifdef HAS_SCALEROWDOWN4BILINEAR_16_LSX
void ScaleRowDown4Bilinear_16_LSX(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width) {
  const uint16_t* ptr1 = src_ptr + src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 2                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "vld              $vr0, %[p0], 0                 \n"
      "vld              $vr1, %[p0], 16                \n"
      "vld              $vr2, %[p1], 0                 \n"
      "vld              $vr3, %[p1], 16                \n"
      "vavgr.hu         $vr0, $vr0, $vr2               \n"
      "vavgr.hu         $vr1, $vr1, $vr3               \n"
      "vpickod.h        $vr2, $vr1, $vr0               \n"
      "vpickev.h        $vr3, $vr1, $vr0               \n"
      "vpickev.h        $vr2, $vr2, $vr2               \n"
      "vpickod.h        $vr3, $vr3, $vr3               \n"
      "vavgr.hu         $vr0, $vr2, $vr3               \n"
      "vstelm.d         $vr0, %[dst], 0, 0             \n"
      "addi.d           %[p0], %[p0], 32               \n"
      "addi.d           %[p1], %[p1], 32               \n"
      "addi.d           %[dst], %[dst], 8              \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [p0] "+r"(src_ptr),   // %[p0]
        [p1] "+r"(ptr1),      // %[p1]
        [dst] "+r"(dst_ptr),  // %[dst]
        [w] "+r"(dst_width)   // %[w]
      :
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3");
}
#endif  // HAS_SCALEROWDOWN4BILINEAR_16_LSX

#ifdef HAS_SCALEROWDOWN4BILINEAR_16_LASX
void ScaleRowDown4Bilinear_16_LASX(const uint16_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint16_t* dst_ptr,
                                   int dst_width) {
  const uint16_t* ptr1 = src_ptr + src_stride;
  asm volatile(
      "srai.w           %[w], %[w], 3                  \n"
      "blez             %[w], 2f                       \n"

      "1:                                              \n"
      "xvld             $xr0, %[p0], 0                 \n"
      "xvld             $xr1, %[p0], 32                \n"
      "xvld             $xr2, %[p1], 0                 \n"
      "xvld             $xr3, %[p1], 32                \n"
      "xvavgr.hu        $xr0, $xr0, $xr2               \n"
      "xvavgr.hu        $xr1, $xr1, $xr3               \n"
      "xvpickod.h       $xr2, $xr1, $xr0               \n"
      "xvpickev.h       $xr3, $xr1, $xr0               \n"
      "xvpickev.h       $xr2, $xr2, $xr2               \n"
      "xvpickod.h       $xr3, $xr3, $xr3               \n"
      "xvavgr.hu        $xr0, $xr2, $xr3               \n"
      "xvpermi.d        $xr0, $xr0, 0xd8               \n"
      "vshuf4i.w        $vr0, $vr0, 0xd8               \n"
      "vst              $vr0, %[dst], 0                \n"
      "addi.d           %[p0], %[p0], 64               \n"
      "addi.d           %[p1], %[p1], 64               \n"
      "addi.d           %[dst], %[dst], 16             \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"

      "2:                                              \n"
      : [p0] "+r"(src_ptr),   // %[p0]
        [p1] "+r"(ptr1),      // %[p1]
        [dst] "+r"(dst_ptr),  // %[dst]
        [w] "+r"(dst_width)   // %[w]
      :
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3");
}
#endif  // HAS_SCALEROWDOWN4BILINEAR_16_LASX

#if defined(HAS_SCALEUVADDCOLS_LSX) || defined(HAS_SCALEUVADDCOLS_LASX) || \
    defined(HAS_SCALEUVADDCOLS_16_LSX) || defined(HAS_SCALEUVADDCOLS_16_LASX)
static const uint32_t kScaleUVAddMask[16] = {
    0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu,
    0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu,
    0u,          0u,          0u,          0u,
    0u,          0u,          0u,          0u};
#endif

#ifdef HAS_SCALEUVADDCOLS_LSX
void ScaleUVAddCols_LSX(int dst_width,
                        int boxheight,
                        int x,
                        int dx,
                        const uint16_t* src_uv,
                        uint8_t* dst_uv) {
  if (dst_width <= 0) {
    return;
  }
  int minboxwidth = dx >> 16;
  if (x < 0 || dx <= 0 || minboxwidth < 1) {
    ScaleUVAddCols_C(dst_width, boxheight, x, dx, src_uv, dst_uv);
    return;
  }
  uint32_t sc0 = 65536u / ((uint32_t)minboxwidth * (uint32_t)boxheight);
  uint32_t sc1 = 65536u / ((uint32_t)(minboxwidth + 1) * (uint32_t)boxheight);
  int64_t x64 = x;
  int64_t dx64 = dx;
  int64_t minbw = minboxwidth;
  int64_t x_end_fp = x64 + (int64_t)dst_width * dx64;
  int64_t ix, bw;
  uint32_t sumu, sumv, sc, val;
  if (minboxwidth <= 3 && x_end_fp <= 0x7fffffffLL) {
    int64_t limit = (x_end_fp >> 16) - 4;
    const uint32_t* m0 = kScaleUVAddMask + (8 - minboxwidth);
    const uint32_t* m1 = kScaleUVAddMask + (7 - minboxwidth);
    asm volatile(
        "vld              $vr6, %[m0], 0                 \n"
        "vld              $vr7, %[m1], 0                 \n"

        "1:                                              \n"
        "srli.d           %[ix], %[x], 16                \n"
        "blt              %[limit], %[ix], 2f            \n"
        "add.d            %[x], %[x], %[dx]              \n"
        "srli.d           %[bw], %[x], 16                \n"
        "sub.d            %[bw], %[bw], %[ix]            \n"
        "slli.d           %[ix], %[ix], 2                \n"
        "vldx             $vr0, %[src], %[ix]            \n"
        "sub.d            %[bw], %[minbw], %[bw]         \n"  // 0 or -1
        "masknez          %[sc], %[sc0], %[bw]           \n"
        "maskeqz          %[val], %[sc1], %[bw]          \n"
        "or               %[sc], %[sc], %[val]           \n"
        "vreplgr2vr.w     $vr4, %[bw]                    \n"
        "vand.v           $vr4, $vr4, $vr7               \n"
        "vor.v            $vr4, $vr4, $vr6               \n"
        "vand.v           $vr0, $vr0, $vr4               \n"
        "vbsrl.v          $vr1, $vr0, 8                  \n"
        "vaddwev.w.hu     $vr2, $vr0, $vr1               \n"
        "vaddwod.w.hu     $vr3, $vr0, $vr1               \n"
        "vpickev.w        $vr0, $vr3, $vr2               \n"
        "vpickod.w        $vr1, $vr3, $vr2               \n"
        "vadd.w           $vr0, $vr0, $vr1               \n"
        "vpickve2gr.wu    %[sumu], $vr0, 0               \n"
        "vpickve2gr.wu    %[sumv], $vr0, 2               \n"
        "mul.w            %[sumu], %[sumu], %[sc]        \n"
        "mul.w            %[sumv], %[sumv], %[sc]        \n"
        "srli.w           %[sumu], %[sumu], 16           \n"
        "srli.w           %[sumv], %[sumv], 16           \n"
        "st.b             %[sumu], %[dst], 0             \n"
        "st.b             %[sumv], %[dst], 1             \n"
        "addi.d           %[dst], %[dst], 2              \n"
        "addi.w           %[w], %[w], -1                 \n"
        "bnez             %[w], 1b                       \n"

        "2:                                              \n"
        : [dst] "+r"(dst_uv), [w] "+r"(dst_width), [x] "+r"(x64),
          [ix] "=&r"(ix), [bw] "=&r"(bw), [sumu] "=&r"(sumu),
          [sumv] "=&r"(sumv), [sc] "=&r"(sc), [val] "=&r"(val)
        : [src] "r"(src_uv), [dx] "r"(dx64), [minbw] "r"(minbw),
          [limit] "r"(limit), [sc0] "r"(sc0), [sc1] "r"(sc1), [m0] "r"(m0),
          [m1] "r"(m1)
        : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr6", "$vr7");
    if (dst_width > 0) {
      ScaleUVAddCols_C(dst_width, boxheight, (int)x64, dx, src_uv, dst_uv);
    }
    return;
  }
  int64_t cnt;
  const uint16_t* s;
  asm volatile(
      "vldi             $vr5, 0                        \n"

      "1:                                              \n"
      "srli.d           %[ix], %[x], 16                \n"
      "add.d            %[x], %[x], %[dx]              \n"
      "srli.d           %[bw], %[x], 16                \n"
      "sub.d            %[bw], %[bw], %[ix]            \n"
      "slli.d           %[s], %[ix], 2                 \n"
      "add.d            %[s], %[src], %[s]             \n"
      "move             %[sumu], $zero                 \n"
      "move             %[sumv], $zero                 \n"
      "srli.d           %[cnt], %[bw], 2               \n"
      "beqz             %[cnt], 4f                     \n"
      "vldi             $vr0, 0                        \n"
      "vldi             $vr1, 0                        \n"

      "3:                                              \n"
      "vld              $vr2, %[s], 0                  \n"
      "vaddwev.w.hu     $vr3, $vr2, $vr5               \n"
      "vaddwod.w.hu     $vr4, $vr2, $vr5               \n"
      "vadd.w           $vr0, $vr0, $vr3               \n"
      "vadd.w           $vr1, $vr1, $vr4               \n"
      "addi.d           %[s], %[s], 16                 \n"
      "addi.d           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 3b                     \n"

      "vpickev.w        $vr2, $vr1, $vr0               \n"
      "vpickod.w        $vr3, $vr1, $vr0               \n"
      "vadd.w           $vr0, $vr2, $vr3               \n"
      "vpickev.w        $vr2, $vr0, $vr0               \n"
      "vpickod.w        $vr3, $vr0, $vr0               \n"
      "vadd.w           $vr0, $vr2, $vr3               \n"
      "vpickve2gr.wu    %[sumu], $vr0, 0               \n"
      "vpickve2gr.wu    %[sumv], $vr0, 1               \n"

      "4:                                              \n"
      "andi             %[cnt], %[bw], 3               \n"
      "beqz             %[cnt], 6f                     \n"

      "5:                                              \n"
      "ld.hu            %[val], %[s], 0                \n"
      "add.w            %[sumu], %[sumu], %[val]       \n"
      "ld.hu            %[val], %[s], 2                \n"
      "add.w            %[sumv], %[sumv], %[val]       \n"
      "addi.d           %[s], %[s], 4                  \n"
      "addi.d           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 5b                     \n"

      "6:                                              \n"
      "sub.d            %[cnt], %[bw], %[minbw]        \n"
      "masknez          %[sc], %[sc0], %[cnt]          \n"
      "maskeqz          %[val], %[sc1], %[cnt]         \n"
      "or               %[sc], %[sc], %[val]           \n"
      "mul.w            %[sumu], %[sumu], %[sc]        \n"
      "mul.w            %[sumv], %[sumv], %[sc]        \n"
      "srli.w           %[sumu], %[sumu], 16           \n"
      "srli.w           %[sumv], %[sumv], 16           \n"
      "st.b             %[sumu], %[dst], 0             \n"
      "st.b             %[sumv], %[dst], 1             \n"
      "addi.d           %[dst], %[dst], 2              \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"
      : [dst] "+r"(dst_uv), [w] "+r"(dst_width), [x] "+r"(x64), [ix] "=&r"(ix),
        [bw] "=&r"(bw), [cnt] "=&r"(cnt), [s] "=&r"(s), [sumu] "=&r"(sumu),
        [sumv] "=&r"(sumv), [sc] "=&r"(sc), [val] "=&r"(val)
      : [src] "r"(src_uv), [dx] "r"(dx64), [minbw] "r"(minbw), [sc0] "r"(sc0),
        [sc1] "r"(sc1)
      : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr5");
}
#endif  // HAS_SCALEUVADDCOLS_LSX

#ifdef HAS_SCALEUVADDCOLS_LASX
void ScaleUVAddCols_LASX(int dst_width,
                         int boxheight,
                         int x,
                         int dx,
                         const uint16_t* src_uv,
                         uint8_t* dst_uv) {
  if (dst_width <= 0) {
    return;
  }
  int minboxwidth = dx >> 16;
  if (x < 0 || dx <= 0 || minboxwidth < 1) {
    ScaleUVAddCols_C(dst_width, boxheight, x, dx, src_uv, dst_uv);
    return;
  }
  uint32_t sc0 = 65536u / ((uint32_t)minboxwidth * (uint32_t)boxheight);
  uint32_t sc1 = 65536u / ((uint32_t)(minboxwidth + 1) * (uint32_t)boxheight);
  int64_t x64 = x;
  int64_t dx64 = dx;
  int64_t minbw = minboxwidth;
  int64_t x_end_fp = x64 + (int64_t)dst_width * dx64;
  int64_t ix, bw;
  uint32_t sumu, sumv, sc, val;
  if (minboxwidth <= 7 && x_end_fp <= 0x7fffffffLL) {
    int64_t limit = (x_end_fp >> 16) - 8;
    const uint32_t* m0 = kScaleUVAddMask + (8 - minboxwidth);
    const uint32_t* m1 = kScaleUVAddMask + (7 - minboxwidth);
    asm volatile(
        "xvld             $xr6, %[m0], 0                 \n"
        "xvld             $xr7, %[m1], 0                 \n"

        "1:                                              \n"
        "srli.d           %[ix], %[x], 16                \n"
        "blt              %[limit], %[ix], 2f            \n"
        "add.d            %[x], %[x], %[dx]              \n"
        "srli.d           %[bw], %[x], 16                \n"
        "sub.d            %[bw], %[bw], %[ix]            \n"
        "slli.d           %[ix], %[ix], 2                \n"
        "xvldx            $xr0, %[src], %[ix]            \n"
        "sub.d            %[bw], %[minbw], %[bw]         \n"  // 0 or -1
        "masknez          %[sc], %[sc0], %[bw]           \n"
        "maskeqz          %[val], %[sc1], %[bw]          \n"
        "or               %[sc], %[sc], %[val]           \n"
        "xvreplgr2vr.w    $xr4, %[bw]                    \n"
        "xvand.v          $xr4, $xr4, $xr7               \n"
        "xvor.v           $xr4, $xr4, $xr6               \n"
        "xvand.v          $xr0, $xr0, $xr4               \n"
        "xvpermi.d        $xr1, $xr0, 0x4e               \n"
        "vaddwev.w.hu     $vr2, $vr0, $vr1               \n"
        "vaddwod.w.hu     $vr3, $vr0, $vr1               \n"
        "vpickev.w        $vr0, $vr3, $vr2               \n"
        "vpickod.w        $vr1, $vr3, $vr2               \n"
        "vadd.w           $vr0, $vr0, $vr1               \n"
        "vpickev.w        $vr2, $vr0, $vr0               \n"
        "vpickod.w        $vr3, $vr0, $vr0               \n"
        "vadd.w           $vr0, $vr2, $vr3               \n"
        "vpickve2gr.wu    %[sumu], $vr0, 0               \n"
        "vpickve2gr.wu    %[sumv], $vr0, 1               \n"
        "mul.w            %[sumu], %[sumu], %[sc]        \n"
        "mul.w            %[sumv], %[sumv], %[sc]        \n"
        "srli.w           %[sumu], %[sumu], 16           \n"
        "srli.w           %[sumv], %[sumv], 16           \n"
        "st.b             %[sumu], %[dst], 0             \n"
        "st.b             %[sumv], %[dst], 1             \n"
        "addi.d           %[dst], %[dst], 2              \n"
        "addi.w           %[w], %[w], -1                 \n"
        "bnez             %[w], 1b                       \n"

        "2:                                              \n"
        : [dst] "+r"(dst_uv), [w] "+r"(dst_width), [x] "+r"(x64),
          [ix] "=&r"(ix), [bw] "=&r"(bw), [sumu] "=&r"(sumu),
          [sumv] "=&r"(sumv), [sc] "=&r"(sc), [val] "=&r"(val)
        : [src] "r"(src_uv), [dx] "r"(dx64), [minbw] "r"(minbw),
          [limit] "r"(limit), [sc0] "r"(sc0), [sc1] "r"(sc1), [m0] "r"(m0),
          [m1] "r"(m1)
        : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr6", "$xr7");
    if (dst_width > 0) {
      ScaleUVAddCols_C(dst_width, boxheight, (int)x64, dx, src_uv, dst_uv);
    }
    return;
  }
  int64_t cnt;
  const uint16_t* s;
  asm volatile(
      "xvldi            $xr5, 0                        \n"

      "1:                                              \n"
      "srli.d           %[ix], %[x], 16                \n"
      "add.d            %[x], %[x], %[dx]              \n"
      "srli.d           %[bw], %[x], 16                \n"
      "sub.d            %[bw], %[bw], %[ix]            \n"
      "slli.d           %[s], %[ix], 2                 \n"
      "add.d            %[s], %[src], %[s]             \n"
      "move             %[sumu], $zero                 \n"
      "move             %[sumv], $zero                 \n"
      "srli.d           %[cnt], %[bw], 3               \n"
      "beqz             %[cnt], 4f                     \n"
      "xvldi            $xr0, 0                        \n"
      "xvldi            $xr1, 0                        \n"

      "3:                                              \n"
      "xvld             $xr2, %[s], 0                  \n"
      "xvaddwev.w.hu    $xr3, $xr2, $xr5               \n"
      "xvaddwod.w.hu    $xr4, $xr2, $xr5               \n"
      "xvadd.w          $xr0, $xr0, $xr3               \n"
      "xvadd.w          $xr1, $xr1, $xr4               \n"
      "addi.d           %[s], %[s], 32                 \n"
      "addi.d           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 3b                     \n"

      "xvpermi.d        $xr2, $xr0, 0x4e               \n"
      "xvpermi.d        $xr3, $xr1, 0x4e               \n"
      "vadd.w           $vr0, $vr0, $vr2               \n"
      "vadd.w           $vr1, $vr1, $vr3               \n"
      "vpickev.w        $vr2, $vr1, $vr0               \n"
      "vpickod.w        $vr3, $vr1, $vr0               \n"
      "vadd.w           $vr0, $vr2, $vr3               \n"
      "vpickev.w        $vr2, $vr0, $vr0               \n"
      "vpickod.w        $vr3, $vr0, $vr0               \n"
      "vadd.w           $vr0, $vr2, $vr3               \n"
      "vpickve2gr.wu    %[sumu], $vr0, 0               \n"
      "vpickve2gr.wu    %[sumv], $vr0, 1               \n"

      "4:                                              \n"
      "andi             %[cnt], %[bw], 7               \n"
      "beqz             %[cnt], 6f                     \n"

      "5:                                              \n"
      "ld.hu            %[val], %[s], 0                \n"
      "add.w            %[sumu], %[sumu], %[val]       \n"
      "ld.hu            %[val], %[s], 2                \n"
      "add.w            %[sumv], %[sumv], %[val]       \n"
      "addi.d           %[s], %[s], 4                  \n"
      "addi.d           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 5b                     \n"

      "6:                                              \n"
      "sub.d            %[cnt], %[bw], %[minbw]        \n"
      "masknez          %[sc], %[sc0], %[cnt]          \n"
      "maskeqz          %[val], %[sc1], %[cnt]         \n"
      "or               %[sc], %[sc], %[val]           \n"
      "mul.w            %[sumu], %[sumu], %[sc]        \n"
      "mul.w            %[sumv], %[sumv], %[sc]        \n"
      "srli.w           %[sumu], %[sumu], 16           \n"
      "srli.w           %[sumv], %[sumv], 16           \n"
      "st.b             %[sumu], %[dst], 0             \n"
      "st.b             %[sumv], %[dst], 1             \n"
      "addi.d           %[dst], %[dst], 2              \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"
      : [dst] "+r"(dst_uv), [w] "+r"(dst_width), [x] "+r"(x64), [ix] "=&r"(ix),
        [bw] "=&r"(bw), [cnt] "=&r"(cnt), [s] "=&r"(s), [sumu] "=&r"(sumu),
        [sumv] "=&r"(sumv), [sc] "=&r"(sc), [val] "=&r"(val)
      : [src] "r"(src_uv), [dx] "r"(dx64), [minbw] "r"(minbw), [sc0] "r"(sc0),
        [sc1] "r"(sc1)
      : "memory", "$xr0", "$xr1", "$xr2", "$xr3", "$xr4", "$xr5");
}
#endif  // HAS_SCALEUVADDCOLS_LASX

#ifdef HAS_SCALEUVADDCOLS_16_LSX
void ScaleUVAddCols_16_LSX(int dst_width,
                           int boxheight,
                           int x,
                           int dx,
                           const uint32_t* src_uv,
                           uint16_t* dst_uv) {
  if (dst_width <= 0) {
    return;
  }
  int minboxwidth = dx >> 16;
  if (x < 0 || dx <= 0 || minboxwidth < 1) {
    ScaleUVAddCols_16_C(dst_width, boxheight, x, dx, src_uv, dst_uv);
    return;
  }
  uint32_t sc0 = 65536u / ((uint32_t)minboxwidth * (uint32_t)boxheight);
  uint32_t sc1 = 65536u / ((uint32_t)(minboxwidth + 1) * (uint32_t)boxheight);
  int64_t x64 = x;
  int64_t dx64 = dx;
  int64_t minbw = minboxwidth;
  int64_t x_end_fp = x64 + (int64_t)dst_width * dx64;
  int64_t ix, bw;
  uint32_t sumu, sumv, sc, val;
  if (minboxwidth <= 3 && x_end_fp <= 0x7fffffffLL) {
    int64_t limit = (x_end_fp >> 16) - 4;
    const uint32_t* m0 = kScaleUVAddMask + (8 - minboxwidth * 2);
    const uint32_t* m1 = kScaleUVAddMask + (6 - minboxwidth * 2);
    asm volatile(
        "vld              $vr6, %[m0], 0                 \n"
        "vld              $vr7, %[m0], 16                \n"
        "vld              $vr8, %[m1], 0                 \n"
        "vld              $vr9, %[m1], 16                \n"

        "1:                                              \n"
        "srli.d           %[ix], %[x], 16                \n"
        "blt              %[limit], %[ix], 2f            \n"
        "add.d            %[x], %[x], %[dx]              \n"
        "srli.d           %[bw], %[x], 16                \n"
        "sub.d            %[bw], %[bw], %[ix]            \n"
        "slli.d           %[ix], %[ix], 3                \n"
        "add.d            %[ix], %[src], %[ix]           \n"
        "vld              $vr0, %[ix], 0                 \n"
        "vld              $vr1, %[ix], 16                \n"
        "sub.d            %[bw], %[minbw], %[bw]         \n"  // 0 or -1
        "masknez          %[sc], %[sc0], %[bw]           \n"
        "maskeqz          %[val], %[sc1], %[bw]          \n"
        "or               %[sc], %[sc], %[val]           \n"
        "vreplgr2vr.w     $vr4, %[bw]                    \n"
        "vand.v           $vr2, $vr4, $vr8               \n"
        "vor.v            $vr2, $vr2, $vr6               \n"
        "vand.v           $vr3, $vr4, $vr9               \n"
        "vor.v            $vr3, $vr3, $vr7               \n"
        "vand.v           $vr0, $vr0, $vr2               \n"
        "vand.v           $vr1, $vr1, $vr3               \n"
        "vadd.w           $vr0, $vr0, $vr1               \n"
        "vbsrl.v          $vr1, $vr0, 8                  \n"
        "vadd.w           $vr0, $vr0, $vr1               \n"
        "vpickve2gr.wu    %[sumu], $vr0, 0               \n"
        "vpickve2gr.wu    %[sumv], $vr0, 1               \n"
        "mul.w            %[sumu], %[sumu], %[sc]        \n"
        "mul.w            %[sumv], %[sumv], %[sc]        \n"
        "srli.w           %[sumu], %[sumu], 16           \n"
        "srli.w           %[sumv], %[sumv], 16           \n"
        "st.h             %[sumu], %[dst], 0             \n"
        "st.h             %[sumv], %[dst], 2             \n"
        "addi.d           %[dst], %[dst], 4              \n"
        "addi.w           %[w], %[w], -1                 \n"
        "bnez             %[w], 1b                       \n"

        "2:                                              \n"
        : [dst] "+r"(dst_uv), [w] "+r"(dst_width), [x] "+r"(x64),
          [ix] "=&r"(ix), [bw] "=&r"(bw), [sumu] "=&r"(sumu),
          [sumv] "=&r"(sumv), [sc] "=&r"(sc), [val] "=&r"(val)
        : [src] "r"(src_uv), [dx] "r"(dx64), [minbw] "r"(minbw),
          [limit] "r"(limit), [sc0] "r"(sc0), [sc1] "r"(sc1), [m0] "r"(m0),
          [m1] "r"(m1)
        : "memory", "$vr0", "$vr1", "$vr2", "$vr3", "$vr4", "$vr6", "$vr7",
          "$vr8", "$vr9");
    if (dst_width > 0) {
      ScaleUVAddCols_16_C(dst_width, boxheight, (int)x64, dx, src_uv, dst_uv);
    }
    return;
  }
  int64_t cnt;
  const uint32_t* s;
  asm volatile(
      "1:                                              \n"
      "srli.d           %[ix], %[x], 16                \n"
      "add.d            %[x], %[x], %[dx]              \n"
      "srli.d           %[bw], %[x], 16                \n"
      "sub.d            %[bw], %[bw], %[ix]            \n"
      "slli.d           %[s], %[ix], 3                 \n"
      "add.d            %[s], %[src], %[s]             \n"
      "move             %[sumu], $zero                 \n"
      "move             %[sumv], $zero                 \n"
      "srli.d           %[cnt], %[bw], 1               \n"
      "beqz             %[cnt], 4f                     \n"
      "vldi             $vr0, 0                        \n"

      "3:                                              \n"
      "vld              $vr1, %[s], 0                  \n"
      "vadd.w           $vr0, $vr0, $vr1               \n"
      "addi.d           %[s], %[s], 16                 \n"
      "addi.d           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 3b                     \n"

      "vbsrl.v          $vr1, $vr0, 8                  \n"
      "vadd.w           $vr0, $vr0, $vr1               \n"
      "vpickve2gr.wu    %[sumu], $vr0, 0               \n"
      "vpickve2gr.wu    %[sumv], $vr0, 1               \n"

      "4:                                              \n"
      "andi             %[cnt], %[bw], 1               \n"
      "beqz             %[cnt], 6f                     \n"
      "ld.wu            %[val], %[s], 0                \n"
      "add.w            %[sumu], %[sumu], %[val]       \n"
      "ld.wu            %[val], %[s], 4                \n"
      "add.w            %[sumv], %[sumv], %[val]       \n"

      "6:                                              \n"
      "sub.d            %[cnt], %[bw], %[minbw]        \n"
      "masknez          %[sc], %[sc0], %[cnt]          \n"
      "maskeqz          %[val], %[sc1], %[cnt]         \n"
      "or               %[sc], %[sc], %[val]           \n"
      "mul.w            %[sumu], %[sumu], %[sc]        \n"
      "mul.w            %[sumv], %[sumv], %[sc]        \n"
      "srli.w           %[sumu], %[sumu], 16           \n"
      "srli.w           %[sumv], %[sumv], 16           \n"
      "st.h             %[sumu], %[dst], 0             \n"
      "st.h             %[sumv], %[dst], 2             \n"
      "addi.d           %[dst], %[dst], 4              \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"
      : [dst] "+r"(dst_uv), [w] "+r"(dst_width), [x] "+r"(x64), [ix] "=&r"(ix),
        [bw] "=&r"(bw), [cnt] "=&r"(cnt), [s] "=&r"(s), [sumu] "=&r"(sumu),
        [sumv] "=&r"(sumv), [sc] "=&r"(sc), [val] "=&r"(val)
      : [src] "r"(src_uv), [dx] "r"(dx64), [minbw] "r"(minbw), [sc0] "r"(sc0),
        [sc1] "r"(sc1)
      : "memory", "$vr0", "$vr1");
}
#endif  // HAS_SCALEUVADDCOLS_16_LSX

#ifdef HAS_SCALEUVADDCOLS_16_LASX
void ScaleUVAddCols_16_LASX(int dst_width,
                            int boxheight,
                            int x,
                            int dx,
                            const uint32_t* src_uv,
                            uint16_t* dst_uv) {
  if (dst_width <= 0) {
    return;
  }
  int minboxwidth = dx >> 16;
  if (x < 0 || dx <= 0 || minboxwidth < 1) {
    ScaleUVAddCols_16_C(dst_width, boxheight, x, dx, src_uv, dst_uv);
    return;
  }
  uint32_t sc0 = 65536u / ((uint32_t)minboxwidth * (uint32_t)boxheight);
  uint32_t sc1 = 65536u / ((uint32_t)(minboxwidth + 1) * (uint32_t)boxheight);
  int64_t x64 = x;
  int64_t dx64 = dx;
  int64_t minbw = minboxwidth;
  int64_t x_end_fp = x64 + (int64_t)dst_width * dx64;
  int64_t ix, bw;
  uint32_t sumu, sumv, sc, val;
  if (minboxwidth <= 3 && x_end_fp <= 0x7fffffffLL) {
    int64_t limit = (x_end_fp >> 16) - 4;
    const uint32_t* m0 = kScaleUVAddMask + (8 - minboxwidth * 2);
    const uint32_t* m1 = kScaleUVAddMask + (6 - minboxwidth * 2);
    asm volatile(
        "xvld             $xr6, %[m0], 0                 \n"
        "xvld             $xr7, %[m1], 0                 \n"

        "1:                                              \n"
        "srli.d           %[ix], %[x], 16                \n"
        "blt              %[limit], %[ix], 2f            \n"
        "add.d            %[x], %[x], %[dx]              \n"
        "srli.d           %[bw], %[x], 16                \n"
        "sub.d            %[bw], %[bw], %[ix]            \n"
        "slli.d           %[ix], %[ix], 3                \n"
        "xvldx            $xr0, %[src], %[ix]            \n"
        "sub.d            %[bw], %[minbw], %[bw]         \n"  // 0 or -1
        "masknez          %[sc], %[sc0], %[bw]           \n"
        "maskeqz          %[val], %[sc1], %[bw]          \n"
        "or               %[sc], %[sc], %[val]           \n"
        "xvreplgr2vr.w    $xr4, %[bw]                    \n"
        "xvand.v          $xr4, $xr4, $xr7               \n"
        "xvor.v           $xr4, $xr4, $xr6               \n"
        "xvand.v          $xr0, $xr0, $xr4               \n"
        "xvpermi.d        $xr1, $xr0, 0x4e               \n"
        "vadd.w           $vr0, $vr0, $vr1               \n"
        "vbsrl.v          $vr1, $vr0, 8                  \n"
        "vadd.w           $vr0, $vr0, $vr1               \n"
        "vpickve2gr.wu    %[sumu], $vr0, 0               \n"
        "vpickve2gr.wu    %[sumv], $vr0, 1               \n"
        "mul.w            %[sumu], %[sumu], %[sc]        \n"
        "mul.w            %[sumv], %[sumv], %[sc]        \n"
        "srli.w           %[sumu], %[sumu], 16           \n"
        "srli.w           %[sumv], %[sumv], 16           \n"
        "st.h             %[sumu], %[dst], 0             \n"
        "st.h             %[sumv], %[dst], 2             \n"
        "addi.d           %[dst], %[dst], 4              \n"
        "addi.w           %[w], %[w], -1                 \n"
        "bnez             %[w], 1b                       \n"

        "2:                                              \n"
        : [dst] "+r"(dst_uv), [w] "+r"(dst_width), [x] "+r"(x64),
          [ix] "=&r"(ix), [bw] "=&r"(bw), [sumu] "=&r"(sumu),
          [sumv] "=&r"(sumv), [sc] "=&r"(sc), [val] "=&r"(val)
        : [src] "r"(src_uv), [dx] "r"(dx64), [minbw] "r"(minbw),
          [limit] "r"(limit), [sc0] "r"(sc0), [sc1] "r"(sc1), [m0] "r"(m0),
          [m1] "r"(m1)
        : "memory", "$xr0", "$xr1", "$xr4", "$xr6", "$xr7");
    if (dst_width > 0) {
      ScaleUVAddCols_16_C(dst_width, boxheight, (int)x64, dx, src_uv, dst_uv);
    }
    return;
  }
  int64_t cnt;
  const uint32_t* s;
  asm volatile(
      "1:                                              \n"
      "srli.d           %[ix], %[x], 16                \n"
      "add.d            %[x], %[x], %[dx]              \n"
      "srli.d           %[bw], %[x], 16                \n"
      "sub.d            %[bw], %[bw], %[ix]            \n"
      "slli.d           %[s], %[ix], 3                 \n"
      "add.d            %[s], %[src], %[s]             \n"
      "move             %[sumu], $zero                 \n"
      "move             %[sumv], $zero                 \n"
      "srli.d           %[cnt], %[bw], 2               \n"
      "beqz             %[cnt], 4f                     \n"
      "xvldi            $xr0, 0                        \n"

      "3:                                              \n"
      "xvld             $xr1, %[s], 0                  \n"
      "xvadd.w          $xr0, $xr0, $xr1               \n"
      "addi.d           %[s], %[s], 32                 \n"
      "addi.d           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 3b                     \n"

      "xvpermi.d        $xr1, $xr0, 0x4e               \n"
      "vadd.w           $vr0, $vr0, $vr1               \n"
      "vbsrl.v          $vr1, $vr0, 8                  \n"
      "vadd.w           $vr0, $vr0, $vr1               \n"
      "vpickve2gr.wu    %[sumu], $vr0, 0               \n"
      "vpickve2gr.wu    %[sumv], $vr0, 1               \n"

      "4:                                              \n"
      "andi             %[cnt], %[bw], 3               \n"
      "beqz             %[cnt], 6f                     \n"

      "5:                                              \n"
      "ld.wu            %[val], %[s], 0                \n"
      "add.w            %[sumu], %[sumu], %[val]       \n"
      "ld.wu            %[val], %[s], 4                \n"
      "add.w            %[sumv], %[sumv], %[val]       \n"
      "addi.d           %[s], %[s], 8                  \n"
      "addi.d           %[cnt], %[cnt], -1             \n"
      "bnez             %[cnt], 5b                     \n"

      "6:                                              \n"
      "sub.d            %[cnt], %[bw], %[minbw]        \n"
      "masknez          %[sc], %[sc0], %[cnt]          \n"
      "maskeqz          %[val], %[sc1], %[cnt]         \n"
      "or               %[sc], %[sc], %[val]           \n"
      "mul.w            %[sumu], %[sumu], %[sc]        \n"
      "mul.w            %[sumv], %[sumv], %[sc]        \n"
      "srli.w           %[sumu], %[sumu], 16           \n"
      "srli.w           %[sumv], %[sumv], 16           \n"
      "st.h             %[sumu], %[dst], 0             \n"
      "st.h             %[sumv], %[dst], 2             \n"
      "addi.d           %[dst], %[dst], 4              \n"
      "addi.w           %[w], %[w], -1                 \n"
      "bnez             %[w], 1b                       \n"
      : [dst] "+r"(dst_uv), [w] "+r"(dst_width), [x] "+r"(x64), [ix] "=&r"(ix),
        [bw] "=&r"(bw), [cnt] "=&r"(cnt), [s] "=&r"(s), [sumu] "=&r"(sumu),
        [sumv] "=&r"(sumv), [sc] "=&r"(sc), [val] "=&r"(val)
      : [src] "r"(src_uv), [dx] "r"(dx64), [minbw] "r"(minbw), [sc0] "r"(sc0),
        [sc1] "r"(sc1)
      : "memory", "$xr0", "$xr1");
}
#endif  // HAS_SCALEUVADDCOLS_16_LASX

#ifdef __cplusplus
}  // extern "C"
}  // namespace libyuv
#endif

#endif  // (!defined(LIBYUV_DISABLE_LSX) || !defined(LIBYUV_DISABLE_LASX)) &&
        // defined(__loongarch_lp64)
