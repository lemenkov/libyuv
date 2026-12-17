/*
 *  Copyright 2011 The LibYuv Project Authors. All rights reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS. All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#include "libyuv/scale.h"

#include <assert.h>
#include <limits.h>
#include <stdint.h>
#include <string.h>

#include "libyuv/cpu_id.h"
#include "libyuv/planar_functions.h"  // For CopyPlane
#include "libyuv/row.h"
#include "libyuv/scale_row.h"
#include "libyuv/scale_uv.h"  // For UVScale

#ifdef __cplusplus
namespace libyuv {
extern "C" {
#endif

static __inline int Abs(int v) {
  return v >= 0 ? v : -v;
}

#define SUBSAMPLE(v, a, s) (v < 0) ? (-((-v + a) >> s)) : ((v + a) >> s)
#define CENTERSTART(dx, s) (dx < 0) ? -((-dx >> 1) + s) : ((dx >> 1) + s)

// Scale plane, 1/2
// This is an optimized version for scaling down a plane to 1/2 of
// its original size.

static void ScalePlaneDown2(int src_width,
                            int src_height,
                            int dst_width,
                            int dst_height,
                            ptrdiff_t src_stride,
                            ptrdiff_t dst_stride,
                            const uint8_t* src_ptr,
                            uint8_t* dst_ptr,
                            enum FilterMode filtering) {
  int y;
  void (*ScaleRowDown2)(const uint8_t* src_ptr, ptrdiff_t src_stride,
                        uint8_t* dst_ptr, int dst_width) =
      filtering == kFilterNone ? ScaleRowDown2_C : ScaleRowDown2Box_C;
  ptrdiff_t row_stride = src_stride * 2;
  (void)src_width;
  (void)src_height;
  if (!filtering) {
    src_ptr += src_stride;  // Point to odd rows.
    src_stride = 0;
  }

#if defined(HAS_SCALEROWDOWN2_NEON)
  if (TestCpuFlag(kCpuHasNEON)) {
    ScaleRowDown2 = filtering == kFilterNone ? ScaleRowDown2_Any_NEON
                                             : ScaleRowDown2Box_Any_NEON;
    if (IS_ALIGNED(dst_width, 16)) {
      ScaleRowDown2 =
          filtering == kFilterNone ? ScaleRowDown2_NEON : ScaleRowDown2Box_NEON;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN2_SME)
  if (TestCpuFlag(kCpuHasSME) && filtering == kFilterNone) {
    ScaleRowDown2 = ScaleRowDown2_SME;
  }
#endif
#if defined(HAS_SCALEROWDOWN2_SSSE3)
  if (TestCpuFlag(kCpuHasSSSE3)) {
    ScaleRowDown2 = filtering == kFilterNone ? ScaleRowDown2_Any_SSSE3
                                             : ScaleRowDown2Box_Any_SSSE3;
    if (IS_ALIGNED(dst_width, 16)) {
      ScaleRowDown2 = filtering == kFilterNone ? ScaleRowDown2_SSSE3
                                               : ScaleRowDown2Box_SSSE3;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN2_AVX2)
  if (TestCpuFlag(kCpuHasAVX2)) {
    ScaleRowDown2 = filtering == kFilterNone ? ScaleRowDown2_Any_AVX2
                                             : ScaleRowDown2Box_Any_AVX2;
    if (IS_ALIGNED(dst_width, 32)) {
      ScaleRowDown2 =
          filtering == kFilterNone ? ScaleRowDown2_AVX2 : ScaleRowDown2Box_AVX2;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN2_AVX512BW)
  if (TestCpuFlag(kCpuHasAVX512BW)) {
    ScaleRowDown2 = filtering == kFilterNone ? ScaleRowDown2_AVX512BW
                                             : ScaleRowDown2Box_AVX512BW;
  }
#endif
#if defined(HAS_SCALEROWDOWN2_LSX)
  if (TestCpuFlag(kCpuHasLSX)) {
    ScaleRowDown2 = filtering == kFilterNone ? ScaleRowDown2_Any_LSX
                                             : ScaleRowDown2Box_Any_LSX;
    if (IS_ALIGNED(dst_width, 16)) {
      ScaleRowDown2 =
          filtering == kFilterNone ? ScaleRowDown2_LSX : ScaleRowDown2Box_LSX;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN2_LASX)
  if (TestCpuFlag(kCpuHasLASX)) {
    ScaleRowDown2 = filtering == kFilterNone ? ScaleRowDown2_Any_LASX
                                             : ScaleRowDown2Box_Any_LASX;
    if (IS_ALIGNED(dst_width, 32)) {
      ScaleRowDown2 =
          filtering == kFilterNone ? ScaleRowDown2_LASX : ScaleRowDown2Box_LASX;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN2_RVV) && defined(HAS_SCALEROWDOWN2BOX_RVV)
  if (TestCpuFlag(kCpuHasRVV)) {
    ScaleRowDown2 =
        filtering == kFilterNone ? ScaleRowDown2_RVV : ScaleRowDown2Box_RVV;
  }
#endif
#if defined(HAS_SCALEROWDOWN2_WASMSIMD)
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    ScaleRowDown2 = filtering == kFilterNone ? ScaleRowDown2_Any_WASMSIMD
                                             : ScaleRowDown2Box_Any_WASMSIMD;
    if (IS_ALIGNED(dst_width, 16)) {
      ScaleRowDown2 = filtering == kFilterNone ? ScaleRowDown2_WASMSIMD
                                               : ScaleRowDown2Box_WASMSIMD;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN2_HVX)
  if (TestCpuFlag(kCpuHasHVX)) {
    ScaleRowDown2 =
        filtering == kFilterNone ? ScaleRowDown2_HVX : ScaleRowDown2Box_HVX;
  }
#endif

  if (filtering == kFilterLinear) {
    src_stride = 0;
  }
  // TODO(fbarchard): Loop through source height to allow odd height.
  for (y = 0; y < dst_height; ++y) {
    ScaleRowDown2(src_ptr, src_stride, dst_ptr, dst_width);
    src_ptr += row_stride;
    dst_ptr += dst_stride;
  }
}

typedef void (*DivideRow_16Func)(const uint16_t* src_y,
                                 uint16_t* dst_y,
                                 int scale,
                                 int width);
typedef void (*MultiplyRow_16Func)(const uint16_t* src_y,
                                   uint16_t* dst_y,
                                   int scale,
                                   int width);
typedef void (*ScaleRowDown2_16Func)(const uint16_t* src_ptr,
                                     ptrdiff_t src_stride,
                                     uint16_t* dst_ptr,
                                     int dst_width);
typedef void (*ScaleFilterCols_16Func)(uint16_t* dst_ptr,
                                       const uint16_t* src_ptr,
                                       int dst_width,
                                       int x,
                                       int dx);

static ScaleFilterCols_16Func GetScaleFilterCols_16(void) {
  ScaleFilterCols_16Func ScaleFilterCols = ScaleFilterCols_16_C;
#if defined(HAS_SCALEFILTERCOLS_16_SSE2)
  if (TestCpuFlag(kCpuHasSSE2)) {
    ScaleFilterCols = ScaleFilterCols_16_SSE2;
  }
#endif
#if defined(HAS_SCALEFILTERCOLS_16_AVX2)
  if (TestCpuFlag(kCpuHasAVX2)) {
    ScaleFilterCols = ScaleFilterCols_16_AVX2;
  }
#endif
#if defined(HAS_SCALEFILTERCOLS_16_AVX512BW)
  if (TestCpuFlag(kCpuHasAVX512BW)) {
    ScaleFilterCols = ScaleFilterCols_16_AVX512BW;
  }
#endif
#if defined(HAS_SCALEFILTERCOLS_16_NEON)
  if (TestCpuFlag(kCpuHasNEON)) {
    ScaleFilterCols = ScaleFilterCols_16_NEON;
  }
#endif
#if defined(HAS_SCALEFILTERCOLS_16_RVV)
  if (TestCpuFlag(kCpuHasRVV)) {
    ScaleFilterCols = ScaleFilterCols_16_RVV;
  }
#endif
#if defined(HAS_SCALEFILTERCOLS_16_HVX)
  if (TestCpuFlag(kCpuHasHVX)) {
    ScaleFilterCols = ScaleFilterCols_16_HVX;
  }
#endif
#if defined(HAS_SCALEFILTERCOLS_16_WASMSIMD)
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    ScaleFilterCols = ScaleFilterCols_16_WASMSIMD;
  }
#endif
#if defined(HAS_SCALEFILTERCOLS_16_LSX)
  if (TestCpuFlag(kCpuHasLSX)) {
    ScaleFilterCols = ScaleFilterCols_16_LSX;
  }
#endif
#if defined(HAS_SCALEFILTERCOLS_16_LASX)
  if (TestCpuFlag(kCpuHasLASX)) {
    ScaleFilterCols = ScaleFilterCols_16_LASX;
  }
#endif
  return ScaleFilterCols;
}

static DivideRow_16Func GetDivideRow_16(int width) {
  DivideRow_16Func DivideRow = DivideRow_16_C;
#if defined(HAS_DIVIDEROW_16_AVX2)
  if (TestCpuFlag(kCpuHasAVX2)) {
    DivideRow = DivideRow_16_Any_AVX2;
    if (IS_ALIGNED(width, 32)) {
      DivideRow = DivideRow_16_AVX2;
    }
  }
#endif
#if defined(HAS_DIVIDEROW_16_AVX512BW)
  if (TestCpuFlag(kCpuHasAVX512BW)) {
    DivideRow = DivideRow_16_AVX512BW;
  }
#endif
#if defined(HAS_DIVIDEROW_16_NEON)
  if (TestCpuFlag(kCpuHasNEON)) {
    DivideRow = DivideRow_16_Any_NEON;
    if (IS_ALIGNED(width, 16)) {
      DivideRow = DivideRow_16_NEON;
    }
  }
#endif
#if defined(HAS_DIVIDEROW_16_SVE2)
  if (TestCpuFlag(kCpuHasSVE2)) {
    DivideRow = DivideRow_16_SVE2;
  }
#endif
// Avoid per-row SME/NEON streaming transitions inside row-wise scaling loops.
#if defined(HAS_DIVIDEROW_16_HVX)
  if (TestCpuFlag(kCpuHasHVX)) {
    DivideRow = DivideRow_16_HVX;
  }
#endif
#if defined(HAS_DIVIDEROW_16_RVV)
  if (TestCpuFlag(kCpuHasRVV)) {
    DivideRow = DivideRow_16_RVV;
  }
#endif
#if defined(HAS_DIVIDEROW_16_LSX)
  if (TestCpuFlag(kCpuHasLSX)) {
    DivideRow = DivideRow_16_Any_LSX;
    if (IS_ALIGNED(width, 16)) {
      DivideRow = DivideRow_16_LSX;
    }
  }
#endif
#if defined(HAS_DIVIDEROW_16_LASX)
  if (TestCpuFlag(kCpuHasLASX)) {
    DivideRow = DivideRow_16_Any_LASX;
    if (IS_ALIGNED(width, 32)) {
      DivideRow = DivideRow_16_LASX;
    }
  }
#endif
#if defined(HAS_DIVIDEROW_16_WASMSIMD)
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    DivideRow = DivideRow_16_Any_WASMSIMD;
    if (IS_ALIGNED(width, 16)) {
      DivideRow = DivideRow_16_WASMSIMD;
    }
  }
#endif
  (void)width;
  return DivideRow;
}

static MultiplyRow_16Func GetMultiplyRow_16(int width) {
  MultiplyRow_16Func MultiplyRow = MultiplyRow_16_C;
#if defined(HAS_MULTIPLYROW_16_AVX2)
  if (TestCpuFlag(kCpuHasAVX2)) {
    MultiplyRow = MultiplyRow_16_Any_AVX2;
    if (IS_ALIGNED(width, 32)) {
      MultiplyRow = MultiplyRow_16_AVX2;
    }
  }
#endif
#if defined(HAS_MULTIPLYROW_16_AVX512BW)
  if (TestCpuFlag(kCpuHasAVX512BW)) {
    MultiplyRow = MultiplyRow_16_AVX512BW;
  }
#endif
#if defined(HAS_MULTIPLYROW_16_NEON)
  if (TestCpuFlag(kCpuHasNEON)) {
    MultiplyRow = MultiplyRow_16_Any_NEON;
    if (IS_ALIGNED(width, 16)) {
      MultiplyRow = MultiplyRow_16_NEON;
    }
  }
#endif
// Avoid per-row SME/NEON streaming transitions inside row-wise scaling loops.
#if defined(HAS_MULTIPLYROW_16_RVV)
  if (TestCpuFlag(kCpuHasRVV)) {
    MultiplyRow = MultiplyRow_16_RVV;
  }
#endif
#if defined(HAS_MULTIPLYROW_16_WASMSIMD)
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    MultiplyRow = MultiplyRow_16_Any_WASMSIMD;
    if (IS_ALIGNED(width, 16)) {
      MultiplyRow = MultiplyRow_16_WASMSIMD;
    }
  }
#endif
#if defined(HAS_MULTIPLYROW_16_HVX)
  if (TestCpuFlag(kCpuHasHVX)) {
    MultiplyRow = MultiplyRow_16_HVX;
  }
#endif
#if defined(HAS_MULTIPLYROW_16_LSX)
  if (TestCpuFlag(kCpuHasLSX)) {
    MultiplyRow = MultiplyRow_16_Any_LSX;
    if (IS_ALIGNED(width, 16)) {
      MultiplyRow = MultiplyRow_16_LSX;
    }
  }
#endif
#if defined(HAS_MULTIPLYROW_16_LASX)
  if (TestCpuFlag(kCpuHasLASX)) {
    MultiplyRow = MultiplyRow_16_Any_LASX;
    if (IS_ALIGNED(width, 32)) {
      MultiplyRow = MultiplyRow_16_LASX;
    }
  }
#endif
  (void)width;
  return MultiplyRow;
}

static ScaleRowDown2_16Func GetScaleRowDown2_16(int dst_width,
                                                enum FilterMode filtering) {
  ScaleRowDown2_16Func ScaleRowDown2 =
      filtering == kFilterNone ? ScaleRowDown2_16_C : ScaleRowDown2Box_16_C;
#if defined(HAS_SCALEROWDOWN2_16_NEON)
  if (TestCpuFlag(kCpuHasNEON)) {
    ScaleRowDown2 = filtering == kFilterNone ? ScaleRowDown2_16_Any_NEON
                                             : ScaleRowDown2Box_16_Any_NEON;
    if (filtering != kFilterNone && IS_ALIGNED(dst_width, 8)) {
      ScaleRowDown2 = ScaleRowDown2Box_16_NEON;
    } else if (filtering == kFilterNone && IS_ALIGNED(dst_width, 16)) {
      ScaleRowDown2 = ScaleRowDown2_16_NEON;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN2_16_SME)
  if (TestCpuFlag(kCpuHasSME) && filtering == kFilterNone) {
    ScaleRowDown2 = ScaleRowDown2_16_SME;
  }
#endif
#if defined(HAS_SCALEROWDOWN2_16_SSE2)
  if (TestCpuFlag(kCpuHasSSE2)) {
    ScaleRowDown2 = filtering == kFilterNone ? ScaleRowDown2_16_Any_SSE2
                                             : ScaleRowDown2Box_16_Any_SSE2;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleRowDown2 = filtering == kFilterNone ? ScaleRowDown2_16_SSE2
                                               : ScaleRowDown2Box_16_SSE2;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN2_16_AVX2)
  if (TestCpuFlag(kCpuHasAVX2)) {
    ScaleRowDown2 = filtering == kFilterNone ? ScaleRowDown2_16_Any_AVX2
                                             : ScaleRowDown2Box_16_Any_AVX2;
    if (IS_ALIGNED(dst_width, 16)) {
      ScaleRowDown2 = filtering == kFilterNone ? ScaleRowDown2_16_AVX2
                                               : ScaleRowDown2Box_16_AVX2;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN2_16_AVX512BW)
  if (TestCpuFlag(kCpuHasAVX512BW)) {
    ScaleRowDown2 = filtering == kFilterNone ? ScaleRowDown2_16_AVX512BW
                                             : ScaleRowDown2Box_16_AVX512BW;
  }
#endif
#if defined(HAS_SCALEROWDOWN2_16_LSX)
  if (TestCpuFlag(kCpuHasLSX)) {
    ScaleRowDown2 = filtering == kFilterNone ? ScaleRowDown2_16_Any_LSX
                                             : ScaleRowDown2Box_16_Any_LSX;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleRowDown2 = filtering == kFilterNone ? ScaleRowDown2_16_LSX
                                               : ScaleRowDown2Box_16_LSX;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN2_16_LASX)
  if (TestCpuFlag(kCpuHasLASX)) {
    ScaleRowDown2 = filtering == kFilterNone ? ScaleRowDown2_16_Any_LASX
                                             : ScaleRowDown2Box_16_Any_LASX;
    if (IS_ALIGNED(dst_width, 16)) {
      ScaleRowDown2 = filtering == kFilterNone ? ScaleRowDown2_16_LASX
                                               : ScaleRowDown2Box_16_LASX;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN2_16_RVV) && defined(HAS_SCALEROWDOWN2BOX_16_RVV)
  if (TestCpuFlag(kCpuHasRVV)) {
    ScaleRowDown2 = filtering == kFilterNone ? ScaleRowDown2_16_RVV
                                             : ScaleRowDown2Box_16_RVV;
  }
#endif
#if defined(HAS_SCALEROWDOWN2_16_WASMSIMD)
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    ScaleRowDown2 = filtering == kFilterNone ? ScaleRowDown2_16_Any_WASMSIMD
                                             : ScaleRowDown2Box_16_Any_WASMSIMD;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleRowDown2 = filtering == kFilterNone ? ScaleRowDown2_16_WASMSIMD
                                               : ScaleRowDown2Box_16_WASMSIMD;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN2_16_HVX)
  if (TestCpuFlag(kCpuHasHVX)) {
    ScaleRowDown2 = filtering == kFilterNone ? ScaleRowDown2_16_HVX
                                             : ScaleRowDown2Box_16_HVX;
  }
#endif
  (void)dst_width;
  return ScaleRowDown2;
}

static int ScalePlaneDown2_16_Depth(int src_width,
                                    int src_height,
                                    int dst_width,
                                    int dst_height,
                                    ptrdiff_t src_stride,
                                    ptrdiff_t dst_stride,
                                    const uint16_t* src_ptr,
                                    uint16_t* dst_ptr,
                                    enum FilterMode filtering,
                                    int depth) {
  int y;
  ScaleRowDown2_16Func ScaleRowDown2 =
      GetScaleRowDown2_16(dst_width, filtering);
  ptrdiff_t row_stride = src_stride * 2;
  (void)src_height;
  if (depth == 16 || filtering == kFilterNone) {
    (void)src_width;
    if (!filtering) {
      src_ptr += src_stride;  // Point to odd rows.
      src_stride = 0;
    }
    if (filtering == kFilterLinear) {
      src_stride = 0;
    }
    // TODO(fbarchard): Loop through source height to allow odd height.
    for (y = 0; y < dst_height; ++y) {
      ScaleRowDown2(src_ptr, src_stride, dst_ptr, dst_width);
      src_ptr += row_stride;
      dst_ptr += dst_stride;
    }
    return 0;
  }

  {
    const int src_row_pixels = dst_width * 2;
    const int src_tmp_stride = (src_row_pixels + 31) & ~31;
    const int dst_tmp_stride = (dst_width + 31) & ~31;
    const int div_scale = 1 << depth;
    const int mul_scale = 1 << (16 - depth);
    const size_t buf_words =
        (size_t)src_tmp_stride * 2 + (size_t)dst_tmp_stride;
    align_buffer_64(row_buf, buf_words * sizeof(uint16_t));
    if (!row_buf) {
      return 1;
    }
    uint16_t* row0 = (uint16_t*)row_buf;
    uint16_t* dst_tmp = row0 + (ptrdiff_t)src_tmp_stride * 2;
    DivideRow_16Func DivideRow = GetDivideRow_16(src_row_pixels);
    MultiplyRow_16Func MultiplyRow = GetMultiplyRow_16(dst_width);
    const ptrdiff_t row2_offset = (filtering == kFilterLinear) ? 0 : src_stride;
    (void)src_width;
    for (y = 0; y < dst_height; ++y) {
      DivideRow(src_ptr, row0, div_scale, src_row_pixels);
      DivideRow(src_ptr + row2_offset, row0 + src_tmp_stride, div_scale,
                src_row_pixels);
      ScaleRowDown2(row0, src_tmp_stride, dst_tmp, dst_width);
      MultiplyRow(dst_tmp, dst_ptr, mul_scale, dst_width);
      src_ptr += row_stride;
      dst_ptr += dst_stride;
    }
    free_aligned_buffer_64(row_buf);
  }
  return 0;
}

static int ScalePlaneDown4Box_16_Depth(int src_width,
                                       int src_height,
                                       int dst_width,
                                       int dst_height,
                                       ptrdiff_t src_stride,
                                       ptrdiff_t dst_stride,
                                       const uint16_t* src_ptr,
                                       uint16_t* dst_ptr,
                                       int depth) {
  int y;
  const int src_row_pixels = dst_width * 4;
  const int mid_pixels = dst_width * 2;
  const int src_tmp_stride = (src_row_pixels + 31) & ~31;
  const int mid_tmp_stride = (mid_pixels + 31) & ~31;
  const int dst_tmp_stride = (dst_width + 31) & ~31;
  const int div_scale = 1 << depth;
  const int mul_scale = 1 << (16 - depth);
  const size_t buf_words = (size_t)src_tmp_stride * 2 +
                           (size_t)mid_tmp_stride * 2 + (size_t)dst_tmp_stride;
  ptrdiff_t row_stride = src_stride * 4;
  (void)src_width;
  (void)src_height;
  align_buffer_64(row_buf, buf_words * sizeof(uint16_t));
  if (!row_buf) {
    return 1;
  }
  {
    uint16_t* row0 = (uint16_t*)row_buf;
    uint16_t* mid0 = row0 + (ptrdiff_t)src_tmp_stride * 2;
    uint16_t* dst_tmp = mid0 + (ptrdiff_t)mid_tmp_stride * 2;
    DivideRow_16Func DivideRow = GetDivideRow_16(src_row_pixels);
    ScaleRowDown2_16Func ScaleRowDown2BoxMid =
        GetScaleRowDown2_16(mid_pixels, kFilterBox);
    ScaleRowDown2_16Func ScaleRowDown2BoxDst =
        GetScaleRowDown2_16(dst_width, kFilterBox);
    MultiplyRow_16Func MultiplyRow = GetMultiplyRow_16(dst_width);
    for (y = 0; y < dst_height; ++y) {
      DivideRow(src_ptr, row0, div_scale, src_row_pixels);
      DivideRow(src_ptr + src_stride, row0 + src_tmp_stride, div_scale,
                src_row_pixels);
      ScaleRowDown2BoxMid(row0, src_tmp_stride, mid0, mid_pixels);

      DivideRow(src_ptr + src_stride * 2, row0, div_scale, src_row_pixels);
      DivideRow(src_ptr + src_stride * 3, row0 + src_tmp_stride, div_scale,
                src_row_pixels);
      ScaleRowDown2BoxMid(row0, src_tmp_stride, mid0 + mid_tmp_stride,
                          mid_pixels);

      ScaleRowDown2BoxDst(mid0, mid_tmp_stride, dst_tmp, dst_width);
      MultiplyRow(dst_tmp, dst_ptr, mul_scale, dst_width);
      src_ptr += row_stride;
      dst_ptr += dst_stride;
    }
  }
  free_aligned_buffer_64(row_buf);
  return 0;
}

static void ScalePlaneDown2_16(int src_width,
                               int src_height,
                               int dst_width,
                               int dst_height,
                               ptrdiff_t src_stride,
                               ptrdiff_t dst_stride,
                               const uint16_t* src_ptr,
                               uint16_t* dst_ptr,
                               enum FilterMode filtering) {
  ScalePlaneDown2_16_Depth(src_width, src_height, dst_width, dst_height,
                           src_stride, dst_stride, src_ptr, dst_ptr, filtering,
                           16);
}

// Scale plane, 1/4
// This is an optimized version for scaling down a plane to 1/4 of
// its original size.

static void ScalePlaneDown4(int src_width,
                            int src_height,
                            int dst_width,
                            int dst_height,
                            ptrdiff_t src_stride,
                            ptrdiff_t dst_stride,
                            const uint8_t* src_ptr,
                            uint8_t* dst_ptr,
                            enum FilterMode filtering) {
  int y;
  void (*ScaleRowDown4)(const uint8_t* src_ptr, ptrdiff_t src_stride,
                        uint8_t* dst_ptr, int dst_width) =
      filtering ? ScaleRowDown4Box_C : ScaleRowDown4_C;
  ptrdiff_t row_stride = src_stride * 4;
  (void)src_width;
  (void)src_height;
  if (!filtering) {
    src_ptr += src_stride * 2;  // Point to row 2.
    src_stride = 0;
  }
#if defined(HAS_SCALEROWDOWN4_NEON)
  if (TestCpuFlag(kCpuHasNEON)) {
    ScaleRowDown4 =
        filtering ? ScaleRowDown4Box_Any_NEON : ScaleRowDown4_Any_NEON;
    if (IS_ALIGNED(dst_width, 16)) {
      ScaleRowDown4 = filtering ? ScaleRowDown4Box_NEON : ScaleRowDown4_NEON;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN4_SSSE3)
  if (TestCpuFlag(kCpuHasSSSE3)) {
    ScaleRowDown4 =
        filtering ? ScaleRowDown4Box_Any_SSSE3 : ScaleRowDown4_Any_SSSE3;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleRowDown4 = filtering ? ScaleRowDown4Box_SSSE3 : ScaleRowDown4_SSSE3;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN4_AVX2)
  if (TestCpuFlag(kCpuHasAVX2)) {
    ScaleRowDown4 =
        filtering ? ScaleRowDown4Box_Any_AVX2 : ScaleRowDown4_Any_AVX2;
    if (IS_ALIGNED(dst_width, 16)) {
      ScaleRowDown4 = filtering ? ScaleRowDown4Box_AVX2 : ScaleRowDown4_AVX2;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN4_LSX)
  if (TestCpuFlag(kCpuHasLSX)) {
    ScaleRowDown4 =
        filtering ? ScaleRowDown4Box_Any_LSX : ScaleRowDown4_Any_LSX;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleRowDown4 = filtering ? ScaleRowDown4Box_LSX : ScaleRowDown4_LSX;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN4_LASX)
  if (TestCpuFlag(kCpuHasLASX)) {
    ScaleRowDown4 =
        filtering ? ScaleRowDown4Box_Any_LASX : ScaleRowDown4_Any_LASX;
    if (IS_ALIGNED(dst_width, 16)) {
      ScaleRowDown4 = filtering ? ScaleRowDown4Box_LASX : ScaleRowDown4_LASX;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN4_RVV)
  if (TestCpuFlag(kCpuHasRVV)) {
    ScaleRowDown4 = filtering ? ScaleRowDown4Box_RVV : ScaleRowDown4_RVV;
  }
#endif
#if defined(HAS_SCALEROWDOWN4_WASMSIMD)
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    ScaleRowDown4 =
        filtering ? ScaleRowDown4Box_Any_WASMSIMD : ScaleRowDown4_Any_WASMSIMD;
    if (IS_ALIGNED(dst_width, 16)) {
      ScaleRowDown4 =
          filtering ? ScaleRowDown4Box_WASMSIMD : ScaleRowDown4_WASMSIMD;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN4_HVX)
  if (TestCpuFlag(kCpuHasHVX)) {
    ScaleRowDown4 = filtering ? ScaleRowDown4Box_HVX : ScaleRowDown4_HVX;
  }
#endif

  if (filtering == kFilterLinear) {
    src_stride = 0;
  }
  for (y = 0; y < dst_height; ++y) {
    ScaleRowDown4(src_ptr, src_stride, dst_ptr, dst_width);
    src_ptr += row_stride;
    dst_ptr += dst_stride;
  }
}

static void ScalePlaneDown4_16(int src_width,
                               int src_height,
                               int dst_width,
                               int dst_height,
                               ptrdiff_t src_stride,
                               ptrdiff_t dst_stride,
                               const uint16_t* src_ptr,
                               uint16_t* dst_ptr,
                               enum FilterMode filtering) {
  int y;
  void (*ScaleRowDown4)(const uint16_t* src_ptr, ptrdiff_t src_stride,
                        uint16_t* dst_ptr, int dst_width) =
      filtering ? ScaleRowDown4Box_16_C : ScaleRowDown4_16_C;
  ptrdiff_t row_stride = src_stride * 4;
  (void)src_width;
  (void)src_height;
  if (!filtering) {
    src_ptr += src_stride * 2;  // Point to row 2.
    src_stride = 0;
  }
#if defined(HAS_SCALEROWDOWN4_16_AVX2)
  if (TestCpuFlag(kCpuHasAVX2)) {
    ScaleRowDown4 =
        filtering ? ScaleRowDown4Box_16_Any_AVX2 : ScaleRowDown4_16_Any_AVX2;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleRowDown4 =
          filtering ? ScaleRowDown4Box_16_AVX2 : ScaleRowDown4_16_AVX2;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN4_16_NEON)
  if (TestCpuFlag(kCpuHasNEON)) {
    ScaleRowDown4 =
        filtering ? ScaleRowDown4Box_16_Any_NEON : ScaleRowDown4_16_Any_NEON;
    if (filtering ? IS_ALIGNED(dst_width, 4) : IS_ALIGNED(dst_width, 8)) {
      ScaleRowDown4 =
          filtering ? ScaleRowDown4Box_16_NEON : ScaleRowDown4_16_NEON;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN4_16_RVV) && defined(HAS_SCALEROWDOWN4BOX_16_RVV)
  if (TestCpuFlag(kCpuHasRVV)) {
    ScaleRowDown4 = filtering ? ScaleRowDown4Box_16_RVV : ScaleRowDown4_16_RVV;
  }
#endif
#if defined(HAS_SCALEROWDOWN4_16_HVX)
  if (TestCpuFlag(kCpuHasHVX)) {
    ScaleRowDown4 =
        filtering ? ScaleRowDown4Box_16_Any_HVX : ScaleRowDown4_16_Any_HVX;
    if (IS_ALIGNED(dst_width, 64)) {
      ScaleRowDown4 =
          filtering ? ScaleRowDown4Box_16_HVX : ScaleRowDown4_16_HVX;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN4_16_WASMSIMD)
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    ScaleRowDown4 = filtering ? ScaleRowDown4Box_16_Any_WASMSIMD
                              : ScaleRowDown4_16_Any_WASMSIMD;
    if (filtering ? IS_ALIGNED(dst_width, 4) : IS_ALIGNED(dst_width, 8)) {
      ScaleRowDown4 =
          filtering ? ScaleRowDown4Box_16_WASMSIMD : ScaleRowDown4_16_WASMSIMD;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN4_16_LSX)
  if (TestCpuFlag(kCpuHasLSX)) {
    ScaleRowDown4 =
        filtering ? ScaleRowDown4Box_16_Any_LSX : ScaleRowDown4_16_Any_LSX;
    if (IS_ALIGNED(dst_width, 4)) {
      ScaleRowDown4 =
          filtering ? ScaleRowDown4Box_16_LSX : ScaleRowDown4_16_LSX;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN4_16_LASX)
  if (TestCpuFlag(kCpuHasLASX)) {
    ScaleRowDown4 =
        filtering ? ScaleRowDown4Box_16_Any_LASX : ScaleRowDown4_16_Any_LASX;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleRowDown4 =
          filtering ? ScaleRowDown4Box_16_LASX : ScaleRowDown4_16_LASX;
    }
  }
#endif

  if (filtering == kFilterLinear) {
    src_stride = 0;
  }
  for (y = 0; y < dst_height; ++y) {
    ScaleRowDown4(src_ptr, src_stride, dst_ptr, dst_width);
    src_ptr += row_stride;
    dst_ptr += dst_stride;
  }
}

// Scale plane down, 3/4
static void ScalePlaneDown34(int src_width,
                             int src_height,
                             int dst_width,
                             int dst_height,
                             ptrdiff_t src_stride,
                             ptrdiff_t dst_stride,
                             const uint8_t* src_ptr,
                             uint8_t* dst_ptr,
                             enum FilterMode filtering) {
  int y;
  void (*ScaleRowDown34_0)(const uint8_t* src_ptr, ptrdiff_t src_stride,
                           uint8_t* dst_ptr, int dst_width);
  void (*ScaleRowDown34_1)(const uint8_t* src_ptr, ptrdiff_t src_stride,
                           uint8_t* dst_ptr, int dst_width);
  const ptrdiff_t filter_stride = (filtering == kFilterLinear) ? 0 : src_stride;
  (void)src_width;
  (void)src_height;
  assert(dst_width % 3 == 0);
  if (!filtering) {
    ScaleRowDown34_0 = ScaleRowDown34_C;
    ScaleRowDown34_1 = ScaleRowDown34_C;
  } else {
    ScaleRowDown34_0 = ScaleRowDown34_0_Box_C;
    ScaleRowDown34_1 = ScaleRowDown34_1_Box_C;
  }
#if defined(HAS_SCALEROWDOWN34_NEON)
  if (TestCpuFlag(kCpuHasNEON)) {
#if defined(__aarch64__)
    if (dst_width % 48 == 0) {
#else
    if (dst_width % 24 == 0) {
#endif
      if (!filtering) {
        ScaleRowDown34_0 = ScaleRowDown34_NEON;
        ScaleRowDown34_1 = ScaleRowDown34_NEON;
      } else {
        ScaleRowDown34_0 = ScaleRowDown34_0_Box_NEON;
        ScaleRowDown34_1 = ScaleRowDown34_1_Box_NEON;
      }
    } else {
      if (!filtering) {
        ScaleRowDown34_0 = ScaleRowDown34_Any_NEON;
        ScaleRowDown34_1 = ScaleRowDown34_Any_NEON;
      } else {
        ScaleRowDown34_0 = ScaleRowDown34_0_Box_Any_NEON;
        ScaleRowDown34_1 = ScaleRowDown34_1_Box_Any_NEON;
      }
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN34_LSX)
  if (TestCpuFlag(kCpuHasLSX)) {
    if (dst_width % 12 == 0) {
      if (!filtering) {
        ScaleRowDown34_0 = ScaleRowDown34_LSX;
        ScaleRowDown34_1 = ScaleRowDown34_LSX;
      } else {
        ScaleRowDown34_0 = ScaleRowDown34_0_Box_LSX;
        ScaleRowDown34_1 = ScaleRowDown34_1_Box_LSX;
      }
    } else {
      if (!filtering) {
        ScaleRowDown34_0 = ScaleRowDown34_Any_LSX;
        ScaleRowDown34_1 = ScaleRowDown34_Any_LSX;
      } else {
        ScaleRowDown34_0 = ScaleRowDown34_0_Box_Any_LSX;
        ScaleRowDown34_1 = ScaleRowDown34_1_Box_Any_LSX;
      }
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN34_LASX)
  if (TestCpuFlag(kCpuHasLASX)) {
    if (dst_width % 24 == 0) {
      if (!filtering) {
        ScaleRowDown34_0 = ScaleRowDown34_LASX;
        ScaleRowDown34_1 = ScaleRowDown34_LASX;
      } else {
        ScaleRowDown34_0 = ScaleRowDown34_0_Box_LASX;
        ScaleRowDown34_1 = ScaleRowDown34_1_Box_LASX;
      }
    } else {
      if (!filtering) {
        ScaleRowDown34_0 = ScaleRowDown34_Any_LASX;
        ScaleRowDown34_1 = ScaleRowDown34_Any_LASX;
      } else {
        ScaleRowDown34_0 = ScaleRowDown34_0_Box_Any_LASX;
        ScaleRowDown34_1 = ScaleRowDown34_1_Box_Any_LASX;
      }
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN34_AVX2)
  if (TestCpuFlag(kCpuHasAVX2)) {
    if (dst_width % 24 == 0) {
      if (!filtering) {
        ScaleRowDown34_0 = ScaleRowDown34_AVX2;
        ScaleRowDown34_1 = ScaleRowDown34_AVX2;
      } else {
        ScaleRowDown34_0 = ScaleRowDown34_0_Box_AVX2;
        ScaleRowDown34_1 = ScaleRowDown34_1_Box_AVX2;
      }
    } else {
      if (!filtering) {
        ScaleRowDown34_0 = ScaleRowDown34_Any_AVX2;
        ScaleRowDown34_1 = ScaleRowDown34_Any_AVX2;
      } else {
        ScaleRowDown34_0 = ScaleRowDown34_0_Box_Any_AVX2;
        ScaleRowDown34_1 = ScaleRowDown34_1_Box_Any_AVX2;
      }
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN34_RVV)
  if (TestCpuFlag(kCpuHasRVV)) {
    if (!filtering) {
      ScaleRowDown34_0 = ScaleRowDown34_RVV;
      ScaleRowDown34_1 = ScaleRowDown34_RVV;
    } else {
      ScaleRowDown34_0 = ScaleRowDown34_0_Box_RVV;
      ScaleRowDown34_1 = ScaleRowDown34_1_Box_RVV;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN34_HVX)
  if (TestCpuFlag(kCpuHasHVX)) {
    if (!filtering) {
      ScaleRowDown34_0 = ScaleRowDown34_Any_HVX;
      ScaleRowDown34_1 = ScaleRowDown34_Any_HVX;
    } else {
      ScaleRowDown34_0 = ScaleRowDown34_0_Box_Any_HVX;
      ScaleRowDown34_1 = ScaleRowDown34_1_Box_Any_HVX;
    }
    if (dst_width % 384 == 0) {
      if (!filtering) {
        ScaleRowDown34_0 = ScaleRowDown34_HVX;
        ScaleRowDown34_1 = ScaleRowDown34_HVX;
      } else {
        ScaleRowDown34_0 = ScaleRowDown34_0_Box_HVX;
        ScaleRowDown34_1 = ScaleRowDown34_1_Box_HVX;
      }
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN34_WASMSIMD)
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    if (dst_width % 24 == 0) {
      if (!filtering) {
        ScaleRowDown34_0 = ScaleRowDown34_WASMSIMD;
        ScaleRowDown34_1 = ScaleRowDown34_WASMSIMD;
      } else {
        ScaleRowDown34_0 = ScaleRowDown34_0_Box_WASMSIMD;
        ScaleRowDown34_1 = ScaleRowDown34_1_Box_WASMSIMD;
      }
    } else {
      if (!filtering) {
        ScaleRowDown34_0 = ScaleRowDown34_Any_WASMSIMD;
        ScaleRowDown34_1 = ScaleRowDown34_Any_WASMSIMD;
      } else {
        ScaleRowDown34_0 = ScaleRowDown34_0_Box_Any_WASMSIMD;
        ScaleRowDown34_1 = ScaleRowDown34_1_Box_Any_WASMSIMD;
      }
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN34_RELAXEDSIMD)
  if (TestCpuFlag(kCpuHasRELAXEDSIMD)) {
    if (dst_width % 24 == 0) {
      if (!filtering) {
        ScaleRowDown34_0 = ScaleRowDown34_RELAXEDSIMD;
        ScaleRowDown34_1 = ScaleRowDown34_RELAXEDSIMD;
      } else {
        ScaleRowDown34_0 = ScaleRowDown34_0_Box_RELAXEDSIMD;
        ScaleRowDown34_1 = ScaleRowDown34_1_Box_RELAXEDSIMD;
      }
    } else {
      if (!filtering) {
        ScaleRowDown34_0 = ScaleRowDown34_Any_RELAXEDSIMD;
        ScaleRowDown34_1 = ScaleRowDown34_Any_RELAXEDSIMD;
      } else {
        ScaleRowDown34_0 = ScaleRowDown34_0_Box_Any_RELAXEDSIMD;
        ScaleRowDown34_1 = ScaleRowDown34_1_Box_Any_RELAXEDSIMD;
      }
    }
  }
#endif

  for (y = 0; y < dst_height - 2; y += 3) {
    ScaleRowDown34_0(src_ptr, filter_stride, dst_ptr, dst_width);
    src_ptr += src_stride;
    dst_ptr += dst_stride;
    ScaleRowDown34_1(src_ptr, filter_stride, dst_ptr, dst_width);
    src_ptr += src_stride;
    dst_ptr += dst_stride;
    ScaleRowDown34_0(src_ptr + src_stride, -filter_stride, dst_ptr, dst_width);
    src_ptr += src_stride * 2;
    dst_ptr += dst_stride;
  }

  // Remainder 1 or 2 rows with last row vertically unfiltered
  if ((dst_height % 3) == 2) {
    ScaleRowDown34_0(src_ptr, filter_stride, dst_ptr, dst_width);
    src_ptr += src_stride;
    dst_ptr += dst_stride;
    ScaleRowDown34_1(src_ptr, 0, dst_ptr, dst_width);
  } else if ((dst_height % 3) == 1) {
    ScaleRowDown34_0(src_ptr, 0, dst_ptr, dst_width);
  }
}

static void ScalePlaneDown34_16(int src_width,
                                int src_height,
                                int dst_width,
                                int dst_height,
                                ptrdiff_t src_stride,
                                ptrdiff_t dst_stride,
                                const uint16_t* src_ptr,
                                uint16_t* dst_ptr,
                                enum FilterMode filtering) {
  int y;
  void (*ScaleRowDown34_0)(const uint16_t* src_ptr, ptrdiff_t src_stride,
                           uint16_t* dst_ptr, int dst_width);
  void (*ScaleRowDown34_1)(const uint16_t* src_ptr, ptrdiff_t src_stride,
                           uint16_t* dst_ptr, int dst_width);
  const ptrdiff_t filter_stride = (filtering == kFilterLinear) ? 0 : src_stride;
  (void)src_width;
  (void)src_height;
  assert(dst_width % 3 == 0);
  if (!filtering) {
    ScaleRowDown34_0 = ScaleRowDown34_16_C;
    ScaleRowDown34_1 = ScaleRowDown34_16_C;
  } else {
    ScaleRowDown34_0 = ScaleRowDown34_0_Box_16_C;
    ScaleRowDown34_1 = ScaleRowDown34_1_Box_16_C;
  }
#if defined(HAS_SCALEROWDOWN34_16_AVX2)
  if (TestCpuFlag(kCpuHasAVX2)) {
    if (!filtering) {
      ScaleRowDown34_0 = ScaleRowDown34_16_Any_AVX2;
      ScaleRowDown34_1 = ScaleRowDown34_16_Any_AVX2;
      if (dst_width % 12 == 0) {
        ScaleRowDown34_0 = ScaleRowDown34_16_AVX2;
        ScaleRowDown34_1 = ScaleRowDown34_16_AVX2;
      }
    } else {
      ScaleRowDown34_0 = ScaleRowDown34_0_Box_16_Any_AVX2;
      ScaleRowDown34_1 = ScaleRowDown34_1_Box_16_Any_AVX2;
      if (dst_width % 6 == 0) {
        ScaleRowDown34_0 = ScaleRowDown34_0_Box_16_AVX2;
        ScaleRowDown34_1 = ScaleRowDown34_1_Box_16_AVX2;
      }
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN34_16_NEON)
  if (TestCpuFlag(kCpuHasNEON)) {
    if (!filtering) {
      ScaleRowDown34_0 = ScaleRowDown34_16_Any_NEON;
      ScaleRowDown34_1 = ScaleRowDown34_16_Any_NEON;
    } else {
      ScaleRowDown34_0 = ScaleRowDown34_0_Box_16_Any_NEON;
      ScaleRowDown34_1 = ScaleRowDown34_1_Box_16_Any_NEON;
    }
    if (dst_width % 12 == 0) {
      if (!filtering) {
        ScaleRowDown34_0 = ScaleRowDown34_16_NEON;
        ScaleRowDown34_1 = ScaleRowDown34_16_NEON;
      } else {
        ScaleRowDown34_0 = ScaleRowDown34_0_Box_16_NEON;
        ScaleRowDown34_1 = ScaleRowDown34_1_Box_16_NEON;
      }
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN34_16_RVV) &&       \
    defined(HAS_SCALEROWDOWN34_0_BOX_16_RVV) && \
    defined(HAS_SCALEROWDOWN34_1_BOX_16_RVV)
  if (TestCpuFlag(kCpuHasRVV)) {
    if (!filtering) {
      ScaleRowDown34_0 = ScaleRowDown34_16_RVV;
      ScaleRowDown34_1 = ScaleRowDown34_16_RVV;
    } else {
      ScaleRowDown34_0 = ScaleRowDown34_0_Box_16_RVV;
      ScaleRowDown34_1 = ScaleRowDown34_1_Box_16_RVV;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN34_16_HVX)
  if (TestCpuFlag(kCpuHasHVX)) {
    if (!filtering) {
      ScaleRowDown34_0 = ScaleRowDown34_16_Any_HVX;
      ScaleRowDown34_1 = ScaleRowDown34_16_Any_HVX;
    } else {
      ScaleRowDown34_0 = ScaleRowDown34_0_Box_16_Any_HVX;
      ScaleRowDown34_1 = ScaleRowDown34_1_Box_16_Any_HVX;
    }
    if (dst_width % 192 == 0) {
      if (!filtering) {
        ScaleRowDown34_0 = ScaleRowDown34_16_HVX;
        ScaleRowDown34_1 = ScaleRowDown34_16_HVX;
      } else {
        ScaleRowDown34_0 = ScaleRowDown34_0_Box_16_HVX;
        ScaleRowDown34_1 = ScaleRowDown34_1_Box_16_HVX;
      }
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN34_16_WASMSIMD)
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    if (!filtering) {
      ScaleRowDown34_0 = ScaleRowDown34_16_Any_WASMSIMD;
      ScaleRowDown34_1 = ScaleRowDown34_16_Any_WASMSIMD;
    } else {
      ScaleRowDown34_0 = ScaleRowDown34_0_Box_16_Any_WASMSIMD;
      ScaleRowDown34_1 = ScaleRowDown34_1_Box_16_Any_WASMSIMD;
    }
    if (dst_width % 6 == 0) {
      if (!filtering) {
        ScaleRowDown34_0 = ScaleRowDown34_16_WASMSIMD;
        ScaleRowDown34_1 = ScaleRowDown34_16_WASMSIMD;
      } else {
        ScaleRowDown34_0 = ScaleRowDown34_0_Box_16_WASMSIMD;
        ScaleRowDown34_1 = ScaleRowDown34_1_Box_16_WASMSIMD;
      }
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN34_16_LSX)
  if (TestCpuFlag(kCpuHasLSX)) {
    if (!filtering) {
      ScaleRowDown34_0 = ScaleRowDown34_16_Any_LSX;
      ScaleRowDown34_1 = ScaleRowDown34_16_Any_LSX;
    } else {
      ScaleRowDown34_0 = ScaleRowDown34_0_Box_16_Any_LSX;
      ScaleRowDown34_1 = ScaleRowDown34_1_Box_16_Any_LSX;
    }
    if (dst_width % 6 == 0) {
      if (!filtering) {
        ScaleRowDown34_0 = ScaleRowDown34_16_LSX;
        ScaleRowDown34_1 = ScaleRowDown34_16_LSX;
      } else {
        ScaleRowDown34_0 = ScaleRowDown34_0_Box_16_LSX;
        ScaleRowDown34_1 = ScaleRowDown34_1_Box_16_LSX;
      }
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN34_16_LASX)
  if (TestCpuFlag(kCpuHasLASX)) {
    if (!filtering) {
      ScaleRowDown34_0 = ScaleRowDown34_16_Any_LASX;
      ScaleRowDown34_1 = ScaleRowDown34_16_Any_LASX;
    } else {
      ScaleRowDown34_0 = ScaleRowDown34_0_Box_16_Any_LASX;
      ScaleRowDown34_1 = ScaleRowDown34_1_Box_16_Any_LASX;
    }
    if (dst_width % 12 == 0) {
      if (!filtering) {
        ScaleRowDown34_0 = ScaleRowDown34_16_LASX;
        ScaleRowDown34_1 = ScaleRowDown34_16_LASX;
      } else {
        ScaleRowDown34_0 = ScaleRowDown34_0_Box_16_LASX;
        ScaleRowDown34_1 = ScaleRowDown34_1_Box_16_LASX;
      }
    }
  }
#endif

  for (y = 0; y < dst_height - 2; y += 3) {
    ScaleRowDown34_0(src_ptr, filter_stride, dst_ptr, dst_width);
    src_ptr += src_stride;
    dst_ptr += dst_stride;
    ScaleRowDown34_1(src_ptr, filter_stride, dst_ptr, dst_width);
    src_ptr += src_stride;
    dst_ptr += dst_stride;
    ScaleRowDown34_0(src_ptr + src_stride, -filter_stride, dst_ptr, dst_width);
    src_ptr += src_stride * 2;
    dst_ptr += dst_stride;
  }

  // Remainder 1 or 2 rows with last row vertically unfiltered
  if ((dst_height % 3) == 2) {
    ScaleRowDown34_0(src_ptr, filter_stride, dst_ptr, dst_width);
    src_ptr += src_stride;
    dst_ptr += dst_stride;
    ScaleRowDown34_1(src_ptr, 0, dst_ptr, dst_width);
  } else if ((dst_height % 3) == 1) {
    ScaleRowDown34_0(src_ptr, 0, dst_ptr, dst_width);
  }
}

// Scale plane, 3/8
// This is an optimized version for scaling down a plane to 3/8
// of its original size.
//
// Uses box filter arranges like this
// aaabbbcc -> abc
// aaabbbcc    def
// aaabbbcc    ghi
// dddeeeff
// dddeeeff
// dddeeeff
// ggghhhii
// ggghhhii
// Boxes are 3x3, 2x3, 3x2 and 2x2

static void ScalePlaneDown38(int src_width,
                             int src_height,
                             int dst_width,
                             int dst_height,
                             ptrdiff_t src_stride,
                             ptrdiff_t dst_stride,
                             const uint8_t* src_ptr,
                             uint8_t* dst_ptr,
                             enum FilterMode filtering) {
  int y;
  void (*ScaleRowDown38_3)(const uint8_t* src_ptr, ptrdiff_t src_stride,
                           uint8_t* dst_ptr, int dst_width);
  void (*ScaleRowDown38_2)(const uint8_t* src_ptr, ptrdiff_t src_stride,
                           uint8_t* dst_ptr, int dst_width);
  const ptrdiff_t filter_stride = (filtering == kFilterLinear) ? 0 : src_stride;
  assert(dst_width % 3 == 0);
  (void)src_width;
  (void)src_height;
  if (!filtering) {
    ScaleRowDown38_3 = ScaleRowDown38_C;
    ScaleRowDown38_2 = ScaleRowDown38_C;
  } else {
    ScaleRowDown38_3 = ScaleRowDown38_3_Box_C;
    ScaleRowDown38_2 = ScaleRowDown38_2_Box_C;
  }

#if defined(HAS_SCALEROWDOWN38_NEON)
  if (TestCpuFlag(kCpuHasNEON)) {
    if (!filtering) {
      ScaleRowDown38_3 = ScaleRowDown38_Any_NEON;
      ScaleRowDown38_2 = ScaleRowDown38_Any_NEON;
    } else {
      ScaleRowDown38_3 = ScaleRowDown38_3_Box_Any_NEON;
      ScaleRowDown38_2 = ScaleRowDown38_2_Box_Any_NEON;
    }
    if (dst_width % 12 == 0) {
      if (!filtering) {
        ScaleRowDown38_3 = ScaleRowDown38_NEON;
        ScaleRowDown38_2 = ScaleRowDown38_NEON;
      } else {
        ScaleRowDown38_3 = ScaleRowDown38_3_Box_NEON;
        ScaleRowDown38_2 = ScaleRowDown38_2_Box_NEON;
      }
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN38_AVX2)
  if (TestCpuFlag(kCpuHasAVX2)) {
    if (!filtering) {
      ScaleRowDown38_3 = ScaleRowDown38_Any_AVX2;
      ScaleRowDown38_2 = ScaleRowDown38_Any_AVX2;
    } else {
      ScaleRowDown38_3 = ScaleRowDown38_3_Box_Any_AVX2;
      ScaleRowDown38_2 = ScaleRowDown38_2_Box_Any_AVX2;
    }
    if (dst_width % 12 == 0) {
      if (!filtering) {
        ScaleRowDown38_3 = ScaleRowDown38_AVX2;
        ScaleRowDown38_2 = ScaleRowDown38_AVX2;
      } else {
        ScaleRowDown38_3 = ScaleRowDown38_3_Box_AVX2;
        ScaleRowDown38_2 = ScaleRowDown38_2_Box_AVX2;
      }
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN38_LSX)
  if (TestCpuFlag(kCpuHasLSX)) {
    if (!filtering) {
      ScaleRowDown38_3 = ScaleRowDown38_Any_LSX;
      ScaleRowDown38_2 = ScaleRowDown38_Any_LSX;
    } else {
      ScaleRowDown38_3 = ScaleRowDown38_3_Box_Any_LSX;
      ScaleRowDown38_2 = ScaleRowDown38_2_Box_Any_LSX;
    }
    if (dst_width % 12 == 0) {
      if (!filtering) {
        ScaleRowDown38_3 = ScaleRowDown38_LSX;
        ScaleRowDown38_2 = ScaleRowDown38_LSX;
      } else {
        ScaleRowDown38_3 = ScaleRowDown38_3_Box_LSX;
        ScaleRowDown38_2 = ScaleRowDown38_2_Box_LSX;
      }
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN38_LASX)
  if (TestCpuFlag(kCpuHasLASX)) {
    if (!filtering) {
      ScaleRowDown38_3 = ScaleRowDown38_Any_LASX;
      ScaleRowDown38_2 = ScaleRowDown38_Any_LASX;
    } else {
      ScaleRowDown38_3 = ScaleRowDown38_3_Box_Any_LASX;
      ScaleRowDown38_2 = ScaleRowDown38_2_Box_Any_LASX;
    }
    if (dst_width % 12 == 0) {
      if (!filtering) {
        ScaleRowDown38_3 = ScaleRowDown38_LASX;
        ScaleRowDown38_2 = ScaleRowDown38_LASX;
      } else {
        ScaleRowDown38_3 = ScaleRowDown38_3_Box_LASX;
        ScaleRowDown38_2 = ScaleRowDown38_2_Box_LASX;
      }
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN38_RVV)
  if (TestCpuFlag(kCpuHasRVV)) {
    if (!filtering) {
      ScaleRowDown38_3 = ScaleRowDown38_RVV;
      ScaleRowDown38_2 = ScaleRowDown38_RVV;
    } else {
      ScaleRowDown38_3 = ScaleRowDown38_3_Box_RVV;
      ScaleRowDown38_2 = ScaleRowDown38_2_Box_RVV;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN38_HVX)
  if (TestCpuFlag(kCpuHasHVX)) {
    if (!filtering) {
      ScaleRowDown38_3 = ScaleRowDown38_Any_HVX;
      ScaleRowDown38_2 = ScaleRowDown38_Any_HVX;
    } else {
      ScaleRowDown38_3 = ScaleRowDown38_3_Box_Any_HVX;
      ScaleRowDown38_2 = ScaleRowDown38_2_Box_Any_HVX;
    }
    if (dst_width % 384 == 0) {
      if (!filtering) {
        ScaleRowDown38_3 = ScaleRowDown38_HVX;
        ScaleRowDown38_2 = ScaleRowDown38_HVX;
      } else {
        ScaleRowDown38_3 = ScaleRowDown38_3_Box_HVX;
        ScaleRowDown38_2 = ScaleRowDown38_2_Box_HVX;
      }
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN38_WASMSIMD)
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    if (!filtering) {
      ScaleRowDown38_3 = ScaleRowDown38_Any_WASMSIMD;
      ScaleRowDown38_2 = ScaleRowDown38_Any_WASMSIMD;
    } else {
      ScaleRowDown38_3 = ScaleRowDown38_3_Box_Any_WASMSIMD;
      ScaleRowDown38_2 = ScaleRowDown38_2_Box_Any_WASMSIMD;
    }
    if (dst_width % 12 == 0) {
      if (!filtering) {
        ScaleRowDown38_3 = ScaleRowDown38_WASMSIMD;
        ScaleRowDown38_2 = ScaleRowDown38_WASMSIMD;
      } else {
        ScaleRowDown38_3 = ScaleRowDown38_3_Box_WASMSIMD;
        ScaleRowDown38_2 = ScaleRowDown38_2_Box_WASMSIMD;
      }
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN38_RELAXEDSIMD)
  if (TestCpuFlag(kCpuHasRELAXEDSIMD)) {
    if (!filtering) {
      ScaleRowDown38_3 = ScaleRowDown38_Any_RELAXEDSIMD;
      ScaleRowDown38_2 = ScaleRowDown38_Any_RELAXEDSIMD;
    } else {
      ScaleRowDown38_3 = ScaleRowDown38_3_Box_Any_RELAXEDSIMD;
      ScaleRowDown38_2 = ScaleRowDown38_2_Box_Any_RELAXEDSIMD;
    }
    if (dst_width % 12 == 0) {
      if (!filtering) {
        ScaleRowDown38_3 = ScaleRowDown38_RELAXEDSIMD;
        ScaleRowDown38_2 = ScaleRowDown38_RELAXEDSIMD;
      } else {
        ScaleRowDown38_3 = ScaleRowDown38_3_Box_RELAXEDSIMD;
        ScaleRowDown38_2 = ScaleRowDown38_2_Box_RELAXEDSIMD;
      }
    }
  }
#endif

  for (y = 0; y < dst_height - 2; y += 3) {
    ScaleRowDown38_3(src_ptr, filter_stride, dst_ptr, dst_width);
    src_ptr += src_stride * 3;
    dst_ptr += dst_stride;
    ScaleRowDown38_3(src_ptr, filter_stride, dst_ptr, dst_width);
    src_ptr += src_stride * 3;
    dst_ptr += dst_stride;
    ScaleRowDown38_2(src_ptr, filter_stride, dst_ptr, dst_width);
    src_ptr += src_stride * 2;
    dst_ptr += dst_stride;
  }

  // Remainder 1 or 2 rows with last row vertically unfiltered
  if ((dst_height % 3) == 2) {
    ScaleRowDown38_3(src_ptr, filter_stride, dst_ptr, dst_width);
    src_ptr += src_stride * 3;
    dst_ptr += dst_stride;
    ScaleRowDown38_3(src_ptr, 0, dst_ptr, dst_width);
  } else if ((dst_height % 3) == 1) {
    ScaleRowDown38_3(src_ptr, 0, dst_ptr, dst_width);
  }
}

static void ScalePlaneDown38_16(int src_width,
                                int src_height,
                                int dst_width,
                                int dst_height,
                                ptrdiff_t src_stride,
                                ptrdiff_t dst_stride,
                                const uint16_t* src_ptr,
                                uint16_t* dst_ptr,
                                enum FilterMode filtering) {
  int y;
  void (*ScaleRowDown38_3)(const uint16_t* src_ptr, ptrdiff_t src_stride,
                           uint16_t* dst_ptr, int dst_width);
  void (*ScaleRowDown38_2)(const uint16_t* src_ptr, ptrdiff_t src_stride,
                           uint16_t* dst_ptr, int dst_width);
  const ptrdiff_t filter_stride = (filtering == kFilterLinear) ? 0 : src_stride;
  (void)src_width;
  (void)src_height;
  assert(dst_width % 3 == 0);
  if (!filtering) {
    ScaleRowDown38_3 = ScaleRowDown38_16_C;
    ScaleRowDown38_2 = ScaleRowDown38_16_C;
  } else {
    ScaleRowDown38_3 = ScaleRowDown38_3_Box_16_C;
    ScaleRowDown38_2 = ScaleRowDown38_2_Box_16_C;
  }
#if defined(HAS_SCALEROWDOWN38_16_AVX2)
  if (TestCpuFlag(kCpuHasAVX2)) {
    if (!filtering) {
      ScaleRowDown38_3 = ScaleRowDown38_16_Any_AVX2;
      ScaleRowDown38_2 = ScaleRowDown38_16_Any_AVX2;
    } else {
      ScaleRowDown38_3 = ScaleRowDown38_3_Box_16_Any_AVX2;
      ScaleRowDown38_2 = ScaleRowDown38_2_Box_16_Any_AVX2;
    }
    if (dst_width % 6 == 0) {
      if (!filtering) {
        ScaleRowDown38_3 = ScaleRowDown38_16_AVX2;
        ScaleRowDown38_2 = ScaleRowDown38_16_AVX2;
      } else {
        ScaleRowDown38_3 = ScaleRowDown38_3_Box_16_AVX2;
        ScaleRowDown38_2 = ScaleRowDown38_2_Box_16_AVX2;
      }
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN38_16_NEON)
  if (TestCpuFlag(kCpuHasNEON)) {
    if (!filtering) {
      ScaleRowDown38_3 = ScaleRowDown38_16_NEON;
      ScaleRowDown38_2 = ScaleRowDown38_16_NEON;
    } else {
      ScaleRowDown38_3 = ScaleRowDown38_3_Box_16_NEON;
      ScaleRowDown38_2 = ScaleRowDown38_2_Box_16_NEON;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN38_16_RVV) &&       \
    defined(HAS_SCALEROWDOWN38_2_BOX_16_RVV) && \
    defined(HAS_SCALEROWDOWN38_3_BOX_16_RVV)
  if (TestCpuFlag(kCpuHasRVV)) {
    if (!filtering) {
      ScaleRowDown38_3 = ScaleRowDown38_16_RVV;
      ScaleRowDown38_2 = ScaleRowDown38_16_RVV;
    } else {
      ScaleRowDown38_3 = ScaleRowDown38_3_Box_16_RVV;
      ScaleRowDown38_2 = ScaleRowDown38_2_Box_16_RVV;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN38_16_HVX)
  if (TestCpuFlag(kCpuHasHVX)) {
    if (!filtering) {
      ScaleRowDown38_3 = ScaleRowDown38_16_Any_HVX;
      ScaleRowDown38_2 = ScaleRowDown38_16_Any_HVX;
    } else {
      ScaleRowDown38_3 = ScaleRowDown38_3_Box_16_Any_HVX;
      ScaleRowDown38_2 = ScaleRowDown38_2_Box_16_Any_HVX;
    }
    if (dst_width % 192 == 0) {
      if (!filtering) {
        ScaleRowDown38_3 = ScaleRowDown38_16_HVX;
        ScaleRowDown38_2 = ScaleRowDown38_16_HVX;
      } else {
        ScaleRowDown38_3 = ScaleRowDown38_3_Box_16_HVX;
        ScaleRowDown38_2 = ScaleRowDown38_2_Box_16_HVX;
      }
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN38_16_WASMSIMD)
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    if (!filtering) {
      ScaleRowDown38_3 = ScaleRowDown38_16_Any_WASMSIMD;
      ScaleRowDown38_2 = ScaleRowDown38_16_Any_WASMSIMD;
    } else {
      ScaleRowDown38_3 = ScaleRowDown38_3_Box_16_Any_WASMSIMD;
      ScaleRowDown38_2 = ScaleRowDown38_2_Box_16_Any_WASMSIMD;
    }
    if (dst_width % 6 == 0) {
      if (!filtering) {
        ScaleRowDown38_3 = ScaleRowDown38_16_WASMSIMD;
        ScaleRowDown38_2 = ScaleRowDown38_16_WASMSIMD;
      } else {
        ScaleRowDown38_3 = ScaleRowDown38_3_Box_16_WASMSIMD;
        ScaleRowDown38_2 = ScaleRowDown38_2_Box_16_WASMSIMD;
      }
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN38_16_LSX)
  if (TestCpuFlag(kCpuHasLSX)) {
    if (!filtering) {
      ScaleRowDown38_3 = ScaleRowDown38_16_Any_LSX;
      ScaleRowDown38_2 = ScaleRowDown38_16_Any_LSX;
      if (dst_width % 6 == 0) {
        ScaleRowDown38_3 = ScaleRowDown38_16_LSX;
        ScaleRowDown38_2 = ScaleRowDown38_16_LSX;
      }
    } else {
      ScaleRowDown38_3 = ScaleRowDown38_3_Box_16_LSX;
      ScaleRowDown38_2 = ScaleRowDown38_2_Box_16_LSX;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN38_16_LASX)
  if (TestCpuFlag(kCpuHasLASX)) {
    if (!filtering) {
      ScaleRowDown38_3 = ScaleRowDown38_16_Any_LASX;
      ScaleRowDown38_2 = ScaleRowDown38_16_Any_LASX;
      if (dst_width % 12 == 0) {
        ScaleRowDown38_3 = ScaleRowDown38_16_LASX;
        ScaleRowDown38_2 = ScaleRowDown38_16_LASX;
      }
    } else {
      ScaleRowDown38_3 = ScaleRowDown38_3_Box_16_Any_LASX;
      ScaleRowDown38_2 = ScaleRowDown38_2_Box_16_Any_LASX;
      if (dst_width % 6 == 0) {
        ScaleRowDown38_3 = ScaleRowDown38_3_Box_16_LASX;
        ScaleRowDown38_2 = ScaleRowDown38_2_Box_16_LASX;
      }
    }
  }
#endif

  for (y = 0; y < dst_height - 2; y += 3) {
    ScaleRowDown38_3(src_ptr, filter_stride, dst_ptr, dst_width);
    src_ptr += src_stride * 3;
    dst_ptr += dst_stride;
    ScaleRowDown38_3(src_ptr, filter_stride, dst_ptr, dst_width);
    src_ptr += src_stride * 3;
    dst_ptr += dst_stride;
    ScaleRowDown38_2(src_ptr, filter_stride, dst_ptr, dst_width);
    src_ptr += src_stride * 2;
    dst_ptr += dst_stride;
  }

  // Remainder 1 or 2 rows with last row vertically unfiltered
  if ((dst_height % 3) == 2) {
    ScaleRowDown38_3(src_ptr, filter_stride, dst_ptr, dst_width);
    src_ptr += src_stride * 3;
    dst_ptr += dst_stride;
    ScaleRowDown38_3(src_ptr, 0, dst_ptr, dst_width);
  } else if ((dst_height % 3) == 1) {
    ScaleRowDown38_3(src_ptr, 0, dst_ptr, dst_width);
  }
}

#define MIN1(x) ((x) < 1 ? 1 : (x))

static __inline uint32_t SumPixels(int iboxwidth, const uint16_t* src_ptr) {
  uint32_t sum = 0u;
  int x;
  assert(iboxwidth > 0);
  for (x = 0; x < iboxwidth; ++x) {
    sum += src_ptr[x];
  }
  return sum;
}

static void ScaleAddCols2_C(int dst_width,
                            int boxheight,
                            int x,
                            int dx,
                            const uint16_t* src_ptr,
                            uint8_t* dst_ptr) {
  int i;
  int scaletbl[2];
  int minboxwidth = dx >> 16;
  int boxwidth;
  scaletbl[0] = 65536 / (MIN1(minboxwidth) * boxheight);
  scaletbl[1] = 65536 / (MIN1(minboxwidth + 1) * boxheight);
  for (i = 0; i < dst_width; ++i) {
    int ix = x >> 16;
    x += dx;
    boxwidth = MIN1((x >> 16) - ix);
    int scaletbl_index = boxwidth - minboxwidth;
    assert((scaletbl_index == 0) || (scaletbl_index == 1));
    *dst_ptr++ = (uint8_t)(SumPixels(boxwidth, src_ptr + ix) *
                               scaletbl[scaletbl_index] >>
                           16);
  }
}

static void ScaleAddCols1_C(int dst_width,
                            int boxheight,
                            int x,
                            int dx,
                            const uint16_t* src_ptr,
                            uint8_t* dst_ptr) {
  int boxwidth = MIN1(dx >> 16);
  int scaleval = 65536 / (boxwidth * boxheight);
  int i;
  x >>= 16;
  for (i = 0; i < dst_width; ++i) {
    *dst_ptr++ = (uint8_t)(SumPixels(boxwidth, src_ptr + x) * scaleval >> 16);
    x += boxwidth;
  }
}

// Scale plane down to any dimensions, with interpolation.
// (boxfilter).
//
// Same method as SimpleScale, which is fixed point, outputting
// one pixel of destination using fixed point (16.16) to step
// through source, sampling a box of pixel with simple
// averaging.
static int ScalePlaneBox(int src_width,
                         int src_height,
                         int dst_width,
                         int dst_height,
                         ptrdiff_t src_stride,
                         ptrdiff_t dst_stride,
                         const uint8_t* src_ptr,
                         uint8_t* dst_ptr) {
  int j, k;
  // Initial source x/y coordinate and step values as 16.16 fixed point.
  int x = 0;
  int y = 0;
  int dx = 0;
  int dy = 0;
  const uint32_t max_y = (uint32_t)src_height << 16;
  ScaleSlope(src_width, src_height, dst_width, dst_height, kFilterBox, &x, &y,
             &dx, &dy);
  src_width = Abs(src_width);
  {
    // Allocate a row buffer of uint16_t, plus a row of uint32_t for large
    // boxes.
    const int large_box = ScaleBoxIsLarge(dx, dy);
    const int row16_size = (src_width * 2 + 63) & ~63;
    align_buffer_64(row16, row16_size + (large_box ? src_width * 4 : 0));
    if (!row16)
      return 1;
    uint32_t* row32 = (uint32_t*)(row16 + row16_size);
    void (*ScaleAddCols)(int dst_width, int boxheight, int x, int dx,
                         const uint16_t* src_ptr, uint8_t* dst_ptr) =
        (dx & 0xffff) ? ScaleAddCols2_C : ScaleAddCols1_C;
    void (*ScaleAddRow)(const uint8_t* src_ptr, uint16_t* dst_ptr,
                        int src_width) = ScaleAddRow_C;
#if defined(HAS_SCALEADDROW_SSE2)
    if (TestCpuFlag(kCpuHasSSE2)) {
      ScaleAddRow = ScaleAddRow_Any_SSE2;
      if (IS_ALIGNED(src_width, 16)) {
        ScaleAddRow = ScaleAddRow_SSE2;
      }
    }
#endif
#if defined(HAS_SCALEADDROW_AVX2)
    if (TestCpuFlag(kCpuHasAVX2)) {
      ScaleAddRow = ScaleAddRow_Any_AVX2;
      if (IS_ALIGNED(src_width, 32)) {
        ScaleAddRow = ScaleAddRow_AVX2;
      }
    }
#endif
#if defined(HAS_SCALEADDROW_AVX512BW)
    if (TestCpuFlag(kCpuHasAVX512BW)) {
      ScaleAddRow = ScaleAddRow_AVX512BW;
    }
#endif
#if defined(HAS_SCALEADDCOLS1_AVX2)
    if (TestCpuFlag(kCpuHasAVX2) && dx > 0 && !(dx & 0xffff)) {
      ScaleAddCols = ScaleAddCols1_AVX2;
    }
#endif
#if defined(HAS_SCALEADDCOLS2_AVX2)
    if (TestCpuFlag(kCpuHasAVX2) && dx > 0 && (dx & 0xffff)) {
      ScaleAddCols = ScaleAddCols2_AVX2;
    }
#endif
#if defined(HAS_SCALEADDCOLS1_AVX512BW)
    if (TestCpuFlag(kCpuHasAVX512BW) && dx > 0 && !(dx & 0xffff)) {
      ScaleAddCols = ScaleAddCols1_AVX512BW;
    }
#endif
#if defined(HAS_SCALEADDCOLS2_AVX512BW)
    if (TestCpuFlag(kCpuHasAVX512BW) && dx > 0 && (dx & 0xffff)) {
      ScaleAddCols = ScaleAddCols2_AVX512BW;
    }
#endif
#if defined(HAS_SCALEADDROW_NEON)
    if (TestCpuFlag(kCpuHasNEON)) {
      ScaleAddRow = ScaleAddRow_Any_NEON;
      if (IS_ALIGNED(src_width, 16)) {
        ScaleAddRow = ScaleAddRow_NEON;
      }
    }
#endif
#if defined(HAS_SCALEADDROW_LSX)
    if (TestCpuFlag(kCpuHasLSX)) {
      ScaleAddRow = ScaleAddRow_Any_LSX;
      if (IS_ALIGNED(src_width, 16)) {
        ScaleAddRow = ScaleAddRow_LSX;
      }
    }
#endif
#if defined(HAS_SCALEADDROW_LASX)
    if (TestCpuFlag(kCpuHasLASX)) {
      ScaleAddRow = ScaleAddRow_Any_LASX;
      if (IS_ALIGNED(src_width, 32)) {
        ScaleAddRow = ScaleAddRow_LASX;
      }
    }
#endif
#if defined(HAS_SCALEADDROW_RVV)
    if (TestCpuFlag(kCpuHasRVV)) {
      ScaleAddRow = ScaleAddRow_RVV;
    }
#endif
#if defined(HAS_SCALEADDROW_HVX)
    if (TestCpuFlag(kCpuHasHVX)) {
      ScaleAddRow = ScaleAddRow_HVX;
    }
#endif
#if defined(HAS_SCALEADDROW_WASMSIMD)
    if (TestCpuFlag(kCpuHasWASMSIMD)) {
      ScaleAddRow = ScaleAddRow_Any_WASMSIMD;
      if (IS_ALIGNED(src_width, 16)) {
        ScaleAddRow = ScaleAddRow_WASMSIMD;
      }
    }
#endif

    void (*ScaleAddCols_Large)(int dst_width, int boxheight, int x, int dx,
                               int channels, const uint32_t* src_ptr,
                               uint8_t* dst_ptr) = ScaleAddCols_Large_C;
#if defined(HAS_SCALEADDCOLS_LARGE_AVX2)
    if (TestCpuFlag(kCpuHasAVX2)) {
      ScaleAddCols_Large = ScaleAddCols_Large_AVX2;
    }
#endif
#if defined(HAS_SCALEADDCOLS_LARGE_NEON)
    if (TestCpuFlag(kCpuHasNEON)) {
      ScaleAddCols_Large = ScaleAddCols_Large_NEON;
    }
#endif
#if defined(HAS_SCALEADDCOLS_LARGE_RVV)
    if (TestCpuFlag(kCpuHasRVV)) {
      ScaleAddCols_Large = ScaleAddCols_Large_RVV;
    }
#endif
#if defined(HAS_SCALEADDCOLS_LARGE_HVX)
    if (TestCpuFlag(kCpuHasHVX)) {
      ScaleAddCols_Large = ScaleAddCols_Large_HVX;
    }
#endif
#if defined(HAS_SCALEADDCOLS_LARGE_WASMSIMD)
    if (TestCpuFlag(kCpuHasWASMSIMD)) {
      ScaleAddCols_Large = ScaleAddCols_Large_WASMSIMD;
    }
#endif
#if defined(HAS_SCALEADDCOLS_LARGE_LSX)
    if (TestCpuFlag(kCpuHasLSX)) {
      ScaleAddCols_Large = ScaleAddCols_Large_LSX;
    }
#endif
#if defined(HAS_SCALEADDCOLS_LARGE_LASX)
    if (TestCpuFlag(kCpuHasLASX)) {
      ScaleAddCols_Large = ScaleAddCols_Large_LASX;
    }
#endif

    uint32_t uy = y;
    for (j = 0; j < dst_height; ++j) {
      int boxheight;
      int iy = uy >> 16;
      const uint8_t* src = src_ptr + iy * src_stride;
      uy += dy;
      if (uy > max_y) {
        uy = max_y;
      }
      boxheight = MIN1((int)(uy >> 16) - iy);
      if (large_box) {
        ScaleAddRows_Large_C(src, src_stride, boxheight, src_width,
                             (uint16_t*)(row16), row32, ScaleAddRow);
        ScaleAddCols_Large(dst_width, boxheight, x, dx, 1, row32, dst_ptr);
        dst_ptr += dst_stride;
        continue;
      }
      memset(row16, 0, src_width * 2);
      for (k = 0; k < boxheight; ++k) {
        ScaleAddRow(src, (uint16_t*)(row16), src_width);
        src += src_stride;
      }
      ScaleAddCols(dst_width, boxheight, x, dx, (uint16_t*)(row16), dst_ptr);
      dst_ptr += dst_stride;
    }
    free_aligned_buffer_64(row16);
  }
  return 0;
}

static int ScalePlaneBox_16_Depth(int src_width,
                                  int src_height,
                                  int dst_width,
                                  int dst_height,
                                  ptrdiff_t src_stride,
                                  ptrdiff_t dst_stride,
                                  const uint16_t* src_ptr,
                                  uint16_t* dst_ptr,
                                  int depth) {
  int j, k;
  // Initial source x/y coordinate and step values as 16.16 fixed point.
  int x = 0;
  int y = 0;
  int dx = 0;
  int dy = 0;
  const uint32_t max_y = (uint32_t)src_height << 16;
  ScaleSlope(src_width, src_height, dst_width, dst_height, kFilterBox, &x, &y,
             &dx, &dy);
  src_width = Abs(src_width);
  {
    const int src_tmp_stride = (src_width + 31) & ~31;
    const int dst_tmp_stride = (dst_width + 31) & ~31;
    const size_t row32_bytes = (size_t)src_tmp_stride * sizeof(uint32_t);
    const size_t lsb_bytes =
        (depth < 16) ? ((size_t)src_tmp_stride + (size_t)dst_tmp_stride) *
                           sizeof(uint16_t)
                     : 0;
    align_buffer_64(row32, row32_bytes + lsb_bytes);
    if (!row32)
      return 1;
    void (*ScaleAddCols)(int dst_width, int boxheight, int x, int dx,
                         const uint32_t* src_ptr, uint16_t* dst_ptr) =
        (dx & 0xffff) ? ScaleAddCols2_16_C : ScaleAddCols1_16_C;
    void (*ScaleAddCols_Large)(int dst_width, int boxheight, int x, int dx,
                               int channels, const uint32_t* src_ptr,
                               uint16_t* dst_ptr) = ScaleAddCols_Large_16_C;
    void (*ScaleAddRow)(const uint16_t* src_ptr, uint32_t* dst_ptr,
                        int src_width) = ScaleAddRow_16_C;
#if defined(HAS_SCALEADDCOLS1_16_AVX2)
    if (TestCpuFlag(kCpuHasAVX2) && dx > 0 && !(dx & 0xffff)) {
      ScaleAddCols = ScaleAddCols1_16_AVX2;
    }
#endif
#if defined(HAS_SCALEADDCOLS2_16_AVX2)
    if (TestCpuFlag(kCpuHasAVX2) && dx > 0 && (dx & 0xffff)) {
      ScaleAddCols = ScaleAddCols2_16_AVX2;
    }
#endif
#if defined(HAS_SCALEADDCOLS_LARGE_16_AVX2)
    if (TestCpuFlag(kCpuHasAVX2)) {
      ScaleAddCols_Large = ScaleAddCols_Large_16_AVX2;
    }
#endif
#if defined(HAS_SCALEADDCOLS1_16_NEON)
    if (TestCpuFlag(kCpuHasNEON) && dx > 0 && !(dx & 0xffff)) {
      ScaleAddCols = ScaleAddCols1_16_NEON;
    }
#endif
#if defined(HAS_SCALEADDCOLS2_16_NEON)
    if (TestCpuFlag(kCpuHasNEON) && dx > 0 && (dx & 0xffff)) {
      ScaleAddCols = ScaleAddCols2_16_NEON;
    }
#endif
#if defined(HAS_SCALEADDCOLS_LARGE_16_NEON)
    if (TestCpuFlag(kCpuHasNEON)) {
      ScaleAddCols_Large = ScaleAddCols_Large_16_NEON;
    }
#endif
#if defined(HAS_SCALEADDCOLS1_16_RVV)
    if (TestCpuFlag(kCpuHasRVV) && dx > 0 && !(dx & 0xffff)) {
      ScaleAddCols = ScaleAddCols1_16_RVV;
    }
#endif
#if defined(HAS_SCALEADDCOLS2_16_RVV)
    if (TestCpuFlag(kCpuHasRVV) && dx > 0 && (dx & 0xffff)) {
      ScaleAddCols = ScaleAddCols2_16_RVV;
    }
#endif
#if defined(HAS_SCALEADDCOLS_LARGE_16_RVV)
    if (TestCpuFlag(kCpuHasRVV)) {
      ScaleAddCols_Large = ScaleAddCols_Large_16_RVV;
    }
#endif
#if defined(HAS_SCALEADDCOLS1_16_HVX)
    if (TestCpuFlag(kCpuHasHVX) && dx > 0 && !(dx & 0xffff)) {
      ScaleAddCols = ScaleAddCols1_16_HVX;
    }
#endif
#if defined(HAS_SCALEADDCOLS2_16_HVX)
    if (TestCpuFlag(kCpuHasHVX) && dx > 0 && (dx & 0xffff)) {
      ScaleAddCols = ScaleAddCols2_16_HVX;
    }
#endif
#if defined(HAS_SCALEADDCOLS_LARGE_16_HVX)
    if (TestCpuFlag(kCpuHasHVX)) {
      ScaleAddCols_Large = ScaleAddCols_Large_16_HVX;
    }
#endif
#if defined(HAS_SCALEADDCOLS1_16_WASMSIMD)
    if (TestCpuFlag(kCpuHasWASMSIMD) && dx > 0 && !(dx & 0xffff)) {
      ScaleAddCols = ScaleAddCols1_16_WASMSIMD;
    }
#endif
#if defined(HAS_SCALEADDCOLS2_16_WASMSIMD)
    if (TestCpuFlag(kCpuHasWASMSIMD) && dx > 0 && (dx & 0xffff)) {
      ScaleAddCols = ScaleAddCols2_16_WASMSIMD;
    }
#endif
#if defined(HAS_SCALEADDCOLS_LARGE_16_WASMSIMD)
    if (TestCpuFlag(kCpuHasWASMSIMD)) {
      ScaleAddCols_Large = ScaleAddCols_Large_16_WASMSIMD;
    }
#endif
#if defined(HAS_SCALEADDCOLS1_16_LSX)
    if (TestCpuFlag(kCpuHasLSX) && dx > 0 && !(dx & 0xffff)) {
      ScaleAddCols = ScaleAddCols1_16_LSX;
    }
#endif
#if defined(HAS_SCALEADDCOLS2_16_LSX)
    if (TestCpuFlag(kCpuHasLSX) && dx > 0 && (dx & 0xffff)) {
      ScaleAddCols = ScaleAddCols2_16_LSX;
    }
#endif
#if defined(HAS_SCALEADDCOLS_LARGE_16_LSX)
    if (TestCpuFlag(kCpuHasLSX)) {
      ScaleAddCols_Large = ScaleAddCols_Large_16_LSX;
    }
#endif
#if defined(HAS_SCALEADDCOLS1_16_LASX)
    if (TestCpuFlag(kCpuHasLASX) && dx > 0 && !(dx & 0xffff)) {
      ScaleAddCols = ScaleAddCols1_16_LASX;
    }
#endif
#if defined(HAS_SCALEADDCOLS2_16_LASX)
    if (TestCpuFlag(kCpuHasLASX) && dx > 0 && (dx & 0xffff)) {
      ScaleAddCols = ScaleAddCols2_16_LASX;
    }
#endif
#if defined(HAS_SCALEADDCOLS_LARGE_16_LASX)
    if (TestCpuFlag(kCpuHasLASX)) {
      ScaleAddCols_Large = ScaleAddCols_Large_16_LASX;
    }
#endif
    DivideRow_16Func DivideRow =
        (depth < 16) ? GetDivideRow_16(src_width) : NULL;
    MultiplyRow_16Func MultiplyRow =
        (depth < 16) ? GetMultiplyRow_16(dst_width) : NULL;
    uint16_t* src_lsb = (depth < 16) ? (uint16_t*)(row32 + row32_bytes) : NULL;
    uint16_t* dst_lsb = (depth < 16) ? (src_lsb + src_tmp_stride) : NULL;
    const int div_scale = 1 << depth;
    const int mul_scale = 1 << (16 - depth);
#if defined(HAS_SCALEADDROW_16_SSE2)
    if (TestCpuFlag(kCpuHasSSE2)) {
      ScaleAddRow = ScaleAddRow_16_Any_SSE2;
      if (IS_ALIGNED(src_width, 8)) {
        ScaleAddRow = ScaleAddRow_16_SSE2;
      }
    }
#endif
#if defined(HAS_SCALEADDROW_16_AVX2)
    if (TestCpuFlag(kCpuHasAVX2)) {
      ScaleAddRow = ScaleAddRow_16_Any_AVX2;
      if (IS_ALIGNED(src_width, 16)) {
        ScaleAddRow = ScaleAddRow_16_AVX2;
      }
    }
#endif
#if defined(HAS_SCALEADDROW_16_AVX512BW)
    if (TestCpuFlag(kCpuHasAVX512BW)) {
      ScaleAddRow = ScaleAddRow_16_AVX512BW;
    }
#endif
#if defined(HAS_SCALEADDROW_16_NEON)
    if (TestCpuFlag(kCpuHasNEON)) {
      ScaleAddRow = ScaleAddRow_16_Any_NEON;
      if (IS_ALIGNED(src_width, 8)) {
        ScaleAddRow = ScaleAddRow_16_NEON;
      }
    }
#endif
#if defined(HAS_SCALEADDROW_16_LSX)
    if (TestCpuFlag(kCpuHasLSX)) {
      ScaleAddRow = ScaleAddRow_16_Any_LSX;
      if (IS_ALIGNED(src_width, 8)) {
        ScaleAddRow = ScaleAddRow_16_LSX;
      }
    }
#endif
#if defined(HAS_SCALEADDROW_16_LASX)
    if (TestCpuFlag(kCpuHasLASX)) {
      ScaleAddRow = ScaleAddRow_16_Any_LASX;
      if (IS_ALIGNED(src_width, 16)) {
        ScaleAddRow = ScaleAddRow_16_LASX;
      }
    }
#endif
#if defined(HAS_SCALEADDROW_16_RVV)
    if (TestCpuFlag(kCpuHasRVV)) {
      ScaleAddRow = ScaleAddRow_16_RVV;
    }
#endif
#if defined(HAS_SCALEADDROW_16_HVX)
    if (TestCpuFlag(kCpuHasHVX)) {
      ScaleAddRow = ScaleAddRow_16_HVX;
    }
#endif
#if defined(HAS_SCALEADDROW_16_WASMSIMD)
    if (TestCpuFlag(kCpuHasWASMSIMD)) {
      ScaleAddRow = ScaleAddRow_16_Any_WASMSIMD;
      if (IS_ALIGNED(src_width, 8)) {
        ScaleAddRow = ScaleAddRow_16_WASMSIMD;
      }
    }
#endif

    uint32_t uy = y;
    const int large_box = ScaleBoxIsLarge(dx, dy);
    for (j = 0; j < dst_height; ++j) {
      int boxheight;
      int iy = uy >> 16;
      const uint16_t* src = src_ptr + iy * src_stride;
      uint16_t* out_row = (depth < 16) ? dst_lsb : dst_ptr;
      uy += dy;
      if (uy > max_y) {
        uy = max_y;
      }
      boxheight = MIN1((int)(uy >> 16) - iy);
      memset(row32, 0, src_width * 4);
      for (k = 0; k < boxheight; ++k) {
        if (depth < 16) {
          DivideRow(src, src_lsb, div_scale, src_width);
          ScaleAddRow(src_lsb, (uint32_t*)(row32), src_width);
        } else {
          ScaleAddRow(src, (uint32_t*)(row32), src_width);
        }
        src += src_stride;
      }
      if (large_box) {
        ScaleAddCols_Large(dst_width, boxheight, x, dx, 1, (uint32_t*)(row32),
                           out_row);
      } else {
        ScaleAddCols(dst_width, boxheight, x, dx, (uint32_t*)(row32), out_row);
      }
      if (depth < 16) {
        MultiplyRow(dst_lsb, dst_ptr, mul_scale, dst_width);
      }
      dst_ptr += dst_stride;
    }
    free_aligned_buffer_64(row32);
  }
  return 0;
}

static int ScalePlaneBox_16(int src_width,
                            int src_height,
                            int dst_width,
                            int dst_height,
                            ptrdiff_t src_stride,
                            ptrdiff_t dst_stride,
                            const uint16_t* src_ptr,
                            uint16_t* dst_ptr) {
  return ScalePlaneBox_16_Depth(src_width, src_height, dst_width, dst_height,
                                src_stride, dst_stride, src_ptr, dst_ptr, 16);
}

// Scale plane down with bilinear interpolation.
static int ScalePlaneBilinearDown(int src_width,
                                  int src_height,
                                  int dst_width,
                                  int dst_height,
                                  ptrdiff_t src_stride,
                                  ptrdiff_t dst_stride,
                                  const uint8_t* src_ptr,
                                  uint8_t* dst_ptr,
                                  enum FilterMode filtering) {
  // Initial source x/y coordinate and step values as 16.16 fixed point.
  int x = 0;
  int y = 0;
  int dx = 0;
  int dy = 0;
  const uint32_t max_y = (uint32_t)(src_height - 1) << 16;
  int j;
  void (*ScaleFilterCols)(uint8_t* dst_ptr, const uint8_t* src_ptr,
                          int dst_width, int x, int dx) = ScaleFilterCols_C;
  void (*InterpolateRow)(uint8_t* dst_ptr, const uint8_t* src_ptr,
                         ptrdiff_t src_stride, int dst_width,
                         int source_y_fraction) = InterpolateRow_C;
  ScaleSlope(src_width, src_height, dst_width, dst_height, filtering, &x, &y,
             &dx, &dy);
  src_width = Abs(src_width);

#if defined(HAS_INTERPOLATEROW_AVX2)
  if (TestCpuFlag(kCpuHasAVX2)) {
    InterpolateRow = InterpolateRow_Any_AVX2;
    if (IS_ALIGNED(src_width, 32)) {
      InterpolateRow = InterpolateRow_AVX2;
    }
  }
#endif
#if defined(HAS_INTERPOLATEROW_AVX512BW)
  if (TestCpuFlag(kCpuHasAVX512BW)) {
    InterpolateRow = InterpolateRow_AVX512BW;
  }
#endif
#if defined(HAS_INTERPOLATEROW_NEON)
  if (TestCpuFlag(kCpuHasNEON)) {
    InterpolateRow = InterpolateRow_Any_NEON;
    if (IS_ALIGNED(src_width, 16)) {
      InterpolateRow = InterpolateRow_NEON;
    }
  }
#endif
#if defined(HAS_INTERPOLATEROW_SVE2)
  if (TestCpuFlag(kCpuHasSVE2)) {
    InterpolateRow = InterpolateRow_SVE2;
  }
#endif
#if defined(HAS_INTERPOLATEROW_SME)
  if (TestCpuFlag(kCpuHasSME)) {
    InterpolateRow = InterpolateRow_SME;
  }
#endif
#if defined(HAS_INTERPOLATEROW_LSX)
  if (TestCpuFlag(kCpuHasLSX)) {
    InterpolateRow = InterpolateRow_Any_LSX;
    if (IS_ALIGNED(src_width, 16)) {
      InterpolateRow = InterpolateRow_LSX;
    }
  }
#endif
#if defined(HAS_INTERPOLATEROW_LASX)
  if (TestCpuFlag(kCpuHasLASX)) {
    InterpolateRow = InterpolateRow_Any_LASX;
    if (IS_ALIGNED(src_width, 32)) {
      InterpolateRow = InterpolateRow_LASX;
    }
  }
#endif
#if defined(HAS_INTERPOLATEROW_RVV)
  if (TestCpuFlag(kCpuHasRVV)) {
    InterpolateRow = InterpolateRow_RVV;
  }
#endif
#if defined(HAS_INTERPOLATEROW_HVX)
  if (TestCpuFlag(kCpuHasHVX)) {
    InterpolateRow = InterpolateRow_HVX;
  }
#endif
#if defined(HAS_INTERPOLATEROW_WASMSIMD)
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    InterpolateRow = InterpolateRow_Any_WASMSIMD;
    if (IS_ALIGNED(src_width, 16)) {
      InterpolateRow = InterpolateRow_WASMSIMD;
    }
  }
#endif

#if defined(HAS_SCALEFILTERCOLS_AVX2)
  if (TestCpuFlag(kCpuHasAVX2) && src_width < 32768) {
    ScaleFilterCols = ScaleFilterCols_AVX2;
  }
#endif
#if defined(HAS_SCALEFILTERCOLS_AVX512BW)
  if (TestCpuFlag(kCpuHasAVX512BW) && src_width < 32768) {
    ScaleFilterCols = ScaleFilterCols_AVX512BW;
  }
#endif
#if defined(HAS_SCALEFILTERCOLS_AVX512VBMI)
  if (TestCpuFlag(kCpuHasAVX512VBMI) && src_width < 32768) {
    ScaleFilterCols = ScaleFilterCols_AVX512VBMI;
  }
#endif
#if defined(HAS_SCALEFILTERCOLS_NEON)
  if (TestCpuFlag(kCpuHasNEON) && src_width < 32768) {
    ScaleFilterCols = ScaleFilterCols_NEON;
  }
#endif
#if defined(HAS_SCALEFILTERCOLS_LSX)
  if (TestCpuFlag(kCpuHasLSX) && src_width < 32768) {
    ScaleFilterCols = ScaleFilterCols_LSX;
  }
#endif
#if defined(HAS_SCALEFILTERCOLS_LASX)
  if (TestCpuFlag(kCpuHasLASX) && src_width < 32768) {
    ScaleFilterCols = ScaleFilterCols_LASX;
  }
#endif
#if defined(HAS_SCALEFILTERCOLS_RVV)
  if (TestCpuFlag(kCpuHasRVV) && src_width < 32768) {
    ScaleFilterCols = ScaleFilterCols_RVV;
  }
#endif
#if defined(HAS_SCALEFILTERCOLS_HVX)
  if (TestCpuFlag(kCpuHasHVX) && src_width < 32768) {
    ScaleFilterCols = ScaleFilterCols_HVX;
  }
#endif
#if defined(HAS_SCALEFILTERCOLS_WASMSIMD)
  if (TestCpuFlag(kCpuHasWASMSIMD) && src_width < 32768) {
    ScaleFilterCols = ScaleFilterCols_WASMSIMD;
  }
#endif

  uint32_t uy = y;
  if (filtering == kFilterLinear) {
    for (j = 0; j < dst_height; ++j) {
      if (uy > max_y) {
        uy = max_y;
      }
      int yi = uy >> 16;
      ScaleFilterCols(dst_ptr, src_ptr + yi * src_stride, dst_width, x, dx);
      dst_ptr += dst_stride;
      uy += dy;
    }
    return 0;
  }

  // Allocate a row buffer.
  align_buffer_64(row, src_width);
  if (!row)
    return 1;
  for (j = 0; j < dst_height; ++j) {
    if (uy > max_y) {
      uy = max_y;
    }
    int yi = uy >> 16;
    const uint8_t* src = src_ptr + yi * src_stride;
    int yf = (uy >> 8) & 255;
    InterpolateRow(row, src, src_stride, src_width, yf);
    ScaleFilterCols(dst_ptr, row, dst_width, x, dx);
    dst_ptr += dst_stride;
    uy += dy;
  }
  free_aligned_buffer_64(row);
  return 0;
}

static int ScalePlaneBilinearDown_16_Depth(int src_width,
                                           int src_height,
                                           int dst_width,
                                           int dst_height,
                                           ptrdiff_t src_stride,
                                           ptrdiff_t dst_stride,
                                           const uint16_t* src_ptr,
                                           uint16_t* dst_ptr,
                                           enum FilterMode filtering,
                                           int depth) {
  // Initial source x/y coordinate and step values as 16.16 fixed point.
  int x = 0;
  int y = 0;
  int dx = 0;
  int dy = 0;
  const uint32_t max_y = (uint32_t)(src_height - 1) << 16;
  int j;
  ScaleFilterCols_16Func ScaleFilterCols = GetScaleFilterCols_16();
  void (*InterpolateRow)(uint16_t* dst_ptr, const uint16_t* src_ptr,
                         ptrdiff_t src_stride, int dst_width,
                         int source_y_fraction) = InterpolateRow_16_C;
  ScaleSlope(src_width, src_height, dst_width, dst_height, filtering, &x, &y,
             &dx, &dy);
  src_width = Abs(src_width);

#if defined(HAS_INTERPOLATEROW_16_AVX2)
  if (TestCpuFlag(kCpuHasAVX2)) {
    InterpolateRow = InterpolateRow_16_Any_AVX2;
    if (IS_ALIGNED(src_width, 16)) {
      InterpolateRow = InterpolateRow_16_AVX2;
    }
  }
#endif
#if defined(HAS_INTERPOLATEROW_16_AVX512BW)
  if (TestCpuFlag(kCpuHasAVX512BW)) {
    InterpolateRow = InterpolateRow_16_AVX512BW;
  }
#endif
#if defined(HAS_INTERPOLATEROW_16_NEON)
  if (TestCpuFlag(kCpuHasNEON)) {
    InterpolateRow = InterpolateRow_16_Any_NEON;
    if (IS_ALIGNED(src_width, 8)) {
      InterpolateRow = InterpolateRow_16_NEON;
    }
  }
#endif
#if defined(HAS_INTERPOLATEROW_16_SVE2)
  if (TestCpuFlag(kCpuHasSVE2)) {
    InterpolateRow = InterpolateRow_16_SVE2;
  }
#endif
// Avoid per-row SME/NEON streaming transitions when paired with NEON
// ScaleFilterCols_16 / DivideRow_16 / MultiplyRow_16.
#if defined(HAS_INTERPOLATEROW_16_HVX)
  if (TestCpuFlag(kCpuHasHVX)) {
    InterpolateRow = InterpolateRow_16_HVX;
  }
#endif
#if defined(HAS_INTERPOLATEROW_16_RVV)
  if (TestCpuFlag(kCpuHasRVV)) {
    InterpolateRow = InterpolateRow_16_RVV;
  }
#endif
#if defined(HAS_INTERPOLATEROW_16_WASMSIMD)
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    InterpolateRow = InterpolateRow_16_Any_WASMSIMD;
    if (IS_ALIGNED(src_width, 8)) {
      InterpolateRow = InterpolateRow_16_WASMSIMD;
    }
  }
#endif
#if defined(HAS_INTERPOLATEROW_16_LSX)
  if (TestCpuFlag(kCpuHasLSX)) {
    InterpolateRow = InterpolateRow_16_Any_LSX;
    if (IS_ALIGNED(src_width, 8)) {
      InterpolateRow = InterpolateRow_16_LSX;
    }
  }
#endif
#if defined(HAS_INTERPOLATEROW_16_LASX)
  if (TestCpuFlag(kCpuHasLASX)) {
    InterpolateRow = InterpolateRow_16_Any_LASX;
    if (IS_ALIGNED(src_width, 16)) {
      InterpolateRow = InterpolateRow_16_LASX;
    }
  }
#endif

  uint32_t uy = y;
  if (depth < 16) {
    const int div_scale = 1 << depth;
    const int mul_scale = 1 << (16 - depth);
    // +1 extra slot so ScaleFilterCols_16 can safely read src[xi + 1] at
    // xi == src_width - 1 when xf == 0.
    const int src_tmp_stride = (src_width + 1 + 31) & ~31;
    const int dst_tmp_stride = (dst_width + 31) & ~31;
    const int src_rows = (filtering == kFilterLinear) ? 1 : 3;
    const size_t buf_words =
        (size_t)src_tmp_stride * src_rows + (size_t)dst_tmp_stride;
    align_buffer_64(row, buf_words * sizeof(uint16_t));
    if (!row) {
      return 1;
    }
    uint16_t* s0 = (uint16_t*)row;
    uint16_t* dst_tmp = s0 + (ptrdiff_t)src_tmp_stride * src_rows;
    DivideRow_16Func DivideRow = GetDivideRow_16(src_width);
    MultiplyRow_16Func MultiplyRow = GetMultiplyRow_16(dst_width);
    if (filtering == kFilterLinear) {
      for (j = 0; j < dst_height; ++j) {
        if (uy > max_y) {
          uy = max_y;
        }
        int yi = uy >> 16;
        DivideRow(src_ptr + yi * src_stride, s0, div_scale, src_width);
        s0[src_width] = s0[src_width - 1];
        ScaleFilterCols(dst_tmp, s0, dst_width, x, dx);
        MultiplyRow(dst_tmp, dst_ptr, mul_scale, dst_width);
        dst_ptr += dst_stride;
        uy += dy;
      }
      free_aligned_buffer_64(row);
      return 0;
    }
    {
      uint16_t* s1 = s0 + src_tmp_stride;
      uint16_t* row_interp = s1 + src_tmp_stride;
      int s0_y = -2;
      int s1_y = -2;
      for (j = 0; j < dst_height; ++j) {
        if (uy > max_y) {
          uy = max_y;
        }
        int yi = uy >> 16;
        int yf = (uy >> 8) & 255;
        if (yi != s0_y) {
          if (yi == s1_y) {
            uint16_t* tmp = s0;
            s0 = s1;
            s1 = tmp;
            s1_y = s0_y;
            s0_y = yi;
          } else {
            DivideRow(src_ptr + yi * src_stride, s0, div_scale, src_width);
            s0_y = yi;
          }
        }
        if (yf != 0) {
          if (yi + 1 != s1_y) {
            DivideRow(src_ptr + (yi + 1) * src_stride, s1, div_scale,
                      src_width);
            s1_y = yi + 1;
          }
          InterpolateRow(row_interp, s0, s1 - s0, src_width, yf);
          row_interp[src_width] = row_interp[src_width - 1];
          ScaleFilterCols(dst_tmp, row_interp, dst_width, x, dx);
        } else {
          s0[src_width] = s0[src_width - 1];
          ScaleFilterCols(dst_tmp, s0, dst_width, x, dx);
        }
        MultiplyRow(dst_tmp, dst_ptr, mul_scale, dst_width);
        dst_ptr += dst_stride;
        uy += dy;
      }
    }
    free_aligned_buffer_64(row);
    return 0;
  }

  if (filtering == kFilterLinear) {
    for (j = 0; j < dst_height; ++j) {
      if (uy > max_y) {
        uy = max_y;
      }
      int yi = uy >> 16;
      ScaleFilterCols(dst_ptr, src_ptr + yi * src_stride, dst_width, x, dx);
      dst_ptr += dst_stride;
      uy += dy;
    }
    return 0;
  }

  // Allocate a row buffer (+1 guard element for right-edge read).
  align_buffer_64(row, (src_width + 1) * 2);
  if (!row)
    return 1;
  uint16_t* row16 = (uint16_t*)row;
  for (j = 0; j < dst_height; ++j) {
    if (uy > max_y) {
      uy = max_y;
    }
    int yi = uy >> 16;
    const uint16_t* src = src_ptr + yi * src_stride;
    int yf = (uy >> 8) & 255;
    InterpolateRow(row16, src, src_stride, src_width, yf);
    row16[src_width] = row16[src_width - 1];
    ScaleFilterCols(dst_ptr, row16, dst_width, x, dx);
    dst_ptr += dst_stride;
    uy += dy;
  }
  free_aligned_buffer_64(row);
  return 0;
}

static int ScalePlaneBilinearDown_16(int src_width,
                                     int src_height,
                                     int dst_width,
                                     int dst_height,
                                     ptrdiff_t src_stride,
                                     ptrdiff_t dst_stride,
                                     const uint16_t* src_ptr,
                                     uint16_t* dst_ptr,
                                     enum FilterMode filtering) {
  return ScalePlaneBilinearDown_16_Depth(src_width, src_height, dst_width,
                                         dst_height, src_stride, dst_stride,
                                         src_ptr, dst_ptr, filtering, 16);
}

// Scale up down with bilinear interpolation.
static int ScalePlaneBilinearUp(int src_width,
                                int src_height,
                                int dst_width,
                                int dst_height,
                                ptrdiff_t src_stride,
                                ptrdiff_t dst_stride,
                                const uint8_t* src_ptr,
                                uint8_t* dst_ptr,
                                enum FilterMode filtering) {
  assert(src_width > 0);
  assert(src_height > 0);
  assert(dst_width > 0);
  assert(dst_height > 0);

  int j;
  // Initial source x/y coordinate and step values as 16.16 fixed point.
  int x = 0;
  int y = 0;
  int dx = 0;
  int dy = 0;
  const uint32_t max_y = (uint32_t)(src_height - 1) << 16;
  void (*InterpolateRow)(uint8_t* dst_ptr, const uint8_t* src_ptr,
                         ptrdiff_t src_stride, int dst_width,
                         int source_y_fraction) = InterpolateRow_C;
  void (*ScaleFilterCols)(uint8_t* dst_ptr, const uint8_t* src_ptr,
                          int dst_width, int x, int dx) =
      filtering ? ScaleFilterCols_C : ScaleCols_C;
  ScaleSlope(src_width, src_height, dst_width, dst_height, filtering, &x, &y,
             &dx, &dy);
  assert(dy <= 65536);
  src_width = Abs(src_width);

#if defined(HAS_INTERPOLATEROW_AVX2)
  if (TestCpuFlag(kCpuHasAVX2)) {
    InterpolateRow = InterpolateRow_Any_AVX2;
    if (IS_ALIGNED(dst_width, 32)) {
      InterpolateRow = InterpolateRow_AVX2;
    }
  }
#endif
#if defined(HAS_INTERPOLATEROW_AVX512BW)
  if (TestCpuFlag(kCpuHasAVX512BW)) {
    InterpolateRow = InterpolateRow_AVX512BW;
  }
#endif
#if defined(HAS_INTERPOLATEROW_NEON)
  if (TestCpuFlag(kCpuHasNEON)) {
    InterpolateRow = InterpolateRow_Any_NEON;
    if (IS_ALIGNED(dst_width, 16)) {
      InterpolateRow = InterpolateRow_NEON;
    }
  }
#endif
#if defined(HAS_INTERPOLATEROW_SVE2)
  if (TestCpuFlag(kCpuHasSVE2)) {
    InterpolateRow = InterpolateRow_SVE2;
  }
#endif
#if defined(HAS_INTERPOLATEROW_SME)
  if (TestCpuFlag(kCpuHasSME)) {
    InterpolateRow = InterpolateRow_SME;
  }
#endif
#if defined(HAS_INTERPOLATEROW_LSX)
  if (TestCpuFlag(kCpuHasLSX)) {
    InterpolateRow = InterpolateRow_Any_LSX;
    if (IS_ALIGNED(dst_width, 16)) {
      InterpolateRow = InterpolateRow_LSX;
    }
  }
#endif
#if defined(HAS_INTERPOLATEROW_LASX)
  if (TestCpuFlag(kCpuHasLASX)) {
    InterpolateRow = InterpolateRow_Any_LASX;
    if (IS_ALIGNED(dst_width, 32)) {
      InterpolateRow = InterpolateRow_LASX;
    }
  }
#endif
#if defined(HAS_INTERPOLATEROW_RVV)
  if (TestCpuFlag(kCpuHasRVV)) {
    InterpolateRow = InterpolateRow_RVV;
  }
#endif
#if defined(HAS_INTERPOLATEROW_HVX)
  if (TestCpuFlag(kCpuHasHVX)) {
    InterpolateRow = InterpolateRow_HVX;
  }
#endif
#if defined(HAS_INTERPOLATEROW_WASMSIMD)
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    InterpolateRow = InterpolateRow_Any_WASMSIMD;
    if (IS_ALIGNED(dst_width, 16)) {
      InterpolateRow = InterpolateRow_WASMSIMD;
    }
  }
#endif

#if defined(HAS_SCALEFILTERCOLS_AVX2)
  if (filtering && TestCpuFlag(kCpuHasAVX2) && src_width < 32768) {
    ScaleFilterCols = ScaleFilterCols_AVX2;
  }
#endif
#if defined(HAS_SCALEFILTERCOLS_AVX512BW)
  if (filtering && TestCpuFlag(kCpuHasAVX512BW) && src_width < 32768) {
    ScaleFilterCols = ScaleFilterCols_AVX512BW;
  }
#endif
#if defined(HAS_SCALEFILTERCOLS_AVX512VBMI)
  if (filtering && TestCpuFlag(kCpuHasAVX512VBMI) && src_width < 32768) {
    ScaleFilterCols = ScaleFilterCols_AVX512VBMI;
  }
#endif
#if defined(HAS_SCALEFILTERCOLS_NEON)
  if (filtering && TestCpuFlag(kCpuHasNEON) && src_width < 32768) {
    ScaleFilterCols = ScaleFilterCols_NEON;
  }
#endif
#if defined(HAS_SCALEFILTERCOLS_LSX)
  if (filtering && TestCpuFlag(kCpuHasLSX) && src_width < 32768) {
    ScaleFilterCols = ScaleFilterCols_LSX;
  }
#endif
#if defined(HAS_SCALEFILTERCOLS_LASX)
  if (filtering && TestCpuFlag(kCpuHasLASX) && src_width < 32768) {
    ScaleFilterCols = ScaleFilterCols_LASX;
  }
#endif
#if defined(HAS_SCALEFILTERCOLS_RVV)
  if (filtering && TestCpuFlag(kCpuHasRVV) && src_width < 32768) {
    ScaleFilterCols = ScaleFilterCols_RVV;
  }
#endif
#if defined(HAS_SCALEFILTERCOLS_HVX)
  if (filtering && TestCpuFlag(kCpuHasHVX) && src_width < 32768) {
    ScaleFilterCols = ScaleFilterCols_HVX;
  }
#endif
#if defined(HAS_SCALEFILTERCOLS_WASMSIMD)
  if (filtering && TestCpuFlag(kCpuHasWASMSIMD) && src_width < 32768) {
    ScaleFilterCols = ScaleFilterCols_WASMSIMD;
  }
#endif
#if defined(HAS_SCALECOLS_AVX2)
  if (!filtering && TestCpuFlag(kCpuHasAVX2) && src_width < 32768) {
    ScaleFilterCols = ScaleCols_AVX2;
  }
#endif
#if defined(HAS_SCALECOLS_NEON)
  if (!filtering && TestCpuFlag(kCpuHasNEON) && src_width < 32768) {
    ScaleFilterCols = ScaleCols_NEON;
  }
#endif
#if defined(HAS_SCALECOLS_RVV)
  if (!filtering && TestCpuFlag(kCpuHasRVV) && src_width < 32768) {
    ScaleFilterCols = ScaleCols_RVV;
  }
#endif
#if defined(HAS_SCALECOLS_HVX)
  if (!filtering && TestCpuFlag(kCpuHasHVX) && src_width < 32768) {
    ScaleFilterCols = ScaleCols_HVX;
  }
#endif
#if defined(HAS_SCALECOLS_WASMSIMD)
  if (!filtering && TestCpuFlag(kCpuHasWASMSIMD) && src_width < 32768) {
    ScaleFilterCols = ScaleCols_WASMSIMD;
  }
#endif
#if defined(HAS_SCALECOLS_LSX)
  if (!filtering && TestCpuFlag(kCpuHasLSX) && src_width < 32768) {
    ScaleFilterCols = ScaleCols_LSX;
  }
#endif
#if defined(HAS_SCALECOLS_LASX)
  if (!filtering && TestCpuFlag(kCpuHasLASX) && src_width < 32768) {
    ScaleFilterCols = ScaleCols_LASX;
  }
#endif
  if (!filtering && src_width * 2 == dst_width && x < 0x8000) {
    ScaleFilterCols = ScaleColsUp2_C;
#if defined(HAS_SCALECOLSUP2_AVX2)
    if (TestCpuFlag(kCpuHasAVX2)) {
      ScaleFilterCols = ScaleColsUp2_AVX2;
    }
#endif
#if defined(HAS_SCALECOLSUP2_NEON)
    if (TestCpuFlag(kCpuHasNEON)) {
      ScaleFilterCols = ScaleColsUp2_NEON;
    }
#endif
#if defined(HAS_SCALECOLSUP2_RVV)
    if (TestCpuFlag(kCpuHasRVV)) {
      ScaleFilterCols = ScaleColsUp2_RVV;
    }
#endif
#if defined(HAS_SCALECOLSUP2_HVX)
    if (TestCpuFlag(kCpuHasHVX)) {
      ScaleFilterCols = ScaleColsUp2_HVX;
    }
#endif
#if defined(HAS_SCALECOLSUP2_WASMSIMD)
    if (TestCpuFlag(kCpuHasWASMSIMD)) {
      ScaleFilterCols = ScaleColsUp2_WASMSIMD;
    }
#endif
#if defined(HAS_SCALECOLSUP2_LSX)
    if (TestCpuFlag(kCpuHasLSX)) {
      ScaleFilterCols = ScaleColsUp2_LSX;
    }
#endif
#if defined(HAS_SCALECOLSUP2_LASX)
    if (TestCpuFlag(kCpuHasLASX)) {
      ScaleFilterCols = ScaleColsUp2_LASX;
    }
#endif
  }

  uint32_t uy = y;
  if (uy > max_y) {
    uy = max_y;
  }
  {
    int yi = uy >> 16;
    const uint8_t* src = src_ptr + yi * src_stride;

    // Allocate 2 row buffers.
    const int row_size = (dst_width + 31) & ~31;
    align_buffer_64(row, row_size * 2);
    if (!row)
      return 1;

    uint8_t* rowptr = row;
    ptrdiff_t rowstride = row_size;
    int lasty = yi;

    ScaleFilterCols(rowptr, src, dst_width, x, dx);
    if (src_height > 1) {
      src += src_stride;
    }
    ScaleFilterCols(rowptr + rowstride, src, dst_width, x, dx);
    if (src_height > 2) {
      src += src_stride;
    }

    // 2-row rolling buffer:
    // rowptr and (rowptr + rowstride) hold the scaled rows for yi and yi + 1.
    // Because dy <= 65536 (dy <= 1.0 in 16.16), yi advances in unit steps.
    // When yi != lasty:
    // 1. Scale the next source row into the older buffer (rowptr).
    // 2. Swap buffer pointers (rowptr += rowstride; rowstride = -rowstride;)
    //    so rowptr points to yi and (rowptr + rowstride) points to yi + 1.
    // 3. Advance src by 1 row if row yi + 2 exists ((uy + 65536) < max_y),
    //    otherwise clamp src at (src_height - 1) to avoid reading out of
    //    bounds.
    for (j = 0; j < dst_height; ++j) {
      if (uy > max_y) {
        uy = max_y;
      }
      yi = uy >> 16;
      if (yi != lasty) {
        ScaleFilterCols(rowptr, src, dst_width, x, dx);
        rowptr += rowstride;
        rowstride = -rowstride;
        lasty = yi;
        if ((uy + 65536) < max_y) {
          src += src_stride;
        }
      }
      if (filtering == kFilterLinear) {
        InterpolateRow(dst_ptr, rowptr, 0, dst_width, 0);
      } else {
        int yf = (uy >> 8) & 255;
        InterpolateRow(dst_ptr, rowptr, rowstride, dst_width, yf);
      }
      dst_ptr += dst_stride;
      uy += dy;
    }
    free_aligned_buffer_64(row);
  }
  return 0;
}

// Scale plane, horizontally up by 2 times.
// Uses linear filter horizontally, nearest vertically.
// This is an optimized version for scaling up a plane to 2 times of
// its original width, using linear interpolation.
// This is used to scale U and V planes of I422 to I444.
static void ScalePlaneUp2_Linear(int src_width,
                                 int src_height,
                                 int dst_width,
                                 int dst_height,
                                 ptrdiff_t src_stride,
                                 ptrdiff_t dst_stride,
                                 const uint8_t* src_ptr,
                                 uint8_t* dst_ptr) {
  void (*ScaleRowUp)(const uint8_t* src_ptr, uint8_t* dst_ptr, int dst_width) =
      ScaleRowUp2_Linear_Any_C;
  int i;

  (void)src_width;
  // This function can only scale up by 2 times horizontally.
  assert(src_width == ((dst_width + 1) / 2));

#ifdef HAS_SCALEROWUP2_LINEAR_SSE2
  if (TestCpuFlag(kCpuHasSSE2)) {
    ScaleRowUp = ScaleRowUp2_Linear_Any_SSE2;
  }
#endif

#ifdef HAS_SCALEROWUP2_LINEAR_SSSE3
  if (TestCpuFlag(kCpuHasSSSE3)) {
    ScaleRowUp = ScaleRowUp2_Linear_Any_SSSE3;
  }
#endif

#ifdef HAS_SCALEROWUP2_LINEAR_AVX2
  if (TestCpuFlag(kCpuHasAVX2)) {
    ScaleRowUp = ScaleRowUp2_Linear_Any_AVX2;
  }
#endif

#ifdef HAS_SCALEROWUP2_LINEAR_NEON
  if (TestCpuFlag(kCpuHasNEON)) {
    ScaleRowUp = ScaleRowUp2_Linear_Any_NEON;
  }
#endif
#ifdef HAS_SCALEROWUP2_LINEAR_RVV
  if (TestCpuFlag(kCpuHasRVV)) {
    ScaleRowUp = ScaleRowUp2_Linear_RVV;
  }
#endif
#ifdef HAS_SCALEROWUP2_LINEAR_HVX
  if (TestCpuFlag(kCpuHasHVX)) {
    ScaleRowUp = ScaleRowUp2_Linear_HVX;
  }
#endif
#ifdef HAS_SCALEROWUP2_LINEAR_WASMSIMD
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    ScaleRowUp = ScaleRowUp2_Linear_Any_WASMSIMD;
  }
#endif
#ifdef HAS_SCALEROWUP2_LINEAR_RELAXEDSIMD
  if (TestCpuFlag(kCpuHasRELAXEDSIMD)) {
    ScaleRowUp = ScaleRowUp2_Linear_Any_RELAXEDSIMD;
  }
#endif
#ifdef HAS_SCALEROWUP2_LINEAR_LSX
  if (TestCpuFlag(kCpuHasLSX)) {
    ScaleRowUp = ScaleRowUp2_Linear_Any_LSX;
  }
#endif
#ifdef HAS_SCALEROWUP2_LINEAR_LASX
  if (TestCpuFlag(kCpuHasLASX)) {
    ScaleRowUp = ScaleRowUp2_Linear_Any_LASX;
  }
#endif

  if (dst_height == 1) {
    ScaleRowUp(src_ptr + ((src_height - 1) / 2) * src_stride, dst_ptr,
               dst_width);
  } else {
    uint32_t uy = (1 << 15) - 1;
    int dy = FixedDiv(src_height - 1, dst_height - 1);
    for (i = 0; i < dst_height; ++i) {
      int yi = uy >> 16;
      ScaleRowUp(src_ptr + yi * src_stride, dst_ptr, dst_width);
      dst_ptr += dst_stride;
      uy += dy;
    }
  }
}

// Scale plane, up by 2 times.
// This is an optimized version for scaling up a plane to 2 times of
// its original size, using bilinear interpolation.
// This is used to scale U and V planes of I420 to I444.
static void ScalePlaneUp2_Bilinear(int src_width,
                                   int src_height,
                                   int dst_width,
                                   int dst_height,
                                   ptrdiff_t src_stride,
                                   ptrdiff_t dst_stride,
                                   const uint8_t* src_ptr,
                                   uint8_t* dst_ptr) {
  void (*Scale2RowUp)(const uint8_t* src_ptr, ptrdiff_t src_stride,
                      uint8_t* dst_ptr, ptrdiff_t dst_stride, int dst_width) =
      ScaleRowUp2_Bilinear_Any_C;
  int x;

  (void)src_width;
  // This function can only scale up by 2 times.
  assert(src_width == ((dst_width + 1) / 2));
  assert(src_height == ((dst_height + 1) / 2));

#ifdef HAS_SCALEROWUP2_BILINEAR_SSE2
  if (TestCpuFlag(kCpuHasSSE2)) {
    Scale2RowUp = ScaleRowUp2_Bilinear_Any_SSE2;
  }
#endif

#ifdef HAS_SCALEROWUP2_BILINEAR_SSSE3
  if (TestCpuFlag(kCpuHasSSSE3)) {
    Scale2RowUp = ScaleRowUp2_Bilinear_Any_SSSE3;
  }
#endif

#ifdef HAS_SCALEROWUP2_BILINEAR_AVX2
  if (TestCpuFlag(kCpuHasAVX2)) {
    Scale2RowUp = ScaleRowUp2_Bilinear_Any_AVX2;
  }
#endif

#ifdef HAS_SCALEROWUP2_BILINEAR_NEON
  if (TestCpuFlag(kCpuHasNEON)) {
    Scale2RowUp = ScaleRowUp2_Bilinear_Any_NEON;
  }
#endif
#ifdef HAS_SCALEROWUP2_BILINEAR_RVV
  if (TestCpuFlag(kCpuHasRVV)) {
    Scale2RowUp = ScaleRowUp2_Bilinear_RVV;
  }
#endif
#ifdef HAS_SCALEROWUP2_BILINEAR_HVX
  if (TestCpuFlag(kCpuHasHVX)) {
    Scale2RowUp = ScaleRowUp2_Bilinear_HVX;
  }
#endif
#ifdef HAS_SCALEROWUP2_BILINEAR_WASMSIMD
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    Scale2RowUp = ScaleRowUp2_Bilinear_Any_WASMSIMD;
  }
#endif
#ifdef HAS_SCALEROWUP2_BILINEAR_RELAXEDSIMD
  if (TestCpuFlag(kCpuHasRELAXEDSIMD)) {
    Scale2RowUp = ScaleRowUp2_Bilinear_Any_RELAXEDSIMD;
  }
#endif
#ifdef HAS_SCALEROWUP2_BILINEAR_LSX
  if (TestCpuFlag(kCpuHasLSX)) {
    Scale2RowUp = ScaleRowUp2_Bilinear_Any_LSX;
  }
#endif
#ifdef HAS_SCALEROWUP2_BILINEAR_LASX
  if (TestCpuFlag(kCpuHasLASX)) {
    Scale2RowUp = ScaleRowUp2_Bilinear_Any_LASX;
  }
#endif

  Scale2RowUp(src_ptr, 0, dst_ptr, 0, dst_width);
  dst_ptr += dst_stride;
  for (x = 0; x < src_height - 1; ++x) {
    Scale2RowUp(src_ptr, src_stride, dst_ptr, dst_stride, dst_width);
    src_ptr += src_stride;
    // TODO(fbarchard): Test performance of writing one row of destination at a
    // time.
    dst_ptr += 2 * dst_stride;
  }
  if (!(dst_height & 1)) {
    Scale2RowUp(src_ptr, 0, dst_ptr, 0, dst_width);
  }
}

// Scale at most 14 bit plane, horizontally up by 2 times.
// This is an optimized version for scaling up a plane to 2 times of
// its original width, using linear interpolation.
// stride is in count of uint16_t.
// This is used to scale U and V planes of I210 to I410 and I212 to I412.
static void ScalePlaneUp2_12_Linear(int src_width,
                                    int src_height,
                                    int dst_width,
                                    int dst_height,
                                    ptrdiff_t src_stride,
                                    ptrdiff_t dst_stride,
                                    const uint16_t* src_ptr,
                                    uint16_t* dst_ptr) {
  void (*ScaleRowUp)(const uint16_t* src_ptr, uint16_t* dst_ptr,
                     int dst_width) = ScaleRowUp2_Linear_16_Any_C;
  int i;

  (void)src_width;
  // This function can only scale up by 2 times horizontally.
  assert(src_width == ((dst_width + 1) / 2));

#ifdef HAS_SCALEROWUP2_LINEAR_12_SSSE3
  if (TestCpuFlag(kCpuHasSSSE3)) {
    ScaleRowUp = ScaleRowUp2_Linear_12_Any_SSSE3;
  }
#endif

#ifdef HAS_SCALEROWUP2_LINEAR_12_AVX2
  if (TestCpuFlag(kCpuHasAVX2)) {
    ScaleRowUp = ScaleRowUp2_Linear_12_Any_AVX2;
  }
#endif

#ifdef HAS_SCALEROWUP2_LINEAR_12_NEON
  if (TestCpuFlag(kCpuHasNEON)) {
    ScaleRowUp = ScaleRowUp2_Linear_12_Any_NEON;
  }
#endif
#ifdef HAS_SCALEROWUP2_LINEAR_16_RVV
  if (TestCpuFlag(kCpuHasRVV)) {
    ScaleRowUp = ScaleRowUp2_Linear_16_RVV;
  }
#endif
#ifdef HAS_SCALEROWUP2_LINEAR_16_HVX
  if (TestCpuFlag(kCpuHasHVX)) {
    ScaleRowUp = ScaleRowUp2_Linear_16_HVX;
  }
#endif
#ifdef HAS_SCALEROWUP2_LINEAR_16_WASMSIMD
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    ScaleRowUp = ScaleRowUp2_Linear_16_Any_WASMSIMD;
  }
#endif
#ifdef HAS_SCALEROWUP2_LINEAR_16_LSX
  if (TestCpuFlag(kCpuHasLSX)) {
    ScaleRowUp = ScaleRowUp2_Linear_16_Any_LSX;
  }
#endif
#ifdef HAS_SCALEROWUP2_LINEAR_16_LASX
  if (TestCpuFlag(kCpuHasLASX)) {
    ScaleRowUp = ScaleRowUp2_Linear_16_Any_LASX;
  }
#endif

  if (dst_height == 1) {
    ScaleRowUp(src_ptr + ((src_height - 1) / 2) * src_stride, dst_ptr,
               dst_width);
  } else {
    uint32_t uy = (1 << 15) - 1;
    int dy = FixedDiv(src_height - 1, dst_height - 1);
    for (i = 0; i < dst_height; ++i) {
      int yi = uy >> 16;
      ScaleRowUp(src_ptr + yi * src_stride, dst_ptr, dst_width);
      dst_ptr += dst_stride;
      uy += dy;
    }
  }
}

// Scale at most 12 bit plane, up by 2 times.
// This is an optimized version for scaling up a plane to 2 times of
// its original size, using bilinear interpolation.
// stride is in count of uint16_t.
// This is used to scale U and V planes of I010 to I410 and I012 to I412.
static void ScalePlaneUp2_12_Bilinear(int src_width,
                                      int src_height,
                                      int dst_width,
                                      int dst_height,
                                      ptrdiff_t src_stride,
                                      ptrdiff_t dst_stride,
                                      const uint16_t* src_ptr,
                                      uint16_t* dst_ptr) {
  void (*Scale2RowUp)(const uint16_t* src_ptr, ptrdiff_t src_stride,
                      uint16_t* dst_ptr, ptrdiff_t dst_stride, int dst_width) =
      ScaleRowUp2_Bilinear_16_Any_C;
  int x;

  (void)src_width;
  // This function can only scale up by 2 times.
  assert(src_width == ((dst_width + 1) / 2));
  assert(src_height == ((dst_height + 1) / 2));

#ifdef HAS_SCALEROWUP2_BILINEAR_12_SSSE3
  if (TestCpuFlag(kCpuHasSSSE3)) {
    Scale2RowUp = ScaleRowUp2_Bilinear_12_Any_SSSE3;
  }
#endif

#ifdef HAS_SCALEROWUP2_BILINEAR_12_AVX2
  if (TestCpuFlag(kCpuHasAVX2)) {
    Scale2RowUp = ScaleRowUp2_Bilinear_12_Any_AVX2;
  }
#endif

#ifdef HAS_SCALEROWUP2_BILINEAR_12_NEON
  if (TestCpuFlag(kCpuHasNEON)) {
    Scale2RowUp = ScaleRowUp2_Bilinear_12_Any_NEON;
  }
#endif
#ifdef HAS_SCALEROWUP2_BILINEAR_16_RVV
  if (TestCpuFlag(kCpuHasRVV)) {
    Scale2RowUp = ScaleRowUp2_Bilinear_16_RVV;
  }
#endif
#ifdef HAS_SCALEROWUP2_BILINEAR_16_HVX
  if (TestCpuFlag(kCpuHasHVX)) {
    Scale2RowUp = ScaleRowUp2_Bilinear_16_HVX;
  }
#endif
#ifdef HAS_SCALEROWUP2_BILINEAR_16_WASMSIMD
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    Scale2RowUp = ScaleRowUp2_Bilinear_16_Any_WASMSIMD;
  }
#endif
#ifdef HAS_SCALEROWUP2_BILINEAR_16_LSX
  if (TestCpuFlag(kCpuHasLSX)) {
    Scale2RowUp = ScaleRowUp2_Bilinear_16_Any_LSX;
  }
#endif
#ifdef HAS_SCALEROWUP2_BILINEAR_16_LASX
  if (TestCpuFlag(kCpuHasLASX)) {
    Scale2RowUp = ScaleRowUp2_Bilinear_16_Any_LASX;
  }
#endif

  Scale2RowUp(src_ptr, 0, dst_ptr, 0, dst_width);
  dst_ptr += dst_stride;
  for (x = 0; x < src_height - 1; ++x) {
    Scale2RowUp(src_ptr, src_stride, dst_ptr, dst_stride, dst_width);
    src_ptr += src_stride;
    dst_ptr += 2 * dst_stride;
  }
  if (!(dst_height & 1)) {
    Scale2RowUp(src_ptr, 0, dst_ptr, 0, dst_width);
  }
}

static void ScalePlaneUp2_16_Linear(int src_width,
                                    int src_height,
                                    int dst_width,
                                    int dst_height,
                                    ptrdiff_t src_stride,
                                    ptrdiff_t dst_stride,
                                    const uint16_t* src_ptr,
                                    uint16_t* dst_ptr) {
  void (*ScaleRowUp)(const uint16_t* src_ptr, uint16_t* dst_ptr,
                     int dst_width) = ScaleRowUp2_Linear_16_Any_C;
  int i;

  (void)src_width;
  // This function can only scale up by 2 times horizontally.
  assert(src_width == ((dst_width + 1) / 2));

#ifdef HAS_SCALEROWUP2_LINEAR_16_SSE2
  if (TestCpuFlag(kCpuHasSSE2)) {
    ScaleRowUp = ScaleRowUp2_Linear_16_Any_SSE2;
  }
#endif

#ifdef HAS_SCALEROWUP2_LINEAR_16_AVX2
  if (TestCpuFlag(kCpuHasAVX2)) {
    ScaleRowUp = ScaleRowUp2_Linear_16_Any_AVX2;
  }
#endif

#ifdef HAS_SCALEROWUP2_LINEAR_16_NEON
  if (TestCpuFlag(kCpuHasNEON)) {
    ScaleRowUp = ScaleRowUp2_Linear_16_Any_NEON;
  }
#endif
#ifdef HAS_SCALEROWUP2_LINEAR_16_RVV
  if (TestCpuFlag(kCpuHasRVV)) {
    ScaleRowUp = ScaleRowUp2_Linear_16_RVV;
  }
#endif
#ifdef HAS_SCALEROWUP2_LINEAR_16_HVX
  if (TestCpuFlag(kCpuHasHVX)) {
    ScaleRowUp = ScaleRowUp2_Linear_16_HVX;
  }
#endif
#ifdef HAS_SCALEROWUP2_LINEAR_16_WASMSIMD
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    ScaleRowUp = ScaleRowUp2_Linear_16_Any_WASMSIMD;
  }
#endif
#ifdef HAS_SCALEROWUP2_LINEAR_16_LSX
  if (TestCpuFlag(kCpuHasLSX)) {
    ScaleRowUp = ScaleRowUp2_Linear_16_Any_LSX;
  }
#endif
#ifdef HAS_SCALEROWUP2_LINEAR_16_LASX
  if (TestCpuFlag(kCpuHasLASX)) {
    ScaleRowUp = ScaleRowUp2_Linear_16_Any_LASX;
  }
#endif

  if (dst_height == 1) {
    ScaleRowUp(src_ptr + ((src_height - 1) / 2) * src_stride, dst_ptr,
               dst_width);
  } else {
    uint32_t uy = (1 << 15) - 1;
    int dy = FixedDiv(src_height - 1, dst_height - 1);
    for (i = 0; i < dst_height; ++i) {
      int yi = uy >> 16;
      ScaleRowUp(src_ptr + yi * src_stride, dst_ptr, dst_width);
      dst_ptr += dst_stride;
      uy += dy;
    }
  }
}

static void ScalePlaneUp2_16_Bilinear(int src_width,
                                      int src_height,
                                      int dst_width,
                                      int dst_height,
                                      ptrdiff_t src_stride,
                                      ptrdiff_t dst_stride,
                                      const uint16_t* src_ptr,
                                      uint16_t* dst_ptr) {
  void (*Scale2RowUp)(const uint16_t* src_ptr, ptrdiff_t src_stride,
                      uint16_t* dst_ptr, ptrdiff_t dst_stride, int dst_width) =
      ScaleRowUp2_Bilinear_16_Any_C;
  int x;

  (void)src_width;
  // This function can only scale up by 2 times.
  assert(src_width == ((dst_width + 1) / 2));
  assert(src_height == ((dst_height + 1) / 2));

#ifdef HAS_SCALEROWUP2_BILINEAR_16_SSE2
  if (TestCpuFlag(kCpuHasSSE2)) {
    Scale2RowUp = ScaleRowUp2_Bilinear_16_Any_SSE2;
  }
#endif

#ifdef HAS_SCALEROWUP2_BILINEAR_16_AVX2
  if (TestCpuFlag(kCpuHasAVX2)) {
    Scale2RowUp = ScaleRowUp2_Bilinear_16_Any_AVX2;
  }
#endif

#ifdef HAS_SCALEROWUP2_BILINEAR_16_NEON
  if (TestCpuFlag(kCpuHasNEON)) {
    Scale2RowUp = ScaleRowUp2_Bilinear_16_Any_NEON;
  }
#endif
#ifdef HAS_SCALEROWUP2_BILINEAR_16_RVV
  if (TestCpuFlag(kCpuHasRVV)) {
    Scale2RowUp = ScaleRowUp2_Bilinear_16_RVV;
  }
#endif
#ifdef HAS_SCALEROWUP2_BILINEAR_16_HVX
  if (TestCpuFlag(kCpuHasHVX)) {
    Scale2RowUp = ScaleRowUp2_Bilinear_16_HVX;
  }
#endif
#ifdef HAS_SCALEROWUP2_BILINEAR_16_WASMSIMD
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    Scale2RowUp = ScaleRowUp2_Bilinear_16_Any_WASMSIMD;
  }
#endif
#ifdef HAS_SCALEROWUP2_BILINEAR_16_LSX
  if (TestCpuFlag(kCpuHasLSX)) {
    Scale2RowUp = ScaleRowUp2_Bilinear_16_Any_LSX;
  }
#endif
#ifdef HAS_SCALEROWUP2_BILINEAR_16_LASX
  if (TestCpuFlag(kCpuHasLASX)) {
    Scale2RowUp = ScaleRowUp2_Bilinear_16_Any_LASX;
  }
#endif

  Scale2RowUp(src_ptr, 0, dst_ptr, 0, dst_width);
  dst_ptr += dst_stride;
  for (x = 0; x < src_height - 1; ++x) {
    Scale2RowUp(src_ptr, src_stride, dst_ptr, dst_stride, dst_width);
    src_ptr += src_stride;
    dst_ptr += 2 * dst_stride;
  }
  if (!(dst_height & 1)) {
    Scale2RowUp(src_ptr, 0, dst_ptr, 0, dst_width);
  }
}

static int ScalePlaneBilinearUp_16_Depth(int src_width,
                                         int src_height,
                                         int dst_width,
                                         int dst_height,
                                         ptrdiff_t src_stride,
                                         ptrdiff_t dst_stride,
                                         const uint16_t* src_ptr,
                                         uint16_t* dst_ptr,
                                         enum FilterMode filtering,
                                         int depth) {
  assert(src_width > 0);
  assert(src_height > 0);
  assert(dst_width > 0);
  assert(dst_height > 0);

  int j;
  // Initial source x/y coordinate and step values as 16.16 fixed point.
  int x = 0;
  int y = 0;
  int dx = 0;
  int dy = 0;
  const uint32_t max_y = (uint32_t)(src_height - 1) << 16;
  void (*InterpolateRow)(uint16_t* dst_ptr, const uint16_t* src_ptr,
                         ptrdiff_t src_stride, int dst_width,
                         int source_y_fraction) = InterpolateRow_16_C;
  ScaleFilterCols_16Func ScaleFilterCols =
      filtering ? GetScaleFilterCols_16() : ScaleCols_16_C;
  ScaleSlope(src_width, src_height, dst_width, dst_height, filtering, &x, &y,
             &dx, &dy);
  assert(dy <= 65536);
  src_width = Abs(src_width);

#if defined(HAS_INTERPOLATEROW_16_AVX2)
  if (TestCpuFlag(kCpuHasAVX2)) {
    InterpolateRow = InterpolateRow_16_Any_AVX2;
    if (IS_ALIGNED(dst_width, 16)) {
      InterpolateRow = InterpolateRow_16_AVX2;
    }
  }
#endif
#if defined(HAS_INTERPOLATEROW_16_AVX512BW)
  if (TestCpuFlag(kCpuHasAVX512BW)) {
    InterpolateRow = InterpolateRow_16_AVX512BW;
  }
#endif
#if defined(HAS_INTERPOLATEROW_16_NEON)
  if (TestCpuFlag(kCpuHasNEON)) {
    InterpolateRow = InterpolateRow_16_Any_NEON;
    if (IS_ALIGNED(dst_width, 8)) {
      InterpolateRow = InterpolateRow_16_NEON;
    }
  }
#endif
#if defined(HAS_INTERPOLATEROW_16_SVE2)
  if (TestCpuFlag(kCpuHasSVE2)) {
    InterpolateRow = InterpolateRow_16_SVE2;
  }
#endif
// Avoid per-row SME/NEON streaming transitions when paired with NEON
// ScaleFilterCols_16 / DivideRow_16 / MultiplyRow_16.
#if defined(HAS_INTERPOLATEROW_16_HVX)
  if (TestCpuFlag(kCpuHasHVX)) {
    InterpolateRow = InterpolateRow_16_HVX;
  }
#endif
#if defined(HAS_INTERPOLATEROW_16_RVV)
  if (TestCpuFlag(kCpuHasRVV)) {
    InterpolateRow = InterpolateRow_16_RVV;
  }
#endif
#if defined(HAS_INTERPOLATEROW_16_WASMSIMD)
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    InterpolateRow = InterpolateRow_16_Any_WASMSIMD;
    if (IS_ALIGNED(dst_width, 8)) {
      InterpolateRow = InterpolateRow_16_WASMSIMD;
    }
  }
#endif
#if defined(HAS_INTERPOLATEROW_16_LSX)
  if (TestCpuFlag(kCpuHasLSX)) {
    InterpolateRow = InterpolateRow_16_Any_LSX;
    if (IS_ALIGNED(dst_width, 8)) {
      InterpolateRow = InterpolateRow_16_LSX;
    }
  }
#endif
#if defined(HAS_INTERPOLATEROW_16_LASX)
  if (TestCpuFlag(kCpuHasLASX)) {
    InterpolateRow = InterpolateRow_16_Any_LASX;
    if (IS_ALIGNED(dst_width, 16)) {
      InterpolateRow = InterpolateRow_16_LASX;
    }
  }
#endif

#if defined(HAS_SCALECOLS_16_AVX2)
  if (!filtering && TestCpuFlag(kCpuHasAVX2) && src_width < 32768) {
    ScaleFilterCols = ScaleCols_16_AVX2;
  }
#endif
#if defined(HAS_SCALECOLS_16_NEON)
  if (!filtering && TestCpuFlag(kCpuHasNEON) && src_width < 32768) {
    ScaleFilterCols = ScaleCols_16_NEON;
  }
#endif
#if defined(HAS_SCALECOLS_16_RVV)
  if (!filtering && TestCpuFlag(kCpuHasRVV) && src_width < 32768) {
    ScaleFilterCols = ScaleCols_16_RVV;
  }
#endif
#if defined(HAS_SCALECOLS_16_HVX)
  if (!filtering && TestCpuFlag(kCpuHasHVX) && src_width < 32768) {
    ScaleFilterCols = ScaleCols_16_HVX;
  }
#endif
#if defined(HAS_SCALECOLS_16_WASMSIMD)
  if (!filtering && TestCpuFlag(kCpuHasWASMSIMD) && src_width < 32768) {
    ScaleFilterCols = ScaleCols_16_WASMSIMD;
  }
#endif
#if defined(HAS_SCALECOLS_16_LSX)
  if (!filtering && TestCpuFlag(kCpuHasLSX) && src_width < 32768) {
    ScaleFilterCols = ScaleCols_16_LSX;
  }
#endif
#if defined(HAS_SCALECOLS_16_LASX)
  if (!filtering && TestCpuFlag(kCpuHasLASX) && src_width < 32768) {
    ScaleFilterCols = ScaleCols_16_LASX;
  }
#endif
  if (!filtering && src_width * 2 == dst_width && x < 0x8000) {
    ScaleFilterCols = ScaleColsUp2_16_C;
#if defined(HAS_SCALECOLSUP2_16_AVX2)
    if (TestCpuFlag(kCpuHasAVX2)) {
      ScaleFilterCols = ScaleColsUp2_16_AVX2;
    }
#endif
#if defined(HAS_SCALECOLSUP2_16_NEON)
    if (TestCpuFlag(kCpuHasNEON)) {
      ScaleFilterCols = ScaleColsUp2_16_NEON;
    }
#endif
#if defined(HAS_SCALECOLSUP2_16_RVV)
    if (TestCpuFlag(kCpuHasRVV)) {
      ScaleFilterCols = ScaleColsUp2_16_RVV;
    }
#endif
#if defined(HAS_SCALECOLSUP2_16_HVX)
    if (TestCpuFlag(kCpuHasHVX)) {
      ScaleFilterCols = ScaleColsUp2_16_HVX;
    }
#endif
#if defined(HAS_SCALECOLSUP2_16_WASMSIMD)
    if (TestCpuFlag(kCpuHasWASMSIMD)) {
      ScaleFilterCols = ScaleColsUp2_16_WASMSIMD;
    }
#endif
#if defined(HAS_SCALECOLSUP2_16_LSX)
    if (TestCpuFlag(kCpuHasLSX)) {
      ScaleFilterCols = ScaleColsUp2_16_LSX;
    }
#endif
#if defined(HAS_SCALECOLSUP2_16_LASX)
    if (TestCpuFlag(kCpuHasLASX)) {
      ScaleFilterCols = ScaleColsUp2_16_LASX;
    }
#endif
  }

  uint32_t uy = y;
  if (uy > max_y) {
    uy = max_y;
  }
  {
    int yi = uy >> 16;
    const uint16_t* src = src_ptr + yi * src_stride;

    // Allocate 2 rolling dst-width row buffers (plus src_tmp & dst_tmp when
    // depth < 16).
    const int row_size = (dst_width + 31) & ~31;
    const int src_tmp_stride = (depth < 16) ? ((src_width + 1 + 31) & ~31) : 0;
    const size_t total_words =
        (size_t)row_size * (depth < 16 ? 3 : 2) + (size_t)src_tmp_stride;
    align_buffer_64(row, total_words * sizeof(uint16_t));
    ptrdiff_t rowstride = row_size;
    int lasty = yi;
    uint16_t* rowptr = (uint16_t*)row;
    uint16_t* dst_tmp = (depth < 16) ? (rowptr + (ptrdiff_t)row_size * 2) : 0;
    uint16_t* src_tmp = (depth < 16) ? (dst_tmp + row_size) : 0;
    const int div_scale = 1 << depth;
    const int mul_scale = 1 << (16 - depth);
    DivideRow_16Func DivideRow =
        (depth < 16) ? GetDivideRow_16(src_width) : NULL;
    MultiplyRow_16Func MultiplyRow =
        (depth < 16) ? GetMultiplyRow_16(dst_width) : NULL;
    if (!row)
      return 1;

    if (depth < 16) {
      DivideRow(src, src_tmp, div_scale, src_width);
      src_tmp[src_width] = src_tmp[src_width - 1];
      ScaleFilterCols(rowptr, src_tmp, dst_width, x, dx);
    } else {
      ScaleFilterCols(rowptr, src, dst_width, x, dx);
    }
    if (src_height > 1) {
      src += src_stride;
    }
    if (depth < 16) {
      DivideRow(src, src_tmp, div_scale, src_width);
      src_tmp[src_width] = src_tmp[src_width - 1];
      ScaleFilterCols(rowptr + rowstride, src_tmp, dst_width, x, dx);
    } else {
      ScaleFilterCols(rowptr + rowstride, src, dst_width, x, dx);
    }
    if (src_height > 2) {
      src += src_stride;
    }

    // 2-row rolling buffer:
    // rowptr and (rowptr + rowstride) hold the scaled rows for yi and yi + 1.
    // Because dy <= 65536 (dy <= 1.0 in 16.16), yi advances in unit steps.
    // When yi != lasty:
    // 1. Scale the next source row into the older buffer (rowptr).
    // 2. Swap buffer pointers (rowptr += rowstride; rowstride = -rowstride;)
    //    so rowptr points to yi and (rowptr + rowstride) points to yi + 1.
    // 3. Advance src by 1 row if row yi + 2 exists ((uy + 65536) < max_y),
    //    otherwise clamp src at (src_height - 1) to avoid reading out of
    //    bounds.
    for (j = 0; j < dst_height; ++j) {
      if (uy > max_y) {
        uy = max_y;
      }
      yi = uy >> 16;
      if (yi != lasty) {
        if (depth < 16) {
          DivideRow(src, src_tmp, div_scale, src_width);
          src_tmp[src_width] = src_tmp[src_width - 1];
          ScaleFilterCols(rowptr, src_tmp, dst_width, x, dx);
        } else {
          ScaleFilterCols(rowptr, src, dst_width, x, dx);
        }
        rowptr += rowstride;
        rowstride = -rowstride;
        lasty = yi;
        if ((uy + 65536) < max_y) {
          src += src_stride;
        }
      }
      if (depth < 16) {
        if (filtering == kFilterLinear) {
          MultiplyRow(rowptr, dst_ptr, mul_scale, dst_width);
        } else {
          int yf = (uy >> 8) & 255;
          InterpolateRow(dst_tmp, rowptr, rowstride, dst_width, yf);
          MultiplyRow(dst_tmp, dst_ptr, mul_scale, dst_width);
        }
      } else {
        if (filtering == kFilterLinear) {
          InterpolateRow(dst_ptr, rowptr, 0, dst_width, 0);
        } else {
          int yf = (uy >> 8) & 255;
          InterpolateRow(dst_ptr, rowptr, rowstride, dst_width, yf);
        }
      }
      dst_ptr += dst_stride;
      uy += dy;
    }
    free_aligned_buffer_64(row);
  }
  return 0;
}

static int ScalePlaneBilinearUp_16(int src_width,
                                   int src_height,
                                   int dst_width,
                                   int dst_height,
                                   ptrdiff_t src_stride,
                                   ptrdiff_t dst_stride,
                                   const uint16_t* src_ptr,
                                   uint16_t* dst_ptr,
                                   enum FilterMode filtering) {
  return ScalePlaneBilinearUp_16_Depth(src_width, src_height, dst_width,
                                       dst_height, src_stride, dst_stride,
                                       src_ptr, dst_ptr, filtering, 16);
}

// Scale Plane to/from any dimensions, without interpolation.
// Fixed point math is used for performance: The upper 16 bits
// of x and dx is the integer part of the source position and
// the lower 16 bits are the fixed decimal part.

static void ScalePlaneSimple(int src_width,
                             int src_height,
                             int dst_width,
                             int dst_height,
                             ptrdiff_t src_stride,
                             ptrdiff_t dst_stride,
                             const uint8_t* src_ptr,
                             uint8_t* dst_ptr) {
  int i;
  void (*ScaleCols)(uint8_t* dst_ptr, const uint8_t* src_ptr, int dst_width,
                    int x, int dx) = ScaleCols_C;
  // Initial source x/y coordinate and step values as 16.16 fixed point.
  int x = 0;
  int y = 0;
  int dx = 0;
  int dy = 0;
  ScaleSlope(src_width, src_height, dst_width, dst_height, kFilterNone, &x, &y,
             &dx, &dy);
  src_width = Abs(src_width);

#if defined(HAS_SCALECOLS_AVX2)
  if (TestCpuFlag(kCpuHasAVX2) && src_width < 32768) {
    ScaleCols = ScaleCols_AVX2;
  }
#endif
#if defined(HAS_SCALECOLS_NEON)
  if (TestCpuFlag(kCpuHasNEON) && src_width < 32768) {
    ScaleCols = ScaleCols_NEON;
  }
#endif
#if defined(HAS_SCALECOLS_RVV)
  if (TestCpuFlag(kCpuHasRVV) && src_width < 32768) {
    ScaleCols = ScaleCols_RVV;
  }
#endif
#if defined(HAS_SCALECOLS_HVX)
  if (TestCpuFlag(kCpuHasHVX) && src_width < 32768) {
    ScaleCols = ScaleCols_HVX;
  }
#endif
#if defined(HAS_SCALECOLS_WASMSIMD)
  if (TestCpuFlag(kCpuHasWASMSIMD) && src_width < 32768) {
    ScaleCols = ScaleCols_WASMSIMD;
  }
#endif
#if defined(HAS_SCALECOLS_LSX)
  if (TestCpuFlag(kCpuHasLSX) && src_width < 32768) {
    ScaleCols = ScaleCols_LSX;
  }
#endif
#if defined(HAS_SCALECOLS_LASX)
  if (TestCpuFlag(kCpuHasLASX) && src_width < 32768) {
    ScaleCols = ScaleCols_LASX;
  }
#endif
  if (src_width * 2 == dst_width && x < 0x8000) {
    ScaleCols = ScaleColsUp2_C;
#if defined(HAS_SCALECOLSUP2_AVX2)
    if (TestCpuFlag(kCpuHasAVX2)) {
      ScaleCols = ScaleColsUp2_AVX2;
    }
#endif
#if defined(HAS_SCALECOLSUP2_NEON)
    if (TestCpuFlag(kCpuHasNEON)) {
      ScaleCols = ScaleColsUp2_NEON;
    }
#endif
#if defined(HAS_SCALECOLSUP2_RVV)
    if (TestCpuFlag(kCpuHasRVV)) {
      ScaleCols = ScaleColsUp2_RVV;
    }
#endif
#if defined(HAS_SCALECOLSUP2_HVX)
    if (TestCpuFlag(kCpuHasHVX)) {
      ScaleCols = ScaleColsUp2_HVX;
    }
#endif
#if defined(HAS_SCALECOLSUP2_WASMSIMD)
    if (TestCpuFlag(kCpuHasWASMSIMD)) {
      ScaleCols = ScaleColsUp2_WASMSIMD;
    }
#endif
#if defined(HAS_SCALECOLSUP2_LSX)
    if (TestCpuFlag(kCpuHasLSX)) {
      ScaleCols = ScaleColsUp2_LSX;
    }
#endif
#if defined(HAS_SCALECOLSUP2_LASX)
    if (TestCpuFlag(kCpuHasLASX)) {
      ScaleCols = ScaleColsUp2_LASX;
    }
#endif
  }

  uint32_t uy = y;
  for (i = 0; i < dst_height; ++i) {
    int yi = uy >> 16;
    ScaleCols(dst_ptr, src_ptr + yi * src_stride, dst_width, x, dx);
    dst_ptr += dst_stride;
    uy += dy;
  }
}

static void ScalePlaneSimple_16(int src_width,
                                int src_height,
                                int dst_width,
                                int dst_height,
                                ptrdiff_t src_stride,
                                ptrdiff_t dst_stride,
                                const uint16_t* src_ptr,
                                uint16_t* dst_ptr) {
  int i;
  void (*ScaleCols)(uint16_t* dst_ptr, const uint16_t* src_ptr, int dst_width,
                    int x, int dx) = ScaleCols_16_C;
  // Initial source x/y coordinate and step values as 16.16 fixed point.
  int x = 0;
  int y = 0;
  int dx = 0;
  int dy = 0;
  ScaleSlope(src_width, src_height, dst_width, dst_height, kFilterNone, &x, &y,
             &dx, &dy);
  src_width = Abs(src_width);

#if defined(HAS_SCALECOLS_16_AVX2)
  if (TestCpuFlag(kCpuHasAVX2) && src_width < 32768) {
    ScaleCols = ScaleCols_16_AVX2;
  }
#endif
#if defined(HAS_SCALECOLS_16_NEON)
  if (TestCpuFlag(kCpuHasNEON) && src_width < 32768) {
    ScaleCols = ScaleCols_16_NEON;
  }
#endif
#if defined(HAS_SCALECOLS_16_RVV)
  if (TestCpuFlag(kCpuHasRVV) && src_width < 32768) {
    ScaleCols = ScaleCols_16_RVV;
  }
#endif
#if defined(HAS_SCALECOLS_16_HVX)
  if (TestCpuFlag(kCpuHasHVX) && src_width < 32768) {
    ScaleCols = ScaleCols_16_HVX;
  }
#endif
#if defined(HAS_SCALECOLS_16_WASMSIMD)
  if (TestCpuFlag(kCpuHasWASMSIMD) && src_width < 32768) {
    ScaleCols = ScaleCols_16_WASMSIMD;
  }
#endif
#if defined(HAS_SCALECOLS_16_LSX)
  if (TestCpuFlag(kCpuHasLSX) && src_width < 32768) {
    ScaleCols = ScaleCols_16_LSX;
  }
#endif
#if defined(HAS_SCALECOLS_16_LASX)
  if (TestCpuFlag(kCpuHasLASX) && src_width < 32768) {
    ScaleCols = ScaleCols_16_LASX;
  }
#endif
  if (src_width * 2 == dst_width && x < 0x8000) {
    ScaleCols = ScaleColsUp2_16_C;
#if defined(HAS_SCALECOLSUP2_16_AVX2)
    if (TestCpuFlag(kCpuHasAVX2)) {
      ScaleCols = ScaleColsUp2_16_AVX2;
    }
#endif
#if defined(HAS_SCALECOLSUP2_16_NEON)
    if (TestCpuFlag(kCpuHasNEON)) {
      ScaleCols = ScaleColsUp2_16_NEON;
    }
#endif
#if defined(HAS_SCALECOLSUP2_16_RVV)
    if (TestCpuFlag(kCpuHasRVV)) {
      ScaleCols = ScaleColsUp2_16_RVV;
    }
#endif
#if defined(HAS_SCALECOLSUP2_16_HVX)
    if (TestCpuFlag(kCpuHasHVX)) {
      ScaleCols = ScaleColsUp2_16_HVX;
    }
#endif
#if defined(HAS_SCALECOLSUP2_16_WASMSIMD)
    if (TestCpuFlag(kCpuHasWASMSIMD)) {
      ScaleCols = ScaleColsUp2_16_WASMSIMD;
    }
#endif
#if defined(HAS_SCALECOLSUP2_16_LSX)
    if (TestCpuFlag(kCpuHasLSX)) {
      ScaleCols = ScaleColsUp2_16_LSX;
    }
#endif
#if defined(HAS_SCALECOLSUP2_16_LASX)
    if (TestCpuFlag(kCpuHasLASX)) {
      ScaleCols = ScaleColsUp2_16_LASX;
    }
#endif
  }

  uint32_t uy = y;
  for (i = 0; i < dst_height; ++i) {
    int yi = uy >> 16;
    ScaleCols(dst_ptr, src_ptr + yi * src_stride, dst_width, x, dx);
    dst_ptr += dst_stride;
    uy += dy;
  }
}

// Scale a plane.
// This function dispatches to a specialized scaler based on scale factor.
LIBYUV_API
int ScalePlane(const uint8_t* src,
               int src_stride,
               int src_width,
               int src_height,
               uint8_t* dst,
               int dst_stride,
               int dst_width,
               int dst_height,
               enum FilterMode filtering) {
  // Reject dimensions larger than 32768 (or smaller than -32768 for height).
  // This prevents FixedDiv signed integer overflows that can lead to division
  // by zero/overflow crashes (SIGFPE on x86) or incorrect step calculations.
  if (!src || src_width <= 0 || src_height == 0 || src_width > 32768 ||
      src_height < -32768 || src_height > 32768 || !dst || dst_width <= 0 ||
      dst_height <= 0) {
    return -1;
  }
  // Simplify filtering when possible.
  filtering = ScaleFilterReduce(src_width, src_height, dst_width, dst_height,
                                filtering);

  // Negative height means invert the image.
  if (src_height < 0) {
    src_height = -src_height;
    src = src + (src_height - 1) * (ptrdiff_t)src_stride;
    src_stride = -src_stride;
  }
  // Use specialized scales to improve performance for common resolutions.
  // For example, all the 1/2 scalings will use ScalePlaneDown2()
  if (dst_width == src_width && dst_height == src_height) {
    // Straight copy.
    CopyPlane(src, src_stride, dst, dst_stride, dst_width, dst_height);
    return 0;
  }
  if (dst_width == src_width && filtering != kFilterBox) {
    int dy = 0;
    int y = 0;
    // Check for 1 pixel and avoid FixedDiv overflow.
    if (dst_height == 1 && src_height >= 32768) {
      dy = 0;
      y = (filtering == kFilterLinear || filtering == kFilterNone)
              ? ((src_height / 2) << 16)
              : (((src_height / 2) << 16) - 32768);
    } else if (dst_height <= src_height) {
      // When scaling down, use the center 2 rows to filter.
      dy = FixedDiv(src_height, dst_height);
      y = CENTERSTART(dy, -32768);  // Subtract 0.5 (32768) to center filter.
    } else if (src_height > 1 && dst_height > 1) {
      // Point sampling uses centered source/destination stepping, matching
      // ScaleSlope. Bilinear scaling maps the source endpoints.
      if (filtering == kFilterNone) {
        dy = FixedDiv(src_height, dst_height);
        y = CENTERSTART(dy, 0);
      } else {
        // When scaling up, last row of destination uses the last 2 source rows.
        dy = FixedDiv1(src_height, dst_height);
      }
    }
    // Arbitrary scale vertically, but unscaled horizontally.
    ScalePlaneVertical(src_height, dst_width, dst_height, src_stride,
                       dst_stride, src, dst, 0, y, dy, /*bpp=*/1, filtering);
    return 0;
  }
  if (dst_width <= Abs(src_width) && dst_height <= src_height) {
    // Scale down.
    if (4 * dst_width == 3 * src_width && 4 * dst_height == 3 * src_height) {
      // optimized, 3/4
      ScalePlaneDown34(src_width, src_height, dst_width, dst_height, src_stride,
                       dst_stride, src, dst, filtering);
      return 0;
    }
    if (2 * dst_width == src_width && 2 * dst_height == src_height) {
      // optimized, 1/2
      ScalePlaneDown2(src_width, src_height, dst_width, dst_height, src_stride,
                      dst_stride, src, dst, filtering);
      return 0;
    }
    // 3/8 rounded up for odd sized chroma height.
    if (8 * dst_width == 3 * src_width && 8 * dst_height == 3 * src_height) {
      // optimized, 3/8
      ScalePlaneDown38(src_width, src_height, dst_width, dst_height, src_stride,
                       dst_stride, src, dst, filtering);
      return 0;
    }
    if (4 * dst_width == src_width && 4 * dst_height == src_height &&
        (filtering == kFilterBox || filtering == kFilterNone)) {
      // optimized, 1/4
      ScalePlaneDown4(src_width, src_height, dst_width, dst_height, src_stride,
                      dst_stride, src, dst, filtering);
      return 0;
    }
  }
  if (filtering == kFilterBox && dst_height * 2 < src_height) {
    return ScalePlaneBox(src_width, src_height, dst_width, dst_height,
                         src_stride, dst_stride, src, dst);
  }
  if ((dst_width + 1) / 2 == src_width && filtering == kFilterLinear) {
    ScalePlaneUp2_Linear(src_width, src_height, dst_width, dst_height,
                         src_stride, dst_stride, src, dst);
    return 0;
  }
  if ((dst_height + 1) / 2 == src_height && (dst_width + 1) / 2 == src_width &&
      (filtering == kFilterBilinear || filtering == kFilterBox)) {
    ScalePlaneUp2_Bilinear(src_width, src_height, dst_width, dst_height,
                           src_stride, dst_stride, src, dst);
    return 0;
  }
  if (filtering && dst_height > src_height) {
    return ScalePlaneBilinearUp(src_width, src_height, dst_width, dst_height,
                                src_stride, dst_stride, src, dst, filtering);
  }
  if (filtering) {
    return ScalePlaneBilinearDown(src_width, src_height, dst_width, dst_height,
                                  src_stride, dst_stride, src, dst, filtering);
  }
  ScalePlaneSimple(src_width, src_height, dst_width, dst_height, src_stride,
                   dst_stride, src, dst);
  return 0;
}

