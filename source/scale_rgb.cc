/*
 *  Copyright 2022 The LibYuv Project Authors. All rights reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS. All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#include "libyuv/scale.h" /* For FilterMode */

#include <assert.h>
#include <limits.h>
#include <stddef.h>
#include <stdint.h>

#if defined(LIBYUV_OPENMP) && defined(_OPENMP)
#include <omp.h>
#endif

#include "libyuv/cpu_id.h"
#include "libyuv/planar_functions.h"
#include "libyuv/row.h"
#include "libyuv/scale_rgb.h"
#include "libyuv/scale_row.h"

LIBYUV_OPTIMIZE_SIZE_BEGIN

#ifdef __cplusplus
namespace libyuv {
extern "C" {
#endif

// Default OpenMP pixel threshold so small frames avoid thread-pool overhead.
#ifndef LIBYUV_OPENMP_MIN_PIXELS
#define LIBYUV_OPENMP_MIN_PIXELS 65536
#endif

// L1-friendly horizontal chunk sizes for zero-malloc 3-step RGB<->ARGB scaling.
// kChunkDst is a multiple of 32 so interior chunks avoid _Any_ tail wrappers.
#define kRGBChunkDst 512
#define kRGBChunkSrc 1024
#define kRGBChunkPad 32
// Max dst pixels in ScaleRGBBilinearUp's 2-row rolling RGB24 stack buffer
// (2048 * 3 * 2 = 12 KB, covering up to 1080p in one strip and staying within
// -Wframe-larger-than limits).
#define kRGBUpStripDst 2048

typedef void (*RGB24ToARGBRowFunc)(const uint8_t* src_rgb,
                                   uint8_t* dst_argb,
                                   int width);
typedef void (*ARGBToRGB24RowFunc)(const uint8_t* src_argb,
                                   uint8_t* dst_rgb,
                                   int width);
typedef void (*InterpolateRowFunc)(uint8_t* dst_ptr,
                                   const uint8_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   int width_bytes,
                                   int source_y_fraction);
typedef void (*ScaleARGBColsFunc)(uint8_t* dst_argb,
                                  const uint8_t* src_argb,
                                  int dst_width,
                                  int x,
                                  int dx);
typedef void (*ScaleARGBRowDown2Func)(const uint8_t* src_argb,
                                      ptrdiff_t src_stride,
                                      uint8_t* dst_argb,
                                      int dst_width);
typedef void (*ScaleARGBRowDownEvenFunc)(const uint8_t* src_argb,
                                         ptrdiff_t src_stride,
                                         int src_step,
                                         uint8_t* dst_argb,
                                         int dst_width);

// Avoid per-chunk NEON/SME streaming transitions inside tiled RGB loops.
static RGB24ToARGBRowFunc GetRGB24ToARGBRowNoSME(int width) {
  RGB24ToARGBRowFunc RGB24ToARGBRow = RGB24ToARGBRow_C;
#if defined(HAS_RGB24TOARGBROW_SSSE3)
  if (TestCpuFlag(kCpuHasSSSE3)) {
    RGB24ToARGBRow = RGB24ToARGBRow_Any_SSSE3;
    if (IS_ALIGNED(width, 16)) {
      RGB24ToARGBRow = RGB24ToARGBRow_SSSE3;
    }
  }
#endif
#if defined(HAS_RGB24TOARGBROW_AVX2)
  if (TestCpuFlag(kCpuHasAVX2)) {
    RGB24ToARGBRow = RGB24ToARGBRow_Any_AVX2;
    if (IS_ALIGNED(width, 32)) {
      RGB24ToARGBRow = RGB24ToARGBRow_AVX2;
    }
  }
#endif
#if defined(HAS_RGB24TOARGBROW_AVX512BW)
  if (TestCpuFlag(kCpuHasAVX512BW)) {
    RGB24ToARGBRow = RGB24ToARGBRow_AVX512BW;
  }
#endif
#if defined(HAS_RGB24TOARGBROW_NEON)
  if (TestCpuFlag(kCpuHasNEON)) {
    RGB24ToARGBRow = RGB24ToARGBRow_Any_NEON;
    if (IS_ALIGNED(width, 8)) {
      RGB24ToARGBRow = RGB24ToARGBRow_NEON;
    }
  }
#endif
#if defined(HAS_RGB24TOARGBROW_SVE2)
  if (TestCpuFlag(kCpuHasSVE2)) {
    RGB24ToARGBRow = RGB24ToARGBRow_SVE2;
  }
#endif
#if defined(HAS_RGB24TOARGBROW_LSX)
  if (TestCpuFlag(kCpuHasLSX)) {
    RGB24ToARGBRow = RGB24ToARGBRow_Any_LSX;
    if (IS_ALIGNED(width, 16)) {
      RGB24ToARGBRow = RGB24ToARGBRow_LSX;
    }
  }
#endif
#if defined(HAS_RGB24TOARGBROW_LASX)
  if (TestCpuFlag(kCpuHasLASX)) {
    RGB24ToARGBRow = RGB24ToARGBRow_Any_LASX;
    if (IS_ALIGNED(width, 32)) {
      RGB24ToARGBRow = RGB24ToARGBRow_LASX;
    }
  }
#endif
#if defined(HAS_RGB24TOARGBROW_RVV)
  if (TestCpuFlag(kCpuHasRVV)) {
    RGB24ToARGBRow = RGB24ToARGBRow_RVV;
  }
#endif
#if defined(HAS_RGB24TOARGBROW_HVX)
  if (TestCpuFlag(kCpuHasHVX)) {
    RGB24ToARGBRow = RGB24ToARGBRow_HVX;
  }
#endif
#if defined(HAS_RGB24TOARGBROW_WASMSIMD)
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    RGB24ToARGBRow = RGB24ToARGBRow_Any_WASMSIMD;
    if (IS_ALIGNED(width, 16)) {
      RGB24ToARGBRow = RGB24ToARGBRow_WASMSIMD;
    }
  }
#endif
#if defined(HAS_RGB24TOARGBROW_RELAXEDSIMD)
  if (TestCpuFlag(kCpuHasRELAXEDSIMD)) {
    RGB24ToARGBRow = RGB24ToARGBRow_Any_RELAXEDSIMD;
    if (IS_ALIGNED(width, 16)) {
      RGB24ToARGBRow = RGB24ToARGBRow_RELAXEDSIMD;
    }
  }
#endif
  (void)width;
  return RGB24ToARGBRow;
}

static RGB24ToARGBRowFunc GetRGB24ToARGBRow(int width) {
  RGB24ToARGBRowFunc RGB24ToARGBRow = GetRGB24ToARGBRowNoSME(width);
#if defined(HAS_RGB24TOARGBROW_SME)
  if (TestCpuFlag(kCpuHasSME)) {
    RGB24ToARGBRow = RGB24ToARGBRow_SME;
  }
#endif
  return RGB24ToARGBRow;
}

static ARGBToRGB24RowFunc GetARGBToRGB24RowNoSME(int width) {
  ARGBToRGB24RowFunc ARGBToRGB24Row = ARGBToRGB24Row_C;
#if defined(HAS_ARGBTORGB24ROW_SSSE3)
  if (TestCpuFlag(kCpuHasSSSE3)) {
    ARGBToRGB24Row = ARGBToRGB24Row_Any_SSSE3;
    if (IS_ALIGNED(width, 16)) {
      ARGBToRGB24Row = ARGBToRGB24Row_SSSE3;
    }
  }
#endif
#if defined(HAS_ARGBTORGB24ROW_AVX2)
  if (TestCpuFlag(kCpuHasAVX2)) {
    ARGBToRGB24Row = ARGBToRGB24Row_Any_AVX2;
    if (IS_ALIGNED(width, 32)) {
      ARGBToRGB24Row = ARGBToRGB24Row_AVX2;
    }
  }
#endif
#if defined(HAS_ARGBTORGB24ROW_AVX512BW)
  if (TestCpuFlag(kCpuHasAVX512BW)) {
    ARGBToRGB24Row = ARGBToRGB24Row_AVX512BW;
  }
#endif
#if defined(HAS_ARGBTORGB24ROW_NEON)
  if (TestCpuFlag(kCpuHasNEON)) {
    ARGBToRGB24Row = ARGBToRGB24Row_Any_NEON;
    if (IS_ALIGNED(width, 16)) {
      ARGBToRGB24Row = ARGBToRGB24Row_NEON;
    }
  }
#endif
#if defined(HAS_ARGBTORGB24ROW_SVE2)
  if (TestCpuFlag(kCpuHasSVE2)) {
    ARGBToRGB24Row = ARGBToRGB24Row_SVE2;
  }
#endif
#if defined(HAS_ARGBTORGB24ROW_LSX)
  if (TestCpuFlag(kCpuHasLSX)) {
    ARGBToRGB24Row = ARGBToRGB24Row_Any_LSX;
    if (IS_ALIGNED(width, 16)) {
      ARGBToRGB24Row = ARGBToRGB24Row_LSX;
    }
  }
#endif
#if defined(HAS_ARGBTORGB24ROW_LASX)
  if (TestCpuFlag(kCpuHasLASX)) {
    ARGBToRGB24Row = ARGBToRGB24Row_Any_LASX;
    if (IS_ALIGNED(width, 32)) {
      ARGBToRGB24Row = ARGBToRGB24Row_LASX;
    }
  }
#endif
#if defined(HAS_ARGBTORGB24ROW_RVV)
  if (TestCpuFlag(kCpuHasRVV)) {
    ARGBToRGB24Row = ARGBToRGB24Row_RVV;
  }
#endif
#if defined(HAS_ARGBTORGB24ROW_HVX)
  if (TestCpuFlag(kCpuHasHVX)) {
    ARGBToRGB24Row = ARGBToRGB24Row_HVX;
  }
#endif
#if defined(HAS_ARGBTORGB24ROW_WASMSIMD)
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    ARGBToRGB24Row = ARGBToRGB24Row_Any_WASMSIMD;
    if (IS_ALIGNED(width, 16)) {
      ARGBToRGB24Row = ARGBToRGB24Row_WASMSIMD;
    }
  }
#endif
#if defined(HAS_ARGBTORGB24ROW_RELAXEDSIMD)
  if (TestCpuFlag(kCpuHasRELAXEDSIMD)) {
    ARGBToRGB24Row = ARGBToRGB24Row_Any_RELAXEDSIMD;
    if (IS_ALIGNED(width, 16)) {
      ARGBToRGB24Row = ARGBToRGB24Row_RELAXEDSIMD;
    }
  }
#endif
  (void)width;
  return ARGBToRGB24Row;
}

