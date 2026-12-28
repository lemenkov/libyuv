/*
 *  Copyright 2013 The LibYuv Project Authors. All rights reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS. All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#ifndef INCLUDE_LIBYUV_SCALE_ROW_H_
#define INCLUDE_LIBYUV_SCALE_ROW_H_

#include <stddef.h>
#include <stdint.h>

#include "libyuv/cpu_support.h"
#include "libyuv/scale.h"

#ifdef __cplusplus
namespace libyuv {
extern "C" {
#endif

// The following are available on all x86 platforms:
#if !defined(LIBYUV_DISABLE_X86) && (defined(_M_IX86) || defined(_M_X64) || \
                                     defined(__x86_64__) || defined(__i386__))
#define HAS_FIXEDDIV1_X86
#define HAS_FIXEDDIV_X86
#if !defined(LIBYUV_DISABLE_SSE)
#define HAS_SCALEADDROW_SSE2
#define HAS_SCALEADDROW_16_SSE2
#define HAS_SCALEROWDOWN2_16_SSE2
#define HAS_SCALEROWDOWN4_16_SSE2
#define HAS_SCALEARGBROWDOWN4BOX_SSE2
#define HAS_SCALEUVROWDOWN4BOX_SSE2
#define HAS_SCALEUVROWDOWN4BOX_16_SSE2
#define HAS_SCALEFILTERCOLS_16_SSE2
#endif  // !defined(LIBYUV_DISABLE_SSE)
#endif

// The following are available on 32-bit Visual C and gcc/clang x86 platforms:
#if !defined(LIBYUV_DISABLE_X86) && !defined(LIBYUV_DISABLE_SSE) &&    \
    !defined(LIBYUV_ENABLE_ROWWIN) &&                                  \
    ((defined(_MSC_VER) && defined(_M_IX86) && !defined(__clang__)) || \
     defined(__x86_64__) || defined(__i386__))
#define HAS_SCALEROWDOWN2_SSSE3
#define HAS_SCALEROWDOWN4_SSSE3
#endif

// The following are available for gcc/clang x86 platforms:
#if !defined(LIBYUV_DISABLE_X86) && !defined(LIBYUV_DISABLE_SSE) && \
    (defined(__x86_64__) || defined(__i386__)) &&                   \
    !defined(LIBYUV_ENABLE_ROWWIN)
#define HAS_SCALEROWUP2_LINEAR_SSE2
#define HAS_SCALEROWUP2_LINEAR_SSSE3
#define HAS_SCALEROWUP2_BILINEAR_SSE2
#define HAS_SCALEROWUP2_BILINEAR_SSSE3
#define HAS_SCALEROWUP2_LINEAR_12_SSSE3
#define HAS_SCALEROWUP2_BILINEAR_12_SSSE3
#define HAS_SCALEROWUP2_LINEAR_16_SSE2
#define HAS_SCALEROWUP2_BILINEAR_16_SSE2
#define HAS_SCALEUVROWUP2_LINEAR_SSSE3
#define HAS_SCALEUVROWUP2_BILINEAR_SSSE3
#define HAS_SCALEUVROWUP2_LINEAR_16_SSE41
#define HAS_SCALEUVROWUP2_BILINEAR_16_SSE41
#endif

// The following are available on all x86 platforms, but
// require VS2012, clang 3.4 or gcc 4.7.
#if !defined(LIBYUV_DISABLE_X86) &&                          \
    (defined(VISUALC_HAS_AVX2) || defined(CLANG_HAS_AVX2) || \
     defined(GCC_HAS_AVX2))
#define HAS_SCALEADDROW_AVX2
#define HAS_SCALEADDROW_16_AVX2
#define HAS_SCALEADDCOLS1_AVX2
#define HAS_SCALEADDCOLS1_16_AVX2
#define HAS_SCALEARGBCOLS_AVX2
#define HAS_SCALEARGBCOLSUP2_AVX2
#define HAS_SCALEARGBFILTERCOLS_AVX2
#define HAS_SCALEARGBROWDOWN2_AVX2
#define HAS_SCALEARGBROWDOWN4BOX_AVX2
#define HAS_SCALEARGBROWDOWNEVEN_AVX2
#define HAS_SCALECOLSUP2_AVX2
#define HAS_SCALECOLSUP2_16_AVX2
#define HAS_SCALEFILTERCOLS_AVX2
#define HAS_SCALEFILTERCOLS_16_AVX2
#define HAS_SCALEROWDOWN2_16_AVX2
#define HAS_SCALEROWDOWN2_AVX2
#define HAS_SCALEROWDOWN34_AVX2
#define HAS_SCALEROWDOWN34_16_AVX2
#define HAS_SCALEROWDOWN38_AVX2
#define HAS_SCALEROWDOWN38_16_AVX2
#define HAS_SCALEROWDOWN4_AVX2
#define HAS_SCALEROWDOWN4_16_AVX2
#define HAS_SCALEROWUP2_BILINEAR_12_AVX2
#define HAS_SCALEROWUP2_BILINEAR_16_AVX2
#define HAS_SCALEROWUP2_BILINEAR_AVX2
#define HAS_SCALEROWUP2_LINEAR_12_AVX2
#define HAS_SCALEROWUP2_LINEAR_16_AVX2
#define HAS_SCALEROWUP2_LINEAR_AVX2
#define HAS_SCALEUVADDCOLS3_AVX2
#define HAS_SCALEUVROWDOWN2BOX_AVX2
#define HAS_SCALEUVROWDOWN4BOX_AVX2
#define HAS_SCALEUVROWDOWN4BOX_16_AVX2
#define HAS_SCALEUVROWDOWNEVEN_AVX2
#define HAS_SCALEUVROWDOWNEVENBOX_AVX2
#define HAS_SCALEUVROWDOWNEVENBOX_16_AVX2
#define HAS_SCALEROWDOWN4BILINEAR_AVX2
#define HAS_SCALEROWDOWN4BILINEAR_16_AVX2
#define HAS_SCALEUVROWUP2_BILINEAR_16_AVX2
#define HAS_SCALEUVROWUP2_BILINEAR_AVX2
#define HAS_SCALEUVROWUP2_LINEAR_16_AVX2
#define HAS_SCALEUVROWUP2_LINEAR_AVX2
#define HAS_SCALEUVFILTERCOLS_AVX2
#endif

// The following AVX2 functions require x86-64 in scale_gcc.cc due to register
// pressure, and are available on both 32-bit and 64-bit in scale_win.cc.
#if !defined(LIBYUV_DISABLE_X86) &&                 \
    (defined(VISUALC_HAS_AVX2) ||                   \
     (defined(__x86_64__) && !defined(__ILP32__) && \
      (defined(CLANG_HAS_AVX2) || defined(GCC_HAS_AVX2))))
#define HAS_SCALEADDCOLS2_AVX2
#define HAS_SCALEADDCOLS2_16_AVX2
#define HAS_SCALEUVADDCOLS_AVX2
#define HAS_SCALEUVADDCOLS_16_AVX2
#define HAS_SCALEADDCOLS_LARGE_AVX2
#define HAS_SCALEADDCOLS_LARGE_16_AVX2
#define HAS_SCALECOLS_AVX2
#define HAS_SCALECOLS_16_AVX2
#endif

// The following are available for AVX-VNNI x86/x64 platforms:
#if !defined(LIBYUV_DISABLE_X86) &&                                 \
    (defined(__x86_64__) || defined(__i386__) || defined(_M_X64) || \
     defined(_M_IX86)) &&                                           \
    (defined(CLANG_HAS_AVXVNNI) || defined(GCC_HAS_AVXVNNI) ||      \
     defined(VISUALC_HAS_AVXVNNI))
#define HAS_SCALEROWDOWN4BOX_AVXVNNI
#define HAS_SCALEARGBROWDOWN4BOX_AVXVNNI
#define HAS_SCALEUVROWDOWN4BOX_AVXVNNI
#endif

// The following are available for AVX512 x64 platforms:
#if !defined(LIBYUV_DISABLE_X86) &&                          \
    (defined(__x86_64__) || defined(_M_X64)) &&              \
    (defined(CLANG_HAS_AVX512) || defined(GCC_HAS_AVX512) || \
     defined(VISUALC_HAS_AVX512))
#define HAS_SCALEADDROW_AVX512BW
#define HAS_SCALEADDROW_16_AVX512BW
#define HAS_SCALEADDCOLS1_AVX512BW
#define HAS_SCALEADDCOLS2_AVX512BW
#define HAS_SCALEUVADDCOLS3_AVX512VBMI
#define HAS_SCALEROWDOWN2_AVX512BW
#define HAS_SCALEROWDOWN2_16_AVX512BW
#define HAS_SCALEROWDOWN4BOX_AVX512BW
#define HAS_SCALEROWDOWN4BOX_AVX512VNNI
#define HAS_SCALEROWDOWN4BOX_16_AVX512BW
#define HAS_SCALEARGBROWDOWN2_AVX512BW
#define HAS_SCALEARGBROWDOWN4BOX_AVX512BW
#define HAS_SCALEARGBROWDOWN4BOX_AVX512VNNI
#define HAS_SCALEUVROWDOWN4BOX_AVX512BW
#define HAS_SCALEUVROWDOWN4BOX_AVX512VNNI
#define HAS_SCALEUVROWDOWN4BOX_16_AVX512BW
#define HAS_SCALEFILTERCOLS_AVX512BW
#define HAS_SCALEFILTERCOLS_16_AVX512BW
#define HAS_SCALEFILTERCOLS_AVX512VBMI
#define HAS_SCALEARGBFILTERCOLS_AVX512BW
#define HAS_SCALEUVFILTERCOLS_AVX512BW
#endif

// The following are available on Neon platforms:
#if !defined(LIBYUV_DISABLE_NEON) && \
    (defined(__ARM_NEON__) || defined(LIBYUV_NEON) || defined(__aarch64__))
#define HAS_SCALEADDROW_NEON
#define HAS_SCALEADDROW_16_NEON
#define HAS_SCALEADDCOLS1_NEON
#define HAS_SCALEADDCOLS2_NEON
#define HAS_SCALEADDCOLS3_NEON
#define HAS_SCALEADDCOLS4_NEON
#define HAS_SCALEADDCOLS1_16_NEON
#define HAS_SCALEADDCOLS2_16_NEON
#define HAS_SCALEADDCOLS_LARGE_NEON
#define HAS_SCALEADDCOLS_LARGE_16_NEON
#define HAS_SCALEARGBCOLS_NEON
#define HAS_SCALEARGBCOLSUP2_NEON
#define HAS_SCALEARGBFILTERCOLS_NEON
#define HAS_SCALEARGBROWDOWN2_NEON
#define HAS_SCALEARGBROWDOWN4BOX_NEON
#define HAS_SCALEARGBROWDOWNEVEN_NEON
#define HAS_SCALECOLS_NEON
#define HAS_SCALECOLS_16_NEON
#define HAS_SCALECOLSUP2_NEON
#define HAS_SCALECOLSUP2_16_NEON
#define HAS_SCALEFILTERCOLS_NEON
#define HAS_SCALEFILTERCOLS_16_NEON
#define HAS_SCALEUVFILTERCOLS_NEON
#define HAS_SCALEROWDOWN2_NEON
#define HAS_SCALEROWDOWN2_16_NEON
#define HAS_SCALEROWDOWN34_NEON
#define HAS_SCALEROWDOWN34_16_NEON
#define HAS_SCALEROWDOWN38_NEON
#define HAS_SCALEROWDOWN38_16_NEON
#define HAS_SCALEROWDOWN4_NEON
#define HAS_SCALEROWDOWN4_16_NEON
#define HAS_SCALEUVADDCOLS3_NEON
#define HAS_SCALEUVROWDOWN2BOX_NEON
#define HAS_SCALEUVROWDOWN4BOX_NEON
#define HAS_SCALEUVROWDOWN4BOX_16_NEON
#define HAS_SCALEUVROWDOWNEVEN_NEON
#define HAS_SCALEUVROWDOWNEVENBOX_NEON
#define HAS_SCALEROWUP2_LINEAR_NEON
#define HAS_SCALEROWUP2_BILINEAR_NEON
#define HAS_SCALEROWUP2_LINEAR_12_NEON
#define HAS_SCALEROWUP2_BILINEAR_12_NEON
#define HAS_SCALEROWUP2_LINEAR_16_NEON
#define HAS_SCALEROWUP2_BILINEAR_16_NEON
#define HAS_SCALEUVROWUP2_LINEAR_NEON
#define HAS_SCALEUVROWUP2_BILINEAR_NEON
#define HAS_SCALEUVROWUP2_LINEAR_16_NEON
#define HAS_SCALEUVROWUP2_BILINEAR_16_NEON
#endif

// The following are available on AArch64 Neon platforms:
#if !defined(LIBYUV_DISABLE_NEON) && defined(__aarch64__)
#define HAS_SCALEROWDOWN4BOX_NEON_DOTPROD
#define HAS_SCALEUVROWDOWN4BOX_NEON_DOTPROD
#define HAS_SCALEUVROWDOWNEVENBOX_16_NEON
#define HAS_SCALEROWDOWN4BILINEAR_NEON
#define HAS_SCALEROWDOWN4BILINEAR_16_NEON
#define HAS_SCALEUVADDCOLS_NEON
#define HAS_SCALEUVADDCOLS_16_NEON
#endif

// The following are available on AArch64 SVE2 platforms:
#if !defined(LIBYUV_DISABLE_SVE) && defined(__aarch64__)
#define HAS_SCALEADDCOLS1_SVE2
#define HAS_SCALEADDCOLS2_SVE2
#define HAS_SCALEADDCOLS3_SVE2
#define HAS_SCALEADDCOLS4_SVE2
#define HAS_SCALEUVADDCOLS3_SVE2
#endif

// The following are available on AArch64 SME platforms:
#if !defined(LIBYUV_DISABLE_SME) && \
    (defined(CLANG_HAS_SME) || defined(GCC_HAS_SME)) && defined(__aarch64__)
#define HAS_SCALEARGBROWDOWN2_SME
#define HAS_SCALEARGBROWDOWN4BOX_SME
#define HAS_SCALEROWDOWN2_16_SME
#define HAS_SCALEROWDOWN2_SME
#define HAS_SCALEROWDOWN4BOX_SME
#define HAS_SCALEROWDOWN4BOX_16_SME
#define HAS_SCALEUVADDCOLS3_SME
#define HAS_SCALEUVROWDOWN2BOX_SME
#define HAS_SCALEUVROWDOWN4BOX_SME
#define HAS_SCALEUVROWDOWN4BOX_16_SME
#endif

#if !defined(LIBYUV_DISABLE_LSX) && defined(__loongarch_lp64)
#define HAS_SCALEARGBROWDOWN2_LSX
#define HAS_SCALEARGBROWDOWN4BOX_LSX
#define HAS_SCALEARGBROWDOWNEVEN_LSX
#define HAS_SCALEROWDOWN2_LSX
#define HAS_SCALEROWDOWN2_16_LSX
#define HAS_SCALEROWDOWN4_LSX
#define HAS_SCALEROWDOWN4_16_LSX
#define HAS_SCALEROWDOWN38_LSX
#define HAS_SCALEROWDOWN38_16_LSX
#define HAS_SCALEFILTERCOLS_LSX
#define HAS_SCALEFILTERCOLS_16_LSX
#define HAS_SCALEUVFILTERCOLS_LSX
#define HAS_SCALEADDROW_LSX
#define HAS_SCALEADDROW_16_LSX
#define HAS_SCALEARGBCOLS_LSX
#define HAS_SCALEARGBCOLSUP2_LSX
#define HAS_SCALEARGBFILTERCOLS_LSX
#define HAS_SCALEROWDOWN34_LSX
#define HAS_SCALEROWDOWN34_16_LSX
#define HAS_SCALEROWUP2_LINEAR_LSX
#define HAS_SCALEROWUP2_BILINEAR_LSX
#define HAS_SCALEROWUP2_LINEAR_16_LSX
#define HAS_SCALEROWUP2_BILINEAR_16_LSX
#define HAS_SCALEUVROWUP2_LINEAR_LSX
#define HAS_SCALEUVROWUP2_BILINEAR_LSX
#define HAS_SCALEUVROWUP2_LINEAR_16_LSX
#define HAS_SCALEUVROWUP2_BILINEAR_16_LSX
#define HAS_SCALECOLS_LSX
#define HAS_SCALECOLS_16_LSX
#define HAS_SCALECOLSUP2_LSX
#define HAS_SCALECOLSUP2_16_LSX
#define HAS_SCALEUVROWDOWN2BOX_LSX
#define HAS_SCALEUVROWDOWN4BOX_LSX
#define HAS_SCALEUVROWDOWN4BOX_16_LSX
#define HAS_SCALEUVROWDOWNEVEN_LSX
#define HAS_SCALEUVROWDOWNEVENBOX_LSX
#define HAS_SCALEUVROWDOWNEVENBOX_16_LSX
#define HAS_SCALEROWDOWN4BILINEAR_LSX
#define HAS_SCALEROWDOWN4BILINEAR_16_LSX
#define HAS_SCALEUVADDCOLS_LSX
#define HAS_SCALEUVADDCOLS_16_LSX
#define HAS_SCALEUVADDCOLS3_LSX
#define HAS_SCALEADDCOLS1_LSX
#define HAS_SCALEADDCOLS2_LSX
#define HAS_SCALEADDCOLS3_LSX
#define HAS_SCALEADDCOLS4_LSX
#define HAS_SCALEADDCOLS1_16_LSX
#define HAS_SCALEADDCOLS2_16_LSX
#define HAS_SCALEADDCOLS_LARGE_LSX
#define HAS_SCALEADDCOLS_LARGE_16_LSX
#endif

#if !defined(LIBYUV_DISABLE_LASX) && defined(__loongarch_lp64)
#define HAS_SCALEARGBROWDOWN2_LASX
#define HAS_SCALEARGBROWDOWN4BOX_LASX
#define HAS_SCALEARGBROWDOWNEVEN_LASX
#define HAS_SCALEROWDOWN2_LASX
#define HAS_SCALEROWDOWN2_16_LASX
#define HAS_SCALEROWDOWN4_LASX
#define HAS_SCALEROWDOWN4_16_LASX
#define HAS_SCALEROWDOWN38_LASX
#define HAS_SCALEROWDOWN38_16_LASX
#define HAS_SCALEFILTERCOLS_LASX
#define HAS_SCALEFILTERCOLS_16_LASX
#define HAS_SCALEUVFILTERCOLS_LASX
#define HAS_SCALEADDROW_LASX
#define HAS_SCALEADDROW_16_LASX
#define HAS_SCALEARGBCOLS_LASX
#define HAS_SCALEARGBCOLSUP2_LASX
#define HAS_SCALEARGBFILTERCOLS_LASX
#define HAS_SCALEROWDOWN34_LASX
#define HAS_SCALEROWDOWN34_16_LASX
#define HAS_SCALEROWUP2_LINEAR_LASX
#define HAS_SCALEROWUP2_BILINEAR_LASX
#define HAS_SCALEROWUP2_LINEAR_16_LASX
#define HAS_SCALEROWUP2_BILINEAR_16_LASX
#define HAS_SCALEUVROWUP2_LINEAR_LASX
#define HAS_SCALEUVROWUP2_BILINEAR_LASX
#define HAS_SCALEUVROWUP2_LINEAR_16_LASX
#define HAS_SCALEUVROWUP2_BILINEAR_16_LASX
#define HAS_SCALECOLS_LASX
#define HAS_SCALECOLS_16_LASX
#define HAS_SCALECOLSUP2_LASX
#define HAS_SCALECOLSUP2_16_LASX
#define HAS_SCALEUVROWDOWN2BOX_LASX
#define HAS_SCALEUVROWDOWN4BOX_LASX
#define HAS_SCALEUVROWDOWN4BOX_16_LASX
#define HAS_SCALEUVROWDOWNEVEN_LASX
#define HAS_SCALEUVROWDOWNEVENBOX_LASX
#define HAS_SCALEUVROWDOWNEVENBOX_16_LASX
#define HAS_SCALEROWDOWN4BILINEAR_LASX
#define HAS_SCALEROWDOWN4BILINEAR_16_LASX
#define HAS_SCALEUVADDCOLS_LASX
#define HAS_SCALEUVADDCOLS_16_LASX
#define HAS_SCALEUVADDCOLS3_LASX
#define HAS_SCALEADDCOLS1_LASX
#define HAS_SCALEADDCOLS2_LASX
#define HAS_SCALEADDCOLS3_LASX
#define HAS_SCALEADDCOLS4_LASX
#define HAS_SCALEADDCOLS1_16_LASX
#define HAS_SCALEADDCOLS2_16_LASX
#define HAS_SCALEADDCOLS_LARGE_LASX
#define HAS_SCALEADDCOLS_LARGE_16_LASX
#endif

#if !defined(LIBYUV_DISABLE_RVV) && \
    (defined(__riscv_vector) || defined(LIBYUV_RVV))
#define HAS_SCALEARGBROWDOWN2_RVV
#define HAS_SCALEROWDOWN34_0_BOX_RVV
#define HAS_SCALEROWDOWN34_1_BOX_RVV
#define HAS_SCALEROWDOWN38_2_BOX_RVV
#define HAS_SCALEROWDOWN38_3_BOX_RVV
#define HAS_SCALEUVROWUP2_BILINEAR_RVV
#define HAS_SCALEUVROWUP2_LINEAR_RVV
#define HAS_SCALEROWDOWN34_RVV
#define HAS_SCALEROWDOWN38_RVV
#define HAS_SCALEROWUP2_BILINEAR_RVV
#define HAS_SCALEROWUP2_LINEAR_RVV

#define HAS_SCALEARGBROWDOWN2BOX_RVV
#define HAS_SCALEARGBROWDOWN4BOX_RVV
#define HAS_SCALEARGBROWDOWNEVENBOX_RVV
#define HAS_SCALEROWDOWN2BOX_RVV
#define HAS_SCALEROWDOWN2BOX_16_RVV
#define HAS_SCALEADDROW_RVV
#define HAS_SCALEADDROW_16_RVV
#define HAS_SCALEARGBROWDOWNEVEN_RVV
#define HAS_SCALEUVROWDOWNEVEN_RVV
#define HAS_SCALEROWDOWN2_RVV
#define HAS_SCALEROWDOWN2_16_RVV
#define HAS_SCALEROWDOWN4_RVV
#define HAS_SCALEROWDOWN4BOX_RVV
#define HAS_SCALEUVADDCOLS3_RVV
#define HAS_SCALEUVROWDOWN2BOX_RVV
#define HAS_SCALEUVROWDOWN4BOX_RVV
#define HAS_SCALEUVROWDOWN4BOX_16_RVV
#define HAS_SCALEUVROWDOWN4_RVV
#define HAS_SCALEARGBFILTERCOLS_RVV
#define HAS_SCALEFILTERCOLS_RVV
#define HAS_SCALEFILTERCOLS_16_RVV
#define HAS_SCALEUVFILTERCOLS_RVV
#define HAS_SCALEROWDOWN4_16_RVV
#define HAS_SCALEROWDOWN4BOX_16_RVV
#define HAS_SCALEROWDOWN34_16_RVV
#define HAS_SCALEROWDOWN34_0_BOX_16_RVV
#define HAS_SCALEROWDOWN34_1_BOX_16_RVV
#define HAS_SCALEROWDOWN38_16_RVV
#define HAS_SCALEROWDOWN38_2_BOX_16_RVV
#define HAS_SCALEROWDOWN38_3_BOX_16_RVV
#define HAS_SCALEROWUP2_LINEAR_16_RVV
#define HAS_SCALEROWUP2_BILINEAR_16_RVV
#if defined(__riscv_zve64x) || defined(LIBYUV_USE_VLSEG)
#define HAS_SCALEUVROWUP2_LINEAR_16_RVV
#define HAS_SCALEUVROWUP2_BILINEAR_16_RVV
#endif
#define HAS_SCALECOLS_RVV
#define HAS_SCALECOLS_16_RVV
#define HAS_SCALECOLSUP2_RVV
#define HAS_SCALECOLSUP2_16_RVV
#define HAS_SCALEARGBCOLS_RVV
#define HAS_SCALEARGBCOLSUP2_RVV
#define HAS_SCALEADDCOLS1_RVV
#define HAS_SCALEADDCOLS2_RVV
#define HAS_SCALEADDCOLS3_RVV
#define HAS_SCALEADDCOLS4_RVV
#define HAS_SCALEADDCOLS1_16_RVV
#define HAS_SCALEADDCOLS2_16_RVV
#define HAS_SCALEADDCOLS_LARGE_RVV
#define HAS_SCALEADDCOLS_LARGE_16_RVV
#define HAS_SCALEUVROWDOWNEVENBOX_RVV
#define HAS_SCALEUVROWDOWNEVENBOX_16_RVV
#define HAS_SCALEROWDOWN4BILINEAR_RVV
#define HAS_SCALEROWDOWN4BILINEAR_16_RVV
#define HAS_SCALEUVADDCOLS_RVV
#define HAS_SCALEUVADDCOLS_16_RVV
#endif

// The following are available for WebAssembly SIMD128:
#if !defined(LIBYUV_DISABLE_WASMSIMD) && defined(__wasm_simd128__)
#define HAS_SCALEADDROW_WASMSIMD
#define HAS_SCALEADDROW_16_WASMSIMD
#define HAS_SCALEARGBCOLS_WASMSIMD
#define HAS_SCALEARGBCOLSUP2_WASMSIMD
#define HAS_SCALEARGBFILTERCOLS_WASMSIMD
#define HAS_SCALEARGBROWDOWN2_WASMSIMD
#define HAS_SCALEARGBROWDOWN4BOX_WASMSIMD
#define HAS_SCALEARGBROWDOWNEVEN_WASMSIMD
#define HAS_SCALEFILTERCOLS_WASMSIMD
#define HAS_SCALEFILTERCOLS_16_WASMSIMD
#define HAS_SCALEROWDOWN2_WASMSIMD
#define HAS_SCALEROWDOWN2_16_WASMSIMD
#define HAS_SCALEROWDOWN34_WASMSIMD
#define HAS_SCALEROWDOWN38_WASMSIMD
#define HAS_SCALEROWDOWN4_WASMSIMD
#define HAS_SCALEROWUP2_BILINEAR_WASMSIMD
#define HAS_SCALEROWUP2_LINEAR_WASMSIMD
#define HAS_SCALEUVADDCOLS3_WASMSIMD
#define HAS_SCALEUVFILTERCOLS_WASMSIMD
#define HAS_SCALEUVROWDOWN2BOX_WASMSIMD
#define HAS_SCALEUVROWDOWN4BOX_WASMSIMD
#define HAS_SCALEUVROWDOWN4BOX_16_WASMSIMD
#define HAS_SCALEUVROWDOWNEVEN_WASMSIMD
#define HAS_SCALEUVROWDOWNEVENBOX_WASMSIMD
#define HAS_SCALEUVROWDOWNEVENBOX_16_WASMSIMD
#define HAS_SCALEROWDOWN4BILINEAR_WASMSIMD
#define HAS_SCALEROWDOWN4BILINEAR_16_WASMSIMD
#define HAS_SCALEUVADDCOLS_WASMSIMD
#define HAS_SCALEUVADDCOLS_16_WASMSIMD
#define HAS_SCALEUVROWUP2_BILINEAR_WASMSIMD
#define HAS_SCALEUVROWUP2_LINEAR_WASMSIMD
#define HAS_SCALEROWDOWN4_16_WASMSIMD
#define HAS_SCALEROWDOWN34_16_WASMSIMD
#define HAS_SCALEROWDOWN38_16_WASMSIMD
#define HAS_SCALEROWUP2_LINEAR_16_WASMSIMD
#define HAS_SCALEROWUP2_BILINEAR_16_WASMSIMD
#define HAS_SCALEUVROWUP2_LINEAR_16_WASMSIMD
#define HAS_SCALEUVROWUP2_BILINEAR_16_WASMSIMD
#define HAS_SCALECOLS_WASMSIMD
#define HAS_SCALECOLS_16_WASMSIMD
#define HAS_SCALECOLSUP2_WASMSIMD
#define HAS_SCALECOLSUP2_16_WASMSIMD
#define HAS_SCALEADDCOLS1_WASMSIMD
#define HAS_SCALEADDCOLS2_WASMSIMD
#define HAS_SCALEADDCOLS3_WASMSIMD
#define HAS_SCALEADDCOLS4_WASMSIMD
#define HAS_SCALEADDCOLS1_16_WASMSIMD
#define HAS_SCALEADDCOLS2_16_WASMSIMD
#define HAS_SCALEADDCOLS_LARGE_WASMSIMD
#define HAS_SCALEADDCOLS_LARGE_16_WASMSIMD
#endif

// The following are available for WebAssembly Relaxed SIMD:
#if !defined(LIBYUV_DISABLE_RELAXEDSIMD) && defined(__wasm_relaxed_simd__)
#define HAS_SCALEROWDOWN34_RELAXEDSIMD
#define HAS_SCALEROWDOWN38_RELAXEDSIMD
#define HAS_SCALEROWUP2_BILINEAR_RELAXEDSIMD
#define HAS_SCALEROWUP2_LINEAR_RELAXEDSIMD
#define HAS_SCALEUVROWUP2_BILINEAR_RELAXEDSIMD
#define HAS_SCALEUVROWUP2_LINEAR_RELAXEDSIMD
#endif

// The following are available for Hexagon HVX:
#if !defined(LIBYUV_DISABLE_HVX) && defined(__HVX__)
#define HAS_SCALEADDROW_HVX
#define HAS_SCALEADDROW_16_HVX
#define HAS_SCALEARGBFILTERCOLS_HVX
#define HAS_SCALEARGBROWDOWN2_HVX
#define HAS_SCALEARGBROWDOWN4BOX_HVX
#define HAS_SCALEFILTERCOLS_HVX
#define HAS_SCALEFILTERCOLS_16_HVX
#define HAS_SCALEROWDOWN2_16_HVX
#define HAS_SCALEROWDOWN2_HVX
#define HAS_SCALEROWDOWN4_HVX
#define HAS_SCALEUVADDCOLS3_HVX
#define HAS_SCALEUVFILTERCOLS_HVX
#define HAS_SCALEUVROWDOWN2BOX_HVX
#define HAS_SCALEUVROWDOWN4BOX_HVX
#define HAS_SCALEUVROWDOWN4BOX_16_HVX
#define HAS_SCALEROWDOWN4_16_HVX
#define HAS_SCALEROWDOWN34_HVX
#define HAS_SCALEROWDOWN34_16_HVX
#define HAS_SCALEROWDOWN38_HVX
#define HAS_SCALEROWDOWN38_16_HVX
#define HAS_SCALEROWUP2_LINEAR_HVX
#define HAS_SCALEROWUP2_BILINEAR_HVX
#define HAS_SCALEROWUP2_LINEAR_16_HVX
#define HAS_SCALEROWUP2_BILINEAR_16_HVX
#define HAS_SCALEUVROWUP2_LINEAR_HVX
#define HAS_SCALEUVROWUP2_BILINEAR_HVX
#define HAS_SCALEUVROWUP2_LINEAR_16_HVX
#define HAS_SCALEUVROWUP2_BILINEAR_16_HVX
#define HAS_SCALECOLS_HVX
#define HAS_SCALECOLS_16_HVX
#define HAS_SCALECOLSUP2_HVX
#define HAS_SCALECOLSUP2_16_HVX
#define HAS_SCALEARGBROWDOWNEVEN_HVX
#define HAS_SCALEARGBCOLS_HVX
#define HAS_SCALEARGBCOLSUP2_HVX
#define HAS_SCALEUVROWDOWNEVEN_HVX
#define HAS_SCALEUVROWDOWNEVENBOX_HVX
#define HAS_SCALEUVROWDOWNEVENBOX_16_HVX
#define HAS_SCALEROWDOWN4BILINEAR_HVX
#define HAS_SCALEROWDOWN4BILINEAR_16_HVX
#define HAS_SCALEUVADDCOLS_HVX
#define HAS_SCALEUVADDCOLS_16_HVX
#define HAS_SCALEADDCOLS1_HVX
#define HAS_SCALEADDCOLS2_HVX
#define HAS_SCALEADDCOLS3_HVX
#define HAS_SCALEADDCOLS4_HVX
#define HAS_SCALEADDCOLS1_16_HVX
#define HAS_SCALEADDCOLS2_16_HVX
#define HAS_SCALEADDCOLS_LARGE_HVX
#define HAS_SCALEADDCOLS_LARGE_16_HVX
#endif

// Scale ARGB vertically with bilinear interpolation.
void ScalePlaneVertical(int src_height,
                        int dst_width,
                        int dst_height,
                        int src_stride,
                        int dst_stride,
                        const uint8_t* src_argb,
                        uint8_t* dst_argb,
                        int x,
                        int y,
                        int dy,
                        int bpp,
                        enum FilterMode filtering);

void ScalePlaneVertical_16(int src_height,
                           int dst_width,
                           int dst_height,
                           int src_stride,
                           int dst_stride,
                           const uint16_t* src_argb,
                           uint16_t* dst_argb,
                           int x,
                           int y,
                           int dy,
                           int wpp,
                           enum FilterMode filtering);

// Simplify the filtering based on scale factors.
enum FilterMode ScaleFilterReduce(int src_width,
                                  int src_height,
                                  int dst_width,
                                  int dst_height,
                                  enum FilterMode filtering);

// Divide num by div and return as 16.16 fixed point result.
int FixedDiv_C(int num, int div);
int FixedDiv_X86(int num, int div);
// Divide num - 1 by div - 1 and return as 16.16 fixed point result.
int FixedDiv1_C(int num, int div);
int FixedDiv1_X86(int num, int div);
#ifdef HAS_FIXEDDIV_X86
#define FixedDiv FixedDiv_X86
#define FixedDiv1 FixedDiv1_X86
#else
#define FixedDiv FixedDiv_C
#define FixedDiv1 FixedDiv1_C
#endif

// Compute slope values for stepping.
void ScaleSlope(int src_width,
                int src_height,
                int dst_width,
                int dst_height,
                enum FilterMode filtering,
                int* x,
                int* y,
                int* dx,
                int* dy);

void ScaleRowDown2_C(const uint8_t* src_ptr,
                     ptrdiff_t src_stride,
                     uint8_t* dst,
                     int dst_width);
void ScaleRowDown2_16_C(const uint16_t* src_ptr,
                        ptrdiff_t src_stride,
                        uint16_t* dst,
                        int dst_width);
void ScaleRowDown2Box_C(const uint8_t* src_ptr,
                        ptrdiff_t src_stride,
                        uint8_t* dst,
                        int dst_width);
void ScaleRowDown2Box_16_C(const uint16_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint16_t* dst,
                           int dst_width);
void ScaleRowDown4_C(const uint8_t* src_ptr,
                     ptrdiff_t src_stride,
                     uint8_t* dst,
                     int dst_width);
void ScaleRowDown4_16_C(const uint16_t* src_ptr,
                        ptrdiff_t src_stride,
                        uint16_t* dst,
                        int dst_width);
void ScaleRowDown4Box_C(const uint8_t* src_ptr,
                        ptrdiff_t src_stride,
                        uint8_t* dst,
                        int dst_width);
void ScaleRowDown4Box_16_C(const uint16_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint16_t* dst,
                           int dst_width);
void ScaleRowDown34_C(const uint8_t* src_ptr,
                      ptrdiff_t src_stride,
                      uint8_t* dst,
                      int dst_width);
void ScaleRowDown34_16_C(const uint16_t* src_ptr,
                         ptrdiff_t src_stride,
                         uint16_t* dst,
                         int dst_width);
void ScaleRowDown34_0_Box_C(const uint8_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint8_t* d,
                            int dst_width);
void ScaleRowDown34_0_Box_16_C(const uint16_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint16_t* d,
                               int dst_width);
void ScaleRowDown34_1_Box_C(const uint8_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint8_t* d,
                            int dst_width);
void ScaleRowDown34_1_Box_16_C(const uint16_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint16_t* d,
                               int dst_width);

void ScaleRowUp2_Linear_C(const uint8_t* src_ptr,
                          uint8_t* dst_ptr,
                          int dst_width);
void ScaleRowUp2_Bilinear_C(const uint8_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint8_t* dst_ptr,
                            ptrdiff_t dst_stride,
                            int dst_width);
void ScaleRowUp2_Linear_16_C(const uint16_t* src_ptr,
                             uint16_t* dst_ptr,
                             int dst_width);
void ScaleRowUp2_Bilinear_16_C(const uint16_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint16_t* dst_ptr,
                               ptrdiff_t dst_stride,
                               int dst_width);
void ScaleRowUp2_Linear_Any_C(const uint8_t* src_ptr,
                              uint8_t* dst_ptr,
                              int dst_width);
void ScaleRowUp2_Bilinear_Any_C(const uint8_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint8_t* dst_ptr,
                                ptrdiff_t dst_stride,
                                int dst_width);
void ScaleRowUp2_Linear_16_Any_C(const uint16_t* src_ptr,
                                 uint16_t* dst_ptr,
                                 int dst_width);
void ScaleRowUp2_Bilinear_16_Any_C(const uint16_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint16_t* dst_ptr,
                                   ptrdiff_t dst_stride,
                                   int dst_width);

void ScaleCols_C(uint8_t* dst_ptr,
                 const uint8_t* src_ptr,
                 int dst_width,
                 int x,
                 int dx);
void ScaleCols_16_C(uint16_t* dst_ptr,
                    const uint16_t* src_ptr,
                    int dst_width,
                    int x,
                    int dx);
void ScaleColsUp2_C(uint8_t* dst_ptr,
                    const uint8_t* src_ptr,
                    int dst_width,
                    int,
                    int);
void ScaleColsUp2_16_C(uint16_t* dst_ptr,
                       const uint16_t* src_ptr,
                       int dst_width,
                       int,
                       int);
void ScaleFilterCols_C(uint8_t* dst_ptr,
                       const uint8_t* src_ptr,
                       int dst_width,
                       int x,
                       int dx);
void ScaleFilterCols_16_C(uint16_t* dst_ptr,
                          const uint16_t* src_ptr,
                          int dst_width,
                          int x,
                          int dx);
void ScaleRowDown38_C(const uint8_t* src_ptr,
                      ptrdiff_t src_stride,
                      uint8_t* dst,
                      int dst_width);
void ScaleRowDown38_16_C(const uint16_t* src_ptr,
                         ptrdiff_t src_stride,
                         uint16_t* dst,
                         int dst_width);
void ScaleRowDown38_3_Box_C(const uint8_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint8_t* dst_ptr,
                            int dst_width);
void ScaleRowDown38_3_Box_16_C(const uint16_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint16_t* dst_ptr,
                               int dst_width);
void ScaleRowDown38_2_Box_C(const uint8_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint8_t* dst_ptr,
                            int dst_width);
void ScaleRowDown38_2_Box_16_C(const uint16_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint16_t* dst_ptr,
                               int dst_width);
void ScaleAddRow_C(const uint8_t* src_ptr, uint16_t* dst_ptr, int src_width);
void ScaleAddRow_16_C(const uint16_t* src_ptr,
                      uint32_t* dst_ptr,
                      int src_width);
// Box filter helpers for boxes of more than 256 source pixels, which can
// overflow the 16 bit row sums and lose precision in the 16.16 reciprocal
// used by the ScaleAddCols functions.
int ScaleBoxIsLarge(int dx, int dy);
void ScaleAddRows_Large_C(const uint8_t* src_ptr,
                          ptrdiff_t src_stride,
                          int boxheight,
                          int src_width,
                          uint16_t* row16,
                          uint32_t* row32,
                          void (*ScaleAddRow)(const uint8_t* src_ptr,
                                              uint16_t* dst_ptr,
                                              int src_width));
void ScaleAddCols1_C(int dst_width,
                     int boxheight,
                     int x,
                     int dx,
                     const uint16_t* src_ptr,
                     uint8_t* dst_ptr);
void ScaleAddCols2_C(int dst_width,
                     int boxheight,
                     int x,
                     int dx,
                     const uint16_t* src_ptr,
                     uint8_t* dst_ptr);
void ScaleAddCols3_C(int dst_width,
                     int scaleval,
                     const uint16_t* src_ptr,
                     uint8_t* dst_ptr);
void ScaleAddCols4_C(int dst_width,
                     int scaleval,
                     const uint16_t* src_ptr,
                     uint8_t* dst_ptr);
void ScaleAddCols_Large_C(int dst_width,
                          int boxheight,
                          int x,
                          int dx,
                          int channels,
                          const uint32_t* src_ptr,
                          uint8_t* dst_ptr);

void ScaleAddCols1_16_C(int dst_width,
                        int boxheight,
                        int x,
                        int dx,
                        const uint32_t* src_ptr,
                        uint16_t* dst_ptr);
void ScaleAddCols2_16_C(int dst_width,
                        int boxheight,
                        int x,
                        int dx,
                        const uint32_t* src_ptr,
                        uint16_t* dst_ptr);
void ScaleAddCols_Large_16_C(int dst_width,
                             int boxheight,
                             int x,
                             int dx,
                             int channels,
                             const uint32_t* src_ptr,
                             uint16_t* dst_ptr);
void ScaleARGBRowDown2_C(const uint8_t* src_argb,
                         ptrdiff_t src_stride,
                         uint8_t* dst_argb,
                         int dst_width);
void ScaleARGBRowDown2Box_C(const uint8_t* src_argb,
                            ptrdiff_t src_stride,
                            uint8_t* dst_argb,
                            int dst_width);
void ScaleARGBRowDown4Box_C(const uint8_t* src_argb,
                            ptrdiff_t src_stride,
                            uint8_t* dst_argb,
                            int dst_width);
void ScaleARGBRowDownEven_C(const uint8_t* src_argb,
                            ptrdiff_t src_stride,
                            int src_stepx,
                            uint8_t* dst_argb,
                            int dst_width);
void ScaleARGBRowDownEvenBox_C(const uint8_t* src_argb,
                               ptrdiff_t src_stride,
                               int src_stepx,
                               uint8_t* dst_argb,
                               int dst_width);
void ScaleARGBCols_C(uint8_t* dst_argb,
                     const uint8_t* src_argb,
                     int dst_width,
                     int x,
                     int dx);
void ScaleARGBColsUp2_C(uint8_t* dst_argb,
                        const uint8_t* src_argb,
                        int dst_width,
                        int,
                        int);
void ScaleARGBFilterCols_C(uint8_t* dst_argb,
                           const uint8_t* src_argb,
                           int dst_width,
                           int x,
                           int dx);
void ScaleUVRowDown2_C(const uint8_t* src_uv,
                       ptrdiff_t src_stride,
                       uint8_t* dst_uv,
                       int dst_width);
void ScaleUVRowDown2Box_C(const uint8_t* src_uv,
                          ptrdiff_t src_stride,
                          uint8_t* dst_uv,
                          int dst_width);
void ScaleUVRowDown2Box_16_C(const uint16_t* src_uv,
                             ptrdiff_t src_stride,
                             uint16_t* dst_uv,
                             int dst_width);
void ScaleUVRowDown4Box_C(const uint8_t* src_uv,
                          ptrdiff_t src_stride,
                          uint8_t* dst_uv,
                          int dst_width);
void ScaleUVRowDown4Box_16_C(const uint16_t* src_uv,
                             ptrdiff_t src_stride,
                             uint16_t* dst_uv,
                             int dst_width);
void ScaleUVRowDownEven_C(const uint8_t* src_uv,
                          ptrdiff_t src_stride,
                          int src_stepx,
                          uint8_t* dst_uv,
                          int dst_width);
void ScaleUVRowDownEvenBox_C(const uint8_t* src_uv,
                             ptrdiff_t src_stride,
                             int src_stepx,
                             uint8_t* dst_uv,
                             int dst_width);

void ScaleUVRowUp2_Linear_C(const uint8_t* src_ptr,
                            uint8_t* dst_ptr,
                            int dst_width);
void ScaleUVRowUp2_Bilinear_C(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* dst_ptr,
                              ptrdiff_t dst_stride,
                              int dst_width);
void ScaleUVRowUp2_Linear_Any_C(const uint8_t* src_ptr,
                                uint8_t* dst_ptr,
                                int dst_width);
void ScaleUVRowUp2_Bilinear_Any_C(const uint8_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint8_t* dst_ptr,
                                  ptrdiff_t dst_stride,
                                  int dst_width);
void ScaleUVRowUp2_Linear_16_C(const uint16_t* src_ptr,
                               uint16_t* dst_ptr,
                               int dst_width);
void ScaleUVRowUp2_Bilinear_16_C(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* dst_ptr,
                                 ptrdiff_t dst_stride,
                                 int dst_width);
void ScaleUVRowUp2_Linear_16_Any_C(const uint16_t* src_ptr,
                                   uint16_t* dst_ptr,
                                   int dst_width);
void ScaleUVRowUp2_Bilinear_16_Any_C(const uint16_t* src_ptr,
                                     ptrdiff_t src_stride,
                                     uint16_t* dst_ptr,
                                     ptrdiff_t dst_stride,
                                     int dst_width);

void ScaleUVCols_C(uint8_t* dst_uv,
                   const uint8_t* src_uv,
                   int dst_width,
                   int x,
                   int dx);
void ScaleUVColsUp2_C(uint8_t* dst_uv,
                      const uint8_t* src_uv,
                      int dst_width,
                      int,
                      int);
void ScaleUVFilterCols_C(uint8_t* dst_uv,
                         const uint8_t* src_uv,
                         int dst_width,
                         int x,
                         int dx);
void ScaleUVAddCols3_C(int dst_width,
                       int scaleval,
                       const uint16_t* src_uv,
                       uint8_t* dst_uv);

// Specialized scalers for x86.
void ScaleRowDown2_SSSE3(const uint8_t* src_ptr,
                         ptrdiff_t src_stride,
                         uint8_t* dst_ptr,
                         int dst_width);
void ScaleRowDown2Box_SSSE3(const uint8_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint8_t* dst_ptr,
                            int dst_width);
void ScaleRowDown2_16_SSE2(const uint16_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint16_t* dst_ptr,
                           int dst_width);
void ScaleRowDown2Box_16_SSE2(const uint16_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint16_t* dst_ptr,
                              int dst_width);
void ScaleRowDown2_AVX2(const uint8_t* src_ptr,
                        ptrdiff_t src_stride,
                        uint8_t* dst_ptr,
                        int dst_width);
void ScaleRowDown2Box_AVX2(const uint8_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint8_t* dst_ptr,
                           int dst_width);
void ScaleRowDown2_16_AVX2(const uint16_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint16_t* dst_ptr,
                           int dst_width);
void ScaleRowDown2Box_16_AVX2(const uint16_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint16_t* dst_ptr,
                              int dst_width);
void ScaleRowDown2_AVX512BW(const uint8_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint8_t* dst_ptr,
                            int dst_width);
void ScaleRowDown2Box_AVX512BW(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width);
void ScaleRowDown2_16_AVX512BW(const uint16_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint16_t* dst_ptr,
                               int dst_width);
void ScaleRowDown2Box_16_AVX512BW(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width);
void ScaleRowDown4_SSSE3(const uint8_t* src_ptr,
                         ptrdiff_t src_stride,
                         uint8_t* dst_ptr,
                         int dst_width);
void ScaleRowDown4Box_SSSE3(const uint8_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint8_t* dst_ptr,
                            int dst_width);
void ScaleRowDown4_AVX2(const uint8_t* src_ptr,
                        ptrdiff_t src_stride,
                        uint8_t* dst_ptr,
                        int dst_width);
void ScaleRowDown4Box_AVX2(const uint8_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint8_t* dst_ptr,
                           int dst_width);
void ScaleRowDown4_16_AVX2(const uint16_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint16_t* dst_ptr,
                           int dst_width);
void ScaleRowDown4Box_16_AVX2(const uint16_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint16_t* dst_ptr,
                              int dst_width);

void ScaleRowDown34_AVX2(const uint8_t* src_ptr,
                         ptrdiff_t src_stride,
                         uint8_t* dst_ptr,
                         int dst_width);
void ScaleRowDown34_1_Box_AVX2(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width);
void ScaleRowDown34_0_Box_AVX2(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width);
void ScaleRowDown34_16_AVX2(const uint16_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint16_t* dst_ptr,
                            int dst_width);
void ScaleRowDown34_1_Box_16_AVX2(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width);
void ScaleRowDown34_0_Box_16_AVX2(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width);
void ScaleRowDown38_AVX2(const uint8_t* src_ptr,
                         ptrdiff_t src_stride,
                         uint8_t* dst_ptr,
                         int dst_width);
void ScaleRowDown38_3_Box_AVX2(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width);
void ScaleRowDown38_2_Box_AVX2(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width);
void ScaleRowDown38_16_AVX2(const uint16_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint16_t* dst_ptr,
                            int dst_width);
void ScaleRowDown38_3_Box_16_AVX2(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width);
void ScaleRowDown38_2_Box_16_AVX2(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width);

void ScaleRowUp2_Linear_SSE2(const uint8_t* src_ptr,
                             uint8_t* dst_ptr,
                             int dst_width);
void ScaleRowUp2_Bilinear_SSE2(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               ptrdiff_t dst_stride,
                               int dst_width);
void ScaleRowUp2_Linear_12_SSSE3(const uint16_t* src_ptr,
                                 uint16_t* dst_ptr,
                                 int dst_width);
void ScaleRowUp2_Bilinear_12_SSSE3(const uint16_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint16_t* dst_ptr,
                                   ptrdiff_t dst_stride,
                                   int dst_width);
void ScaleRowUp2_Linear_16_SSE2(const uint16_t* src_ptr,
                                uint16_t* dst_ptr,
                                int dst_width);
void ScaleRowUp2_Bilinear_16_SSE2(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  ptrdiff_t dst_stride,
                                  int dst_width);
void ScaleRowUp2_Linear_SSSE3(const uint8_t* src_ptr,
                              uint8_t* dst_ptr,
                              int dst_width);
void ScaleRowUp2_Bilinear_SSSE3(const uint8_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint8_t* dst_ptr,
                                ptrdiff_t dst_stride,
                                int dst_width);
void ScaleRowUp2_Linear_AVX2(const uint8_t* src_ptr,
                             uint8_t* dst_ptr,
                             int dst_width);
void ScaleRowUp2_Bilinear_AVX2(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               ptrdiff_t dst_stride,
                               int dst_width);
void ScaleRowUp2_Linear_12_AVX2(const uint16_t* src_ptr,
                                uint16_t* dst_ptr,
                                int dst_width);
void ScaleRowUp2_Bilinear_12_AVX2(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  ptrdiff_t dst_stride,
                                  int dst_width);
void ScaleRowUp2_Linear_16_AVX2(const uint16_t* src_ptr,
                                uint16_t* dst_ptr,
                                int dst_width);
void ScaleRowUp2_Bilinear_16_AVX2(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  ptrdiff_t dst_stride,
                                  int dst_width);
void ScaleRowUp2_Linear_Any_SSE2(const uint8_t* src_ptr,
                                 uint8_t* dst_ptr,
                                 int dst_width);
void ScaleRowUp2_Bilinear_Any_SSE2(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   ptrdiff_t dst_stride,
                                   int dst_width);
void ScaleRowUp2_Linear_12_Any_SSSE3(const uint16_t* src_ptr,
                                     uint16_t* dst_ptr,
                                     int dst_width);
void ScaleRowUp2_Bilinear_12_Any_SSSE3(const uint16_t* src_ptr,
                                       ptrdiff_t src_stride,
                                       uint16_t* dst_ptr,
                                       ptrdiff_t dst_stride,
                                       int dst_width);
void ScaleRowUp2_Linear_16_Any_SSE2(const uint16_t* src_ptr,
                                    uint16_t* dst_ptr,
                                    int dst_width);
void ScaleRowUp2_Bilinear_16_Any_SSE2(const uint16_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint16_t* dst_ptr,
                                      ptrdiff_t dst_stride,
                                      int dst_width);
void ScaleRowUp2_Linear_Any_SSSE3(const uint8_t* src_ptr,
                                  uint8_t* dst_ptr,
                                  int dst_width);
void ScaleRowUp2_Bilinear_Any_SSSE3(const uint8_t* src_ptr,
                                    ptrdiff_t src_stride,
                                    uint8_t* dst_ptr,
                                    ptrdiff_t dst_stride,
                                    int dst_width);
void ScaleRowUp2_Linear_Any_AVX2(const uint8_t* src_ptr,
                                 uint8_t* dst_ptr,
                                 int dst_width);
void ScaleRowUp2_Bilinear_Any_AVX2(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   ptrdiff_t dst_stride,
                                   int dst_width);
void ScaleRowUp2_Linear_12_Any_AVX2(const uint16_t* src_ptr,
                                    uint16_t* dst_ptr,
                                    int dst_width);
void ScaleRowUp2_Bilinear_12_Any_AVX2(const uint16_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint16_t* dst_ptr,
                                      ptrdiff_t dst_stride,
                                      int dst_width);
void ScaleRowUp2_Linear_16_Any_AVX2(const uint16_t* src_ptr,
                                    uint16_t* dst_ptr,
                                    int dst_width);
void ScaleRowUp2_Bilinear_16_Any_AVX2(const uint16_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint16_t* dst_ptr,
                                      ptrdiff_t dst_stride,
                                      int dst_width);

void ScaleRowDown2_Any_SSSE3(const uint8_t* src_ptr,
                             ptrdiff_t src_stride,
                             uint8_t* dst_ptr,
                             int dst_width);
void ScaleRowDown2Box_Any_SSSE3(const uint8_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint8_t* dst_ptr,
                                int dst_width);
void ScaleRowDown2_16_Any_SSE2(const uint16_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint16_t* dst_ptr,
                               int dst_width);
void ScaleRowDown2Box_16_Any_SSE2(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width);
void ScaleRowDown2_Any_AVX2(const uint8_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint8_t* dst_ptr,
                            int dst_width);
void ScaleRowDown2Box_Any_AVX2(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width);
void ScaleRowDown2_16_Any_AVX2(const uint16_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint16_t* dst_ptr,
                               int dst_width);
void ScaleRowDown2Box_16_Any_AVX2(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width);
void ScaleRowDown4_Any_SSSE3(const uint8_t* src_ptr,
                             ptrdiff_t src_stride,
                             uint8_t* dst_ptr,
                             int dst_width);
void ScaleRowDown4Box_Any_SSSE3(const uint8_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint8_t* dst_ptr,
                                int dst_width);
void ScaleRowDown4_Any_AVX2(const uint8_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint8_t* dst_ptr,
                            int dst_width);
void ScaleRowDown4Box_Any_AVX2(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width);
void ScaleRowDown4_16_Any_AVX2(const uint16_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint16_t* dst_ptr,
                               int dst_width);
void ScaleRowDown4Box_16_Any_AVX2(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width);

void ScaleRowDown34_Any_AVX2(const uint8_t* src_ptr,
                             ptrdiff_t src_stride,
                             uint8_t* dst_ptr,
                             int dst_width);
void ScaleRowDown34_1_Box_Any_AVX2(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   int dst_width);
void ScaleRowDown34_0_Box_Any_AVX2(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   int dst_width);
void ScaleRowDown34_16_Any_AVX2(const uint16_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint16_t* dst_ptr,
                                int dst_width);
void ScaleRowDown34_1_Box_16_Any_AVX2(const uint16_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint16_t* dst_ptr,
                                      int dst_width);
void ScaleRowDown34_0_Box_16_Any_AVX2(const uint16_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint16_t* dst_ptr,
                                      int dst_width);
void ScaleRowDown38_Any_AVX2(const uint8_t* src_ptr,
                             ptrdiff_t src_stride,
                             uint8_t* dst_ptr,
                             int dst_width);
void ScaleRowDown38_3_Box_Any_AVX2(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   int dst_width);
void ScaleRowDown38_2_Box_Any_AVX2(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   int dst_width);
void ScaleRowDown38_16_Any_AVX2(const uint16_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint16_t* dst_ptr,
                                int dst_width);
void ScaleRowDown38_3_Box_16_Any_AVX2(const uint16_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint16_t* dst_ptr,
                                      int dst_width);
void ScaleRowDown38_2_Box_16_Any_AVX2(const uint16_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint16_t* dst_ptr,
                                      int dst_width);

void ScaleAddRow_SSE2(const uint8_t* src_ptr, uint16_t* dst_ptr, int src_width);
void ScaleAddRow_AVX2(const uint8_t* src_ptr, uint16_t* dst_ptr, int src_width);
void ScaleAddRow_AVX512BW(const uint8_t* src_ptr,
                          uint16_t* dst_ptr,
                          int src_width);
void ScaleAddRow_Any_SSE2(const uint8_t* src_ptr,
                          uint16_t* dst_ptr,
                          int src_width);
void ScaleAddRow_Any_AVX2(const uint8_t* src_ptr,
                          uint16_t* dst_ptr,
                          int src_width);
void ScaleAddRow_16_SSE2(const uint16_t* src_ptr,
                         uint32_t* dst_ptr,
                         int src_width);
void ScaleAddRow_16_AVX2(const uint16_t* src_ptr,
                         uint32_t* dst_ptr,
                         int src_width);
void ScaleAddRow_16_AVX512BW(const uint16_t* src_ptr,
                             uint32_t* dst_ptr,
                             int src_width);
void ScaleAddRow_16_Any_SSE2(const uint16_t* src_ptr,
                             uint32_t* dst_ptr,
                             int src_width);
void ScaleAddRow_16_Any_AVX2(const uint16_t* src_ptr,
                             uint32_t* dst_ptr,
                             int src_width);
void ScaleAddCols1_AVX2(int dst_width,
                        int boxheight,
                        int x,
                        int dx,
                        const uint16_t* src_ptr,
                        uint8_t* dst_ptr);
void ScaleAddCols2_AVX2(int dst_width,
                        int boxheight,
                        int x,
                        int dx,
                        const uint16_t* src_ptr,
                        uint8_t* dst_ptr);
void ScaleAddCols_Large_AVX2(int dst_width,
                             int boxheight,
                             int x,
                             int dx,
                             int channels,
                             const uint32_t* src_ptr,
                             uint8_t* dst_ptr);
void ScaleAddCols1_16_AVX2(int dst_width,
                           int boxheight,
                           int x,
                           int dx,
                           const uint32_t* src_ptr,
                           uint16_t* dst_ptr);
void ScaleAddCols2_16_AVX2(int dst_width,
                           int boxheight,
                           int x,
                           int dx,
                           const uint32_t* src_ptr,
                           uint16_t* dst_ptr);
void ScaleAddCols_Large_16_AVX2(int dst_width,
                                int boxheight,
                                int x,
                                int dx,
                                int channels,
                                const uint32_t* src_ptr,
                                uint16_t* dst_ptr);
void ScaleAddCols1_AVX512BW(int dst_width,
                            int boxheight,
                            int x,
                            int dx,
                            const uint16_t* src_ptr,
                            uint8_t* dst_ptr);
void ScaleAddCols2_AVX512BW(int dst_width,
                            int boxheight,
                            int x,
                            int dx,
                            const uint16_t* src_ptr,
                            uint8_t* dst_ptr);

void ScaleFilterCols_AVX2(uint8_t* dst_ptr,
                          const uint8_t* src_ptr,
                          int dst_width,
                          int x,
                          int dx);
void ScaleFilterCols_AVX512BW(uint8_t* dst_ptr,
                              const uint8_t* src_ptr,
                              int dst_width,
                              int x,
                              int dx);
void ScaleFilterCols_AVX512VBMI(uint8_t* dst_ptr,
                                const uint8_t* src_ptr,
                                int dst_width,
                                int x,
                                int dx);
void ScaleFilterCols_16_SSE2(uint16_t* dst_ptr,
                             const uint16_t* src_ptr,
                             int dst_width,
                             int x,
                             int dx);
void ScaleFilterCols_16_AVX2(uint16_t* dst_ptr,
                             const uint16_t* src_ptr,
                             int dst_width,
                             int x,
                             int dx);
void ScaleFilterCols_16_AVX512BW(uint16_t* dst_ptr,
                                 const uint16_t* src_ptr,
                                 int dst_width,
                                 int x,
                                 int dx);
void ScaleUVFilterCols_AVX2(uint8_t* dst_uv,
                            const uint8_t* src_uv,
                            int dst_width,
                            int x,
                            int dx);
void ScaleUVFilterCols_AVX512BW(uint8_t* dst_uv,
                                const uint8_t* src_uv,
                                int dst_width,
                                int x,
                                int dx);
void ScaleCols_AVX2(uint8_t* dst_ptr,
                    const uint8_t* src_ptr,
                    int dst_width,
                    int x,
                    int dx);
void ScaleCols_16_AVX2(uint16_t* dst_ptr,
                       const uint16_t* src_ptr,
                       int dst_width,
                       int x,
                       int dx);
void ScaleColsUp2_AVX2(uint8_t* dst_ptr,
                       const uint8_t* src_ptr,
                       int dst_width,
                       int x,
                       int dx);
void ScaleColsUp2_16_AVX2(uint16_t* dst_ptr,
                          const uint16_t* src_ptr,
                          int dst_width,
                          int x,
                          int dx);

// ARGB Column functions
void ScaleARGBCols_AVX2(uint8_t* dst_argb,
                        const uint8_t* src_argb,
                        int dst_width,
                        int x,
                        int dx);
void ScaleARGBFilterCols_AVX2(uint8_t* dst_argb,
                              const uint8_t* src_argb,
                              int dst_width,
                              int x,
                              int dx);
void ScaleARGBFilterCols_AVX512BW(uint8_t* dst_argb,
                                  const uint8_t* src_argb,
                                  int dst_width,
                                  int x,
                                  int dx);
void ScaleARGBColsUp2_AVX2(uint8_t* dst_argb,
                           const uint8_t* src_argb,
                           int dst_width,
                           int x,
                           int dx);
void ScaleARGBFilterCols_NEON(uint8_t* dst_argb,
                              const uint8_t* src_argb,
                              int dst_width,
                              int x,
                              int dx);
void ScaleARGBCols_NEON(uint8_t* dst_argb,
                        const uint8_t* src_argb,
                        int dst_width,
                        int x,
                        int dx);
void ScaleARGBCols_Any_NEON(uint8_t* dst_ptr,
                            const uint8_t* src_ptr,
                            int dst_width,
                            int x,
                            int dx);
void ScaleFilterCols_RVV(uint8_t* dst_ptr,
                         const uint8_t* src_ptr,
                         int dst_width,
                         int x,
                         int dx);
void ScaleFilterCols_16_RVV(uint16_t* dst_ptr,
                            const uint16_t* src_ptr,
                            int dst_width,
                            int x,
                            int dx);
void ScaleARGBFilterCols_RVV(uint8_t* dst_argb,
                             const uint8_t* src_argb,
                             int dst_width,
                             int x,
                             int dx);
void ScaleUVFilterCols_RVV(uint8_t* dst_uv,
                           const uint8_t* src_uv,
                           int dst_width,
                           int x,
                           int dx);

// ARGB Row functions
void ScaleARGBRowDown2_AVX2(const uint8_t* src_argb,
                            ptrdiff_t src_stride,
                            uint8_t* dst_argb,
                            int dst_width);
void ScaleARGBRowDown2Box_AVX2(const uint8_t* src_argb,
                               ptrdiff_t src_stride,
                               uint8_t* dst_argb,
                               int dst_width);
void ScaleARGBRowDown2_AVX512BW(const uint8_t* src_argb,
                                ptrdiff_t src_stride,
                                uint8_t* dst_argb,
                                int dst_width);
void ScaleARGBRowDown2Box_AVX512BW(const uint8_t* src_argb,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_argb,
                                   int dst_width);
void ScaleARGBRowDown2_NEON(const uint8_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint8_t* dst,
                            int dst_width);
void ScaleARGBRowDown2_SME(const uint8_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint8_t* dst,
                           int dst_width);
void ScaleARGBRowDown2Box_NEON(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst,
                               int dst_width);
void ScaleARGBRowDown2Box_SME(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* dst,
                              int dst_width);
void ScaleARGBRowDown2_RVV(const uint8_t* src_argb,
                           ptrdiff_t src_stride,
                           uint8_t* dst_argb,
                           int dst_width);
void ScaleARGBRowDown2Box_RVV(const uint8_t* src_argb,
                              ptrdiff_t src_stride,
                              uint8_t* dst_argb,
                              int dst_width);
void ScaleARGBRowDown2_LSX(const uint8_t* src_argb,
                           ptrdiff_t src_stride,
                           uint8_t* dst_argb,
                           int dst_width);
void ScaleARGBRowDown2Box_LSX(const uint8_t* src_argb,
                              ptrdiff_t src_stride,
                              uint8_t* dst_argb,
                              int dst_width);
void ScaleARGBRowDown2_LASX(const uint8_t* src_argb,
                            ptrdiff_t src_stride,
                            uint8_t* dst_argb,
                            int dst_width);
void ScaleARGBRowDown2Box_LASX(const uint8_t* src_argb,
                               ptrdiff_t src_stride,
                               uint8_t* dst_argb,
                               int dst_width);
void ScaleARGBRowDown2_Any_AVX2(const uint8_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint8_t* dst_ptr,
                                int dst_width);
void ScaleARGBRowDown2Box_Any_AVX2(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   int dst_width);
void ScaleARGBRowDown2_Any_NEON(const uint8_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint8_t* dst_ptr,
                                int dst_width);
void ScaleARGBRowDown2Box_Any_NEON(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   int dst_width);
void ScaleARGBRowDown2_Any_LSX(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width);
void ScaleARGBRowDown2Box_Any_LSX(const uint8_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint8_t* dst_ptr,
                                  int dst_width);
void ScaleARGBRowDown2_Any_LASX(const uint8_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint8_t* dst_ptr,
                                int dst_width);
void ScaleARGBRowDown2Box_Any_LASX(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   int dst_width);
void ScaleARGBRowDownEven_AVX2(const uint8_t* src_argb,
                               ptrdiff_t src_stride,
                               int src_stepx,
                               uint8_t* dst_argb,
                               int dst_width);
void ScaleARGBRowDownEvenBox_AVX2(const uint8_t* src_argb,
                                  ptrdiff_t src_stride,
                                  int src_stepx,
                                  uint8_t* dst_argb,
                                  int dst_width);
void ScaleARGBRowDownEven_NEON(const uint8_t* src_argb,
                               ptrdiff_t src_stride,
                               int src_stepx,
                               uint8_t* dst_argb,
                               int dst_width);
void ScaleARGBRowDownEvenBox_NEON(const uint8_t* src_argb,
                                  ptrdiff_t src_stride,
                                  int src_stepx,
                                  uint8_t* dst_argb,
                                  int dst_width);
void ScaleARGBRowDownEven_LSX(const uint8_t* src_argb,
                              ptrdiff_t src_stride,
                              int32_t src_stepx,
                              uint8_t* dst_argb,
                              int dst_width);
void ScaleARGBRowDownEvenBox_LSX(const uint8_t* src_argb,
                                 ptrdiff_t src_stride,
                                 int src_stepx,
                                 uint8_t* dst_argb,
                                 int dst_width);
void ScaleARGBRowDownEven_LASX(const uint8_t* src_argb,
                               ptrdiff_t src_stride,
                               int32_t src_stepx,
                               uint8_t* dst_argb,
                               int dst_width);
void ScaleARGBRowDownEvenBox_LASX(const uint8_t* src_argb,
                                  ptrdiff_t src_stride,
                                  int src_stepx,
                                  uint8_t* dst_argb,
                                  int dst_width);
void ScaleARGBRowDownEven_RVV(const uint8_t* src_argb,
                              ptrdiff_t src_stride,
                              int src_stepx,
                              uint8_t* dst_argb,
                              int dst_width);
void ScaleARGBRowDownEvenBox_RVV(const uint8_t* src_argb,
                                 ptrdiff_t src_stride,
                                 int src_stepx,
                                 uint8_t* dst_argb,
                                 int dst_width);
void ScaleARGBRowDownEven_Any_AVX2(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   int src_stepx,
                                   uint8_t* dst_ptr,
                                   int dst_width);
void ScaleARGBRowDownEvenBox_Any_AVX2(const uint8_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      int src_stepx,
                                      uint8_t* dst_ptr,
                                      int dst_width);
void ScaleARGBRowDownEven_Any_NEON(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   int src_stepx,
                                   uint8_t* dst_ptr,
                                   int dst_width);
void ScaleARGBRowDownEvenBox_Any_NEON(const uint8_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      int src_stepx,
                                      uint8_t* dst_ptr,
                                      int dst_width);
void ScaleARGBRowDownEven_Any_LSX(const uint8_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  int32_t src_stepx,
                                  uint8_t* dst_ptr,
                                  int dst_width);
void ScaleARGBRowDownEvenBox_Any_LSX(const uint8_t* src_ptr,
                                     ptrdiff_t src_stride,
                                     int src_stepx,
                                     uint8_t* dst_ptr,
                                     int dst_width);
void ScaleARGBRowDownEven_Any_LASX(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   int32_t src_stepx,
                                   uint8_t* dst_ptr,
                                   int dst_width);
void ScaleARGBRowDownEvenBox_Any_LASX(const uint8_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      int src_stepx,
                                      uint8_t* dst_ptr,
                                      int dst_width);

// UV Row functions
void ScaleUVRowDown2Box_AVX2(const uint8_t* src_ptr,
                             ptrdiff_t src_stride,
                             uint8_t* dst_uv,
                             int dst_width);
void ScaleUVRowDown2Box_NEON(const uint8_t* src_ptr,
                             ptrdiff_t src_stride,
                             uint8_t* dst,
                             int dst_width);
void ScaleUVRowDown2Box_SME(const uint8_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint8_t* dst,
                            int dst_width);
void ScaleUVRowDown2Box_RVV(const uint8_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint8_t* dst,
                            int dst_width);
void ScaleUVRowDown2Box_Any_AVX2(const uint8_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint8_t* dst_ptr,
                                 int dst_width);
void ScaleUVRowDown2Box_Any_NEON(const uint8_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint8_t* dst_ptr,
                                 int dst_width);
void ScaleUVRowDownEven_AVX2(const uint8_t* src_ptr,
                             ptrdiff_t src_stride,
                             int src_stepx,
                             uint8_t* dst_uv,
                             int dst_width);
void ScaleUVRowDownEven_NEON(const uint8_t* src_ptr,
                             ptrdiff_t src_stride,
                             int src_stepx,
                             uint8_t* dst_uv,
                             int dst_width);
void ScaleUVRowDown4_RVV(const uint8_t* src_ptr,
                         ptrdiff_t src_stride,
                         int src_stepx,
                         uint8_t* dst_uv,
                         int dst_width);
void ScaleUVRowDownEven_RVV(const uint8_t* src_ptr,
                            ptrdiff_t src_stride,
                            int src_stepx,
                            uint8_t* dst_uv,
                            int dst_width);
void ScaleUVRowDownEven_Any_AVX2(const uint8_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 int src_stepx,
                                 uint8_t* dst_ptr,
                                 int dst_width);
void ScaleUVRowDownEvenBox_AVX2(const uint8_t* src_uv,
                                ptrdiff_t src_stride,
                                int src_stepx,
                                uint8_t* dst_uv,
                                int dst_width);
void ScaleUVRowDownEvenBox_Any_AVX2(const uint8_t* src_ptr,
                                    ptrdiff_t src_stride,
                                    int src_stepx,
                                    uint8_t* dst_ptr,
                                    int dst_width);
void ScaleUVRowDownEven_Any_NEON(const uint8_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 int src_stepx,
                                 uint8_t* dst_ptr,
                                 int dst_width);
void ScaleUVRowDownEvenBox_NEON(const uint8_t* src_uv,
                                ptrdiff_t src_stride,
                                int src_stepx,
                                uint8_t* dst_uv,
                                int dst_width);
void ScaleUVRowDownEvenBox_Any_NEON(const uint8_t* src_ptr,
                                    ptrdiff_t src_stride,
                                    int src_stepx,
                                    uint8_t* dst_ptr,
                                    int dst_width);

void ScaleUVRowUp2_Linear_SSSE3(const uint8_t* src_ptr,
                                uint8_t* dst_ptr,
                                int dst_width);
void ScaleUVRowUp2_Bilinear_SSSE3(const uint8_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint8_t* dst_ptr,
                                  ptrdiff_t dst_stride,
                                  int dst_width);
void ScaleUVRowUp2_Linear_Any_SSSE3(const uint8_t* src_ptr,
                                    uint8_t* dst_ptr,
                                    int dst_width);
void ScaleUVRowUp2_Bilinear_Any_SSSE3(const uint8_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint8_t* dst_ptr,
                                      ptrdiff_t dst_stride,
                                      int dst_width);
void ScaleUVRowUp2_Linear_AVX2(const uint8_t* src_ptr,
                               uint8_t* dst_ptr,
                               int dst_width);
void ScaleUVRowUp2_Bilinear_AVX2(const uint8_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint8_t* dst_ptr,
                                 ptrdiff_t dst_stride,
                                 int dst_width);
void ScaleUVRowUp2_Linear_Any_AVX2(const uint8_t* src_ptr,
                                   uint8_t* dst_ptr,
                                   int dst_width);
void ScaleUVRowUp2_Bilinear_Any_AVX2(const uint8_t* src_ptr,
                                     ptrdiff_t src_stride,
                                     uint8_t* dst_ptr,
                                     ptrdiff_t dst_stride,
                                     int dst_width);
void ScaleUVRowUp2_Linear_NEON(const uint8_t* src_ptr,
                               uint8_t* dst_ptr,
                               int dst_width);
void ScaleUVRowUp2_Bilinear_NEON(const uint8_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint8_t* dst_ptr,
                                 ptrdiff_t dst_stride,
                                 int dst_width);
void ScaleUVRowUp2_Linear_Any_NEON(const uint8_t* src_ptr,
                                   uint8_t* dst_ptr,
                                   int dst_width);
void ScaleUVRowUp2_Bilinear_Any_NEON(const uint8_t* src_ptr,
                                     ptrdiff_t src_stride,
                                     uint8_t* dst_ptr,
                                     ptrdiff_t dst_stride,
                                     int dst_width);
void ScaleUVRowUp2_Linear_RVV(const uint8_t* src_ptr,
                              uint8_t* dst_ptr,
                              int dst_width);
void ScaleUVRowUp2_Bilinear_RVV(const uint8_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint8_t* dst_ptr,
                                ptrdiff_t dst_stride,
                                int dst_width);
void ScaleUVRowUp2_Linear_16_SSE41(const uint16_t* src_ptr,
                                   uint16_t* dst_ptr,
                                   int dst_width);
void ScaleUVRowUp2_Bilinear_16_SSE41(const uint16_t* src_ptr,
                                     ptrdiff_t src_stride,
                                     uint16_t* dst_ptr,
                                     ptrdiff_t dst_stride,
                                     int dst_width);
void ScaleUVRowUp2_Linear_16_Any_SSE41(const uint16_t* src_ptr,
                                       uint16_t* dst_ptr,
                                       int dst_width);
void ScaleUVRowUp2_Bilinear_16_Any_SSE41(const uint16_t* src_ptr,
                                         ptrdiff_t src_stride,
                                         uint16_t* dst_ptr,
                                         ptrdiff_t dst_stride,
                                         int dst_width);
void ScaleUVRowUp2_Linear_16_AVX2(const uint16_t* src_ptr,
                                  uint16_t* dst_ptr,
                                  int dst_width);
void ScaleUVRowUp2_Bilinear_16_AVX2(const uint16_t* src_ptr,
                                    ptrdiff_t src_stride,
                                    uint16_t* dst_ptr,
                                    ptrdiff_t dst_stride,
                                    int dst_width);
void ScaleUVRowUp2_Linear_16_Any_AVX2(const uint16_t* src_ptr,
                                      uint16_t* dst_ptr,
                                      int dst_width);
void ScaleUVRowUp2_Bilinear_16_Any_AVX2(const uint16_t* src_ptr,
                                        ptrdiff_t src_stride,
                                        uint16_t* dst_ptr,
                                        ptrdiff_t dst_stride,
                                        int dst_width);
void ScaleUVRowUp2_Linear_16_NEON(const uint16_t* src_ptr,
                                  uint16_t* dst_ptr,
                                  int dst_width);
void ScaleUVRowUp2_Bilinear_16_NEON(const uint16_t* src_ptr,
                                    ptrdiff_t src_stride,
                                    uint16_t* dst_ptr,
                                    ptrdiff_t dst_stride,
                                    int dst_width);
void ScaleUVRowUp2_Linear_16_Any_NEON(const uint16_t* src_ptr,
                                      uint16_t* dst_ptr,
                                      int dst_width);
void ScaleUVRowUp2_Bilinear_16_Any_NEON(const uint16_t* src_ptr,
                                        ptrdiff_t src_stride,
                                        uint16_t* dst_ptr,
                                        ptrdiff_t dst_stride,
                                        int dst_width);
void ScaleUVAddCols3_AVX2(int dst_width,
                          int scaleval,
                          const uint16_t* src_uv,
                          uint8_t* dst_uv);
void ScaleUVAddCols3_Any_AVX2(int dst_width,
                              int scaleval,
                              const uint16_t* src_uv,
                              uint8_t* dst_uv);
void ScaleUVAddCols3_AVX512VBMI(int dst_width,
                                int scaleval,
                                const uint16_t* src_uv,
                                uint8_t* dst_uv);
void ScaleUVAddCols3_NEON(int dst_width,
                          int scaleval,
                          const uint16_t* src_uv,
                          uint8_t* dst_uv);
void ScaleUVAddCols3_Any_NEON(int dst_width,
                              int scaleval,
                              const uint16_t* src_uv,
                              uint8_t* dst_uv);
void ScaleUVAddCols3_SVE2(int dst_width,
                          int scaleval,
                          const uint16_t* src_uv,
                          uint8_t* dst_uv);
void ScaleUVAddCols3_SME(int dst_width,
                         int scaleval,
                         const uint16_t* src_uv,
                         uint8_t* dst_uv);
void ScaleUVAddCols3_RVV(int dst_width,
                         int scaleval,
                         const uint16_t* src_uv,
                         uint8_t* dst_uv);
void ScaleUVAddCols3_LSX(int dst_width,
                         int scaleval,
                         const uint16_t* src_uv,
                         uint8_t* dst_uv);
void ScaleUVAddCols3_Any_LSX(int dst_width,
                             int scaleval,
                             const uint16_t* src_uv,
                             uint8_t* dst_uv);
void ScaleUVAddCols3_LASX(int dst_width,
                          int scaleval,
                          const uint16_t* src_uv,
                          uint8_t* dst_uv);
void ScaleUVAddCols3_Any_LASX(int dst_width,
                              int scaleval,
                              const uint16_t* src_uv,
                              uint8_t* dst_uv);
void ScaleUVAddCols3_WASMSIMD(int dst_width,
                              int scaleval,
                              const uint16_t* src_uv,
                              uint8_t* dst_uv);
void ScaleUVAddCols3_Any_WASMSIMD(int dst_width,
                                  int scaleval,
                                  const uint16_t* src_uv,
                                  uint8_t* dst_uv);
void ScaleUVAddCols3_HVX(int dst_width,
                         int scaleval,
                         const uint16_t* src_uv,
                         uint8_t* dst_uv);

// ScaleRowDown2Box also used by planar functions
// NEON/SME downscalers with interpolation.
void ScaleRowDown2_NEON(const uint8_t* src_ptr,
                        ptrdiff_t src_stride,
                        uint8_t* dst,
                        int dst_width);
void ScaleRowDown2_SME(const uint8_t* src_ptr,
                       ptrdiff_t src_stride,
                       uint8_t* dst,
                       int dst_width);
void ScaleRowDown2_16_NEON(const uint16_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint16_t* dst,
                           int dst_width);
void ScaleRowDown2_16_SME(const uint16_t* src_ptr,
                          ptrdiff_t src_stride,
                          uint16_t* dst,
                          int dst_width);
void ScaleRowDown2Box_NEON(const uint8_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint8_t* dst,
                           int dst_width);
void ScaleRowDown2Box_16_NEON(const uint16_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint16_t* dst,
                              int dst_width);

void ScaleRowDown4_NEON(const uint8_t* src_ptr,
                        ptrdiff_t src_stride,
                        uint8_t* dst_ptr,
                        int dst_width);
void ScaleRowDown4Box_NEON(const uint8_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint8_t* dst_ptr,
                           int dst_width);
void ScaleRowDown4_16_NEON(const uint16_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint16_t* dst_ptr,
                           int dst_width);
void ScaleRowDown4Box_16_NEON(const uint16_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint16_t* dst_ptr,
                              int dst_width);

// Down scale from 4 to 3 pixels. Use the neon multilane read/write
//  to load up the every 4th pixel into a 4 different registers.
// Point samples 32 pixels to 24 pixels.
void ScaleRowDown34_NEON(const uint8_t* src_ptr,
                         ptrdiff_t src_stride,
                         uint8_t* dst_ptr,
                         int dst_width);
void ScaleRowDown34_0_Box_NEON(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width);
void ScaleRowDown34_1_Box_NEON(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width);
void ScaleRowDown34_16_NEON(const uint16_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint16_t* dst_ptr,
                            int dst_width);
void ScaleRowDown34_0_Box_16_NEON(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width);
void ScaleRowDown34_1_Box_16_NEON(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width);

// 32 -> 12
void ScaleRowDown38_NEON(const uint8_t* src_ptr,
                         ptrdiff_t src_stride,
                         uint8_t* dst_ptr,
                         int dst_width);
// 32x3 -> 12x1
void ScaleRowDown38_3_Box_NEON(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width);
// 32x2 -> 12x1
void ScaleRowDown38_2_Box_NEON(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width);
void ScaleRowDown38_16_NEON(const uint16_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint16_t* dst_ptr,
                            int dst_width);
void ScaleRowDown38_3_Box_16_NEON(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width);
void ScaleRowDown38_2_Box_16_NEON(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width);

void ScaleRowDown2_Any_NEON(const uint8_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint8_t* dst_ptr,
                            int dst_width);
void ScaleRowDown2Box_Any_NEON(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width);
void ScaleRowDown2_16_Any_NEON(const uint16_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint16_t* dst_ptr,
                               int dst_width);
void ScaleRowDown2Box_16_Any_NEON(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width);
void ScaleRowDown4_Any_NEON(const uint8_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint8_t* dst_ptr,
                            int dst_width);
void ScaleRowDown4Box_Any_NEON(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width);
void ScaleRowDown4_16_Any_NEON(const uint16_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint16_t* dst_ptr,
                               int dst_width);
void ScaleRowDown4Box_16_Any_NEON(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width);
void ScaleRowDown34_Any_NEON(const uint8_t* src_ptr,
                             ptrdiff_t src_stride,
                             uint8_t* dst_ptr,
                             int dst_width);
void ScaleRowDown34_0_Box_Any_NEON(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   int dst_width);
void ScaleRowDown34_1_Box_Any_NEON(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   int dst_width);
void ScaleRowDown34_16_Any_NEON(const uint16_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint16_t* dst_ptr,
                                int dst_width);
void ScaleRowDown34_0_Box_16_Any_NEON(const uint16_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint16_t* dst_ptr,
                                      int dst_width);
void ScaleRowDown34_1_Box_16_Any_NEON(const uint16_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint16_t* dst_ptr,
                                      int dst_width);
// 32 -> 12
void ScaleRowDown38_Any_NEON(const uint8_t* src_ptr,
                             ptrdiff_t src_stride,
                             uint8_t* dst_ptr,
                             int dst_width);
// 32x3 -> 12x1
void ScaleRowDown38_3_Box_Any_NEON(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   int dst_width);
// 32x2 -> 12x1
void ScaleRowDown38_2_Box_Any_NEON(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   int dst_width);

void ScaleRowUp2_Linear_NEON(const uint8_t* src_ptr,
                             uint8_t* dst_ptr,
                             int dst_width);
void ScaleRowUp2_Bilinear_NEON(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               ptrdiff_t dst_stride,
                               int dst_width);
void ScaleRowUp2_Linear_12_NEON(const uint16_t* src_ptr,
                                uint16_t* dst_ptr,
                                int dst_width);
void ScaleRowUp2_Bilinear_12_NEON(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  ptrdiff_t dst_stride,
                                  int dst_width);
void ScaleRowUp2_Linear_16_NEON(const uint16_t* src_ptr,
                                uint16_t* dst_ptr,
                                int dst_width);
void ScaleRowUp2_Bilinear_16_NEON(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  ptrdiff_t dst_stride,
                                  int dst_width);
void ScaleRowUp2_Linear_Any_NEON(const uint8_t* src_ptr,
                                 uint8_t* dst_ptr,
                                 int dst_width);
void ScaleRowUp2_Bilinear_Any_NEON(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   ptrdiff_t dst_stride,
                                   int dst_width);
void ScaleRowUp2_Linear_12_Any_NEON(const uint16_t* src_ptr,
                                    uint16_t* dst_ptr,
                                    int dst_width);
void ScaleRowUp2_Bilinear_12_Any_NEON(const uint16_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint16_t* dst_ptr,
                                      ptrdiff_t dst_stride,
                                      int dst_width);
void ScaleRowUp2_Linear_16_Any_NEON(const uint16_t* src_ptr,
                                    uint16_t* dst_ptr,
                                    int dst_width);
void ScaleRowUp2_Bilinear_16_Any_NEON(const uint16_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint16_t* dst_ptr,
                                      ptrdiff_t dst_stride,
                                      int dst_width);

void ScaleAddRow_NEON(const uint8_t* src_ptr, uint16_t* dst_ptr, int src_width);
void ScaleAddRow_Any_NEON(const uint8_t* src_ptr,
                          uint16_t* dst_ptr,
                          int src_width);
void ScaleAddRow_16_NEON(const uint16_t* src_ptr,
                         uint32_t* dst_ptr,
                         int src_width);
void ScaleAddRow_16_Any_NEON(const uint16_t* src_ptr,
                             uint32_t* dst_ptr,
                             int src_width);

void ScaleFilterCols_NEON(uint8_t* dst_ptr,
                          const uint8_t* src_ptr,
                          int dst_width,
                          int x,
                          int dx);
void ScaleFilterCols_16_NEON(uint16_t* dst_ptr,
                             const uint16_t* src_ptr,
                             int dst_width,
                             int x,
                             int dx);
void ScaleUVFilterCols_NEON(uint8_t* dst_uv,
                            const uint8_t* src_uv,
                            int dst_width,
                            int x,
                            int dx);
void ScaleCols_NEON(uint8_t* dst_ptr,
                    const uint8_t* src_ptr,
                    int dst_width,
                    int x,
                    int dx);
void ScaleCols_16_NEON(uint16_t* dst_ptr,
                       const uint16_t* src_ptr,
                       int dst_width,
                       int x,
                       int dx);
void ScaleColsUp2_NEON(uint8_t* dst_ptr,
                       const uint8_t* src_ptr,
                       int dst_width,
                       int x,
                       int dx);
void ScaleColsUp2_16_NEON(uint16_t* dst_ptr,
                          const uint16_t* src_ptr,
                          int dst_width,
                          int x,
                          int dx);
void ScaleARGBColsUp2_NEON(uint8_t* dst_argb,
                           const uint8_t* src_argb,
                           int dst_width,
                           int x,
                           int dx);
void ScaleAddCols1_NEON(int dst_width,
                        int boxheight,
                        int x,
                        int dx,
                        const uint16_t* src_ptr,
                        uint8_t* dst_ptr);
void ScaleAddCols1_Any_NEON(int dst_width,
                            int boxheight,
                            int x,
                            int dx,
                            const uint16_t* src_ptr,
                            uint8_t* dst_ptr);
void ScaleAddCols2_NEON(int dst_width,
                        int boxheight,
                        int x,
                        int dx,
                        const uint16_t* src_ptr,
                        uint8_t* dst_ptr);
void ScaleAddCols2_Any_NEON(int dst_width,
                            int boxheight,
                            int x,
                            int dx,
                            const uint16_t* src_ptr,
                            uint8_t* dst_ptr);
void ScaleAddCols3_NEON(int dst_width,
                        int scaleval,
                        const uint16_t* src_ptr,
                        uint8_t* dst_ptr);
void ScaleAddCols3_Any_NEON(int dst_width,
                            int scaleval,
                            const uint16_t* src_ptr,
                            uint8_t* dst_ptr);
void ScaleAddCols4_NEON(int dst_width,
                        int scaleval,
                        const uint16_t* src_ptr,
                        uint8_t* dst_ptr);
void ScaleAddCols4_Any_NEON(int dst_width,
                            int scaleval,
                            const uint16_t* src_ptr,
                            uint8_t* dst_ptr);
void ScaleAddCols1_SVE2(int dst_width,
                        int boxheight,
                        int x,
                        int dx,
                        const uint16_t* src_ptr,
                        uint8_t* dst_ptr);
void ScaleAddCols2_SVE2(int dst_width,
                        int boxheight,
                        int x,
                        int dx,
                        const uint16_t* src_ptr,
                        uint8_t* dst_ptr);
void ScaleAddCols3_SVE2(int dst_width,
                        int scaleval,
                        const uint16_t* src_ptr,
                        uint8_t* dst_ptr);
void ScaleAddCols4_SVE2(int dst_width,
                        int scaleval,
                        const uint16_t* src_ptr,
                        uint8_t* dst_ptr);
void ScaleAddCols1_16_NEON(int dst_width,
                           int boxheight,
                           int x,
                           int dx,
                           const uint32_t* src_ptr,
                           uint16_t* dst_ptr);
void ScaleAddCols2_16_NEON(int dst_width,
                           int boxheight,
                           int x,
                           int dx,
                           const uint32_t* src_ptr,
                           uint16_t* dst_ptr);
void ScaleAddCols_Large_NEON(int dst_width,
                             int boxheight,
                             int x,
                             int dx,
                             int channels,
                             const uint32_t* src_ptr,
                             uint8_t* dst_ptr);
void ScaleAddCols_Large_16_NEON(int dst_width,
                                int boxheight,
                                int x,
                                int dx,
                                int channels,
                                const uint32_t* src_ptr,
                                uint16_t* dst_ptr);

void ScaleRowDown2_LSX(const uint8_t* src_ptr,
                       ptrdiff_t src_stride,
                       uint8_t* dst,
                       int dst_width);
void ScaleRowDown2Box_LSX(const uint8_t* src_ptr,
                          ptrdiff_t src_stride,
                          uint8_t* dst,
                          int dst_width);
void ScaleRowDown2_16_LSX(const uint16_t* src_ptr,
                          ptrdiff_t src_stride,
                          uint16_t* dst,
                          int dst_width);
void ScaleRowDown2Box_16_LSX(const uint16_t* src_ptr,
                             ptrdiff_t src_stride,
                             uint16_t* dst,
                             int dst_width);
void ScaleRowDown4_LSX(const uint8_t* src_ptr,
                       ptrdiff_t src_stride,
                       uint8_t* dst,
                       int dst_width);
void ScaleRowDown4Box_LSX(const uint8_t* src_ptr,
                          ptrdiff_t src_stride,
                          uint8_t* dst,
                          int dst_width);
void ScaleRowDown38_LSX(const uint8_t* src_ptr,
                        ptrdiff_t src_stride,
                        uint8_t* dst,
                        int dst_width);
void ScaleRowDown38_2_Box_LSX(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* dst_ptr,
                              int dst_width);
void ScaleRowDown38_3_Box_LSX(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* dst_ptr,
                              int dst_width);
void ScaleAddRow_LSX(const uint8_t* src_ptr, uint16_t* dst_ptr, int src_width);
void ScaleAddRow_16_LSX(const uint16_t* src_ptr,
                        uint32_t* dst_ptr,
                        int src_width);
void ScaleFilterCols_LSX(uint8_t* dst_ptr,
                         const uint8_t* src_ptr,
                         int dst_width,
                         int x,
                         int dx);
void ScaleFilterCols_16_LSX(uint16_t* dst_ptr,
                            const uint16_t* src_ptr,
                            int dst_width,
                            int x,
                            int dx);
void ScaleARGBFilterCols_LSX(uint8_t* dst_argb,
                             const uint8_t* src_argb,
                             int dst_width,
                             int x,
                             int dx);
void ScaleARGBCols_LSX(uint8_t* dst_argb,
                       const uint8_t* src_argb,
                       int dst_width,
                       int x,
                       int dx);
void ScaleRowDown34_LSX(const uint8_t* src_ptr,
                        ptrdiff_t src_stride,
                        uint8_t* dst,
                        int dst_width);
void ScaleRowDown34_0_Box_LSX(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* d,
                              int dst_width);
void ScaleRowDown34_1_Box_LSX(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* d,
                              int dst_width);
void ScaleRowDown2_Any_LSX(const uint8_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint8_t* dst_ptr,
                           int dst_width);
void ScaleRowDown2Box_Any_LSX(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* dst_ptr,
                              int dst_width);
void ScaleRowDown2_16_Any_LSX(const uint16_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint16_t* dst_ptr,
                              int dst_width);
void ScaleRowDown2Box_16_Any_LSX(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* dst_ptr,
                                 int dst_width);
void ScaleRowDown4_Any_LSX(const uint8_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint8_t* dst_ptr,
                           int dst_width);
void ScaleRowDown4Box_Any_LSX(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* dst_ptr,
                              int dst_width);
void ScaleRowDown38_Any_LSX(const uint8_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint8_t* dst_ptr,
                            int dst_width);
void ScaleRowDown38_2_Box_Any_LSX(const uint8_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint8_t* dst_ptr,
                                  int dst_width);
void ScaleRowDown38_3_Box_Any_LSX(const uint8_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint8_t* dst_ptr,
                                  int dst_width);
void ScaleAddRow_Any_LSX(const uint8_t* src_ptr,
                         uint16_t* dst_ptr,
                         int src_width);
void ScaleAddRow_16_Any_LSX(const uint16_t* src_ptr,
                            uint32_t* dst_ptr,
                            int src_width);
void ScaleARGBCols_Any_LSX(uint8_t* dst_ptr,
                           const uint8_t* src_ptr,
                           int dst_width,
                           int x,
                           int dx);
void ScaleRowDown34_Any_LSX(const uint8_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint8_t* dst_ptr,
                            int dst_width);
void ScaleRowDown34_0_Box_Any_LSX(const uint8_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint8_t* dst_ptr,
                                  int dst_width);
void ScaleRowDown34_1_Box_Any_LSX(const uint8_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint8_t* dst_ptr,
                                  int dst_width);

void ScaleRowDown2_LASX(const uint8_t* src_ptr,
                        ptrdiff_t src_stride,
                        uint8_t* dst,
                        int dst_width);
void ScaleRowDown2Box_LASX(const uint8_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint8_t* dst,
                           int dst_width);
void ScaleRowDown2_16_LASX(const uint16_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint16_t* dst,
                           int dst_width);
void ScaleRowDown2Box_16_LASX(const uint16_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint16_t* dst,
                              int dst_width);
void ScaleRowDown4_LASX(const uint8_t* src_ptr,
                        ptrdiff_t src_stride,
                        uint8_t* dst,
                        int dst_width);
void ScaleRowDown4Box_LASX(const uint8_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint8_t* dst,
                           int dst_width);
void ScaleRowDown38_LASX(const uint8_t* src_ptr,
                         ptrdiff_t src_stride,
                         uint8_t* dst,
                         int dst_width);
void ScaleRowDown38_2_Box_LASX(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width);
void ScaleRowDown38_3_Box_LASX(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width);
void ScaleAddRow_LASX(const uint8_t* src_ptr, uint16_t* dst_ptr, int src_width);
void ScaleAddRow_16_LASX(const uint16_t* src_ptr,
                         uint32_t* dst_ptr,
                         int src_width);
void ScaleFilterCols_LASX(uint8_t* dst_ptr,
                          const uint8_t* src_ptr,
                          int dst_width,
                          int x,
                          int dx);
void ScaleFilterCols_16_LASX(uint16_t* dst_ptr,
                             const uint16_t* src_ptr,
                             int dst_width,
                             int x,
                             int dx);
void ScaleARGBFilterCols_LASX(uint8_t* dst_argb,
                              const uint8_t* src_argb,
                              int dst_width,
                              int x,
                              int dx);
void ScaleARGBCols_LASX(uint8_t* dst_argb,
                        const uint8_t* src_argb,
                        int dst_width,
                        int x,
                        int dx);
void ScaleRowDown34_LASX(const uint8_t* src_ptr,
                         ptrdiff_t src_stride,
                         uint8_t* dst,
                         int dst_width);
void ScaleRowDown34_0_Box_LASX(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* d,
                               int dst_width);
void ScaleRowDown34_1_Box_LASX(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* d,
                               int dst_width);
void ScaleRowDown2_Any_LASX(const uint8_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint8_t* dst_ptr,
                            int dst_width);
void ScaleRowDown2Box_Any_LASX(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width);
void ScaleRowDown2_16_Any_LASX(const uint16_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint16_t* dst_ptr,
                               int dst_width);
void ScaleRowDown2Box_16_Any_LASX(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width);
void ScaleRowDown4_Any_LASX(const uint8_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint8_t* dst_ptr,
                            int dst_width);
void ScaleRowDown4Box_Any_LASX(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width);
void ScaleRowDown38_Any_LASX(const uint8_t* src_ptr,
                             ptrdiff_t src_stride,
                             uint8_t* dst_ptr,
                             int dst_width);
void ScaleRowDown38_2_Box_Any_LASX(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   int dst_width);
void ScaleRowDown38_3_Box_Any_LASX(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   int dst_width);
void ScaleAddRow_Any_LASX(const uint8_t* src_ptr,
                          uint16_t* dst_ptr,
                          int src_width);
void ScaleAddRow_16_Any_LASX(const uint16_t* src_ptr,
                             uint32_t* dst_ptr,
                             int src_width);
void ScaleARGBCols_Any_LASX(uint8_t* dst_ptr,
                            const uint8_t* src_ptr,
                            int dst_width,
                            int x,
                            int dx);
void ScaleRowDown34_Any_LASX(const uint8_t* src_ptr,
                             ptrdiff_t src_stride,
                             uint8_t* dst_ptr,
                             int dst_width);
void ScaleRowDown34_0_Box_Any_LASX(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   int dst_width);
void ScaleRowDown34_1_Box_Any_LASX(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   int dst_width);
void ScaleUVFilterCols_LSX(uint8_t* dst_uv,
                           const uint8_t* src_uv,
                           int dst_width,
                           int x,
                           int dx);
void ScaleUVFilterCols_LASX(uint8_t* dst_uv,
                            const uint8_t* src_uv,
                            int dst_width,
                            int x,
                            int dx);
void ScaleRowDown4_16_LSX(const uint16_t* src_ptr,
                          ptrdiff_t src_stride,
                          uint16_t* dst,
                          int dst_width);
void ScaleRowDown4Box_16_LSX(const uint16_t* src_ptr,
                             ptrdiff_t src_stride,
                             uint16_t* dst,
                             int dst_width);
void ScaleRowDown4_16_Any_LSX(const uint16_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint16_t* dst_ptr,
                              int dst_width);
void ScaleRowDown4Box_16_Any_LSX(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* dst_ptr,
                                 int dst_width);
void ScaleRowDown34_16_LSX(const uint16_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint16_t* dst,
                           int dst_width);
void ScaleRowDown34_0_Box_16_LSX(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* d,
                                 int dst_width);
void ScaleRowDown34_1_Box_16_LSX(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* d,
                                 int dst_width);
void ScaleRowDown34_16_Any_LSX(const uint16_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint16_t* dst_ptr,
                               int dst_width);
void ScaleRowDown34_0_Box_16_Any_LSX(const uint16_t* src_ptr,
                                     ptrdiff_t src_stride,
                                     uint16_t* dst_ptr,
                                     int dst_width);
void ScaleRowDown34_1_Box_16_Any_LSX(const uint16_t* src_ptr,
                                     ptrdiff_t src_stride,
                                     uint16_t* dst_ptr,
                                     int dst_width);
void ScaleRowDown38_16_LSX(const uint16_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint16_t* dst,
                           int dst_width);
void ScaleRowDown38_2_Box_16_LSX(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* dst_ptr,
                                 int dst_width);
void ScaleRowDown38_3_Box_16_LSX(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* dst_ptr,
                                 int dst_width);
void ScaleRowDown38_16_Any_LSX(const uint16_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint16_t* dst_ptr,
                               int dst_width);
void ScaleRowUp2_Linear_LSX(const uint8_t* src_ptr,
                            uint8_t* dst_ptr,
                            int dst_width);
void ScaleRowUp2_Linear_Any_LSX(const uint8_t* src_ptr,
                                uint8_t* dst_ptr,
                                int dst_width);
void ScaleRowUp2_Bilinear_LSX(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* dst_ptr,
                              ptrdiff_t dst_stride,
                              int dst_width);
void ScaleRowUp2_Bilinear_Any_LSX(const uint8_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint8_t* dst_ptr,
                                  ptrdiff_t dst_stride,
                                  int dst_width);
void ScaleRowUp2_Linear_16_LSX(const uint16_t* src_ptr,
                               uint16_t* dst_ptr,
                               int dst_width);
void ScaleRowUp2_Linear_16_Any_LSX(const uint16_t* src_ptr,
                                   uint16_t* dst_ptr,
                                   int dst_width);
void ScaleRowUp2_Bilinear_16_LSX(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* dst_ptr,
                                 ptrdiff_t dst_stride,
                                 int dst_width);
void ScaleRowUp2_Bilinear_16_Any_LSX(const uint16_t* src_ptr,
                                     ptrdiff_t src_stride,
                                     uint16_t* dst_ptr,
                                     ptrdiff_t dst_stride,
                                     int dst_width);
void ScaleUVRowUp2_Linear_LSX(const uint8_t* src_ptr,
                              uint8_t* dst_ptr,
                              int dst_width);
void ScaleUVRowUp2_Linear_Any_LSX(const uint8_t* src_ptr,
                                  uint8_t* dst_ptr,
                                  int dst_width);
void ScaleUVRowUp2_Bilinear_LSX(const uint8_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint8_t* dst_ptr,
                                ptrdiff_t dst_stride,
                                int dst_width);
void ScaleUVRowUp2_Bilinear_Any_LSX(const uint8_t* src_ptr,
                                    ptrdiff_t src_stride,
                                    uint8_t* dst_ptr,
                                    ptrdiff_t dst_stride,
                                    int dst_width);
void ScaleUVRowUp2_Linear_16_LSX(const uint16_t* src_ptr,
                                 uint16_t* dst_ptr,
                                 int dst_width);
void ScaleUVRowUp2_Linear_16_Any_LSX(const uint16_t* src_ptr,
                                     uint16_t* dst_ptr,
                                     int dst_width);
void ScaleUVRowUp2_Bilinear_16_LSX(const uint16_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint16_t* dst_ptr,
                                   ptrdiff_t dst_stride,
                                   int dst_width);
void ScaleUVRowUp2_Bilinear_16_Any_LSX(const uint16_t* src_ptr,
                                       ptrdiff_t src_stride,
                                       uint16_t* dst_ptr,
                                       ptrdiff_t dst_stride,
                                       int dst_width);
void ScaleCols_LSX(uint8_t* dst_ptr,
                   const uint8_t* src_ptr,
                   int dst_width,
                   int x,
                   int dx);
void ScaleCols_16_LSX(uint16_t* dst_ptr,
                      const uint16_t* src_ptr,
                      int dst_width,
                      int x,
                      int dx);
void ScaleColsUp2_LSX(uint8_t* dst_ptr,
                      const uint8_t* src_ptr,
                      int dst_width,
                      int x,
                      int dx);
void ScaleColsUp2_16_LSX(uint16_t* dst_ptr,
                         const uint16_t* src_ptr,
                         int dst_width,
                         int x,
                         int dx);
void ScaleARGBColsUp2_LSX(uint8_t* dst_argb,
                          const uint8_t* src_argb,
                          int dst_width,
                          int x,
                          int dx);
void ScaleUVRowDown2Box_LSX(const uint8_t* src_uv,
                            ptrdiff_t src_stride,
                            uint8_t* dst_uv,
                            int dst_width);
void ScaleUVRowDown2Box_Any_LSX(const uint8_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint8_t* dst_ptr,
                                int dst_width);
void ScaleUVRowDownEven_LSX(const uint8_t* src_uv,
                            ptrdiff_t src_stride,
                            int src_stepx,
                            uint8_t* dst_uv,
                            int dst_width);
void ScaleUVRowDownEven_Any_LSX(const uint8_t* src_ptr,
                                ptrdiff_t src_stride,
                                int src_stepx,
                                uint8_t* dst_ptr,
                                int dst_width);
void ScaleUVRowDownEvenBox_LSX(const uint8_t* src_uv,
                               ptrdiff_t src_stride,
                               int src_stepx,
                               uint8_t* dst_uv,
                               int dst_width);
void ScaleUVRowDownEvenBox_Any_LSX(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   int src_stepx,
                                   uint8_t* dst_ptr,
                                   int dst_width);
void ScaleAddCols1_LSX(int dst_width,
                       int boxheight,
                       int x,
                       int dx,
                       const uint16_t* src_ptr,
                       uint8_t* dst_ptr);
void ScaleAddCols2_LSX(int dst_width,
                       int boxheight,
                       int x,
                       int dx,
                       const uint16_t* src_ptr,
                       uint8_t* dst_ptr);
void ScaleAddCols2_Any_LSX(int dst_width,
                           int boxheight,
                           int x,
                           int dx,
                           const uint16_t* src_ptr,
                           uint8_t* dst_ptr);
void ScaleAddCols3_LSX(int dst_width,
                       int scaleval,
                       const uint16_t* src_ptr,
                       uint8_t* dst_ptr);
void ScaleAddCols3_Any_LSX(int dst_width,
                           int scaleval,
                           const uint16_t* src_ptr,
                           uint8_t* dst_ptr);
void ScaleAddCols4_LSX(int dst_width,
                       int scaleval,
                       const uint16_t* src_ptr,
                       uint8_t* dst_ptr);
void ScaleAddCols4_Any_LSX(int dst_width,
                           int scaleval,
                           const uint16_t* src_ptr,
                           uint8_t* dst_ptr);
void ScaleAddCols1_16_LSX(int dst_width,
                          int boxheight,
                          int x,
                          int dx,
                          const uint32_t* src_ptr,
                          uint16_t* dst_ptr);
void ScaleAddCols2_16_LSX(int dst_width,
                          int boxheight,
                          int x,
                          int dx,
                          const uint32_t* src_ptr,
                          uint16_t* dst_ptr);
void ScaleAddCols_Large_LSX(int dst_width,
                            int boxheight,
                            int x,
                            int dx,
                            int channels,
                            const uint32_t* src_ptr,
                            uint8_t* dst_ptr);
void ScaleAddCols_Large_16_LSX(int dst_width,
                               int boxheight,
                               int x,
                               int dx,
                               int channels,
                               const uint32_t* src_ptr,
                               uint16_t* dst_ptr);
void ScaleRowDown4_16_LASX(const uint16_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint16_t* dst,
                           int dst_width);
void ScaleRowDown4Box_16_LASX(const uint16_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint16_t* dst,
                              int dst_width);
void ScaleRowDown4_16_Any_LASX(const uint16_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint16_t* dst_ptr,
                               int dst_width);
void ScaleRowDown4Box_16_Any_LASX(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width);
void ScaleRowDown34_16_LASX(const uint16_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint16_t* dst,
                            int dst_width);
void ScaleRowDown34_0_Box_16_LASX(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* d,
                                  int dst_width);
void ScaleRowDown34_1_Box_16_LASX(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* d,
                                  int dst_width);
void ScaleRowDown34_16_Any_LASX(const uint16_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint16_t* dst_ptr,
                                int dst_width);
void ScaleRowDown34_0_Box_16_Any_LASX(const uint16_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint16_t* dst_ptr,
                                      int dst_width);
void ScaleRowDown34_1_Box_16_Any_LASX(const uint16_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint16_t* dst_ptr,
                                      int dst_width);
void ScaleRowDown38_16_LASX(const uint16_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint16_t* dst,
                            int dst_width);
void ScaleRowDown38_2_Box_16_LASX(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width);
void ScaleRowDown38_3_Box_16_LASX(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width);
void ScaleRowDown38_16_Any_LASX(const uint16_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint16_t* dst_ptr,
                                int dst_width);
void ScaleRowDown38_2_Box_16_Any_LASX(const uint16_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint16_t* dst_ptr,
                                      int dst_width);
void ScaleRowDown38_3_Box_16_Any_LASX(const uint16_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint16_t* dst_ptr,
                                      int dst_width);
void ScaleRowUp2_Linear_LASX(const uint8_t* src_ptr,
                             uint8_t* dst_ptr,
                             int dst_width);
void ScaleRowUp2_Linear_Any_LASX(const uint8_t* src_ptr,
                                 uint8_t* dst_ptr,
                                 int dst_width);
void ScaleRowUp2_Bilinear_LASX(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               ptrdiff_t dst_stride,
                               int dst_width);
void ScaleRowUp2_Bilinear_Any_LASX(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   ptrdiff_t dst_stride,
                                   int dst_width);
void ScaleRowUp2_Linear_16_LASX(const uint16_t* src_ptr,
                                uint16_t* dst_ptr,
                                int dst_width);
void ScaleRowUp2_Linear_16_Any_LASX(const uint16_t* src_ptr,
                                    uint16_t* dst_ptr,
                                    int dst_width);
void ScaleRowUp2_Bilinear_16_LASX(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  ptrdiff_t dst_stride,
                                  int dst_width);
void ScaleRowUp2_Bilinear_16_Any_LASX(const uint16_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint16_t* dst_ptr,
                                      ptrdiff_t dst_stride,
                                      int dst_width);
void ScaleUVRowUp2_Linear_LASX(const uint8_t* src_ptr,
                               uint8_t* dst_ptr,
                               int dst_width);
void ScaleUVRowUp2_Linear_Any_LASX(const uint8_t* src_ptr,
                                   uint8_t* dst_ptr,
                                   int dst_width);
void ScaleUVRowUp2_Bilinear_LASX(const uint8_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint8_t* dst_ptr,
                                 ptrdiff_t dst_stride,
                                 int dst_width);
void ScaleUVRowUp2_Bilinear_Any_LASX(const uint8_t* src_ptr,
                                     ptrdiff_t src_stride,
                                     uint8_t* dst_ptr,
                                     ptrdiff_t dst_stride,
                                     int dst_width);
void ScaleUVRowUp2_Linear_16_LASX(const uint16_t* src_ptr,
                                  uint16_t* dst_ptr,
                                  int dst_width);
void ScaleUVRowUp2_Linear_16_Any_LASX(const uint16_t* src_ptr,
                                      uint16_t* dst_ptr,
                                      int dst_width);
void ScaleUVRowUp2_Bilinear_16_LASX(const uint16_t* src_ptr,
                                    ptrdiff_t src_stride,
                                    uint16_t* dst_ptr,
                                    ptrdiff_t dst_stride,
                                    int dst_width);
void ScaleUVRowUp2_Bilinear_16_Any_LASX(const uint16_t* src_ptr,
                                        ptrdiff_t src_stride,
                                        uint16_t* dst_ptr,
                                        ptrdiff_t dst_stride,
                                        int dst_width);
void ScaleCols_LASX(uint8_t* dst_ptr,
                    const uint8_t* src_ptr,
                    int dst_width,
                    int x,
                    int dx);
void ScaleCols_16_LASX(uint16_t* dst_ptr,
                       const uint16_t* src_ptr,
                       int dst_width,
                       int x,
                       int dx);
void ScaleColsUp2_LASX(uint8_t* dst_ptr,
                       const uint8_t* src_ptr,
                       int dst_width,
                       int x,
                       int dx);
void ScaleColsUp2_16_LASX(uint16_t* dst_ptr,
                          const uint16_t* src_ptr,
                          int dst_width,
                          int x,
                          int dx);
void ScaleARGBColsUp2_LASX(uint8_t* dst_argb,
                           const uint8_t* src_argb,
                           int dst_width,
                           int x,
                           int dx);
void ScaleUVRowDown2Box_LASX(const uint8_t* src_uv,
                             ptrdiff_t src_stride,
                             uint8_t* dst_uv,
                             int dst_width);
void ScaleUVRowDown2Box_Any_LASX(const uint8_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint8_t* dst_ptr,
                                 int dst_width);
void ScaleUVRowDownEven_LASX(const uint8_t* src_uv,
                             ptrdiff_t src_stride,
                             int src_stepx,
                             uint8_t* dst_uv,
                             int dst_width);
void ScaleUVRowDownEven_Any_LASX(const uint8_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 int src_stepx,
                                 uint8_t* dst_ptr,
                                 int dst_width);
void ScaleUVRowDownEvenBox_LASX(const uint8_t* src_uv,
                                ptrdiff_t src_stride,
                                int src_stepx,
                                uint8_t* dst_uv,
                                int dst_width);
void ScaleUVRowDownEvenBox_Any_LASX(const uint8_t* src_ptr,
                                    ptrdiff_t src_stride,
                                    int src_stepx,
                                    uint8_t* dst_ptr,
                                    int dst_width);
void ScaleAddCols1_LASX(int dst_width,
                        int boxheight,
                        int x,
                        int dx,
                        const uint16_t* src_ptr,
                        uint8_t* dst_ptr);
void ScaleAddCols2_LASX(int dst_width,
                        int boxheight,
                        int x,
                        int dx,
                        const uint16_t* src_ptr,
                        uint8_t* dst_ptr);
void ScaleAddCols3_LASX(int dst_width,
                        int scaleval,
                        const uint16_t* src_ptr,
                        uint8_t* dst_ptr);
void ScaleAddCols3_Any_LASX(int dst_width,
                            int scaleval,
                            const uint16_t* src_ptr,
                            uint8_t* dst_ptr);
void ScaleAddCols4_LASX(int dst_width,
                        int scaleval,
                        const uint16_t* src_ptr,
                        uint8_t* dst_ptr);
void ScaleAddCols4_Any_LASX(int dst_width,
                            int scaleval,
                            const uint16_t* src_ptr,
                            uint8_t* dst_ptr);
void ScaleAddCols1_16_LASX(int dst_width,
                           int boxheight,
                           int x,
                           int dx,
                           const uint32_t* src_ptr,
                           uint16_t* dst_ptr);
void ScaleAddCols2_16_LASX(int dst_width,
                           int boxheight,
                           int x,
                           int dx,
                           const uint32_t* src_ptr,
                           uint16_t* dst_ptr);
void ScaleAddCols_Large_LASX(int dst_width,
                             int boxheight,
                             int x,
                             int dx,
                             int channels,
                             const uint32_t* src_ptr,
                             uint8_t* dst_ptr);
void ScaleAddCols_Large_16_LASX(int dst_width,
                                int boxheight,
                                int x,
                                int dx,
                                int channels,
                                const uint32_t* src_ptr,
                                uint16_t* dst_ptr);

void ScaleAddRow_RVV(const uint8_t* src_ptr, uint16_t* dst_ptr, int src_width);
void ScaleAddRow_16_RVV(const uint16_t* src_ptr,
                        uint32_t* dst_ptr,
                        int src_width);
void ScaleRowDown2_RVV(const uint8_t* src_ptr,
                       ptrdiff_t src_stride,
                       uint8_t* dst,
                       int dst_width);
void ScaleRowDown2Box_RVV(const uint8_t* src_ptr,
                          ptrdiff_t src_stride,
                          uint8_t* dst,
                          int dst_width);
void ScaleRowDown2_16_RVV(const uint16_t* src_ptr,
                          ptrdiff_t src_stride,
                          uint16_t* dst,
                          int dst_width);
void ScaleRowDown2Box_16_RVV(const uint16_t* src_ptr,
                             ptrdiff_t src_stride,
                             uint16_t* dst,
                             int dst_width);

void ScaleRowDown4_RVV(const uint8_t* src_ptr,
                       ptrdiff_t src_stride,
                       uint8_t* dst_ptr,
                       int dst_width);
void ScaleRowDown4Box_RVV(const uint8_t* src_ptr,
                          ptrdiff_t src_stride,
                          uint8_t* dst_ptr,
                          int dst_width);
void ScaleRowDown34_RVV(const uint8_t* src_ptr,
                        ptrdiff_t src_stride,
                        uint8_t* dst_ptr,
                        int dst_width);
void ScaleRowDown34_0_Box_RVV(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* dst_ptr,
                              int dst_width);
void ScaleRowDown34_1_Box_RVV(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* dst_ptr,
                              int dst_width);
void ScaleRowDown38_RVV(const uint8_t* src_ptr,
                        ptrdiff_t src_stride,
                        uint8_t* dst,
                        int dst_width);
void ScaleRowDown38_3_Box_RVV(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* dst_ptr,
                              int dst_width);
void ScaleRowDown38_2_Box_RVV(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* dst_ptr,
                              int dst_width);

void ScaleRowUp2_Linear_RVV(const uint8_t* src_ptr,
                            uint8_t* dst_ptr,
                            int dst_width);
void ScaleRowUp2_Bilinear_RVV(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* dst_ptr,
                              ptrdiff_t dst_stride,
                              int dst_width);
void ScaleRowDown4_16_RVV(const uint16_t* src_ptr,
                          ptrdiff_t src_stride,
                          uint16_t* dst_ptr,
                          int dst_width);
void ScaleRowDown4Box_16_RVV(const uint16_t* src_ptr,
                             ptrdiff_t src_stride,
                             uint16_t* dst_ptr,
                             int dst_width);
void ScaleRowDown34_16_RVV(const uint16_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint16_t* dst_ptr,
                           int dst_width);
void ScaleRowDown34_0_Box_16_RVV(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* dst_ptr,
                                 int dst_width);
void ScaleRowDown34_1_Box_16_RVV(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* dst_ptr,
                                 int dst_width);
void ScaleRowDown38_16_RVV(const uint16_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint16_t* dst_ptr,
                           int dst_width);
void ScaleRowDown38_2_Box_16_RVV(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* dst_ptr,
                                 int dst_width);
void ScaleRowDown38_3_Box_16_RVV(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* dst_ptr,
                                 int dst_width);
void ScaleRowUp2_Linear_16_RVV(const uint16_t* src_ptr,
                               uint16_t* dst_ptr,
                               int dst_width);
void ScaleRowUp2_Bilinear_16_RVV(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* dst_ptr,
                                 ptrdiff_t dst_stride,
                                 int dst_width);
void ScaleUVRowUp2_Linear_16_RVV(const uint16_t* src_ptr,
                                 uint16_t* dst_ptr,
                                 int dst_width);
void ScaleUVRowUp2_Bilinear_16_RVV(const uint16_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint16_t* dst_ptr,
                                   ptrdiff_t dst_stride,
                                   int dst_width);
void ScaleCols_RVV(uint8_t* dst_ptr,
                   const uint8_t* src_ptr,
                   int dst_width,
                   int x,
                   int dx);
void ScaleCols_16_RVV(uint16_t* dst_ptr,
                      const uint16_t* src_ptr,
                      int dst_width,
                      int x,
                      int dx);
void ScaleColsUp2_RVV(uint8_t* dst_ptr,
                      const uint8_t* src_ptr,
                      int dst_width,
                      int x,
                      int dx);
void ScaleColsUp2_16_RVV(uint16_t* dst_ptr,
                         const uint16_t* src_ptr,
                         int dst_width,
                         int x,
                         int dx);
void ScaleARGBCols_RVV(uint8_t* dst_argb,
                       const uint8_t* src_argb,
                       int dst_width,
                       int x,
                       int dx);
void ScaleARGBColsUp2_RVV(uint8_t* dst_argb,
                          const uint8_t* src_argb,
                          int dst_width,
                          int x,
                          int dx);
void ScaleAddCols1_RVV(int dst_width,
                       int boxheight,
                       int x,
                       int dx,
                       const uint16_t* src_ptr,
                       uint8_t* dst_ptr);
void ScaleAddCols2_RVV(int dst_width,
                       int boxheight,
                       int x,
                       int dx,
                       const uint16_t* src_ptr,
                       uint8_t* dst_ptr);
void ScaleAddCols3_RVV(int dst_width,
                       int scaleval,
                       const uint16_t* src_ptr,
                       uint8_t* dst_ptr);
void ScaleAddCols4_RVV(int dst_width,
                       int scaleval,
                       const uint16_t* src_ptr,
                       uint8_t* dst_ptr);
void ScaleAddCols1_16_RVV(int dst_width,
                          int boxheight,
                          int x,
                          int dx,
                          const uint32_t* src_ptr,
                          uint16_t* dst_ptr);
void ScaleAddCols2_16_RVV(int dst_width,
                          int boxheight,
                          int x,
                          int dx,
                          const uint32_t* src_ptr,
                          uint16_t* dst_ptr);
void ScaleAddCols_Large_RVV(int dst_width,
                            int boxheight,
                            int x,
                            int dx,
                            int channels,
                            const uint32_t* src_ptr,
                            uint8_t* dst_ptr);
void ScaleAddCols_Large_16_RVV(int dst_width,
                               int boxheight,
                               int x,
                               int dx,
                               int channels,
                               const uint32_t* src_ptr,
                               uint16_t* dst_ptr);
void ScaleUVRowDownEvenBox_RVV(const uint8_t* src_uv,
                               ptrdiff_t src_stride,
                               int src_stepx,
                               uint8_t* dst_uv,
                               int dst_width);

void ScaleRowDown2_WASMSIMD(const uint8_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint8_t* dst_ptr,
                            int dst_width);
void ScaleRowDown2Box_WASMSIMD(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width);
void ScaleRowDown2_16_WASMSIMD(const uint16_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint16_t* dst_ptr,
                               int dst_width);
void ScaleRowDown2Box_16_WASMSIMD(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width);
void ScaleRowDown4_WASMSIMD(const uint8_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint8_t* dst_ptr,
                            int dst_width);
void ScaleRowDown4Box_WASMSIMD(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width);
void ScaleRowDown34_WASMSIMD(const uint8_t* src_ptr,
                             ptrdiff_t src_stride,
                             uint8_t* dst_ptr,
                             int dst_width);
void ScaleRowDown34_0_Box_WASMSIMD(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   int dst_width);
void ScaleRowDown34_1_Box_WASMSIMD(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   int dst_width);
void ScaleRowDown38_WASMSIMD(const uint8_t* src_ptr,
                             ptrdiff_t src_stride,
                             uint8_t* dst_ptr,
                             int dst_width);
void ScaleRowDown38_3_Box_WASMSIMD(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   int dst_width);
void ScaleRowDown38_2_Box_WASMSIMD(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   int dst_width);
void ScaleRowDown2_Any_WASMSIMD(const uint8_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint8_t* dst_ptr,
                                int dst_width);
void ScaleRowDown2Box_Any_WASMSIMD(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   int dst_width);
void ScaleRowDown2_16_Any_WASMSIMD(const uint16_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint16_t* dst_ptr,
                                   int dst_width);
void ScaleRowDown2Box_16_Any_WASMSIMD(const uint16_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint16_t* dst_ptr,
                                      int dst_width);
void ScaleRowDown4_Any_WASMSIMD(const uint8_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint8_t* dst_ptr,
                                int dst_width);
void ScaleRowDown4Box_Any_WASMSIMD(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   int dst_width);
void ScaleRowDown34_Any_WASMSIMD(const uint8_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint8_t* dst_ptr,
                                 int dst_width);
void ScaleRowDown34_0_Box_Any_WASMSIMD(const uint8_t* src_ptr,
                                       ptrdiff_t src_stride,
                                       uint8_t* dst_ptr,
                                       int dst_width);
void ScaleRowDown34_1_Box_Any_WASMSIMD(const uint8_t* src_ptr,
                                       ptrdiff_t src_stride,
                                       uint8_t* dst_ptr,
                                       int dst_width);
void ScaleRowDown38_Any_WASMSIMD(const uint8_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint8_t* dst_ptr,
                                 int dst_width);
void ScaleRowDown38_3_Box_Any_WASMSIMD(const uint8_t* src_ptr,
                                       ptrdiff_t src_stride,
                                       uint8_t* dst_ptr,
                                       int dst_width);
void ScaleRowDown38_2_Box_Any_WASMSIMD(const uint8_t* src_ptr,
                                       ptrdiff_t src_stride,
                                       uint8_t* dst_ptr,
                                       int dst_width);
void ScaleAddRow_WASMSIMD(const uint8_t* src_ptr,
                          uint16_t* dst_ptr,
                          int src_width);
void ScaleAddRow_Any_WASMSIMD(const uint8_t* src_ptr,
                              uint16_t* dst_ptr,
                              int src_width);
void ScaleAddRow_16_WASMSIMD(const uint16_t* src_ptr,
                             uint32_t* dst_ptr,
                             int src_width);
void ScaleAddRow_16_Any_WASMSIMD(const uint16_t* src_ptr,
                                 uint32_t* dst_ptr,
                                 int src_width);
void ScaleFilterCols_WASMSIMD(uint8_t* dst_ptr,
                              const uint8_t* src_ptr,
                              int dst_width,
                              int x,
                              int dx);
void ScaleFilterCols_16_WASMSIMD(uint16_t* dst_ptr,
                                 const uint16_t* src_ptr,
                                 int dst_width,
                                 int x,
                                 int dx);
void ScaleUVFilterCols_WASMSIMD(uint8_t* dst_uv,
                                const uint8_t* src_uv,
                                int dst_width,
                                int x,
                                int dx);
void ScaleARGBRowDown2_WASMSIMD(const uint8_t* src_argb,
                                ptrdiff_t src_stride,
                                uint8_t* dst_argb,
                                int dst_width);
void ScaleARGBRowDown2Box_WASMSIMD(const uint8_t* src_argb,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_argb,
                                   int dst_width);
void ScaleARGBRowDown2_Any_WASMSIMD(const uint8_t* src_ptr,
                                    ptrdiff_t src_stride,
                                    uint8_t* dst_ptr,
                                    int dst_width);
void ScaleARGBRowDown2Box_Any_WASMSIMD(const uint8_t* src_ptr,
                                       ptrdiff_t src_stride,
                                       uint8_t* dst_ptr,
                                       int dst_width);
void ScaleARGBRowDownEven_WASMSIMD(const uint8_t* src_argb,
                                   ptrdiff_t src_stride,
                                   int src_stepx,
                                   uint8_t* dst_argb,
                                   int dst_width);
void ScaleARGBRowDownEvenBox_WASMSIMD(const uint8_t* src_argb,
                                      ptrdiff_t src_stride,
                                      int src_stepx,
                                      uint8_t* dst_argb,
                                      int dst_width);
void ScaleARGBRowDownEven_Any_WASMSIMD(const uint8_t* src_ptr,
                                       ptrdiff_t src_stride,
                                       int src_stepx,
                                       uint8_t* dst_ptr,
                                       int dst_width);
void ScaleARGBRowDownEvenBox_Any_WASMSIMD(const uint8_t* src_ptr,
                                          ptrdiff_t src_stride,
                                          int src_stepx,
                                          uint8_t* dst_ptr,
                                          int dst_width);
void ScaleARGBCols_WASMSIMD(uint8_t* dst_argb,
                            const uint8_t* src_argb,
                            int dst_width,
                            int x,
                            int dx);
void ScaleARGBCols_Any_WASMSIMD(uint8_t* dst_ptr,
                                const uint8_t* src_ptr,
                                int dst_width,
                                int x,
                                int dx);
void ScaleARGBFilterCols_WASMSIMD(uint8_t* dst_argb,
                                  const uint8_t* src_argb,
                                  int dst_width,
                                  int x,
                                  int dx);
void ScaleARGBColsUp2_WASMSIMD(uint8_t* dst_argb,
                               const uint8_t* src_argb,
                               int dst_width,
                               int x,
                               int dx);
void ScaleRowDown34_RELAXEDSIMD(const uint8_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint8_t* dst_ptr,
                                int dst_width);
void ScaleRowDown34_0_Box_RELAXEDSIMD(const uint8_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint8_t* dst_ptr,
                                      int dst_width);
void ScaleRowDown34_1_Box_RELAXEDSIMD(const uint8_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint8_t* dst_ptr,
                                      int dst_width);
void ScaleRowDown38_RELAXEDSIMD(const uint8_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint8_t* dst_ptr,
                                int dst_width);
void ScaleRowDown38_3_Box_RELAXEDSIMD(const uint8_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint8_t* dst_ptr,
                                      int dst_width);
void ScaleRowDown38_2_Box_RELAXEDSIMD(const uint8_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint8_t* dst_ptr,
                                      int dst_width);
void ScaleRowDown34_Any_RELAXEDSIMD(const uint8_t* src_ptr,
                                    ptrdiff_t src_stride,
                                    uint8_t* dst_ptr,
                                    int dst_width);
void ScaleRowDown34_0_Box_Any_RELAXEDSIMD(const uint8_t* src_ptr,
                                          ptrdiff_t src_stride,
                                          uint8_t* dst_ptr,
                                          int dst_width);
void ScaleRowDown34_1_Box_Any_RELAXEDSIMD(const uint8_t* src_ptr,
                                          ptrdiff_t src_stride,
                                          uint8_t* dst_ptr,
                                          int dst_width);
void ScaleRowDown38_Any_RELAXEDSIMD(const uint8_t* src_ptr,
                                    ptrdiff_t src_stride,
                                    uint8_t* dst_ptr,
                                    int dst_width);
void ScaleRowDown38_3_Box_Any_RELAXEDSIMD(const uint8_t* src_ptr,
                                          ptrdiff_t src_stride,
                                          uint8_t* dst_ptr,
                                          int dst_width);
void ScaleRowDown38_2_Box_Any_RELAXEDSIMD(const uint8_t* src_ptr,
                                          ptrdiff_t src_stride,
                                          uint8_t* dst_ptr,
                                          int dst_width);
void ScaleUVRowDown2Box_WASMSIMD(const uint8_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint8_t* dst_uv,
                                 int dst_width);
void ScaleUVRowDown2Box_Any_WASMSIMD(const uint8_t* src_ptr,
                                     ptrdiff_t src_stride,
                                     uint8_t* dst_ptr,
                                     int dst_width);
void ScaleUVRowDownEven_WASMSIMD(const uint8_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 int src_stepx,
                                 uint8_t* dst_ptr,
                                 int dst_width);
void ScaleUVRowDownEven_Any_WASMSIMD(const uint8_t* src_ptr,
                                     ptrdiff_t src_stride,
                                     int src_stepx,
                                     uint8_t* dst_ptr,
                                     int dst_width);
void ScaleRowUp2_Linear_WASMSIMD(const uint8_t* src_ptr,
                                 uint8_t* dst_ptr,
                                 int dst_width);
void ScaleRowUp2_Linear_RELAXEDSIMD(const uint8_t* src_ptr,
                                    uint8_t* dst_ptr,
                                    int dst_width);
void ScaleRowUp2_Linear_Any_WASMSIMD(const uint8_t* src_ptr,
                                     uint8_t* dst_ptr,
                                     int dst_width);
void ScaleRowUp2_Linear_Any_RELAXEDSIMD(const uint8_t* src_ptr,
                                        uint8_t* dst_ptr,
                                        int dst_width);
void ScaleRowUp2_Bilinear_WASMSIMD(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   ptrdiff_t dst_stride,
                                   int dst_width);
void ScaleRowUp2_Bilinear_RELAXEDSIMD(const uint8_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint8_t* dst_ptr,
                                      ptrdiff_t dst_stride,
                                      int dst_width);
void ScaleRowUp2_Bilinear_Any_WASMSIMD(const uint8_t* src_ptr,
                                       ptrdiff_t src_stride,
                                       uint8_t* dst_ptr,
                                       ptrdiff_t dst_stride,
                                       int dst_width);
void ScaleRowUp2_Bilinear_Any_RELAXEDSIMD(const uint8_t* src_ptr,
                                          ptrdiff_t src_stride,
                                          uint8_t* dst_ptr,
                                          ptrdiff_t dst_stride,
                                          int dst_width);
void ScaleUVRowUp2_Linear_WASMSIMD(const uint8_t* src_ptr,
                                   uint8_t* dst_ptr,
                                   int dst_width);
void ScaleUVRowUp2_Linear_RELAXEDSIMD(const uint8_t* src_ptr,
                                      uint8_t* dst_ptr,
                                      int dst_width);
void ScaleUVRowUp2_Linear_Any_WASMSIMD(const uint8_t* src_ptr,
                                       uint8_t* dst_ptr,
                                       int dst_width);
void ScaleUVRowUp2_Linear_Any_RELAXEDSIMD(const uint8_t* src_ptr,
                                          uint8_t* dst_ptr,
                                          int dst_width);
void ScaleUVRowUp2_Bilinear_WASMSIMD(const uint8_t* src_ptr,
                                     ptrdiff_t src_stride,
                                     uint8_t* dst_ptr,
                                     ptrdiff_t dst_stride,
                                     int dst_width);
void ScaleUVRowUp2_Bilinear_RELAXEDSIMD(const uint8_t* src_ptr,
                                        ptrdiff_t src_stride,
                                        uint8_t* dst_ptr,
                                        ptrdiff_t dst_stride,
                                        int dst_width);
void ScaleUVRowUp2_Bilinear_Any_WASMSIMD(const uint8_t* src_ptr,
                                         ptrdiff_t src_stride,
                                         uint8_t* dst_ptr,
                                         ptrdiff_t dst_stride,
                                         int dst_width);
void ScaleUVRowUp2_Bilinear_Any_RELAXEDSIMD(const uint8_t* src_ptr,
                                            ptrdiff_t src_stride,
                                            uint8_t* dst_ptr,
                                            ptrdiff_t dst_stride,
                                            int dst_width);
void ScaleRowDown4_16_WASMSIMD(const uint16_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint16_t* dst_ptr,
                               int dst_width);
void ScaleRowDown4Box_16_WASMSIMD(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width);
void ScaleRowDown4_16_Any_WASMSIMD(const uint16_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint16_t* dst_ptr,
                                   int dst_width);
void ScaleRowDown4Box_16_Any_WASMSIMD(const uint16_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint16_t* dst_ptr,
                                      int dst_width);
void ScaleRowDown34_16_WASMSIMD(const uint16_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint16_t* dst_ptr,
                                int dst_width);
void ScaleRowDown34_0_Box_16_WASMSIMD(const uint16_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint16_t* dst_ptr,
                                      int dst_width);
void ScaleRowDown34_1_Box_16_WASMSIMD(const uint16_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint16_t* dst_ptr,
                                      int dst_width);
void ScaleRowDown34_16_Any_WASMSIMD(const uint16_t* src_ptr,
                                    ptrdiff_t src_stride,
                                    uint16_t* dst_ptr,
                                    int dst_width);
void ScaleRowDown34_0_Box_16_Any_WASMSIMD(const uint16_t* src_ptr,
                                          ptrdiff_t src_stride,
                                          uint16_t* dst_ptr,
                                          int dst_width);
void ScaleRowDown34_1_Box_16_Any_WASMSIMD(const uint16_t* src_ptr,
                                          ptrdiff_t src_stride,
                                          uint16_t* dst_ptr,
                                          int dst_width);
void ScaleRowDown38_16_WASMSIMD(const uint16_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint16_t* dst_ptr,
                                int dst_width);
void ScaleRowDown38_2_Box_16_WASMSIMD(const uint16_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint16_t* dst_ptr,
                                      int dst_width);
void ScaleRowDown38_3_Box_16_WASMSIMD(const uint16_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint16_t* dst_ptr,
                                      int dst_width);
void ScaleRowDown38_16_Any_WASMSIMD(const uint16_t* src_ptr,
                                    ptrdiff_t src_stride,
                                    uint16_t* dst_ptr,
                                    int dst_width);
void ScaleRowDown38_2_Box_16_Any_WASMSIMD(const uint16_t* src_ptr,
                                          ptrdiff_t src_stride,
                                          uint16_t* dst_ptr,
                                          int dst_width);
void ScaleRowDown38_3_Box_16_Any_WASMSIMD(const uint16_t* src_ptr,
                                          ptrdiff_t src_stride,
                                          uint16_t* dst_ptr,
                                          int dst_width);
void ScaleRowUp2_Linear_16_WASMSIMD(const uint16_t* src_ptr,
                                    uint16_t* dst_ptr,
                                    int dst_width);
void ScaleRowUp2_Linear_16_Any_WASMSIMD(const uint16_t* src_ptr,
                                        uint16_t* dst_ptr,
                                        int dst_width);
void ScaleRowUp2_Bilinear_16_WASMSIMD(const uint16_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint16_t* dst_ptr,
                                      ptrdiff_t dst_stride,
                                      int dst_width);
void ScaleRowUp2_Bilinear_16_Any_WASMSIMD(const uint16_t* src_ptr,
                                          ptrdiff_t src_stride,
                                          uint16_t* dst_ptr,
                                          ptrdiff_t dst_stride,
                                          int dst_width);
void ScaleUVRowUp2_Linear_16_WASMSIMD(const uint16_t* src_ptr,
                                      uint16_t* dst_ptr,
                                      int dst_width);
void ScaleUVRowUp2_Linear_16_Any_WASMSIMD(const uint16_t* src_ptr,
                                          uint16_t* dst_ptr,
                                          int dst_width);
void ScaleUVRowUp2_Bilinear_16_WASMSIMD(const uint16_t* src_ptr,
                                        ptrdiff_t src_stride,
                                        uint16_t* dst_ptr,
                                        ptrdiff_t dst_stride,
                                        int dst_width);
void ScaleUVRowUp2_Bilinear_16_Any_WASMSIMD(const uint16_t* src_ptr,
                                            ptrdiff_t src_stride,
                                            uint16_t* dst_ptr,
                                            ptrdiff_t dst_stride,
                                            int dst_width);
void ScaleCols_WASMSIMD(uint8_t* dst_ptr,
                        const uint8_t* src_ptr,
                        int dst_width,
                        int x,
                        int dx);
void ScaleCols_16_WASMSIMD(uint16_t* dst_ptr,
                           const uint16_t* src_ptr,
                           int dst_width,
                           int x,
                           int dx);
void ScaleColsUp2_WASMSIMD(uint8_t* dst_ptr,
                           const uint8_t* src_ptr,
                           int dst_width,
                           int x,
                           int dx);
void ScaleColsUp2_16_WASMSIMD(uint16_t* dst_ptr,
                              const uint16_t* src_ptr,
                              int dst_width,
                              int x,
                              int dx);
void ScaleUVRowDownEvenBox_WASMSIMD(const uint8_t* src_ptr,
                                    ptrdiff_t src_stride,
                                    int src_stepx,
                                    uint8_t* dst_ptr,
                                    int dst_width);
void ScaleUVRowDownEvenBox_Any_WASMSIMD(const uint8_t* src_ptr,
                                        ptrdiff_t src_stride,
                                        int src_stepx,
                                        uint8_t* dst_ptr,
                                        int dst_width);
void ScaleAddCols1_WASMSIMD(int dst_width,
                            int boxheight,
                            int x,
                            int dx,
                            const uint16_t* src_ptr,
                            uint8_t* dst_ptr);
void ScaleAddCols1_Any_WASMSIMD(int dst_width,
                                int boxheight,
                                int x,
                                int dx,
                                const uint16_t* src_ptr,
                                uint8_t* dst_ptr);
void ScaleAddCols2_WASMSIMD(int dst_width,
                            int boxheight,
                            int x,
                            int dx,
                            const uint16_t* src_ptr,
                            uint8_t* dst_ptr);
void ScaleAddCols2_Any_WASMSIMD(int dst_width,
                                int boxheight,
                                int x,
                                int dx,
                                const uint16_t* src_ptr,
                                uint8_t* dst_ptr);
void ScaleAddCols3_WASMSIMD(int dst_width,
                            int scaleval,
                            const uint16_t* src_ptr,
                            uint8_t* dst_ptr);
void ScaleAddCols3_Any_WASMSIMD(int dst_width,
                                int scaleval,
                                const uint16_t* src_ptr,
                                uint8_t* dst_ptr);
void ScaleAddCols4_WASMSIMD(int dst_width,
                            int scaleval,
                            const uint16_t* src_ptr,
                            uint8_t* dst_ptr);
void ScaleAddCols4_Any_WASMSIMD(int dst_width,
                                int scaleval,
                                const uint16_t* src_ptr,
                                uint8_t* dst_ptr);
void ScaleAddCols1_16_WASMSIMD(int dst_width,
                               int boxheight,
                               int x,
                               int dx,
                               const uint32_t* src_ptr,
                               uint16_t* dst_ptr);
void ScaleAddCols2_16_WASMSIMD(int dst_width,
                               int boxheight,
                               int x,
                               int dx,
                               const uint32_t* src_ptr,
                               uint16_t* dst_ptr);
void ScaleAddCols_Large_WASMSIMD(int dst_width,
                                 int boxheight,
                                 int x,
                                 int dx,
                                 int channels,
                                 const uint32_t* src_ptr,
                                 uint8_t* dst_ptr);
void ScaleAddCols_Large_16_WASMSIMD(int dst_width,
                                    int boxheight,
                                    int x,
                                    int dx,
                                    int channels,
                                    const uint32_t* src_ptr,
                                    uint16_t* dst_ptr);

void ScaleAddRow_HVX(const uint8_t* src_ptr, uint16_t* dst_ptr, int src_width);
void ScaleAddRow_16_HVX(const uint16_t* src_ptr,
                        uint32_t* dst_ptr,
                        int src_width);
void ScaleRowDown2_HVX(const uint8_t* src_ptr,
                       ptrdiff_t src_stride,
                       uint8_t* dst,
                       int dst_width);
void ScaleRowDown2Box_HVX(const uint8_t* src_ptr,
                          ptrdiff_t src_stride,
                          uint8_t* dst,
                          int dst_width);
void ScaleRowDown2_16_HVX(const uint16_t* src_ptr,
                          ptrdiff_t src_stride,
                          uint16_t* dst,
                          int dst_width);
void ScaleRowDown2Box_16_HVX(const uint16_t* src_ptr,
                             ptrdiff_t src_stride,
                             uint16_t* dst,
                             int dst_width);
void ScaleRowDown4_HVX(const uint8_t* src_ptr,
                       ptrdiff_t src_stride,
                       uint8_t* dst_ptr,
                       int dst_width);
void ScaleRowDown4Box_HVX(const uint8_t* src_ptr,
                          ptrdiff_t src_stride,
                          uint8_t* dst_ptr,
                          int dst_width);
void ScaleARGBRowDown2_HVX(const uint8_t* src_argb,
                           ptrdiff_t src_stride,
                           uint8_t* dst_argb,
                           int dst_width);
void ScaleARGBRowDown2Box_HVX(const uint8_t* src_argb,
                              ptrdiff_t src_stride,
                              uint8_t* dst_argb,
                              int dst_width);
void ScaleUVRowDown2Box_HVX(const uint8_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint8_t* dst_uv,
                            int dst_width);
void ScaleFilterCols_HVX(uint8_t* dst_ptr,
                         const uint8_t* src_ptr,
                         int dst_width,
                         int x,
                         int dx);
void ScaleFilterCols_16_HVX(uint16_t* dst_ptr,
                            const uint16_t* src_ptr,
                            int dst_width,
                            int x,
                            int dx);
void ScaleARGBFilterCols_HVX(uint8_t* dst_argb,
                             const uint8_t* src_argb,
                             int dst_width,
                             int x,
                             int dx);
void ScaleUVFilterCols_HVX(uint8_t* dst_uv,
                           const uint8_t* src_uv,
                           int dst_width,
                           int x,
                           int dx);
void ScaleRowDown4_16_HVX(const uint16_t* src_ptr,
                          ptrdiff_t src_stride,
                          uint16_t* dst_ptr,
                          int dst_width);
void ScaleRowDown4_16_Any_HVX(const uint16_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint16_t* dst_ptr,
                              int dst_width);
void ScaleRowDown4Box_16_HVX(const uint16_t* src_ptr,
                             ptrdiff_t src_stride,
                             uint16_t* dst_ptr,
                             int dst_width);
void ScaleRowDown4Box_16_Any_HVX(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* dst_ptr,
                                 int dst_width);
void ScaleRowDown34_HVX(const uint8_t* src_ptr,
                        ptrdiff_t src_stride,
                        uint8_t* dst_ptr,
                        int dst_width);
void ScaleRowDown34_Any_HVX(const uint8_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint8_t* dst_ptr,
                            int dst_width);
void ScaleRowDown34_0_Box_HVX(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* dst_ptr,
                              int dst_width);
void ScaleRowDown34_0_Box_Any_HVX(const uint8_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint8_t* dst_ptr,
                                  int dst_width);
void ScaleRowDown34_1_Box_HVX(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* dst_ptr,
                              int dst_width);
void ScaleRowDown34_1_Box_Any_HVX(const uint8_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint8_t* dst_ptr,
                                  int dst_width);
void ScaleRowDown34_16_HVX(const uint16_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint16_t* dst_ptr,
                           int dst_width);
void ScaleRowDown34_16_Any_HVX(const uint16_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint16_t* dst_ptr,
                               int dst_width);
void ScaleRowDown34_0_Box_16_HVX(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* dst_ptr,
                                 int dst_width);
void ScaleRowDown34_0_Box_16_Any_HVX(const uint16_t* src_ptr,
                                     ptrdiff_t src_stride,
                                     uint16_t* dst_ptr,
                                     int dst_width);
void ScaleRowDown34_1_Box_16_HVX(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* dst_ptr,
                                 int dst_width);
void ScaleRowDown34_1_Box_16_Any_HVX(const uint16_t* src_ptr,
                                     ptrdiff_t src_stride,
                                     uint16_t* dst_ptr,
                                     int dst_width);
void ScaleRowDown38_HVX(const uint8_t* src_ptr,
                        ptrdiff_t src_stride,
                        uint8_t* dst_ptr,
                        int dst_width);
void ScaleRowDown38_Any_HVX(const uint8_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint8_t* dst_ptr,
                            int dst_width);
void ScaleRowDown38_2_Box_HVX(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* dst_ptr,
                              int dst_width);
void ScaleRowDown38_2_Box_Any_HVX(const uint8_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint8_t* dst_ptr,
                                  int dst_width);
void ScaleRowDown38_3_Box_HVX(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* dst_ptr,
                              int dst_width);
void ScaleRowDown38_3_Box_Any_HVX(const uint8_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint8_t* dst_ptr,
                                  int dst_width);
void ScaleRowDown38_16_HVX(const uint16_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint16_t* dst_ptr,
                           int dst_width);
void ScaleRowDown38_16_Any_HVX(const uint16_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint16_t* dst_ptr,
                               int dst_width);
void ScaleRowDown38_2_Box_16_HVX(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* dst_ptr,
                                 int dst_width);
void ScaleRowDown38_2_Box_16_Any_HVX(const uint16_t* src_ptr,
                                     ptrdiff_t src_stride,
                                     uint16_t* dst_ptr,
                                     int dst_width);
void ScaleRowDown38_3_Box_16_HVX(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* dst_ptr,
                                 int dst_width);
void ScaleRowDown38_3_Box_16_Any_HVX(const uint16_t* src_ptr,
                                     ptrdiff_t src_stride,
                                     uint16_t* dst_ptr,
                                     int dst_width);
void ScaleRowUp2_Linear_HVX(const uint8_t* src_ptr,
                            uint8_t* dst_ptr,
                            int dst_width);
void ScaleRowUp2_Bilinear_HVX(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* dst_ptr,
                              ptrdiff_t dst_stride,
                              int dst_width);
void ScaleRowUp2_Linear_16_HVX(const uint16_t* src_ptr,
                               uint16_t* dst_ptr,
                               int dst_width);
void ScaleRowUp2_Bilinear_16_HVX(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* dst_ptr,
                                 ptrdiff_t dst_stride,
                                 int dst_width);
void ScaleUVRowUp2_Linear_HVX(const uint8_t* src_ptr,
                              uint8_t* dst_ptr,
                              int dst_width);
void ScaleUVRowUp2_Bilinear_HVX(const uint8_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint8_t* dst_ptr,
                                ptrdiff_t dst_stride,
                                int dst_width);
void ScaleUVRowUp2_Linear_16_HVX(const uint16_t* src_ptr,
                                 uint16_t* dst_ptr,
                                 int dst_width);
void ScaleUVRowUp2_Bilinear_16_HVX(const uint16_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint16_t* dst_ptr,
                                   ptrdiff_t dst_stride,
                                   int dst_width);
void ScaleCols_HVX(uint8_t* dst_ptr,
                   const uint8_t* src_ptr,
                   int dst_width,
                   int x,
                   int dx);
void ScaleCols_16_HVX(uint16_t* dst_ptr,
                      const uint16_t* src_ptr,
                      int dst_width,
                      int x,
                      int dx);
void ScaleColsUp2_HVX(uint8_t* dst_ptr,
                      const uint8_t* src_ptr,
                      int dst_width,
                      int x,
                      int dx);
void ScaleColsUp2_16_HVX(uint16_t* dst_ptr,
                         const uint16_t* src_ptr,
                         int dst_width,
                         int x,
                         int dx);
void ScaleARGBRowDownEven_HVX(const uint8_t* src_argb,
                              ptrdiff_t src_stride,
                              int src_stepx,
                              uint8_t* dst_argb,
                              int dst_width);
void ScaleARGBRowDownEvenBox_HVX(const uint8_t* src_argb,
                                 ptrdiff_t src_stride,
                                 int src_stepx,
                                 uint8_t* dst_argb,
                                 int dst_width);
void ScaleARGBCols_HVX(uint8_t* dst_argb,
                       const uint8_t* src_argb,
                       int dst_width,
                       int x,
                       int dx);
void ScaleARGBColsUp2_HVX(uint8_t* dst_argb,
                          const uint8_t* src_argb,
                          int dst_width,
                          int x,
                          int dx);
void ScaleUVRowDownEven_HVX(const uint8_t* src_uv,
                            ptrdiff_t src_stride,
                            int src_stepx,
                            uint8_t* dst_uv,
                            int dst_width);
void ScaleUVRowDownEvenBox_HVX(const uint8_t* src_uv,
                               ptrdiff_t src_stride,
                               int src_stepx,
                               uint8_t* dst_uv,
                               int dst_width);
void ScaleAddCols1_HVX(int dst_width,
                       int boxheight,
                       int x,
                       int dx,
                       const uint16_t* src_ptr,
                       uint8_t* dst_ptr);
void ScaleAddCols2_HVX(int dst_width,
                       int boxheight,
                       int x,
                       int dx,
                       const uint16_t* src_ptr,
                       uint8_t* dst_ptr);
void ScaleAddCols3_HVX(int dst_width,
                       int scaleval,
                       const uint16_t* src_ptr,
                       uint8_t* dst_ptr);
void ScaleAddCols4_HVX(int dst_width,
                       int scaleval,
                       const uint16_t* src_ptr,
                       uint8_t* dst_ptr);
void ScaleAddCols1_16_HVX(int dst_width,
                          int boxheight,
                          int x,
                          int dx,
                          const uint32_t* src_ptr,
                          uint16_t* dst_ptr);
void ScaleAddCols2_16_HVX(int dst_width,
                          int boxheight,
                          int x,
                          int dx,
                          const uint32_t* src_ptr,
                          uint16_t* dst_ptr);
void ScaleAddCols_Large_HVX(int dst_width,
                            int boxheight,
                            int x,
                            int dx,
                            int channels,
                            const uint32_t* src_ptr,
                            uint8_t* dst_ptr);
void ScaleAddCols_Large_16_HVX(int dst_width,
                               int boxheight,
                               int x,
                               int dx,
                               int channels,
                               const uint32_t* src_ptr,
                               uint16_t* dst_ptr);

// Down4Box SIMD row functions (Planar, ARGB, UV, UV_16).
void ScaleRowDown4_16_SSE2(const uint16_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint16_t* dst_ptr,
                           int dst_width);
void ScaleRowDown4Box_16_SSE2(const uint16_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint16_t* dst_ptr,
                              int dst_width);
void ScaleRowDown4_16_Any_SSE2(const uint16_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint16_t* dst_ptr,
                               int dst_width);
void ScaleRowDown4Box_16_Any_SSE2(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width);
void ScaleRowDown4Box_AVXVNNI(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* dst_ptr,
                              int dst_width);
void ScaleRowDown4Box_Any_AVXVNNI(const uint8_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint8_t* dst_ptr,
                                  int dst_width);
void ScaleRowDown4Box_AVX512BW(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width);
void ScaleRowDown4Box_AVX512VNNI(const uint8_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint8_t* dst_ptr,
                                 int dst_width);
void ScaleRowDown4Box_16_AVX512BW(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width);
void ScaleRowDown4Box_NEON_DotProd(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   int dst_width);
void ScaleRowDown4Box_Any_NEON_DotProd(const uint8_t* src_ptr,
                                       ptrdiff_t src_stride,
                                       uint8_t* dst_ptr,
                                       int dst_width);
void ScaleRowDown4Box_SME(const uint8_t* src_ptr,
                          ptrdiff_t src_stride,
                          uint8_t* dst_ptr,
                          int dst_width);
void ScaleRowDown4Box_16_SME(const uint16_t* src_ptr,
                             ptrdiff_t src_stride,
                             uint16_t* dst_ptr,
                             int dst_width);

void ScaleARGBRowDown4Box_SSE2(const uint8_t* src_argb,
                               ptrdiff_t src_stride,
                               uint8_t* dst_argb,
                               int dst_width);
void ScaleARGBRowDown4Box_Any_SSE2(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   int dst_width);
void ScaleARGBRowDown4Box_AVX2(const uint8_t* src_argb,
                               ptrdiff_t src_stride,
                               uint8_t* dst_argb,
                               int dst_width);
void ScaleARGBRowDown4Box_Any_AVX2(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   int dst_width);
void ScaleARGBRowDown4Box_AVXVNNI(const uint8_t* src_argb,
                                  ptrdiff_t src_stride,
                                  uint8_t* dst_argb,
                                  int dst_width);
void ScaleARGBRowDown4Box_Any_AVXVNNI(const uint8_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint8_t* dst_ptr,
                                      int dst_width);
void ScaleARGBRowDown4Box_AVX512BW(const uint8_t* src_argb,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_argb,
                                   int dst_width);
void ScaleARGBRowDown4Box_AVX512VNNI(const uint8_t* src_argb,
                                     ptrdiff_t src_stride,
                                     uint8_t* dst_argb,
                                     int dst_width);
void ScaleARGBRowDown4Box_NEON(const uint8_t* src_argb,
                               ptrdiff_t src_stride,
                               uint8_t* dst_argb,
                               int dst_width);
void ScaleARGBRowDown4Box_Any_NEON(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   int dst_width);
void ScaleARGBRowDown4Box_SME(const uint8_t* src_argb,
                              ptrdiff_t src_stride,
                              uint8_t* dst_argb,
                              int dst_width);
void ScaleARGBRowDown4Box_RVV(const uint8_t* src_argb,
                              ptrdiff_t src_stride,
                              uint8_t* dst_argb,
                              int dst_width);
void ScaleARGBRowDown4Box_HVX(const uint8_t* src_argb,
                              ptrdiff_t src_stride,
                              uint8_t* dst_argb,
                              int dst_width);
void ScaleARGBRowDown4Box_WASMSIMD(const uint8_t* src_argb,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_argb,
                                   int dst_width);
void ScaleARGBRowDown4Box_Any_WASMSIMD(const uint8_t* src_ptr,
                                       ptrdiff_t src_stride,
                                       uint8_t* dst_ptr,
                                       int dst_width);
void ScaleARGBRowDown4Box_LSX(const uint8_t* src_argb,
                              ptrdiff_t src_stride,
                              uint8_t* dst_argb,
                              int dst_width);
void ScaleARGBRowDown4Box_Any_LSX(const uint8_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint8_t* dst_ptr,
                                  int dst_width);
void ScaleARGBRowDown4Box_LASX(const uint8_t* src_argb,
                               ptrdiff_t src_stride,
                               uint8_t* dst_argb,
                               int dst_width);
void ScaleARGBRowDown4Box_Any_LASX(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   int dst_width);

void ScaleUVRowDown4Box_SSE2(const uint8_t* src_uv,
                             ptrdiff_t src_stride,
                             uint8_t* dst_uv,
                             int dst_width);
void ScaleUVRowDown4Box_Any_SSE2(const uint8_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint8_t* dst_ptr,
                                 int dst_width);
void ScaleUVRowDown4Box_AVX2(const uint8_t* src_uv,
                             ptrdiff_t src_stride,
                             uint8_t* dst_uv,
                             int dst_width);
void ScaleUVRowDown4Box_Any_AVX2(const uint8_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint8_t* dst_ptr,
                                 int dst_width);
void ScaleUVRowDown4Box_AVXVNNI(const uint8_t* src_uv,
                                ptrdiff_t src_stride,
                                uint8_t* dst_uv,
                                int dst_width);
void ScaleUVRowDown4Box_Any_AVXVNNI(const uint8_t* src_ptr,
                                    ptrdiff_t src_stride,
                                    uint8_t* dst_ptr,
                                    int dst_width);
void ScaleUVRowDown4Box_AVX512BW(const uint8_t* src_uv,
                                 ptrdiff_t src_stride,
                                 uint8_t* dst_uv,
                                 int dst_width);
void ScaleUVRowDown4Box_AVX512VNNI(const uint8_t* src_uv,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_uv,
                                   int dst_width);
void ScaleUVRowDown4Box_NEON(const uint8_t* src_uv,
                             ptrdiff_t src_stride,
                             uint8_t* dst_uv,
                             int dst_width);
void ScaleUVRowDown4Box_Any_NEON(const uint8_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint8_t* dst_ptr,
                                 int dst_width);
void ScaleUVRowDown4Box_NEON_DotProd(const uint8_t* src_uv,
                                     ptrdiff_t src_stride,
                                     uint8_t* dst_uv,
                                     int dst_width);
void ScaleUVRowDown4Box_Any_NEON_DotProd(const uint8_t* src_ptr,
                                         ptrdiff_t src_stride,
                                         uint8_t* dst_ptr,
                                         int dst_width);
void ScaleUVRowDown4Box_SME(const uint8_t* src_uv,
                            ptrdiff_t src_stride,
                            uint8_t* dst_uv,
                            int dst_width);
void ScaleUVRowDown4Box_RVV(const uint8_t* src_uv,
                            ptrdiff_t src_stride,
                            uint8_t* dst_uv,
                            int dst_width);
void ScaleUVRowDown4Box_HVX(const uint8_t* src_uv,
                            ptrdiff_t src_stride,
                            uint8_t* dst_uv,
                            int dst_width);
void ScaleUVRowDown4Box_WASMSIMD(const uint8_t* src_uv,
                                 ptrdiff_t src_stride,
                                 uint8_t* dst_uv,
                                 int dst_width);
void ScaleUVRowDown4Box_Any_WASMSIMD(const uint8_t* src_ptr,
                                     ptrdiff_t src_stride,
                                     uint8_t* dst_ptr,
                                     int dst_width);
void ScaleUVRowDown4Box_LSX(const uint8_t* src_uv,
                            ptrdiff_t src_stride,
                            uint8_t* dst_uv,
                            int dst_width);
void ScaleUVRowDown4Box_Any_LSX(const uint8_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint8_t* dst_ptr,
                                int dst_width);
void ScaleUVRowDown4Box_LASX(const uint8_t* src_uv,
                             ptrdiff_t src_stride,
                             uint8_t* dst_uv,
                             int dst_width);
void ScaleUVRowDown4Box_Any_LASX(const uint8_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint8_t* dst_ptr,
                                 int dst_width);

void ScaleUVRowDown4Box_16_SSE2(const uint16_t* src_uv,
                                ptrdiff_t src_stride,
                                uint16_t* dst_uv,
                                int dst_width);
void ScaleUVRowDown4Box_16_Any_SSE2(const uint16_t* src_ptr,
                                    ptrdiff_t src_stride,
                                    uint16_t* dst_ptr,
                                    int dst_width);
void ScaleUVRowDown4Box_16_AVX2(const uint16_t* src_uv,
                                ptrdiff_t src_stride,
                                uint16_t* dst_uv,
                                int dst_width);
void ScaleUVRowDown4Box_16_Any_AVX2(const uint16_t* src_ptr,
                                    ptrdiff_t src_stride,
                                    uint16_t* dst_ptr,
                                    int dst_width);
void ScaleUVRowDown4Box_16_AVX512BW(const uint16_t* src_uv,
                                    ptrdiff_t src_stride,
                                    uint16_t* dst_uv,
                                    int dst_width);
void ScaleUVRowDown4Box_16_NEON(const uint16_t* src_uv,
                                ptrdiff_t src_stride,
                                uint16_t* dst_uv,
                                int dst_width);
void ScaleUVRowDown4Box_16_Any_NEON(const uint16_t* src_ptr,
                                    ptrdiff_t src_stride,
                                    uint16_t* dst_ptr,
                                    int dst_width);
void ScaleUVRowDown4Box_16_SME(const uint16_t* src_uv,
                               ptrdiff_t src_stride,
                               uint16_t* dst_uv,
                               int dst_width);
void ScaleUVRowDown4Box_16_RVV(const uint16_t* src_uv,
                               ptrdiff_t src_stride,
                               uint16_t* dst_uv,
                               int dst_width);
void ScaleUVRowDown4Box_16_HVX(const uint16_t* src_uv,
                               ptrdiff_t src_stride,
                               uint16_t* dst_uv,
                               int dst_width);
void ScaleUVRowDown4Box_16_WASMSIMD(const uint16_t* src_uv,
                                    ptrdiff_t src_stride,
                                    uint16_t* dst_uv,
                                    int dst_width);
void ScaleUVRowDown4Box_16_Any_WASMSIMD(const uint16_t* src_ptr,
                                        ptrdiff_t src_stride,
                                        uint16_t* dst_ptr,
                                        int dst_width);
void ScaleUVRowDown4Box_16_LSX(const uint16_t* src_uv,
                               ptrdiff_t src_stride,
                               uint16_t* dst_uv,
                               int dst_width);
void ScaleUVRowDown4Box_16_Any_LSX(const uint16_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint16_t* dst_ptr,
                                   int dst_width);
void ScaleUVRowDown4Box_16_LASX(const uint16_t* src_uv,
                                ptrdiff_t src_stride,
                                uint16_t* dst_uv,
                                int dst_width);
void ScaleUVRowDown4Box_16_Any_LASX(const uint16_t* src_ptr,
                                    ptrdiff_t src_stride,
                                    uint16_t* dst_ptr,
                                    int dst_width);

// Even-step 2x2 box downsample for interleaved 16-bit UV.
void ScaleUVRowDownEvenBox_16_C(const uint16_t* src_uv,
                                ptrdiff_t src_stride,
                                int src_stepx,
                                uint16_t* dst_uv,
                                int dst_width);
void ScaleUVRowDownEvenBox_16_AVX2(const uint16_t* src_uv,
                                   ptrdiff_t src_stride,
                                   int src_stepx,
                                   uint16_t* dst_uv,
                                   int dst_width);
void ScaleUVRowDownEvenBox_16_Any_AVX2(const uint16_t* src_uv,
                                       ptrdiff_t src_stride,
                                       int src_stepx,
                                       uint16_t* dst_uv,
                                       int dst_width);
void ScaleUVRowDownEvenBox_16_NEON(const uint16_t* src_uv,
                                   ptrdiff_t src_stride,
                                   int src_stepx,
                                   uint16_t* dst_uv,
                                   int dst_width);
void ScaleUVRowDownEvenBox_16_Any_NEON(const uint16_t* src_uv,
                                       ptrdiff_t src_stride,
                                       int src_stepx,
                                       uint16_t* dst_uv,
                                       int dst_width);
void ScaleUVRowDownEvenBox_16_RVV(const uint16_t* src_uv,
                                  ptrdiff_t src_stride,
                                  int src_stepx,
                                  uint16_t* dst_uv,
                                  int dst_width);
void ScaleUVRowDownEvenBox_16_HVX(const uint16_t* src_uv,
                                  ptrdiff_t src_stride,
                                  int src_stepx,
                                  uint16_t* dst_uv,
                                  int dst_width);
void ScaleUVRowDownEvenBox_16_WASMSIMD(const uint16_t* src_uv,
                                       ptrdiff_t src_stride,
                                       int src_stepx,
                                       uint16_t* dst_uv,
                                       int dst_width);
void ScaleUVRowDownEvenBox_16_Any_WASMSIMD(const uint16_t* src_uv,
                                           ptrdiff_t src_stride,
                                           int src_stepx,
                                           uint16_t* dst_uv,
                                           int dst_width);
void ScaleUVRowDownEvenBox_16_LSX(const uint16_t* src_uv,
                                  ptrdiff_t src_stride,
                                  int src_stepx,
                                  uint16_t* dst_uv,
                                  int dst_width);
void ScaleUVRowDownEvenBox_16_Any_LSX(const uint16_t* src_uv,
                                      ptrdiff_t src_stride,
                                      int src_stepx,
                                      uint16_t* dst_uv,
                                      int dst_width);
void ScaleUVRowDownEvenBox_16_LASX(const uint16_t* src_uv,
                                   ptrdiff_t src_stride,
                                   int src_stepx,
                                   uint16_t* dst_uv,
                                   int dst_width);
void ScaleUVRowDownEvenBox_16_Any_LASX(const uint16_t* src_uv,
                                       ptrdiff_t src_stride,
                                       int src_stepx,
                                       uint16_t* dst_uv,
                                       int dst_width);

// 1/4 bilinear downsample using cascaded rounding average (vertical then
// horizontal on center pixels 4*i+1 and 4*i+2).
void ScaleRowDown4Bilinear_C(const uint8_t* src_ptr,
                             ptrdiff_t src_stride,
                             uint8_t* dst_ptr,
                             int dst_width);
void ScaleRowDown4Bilinear_AVX2(const uint8_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint8_t* dst_ptr,
                                int dst_width);
void ScaleRowDown4Bilinear_Any_AVX2(const uint8_t* src_ptr,
                                    ptrdiff_t src_stride,
                                    uint8_t* dst_ptr,
                                    int dst_width);
void ScaleRowDown4Bilinear_NEON(const uint8_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint8_t* dst_ptr,
                                int dst_width);
void ScaleRowDown4Bilinear_Any_NEON(const uint8_t* src_ptr,
                                    ptrdiff_t src_stride,
                                    uint8_t* dst_ptr,
                                    int dst_width);
void ScaleRowDown4Bilinear_RVV(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width);
void ScaleRowDown4Bilinear_HVX(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width);
void ScaleRowDown4Bilinear_Any_HVX(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   int dst_width);
void ScaleRowDown4Bilinear_WASMSIMD(const uint8_t* src_ptr,
                                    ptrdiff_t src_stride,
                                    uint8_t* dst_ptr,
                                    int dst_width);
void ScaleRowDown4Bilinear_Any_WASMSIMD(const uint8_t* src_ptr,
                                        ptrdiff_t src_stride,
                                        uint8_t* dst_ptr,
                                        int dst_width);
void ScaleRowDown4Bilinear_LSX(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width);
void ScaleRowDown4Bilinear_Any_LSX(const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_ptr,
                                   int dst_width);
void ScaleRowDown4Bilinear_LASX(const uint8_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint8_t* dst_ptr,
                                int dst_width);
void ScaleRowDown4Bilinear_Any_LASX(const uint8_t* src_ptr,
                                    ptrdiff_t src_stride,
                                    uint8_t* dst_ptr,
                                    int dst_width);
void ScaleRowDown4Bilinear_16_C(const uint16_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint16_t* dst_ptr,
                                int dst_width);
void ScaleRowDown4Bilinear_16_AVX2(const uint16_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint16_t* dst_ptr,
                                   int dst_width);
void ScaleRowDown4Bilinear_16_Any_AVX2(const uint16_t* src_ptr,
                                       ptrdiff_t src_stride,
                                       uint16_t* dst_ptr,
                                       int dst_width);
void ScaleRowDown4Bilinear_16_NEON(const uint16_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint16_t* dst_ptr,
                                   int dst_width);
void ScaleRowDown4Bilinear_16_Any_NEON(const uint16_t* src_ptr,
                                       ptrdiff_t src_stride,
                                       uint16_t* dst_ptr,
                                       int dst_width);
void ScaleRowDown4Bilinear_16_RVV(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width);
void ScaleRowDown4Bilinear_16_HVX(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width);
void ScaleRowDown4Bilinear_16_Any_HVX(const uint16_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint16_t* dst_ptr,
                                      int dst_width);
void ScaleRowDown4Bilinear_16_WASMSIMD(const uint16_t* src_ptr,
                                       ptrdiff_t src_stride,
                                       uint16_t* dst_ptr,
                                       int dst_width);
void ScaleRowDown4Bilinear_16_Any_WASMSIMD(const uint16_t* src_ptr,
                                           ptrdiff_t src_stride,
                                           uint16_t* dst_ptr,
                                           int dst_width);
void ScaleRowDown4Bilinear_16_LSX(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width);
void ScaleRowDown4Bilinear_16_Any_LSX(const uint16_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      uint16_t* dst_ptr,
                                      int dst_width);
void ScaleRowDown4Bilinear_16_LASX(const uint16_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint16_t* dst_ptr,
                                   int dst_width);
void ScaleRowDown4Bilinear_16_Any_LASX(const uint16_t* src_ptr,
                                       ptrdiff_t src_stride,
                                       uint16_t* dst_ptr,
                                       int dst_width);

// Interleaved UV box-filter column summation (handles integer and fractional
// dx).
void ScaleUVAddCols_C(int dst_width,
                      int boxheight,
                      int x,
                      int dx,
                      const uint16_t* src_uv,
                      uint8_t* dst_uv);
void ScaleUVAddCols_AVX2(int dst_width,
                         int boxheight,
                         int x,
                         int dx,
                         const uint16_t* src_uv,
                         uint8_t* dst_uv);
void ScaleUVAddCols_NEON(int dst_width,
                         int boxheight,
                         int x,
                         int dx,
                         const uint16_t* src_uv,
                         uint8_t* dst_uv);
void ScaleUVAddCols_RVV(int dst_width,
                        int boxheight,
                        int x,
                        int dx,
                        const uint16_t* src_uv,
                        uint8_t* dst_uv);
void ScaleUVAddCols_HVX(int dst_width,
                        int boxheight,
                        int x,
                        int dx,
                        const uint16_t* src_uv,
                        uint8_t* dst_uv);
void ScaleUVAddCols_WASMSIMD(int dst_width,
                             int boxheight,
                             int x,
                             int dx,
                             const uint16_t* src_uv,
                             uint8_t* dst_uv);
void ScaleUVAddCols_LSX(int dst_width,
                        int boxheight,
                        int x,
                        int dx,
                        const uint16_t* src_uv,
                        uint8_t* dst_uv);
void ScaleUVAddCols_LASX(int dst_width,
                         int boxheight,
                         int x,
                         int dx,
                         const uint16_t* src_uv,
                         uint8_t* dst_uv);
void ScaleUVAddCols_16_C(int dst_width,
                         int boxheight,
                         int x,
                         int dx,
                         const uint32_t* src_uv,
                         uint16_t* dst_uv);
void ScaleUVAddCols_16_AVX2(int dst_width,
                            int boxheight,
                            int x,
                            int dx,
                            const uint32_t* src_uv,
                            uint16_t* dst_uv);
void ScaleUVAddCols_16_NEON(int dst_width,
                            int boxheight,
                            int x,
                            int dx,
                            const uint32_t* src_uv,
                            uint16_t* dst_uv);
void ScaleUVAddCols_16_RVV(int dst_width,
                           int boxheight,
                           int x,
                           int dx,
                           const uint32_t* src_uv,
                           uint16_t* dst_uv);
void ScaleUVAddCols_16_HVX(int dst_width,
                           int boxheight,
                           int x,
                           int dx,
                           const uint32_t* src_uv,
                           uint16_t* dst_uv);
void ScaleUVAddCols_16_WASMSIMD(int dst_width,
                                int boxheight,
                                int x,
                                int dx,
                                const uint32_t* src_uv,
                                uint16_t* dst_uv);
void ScaleUVAddCols_16_LSX(int dst_width,
                           int boxheight,
                           int x,
                           int dx,
                           const uint32_t* src_uv,
                           uint16_t* dst_uv);
void ScaleUVAddCols_16_LASX(int dst_width,
                            int boxheight,
                            int x,
                            int dx,
                            const uint32_t* src_uv,
                            uint16_t* dst_uv);

#ifdef __cplusplus
}  // extern "C"
}  // namespace libyuv
#endif

#endif  // INCLUDE_LIBYUV_SCALE_ROW_H_