LIBYUV_API
int ScalePlane_16(const uint16_t* src,
                  int src_stride,
                  int src_width,
                  int src_height,
                  uint16_t* dst,
                  int dst_stride,
                  int dst_width,
                  int dst_height,
                  enum FilterMode filtering) {
  // Reject dimensions larger than 32768 (or smaller than -32768 for height).
  // This prevents FixedDiv signed integer overflows that can lead to division
  // by zero/overflow crashes (SIGFPE on x86) or incorrect step calculations.
  if (!src || src_width <= 0 || src_height == 0 || src_width > 32768 ||
      src_height < -32768 || src_height > 32768 || !dst || dst_width <= 0 ||
      dst_height <= 0) {
    return -1;
  }
  // Simplify filtering when possible.
  filtering = ScaleFilterReduce(src_width, src_height, dst_width, dst_height,
                                filtering);

  // Negative height means invert the image.
  if (src_height < 0) {
    src_height = -src_height;
    src = src + (src_height - 1) * (ptrdiff_t)src_stride;
    src_stride = -src_stride;
  }
  // Use specialized scales to improve performance for common resolutions.
  // For example, all the 1/2 scalings will use ScalePlaneDown2()
  if (dst_width == src_width && dst_height == src_height) {
    // Straight copy.
    CopyPlane_16(src, src_stride, dst, dst_stride, dst_width, dst_height);
    return 0;
  }
  if (dst_width == src_width && filtering != kFilterBox) {
    int dy = 0;
    int y = 0;
    // Check for 1 pixel and avoid FixedDiv overflow.
    if (dst_height == 1 && src_height >= 32768) {
      dy = 0;
      y = (filtering == kFilterLinear || filtering == kFilterNone)
              ? ((src_height / 2) << 16)
              : (((src_height / 2) << 16) - 32768);
    } else if (dst_height <= src_height) {
      // When scaling down, use the center 2 rows to filter.
      dy = FixedDiv(src_height, dst_height);
      y = CENTERSTART(dy, -32768);  // Subtract 0.5 (32768) to center filter.
    } else if (src_height > 1 && dst_height > 1) {
      // Point sampling uses centered source/destination stepping, matching
      // ScaleSlope. Bilinear scaling maps the source endpoints.
      if (filtering == kFilterNone) {
        dy = FixedDiv(src_height, dst_height);
        y = CENTERSTART(dy, 0);
      } else {
        // When scaling up, last row of destination uses the last 2 source rows.
        dy = FixedDiv1(src_height, dst_height);
      }
    }
    // Arbitrary scale vertically, but unscaled horizontally.
    ScalePlaneVertical_16(src_height, dst_width, dst_height, src_stride,
                          dst_stride, src, dst, 0, y, dy, /*bpp=*/1, filtering);
    return 0;
  }
  if (dst_width <= Abs(src_width) && dst_height <= src_height) {
    // Scale down.
    if (4 * dst_width == 3 * src_width && 4 * dst_height == 3 * src_height) {
      // optimized, 3/4
      ScalePlaneDown34_16(src_width, src_height, dst_width, dst_height,
                          src_stride, dst_stride, src, dst, filtering);
      return 0;
    }
    if (2 * dst_width == src_width && 2 * dst_height == src_height) {
      // optimized, 1/2
      ScalePlaneDown2_16(src_width, src_height, dst_width, dst_height,
                         src_stride, dst_stride, src, dst, filtering);
      return 0;
    }
    // 3/8 rounded up for odd sized chroma height.
    if (8 * dst_width == 3 * src_width && 8 * dst_height == 3 * src_height) {
      // optimized, 3/8
      ScalePlaneDown38_16(src_width, src_height, dst_width, dst_height,
                          src_stride, dst_stride, src, dst, filtering);
      return 0;
    }
    if (4 * dst_width == src_width && 4 * dst_height == src_height &&
        (filtering == kFilterBox || filtering == kFilterNone)) {
      // optimized, 1/4
      ScalePlaneDown4_16(src_width, src_height, dst_width, dst_height,
                         src_stride, dst_stride, src, dst, filtering);
      return 0;
    }
  }
  if (filtering == kFilterBox && dst_height * 2 < src_height) {
    return ScalePlaneBox_16(src_width, src_height, dst_width, dst_height,
                            src_stride, dst_stride, src, dst);
  }
  if ((dst_width + 1) / 2 == src_width && filtering == kFilterLinear) {
    ScalePlaneUp2_16_Linear(src_width, src_height, dst_width, dst_height,
                            src_stride, dst_stride, src, dst);
    return 0;
  }
  if ((dst_height + 1) / 2 == src_height && (dst_width + 1) / 2 == src_width &&
      (filtering == kFilterBilinear || filtering == kFilterBox)) {
    ScalePlaneUp2_16_Bilinear(src_width, src_height, dst_width, dst_height,
                              src_stride, dst_stride, src, dst);
    return 0;
  }
  if (filtering && dst_height > src_height) {
    return ScalePlaneBilinearUp_16(src_width, src_height, dst_width, dst_height,
                                   src_stride, dst_stride, src, dst, filtering);
  }
  if (filtering) {
    return ScalePlaneBilinearDown_16(src_width, src_height, dst_width,
                                     dst_height, src_stride, dst_stride, src,
                                     dst, filtering);
  }
  ScalePlaneSimple_16(src_width, src_height, dst_width, dst_height, src_stride,
                      dst_stride, src, dst);
  return 0;
}

