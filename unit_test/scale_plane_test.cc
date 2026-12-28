/*
 *  Copyright 2023 The LibYuv Project Authors. All rights reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS. All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <new>

#include "../unit_test/unit_test.h"
#include "libyuv/cpu_id.h"
#include "libyuv/scale.h"
#include "libyuv/scale_argb.h"
#include "libyuv/scale_rgb.h"
#include "libyuv/scale_uv.h"

#ifdef ENABLE_ROW_TESTS
#include "libyuv/scale_row.h"  // For ScaleRowDown2Box_C
#endif

#if defined(__has_feature)
#if __has_feature(memory_sanitizer)
#include <sanitizer/msan_interface.h>
#define MSAN_POISON(ptr, size) __msan_allocated_memory(ptr, size)
#endif
#endif
#ifndef MSAN_POISON
#define MSAN_POISON(ptr, size)
#endif

#define STRINGIZE(line) #line
#define FILELINESTR(file, line) file ":" STRINGIZE(line)

#if (defined(__riscv) && !defined(__clang__)) || defined(__hexagon__)
#define DISABLE_SLOW_TESTS
#undef ENABLE_FULL_TESTS
#undef ENABLE_ROW_TESTS
#define LEAN_TESTS
#endif

#ifndef DISABLE_SLOW_TESTS
// FULL TESTS test many variations of the same code.
#define ENABLE_FULL_TESTS
#endif

namespace libyuv {

// POC: int row_stride = src_stride * 2 overflows to a small negative value
// when src_stride is close to INT_MAX, causing src_ptr to walk backward
// past the start of the source allocation on the second loop iteration.
// With src_stride = 0x7FFFFFFE, row_stride = (int)0xFFFFFFFC = -4, so on
// y=1 ScaleRowDown2Box reads 4 bytes before the heap allocation.
TEST_F(LibYUVScaleTest, ScalePlaneDown2_RowStrideOverflow) {
  constexpr int kSrcStride = 0x7FFFFFFE;  // INT_MAX - 1
  constexpr int kSrcW = 64;
  constexpr int kSrcH = 4;
  constexpr int kDstW = 32;
  constexpr int kDstH = 2;
  // src_size = (kSrcH - 1) * stride + width.
  size_t src_size = kSrcH - 1;
  if (src_size > SIZE_MAX / kSrcStride) {
    GTEST_SKIP() << "could not represent allocation size in size_t";
  }
  src_size *= kSrcStride;
  if (src_size > SIZE_MAX - kSrcW) {
    GTEST_SKIP() << "could not represent allocation size in size_t";
  }
  src_size += kSrcW;

#if defined(__aarch64__)
  // Infer malloc can accept a large size for cpu with dot product (a76/a55)
  int has_large_malloc = TestCpuFlag(kCpuHasNeonDotProd);
#else
  int has_large_malloc = 1;
#endif
  if (!has_large_malloc) {
    GTEST_SKIP() << "large allocation may assert for " << src_size << " bytes";
  }

  uint8_t* src = new (std::nothrow) uint8_t[src_size];
  if (!src) {
    GTEST_SKIP() << "could not allocate " << src_size << " bytes";
  }
  uint8_t dst[kDstW * kDstH];
  uint8_t* src_row = src;
  for (int i = 0; i < kSrcH; i++) {
    memset(src_row, 0x41, kSrcW);
    src_row += kSrcStride;
  }
  // Force the C row kernel: the SIMD kernels are inline asm that ASAN does not
  // instrument, so they silently read OOB without a report.
  MaskCpuFlags(1);
  // 2*dst == src on both axes -> ScalePlane dispatches to ScalePlaneDown2.
  // int row_stride = kSrcStride * 2 wraps to -4; on y=1 src_ptr underflows.
  ScalePlane(src, kSrcStride, kSrcW, kSrcH, dst, kDstW, kDstW, kDstH,
             kFilterBox);
  MaskCpuFlags(0);
  delete[] src;
}

// POC: same defect in the 1/4 fast path. src_stride = 0x3FFFFFFF gives
// int row_stride = src_stride * 4 = (int)0xFFFFFFFC = -4.
TEST_F(LibYUVScaleTest, ScalePlaneDown4_RowStrideOverflow) {
  constexpr int kSrcStride = 0x3FFFFFFF;  // INT_MAX / 4 (rounded down)
  constexpr int kSrcW = 64;
  constexpr int kSrcH = 8;
  constexpr int kDstW = 16;
  constexpr int kDstH = 2;
  // src_size = (kSrcH - 1) * stride + width.
  size_t src_size = kSrcH - 1;
  if (src_size > SIZE_MAX / kSrcStride) {
    GTEST_SKIP() << "could not represent allocation size in size_t";
  }
  src_size *= kSrcStride;
  if (src_size > SIZE_MAX - kSrcW) {
    GTEST_SKIP() << "could not represent allocation size in size_t";
  }
  src_size += kSrcW;

#if defined(__aarch64__)
  // Infer malloc can accept a large size for cpu with dot product (a76/a55)
  int has_large_malloc = TestCpuFlag(kCpuHasNeonDotProd);
#else
  int has_large_malloc = 1;
#endif
  if (!has_large_malloc) {
    GTEST_SKIP() << "large allocation may assert for " << src_size << " bytes";
  }

  uint8_t* src = new (std::nothrow) uint8_t[src_size];
  if (!src) {
    GTEST_SKIP() << "could not allocate " << src_size << " bytes";
  }
  uint8_t dst[kDstW * kDstH];
  uint8_t* src_row = src;
  for (int i = 0; i < kSrcH; i++) {
    memset(src_row, 0x41, kSrcW);
    src_row += kSrcStride;
  }
  // Force the C row kernel: the SIMD kernels are inline asm that ASAN does not
  // instrument, so they silently read OOB without a report.
  MaskCpuFlags(1);
  // 4*dst == src on both axes with kFilterBox -> ScalePlaneDown4.
  ScalePlane(src, kSrcStride, kSrcW, kSrcH, dst, kDstW, kDstW, kDstH,
             kFilterBox);
  MaskCpuFlags(0);
  delete[] src;
}

#ifdef ENABLE_ROW_TESTS
#ifdef HAS_SCALEROWDOWN2_SSSE3
TEST_F(LibYUVScaleTest, TestScaleRowDown2Box_SSSE3) {
  SIMD_ALIGNED(uint8_t orig_pixels[128 * 2]);
  SIMD_ALIGNED(uint8_t dst_pixels_opt[64]);
  SIMD_ALIGNED(uint8_t dst_pixels_c[64]);
  memset(orig_pixels, 0, sizeof(orig_pixels));
  memset(dst_pixels_opt, 0, sizeof(dst_pixels_opt));
  memset(dst_pixels_c, 0, sizeof(dst_pixels_c));

  int has_ssse3 = TestCpuFlag(kCpuHasSSSE3);
  if (!has_ssse3) {
    printf("Warning SSSE3 not detected; Skipping test.\n");
  } else {
    // TL.
    orig_pixels[0] = 255u;
    orig_pixels[1] = 0u;
    orig_pixels[128 + 0] = 0u;
    orig_pixels[128 + 1] = 0u;
    // TR.
    orig_pixels[2] = 0u;
    orig_pixels[3] = 100u;
    orig_pixels[128 + 2] = 0u;
    orig_pixels[128 + 3] = 0u;
    // BL.
    orig_pixels[4] = 0u;
    orig_pixels[5] = 0u;
    orig_pixels[128 + 4] = 50u;
    orig_pixels[128 + 5] = 0u;
    // BR.
    orig_pixels[6] = 0u;
    orig_pixels[7] = 0u;
    orig_pixels[128 + 6] = 0u;
    orig_pixels[128 + 7] = 20u;
    // Last pair.
    orig_pixels[126] = 4u;
    orig_pixels[127] = 255u;
    orig_pixels[128 + 126] = 16u;
    orig_pixels[128 + 127] = 255u;

    // Test regular half size.
    ScaleRowDown2Box_C(orig_pixels, 128, dst_pixels_c, 64);

    ASSERT_EQ(64u, dst_pixels_c[0]);
    ASSERT_EQ(25u, dst_pixels_c[1]);
    ASSERT_EQ(13u, dst_pixels_c[2]);
    ASSERT_EQ(5u, dst_pixels_c[3]);
    ASSERT_EQ(0u, dst_pixels_c[4]);
    ASSERT_EQ(133u, dst_pixels_c[63]);

    // Test regular half size SSSE3.
    ScaleRowDown2Box_SSSE3(orig_pixels, 128, dst_pixels_opt, 64);
    for (int i = 0; i < 64; ++i) {
      ASSERT_EQ(dst_pixels_c[i], dst_pixels_opt[i]);
    }

    // Test stride == 0 (horizontal linear average: (s0 + s1 + 1) >> 1).
    ScaleRowDown2Box_C(orig_pixels, 0, dst_pixels_c, 64);
    ScaleRowDown2Box_SSSE3(orig_pixels, 0, dst_pixels_opt, 64);
    ASSERT_EQ(128u, dst_pixels_c[0]);
    ASSERT_EQ(50u, dst_pixels_c[1]);
    ASSERT_EQ(130u, dst_pixels_c[63]);
    for (int i = 0; i < 64; ++i) {
      ASSERT_EQ(dst_pixels_c[i], dst_pixels_opt[i]);
    }
  }
}
#endif  // HAS_SCALEROWDOWN2_SSSE3

TEST_F(LibYUVScaleTest, TestScaleRowDown2Box_16) {
  SIMD_ALIGNED(uint16_t orig_pixels[2560 * 2]);
  SIMD_ALIGNED(uint16_t dst_pixels_c[1280]);
  SIMD_ALIGNED(uint16_t dst_pixels_opt[1280]);

  memset(orig_pixels, 0, sizeof(orig_pixels));
  memset(dst_pixels_c, 1, sizeof(dst_pixels_c));
  memset(dst_pixels_opt, 2, sizeof(dst_pixels_opt));

  for (int i = 0; i < 2560 * 2; ++i) {
    orig_pixels[i] = i;
  }
  ScaleRowDown2Box_16_C(&orig_pixels[0], 2560, &dst_pixels_c[0], 1280);
  for (int i = 0; i < benchmark_pixels_div1280_; ++i) {
#if defined(HAS_SCALEROWDOWN2_16_NEON)
    if (TestCpuFlag(kCpuHasNEON)) {
      ScaleRowDown2Box_16_NEON(&orig_pixels[0], 2560, &dst_pixels_opt[0], 1280);
    } else
#endif
#if defined(HAS_SCALEROWDOWN2_16_AVX512BW)
        if (TestCpuFlag(kCpuHasAVX512BW)) {
      ScaleRowDown2Box_16_AVX512BW(&orig_pixels[0], 2560, &dst_pixels_opt[0],
                                   1280);
    } else
#endif
#if defined(HAS_SCALEROWDOWN2_16_AVX2)
        if (TestCpuFlag(kCpuHasAVX2)) {
      ScaleRowDown2Box_16_AVX2(&orig_pixels[0], 2560, &dst_pixels_opt[0], 1280);
    } else
#endif
#if defined(HAS_SCALEROWDOWN2_16_SSE2)
        if (TestCpuFlag(kCpuHasSSE2)) {
      ScaleRowDown2Box_16_SSE2(&orig_pixels[0], 2560, &dst_pixels_opt[0], 1280);
    } else
#endif
#if defined(HAS_SCALEROWDOWN2_16_LASX)
        if (TestCpuFlag(kCpuHasLASX)) {
      ScaleRowDown2Box_16_LASX(&orig_pixels[0], 2560, &dst_pixels_opt[0], 1280);
    } else
#endif
#if defined(HAS_SCALEROWDOWN2_16_LSX)
        if (TestCpuFlag(kCpuHasLSX)) {
      ScaleRowDown2Box_16_LSX(&orig_pixels[0], 2560, &dst_pixels_opt[0], 1280);
    } else
#endif
#if defined(HAS_SCALEROWDOWN2_16_RVV)
        if (TestCpuFlag(kCpuHasRVV)) {
      ScaleRowDown2Box_16_RVV(&orig_pixels[0], 2560, &dst_pixels_opt[0], 1280);
    } else
#endif
#if defined(HAS_SCALEROWDOWN2_16_WASMSIMD)
        if (TestCpuFlag(kCpuHasWASMSIMD)) {
      ScaleRowDown2Box_16_WASMSIMD(&orig_pixels[0], 2560, &dst_pixels_opt[0],
                                   1280);
    } else
#endif
#if defined(HAS_SCALEROWDOWN2_16_HVX)
        if (TestCpuFlag(kCpuHasHVX)) {
      ScaleRowDown2Box_16_HVX(&orig_pixels[0], 2560, &dst_pixels_opt[0], 1280);
    } else
#endif
    {
      ScaleRowDown2Box_16_C(&orig_pixels[0], 2560, &dst_pixels_opt[0], 1280);
    }
  }

  for (int i = 0; i < 1280; ++i) {
    ASSERT_EQ(dst_pixels_c[i], dst_pixels_opt[i]);
  }

  ASSERT_EQ(dst_pixels_c[0], (0 + 1 + 2560 + 2561 + 2) / 4);
  ASSERT_EQ(dst_pixels_c[1279], 3839);
}
#endif  // ENABLE_ROW_TESTS

// Test scaling plane with 8 bit C vs 12 bit C and return maximum pixel
// difference.
// 0 = exact.
static int TestPlaneFilter_16(int src_width,
                              int src_height,
                              int dst_width,
                              int dst_height,
                              FilterMode f,
                              int benchmark_iterations,
                              int disable_cpu_flags,
                              int benchmark_cpu_info) {
  if (!SizeValid(src_width, src_height, dst_width, dst_height)) {
    return 0;
  }

  int i;
  int64_t src_y_plane_size = (Abs(src_width)) * (Abs(src_height));
  int src_stride_y = Abs(src_width);
  int dst_y_plane_size = dst_width * dst_height;
  int dst_stride_y = dst_width;

  align_buffer_page_end(src_y, src_y_plane_size);
  align_buffer_page_end(src_y_16, src_y_plane_size * 2);
  align_buffer_page_end(dst_y_8, dst_y_plane_size);
  align_buffer_page_end(dst_y_16, dst_y_plane_size * 2);
  uint16_t* p_src_y_16 = reinterpret_cast<uint16_t*>(src_y_16);
  uint16_t* p_dst_y_16 = reinterpret_cast<uint16_t*>(dst_y_16);

  MemRandomize(src_y, src_y_plane_size);
  memset(dst_y_8, 0, dst_y_plane_size);
  memset(dst_y_16, 1, dst_y_plane_size * 2);

  for (i = 0; i < src_y_plane_size; ++i) {
    p_src_y_16[i] = src_y[i] & 255;
  }

  MaskCpuFlags(disable_cpu_flags);  // Disable all CPU optimization.
  ScalePlane(src_y, src_stride_y, src_width, src_height, dst_y_8, dst_stride_y,
             dst_width, dst_height, f);
  MaskCpuFlags(benchmark_cpu_info);  // Enable all CPU optimization.

  for (i = 0; i < benchmark_iterations; ++i) {
    ScalePlane_16(p_src_y_16, src_stride_y, src_width, src_height, p_dst_y_16,
                  dst_stride_y, dst_width, dst_height, f);
  }

  // Expect an exact match.
  int max_diff = 0;
  for (i = 0; i < dst_y_plane_size; ++i) {
    int abs_diff = Abs(dst_y_8[i] - p_dst_y_16[i]);
    if (abs_diff > max_diff) {
      max_diff = abs_diff;
    }
  }

  free_aligned_buffer_page_end(dst_y_8);
  free_aligned_buffer_page_end(dst_y_16);
  free_aligned_buffer_page_end(src_y);
  free_aligned_buffer_page_end(src_y_16);

  return max_diff;
}

// The following adjustments in dimensions ensure the scale factor will be
// exactly achieved.
// 2 is chroma subsample.
#define DX(x, nom, denom) static_cast<int>(((Abs(x) / nom + 1) / 2) * nom * 2)
#define SX(x, nom, denom) static_cast<int>(((x / nom + 1) / 2) * denom * 2)

#define TEST_FACTOR1(name, filter, nom, denom, max_diff)                     \
  TEST_F(LibYUVScaleTest, ScalePlaneDownBy##name##_##filter##_16) {          \
    int diff = TestPlaneFilter_16(                                           \
        SX(benchmark_width_, nom, denom), SX(benchmark_height_, nom, denom), \
        DX(benchmark_width_, nom, denom), DX(benchmark_height_, nom, denom), \
        kFilter##filter, benchmark_iterations_, disable_cpu_flags_,          \
        benchmark_cpu_info_);                                                \
    ASSERT_LE(diff, max_diff);                                               \
  }

// Test a scale factor with None, Bilinear, and Box (plus Linear when
// ENABLE_LINEAR_TESTS is defined).  Expect unfiltered to be exact, but
// filtering is different fixed point implementations for SSSE3, Neon and C.
#if defined(ENABLE_LINEAR_TESTS)
#define TEST_FACTOR_LINEAR(name, nom, denom, boxdiff) \
  TEST_FACTOR1(name, Linear, nom, denom, boxdiff)
#else
#define TEST_FACTOR_LINEAR(name, nom, denom, boxdiff)
#endif

#define TEST_FACTOR(name, nom, denom, boxdiff)      \
  TEST_FACTOR1(name, None, nom, denom, 0)           \
  TEST_FACTOR_LINEAR(name, nom, denom, boxdiff)     \
  TEST_FACTOR1(name, Bilinear, nom, denom, boxdiff) \
  TEST_FACTOR1(name, Box, nom, denom, boxdiff)

TEST_FACTOR(2, 1, 2, 0)
TEST_FACTOR(4, 1, 4, 0)
// TEST_FACTOR(8, 1, 8, 0) Disable for benchmark performance.  Takes 90 seconds.
TEST_FACTOR(3by4, 3, 4, 1)
TEST_FACTOR(3by8, 3, 8, 1)
TEST_FACTOR(3, 1, 3, 0)
#if !defined(ENABLE_LINEAR_TESTS)
TEST_FACTOR1(2, Linear, 1, 2, 0)
#endif
#undef TEST_FACTOR_LINEAR
#undef TEST_FACTOR1
#undef TEST_FACTOR
#undef SX
#undef DX

TEST_F(LibYUVScaleTest, PlaneTest3x) {
  const int kSrcStride = 480;
  const int kDstStride = 160;
  const int kSize = kSrcStride * 3;
  align_buffer_page_end(orig_pixels, kSize);
  for (int i = 0; i < 480 * 3; ++i) {
    orig_pixels[i] = i;
  }
  align_buffer_page_end(dest_pixels, kDstStride);

  int iterations160 = (benchmark_width_ * benchmark_height_ + (160 - 1)) / 160 *
                      benchmark_iterations_;
  for (int i = 0; i < iterations160; ++i) {
    ScalePlane(orig_pixels, kSrcStride, 480, 3, dest_pixels, kDstStride, 160, 1,
               kFilterBilinear);
  }

  ASSERT_EQ(225, dest_pixels[0]);

  ScalePlane(orig_pixels, kSrcStride, 480, 3, dest_pixels, kDstStride, 160, 1,
             kFilterNone);

  ASSERT_EQ(225, dest_pixels[0]);

  free_aligned_buffer_page_end(dest_pixels);
  free_aligned_buffer_page_end(orig_pixels);
}

TEST_F(LibYUVScaleTest, PlaneTest4x) {
  const int kSrcStride = 640;
  const int kDstStride = 160;
  const int kSize = kSrcStride * 4;
  align_buffer_page_end(orig_pixels, kSize);
  for (int i = 0; i < 640 * 4; ++i) {
    orig_pixels[i] = i;
  }
  align_buffer_page_end(dest_pixels, kDstStride);

  int iterations160 = (benchmark_width_ * benchmark_height_ + (160 - 1)) / 160 *
                      benchmark_iterations_;
  for (int i = 0; i < iterations160; ++i) {
    ScalePlane(orig_pixels, kSrcStride, 640, 4, dest_pixels, kDstStride, 160, 1,
               kFilterBilinear);
  }

  ASSERT_EQ(66, dest_pixels[0]);

  ScalePlane(orig_pixels, kSrcStride, 640, 4, dest_pixels, kDstStride, 160, 1,
             kFilterNone);

  ASSERT_EQ(2, dest_pixels[0]);  // expect the 3rd pixel of the 3rd row

  free_aligned_buffer_page_end(dest_pixels);
  free_aligned_buffer_page_end(orig_pixels);
}

// Intent is to test 200x50 to 50x200 but width and height can be parameters.
TEST_F(LibYUVScaleTest, PlaneTestRotate_None) {
  const int kSize = benchmark_width_ * benchmark_height_;
  align_buffer_page_end(orig_pixels, kSize);
  for (int i = 0; i < kSize; ++i) {
    orig_pixels[i] = i;
  }
  align_buffer_page_end(dest_opt_pixels, kSize);
  align_buffer_page_end(dest_c_pixels, kSize);

  MaskCpuFlags(disable_cpu_flags_);  // Disable all CPU optimization.
  ScalePlane(orig_pixels, benchmark_width_, benchmark_width_, benchmark_height_,
             dest_c_pixels, benchmark_height_, benchmark_height_,
             benchmark_width_, kFilterNone);
  MaskCpuFlags(benchmark_cpu_info_);  // Enable all CPU optimization.

  for (int i = 0; i < benchmark_iterations_; ++i) {
    ScalePlane(orig_pixels, benchmark_width_, benchmark_width_,
               benchmark_height_, dest_opt_pixels, benchmark_height_,
               benchmark_height_, benchmark_width_, kFilterNone);
  }

  for (int i = 0; i < kSize; ++i) {
    ASSERT_EQ(dest_c_pixels[i], dest_opt_pixels[i]);
  }

  free_aligned_buffer_page_end(dest_c_pixels);
  free_aligned_buffer_page_end(dest_opt_pixels);
  free_aligned_buffer_page_end(orig_pixels);
}

TEST_F(LibYUVScaleTest, PlaneTestRotate_Bilinear) {
  const int kSize = benchmark_width_ * benchmark_height_;
  align_buffer_page_end(orig_pixels, kSize);
  for (int i = 0; i < kSize; ++i) {
    orig_pixels[i] = i;
  }
  align_buffer_page_end(dest_opt_pixels, kSize);
  align_buffer_page_end(dest_c_pixels, kSize);

  MaskCpuFlags(disable_cpu_flags_);  // Disable all CPU optimization.
  ScalePlane(orig_pixels, benchmark_width_, benchmark_width_, benchmark_height_,
             dest_c_pixels, benchmark_height_, benchmark_height_,
             benchmark_width_, kFilterBilinear);
  MaskCpuFlags(benchmark_cpu_info_);  // Enable all CPU optimization.

  for (int i = 0; i < benchmark_iterations_; ++i) {
    ScalePlane(orig_pixels, benchmark_width_, benchmark_width_,
               benchmark_height_, dest_opt_pixels, benchmark_height_,
               benchmark_height_, benchmark_width_, kFilterBilinear);
  }

  for (int i = 0; i < kSize; ++i) {
    ASSERT_EQ(dest_c_pixels[i], dest_opt_pixels[i]);
  }

  free_aligned_buffer_page_end(dest_c_pixels);
  free_aligned_buffer_page_end(dest_opt_pixels);
  free_aligned_buffer_page_end(orig_pixels);
}

// Intent is to test 200x50 to 50x200 but width and height can be parameters.
TEST_F(LibYUVScaleTest, PlaneTestRotate_Box) {
  const int kSize = benchmark_width_ * benchmark_height_;
  align_buffer_page_end(orig_pixels, kSize);
  for (int i = 0; i < kSize; ++i) {
    orig_pixels[i] = i;
  }
  align_buffer_page_end(dest_opt_pixels, kSize);
  align_buffer_page_end(dest_c_pixels, kSize);

  MaskCpuFlags(disable_cpu_flags_);  // Disable all CPU optimization.
  ScalePlane(orig_pixels, benchmark_width_, benchmark_width_, benchmark_height_,
             dest_c_pixels, benchmark_height_, benchmark_height_,
             benchmark_width_, kFilterBox);
  MaskCpuFlags(benchmark_cpu_info_);  // Enable all CPU optimization.

  for (int i = 0; i < benchmark_iterations_; ++i) {
    ScalePlane(orig_pixels, benchmark_width_, benchmark_width_,
               benchmark_height_, dest_opt_pixels, benchmark_height_,
               benchmark_height_, benchmark_width_, kFilterBox);
  }

  for (int i = 0; i < kSize; ++i) {
    ASSERT_EQ(dest_c_pixels[i], dest_opt_pixels[i]);
  }

  free_aligned_buffer_page_end(dest_c_pixels);
  free_aligned_buffer_page_end(dest_opt_pixels);
  free_aligned_buffer_page_end(orig_pixels);
}

TEST_F(LibYUVScaleTest, ScalePlaneBox_Any) {
  const int kDstW = 29;
  const int kDstH = 3;
  const int kSrcH = 9;
  for (int src_w : {87, 174, 73, 155}) {
    const int kSrcSize = src_w * kSrcH;
    const int kDstSize = kDstW * kDstH;
    align_buffer_page_end(src_pixels, kSrcSize);
    align_buffer_page_end(dst_c_pixels, kDstSize);
    align_buffer_page_end(dst_opt_pixels, kDstSize);
    MemRandomize(src_pixels, kSrcSize);
    MSAN_POISON(dst_opt_pixels, kDstSize);

    MaskCpuFlags(disable_cpu_flags_);
    ScalePlane(src_pixels, src_w, src_w, kSrcH, dst_c_pixels, kDstW, kDstW,
               kDstH, kFilterBox);
    MaskCpuFlags(benchmark_cpu_info_);
    ScalePlane(src_pixels, src_w, src_w, kSrcH, dst_opt_pixels, kDstW, kDstW,
               kDstH, kFilterBox);

    for (int i = 0; i < kDstSize; ++i) {
      ASSERT_EQ(dst_c_pixels[i], dst_opt_pixels[i]);
    }
    free_aligned_buffer_page_end(dst_opt_pixels);
    free_aligned_buffer_page_end(dst_c_pixels);
    free_aligned_buffer_page_end(src_pixels);
  }
}

TEST_F(LibYUVScaleTest, PlaneTest1_Box) {
  align_buffer_page_end(orig_pixels, 3);
  align_buffer_page_end(dst_pixels, 3);

  // Pad the 1x1 byte image with invalid values before and after in case libyuv
  // reads outside the memory boundaries.
  orig_pixels[0] = 0;
  orig_pixels[1] = 1;  // scale this pixel
  orig_pixels[2] = 2;
  dst_pixels[0] = 3;
  dst_pixels[1] = 3;
  dst_pixels[2] = 3;

  libyuv::ScalePlane(orig_pixels + 1, /* src_stride= */ 1, /* src_width= */ 1,
                     /* src_height= */ 1, dst_pixels, /* dst_stride= */ 1,
                     /* dst_width= */ 1, /* dst_height= */ 2,
                     libyuv::kFilterBox);

  ASSERT_EQ(dst_pixels[0], 1);
  ASSERT_EQ(dst_pixels[1], 1);
  ASSERT_EQ(dst_pixels[2], 3);

  free_aligned_buffer_page_end(dst_pixels);
  free_aligned_buffer_page_end(orig_pixels);
}

