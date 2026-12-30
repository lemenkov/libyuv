/*
 *  Copyright 2026 The LibYuv Project Authors. All rights reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS. All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#ifndef UNIT_TEST_TEST_UTILS_H_  // NOLINT
#define UNIT_TEST_TEST_UTILS_H_

#include <ctype.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#ifdef _WIN32
#include <windows.h>
#elif !defined(__hexagon__)
#include <sys/time.h>
#endif

#include "libyuv/basic_types.h"
#include "libyuv/cpu_id.h"

#ifndef SIMD_ALIGNED
#if defined(_MSC_VER) && !defined(__CLR_VER)
#define SIMD_ALIGNED(var) __declspec(align(16)) var
#elif defined(__GNUC__) && !defined(__pnacl__)
#define SIMD_ALIGNED(var) var __attribute__((aligned(16)))
#else
#define SIMD_ALIGNED(var) var
#endif
#endif

static __inline int Abs(int v) {
  return v >= 0 ? v : -v;
}

static __inline float FAbs(float v) {
  return v >= 0 ? v : -v;
}
#define OFFBY 0

// Scaling uses 16.16 fixed point to step thru the source image, so a
// maximum size of 32767.999 can be expressed.  32768 is valid because
// the step is 1 beyond the image but not used.
static const int kMaxWidth = 32768;
static const int kMaxHeight = 32768;

static inline bool SizeValid(int src_width,
                             int src_height,
                             int dst_width,
                             int dst_height) {
  if (src_width > kMaxWidth || src_height > kMaxHeight ||
      dst_width > kMaxWidth || dst_height > kMaxHeight) {
    printf("Warning - size too large to test.  Skipping\n");
    return false;
  }
  return true;
}

#ifdef LIBYUV_MSAN
#define align_buffer_page_end(var, size)                                   \
  uint8_t* var = NULL;                                                     \
  uint8_t* var##_mem =                                                     \
      reinterpret_cast<uint8_t*>(calloc(1, ((size) + 4095 + 63) & ~4095)); \
  if (var##_mem)                                                           \
  var = reinterpret_cast<uint8_t*>(                                        \
      (intptr_t)(var##_mem + (((size) + 4095 + 63) & ~4095) - (size)) & ~63)
#else
#define align_buffer_page_end(var, size)                                \
  uint8_t* var = NULL;                                                  \
  uint8_t* var##_mem =                                                  \
      reinterpret_cast<uint8_t*>(malloc(((size) + 4095 + 63) & ~4095)); \
  if (var##_mem)                                                        \
  var = reinterpret_cast<uint8_t*>(                                     \
      (intptr_t)(var##_mem + (((size) + 4095 + 63) & ~4095) - (size)) & ~63)
#endif

#define free_aligned_buffer_page_end(var) \
  free(var##_mem);                        \
  var = NULL

#ifdef LIBYUV_MSAN
#define align_buffer_page_end_16(var, size)                                    \
  uint16_t* var = NULL;                                                        \
  uint8_t* var##_mem =                                                         \
      reinterpret_cast<uint8_t*>(calloc(1, ((size) * 2 + 4095 + 63) & ~4095)); \
  if (var##_mem)                                                               \
  var = reinterpret_cast<uint16_t*>(                                           \
      (intptr_t)(var##_mem + (((size) * 2 + 4095 + 63) & ~4095) -              \
                 (size) * 2) &                                                 \
      ~63)
#else
#define align_buffer_page_end_16(var, size)                                 \
  uint16_t* var = NULL;                                                     \
  uint8_t* var##_mem =                                                      \
      reinterpret_cast<uint8_t*>(malloc(((size) * 2 + 4095 + 63) & ~4095)); \
  if (var##_mem)                                                            \
  var = reinterpret_cast<uint16_t*>(                                        \
      (intptr_t)(var##_mem + (((size) * 2 + 4095 + 63) & ~4095) -           \
                 (size) * 2) &                                              \
      ~63)
#endif

#define free_aligned_buffer_page_end_16(var) \
  free(var##_mem);                           \
  var = NULL

#ifdef WIN32
static inline double get_time() {
  LARGE_INTEGER t, f;
  QueryPerformanceCounter(&t);
  QueryPerformanceFrequency(&f);
  return static_cast<double>(t.QuadPart) / static_cast<double>(f.QuadPart);
}
#elif defined(__hexagon__)
static inline double get_time() {
  return 0.;
}
#else
static inline double get_time() {
  struct timeval t;
  struct timezone tzp;
  gettimeofday(&t, &tzp);
  return t.tv_sec + t.tv_usec * 1e-6;
}
#endif

extern unsigned int fastrand_seed;
inline int fastrand() {
  fastrand_seed = fastrand_seed * 214013u + 2531011u;
  return static_cast<int>((fastrand_seed >> 16) & 0xffff);
}

// ubsan fails if dst is unaligned unless we use uint8
static inline void MemRandomize(uint8_t* dst, int64_t len) {
  int64_t i;
  for (i = 0; i < len - 1; i += 2) {
    int r = fastrand();
    dst[0] = static_cast<uint8_t>(r);
    dst[1] = static_cast<uint8_t>(r >> 8);
    dst += 2;
  }
  for (; i < len; ++i) {
    *dst++ = static_cast<uint8_t>(fastrand());
  }
}

namespace libyuv {
namespace test_utils {

struct CpuIsaTier {
  const char* name;
  int mask;
};

static inline bool AsciiEqualsIgnoreCase(const char* a, const char* b) {
  while (*a && *b) {
    if (tolower(static_cast<unsigned char>(*a)) !=
        tolower(static_cast<unsigned char>(*b))) {
      return false;
    }
    ++a;
    ++b;
  }
  return *a == '\0' && *b == '\0';
}

// Returns the ordered list of distinct SIMD ISA tiers supported by |host_flags|
// (from lowest SIMD tier up to full host capabilities). Shared between unit
// tests (multi-ISA single-CPU sweep) and Google Benchmark suites.
static inline int GetSupportedCpuTiers(int host_flags,
                                       CpuIsaTier* out,
                                       int max_tiers) {
  if (max_tiers <= 0) {
    return 0;
  }
#if !defined(__pnacl__) && !defined(__CLR_VER) &&                   \
    (defined(__x86_64__) || defined(_M_X64) || defined(__i386__) || \
     defined(_M_IX86))
  const int kBase = kCpuInitialized | kCpuHasX86;
  const int kSse =
      kBase | kCpuHasSSE2 | kCpuHasSSSE3 | kCpuHasSSE41 | kCpuHasSSE42;
  const int kAvx2 = kSse | kCpuHasAVX | kCpuHasAVX2 | kCpuHasERMS |
                    kCpuHasFSMR | kCpuHasFMA3 | kCpuHasF16C;
  const int kAvxVnni = kAvx2 | kCpuHasAVXVNNI | kCpuHasAVXVNNIINT8;
  const int kAvx512Bw = kAvxVnni | kCpuHasAVX512BW | kCpuHasAVX512VL;
  const int kAvx512Vbmi = kAvx512Bw | kCpuHasAVX512VNNI | kCpuHasAVX512VBMI |
                          kCpuHasAVX512VBMI2 | kCpuHasAVX512VBITALG;
  const CpuIsaTier kCandidates[] = {
      {"SSE4.2", kSse},
      {"AVX2", kAvx2},
      {"AVXVNNI", kAvxVnni},
      {"AVX512BW", kAvx512Bw},
      {"AVX512VBMI", kAvx512Vbmi},
      {"AVX512FP16", -1},
  };
#elif defined(__aarch64__) || defined(_M_ARM64)
  const int kBase = kCpuInitialized | kCpuHasARM;
  const int kNeon = kBase | kCpuHasNEON;
  const int kNeonFp16 = kNeon | kCpuHasNeonFP16;
  const int kDotProd = kNeonFp16 | kCpuHasNeonDotProd | kCpuHasNeonI8MM;
  const int kSve2 = kDotProd | kCpuHasSVE | kCpuHasSVE2 | kCpuHasSVEF32MM;
  const CpuIsaTier kCandidates[] = {
      {"NEON", kNeon},
      {"NEON_FP16", kNeonFp16},
      {"NEON_DotProd_I8MM", kDotProd},
      {"SVE2", kSve2},
      {"SME", -1},
  };
#elif defined(__arm__) || defined(_M_ARM)
  const int kBase = kCpuInitialized | kCpuHasARM;
  const CpuIsaTier kCandidates[] = {
      {"NEON", -1},
  };
#elif defined(__loongarch__)
  const int kBase = kCpuInitialized | kCpuHasLOONGARCH;
  const int kLsx = kBase | kCpuHasLSX;
  const CpuIsaTier kCandidates[] = {
      {"LSX", kLsx},
      {"LASX", -1},
  };
#elif defined(__riscv)
  const int kBase = kCpuInitialized | kCpuHasRISCV;
  const int kRvv = kBase | kCpuHasRVV;
  const CpuIsaTier kCandidates[] = {
      {"RVV", kRvv},
      {"RVV_Zvfh", -1},
  };
#elif defined(__wasm__)
  const int kBase = kCpuInitialized | kCpuHasWASM;
  const int kSimd = kBase | kCpuHasWASMSIMD;
  const CpuIsaTier kCandidates[] = {
      {"WASMSIMD", kSimd},
      {"RELAXEDSIMD", -1},
  };
#elif defined(__hexagon__)
  const int kBase = kCpuInitialized | kCpuHasHexagon;
  const CpuIsaTier kCandidates[] = {
      {"HVX", -1},
  };
#else
  const int kBase = kCpuInitialized;
  const CpuIsaTier kCandidates[] = {
      {"C", kCpuInitialized},
  };
#endif

  int count = 0;
  int prev_mask = kBase;
  const int num_candidates =
      static_cast<int>(sizeof(kCandidates) / sizeof(kCandidates[0]));
  for (int i = 0; i < num_candidates && count < max_tiers; ++i) {
    int effective = host_flags & kCandidates[i].mask;
    if (effective == prev_mask) {
      continue;
    }
    if ((effective & ~kBase) == 0) {
      continue;
    }
    out[count].name = kCandidates[i].name;
    out[count].mask = effective;
    prev_mask = effective;
    ++count;
  }
  if (count == 0) {
    out[0].name = "C";
    out[0].mask = kCpuInitialized;
    count = 1;
  }
  return count;
}

// Resolves a tier name ("c", "max", or an architecture tier name) to a
// MaskCpuFlags() value. Returns true on match.
static inline bool FindCpuIsaTierMask(const char* name,
                                      int host_flags,
                                      int* out_mask) {
  if (!name || !*name || !out_mask) {
    return false;
  }
  if (AsciiEqualsIgnoreCase(name, "c")) {
    *out_mask = kCpuInitialized;
    return true;
  }
  if (AsciiEqualsIgnoreCase(name, "max")) {
    *out_mask = -1;
    return true;
  }
  CpuIsaTier tiers[8];
  int n = GetSupportedCpuTiers(host_flags, tiers, 8);
  for (int i = 0; i < n; ++i) {
    if (AsciiEqualsIgnoreCase(name, tiers[i].name)) {
      *out_mask = tiers[i].mask;
      return true;
    }
  }
  return false;
}

}  // namespace test_utils
}  // namespace libyuv

#endif  // UNIT_TEST_TEST_UTILS_H_  NOLINT