LIBYUV_API
int ScalePlane_12(const uint16_t* src,
                  int src_stride,
                  int src_width,
                  int src_height,
                  uint16_t* dst,
                  int dst_stride,
                  int dst_width,
                  int dst_height,
                  enum FilterMode filtering) {
  // Reject dimensions larger than 32768 (or smaller than -32768 for height).
  // This prevents FixedDiv signed integer overflows that can lead to division
  // by zero/overflow crashes (SIGFPE on x86) or incorrect step calculations.
  if (!src || src_width <= 0 || src_height == 0 || src_width > 32768 ||
      src_height < -32768 || src_height > 32768 || !dst || dst_width <= 0 ||
      dst_height <= 0) {
    return -1;
  }
  // Simplify filtering when possible.
  filtering = ScaleFilterReduce(src_width, src_height, dst_width, dst_height,
                                filtering);

  // Negative height means invert the image.
  if (src_height < 0) {
    src_height = -src_height;
    src = src + (src_height - 1) * (ptrdiff_t)src_stride;
    src_stride = -src_stride;
  }

  if ((dst_width + 1) / 2 == src_width && filtering == kFilterLinear) {
    ScalePlaneUp2_12_Linear(src_width, src_height, dst_width, dst_height,
                            src_stride, dst_stride, src, dst);
    return 0;
  }
  if ((dst_height + 1) / 2 == src_height && (dst_width + 1) / 2 == src_width &&
      (filtering == kFilterBilinear || filtering == kFilterBox)) {
    ScalePlaneUp2_12_Bilinear(src_width, src_height, dst_width, dst_height,
                              src_stride, dst_stride, src, dst);
    return 0;
  }

  return ScalePlane_16(src, src_stride, src_width, src_height, dst, dst_stride,
                       dst_width, dst_height, filtering);
}