static ARGBToRGB24RowFunc GetARGBToRGB24Row(int width) {
  ARGBToRGB24RowFunc ARGBToRGB24Row = GetARGBToRGB24RowNoSME(width);
#if defined(HAS_ARGBTORGB24ROW_SME)
  if (TestCpuFlag(kCpuHasSME)) {
    ARGBToRGB24Row = ARGBToRGB24Row_SME;
  }
#endif
  return ARGBToRGB24Row;
}

static InterpolateRowFunc GetInterpolateRow(int width_bytes) {
  InterpolateRowFunc InterpolateRow = InterpolateRow_C;
#if defined(HAS_INTERPOLATEROW_AVX2)
  if (TestCpuFlag(kCpuHasAVX2)) {
    InterpolateRow = InterpolateRow_Any_AVX2;
    if (IS_ALIGNED(width_bytes, 32)) {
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
    if (IS_ALIGNED(width_bytes, 16)) {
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
    if (IS_ALIGNED(width_bytes, 16)) {
      InterpolateRow = InterpolateRow_LSX;
    }
  }
#endif
#if defined(HAS_INTERPOLATEROW_LASX)
  if (TestCpuFlag(kCpuHasLASX)) {
    InterpolateRow = InterpolateRow_Any_LASX;
    if (IS_ALIGNED(width_bytes, 32)) {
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
    if (IS_ALIGNED(width_bytes, 16)) {
      InterpolateRow = InterpolateRow_WASMSIMD;
    }
  }
#endif
  (void)width_bytes;
  return InterpolateRow;
}

static ScaleARGBColsFunc GetScaleARGBCols(int dst_width,
                                          int x,
                                          int dx,
                                          int filtering) {
  ScaleARGBColsFunc ScaleARGBCols =
      filtering ? ScaleARGBFilterCols_C : ScaleARGBCols_C;
#if defined(HAS_SCALEARGBFILTERCOLS_AVX2)
  if (filtering && TestCpuFlag(kCpuHasAVX2)) {
    ScaleARGBCols = ScaleARGBFilterCols_AVX2;
  }
#endif
#if defined(HAS_SCALEARGBFILTERCOLS_AVX512BW)
  if (filtering && TestCpuFlag(kCpuHasAVX512BW)) {
    ScaleARGBCols = ScaleARGBFilterCols_AVX512BW;
  }
#endif
#if defined(HAS_SCALEARGBFILTERCOLS_NEON)
  if (filtering && TestCpuFlag(kCpuHasNEON)) {
    ScaleARGBCols = ScaleARGBFilterCols_NEON;
  }
#endif
#if defined(HAS_SCALEARGBFILTERCOLS_LSX)
  if (filtering && TestCpuFlag(kCpuHasLSX)) {
    ScaleARGBCols = ScaleARGBFilterCols_LSX;
  }
#endif
#if defined(HAS_SCALEARGBFILTERCOLS_LASX)
  if (filtering && TestCpuFlag(kCpuHasLASX)) {
    ScaleARGBCols = ScaleARGBFilterCols_LASX;
  }
#endif
#if defined(HAS_SCALEARGBFILTERCOLS_RVV)
  if (filtering && TestCpuFlag(kCpuHasRVV)) {
    ScaleARGBCols = ScaleARGBFilterCols_RVV;
  }
#endif
#if defined(HAS_SCALEARGBFILTERCOLS_HVX)
  if (filtering && TestCpuFlag(kCpuHasHVX)) {
    ScaleARGBCols = ScaleARGBFilterCols_HVX;
  }
#endif
#if defined(HAS_SCALEARGBFILTERCOLS_WASMSIMD)
  if (filtering && TestCpuFlag(kCpuHasWASMSIMD)) {
    ScaleARGBCols = ScaleARGBFilterCols_WASMSIMD;
  }
#endif
#if defined(HAS_SCALEARGBCOLS_AVX2)
  if (!filtering && TestCpuFlag(kCpuHasAVX2)) {
    ScaleARGBCols = ScaleARGBCols_AVX2;
  }
#endif
#if defined(HAS_SCALEARGBCOLS_NEON)
  if (!filtering && TestCpuFlag(kCpuHasNEON)) {
    ScaleARGBCols = ScaleARGBCols_Any_NEON;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleARGBCols = ScaleARGBCols_NEON;
    }
  }
#endif
#if defined(HAS_SCALEARGBCOLS_LSX)
  if (!filtering && TestCpuFlag(kCpuHasLSX)) {
    ScaleARGBCols = ScaleARGBCols_Any_LSX;
    if (IS_ALIGNED(dst_width, 4)) {
      ScaleARGBCols = ScaleARGBCols_LSX;
    }
  }
#endif
#if defined(HAS_SCALEARGBCOLS_LASX)
  if (!filtering && TestCpuFlag(kCpuHasLASX)) {
    ScaleARGBCols = ScaleARGBCols_Any_LASX;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleARGBCols = ScaleARGBCols_LASX;
    }
  }
#endif
#if defined(HAS_SCALEARGBCOLS_WASMSIMD)
  if (!filtering && TestCpuFlag(kCpuHasWASMSIMD)) {
    ScaleARGBCols = ScaleARGBCols_Any_WASMSIMD;
    if (IS_ALIGNED(dst_width, 4)) {
      ScaleARGBCols = ScaleARGBCols_WASMSIMD;
    }
  }
#endif
#if defined(HAS_SCALEARGBCOLS_RVV)
  if (!filtering && TestCpuFlag(kCpuHasRVV)) {
    ScaleARGBCols = ScaleARGBCols_RVV;
  }
#endif
#if defined(HAS_SCALEARGBCOLS_HVX)
  if (!filtering && TestCpuFlag(kCpuHasHVX)) {
    ScaleARGBCols = ScaleARGBCols_HVX;
  }
#endif
  if (!filtering && dx == 0x8000 && x < 0x8000) {
    ScaleARGBCols = ScaleARGBColsUp2_C;
#if defined(HAS_SCALEARGBCOLSUP2_AVX2)
    if (TestCpuFlag(kCpuHasAVX2)) {
      ScaleARGBCols = ScaleARGBColsUp2_AVX2;
    }
#endif
#if defined(HAS_SCALEARGBCOLSUP2_NEON)
    if (TestCpuFlag(kCpuHasNEON)) {
      ScaleARGBCols = ScaleARGBColsUp2_NEON;
    }
#endif
#if defined(HAS_SCALEARGBCOLSUP2_RVV)
    if (TestCpuFlag(kCpuHasRVV)) {
      ScaleARGBCols = ScaleARGBColsUp2_RVV;
    }
#endif
#if defined(HAS_SCALEARGBCOLSUP2_HVX)
    if (TestCpuFlag(kCpuHasHVX)) {
      ScaleARGBCols = ScaleARGBColsUp2_HVX;
    }
#endif
#if defined(HAS_SCALEARGBCOLSUP2_WASMSIMD)
    if (TestCpuFlag(kCpuHasWASMSIMD)) {
      ScaleARGBCols = ScaleARGBColsUp2_WASMSIMD;
    }
#endif
#if defined(HAS_SCALEARGBCOLSUP2_LSX)
    if (TestCpuFlag(kCpuHasLSX)) {
      ScaleARGBCols = ScaleARGBColsUp2_LSX;
    }
#endif
#if defined(HAS_SCALEARGBCOLSUP2_LASX)
    if (TestCpuFlag(kCpuHasLASX)) {
      ScaleARGBCols = ScaleARGBColsUp2_LASX;
    }
#endif
  }
  (void)dst_width;
  (void)x;
  (void)dx;
  return ScaleARGBCols;
}

static ScaleARGBRowDown2Func GetScaleARGBRowDown2(int dst_width,
                                                  enum FilterMode filtering) {
  ScaleARGBRowDown2Func ScaleARGBRowDown2 =
      filtering == kFilterNone ? ScaleARGBRowDown2_C : ScaleARGBRowDown2Box_C;
#if defined(HAS_SCALEARGBROWDOWN2_AVX2)
  if (TestCpuFlag(kCpuHasAVX2)) {
    ScaleARGBRowDown2 = filtering == kFilterNone
                            ? ScaleARGBRowDown2_Any_AVX2
                            : ScaleARGBRowDown2Box_Any_AVX2;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleARGBRowDown2 = filtering == kFilterNone ? ScaleARGBRowDown2_AVX2
                                                   : ScaleARGBRowDown2Box_AVX2;
    }
  }
#endif
#if defined(HAS_SCALEARGBROWDOWN2_AVX512BW)
  if (TestCpuFlag(kCpuHasAVX512BW)) {
    ScaleARGBRowDown2 = filtering == kFilterNone
                            ? ScaleARGBRowDown2_AVX512BW
                            : ScaleARGBRowDown2Box_AVX512BW;
  }
#endif
#if defined(HAS_SCALEARGBROWDOWN2_NEON)
  if (TestCpuFlag(kCpuHasNEON)) {
    ScaleARGBRowDown2 = filtering == kFilterNone
                            ? ScaleARGBRowDown2_Any_NEON
                            : ScaleARGBRowDown2Box_Any_NEON;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleARGBRowDown2 = filtering == kFilterNone ? ScaleARGBRowDown2_NEON
                                                   : ScaleARGBRowDown2Box_NEON;
    }
  }