TEST_F(LibYUVScaleTest, PlaneTest1_16_Box) {
  align_buffer_page_end(orig_pixels_alloc, 3 * 2);
  align_buffer_page_end(dst_pixels_alloc, 3 * 2);
  uint16_t* orig_pixels = (uint16_t*)orig_pixels_alloc;
  uint16_t* dst_pixels = (uint16_t*)dst_pixels_alloc;

  // Pad the 1x1 byte image with invalid values before and after in case libyuv
  // reads outside the memory boundaries.
  orig_pixels[0] = 0;
  orig_pixels[1] = 1;  // scale this pixel
  orig_pixels[2] = 2;
  dst_pixels[0] = 3;
  dst_pixels[1] = 3;
  dst_pixels[2] = 3;

  libyuv::ScalePlane_16(
      orig_pixels + 1, /* src_stride= */ 1, /* src_width= */ 1,
      /* src_height= */ 1, dst_pixels, /* dst_stride= */ 1,
      /* dst_width= */ 1, /* dst_height= */ 2, libyuv::kFilterNone);

  ASSERT_EQ(dst_pixels[0], 1);
  ASSERT_EQ(dst_pixels[1], 1);
  ASSERT_EQ(dst_pixels[2], 3);

  free_aligned_buffer_page_end(dst_pixels_alloc);
  free_aligned_buffer_page_end(orig_pixels_alloc);
}