// Scale an I420 image.
// This function in turn calls a scaling function for each plane.

LIBYUV_API
int I420Scale(const uint8_t* src_y,
              int src_stride_y,
              const uint8_t* src_u,
              int src_stride_u,
              const uint8_t* src_v,
              int src_stride_v,
              int src_width,
              int src_height,
              uint8_t* dst_y,
              int dst_stride_y,
              uint8_t* dst_u,
              int dst_stride_u,
              uint8_t* dst_v,
              int dst_stride_v,
              int dst_width,
              int dst_height,
              enum FilterMode filtering) {
  int r;

  if (!src_y || !src_u || !src_v || src_width <= 0 || src_height == 0 ||
      src_height == INT_MIN || !dst_y || !dst_u || !dst_v || dst_width <= 0 ||
      dst_height <= 0) {
    return -1;
  }
  int src_halfwidth = SUBSAMPLE(src_width, 1, 1);
  int src_halfheight = SUBSAMPLE(src_height, 1, 1);
  int dst_halfwidth = SUBSAMPLE(dst_width, 1, 1);
  int dst_halfheight = SUBSAMPLE(dst_height, 1, 1);

  r = ScalePlane(src_y, src_stride_y, src_width, src_height, dst_y,
                 dst_stride_y, dst_width, dst_height, filtering);
  if (r != 0) {
    return r;
  }
  r = ScalePlane(src_u, src_stride_u, src_halfwidth, src_halfheight, dst_u,
                 dst_stride_u, dst_halfwidth, dst_halfheight, filtering);
  if (r != 0) {
    return r;
  }
  r = ScalePlane(src_v, src_stride_v, src_halfwidth, src_halfheight, dst_v,
                 dst_stride_v, dst_halfwidth, dst_halfheight, filtering);
  return r;
}