#endif
#if defined(HAS_SCALEARGBROWDOWN2_SME)
  if (TestCpuFlag(kCpuHasSME)) {
    ScaleARGBRowDown2 = filtering == kFilterNone ? ScaleARGBRowDown2_SME
                                                 : ScaleARGBRowDown2Box_SME;
  }
#endif
#if defined(HAS_SCALEARGBROWDOWN2_LSX)
  if (TestCpuFlag(kCpuHasLSX)) {
    ScaleARGBRowDown2 = filtering == kFilterNone ? ScaleARGBRowDown2_Any_LSX
                                                 : ScaleARGBRowDown2Box_Any_LSX;
    if (IS_ALIGNED(dst_width, 4)) {
      ScaleARGBRowDown2 = filtering == kFilterNone ? ScaleARGBRowDown2_LSX
                                                   : ScaleARGBRowDown2Box_LSX;
    }
  }
#endif
#if defined(HAS_SCALEARGBROWDOWN2_LASX)
  if (TestCpuFlag(kCpuHasLASX)) {
    ScaleARGBRowDown2 = filtering == kFilterNone
                            ? ScaleARGBRowDown2_Any_LASX
                            : ScaleARGBRowDown2Box_Any_LASX;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleARGBRowDown2 = filtering == kFilterNone ? ScaleARGBRowDown2_LASX
                                                   : ScaleARGBRowDown2Box_LASX;
    }
  }
#endif
#if defined(HAS_SCALEARGBROWDOWN2_RVV) && defined(HAS_SCALEARGBROWDOWN2BOX_RVV)
  if (TestCpuFlag(kCpuHasRVV)) {
    ScaleARGBRowDown2 = filtering == kFilterNone ? ScaleARGBRowDown2_RVV
                                                 : ScaleARGBRowDown2Box_RVV;
  }
#endif
#if defined(HAS_SCALEARGBROWDOWN2_WASMSIMD)
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    ScaleARGBRowDown2 = filtering == kFilterNone
                            ? ScaleARGBRowDown2_Any_WASMSIMD
                            : ScaleARGBRowDown2Box_Any_WASMSIMD;
    if (IS_ALIGNED(dst_width, 4)) {
      ScaleARGBRowDown2 = filtering == kFilterNone
                              ? ScaleARGBRowDown2_WASMSIMD
                              : ScaleARGBRowDown2Box_WASMSIMD;
    }
  }
#endif
#if defined(HAS_SCALEARGBROWDOWN2_HVX)
  if (TestCpuFlag(kCpuHasHVX)) {
    ScaleARGBRowDown2 = filtering == kFilterNone ? ScaleARGBRowDown2_HVX
                                                 : ScaleARGBRowDown2Box_HVX;
  }
#endif
  (void)dst_width;
  return ScaleARGBRowDown2;
}

static ScaleARGBRowDownEvenFunc GetScaleARGBRowDownEven(
    int dst_width,
    enum FilterMode filtering) {
  ScaleARGBRowDownEvenFunc ScaleARGBRowDownEven =
      filtering ? ScaleARGBRowDownEvenBox_C : ScaleARGBRowDownEven_C;
#if defined(HAS_SCALEARGBROWDOWNEVEN_AVX2)
  if (TestCpuFlag(kCpuHasAVX2)) {
    ScaleARGBRowDownEven = filtering ? ScaleARGBRowDownEvenBox_Any_AVX2
                                     : ScaleARGBRowDownEven_Any_AVX2;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleARGBRowDownEven =
          filtering ? ScaleARGBRowDownEvenBox_AVX2 : ScaleARGBRowDownEven_AVX2;
    }
  }
#endif
#if defined(HAS_SCALEARGBROWDOWNEVEN_NEON)
  if (TestCpuFlag(kCpuHasNEON)) {
    ScaleARGBRowDownEven = filtering ? ScaleARGBRowDownEvenBox_Any_NEON
                                     : ScaleARGBRowDownEven_Any_NEON;
    if (IS_ALIGNED(dst_width, 4)) {
      ScaleARGBRowDownEven =
          filtering ? ScaleARGBRowDownEvenBox_NEON : ScaleARGBRowDownEven_NEON;
    }
  }
#endif
#if defined(HAS_SCALEARGBROWDOWNEVEN_LSX)
  if (TestCpuFlag(kCpuHasLSX)) {
    ScaleARGBRowDownEven = filtering ? ScaleARGBRowDownEvenBox_Any_LSX
                                     : ScaleARGBRowDownEven_Any_LSX;
    if (IS_ALIGNED(dst_width, 4)) {
      ScaleARGBRowDownEven =
          filtering ? ScaleARGBRowDownEvenBox_LSX : ScaleARGBRowDownEven_LSX;
    }
  }
#endif
#if defined(HAS_SCALEARGBROWDOWNEVEN_LASX)
  if (TestCpuFlag(kCpuHasLASX)) {
    ScaleARGBRowDownEven = filtering ? ScaleARGBRowDownEvenBox_Any_LASX
                                     : ScaleARGBRowDownEven_Any_LASX;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleARGBRowDownEven =
          filtering ? ScaleARGBRowDownEvenBox_LASX : ScaleARGBRowDownEven_LASX;
    }
  }
#endif
#if defined(HAS_SCALEARGBROWDOWNEVENBOX_RVV)
  if (filtering && TestCpuFlag(kCpuHasRVV)) {
    ScaleARGBRowDownEven = ScaleARGBRowDownEvenBox_RVV;
  }
#endif
#if defined(HAS_SCALEARGBROWDOWNEVEN_RVV)
  if (!filtering && TestCpuFlag(kCpuHasRVV)) {
    ScaleARGBRowDownEven = ScaleARGBRowDownEven_RVV;
  }
#endif
#if defined(HAS_SCALEARGBROWDOWNEVEN_HVX)
  if (TestCpuFlag(kCpuHasHVX)) {
    ScaleARGBRowDownEven =
        filtering ? ScaleARGBRowDownEvenBox_HVX : ScaleARGBRowDownEven_HVX;
  }
#endif
#if defined(HAS_SCALEARGBROWDOWNEVEN_WASMSIMD)
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    ScaleARGBRowDownEven = filtering ? ScaleARGBRowDownEvenBox_Any_WASMSIMD
                                     : ScaleARGBRowDownEven_Any_WASMSIMD;
    if (IS_ALIGNED(dst_width, 4)) {
      ScaleARGBRowDownEven = filtering ? ScaleARGBRowDownEvenBox_WASMSIMD
                                       : ScaleARGBRowDownEven_WASMSIMD;
    }
  }