TEST_F(LibYUVScaleTest, ScalePlaneVerticalPointUp) {
  const int kWidth = 32;
  const uint8_t kSentinel = 0xFF;
  const uint8_t expected[] = {10, 10, 20, 30, 30};

  // An extra sentinel row exposes accidental interpolation past the last valid
  // row. 3->5 is the uneven ratio that used to drop the last source row.
  align_buffer_page_end(src, kWidth * 4);
  align_buffer_page_end(dst, kWidth * 5);
  memset(src, kSentinel, kWidth * 4);
  memset(dst, kSentinel, kWidth * 5);
  memset(src, 10, kWidth);
  memset(src + kWidth, 20, kWidth);
  memset(src + 2 * kWidth, 30, kWidth);

  ASSERT_EQ(0, ScalePlane(src, kWidth, kWidth, 3, dst, kWidth, kWidth, 5,
                          kFilterNone));
  for (int y = 0; y < 5; ++y) {
    for (int x = 0; x < kWidth; ++x) {
      EXPECT_EQ(expected[y], dst[y * kWidth + x]);
    }
  }

  free_aligned_buffer_page_end(dst);
  free_aligned_buffer_page_end(src);
}

TEST_F(LibYUVScaleTest, ScalePlaneVerticalPointUp_16) {
  const int kWidth = 32;
  const uint16_t kSentinel = 0xFFFF;
  const uint16_t expected[] = {10, 10, 20, 30, 30};

  align_buffer_page_end(src_alloc, kWidth * 4 * 2);
  align_buffer_page_end(dst_alloc, kWidth * 5 * 2);
  uint16_t* src = reinterpret_cast<uint16_t*>(src_alloc);
  uint16_t* dst = reinterpret_cast<uint16_t*>(dst_alloc);
  for (int i = 0; i < kWidth * 4; ++i) {
    src[i] = kSentinel;
  }
  for (int i = 0; i < kWidth * 5; ++i) {
    dst[i] = kSentinel;
  }
  for (int x = 0; x < kWidth; ++x) {
    src[x] = 10;
    src[kWidth + x] = 20;
    src[2 * kWidth + x] = 30;
  }

  ASSERT_EQ(0, ScalePlane_16(src, kWidth, kWidth, 3, dst, kWidth, kWidth, 5,
                             kFilterNone));
  for (int y = 0; y < 5; ++y) {
    for (int x = 0; x < kWidth; ++x) {
      EXPECT_EQ(expected[y], dst[y * kWidth + x]);
    }
  }

  free_aligned_buffer_page_end(dst_alloc);
  free_aligned_buffer_page_end(src_alloc);
}