LIBYUV_API
int I420Scale_16(const uint16_t* src_y,
                 int src_stride_y,
                 const uint16_t* src_u,
                 int src_stride_u,
                 const uint16_t* src_v,
                 int src_stride_v,
                 int src_width,
                 int src_height,
                 uint16_t* dst_y,
                 int dst_stride_y,
                 uint16_t* dst_u,
                 int dst_stride_u,
                 uint16_t* dst_v,
                 int dst_stride_v,
                 int dst_width,
                 int dst_height,
                 enum FilterMode filtering) {
  int r;

  if (!src_y || !src_u || !src_v || src_width <= 0 || src_height == 0 ||
      src_height == INT_MIN || !dst_y || !dst_u || !dst_v || dst_width <= 0 ||
      dst_height <= 0) {
    return -1;
  }
  int src_halfwidth = SUBSAMPLE(src_width, 1, 1);
  int src_halfheight = SUBSAMPLE(src_height, 1, 1);
  int dst_halfwidth = SUBSAMPLE(dst_width, 1, 1);
  int dst_halfheight = SUBSAMPLE(dst_height, 1, 1);

  r = ScalePlane_16(src_y, src_stride_y, src_width, src_height, dst_y,
                    dst_stride_y, dst_width, dst_height, filtering);
  if (r != 0) {
    return r;
  }
  r = ScalePlane_16(src_u, src_stride_u, src_halfwidth, src_halfheight, dst_u,
                    dst_stride_u, dst_halfwidth, dst_halfheight, filtering);
  if (r != 0) {
    return r;
  }
  r = ScalePlane_16(src_v, src_stride_v, src_halfwidth, src_halfheight, dst_v,
                    dst_stride_v, dst_halfwidth, dst_halfheight, filtering);
  return r;
}