#endif
  (void)dst_width;
  return ScaleARGBRowDownEven;
}

static inline int ComputeHorizChunkDst(int dx, int extra_x) {
  int chunk_dst = kRGBChunkDst;
  if (dx > 0x10000) {
    int max_w = (int)((((int64_t)(kRGBChunkSrc - extra_x - 2) << 16) / dx) + 1);
    if (max_w < 1) {
      chunk_dst = 1;
    } else if (max_w < chunk_dst) {
      // Align down to 32 when possible so interior chunks avoid _Any_ wrappers.
      chunk_dst = (max_w >= 32) ? (max_w & ~31) : max_w;
    }
  }
  return chunk_dst;
}

// Convert a single chunk of src_rgb pixels to ARGB, padding up to a multiple of
// 32 pixels on interior chunks to avoid _Any_ tail wrappers when valid.
static inline void ConvertRGBChunkToARGB(
    const uint8_t* src_rgb_row,
    int sx0,
    int sw,
    int src_width,
    uint8_t* dst_argb,
    RGB24ToARGBRowFunc RGB24ToARGBRow,
    RGB24ToARGBRowFunc RGB24ToARGBRow_Any) {
  int aligned_sw = (sw + 31) & ~31;
  if (sx0 + aligned_sw <= src_width) {
    RGB24ToARGBRow(src_rgb_row + (ptrdiff_t)sx0 * 3, dst_argb, aligned_sw);
  } else {
    RGB24ToARGBRow_Any(src_rgb_row + (ptrdiff_t)sx0 * 3, dst_argb, sw);
  }
}

// 3-step horizontal scaling of one RGB24 row segment [0, dst_width):
//   1. RGB24 -> ARGB (stack chunk buffer)
//   2. ScaleARGBCols / ScaleARGBFilterCols (stack chunk buffer)
//   3. ARGB -> RGB24 (directly into dst_rgb)
// When yf != 0, first interpolates vertically between src_rgb and
// src_rgb + src_stride directly on the RGB24 chunk bytes via InterpolateRow.
static inline void ScaleRGBRow3Step(uint8_t* dst_rgb,
                                    const uint8_t* src_rgb,
                                    ptrdiff_t src_stride,
                                    int src_width,
                                    int dst_width,
                                    int64_t x_start,
                                    int dx,
                                    int yf,
                                    int extra_x,
                                    int chunk_dst,
                                    uint8_t* tmp_rgb,
                                    uint8_t* src_argb,
                                    uint8_t* dst_argb,
                                    InterpolateRowFunc InterpolateRow,
                                    InterpolateRowFunc InterpolateRow_Any,
                                    RGB24ToARGBRowFunc RGB24ToARGBRow,
                                    RGB24ToARGBRowFunc RGB24ToARGBRow_Any,
                                    ScaleARGBColsFunc ScaleARGBCols,
                                    ScaleARGBColsFunc ScaleARGBCols_Any,
                                    ARGBToRGB24RowFunc ARGBToRGB24Row,
                                    ARGBToRGB24RowFunc ARGBToRGB24Row_Any) {
  for (int cx = 0; cx < dst_width; cx += chunk_dst) {
    int cw = (cx + chunk_dst <= dst_width) ? chunk_dst : (dst_width - cx);
    int64_t xf_start = x_start + (int64_t)cx * dx;
    int64_t xf_end = x_start + (int64_t)(cx + cw - 1) * dx;

    int sx0 = (int)(xf_start >> 16);
    if (sx0 < 0) {
      sx0 = 0;
    } else if (sx0 >= src_width) {
      sx0 = src_width - 1;
    }
    int sx1 = (int)(xf_end >> 16) + extra_x;
    if (sx1 <= sx0) {
      sx1 = sx0 + 1;
    }
    if (sx1 > src_width) {
      sx1 = src_width;
    }
    int sw = sx1 - sx0;
    int chunk_x = (int)(xf_start - ((int64_t)sx0 << 16));

    // Step 1: optional vertical RGB24 interpolation + RGB24 -> ARGB.
    int aligned_sw = (sw + 31) & ~31;
    int use_aligned_src = (sx0 + aligned_sw <= src_width);
    if (yf) {
      const uint8_t* sptr = src_rgb + (ptrdiff_t)sx0 * 3;
      if (use_aligned_src) {
        InterpolateRow(tmp_rgb, sptr, src_stride, aligned_sw * 3, yf);
        RGB24ToARGBRow(tmp_rgb, src_argb, aligned_sw);
      } else {
        InterpolateRow_Any(tmp_rgb, sptr, src_stride, sw * 3, yf);
        RGB24ToARGBRow_Any(tmp_rgb, src_argb, sw);
      }
    } else {
      ConvertRGBChunkToARGB(src_rgb, sx0, sw, src_width, src_argb,
                            RGB24ToARGBRow, RGB24ToARGBRow_Any);
    }
    // Duplicate right-edge pixel so filtered SIMD reads at xi == sw - 1 with
    // weight 0 never touch uninitialized stack bytes.
    if (!use_aligned_src && extra_x > 1) {
      uint32_t* p = (uint32_t*)src_argb;
      p[sw] = p[sw - 1];
    }

    // Step 2: horizontal ARGB scaling.
    if (cw == chunk_dst) {
      ScaleARGBCols(dst_argb, src_argb, cw, chunk_x, dx);
      // Step 3: ARGB -> RGB24.
      ARGBToRGB24Row(dst_argb, dst_rgb + (ptrdiff_t)cx * 3, cw);
    } else {
      ScaleARGBCols_Any(dst_argb, src_argb, cw, chunk_x, dx);
      ARGBToRGB24Row_Any(dst_argb, dst_rgb + (ptrdiff_t)cx * 3, cw);
    }
  }
}

// Optimized 1/2 RGB24 downsample using row-level 3-step stack buffers.
static void ScaleRGBDown2(int src_width,
                          int dst_width,
                          int dst_height,
                          ptrdiff_t src_stride,
                          ptrdiff_t dst_stride,
                          const uint8_t* src_rgb,
                          uint8_t* dst_rgb,
                          int x,
                          int y,
                          int dy,
                          enum FilterMode filtering) {
  const int kDown2Chunk = 256;  // 512 src px (2 KB/row ARGB).
  const int xi0 = filtering ? (x >> 16) : ((x >> 16) - 1);
  const int yi0 = y >> 16;
  const int row_step = dy >> 16;
  const int need_two_rows =
      (filtering != kFilterNone && filtering != kFilterLinear);

  RGB24ToARGBRowFunc RGB24ToARGBRow = GetRGB24ToARGBRow(32);
  RGB24ToARGBRowFunc RGB24ToARGBRow_Any = GetRGB24ToARGBRow(1);
  ARGBToRGB24RowFunc ARGBToRGB24Row = GetARGBToRGB24Row(kDown2Chunk);
  ARGBToRGB24RowFunc ARGBToRGB24Row_Any = GetARGBToRGB24Row(1);
  ScaleARGBRowDown2Func ScaleARGBRowDown2 =
      GetScaleARGBRowDown2(kDown2Chunk, filtering);
  ScaleARGBRowDown2Func ScaleARGBRowDown2_Any =
      GetScaleARGBRowDown2(1, filtering);
  (void)src_width;

#if defined(LIBYUV_OPENMP) && defined(_OPENMP)
#if LIBYUV_OPENMP > 1
#pragma omp parallel num_threads(                              \
        LIBYUV_OPENMP) if ((int64_t)dst_width * dst_height >=  \
                                   LIBYUV_OPENMP_MIN_PIXELS && \
                               dst_height > 1)
#else
#pragma omp parallel if ((int64_t)dst_width * dst_height >=  \
                                 LIBYUV_OPENMP_MIN_PIXELS && \
                             dst_height > 1)