TEST_F(LibYUVScaleTest, ScalePlaneVerticalBilinearUp) {
  const int kWidth = 32;
  const uint8_t kSentinel = 0xFF;
  // Same-width 2x upsampling still uses FixedDiv1. With y = 0 the 8.8
  // fractions are 0, 85, 170, 255. InterpolateRow_C:
  // (a * (256 - yf) + b * yf + 128) >> 8.
  // Nearest 2x would duplicate rows as {10, 10, 200, 200}.
  const uint8_t expected[] = {10, 73, 136, 199};

  align_buffer_page_end(src, kWidth * 3);
  align_buffer_page_end(dst, kWidth * 4);
  memset(src, kSentinel, kWidth * 3);
  memset(dst, kSentinel, kWidth * 4);
  memset(src, 10, kWidth);
  memset(src + kWidth, 200, kWidth);

  ASSERT_EQ(0, ScalePlane(src, kWidth, kWidth, 2, dst, kWidth, kWidth, 4,
                          kFilterBilinear));
  for (int y = 0; y < 4; ++y) {
    for (int x = 0; x < kWidth; ++x) {
      EXPECT_EQ(expected[y], dst[y * kWidth + x]);
    }
  }

  free_aligned_buffer_page_end(dst);
  free_aligned_buffer_page_end(src);
}

TEST_F(LibYUVScaleTest, ScalePlaneVerticalBilinearUp_16) {
  const int kWidth = 32;
  const uint16_t kSentinel = 0xFFFF;
  const uint16_t expected[] = {10, 73, 136, 199};

  align_buffer_page_end(src_alloc, kWidth * 3 * 2);
  align_buffer_page_end(dst_alloc, kWidth * 4 * 2);
  uint16_t* src = reinterpret_cast<uint16_t*>(src_alloc);
  uint16_t* dst = reinterpret_cast<uint16_t*>(dst_alloc);
  for (int i = 0; i < kWidth * 3; ++i) {
    src[i] = kSentinel;
  }
  for (int i = 0; i < kWidth * 4; ++i) {
    dst[i] = kSentinel;
  }
  for (int x = 0; x < kWidth; ++x) {
    src[x] = 10;
    src[kWidth + x] = 200;
  }

  ASSERT_EQ(0, ScalePlane_16(src, kWidth, kWidth, 2, dst, kWidth, kWidth, 4,
                             kFilterBilinear));
  for (int y = 0; y < 4; ++y) {
    for (int x = 0; x < kWidth; ++x) {
      EXPECT_EQ(expected[y], dst[y * kWidth + x]);
    }
  }

  free_aligned_buffer_page_end(dst_alloc);
  free_aligned_buffer_page_end(src_alloc);
}

// POC: int * int overflow in ScalePlaneVertical (scale_common.cc).
//
// `yi * src_stride` is evaluated as int * int. When the product exceeds
// INT_MAX it wraps negative and InterpolateRow reads from BEFORE the
// source allocation.
//
// Parameters:
//   - dst_width == src_width
//     -> ScalePlane dispatches to ScalePlaneVertical
//   - src_height == 5, dst_height == 1
//     -> single iteration with yi == 2
//   - src_stride == 0x7FFFFFF8
//     -> 2 * 0x7FFFFFF8 == 0xFFFFFFF0 == -16 (int)
//
// The source buffer is sized so that the *correct* 64-bit offset
// (2 * 0x7FFFFFF8 == 4294967280) plus kWidth bytes is in-bounds. With the
// bug, the 32-bit product is -16 and ASAN reports a heap-buffer-overflow
// READ "16 bytes before" the allocation.
TEST_F(LibYUVScaleTest, ScalePlaneVertical_IntStrideOverflow) {
  const int kWidth = 16;
  const int kSrcHeight = 5;
  const int kDstHeight = 1;
  const int kStride = 0x7FFFFFF8;  // 2147483640

  // src_size is big enough for the only row this call legitimately touches
  // (yi == 2) when computed in 64-bit: 2 * stride + width = 4 GiB.
  size_t src_size = kStride;
  if (src_size > SIZE_MAX / 2) {
    GTEST_SKIP() << "could not represent allocation size in size_t";
  }
  src_size *= 2;
  if (src_size > SIZE_MAX - kWidth) {
    GTEST_SKIP() << "could not represent allocation size in size_t";
  }
  src_size += kWidth;

#if defined(__aarch64__)
  // Infer malloc can accept a large size for cpu with dot product (a76/a55)
  int has_large_malloc = TestCpuFlag(kCpuHasNeonDotProd);
#else
  int has_large_malloc = 1;
#endif
  if (!has_large_malloc) {
    GTEST_SKIP() << "large allocation may assert for " << src_size << " bytes";
  }

  uint8_t* src = new (std::nothrow) uint8_t[src_size];
  if (!src) {
    GTEST_SKIP() << "could not allocate " << src_size << " bytes";
  }
  uint8_t* dst = new uint8_t[kWidth];
  memset(dst, 0, kWidth);

  // Force the scalar path so the crash site is deterministic
  // (InterpolateRow_C -> memcpy when yf == 0).
  MaskCpuFlags(disable_cpu_flags_);

  int r = ScalePlane(src, kStride, kWidth, kSrcHeight, dst, kWidth, kWidth,
                     kDstHeight, kFilterNone);

  // Not reached under ASAN.
  ASSERT_EQ(0, r);
  delete[] src;
  delete[] dst;
}

TEST_F(LibYUVScaleTest, ScalePlane_InvalidInputs) {
  uint8_t src[16] = {0};
  uint8_t dst[16] = {0};

  // NULL src/dst
  EXPECT_EQ(-1, ScalePlane(nullptr, 4, 4, 4, dst, 4, 4, 4, kFilterNone));
  EXPECT_EQ(-1, ScalePlane(src, 4, 4, 4, nullptr, 4, 4, 4, kFilterNone));

  // Width/height <= 0 (except src_height which can be negative but not 0)
  EXPECT_EQ(-1, ScalePlane(src, 4, 0, 4, dst, 4, 4, 4, kFilterNone));
  EXPECT_EQ(-1, ScalePlane(src, 4, -1, 4, dst, 4, 4, 4, kFilterNone));
  EXPECT_EQ(-1, ScalePlane(src, 4, 4, 0, dst, 4, 4, 4, kFilterNone));
  EXPECT_EQ(-1, ScalePlane(src, 4, 4, 4, dst, 4, 0, 4, kFilterNone));
  EXPECT_EQ(-1, ScalePlane(src, 4, 4, 4, dst, 4, -1, 4, kFilterNone));
  EXPECT_EQ(-1, ScalePlane(src, 4, 4, 4, dst, 4, 4, 0, kFilterNone));
  EXPECT_EQ(-1, ScalePlane(src, 4, 4, 4, dst, 4, 4, -1, kFilterNone));

  // Width/height too large (> 32768)
  EXPECT_EQ(-1, ScalePlane(src, 4, 32769, 4, dst, 4, 4, 4, kFilterNone));
  EXPECT_EQ(-1, ScalePlane(src, 4, 4, 32769, dst, 4, 4, 4, kFilterNone));
  EXPECT_EQ(-1, ScalePlane(src, 4, 4, -32769, dst, 4, 4, 4, kFilterNone));

  // Valid edge cases
  EXPECT_EQ(0, ScalePlane(src, 4, 1, 1, dst, 4, 1, 1, kFilterNone));
  EXPECT_EQ(0, ScalePlane(src, 4, 1, -1, dst, 4, 1, 1, kFilterNone));
}

TEST_F(LibYUVScaleTest, ScalePlane_16_InvalidInputs) {
  uint16_t src[16] = {0};
  uint16_t dst[16] = {0};

  EXPECT_EQ(-1, ScalePlane_16(nullptr, 4, 4, 4, dst, 4, 4, 4, kFilterNone));
  EXPECT_EQ(-1, ScalePlane_16(src, 4, 4, 4, nullptr, 4, 4, 4, kFilterNone));
  EXPECT_EQ(-1, ScalePlane_16(src, 4, 0, 4, dst, 4, 4, 4, kFilterNone));
  EXPECT_EQ(-1, ScalePlane_16(src, 4, 32769, 4, dst, 4, 4, 4, kFilterNone));
  EXPECT_EQ(-1, ScalePlane_16(src, 4, 4, -32769, dst, 4, 4, 4, kFilterNone));
}

TEST_F(LibYUVScaleTest, ScalePlane_12_InvalidInputs) {
  uint16_t src[16] = {0};
  uint16_t dst[16] = {0};

  EXPECT_EQ(-1, ScalePlane_12(nullptr, 4, 4, 4, dst, 4, 4, 4, kFilterNone));
  EXPECT_EQ(-1, ScalePlane_12(src, 4, 4, 4, nullptr, 4, 4, 4, kFilterNone));
  EXPECT_EQ(-1, ScalePlane_12(src, 4, 0, 4, dst, 4, 4, 4, kFilterNone));
  EXPECT_EQ(-1, ScalePlane_12(src, 4, 32769, 4, dst, 4, 4, 4, kFilterNone));
  EXPECT_EQ(-1, ScalePlane_12(src, 4, 4, -32769, dst, 4, 4, 4, kFilterNone));
}

TEST_F(LibYUVScaleTest, ScalePlaneOversizeHeight) {
  const int kSrcWidth = 4;
  const int kSrcHeight = 32768;
  uint8_t* src = new uint8_t[kSrcWidth * kSrcHeight];
  memset(src, 0, kSrcWidth * kSrcHeight);
  uint8_t dst[4 * 2] = {};

  for (int dst_w : {4, 2}) {
    for (int dst_h : {1, 2}) {
      for (FilterMode f :
           {kFilterNone, kFilterLinear, kFilterBilinear, kFilterBox}) {
        EXPECT_EQ(0, ScalePlane(src, kSrcWidth, kSrcWidth, kSrcHeight, dst,
                                dst_w, dst_w, dst_h, f));
        EXPECT_EQ(0, ScalePlane(src, kSrcWidth, kSrcWidth, -kSrcHeight, dst,
                                dst_w, dst_w, dst_h, f));
      }
    }
  }
  delete[] src;
}

TEST_F(LibYUVScaleTest, ScalePlaneBoxMaxSrcHeight) {
  const int kSrcWidth = 4;
  const int kSrcHeight = 32768;
  uint8_t* src = new uint8_t[kSrcWidth * kSrcHeight];
  memset(src, 0, kSrcWidth * kSrcHeight);
  uint8_t dst[2 * 4] = {};

  EXPECT_EQ(0, ScalePlane(src, kSrcWidth, kSrcWidth, kSrcHeight, dst, 2, 2, 4,
                          kFilterBox));
  delete[] src;
}