LIBYUV_API
int I420Scale_12(const uint16_t* src_y,
                 int src_stride_y,
                 const uint16_t* src_u,
                 int src_stride_u,
                 const uint16_t* src_v,
                 int src_stride_v,
                 int src_width,
                 int src_height,
                 uint16_t* dst_y,
                 int dst_stride_y,
                 uint16_t* dst_u,
                 int dst_stride_u,
                 uint16_t* dst_v,
                 int dst_stride_v,
                 int dst_width,
                 int dst_height,
                 enum FilterMode filtering) {
  int r;

  if (!src_y || !src_u || !src_v || src_width <= 0 || src_height == 0 ||
      src_height == INT_MIN || !dst_y || !dst_u || !dst_v || dst_width <= 0 ||
      dst_height <= 0) {
    return -1;
  }
  int src_halfwidth = SUBSAMPLE(src_width, 1, 1);
  int src_halfheight = SUBSAMPLE(src_height, 1, 1);
  int dst_halfwidth = SUBSAMPLE(dst_width, 1, 1);
  int dst_halfheight = SUBSAMPLE(dst_height, 1, 1);

  r = ScalePlane_12(src_y, src_stride_y, src_width, src_height, dst_y,
                    dst_stride_y, dst_width, dst_height, filtering);
  if (r != 0) {
    return r;
  }
  r = ScalePlane_12(src_u, src_stride_u, src_halfwidth, src_halfheight, dst_u,
                    dst_stride_u, dst_halfwidth, dst_halfheight, filtering);
  if (r != 0) {
    return r;
  }
  r = ScalePlane_12(src_v, src_stride_v, src_halfwidth, src_halfheight, dst_v,
                    dst_stride_v, dst_halfwidth, dst_halfheight, filtering);
  return r;
}