#endif
#endif
  {
    const ptrdiff_t kSrcRowStride = (kDown2Chunk * 2) * 4;
    SIMD_ALIGNED(uint8_t src_argb[2 * (kDown2Chunk * 2) * 4]);
    SIMD_ALIGNED(uint8_t dst_argb[kDown2Chunk * 4]);

#if defined(LIBYUV_OPENMP) && defined(_OPENMP)
#pragma omp for schedule(static)
#endif
    for (int j = 0; j < dst_height; ++j) {
      const uint8_t* srow =
          src_rgb + (ptrdiff_t)(yi0 + j * row_step) * src_stride;
      uint8_t* drow = dst_rgb + (ptrdiff_t)j * dst_stride;
      for (int cx = 0; cx < dst_width; cx += kDown2Chunk) {
        int cw =
            (cx + kDown2Chunk <= dst_width) ? kDown2Chunk : (dst_width - cx);
        int sw = cw * 2;
        const uint8_t* sptr = srow + (ptrdiff_t)(xi0 + cx * 2) * 3;
        if (cw == kDown2Chunk) {
          RGB24ToARGBRow(sptr, src_argb, sw);
          if (need_two_rows) {
            RGB24ToARGBRow(sptr + src_stride, src_argb + kSrcRowStride, sw);
            ScaleARGBRowDown2(src_argb, kSrcRowStride, dst_argb, cw);
          } else {
            ScaleARGBRowDown2(src_argb, 0, dst_argb, cw);
          }
          ARGBToRGB24Row(dst_argb, drow + (ptrdiff_t)cx * 3, cw);
        } else {
          RGB24ToARGBRow_Any(sptr, src_argb, sw);
          if (need_two_rows) {
            RGB24ToARGBRow_Any(sptr + src_stride, src_argb + kSrcRowStride, sw);
            ScaleARGBRowDown2_Any(src_argb, kSrcRowStride, dst_argb, cw);
          } else {
            ScaleARGBRowDown2_Any(src_argb, 0, dst_argb, cw);
          }
          ARGBToRGB24Row_Any(dst_argb, drow + (ptrdiff_t)cx * 3, cw);
        }
      }
    }
  }
}

static ScaleARGBRowDown2Func GetScaleARGBRowDown4Box(int dst_width) {
  ScaleARGBRowDown2Func ScaleARGBRowDown4Box = ScaleARGBRowDown4Box_C;
  (void)dst_width;
#if defined(HAS_SCALEARGBROWDOWN4BOX_SSE2)
  if (TestCpuFlag(kCpuHasSSE2)) {
    ScaleARGBRowDown4Box = ScaleARGBRowDown4Box_Any_SSE2;
    if (IS_ALIGNED(dst_width, 2)) {
      ScaleARGBRowDown4Box = ScaleARGBRowDown4Box_SSE2;
    }
  }
#endif
#if defined(HAS_SCALEARGBROWDOWN4BOX_AVX2)
  if (TestCpuFlag(kCpuHasAVX2)) {
    ScaleARGBRowDown4Box = ScaleARGBRowDown4Box_Any_AVX2;
    if (IS_ALIGNED(dst_width, 4)) {
      ScaleARGBRowDown4Box = ScaleARGBRowDown4Box_AVX2;
    }
  }
#endif
#if defined(HAS_SCALEARGBROWDOWN4BOX_AVXVNNI)
  if (TestCpuFlag(kCpuHasAVXVNNI)) {
    ScaleARGBRowDown4Box = ScaleARGBRowDown4Box_Any_AVXVNNI;
    if (IS_ALIGNED(dst_width, 4)) {
      ScaleARGBRowDown4Box = ScaleARGBRowDown4Box_AVXVNNI;
    }
  }
#endif
#if defined(HAS_SCALEARGBROWDOWN4BOX_AVX512BW)
  if (TestCpuFlag(kCpuHasAVX512BW)) {
    ScaleARGBRowDown4Box = ScaleARGBRowDown4Box_AVX512BW;
  }
#endif
#if defined(HAS_SCALEARGBROWDOWN4BOX_AVX512VNNI)
  if (TestCpuFlag(kCpuHasAVX512VNNI)) {
    ScaleARGBRowDown4Box = ScaleARGBRowDown4Box_AVX512VNNI;
  }
#endif
#if defined(HAS_SCALEARGBROWDOWN4BOX_NEON)
  if (TestCpuFlag(kCpuHasNEON)) {
    ScaleARGBRowDown4Box = ScaleARGBRowDown4Box_Any_NEON;
    if (IS_ALIGNED(dst_width, 2)) {
      ScaleARGBRowDown4Box = ScaleARGBRowDown4Box_NEON;
    }
  }
#endif
  // Avoid per-chunk NEON/SME streaming transitions inside tiled RGB loop.
#if defined(HAS_SCALEARGBROWDOWN4BOX_LSX)
  if (TestCpuFlag(kCpuHasLSX)) {
    ScaleARGBRowDown4Box = ScaleARGBRowDown4Box_Any_LSX;
    if (IS_ALIGNED(dst_width, 4)) {
      ScaleARGBRowDown4Box = ScaleARGBRowDown4Box_LSX;
    }
  }
#endif
#if defined(HAS_SCALEARGBROWDOWN4BOX_LASX)
  if (TestCpuFlag(kCpuHasLASX)) {
    ScaleARGBRowDown4Box = ScaleARGBRowDown4Box_Any_LASX;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleARGBRowDown4Box = ScaleARGBRowDown4Box_LASX;
    }
  }
#endif
#if defined(HAS_SCALEARGBROWDOWN4BOX_RVV)
  if (TestCpuFlag(kCpuHasRVV)) {
    ScaleARGBRowDown4Box = ScaleARGBRowDown4Box_RVV;
  }
#endif
#if defined(HAS_SCALEARGBROWDOWN4BOX_WASMSIMD)
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    ScaleARGBRowDown4Box = ScaleARGBRowDown4Box_Any_WASMSIMD;
    if (IS_ALIGNED(dst_width, 2)) {
      ScaleARGBRowDown4Box = ScaleARGBRowDown4Box_WASMSIMD;
    }
  }
#endif
#if defined(HAS_SCALEARGBROWDOWN4BOX_HVX)
  if (TestCpuFlag(kCpuHasHVX)) {
    ScaleARGBRowDown4Box = ScaleARGBRowDown4Box_HVX;
  }
#endif
  return ScaleARGBRowDown4Box;
}

// Optimized 1/4 box RGB24 downsample using single-pass exact 4x4 ARGB box.
static void ScaleRGBDown4Box(int dst_width,
                             int dst_height,
                             ptrdiff_t src_stride,
                             ptrdiff_t dst_stride,
                             const uint8_t* src_rgb,
                             uint8_t* dst_rgb,
                             int x,
                             int y,
                             int dy) {
  const int kDown4Chunk = 64;  // 256 src px x 4 rows = 4 KB stack buffer (L1).
  const int xi0 = x >> 16;
  const int yi0 = y >> 16;
  const int row_step = dy >> 16;
  const int tail_w = dst_width % kDown4Chunk;

  RGB24ToARGBRowFunc RGB24ToARGBRow = GetRGB24ToARGBRowNoSME(kDown4Chunk * 4);
  RGB24ToARGBRowFunc RGB24ToARGBRow_Any =
      tail_w ? GetRGB24ToARGBRowNoSME(tail_w * 4) : RGB24ToARGBRow;
  ARGBToRGB24RowFunc ARGBToRGB24Row = GetARGBToRGB24RowNoSME(kDown4Chunk);
  ARGBToRGB24RowFunc ARGBToRGB24Row_Any =
      tail_w ? GetARGBToRGB24RowNoSME(tail_w) : ARGBToRGB24Row;
  ScaleARGBRowDown2Func ScaleARGBRowDown4Box =
      GetScaleARGBRowDown4Box(kDown4Chunk);
  ScaleARGBRowDown2Func ScaleARGBRowDown4Box_Any =
      tail_w ? GetScaleARGBRowDown4Box(tail_w) : ScaleARGBRowDown4Box;

#if defined(LIBYUV_OPENMP) && defined(_OPENMP)
#if LIBYUV_OPENMP > 1
#pragma omp parallel num_threads(                              \
        LIBYUV_OPENMP) if ((int64_t)dst_width * dst_height >=  \
                                   LIBYUV_OPENMP_MIN_PIXELS && \
                               dst_height > 1)
#else
#pragma omp parallel if ((int64_t)dst_width * dst_height >=  \
                                 LIBYUV_OPENMP_MIN_PIXELS && \
                             dst_height > 1)