#if defined(__LP64__) || defined(_WIN64)
TEST_F(LibYUVScaleTest, ScaleLargeImageOver2GB) {
  const int kSrcWidth = 4;
  const int kSrcHeight = 32768;
  const int kSrcStride = 131072;  // 32768 * 131072 = 4 GB (> INT_MAX)
  const size_t kSrcSize = (size_t)kSrcStride * kSrcHeight;
  uint8_t* src = static_cast<uint8_t*>(calloc(1, kSrcSize));
  if (!src) {
    GTEST_SKIP() << "could not allocate " << kSrcSize << " bytes";
  }
  uint8_t dst[8 * 4 * 4] = {};

  for (FilterMode f :
       {kFilterNone, kFilterLinear, kFilterBilinear, kFilterBox}) {
    EXPECT_EQ(
        0, ScalePlane(src, kSrcStride, kSrcWidth, kSrcHeight, dst, 4, 4, 2, f));
    EXPECT_EQ(0, ScalePlane(src, kSrcStride, kSrcWidth, -kSrcHeight, dst, 4, 4,
                            2, f));
    EXPECT_EQ(
        0, ScalePlane(src, kSrcStride, kSrcWidth, kSrcHeight, dst, 8, 8, 2, f));
    EXPECT_EQ(0, UVScale(src, kSrcStride, kSrcWidth, kSrcHeight, dst, 4 * 2, 4,
                         2, f));
    EXPECT_EQ(0, UVScale(src, kSrcStride, kSrcWidth, -kSrcHeight, dst, 4 * 2, 4,
                         2, f));
    EXPECT_EQ(0, UVScale(src, kSrcStride, kSrcWidth, kSrcHeight, dst, 8 * 2, 8,
                         2, f));
  }
  free(src);
}
#endif

TEST_F(LibYUVScaleTest, ScaleDown2Linear_Exact) {
  const int kWidths[] = {1, 3, 7, 15, 16, 31, 32, 63, 64, 65};
  const int kDstH = 4;
  const int kMaxDstW = 65;
  const int kMaxSrcW = kMaxDstW * 2;
  const int kSrcH = kDstH * 2;
  uint8_t src8[kSrcH * kMaxSrcW * 4];
  uint8_t dst8[kDstH * kMaxDstW * 4];
  uint16_t src16[kSrcH * kMaxSrcW * 2];
  uint16_t dst16[kDstH * kMaxDstW * 2];

  for (int i = 0; i < (int)sizeof(src8); ++i) {
    src8[i] = static_cast<uint8_t>((i * 131 + 17) & 0xff);
  }
  for (int i = 0; i < kSrcH * kMaxSrcW * 2; ++i) {
    // Exercise full 16-bit range including 0..65535 rounding edges.
    src16[i] = static_cast<uint16_t>((i * 65521u + 32767u) & 0xffffu);
  }
  // Pin extreme pairs in row 0.
  src16[0] = 65535u;
  src16[1] = 65535u;
  src16[2] = 65535u;
  src16[3] = 65534u;
  src16[4] = 0u;
  src16[5] = 1u;

  for (int dw : kWidths) {
    const int sw = dw * 2;

    // 8-bit planar Y
    memset(dst8, 0x5a, dw * kDstH);
    ASSERT_EQ(
        0, ScalePlane(src8, sw, sw, kSrcH, dst8, dw, dw, kDstH, kFilterLinear));
    for (int y = 0; y < kDstH; ++y) {
      const uint8_t* s = src8 + y * 2 * sw;
      const uint8_t* d = dst8 + y * dw;
      for (int x = 0; x < dw; ++x) {
        EXPECT_EQ((s[x * 2] + s[x * 2 + 1] + 1) >> 1, d[x])
            << "Y8 dw=" << dw << " y=" << y << " x=" << x;
      }
    }

    // 16-bit planar Y (full 0..65535 range)
    memset(dst16, 0x5a, dw * kDstH * sizeof(uint16_t));
    ASSERT_EQ(0, ScalePlane_16(src16, sw, sw, kSrcH, dst16, dw, dw, kDstH,
                               kFilterLinear));
    for (int y = 0; y < kDstH; ++y) {
      const uint16_t* s = src16 + y * 2 * sw;
      const uint16_t* d = dst16 + y * dw;
      for (int x = 0; x < dw; ++x) {
        uint32_t expected = ((uint32_t)s[x * 2] + s[x * 2 + 1] + 1u) >> 1;
        EXPECT_EQ(expected, d[x])
            << "Y16 dw=" << dw << " y=" << y << " x=" << x;
      }
    }

    // 8-bit UV (ScaleSlope sets y=0x10000 for kFilterLinear -> odd rows y*2+1)
    memset(dst8, 0x5a, dw * 2 * kDstH);
    ASSERT_EQ(0, UVScale(src8, sw * 2, sw, kSrcH, dst8, dw * 2, dw, kDstH,
                         kFilterLinear));
    for (int y = 0; y < kDstH; ++y) {
      const uint8_t* s = src8 + (y * 2 + 1) * sw * 2;
      const uint8_t* d = dst8 + y * dw * 2;
      for (int x = 0; x < dw; ++x) {
        EXPECT_EQ((s[x * 4] + s[x * 4 + 2] + 1) >> 1, d[x * 2])
            << "UV8 U dw=" << dw << " y=" << y << " x=" << x;
        EXPECT_EQ((s[x * 4 + 1] + s[x * 4 + 3] + 1) >> 1, d[x * 2 + 1])
            << "UV8 V dw=" << dw << " y=" << y << " x=" << x;
      }
    }

    // 16-bit UV (full 0..65535 range)
    memset(dst16, 0x5a, dw * 2 * kDstH * sizeof(uint16_t));
    ASSERT_EQ(0, UVScale_16(src16, sw * 2, sw, kSrcH, dst16, dw * 2, dw, kDstH,
                            kFilterLinear));
    for (int y = 0; y < kDstH; ++y) {
      const uint16_t* s = src16 + (y * 2 + 1) * sw * 2;
      const uint16_t* d = dst16 + y * dw * 2;
      for (int x = 0; x < dw; ++x) {
        uint32_t eu = ((uint32_t)s[x * 4] + s[x * 4 + 2] + 1u) >> 1;
        uint32_t ev = ((uint32_t)s[x * 4 + 1] + s[x * 4 + 3] + 1u) >> 1;
        EXPECT_EQ(eu, d[x * 2])
            << "UV16 U dw=" << dw << " y=" << y << " x=" << x;
        EXPECT_EQ(ev, d[x * 2 + 1])
            << "UV16 V dw=" << dw << " y=" << y << " x=" << x;
      }
    }

    // 8-bit ARGB
    memset(dst8, 0x5a, dw * 4 * kDstH);
    ASSERT_EQ(0, ARGBScale(src8, sw * 4, sw, kSrcH, dst8, dw * 4, dw, kDstH,
                           kFilterLinear));
    for (int y = 0; y < kDstH; ++y) {
      const uint8_t* s = src8 + (y * 2 + 1) * sw * 4;
      const uint8_t* d = dst8 + y * dw * 4;
      for (int x = 0; x < dw; ++x) {
        for (int c = 0; c < 4; ++c) {
          EXPECT_EQ((s[x * 8 + c] + s[x * 8 + 4 + c] + 1) >> 1, d[x * 4 + c])
              << "ARGB dw=" << dw << " y=" << y << " x=" << x << " c=" << c;
        }
      }
    }

    // 8-bit RGB24
    memset(dst8, 0x5a, dw * 3 * kDstH);
    ASSERT_EQ(0, RGBScale(src8, sw * 3, sw, kSrcH, dst8, dw * 3, dw, kDstH,
                          kFilterLinear));
    for (int y = 0; y < kDstH; ++y) {
      const uint8_t* s = src8 + (y * 2 + 1) * sw * 3;
      const uint8_t* d = dst8 + y * dw * 3;
      for (int x = 0; x < dw; ++x) {
        for (int c = 0; c < 3; ++c) {
          EXPECT_EQ((s[x * 6 + c] + s[x * 6 + 3 + c] + 1) >> 1, d[x * 3 + c])
              << "RGB24 dw=" << dw << " y=" << y << " x=" << x << " c=" << c;
        }
      }
    }
  }
}

TEST_F(LibYUVScaleTest, ScaleWidth32768_Exact) {
  const int kSrcW = 32768;
  const int kSrcH = 2;
  const int kDstW = 19;
  const int kDstH = 1;
  uint8_t* src8 = new uint8_t[kSrcW * kSrcH * 4];
  uint16_t* src16 = new uint16_t[kSrcW * kSrcH * 2];
  uint8_t dst8[kDstW * 4];
  uint16_t dst16[kDstW * 2];

  for (int i = 0; i < kSrcW * kSrcH * 4; ++i) {
    src8[i] = static_cast<uint8_t>((i * 29 + 7) & 0xff);
  }
  for (int i = 0; i < kSrcW * kSrcH * 2; ++i) {
    src16[i] = static_cast<uint16_t>((i * 257 + 13) & 0x3ff);
  }

  for (FilterMode f : {kFilterNone, kFilterLinear, kFilterBilinear}) {
    EXPECT_EQ(
        0, ScalePlane(src8, kSrcW, kSrcW, kSrcH, dst8, kDstW, kDstW, kDstH, f));
    EXPECT_EQ(0, ScalePlane_16(src16, kSrcW, kSrcW, kSrcH, dst16, kDstW, kDstW,
                               kDstH, f));
    EXPECT_EQ(0, UVScale(src8, kSrcW * 2, kSrcW, kSrcH, dst8, kDstW * 2, kDstW,
                         kDstH, f));
    EXPECT_EQ(0, UVScale_16(src16, kSrcW * 2, kSrcW, kSrcH, dst16, kDstW * 2,
                            kDstW, kDstH, f));
    EXPECT_EQ(0, ARGBScale(src8, kSrcW * 4, kSrcW, kSrcH, dst8, kDstW * 4,
                           kDstW, kDstH, f));
  }

  // Also test UVScale_16 2x horizontal point upscale (ScaleARGBColsUp2 path).
  const int kUpSrcW = 33;
  const int kUpDstW = 66;
  uint16_t dst_up[kUpDstW * 2 * kSrcH];
  EXPECT_EQ(0, UVScale_16(src16, kUpSrcW * 2, kUpSrcW, kSrcH, dst_up,
                          kUpDstW * 2, kUpDstW, kSrcH, kFilterNone));
  for (int y = 0; y < kSrcH; ++y) {
    for (int x = 0; x < kUpSrcW; ++x) {
      const uint16_t u = src16[y * kUpSrcW * 2 + x * 2];
      const uint16_t v = src16[y * kUpSrcW * 2 + x * 2 + 1];
      EXPECT_EQ(u, dst_up[y * kUpDstW * 2 + x * 4]);
      EXPECT_EQ(v, dst_up[y * kUpDstW * 2 + x * 4 + 1]);
      EXPECT_EQ(u, dst_up[y * kUpDstW * 2 + x * 4 + 2]);
      EXPECT_EQ(v, dst_up[y * kUpDstW * 2 + x * 4 + 3]);
    }
  }

  delete[] src8;
  delete[] src16;
}

