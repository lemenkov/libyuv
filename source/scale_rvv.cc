/*
 *  Copyright 2023 The LibYuv Project Authors. All rights reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS. All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

/*
 * Copyright (c) 2023 SiFive, Inc. All rights reserved.
 *
 * Contributed by Darren Hsieh <darren.hsieh@sifive.com>
 * Contributed by Bruce Lai <bruce.lai@sifive.com>
 */

#include "libyuv/row.h"
#include "libyuv/scale_row.h"

// Note: every register written by an inline asm block (vector, general
// purpose, mask/predicate, "cc" for flags and "memory" for stores) must be
// listed in its clobber list, even when the ABI treats it as caller-saved.
// With LTO/LTCG the compiler may keep values live in any register across the
// asm statement, and other OS ABIs (e.g. Windows) differ in which registers
// are callee-saved. List "memory" first, then "cc", then registers.

// Enable LIBYUV_USE_VLSEG for CPUs that prefer vlseg/vsseg over unit-stride
// loads/stores.
// SiFive X280 is slow with vlseg and vsseg instructions.

// This module is for RVV (RISC-V Vector extension)
#if !defined(LIBYUV_DISABLE_RVV) && defined(__riscv_vector)
#include <assert.h>
#ifdef __cplusplus
namespace libyuv {
extern "C" {
#endif

// vsetvli/vsetivli write the vl and vtype CSRs. Only "vl" is declared, and
// only for GCC; clang historically rejected it. The "vtype" register is
// intentionally not declared, and whether it should be is unresolved.
// TODO(fbarchard): consider adding "vtype" (and "vl" for clang) to the
// clobber list once confirmed with compiler maintainers.
#ifndef RVV_VL_CLOBBER
#ifdef __clang__
#define RVV_VL_CLOBBER
#else
#define RVV_VL_CLOBBER "vl",
#endif
#endif

#ifdef HAS_SCALEFILTERCOLS_RVV
void ScaleFilterCols_RVV(uint8_t* dst_ptr,
                         const uint8_t* src_ptr,
                         int dst_width,
                         int x,
                         int dx) {
  int vl, vl_dx;
  asm volatile(
      "vsetvli     %[vl], %[w], e32, m4, ta, ma   \n"
      "vmv.v.x     v0, %[x]                       \n"
      "vid.v       v4                             \n"
      "vmacc.vx    v0, %[dx], v4                  \n"

      "1:                                         \n"
      "vsra.vi     v4, v0, 16                     \n"
      "vsrl.vi     v8, v0, 9                      \n"
      "vand.vx     v8, v8, %[c_7f]                \n"
      "mul         %[vl_dx], %[vl], %[dx]         \n"
      "vadd.vx     v0, v0, %[vl_dx]               \n"
      "vsetvli     zero, zero, e16, m2, ta, ma    \n"
      "vnsrl.wi    v12, v8, 0                     \n"
      "vsetvli     zero, zero, e8, m1, ta, ma     \n"
      "vluxseg2ei32.v v16, (%[src_ptr]), v4       \n"
      "vwsubu.vv   v18, v17, v16                  \n"
      "vsetvli     zero, zero, e16, m2, ta, ma    \n"
      "vmul.vv     v18, v18, v12                  \n"
      "vadd.vx     v18, v18, %[c_64]              \n"
      "vsra.vi     v18, v18, 7                    \n"
      "vzext.vf2   v20, v16                       \n"
      "vadd.vv     v18, v18, v20                  \n"
      "vsetvli     zero, zero, e8, m1, ta, ma     \n"
      "vnsrl.wi    v16, v18, 0                    \n"
      "vse8.v      v16, (%[dst_ptr])              \n"
      "sub         %[w], %[w], %[vl]              \n"
      "add         %[dst_ptr], %[dst_ptr], %[vl]  \n"
      "vsetvli     %[vl], %[w], e32, m4, ta, ma   \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),       // %[w]
        [dst_ptr] "+r"(dst_ptr),   // %[dst_ptr]
        [vl] "=&r"(vl),            // %[vl]
        [vl_dx] "=&r"(vl_dx)       // %[vl_dx]
      : [src_ptr] "r"(src_ptr),    // %[src_ptr]
        [x] "r"(x),                // %[x]
        [dx] "r"(dx),              // %[dx]
        [c_7f] "r"(0x7f),          // %[c_7f]
        [c_64] "r"(64)             // %[c_64]
      : RVV_VL_CLOBBER "memory", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7",
        "v8", "v9", "v10", "v11", "v12", "v13", "v16", "v17", "v18", "v19",
        "v20", "v21");
}
#endif

#ifdef HAS_SCALEFILTERCOLS_16_RVV
void ScaleFilterCols_16_RVV(uint16_t* dst_ptr,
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
  if (dx > 0 && dx <= 0x20000) {
    int max_valid_end = (int)(x_last >> 16) + 2;
    size_t vl, base, load_n;
    const uint16_t* src_base;
    int vl_dx;
    asm volatile(
        "vsetvli        %[vl], %[w], e32, m4, ta, ma      \n"
        "vmv.v.x        v0, %[x]                          \n"
        "vid.v          v4                                \n"
        "vmacc.vx       v0, %[dx], v4                     \n"

        "1:                                               \n"
        "srli           %[base], %[x], 16                 \n"
        "sub            %[load_n], %[max_end], %[base]    \n"
        "slli           %[src_base], %[vl], 1             \n"
        "blt            %[load_n], %[src_base], 2f        \n"
        "mv             %[load_n], %[src_base]            \n"
        "2:                                               \n"
        "slli           %[src_base], %[base], 1           \n"
        "add            %[src_base], %[src_ptr], %[src_base]\n"
        "vsrl.vi        v4, v0, 16                        \n"
        "vsub.vx        v4, v4, %[base]                   \n"
        "vand.vx        v8, v0, %[c_ffff]                 \n"
        "mul            %[vl_dx], %[vl], %[dx]            \n"
        "vadd.vx        v0, v0, %[vl_dx]                  \n"
        "add            %[x], %[x], %[vl_dx]              \n"
        "vsetvli        zero, %[vl], e16, m2, ta, ma      \n"
        "vnsrl.wi       v20, v4, 0                        \n"
        "vsetvli        zero, %[load_n], e16, m4, ta, ma  \n"
        "vle16.v        v12, (%[src_base])                \n"
        "vsetvli        zero, %[vl], e16, m4, ta, ma      \n"
        "vrgather.vv    v16, v12, v20                     \n"
        "vadd.vi        v20, v20, 1                       \n"
        "vrgather.vv    v24, v12, v20                     \n"
        "vsetvli        zero, %[vl], e16, m2, ta, ma      \n"
        "vwsubu.vv      v20, v24, v16                     \n"
        "vsetvli        zero, %[vl], e32, m4, ta, ma      \n"
        "vzext.vf2      v12, v16                          \n"
        "vsll.vi        v12, v12, 16                      \n"
        "vadd.vx        v12, v12, %[c_8000]               \n"
        "vmacc.vv       v12, v20, v8                      \n"
        "vsetvli        zero, %[vl], e16, m2, ta, ma      \n"
        "vnsrl.wi       v16, v12, 16                      \n"
        "vse16.v        v16, (%[dst_ptr])                 \n"
        "sub            %[w], %[w], %[vl]                 \n"
        "slli           %[vl_dx], %[vl], 1                \n"
        "add            %[dst_ptr], %[dst_ptr], %[vl_dx]  \n"
        "vsetvli        %[vl], %[w], e32, m4, ta, ma      \n"
        "bgtz           %[w], 1b                          \n"
        : [w] "+r"(dst_width),           // %[w]
          [dst_ptr] "+r"(dst_ptr),       // %[dst_ptr]
          [x] "+r"(x),                   // %[x]
          [vl] "=&r"(vl),                // %[vl]
          [vl_dx] "=&r"(vl_dx),          // %[vl_dx]
          [base] "=&r"(base),            // %[base]
          [load_n] "=&r"(load_n),        // %[load_n]
          [src_base] "=&r"(src_base)     // %[src_base]
        : [src_ptr] "r"(src_ptr),        // %[src_ptr]
          [dx] "r"(dx),                  // %[dx]
          [max_end] "r"(max_valid_end),  // %[max_end]
          [c_ffff] "r"(0xffff),          // %[c_ffff]
          [c_8000] "r"(0x8000)           // %[c_8000]
        : RVV_VL_CLOBBER "vtype", "memory", "v0", "v1", "v2", "v3", "v4", "v5",
          "v6", "v7", "v8", "v9", "v10", "v11", "v12", "v13", "v14", "v15",
          "v16", "v17", "v18", "v19", "v20", "v21", "v22", "v23", "v24", "v25",
          "v26", "v27");
    return;
  }
  size_t vl;
  int vl_dx;
  asm volatile(
      "vsetvli        %[vl], %[w], e32, m4, ta, ma   \n"
      "vmv.v.x        v0, %[x]                       \n"
      "vid.v          v4                             \n"
      "vmacc.vx       v0, %[dx], v4                  \n"

      "1:                                            \n"
      "vsrl.vi        v4, v0, 16                     \n"
      "vsll.vi        v4, v4, 1                      \n"  // byte offset xi*2
      "vand.vx        v8, v0, %[c_ffff]              \n"  // f = x & 0xffff
      "mul            %[vl_dx], %[vl], %[dx]         \n"
      "vadd.vx        v0, v0, %[vl_dx]               \n"
      "vsetvli        zero, zero, e16, m2, ta, ma    \n"
      "vluxseg2ei32.v v16, (%[src_ptr]), v4          \n"  // v16=a, v18=b
      "vwsubu.vv      v20, v18, v16                  \n"  // b - a (e32,m4)
      "vsetvli        zero, zero, e32, m4, ta, ma    \n"
      "vzext.vf2      v24, v16                       \n"  // a (e32,m4)
      "vsll.vi        v24, v24, 16                   \n"  // a << 16
      "vadd.vx        v24, v24, %[c_8000]            \n"  // + 0x8000
      "vmacc.vv       v24, v20, v8                   \n"  // + (b - a) * f
      "vsetvli        zero, zero, e16, m2, ta, ma    \n"
      "vnsrl.wi       v16, v24, 16                   \n"  // >> 16 & narrow
      "vse16.v        v16, (%[dst_ptr])              \n"
      "sub            %[w], %[w], %[vl]              \n"
      "slli           %[vl_dx], %[vl], 1             \n"
      "add            %[dst_ptr], %[dst_ptr], %[vl_dx]\n"
      "vsetvli        %[vl], %[w], e32, m4, ta, ma   \n"
      "bgtz           %[w], 1b                       \n"
      : [w] "+r"(dst_width),      // %[w]
        [dst_ptr] "+r"(dst_ptr),  // %[dst_ptr]
        [vl] "=&r"(vl),           // %[vl]
        [vl_dx] "=&r"(vl_dx)      // %[vl_dx]
      : [src_ptr] "r"(src_ptr),   // %[src_ptr]
        [x] "r"(x),               // %[x]
        [dx] "r"(dx),             // %[dx]
        [c_ffff] "r"(0xffff),     // %[c_ffff]
        [c_8000] "r"(0x8000)      // %[c_8000]
      : RVV_VL_CLOBBER "vtype", "memory", "v0", "v1", "v2", "v3", "v4", "v5",
        "v6", "v7", "v8", "v9", "v10", "v11", "v16", "v17", "v18", "v19", "v20",
        "v21", "v22", "v23", "v24", "v25", "v26", "v27");
}
#endif

#ifdef HAS_SCALEARGBFILTERCOLS_RVV
void ScaleARGBFilterCols_RVV(uint8_t* dst_argb,
                             const uint8_t* src_argb,
                             int dst_width,
                             int x,
                             int dx) {
  if ((uintptr_t)src_argb & 3) {
    ScaleARGBFilterCols_C(dst_argb, src_argb, dst_width, x, dx);
    return;
  }
  int vl, vl_dx;
  asm volatile(
      "vsetvli     %[vl], %[w], e32, m2, ta, ma   \n"
      "vmv.v.x     v0, %[x]                       \n"
      "vid.v       v2                             \n"
      "vmacc.vx    v0, %[dx], v2                  \n"

      "1:          \n"
      // idx is x >> 16, byte index is (x >> 14) & ~3u
      "vsra.vi     v2, v0, 14                     \n"
      "vand.vi     v2, v2, -4                     \n"
      // Read Packed ARGB w/ byte index.
      "vluxseg2ei32.v v4, (%[src_argb]), v2        \n"
      // xf = (x >> 9) & 0x7f;
      "vsrl.vi     v8, v0, 9                      \n"
      "vand.vx     v8, v8, %[c_7f]                \n"
      "mul         %[vl_dx], %[vl], %[dx]         \n"
      "vadd.vx     v0, v0, %[vl_dx]               \n"
      // duplicate v_xf0_u32[i] from {0,0,0,f[i]} to {f[i],f[i],f[i],f[i]}
      "vmul.vx     v8, v8, %[c_01010101]          \n"
      // TODO(fbarchard): Replace 0x7f ^ f with 128-f.  bug=607.
      "vxor.vx     v10, v8, %[c_7f7f7f7f]         \n"
      "sub         %[w], %[w], %[vl]              \n"
      "slli        %[vl], %[vl], 2                \n"
      "vsetvli     zero, %[vl], e8, m2, ta, ma    \n"
      // ((a) * (0x7f ^ f) + (b)*f) >> 7
      "vwmulu.vv   v12, v4, v10                   \n"
      "vwmaccu.vv  v12, v6, v8                    \n"
      "vnsrl.wi    v4, v12, 7                     \n"
      "vse8.v      v4, (%[dst_argb])              \n"
      "add         %[dst_argb], %[dst_argb], %[vl]\n"
      "vsetvli     %[vl], %[w], e32, m2, ta, ma   \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),            // %[w]
        [dst_argb] "+r"(dst_argb),      // %[dst_argb]
        [vl] "=&r"(vl),                 // %[vl]
        [vl_dx] "=&r"(vl_dx)            // %[vl_dx]
      : [src_argb] "r"(src_argb),       // %[src_argb]
        [x] "r"(x),                     // %[x]
        [dx] "r"(dx),                   // %[dx]
        [c_7f] "r"(0x7f),               // %[c_7f]
        [c_01010101] "r"(0x01010101u),  // %[c_01010101]
        [c_7f7f7f7f] "r"(0x7f7f7f7fu)   // %[c_7f7f7f7f]
      : RVV_VL_CLOBBER "memory", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7",
        "v8", "v9", "v10", "v11", "v12", "v13", "v14", "v15");
}
#endif

#ifdef HAS_SCALEUVFILTERCOLS_RVV
void ScaleUVFilterCols_RVV(uint8_t* dst_uv,
                           const uint8_t* src_uv,
                           int dst_width,
                           int x,
                           int dx) {
  int vl, vl_dx;
#if defined(LIBYUV_USE_VLSEG)
  asm volatile(
      "vsetvli     %[vl], %[w], e32, m4, ta, ma   \n"
      "vmv.v.x     v0, %[x]                       \n"
      "vid.v       v4                             \n"
      "vmacc.vx    v0, %[dx], v4                  \n"

      "1:                                         \n"
      "vsra.vi     v4, v0, 15                     \n"
      "vand.vi     v4, v4, -2                     \n"
      "vsrl.vi     v8, v0, 9                      \n"
      "vand.vx     v8, v8, %[c_7f]                \n"
      "mul         %[vl_dx], %[vl], %[dx]         \n"
      "vadd.vx     v0, v0, %[vl_dx]               \n"
      "vsetvli     zero, zero, e16, m2, ta, ma    \n"
      "vnsrl.wi    v12, v8, 0                     \n"
      "vsetvli     zero, zero, e8, m1, ta, ma     \n"
      "vluxseg4ei32.v v16, (%[src_uv]), v4        \n"
      "vnsrl.wi    v14, v12, 0                    \n"
      "vrsub.vx    v15, v14, %[c_80]              \n"
      "vwmulu.vv   v20, v16, v15                  \n"
      "vwmaccu.vv  v20, v14, v18                  \n"
      "vwmulu.vv   v22, v17, v15                  \n"
      "vwmaccu.vv  v22, v14, v19                  \n"
      "vsetvli     zero, zero, e16, m2, ta, ma    \n"
      "vadd.vx     v20, v20, %[c_64]              \n"
      "vadd.vx     v22, v22, %[c_64]              \n"
      "vsetvli     zero, zero, e8, m1, ta, ma     \n"
      "vnsrl.wi    v16, v20, 7                    \n"
      "vnsrl.wi    v17, v22, 7                    \n"
      "vsseg2e8.v  v16, (%[dst_uv])               \n"
      "sub         %[w], %[w], %[vl]              \n"
      "slli        %[vl], %[vl], 1                \n"
      "add         %[dst_uv], %[dst_uv], %[vl]    \n"
      "vsetvli     %[vl], %[w], e32, m4, ta, ma   \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),    // %[w]
        [dst_uv] "+r"(dst_uv),  // %[dst_uv]
        [vl] "=&r"(vl),         // %[vl]
        [vl_dx] "=&r"(vl_dx)    // %[vl_dx]
      : [src_uv] "r"(src_uv),   // %[src_uv]
        [x] "r"(x),             // %[x]
        [dx] "r"(dx),           // %[dx]
        [c_7f] "r"(0x7f),       // %[c_7f]
        [c_80] "r"(0x80),       // %[c_80]
        [c_64] "r"(64)          // %[c_64]
      : "memory", RVV_VL_CLOBBER "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7",
        "v8", "v9", "v10", "v11", "v12", "v13", "v14", "v15", "v16", "v17",
        "v18", "v19", "v20", "v21", "v22", "v23");
#else
  asm volatile(
      "csrwi       vxrm, 0                        \n"
      "vsetvli     %[vl], %[w], e32, m4, ta, ma   \n"
      "vmv.v.x     v0, %[x]                       \n"
      "vid.v       v4                             \n"
      "vmacc.vx    v0, %[dx], v4                  \n"

      "1:                                         \n"
      "vsra.vi     v4, v0, 15                     \n"
      "vand.vi     v4, v4, -2                     \n"
      "vsrl.vi     v8, v0, 9                      \n"
      "vand.vx     v8, v8, %[c_7f]                \n"
      "mul         %[vl_dx], %[vl], %[dx]         \n"
      "vadd.vx     v0, v0, %[vl_dx]               \n"
      "vsetvli     zero, %[vl], e16, m2, ta, ma   \n"
      "vnsrl.wi    v12, v8, 0                     \n"
      "vsetvli     zero, %[vl], e8, m1, ta, ma    \n"
      "vluxseg4ei32.v v16, (%[src_uv]), v4        \n"
      "vnsrl.wi    v14, v12, 0                    \n"
      "vrsub.vx    v15, v14, %[c_80]              \n"
      "vwmulu.vv   v20, v16, v15                  \n"
      "vwmaccu.vv  v20, v14, v18                  \n"
      "vwmulu.vv   v22, v17, v15                  \n"
      "vwmaccu.vv  v22, v14, v19                  \n"
      "vnclipu.wi  v16, v20, 7                    \n"
      "vnclipu.wi  v17, v22, 7                    \n"
      // Interleave U and V: u + v * 256 = (u + v) + v * 255. The scalar of a
      // widening multiply is SEW (8 bits) wide, so 256 can not be used.
      "vwaddu.vv   v20, v16, v17                  \n"
      "vwmaccu.vx  v20, %[c_255], v17             \n"
      "sub         %[w], %[w], %[vl]              \n"
      "slli        %[vl], %[vl], 1                \n"
      "vsetvli     zero, %[vl], e8, m2, ta, ma    \n"
      "vse8.v      v20, (%[dst_uv])               \n"
      "add         %[dst_uv], %[dst_uv], %[vl]    \n"
      "vsetvli     %[vl], %[w], e32, m4, ta, ma   \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),    // %[w]
        [dst_uv] "+r"(dst_uv),  // %[dst_uv]
        [vl] "=&r"(vl),         // %[vl]
        [vl_dx] "=&r"(vl_dx)    // %[vl_dx]
      : [src_uv] "r"(src_uv),   // %[src_uv]
        [x] "r"(x),             // %[x]
        [dx] "r"(dx),           // %[dx]
        [c_7f] "r"(0x7f),       // %[c_7f]
        [c_80] "r"(0x80),       // %[c_80]
        [c_255] "r"(255)        // %[c_255]
      : "memory", RVV_VL_CLOBBER "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7",
        "v8", "v9", "v10", "v11", "v12", "v13", "v14", "v15", "v16", "v17",
        "v18", "v19", "v20", "v21", "v22", "v23");
#endif
}
#endif

#ifdef HAS_SCALEADDROW_RVV
void ScaleAddRow_RVV(const uint8_t* src_ptr, uint16_t* dst_ptr, int src_width) {
  int vl;
  asm volatile(
      "1:          \n"
      "vsetvli     %[vl], %[w], e8, m2, ta, ma    \n"
      "vle16.v     v8, (%[dst_ptr])               \n"
      "vle8.v      v16, (%[src_ptr])              \n"
      // Use widening multiply-add instead of widening + add
      "vwmaccu.vx  v8, %[one], v16                \n"
      "vse16.v     v8, (%[dst_ptr])               \n"
      "sub         %[w], %[w], %[vl]              \n"
      "add         %[src_ptr], %[src_ptr], %[vl]  \n"
      "slli        %[vl], %[vl], 1                \n"
      "add         %[dst_ptr], %[dst_ptr], %[vl]  \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(src_width),      // %[w]
        [src_ptr] "+r"(src_ptr),  // %[src_ptr]
        [dst_ptr] "+r"(dst_ptr),  // %[dst_ptr]
        [vl] "=&r"(vl)            // %[vl]
      : [one] "r"(1)              // %[one]
      : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11", "v16", "v17");
}
#endif

#ifdef HAS_SCALEADDROW_16_RVV
void ScaleAddRow_16_RVV(const uint16_t* src_ptr,
                        uint32_t* dst_ptr,
                        int src_width) {
  int vl;
  asm volatile(
      "1:          \n"
      "vsetvli     %[vl], %[w], e16, m4, ta, ma   \n"
      "vle32.v     v8, (%[dst_ptr])               \n"
      "vle16.v     v16, (%[src_ptr])              \n"
      "vwaddu.wv   v8, v8, v16                    \n"
      "vse32.v     v8, (%[dst_ptr])               \n"
      "sub         %[w], %[w], %[vl]              \n"
      "slli        %[vl], %[vl], 1                \n"
      "add         %[src_ptr], %[src_ptr], %[vl]  \n"
      "slli        %[vl], %[vl], 1                \n"
      "add         %[dst_ptr], %[dst_ptr], %[vl]  \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(src_width),      // %[w]
        [src_ptr] "+r"(src_ptr),  // %[src_ptr]
        [dst_ptr] "+r"(dst_ptr),  // %[dst_ptr]
        [vl] "=&r"(vl)            // %[vl]
      :
      : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11", "v12", "v13", "v14",
        "v15", "v16", "v17", "v18", "v19");
}
#endif

#ifdef HAS_SCALEARGBROWDOWN2_RVV
void ScaleARGBRowDown2_RVV(const uint8_t* src_argb,
                           ptrdiff_t src_stride,
                           uint8_t* dst_argb,
                           int dst_width) {
  (void)src_stride;
  int vl;
#ifdef __riscv_zve64x
  // Load and store with e8 so ARGB pointers do not need 8 byte alignment.
  size_t n;
  asm volatile(
      "1:          \n"
      "vsetvli     %[vl], %[w], e32, m4, ta, ma   \n"
      "slli        %[n], %[vl], 3                 \n"
      "vsetvli     zero, %[n], e8, m8, ta, ma     \n"
      "vle8.v      v8, (%[src])                   \n"
      "add         %[src], %[src], %[n]           \n"
      "vsetvli     zero, %[vl], e32, m4, ta, ma   \n"
      "vnsrl.wx    v16, v8, %[c32]                \n"
      "slli        %[n], %[vl], 2                 \n"
      "vsetvli     zero, %[n], e8, m4, ta, ma     \n"
      "vse8.v      v16, (%[dst])                  \n"
      "add         %[dst], %[dst], %[n]           \n"
      "sub         %[w], %[w], %[vl]              \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),   // %[w]
        [src] "+r"(src_argb),  // %[src]
        [dst] "+r"(dst_argb),  // %[dst]
        [vl] "=&r"(vl),        // %[vl]
        [n] "=&r"(n)           // %[n]
      : [c32] "r"(32)          // %[c32]
      : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11", "v12", "v13", "v14",
        "v15", "v16", "v17", "v18", "v19");
#else
  if (((uintptr_t)src_argb | (uintptr_t)dst_argb) & 3) {
    ScaleARGBRowDown2_C(src_argb, src_stride, dst_argb, dst_width);
    return;
  }
  asm volatile(
      "1:          \n"
      "vsetvli     %[vl], %[w], e32, m4, ta, ma   \n"
      "vlseg2e32.v v8, (%[src])                   \n"
      "vse32.v     v12, (%[dst])                  \n"
      "sub         %[w], %[w], %[vl]              \n"
      "slli        %[vl], %[vl], 2                \n"
      "add         %[dst], %[dst], %[vl]          \n"
      "slli        %[vl], %[vl], 1                \n"
      "add         %[src], %[src], %[vl]          \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),   // %[w]
        [src] "+r"(src_argb),  // %[src]
        [dst] "+r"(dst_argb),  // %[dst]
        [vl] "=&r"(vl)         // %[vl]
      :
      : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11", "v12", "v13", "v14",
        "v15");
#endif
}
#endif

#ifdef HAS_SCALEARGBROWDOWN2BOX_RVV
void ScaleARGBRowDown2Box_RVV(const uint8_t* src_argb,
                              ptrdiff_t src_stride,
                              uint8_t* dst_argb,
                              int dst_width) {
  int vl;
#ifdef __riscv_zve64x
  // Load with e8 so ARGB pointers do not need 8 byte alignment.
  size_t n;
  asm volatile(
      "add         %[src1], %[src0], %[src1]      \n"

      "1:          \n"
      "vsetvli     %[vl], %[w], e32, m2, ta, ma   \n"
      "slli        %[n], %[vl], 3                 \n"
      "vsetvli     zero, %[n], e8, m4, ta, ma     \n"
      "vle8.v      v8, (%[src0])                  \n"
      "vle8.v      v12, (%[src1])                 \n"
      "add         %[src0], %[src0], %[n]         \n"
      "add         %[src1], %[src1], %[n]         \n"
      "vsetvli     zero, %[vl], e32, m2, ta, ma   \n"
      "sub         %[w], %[w], %[vl]              \n"
      "vnsrl.wi    v16, v8, 0                     \n"
      "vnsrl.wx    v18, v8, %[c32]                \n"
      "vnsrl.wi    v20, v12, 0                    \n"
      "vnsrl.wx    v22, v12, %[c32]               \n"
      "slli        %[vl], %[vl], 2                \n"
      "vsetvli     zero, %[vl], e8, m2, ta, ma    \n"
      "vwaddu.vx   v8, v16, %[c2]                 \n"
      "vwaddu.wv   v8, v8, v18                    \n"
      "vwaddu.wv   v8, v8, v20                    \n"
      "vwaddu.wv   v8, v8, v22                    \n"
      "vnsrl.wi    v16, v8, 2                     \n"
      "vse8.v      v16, (%[dst_argb])             \n"
      "add         %[dst_argb], %[dst_argb], %[vl]\n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),        // %[w]
        [src0] "+r"(src_argb),      // %[src0]
        [src1] "+r"(src_stride),    // %[src1]
        [dst_argb] "+r"(dst_argb),  // %[dst_argb]
        [vl] "=&r"(vl),             // %[vl]
        [n] "=&r"(n)                // %[n]
      : [c2] "r"(2),                // %[c2]
        [c32] "r"(32)               // %[c32]
      : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11", "v12", "v13", "v14",
        "v15", "v16", "v17", "v18", "v19", "v20", "v21", "v22", "v23");
#else
  if (((uintptr_t)src_argb | (uintptr_t)src_stride) & 3) {
    ScaleARGBRowDown2Box_C(src_argb, src_stride, dst_argb, dst_width);
    return;
  }
  asm volatile(
      "add         %[src1], %[src0], %[src1]      \n"

      "1:          \n"
      "vsetvli     %[vl], %[w], e32, m2, ta, ma   \n"
      "vlseg2e32.v v16, (%[src0])                 \n"
      "vlseg2e32.v v20, (%[src1])                 \n"
      "sub         %[w], %[w], %[vl]              \n"
      "slli        %[vl], %[vl], 2                \n"
      "vsetvli     zero, %[vl], e8, m2, ta, ma    \n"
      "vwaddu.vx   v8, v16, %[c2]                 \n"
      "vwaddu.wv   v8, v8, v18                    \n"
      "vwaddu.wv   v8, v8, v20                    \n"
      "vwaddu.wv   v8, v8, v22                    \n"
      "vnsrl.wi    v16, v8, 2                     \n"
      "vse8.v      v16, (%[dst_argb])             \n"
      "add         %[dst_argb], %[dst_argb], %[vl]\n"
      "slli        %[vl], %[vl], 1                \n"
      "add         %[src0], %[src0], %[vl]        \n"
      "add         %[src1], %[src1], %[vl]        \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),        // %[w]
        [src0] "+r"(src_argb),      // %[src0]
        [src1] "+r"(src_stride),    // %[src1]
        [dst_argb] "+r"(dst_argb),  // %[dst_argb]
        [vl] "=&r"(vl)              // %[vl]
      : [c2] "r"(2)                 // %[c2]
      : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11", "v16", "v17", "v18",
        "v19", "v20", "v21", "v22", "v23");
#endif
}
#endif

#ifdef HAS_SCALEARGBROWDOWNEVEN_RVV
void ScaleARGBRowDownEven_RVV(const uint8_t* src_argb,
                              ptrdiff_t src_stride,
                              int src_stepx,
                              uint8_t* dst_argb,
                              int dst_width) {
  if (((uintptr_t)src_argb | (uintptr_t)dst_argb) & 3) {
    ScaleARGBRowDownEven_C(src_argb, src_stride, src_stepx, dst_argb,
                           dst_width);
    return;
  }
  (void)src_stride;
  int vl;
  ptrdiff_t src_step;
  asm volatile(
      "1:          \n"
      "vsetvli     %[vl], %[w], e32, m4, ta, ma   \n"
      "vlse32.v    v8, (%[src]), %[stride_byte]   \n"
      "vse32.v     v8, (%[dst])                   \n"
      "sub         %[w], %[w], %[vl]              \n"
      "mul         %[src_step], %[vl], %[stride_byte]\n"
      "add         %[src], %[src], %[src_step]    \n"
      "slli        %[vl], %[vl], 2                \n"
      "add         %[dst], %[dst], %[vl]          \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),                         // %[w]
        [src] "+r"(src_argb),                        // %[src]
        [dst] "+r"(dst_argb),                        // %[dst]
        [vl] "=&r"(vl),                              // %[vl]
        [src_step] "=&r"(src_step)                   // %[src_step]
      : [stride_byte] "r"((ptrdiff_t)src_stepx * 4)  // %[stride_byte]
      : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11");
}
#endif

#ifdef HAS_SCALEARGBROWDOWNEVENBOX_RVV
void ScaleARGBRowDownEvenBox_RVV(const uint8_t* src_argb,
                                 ptrdiff_t src_stride,
                                 int src_stepx,
                                 uint8_t* dst_argb,
                                 int dst_width) {
  if (((uintptr_t)src_argb | (uintptr_t)src_stride) & 3) {
    ScaleARGBRowDownEvenBox_C(src_argb, src_stride, src_stepx, dst_argb,
                              dst_width);
    return;
  }
  int vl;
  ptrdiff_t src_step;
  asm volatile(
      "add         %[src1], %[src0], %[src1]      \n"

      "1:          \n"
      "vsetvli     %[vl], %[w], e32, m2, ta, ma   \n"
      "vlsseg2e32.v v16, (%[src0]), %[stride_byte] \n"
      "vlsseg2e32.v v20, (%[src1]), %[stride_byte] \n"
      "sub         %[w], %[w], %[vl]              \n"
      "mul         %[src_step], %[vl], %[stride_byte]\n"
      "slli        %[vl], %[vl], 2                \n"
      "vsetvli     zero, %[vl], e8, m2, ta, ma    \n"
      "vwaddu.vx   v8, v16, %[c2]                 \n"
      "vwaddu.wv   v8, v8, v18                    \n"
      "vwaddu.wv   v8, v8, v20                    \n"
      "vwaddu.wv   v8, v8, v22                    \n"
      "vnsrl.wi    v16, v8, 2                     \n"
      "vse8.v      v16, (%[dst_argb])             \n"
      "add         %[src0], %[src0], %[src_step]  \n"
      "add         %[src1], %[src1], %[src_step]  \n"
      "add         %[dst_argb], %[dst_argb], %[vl]\n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),                          // %[w]
        [src0] "+r"(src_argb),                        // %[src0]
        [src1] "+r"(src_stride),                      // %[src1]
        [dst_argb] "+r"(dst_argb),                    // %[dst_argb]
        [vl] "=&r"(vl),                               // %[vl]
        [src_step] "=&r"(src_step)                    // %[src_step]
      : [stride_byte] "r"((ptrdiff_t)src_stepx * 4),  // %[stride_byte]
        [c2] "r"(2)                                   // %[c2]
      : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11", "v16", "v17", "v18",
        "v19", "v20", "v21", "v22", "v23");
}
#endif

#ifdef HAS_SCALEROWDOWN2_RVV
void ScaleRowDown2_RVV(const uint8_t* src_ptr,
                       ptrdiff_t src_stride,
                       uint8_t* dst,
                       int dst_width) {
  (void)src_stride;
  int vl;
  size_t n;
  asm volatile(
      "1:          \n"
      "vsetvli     %[vl], %[w], e8, m2, ta, ma    \n"
      "slli        %[n], %[vl], 1                 \n"
      "vsetvli     zero, %[n], e8, m4, ta, ma     \n"
      "vle8.v      v8, (%[src_ptr])               \n"
      "add         %[src_ptr], %[src_ptr], %[n]   \n"
      "vsetvli     zero, %[vl], e8, m2, ta, ma    \n"
      "vnsrl.wi    v16, v8, 8                     \n"
      "vse8.v      v16, (%[dst])                  \n"
      "sub         %[w], %[w], %[vl]              \n"
      "add         %[dst], %[dst], %[vl]          \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),      // %[w]
        [src_ptr] "+r"(src_ptr),  // %[src_ptr]
        [dst] "+r"(dst),          // %[dst]
        [vl] "=&r"(vl),           // %[vl]
        [n] "=&r"(n)              // %[n]
      :
      : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11", "v16", "v17");
}
#endif

#ifdef HAS_SCALEROWDOWN2BOX_RVV
void ScaleRowDown2Box_RVV(const uint8_t* src_ptr,
                          ptrdiff_t src_stride,
                          uint8_t* dst,
                          int dst_width) {
  int vl;
  size_t n;
  asm volatile(
      "add         %[t], %[s], %[t]               \n"

      "1:          \n"
      "vsetvli     %[vl], %[w], e8, m2, ta, ma    \n"
      "slli        %[n], %[vl], 1                 \n"
      "vsetvli     zero, %[n], e8, m4, ta, ma     \n"
      "vle8.v      v8, (%[s])                     \n"
      "vle8.v      v12, (%[t])                    \n"
      "add         %[s], %[s], %[n]               \n"
      "add         %[t], %[t], %[n]               \n"
      "vsetvli     zero, %[vl], e8, m2, ta, ma    \n"
      "vnsrl.wi    v16, v8, 0                     \n"
      "vnsrl.wi    v18, v8, 8                     \n"
      "vnsrl.wi    v20, v12, 0                    \n"
      "vnsrl.wi    v22, v12, 8                    \n"
      "vwaddu.vx   v8, v16, %[c2]                 \n"
      "vwaddu.wv   v8, v8, v18                    \n"
      "vwaddu.wv   v8, v8, v20                    \n"
      "vwaddu.wv   v8, v8, v22                    \n"
      "vnsrl.wi    v16, v8, 2                     \n"
      "vse8.v      v16, (%[dst])                  \n"
      "sub         %[w], %[w], %[vl]              \n"
      "add         %[dst], %[dst], %[vl]          \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),   // %[w]
        [s] "+r"(src_ptr),     // %[s]
        [t] "+r"(src_stride),  // %[t]
        [dst] "+r"(dst),       // %[dst]
        [vl] "=&r"(vl),        // %[vl]
        [n] "=&r"(n)           // %[n]
      : [c2] "r"(2)            // %[c2]
      : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11", "v12", "v13", "v14",
        "v15", "v16", "v17", "v18", "v19", "v20", "v21", "v22", "v23");
}
#endif

#ifdef HAS_SCALEROWDOWN2_16_RVV
void ScaleRowDown2_16_RVV(const uint16_t* src_ptr,
                          ptrdiff_t src_stride,
                          uint16_t* dst,
                          int dst_width) {
  (void)src_stride;
  size_t vl, n;
  asm volatile(
      "1:          \n"
      "vsetvli     %[vl], %[w], e16, m4, ta, ma   \n"
      "slli        %[n], %[vl], 1                 \n"
      "vsetvli     zero, %[n], e16, m8, ta, ma    \n"
      "vle16.v     v8, (%[src_ptr])               \n"
      "slli        %[n], %[n], 1                  \n"
      "add         %[src_ptr], %[src_ptr], %[n]   \n"
      "vsetvli     zero, %[vl], e16, m4, ta, ma   \n"
      "vnsrl.wi    v16, v8, 16                    \n"
      "vse16.v     v16, (%[dst])                  \n"
      "sub         %[w], %[w], %[vl]              \n"
      "slli        %[vl], %[vl], 1                \n"
      "add         %[dst], %[dst], %[vl]          \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),      // %[w]
        [src_ptr] "+r"(src_ptr),  // %[src_ptr]
        [dst] "+r"(dst),          // %[dst]
        [vl] "=&r"(vl),           // %[vl]
        [n] "=&r"(n)              // %[n]
      :
      : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11", "v12", "v13", "v14",
        "v15", "v16", "v17", "v18", "v19");
}
#endif

#ifdef HAS_SCALEROWDOWN2BOX_16_RVV
void ScaleRowDown2Box_16_RVV(const uint16_t* src_ptr,
                             ptrdiff_t src_stride,
                             uint16_t* dst,
                             int dst_width) {
  const uint16_t* t = src_ptr + src_stride;
  size_t vl, n;
  asm volatile(
      "1:          \n"
      "vsetvli     %[vl], %[w], e16, m2, ta, ma   \n"
      "slli        %[n], %[vl], 1                 \n"
      "vsetvli     zero, %[n], e16, m4, ta, ma    \n"
      "vle16.v     v8, (%[s])                     \n"
      "vle16.v     v12, (%[t])                    \n"
      "slli        %[n], %[n], 1                  \n"
      "add         %[s], %[s], %[n]               \n"
      "add         %[t], %[t], %[n]               \n"
      "vsetvli     zero, %[vl], e16, m2, ta, ma   \n"
      "vnsrl.wi    v16, v8, 0                     \n"
      "vnsrl.wi    v18, v8, 16                    \n"
      "vnsrl.wi    v20, v12, 0                    \n"
      "vnsrl.wi    v22, v12, 16                   \n"
      "vwaddu.vx   v8, v16, %[c2]                 \n"
      "vwaddu.wv   v8, v8, v18                    \n"
      "vwaddu.wv   v8, v8, v20                    \n"
      "vwaddu.wv   v8, v8, v22                    \n"
      "vnsrl.wi    v16, v8, 2                     \n"
      "vse16.v     v16, (%[dst])                  \n"
      "sub         %[w], %[w], %[vl]              \n"
      "slli        %[vl], %[vl], 1                \n"
      "add         %[dst], %[dst], %[vl]          \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),  // %[w]
        [s] "+r"(src_ptr),    // %[s]
        [t] "+r"(t),          // %[t]
        [dst] "+r"(dst),      // %[dst]
        [vl] "=&r"(vl),       // %[vl]
        [n] "=&r"(n)          // %[n]
      : [c2] "r"(2)           // %[c2]
      : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11", "v12", "v13", "v14",
        "v15", "v16", "v17", "v18", "v19", "v20", "v21", "v22", "v23");
}
#endif

#ifdef HAS_SCALEROWDOWN4_RVV
void ScaleRowDown4_RVV(const uint8_t* src_ptr,
                       ptrdiff_t src_stride,
                       uint8_t* dst_ptr,
                       int dst_width) {
  (void)src_stride;
  int vl;
  size_t n;
  asm volatile(
      "1:          \n"
      "vsetvli     %[vl], %[w], e16, m4, ta, ma   \n"
      "slli        %[n], %[vl], 2                 \n"
      "vsetvli     zero, %[n], e8, m8, ta, ma     \n"
      "vle8.v      v8, (%[src_ptr])               \n"
      "add         %[src_ptr], %[src_ptr], %[n]   \n"
      "vsetvli     zero, %[vl], e16, m4, ta, ma   \n"
      "vnsrl.wi    v16, v8, 16                    \n"
      "vsetvli     zero, zero, e8, m2, ta, ma     \n"
      "vnsrl.wi    v8, v16, 0                     \n"
      "vse8.v      v8, (%[dst_ptr])               \n"
      "sub         %[w], %[w], %[vl]              \n"
      "add         %[dst_ptr], %[dst_ptr], %[vl]  \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),      // %[w]
        [src_ptr] "+r"(src_ptr),  // %[src_ptr]
        [dst_ptr] "+r"(dst_ptr),  // %[dst_ptr]
        [vl] "=&r"(vl),           // %[vl]
        [n] "=&r"(n)              // %[n]
      :
      : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11", "v12", "v13", "v14",
        "v15", "v16", "v17", "v18", "v19");
}
#endif

#ifdef HAS_SCALEROWDOWN4BOX_RVV
void ScaleRowDown4Box_RVV(const uint8_t* src_ptr,
                          ptrdiff_t src_stride,
                          uint8_t* dst_ptr,
                          int dst_width) {
  const uint8_t* src_ptr1;
  const uint8_t* src_ptr2;
  int vl, vl2;
  asm volatile(
      "add         %[src_ptr1], %[src_ptr], %[src_ptr3]\n"
      "add         %[src_ptr2], %[src_ptr1], %[src_ptr3]\n"
      "add         %[src_ptr3], %[src_ptr2], %[src_ptr3]\n"

      "1:          \n"
      "vsetvli     %[vl], %[w], e8, m1, ta, ma    \n"
      "slli        %[vl2], %[vl], 2               \n"
      "vsetvli     zero, %[vl2], e8, m4, ta, ma   \n"
      "vle8.v      v8, (%[src_ptr])               \n"
      "vle8.v      v12, (%[src_ptr1])             \n"
      "vwaddu.vv   v16, v8, v12                   \n"
      "vle8.v      v8, (%[src_ptr2])              \n"
      "vle8.v      v12, (%[src_ptr3])             \n"
      "vwaddu.wv   v16, v16, v8                   \n"
      "vwaddu.wv   v16, v16, v12                  \n"
      "srli        %[vl2], %[vl2], 1              \n"
      "vsetvli     zero, %[vl2], e16, m4, ta, ma  \n"
      "vnsrl.wi    v8, v16, 0                     \n"
      "vnsrl.wi    v12, v16, 16                   \n"
      "vadd.vv     v16, v8, v12                   \n"
      "vsetvli     zero, %[vl], e16, m2, ta, ma   \n"
      "vnsrl.wi    v8, v16, 0                     \n"
      "vnsrl.wi    v10, v16, 16                   \n"
      "vadd.vv     v8, v8, v10                    \n"
      "vadd.vi     v8, v8, 8                      \n"
      "vsetvli     zero, zero, e8, m1, ta, ma     \n"
      "vnsrl.wi    v16, v8, 4                     \n"
      "vse8.v      v16, (%[dst_ptr])              \n"
      "sub         %[w], %[w], %[vl]              \n"
      "add         %[dst_ptr], %[dst_ptr], %[vl]  \n"
      "slli        %[vl2], %[vl], 2               \n"
      "add         %[src_ptr], %[src_ptr], %[vl2] \n"
      "add         %[src_ptr1], %[src_ptr1], %[vl2]\n"
      "add         %[src_ptr2], %[src_ptr2], %[vl2]\n"
      "add         %[src_ptr3], %[src_ptr3], %[vl2]\n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),          // %[w]
        [src_ptr] "+r"(src_ptr),      // %[src_ptr]
        [src_ptr1] "=&r"(src_ptr1),   // %[src_ptr1]
        [src_ptr2] "=&r"(src_ptr2),   // %[src_ptr2]
        [src_ptr3] "+r"(src_stride),  // %[src_ptr3]
        [dst_ptr] "+r"(dst_ptr),      // %[dst_ptr]
        [vl] "=&r"(vl),               // %[vl]
        [vl2] "=&r"(vl2)              // %[vl2]
      :
      : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11", "v12", "v13", "v14",
        "v15", "v16", "v17", "v18", "v19", "v20", "v21", "v22", "v23");
}
#endif

#if !defined(LIBYUV_USE_VLSEG) || defined(HAS_SCALEROWDOWN34_16_RVV) || \
    defined(HAS_SCALEROWDOWN38_16_RVV) ||                               \
    defined(HAS_SCALEROWDOWN38_2_BOX_16_RVV) ||                         \
    defined(HAS_SCALEROWDOWN38_3_BOX_16_RVV)
#if !defined(LIBYUV_USE_VLSEG) && (defined(HAS_SCALEROWDOWN34_0_BOX_RVV) || \
                                   defined(HAS_SCALEROWDOWN34_1_BOX_RVV))
static const uint8_t kDown34Idx[96] = {
    0,   1,   2,   4,   5,   6,   8,   9,   10,  12,  13,  14,  16,  17,
    18,  20,  21,  22,  24,  25,  26,  28,  29,  30,  32,  33,  34,  36,
    37,  38,  40,  41,  42,  44,  45,  46,  48,  49,  50,  52,  53,  54,
    56,  57,  58,  60,  61,  62,  64,  65,  66,  68,  69,  70,  72,  73,
    74,  76,  77,  78,  80,  81,  82,  84,  85,  86,  88,  89,  90,  92,
    93,  94,  96,  97,  98,  100, 101, 102, 104, 105, 106, 108, 109, 110,
    112, 113, 114, 116, 117, 118, 120, 121, 122, 124, 125, 126};
#endif

#if (!defined(LIBYUV_USE_VLSEG) && defined(HAS_SCALEROWDOWN34_RVV)) || \
    defined(HAS_SCALEROWDOWN34_16_RVV)
// Point sample pixels 0, 1 and 3 of every 4, matching ScaleRowDown34_C.
static const uint8_t kDown34PointIdx[96] = {
    0,   1,   3,   4,   5,   7,   8,   9,   11,  12,  13,  15,  16,  17,
    19,  20,  21,  23,  24,  25,  27,  28,  29,  31,  32,  33,  35,  36,
    37,  39,  40,  41,  43,  44,  45,  47,  48,  49,  51,  52,  53,  55,
    56,  57,  59,  60,  61,  63,  64,  65,  67,  68,  69,  71,  72,  73,
    75,  76,  77,  79,  80,  81,  83,  84,  85,  87,  88,  89,  91,  92,
    93,  95,  96,  97,  99,  100, 101, 103, 104, 105, 107, 108, 109, 111,
    112, 113, 115, 116, 117, 119, 120, 121, 123, 124, 125, 127};
#endif

#if !defined(LIBYUV_USE_VLSEG) && (defined(HAS_SCALEROWDOWN34_0_BOX_RVV) || \
                                   defined(HAS_SCALEROWDOWN34_1_BOX_RVV))
static const uint8_t kDown34WeightA[96] = {
    3, 2, 1, 3, 2, 1, 3, 2, 1, 3, 2, 1, 3, 2, 1, 3, 2, 1, 3, 2, 1, 3, 2, 1,
    3, 2, 1, 3, 2, 1, 3, 2, 1, 3, 2, 1, 3, 2, 1, 3, 2, 1, 3, 2, 1, 3, 2, 1,
    3, 2, 1, 3, 2, 1, 3, 2, 1, 3, 2, 1, 3, 2, 1, 3, 2, 1, 3, 2, 1, 3, 2, 1,
    3, 2, 1, 3, 2, 1, 3, 2, 1, 3, 2, 1, 3, 2, 1, 3, 2, 1, 3, 2, 1, 3, 2, 1};
#endif

#if defined(HAS_SCALEROWDOWN38_RVV) ||          \
    defined(HAS_SCALEROWDOWN38_2_BOX_RVV) ||    \
    defined(HAS_SCALEROWDOWN38_3_BOX_RVV) ||    \
    defined(HAS_SCALEROWDOWN38_16_RVV) ||       \
    defined(HAS_SCALEROWDOWN38_2_BOX_16_RVV) || \
    defined(HAS_SCALEROWDOWN38_3_BOX_16_RVV)
static const uint8_t kDown38IdxA[48] = {
    0,  3,  6,  8,  11, 14, 16,  19,  22,  24,  27,  30,  32,  35,  38,  40,
    43, 46, 48, 51, 54, 56, 59,  62,  64,  67,  70,  72,  75,  78,  80,  83,
    86, 88, 91, 94, 96, 99, 102, 104, 107, 110, 112, 115, 118, 120, 123, 126};
#endif

#if defined(HAS_SCALEROWDOWN38_2_BOX_RVV) ||    \
    defined(HAS_SCALEROWDOWN38_3_BOX_RVV) ||    \
    defined(HAS_SCALEROWDOWN38_2_BOX_16_RVV) || \
    defined(HAS_SCALEROWDOWN38_3_BOX_16_RVV)
static const uint8_t kDown38Mask[6] = {0xdb, 0xb6, 0x6d, 0xdb, 0xb6, 0x6d};
#endif
#endif  // !defined(LIBYUV_USE_VLSEG) || ...

#ifdef HAS_SCALEROWDOWN34_RVV
void ScaleRowDown34_RVV(const uint8_t* src_ptr,
                        ptrdiff_t src_stride,
                        uint8_t* dst_ptr,
                        int dst_width) {
  (void)src_stride;
  dst_width /= 3;
#if defined(LIBYUV_USE_VLSEG)
  int vl;
  asm volatile(
      "1:          \n"
      "vsetvli     %[vl], %[w], e8, m2, ta, ma    \n"
      "vlseg4e8.v  v8, (%[src_ptr])               \n"
      "vmv2r.v     v12, v14                       \n"
      "vsseg3e8.v  v8, (%[dst_ptr])               \n"
      "sub         %[w], %[w], %[vl]              \n"
      "add         %[dst_ptr], %[dst_ptr], %[vl]  \n"
      "slli        %[vl], %[vl], 1                \n"
      "add         %[dst_ptr], %[dst_ptr], %[vl]  \n"
      "slli        %[vl], %[vl], 1                \n"
      "add         %[src_ptr], %[src_ptr], %[vl]  \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),      // %[w]
        [src_ptr] "+r"(src_ptr),  // %[src_ptr]
        [dst_ptr] "+r"(dst_ptr),  // %[dst_ptr]
        [vl] "=&r"(vl)            // %[vl]
      :
      : "memory", RVV_VL_CLOBBER "v8", "v9", "v10", "v11", "v12", "v13", "v14",
        "v15");
#else
  size_t w_len = (size_t)dst_width;
  size_t vl, max_vl, tmp;
  asm volatile(
      "vsetvli     %[max_vl], zero, e8, m1, ta, ma\n"
      "srli        %[max_vl], %[max_vl], 2        \n"
      "li          %[tmp], 32                     \n"
      "bltu        %[max_vl], %[tmp], 0f          \n"
      "mv          %[max_vl], %[tmp]              \n"
      "0:          \n"
      "slli        %[tmp], %[max_vl], 1           \n"
      "add         %[tmp], %[tmp], %[max_vl]      \n"
      "vsetvli     zero, %[tmp], e8, m1, ta, ma   \n"
      "vle8.v      v28, (%[idx])                  \n"

      "1:          \n"
      "mv          %[vl], %[w]                    \n"
      "bltu        %[w], %[max_vl], 2f            \n"
      "mv          %[vl], %[max_vl]               \n"
      "2:          \n"
      "slli        %[tmp], %[vl], 2               \n"
      "vsetvli     zero, %[tmp], e8, m1, ta, ma   \n"
      "vle8.v      v8, (%[src_ptr])               \n"
      "add         %[src_ptr], %[src_ptr], %[tmp] \n"
      "slli        %[tmp], %[vl], 1               \n"
      "add         %[tmp], %[tmp], %[vl]          \n"
      "vsetvli     zero, %[tmp], e8, m1, ta, ma   \n"
      "vrgather.vv v10, v8, v28                   \n"
      "vse8.v      v10, (%[dst_ptr])              \n"
      "add         %[dst_ptr], %[dst_ptr], %[tmp] \n"
      "sub         %[w], %[w], %[vl]              \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(w_len),            // %[w]
        [src_ptr] "+r"(src_ptr),    // %[src_ptr]
        [dst_ptr] "+r"(dst_ptr),    // %[dst_ptr]
        [vl] "=&r"(vl),             // %[vl]
        [max_vl] "=&r"(max_vl),     // %[max_vl]
        [tmp] "=&r"(tmp)            // %[tmp]
      : [idx] "r"(kDown34PointIdx)  // %[idx]
      : "memory", RVV_VL_CLOBBER "v8", "v10", "v28");
#endif
}
#endif

#ifdef HAS_SCALEROWDOWN34_0_BOX_RVV
void ScaleRowDown34_0_Box_RVV(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* dst_ptr,
                              int dst_width) {
  dst_width /= 3;
#if defined(LIBYUV_USE_VLSEG)
  const uint8_t* t;
  int vl;
  // NOTE: To match behavior on other platforms, vxrm (fixed-point rounding mode
  // register) is set to round-to-nearest-up mode(0).
  asm volatile(
      "add         %[t], %[s], %[src_stride]      \n"
      "csrwi       vxrm, 0                        \n"

      "1:          \n"
      "vsetvli     %[vl], %[w], e8, m2, ta, ma    \n"
      "vlseg4e8.v  v24, (%[s])                    \n"
      "bnez        %[src_stride], 2f              \n"
      "vwaddu.vx   v20, v24, %[c2]                \n"
      "vwaddu.vx   v16, v26, %[c2]                \n"
      "vwaddu.vx   v12, v28, %[c2]                \n"
      "vwaddu.vx   v8, v30, %[c2]                 \n"
      "j           3f                             \n"

      "2:          \n"
      "vlseg4e8.v  v0, (%[t])                     \n"
      "vwaddu.vx   v20, v0, %[c2]                 \n"
      "vwaddu.vx   v16, v2, %[c2]                 \n"
      "vwaddu.vx   v12, v4, %[c2]                 \n"
      "vwaddu.vx   v8, v6, %[c2]                  \n"

      "3:          \n"
      "vwmaccu.vx  v20, %[c3], v24                \n"
      "vnsrl.wi    v24, v20, 2                    \n"
      "vwmaccu.vx  v16, %[c3], v26                \n"
      "vnsrl.wi    v20, v16, 2                    \n"
      "vwmaccu.vx  v12, %[c3], v28                \n"
      "vnsrl.wi    v16, v12, 2                    \n"
      "vwmaccu.vx  v8, %[c3], v30                 \n"
      "vnsrl.wi    v12, v8, 2                     \n"
      // a0 = (src[0] * 3 + s[1] * 1 + 2) >> 2
      "vwaddu.vx   v8, v20, %[c2]                 \n"
      "vwmaccu.vx  v8, %[c3], v24                 \n"
      "vnsrl.wi    v14, v8, 2                     \n"
      // a2 = (src[2] * 1 + s[3] * 3 + 2) >> 2
      "vwaddu.vx   v8, v16, %[c2]                 \n"
      "vwmaccu.vx  v8, %[c3], v12                 \n"
      // a1 = (src[1] * 1 + s[2] * 1 + 1) >> 1
      "vaaddu.vv   v16, v20, v16                  \n"
      "vnsrl.wi    v18, v8, 2                     \n"
      "vsseg3e8.v  v14, (%[dst_ptr])              \n"
      "sub         %[w], %[w], %[vl]              \n"
      "add         %[dst_ptr], %[dst_ptr], %[vl]  \n"
      "slli        %[vl], %[vl], 1                \n"
      "add         %[dst_ptr], %[dst_ptr], %[vl]  \n"
      "slli        %[vl], %[vl], 1                \n"
      "add         %[s], %[s], %[vl]              \n"
      "add         %[t], %[t], %[vl]              \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),           // %[w]
        [s] "+r"(src_ptr),             // %[s]
        [t] "=&r"(t),                  // %[t]
        [dst_ptr] "+r"(dst_ptr),       // %[dst_ptr]
        [vl] "=&r"(vl)                 // %[vl]
      : [src_stride] "r"(src_stride),  // %[src_stride]
        [c2] "r"(2),                   // %[c2]
        [c3] "r"(3)                    // %[c3]
      : "memory", RVV_VL_CLOBBER "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7",
        "v8", "v9", "v10", "v11", "v12", "v13", "v14", "v15", "v16", "v17",
        "v18", "v19", "v20", "v21", "v22", "v23", "v24", "v25", "v26", "v27",
        "v28", "v29", "v30", "v31");
#else
  const uint8_t* t = (src_stride != 0) ? (src_ptr + src_stride) : src_ptr;
  size_t w_len = (size_t)dst_width;
  size_t vl, max_vl, tmp;
  asm volatile(
      "csrwi       vxrm, 0                        \n"
      "vsetvli     %[max_vl], zero, e8, m1, ta, ma\n"
      "srli        %[max_vl], %[max_vl], 2        \n"
      "li          %[tmp], 32                     \n"
      "bltu        %[max_vl], %[tmp], 0f          \n"
      "mv          %[max_vl], %[tmp]              \n"
      "0:          \n"
      "slli        %[tmp], %[max_vl], 1           \n"
      "add         %[tmp], %[tmp], %[max_vl]      \n"
      "vsetvli     zero, %[tmp], e8, m1, ta, ma   \n"
      "vle8.v      v28, (%[idx])                  \n"
      "vadd.vi     v29, v28, 1                    \n"
      "vle8.v      v30, (%[wa])                   \n"
      "vrsub.vi    v31, v30, 4                    \n"

      "1:          \n"
      "mv          %[vl], %[w]                    \n"
      "bltu        %[w], %[max_vl], 2f            \n"
      "mv          %[vl], %[max_vl]               \n"
      "2:          \n"
      "slli        %[tmp], %[vl], 2               \n"
      "vsetvli     zero, %[tmp], e8, m1, ta, ma   \n"
      "vle8.v      v8, (%[s])                     \n"
      "vle8.v      v9, (%[t])                     \n"
      "vwaddu.vx   v12, v9, zero                  \n"
      "vwmaccu.vx  v12, %[c3], v8                 \n"
      "vnclipu.wi  v8, v12, 2                     \n"
      "add         %[s], %[s], %[tmp]             \n"
      "add         %[t], %[t], %[tmp]             \n"
      "slli        %[tmp], %[vl], 1               \n"
      "add         %[tmp], %[tmp], %[vl]          \n"
      "vsetvli     zero, %[tmp], e8, m1, ta, ma   \n"
      "vrgather.vv v10, v8, v28                   \n"
      "vrgather.vv v11, v8, v29                   \n"
      "vwmulu.vv   v12, v10, v30                  \n"
      "vwmaccu.vv  v12, v31, v11                  \n"
      "vnclipu.wi  v10, v12, 2                    \n"
      "vse8.v      v10, (%[dst_ptr])              \n"
      "add         %[dst_ptr], %[dst_ptr], %[tmp] \n"
      "sub         %[w], %[w], %[vl]              \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(w_len),           // %[w]
        [s] "+r"(src_ptr),         // %[s]
        [t] "+r"(t),               // %[t]
        [dst_ptr] "+r"(dst_ptr),   // %[dst_ptr]
        [vl] "=&r"(vl),            // %[vl]
        [max_vl] "=&r"(max_vl),    // %[max_vl]
        [tmp] "=&r"(tmp)           // %[tmp]
      : [idx] "r"(kDown34Idx),     // %[idx]
        [wa] "r"(kDown34WeightA),  // %[wa]
        [c3] "r"(3)                // %[c3]
      : "memory", RVV_VL_CLOBBER "v8", "v9", "v10", "v11", "v12", "v13", "v28",
        "v29", "v30", "v31");
#endif
}
#endif

#ifdef HAS_SCALEROWDOWN34_1_BOX_RVV
void ScaleRowDown34_1_Box_RVV(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* dst_ptr,
                              int dst_width) {
  dst_width /= 3;
#if defined(LIBYUV_USE_VLSEG)
  const uint8_t* t;
  int vl;
  // NOTE: To match behavior on other platforms, vxrm (fixed-point rounding mode
  // register) is set to round-to-nearest-up mode(0).
  asm volatile(
      "add         %[t], %[s], %[src_stride]      \n"
      "csrwi       vxrm, 0                        \n"

      "1:          \n"
      "vsetvli     %[vl], %[w], e8, m2, ta, ma    \n"
      "vlseg4e8.v  v14, (%[s])                    \n"
      "bnez        %[src_stride], 2f              \n"
      "vaaddu.vv   v14, v14, v14                  \n"
      "vaaddu.vv   v8, v16, v16                   \n"
      "vaaddu.vv   v10, v18, v18                  \n"
      "vaaddu.vv   v12, v20, v20                  \n"
      "j           3f                             \n"

      "2:          \n"
      "vlseg4e8.v  v22, (%[t])                    \n"
      "vaaddu.vv   v14, v14, v22                  \n"
      "vaaddu.vv   v8, v16, v24                   \n"
      "vaaddu.vv   v10, v18, v26                  \n"
      "vaaddu.vv   v12, v20, v28                  \n"

      "3:          \n"
      // a0 = (src[0] * 3 + s[1] * 1 + 2) >> 2
      "vwaddu.vx   v16, v8, %[c2]                 \n"
      "vwmaccu.vx  v16, %[c3], v14                \n"
      "vnsrl.wi    v20, v16, 2                    \n"
      // a2 = (src[2] * 1 + s[3] * 3 + 2) >> 2
      "vwaddu.vx   v16, v10, %[c2]                \n"
      "vwmaccu.vx  v16, %[c3], v12                \n"
      // a1 = (src[1] * 1 + s[2] * 1 + 1) >> 1
      "vaaddu.vv   v22, v8, v10                   \n"
      "vnsrl.wi    v24, v16, 2                    \n"
      "vsseg3e8.v  v20, (%[dst_ptr])              \n"
      "sub         %[w], %[w], %[vl]              \n"
      "add         %[dst_ptr], %[dst_ptr], %[vl]  \n"
      "slli        %[vl], %[vl], 1                \n"
      "add         %[dst_ptr], %[dst_ptr], %[vl]  \n"
      "slli        %[vl], %[vl], 1                \n"
      "add         %[s], %[s], %[vl]              \n"
      "add         %[t], %[t], %[vl]              \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),           // %[w]
        [s] "+r"(src_ptr),             // %[s]
        [t] "=&r"(t),                  // %[t]
        [dst_ptr] "+r"(dst_ptr),       // %[dst_ptr]
        [vl] "=&r"(vl)                 // %[vl]
      : [src_stride] "r"(src_stride),  // %[src_stride]
        [c2] "r"(2),                   // %[c2]
        [c3] "r"(3)                    // %[c3]
      : "memory", RVV_VL_CLOBBER "v8", "v9", "v10", "v11", "v12", "v13", "v14",
        "v15", "v16", "v17", "v18", "v19", "v20", "v21", "v22", "v23", "v24",
        "v25", "v26", "v27", "v28", "v29");
#else
  const uint8_t* t = (src_stride != 0) ? (src_ptr + src_stride) : src_ptr;
  size_t w_len = (size_t)dst_width;
  size_t vl, max_vl, tmp;
  asm volatile(
      "csrwi       vxrm, 0                        \n"
      "vsetvli     %[max_vl], zero, e8, m1, ta, ma\n"
      "srli        %[max_vl], %[max_vl], 2        \n"
      "li          %[tmp], 32                     \n"
      "bltu        %[max_vl], %[tmp], 0f          \n"
      "mv          %[max_vl], %[tmp]              \n"
      "0:          \n"
      "slli        %[tmp], %[max_vl], 1           \n"
      "add         %[tmp], %[tmp], %[max_vl]      \n"
      "vsetvli     zero, %[tmp], e8, m1, ta, ma   \n"
      "vle8.v      v28, (%[idx])                  \n"
      "vadd.vi     v29, v28, 1                    \n"
      "vle8.v      v30, (%[wa])                   \n"
      "vrsub.vi    v31, v30, 4                    \n"

      "1:          \n"
      "mv          %[vl], %[w]                    \n"
      "bltu        %[w], %[max_vl], 2f            \n"
      "mv          %[vl], %[max_vl]               \n"
      "2:          \n"
      "slli        %[tmp], %[vl], 2               \n"
      "vsetvli     zero, %[tmp], e8, m1, ta, ma   \n"
      "vle8.v      v8, (%[s])                     \n"
      "vle8.v      v9, (%[t])                     \n"
      "vaaddu.vv   v8, v8, v9                     \n"
      "add         %[s], %[s], %[tmp]             \n"
      "add         %[t], %[t], %[tmp]             \n"
      "slli        %[tmp], %[vl], 1               \n"
      "add         %[tmp], %[tmp], %[vl]          \n"
      "vsetvli     zero, %[tmp], e8, m1, ta, ma   \n"
      "vrgather.vv v10, v8, v28                   \n"
      "vrgather.vv v11, v8, v29                   \n"
      "vwmulu.vv   v12, v10, v30                  \n"
      "vwmaccu.vv  v12, v31, v11                  \n"
      "vnclipu.wi  v10, v12, 2                    \n"
      "vse8.v      v10, (%[dst_ptr])              \n"
      "add         %[dst_ptr], %[dst_ptr], %[tmp] \n"
      "sub         %[w], %[w], %[vl]              \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(w_len),          // %[w]
        [s] "+r"(src_ptr),        // %[s]
        [t] "+r"(t),              // %[t]
        [dst_ptr] "+r"(dst_ptr),  // %[dst_ptr]
        [vl] "=&r"(vl),           // %[vl]
        [max_vl] "=&r"(max_vl),   // %[max_vl]
        [tmp] "=&r"(tmp)          // %[tmp]
      : [idx] "r"(kDown34Idx),    // %[idx]
        [wa] "r"(kDown34WeightA)  // %[wa]
      : "memory", RVV_VL_CLOBBER "v8", "v9", "v10", "v11", "v12", "v13", "v28",
        "v29", "v30", "v31");
#endif
}
#endif

#ifdef HAS_SCALEROWDOWN38_RVV
void ScaleRowDown38_RVV(const uint8_t* src_ptr,
                        ptrdiff_t src_stride,
                        uint8_t* dst_ptr,
                        int dst_width) {
  (void)src_stride;
  assert(dst_width % 3 == 0);
  dst_width /= 3;
#if defined(LIBYUV_USE_VLSEG)
  int vl;
  asm volatile(
      "1:          \n"
      "vsetvli     %[vl], %[w], e8, m1, ta, ma    \n"
      "vlseg8e8.v  v8, (%[src_ptr])               \n"
      "vmv1r.v     v9, v11                        \n"
      "vmv1r.v     v10, v14                       \n"
      "vsseg3e8.v  v8, (%[dst_ptr])               \n"
      "sub         %[w], %[w], %[vl]              \n"
      "add         %[dst_ptr], %[dst_ptr], %[vl]  \n"
      "slli        %[vl], %[vl], 1                \n"
      "add         %[dst_ptr], %[dst_ptr], %[vl]  \n"
      "slli        %[vl], %[vl], 2                \n"
      "add         %[src_ptr], %[src_ptr], %[vl]  \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),      // %[w]
        [src_ptr] "+r"(src_ptr),  // %[src_ptr]
        [dst_ptr] "+r"(dst_ptr),  // %[dst_ptr]
        [vl] "=&r"(vl)            // %[vl]
      :
      : "memory", RVV_VL_CLOBBER "v8", "v9", "v10", "v11", "v12", "v13", "v14",
        "v15");
#else
  size_t w_len = (size_t)dst_width;
  size_t vl, max_vl, tmp;
  asm volatile(
      "vsetvli     %[max_vl], zero, e8, m1, ta, ma\n"
      "srli        %[max_vl], %[max_vl], 3        \n"
      "li          %[tmp], 16                     \n"
      "bltu        %[max_vl], %[tmp], 0f          \n"
      "mv          %[max_vl], %[tmp]              \n"
      "0:          \n"
      "slli        %[tmp], %[max_vl], 1           \n"
      "add         %[tmp], %[tmp], %[max_vl]      \n"
      "vsetvli     zero, %[tmp], e8, m1, ta, ma   \n"
      "vle8.v      v28, (%[idx])                  \n"

      "1:          \n"
      "mv          %[vl], %[w]                    \n"
      "bltu        %[w], %[max_vl], 2f            \n"
      "mv          %[vl], %[max_vl]               \n"
      "2:          \n"
      "slli        %[tmp], %[vl], 3               \n"
      "vsetvli     zero, %[tmp], e8, m1, ta, ma   \n"
      "vle8.v      v8, (%[src_ptr])               \n"
      "add         %[src_ptr], %[src_ptr], %[tmp] \n"
      "slli        %[tmp], %[vl], 1               \n"
      "add         %[tmp], %[tmp], %[vl]          \n"
      "vsetvli     zero, %[tmp], e8, m1, ta, ma   \n"
      "vrgather.vv v10, v8, v28                   \n"
      "vse8.v      v10, (%[dst_ptr])              \n"
      "add         %[dst_ptr], %[dst_ptr], %[tmp] \n"
      "sub         %[w], %[w], %[vl]              \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(w_len),          // %[w]
        [src_ptr] "+r"(src_ptr),  // %[src_ptr]
        [dst_ptr] "+r"(dst_ptr),  // %[dst_ptr]
        [vl] "=&r"(vl),           // %[vl]
        [max_vl] "=&r"(max_vl),   // %[max_vl]
        [tmp] "=&r"(tmp)          // %[tmp]
      : [idx] "r"(kDown38IdxA)    // %[idx]
      : "memory", RVV_VL_CLOBBER "v8", "v10", "v28");
#endif
}
#endif

#ifdef HAS_SCALEROWDOWN38_2_BOX_RVV
void ScaleRowDown38_2_Box_RVV(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* dst_ptr,
                              int dst_width) {
  assert((dst_width % 3 == 0) && (dst_width > 0));
  dst_width /= 3;
#if defined(LIBYUV_USE_VLSEG)
  int vl;
  asm volatile(
      "add         %[src_ptr1], %[src_ptr], %[src_ptr1]\n"

      "1:          \n"
      "vsetvli     %[vl], %[w], e8, m1, ta, ma    \n"
      // s: e00, e10, e20, f00, f10, f20, g00, g10
      "vlseg8e8.v  v14, (%[src_ptr])              \n"
      // t: e01, e11, e21, f01, f11, f21, g01, g11
      "vlseg8e8.v  v22, (%[src_ptr1])             \n"
      "vwaddu.vv   v8, v14, v22                   \n"
      "vwaddu.wv   v8, v8, v15                    \n"
      "vwaddu.wv   v8, v8, v23                    \n"
      "vwaddu.wv   v8, v8, v16                    \n"
      "vwaddu.wv   v8, v8, v24                    \n"
      "vwaddu.vv   v10, v17, v25                  \n"
      "vwaddu.wv   v10, v10, v18                  \n"
      "vwaddu.wv   v10, v10, v26                  \n"
      "vwaddu.wv   v10, v10, v19                  \n"
      "vwaddu.wv   v10, v10, v27                  \n"
      "vwaddu.vv   v12, v20, v28                  \n"
      "vwaddu.wv   v12, v12, v21                  \n"
      "vwaddu.wv   v12, v12, v29                  \n"
      "vsetvli     zero, zero, e16, m2, ta, ma    \n"
      // Average in 16-bit fixed-point
      "vmulhu.vx   v8, v8, %[coeff_a]             \n"
      "vmulhu.vx   v10, v10, %[coeff_a]           \n"
      "vmulhu.vx   v12, v12, %[coeff_b]           \n"
      "vsetvli     zero, zero, e8, m1, ta, ma     \n"
      "vnsrl.wi    v14, v8, 0                     \n"
      "vnsrl.wi    v15, v10, 0                    \n"
      "vnsrl.wi    v16, v12, 0                    \n"
      "vsseg3e8.v  v14, (%[dst_ptr])              \n"
      "sub         %[w], %[w], %[vl]              \n"
      "add         %[dst_ptr], %[dst_ptr], %[vl]  \n"
      "slli        %[vl], %[vl], 1                \n"
      "add         %[dst_ptr], %[dst_ptr], %[vl]  \n"
      "slli        %[vl], %[vl], 2                \n"
      "add         %[src_ptr], %[src_ptr], %[vl]  \n"
      "add         %[src_ptr1], %[src_ptr1], %[vl]\n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),          // %[w]
        [src_ptr] "+r"(src_ptr),      // %[src_ptr]
        [src_ptr1] "+r"(src_stride),  // %[src_ptr1]
        [dst_ptr] "+r"(dst_ptr),      // %[dst_ptr]
        [vl] "=&r"(vl)                // %[vl]
      : [coeff_a] "r"(65536u / 6u),   // %[coeff_a]
        [coeff_b] "r"(65536u / 4u)    // %[coeff_b]
      : "memory", RVV_VL_CLOBBER "v8", "v9", "v10", "v11", "v12", "v13", "v14",
        "v15", "v16", "v17", "v18", "v19", "v20", "v21", "v22", "v23", "v24",
        "v25", "v26", "v27", "v28", "v29");
#else
  const uint8_t* src_ptr1 = src_ptr + src_stride;
  size_t w_len = (size_t)dst_width;
  size_t vl, max_vl, tmp;
  asm volatile(
      "vsetvli     %[max_vl], zero, e8, m1, ta, ma\n"
      "srli        %[max_vl], %[max_vl], 3        \n"
      "li          %[tmp], 16                     \n"
      "bltu        %[max_vl], %[tmp], 0f          \n"
      "mv          %[max_vl], %[tmp]              \n"
      "0:          \n"
      "slli        %[tmp], %[max_vl], 1           \n"
      "add         %[tmp], %[tmp], %[max_vl]      \n"
      "vsetvli     zero, %[tmp], e8, m1, ta, ma   \n"
      "vlm.v       v0, (%[mask])                  \n"
      "vle8.v      v10, (%[idx])                  \n"
      "vsetvli     zero, %[tmp], e16, m2, ta, ma  \n"
      "vzext.vf2   v24, v10                       \n"
      "vadd.vi     v26, v24, 1                    \n"
      "vadd.vi     v28, v24, 2                    \n"
      "vmv.v.x     v30, %[coeff_b]                \n"
      "vmerge.vxm  v30, v30, %[coeff_a], v0       \n"

      "1:          \n"
      "mv          %[vl], %[w]                    \n"
      "bltu        %[w], %[max_vl], 2f            \n"
      "mv          %[vl], %[max_vl]               \n"
      "2:          \n"
      "slli        %[tmp], %[vl], 3               \n"
      "vsetvli     zero, %[tmp], e8, m1, ta, ma   \n"
      "vle8.v      v8, (%[src_ptr])               \n"
      "vle8.v      v9, (%[src_ptr1])              \n"
      "vwaddu.vv   v2, v8, v9                     \n"
      "add         %[src_ptr], %[src_ptr], %[tmp] \n"
      "add         %[src_ptr1], %[src_ptr1], %[tmp]\n"
      "slli        %[tmp], %[vl], 1               \n"
      "add         %[tmp], %[tmp], %[vl]          \n"
      "vsetvli     zero, %[tmp], e16, m2, ta, mu  \n"
      "vrgather.vv v4, v2, v24                    \n"
      "vrgather.vv v6, v2, v26                    \n"
      "vrgather.vv v8, v2, v28                    \n"
      "vadd.vv     v4, v4, v6                     \n"
      "vadd.vv     v4, v4, v8, v0.t               \n"
      "vmulhu.vv   v4, v4, v30                    \n"
      "vsetvli     zero, %[tmp], e8, m1, ta, ma   \n"
      "vnsrl.wi    v4, v4, 0                      \n"
      "vse8.v      v4, (%[dst_ptr])               \n"
      "add         %[dst_ptr], %[dst_ptr], %[tmp] \n"
      "sub         %[w], %[w], %[vl]              \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(w_len),             // %[w]
        [src_ptr] "+r"(src_ptr),     // %[src_ptr]
        [src_ptr1] "+r"(src_ptr1),   // %[src_ptr1]
        [dst_ptr] "+r"(dst_ptr),     // %[dst_ptr]
        [vl] "=&r"(vl),              // %[vl]
        [max_vl] "=&r"(max_vl),      // %[max_vl]
        [tmp] "=&r"(tmp)             // %[tmp]
      : [idx] "r"(kDown38IdxA),      // %[idx]
        [mask] "r"(kDown38Mask),     // %[mask]
        [coeff_a] "r"(65536u / 6u),  // %[coeff_a]
        [coeff_b] "r"(65536u / 4u)   // %[coeff_b]
      : "memory", RVV_VL_CLOBBER "v0", "v2", "v3", "v4", "v5", "v6", "v7", "v8",
        "v9", "v10", "v24", "v25", "v26", "v27", "v28", "v29", "v30", "v31");
#endif
}
#endif

#ifdef HAS_SCALEROWDOWN38_3_BOX_RVV
void ScaleRowDown38_3_Box_RVV(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* dst_ptr,
                              int dst_width) {
  assert((dst_width % 3 == 0) && (dst_width > 0));
  dst_width /= 3;
#if defined(LIBYUV_USE_VLSEG)
  const uint8_t* src_ptr1;
  int vl;
  asm volatile(
      "add         %[src_ptr1], %[src_ptr], %[src_ptr2]\n"
      "add         %[src_ptr2], %[src_ptr1], %[src_ptr2]\n"

      "1:          \n"
      "vsetvli     %[vl], %[w], e8, m1, ta, ma    \n"
      // s: e00, e10, e20, f00, f10, f20, g00, g10
      "vlseg8e8.v  v8, (%[src_ptr])               \n"
      // t: e01, e11, e21, f01, f11, f21, g01, g11
      "vlseg8e8.v  v19, (%[src_ptr1])             \n"
      // u: e02, e12, e22, f02, f12, f22, g02, g12
      "vlseg8e8.v  v0, (%[src_ptr2])              \n"
      // Calculate sum of [e00, e22]
      "vwaddu.vv   v16, v8, v9                    \n"
      "vwaddu.wv   v16, v16, v10                  \n"
      "vwaddu.wv   v16, v16, v19                  \n"
      "vwaddu.wv   v16, v16, v20                  \n"
      "vwaddu.wv   v16, v16, v21                  \n"
      "vwaddu.wv   v16, v16, v0                   \n"
      "vwaddu.wv   v16, v16, v1                   \n"
      "vwaddu.wv   v16, v16, v2                   \n"
      // Calculate sum of [f00, f22]
      "vwaddu.vv   v8, v11, v12                   \n"
      "vwaddu.wv   v8, v8, v13                    \n"
      "vwaddu.wv   v8, v8, v22                    \n"
      "vwaddu.wv   v8, v8, v23                    \n"
      "vwaddu.wv   v8, v8, v24                    \n"
      "vwaddu.wv   v8, v8, v3                     \n"
      "vwaddu.wv   v8, v8, v4                     \n"
      "vwaddu.wv   v8, v8, v5                     \n"
      // Calculate sum of [g00, g12]
      "vwaddu.vv   v10, v14, v15                  \n"
      "vwaddu.wv   v10, v10, v25                  \n"
      "vwaddu.wv   v10, v10, v26                  \n"
      "vwaddu.wv   v10, v10, v6                   \n"
      "vwaddu.wv   v10, v10, v7                   \n"
      "vsetvli     zero, zero, e16, m2, ta, ma    \n"
      // Average in 16-bit fixed-point
      "vmulhu.vx   v16, v16, %[coeff_a]           \n"
      "vmulhu.vx   v8, v8, %[coeff_a]             \n"
      "vmulhu.vx   v10, v10, %[coeff_b]           \n"
      "vsetvli     zero, zero, e8, m1, ta, ma     \n"
      "vnsrl.wi    v12, v16, 0                    \n"
      "vnsrl.wi    v13, v8, 0                     \n"
      "vnsrl.wi    v14, v10, 0                    \n"
      "vsseg3e8.v  v12, (%[dst_ptr])              \n"
      "sub         %[w], %[w], %[vl]              \n"
      "add         %[dst_ptr], %[dst_ptr], %[vl]  \n"
      "slli        %[vl], %[vl], 1                \n"
      "add         %[dst_ptr], %[dst_ptr], %[vl]  \n"
      "slli        %[vl], %[vl], 2                \n"
      "add         %[src_ptr], %[src_ptr], %[vl]  \n"
      "add         %[src_ptr1], %[src_ptr1], %[vl]\n"
      "add         %[src_ptr2], %[src_ptr2], %[vl]\n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),          // %[w]
        [src_ptr] "+r"(src_ptr),      // %[src_ptr]
        [src_ptr1] "=&r"(src_ptr1),   // %[src_ptr1]
        [src_ptr2] "+r"(src_stride),  // %[src_ptr2]
        [dst_ptr] "+r"(dst_ptr),      // %[dst_ptr]
        [vl] "=&r"(vl)                // %[vl]
      : [coeff_a] "r"(65536u / 9u),   // %[coeff_a]
        [coeff_b] "r"(65536u / 6u)    // %[coeff_b]
      : "memory", RVV_VL_CLOBBER "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7",
        "v8", "v9", "v10", "v11", "v12", "v13", "v14", "v15", "v16", "v17",
        "v19", "v20", "v21", "v22", "v23", "v24", "v25", "v26");
#else
  const uint8_t* src_ptr1 = src_ptr + src_stride;
  const uint8_t* src_ptr2 = src_ptr1 + src_stride;
  size_t w_len = (size_t)dst_width;
  size_t vl, max_vl, tmp;
  asm volatile(
      "vsetvli     %[max_vl], zero, e8, m1, ta, ma\n"
      "srli        %[max_vl], %[max_vl], 3        \n"
      "li          %[tmp], 16                     \n"
      "bltu        %[max_vl], %[tmp], 0f          \n"
      "mv          %[max_vl], %[tmp]              \n"
      "0:          \n"
      "slli        %[tmp], %[max_vl], 1           \n"
      "add         %[tmp], %[tmp], %[max_vl]      \n"
      "vsetvli     zero, %[tmp], e8, m1, ta, ma   \n"
      "vlm.v       v0, (%[mask])                  \n"
      "vle8.v      v10, (%[idx])                  \n"
      "vsetvli     zero, %[tmp], e16, m2, ta, ma  \n"
      "vzext.vf2   v24, v10                       \n"
      "vadd.vi     v26, v24, 1                    \n"
      "vadd.vi     v28, v24, 2                    \n"
      "vmv.v.x     v30, %[coeff_b]                \n"
      "vmerge.vxm  v30, v30, %[coeff_a], v0       \n"

      "1:          \n"
      "mv          %[vl], %[w]                    \n"
      "bltu        %[w], %[max_vl], 2f            \n"
      "mv          %[vl], %[max_vl]               \n"
      "2:          \n"
      "slli        %[tmp], %[vl], 3               \n"
      "vsetvli     zero, %[tmp], e8, m1, ta, ma   \n"
      "vle8.v      v8, (%[src_ptr])               \n"
      "vle8.v      v9, (%[src_ptr1])              \n"
      "vle8.v      v10, (%[src_ptr2])             \n"
      "vwaddu.vv   v2, v8, v9                     \n"
      "vwaddu.wv   v2, v2, v10                    \n"
      "add         %[src_ptr], %[src_ptr], %[tmp] \n"
      "add         %[src_ptr1], %[src_ptr1], %[tmp]\n"
      "add         %[src_ptr2], %[src_ptr2], %[tmp]\n"
      "slli        %[tmp], %[vl], 1               \n"
      "add         %[tmp], %[tmp], %[vl]          \n"
      "vsetvli     zero, %[tmp], e16, m2, ta, mu  \n"
      "vrgather.vv v4, v2, v24                    \n"
      "vrgather.vv v6, v2, v26                    \n"
      "vrgather.vv v8, v2, v28                    \n"
      "vadd.vv     v4, v4, v6                     \n"
      "vadd.vv     v4, v4, v8, v0.t               \n"
      "vmulhu.vv   v4, v4, v30                    \n"
      "vsetvli     zero, %[tmp], e8, m1, ta, ma   \n"
      "vnsrl.wi    v4, v4, 0                      \n"
      "vse8.v      v4, (%[dst_ptr])               \n"
      "add         %[dst_ptr], %[dst_ptr], %[tmp] \n"
      "sub         %[w], %[w], %[vl]              \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(w_len),             // %[w]
        [src_ptr] "+r"(src_ptr),     // %[src_ptr]
        [src_ptr1] "+r"(src_ptr1),   // %[src_ptr1]
        [src_ptr2] "+r"(src_ptr2),   // %[src_ptr2]
        [dst_ptr] "+r"(dst_ptr),     // %[dst_ptr]
        [vl] "=&r"(vl),              // %[vl]
        [max_vl] "=&r"(max_vl),      // %[max_vl]
        [tmp] "=&r"(tmp)             // %[tmp]
      : [idx] "r"(kDown38IdxA),      // %[idx]
        [mask] "r"(kDown38Mask),     // %[mask]
        [coeff_a] "r"(65536u / 9u),  // %[coeff_a]
        [coeff_b] "r"(65536u / 6u)   // %[coeff_b]
      : "memory", RVV_VL_CLOBBER "v0", "v2", "v3", "v4", "v5", "v6", "v7", "v8",
        "v9", "v10", "v24", "v25", "v26", "v27", "v28", "v29", "v30", "v31");
#endif
}
#endif

// ScaleUVRowUp2_(Bi)linear_RVV function is equal to other platforms'
// ScaleRowUp2_(Bi)linear_Any_XXX. We process entire row in this function. Other
// platforms only implement non-edge part of image and process edge with scalar.

#ifdef HAS_SCALEROWUP2_LINEAR_RVV
void ScaleRowUp2_Linear_RVV(const uint8_t* src_ptr,
                            uint8_t* dst_ptr,
                            int dst_width) {
  int src_width = (dst_width - 1) >> 1;
  dst_ptr[0] = src_ptr[0];
  if (src_width > 0) {
    int vl;
    const uint8_t* work_src_next;
    uint8_t* work_dst_ptr = dst_ptr + 1;
    asm volatile(
        "1:          \n"
        "vsetvli     %[vl], %[src_width], e8, m2, ta, ma\n"
        "vle8.v      v12, (%[src_ptr])              \n"
        "addi        %[work_src_next], %[src_ptr], 1\n"
        "vle8.v      v24, (%[work_src_next])        \n"
        "vwaddu.vx   v16, v12, %[c2]                \n"
        "vwmaccu.vx  v16, %[c3], v24                \n"
        "vnsrl.wi    v26, v16, 2                    \n"
        "vwaddu.vx   v16, v24, %[c2]                \n"
        "vwmaccu.vx  v16, %[c3], v12                \n"
        "vnsrl.wi    v24, v16, 2                    \n"
        "vsseg2e8.v  v24, (%[work_dst_ptr])         \n"
        "sub         %[src_width], %[src_width], %[vl]\n"
        "add         %[src_ptr], %[src_ptr], %[vl]  \n"
        "slli        %[vl], %[vl], 1                \n"
        "add         %[work_dst_ptr], %[work_dst_ptr], %[vl]\n"
        "bgtz        %[src_width], 1b               \n"
        : [src_width] "+r"(src_width),          // %[src_width]
          [src_ptr] "+r"(src_ptr),              // %[src_ptr]
          [work_dst_ptr] "+r"(work_dst_ptr),    // %[work_dst_ptr]
          [vl] "=&r"(vl),                       // %[vl]
          [work_src_next] "=&r"(work_src_next)  // %[work_src_next]
        : [c2] "r"(2),                          // %[c2]
          [c3] "r"(3)                           // %[c3]
        : RVV_VL_CLOBBER "memory", "v12", "v13", "v16", "v17", "v18", "v19",
          "v24", "v25", "v26", "v27");
  }
  dst_ptr[dst_width - 1] = src_ptr[0];
}
#endif

#ifdef HAS_SCALEROWUP2_BILINEAR_RVV
void ScaleRowUp2_Bilinear_RVV(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* dst_ptr,
                              ptrdiff_t dst_stride,
                              int dst_width) {
  int src_width = (dst_width - 1) >> 1;
  const uint8_t* t = src_ptr + src_stride;
  uint8_t* e = dst_ptr + dst_stride;
  dst_ptr[0] = (3 * src_ptr[0] + t[0] + 2) >> 2;
  e[0] = (src_ptr[0] + 3 * t[0] + 2) >> 2;
  if (src_width > 0) {
    int vl;
    const uint8_t* tmp_ptr;
    uint8_t* work_d = dst_ptr + 1;
    uint8_t* work_e = e + 1;
    asm volatile(
        "1:          \n"
        "vsetvli     %[vl], %[src_width], e8, m2, ta, ma\n"
        "vle8.v      v0, (%[work_s])                \n"
        "addi        %[tmp_ptr], %[work_s], 1       \n"
        "vle8.v      v2, (%[tmp_ptr])               \n"
        "vwaddu.vx   v8, v0, %[c2]                  \n"
        "vwaddu.vx   v12, v2, %[c2]                 \n"
        "vwmaccu.vx  v8, %[c3], v2                  \n"
        "vwmaccu.vx  v12, %[c3], v0                 \n"
        "vle8.v      v4, (%[work_t])                \n"
        "addi        %[tmp_ptr], %[work_t], 1       \n"
        "vle8.v      v6, (%[tmp_ptr])               \n"
        "vwaddu.vx   v16, v4, %[c2]                 \n"
        "vwaddu.vx   v20, v6, %[c2]                 \n"
        "vwmaccu.vx  v16, %[c3], v6                 \n"
        "vwmaccu.vx  v20, %[c3], v4                 \n"
        "vmv4r.v     v24, v16                       \n"
        "vmv4r.v     v28, v20                       \n"
        "vsetvli     zero, zero, e16, m4, ta, ma    \n"
        "vmacc.vx    v16, %[c3], v8                 \n"
        "vmacc.vx    v20, %[c3], v12                \n"
        "vmacc.vx    v8, %[c3], v24                 \n"
        "vmacc.vx    v12, %[c3], v28                \n"
        "vsetvli     zero, zero, e8, m2, ta, ma     \n"
        "vnsrl.wi    v0, v20, 4                     \n"
        "vnsrl.wi    v2, v16, 4                     \n"
        "vsseg2e8.v  v0, (%[work_d])                \n"
        "vnsrl.wi    v4, v12, 4                     \n"
        "vnsrl.wi    v6, v8, 4                      \n"
        "vsseg2e8.v  v4, (%[work_e])                \n"
        "sub         %[src_width], %[src_width], %[vl]\n"
        "add         %[work_s], %[work_s], %[vl]    \n"
        "add         %[work_t], %[work_t], %[vl]    \n"
        "slli        %[vl], %[vl], 1                \n"
        "add         %[work_d], %[work_d], %[vl]    \n"
        "add         %[work_e], %[work_e], %[vl]    \n"
        "bgtz        %[src_width], 1b               \n"
        : [src_width] "+r"(src_width),  // %[src_width]
          [work_s] "+r"(src_ptr),       // %[work_s]
          [work_t] "+r"(t),             // %[work_t]
          [work_d] "+r"(work_d),        // %[work_d]
          [work_e] "+r"(work_e),        // %[work_e]
          [vl] "=&r"(vl),               // %[vl]
          [tmp_ptr] "=&r"(tmp_ptr)      // %[tmp_ptr]
        : [c2] "r"(2),                  // %[c2]
          [c3] "r"(3)                   // %[c3]
        : RVV_VL_CLOBBER "memory", "v0", "v1", "v2", "v3", "v4", "v5", "v6",
          "v7", "v8", "v9", "v10", "v11", "v12", "v13", "v14", "v15", "v16",
          "v17", "v18", "v19", "v20", "v21", "v22", "v23", "v24", "v25", "v26",
          "v27", "v28", "v29", "v30", "v31");
  }
  dst_ptr[dst_width - 1] = (3 * src_ptr[0] + t[0] + 2) >> 2;
  e[dst_width - 1] = (src_ptr[0] + 3 * t[0] + 2) >> 2;
}
#endif

#ifdef HAS_SCALEUVROWDOWN2BOX_RVV
void ScaleUVRowDown2Box_RVV(const uint8_t* src_uv,
                            ptrdiff_t src_stride,
                            uint8_t* dst_uv,
                            int dst_width) {
  int vl;
  size_t n;
  asm volatile(
      "add         %[src_uv_row1], %[src_uv], %[src_uv_row1]\n"

      "1:          \n"
      "vsetvli     %[vl], %[w], e16, m2, ta, ma   \n"
      "slli        %[n], %[vl], 2                 \n"
      "vsetvli     zero, %[n], e8, m4, ta, ma     \n"
      "vle8.v      v8, (%[src_uv])                \n"
      "vle8.v      v12, (%[src_uv_row1])          \n"
      "add         %[src_uv], %[src_uv], %[n]     \n"
      "add         %[src_uv_row1], %[src_uv_row1], %[n]\n"
      "vsetvli     zero, %[vl], e16, m2, ta, ma   \n"
      "sub         %[w], %[w], %[vl]              \n"
      "vnsrl.wi    v16, v8, 0                     \n"
      "vnsrl.wi    v18, v8, 16                    \n"
      "vnsrl.wi    v20, v12, 0                    \n"
      "vnsrl.wi    v22, v12, 16                   \n"
      "slli        %[vl], %[vl], 1                \n"
      "vsetvli     zero, %[vl], e8, m2, ta, ma    \n"
      "vwaddu.vx   v8, v16, %[c2]                 \n"
      "vwaddu.wv   v8, v8, v18                    \n"
      "vwaddu.wv   v8, v8, v20                    \n"
      "vwaddu.wv   v8, v8, v22                    \n"
      "vnsrl.wi    v16, v8, 2                     \n"
      "vse8.v      v16, (%[dst_uv])               \n"
      "add         %[dst_uv], %[dst_uv], %[vl]    \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),             // %[w]
        [src_uv] "+r"(src_uv),           // %[src_uv]
        [src_uv_row1] "+r"(src_stride),  // %[src_uv_row1]
        [dst_uv] "+r"(dst_uv),           // %[dst_uv]
        [vl] "=&r"(vl),                  // %[vl]
        [n] "=&r"(n)                     // %[n]
      : [c2] "r"(2)                      // %[c2]
      : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11", "v12", "v13", "v14",
        "v15", "v16", "v17", "v18", "v19", "v20", "v21", "v22", "v23");
}
#endif

#ifdef HAS_SCALEUVROWDOWN4_RVV
void ScaleUVRowDown4_RVV(const uint8_t* src_uv,
                         ptrdiff_t src_stride,
                         int src_stepx,
                         uint8_t* dst_uv,
                         int dst_width) {
  (void)src_stride;
  (void)src_stepx;
  int vl, vl2;
  asm volatile(
      "1:          \n"
      "vsetvli     %[vl], %[w], e16, m2, ta, ma   \n"
      "slli        %[vl2], %[vl], 3               \n"
      "vsetvli     zero, %[vl2], e8, m8, ta, ma   \n"
      "vle8.v      v8, (%[src_uv])                \n"
      "add         %[src_uv], %[src_uv], %[vl2]   \n"
      "srli        %[vl2], %[vl2], 2              \n"
      "vsetvli     zero, %[vl2], e16, m4, ta, ma  \n"
      "vnsrl.wi    v16, v8, 0                     \n"
      "vsetvli     zero, %[vl], e16, m2, ta, ma   \n"
      "vnsrl.wi    v8, v16, 0                     \n"
      "vsetvli     zero, %[vl2], e8, m2, ta, ma   \n"
      "vse8.v      v8, (%[dst_uv])                \n"
      "sub         %[w], %[w], %[vl]              \n"
      "add         %[dst_uv], %[dst_uv], %[vl2]   \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),    // %[w]
        [src_uv] "+r"(src_uv),  // %[src_uv]
        [dst_uv] "+r"(dst_uv),  // %[dst_uv]
        [vl] "=&r"(vl),         // %[vl]
        [vl2] "=&r"(vl2)        // %[vl2]
      :
      : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11", "v12", "v13", "v14",
        "v15", "v16", "v17", "v18", "v19");
}
#endif

#ifdef HAS_SCALEUVROWDOWNEVEN_RVV
void ScaleUVRowDownEven_RVV(const uint8_t* src_uv,
                            ptrdiff_t src_stride,
                            int src_stepx,
                            uint8_t* dst_uv,
                            int dst_width) {
  if (((uintptr_t)src_uv | (uintptr_t)dst_uv) & 1) {
    ScaleUVRowDownEven_C(src_uv, src_stride, src_stepx, dst_uv, dst_width);
    return;
  }
  (void)src_stride;
  int vl;
  ptrdiff_t src_step;
  asm volatile(
      "1:          \n"
      "vsetvli     %[vl], %[w], e16, m4, ta, ma   \n"
      "vlse16.v    v8, (%[src_uv]), %[stride_byte]\n"
      "vse16.v     v8, (%[dst_uv])                \n"
      "sub         %[w], %[w], %[vl]              \n"
      "mul         %[src_step], %[vl], %[stride_byte]\n"
      "add         %[src_uv], %[src_uv], %[src_step]\n"
      "slli        %[vl], %[vl], 1                \n"
      "add         %[dst_uv], %[dst_uv], %[vl]    \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),                         // %[w]
        [src_uv] "+r"(src_uv),                       // %[src_uv]
        [dst_uv] "+r"(dst_uv),                       // %[dst_uv]
        [vl] "=&r"(vl),                              // %[vl]
        [src_step] "=&r"(src_step)                   // %[src_step]
      : [stride_byte] "r"((ptrdiff_t)src_stepx * 2)  // %[stride_byte]
      : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11");
}
#endif

// ScaleUVRowUp2_(Bi)linear_RVV function is equal to other platforms'
// ScaleUVRowUp2_(Bi)linear_Any_XXX. We process entire row in this function.
// Other platforms only implement non-edge part of image and process edge with
// scalar.

#ifdef HAS_SCALEUVROWUP2_LINEAR_RVV
void ScaleUVRowUp2_Linear_RVV(const uint8_t* src_ptr,
                              uint8_t* dst_ptr,
                              int dst_width) {
  int src_pairs = (dst_width - 1) >> 1;
  dst_ptr[0] = src_ptr[0];
  dst_ptr[1] = src_ptr[1];
  if (src_pairs > 0) {
    size_t w_bytes = (size_t)src_pairs * 2;
    size_t vl, vl_tmp;
    const uint8_t* work_src_next;
    uint8_t* work_dst_ptr = dst_ptr + 2;
    asm volatile(
        "1:                                         \n"
        "vsetvli     %[vl], %[w_bytes], e8, m2, ta, ma\n"
        "andi        %[vl], %[vl], -2               \n"  // whole UV pairs
        "vsetvli     zero, %[vl], e8, m2, ta, ma    \n"
        "addi        %[work_src_next], %[src_ptr], 2\n"
        "vle8.v      v16, (%[work_src_next])        \n"
        "vle8.v      v20, (%[src_ptr])              \n"
        "vwaddu.vx   v12, v16, %[c2]                \n"
        "vwmaccu.vx  v12, %[c3], v20                \n"
        "vnsrl.wi    v24, v12, 2                    \n"
        "vwaddu.vx   v12, v20, %[c2]                \n"
        "vwmaccu.vx  v12, %[c3], v16                \n"
        "vnsrl.wi    v26, v12, 2                    \n"
        "srli        %[vl_tmp], %[vl], 1            \n"
        "vsetvli     zero, %[vl_tmp], e16, m2, ta, ma\n"
        "vwaddu.vv   v8, v24, v26                   \n"
        "vwmaccu.vx  v8, %[kff], v26                \n"
        "slli        %[vl_tmp], %[vl], 1            \n"
        "vsetvli     zero, %[vl_tmp], e8, m4, ta, ma\n"
        "vse8.v      v8, (%[work_dst_ptr])          \n"
        "sub         %[w_bytes], %[w_bytes], %[vl]  \n"
        "add         %[src_ptr], %[src_ptr], %[vl]  \n"
        "add         %[work_dst_ptr], %[work_dst_ptr], %[vl_tmp]\n"
        "bgtz        %[w_bytes], 1b                 \n"
        : [w_bytes] "+r"(w_bytes),              // %[w_bytes]
          [src_ptr] "+r"(src_ptr),              // %[src_ptr]
          [work_dst_ptr] "+r"(work_dst_ptr),    // %[work_dst_ptr]
          [vl] "=&r"(vl),                       // %[vl]
          [vl_tmp] "=&r"(vl_tmp),               // %[vl_tmp]
          [work_src_next] "=&r"(work_src_next)  // %[work_src_next]
        : [c2] "r"(2),                          // %[c2]
          [c3] "r"(3),                          // %[c3]
          [kff] "r"(-1L)                        // %[kff]
        : "memory", RVV_VL_CLOBBER "v8", "v9", "v10", "v11", "v12", "v13",
          "v14", "v15", "v16", "v17", "v20", "v21", "v24", "v25", "v26", "v27");
  }
  dst_ptr[2 * dst_width - 2] = src_ptr[0];
  dst_ptr[2 * dst_width - 1] = src_ptr[1];
}
#endif

#ifdef HAS_SCALEUVROWUP2_BILINEAR_RVV
void ScaleUVRowUp2_Bilinear_RVV(const uint8_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint8_t* dst_ptr,
                                ptrdiff_t dst_stride,
                                int dst_width) {
  int src_pairs = (dst_width - 1) >> 1;
  const uint8_t* t = src_ptr + src_stride;
  uint8_t* e = dst_ptr + dst_stride;
  dst_ptr[0] = (3 * src_ptr[0] + t[0] + 2) >> 2;
  e[0] = (src_ptr[0] + 3 * t[0] + 2) >> 2;
  dst_ptr[1] = (3 * src_ptr[1] + t[1] + 2) >> 2;
  e[1] = (src_ptr[1] + 3 * t[1] + 2) >> 2;
  if (src_pairs > 0) {
    size_t w_bytes = (size_t)src_pairs * 2;
    size_t vl, vl_tmp;
    const uint8_t* tmp_ptr;
    uint8_t* work_d = dst_ptr + 2;
    uint8_t* work_e = e + 2;
    asm volatile(
        "1:                                         \n"
        "vsetvli     %[vl], %[w_bytes], e8, m2, ta, ma\n"
        "andi        %[vl], %[vl], -2               \n"  // whole UV pairs
        "vsetvli     zero, %[vl], e8, m2, ta, ma    \n"
        "vle8.v      v0, (%[work_s])                \n"
        "addi        %[tmp_ptr], %[work_s], 2       \n"
        "vle8.v      v2, (%[tmp_ptr])               \n"
        "vle8.v      v4, (%[work_t])                \n"
        "addi        %[tmp_ptr], %[work_t], 2       \n"
        "vle8.v      v6, (%[tmp_ptr])               \n"
        "vwaddu.vx   v16, v0, %[c2]                 \n"
        "vwaddu.vx   v20, v2, %[c2]                 \n"
        "vwmaccu.vx  v16, %[c3], v2                 \n"
        "vwmaccu.vx  v20, %[c3], v0                 \n"
        "vwaddu.vx   v24, v4, %[c2]                 \n"
        "vwaddu.vx   v28, v6, %[c2]                 \n"
        "vwmaccu.vx  v24, %[c3], v6                 \n"
        "vwmaccu.vx  v28, %[c3], v4                 \n"
        "vmv4r.v     v8, v24                        \n"
        "vmv4r.v     v12, v28                       \n"
        "vsetvli     zero, zero, e16, m4, ta, ma    \n"
        "vmacc.vx    v24, %[c3], v16                \n"
        "vmacc.vx    v28, %[c3], v20                \n"
        "vmacc.vx    v16, %[c3], v8                 \n"
        "vmacc.vx    v20, %[c3], v12                \n"
        "vsetvli     zero, zero, e8, m2, ta, ma     \n"
        "vnsrl.wi    v0, v28, 4                     \n"
        "vnsrl.wi    v2, v24, 4                     \n"
        "vnsrl.wi    v4, v20, 4                     \n"
        "vnsrl.wi    v6, v16, 4                     \n"
        "srli        %[vl_tmp], %[vl], 1            \n"
        "vsetvli     zero, %[vl_tmp], e16, m2, ta, ma\n"
        "vwaddu.vv   v8, v0, v2                     \n"
        "vwmaccu.vx  v8, %[kff], v2                 \n"
        "vwaddu.vv   v12, v4, v6                    \n"
        "vwmaccu.vx  v12, %[kff], v6                \n"
        "slli        %[vl_tmp], %[vl], 1            \n"
        "vsetvli     zero, %[vl_tmp], e8, m4, ta, ma\n"
        "vse8.v      v8, (%[work_d])                \n"
        "vse8.v      v12, (%[work_e])               \n"
        "sub         %[w_bytes], %[w_bytes], %[vl]  \n"
        "add         %[work_s], %[work_s], %[vl]    \n"
        "add         %[work_t], %[work_t], %[vl]    \n"
        "add         %[work_d], %[work_d], %[vl_tmp]\n"
        "add         %[work_e], %[work_e], %[vl_tmp]\n"
        "bgtz        %[w_bytes], 1b                 \n"
        : [w_bytes] "+r"(w_bytes),   // %[w_bytes]
          [work_s] "+r"(src_ptr),    // %[work_s]
          [work_t] "+r"(t),          // %[work_t]
          [work_d] "+r"(work_d),     // %[work_d]
          [work_e] "+r"(work_e),     // %[work_e]
          [vl] "=&r"(vl),            // %[vl]
          [vl_tmp] "=&r"(vl_tmp),    // %[vl_tmp]
          [tmp_ptr] "=&r"(tmp_ptr)   // %[tmp_ptr]
        : [c2] "r"(2),               // %[c2]
          [c3] "r"(3),               // %[c3]
          [kff] "r"(-1L)             // %[kff]
        : "memory", RVV_VL_CLOBBER "v0", "v1", "v2", "v3", "v4", "v5", "v6",
          "v7", "v8", "v9", "v10", "v11", "v12", "v13", "v14", "v15", "v16",
          "v17", "v18", "v19", "v20", "v21", "v22", "v23", "v24", "v25", "v26",
          "v27", "v28", "v29", "v30", "v31");
  }
  dst_ptr[2 * dst_width - 2] = (3 * src_ptr[0] + t[0] + 2) >> 2;
  e[2 * dst_width - 2] = (src_ptr[0] + 3 * t[0] + 2) >> 2;
  dst_ptr[2 * dst_width - 1] = (3 * src_ptr[1] + t[1] + 2) >> 2;
  e[2 * dst_width - 1] = (src_ptr[1] + 3 * t[1] + 2) >> 2;
}
#endif

#ifdef HAS_SCALEUVADDCOLS3_RVV
void ScaleUVAddCols3_RVV(int dst_width,
                         int scaleval,
                         const uint16_t* src_uv,
                         uint8_t* dst_uv) {
  size_t vl, vl2;
  size_t w = (size_t)dst_width;
  asm volatile(
      "1:                                                    \n"
      "vsetvli     %[vl], %[w], e32, m2, ta, ma              \n"
      "vlseg3e32.v v8, (%[src_uv])                           \n"
      "sub         %[w], %[w], %[vl]                         \n"
      "slli        %[vl2], %[vl], 2                          \n"
      "add         %[src_uv], %[src_uv], %[vl2]              \n"
      "slli        %[vl2], %[vl2], 1                         \n"
      "add         %[src_uv], %[src_uv], %[vl2]              \n"
      "slli        %[vl], %[vl], 1                           \n"
      "vsetvli     zero, %[vl], e16, m2, ta, ma              \n"
      "vadd.vv     v8, v8, v10                               \n"
      "vadd.vv     v8, v8, v12                               \n"
      "vmulhu.vx   v8, v8, %[scaleval]                       \n"
      "vsetvli     zero, %[vl], e8, m1, ta, ma               \n"
      "vnsrl.wi    v4, v8, 0                                 \n"
      "vse8.v      v4, (%[dst_uv])                           \n"
      "add         %[dst_uv], %[dst_uv], %[vl]               \n"
      "bgtz        %[w], 1b                                  \n"
      : [w] "+r"(w),              // %[w]
        [src_uv] "+r"(src_uv),    // %[src_uv]
        [dst_uv] "+r"(dst_uv),    // %[dst_uv]
        [vl] "=&r"(vl),           // %[vl]
        [vl2] "=&r"(vl2)          // %[vl2]
      : [scaleval] "r"(scaleval)  // %[scaleval]
      : RVV_VL_CLOBBER "memory", "v4", "v8", "v9", "v10", "v11", "v12", "v13");
}
#endif

#ifdef HAS_SCALEROWDOWN4_16_RVV
void ScaleRowDown4_16_RVV(const uint16_t* src_ptr,
                          ptrdiff_t src_stride,
                          uint16_t* dst_ptr,
                          int dst_width) {
  (void)src_stride;
  size_t vl, n;
  asm volatile(
      "1:                                         \n"
      "vsetvli     %[vl], %[w], e16, m2, ta, ma   \n"
      "slli        %[n], %[vl], 2                 \n"
      "vsetvli     zero, %[n], e16, m8, ta, ma    \n"
      "vle16.v     v8, (%[src_ptr])               \n"
      "slli        %[n], %[n], 1                  \n"
      "add         %[src_ptr], %[src_ptr], %[n]   \n"
      "slli        %[n], %[vl], 1                 \n"
      "vsetvli     zero, %[n], e16, m4, ta, ma    \n"
      "vnsrl.wi    v16, v8, 0                     \n"
      "vsetvli     zero, %[vl], e16, m2, ta, ma   \n"
      "vnsrl.wi    v8, v16, 16                    \n"
      "vse16.v     v8, (%[dst_ptr])               \n"
      "sub         %[w], %[w], %[vl]              \n"
      "slli        %[vl], %[vl], 1                \n"
      "add         %[dst_ptr], %[dst_ptr], %[vl]  \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),      // %[w]
        [src_ptr] "+r"(src_ptr),  // %[src_ptr]
        [dst_ptr] "+r"(dst_ptr),  // %[dst_ptr]
        [vl] "=&r"(vl),           // %[vl]
        [n] "=&r"(n)              // %[n]
      :
      : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11", "v12", "v13", "v14",
        "v15", "v16", "v17", "v18", "v19");
}
#endif

#ifdef HAS_SCALEROWDOWN4BOX_16_RVV
void ScaleRowDown4Box_16_RVV(const uint16_t* src_ptr,
                             ptrdiff_t src_stride,
                             uint16_t* dst_ptr,
                             int dst_width) {
  const uint16_t* src_ptr1 = src_ptr + src_stride;
  const uint16_t* src_ptr2 = src_ptr1 + src_stride;
  const uint16_t* src_ptr3 = src_ptr2 + src_stride;
  size_t vl, vl2;
#ifdef __riscv_zve64x
  asm volatile(
      "1:                                         \n"
      "vsetvli     %[vl], %[w], e16, m1, ta, ma   \n"
      "slli        %[vl2], %[vl], 2               \n"
      "vsetvli     zero, %[vl2], e16, m4, ta, ma  \n"
      "vle16.v     v8, (%[s0])                    \n"
      "vle16.v     v12, (%[s1])                   \n"
      "vwaddu.vv   v16, v8, v12                   \n"
      "vle16.v     v8, (%[s2])                    \n"
      "vle16.v     v12, (%[s3])                   \n"
      "vwaddu.wv   v16, v16, v8                   \n"
      "vwaddu.wv   v16, v16, v12                  \n"
      "srli        %[vl2], %[vl2], 1              \n"
      "vsetvli     zero, %[vl2], e32, m4, ta, ma  \n"
      "vnsrl.wi    v8, v16, 0                     \n"
      "vnsrl.wx    v12, v16, %[c32]               \n"
      "vadd.vv     v16, v8, v12                   \n"
      "vsetvli     zero, %[vl], e32, m2, ta, ma   \n"
      "vnsrl.wi    v8, v16, 0                     \n"
      "vnsrl.wx    v10, v16, %[c32]               \n"
      "vadd.vv     v8, v8, v10                    \n"
      "vadd.vi     v8, v8, 8                      \n"
      "vsetvli     zero, %[vl], e16, m1, ta, ma   \n"
      "vnsrl.wi    v16, v8, 4                     \n"
      "vse16.v     v16, (%[dst_ptr])              \n"
      "sub         %[w], %[w], %[vl]              \n"
      "slli        %[vl2], %[vl], 1               \n"
      "add         %[dst_ptr], %[dst_ptr], %[vl2] \n"
      "slli        %[vl2], %[vl], 3               \n"
      "add         %[s0], %[s0], %[vl2]           \n"
      "add         %[s1], %[s1], %[vl2]           \n"
      "add         %[s2], %[s2], %[vl2]           \n"
      "add         %[s3], %[s3], %[vl2]           \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),      // %[w]
        [s0] "+r"(src_ptr),       // %[s0]
        [s1] "+r"(src_ptr1),      // %[s1]
        [s2] "+r"(src_ptr2),      // %[s2]
        [s3] "+r"(src_ptr3),      // %[s3]
        [dst_ptr] "+r"(dst_ptr),  // %[dst_ptr]
        [vl] "=&r"(vl),           // %[vl]
        [vl2] "=&r"(vl2)          // %[vl2]
      : [c32] "r"(32)             // %[c32]
      : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11", "v12", "v13", "v14",
        "v15", "v16", "v17", "v18", "v19", "v20", "v21", "v22", "v23");
#else
  asm volatile(
      "1:                                         \n"
      "vsetvli     %[vl], %[w], e16, m1, ta, ma   \n"
      "slli        %[vl2], %[vl], 2               \n"
      "vsetvli     zero, %[vl2], e16, m4, ta, ma  \n"
      "vle16.v     v8, (%[s0])                    \n"
      "srli        %[vl2], %[vl2], 1              \n"
      "vsetvli     zero, %[vl2], e16, m2, ta, ma  \n"
      "vnsrl.wi    v12, v8, 0                     \n"
      "vnsrl.wi    v14, v8, 16                    \n"
      "vsetvli     zero, %[vl], e16, m1, ta, ma   \n"
      "vnsrl.wi    v8, v12, 0                     \n"
      "vnsrl.wi    v9, v12, 16                    \n"
      "vnsrl.wi    v10, v14, 0                    \n"
      "vnsrl.wi    v11, v14, 16                   \n"
      "vwaddu.vx   v16, v8, %[c8]                 \n"
      "vwaddu.wv   v16, v16, v9                   \n"
      "vwaddu.wv   v16, v16, v10                  \n"
      "vwaddu.wv   v16, v16, v11                  \n"
      "slli        %[vl2], %[vl], 2               \n"
      "vsetvli     zero, %[vl2], e16, m4, ta, ma  \n"
      "vle16.v     v8, (%[s1])                    \n"
      "srli        %[vl2], %[vl2], 1              \n"
      "vsetvli     zero, %[vl2], e16, m2, ta, ma  \n"
      "vnsrl.wi    v12, v8, 0                     \n"
      "vnsrl.wi    v14, v8, 16                    \n"
      "vsetvli     zero, %[vl], e16, m1, ta, ma   \n"
      "vnsrl.wi    v8, v12, 0                     \n"
      "vnsrl.wi    v9, v12, 16                    \n"
      "vnsrl.wi    v10, v14, 0                    \n"
      "vnsrl.wi    v11, v14, 16                   \n"
      "vwaddu.wv   v16, v16, v8                   \n"
      "vwaddu.wv   v16, v16, v9                   \n"
      "vwaddu.wv   v16, v16, v10                  \n"
      "vwaddu.wv   v16, v16, v11                  \n"
      "slli        %[vl2], %[vl], 2               \n"
      "vsetvli     zero, %[vl2], e16, m4, ta, ma  \n"
      "vle16.v     v8, (%[s2])                    \n"
      "srli        %[vl2], %[vl2], 1              \n"
      "vsetvli     zero, %[vl2], e16, m2, ta, ma  \n"
      "vnsrl.wi    v12, v8, 0                     \n"
      "vnsrl.wi    v14, v8, 16                    \n"
      "vsetvli     zero, %[vl], e16, m1, ta, ma   \n"
      "vnsrl.wi    v8, v12, 0                     \n"
      "vnsrl.wi    v9, v12, 16                    \n"
      "vnsrl.wi    v10, v14, 0                    \n"
      "vnsrl.wi    v11, v14, 16                   \n"
      "vwaddu.wv   v16, v16, v8                   \n"
      "vwaddu.wv   v16, v16, v9                   \n"
      "vwaddu.wv   v16, v16, v10                  \n"
      "vwaddu.wv   v16, v16, v11                  \n"
      "slli        %[vl2], %[vl], 2               \n"
      "vsetvli     zero, %[vl2], e16, m4, ta, ma  \n"
      "vle16.v     v8, (%[s3])                    \n"
      "srli        %[vl2], %[vl2], 1              \n"
      "vsetvli     zero, %[vl2], e16, m2, ta, ma  \n"
      "vnsrl.wi    v12, v8, 0                     \n"
      "vnsrl.wi    v14, v8, 16                    \n"
      "vsetvli     zero, %[vl], e16, m1, ta, ma   \n"
      "vnsrl.wi    v8, v12, 0                     \n"
      "vnsrl.wi    v9, v12, 16                    \n"
      "vnsrl.wi    v10, v14, 0                    \n"
      "vnsrl.wi    v11, v14, 16                   \n"
      "vwaddu.wv   v16, v16, v8                   \n"
      "vwaddu.wv   v16, v16, v9                   \n"
      "vwaddu.wv   v16, v16, v10                  \n"
      "vwaddu.wv   v16, v16, v11                  \n"
      "vnsrl.wi    v8, v16, 4                     \n"
      "vse16.v     v8, (%[dst_ptr])               \n"
      "sub         %[w], %[w], %[vl]              \n"
      "slli        %[vl2], %[vl], 1               \n"
      "add         %[dst_ptr], %[dst_ptr], %[vl2] \n"
      "slli        %[vl2], %[vl], 3               \n"
      "add         %[s0], %[s0], %[vl2]           \n"
      "add         %[s1], %[s1], %[vl2]           \n"
      "add         %[s2], %[s2], %[vl2]           \n"
      "add         %[s3], %[s3], %[vl2]           \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),      // %[w]
        [s0] "+r"(src_ptr),       // %[s0]
        [s1] "+r"(src_ptr1),      // %[s1]
        [s2] "+r"(src_ptr2),      // %[s2]
        [s3] "+r"(src_ptr3),      // %[s3]
        [dst_ptr] "+r"(dst_ptr),  // %[dst_ptr]
        [vl] "=&r"(vl),           // %[vl]
        [vl2] "=&r"(vl2)          // %[vl2]
      : [c8] "r"(8)               // %[c8]
      : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11", "v12", "v13", "v14",
        "v15", "v16", "v17");
#endif
}
#endif

#ifdef HAS_SCALEROWDOWN34_16_RVV
void ScaleRowDown34_16_RVV(const uint16_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint16_t* dst_ptr,
                           int dst_width) {
  (void)src_stride;
  assert(dst_width % 3 == 0);
  size_t w_len = (size_t)(dst_width / 3);
  size_t vl, max_vl, tmp, bytes;
  asm volatile(
      "vsetvli     %[max_vl], zero, e16, m2, ta, ma\n"
      "srli        %[max_vl], %[max_vl], 2        \n"
      "li          %[tmp], 32                     \n"
      "bltu        %[max_vl], %[tmp], 0f          \n"
      "mv          %[max_vl], %[tmp]              \n"
      "0:                                         \n"
      "slli        %[tmp], %[max_vl], 1           \n"
      "add         %[tmp], %[tmp], %[max_vl]      \n"
      "vsetvli     zero, %[tmp], e8, m1, ta, ma   \n"
      "vle8.v      v10, (%[idx])                  \n"
      "vsetvli     zero, %[tmp], e16, m2, ta, ma  \n"
      "vzext.vf2   v28, v10                       \n"

      "1:                                         \n"
      "mv          %[vl], %[w]                    \n"
      "bltu        %[w], %[max_vl], 2f            \n"
      "mv          %[vl], %[max_vl]               \n"
      "2:                                         \n"
      "slli        %[tmp], %[vl], 2               \n"
      "vsetvli     zero, %[tmp], e16, m2, ta, ma  \n"
      "vle16.v     v8, (%[src_ptr])               \n"
      "slli        %[bytes], %[tmp], 1            \n"
      "add         %[src_ptr], %[src_ptr], %[bytes]\n"
      "slli        %[tmp], %[vl], 1               \n"
      "add         %[tmp], %[tmp], %[vl]          \n"
      "vsetvli     zero, %[tmp], e16, m2, ta, ma  \n"
      "vrgather.vv v10, v8, v28                   \n"
      "vse16.v     v10, (%[dst_ptr])              \n"
      "slli        %[bytes], %[tmp], 1            \n"
      "add         %[dst_ptr], %[dst_ptr], %[bytes]\n"
      "sub         %[w], %[w], %[vl]              \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(w_len),            // %[w]
        [src_ptr] "+r"(src_ptr),    // %[src_ptr]
        [dst_ptr] "+r"(dst_ptr),    // %[dst_ptr]
        [vl] "=&r"(vl),             // %[vl]
        [max_vl] "=&r"(max_vl),     // %[max_vl]
        [tmp] "=&r"(tmp),           // %[tmp]
        [bytes] "=&r"(bytes)        // %[bytes]
      : [idx] "r"(kDown34PointIdx)  // %[idx]
      : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11", "v28", "v29");
}
#endif

#ifdef HAS_SCALEROWDOWN34_0_BOX_16_RVV
void ScaleRowDown34_0_Box_16_RVV(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* dst_ptr,
                                 int dst_width) {
  assert(dst_width % 3 == 0);
  const uint16_t* t = (src_stride != 0) ? (src_ptr + src_stride) : src_ptr;
  size_t w_len = (size_t)(dst_width / 3);
  size_t vl, max1, max4, tmp, tm1, bytes, out1;
  // Filter rows horizontally via overlapping unit-stride loads (s and s+1) at
  // LMUL=4, blend vertically (3:1), then compact each m1 register independently
  // with m1 vrgather (drops every 4th lane without vlseg/vsseg or m2 gather).
  asm volatile(
      "csrwi       vxrm, 0                        \n"
      "vsetvli     %[max1], zero, e16, m1, ta, ma \n"
      "srli        %[max1], %[max1], 2            \n"
      "beqz        %[max1], 7f                    \n"
      "slli        %[max4], %[max1], 2            \n"
      "slli        %[tmp], %[max4], 2             \n"
      "vsetvli     zero, %[tmp], e16, m4, ta, ma  \n"
      "vid.v       v24                            \n"
      "vand.vi     v24, v24, 3                    \n"
      "vrsub.vi    v24, v24, 3                    \n"
      "vrsub.vi    v28, v24, 4                    \n"
      "slli        %[out1], %[max1], 1            \n"
      "add         %[out1], %[out1], %[max1]      \n"
      "vsetvli     zero, %[out1], e16, m1, ta, ma \n"
      "vid.v       v0                             \n"
      "vmulhu.vx   v1, v0, %[c21846]              \n"
      "vadd.vv     v0, v0, v1                     \n"
      "addi        %[tm1], %[tmp], -1             \n"

      // Fast loop: 4 m1 registers (max4 groups) per iteration.
      "1:                                         \n"
      "bltu        %[w], %[max4], 2f              \n"
      "vsetvli     zero, %[tm1], e16, m4, ta, ma  \n"
      "vle16.v     v4, (%[s])                     \n"
      "addi        %[bytes], %[s], 2              \n"
      "vle16.v     v8, (%[bytes])                 \n"
      "vwmulu.vv   v16, v4, v24                   \n"
      "vwmaccu.vv  v16, v28, v8                   \n"
      "vnclipu.wi  v4, v16, 2                     \n"
      "vle16.v     v8, (%[t])                     \n"
      "addi        %[bytes], %[t], 2              \n"
      "vle16.v     v12, (%[bytes])                \n"
      "vwmulu.vv   v16, v8, v24                   \n"
      "vwmaccu.vv  v16, v28, v12                  \n"
      "vnclipu.wi  v8, v16, 2                     \n"
      "vwaddu.vx   v16, v8, zero                  \n"
      "vwmaccu.vx  v16, %[c3], v4                 \n"
      "vnclipu.wi  v4, v16, 2                     \n"
      "slli        %[bytes], %[max4], 3           \n"
      "add         %[s], %[s], %[bytes]           \n"
      "add         %[t], %[t], %[bytes]           \n"
      "vsetvli     zero, %[out1], e16, m1, ta, ma \n"
      "slli        %[bytes], %[out1], 1           \n"
      "vrgather.vv v8, v4, v0                     \n"
      "vrgather.vv v9, v5, v0                     \n"
      "vrgather.vv v10, v6, v0                    \n"
      "vrgather.vv v11, v7, v0                    \n"
      "vse16.v     v8, (%[dst_ptr])               \n"
      "add         %[dst_ptr], %[dst_ptr], %[bytes]\n"
      "vse16.v     v9, (%[dst_ptr])               \n"
      "add         %[dst_ptr], %[dst_ptr], %[bytes]\n"
      "vse16.v     v10, (%[dst_ptr])              \n"
      "add         %[dst_ptr], %[dst_ptr], %[bytes]\n"
      "vse16.v     v11, (%[dst_ptr])              \n"
      "add         %[dst_ptr], %[dst_ptr], %[bytes]\n"
      "sub         %[w], %[w], %[max4]            \n"
      "bnez        %[w], 1b                       \n"
      "j           9f                             \n"

      // Tail loop: up to max1 groups per iteration at LMUL=1.
      "2:                                         \n"
      "mv          %[vl], %[w]                    \n"
      "bltu        %[w], %[max1], 3f              \n"
      "mv          %[vl], %[max1]                 \n"
      "3:                                         \n"
      "slli        %[tmp], %[vl], 2               \n"
      "addi        %[bytes], %[tmp], -1           \n"
      "vsetvli     zero, %[bytes], e16, m1, ta, ma\n"
      "vle16.v     v4, (%[s])                     \n"
      "addi        %[bytes], %[s], 2              \n"
      "vle16.v     v8, (%[bytes])                 \n"
      "vwmulu.vv   v16, v4, v24                   \n"
      "vwmaccu.vv  v16, v28, v8                   \n"
      "vnclipu.wi  v4, v16, 2                     \n"
      "vle16.v     v8, (%[t])                     \n"
      "addi        %[bytes], %[t], 2              \n"
      "vle16.v     v12, (%[bytes])                \n"
      "vwmulu.vv   v16, v8, v24                   \n"
      "vwmaccu.vv  v16, v28, v12                  \n"
      "vnclipu.wi  v8, v16, 2                     \n"
      "vwaddu.vx   v16, v8, zero                  \n"
      "vwmaccu.vx  v16, %[c3], v4                 \n"
      "vnclipu.wi  v4, v16, 2                     \n"
      "slli        %[bytes], %[tmp], 1            \n"
      "add         %[s], %[s], %[bytes]           \n"
      "add         %[t], %[t], %[bytes]           \n"
      "slli        %[tmp], %[vl], 1               \n"
      "add         %[tmp], %[tmp], %[vl]          \n"
      "vsetvli     zero, %[tmp], e16, m1, ta, ma  \n"
      "vrgather.vv v8, v4, v0                     \n"
      "vse16.v     v8, (%[dst_ptr])               \n"
      "slli        %[bytes], %[tmp], 1            \n"
      "add         %[dst_ptr], %[dst_ptr], %[bytes]\n"
      "sub         %[w], %[w], %[vl]              \n"
      "bnez        %[w], 2b                       \n"
      "j           9f                             \n"

      // VLEN=32 fallback: 1 group (3 outputs) per iteration at LMUL=2.
      "7:                                         \n"
      "li          %[tmp], 3                      \n"
      "vsetvli     zero, %[tmp], e16, m2, ta, ma  \n"
      "vid.v       v24                            \n"
      "vrsub.vi    v24, v24, 3                    \n"
      "vrsub.vi    v28, v24, 4                    \n"
      "8:                                         \n"
      "vle16.v     v4, (%[s])                     \n"
      "addi        %[bytes], %[s], 2              \n"
      "vle16.v     v8, (%[bytes])                 \n"
      "vwmulu.vv   v16, v4, v24                   \n"
      "vwmaccu.vv  v16, v28, v8                   \n"
      "vnclipu.wi  v4, v16, 2                     \n"
      "vle16.v     v8, (%[t])                     \n"
      "addi        %[bytes], %[t], 2              \n"
      "vle16.v     v12, (%[bytes])                \n"
      "vwmulu.vv   v16, v8, v24                   \n"
      "vwmaccu.vv  v16, v28, v12                  \n"
      "vnclipu.wi  v8, v16, 2                     \n"
      "vwaddu.vx   v16, v8, zero                  \n"
      "vwmaccu.vx  v16, %[c3], v4                 \n"
      "vnclipu.wi  v4, v16, 2                     \n"
      "vse16.v     v4, (%[dst_ptr])               \n"
      "addi        %[s], %[s], 8                  \n"
      "addi        %[t], %[t], 8                  \n"
      "addi        %[dst_ptr], %[dst_ptr], 6      \n"
      "addi        %[w], %[w], -1                 \n"
      "bnez        %[w], 8b                       \n"
      "9:                                         \n"
      : [w] "+r"(w_len),          // %[w]
        [s] "+r"(src_ptr),        // %[s]
        [t] "+r"(t),              // %[t]
        [dst_ptr] "+r"(dst_ptr),  // %[dst_ptr]
        [vl] "=&r"(vl),           // %[vl]
        [max1] "=&r"(max1),       // %[max1]
        [max4] "=&r"(max4),       // %[max4]
        [tmp] "=&r"(tmp),         // %[tmp]
        [tm1] "=&r"(tm1),         // %[tm1]
        [bytes] "=&r"(bytes),     // %[bytes]
        [out1] "=&r"(out1)        // %[out1]
      : [c21846] "r"(21846),      // %[c21846]
        [c3] "r"(3)               // %[c3]
      : RVV_VL_CLOBBER "memory", "v0", "v1", "v4", "v5", "v6", "v7", "v8", "v9",
        "v10", "v11", "v12", "v13", "v14", "v15", "v16", "v17", "v18", "v19",
        "v20", "v21", "v22", "v23", "v24", "v25", "v26", "v27", "v28", "v29",
        "v30", "v31");
}
#endif

#ifdef HAS_SCALEROWDOWN34_1_BOX_16_RVV
void ScaleRowDown34_1_Box_16_RVV(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* dst_ptr,
                                 int dst_width) {
  assert(dst_width % 3 == 0);
  const uint16_t* t = (src_stride != 0) ? (src_ptr + src_stride) : src_ptr;
  size_t w_len = (size_t)(dst_width / 3);
  size_t vl, max1, max4, tmp, tm1, bytes, out1;
  asm volatile(
      "csrwi       vxrm, 0                        \n"
      "vsetvli     %[max1], zero, e16, m1, ta, ma \n"
      "srli        %[max1], %[max1], 2            \n"
      "beqz        %[max1], 7f                    \n"
      "slli        %[max4], %[max1], 2            \n"
      "slli        %[tmp], %[max4], 2             \n"
      "vsetvli     zero, %[tmp], e16, m4, ta, ma  \n"
      "vid.v       v24                            \n"
      "vand.vi     v24, v24, 3                    \n"
      "vrsub.vi    v24, v24, 3                    \n"
      "vrsub.vi    v28, v24, 4                    \n"
      "slli        %[out1], %[max1], 1            \n"
      "add         %[out1], %[out1], %[max1]      \n"
      "vsetvli     zero, %[out1], e16, m1, ta, ma \n"
      "vid.v       v0                             \n"
      "vmulhu.vx   v1, v0, %[c21846]              \n"
      "vadd.vv     v0, v0, v1                     \n"
      "addi        %[tm1], %[tmp], -1             \n"

      // Fast loop: 4 m1 registers (max4 groups) per iteration.
      "1:                                         \n"
      "bltu        %[w], %[max4], 2f              \n"
      "vsetvli     zero, %[tm1], e16, m4, ta, ma  \n"
      "vle16.v     v4, (%[s])                     \n"
      "addi        %[bytes], %[s], 2              \n"
      "vle16.v     v8, (%[bytes])                 \n"
      "vwmulu.vv   v16, v4, v24                   \n"
      "vwmaccu.vv  v16, v28, v8                   \n"
      "vnclipu.wi  v4, v16, 2                     \n"
      "vle16.v     v8, (%[t])                     \n"
      "addi        %[bytes], %[t], 2              \n"
      "vle16.v     v12, (%[bytes])                \n"
      "vwmulu.vv   v16, v8, v24                   \n"
      "vwmaccu.vv  v16, v28, v12                  \n"
      "vnclipu.wi  v8, v16, 2                     \n"
      "vaaddu.vv   v4, v4, v8                     \n"
      "slli        %[bytes], %[max4], 3           \n"
      "add         %[s], %[s], %[bytes]           \n"
      "add         %[t], %[t], %[bytes]           \n"
      "vsetvli     zero, %[out1], e16, m1, ta, ma \n"
      "slli        %[bytes], %[out1], 1           \n"
      "vrgather.vv v8, v4, v0                     \n"
      "vrgather.vv v9, v5, v0                     \n"
      "vrgather.vv v10, v6, v0                    \n"
      "vrgather.vv v11, v7, v0                    \n"
      "vse16.v     v8, (%[dst_ptr])               \n"
      "add         %[dst_ptr], %[dst_ptr], %[bytes]\n"
      "vse16.v     v9, (%[dst_ptr])               \n"
      "add         %[dst_ptr], %[dst_ptr], %[bytes]\n"
      "vse16.v     v10, (%[dst_ptr])              \n"
      "add         %[dst_ptr], %[dst_ptr], %[bytes]\n"
      "vse16.v     v11, (%[dst_ptr])              \n"
      "add         %[dst_ptr], %[dst_ptr], %[bytes]\n"
      "sub         %[w], %[w], %[max4]            \n"
      "bnez        %[w], 1b                       \n"
      "j           9f                             \n"

      // Tail loop: up to max1 groups per iteration at LMUL=1.
      "2:                                         \n"
      "mv          %[vl], %[w]                    \n"
      "bltu        %[w], %[max1], 3f              \n"
      "mv          %[vl], %[max1]                 \n"
      "3:                                         \n"
      "slli        %[tmp], %[vl], 2               \n"
      "addi        %[bytes], %[tmp], -1           \n"
      "vsetvli     zero, %[bytes], e16, m1, ta, ma\n"
      "vle16.v     v4, (%[s])                     \n"
      "addi        %[bytes], %[s], 2              \n"
      "vle16.v     v8, (%[bytes])                 \n"
      "vwmulu.vv   v16, v4, v24                   \n"
      "vwmaccu.vv  v16, v28, v8                   \n"
      "vnclipu.wi  v4, v16, 2                     \n"
      "vle16.v     v8, (%[t])                     \n"
      "addi        %[bytes], %[t], 2              \n"
      "vle16.v     v12, (%[bytes])                \n"
      "vwmulu.vv   v16, v8, v24                   \n"
      "vwmaccu.vv  v16, v28, v12                  \n"
      "vnclipu.wi  v8, v16, 2                     \n"
      "vaaddu.vv   v4, v4, v8                     \n"
      "slli        %[bytes], %[tmp], 1            \n"
      "add         %[s], %[s], %[bytes]           \n"
      "add         %[t], %[t], %[bytes]           \n"
      "slli        %[tmp], %[vl], 1               \n"
      "add         %[tmp], %[tmp], %[vl]          \n"
      "vsetvli     zero, %[tmp], e16, m1, ta, ma  \n"
      "vrgather.vv v8, v4, v0                     \n"
      "vse16.v     v8, (%[dst_ptr])               \n"
      "slli        %[bytes], %[tmp], 1            \n"
      "add         %[dst_ptr], %[dst_ptr], %[bytes]\n"
      "sub         %[w], %[w], %[vl]              \n"
      "bnez        %[w], 2b                       \n"
      "j           9f                             \n"

      // VLEN=32 fallback: 1 group (3 outputs) per iteration at LMUL=2.
      "7:                                         \n"
      "li          %[tmp], 3                      \n"
      "vsetvli     zero, %[tmp], e16, m2, ta, ma  \n"
      "vid.v       v24                            \n"
      "vrsub.vi    v24, v24, 3                    \n"
      "vrsub.vi    v28, v24, 4                    \n"
      "8:                                         \n"
      "vle16.v     v4, (%[s])                     \n"
      "addi        %[bytes], %[s], 2              \n"
      "vle16.v     v8, (%[bytes])                 \n"
      "vwmulu.vv   v16, v4, v24                   \n"
      "vwmaccu.vv  v16, v28, v8                   \n"
      "vnclipu.wi  v4, v16, 2                     \n"
      "vle16.v     v8, (%[t])                     \n"
      "addi        %[bytes], %[t], 2              \n"
      "vle16.v     v12, (%[bytes])                \n"
      "vwmulu.vv   v16, v8, v24                   \n"
      "vwmaccu.vv  v16, v28, v12                  \n"
      "vnclipu.wi  v8, v16, 2                     \n"
      "vaaddu.vv   v4, v4, v8                     \n"
      "vse16.v     v4, (%[dst_ptr])               \n"
      "addi        %[s], %[s], 8                  \n"
      "addi        %[t], %[t], 8                  \n"
      "addi        %[dst_ptr], %[dst_ptr], 6      \n"
      "addi        %[w], %[w], -1                 \n"
      "bnez        %[w], 8b                       \n"
      "9:                                         \n"
      : [w] "+r"(w_len),          // %[w]
        [s] "+r"(src_ptr),        // %[s]
        [t] "+r"(t),              // %[t]
        [dst_ptr] "+r"(dst_ptr),  // %[dst_ptr]
        [vl] "=&r"(vl),           // %[vl]
        [max1] "=&r"(max1),       // %[max1]
        [max4] "=&r"(max4),       // %[max4]
        [tmp] "=&r"(tmp),         // %[tmp]
        [tm1] "=&r"(tm1),         // %[tm1]
        [bytes] "=&r"(bytes),     // %[bytes]
        [out1] "=&r"(out1)        // %[out1]
      : [c21846] "r"(21846)       // %[c21846]
      : RVV_VL_CLOBBER "memory", "v0", "v1", "v4", "v5", "v6", "v7", "v8", "v9",
        "v10", "v11", "v12", "v13", "v14", "v15", "v16", "v17", "v18", "v19",
        "v20", "v21", "v22", "v23", "v24", "v25", "v26", "v27", "v28", "v29",
        "v30", "v31");
}
#endif

#ifdef HAS_SCALEROWDOWN38_16_RVV
void ScaleRowDown38_16_RVV(const uint16_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint16_t* dst_ptr,
                           int dst_width) {
  (void)src_stride;
  assert(dst_width % 3 == 0);
  size_t w_len = (size_t)(dst_width / 3);
  size_t vl, max_vl, tmp, bytes;
  asm volatile(
      "vsetvli     %[max_vl], zero, e16, m2, ta, ma\n"
      "srli        %[max_vl], %[max_vl], 3        \n"
      "beqz        %[max_vl], 7f                  \n"
      "li          %[tmp], 16                     \n"
      "bltu        %[max_vl], %[tmp], 0f          \n"
      "mv          %[max_vl], %[tmp]              \n"
      "0:                                         \n"
      "slli        %[tmp], %[max_vl], 1           \n"
      "add         %[tmp], %[tmp], %[max_vl]      \n"
      "vsetvli     zero, %[tmp], e8, m1, ta, ma   \n"
      "vle8.v      v10, (%[idx])                  \n"
      "vsetvli     zero, %[tmp], e16, m2, ta, ma  \n"
      "vzext.vf2   v28, v10                       \n"

      "1:                                         \n"
      "mv          %[vl], %[w]                    \n"
      "bltu        %[w], %[max_vl], 2f            \n"
      "mv          %[vl], %[max_vl]               \n"
      "2:                                         \n"
      "slli        %[tmp], %[vl], 3               \n"
      "vsetvli     zero, %[tmp], e16, m2, ta, ma  \n"
      "vle16.v     v8, (%[src_ptr])               \n"
      "slli        %[bytes], %[tmp], 1            \n"
      "add         %[src_ptr], %[src_ptr], %[bytes]\n"
      "slli        %[tmp], %[vl], 1               \n"
      "add         %[tmp], %[tmp], %[vl]          \n"
      "vsetvli     zero, %[tmp], e16, m2, ta, ma  \n"
      "vrgather.vv v10, v8, v28                   \n"
      "vse16.v     v10, (%[dst_ptr])              \n"
      "slli        %[bytes], %[tmp], 1            \n"
      "add         %[dst_ptr], %[dst_ptr], %[bytes]\n"
      "sub         %[w], %[w], %[vl]              \n"
      "bgtz        %[w], 1b                       \n"
      "j           99f                            \n"

      // VLEN=32 fallback: 1 group (8 -> 3 pixels) per iteration at LMUL=4.
      "7:                                         \n"
      "li          %[tmp], 3                      \n"
      "vsetvli     zero, %[tmp], e8, m1, ta, ma   \n"
      "vle8.v      v10, (%[idx])                  \n"
      "vsetvli     zero, %[tmp], e16, m4, ta, ma  \n"
      "vzext.vf2   v28, v10                       \n"
      "8:                                         \n"
      "li          %[tmp], 8                      \n"
      "vsetvli     zero, %[tmp], e16, m4, ta, ma  \n"
      "vle16.v     v8, (%[src_ptr])               \n"
      "addi        %[src_ptr], %[src_ptr], 16     \n"
      "li          %[tmp], 3                      \n"
      "vsetvli     zero, %[tmp], e16, m4, ta, ma  \n"
      "vrgather.vv v12, v8, v28                   \n"
      "vse16.v     v12, (%[dst_ptr])              \n"
      "addi        %[dst_ptr], %[dst_ptr], 6      \n"
      "addi        %[w], %[w], -1                 \n"
      "bgtz        %[w], 8b                       \n"
      "99:                                        \n"
      : [w] "+r"(w_len),          // %[w]
        [src_ptr] "+r"(src_ptr),  // %[src_ptr]
        [dst_ptr] "+r"(dst_ptr),  // %[dst_ptr]
        [vl] "=&r"(vl),           // %[vl]
        [max_vl] "=&r"(max_vl),   // %[max_vl]
        [tmp] "=&r"(tmp),         // %[tmp]
        [bytes] "=&r"(bytes)      // %[bytes]
      : [idx] "r"(kDown38IdxA)    // %[idx]
      : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11", "v12", "v13", "v14",
        "v15", "v28", "v29", "v30", "v31");
}
#endif

#ifdef HAS_SCALEROWDOWN38_2_BOX_16_RVV
void ScaleRowDown38_2_Box_16_RVV(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* dst_ptr,
                                 int dst_width) {
  assert(dst_width % 3 == 0);
  const uint16_t* src_ptr1 = src_ptr + src_stride;
  size_t w_len = (size_t)(dst_width / 3);
  size_t vl, max_vl, tmp, bytes;
  asm volatile(
      "vsetvli     %[max_vl], zero, e16, m2, ta, ma\n"
      "srli        %[max_vl], %[max_vl], 3        \n"
      "beqz        %[max_vl], 7f                  \n"
      "li          %[tmp], 16                     \n"
      "bltu        %[max_vl], %[tmp], 0f          \n"
      "mv          %[max_vl], %[tmp]              \n"
      "0:                                         \n"
      "slli        %[tmp], %[max_vl], 1           \n"
      "add         %[tmp], %[tmp], %[max_vl]      \n"
      "vsetvli     zero, %[tmp], e8, m1, ta, ma   \n"
      "vlm.v       v0, (%[mask])                  \n"
      "vle8.v      v10, (%[idx])                  \n"
      "vsetvli     zero, %[tmp], e16, m2, ta, ma  \n"
      "vzext.vf2   v24, v10                       \n"
      "vadd.vi     v26, v24, 1                    \n"
      "vadd.vi     v28, v24, 2                    \n"
      "vsetvli     zero, %[tmp], e32, m4, ta, ma  \n"
      "vmv.v.x     v20, %[coeff_b]                \n"
      "vmerge.vxm  v20, v20, %[coeff_a], v0       \n"

      "1:                                         \n"
      "mv          %[vl], %[w]                    \n"
      "bltu        %[w], %[max_vl], 2f            \n"
      "mv          %[vl], %[max_vl]               \n"
      "2:                                         \n"
      "slli        %[tmp], %[vl], 3               \n"
      "vsetvli     zero, %[tmp], e16, m2, ta, ma  \n"
      "vle16.v     v8, (%[s0])                    \n"
      "vle16.v     v10, (%[s1])                   \n"
      "vwaddu.vv   v4, v8, v10                    \n"
      "slli        %[bytes], %[tmp], 1            \n"
      "add         %[s0], %[s0], %[bytes]         \n"
      "add         %[s1], %[s1], %[bytes]         \n"
      "slli        %[tmp], %[vl], 1               \n"
      "add         %[tmp], %[tmp], %[vl]          \n"
      "vsetvli     zero, %[tmp], e32, m4, ta, mu  \n"
      "vrgatherei16.vv v8, v4, v24                \n"
      "vrgatherei16.vv v12, v4, v26               \n"
      "vrgatherei16.vv v16, v4, v28               \n"
      "vadd.vv     v8, v8, v12                    \n"
      "vadd.vv     v8, v8, v16, v0.t              \n"
      "vmul.vv     v8, v8, v20                    \n"
      "vsetvli     zero, %[tmp], e16, m2, ta, ma  \n"
      "vnsrl.wi    v8, v8, 16                     \n"
      "vse16.v     v8, (%[dst_ptr])               \n"
      "slli        %[bytes], %[tmp], 1            \n"
      "add         %[dst_ptr], %[dst_ptr], %[bytes]\n"
      "sub         %[w], %[w], %[vl]              \n"
      "bgtz        %[w], 1b                       \n"
      "j           99f                            \n"

      // VLEN=32 fallback: 1 group (8 -> 3 pixels) per iteration.
      "7:                                         \n"
      "lhu         %[vl], 0(%[s0])                \n"
      "lhu         %[tmp], 2(%[s0])               \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "lhu         %[tmp], 4(%[s0])               \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "lhu         %[tmp], 0(%[s1])               \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "lhu         %[tmp], 2(%[s1])               \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "lhu         %[tmp], 4(%[s1])               \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "mul         %[vl], %[vl], %[coeff_a]       \n"
      "srli        %[vl], %[vl], 16               \n"
      "sh          %[vl], 0(%[dst_ptr])           \n"
      "lhu         %[vl], 6(%[s0])                \n"
      "lhu         %[tmp], 8(%[s0])               \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "lhu         %[tmp], 10(%[s0])              \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "lhu         %[tmp], 6(%[s1])               \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "lhu         %[tmp], 8(%[s1])               \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "lhu         %[tmp], 10(%[s1])              \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "mul         %[vl], %[vl], %[coeff_a]       \n"
      "srli        %[vl], %[vl], 16               \n"
      "sh          %[vl], 2(%[dst_ptr])           \n"
      "lhu         %[vl], 12(%[s0])               \n"
      "lhu         %[tmp], 14(%[s0])              \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "lhu         %[tmp], 12(%[s1])              \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "lhu         %[tmp], 14(%[s1])              \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "mul         %[vl], %[vl], %[coeff_b]       \n"
      "srli        %[vl], %[vl], 16               \n"
      "sh          %[vl], 4(%[dst_ptr])           \n"
      "addi        %[s0], %[s0], 16               \n"
      "addi        %[s1], %[s1], 16               \n"
      "addi        %[dst_ptr], %[dst_ptr], 6      \n"
      "addi        %[w], %[w], -1                 \n"
      "bgtz        %[w], 7b                       \n"
      "99:                                        \n"
      : [w] "+r"(w_len),             // %[w]
        [s0] "+r"(src_ptr),          // %[s0]
        [s1] "+r"(src_ptr1),         // %[s1]
        [dst_ptr] "+r"(dst_ptr),     // %[dst_ptr]
        [vl] "=&r"(vl),              // %[vl]
        [max_vl] "=&r"(max_vl),      // %[max_vl]
        [tmp] "=&r"(tmp),            // %[tmp]
        [bytes] "=&r"(bytes)         // %[bytes]
      : [idx] "r"(kDown38IdxA),      // %[idx]
        [mask] "r"(kDown38Mask),     // %[mask]
        [coeff_a] "r"(65536u / 6u),  // %[coeff_a]
        [coeff_b] "r"(65536u / 4u)   // %[coeff_b]
      : RVV_VL_CLOBBER "memory", "v0", "v4", "v5", "v6", "v7", "v8", "v9",
        "v10", "v11", "v12", "v13", "v14", "v15", "v16", "v17", "v18", "v19",
        "v20", "v21", "v22", "v23", "v24", "v25", "v26", "v27", "v28", "v29");
}
#endif

#ifdef HAS_SCALEROWDOWN38_3_BOX_16_RVV
void ScaleRowDown38_3_Box_16_RVV(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* dst_ptr,
                                 int dst_width) {
  assert(dst_width % 3 == 0);
  const uint16_t* src_ptr1 = src_ptr + src_stride;
  const uint16_t* src_ptr2 = src_ptr1 + src_stride;
  size_t w_len = (size_t)(dst_width / 3);
  size_t vl, max_vl, tmp, bytes;
  asm volatile(
      "vsetvli     %[max_vl], zero, e16, m2, ta, ma\n"
      "srli        %[max_vl], %[max_vl], 3        \n"
      "beqz        %[max_vl], 7f                  \n"
      "li          %[tmp], 16                     \n"
      "bltu        %[max_vl], %[tmp], 0f          \n"
      "mv          %[max_vl], %[tmp]              \n"
      "0:                                         \n"
      "slli        %[tmp], %[max_vl], 1           \n"
      "add         %[tmp], %[tmp], %[max_vl]      \n"
      "vsetvli     zero, %[tmp], e8, m1, ta, ma   \n"
      "vlm.v       v0, (%[mask])                  \n"
      "vle8.v      v10, (%[idx])                  \n"
      "vsetvli     zero, %[tmp], e16, m2, ta, ma  \n"
      "vzext.vf2   v24, v10                       \n"
      "vadd.vi     v26, v24, 1                    \n"
      "vadd.vi     v28, v24, 2                    \n"
      "vsetvli     zero, %[tmp], e32, m4, ta, ma  \n"
      "vmv.v.x     v20, %[coeff_b]                \n"
      "vmerge.vxm  v20, v20, %[coeff_a], v0       \n"

      "1:                                         \n"
      "mv          %[vl], %[w]                    \n"
      "bltu        %[w], %[max_vl], 2f            \n"
      "mv          %[vl], %[max_vl]               \n"
      "2:                                         \n"
      "slli        %[tmp], %[vl], 3               \n"
      "vsetvli     zero, %[tmp], e16, m2, ta, ma  \n"
      "vle16.v     v8, (%[s0])                    \n"
      "vle16.v     v10, (%[s1])                   \n"
      "vle16.v     v12, (%[s2])                   \n"
      "vwaddu.vv   v4, v8, v10                    \n"
      "vwaddu.wv   v4, v4, v12                    \n"
      "slli        %[bytes], %[tmp], 1            \n"
      "add         %[s0], %[s0], %[bytes]         \n"
      "add         %[s1], %[s1], %[bytes]         \n"
      "add         %[s2], %[s2], %[bytes]         \n"
      "slli        %[tmp], %[vl], 1               \n"
      "add         %[tmp], %[tmp], %[vl]          \n"
      "vsetvli     zero, %[tmp], e32, m4, ta, mu  \n"
      "vrgatherei16.vv v8, v4, v24                \n"
      "vrgatherei16.vv v12, v4, v26               \n"
      "vrgatherei16.vv v16, v4, v28               \n"
      "vadd.vv     v8, v8, v12                    \n"
      "vadd.vv     v8, v8, v16, v0.t              \n"
      "vmul.vv     v8, v8, v20                    \n"
      "vsetvli     zero, %[tmp], e16, m2, ta, ma  \n"
      "vnsrl.wi    v8, v8, 16                     \n"
      "vse16.v     v8, (%[dst_ptr])               \n"
      "slli        %[bytes], %[tmp], 1            \n"
      "add         %[dst_ptr], %[dst_ptr], %[bytes]\n"
      "sub         %[w], %[w], %[vl]              \n"
      "bgtz        %[w], 1b                       \n"
      "j           99f                            \n"

      // VLEN=32 fallback: 1 group (8 -> 3 pixels) per iteration.
      "7:                                         \n"
      "lhu         %[vl], 0(%[s0])                \n"
      "lhu         %[tmp], 2(%[s0])               \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "lhu         %[tmp], 4(%[s0])               \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "lhu         %[tmp], 0(%[s1])               \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "lhu         %[tmp], 2(%[s1])               \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "lhu         %[tmp], 4(%[s1])               \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "lhu         %[tmp], 0(%[s2])               \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "lhu         %[tmp], 2(%[s2])               \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "lhu         %[tmp], 4(%[s2])               \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "mul         %[vl], %[vl], %[coeff_a]       \n"
      "srli        %[vl], %[vl], 16               \n"
      "sh          %[vl], 0(%[dst_ptr])           \n"
      "lhu         %[vl], 6(%[s0])                \n"
      "lhu         %[tmp], 8(%[s0])               \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "lhu         %[tmp], 10(%[s0])              \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "lhu         %[tmp], 6(%[s1])               \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "lhu         %[tmp], 8(%[s1])               \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "lhu         %[tmp], 10(%[s1])              \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "lhu         %[tmp], 6(%[s2])               \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "lhu         %[tmp], 8(%[s2])               \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "lhu         %[tmp], 10(%[s2])              \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "mul         %[vl], %[vl], %[coeff_a]       \n"
      "srli        %[vl], %[vl], 16               \n"
      "sh          %[vl], 2(%[dst_ptr])           \n"
      "lhu         %[vl], 12(%[s0])               \n"
      "lhu         %[tmp], 14(%[s0])              \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "lhu         %[tmp], 12(%[s1])              \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "lhu         %[tmp], 14(%[s1])              \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "lhu         %[tmp], 12(%[s2])              \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "lhu         %[tmp], 14(%[s2])              \n"
      "add         %[vl], %[vl], %[tmp]           \n"
      "mul         %[vl], %[vl], %[coeff_b]       \n"
      "srli        %[vl], %[vl], 16               \n"
      "sh          %[vl], 4(%[dst_ptr])           \n"
      "addi        %[s0], %[s0], 16               \n"
      "addi        %[s1], %[s1], 16               \n"
      "addi        %[s2], %[s2], 16               \n"
      "addi        %[dst_ptr], %[dst_ptr], 6      \n"
      "addi        %[w], %[w], -1                 \n"
      "bgtz        %[w], 7b                       \n"
      "99:                                        \n"
      : [w] "+r"(w_len),             // %[w]
        [s0] "+r"(src_ptr),          // %[s0]
        [s1] "+r"(src_ptr1),         // %[s1]
        [s2] "+r"(src_ptr2),         // %[s2]
        [dst_ptr] "+r"(dst_ptr),     // %[dst_ptr]
        [vl] "=&r"(vl),              // %[vl]
        [max_vl] "=&r"(max_vl),      // %[max_vl]
        [tmp] "=&r"(tmp),            // %[tmp]
        [bytes] "=&r"(bytes)         // %[bytes]
      : [idx] "r"(kDown38IdxA),      // %[idx]
        [mask] "r"(kDown38Mask),     // %[mask]
        [coeff_a] "r"(65536u / 9u),  // %[coeff_a]
        [coeff_b] "r"(65536u / 6u)   // %[coeff_b]
      : RVV_VL_CLOBBER "memory", "v0", "v4", "v5", "v6", "v7", "v8", "v9",
        "v10", "v11", "v12", "v13", "v14", "v15", "v16", "v17", "v18", "v19",
        "v20", "v21", "v22", "v23", "v24", "v25", "v26", "v27", "v28", "v29");
}
#endif

#ifdef HAS_SCALEROWUP2_LINEAR_16_RVV
void ScaleRowUp2_Linear_16_RVV(const uint16_t* src_ptr,
                               uint16_t* dst_ptr,
                               int dst_width) {
  int src_width = (dst_width - 1) >> 1;
  dst_ptr[0] = src_ptr[0];
  if (src_width > 0) {
    size_t vl, n;
    const uint16_t* src_next;
    uint16_t* work_dst = dst_ptr + 1;
    asm volatile(
        "1:                                         \n"
        "vsetvli     %[vl], %[w], e16, m2, ta, ma   \n"
        "vle16.v     v8, (%[s])                     \n"
        "addi        %[src_next], %[s], 2           \n"
        "vle16.v     v10, (%[src_next])             \n"
        "vwaddu.vx   v16, v10, %[c2]                \n"
        "vwmaccu.vx  v16, %[c3], v8                 \n"
        "vnsrl.wi    v12, v16, 2                    \n"
        "vwaddu.vx   v16, v8, %[c2]                 \n"
        "vwmaccu.vx  v16, %[c3], v10                \n"
        "vnsrl.wi    v14, v16, 2                    \n"
        // Interleave even (v12) and odd (v14) into v16..v19 (e32, m4).
        "vwaddu.vv   v16, v12, v14                  \n"
        "vwmaccu.vx  v16, %[kff], v14               \n"
        "slli        %[n], %[vl], 1                 \n"
        "vsetvli     zero, %[n], e16, m4, ta, ma    \n"
        "vse16.v     v16, (%[d])                    \n"
        "sub         %[w], %[w], %[vl]              \n"
        "add         %[s], %[s], %[n]               \n"
        "slli        %[n], %[n], 1                  \n"
        "add         %[d], %[d], %[n]               \n"
        "bgtz        %[w], 1b                       \n"
        : [w] "+r"(src_width),        // %[w]
          [s] "+r"(src_ptr),          // %[s]
          [d] "+r"(work_dst),         // %[d]
          [vl] "=&r"(vl),             // %[vl]
          [n] "=&r"(n),               // %[n]
          [src_next] "=&r"(src_next)  // %[src_next]
        : [c2] "r"(2),                // %[c2]
          [c3] "r"(3),                // %[c3]
          [kff] "r"(-1L)              // %[kff]
        : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11", "v12", "v13",
          "v14", "v15", "v16", "v17", "v18", "v19");
  }
  dst_ptr[dst_width - 1] = src_ptr[0];
}
#endif

#ifdef HAS_SCALEROWUP2_BILINEAR_16_RVV
void ScaleRowUp2_Bilinear_16_RVV(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* dst_ptr,
                                 ptrdiff_t dst_stride,
                                 int dst_width) {
  int src_width = (dst_width - 1) >> 1;
  const uint16_t* t = src_ptr + src_stride;
  uint16_t* e = dst_ptr + dst_stride;
  dst_ptr[0] = (uint16_t)((3u * src_ptr[0] + t[0] + 2u) >> 2);
  e[0] = (uint16_t)((src_ptr[0] + 3u * t[0] + 2u) >> 2);
  if (src_width > 0) {
    size_t vl, n;
    const uint16_t* tmp_ptr;
    uint16_t* work_d = dst_ptr + 1;
    uint16_t* work_e = e + 1;
    asm volatile(
        "1:                                         \n"
        "vsetvli     %[vl], %[w], e16, m2, ta, ma   \n"
        "vle16.v     v0, (%[s])                     \n"
        "addi        %[tmp_ptr], %[s], 2            \n"
        "vle16.v     v2, (%[tmp_ptr])               \n"
        "vwaddu.vx   v8, v2, %[c2]                  \n"
        "vwaddu.vx   v12, v0, %[c2]                 \n"
        "vwmaccu.vx  v8, %[c3], v0                  \n"
        "vwmaccu.vx  v12, %[c3], v2                 \n"
        "vle16.v     v4, (%[t])                     \n"
        "addi        %[tmp_ptr], %[t], 2            \n"
        "vle16.v     v6, (%[tmp_ptr])               \n"
        "vwaddu.vx   v16, v6, %[c2]                 \n"
        "vwaddu.vx   v20, v4, %[c2]                 \n"
        "vwmaccu.vx  v16, %[c3], v4                 \n"
        "vwmaccu.vx  v20, %[c3], v6                 \n"
        "vmv4r.v     v24, v16                       \n"
        "vmv4r.v     v28, v20                       \n"
        "vsetvli     zero, zero, e32, m4, ta, ma    \n"
        "vmacc.vx    v16, %[c3], v8                 \n"
        "vmacc.vx    v20, %[c3], v12                \n"
        "vmacc.vx    v8, %[c3], v24                 \n"
        "vmacc.vx    v12, %[c3], v28                \n"
        "vsetvli     zero, zero, e16, m2, ta, ma    \n"
        "vnsrl.wi    v0, v16, 4                     \n"
        "vnsrl.wi    v2, v20, 4                     \n"
        "vnsrl.wi    v4, v8, 4                      \n"
        "vnsrl.wi    v6, v12, 4                     \n"
        "vwaddu.vv   v8, v0, v2                     \n"
        "vwmaccu.vx  v8, %[kff], v2                 \n"
        "vwaddu.vv   v12, v4, v6                    \n"
        "vwmaccu.vx  v12, %[kff], v6                \n"
        "slli        %[n], %[vl], 1                 \n"
        "vsetvli     zero, %[n], e16, m4, ta, ma    \n"
        "vse16.v     v8, (%[d])                     \n"
        "vse16.v     v12, (%[e])                    \n"
        "sub         %[w], %[w], %[vl]              \n"
        "add         %[s], %[s], %[n]               \n"
        "add         %[t], %[t], %[n]               \n"
        "slli        %[n], %[n], 1                  \n"
        "add         %[d], %[d], %[n]               \n"
        "add         %[e], %[e], %[n]               \n"
        "bgtz        %[w], 1b                       \n"
        : [w] "+r"(src_width),      // %[w]
          [s] "+r"(src_ptr),        // %[s]
          [t] "+r"(t),              // %[t]
          [d] "+r"(work_d),         // %[d]
          [e] "+r"(work_e),         // %[e]
          [vl] "=&r"(vl),           // %[vl]
          [n] "=&r"(n),             // %[n]
          [tmp_ptr] "=&r"(tmp_ptr)  // %[tmp_ptr]
        : [c2] "r"(2),              // %[c2]
          [c3] "r"(3),              // %[c3]
          [kff] "r"(-1L)            // %[kff]
        : RVV_VL_CLOBBER "memory", "v0", "v1", "v2", "v3", "v4", "v5", "v6",
          "v7", "v8", "v9", "v10", "v11", "v12", "v13", "v14", "v15", "v16",
          "v17", "v18", "v19", "v20", "v21", "v22", "v23", "v24", "v25", "v26",
          "v27", "v28", "v29", "v30", "v31");
  }
  dst_ptr[dst_width - 1] = (uint16_t)((3u * src_ptr[0] + t[0] + 2u) >> 2);
  e[dst_width - 1] = (uint16_t)((src_ptr[0] + 3u * t[0] + 2u) >> 2);
}
#endif

#ifdef HAS_SCALEUVROWUP2_LINEAR_16_RVV
void ScaleUVRowUp2_Linear_16_RVV(const uint16_t* src_ptr,
                                 uint16_t* dst_ptr,
                                 int dst_width) {
  int src_pairs = (dst_width - 1) >> 1;
  dst_ptr[0] = src_ptr[0];
  dst_ptr[1] = src_ptr[1];
  if (src_pairs > 0) {
    size_t w_elems = (size_t)src_pairs * 2;
    size_t vl, n;
    const uint16_t* src_next;
    uint16_t* work_dst = dst_ptr + 2;
    asm volatile(
        "1:                                         \n"
        "vsetvli     %[vl], %[w], e16, m2, ta, ma   \n"
        "andi        %[vl], %[vl], -2               \n"
        "vsetvli     zero, %[vl], e16, m2, ta, ma   \n"
        "vle16.v     v8, (%[s])                     \n"
        "addi        %[src_next], %[s], 4           \n"
        "vle16.v     v10, (%[src_next])             \n"
        "vwaddu.vx   v16, v10, %[c2]                \n"
        "vwmaccu.vx  v16, %[c3], v8                 \n"
        "vnsrl.wi    v12, v16, 2                    \n"
        "vwaddu.vx   v16, v8, %[c2]                 \n"
        "vwmaccu.vx  v16, %[c3], v10                \n"
        "vnsrl.wi    v14, v16, 2                    \n"
        "srli        %[n], %[vl], 1                 \n"
        "vsetvli     zero, %[n], e32, m2, ta, ma    \n"
#ifdef __riscv_zve64x
        "vwaddu.vv   v16, v12, v14                  \n"
        "vwmaccu.vx  v16, %[kff], v14               \n"
        "slli        %[n], %[vl], 1                 \n"
        "vsetvli     zero, %[n], e16, m4, ta, ma    \n"
        "vse16.v     v16, (%[d])                    \n"
#else
        "vsseg2e32.v v12, (%[d])                    \n"
#endif
        "sub         %[w], %[w], %[vl]              \n"
        "slli        %[n], %[vl], 1                 \n"
        "add         %[s], %[s], %[n]               \n"
        "slli        %[n], %[n], 1                  \n"
        "add         %[d], %[d], %[n]               \n"
        "bgtz        %[w], 1b                       \n"
        : [w] "+r"(w_elems),          // %[w]
          [s] "+r"(src_ptr),          // %[s]
          [d] "+r"(work_dst),         // %[d]
          [vl] "=&r"(vl),             // %[vl]
          [n] "=&r"(n),               // %[n]
          [src_next] "=&r"(src_next)  // %[src_next]
        : [c2] "r"(2),                // %[c2]
          [c3] "r"(3),                // %[c3]
          [kff] "r"(-1L)              // %[kff]
        : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11", "v12", "v13",
          "v14", "v15", "v16", "v17", "v18", "v19");
  }
  dst_ptr[2 * dst_width - 2] = src_ptr[0];
  dst_ptr[2 * dst_width - 1] = src_ptr[1];
}
#endif

#ifdef HAS_SCALEUVROWUP2_BILINEAR_16_RVV
void ScaleUVRowUp2_Bilinear_16_RVV(const uint16_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint16_t* dst_ptr,
                                   ptrdiff_t dst_stride,
                                   int dst_width) {
  int src_pairs = (dst_width - 1) >> 1;
  const uint16_t* t = src_ptr + src_stride;
  uint16_t* e = dst_ptr + dst_stride;
  dst_ptr[0] = (uint16_t)((3u * src_ptr[0] + t[0] + 2u) >> 2);
  e[0] = (uint16_t)((src_ptr[0] + 3u * t[0] + 2u) >> 2);
  dst_ptr[1] = (uint16_t)((3u * src_ptr[1] + t[1] + 2u) >> 2);
  e[1] = (uint16_t)((src_ptr[1] + 3u * t[1] + 2u) >> 2);
  if (src_pairs > 0) {
    size_t w_elems = (size_t)src_pairs * 2;
    size_t vl, n;
    const uint16_t* tmp_ptr;
    uint16_t* work_d = dst_ptr + 2;
    uint16_t* work_e = e + 2;
    asm volatile(
        "1:                                         \n"
        "vsetvli     %[vl], %[w], e16, m2, ta, ma   \n"
        "andi        %[vl], %[vl], -2               \n"
        "vsetvli     zero, %[vl], e16, m2, ta, ma   \n"
        "vle16.v     v0, (%[s])                     \n"
        "addi        %[tmp_ptr], %[s], 4            \n"
        "vle16.v     v2, (%[tmp_ptr])               \n"
        "vwaddu.vx   v8, v2, %[c2]                  \n"
        "vwaddu.vx   v12, v0, %[c2]                 \n"
        "vwmaccu.vx  v8, %[c3], v0                  \n"
        "vwmaccu.vx  v12, %[c3], v2                 \n"
        "vle16.v     v4, (%[t])                     \n"
        "addi        %[tmp_ptr], %[t], 4            \n"
        "vle16.v     v6, (%[tmp_ptr])               \n"
        "vwaddu.vx   v16, v6, %[c2]                 \n"
        "vwaddu.vx   v20, v4, %[c2]                 \n"
        "vwmaccu.vx  v16, %[c3], v4                 \n"
        "vwmaccu.vx  v20, %[c3], v6                 \n"
        "vmv4r.v     v24, v16                       \n"
        "vmv4r.v     v28, v20                       \n"
        "vsetvli     zero, zero, e32, m4, ta, ma    \n"
        "vmacc.vx    v16, %[c3], v8                 \n"
        "vmacc.vx    v20, %[c3], v12                \n"
        "vmacc.vx    v8, %[c3], v24                 \n"
        "vmacc.vx    v12, %[c3], v28                \n"
        "vsetvli     zero, zero, e16, m2, ta, ma    \n"
        "vnsrl.wi    v0, v16, 4                     \n"
        "vnsrl.wi    v2, v20, 4                     \n"
        "vnsrl.wi    v4, v8, 4                      \n"
        "vnsrl.wi    v6, v12, 4                     \n"
        "srli        %[n], %[vl], 1                 \n"
        "vsetvli     zero, %[n], e32, m2, ta, ma    \n"
#ifdef __riscv_zve64x
        "vwaddu.vv   v8, v0, v2                     \n"
        "vwmaccu.vx  v8, %[kff], v2                 \n"
        "vwaddu.vv   v12, v4, v6                    \n"
        "vwmaccu.vx  v12, %[kff], v6                \n"
        "slli        %[n], %[vl], 1                 \n"
        "vsetvli     zero, %[n], e16, m4, ta, ma    \n"
        "vse16.v     v8, (%[d])                     \n"
        "vse16.v     v12, (%[e])                    \n"
#else
        "vsseg2e32.v v0, (%[d])                     \n"
        "vsseg2e32.v v4, (%[e])                     \n"
#endif
        "sub         %[w], %[w], %[vl]              \n"
        "slli        %[n], %[vl], 1                 \n"
        "add         %[s], %[s], %[n]               \n"
        "add         %[t], %[t], %[n]               \n"
        "slli        %[n], %[n], 1                  \n"
        "add         %[d], %[d], %[n]               \n"
        "add         %[e], %[e], %[n]               \n"
        "bgtz        %[w], 1b                       \n"
        : [w] "+r"(w_elems),        // %[w]
          [s] "+r"(src_ptr),        // %[s]
          [t] "+r"(t),              // %[t]
          [d] "+r"(work_d),         // %[d]
          [e] "+r"(work_e),         // %[e]
          [vl] "=&r"(vl),           // %[vl]
          [n] "=&r"(n),             // %[n]
          [tmp_ptr] "=&r"(tmp_ptr)  // %[tmp_ptr]
        : [c2] "r"(2),              // %[c2]
          [c3] "r"(3),              // %[c3]
          [kff] "r"(-1L)            // %[kff]
        : RVV_VL_CLOBBER "memory", "v0", "v1", "v2", "v3", "v4", "v5", "v6",
          "v7", "v8", "v9", "v10", "v11", "v12", "v13", "v14", "v15", "v16",
          "v17", "v18", "v19", "v20", "v21", "v22", "v23", "v24", "v25", "v26",
          "v27", "v28", "v29", "v30", "v31");
  }
  dst_ptr[2 * dst_width - 2] = (uint16_t)((3u * src_ptr[0] + t[0] + 2u) >> 2);
  e[2 * dst_width - 2] = (uint16_t)((src_ptr[0] + 3u * t[0] + 2u) >> 2);
  dst_ptr[2 * dst_width - 1] = (uint16_t)((3u * src_ptr[1] + t[1] + 2u) >> 2);
  e[2 * dst_width - 1] = (uint16_t)((src_ptr[1] + 3u * t[1] + 2u) >> 2);
}
#endif

#ifdef HAS_SCALECOLS_RVV
void ScaleCols_RVV(uint8_t* dst_ptr,
                   const uint8_t* src_ptr,
                   int dst_width,
                   int x,
                   int dx) {
  size_t vl;
  int vl_dx;
  asm volatile(
      "vsetvli     %[vl], %[w], e32, m4, ta, ma   \n"
      "vmv.v.x     v0, %[x]                       \n"
      "vid.v       v4                             \n"
      "vmacc.vx    v0, %[dx], v4                  \n"

      "1:                                         \n"
      "vsra.vi     v4, v0, 16                     \n"
      "mul         %[vl_dx], %[vl], %[dx]         \n"
      "vadd.vx     v0, v0, %[vl_dx]               \n"
      "vsetvli     zero, %[vl], e8, m1, ta, ma    \n"
      "vluxei32.v  v8, (%[src_ptr]), v4           \n"
      "vse8.v      v8, (%[dst_ptr])               \n"
      "sub         %[w], %[w], %[vl]              \n"
      "add         %[dst_ptr], %[dst_ptr], %[vl]  \n"
      "vsetvli     %[vl], %[w], e32, m4, ta, ma   \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),      // %[w]
        [dst_ptr] "+r"(dst_ptr),  // %[dst_ptr]
        [vl] "=&r"(vl),           // %[vl]
        [vl_dx] "=&r"(vl_dx)      // %[vl_dx]
      : [src_ptr] "r"(src_ptr),   // %[src_ptr]
        [x] "r"(x),               // %[x]
        [dx] "r"(dx)              // %[dx]
      : RVV_VL_CLOBBER "memory", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7",
        "v8");
}
#endif

#ifdef HAS_SCALECOLS_16_RVV
void ScaleCols_16_RVV(uint16_t* dst_ptr,
                      const uint16_t* src_ptr,
                      int dst_width,
                      int x,
                      int dx) {
  size_t vl;
  int vl_dx;
  asm volatile(
      "vsetvli     %[vl], %[w], e32, m4, ta, ma   \n"
      "vmv.v.x     v0, %[x]                       \n"
      "vid.v       v4                             \n"
      "vmacc.vx    v0, %[dx], v4                  \n"

      "1:                                         \n"
      "vsra.vi     v4, v0, 16                     \n"
      "vsll.vi     v4, v4, 1                      \n"
      "mul         %[vl_dx], %[vl], %[dx]         \n"
      "vadd.vx     v0, v0, %[vl_dx]               \n"
      "vsetvli     zero, %[vl], e16, m2, ta, ma   \n"
      "vluxei32.v  v8, (%[src_ptr]), v4           \n"
      "vse16.v     v8, (%[dst_ptr])               \n"
      "sub         %[w], %[w], %[vl]              \n"
      "slli        %[vl], %[vl], 1                \n"
      "add         %[dst_ptr], %[dst_ptr], %[vl]  \n"
      "vsetvli     %[vl], %[w], e32, m4, ta, ma   \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),      // %[w]
        [dst_ptr] "+r"(dst_ptr),  // %[dst_ptr]
        [vl] "=&r"(vl),           // %[vl]
        [vl_dx] "=&r"(vl_dx)      // %[vl_dx]
      : [src_ptr] "r"(src_ptr),   // %[src_ptr]
        [x] "r"(x),               // %[x]
        [dx] "r"(dx)              // %[dx]
      : RVV_VL_CLOBBER "memory", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7",
        "v8", "v9");
}
#endif

#ifdef HAS_SCALECOLSUP2_RVV
void ScaleColsUp2_RVV(uint8_t* dst_ptr,
                      const uint8_t* src_ptr,
                      int dst_width,
                      int x,
                      int dx) {
  (void)x;
  (void)dx;
  int pairs = dst_width >> 1;
  size_t vl, n;
  asm volatile(
      "blez        %[w], 2f                       \n"
      "1:                                         \n"
      "vsetvli     %[vl], %[w], e8, m4, ta, ma    \n"
      "vle8.v      v8, (%[s])                     \n"
      "vwaddu.vv   v16, v8, v8                    \n"
      "vwmaccu.vx  v16, %[kff], v8                \n"
      "slli        %[n], %[vl], 1                 \n"
      "vsetvli     zero, %[n], e8, m8, ta, ma     \n"
      "vse8.v      v16, (%[d])                    \n"
      "sub         %[w], %[w], %[vl]              \n"
      "add         %[s], %[s], %[vl]              \n"
      "add         %[d], %[d], %[n]               \n"
      "bgtz        %[w], 1b                       \n"
      "2:                                         \n"
      "andi        %[n], %[dw], 1                 \n"
      "beqz        %[n], 3f                       \n"
      "lbu         %[vl], 0(%[s])                 \n"
      "sb          %[vl], 0(%[d])                 \n"
      "3:                                         \n"
      : [w] "+r"(pairs),      // %[w]
        [s] "+r"(src_ptr),    // %[s]
        [d] "+r"(dst_ptr),    // %[d]
        [vl] "=&r"(vl),       // %[vl]
        [n] "=&r"(n)          // %[n]
      : [dw] "r"(dst_width),  // %[dw]
        [kff] "r"(-1L)        // %[kff]
      : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11", "v16", "v17", "v18",
        "v19", "v20", "v21", "v22", "v23");
}
#endif

#ifdef HAS_SCALECOLSUP2_16_RVV
void ScaleColsUp2_16_RVV(uint16_t* dst_ptr,
                         const uint16_t* src_ptr,
                         int dst_width,
                         int x,
                         int dx) {
  (void)x;
  (void)dx;
  int pairs = dst_width >> 1;
  size_t vl, n;
  asm volatile(
      "blez        %[w], 2f                       \n"
      "1:                                         \n"
      "vsetvli     %[vl], %[w], e16, m4, ta, ma   \n"
      "vle16.v     v8, (%[s])                     \n"
      "vwaddu.vv   v16, v8, v8                    \n"
      "vwmaccu.vx  v16, %[kff], v8                \n"
      "slli        %[n], %[vl], 1                 \n"
      "vsetvli     zero, %[n], e16, m8, ta, ma    \n"
      "vse16.v     v16, (%[d])                    \n"
      "sub         %[w], %[w], %[vl]              \n"
      "add         %[s], %[s], %[n]               \n"
      "slli        %[n], %[n], 1                  \n"
      "add         %[d], %[d], %[n]               \n"
      "bgtz        %[w], 1b                       \n"
      "2:                                         \n"
      "andi        %[n], %[dw], 1                 \n"
      "beqz        %[n], 3f                       \n"
      "lhu         %[vl], 0(%[s])                 \n"
      "sh          %[vl], 0(%[d])                 \n"
      "3:                                         \n"
      : [w] "+r"(pairs),      // %[w]
        [s] "+r"(src_ptr),    // %[s]
        [d] "+r"(dst_ptr),    // %[d]
        [vl] "=&r"(vl),       // %[vl]
        [n] "=&r"(n)          // %[n]
      : [dw] "r"(dst_width),  // %[dw]
        [kff] "r"(-1L)        // %[kff]
      : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11", "v16", "v17", "v18",
        "v19", "v20", "v21", "v22", "v23");
}
#endif

#ifdef HAS_SCALEARGBCOLS_RVV
void ScaleARGBCols_RVV(uint8_t* dst_argb,
                       const uint8_t* src_argb,
                       int dst_width,
                       int x,
                       int dx) {
  size_t vl, n;
  int vl_dx;
  if (((uintptr_t)src_argb & 3) == 0) {
    asm volatile(
        "vsetvli     %[vl], %[w], e32, m4, ta, ma   \n"
        "vmv.v.x     v0, %[x]                       \n"
        "vid.v       v4                             \n"
        "vmacc.vx    v0, %[dx], v4                  \n"

        "1:                                         \n"
        "vsra.vi     v4, v0, 16                     \n"
        "vsll.vi     v4, v4, 2                      \n"
        "vluxei32.v  v8, (%[src]), v4               \n"
        "mul         %[vl_dx], %[vl], %[dx]         \n"
        "vadd.vx     v0, v0, %[vl_dx]               \n"
        "slli        %[n], %[vl], 2                 \n"
        "vsetvli     zero, %[n], e8, m4, ta, ma     \n"
        "vse8.v      v8, (%[dst])                   \n"
        "sub         %[w], %[w], %[vl]              \n"
        "add         %[dst], %[dst], %[n]           \n"
        "vsetvli     %[vl], %[w], e32, m4, ta, ma   \n"
        "bgtz        %[w], 1b                       \n"
        : [w] "+r"(dst_width),   // %[w]
          [dst] "+r"(dst_argb),  // %[dst]
          [vl] "=&r"(vl),        // %[vl]
          [n] "=&r"(n),          // %[n]
          [vl_dx] "=&r"(vl_dx)   // %[vl_dx]
        : [src] "r"(src_argb),   // %[src]
          [x] "r"(x),            // %[x]
          [dx] "r"(dx)           // %[dx]
        : RVV_VL_CLOBBER "memory", "v0", "v1", "v2", "v3", "v4", "v5", "v6",
          "v7", "v8", "v9", "v10", "v11");
  } else {
    // Byte-indexed gather path for unaligned src_argb.
    const uint8_t* s1 = src_argb + 1;
    const uint8_t* s2 = src_argb + 2;
    const uint8_t* s3 = src_argb + 3;
    asm volatile(
        "vsetvli     %[vl], %[w], e32, m4, ta, ma   \n"
        "vmv.v.x     v0, %[x]                       \n"
        "vid.v       v4                             \n"
        "vmacc.vx    v0, %[dx], v4                  \n"

        "1:                                         \n"
        "vsra.vi     v4, v0, 16                     \n"
        "vsll.vi     v4, v4, 2                      \n"
        "mul         %[vl_dx], %[vl], %[dx]         \n"
        "vadd.vx     v0, v0, %[vl_dx]               \n"
        "vsetvli     zero, %[vl], e8, m1, ta, ma    \n"
        "vluxei32.v  v8, (%[s0]), v4                \n"
        "vluxei32.v  v9, (%[s1]), v4                \n"
        "vluxei32.v  v10, (%[s2]), v4               \n"
        "vluxei32.v  v11, (%[s3]), v4               \n"
        "vwaddu.vv   v12, v8, v9                    \n"
        "vwmaccu.vx  v12, %[kff], v9                \n"
        "vwaddu.vv   v14, v10, v11                  \n"
        "vwmaccu.vx  v14, %[kff], v11               \n"
        "vsetvli     zero, %[vl], e16, m2, ta, ma   \n"
        "vwaddu.vv   v16, v12, v14                  \n"
        "vwmaccu.vx  v16, %[kff], v14               \n"
        "slli        %[n], %[vl], 2                 \n"
        "vsetvli     zero, %[n], e8, m4, ta, ma     \n"
        "vse8.v      v16, (%[dst])                  \n"
        "sub         %[w], %[w], %[vl]              \n"
        "add         %[dst], %[dst], %[n]           \n"
        "vsetvli     %[vl], %[w], e32, m4, ta, ma   \n"
        "bgtz        %[w], 1b                       \n"
        : [w] "+r"(dst_width),   // %[w]
          [dst] "+r"(dst_argb),  // %[dst]
          [vl] "=&r"(vl),        // %[vl]
          [n] "=&r"(n),          // %[n]
          [vl_dx] "=&r"(vl_dx)   // %[vl_dx]
        : [s0] "r"(src_argb),    // %[s0]
          [s1] "r"(s1),          // %[s1]
          [s2] "r"(s2),          // %[s2]
          [s3] "r"(s3),          // %[s3]
          [x] "r"(x),            // %[x]
          [dx] "r"(dx),          // %[dx]
          [kff] "r"(-1L)         // %[kff]
        : RVV_VL_CLOBBER "memory", "v0", "v1", "v2", "v3", "v4", "v5", "v6",
          "v7", "v8", "v9", "v10", "v11", "v12", "v13", "v14", "v15", "v16",
          "v17", "v18", "v19");
  }
}
#endif

#ifdef HAS_SCALEARGBCOLSUP2_RVV
void ScaleARGBColsUp2_RVV(uint8_t* dst_argb,
                          const uint8_t* src_argb,
                          int dst_width,
                          int x,
                          int dx) {
  (void)x;
  (void)dx;
  int pairs = dst_width >> 1;
  size_t vl, n;
  asm volatile(
      "blez        %[w], 2f                       \n"
      "1:                                         \n"
#ifdef __riscv_zve64x
      "vsetvli     %[vl], %[w], e32, m4, ta, ma   \n"
      "slli        %[n], %[vl], 2                 \n"
      "vsetvli     zero, %[n], e8, m4, ta, ma     \n"
      "vle8.v      v8, (%[s])                     \n"
      "add         %[s], %[s], %[n]               \n"
      "vsetvli     zero, %[vl], e32, m4, ta, ma   \n"
      "vwaddu.vv   v16, v8, v8                    \n"
      "vwmaccu.vx  v16, %[kff], v8                \n"
      "slli        %[n], %[vl], 3                 \n"
      "vsetvli     zero, %[n], e8, m8, ta, ma     \n"
      "vse8.v      v16, (%[d])                    \n"
      "add         %[d], %[d], %[n]               \n"
      "sub         %[w], %[w], %[vl]              \n"
#else
      "vsetivli    zero, 4, e8, m1, ta, ma        \n"
      "vle8.v      v8, (%[s])                     \n"
      "vse8.v      v8, (%[d])                     \n"
      "addi        %[n], %[d], 4                  \n"
      "vse8.v      v8, (%[n])                     \n"
      "addi        %[s], %[s], 4                  \n"
      "addi        %[d], %[d], 8                  \n"
      "addi        %[w], %[w], -1                 \n"
#endif
      "bgtz        %[w], 1b                       \n"
      "2:                                         \n"
      "andi        %[n], %[dw], 1                 \n"
      "beqz        %[n], 3f                       \n"
      "vsetivli    zero, 4, e8, m1, ta, ma        \n"
      "vle8.v      v8, (%[s])                     \n"
      "vse8.v      v8, (%[d])                     \n"
      "3:                                         \n"
      : [w] "+r"(pairs),      // %[w]
        [s] "+r"(src_argb),   // %[s]
        [d] "+r"(dst_argb),   // %[d]
        [vl] "=&r"(vl),       // %[vl]
        [n] "=&r"(n)          // %[n]
      : [dw] "r"(dst_width),  // %[dw]
        [kff] "r"(-1L)        // %[kff]
      : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11", "v16", "v17", "v18",
        "v19", "v20", "v21", "v22", "v23");
}
#endif

#ifdef HAS_SCALEADDCOLS3_RVV
void ScaleAddCols3_RVV(int dst_width,
                       int scaleval,
                       const uint16_t* src_ptr,
                       uint8_t* dst_ptr) {
  ptrdiff_t w = dst_width;
  size_t vl, vl4, step;
  asm volatile(
      "vsetvli     %[vl], zero, e16, m2, ta, ma   \n"
      "slli        %[vl4], %[vl], 2               \n"
      "blt         %[w], %[vl4], 2f               \n"
      "slli        %[step], %[vl], 1              \n"
      "add         %[step], %[step], %[vl]        \n"
      "slli        %[step], %[step], 1            \n"
      "1:                                         \n"
      "vsetvli     zero, %[vl], e16, m2, ta, ma   \n"
      "vlseg3e16.v v0, (%[s])                     \n"
      "add         %[s], %[s], %[step]            \n"
      "vlseg3e16.v v6, (%[s])                     \n"
      "add         %[s], %[s], %[step]            \n"
      "vlseg3e16.v v12, (%[s])                    \n"
      "add         %[s], %[s], %[step]            \n"
      "vlseg3e16.v v18, (%[s])                    \n"
      "add         %[s], %[s], %[step]            \n"
      "vadd.vv     v0, v0, v2                     \n"
      "vadd.vv     v6, v6, v8                     \n"
      "vadd.vv     v12, v12, v14                  \n"
      "vadd.vv     v18, v18, v20                  \n"
      "vadd.vv     v0, v0, v4                     \n"
      "vadd.vv     v6, v6, v10                    \n"
      "vadd.vv     v12, v12, v16                  \n"
      "vadd.vv     v18, v18, v22                  \n"
      "vmulhu.vx   v0, v0, %[scale]               \n"
      "vmulhu.vx   v6, v6, %[scale]               \n"
      "vmulhu.vx   v12, v12, %[scale]             \n"
      "vmulhu.vx   v18, v18, %[scale]             \n"
      "vsetvli     zero, %[vl], e8, m1, ta, ma    \n"
      "vnsrl.wi    v24, v0, 0                     \n"
      "vnsrl.wi    v25, v6, 0                     \n"
      "vnsrl.wi    v26, v12, 0                    \n"
      "vnsrl.wi    v27, v18, 0                    \n"
      "vse8.v      v24, (%[d])                    \n"
      "add         %[d], %[d], %[vl]              \n"
      "vse8.v      v25, (%[d])                    \n"
      "add         %[d], %[d], %[vl]              \n"
      "vse8.v      v26, (%[d])                    \n"
      "add         %[d], %[d], %[vl]              \n"
      "vse8.v      v27, (%[d])                    \n"
      "add         %[d], %[d], %[vl]              \n"
      "sub         %[w], %[w], %[vl4]             \n"
      "bge         %[w], %[vl4], 1b               \n"
      "2:                                         \n"
      "blez        %[w], 3f                       \n"
      "4:                                         \n"
      "vsetvli     %[vl], %[w], e16, m2, ta, ma   \n"
      "vlseg3e16.v v8, (%[s])                     \n"
      "sub         %[w], %[w], %[vl]              \n"
      "slli        %[step], %[vl], 1              \n"
      "add         %[s], %[s], %[step]            \n"
      "slli        %[step], %[step], 1            \n"
      "add         %[s], %[s], %[step]            \n"
      "vadd.vv     v8, v8, v10                    \n"
      "vadd.vv     v8, v8, v12                    \n"
      "vmulhu.vx   v8, v8, %[scale]               \n"
      "vsetvli     zero, %[vl], e8, m1, ta, ma    \n"
      "vnsrl.wi    v24, v8, 0                     \n"
      "vse8.v      v24, (%[d])                    \n"
      "add         %[d], %[d], %[vl]              \n"
      "bgtz        %[w], 4b                       \n"
      "3:                                         \n"
      : [w] "+r"(w),           // %[w]
        [s] "+r"(src_ptr),     // %[s]
        [d] "+r"(dst_ptr),     // %[d]
        [vl] "=&r"(vl),        // %[vl]
        [vl4] "=&r"(vl4),      // %[vl4]
        [step] "=&r"(step)     // %[step]
      : [scale] "r"(scaleval)  // %[scale]
      : RVV_VL_CLOBBER "vtype", "memory", "v0", "v1", "v2", "v3", "v4", "v5",
        "v6", "v7", "v8", "v9", "v10", "v11", "v12", "v13", "v14", "v15", "v16",
        "v17", "v18", "v19", "v20", "v21", "v22", "v23", "v24", "v25", "v26",
        "v27");
}
#endif

#ifdef HAS_SCALEADDCOLS4_RVV
void ScaleAddCols4_RVV(int dst_width,
                       int scaleval,
                       const uint16_t* src_ptr,
                       uint8_t* dst_ptr) {
  ptrdiff_t w = dst_width;
#if defined(LIBYUV_USE_VLSEG)
  size_t vl, vl3, step;
  asm volatile(
      "vsetvli     %[vl], zero, e16, m2, ta, ma   \n"
      "slli        %[vl3], %[vl], 1               \n"
      "add         %[vl3], %[vl3], %[vl]          \n"
      "blt         %[w], %[vl3], 2f               \n"
      "slli        %[step], %[vl], 3              \n"
      "1:                                         \n"
      "vsetvli     zero, %[vl], e16, m2, ta, ma   \n"
      "vlseg4e16.v v0, (%[s])                     \n"
      "add         %[s], %[s], %[step]            \n"
      "vlseg4e16.v v8, (%[s])                     \n"
      "add         %[s], %[s], %[step]            \n"
      "vlseg4e16.v v16, (%[s])                    \n"
      "add         %[s], %[s], %[step]            \n"
      "vadd.vv     v0, v0, v2                     \n"
      "vadd.vv     v4, v4, v6                     \n"
      "vadd.vv     v8, v8, v10                    \n"
      "vadd.vv     v12, v12, v14                  \n"
      "vadd.vv     v16, v16, v18                  \n"
      "vadd.vv     v20, v20, v22                  \n"
      "vadd.vv     v0, v0, v4                     \n"
      "vadd.vv     v8, v8, v12                    \n"
      "vadd.vv     v16, v16, v20                  \n"
      "vmulhu.vx   v0, v0, %[scale]               \n"
      "vmulhu.vx   v8, v8, %[scale]               \n"
      "vmulhu.vx   v16, v16, %[scale]             \n"
      "vsetvli     zero, %[vl], e8, m1, ta, ma    \n"
      "vnsrl.wi    v24, v0, 0                     \n"
      "vnsrl.wi    v25, v8, 0                     \n"
      "vnsrl.wi    v26, v16, 0                    \n"
      "vse8.v      v24, (%[d])                    \n"
      "add         %[d], %[d], %[vl]              \n"
      "vse8.v      v25, (%[d])                    \n"
      "add         %[d], %[d], %[vl]              \n"
      "vse8.v      v26, (%[d])                    \n"
      "add         %[d], %[d], %[vl]              \n"
      "sub         %[w], %[w], %[vl3]             \n"
      "bge         %[w], %[vl3], 1b               \n"
      "2:                                         \n"
      "blez        %[w], 3f                       \n"
      "4:                                         \n"
      "vsetvli     %[vl], %[w], e16, m2, ta, ma   \n"
      "vlseg4e16.v v8, (%[s])                     \n"
      "sub         %[w], %[w], %[vl]              \n"
      "slli        %[step], %[vl], 3              \n"
      "add         %[s], %[s], %[step]            \n"
      "vadd.vv     v8, v8, v10                    \n"
      "vadd.vv     v12, v12, v14                  \n"
      "vadd.vv     v8, v8, v12                    \n"
      "vmulhu.vx   v8, v8, %[scale]               \n"
      "vsetvli     zero, %[vl], e8, m1, ta, ma    \n"
      "vnsrl.wi    v24, v8, 0                     \n"
      "vse8.v      v24, (%[d])                    \n"
      "add         %[d], %[d], %[vl]              \n"
      "bgtz        %[w], 4b                       \n"
      "3:                                         \n"
      : [w] "+r"(w),           // %[w]
        [s] "+r"(src_ptr),     // %[s]
        [d] "+r"(dst_ptr),     // %[d]
        [vl] "=&r"(vl),        // %[vl]
        [vl3] "=&r"(vl3),      // %[vl3]
        [step] "=&r"(step)     // %[step]
      : [scale] "r"(scaleval)  // %[scale]
      : RVV_VL_CLOBBER "vtype", "memory", "v0", "v1", "v2", "v3", "v4", "v5",
        "v6", "v7", "v8", "v9", "v10", "v11", "v12", "v13", "v14", "v15", "v16",
        "v17", "v18", "v19", "v20", "v21", "v22", "v23", "v24", "v25", "v26");
#else
  size_t vl, vl2, n, n2, step;
  asm volatile(
      "vsetvli     %[vl], zero, e16, m2, ta, ma   \n"
      "slli        %[vl2], %[vl], 1               \n"
      "blt         %[w], %[vl2], 2f               \n"
      "slli        %[n], %[vl], 2                 \n"
      "slli        %[n2], %[vl], 1                \n"
      "slli        %[step], %[vl], 3              \n"
      "1:                                         \n"
      "vsetvli     zero, %[n], e16, m8, ta, ma    \n"
      "vle16.v     v0, (%[s])                     \n"
      "add         %[s], %[s], %[step]            \n"
      "vle16.v     v8, (%[s])                     \n"
      "add         %[s], %[s], %[step]            \n"
      "vsetvli     zero, %[n2], e16, m4, ta, ma   \n"
      "vnsrl.wi    v16, v0, 0                     \n"
      "vnsrl.wi    v20, v0, 16                    \n"
      "vnsrl.wi    v24, v8, 0                     \n"
      "vnsrl.wi    v28, v8, 16                    \n"
      "vadd.vv     v16, v16, v20                  \n"
      "vadd.vv     v24, v24, v28                  \n"
      "vsetvli     zero, %[vl], e16, m2, ta, ma   \n"
      "vnsrl.wi    v0, v16, 0                     \n"
      "vnsrl.wi    v2, v16, 16                    \n"
      "vnsrl.wi    v4, v24, 0                     \n"
      "vnsrl.wi    v6, v24, 16                    \n"
      "vadd.vv     v0, v0, v2                     \n"
      "vadd.vv     v4, v4, v6                     \n"
      "vmulhu.vx   v0, v0, %[scale]               \n"
      "vmulhu.vx   v4, v4, %[scale]               \n"
      "vsetvli     zero, %[vl], e8, m1, ta, ma    \n"
      "vnsrl.wi    v8, v0, 0                      \n"
      "vnsrl.wi    v9, v4, 0                      \n"
      "vse8.v      v8, (%[d])                     \n"
      "add         %[d], %[d], %[vl]              \n"
      "vse8.v      v9, (%[d])                     \n"
      "add         %[d], %[d], %[vl]              \n"
      "sub         %[w], %[w], %[vl2]             \n"
      "bge         %[w], %[vl2], 1b               \n"
      "2:                                         \n"
      "blez        %[w], 3f                       \n"
      "4:                                         \n"
      "vsetvli     %[vl], %[w], e16, m2, ta, ma   \n"
      "slli        %[n], %[vl], 2                 \n"
      "vsetvli     zero, %[n], e16, m8, ta, ma    \n"
      "vle16.v     v8, (%[s])                     \n"
      "slli        %[n], %[n], 1                  \n"
      "add         %[s], %[s], %[n]               \n"
      "slli        %[n], %[vl], 1                 \n"
      "vsetvli     zero, %[n], e16, m4, ta, ma    \n"
      "vnsrl.wi    v16, v8, 0                     \n"
      "vnsrl.wi    v20, v8, 16                    \n"
      "vadd.vv     v16, v16, v20                  \n"
      "vsetvli     zero, %[vl], e16, m2, ta, ma   \n"
      "vnsrl.wi    v8, v16, 0                     \n"
      "vnsrl.wi    v10, v16, 16                   \n"
      "vadd.vv     v8, v8, v10                    \n"
      "vmulhu.vx   v8, v8, %[scale]               \n"
      "vsetvli     zero, %[vl], e8, m1, ta, ma    \n"
      "vnsrl.wi    v16, v8, 0                     \n"
      "vse8.v      v16, (%[d])                    \n"
      "sub         %[w], %[w], %[vl]              \n"
      "add         %[d], %[d], %[vl]              \n"
      "bgtz        %[w], 4b                       \n"
      "3:                                         \n"
      : [w] "+r"(w),           // %[w]
        [s] "+r"(src_ptr),     // %[s]
        [d] "+r"(dst_ptr),     // %[d]
        [vl] "=&r"(vl),        // %[vl]
        [vl2] "=&r"(vl2),      // %[vl2]
        [n] "=&r"(n),          // %[n]
        [n2] "=&r"(n2),        // %[n2]
        [step] "=&r"(step)     // %[step]
      : [scale] "r"(scaleval)  // %[scale]
      : RVV_VL_CLOBBER "vtype", "memory", "v0", "v1", "v2", "v3", "v4", "v5",
        "v6", "v7", "v8", "v9", "v10", "v11", "v12", "v13", "v14", "v15", "v16",
        "v17", "v18", "v19", "v20", "v21", "v22", "v23", "v24", "v25", "v26",
        "v27", "v28", "v29", "v30", "v31");
#endif
}
#endif

#ifdef HAS_SCALEADDCOLS1_RVV
void ScaleAddCols1_RVV(int dst_width,
                       int boxheight,
                       int x,
                       int dx,
                       const uint16_t* src_ptr,
                       uint8_t* dst_ptr) {
  size_t vl;
  ptrdiff_t stride_byte, step;
  const uint16_t* p;
  int boxwidth, k;
  uint32_t scaleval;
  asm volatile(
      "srai        %[bw], %[dx], 16               \n"
      "slli        %[stride], %[bw], 1            \n"
      "mul         %[scale], %[bw], %[bh]         \n"
      "li          %[step], 65536                 \n"
      "divu        %[scale], %[step], %[scale]    \n"
      "srli        %[step], %[x], 16              \n"
      "slli        %[step], %[step], 1            \n"
      "add         %[s], %[s], %[step]            \n"
      "1:                                         \n"
      "vsetvli     %[vl], %[w], e16, m4, ta, ma   \n"
      "vlse16.v    v8, (%[s]), %[stride]          \n"
      "addi        %[k], %[bw], -1                \n"
      "blez        %[k], 3f                       \n"
      "addi        %[p], %[s], 2                  \n"
      "2:                                         \n"
      "vlse16.v    v12, (%[p]), %[stride]         \n"
      "vadd.vv     v8, v8, v12                    \n"
      "addi        %[p], %[p], 2                  \n"
      "addi        %[k], %[k], -1                 \n"
      "bgtz        %[k], 2b                       \n"
      "3:                                         \n"
      "vmulhu.vx   v8, v8, %[scale]               \n"
      "vsetvli     zero, %[vl], e8, m2, ta, ma    \n"
      "vnsrl.wi    v16, v8, 0                     \n"
      "vse8.v      v16, (%[d])                    \n"
      "sub         %[w], %[w], %[vl]              \n"
      "mul         %[step], %[vl], %[stride]      \n"
      "add         %[s], %[s], %[step]            \n"
      "add         %[d], %[d], %[vl]              \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),          // %[w]
        [s] "+r"(src_ptr),            // %[s]
        [d] "+r"(dst_ptr),            // %[d]
        [vl] "=&r"(vl),               // %[vl]
        [stride] "=&r"(stride_byte),  // %[stride]
        [step] "=&r"(step),           // %[step]
        [p] "=&r"(p),                 // %[p]
        [bw] "=&r"(boxwidth),         // %[bw]
        [k] "=&r"(k),                 // %[k]
        [scale] "=&r"(scaleval)       // %[scale]
      : [bh] "r"(boxheight),          // %[bh]
        [x] "r"(x),                   // %[x]
        [dx] "r"(dx)                  // %[dx]
      : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11", "v12", "v13", "v14",
        "v15", "v16", "v17");
}
#endif

#ifdef HAS_SCALEADDCOLS2_RVV
void ScaleAddCols2_RVV(int dst_width,
                       int boxheight,
                       int x,
                       int dx,
                       const uint16_t* src_ptr,
                       uint8_t* dst_ptr) {
  size_t vl;
  uint32_t vl_dx, s0, s1;
  const uint16_t* p;
  int w0, k;
  asm volatile(
      "srai        %[w0], %[dx], 16               \n"
      "mul         %[p], %[w0], %[bh]             \n"
      "li          %[vl_dx], 65536                \n"
      "divu        %[s0], %[vl_dx], %[p]          \n"
      "add         %[p], %[p], %[bh]              \n"
      "divu        %[s1], %[vl_dx], %[p]          \n"
      "vsetvli     %[vl], zero, e32, m4, ta, ma   \n"
      "vmv.v.x     v4, %[x]                       \n"
      "vid.v       v12                            \n"
      "vmacc.vx    v4, %[dx], v12                 \n"
      "vsetvli     %[vl], %[w], e32, m4, ta, ma   \n"

      "1:                                         \n"
      "vsrl.vi     v12, v4, 16                    \n"
      "vadd.vx     v16, v4, %[dx]                 \n"
      "vsrl.vi     v16, v16, 16                   \n"
      "vsub.vv     v16, v16, v12                  \n"
      "vmax.vx     v16, v16, %[c1]                \n"
      "vmsgtu.vx   v0, v16, %[w0]                 \n"
      "mul         %[vl_dx], %[vl], %[dx]         \n"
      "vadd.vx     v4, v4, %[vl_dx]               \n"
      "vsll.vi     v12, v12, 1                    \n"
      "vsetvli     zero, %[vl], e16, m2, ta, ma   \n"
      "vluxei32.v  v8, (%[src]), v12              \n"
      "addi        %[p], %[src], 2                \n"
      "addi        %[k], %[w0], -1                \n"
      "blez        %[k], 3f                       \n"
      "2:                                         \n"
      "vluxei32.v  v20, (%[p]), v12               \n"
      "vadd.vv     v8, v8, v20                    \n"
      "addi        %[p], %[p], 2                  \n"
      "addi        %[k], %[k], -1                 \n"
      "bgtz        %[k], 2b                       \n"
      "3:                                         \n"
      "vsetvli     zero, %[vl], e16, m2, ta, mu   \n"
      "vluxei32.v  v20, (%[p]), v12, v0.t         \n"
      "vadd.vv     v8, v8, v20, v0.t              \n"
      "vsetvli     zero, %[vl], e16, m2, ta, ma   \n"
      "vmv.v.x     v20, %[s0]                     \n"
      "vmerge.vxm  v20, v20, %[s1], v0            \n"
      "vmulhu.vv   v8, v8, v20                    \n"
      "vsetvli     zero, %[vl], e8, m1, ta, ma    \n"
      "vnsrl.wi    v20, v8, 0                     \n"
      "vse8.v      v20, (%[dst])                  \n"
      "sub         %[w], %[w], %[vl]              \n"
      "add         %[dst], %[dst], %[vl]          \n"
      "vsetvli     %[vl], %[w], e32, m4, ta, ma   \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),   // %[w]
        [dst] "+r"(dst_ptr),   // %[dst]
        [vl] "=&r"(vl),        // %[vl]
        [vl_dx] "=&r"(vl_dx),  // %[vl_dx]
        [s0] "=&r"(s0),        // %[s0]
        [s1] "=&r"(s1),        // %[s1]
        [p] "=&r"(p),          // %[p]
        [w0] "=&r"(w0),        // %[w0]
        [k] "=&r"(k)           // %[k]
      : [src] "r"(src_ptr),    // %[src]
        [bh] "r"(boxheight),   // %[bh]
        [x] "r"(x),            // %[x]
        [dx] "r"(dx),          // %[dx]
        [c1] "r"(1)            // %[c1]
      : RVV_VL_CLOBBER "memory", "v0", "v4", "v5", "v6", "v7", "v8", "v9",
        "v12", "v13", "v14", "v15", "v16", "v17", "v18", "v19", "v20", "v21");
}
#endif

#ifdef HAS_SCALEADDCOLS1_16_RVV
void ScaleAddCols1_16_RVV(int dst_width,
                          int boxheight,
                          int x,
                          int dx,
                          const uint32_t* src_ptr,
                          uint16_t* dst_ptr) {
  int boxwidth = (dx >> 16) < 1 ? 1 : (dx >> 16);
  uint32_t scaleval = 65536u / (uint32_t)(boxwidth * boxheight);
  const uint32_t* s = src_ptr + (x >> 16);
  ptrdiff_t stride_byte = (ptrdiff_t)boxwidth * 4;
  size_t vl;
  ptrdiff_t step;
  const uint32_t* p;
  int k;
  asm volatile(
      "1:                                         \n"
      "vsetvli     %[vl], %[w], e32, m4, ta, ma   \n"
      "vlse32.v    v8, (%[s]), %[stride]          \n"
      "addi        %[k], %[bw], -1                \n"
      "blez        %[k], 3f                       \n"
      "addi        %[p], %[s], 4                  \n"
      "2:                                         \n"
      "vlse32.v    v12, (%[p]), %[stride]         \n"
      "vadd.vv     v8, v8, v12                    \n"
      "addi        %[p], %[p], 4                  \n"
      "addi        %[k], %[k], -1                 \n"
      "bgtz        %[k], 2b                       \n"
      "3:                                         \n"
      "vmul.vx     v8, v8, %[scale]               \n"
      "vsetvli     zero, %[vl], e16, m2, ta, ma   \n"
      "vnsrl.wi    v16, v8, 16                    \n"
      "vse16.v     v16, (%[d])                    \n"
      "sub         %[w], %[w], %[vl]              \n"
      "mul         %[step], %[vl], %[stride]      \n"
      "add         %[s], %[s], %[step]            \n"
      "slli        %[vl], %[vl], 1                \n"
      "add         %[d], %[d], %[vl]              \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),        // %[w]
        [s] "+r"(s),                // %[s]
        [d] "+r"(dst_ptr),          // %[d]
        [vl] "=&r"(vl),             // %[vl]
        [step] "=&r"(step),         // %[step]
        [p] "=&r"(p),               // %[p]
        [k] "=&r"(k)                // %[k]
      : [bw] "r"(boxwidth),         // %[bw]
        [stride] "r"(stride_byte),  // %[stride]
        [scale] "r"(scaleval)       // %[scale]
      : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11", "v12", "v13", "v14",
        "v15", "v16", "v17");
}
#endif

#ifdef HAS_SCALEADDCOLS2_16_RVV
void ScaleAddCols2_16_RVV(int dst_width,
                          int boxheight,
                          int x,
                          int dx,
                          const uint32_t* src_ptr,
                          uint16_t* dst_ptr) {
  int minboxwidth = dx >> 16;
  int w0 = minboxwidth < 1 ? 1 : minboxwidth;
  int w1 = (minboxwidth + 1) < 1 ? 1 : (minboxwidth + 1);
  uint32_t s0 = 65536u / (uint32_t)(w0 * boxheight);
  uint32_t s1 = 65536u / (uint32_t)(w1 * boxheight);
  size_t vl;
  int vl_dx, k;
  asm volatile(
      "vsetvli     %[vl], %[w], e32, m4, ta, ma   \n"
      "vmv.v.x     v4, %[x]                       \n"
      "vid.v       v8                             \n"
      "vmacc.vx    v4, %[dx], v8                  \n"

      "1:                                         \n"
      "vsra.vi     v12, v4, 16                    \n"
      "vadd.vx     v16, v4, %[dx]                 \n"
      "vsra.vi     v16, v16, 16                   \n"
      "vsub.vv     v16, v16, v12                  \n"
      "vmax.vx     v16, v16, %[c1]                \n"
      "mul         %[vl_dx], %[vl], %[dx]         \n"
      "vadd.vx     v4, v4, %[vl_dx]               \n"
      "vsll.vi     v12, v12, 2                    \n"
      "vluxei32.v  v8, (%[src]), v12              \n"
      "addi        %[k], %[w0], -1                \n"
      "blez        %[k], 3f                       \n"
      "2:                                         \n"
      "vadd.vi     v12, v12, 4                    \n"
      "vluxei32.v  v20, (%[src]), v12             \n"
      "vadd.vv     v8, v8, v20                    \n"
      "addi        %[k], %[k], -1                 \n"
      "bgtz        %[k], 2b                       \n"
      "3:                                         \n"
      "vmsgtu.vx   v0, v16, %[w0]                 \n"
      "vadd.vi     v12, v12, 4                    \n"
      "vsetvli     zero, %[vl], e32, m4, ta, mu   \n"
      "vluxei32.v  v20, (%[src]), v12, v0.t       \n"
      "vadd.vv     v8, v8, v20, v0.t              \n"
      "vsetvli     zero, %[vl], e32, m4, ta, ma   \n"
      "vmv.v.x     v20, %[s0]                     \n"
      "vmerge.vxm  v20, v20, %[s1], v0            \n"
      "vmul.vv     v8, v8, v20                    \n"
      "vsetvli     zero, %[vl], e16, m2, ta, ma   \n"
      "vnsrl.wi    v20, v8, 16                    \n"
      "vse16.v     v20, (%[dst])                  \n"
      "sub         %[w], %[w], %[vl]              \n"
      "slli        %[vl], %[vl], 1                \n"
      "add         %[dst], %[dst], %[vl]          \n"
      "vsetvli     %[vl], %[w], e32, m4, ta, ma   \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),   // %[w]
        [dst] "+r"(dst_ptr),   // %[dst]
        [vl] "=&r"(vl),        // %[vl]
        [vl_dx] "=&r"(vl_dx),  // %[vl_dx]
        [k] "=&r"(k)           // %[k]
      : [src] "r"(src_ptr),    // %[src]
        [x] "r"(x),            // %[x]
        [dx] "r"(dx),          // %[dx]
        [w0] "r"(w0),          // %[w0]
        [s0] "r"(s0),          // %[s0]
        [s1] "r"(s1),          // %[s1]
        [c1] "r"(1)            // %[c1]
      : RVV_VL_CLOBBER "memory", "v0", "v4", "v5", "v6", "v7", "v8", "v9",
        "v10", "v11", "v12", "v13", "v14", "v15", "v16", "v17", "v18", "v19",
        "v20", "v21", "v22", "v23");
}
#endif

#ifdef HAS_SCALEADDCOLS_LARGE_RVV
void ScaleAddCols_Large_RVV(int dst_width,
                            int boxheight,
                            int x,
                            int dx,
                            int channels,
                            const uint32_t* src_ptr,
                            uint8_t* dst_ptr) {
  assert(channels == 1 || channels == 2);
  uint64_t ux = (uint32_t)x;
  uint64_t udx = (uint32_t)dx;
#if defined(__riscv_zve64x) && __riscv_xlen == 64
  uint64_t bh = (uint64_t)(uint32_t)boxheight;
  uint64_t ix, bw, area, half, s0, s1;
  const uint32_t* p;
  size_t vl, n;
  asm volatile(
      "li          %[n], 1                          \n"
      "bne         %[ch], %[n], 20f                 \n"

      // channels == 1
      "10:                                          \n"
      "srli        %[ix], %[ux], 16                 \n"
      "add         %[ux], %[ux], %[udx]             \n"
      "srli        %[bw], %[ux], 16                 \n"
      "sub         %[bw], %[bw], %[ix]              \n"
      "slti        %[n], %[bw], 1                   \n"
      "addi        %[vl], %[n], -1                  \n"
      "and         %[bw], %[bw], %[vl]              \n"
      "or          %[bw], %[bw], %[n]               \n"
      "mul         %[area], %[bw], %[bh]            \n"
      "srli        %[half], %[area], 1              \n"
      "slli        %[p], %[ix], 2                   \n"
      "add         %[p], %[src], %[p]               \n"
      "vsetvli     %[vl], zero, e64, m4, ta, ma     \n"
      "vmv.v.i     v8, 0                            \n"
      "12:                                          \n"
      "vsetvli     %[vl], %[bw], e32, m2, tu, ma    \n"
      "vle32.v     v16, (%[p])                      \n"
      "vwaddu.wv   v8, v8, v16                      \n"
      "sub         %[bw], %[bw], %[vl]              \n"
      "slli        %[n], %[vl], 2                   \n"
      "add         %[p], %[p], %[n]                 \n"
      "bgtz        %[bw], 12b                       \n"
      "vsetvli     %[vl], zero, e64, m4, ta, ma     \n"
      "vmv.s.x     v16, zero                        \n"
      "vredsum.vs  v16, v8, v16                     \n"
      "vmv.x.s     %[s0], v16                       \n"
      "add         %[s0], %[s0], %[half]            \n"
      "divu        %[s0], %[s0], %[area]            \n"
      "sb          %[s0], 0(%[dst])                 \n"
      "addi        %[dst], %[dst], 1                \n"
      "addi        %[w], %[w], -1                   \n"
      "bgtz        %[w], 10b                        \n"
      "j           99f                              \n"

      // channels == 2 (interleaved UV)
      "20:                                          \n"
      "srli        %[ix], %[ux], 16                 \n"
      "add         %[ux], %[ux], %[udx]             \n"
      "srli        %[bw], %[ux], 16                 \n"
      "sub         %[bw], %[bw], %[ix]              \n"
      "slti        %[n], %[bw], 1                   \n"
      "addi        %[vl], %[n], -1                  \n"
      "and         %[bw], %[bw], %[vl]              \n"
      "or          %[bw], %[bw], %[n]               \n"
      "mul         %[area], %[bw], %[bh]            \n"
      "srli        %[half], %[area], 1              \n"
      "slli        %[p], %[ix], 3                   \n"
      "add         %[p], %[src], %[p]               \n"
      "vsetvli     %[vl], zero, e64, m4, ta, ma     \n"
      "vmv.v.i     v8, 0                            \n"
      "vmv.v.i     v12, 0                           \n"
      "22:                                          \n"
      "vsetvli     %[vl], %[bw], e32, m2, tu, ma    \n"
      "slli        %[n], %[vl], 1                   \n"
      "vsetvli     zero, %[n], e32, m4, ta, ma      \n"
      "vle32.v     v16, (%[p])                      \n"
      "vsetvli     zero, %[vl], e32, m2, tu, ma     \n"
      "vnsrl.wi    v20, v16, 0                      \n"
      "vnsrl.wx    v22, v16, %[c32]                 \n"
      "vwaddu.wv   v8, v8, v20                      \n"
      "vwaddu.wv   v12, v12, v22                    \n"
      "sub         %[bw], %[bw], %[vl]              \n"
      "slli        %[n], %[vl], 3                   \n"
      "add         %[p], %[p], %[n]                 \n"
      "bgtz        %[bw], 22b                       \n"
      "vsetvli     %[vl], zero, e64, m4, ta, ma     \n"
      "vmv.s.x     v16, zero                        \n"
      "vredsum.vs  v16, v8, v16                     \n"
      "vmv.x.s     %[s0], v16                       \n"
      "vmv.s.x     v16, zero                        \n"
      "vredsum.vs  v16, v12, v16                    \n"
      "vmv.x.s     %[s1], v16                       \n"
      "add         %[s0], %[s0], %[half]            \n"
      "divu        %[s0], %[s0], %[area]            \n"
      "add         %[s1], %[s1], %[half]            \n"
      "divu        %[s1], %[s1], %[area]            \n"
      "sb          %[s0], 0(%[dst])                 \n"
      "sb          %[s1], 1(%[dst])                 \n"
      "addi        %[dst], %[dst], 2                \n"
      "addi        %[w], %[w], -1                   \n"
      "bgtz        %[w], 20b                        \n"
      "99:                                          \n"
      : [w] "+r"(dst_width), [ux] "+r"(ux), [dst] "+r"(dst_ptr), [ix] "=&r"(ix),
        [bw] "=&r"(bw), [area] "=&r"(area), [half] "=&r"(half), [s0] "=&r"(s0),
        [s1] "=&r"(s1), [p] "=&r"(p), [vl] "=&r"(vl), [n] "=&r"(n)
      : [src] "r"(src_ptr), [udx] "r"(udx), [bh] "r"(bh), [ch] "r"(channels),
        [c32] "r"(32)
      : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11", "v12", "v13", "v14",
        "v15", "v16", "v17", "v18", "v19", "v20", "v21", "v22", "v23");
#else
  if (channels == 1) {
    for (int i = 0; i < dst_width; ++i) {
      int ix = (int)(ux >> 16);
      ux += udx;
      int boxwidth = (int)(ux >> 16) - ix;
      boxwidth = boxwidth < 1 ? 1 : boxwidth;
      uint64_t area = (uint64_t)boxwidth * (uint32_t)boxheight;
      uint64_t sum0 = 0;
      for (int j = 0; j < boxwidth; ++j) {
        sum0 += src_ptr[ix + j];
      }
      *dst_ptr++ = (uint8_t)((sum0 + (area >> 1)) / area);
    }
  } else {
    for (int i = 0; i < dst_width; ++i) {
      int ix = (int)(ux >> 16);
      ux += udx;
      int boxwidth = (int)(ux >> 16) - ix;
      boxwidth = boxwidth < 1 ? 1 : boxwidth;
      uint64_t area = (uint64_t)boxwidth * (uint32_t)boxheight;
      uint64_t half = area >> 1;
      uint64_t sum0 = 0, sum1 = 0;
      const uint32_t* p = src_ptr + (ptrdiff_t)ix * 2;
      for (int j = 0; j < boxwidth; ++j) {
        sum0 += p[j * 2];
        sum1 += p[j * 2 + 1];
      }
      *dst_ptr++ = (uint8_t)((sum0 + half) / area);
      *dst_ptr++ = (uint8_t)((sum1 + half) / area);
    }
  }
#endif
}
#endif

#ifdef HAS_SCALEADDCOLS_LARGE_16_RVV
void ScaleAddCols_Large_16_RVV(int dst_width,
                               int boxheight,
                               int x,
                               int dx,
                               int channels,
                               const uint32_t* src_ptr,
                               uint16_t* dst_ptr) {
  assert(channels == 1 || channels == 2);
  uint64_t ux = (uint32_t)x;
  uint64_t udx = (uint32_t)dx;
#if defined(__riscv_zve64x) && __riscv_xlen == 64
  uint64_t bh = (uint64_t)(uint32_t)boxheight;
  uint64_t ix, bw, area, half, s0, s1;
  const uint32_t* p;
  size_t vl, n;
  asm volatile(
      "li          %[n], 1                          \n"
      "bne         %[ch], %[n], 20f                 \n"

      // channels == 1
      "10:                                          \n"
      "srli        %[ix], %[ux], 16                 \n"
      "add         %[ux], %[ux], %[udx]             \n"
      "srli        %[bw], %[ux], 16                 \n"
      "sub         %[bw], %[bw], %[ix]              \n"
      "slti        %[n], %[bw], 1                   \n"
      "addi        %[vl], %[n], -1                  \n"
      "and         %[bw], %[bw], %[vl]              \n"
      "or          %[bw], %[bw], %[n]               \n"
      "mul         %[area], %[bw], %[bh]            \n"
      "srli        %[half], %[area], 1              \n"
      "slli        %[p], %[ix], 2                   \n"
      "add         %[p], %[src], %[p]               \n"
      "vsetvli     %[vl], zero, e64, m4, ta, ma     \n"
      "vmv.v.i     v8, 0                            \n"
      "12:                                          \n"
      "vsetvli     %[vl], %[bw], e32, m2, tu, ma    \n"
      "vle32.v     v16, (%[p])                      \n"
      "vwaddu.wv   v8, v8, v16                      \n"
      "sub         %[bw], %[bw], %[vl]              \n"
      "slli        %[n], %[vl], 2                   \n"
      "add         %[p], %[p], %[n]                 \n"
      "bgtz        %[bw], 12b                       \n"
      "vsetvli     %[vl], zero, e64, m4, ta, ma     \n"
      "vmv.s.x     v16, zero                        \n"
      "vredsum.vs  v16, v8, v16                     \n"
      "vmv.x.s     %[s0], v16                       \n"
      "add         %[s0], %[s0], %[half]            \n"
      "divu        %[s0], %[s0], %[area]            \n"
      "sh          %[s0], 0(%[dst])                 \n"
      "addi        %[dst], %[dst], 2                \n"
      "addi        %[w], %[w], -1                   \n"
      "bgtz        %[w], 10b                        \n"
      "j           99f                              \n"

      // channels == 2 (interleaved UV)
      "20:                                          \n"
      "srli        %[ix], %[ux], 16                 \n"
      "add         %[ux], %[ux], %[udx]             \n"
      "srli        %[bw], %[ux], 16                 \n"
      "sub         %[bw], %[bw], %[ix]              \n"
      "slti        %[n], %[bw], 1                   \n"
      "addi        %[vl], %[n], -1                  \n"
      "and         %[bw], %[bw], %[vl]              \n"
      "or          %[bw], %[bw], %[n]               \n"
      "mul         %[area], %[bw], %[bh]            \n"
      "srli        %[half], %[area], 1              \n"
      "slli        %[p], %[ix], 3                   \n"
      "add         %[p], %[src], %[p]               \n"
      "vsetvli     %[vl], zero, e64, m4, ta, ma     \n"
      "vmv.v.i     v8, 0                            \n"
      "vmv.v.i     v12, 0                           \n"
      "22:                                          \n"
      "vsetvli     %[vl], %[bw], e32, m2, tu, ma    \n"
      "slli        %[n], %[vl], 1                   \n"
      "vsetvli     zero, %[n], e32, m4, ta, ma      \n"
      "vle32.v     v16, (%[p])                      \n"
      "vsetvli     zero, %[vl], e32, m2, tu, ma     \n"
      "vnsrl.wi    v20, v16, 0                      \n"
      "vnsrl.wx    v22, v16, %[c32]                 \n"
      "vwaddu.wv   v8, v8, v20                      \n"
      "vwaddu.wv   v12, v12, v22                    \n"
      "sub         %[bw], %[bw], %[vl]              \n"
      "slli        %[n], %[vl], 3                   \n"
      "add         %[p], %[p], %[n]                 \n"
      "bgtz        %[bw], 22b                       \n"
      "vsetvli     %[vl], zero, e64, m4, ta, ma     \n"
      "vmv.s.x     v16, zero                        \n"
      "vredsum.vs  v16, v8, v16                     \n"
      "vmv.x.s     %[s0], v16                       \n"
      "vmv.s.x     v16, zero                        \n"
      "vredsum.vs  v16, v12, v16                    \n"
      "vmv.x.s     %[s1], v16                       \n"
      "add         %[s0], %[s0], %[half]            \n"
      "divu        %[s0], %[s0], %[area]            \n"
      "add         %[s1], %[s1], %[half]            \n"
      "divu        %[s1], %[s1], %[area]            \n"
      "sh          %[s0], 0(%[dst])                 \n"
      "sh          %[s1], 2(%[dst])                 \n"
      "addi        %[dst], %[dst], 4                \n"
      "addi        %[w], %[w], -1                   \n"
      "bgtz        %[w], 20b                        \n"
      "99:                                          \n"
      : [w] "+r"(dst_width), [ux] "+r"(ux), [dst] "+r"(dst_ptr), [ix] "=&r"(ix),
        [bw] "=&r"(bw), [area] "=&r"(area), [half] "=&r"(half), [s0] "=&r"(s0),
        [s1] "=&r"(s1), [p] "=&r"(p), [vl] "=&r"(vl), [n] "=&r"(n)
      : [src] "r"(src_ptr), [udx] "r"(udx), [bh] "r"(bh), [ch] "r"(channels),
        [c32] "r"(32)
      : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11", "v12", "v13", "v14",
        "v15", "v16", "v17", "v18", "v19", "v20", "v21", "v22", "v23");
#else
  if (channels == 1) {
    for (int i = 0; i < dst_width; ++i) {
      int ix = (int)(ux >> 16);
      ux += udx;
      int boxwidth = (int)(ux >> 16) - ix;
      boxwidth = boxwidth < 1 ? 1 : boxwidth;
      uint64_t area = (uint64_t)boxwidth * (uint32_t)boxheight;
      uint64_t sum0 = 0;
      for (int j = 0; j < boxwidth; ++j) {
        sum0 += src_ptr[ix + j];
      }
      *dst_ptr++ = (uint16_t)((sum0 + (area >> 1)) / area);
    }
  } else {
    for (int i = 0; i < dst_width; ++i) {
      int ix = (int)(ux >> 16);
      ux += udx;
      int boxwidth = (int)(ux >> 16) - ix;
      boxwidth = boxwidth < 1 ? 1 : boxwidth;
      uint64_t area = (uint64_t)boxwidth * (uint32_t)boxheight;
      uint64_t half = area >> 1;
      uint64_t sum0 = 0, sum1 = 0;
      const uint32_t* p = src_ptr + (ptrdiff_t)ix * 2;
      for (int j = 0; j < boxwidth; ++j) {
        sum0 += p[j * 2];
        sum1 += p[j * 2 + 1];
      }
      *dst_ptr++ = (uint16_t)((sum0 + half) / area);
      *dst_ptr++ = (uint16_t)((sum1 + half) / area);
    }
  }
#endif
}
#endif

#ifdef HAS_SCALEUVROWDOWNEVENBOX_RVV
void ScaleUVRowDownEvenBox_RVV(const uint8_t* src_uv,
                               ptrdiff_t src_stride,
                               int src_stepx,
                               uint8_t* dst_uv,
                               int dst_width) {
  const uint8_t* s1 = src_uv + src_stride;
  ptrdiff_t stride_byte = (ptrdiff_t)src_stepx * 2;
  size_t vl, n;
  ptrdiff_t p;
  asm volatile(
      "1:                                         \n"
      "vsetvli     %[vl], %[w], e8, m2, ta, ma    \n"
      // U channel: +0, +2 on row 0 and row 1.
      "vlse8.v     v8, (%[s0]), %[stride]         \n"
      "addi        %[p], %[s0], 2                 \n"
      "vlse8.v     v10, (%[p]), %[stride]         \n"
      "vlse8.v     v12, (%[s1]), %[stride]        \n"
      "addi        %[p], %[s1], 2                 \n"
      "vlse8.v     v14, (%[p]), %[stride]         \n"
      "vwaddu.vx   v16, v8, %[c2]                 \n"
      "vwaddu.wv   v16, v16, v10                  \n"
      "vwaddu.wv   v16, v16, v12                  \n"
      "vwaddu.wv   v16, v16, v14                  \n"
      "vnsrl.wi    v24, v16, 2                    \n"
      // V channel: +1, +3 on row 0 and row 1.
      "addi        %[p], %[s0], 1                 \n"
      "vlse8.v     v8, (%[p]), %[stride]          \n"
      "addi        %[p], %[s0], 3                 \n"
      "vlse8.v     v10, (%[p]), %[stride]         \n"
      "addi        %[p], %[s1], 1                 \n"
      "vlse8.v     v12, (%[p]), %[stride]         \n"
      "addi        %[p], %[s1], 3                 \n"
      "vlse8.v     v14, (%[p]), %[stride]         \n"
      "vwaddu.vx   v16, v8, %[c2]                 \n"
      "vwaddu.wv   v16, v16, v10                  \n"
      "vwaddu.wv   v16, v16, v12                  \n"
      "vwaddu.wv   v16, v16, v14                  \n"
      "vnsrl.wi    v26, v16, 2                    \n"
      // Interleave U (v24) and V (v26) into v16..v19.
      "vwaddu.vv   v16, v24, v26                  \n"
      "vwmaccu.vx  v16, %[kff], v26               \n"
      "slli        %[n], %[vl], 1                 \n"
      "vsetvli     zero, %[n], e8, m4, ta, ma     \n"
      "vse8.v      v16, (%[dst])                  \n"
      "add         %[dst], %[dst], %[n]           \n"
      "mul         %[p], %[vl], %[stride]         \n"
      "add         %[s0], %[s0], %[p]             \n"
      "add         %[s1], %[s1], %[p]             \n"
      "sub         %[w], %[w], %[vl]              \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),        // %[w]
        [s0] "+r"(src_uv),          // %[s0]
        [s1] "+r"(s1),              // %[s1]
        [dst] "+r"(dst_uv),         // %[dst]
        [vl] "=&r"(vl),             // %[vl]
        [n] "=&r"(n),               // %[n]
        [p] "=&r"(p)                // %[p]
      : [stride] "r"(stride_byte),  // %[stride]
        [c2] "r"(2),                // %[c2]
        [kff] "r"(-1L)              // %[kff]
      : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11", "v12", "v13", "v14",
        "v15", "v16", "v17", "v18", "v19", "v24", "v25", "v26", "v27");
}
#endif

#ifdef HAS_SCALEARGBROWDOWN4BOX_RVV
void ScaleARGBRowDown4Box_RVV(const uint8_t* src_argb,
                              ptrdiff_t src_stride,
                              uint8_t* dst_argb,
                              int dst_width) {
  const uint8_t* src1 = src_argb + src_stride;
  const uint8_t* src2 = src1 + src_stride;
  const uint8_t* src3 = src2 + src_stride;
#ifdef __riscv_zve64x
  size_t vl, vl2, vl_dst, vl8, vl_src;
  asm volatile(
      "csrwi       vxrm, 0                        \n"

      "1:                                         \n"
      "vsetvli     %[vl], %[w], e32, m1, ta, ma   \n"
      "slli        %[vl2], %[vl], 1               \n"
      "slli        %[vl_dst], %[vl], 2            \n"
      "slli        %[vl8], %[vl], 3               \n"
      "slli        %[vl_src], %[vl], 4            \n"
      // Row 0: load 4*vl ARGB pixels, split even/odd pixels at e32, sum pairs.
      "vsetvli     zero, %[vl_src], e8, m4, ta, ma \n"
      "vle8.v      v8, (%[s0])                    \n"
      "vsetvli     zero, %[vl2], e32, m2, ta, ma  \n"
      "vnsrl.wi    v12, v8, 0                     \n"
      "vnsrl.wx    v14, v8, %[c32]                \n"
      "vsetvli     zero, %[vl8], e8, m2, ta, ma   \n"
      "vwaddu.vv   v16, v12, v14                  \n"
      // Row 1
      "vsetvli     zero, %[vl_src], e8, m4, ta, ma \n"
      "vle8.v      v8, (%[s1])                    \n"
      "vsetvli     zero, %[vl2], e32, m2, ta, ma  \n"
      "vnsrl.wi    v12, v8, 0                     \n"
      "vnsrl.wx    v14, v8, %[c32]                \n"
      "vsetvli     zero, %[vl8], e8, m2, ta, ma   \n"
      "vwaddu.wv   v16, v16, v12                  \n"
      "vwaddu.wv   v16, v16, v14                  \n"
      // Row 2
      "vsetvli     zero, %[vl_src], e8, m4, ta, ma \n"
      "vle8.v      v8, (%[s2])                    \n"
      "vsetvli     zero, %[vl2], e32, m2, ta, ma  \n"
      "vnsrl.wi    v12, v8, 0                     \n"
      "vnsrl.wx    v14, v8, %[c32]                \n"
      "vsetvli     zero, %[vl8], e8, m2, ta, ma   \n"
      "vwaddu.wv   v16, v16, v12                  \n"
      "vwaddu.wv   v16, v16, v14                  \n"
      // Row 3
      "vsetvli     zero, %[vl_src], e8, m4, ta, ma \n"
      "vle8.v      v8, (%[s3])                    \n"
      "vsetvli     zero, %[vl2], e32, m2, ta, ma  \n"
      "vnsrl.wi    v12, v8, 0                     \n"
      "vnsrl.wx    v14, v8, %[c32]                \n"
      "vsetvli     zero, %[vl8], e8, m2, ta, ma   \n"
      "vwaddu.wv   v16, v16, v12                  \n"
      "vwaddu.wv   v16, v16, v14                  \n"
      // Fold adjacent {BG32, RA32} 64-bit sums without vcompress.
      "vsetvli     zero, %[vl2], e32, m2, ta, ma  \n"
      "vnsrl.wi    v8, v16, 0                     \n"
      "vnsrl.wx    v10, v16, %[c32]               \n"
      "vsetvli     zero, %[vl], e32, m1, ta, ma   \n"
      "vnsrl.wi    v12, v8, 0                     \n"
      "vnsrl.wx    v13, v8, %[c32]                \n"
      "vnsrl.wi    v14, v10, 0                    \n"
      "vnsrl.wx    v15, v10, %[c32]               \n"
      "vsetvli     zero, %[vl2], e16, m1, ta, ma  \n"
      "vadd.vv     v12, v12, v13                  \n"
      "vadd.vv     v14, v14, v15                  \n"
      "vsetvli     zero, %[vl2], e8, mf2, ta, ma  \n"
      "vnclipu.wi  v8, v12, 4                     \n"
      "vnclipu.wi  v9, v14, 4                     \n"
      "vsetvli     zero, %[vl], e32, m1, ta, ma   \n"
      "vzext.vf2   v10, v8                        \n"
      "vzext.vf2   v11, v9                        \n"
      "vsll.vi     v11, v11, 16                   \n"
      "vor.vv      v10, v10, v11                  \n"
      "vsetvli     zero, %[vl_dst], e8, m1, ta, ma \n"
      "vse8.v      v10, (%[dst])                  \n"
      "sub         %[w], %[w], %[vl]              \n"
      "add         %[dst], %[dst], %[vl_dst]      \n"
      "add         %[s0], %[s0], %[vl_src]        \n"
      "add         %[s1], %[s1], %[vl_src]        \n"
      "add         %[s2], %[s2], %[vl_src]        \n"
      "add         %[s3], %[s3], %[vl_src]        \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width), [s0] "+r"(src_argb), [s1] "+r"(src1),
        [s2] "+r"(src2), [s3] "+r"(src3), [dst] "+r"(dst_argb), [vl] "=&r"(vl),
        [vl2] "=&r"(vl2), [vl_dst] "=&r"(vl_dst), [vl8] "=&r"(vl8),
        [vl_src] "=&r"(vl_src)
      : [c32] "r"(32)
      : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11", "v12", "v13", "v14",
        "v15", "v16", "v17", "v18", "v19");
#else
  size_t vl, vl_src, vl_dst;
  asm volatile(
      "csrwi       vxrm, 0                        \n"
      "vsetvli     %[vl], zero, e16, m1, ta, ma   \n"
      "vmv.v.i     v0, 0x0f                       \n"

      "1:                                         \n"
      "vsetvli     %[vl], %[w], e32, m1, ta, ma   \n"
      "slli        %[vl_src], %[vl], 4            \n"
      "vsetvli     zero, %[vl_src], e8, m4, ta, ma \n"
      "vle8.v      v8, (%[s0])                    \n"
      "vle8.v      v12, (%[s1])                   \n"
      "vwaddu.vv   v16, v8, v12                   \n"
      "vle8.v      v8, (%[s2])                    \n"
      "vle8.v      v12, (%[s3])                   \n"
      "vwaddu.wv   v16, v16, v8                   \n"
      "vwaddu.wv   v16, v16, v12                  \n"
      "vsetvli     zero, %[vl_src], e16, m8, ta, ma \n"
      "vslidedown.vi v8, v16, 4                   \n"
      "vadd.vv     v16, v16, v8                   \n"
      "vslidedown.vi v8, v16, 8                   \n"
      "vadd.vv     v16, v16, v8                   \n"
      "vcompress.vm v8, v16, v0                   \n"
      "slli        %[vl_dst], %[vl], 2            \n"
      "vsetvli     zero, %[vl_dst], e8, m1, ta, ma \n"
      "vnclipu.wi  v16, v8, 4                     \n"
      "vse8.v      v16, (%[dst])                  \n"
      "sub         %[w], %[w], %[vl]              \n"
      "add         %[dst], %[dst], %[vl_dst]      \n"
      "add         %[s0], %[s0], %[vl_src]        \n"
      "add         %[s1], %[s1], %[vl_src]        \n"
      "add         %[s2], %[s2], %[vl_src]        \n"
      "add         %[s3], %[s3], %[vl_src]        \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width), [s0] "+r"(src_argb), [s1] "+r"(src1),
        [s2] "+r"(src2), [s3] "+r"(src3), [dst] "+r"(dst_argb), [vl] "=&r"(vl),
        [vl_src] "=&r"(vl_src), [vl_dst] "=&r"(vl_dst)
      :
      : RVV_VL_CLOBBER "memory", "v0", "v8", "v9", "v10", "v11", "v12", "v13",
        "v14", "v15", "v16", "v17", "v18", "v19", "v20", "v21", "v22", "v23");
#endif
}
#endif

#ifdef HAS_SCALEUVROWDOWN4BOX_RVV
void ScaleUVRowDown4Box_RVV(const uint8_t* src_uv,
                            ptrdiff_t src_stride,
                            uint8_t* dst_uv,
                            int dst_width) {
  const uint8_t* src1 = src_uv + src_stride;
  const uint8_t* src2 = src1 + src_stride;
  const uint8_t* src3 = src2 + src_stride;
#ifdef __riscv_zve64x
  size_t vl, vl4, vl_src, vl_dst;
  asm volatile(
      "csrwi       vxrm, 0                        \n"

      "1:                                         \n"
      "vsetvli     %[vl], %[w], e16, m1, ta, ma   \n"
      "slli        %[vl_dst], %[vl], 1            \n"
      "slli        %[vl4], %[vl], 2               \n"
      "slli        %[vl_src], %[vl], 3            \n"
      "vsetvli     zero, %[vl_src], e8, m4, ta, ma \n"
      "vle8.v      v8, (%[s0])                    \n"
      "vle8.v      v12, (%[s1])                   \n"
      "vwaddu.vv   v16, v8, v12                   \n"
      "vle8.v      v8, (%[s2])                    \n"
      "vle8.v      v12, (%[s3])                   \n"
      "vwaddu.wv   v16, v16, v8                   \n"
      "vwaddu.wv   v16, v16, v12                  \n"
      // Fold 32-bit {U16, V16} pairs via e32 vnsrl without vcompress.
      "vsetvli     zero, %[vl_dst], e32, m4, ta, ma \n"
      "vnsrl.wi    v8, v16, 0                     \n"
      "vnsrl.wx    v12, v16, %[c32]               \n"
      "vsetvli     zero, %[vl4], e16, m4, ta, ma  \n"
      "vadd.vv     v16, v8, v12                   \n"
      "vsetvli     zero, %[vl], e32, m2, ta, ma   \n"
      "vnsrl.wi    v8, v16, 0                     \n"
      "vnsrl.wx    v10, v16, %[c32]               \n"
      "vsetvli     zero, %[vl_dst], e16, m2, ta, ma \n"
      "vadd.vv     v8, v8, v10                    \n"
      "vsetvli     zero, %[vl_dst], e8, m1, ta, ma \n"
      "vnclipu.wi  v16, v8, 4                     \n"
      "vse8.v      v16, (%[dst])                  \n"
      "sub         %[w], %[w], %[vl]              \n"
      "add         %[dst], %[dst], %[vl_dst]      \n"
      "add         %[s0], %[s0], %[vl_src]        \n"
      "add         %[s1], %[s1], %[vl_src]        \n"
      "add         %[s2], %[s2], %[vl_src]        \n"
      "add         %[s3], %[s3], %[vl_src]        \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width), [s0] "+r"(src_uv), [s1] "+r"(src1),
        [s2] "+r"(src2), [s3] "+r"(src3), [dst] "+r"(dst_uv), [vl] "=&r"(vl),
        [vl4] "=&r"(vl4), [vl_src] "=&r"(vl_src), [vl_dst] "=&r"(vl_dst)
      : [c32] "r"(32)
      : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11", "v12", "v13", "v14",
        "v15", "v16", "v17", "v18", "v19", "v20", "v21", "v22", "v23");
#else
  size_t vl, vl_src, vl_dst;
  asm volatile(
      "csrwi       vxrm, 0                        \n"
      "vsetvli     %[vl], zero, e8, m1, ta, ma    \n"
      "vmv.v.i     v0, 0x03                       \n"

      "1:                                         \n"
      "vsetvli     %[vl], %[w], e16, m1, ta, ma   \n"
      "slli        %[vl_src], %[vl], 3            \n"
      "vsetvli     zero, %[vl_src], e8, m4, ta, ma \n"
      "vle8.v      v8, (%[s0])                    \n"
      "vle8.v      v12, (%[s1])                   \n"
      "vwaddu.vv   v16, v8, v12                   \n"
      "vle8.v      v8, (%[s2])                    \n"
      "vle8.v      v12, (%[s3])                   \n"
      "vwaddu.wv   v16, v16, v8                   \n"
      "vwaddu.wv   v16, v16, v12                  \n"
      "vsetvli     zero, %[vl_src], e16, m8, ta, ma \n"
      "vslidedown.vi v8, v16, 2                   \n"
      "vadd.vv     v16, v16, v8                   \n"
      "vslidedown.vi v8, v16, 4                   \n"
      "vadd.vv     v16, v16, v8                   \n"
      "vcompress.vm v8, v16, v0                   \n"
      "slli        %[vl_dst], %[vl], 1            \n"
      "vsetvli     zero, %[vl_dst], e8, m1, ta, ma \n"
      "vnclipu.wi  v16, v8, 4                     \n"
      "vse8.v      v16, (%[dst])                  \n"
      "sub         %[w], %[w], %[vl]              \n"
      "add         %[dst], %[dst], %[vl_dst]      \n"
      "add         %[s0], %[s0], %[vl_src]        \n"
      "add         %[s1], %[s1], %[vl_src]        \n"
      "add         %[s2], %[s2], %[vl_src]        \n"
      "add         %[s3], %[s3], %[vl_src]        \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width), [s0] "+r"(src_uv), [s1] "+r"(src1),
        [s2] "+r"(src2), [s3] "+r"(src3), [dst] "+r"(dst_uv), [vl] "=&r"(vl),
        [vl_src] "=&r"(vl_src), [vl_dst] "=&r"(vl_dst)
      :
      : RVV_VL_CLOBBER "memory", "v0", "v8", "v9", "v10", "v11", "v12", "v13",
        "v14", "v15", "v16", "v17", "v18", "v19", "v20", "v21", "v22", "v23");
#endif
}
#endif

#ifdef HAS_SCALEUVROWDOWN4BOX_16_RVV
void ScaleUVRowDown4Box_16_RVV(const uint16_t* src_uv,
                               ptrdiff_t src_stride,
                               uint16_t* dst_uv,
                               int dst_width) {
  const uint16_t* src1 = src_uv + src_stride;
  const uint16_t* src2 = src1 + src_stride;
  const uint16_t* src3 = src2 + src_stride;
#ifdef __riscv_zve64x
  size_t vl, vl2, vl4, vl8, vl_src;
  asm volatile(
      "csrwi       vxrm, 0                        \n"

      "1:                                         \n"
      "vsetvli     %[vl], %[w], e32, m1, ta, ma   \n"
      "slli        %[vl2], %[vl], 1               \n"
      "slli        %[vl4], %[vl], 2               \n"
      "slli        %[vl8], %[vl], 3               \n"
      "slli        %[vl_src], %[vl], 4            \n"
      // Row 0: load 4*vl UV16 pixels, split even/odd pixels at e32, sum pairs.
      "vsetvli     zero, %[vl8], e16, m4, ta, ma  \n"
      "vle16.v     v8, (%[s0])                    \n"
      "vsetvli     zero, %[vl2], e32, m2, ta, ma  \n"
      "vnsrl.wi    v12, v8, 0                     \n"
      "vnsrl.wx    v14, v8, %[c32]                \n"
      "vsetvli     zero, %[vl4], e16, m2, ta, ma  \n"
      "vwaddu.vv   v16, v12, v14                  \n"
      // Row 1
      "vsetvli     zero, %[vl8], e16, m4, ta, ma  \n"
      "vle16.v     v8, (%[s1])                    \n"
      "vsetvli     zero, %[vl2], e32, m2, ta, ma  \n"
      "vnsrl.wi    v12, v8, 0                     \n"
      "vnsrl.wx    v14, v8, %[c32]                \n"
      "vsetvli     zero, %[vl4], e16, m2, ta, ma  \n"
      "vwaddu.wv   v16, v16, v12                  \n"
      "vwaddu.wv   v16, v16, v14                  \n"
      // Row 2
      "vsetvli     zero, %[vl8], e16, m4, ta, ma  \n"
      "vle16.v     v8, (%[s2])                    \n"
      "vsetvli     zero, %[vl2], e32, m2, ta, ma  \n"
      "vnsrl.wi    v12, v8, 0                     \n"
      "vnsrl.wx    v14, v8, %[c32]                \n"
      "vsetvli     zero, %[vl4], e16, m2, ta, ma  \n"
      "vwaddu.wv   v16, v16, v12                  \n"
      "vwaddu.wv   v16, v16, v14                  \n"
      // Row 3
      "vsetvli     zero, %[vl8], e16, m4, ta, ma  \n"
      "vle16.v     v8, (%[s3])                    \n"
      "vsetvli     zero, %[vl2], e32, m2, ta, ma  \n"
      "vnsrl.wi    v12, v8, 0                     \n"
      "vnsrl.wx    v14, v8, %[c32]                \n"
      "vsetvli     zero, %[vl4], e16, m2, ta, ma  \n"
      "vwaddu.wv   v16, v16, v12                  \n"
      "vwaddu.wv   v16, v16, v14                  \n"
      // Fold adjacent {U32, V32} 64-bit sums without vcompress.
      "vsetvli     zero, %[vl2], e32, m2, ta, ma  \n"
      "vnsrl.wi    v8, v16, 0                     \n"
      "vnsrl.wx    v10, v16, %[c32]               \n"
      "vsetvli     zero, %[vl], e32, m1, ta, ma   \n"
      "vnsrl.wi    v12, v8, 0                     \n"
      "vnsrl.wx    v13, v8, %[c32]                \n"
      "vnsrl.wi    v14, v10, 0                    \n"
      "vnsrl.wx    v15, v10, %[c32]               \n"
      "vadd.vv     v12, v12, v13                  \n"
      "vadd.vv     v14, v14, v15                  \n"
      "vsetvli     zero, %[vl], e16, mf2, ta, ma  \n"
      "vnclipu.wi  v8, v12, 4                     \n"
      "vnclipu.wi  v9, v14, 4                     \n"
      "vsetvli     zero, %[vl], e32, m1, ta, ma   \n"
      "vzext.vf2   v10, v8                        \n"
      "vzext.vf2   v11, v9                        \n"
      "vsll.vi     v11, v11, 16                   \n"
      "vor.vv      v10, v10, v11                  \n"
      "vsetvli     zero, %[vl2], e16, m1, ta, ma  \n"
      "vse16.v     v10, (%[dst])                  \n"
      "sub         %[w], %[w], %[vl]              \n"
      "add         %[dst], %[dst], %[vl4]         \n"
      "add         %[s0], %[s0], %[vl_src]        \n"
      "add         %[s1], %[s1], %[vl_src]        \n"
      "add         %[s2], %[s2], %[vl_src]        \n"
      "add         %[s3], %[s3], %[vl_src]        \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width), [s0] "+r"(src_uv), [s1] "+r"(src1),
        [s2] "+r"(src2), [s3] "+r"(src3), [dst] "+r"(dst_uv), [vl] "=&r"(vl),
        [vl2] "=&r"(vl2), [vl4] "=&r"(vl4), [vl8] "=&r"(vl8),
        [vl_src] "=&r"(vl_src)
      : [c32] "r"(32)
      : RVV_VL_CLOBBER "memory", "v8", "v9", "v10", "v11", "v12", "v13", "v14",
        "v15", "v16", "v17", "v18", "v19");
#else
  size_t vl, vl_src, vl_dst;
  asm volatile(
      "csrwi       vxrm, 0                        \n"
      "vsetvli     %[vl], zero, e8, m1, ta, ma    \n"
      "vmv.v.i     v0, 0x03                       \n"

      "1:                                         \n"
      "vsetvli     %[vl], %[w], e32, m1, ta, ma   \n"
      "slli        %[vl_src], %[vl], 3            \n"
      "vsetvli     zero, %[vl_src], e16, m4, ta, ma \n"
      "vle16.v     v8, (%[s0])                    \n"
      "vle16.v     v12, (%[s1])                   \n"
      "vwaddu.vv   v16, v8, v12                   \n"
      "vle16.v     v8, (%[s2])                    \n"
      "vle16.v     v12, (%[s3])                   \n"
      "vwaddu.wv   v16, v16, v8                   \n"
      "vwaddu.wv   v16, v16, v12                  \n"
      "vsetvli     zero, %[vl_src], e32, m8, ta, ma \n"
      "vslidedown.vi v8, v16, 2                   \n"
      "vadd.vv     v16, v16, v8                   \n"
      "vslidedown.vi v8, v16, 4                   \n"
      "vadd.vv     v16, v16, v8                   \n"
      "vcompress.vm v8, v16, v0                   \n"
      "slli        %[vl_dst], %[vl], 1            \n"
      "vsetvli     zero, %[vl_dst], e16, m1, ta, ma \n"
      "vnclipu.wi  v16, v8, 4                     \n"
      "vse16.v     v16, (%[dst])                  \n"
      "sub         %[w], %[w], %[vl]              \n"
      "slli        %[vl_dst], %[vl], 2            \n"
      "add         %[dst], %[dst], %[vl_dst]      \n"
      "slli        %[vl_src], %[vl], 4            \n"
      "add         %[s0], %[s0], %[vl_src]        \n"
      "add         %[s1], %[s1], %[vl_src]        \n"
      "add         %[s2], %[s2], %[vl_src]        \n"
      "add         %[s3], %[s3], %[vl_src]        \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width), [s0] "+r"(src_uv), [s1] "+r"(src1),
        [s2] "+r"(src2), [s3] "+r"(src3), [dst] "+r"(dst_uv), [vl] "=&r"(vl),
        [vl_src] "=&r"(vl_src), [vl_dst] "=&r"(vl_dst)
      :
      : RVV_VL_CLOBBER "memory", "v0", "v8", "v9", "v10", "v11", "v12", "v13",
        "v14", "v15", "v16", "v17", "v18", "v19", "v20", "v21", "v22", "v23");
#endif
}
#endif

#ifdef HAS_SCALEUVROWDOWNEVENBOX_16_RVV
void ScaleUVRowDownEvenBox_16_RVV(const uint16_t* src_uv,
                                  ptrdiff_t src_stride,
                                  int src_stepx,
                                  uint16_t* dst_uv,
                                  int dst_width) {
  if (dst_width <= 0) {
    return;
  }
  // Require 4-byte alignment for vlse32.v loads of {U, V} uint16_t pairs.
  if (((uintptr_t)src_uv & 3) || (src_stride & 1)) {
    ScaleUVRowDownEvenBox_16_C(src_uv, src_stride, src_stepx, dst_uv,
                               dst_width);
    return;
  }
  const uint16_t* s1 = src_uv + src_stride;
  ptrdiff_t step_bytes = (ptrdiff_t)src_stepx * 4;
  size_t vl, vl2;
  ptrdiff_t p;
  asm volatile(
      "csrwi       vxrm, 0                        \n"

      "1:                                         \n"
      "vsetvli     %[vl], %[w], e32, m2, ta, ma   \n"
      "vlse32.v    v8, (%[s0]), %[step]           \n"
      "addi        %[p], %[s0], 4                 \n"
      "vlse32.v    v10, (%[p]), %[step]           \n"
      "vlse32.v    v12, (%[s1]), %[step]          \n"
      "addi        %[p], %[s1], 4                 \n"
      "vlse32.v    v14, (%[p]), %[step]           \n"
      "slli        %[vl2], %[vl], 1               \n"
      "vsetvli     zero, %[vl2], e16, m2, ta, ma  \n"
      "vwaddu.vv   v16, v8, v10                   \n"
      "vwaddu.vv   v20, v12, v14                  \n"
      "vsetvli     zero, zero, e32, m4, ta, ma    \n"
      "vadd.vv     v16, v16, v20                  \n"
      "vsetvli     zero, zero, e16, m2, ta, ma    \n"
      "vnclipu.wi  v8, v16, 2                     \n"
      "vse16.v     v8, (%[dst])                   \n"
      "sub         %[w], %[w], %[vl]              \n"
      "slli        %[vl2], %[vl], 2               \n"
      "add         %[dst], %[dst], %[vl2]         \n"
      "mul         %[p], %[vl], %[step]           \n"
      "add         %[s0], %[s0], %[p]             \n"
      "add         %[s1], %[s1], %[p]             \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),    // %[w]
        [s0] "+r"(src_uv),      // %[s0]
        [s1] "+r"(s1),          // %[s1]
        [dst] "+r"(dst_uv),     // %[dst]
        [vl] "=&r"(vl),         // %[vl]
        [vl2] "=&r"(vl2),       // %[vl2]
        [p] "=&r"(p)            // %[p]
      : [step] "r"(step_bytes)  // %[step]
      : RVV_VL_CLOBBER "vtype", "memory", "v8", "v9", "v10", "v11", "v12",
        "v13", "v14", "v15", "v16", "v17", "v18", "v19", "v20", "v21", "v22",
        "v23");
}
#endif

#ifdef HAS_SCALEROWDOWN4BILINEAR_RVV
void ScaleRowDown4Bilinear_RVV(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width) {
  if (dst_width <= 0) {
    return;
  }
  const uint8_t* s1 = src_ptr + src_stride;
  size_t vl, vl2, vl4;
  asm volatile(
      "csrwi       vxrm, 0                        \n"

      "1:                                         \n"
      "vsetvli     %[vl], %[w], e8, m2, ta, ma    \n"
      "slli        %[vl4], %[vl], 2               \n"
      "vsetvli     zero, %[vl4], e8, m8, ta, ma   \n"
      "vle8.v      v8, (%[s0])                    \n"
      "vle8.v      v16, (%[s1])                   \n"
      "vaaddu.vv   v8, v8, v16                    \n"
      "slli        %[vl2], %[vl], 1               \n"
      "vsetvli     zero, %[vl2], e8, m4, ta, ma   \n"
      "vnsrl.wi    v16, v8, 0                     \n"
      "vnsrl.wi    v20, v8, 8                     \n"
      "vsetvli     zero, %[vl], e8, m2, ta, ma    \n"
      "vnsrl.wi    v8, v20, 0                     \n"
      "vnsrl.wi    v10, v16, 8                    \n"
      "vaaddu.vv   v8, v8, v10                    \n"
      "vse8.v      v8, (%[dst])                   \n"
      "add         %[s0], %[s0], %[vl4]           \n"
      "add         %[s1], %[s1], %[vl4]           \n"
      "add         %[dst], %[dst], %[vl]          \n"
      "sub         %[w], %[w], %[vl]              \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),  // %[w]
        [s0] "+r"(src_ptr),   // %[s0]
        [s1] "+r"(s1),        // %[s1]
        [dst] "+r"(dst_ptr),  // %[dst]
        [vl] "=&r"(vl),       // %[vl]
        [vl2] "=&r"(vl2),     // %[vl2]
        [vl4] "=&r"(vl4)      // %[vl4]
      :
      : RVV_VL_CLOBBER "vtype", "memory", "v8", "v9", "v10", "v11", "v12",
        "v13", "v14", "v15", "v16", "v17", "v18", "v19", "v20", "v21", "v22",
        "v23");
}
#endif

#ifdef HAS_SCALEROWDOWN4BILINEAR_16_RVV
void ScaleRowDown4Bilinear_16_RVV(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width) {
  if (dst_width <= 0) {
    return;
  }
  const uint16_t* s1 = src_ptr + src_stride;
  size_t vl, vl2, vl4;
  asm volatile(
      "csrwi       vxrm, 0                        \n"

      "1:                                         \n"
      "vsetvli     %[vl], %[w], e16, m2, ta, ma   \n"
      "slli        %[vl4], %[vl], 2               \n"
      "vsetvli     zero, %[vl4], e16, m8, ta, ma  \n"
      "vle16.v     v8, (%[s0])                    \n"
      "vle16.v     v16, (%[s1])                   \n"
      "vaaddu.vv   v8, v8, v16                    \n"
      "slli        %[vl2], %[vl], 1               \n"
      "vsetvli     zero, %[vl2], e16, m4, ta, ma  \n"
      "vnsrl.wi    v16, v8, 0                     \n"
      "vnsrl.wi    v20, v8, 16                    \n"
      "vsetvli     zero, %[vl], e16, m2, ta, ma   \n"
      "vnsrl.wi    v8, v20, 0                     \n"
      "vnsrl.wi    v10, v16, 16                   \n"
      "vaaddu.vv   v8, v8, v10                    \n"
      "vse16.v     v8, (%[dst])                   \n"
      "slli        %[vl4], %[vl], 3               \n"
      "add         %[s0], %[s0], %[vl4]           \n"
      "add         %[s1], %[s1], %[vl4]           \n"
      "add         %[dst], %[dst], %[vl2]         \n"
      "sub         %[w], %[w], %[vl]              \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),  // %[w]
        [s0] "+r"(src_ptr),   // %[s0]
        [s1] "+r"(s1),        // %[s1]
        [dst] "+r"(dst_ptr),  // %[dst]
        [vl] "=&r"(vl),       // %[vl]
        [vl2] "=&r"(vl2),     // %[vl2]
        [vl4] "=&r"(vl4)      // %[vl4]
      :
      : RVV_VL_CLOBBER "vtype", "memory", "v8", "v9", "v10", "v11", "v12",
        "v13", "v14", "v15", "v16", "v17", "v18", "v19", "v20", "v21", "v22",
        "v23");
}
#endif

#ifdef HAS_SCALEUVADDCOLS_RVV
void ScaleUVAddCols_RVV(int dst_width,
                        int boxheight,
                        int x,
                        int dx,
                        const uint16_t* src_uv,
                        uint8_t* dst_uv) {
  if (dst_width <= 0) {
    return;
  }
  int minbw = dx >> 16;
  if (x < 0 || dx <= 0 || minbw < 1 || boxheight <= 0 ||
      (int64_t)x + (int64_t)dst_width * (int64_t)dx > 0x7fffffffLL) {
    ScaleUVAddCols_C(dst_width, boxheight, x, dx, src_uv, dst_uv);
    return;
  }
  uint32_t s0 = 65536u / (uint32_t)(minbw * boxheight);
  uint32_t s1 = 65536u / (uint32_t)((minbw + 1) * boxheight);
  size_t vl;
  int vl_dx, k;
  const uint16_t* pu;
  const uint16_t* pv;
  asm volatile(
      "vsetvli     %[vl], %[w], e32, m4, ta, ma   \n"
      "vmv.v.x     v4, %[x]                       \n"
      "vid.v       v8                             \n"
      "vmacc.vx    v4, %[dx], v8                  \n"

      "1:                                         \n"
      "vsrl.vi     v16, v4, 16                    \n"
      "vadd.vx     v20, v4, %[dx]                 \n"
      "vsrl.vi     v20, v20, 16                   \n"
      "vsub.vv     v20, v20, v16                  \n"
      "vmsgtu.vx   v0, v20, %[w0]                 \n"
      "mul         %[vl_dx], %[vl], %[dx]         \n"
      "vadd.vx     v4, v4, %[vl_dx]               \n"
      "vsll.vi     v16, v16, 2                    \n"
      "vmv.v.i     v8, 0                          \n"
      "vmv.v.i     v12, 0                         \n"
      "mv          %[pu], %[src_u]                \n"
      "addi        %[pv], %[src_u], 2             \n"
      "mv          %[k], %[w0]                    \n"
      "vsetvli     zero, zero, e16, m2, ta, ma    \n"
      "2:                                         \n"
      "vluxei32.v  v24, (%[pu]), v16              \n"
      "vluxei32.v  v26, (%[pv]), v16              \n"
      "vwaddu.wv   v8, v8, v24                    \n"
      "vwaddu.wv   v12, v12, v26                  \n"
      "addi        %[pu], %[pu], 4                \n"
      "addi        %[pv], %[pv], 4                \n"
      "addi        %[k], %[k], -1                 \n"
      "bgtz        %[k], 2b                       \n"
      "vsetvli     zero, zero, e16, m2, ta, mu    \n"
      "vluxei32.v  v24, (%[pu]), v16, v0.t        \n"
      "vluxei32.v  v26, (%[pv]), v16, v0.t        \n"
      "vwaddu.wv   v8, v8, v24, v0.t              \n"
      "vwaddu.wv   v12, v12, v26, v0.t            \n"
      "vsetvli     zero, zero, e32, m4, ta, ma    \n"
      "vmv.v.x     v20, %[s0]                     \n"
      "vmerge.vxm  v20, v20, %[s1], v0            \n"
      "vmul.vv     v8, v8, v20                    \n"
      "vmul.vv     v12, v12, v20                  \n"
      "vsetvli     zero, zero, e16, m2, ta, ma    \n"
      "vnsrl.wi    v24, v8, 16                    \n"
      "vnsrl.wi    v26, v12, 16                   \n"
      "vsetvli     zero, zero, e8, m1, ta, ma     \n"
      "vnsrl.wi    v20, v24, 0                    \n"
      "vnsrl.wi    v21, v26, 0                    \n"
      "vwaddu.vv   v24, v20, v21                  \n"
      "vwmaccu.vx  v24, %[c_255], v21             \n"
      "sub         %[w], %[w], %[vl]              \n"
      "slli        %[vl], %[vl], 1                \n"
      "vsetvli     zero, %[vl], e8, m2, ta, ma    \n"
      "vse8.v      v24, (%[dst])                  \n"
      "add         %[dst], %[dst], %[vl]          \n"
      "vsetvli     %[vl], %[w], e32, m4, ta, ma   \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),   // %[w]
        [dst] "+r"(dst_uv),    // %[dst]
        [vl] "=&r"(vl),        // %[vl]
        [vl_dx] "=&r"(vl_dx),  // %[vl_dx]
        [k] "=&r"(k),          // %[k]
        [pu] "=&r"(pu),        // %[pu]
        [pv] "=&r"(pv)         // %[pv]
      : [src_u] "r"(src_uv),   // %[src_u]
        [x] "r"(x),            // %[x]
        [dx] "r"(dx),          // %[dx]
        [w0] "r"(minbw),       // %[w0]
        [s0] "r"(s0),          // %[s0]
        [s1] "r"(s1),          // %[s1]
        [c_255] "r"(255)       // %[c_255]
      : RVV_VL_CLOBBER "vtype", "memory", "v0", "v4", "v5", "v6", "v7", "v8",
        "v9", "v10", "v11", "v12", "v13", "v14", "v15", "v16", "v17", "v18",
        "v19", "v20", "v21", "v22", "v23", "v24", "v25", "v26", "v27");
}
#endif

#ifdef HAS_SCALEUVADDCOLS_16_RVV
void ScaleUVAddCols_16_RVV(int dst_width,
                           int boxheight,
                           int x,
                           int dx,
                           const uint32_t* src_uv,
                           uint16_t* dst_uv) {
  if (dst_width <= 0) {
    return;
  }
  int minbw = dx >> 16;
  if (x < 0 || dx <= 0 || minbw < 1 || boxheight <= 0 ||
      (int64_t)x + (int64_t)dst_width * (int64_t)dx > 0x7fffffffLL) {
    ScaleUVAddCols_16_C(dst_width, boxheight, x, dx, src_uv, dst_uv);
    return;
  }
  uint32_t s0 = 65536u / (uint32_t)(minbw * boxheight);
  uint32_t s1 = 65536u / (uint32_t)((minbw + 1) * boxheight);
  size_t vl;
  int vl_dx, k;
  const uint32_t* pu;
  const uint32_t* pv;
  asm volatile(
      "vsetvli     %[vl], %[w], e32, m4, ta, ma   \n"
      "vmv.v.x     v4, %[x]                       \n"
      "vid.v       v8                             \n"
      "vmacc.vx    v4, %[dx], v8                  \n"

      "1:                                         \n"
      "vsrl.vi     v16, v4, 16                    \n"
      "vadd.vx     v20, v4, %[dx]                 \n"
      "vsrl.vi     v20, v20, 16                   \n"
      "vsub.vv     v20, v20, v16                  \n"
      "vmsgtu.vx   v0, v20, %[w0]                 \n"
      "mul         %[vl_dx], %[vl], %[dx]         \n"
      "vadd.vx     v4, v4, %[vl_dx]               \n"
      "vsll.vi     v16, v16, 3                    \n"
      "vmv.v.i     v8, 0                          \n"
      "vmv.v.i     v12, 0                         \n"
      "mv          %[pu], %[src_u]                \n"
      "addi        %[pv], %[src_u], 4             \n"
      "mv          %[k], %[w0]                    \n"
      "2:                                         \n"
      "vluxei32.v  v24, (%[pu]), v16              \n"
      "vluxei32.v  v28, (%[pv]), v16              \n"
      "vadd.vv     v8, v8, v24                    \n"
      "vadd.vv     v12, v12, v28                  \n"
      "addi        %[pu], %[pu], 8                \n"
      "addi        %[pv], %[pv], 8                \n"
      "addi        %[k], %[k], -1                 \n"
      "bgtz        %[k], 2b                       \n"
      "vsetvli     zero, zero, e32, m4, ta, mu    \n"
      "vluxei32.v  v24, (%[pu]), v16, v0.t        \n"
      "vluxei32.v  v28, (%[pv]), v16, v0.t        \n"
      "vadd.vv     v8, v8, v24, v0.t              \n"
      "vadd.vv     v12, v12, v28, v0.t            \n"
      "vsetvli     zero, zero, e32, m4, ta, ma    \n"
      "vmv.v.x     v20, %[s0]                     \n"
      "vmerge.vxm  v20, v20, %[s1], v0            \n"
      "vmul.vv     v8, v8, v20                    \n"
      "vmul.vv     v12, v12, v20                  \n"
      "vsrl.vi     v8, v8, 16                     \n"
      "vand.vx     v12, v12, %[c_hi]              \n"
      "vor.vv      v8, v8, v12                    \n"
      "sub         %[w], %[w], %[vl]              \n"
      "slli        %[vl], %[vl], 1                \n"
      "vsetvli     zero, %[vl], e16, m4, ta, ma   \n"
      "vse16.v     v8, (%[dst])                   \n"
      "slli        %[vl], %[vl], 1                \n"
      "add         %[dst], %[dst], %[vl]          \n"
      "vsetvli     %[vl], %[w], e32, m4, ta, ma   \n"
      "bgtz        %[w], 1b                       \n"
      : [w] "+r"(dst_width),     // %[w]
        [dst] "+r"(dst_uv),      // %[dst]
        [vl] "=&r"(vl),          // %[vl]
        [vl_dx] "=&r"(vl_dx),    // %[vl_dx]
        [k] "=&r"(k),            // %[k]
        [pu] "=&r"(pu),          // %[pu]
        [pv] "=&r"(pv)           // %[pv]
      : [src_u] "r"(src_uv),     // %[src_u]
        [x] "r"(x),              // %[x]
        [dx] "r"(dx),            // %[dx]
        [w0] "r"(minbw),         // %[w0]
        [s0] "r"(s0),            // %[s0]
        [s1] "r"(s1),            // %[s1]
        [c_hi] "r"(0xffff0000u)  // %[c_hi]
      : RVV_VL_CLOBBER "vtype", "memory", "v0", "v4", "v5", "v6", "v7", "v8",
        "v9", "v10", "v11", "v12", "v13", "v14", "v15", "v16", "v17", "v18",
        "v19", "v20", "v21", "v22", "v23", "v24", "v25", "v26", "v27", "v28",
        "v29", "v30", "v31");
}
#endif

#ifdef __cplusplus
}  // extern "C"
}  // namespace libyuv
#endif

#endif  // !defined(LIBYUV_DISABLE_RVV) && defined(__riscv_vector)