#endif
#endif
  {
    const ptrdiff_t kSrcRowStride = (kDown4Chunk * 4) * 4;
    SIMD_ALIGNED(uint8_t src_argb[4 * (kDown4Chunk * 4) * 4]);
    SIMD_ALIGNED(uint8_t dst_argb[kDown4Chunk * 4]);

#if defined(LIBYUV_OPENMP) && defined(_OPENMP)
#pragma omp for schedule(static)
#endif
    for (int j = 0; j < dst_height; ++j) {
      const uint8_t* srow =
          src_rgb + (ptrdiff_t)(yi0 + j * row_step) * src_stride;
      uint8_t* drow = dst_rgb + (ptrdiff_t)j * dst_stride;
      for (int cx = 0; cx < dst_width; cx += kDown4Chunk) {
        int cw =
            (cx + kDown4Chunk <= dst_width) ? kDown4Chunk : (dst_width - cx);
        int sw = cw * 4;
        const uint8_t* sptr = srow + (ptrdiff_t)(xi0 + cx * 4) * 3;
        if (cw == kDown4Chunk) {
          RGB24ToARGBRow(sptr, src_argb, sw);
          RGB24ToARGBRow(sptr + src_stride, src_argb + kSrcRowStride, sw);
          RGB24ToARGBRow(sptr + src_stride * 2, src_argb + kSrcRowStride * 2,
                         sw);
          RGB24ToARGBRow(sptr + src_stride * 3, src_argb + kSrcRowStride * 3,
                         sw);
          ScaleARGBRowDown4Box(src_argb, kSrcRowStride, dst_argb, cw);
          ARGBToRGB24Row(dst_argb, drow + (ptrdiff_t)cx * 3, cw);
        } else {
          RGB24ToARGBRow_Any(sptr, src_argb, sw);
          RGB24ToARGBRow_Any(sptr + src_stride, src_argb + kSrcRowStride, sw);
          RGB24ToARGBRow_Any(sptr + src_stride * 2,
                             src_argb + kSrcRowStride * 2, sw);
          RGB24ToARGBRow_Any(sptr + src_stride * 3,
                             src_argb + kSrcRowStride * 3, sw);
          ScaleARGBRowDown4Box_Any(src_argb, kSrcRowStride, dst_argb, cw);
          ARGBToRGB24Row_Any(dst_argb, drow + (ptrdiff_t)cx * 3, cw);
        }
      }
    }
  }
}

// Optimized even integer RGB24 downsample (4x non-box, 6x, 8x, ...).
static void ScaleRGBDownEven(int src_width,
                             int dst_width,
                             int dst_height,
                             ptrdiff_t src_stride,
                             ptrdiff_t dst_stride,
                             const uint8_t* src_rgb,
                             uint8_t* dst_rgb,
                             int x,
                             int dx,
                             int y,
                             int dy,
                             enum FilterMode filtering) {
  const int col_step = dx >> 16;
  const int row_step = dy >> 16;
  const int xi0 = x >> 16;
  const int yi0 = y >> 16;
  const int extra_x = filtering ? 2 : 1;
  const int need_two_rows =
      (filtering != kFilterNone && filtering != kFilterLinear);
  int chunk_dst = ((kRGBChunkSrc - extra_x) / col_step) + 1;
  if (chunk_dst < 1) {
    chunk_dst = 1;
  } else if (chunk_dst > 256) {
    chunk_dst = 256;
  } else if (chunk_dst >= 32) {
    chunk_dst &= ~31;
  }

  RGB24ToARGBRowFunc RGB24ToARGBRow = GetRGB24ToARGBRow(32);
  RGB24ToARGBRowFunc RGB24ToARGBRow_Any = GetRGB24ToARGBRow(1);
  ARGBToRGB24RowFunc ARGBToRGB24Row = GetARGBToRGB24Row(chunk_dst);
  ARGBToRGB24RowFunc ARGBToRGB24Row_Any = GetARGBToRGB24Row(1);
  ScaleARGBRowDownEvenFunc ScaleARGBRowDownEven =
      GetScaleARGBRowDownEven(chunk_dst, filtering);
  ScaleARGBRowDownEvenFunc ScaleARGBRowDownEven_Any =
      GetScaleARGBRowDownEven(1, filtering);

#if defined(LIBYUV_OPENMP) && defined(_OPENMP)
#if LIBYUV_OPENMP > 1
#pragma omp parallel num_threads(                              \
        LIBYUV_OPENMP) if ((int64_t)dst_width * dst_height >=  \
                                   LIBYUV_OPENMP_MIN_PIXELS && \
                               dst_height > 1)
#else
#pragma omp parallel if ((int64_t)dst_width * dst_height >=  \
                                 LIBYUV_OPENMP_MIN_PIXELS && \
                             dst_height > 1)
#endif
#endif
  {
    const ptrdiff_t kSrcRowStride = (kRGBChunkSrc + kRGBChunkPad) * 4;
    SIMD_ALIGNED(uint8_t src_argb[2 * (kRGBChunkSrc + kRGBChunkPad) * 4]);
    SIMD_ALIGNED(uint8_t dst_argb[256 * 4]);

#if defined(LIBYUV_OPENMP) && defined(_OPENMP)
#pragma omp for schedule(static)
#endif
    for (int j = 0; j < dst_height; ++j) {
      const uint8_t* srow =
          src_rgb + (ptrdiff_t)(yi0 + j * row_step) * src_stride;
      uint8_t* drow = dst_rgb + (ptrdiff_t)j * dst_stride;
      for (int cx = 0; cx < dst_width; cx += chunk_dst) {
        int cw = (cx + chunk_dst <= dst_width) ? chunk_dst : (dst_width - cx);
        int sx0 = xi0 + cx * col_step;
        int sw = (cw - 1) * col_step + extra_x;
        ConvertRGBChunkToARGB(srow, sx0, sw, src_width, src_argb,
                              RGB24ToARGBRow, RGB24ToARGBRow_Any);
        if (need_two_rows) {
          ConvertRGBChunkToARGB(srow + src_stride, sx0, sw, src_width,
                                src_argb + kSrcRowStride, RGB24ToARGBRow,
                                RGB24ToARGBRow_Any);
        }
        ptrdiff_t eff_stride = need_two_rows ? kSrcRowStride : 0;
        if (cw == chunk_dst) {
          ScaleARGBRowDownEven(src_argb, eff_stride, col_step, dst_argb, cw);
          ARGBToRGB24Row(dst_argb, drow + (ptrdiff_t)cx * 3, cw);
        } else {
          ScaleARGBRowDownEven_Any(src_argb, eff_stride, col_step, dst_argb,
                                   cw);
          ARGBToRGB24Row_Any(dst_argb, drow + (ptrdiff_t)cx * 3, cw);
        }
      }
    }
  }
}

// Vertical-only RGB24 scale directly using InterpolateRow (no ARGB conversion).
static void ScaleRGBVertical(int src_height,
                             int dst_width,
                             int dst_height,
                             ptrdiff_t src_stride,
                             ptrdiff_t dst_stride,
                             const uint8_t* src_rgb,
                             uint8_t* dst_rgb,
                             int x,
                             int y,
                             int dy,
                             enum FilterMode filtering) {
  const int dst_width_bytes = dst_width * 3;
  const int interpolate = (filtering == kFilterBilinear);
  int64_t max_y = 0;
  if (src_height > 1) {
    max_y = ((int64_t)src_height - 1) << 16;
    if (interpolate) {
      --max_y;
    }
  }
  const ptrdiff_t interp_stride = interpolate ? src_stride : 0;
  InterpolateRowFunc InterpolateRow = GetInterpolateRow(dst_width_bytes);
  src_rgb += (ptrdiff_t)(x >> 16) * 3;

#if defined(LIBYUV_OPENMP) && defined(_OPENMP)
#if LIBYUV_OPENMP > 1
#pragma omp parallel for schedule(static)                              \
    num_threads(LIBYUV_OPENMP) if ((int64_t)dst_width * dst_height >=  \
                                           LIBYUV_OPENMP_MIN_PIXELS && \
                                       dst_height > 1)
#else
#pragma omp parallel for schedule(                      \
        static) if ((int64_t)dst_width * dst_height >=  \
                            LIBYUV_OPENMP_MIN_PIXELS && \
                        dst_height > 1)
#endif
#endif
  for (int j = 0; j < dst_height; ++j) {
    int64_t y64 = (int64_t)y + (int64_t)j * dy;
    if (y64 > max_y) {
      y64 = max_y;
    }
    int yi = (int)(y64 >> 16);
    int yf = interpolate ? (int)((y64 >> 8) & 255) : 0;
    InterpolateRow(dst_rgb + (ptrdiff_t)j * dst_stride,
                   src_rgb + (ptrdiff_t)yi * src_stride, interp_stride,
                   dst_width_bytes, yf);
  }
}