TEST_F(LibYUVScaleTest, ScalePlaneBox_16_Exact) {
  // Exercise ScaleAddRow_16 across all tail widths 1..135 and full 0..65535
  // range (including UVScale_16 kFilterBox).
  const int kSrcWidths[] = {1,  2,  3,  4,  7,  8,  9,  15, 16,  17,  31,  32,
                            33, 47, 48, 63, 64, 65, 95, 96, 127, 128, 129, 135};
  const int kSrcH = 12;
  const int kDstH = 3;
  const int kMaxSrcW = 135;
  uint16_t src[kSrcH * kMaxSrcW * 2];
  uint16_t dst_c[kDstH * kMaxSrcW * 2];
  uint16_t dst_opt[kDstH * kMaxSrcW * 2];
  for (int i = 0; i < kSrcH * kMaxSrcW * 2; ++i) {
    src[i] = static_cast<uint16_t>((i * 65521u + 32767u) & 0xffffu);
  }
  src[0] = 65535u;
  src[1] = 65535u;

  int saved_flags = MaskCpuFlags(-1);
  for (int sw : kSrcWidths) {
    int dw = (sw + 2) / 3;
    if (dw < 1) {
      dw = 1;
    }
    MaskCpuFlags(1);
    ScalePlane_16(src, sw, sw, kSrcH, dst_c, dw, dw, kDstH, kFilterBox);
    MaskCpuFlags(saved_flags);
    ScalePlane_16(src, sw, sw, kSrcH, dst_opt, dw, dw, kDstH, kFilterBox);
    for (int i = 0; i < dw * kDstH; ++i) {
      ASSERT_EQ(dst_c[i], dst_opt[i]) << "Plane16 Box sw=" << sw << " i=" << i;
    }

    MaskCpuFlags(1);
    UVScale_16(src, sw * 2, sw, kSrcH, dst_c, dw * 2, dw, kDstH, kFilterBox);
    MaskCpuFlags(saved_flags);
    UVScale_16(src, sw * 2, sw, kSrcH, dst_opt, dw * 2, dw, kDstH, kFilterBox);
    for (int i = 0; i < dw * 2 * kDstH; ++i) {
      ASSERT_EQ(dst_c[i], dst_opt[i]) << "UV16 Box sw=" << sw << " i=" << i;
    }
  }
}

TEST_F(LibYUVScaleTest, ScalePlaneDown2_Exact) {
  // Exercise 8-bit and 16-bit ScalePlaneDown2 across all filter modes,
  // all SIMD tail widths 1..135, negative height (vertical flip), and full
  // uint16_t 0..65535 rounding boundary values.
  const int kDstWidths[] = {1,  2,  3,  4,  7,  8,  9,  15, 16,  17,  31,  32,
                            33, 47, 48, 63, 64, 65, 95, 96, 127, 128, 129, 135};
  const int kDstH = 4;
  const int kSrcH = kDstH * 2;
  const int kMaxDstW = 135;
  const int kMaxSrcW = kMaxDstW * 2;
  const FilterMode kFilters[] = {kFilterNone, kFilterLinear, kFilterBilinear,
                                 kFilterBox};
  uint8_t src8[kSrcH * kMaxSrcW];
  uint8_t dst8_c[kDstH * kMaxDstW];
  uint8_t dst8_opt[kDstH * kMaxDstW];
  uint16_t src16[kSrcH * kMaxSrcW];
  uint16_t dst16_c[kDstH * kMaxDstW];
  uint16_t dst16_opt[kDstH * kMaxDstW];
  static const uint16_t kEdges[] = {
      0u, 1u, 2u, 3u, 32766u, 32767u, 32768u, 32769u, 65533u, 65534u, 65535u};
  for (int i = 0; i < kSrcH * kMaxSrcW; ++i) {
    src8[i] = static_cast<uint8_t>((i * 131u + 17u) & 0xffu);
    src16[i] = static_cast<uint16_t>((i * 65521u + 32767u) & 0xffffu);
  }
  for (int r = 0; r < kSrcH; ++r) {
    for (int c = 0; c < 22; ++c) {
      src16[r * kMaxSrcW + c] = kEdges[(r * 3 + c) % 11];
    }
  }

  int saved_flags = MaskCpuFlags(-1);
  for (FilterMode f : kFilters) {
    for (int sh : {kSrcH, -kSrcH}) {
      for (int dw : kDstWidths) {
        int sw = dw * 2;
        MaskCpuFlags(1);
        ScalePlane(src8, kMaxSrcW, sw, sh, dst8_c, dw, dw, kDstH, f);
        MaskCpuFlags(saved_flags);
        ScalePlane(src8, kMaxSrcW, sw, sh, dst8_opt, dw, dw, kDstH, f);
        for (int i = 0; i < dw * kDstH; ++i) {
          ASSERT_EQ(dst8_c[i], dst8_opt[i]) << "Down2_8 f=" << f << " sh=" << sh
                                            << " dw=" << dw << " i=" << i;
        }

        MaskCpuFlags(1);
        ScalePlane_16(src16, kMaxSrcW, sw, sh, dst16_c, dw, dw, kDstH, f);
        MaskCpuFlags(saved_flags);
        ScalePlane_16(src16, kMaxSrcW, sw, sh, dst16_opt, dw, dw, kDstH, f);
        for (int i = 0; i < dw * kDstH; ++i) {
          ASSERT_EQ(dst16_c[i], dst16_opt[i])
              << "Down2_16 f=" << f << " sh=" << sh << " dw=" << dw
              << " i=" << i;
        }
      }
    }
  }
}

TEST_F(LibYUVScaleTest, ScalePlaneBox_AddCols_Exact) {
  // Exercise integer-dx (ScaleAddCols1: bw=2..25) and fractional-dx
  // (ScaleAddCols2: minbw=1..9) across tail widths, guard-page boundaries,
  // extreme 0xff pixels at bw*bh=255, and both AVX2-only and full CPU flags.
  const int kDstWidths[] = {1,  2,  3,  4,  5,  7,  8,  9, 15,
                            16, 17, 31, 32, 33, 63, 64, 65};
  const int kSavedFlags = MaskCpuFlags(-1);
  int test_flags[3] = {kSavedFlags, kSavedFlags, kSavedFlags};
  int num_flag_sets = 1;
  if ((kSavedFlags & kCpuHasX86) && (kSavedFlags & kCpuHasAVX512BW)) {
    test_flags[num_flag_sets++] = kSavedFlags & ~kCpuHasAVX512BW;
  }
  if ((kSavedFlags & kCpuHasARM) && (kSavedFlags & kCpuHasSVE2)) {
    test_flags[num_flag_sets++] = kSavedFlags & ~(kCpuHasSVE2 | kCpuHasSME);
  }

  // Integer boxwidths: bw = 2, 3, 4, 5, 6, 7, 8, 9, 17, 25 (with sh=6, dh=2
  // so dy=3.0 triggers ScalePlaneBox even when bw=2).
  const int kIntBoxWidths[] = {2, 3, 4, 5, 6, 7, 8, 9, 17, 25};
  for (int bw : kIntBoxWidths) {
    const int kSrcH = 6;
    const int kDstH = 2;
    for (int dw : kDstWidths) {
      int sw = dw * bw;
      if (sw > 32768) {
        continue;
      }
      align_buffer_page_end(src, sw * kSrcH);
      align_buffer_page_end(dst_c, dw * kDstH);
      align_buffer_page_end(dst_opt, dw * kDstH);
      for (int i = 0; i < sw * kSrcH; ++i) {
        src[i] = static_cast<uint8_t>((i * 131u + 29u) & 0xffu);
      }
      MaskCpuFlags(1);
      ScalePlane(src, sw, sw, kSrcH, dst_c, dw, dw, kDstH, kFilterBox);
      for (int fi = 0; fi < num_flag_sets; ++fi) {
        MaskCpuFlags(test_flags[fi]);
        ScalePlane(src, sw, sw, kSrcH, dst_opt, dw, dw, kDstH, kFilterBox);
        MaskCpuFlags(kSavedFlags);
        for (int i = 0; i < dw * kDstH; ++i) {
          ASSERT_EQ(dst_c[i], dst_opt[i])
              << "Box1 bw=" << bw << " dw=" << dw << " fi=" << fi << " i=" << i;
        }
      }
      free_aligned_buffer_page_end(dst_opt);
      free_aligned_buffer_page_end(dst_c);
      free_aligned_buffer_page_end(src);
    }
  }

  // Boundary check for bw=3, bh=85 (3 * 85 = 255 -> max sum 65025 <= 65535).
  {
    const int dw = 37;
    const int sw = dw * 3;
    const int sh = 85;
    const int dh = 1;
    align_buffer_page_end(src, sw * sh);
    align_buffer_page_end(dst_c, dw * dh);
    align_buffer_page_end(dst_opt, dw * dh);
    memset(src, 0xff, sw * sh);
    for (int i = 0; i < sw; ++i) {
      src[i] = static_cast<uint8_t>(i & 0xffu);
    }
    MaskCpuFlags(1);
    ScalePlane(src, sw, sw, sh, dst_c, dw, dw, dh, kFilterBox);
    for (int fi = 0; fi < num_flag_sets; ++fi) {
      MaskCpuFlags(test_flags[fi]);
      ScalePlane(src, sw, sw, sh, dst_opt, dw, dw, dh, kFilterBox);
      MaskCpuFlags(kSavedFlags);
      for (int i = 0; i < dw; ++i) {
        ASSERT_EQ(dst_c[i], dst_opt[i])
            << "Box1 bw=3 bh=85 fi=" << fi << " i=" << i;
      }
    }
    free_aligned_buffer_page_end(dst_opt);
    free_aligned_buffer_page_end(dst_c);
    free_aligned_buffer_page_end(src);
  }

  // Boundary check for fractional minbw=2, bh=85 (max bw=3, 3 * 85 = 255 ->
  // pairwise h0 + h2 reaches 43350 > 32767, verifying unsigned uaddlp).
  {
    const int dw = 37;
    const int sw = dw * 2 + dw / 2 + 1;
    const int sh = 85;
    const int dh = 1;
    align_buffer_page_end(src, sw * sh);
    align_buffer_page_end(dst_c, dw * dh);
    align_buffer_page_end(dst_opt, dw * dh);
    memset(src, 0xff, sw * sh);
    for (int i = 0; i < sw; ++i) {
      src[i] = static_cast<uint8_t>((i * 7u) & 0xffu);
    }
    MaskCpuFlags(1);
    ScalePlane(src, sw, sw, sh, dst_c, dw, dw, dh, kFilterBox);
    for (int fi = 0; fi < num_flag_sets; ++fi) {
      MaskCpuFlags(test_flags[fi]);
      ScalePlane(src, sw, sw, sh, dst_opt, dw, dw, dh, kFilterBox);
      MaskCpuFlags(kSavedFlags);
      for (int i = 0; i < dw; ++i) {
        ASSERT_EQ(dst_c[i], dst_opt[i])
            << "Box2 minbw=2 bh=85 fi=" << fi << " i=" << i;
      }
    }
    free_aligned_buffer_page_end(dst_opt);
    free_aligned_buffer_page_end(dst_c);
    free_aligned_buffer_page_end(src);
  }

  // Fractional boxwidths: minbw = 1, 2, 3, 4, 5, 6, 7, 8, 9.
  const int kMinBoxWidths[] = {1, 2, 3, 4, 5, 6, 7, 8, 9};
  for (int minbw : kMinBoxWidths) {
    const int kSrcH = 7;
    const int kDstH = 2;
    for (int dw : kDstWidths) {
      if (dw < 2) {
        continue;
      }
      int sw = dw * minbw + dw / 2 + 1;
      if (sw <= dw * 2 && kSrcH <= kDstH * 2) {
        continue;
      }
      align_buffer_page_end(src, sw * kSrcH);
      align_buffer_page_end(dst_c, dw * kDstH);
      align_buffer_page_end(dst_opt, dw * kDstH);
      for (int i = 0; i < sw * kSrcH; ++i) {
        src[i] = static_cast<uint8_t>((i * 197u + 43u) & 0xffu);
      }
      MaskCpuFlags(1);
      ScalePlane(src, sw, sw, kSrcH, dst_c, dw, dw, kDstH, kFilterBox);
      for (int fi = 0; fi < num_flag_sets; ++fi) {
        MaskCpuFlags(test_flags[fi]);
        ScalePlane(src, sw, sw, kSrcH, dst_opt, dw, dw, kDstH, kFilterBox);
        MaskCpuFlags(kSavedFlags);
        for (int i = 0; i < dw * kDstH; ++i) {
          ASSERT_EQ(dst_c[i], dst_opt[i])
              << "Box2 minbw=" << minbw << " sw=" << sw << " dw=" << dw
              << " fi=" << fi << " i=" << i;
        }
      }
      free_aligned_buffer_page_end(dst_opt);
      free_aligned_buffer_page_end(dst_c);
      free_aligned_buffer_page_end(src);
    }
  }
}