// Scale an I444 image.
// This function in turn calls a scaling function for each plane.

LIBYUV_API
int I444Scale(const uint8_t* src_y,
              int src_stride_y,
              const uint8_t* src_u,
              int src_stride_u,
              const uint8_t* src_v,
              int src_stride_v,
              int src_width,
              int src_height,
              uint8_t* dst_y,
              int dst_stride_y,
              uint8_t* dst_u,
              int dst_stride_u,
              uint8_t* dst_v,
              int dst_stride_v,
              int dst_width,
              int dst_height,
              enum FilterMode filtering) {
  int r;

  if (!src_y || !src_u || !src_v || src_width <= 0 || src_height == 0 ||
      src_height == INT_MIN || !dst_y || !dst_u || !dst_v || dst_width <= 0 ||
      dst_height <= 0) {
    return -1;
  }

  r = ScalePlane(src_y, src_stride_y, src_width, src_height, dst_y,
                 dst_stride_y, dst_width, dst_height, filtering);
  if (r != 0) {
    return r;
  }
  r = ScalePlane(src_u, src_stride_u, src_width, src_height, dst_u,
                 dst_stride_u, dst_width, dst_height, filtering);
  if (r != 0) {
    return r;
  }
  r = ScalePlane(src_v, src_stride_v, src_width, src_height, dst_v,
                 dst_stride_v, dst_width, dst_height, filtering);
  return r;
}