// Bilinear / linear vertical downscale:
// Interpolate vertically directly on RGB24 rows, then 3-step horizontal scale.
static void ScaleRGBBilinearDown(int src_width,
                                 int src_height,
                                 int dst_width,
                                 int dst_height,
                                 ptrdiff_t src_stride,
                                 ptrdiff_t dst_stride,
                                 const uint8_t* src_rgb,
                                 uint8_t* dst_rgb,
                                 int x,
                                 int dx,
                                 int y,
                                 int dy,
                                 enum FilterMode filtering) {
  const int64_t max_y = (int64_t)(src_height - 1) << 16;
  const int chunk_dst = ComputeHorizChunkDst(dx, /*extra_x=*/2);

  InterpolateRowFunc InterpolateRow = GetInterpolateRow(32);
  InterpolateRowFunc InterpolateRow_Any = GetInterpolateRow(1);
  RGB24ToARGBRowFunc RGB24ToARGBRow = GetRGB24ToARGBRow(32);
  RGB24ToARGBRowFunc RGB24ToARGBRow_Any = GetRGB24ToARGBRow(1);
  ScaleARGBColsFunc ScaleARGBFilterCols = GetScaleARGBCols(chunk_dst, x, dx, 1);
  ScaleARGBColsFunc ScaleARGBFilterCols_Any = GetScaleARGBCols(1, x, dx, 1);
  ARGBToRGB24RowFunc ARGBToRGB24Row = GetARGBToRGB24Row(chunk_dst);
  ARGBToRGB24RowFunc ARGBToRGB24Row_Any = GetARGBToRGB24Row(1);

#if defined(LIBYUV_OPENMP) && defined(_OPENMP)
#if LIBYUV_OPENMP > 1
#pragma omp parallel num_threads(                              \
        LIBYUV_OPENMP) if ((int64_t)dst_width * dst_height >=  \
                                   LIBYUV_OPENMP_MIN_PIXELS && \
                               dst_height > 1)
#else
#pragma omp parallel if ((int64_t)dst_width * dst_height >=  \
                                 LIBYUV_OPENMP_MIN_PIXELS && \
                             dst_height > 1)
#endif
#endif
  {
    SIMD_ALIGNED(uint8_t tmp_rgb[(kRGBChunkSrc + kRGBChunkPad) * 3]);
    SIMD_ALIGNED(uint8_t src_argb[(kRGBChunkSrc + kRGBChunkPad) * 4]);
    SIMD_ALIGNED(uint8_t dst_argb[kRGBChunkDst * 4]);

#if defined(LIBYUV_OPENMP) && defined(_OPENMP)
#pragma omp for schedule(static)
#endif
    for (int j = 0; j < dst_height; ++j) {
      int64_t y64 = (int64_t)y + (int64_t)j * dy;
      if (y64 > max_y) {
        y64 = max_y;
      }
      int yi = (int)(y64 >> 16);
      int yf = (filtering == kFilterLinear) ? 0 : (int)((y64 >> 8) & 255);
      const uint8_t* srow = src_rgb + (ptrdiff_t)yi * src_stride;
      uint8_t* drow = dst_rgb + (ptrdiff_t)j * dst_stride;
      ScaleRGBRow3Step(drow, srow, src_stride, src_width, dst_width, x, dx, yf,
                       /*extra_x=*/2, chunk_dst, tmp_rgb, src_argb, dst_argb,
                       InterpolateRow, InterpolateRow_Any, RGB24ToARGBRow,
                       RGB24ToARGBRow_Any, ScaleARGBFilterCols,
                       ScaleARGBFilterCols_Any, ARGBToRGB24Row,
                       ARGBToRGB24Row_Any);
    }
  }
}

// Bilinear / linear vertical upscale:
// Scale each source row horizontally once (3-step) into a 2-row rolling RGB24
// buffer, then interpolate vertically directly on RGB24 bytes into dst_rgb.
static void ScaleRGBBilinearUp(int src_width,
                               int src_height,
                               int dst_width,
                               int dst_height,
                               ptrdiff_t src_stride,
                               ptrdiff_t dst_stride,
                               const uint8_t* src_rgb,
                               uint8_t* dst_rgb,
                               int x,
                               int dx,
                               int y,
                               int dy,
                               enum FilterMode filtering) {
  const int64_t max_y = (int64_t)(src_height - 1) << 16;
  const int chunk_dst = ComputeHorizChunkDst(dx, /*extra_x=*/2);

  RGB24ToARGBRowFunc RGB24ToARGBRow = GetRGB24ToARGBRow(32);
  RGB24ToARGBRowFunc RGB24ToARGBRow_Any = GetRGB24ToARGBRow(1);
  ScaleARGBColsFunc ScaleARGBFilterCols = GetScaleARGBCols(chunk_dst, x, dx, 1);
  ScaleARGBColsFunc ScaleARGBFilterCols_Any = GetScaleARGBCols(1, x, dx, 1);
  ARGBToRGB24RowFunc ARGBToRGB24Row = GetARGBToRGB24Row(chunk_dst);
  ARGBToRGB24RowFunc ARGBToRGB24Row_Any = GetARGBToRGB24Row(1);

  for (int sx_dst = 0; sx_dst < dst_width; sx_dst += kRGBUpStripDst) {
    int strip_w = (sx_dst + kRGBUpStripDst <= dst_width) ? kRGBUpStripDst
                                                         : (dst_width - sx_dst);
    int strip_bytes = strip_w * 3;
    int64_t strip_x = (int64_t)x + (int64_t)sx_dst * dx;
    InterpolateRowFunc InterpolateRow = GetInterpolateRow(strip_bytes);
    ptrdiff_t roll_stride = ((ptrdiff_t)strip_bytes + 63) & ~(ptrdiff_t)63;

#if defined(LIBYUV_OPENMP) && defined(_OPENMP)
#if LIBYUV_OPENMP > 1
#pragma omp parallel num_threads(                              \
        LIBYUV_OPENMP) if ((int64_t)strip_w * dst_height >=    \
                                   LIBYUV_OPENMP_MIN_PIXELS && \
                               dst_height > 1)
#else
#pragma omp parallel if ((int64_t)strip_w * dst_height >=    \
                                 LIBYUV_OPENMP_MIN_PIXELS && \
                             dst_height > 1)
#endif
#endif
    {
      int tid = 0;
      int nthreads = 1;
#if defined(LIBYUV_OPENMP) && defined(_OPENMP)
      tid = omp_get_thread_num();
      nthreads = omp_get_num_threads();
#endif
      int j_start = (int)((int64_t)dst_height * tid / nthreads);
      int j_end = (int)((int64_t)dst_height * (tid + 1) / nthreads);
      if (j_start < j_end) {
        SIMD_ALIGNED(uint8_t roll_rgb[2 * ((kRGBUpStripDst * 3 + 63) & ~63)]);
        SIMD_ALIGNED(uint8_t src_argb[(kRGBChunkSrc + kRGBChunkPad) * 4]);
        SIMD_ALIGNED(uint8_t dst_argb[kRGBChunkDst * 4]);

        int64_t y64 = (int64_t)y + (int64_t)j_start * dy;
        if (y64 > max_y) {
          y64 = max_y;
        }
        int yi = (int)(y64 >> 16);
        int lasty = yi;
        uint8_t* rowptr = roll_rgb;
        ptrdiff_t rowstride = roll_stride;

        ScaleRGBRow3Step(rowptr, src_rgb + (ptrdiff_t)yi * src_stride, 0,
                         src_width, strip_w, strip_x, dx, /*yf=*/0,
                         /*extra_x=*/2, chunk_dst, NULL, src_argb, dst_argb,
                         NULL, NULL, RGB24ToARGBRow, RGB24ToARGBRow_Any,
                         ScaleARGBFilterCols, ScaleARGBFilterCols_Any,
                         ARGBToRGB24Row, ARGBToRGB24Row_Any);
        int next_src_y = (yi + 1 < src_height) ? (yi + 1) : (src_height - 1);
        if (filtering != kFilterLinear) {
          ScaleRGBRow3Step(
              rowptr + rowstride, src_rgb + (ptrdiff_t)next_src_y * src_stride,
              0, src_width, strip_w, strip_x, dx, /*yf=*/0,
              /*extra_x=*/2, chunk_dst, NULL, src_argb, dst_argb, NULL, NULL,
              RGB24ToARGBRow, RGB24ToARGBRow_Any, ScaleARGBFilterCols,
              ScaleARGBFilterCols_Any, ARGBToRGB24Row, ARGBToRGB24Row_Any);
          if (next_src_y + 1 < src_height) {
            ++next_src_y;
          }
        }

        uint8_t* drow =
            dst_rgb + (ptrdiff_t)j_start * dst_stride + (ptrdiff_t)sx_dst * 3;
        for (int j = j_start; j < j_end; ++j) {
          if (y64 > max_y) {
            y64 = max_y;
          }
          yi = (int)(y64 >> 16);
          if (filtering == kFilterLinear) {
            if (yi != lasty) {
              ScaleRGBRow3Step(
                  rowptr, src_rgb + (ptrdiff_t)yi * src_stride, 0, src_width,
                  strip_w, strip_x, dx, /*yf=*/0,
                  /*extra_x=*/2, chunk_dst, NULL, src_argb, dst_argb, NULL,
                  NULL, RGB24ToARGBRow, RGB24ToARGBRow_Any, ScaleARGBFilterCols,
                  ScaleARGBFilterCols_Any, ARGBToRGB24Row, ARGBToRGB24Row_Any);
              lasty = yi;
            }
            InterpolateRow(drow, rowptr, 0, strip_bytes, 0);
          } else {
            if (yi != lasty) {
              ScaleRGBRow3Step(
                  rowptr, src_rgb + (ptrdiff_t)next_src_y * src_stride, 0,
                  src_width, strip_w, strip_x, dx, /*yf=*/0,
                  /*extra_x=*/2, chunk_dst, NULL, src_argb, dst_argb, NULL,
                  NULL, RGB24ToARGBRow, RGB24ToARGBRow_Any, ScaleARGBFilterCols,
                  ScaleARGBFilterCols_Any, ARGBToRGB24Row, ARGBToRGB24Row_Any);
              rowptr += rowstride;
              rowstride = -rowstride;
              lasty = yi;
              if (next_src_y + 1 < src_height) {
                ++next_src_y;
              }
            }
            int yf = (int)((y64 >> 8) & 255);
            InterpolateRow(drow, rowptr, rowstride, strip_bytes, yf);
          }
          drow += dst_stride;
          y64 += dy;
        }
      }
    }
  }
}