TEST_F(LibYUVScaleTest, ScaleColsNone_Exact) {
  // Exercise ScaleCols, ScaleCols_16, ScaleColsUp2, ScaleColsUp2_16,
  // UVScale (2-byte aligned and odd-aligned), and ARGBScale with kFilterNone
  // across upscale, 2x Up2, 1.5x/2.25x/3x/5x/6.5x/8x downscale, and mirror.
  const int kDstWidths[] = {1,  2,  3,  4,  5,  7,  8,  9, 15,
                            16, 17, 31, 32, 33, 63, 64, 65};
  // Pairs of (num, den) for src_width = max(1, (dw * num + den - 1) / den).
  const int kRatios[][2] = {
      {1, 2},   // Up2 when dw is even
      {2, 3},   // 0.67x upscale (dx <= 1.0)
      {3, 2},   // 1.5x downscale (dx <= 2.0)
      {9, 4},   // 2.25x downscale (dx <= 2.333)
      {3, 1},   // 3.0x downscale (dx <= 5.0 / 7.0)
      {5, 1},   // 5.0x downscale
      {13, 2},  // 6.5x downscale
      {8, 1},   // 8.0x downscale (fallback > 7.0)
  };
  const int kSrcH = 4;
  const int kDstH = 3;
  const int kSavedFlags = MaskCpuFlags(-1);

  for (size_t ri = 0; ri < sizeof(kRatios) / sizeof(kRatios[0]); ++ri) {
    int num = kRatios[ri][0];
    int den = kRatios[ri][1];
    for (int dw : kDstWidths) {
      int sw = (num == 1 && den == 2 && (dw & 1) == 0)
                   ? (dw / 2)
                   : ((dw * num + den - 1) / den);
      if (sw < 1) {
        sw = 1;
      }

      // 8-bit ScalePlane kFilterNone
      {
        align_buffer_page_end(src, sw * kSrcH);
        align_buffer_page_end(dst_c, dw * kDstH);
        align_buffer_page_end(dst_opt, dw * kDstH);
        for (int i = 0; i < sw * kSrcH; ++i) {
          src[i] = static_cast<uint8_t>((i * 113u + 7u) & 0xffu);
        }
        MaskCpuFlags(1);
        ScalePlane(src, sw, sw, kSrcH, dst_c, dw, dw, kDstH, kFilterNone);
        MaskCpuFlags(kSavedFlags);
        ScalePlane(src, sw, sw, kSrcH, dst_opt, dw, dw, kDstH, kFilterNone);
        for (int i = 0; i < dw * kDstH; ++i) {
          ASSERT_EQ(dst_c[i], dst_opt[i]) << "Plane8 ri=" << ri << " sw=" << sw
                                          << " dw=" << dw << " i=" << i;
        }
        free_aligned_buffer_page_end(dst_opt);
        free_aligned_buffer_page_end(dst_c);
        free_aligned_buffer_page_end(src);
      }

      // 16-bit ScalePlane_16 kFilterNone
      {
        align_buffer_page_end(src_b, sw * kSrcH * 2);
        align_buffer_page_end(dst_c_b, dw * kDstH * 2);
        align_buffer_page_end(dst_opt_b, dw * kDstH * 2);
        uint16_t* src = reinterpret_cast<uint16_t*>(src_b);
        uint16_t* dst_c = reinterpret_cast<uint16_t*>(dst_c_b);
        uint16_t* dst_opt = reinterpret_cast<uint16_t*>(dst_opt_b);
        for (int i = 0; i < sw * kSrcH; ++i) {
          src[i] = static_cast<uint16_t>((i * 65521u + 13u) & 0xffffu);
        }
        MaskCpuFlags(1);
        ScalePlane_16(src, sw, sw, kSrcH, dst_c, dw, dw, kDstH, kFilterNone);
        MaskCpuFlags(kSavedFlags);
        ScalePlane_16(src, sw, sw, kSrcH, dst_opt, dw, dw, kDstH, kFilterNone);
        for (int i = 0; i < dw * kDstH; ++i) {
          ASSERT_EQ(dst_c[i], dst_opt[i]) << "Plane16 ri=" << ri << " sw=" << sw
                                          << " dw=" << dw << " i=" << i;
        }
        free_aligned_buffer_page_end(dst_opt_b);
        free_aligned_buffer_page_end(dst_c_b);
        free_aligned_buffer_page_end(src_b);
      }

      // 8-bit UVScale kFilterNone (both 2-byte aligned and +1 odd-aligned)
      for (int off = 0; off <= 1; ++off) {
        int s_stride = sw * 2 + off;
        int d_stride = dw * 2 + off;
        align_buffer_page_end(src, s_stride * kSrcH + off);
        align_buffer_page_end(dst_c, d_stride * kDstH + off);
        align_buffer_page_end(dst_opt, d_stride * kDstH + off);
        memset(dst_c, 0xaa, d_stride * kDstH + off);
        memset(dst_opt, 0xaa, d_stride * kDstH + off);
        for (int i = 0; i < s_stride * kSrcH + off; ++i) {
          src[i] = static_cast<uint8_t>((i * 151u + 31u) & 0xffu);
        }
        MaskCpuFlags(1);
        UVScale(src + off, s_stride, sw, kSrcH, dst_c + off, d_stride, dw,
                kDstH, kFilterNone);
        MaskCpuFlags(kSavedFlags);
        UVScale(src + off, s_stride, sw, kSrcH, dst_opt + off, d_stride, dw,
                kDstH, kFilterNone);
        for (int r = 0; r < kDstH; ++r) {
          for (int c = 0; c < dw * 2; ++c) {
            ASSERT_EQ(dst_c[off + r * d_stride + c],
                      dst_opt[off + r * d_stride + c])
                << "UV8 off=" << off << " ri=" << ri << " sw=" << sw
                << " dw=" << dw << " r=" << r << " c=" << c;
          }
        }
        free_aligned_buffer_page_end(dst_opt);
        free_aligned_buffer_page_end(dst_c);
        free_aligned_buffer_page_end(src);
      }

      // ARGBScale kFilterNone (including horizontal mirror when dw == 33)
      for (int sign : {1, -1}) {
        if (sign < 0 && dw != 33) {
          continue;
        }
        align_buffer_page_end(src, sw * kSrcH * 4);
        align_buffer_page_end(dst_c, dw * kDstH * 4);
        align_buffer_page_end(dst_opt, dw * kDstH * 4);
        for (int i = 0; i < sw * kSrcH * 4; ++i) {
          src[i] = static_cast<uint8_t>((i * 173u + 19u) & 0xffu);
        }
        MaskCpuFlags(1);
        ARGBScale(src, sw * 4, sw * sign, kSrcH, dst_c, dw * 4, dw, kDstH,
                  kFilterNone);
        MaskCpuFlags(kSavedFlags);
        ARGBScale(src, sw * 4, sw * sign, kSrcH, dst_opt, dw * 4, dw, kDstH,
                  kFilterNone);
        for (int i = 0; i < dw * kDstH * 4; ++i) {
          ASSERT_EQ(dst_c[i], dst_opt[i])
              << "ARGB sign=" << sign << " ri=" << ri << " sw=" << sw
              << " dw=" << dw << " i=" << i;
        }
        free_aligned_buffer_page_end(dst_opt);
        free_aligned_buffer_page_end(dst_c);
        free_aligned_buffer_page_end(src);
      }
    }
  }
}