LIBYUV_API
int I444Scale_16(const uint16_t* src_y,
                 int src_stride_y,
                 const uint16_t* src_u,
                 int src_stride_u,
                 const uint16_t* src_v,
                 int src_stride_v,
                 int src_width,
                 int src_height,
                 uint16_t* dst_y,
                 int dst_stride_y,
                 uint16_t* dst_u,
                 int dst_stride_u,
                 uint16_t* dst_v,
                 int dst_stride_v,
                 int dst_width,
                 int dst_height,
                 enum FilterMode filtering) {
  int r;

  if (!src_y || !src_u || !src_v || src_width <= 0 || src_height == 0 ||
      src_height == INT_MIN || !dst_y || !dst_u || !dst_v || dst_width <= 0 ||
      dst_height <= 0) {
    return -1;
  }

  r = ScalePlane_16(src_y, src_stride_y, src_width, src_height, dst_y,
                    dst_stride_y, dst_width, dst_height, filtering);
  if (r != 0) {
    return r;
  }
  r = ScalePlane_16(src_u, src_stride_u, src_width, src_height, dst_u,
                    dst_stride_u, dst_width, dst_height, filtering);
  if (r != 0) {
    return r;
  }
  r = ScalePlane_16(src_v, src_stride_v, src_width, src_height, dst_v,
                    dst_stride_v, dst_width, dst_height, filtering);
  return r;
}

LIBYUV_API
int I444Scale_12(const uint16_t* src_y,
                 int src_stride_y,
                 const uint16_t* src_u,
                 int src_stride_u,
                 const uint16_t* src_v,
                 int src_stride_v,
                 int src_width,
                 int src_height,
                 uint16_t* dst_y,
                 int dst_stride_y,
                 uint16_t* dst_u,
                 int dst_stride_u,
                 uint16_t* dst_v,
                 int dst_stride_v,
                 int dst_width,
                 int dst_height,
                 enum FilterMode filtering) {
  int r;

  if (!src_y || !src_u || !src_v || src_width <= 0 || src_height == 0 ||
      src_height == INT_MIN || !dst_y || !dst_u || !dst_v || dst_width <= 0 ||
      dst_height <= 0) {
    return -1;
  }

  r = ScalePlane_12(src_y, src_stride_y, src_width, src_height, dst_y,
                    dst_stride_y, dst_width, dst_height, filtering);
  if (r != 0) {
    return r;
  }
  r = ScalePlane_12(src_u, src_stride_u, src_width, src_height, dst_u,
                    dst_stride_u, dst_width, dst_height, filtering);
  if (r != 0) {
    return r;
  }
  r = ScalePlane_12(src_v, src_stride_v, src_width, src_height, dst_v,
                    dst_stride_v, dst_width, dst_height, filtering);
  return r;
}

// Scale an I422 image.
// This function in turn calls a scaling function for each plane.

LIBYUV_API
int I422Scale(const uint8_t* src_y,
              int src_stride_y,
              const uint8_t* src_u,
              int src_stride_u,
              const uint8_t* src_v,
              int src_stride_v,
              int src_width,
              int src_height,
              uint8_t* dst_y,
              int dst_stride_y,
              uint8_t* dst_u,
              int dst_stride_u,
              uint8_t* dst_v,
              int dst_stride_v,
              int dst_width,
              int dst_height,
              enum FilterMode filtering) {
  int r;

  if (!src_y || !src_u || !src_v || src_width <= 0 || src_height == 0 ||
      src_height == INT_MIN || !dst_y || !dst_u || !dst_v || dst_width <= 0 ||
      dst_height <= 0) {
    return -1;
  }
  int src_halfwidth = SUBSAMPLE(src_width, 1, 1);
  int dst_halfwidth = SUBSAMPLE(dst_width, 1, 1);

  r = ScalePlane(src_y, src_stride_y, src_width, src_height, dst_y,
                 dst_stride_y, dst_width, dst_height, filtering);
  if (r != 0) {
    return r;
  }
  r = ScalePlane(src_u, src_stride_u, src_halfwidth, src_height, dst_u,
                 dst_stride_u, dst_halfwidth, dst_height, filtering);
  if (r != 0) {
    return r;
  }
  r = ScalePlane(src_v, src_stride_v, src_halfwidth, src_height, dst_v,
                 dst_stride_v, dst_halfwidth, dst_height, filtering);
  return r;
}

LIBYUV_API
int I422Scale_16(const uint16_t* src_y,
                 int src_stride_y,
                 const uint16_t* src_u,
                 int src_stride_u,
                 const uint16_t* src_v,
                 int src_stride_v,
                 int src_width,
                 int src_height,
                 uint16_t* dst_y,
                 int dst_stride_y,
                 uint16_t* dst_u,
                 int dst_stride_u,
                 uint16_t* dst_v,
                 int dst_stride_v,
                 int dst_width,
                 int dst_height,
                 enum FilterMode filtering) {
  int r;

  if (!src_y || !src_u || !src_v || src_width <= 0 || src_height == 0 ||
      src_height == INT_MIN || !dst_y || !dst_u || !dst_v || dst_width <= 0 ||
      dst_height <= 0) {
    return -1;
  }
  int src_halfwidth = SUBSAMPLE(src_width, 1, 1);
  int dst_halfwidth = SUBSAMPLE(dst_width, 1, 1);

  r = ScalePlane_16(src_y, src_stride_y, src_width, src_height, dst_y,
                    dst_stride_y, dst_width, dst_height, filtering);
  if (r != 0) {
    return r;
  }
  r = ScalePlane_16(src_u, src_stride_u, src_halfwidth, src_height, dst_u,
                    dst_stride_u, dst_halfwidth, dst_height, filtering);
  if (r != 0) {
    return r;
  }
  r = ScalePlane_16(src_v, src_stride_v, src_halfwidth, src_height, dst_v,
                    dst_stride_v, dst_halfwidth, dst_height, filtering);
  return r;
}

LIBYUV_API
int I422Scale_12(const uint16_t* src_y,
                 int src_stride_y,
                 const uint16_t* src_u,
                 int src_stride_u,
                 const uint16_t* src_v,
                 int src_stride_v,
                 int src_width,
                 int src_height,
                 uint16_t* dst_y,
                 int dst_stride_y,
                 uint16_t* dst_u,
                 int dst_stride_u,
                 uint16_t* dst_v,
                 int dst_stride_v,
                 int dst_width,
                 int dst_height,
                 enum FilterMode filtering) {
  int r;

  if (!src_y || !src_u || !src_v || src_width <= 0 || src_height == 0 ||
      src_height == INT_MIN || !dst_y || !dst_u || !dst_v || dst_width <= 0 ||
      dst_height <= 0) {
    return -1;
  }
  int src_halfwidth = SUBSAMPLE(src_width, 1, 1);
  int dst_halfwidth = SUBSAMPLE(dst_width, 1, 1);

  r = ScalePlane_12(src_y, src_stride_y, src_width, src_height, dst_y,
                    dst_stride_y, dst_width, dst_height, filtering);
  if (r != 0) {
    return r;
  }
  r = ScalePlane_12(src_u, src_stride_u, src_halfwidth, src_height, dst_u,
                    dst_stride_u, dst_halfwidth, dst_height, filtering);
  if (r != 0) {
    return r;
  }
  r = ScalePlane_12(src_v, src_stride_v, src_halfwidth, src_height, dst_v,
                    dst_stride_v, dst_halfwidth, dst_height, filtering);
  return r;
}

// Scale NV12 / NV16 / NV24.  subsample_x/y are 1 to half that axis, else 0.

static int NVScale(const uint8_t* src_y,
                   int src_stride_y,
                   const uint8_t* src_uv,
                   int src_stride_uv,
                   int src_width,
                   int src_height,
                   uint8_t* dst_y,
                   int dst_stride_y,
                   uint8_t* dst_uv,
                   int dst_stride_uv,
                   int dst_width,
                   int dst_height,
                   enum FilterMode filtering,
                   int subsample_x,
                   int subsample_y) {
  int r;
  int src_uv_width;
  int src_uv_height;
  int dst_uv_width;
  int dst_uv_height;

  if (!src_y || !src_uv || src_width <= 0 || src_width > 32768 ||
      src_height == 0 || src_height < -32768 || src_height > 32768 || !dst_y ||
      !dst_uv || dst_width <= 0 || dst_height <= 0) {
    return -1;
  }
  src_uv_width = SUBSAMPLE(src_width, subsample_x, subsample_x);
  src_uv_height = SUBSAMPLE(src_height, subsample_y, subsample_y);
  dst_uv_width = SUBSAMPLE(dst_width, subsample_x, subsample_x);
  dst_uv_height = SUBSAMPLE(dst_height, subsample_y, subsample_y);

  r = ScalePlane(src_y, src_stride_y, src_width, src_height, dst_y,
                 dst_stride_y, dst_width, dst_height, filtering);
  if (r != 0) {
    return r;
  }
  r = UVScale(src_uv, src_stride_uv, src_uv_width, src_uv_height, dst_uv,
              dst_stride_uv, dst_uv_width, dst_uv_height, filtering);
  return r;
}

// Scale P010 / P210 / P410.  subsample_x/y are 1 to half that axis, else 0.
// Samples are 10-bit in the MSBs.  Use row-wise L1 conversion for Down2,
// Down4 Box, general Box, and all UV paths (via UVScale_16_Depth) to avoid
// full-frame temporary plane allocations.

static int PxxxScale(const uint16_t* src_y,
                     int src_stride_y,
                     const uint16_t* src_uv,
                     int src_stride_uv,
                     int src_width,
                     int src_height,
                     uint16_t* dst_y,
                     int dst_stride_y,
                     uint16_t* dst_uv,
                     int dst_stride_uv,
                     int dst_width,
                     int dst_height,
                     enum FilterMode filtering,
                     int subsample_x,
                     int subsample_y) {
  int r;
  int src_uv_width;
  int src_uv_height;
  int dst_uv_width;
  int dst_uv_height;
  enum FilterMode filtering_y;

  if (!src_y || !src_uv || src_width <= 0 || src_width > 32768 ||
      src_height == 0 || src_height < -32768 || src_height > 32768 || !dst_y ||
      !dst_uv || dst_width <= 0 || dst_height <= 0) {
    return -1;
  }
  // ConvertToLSBPlane_16 inverts dst, not src.  Point both planes at the last
  // row so Y and UV scaling see a top-down image.
  if (src_height < 0) {
    const int abs_height = -src_height;
    const int src_uv_h = SUBSAMPLE(abs_height, subsample_y, subsample_y);
    src_y = src_y + (ptrdiff_t)(abs_height - 1) * src_stride_y;
    src_stride_y = -src_stride_y;
    src_uv = src_uv + (ptrdiff_t)(src_uv_h - 1) * src_stride_uv;
    src_stride_uv = -src_stride_uv;
    src_height = abs_height;
  }

  src_uv_width = SUBSAMPLE(src_width, subsample_x, subsample_x);
  src_uv_height = SUBSAMPLE(src_height, subsample_y, subsample_y);
  dst_uv_width = SUBSAMPLE(dst_width, subsample_x, subsample_x);
  dst_uv_height = SUBSAMPLE(dst_height, subsample_y, subsample_y);
  filtering_y = ScaleFilterReduce(src_width, src_height, dst_width, dst_height,
                                  filtering);

  if ((src_width == dst_width && src_height == dst_height) ||
      filtering_y == kFilterNone) {
    r = ScalePlane_16(src_y, src_stride_y, src_width, src_height, dst_y,
                      dst_stride_y, dst_width, dst_height, filtering_y);
  } else if (2 * dst_width == src_width && 2 * dst_height == src_height) {
    r = ScalePlaneDown2_16_Depth(src_width, src_height, dst_width, dst_height,
                                 src_stride_y, dst_stride_y, src_y, dst_y,
                                 filtering_y, 10);
  } else if (4 * dst_width == src_width && 4 * dst_height == src_height &&
             filtering_y == kFilterBox) {
    r = ScalePlaneDown4Box_16_Depth(src_width, src_height, dst_width,
                                    dst_height, src_stride_y, dst_stride_y,
                                    src_y, dst_y, 10);
  } else if (filtering_y == kFilterBox && dst_height * 2 < src_height) {
    r = ScalePlaneBox_16_Depth(src_width, src_height, dst_width, dst_height,
                               src_stride_y, dst_stride_y, src_y, dst_y, 10);
  } else if (dst_width != src_width &&
             !(4 * dst_width == 3 * src_width &&
               4 * dst_height == 3 * src_height) &&
             !(8 * dst_width == 3 * src_width &&
               8 * dst_height == 3 * src_height) &&
             !((dst_width + 1) / 2 == src_width &&
               filtering_y == kFilterLinear) &&
             !((dst_height + 1) / 2 == src_height &&
               (dst_width + 1) / 2 == src_width &&
               (filtering_y == kFilterBilinear || filtering_y == kFilterBox))) {
    if (dst_height > src_height) {
      r = ScalePlaneBilinearUp_16_Depth(src_width, src_height, dst_width,
                                        dst_height, src_stride_y, dst_stride_y,
                                        src_y, dst_y, filtering_y, 10);
    } else {
      r = ScalePlaneBilinearDown_16_Depth(
          src_width, src_height, dst_width, dst_height, src_stride_y,
          dst_stride_y, src_y, dst_y, filtering_y, 10);
    }
  } else {
    size_t src_y_plane;
    size_t src_y_bytes;
    if ((size_t)src_width > SIZE_MAX / (size_t)src_height) {
      return -1;
    }
    src_y_plane = (size_t)src_width * (size_t)src_height;
    if (src_y_plane > SIZE_MAX / sizeof(uint16_t)) {
      return 1;
    }
    src_y_bytes = src_y_plane * sizeof(uint16_t);
    align_buffer_64(src_y_lsb, src_y_bytes);
    if (!src_y_lsb) {
      return 1;
    }
    ConvertToLSBPlane_16(src_y, src_stride_y, (uint16_t*)src_y_lsb, src_width,
                         src_width, src_height, 10);
    r = ScalePlane_16((uint16_t*)src_y_lsb, src_width, src_width, src_height,
                      dst_y, dst_stride_y, dst_width, dst_height, filtering);
    if (r == 0) {
      ConvertToMSBPlane_16(dst_y, dst_stride_y, dst_y, dst_stride_y, dst_width,
                           dst_height, 10);
    }
    free_aligned_buffer_64(src_y_lsb);
  }
  if (r != 0) {
    return r;
  }

  return UVScale_16_Depth(src_uv, src_stride_uv, src_uv_width, src_uv_height,
                          dst_uv, dst_stride_uv, dst_uv_width, dst_uv_height,
                          filtering, 10);
}

LIBYUV_API
int NV12Scale(const uint8_t* src_y,
              int src_stride_y,
              const uint8_t* src_uv,
              int src_stride_uv,
              int src_width,
              int src_height,
              uint8_t* dst_y,
              int dst_stride_y,
              uint8_t* dst_uv,
              int dst_stride_uv,
              int dst_width,
              int dst_height,
              enum FilterMode filtering) {
  return NVScale(src_y, src_stride_y, src_uv, src_stride_uv, src_width,
                 src_height, dst_y, dst_stride_y, dst_uv, dst_stride_uv,
                 dst_width, dst_height, filtering, 1, 1);
}

LIBYUV_API
int NV16Scale(const uint8_t* src_y,
              int src_stride_y,
              const uint8_t* src_uv,
              int src_stride_uv,
              int src_width,
              int src_height,
              uint8_t* dst_y,
              int dst_stride_y,
              uint8_t* dst_uv,
              int dst_stride_uv,
              int dst_width,
              int dst_height,
              enum FilterMode filtering) {
  return NVScale(src_y, src_stride_y, src_uv, src_stride_uv, src_width,
                 src_height, dst_y, dst_stride_y, dst_uv, dst_stride_uv,
                 dst_width, dst_height, filtering, 1, 0);
}

LIBYUV_API
int NV24Scale(const uint8_t* src_y,
              int src_stride_y,
              const uint8_t* src_uv,
              int src_stride_uv,
              int src_width,
              int src_height,
              uint8_t* dst_y,
              int dst_stride_y,
              uint8_t* dst_uv,
              int dst_stride_uv,
              int dst_width,
              int dst_height,
              enum FilterMode filtering) {
  return NVScale(src_y, src_stride_y, src_uv, src_stride_uv, src_width,
                 src_height, dst_y, dst_stride_y, dst_uv, dst_stride_uv,
                 dst_width, dst_height, filtering, 0, 0);
}

LIBYUV_API
int P010Scale(const uint16_t* src_y,
              int src_stride_y,
              const uint16_t* src_uv,
              int src_stride_uv,
              int src_width,
              int src_height,
              uint16_t* dst_y,
              int dst_stride_y,
              uint16_t* dst_uv,
              int dst_stride_uv,
              int dst_width,
              int dst_height,
              enum FilterMode filtering) {
  return PxxxScale(src_y, src_stride_y, src_uv, src_stride_uv, src_width,
                   src_height, dst_y, dst_stride_y, dst_uv, dst_stride_uv,
                   dst_width, dst_height, filtering, 1, 1);
}

LIBYUV_API
int P210Scale(const uint16_t* src_y,
              int src_stride_y,
              const uint16_t* src_uv,
              int src_stride_uv,
              int src_width,
              int src_height,
              uint16_t* dst_y,
              int dst_stride_y,
              uint16_t* dst_uv,
              int dst_stride_uv,
              int dst_width,
              int dst_height,
              enum FilterMode filtering) {
  return PxxxScale(src_y, src_stride_y, src_uv, src_stride_uv, src_width,
                   src_height, dst_y, dst_stride_y, dst_uv, dst_stride_uv,
                   dst_width, dst_height, filtering, 1, 0);
}

LIBYUV_API
int P410Scale(const uint16_t* src_y,
              int src_stride_y,
              const uint16_t* src_uv,
              int src_stride_uv,
              int src_width,
              int src_height,
              uint16_t* dst_y,
              int dst_stride_y,
              uint16_t* dst_uv,
              int dst_stride_uv,
              int dst_width,
              int dst_height,
              enum FilterMode filtering) {
  return PxxxScale(src_y, src_stride_y, src_uv, src_stride_uv, src_width,
                   src_height, dst_y, dst_stride_y, dst_uv, dst_stride_uv,
                   dst_width, dst_height, filtering, 0, 0);
}

// Deprecated api
LIBYUV_API
int Scale(const uint8_t* src_y,
          const uint8_t* src_u,
          const uint8_t* src_v,
          int src_stride_y,
          int src_stride_u,
          int src_stride_v,
          int src_width,
          int src_height,
          uint8_t* dst_y,
          uint8_t* dst_u,
          uint8_t* dst_v,
          int dst_stride_y,
          int dst_stride_u,
          int dst_stride_v,
          int dst_width,
          int dst_height,
          int interpolate) {
  return I420Scale(src_y, src_stride_y, src_u, src_stride_u, src_v,
                   src_stride_v, src_width, src_height, dst_y, dst_stride_y,
                   dst_u, dst_stride_u, dst_v, dst_stride_v, dst_width,
                   dst_height, interpolate ? kFilterBox : kFilterNone);
}

#ifdef __cplusplus
}  // extern "C"
}  // namespace libyuv
#endif