// Point-sampled (kFilterNone) RGB24 scale; converts only sampled source rows.
static void ScaleRGBSimple(int src_width,
                           int src_height,
                           int dst_width,
                           int dst_height,
                           ptrdiff_t src_stride,
                           ptrdiff_t dst_stride,
                           const uint8_t* src_rgb,
                           uint8_t* dst_rgb,
                           int x,
                           int dx,
                           int y,
                           int dy) {
  const int64_t max_y = (int64_t)(src_height - 1) << 16;
  const int chunk_dst = ComputeHorizChunkDst(dx, /*extra_x=*/1);

  RGB24ToARGBRowFunc RGB24ToARGBRow = GetRGB24ToARGBRow(32);
  RGB24ToARGBRowFunc RGB24ToARGBRow_Any = GetRGB24ToARGBRow(1);
  ScaleARGBColsFunc ScaleARGBCols = GetScaleARGBCols(chunk_dst, x, dx, 0);
  ScaleARGBColsFunc ScaleARGBCols_Any = GetScaleARGBCols(1, x, dx, 0);
  ARGBToRGB24RowFunc ARGBToRGB24Row = GetARGBToRGB24Row(chunk_dst);
  ARGBToRGB24RowFunc ARGBToRGB24Row_Any = GetARGBToRGB24Row(1);

  const int repeat_row = (dx == 0 || src_width == 1 || src_width == -1) &&
                         (dy == 0 || src_height == 1) &&
                         dst_width <= INT_MAX / 3 && dst_stride <= INT_MAX &&
                         dst_stride >= INT_MIN && dst_height > 1;
  const int loop_height = repeat_row ? 1 : dst_height;

#if defined(LIBYUV_OPENMP) && defined(_OPENMP)
#if LIBYUV_OPENMP > 1
#pragma omp parallel num_threads(                              \
        LIBYUV_OPENMP) if ((int64_t)dst_width * dst_height >=  \
                                   LIBYUV_OPENMP_MIN_PIXELS && \
                               loop_height > 1)
#else
#pragma omp parallel if ((int64_t)dst_width * dst_height >=  \
                                 LIBYUV_OPENMP_MIN_PIXELS && \
                             loop_height > 1)
#endif
#endif
  {
    SIMD_ALIGNED(uint8_t src_argb[(kRGBChunkSrc + kRGBChunkPad) * 4]);
    SIMD_ALIGNED(uint8_t dst_argb[kRGBChunkDst * 4]);

#if defined(LIBYUV_OPENMP) && defined(_OPENMP)
#pragma omp for schedule(static)
#endif
    for (int j = 0; j < loop_height; ++j) {
      int64_t y64 = (int64_t)y + (int64_t)j * dy;
      if (y64 > max_y) {
        y64 = max_y;
      }
      int yi = (int)(y64 >> 16);
      const uint8_t* srow = src_rgb + (ptrdiff_t)yi * src_stride;
      uint8_t* drow = dst_rgb + (ptrdiff_t)j * dst_stride;
      ScaleRGBRow3Step(drow, srow, 0, src_width, dst_width, x, dx, /*yf=*/0,
                       /*extra_x=*/1, chunk_dst, NULL, src_argb, dst_argb, NULL,
                       NULL, RGB24ToARGBRow, RGB24ToARGBRow_Any, ScaleARGBCols,
                       ScaleARGBCols_Any, ARGBToRGB24Row, ARGBToRGB24Row_Any);
    }
  }
  if (repeat_row) {
    CopyPlane(dst_rgb, 0, dst_rgb + dst_stride, (int)dst_stride, dst_width * 3,
              dst_height - 1);
  }
}

// Scale a 24 bit image using row-based scaling (mirroring ARGBScale) with
// direct RGB24 vertical interpolation and zero-malloc L1 stack buffers.
LIBYUV_API
int RGBScale(const uint8_t* src_rgb,
             int src_stride_rgb,
             int src_width,
             int src_height,
             uint8_t* dst_rgb,
             int dst_stride_rgb,
             int dst_width,
             int dst_height,
             enum FilterMode filtering) {
  if (!src_rgb || !dst_rgb || src_width <= 0 || src_width > 32768 ||
      src_height == 0 || src_height == INT_MIN || dst_width <= 0 ||
      dst_width > INT_MAX / 4 || dst_height <= 0) {
    return -1;
  }
  const int abs_src_height = (src_height < 0) ? -src_height : src_height;
  if (abs_src_height > 32768) {
    return -1;
  }
  if (src_height < 0) {
    src_rgb = src_rgb + (ptrdiff_t)(abs_src_height - 1) * src_stride_rgb;
    src_stride_rgb = -src_stride_rgb;
  }

  filtering = ScaleFilterReduce(src_width, abs_src_height, dst_width,
                                dst_height, filtering);
  int x = 0;
  int y = 0;
  int dx = 0;
  int dy = 0;
  ScaleSlope(src_width, abs_src_height, dst_width, dst_height, filtering, &x,
             &y, &dx, &dy);

  // Special case for integer step values (mirrors ScaleARGB).
  if (((dx | dy) & 0xffff) == 0) {
    if (!dx || !dy) {  // 1 pixel wide and/or tall.
      filtering = kFilterNone;
    } else {
      // Optimized even scale down: 2, 4, 6, 8, ...
      if (!(dx & 0x10000) && !(dy & 0x10000)) {
        if (dx == 0x20000 && dy == 0x20000) {
          ScaleRGBDown2(src_width, dst_width, dst_height, src_stride_rgb,
                        dst_stride_rgb, src_rgb, dst_rgb, x, y, dy, filtering);
          return 0;
        }
        if (dx == 0x40000 && dy == 0x40000 && filtering == kFilterBox) {
          ScaleRGBDown4Box(dst_width, dst_height, src_stride_rgb,
                           dst_stride_rgb, src_rgb, dst_rgb, x, y, dy);
          return 0;
        }
        ScaleRGBDownEven(src_width, dst_width, dst_height, src_stride_rgb,
                         dst_stride_rgb, src_rgb, dst_rgb, x, dx, y, dy,
                         filtering);
        return 0;
      }
      // Optimized odd scale down: 1, 3, 5, 7, ...
      if ((dx & 0x10000) && (dy & 0x10000)) {
        filtering = kFilterNone;
        if (dx == 0x10000 && dy == 0x10000) {
          CopyPlane(src_rgb + (ptrdiff_t)(y >> 16) * src_stride_rgb +
                        (ptrdiff_t)(x >> 16) * 3,
                    src_stride_rgb, dst_rgb, dst_stride_rgb, dst_width * 3,
                    dst_height);
          return 0;
        }
      }
    }
  }
  if (dx == 0x10000 && (filtering == kFilterNone || (x & 0xffff) == 0)) {
    ScaleRGBVertical(abs_src_height, dst_width, dst_height, src_stride_rgb,
                     dst_stride_rgb, src_rgb, dst_rgb, x, y, dy, filtering);
    return 0;
  }
  if (filtering && dy < 65536) {
    ScaleRGBBilinearUp(src_width, abs_src_height, dst_width, dst_height,
                       src_stride_rgb, dst_stride_rgb, src_rgb, dst_rgb, x, dx,
                       y, dy, filtering);
    return 0;
  }
  if (filtering) {
    ScaleRGBBilinearDown(src_width, abs_src_height, dst_width, dst_height,
                         src_stride_rgb, dst_stride_rgb, src_rgb, dst_rgb, x,
                         dx, y, dy, filtering);
    return 0;
  }
  ScaleRGBSimple(src_width, abs_src_height, dst_width, dst_height,
                 src_stride_rgb, dst_stride_rgb, src_rgb, dst_rgb, x, dx, y,
                 dy);
  return 0;
}

#ifdef __cplusplus
}  // extern "C"
}  // namespace libyuv
#endif

LIBYUV_OPTIMIZE_SIZE_END