TEST_F(LibYUVScaleTest, ScalePlane_16_Down4_Down34_Down38_BitExact) {
  const int kSavedFlags = benchmark_cpu_info_;
  const FilterMode kFilters[] = {kFilterNone, kFilterLinear, kFilterBilinear,
                                 kFilterBox};
  const uint16_t kEdges[] = {0u, 1u, 2u, 32767u, 32768u, 65534u, 65535u};
  // ScalePlaneDown4_16 (1/4), ScalePlaneDown34_16 (3/4),
  // ScalePlaneDown38_16 (3/8).
  struct Case {
    int num;
    int den;
    int widths[12];
    int nwidths;
  };
  const Case kCases[] = {
      {1, 4, {1, 2, 7, 8, 9, 15, 16, 33, 64, 65, 192, 193}, 12},
      {3, 4, {3, 6, 9, 12, 15, 18, 24, 33, 66, 192, 195}, 11},
      {3, 8, {3, 6, 9, 12, 15, 18, 24, 33, 66, 192, 195}, 11},
  };
  const int kHeights[] = {1, 2, 3, 4, 5, 7};
  for (const Case& c : kCases) {
    for (int wi = 0; wi < c.nwidths; ++wi) {
      int dw = c.widths[wi];
      int sw = (dw / c.num) * c.den;
      for (int dh : kHeights) {
        int sh = (dh * c.den + c.num - 1) / c.num;
        if (c.num == 1 && c.den == 4) {
          sh = dh * 4;
        } else if (dh % c.num != 0) {
          continue;
        } else {
          sh = (dh / c.num) * c.den;
        }
        align_buffer_page_end(src_b, sw * sh * 2);
        align_buffer_page_end(dst_c_b, dw * dh * 2);
        align_buffer_page_end(dst_opt_b, dw * dh * 2);
        uint16_t* src = reinterpret_cast<uint16_t*>(src_b);
        uint16_t* dst_c = reinterpret_cast<uint16_t*>(dst_c_b);
        uint16_t* dst_opt = reinterpret_cast<uint16_t*>(dst_opt_b);
        for (int i = 0; i < sw * sh; ++i) {
          src[i] = (i < 28)
                       ? kEdges[i % 7]
                       : static_cast<uint16_t>((i * 40503u + 12345u) & 0xffffu);
        }
        for (FilterMode f : kFilters) {
          MaskCpuFlags(1);
          ScalePlane_16(src, sw, sw, sh, dst_c, dw, dw, dh, f);
          MaskCpuFlags(kSavedFlags);
          ScalePlane_16(src, sw, sw, sh, dst_opt, dw, dw, dh, f);
          for (int i = 0; i < dw * dh; ++i) {
            ASSERT_EQ(dst_c[i], dst_opt[i])
                << "ratio=" << c.num << "/" << c.den << " sw=" << sw
                << " sh=" << sh << " dw=" << dw << " dh=" << dh << " f=" << f
                << " i=" << i;
          }
        }
        free_aligned_buffer_page_end(dst_opt_b);
        free_aligned_buffer_page_end(dst_c_b);
        free_aligned_buffer_page_end(src_b);
      }
    }
  }
}

TEST_F(LibYUVScaleTest, ScalePlaneBox_16_And_Large_BitExact) {
  const int kSavedFlags = benchmark_cpu_info_;
  // Integer dx (ScaleAddCols1_16: bw=2,3,4,5,6,8,9,13) and fractional dx
  // (ScaleAddCols2_16: minbw=1..10), plus large box (>256 pixels/box).
  struct BoxCase {
    int sw;
    int sh;
    int dw;
    int dh;
  };
  const BoxCase kCases[] = {
      // ScaleAddCols1_16 (integer dx)
      {4, 5, 4, 1},      // dx=1 (bw=1)
      {34, 6, 17, 2},    // dx=2
      {99, 9, 33, 3},    // dx=3
      {6, 5, 2, 1},      // dx=3 (narrow tail)
      {100, 10, 25, 2},  // dx=4 (dy=5 avoids ScalePlaneDown4_16)
      {85, 10, 17, 2},   // dx=5
      {114, 12, 19, 2},  // dx=6
      {136, 16, 17, 2},  // dx=8
      {117, 18, 13, 2},  // dx=9
      {169, 13, 13, 1},  // dx=13
      // ScaleAddCols2_16 (fractional dx)
      {3, 5, 4, 1},      // dx=0.75 (minbw=0)
      {7, 5, 2, 1},      // dx=3.5 (narrow tail)
      {50, 9, 33, 3},    // dx=1.515 (minbw=1)
      {75, 10, 31, 4},   // dx=2.419 (minbw=2)
      {110, 12, 31, 3},  // dx=3.548 (minbw=3)
      {140, 15, 29, 3},  // dx=4.827 (minbw=4)
      {170, 14, 27, 2},  // dx=6.296 (minbw=6)
      {220, 16, 29, 2},  // dx=7.586 (minbw=7)
      {250, 16, 29, 2},  // dx=8.620 (minbw=8)
      {310, 18, 29, 2},  // dx=10.689 (minbw=10)
      {17, 9, 5, 3},     // narrow width
      {5, 5, 1, 1},      // 1x1 dst
      // Large box (boxwidth * boxheight > 256)
      {512, 260, 16, 8},
      {530, 270, 17, 9},
      {300, 300, 7, 5},
  };
  for (const BoxCase& c : kCases) {
    // 16-bit ScalePlane_16
    {
      align_buffer_page_end(src_b, c.sw * c.sh * 2);
      align_buffer_page_end(dst_c_b, c.dw * c.dh * 2);
      align_buffer_page_end(dst_opt_b, c.dw * c.dh * 2);
      uint16_t* src = reinterpret_cast<uint16_t*>(src_b);
      uint16_t* dst_c = reinterpret_cast<uint16_t*>(dst_c_b);
      uint16_t* dst_opt = reinterpret_cast<uint16_t*>(dst_opt_b);
      for (int i = 0; i < c.sw * c.sh; ++i) {
        src[i] = (i % 19 == 0)
                     ? 65535u
                     : static_cast<uint16_t>((i * 40503u + 17u) & 0xffffu);
      }
      MaskCpuFlags(1);
      ScalePlane_16(src, c.sw, c.sw, c.sh, dst_c, c.dw, c.dw, c.dh, kFilterBox);
      MaskCpuFlags(kSavedFlags);
      ScalePlane_16(src, c.sw, c.sw, c.sh, dst_opt, c.dw, c.dw, c.dh,
                    kFilterBox);
      for (int i = 0; i < c.dw * c.dh; ++i) {
        ASSERT_EQ(dst_c[i], dst_opt[i])
            << "Box16 sw=" << c.sw << " sh=" << c.sh << " dw=" << c.dw
            << " dh=" << c.dh << " i=" << i;
      }
      free_aligned_buffer_page_end(dst_opt_b);
      free_aligned_buffer_page_end(dst_c_b);
      free_aligned_buffer_page_end(src_b);
    }
    // 8-bit ScalePlane (exercises ScaleAddCols_Large_AVX2 on large cases)
    if (c.sw >= 300) {
      align_buffer_page_end(src, c.sw * c.sh);
      align_buffer_page_end(dst_c, c.dw * c.dh);
      align_buffer_page_end(dst_opt, c.dw * c.dh);
      for (int i = 0; i < c.sw * c.sh; ++i) {
        src[i] = static_cast<uint8_t>((i * 131u + 29u) & 0xffu);
      }
      MaskCpuFlags(1);
      ScalePlane(src, c.sw, c.sw, c.sh, dst_c, c.dw, c.dw, c.dh, kFilterBox);
      MaskCpuFlags(kSavedFlags);
      ScalePlane(src, c.sw, c.sw, c.sh, dst_opt, c.dw, c.dw, c.dh, kFilterBox);
      for (int i = 0; i < c.dw * c.dh; ++i) {
        ASSERT_EQ(dst_c[i], dst_opt[i])
            << "Box8Large sw=" << c.sw << " sh=" << c.sh << " dw=" << c.dw
            << " dh=" << c.dh << " i=" << i;
      }
      free_aligned_buffer_page_end(dst_opt);
      free_aligned_buffer_page_end(dst_c);
      free_aligned_buffer_page_end(src);
    }
  }
}

TEST_F(LibYUVScaleTest, ScalePlaneDown4Box_ExactWidths) {
  const int kSavedFlags = benchmark_cpu_info_;
  const int kWidths[] = {1,  2,  3,  4,  5,  7,  8,  9,  15,  16,  17,  24,
                         31, 32, 33, 48, 63, 64, 65, 96, 127, 128, 129, 135};
  for (int dw : kWidths) {
    const int sw = dw * 4;
    const int dh = 3;
    const int sh = dh * 4;

    // 8-bit ScalePlane Down4Box
    {
      align_buffer_page_end(src, sw * sh);
      align_buffer_page_end(dst_c, dw * dh);
      align_buffer_page_end(dst_opt, dw * dh);
      MemRandomize(src, sw * sh);
      for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
          src[r * sw + c] =
              ((r == 0 && (c == 0 || c == 2)) || (r == 2 && c == 0)) ? 2 : 0;
        }
      }
      MaskCpuFlags(disable_cpu_flags_);
      ASSERT_EQ(0, ScalePlane(src, sw, sw, sh, dst_c, dw, dw, dh, kFilterBox));
      MaskCpuFlags(kSavedFlags);
      ASSERT_EQ(0,
                ScalePlane(src, sw, sw, sh, dst_opt, dw, dw, dh, kFilterBox));
      ASSERT_EQ(0, dst_c[0]);
      for (int i = 0; i < dw * dh; ++i) {
        ASSERT_EQ(dst_c[i], dst_opt[i]) << "Plane8 dw=" << dw << " i=" << i;
      }
      free_aligned_buffer_page_end(dst_opt);
      free_aligned_buffer_page_end(dst_c);
      free_aligned_buffer_page_end(src);
    }

    // 16-bit ScalePlane_16 Down4Box + Down4None (full 0..65535 range)
    for (FilterMode f : {kFilterNone, kFilterBox}) {
      align_buffer_page_end(src_b, sw * sh * 2);
      align_buffer_page_end(dst_c_b, dw * dh * 2);
      align_buffer_page_end(dst_opt_b, dw * dh * 2);
      uint16_t* src = reinterpret_cast<uint16_t*>(src_b);
      uint16_t* dst_c = reinterpret_cast<uint16_t*>(dst_c_b);
      uint16_t* dst_opt = reinterpret_cast<uint16_t*>(dst_opt_b);
      for (int i = 0; i < sw * sh; ++i) {
        src[i] =
            (i % 17 == 0)
                ? 65535u
                : ((i % 17 == 1)
                       ? 32768u
                       : static_cast<uint16_t>((i * 40503u + 23u) & 0xffffu));
      }
      MaskCpuFlags(disable_cpu_flags_);
      ASSERT_EQ(0, ScalePlane_16(src, sw, sw, sh, dst_c, dw, dw, dh, f));
      MaskCpuFlags(kSavedFlags);
      ASSERT_EQ(0, ScalePlane_16(src, sw, sw, sh, dst_opt, dw, dw, dh, f));
      for (int i = 0; i < dw * dh; ++i) {
        ASSERT_EQ(dst_c[i], dst_opt[i])
            << "Plane16 f=" << f << " dw=" << dw << " i=" << i;
      }
      free_aligned_buffer_page_end(dst_opt_b);
      free_aligned_buffer_page_end(dst_c_b);
      free_aligned_buffer_page_end(src_b);
    }
  }
}

}  // namespace libyuv
