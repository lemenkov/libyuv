/*
 *  Copyright 2020 The LibYuv Project Authors. All rights reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS. All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#include "libyuv/scale_uv.h"

#include <assert.h>
#include <limits.h>
#include <stdint.h>
#include <string.h>

#include "libyuv/cpu_id.h"
#include "libyuv/planar_functions.h"  // For CopyUV
#include "libyuv/row.h"
#include "libyuv/scale_row.h"

#ifdef __cplusplus
namespace libyuv {
extern "C" {
#endif

// Macros to enable specialized scalers

#ifndef HAS_SCALEUVDOWN2
#define HAS_SCALEUVDOWN2 1
#endif
#ifndef HAS_SCALEUVDOWN4BOX
#define HAS_SCALEUVDOWN4BOX 1
#endif
#ifndef HAS_SCALEUVDOWNEVEN
#define HAS_SCALEUVDOWNEVEN 1
#endif
#ifndef HAS_SCALEUVBOX
#define HAS_SCALEUVBOX 1
#endif
#ifndef HAS_SCALEUVBILINEARDOWN
#define HAS_SCALEUVBILINEARDOWN 1
#endif
#ifndef HAS_SCALEUVBILINEARUP
#define HAS_SCALEUVBILINEARUP 1
#endif
#ifndef HAS_UVCOPY
#define HAS_UVCOPY 1
#endif
#ifndef HAS_SCALEPLANEVERTICAL
#define HAS_SCALEPLANEVERTICAL 1
#endif

#define MIN1(x) ((x) < 1 ? 1 : (x))

typedef void (*SplitUVRow_16Func)(const uint16_t* src_uv,
                                  uint16_t* dst_u,
                                  uint16_t* dst_v,
                                  int depth,
                                  int width);
typedef void (*MergeUVRow_16Func)(const uint16_t* src_u,
                                  const uint16_t* src_v,
                                  uint16_t* dst_uv,
                                  int depth,
                                  int width);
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
typedef void (*InterpolateRow_16Func)(uint16_t* dst_ptr,
                                      const uint16_t* src_ptr,
                                      ptrdiff_t src_stride,
                                      int dst_width,
                                      int source_y_fraction);
typedef void (*ScaleAddRow_16Func)(const uint16_t* src_ptr,
                                   uint32_t* dst_ptr,
                                   int src_width);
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

static SplitUVRow_16Func GetSplitUVRow_16(int width) {
  SplitUVRow_16Func SplitUVRow = SplitUVRow_16_C;
#if defined(HAS_SPLITUVROW_16_AVX2)
  if (TestCpuFlag(kCpuHasAVX2)) {
    SplitUVRow = SplitUVRow_16_Any_AVX2;
    if (IS_ALIGNED(width, 16)) {
      SplitUVRow = SplitUVRow_16_AVX2;
    }
  }
#endif
#if defined(HAS_SPLITUVROW_16_AVX512BW)
  if (TestCpuFlag(kCpuHasAVX512BW | kCpuHasAVX512VL) ==
      (kCpuHasAVX512BW | kCpuHasAVX512VL)) {
    SplitUVRow = SplitUVRow_16_AVX512BW;
  }
#endif
#if defined(HAS_SPLITUVROW_16_NEON)
  if (TestCpuFlag(kCpuHasNEON)) {
    SplitUVRow = SplitUVRow_16_Any_NEON;
    if (IS_ALIGNED(width, 8)) {
      SplitUVRow = SplitUVRow_16_NEON;
    }
  }
#endif
#if defined(HAS_SPLITUVROW_16_SVE2)
  if (TestCpuFlag(kCpuHasSVE2)) {
    SplitUVRow = SplitUVRow_16_SVE2;
  }
#endif
// Avoid per-row SME/NEON streaming transitions inside row-wise scaling loops.
#if defined(HAS_SPLITUVROW_16_HVX)
  if (TestCpuFlag(kCpuHasHVX)) {
    SplitUVRow = SplitUVRow_16_HVX;
  }
#endif
#if defined(HAS_SPLITUVROW_16_RVV)
  if (TestCpuFlag(kCpuHasRVV)) {
    SplitUVRow = SplitUVRow_16_RVV;
  }
#endif
#if defined(HAS_SPLITUVROW_16_LSX)
  if (TestCpuFlag(kCpuHasLSX)) {
    SplitUVRow = SplitUVRow_16_Any_LSX;
    if (IS_ALIGNED(width, 8)) {
      SplitUVRow = SplitUVRow_16_LSX;
    }
  }
#endif
#if defined(HAS_SPLITUVROW_16_LASX)
  if (TestCpuFlag(kCpuHasLASX)) {
    SplitUVRow = SplitUVRow_16_Any_LASX;
    if (IS_ALIGNED(width, 16)) {
      SplitUVRow = SplitUVRow_16_LASX;
    }
  }
#endif
#if defined(HAS_SPLITUVROW_16_WASMSIMD)
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    SplitUVRow = SplitUVRow_16_Any_WASMSIMD;
    if (IS_ALIGNED(width, 8)) {
      SplitUVRow = SplitUVRow_16_WASMSIMD;
    }
  }
#endif
  (void)width;
  return SplitUVRow;
}

static MergeUVRow_16Func GetMergeUVRow_16(int width) {
  MergeUVRow_16Func MergeUVRow = MergeUVRow_16_C;
#if defined(HAS_MERGEUVROW_16_AVX2)
  if (TestCpuFlag(kCpuHasAVX2)) {
    MergeUVRow = MergeUVRow_16_Any_AVX2;
    if (IS_ALIGNED(width, 8)) {
      MergeUVRow = MergeUVRow_16_AVX2;
    }
  }
#endif
#if defined(HAS_MERGEUVROW_16_AVX512BW)
  if (TestCpuFlag(kCpuHasAVX512BW)) {
    MergeUVRow = MergeUVRow_16_AVX512BW;
  }
#endif
#if defined(HAS_MERGEUVROW_16_NEON)
  if (TestCpuFlag(kCpuHasNEON)) {
    MergeUVRow = MergeUVRow_16_Any_NEON;
    if (IS_ALIGNED(width, 8)) {
      MergeUVRow = MergeUVRow_16_NEON;
    }
  }
#endif
#if defined(HAS_MERGEUVROW_16_SVE2)
  if (TestCpuFlag(kCpuHasSVE2)) {
    MergeUVRow = MergeUVRow_16_SVE2;
  }
#endif
#if defined(HAS_MERGEUVROW_16_RVV)
  if (TestCpuFlag(kCpuHasRVV)) {
    MergeUVRow = MergeUVRow_16_RVV;
  }
#endif
// Avoid per-row SME/NEON streaming transitions inside row-wise scaling loops.
#if defined(HAS_MERGEUVROW_16_HVX)
  if (TestCpuFlag(kCpuHasHVX)) {
    MergeUVRow = MergeUVRow_16_HVX;
  }
#endif
#if defined(HAS_MERGEUVROW_16_LSX)
  if (TestCpuFlag(kCpuHasLSX)) {
    MergeUVRow = MergeUVRow_16_Any_LSX;
    if (IS_ALIGNED(width, 8)) {
      MergeUVRow = MergeUVRow_16_LSX;
    }
  }
#endif
#if defined(HAS_MERGEUVROW_16_LASX)
  if (TestCpuFlag(kCpuHasLASX)) {
    MergeUVRow = MergeUVRow_16_Any_LASX;
    if (IS_ALIGNED(width, 16)) {
      MergeUVRow = MergeUVRow_16_LASX;
    }
  }
#endif
#if defined(HAS_MERGEUVROW_16_WASMSIMD)
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    MergeUVRow = MergeUVRow_16_Any_WASMSIMD;
    if (IS_ALIGNED(width, 8)) {
      MergeUVRow = MergeUVRow_16_WASMSIMD;
    }
  }
#endif
  (void)width;
  return MergeUVRow;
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

static ScaleRowDown2_16Func GetScaleRowDown2_16(int dst_width) {
  ScaleRowDown2_16Func ScaleRowDown2 = ScaleRowDown2_16_C;
#if defined(HAS_SCALEROWDOWN2_16_NEON)
  if (TestCpuFlag(kCpuHasNEON)) {
    ScaleRowDown2 = ScaleRowDown2_16_Any_NEON;
    if (IS_ALIGNED(dst_width, 16)) {
      ScaleRowDown2 = ScaleRowDown2_16_NEON;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN2_16_SME)
  if (TestCpuFlag(kCpuHasSME)) {
    ScaleRowDown2 = ScaleRowDown2_16_SME;
  }
#endif
#if defined(HAS_SCALEROWDOWN2_16_SSE2)
  if (TestCpuFlag(kCpuHasSSE2)) {
    ScaleRowDown2 = ScaleRowDown2_16_Any_SSE2;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleRowDown2 = ScaleRowDown2_16_SSE2;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN2_16_AVX2)
  if (TestCpuFlag(kCpuHasAVX2)) {
    ScaleRowDown2 = ScaleRowDown2_16_Any_AVX2;
    if (IS_ALIGNED(dst_width, 16)) {
      ScaleRowDown2 = ScaleRowDown2_16_AVX2;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN2_16_AVX512BW)
  if (TestCpuFlag(kCpuHasAVX512BW)) {
    ScaleRowDown2 = ScaleRowDown2_16_AVX512BW;
  }
#endif
#if defined(HAS_SCALEROWDOWN2_16_LSX)
  if (TestCpuFlag(kCpuHasLSX)) {
    ScaleRowDown2 = ScaleRowDown2_16_Any_LSX;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleRowDown2 = ScaleRowDown2_16_LSX;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN2_16_LASX)
  if (TestCpuFlag(kCpuHasLASX)) {
    ScaleRowDown2 = ScaleRowDown2_16_Any_LASX;
    if (IS_ALIGNED(dst_width, 16)) {
      ScaleRowDown2 = ScaleRowDown2_16_LASX;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN2_16_RVV)
  if (TestCpuFlag(kCpuHasRVV)) {
    ScaleRowDown2 = ScaleRowDown2_16_RVV;
  }
#endif
#if defined(HAS_SCALEROWDOWN2_16_WASMSIMD)
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    ScaleRowDown2 = ScaleRowDown2_16_Any_WASMSIMD;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleRowDown2 = ScaleRowDown2_16_WASMSIMD;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN2_16_HVX)
  if (TestCpuFlag(kCpuHasHVX)) {
    ScaleRowDown2 = ScaleRowDown2_16_HVX;
  }
#endif
  (void)dst_width;
  return ScaleRowDown2;
}

static ScaleRowDown2_16Func GetScaleRowDown2Box_16(int dst_width) {
  ScaleRowDown2_16Func ScaleRowDown2Box = ScaleRowDown2Box_16_C;
#if defined(HAS_SCALEROWDOWN2_16_NEON)
  if (TestCpuFlag(kCpuHasNEON)) {
    ScaleRowDown2Box = ScaleRowDown2Box_16_Any_NEON;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleRowDown2Box = ScaleRowDown2Box_16_NEON;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN2_16_SSE2)
  if (TestCpuFlag(kCpuHasSSE2)) {
    ScaleRowDown2Box = ScaleRowDown2Box_16_Any_SSE2;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleRowDown2Box = ScaleRowDown2Box_16_SSE2;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN2_16_AVX2)
  if (TestCpuFlag(kCpuHasAVX2)) {
    ScaleRowDown2Box = ScaleRowDown2Box_16_Any_AVX2;
    if (IS_ALIGNED(dst_width, 16)) {
      ScaleRowDown2Box = ScaleRowDown2Box_16_AVX2;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN2_16_AVX512BW)
  if (TestCpuFlag(kCpuHasAVX512BW)) {
    ScaleRowDown2Box = ScaleRowDown2Box_16_AVX512BW;
  }
#endif
#if defined(HAS_SCALEROWDOWN2_16_LSX)
  if (TestCpuFlag(kCpuHasLSX)) {
    ScaleRowDown2Box = ScaleRowDown2Box_16_Any_LSX;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleRowDown2Box = ScaleRowDown2Box_16_LSX;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN2_16_LASX)
  if (TestCpuFlag(kCpuHasLASX)) {
    ScaleRowDown2Box = ScaleRowDown2Box_16_Any_LASX;
    if (IS_ALIGNED(dst_width, 16)) {
      ScaleRowDown2Box = ScaleRowDown2Box_16_LASX;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN2BOX_16_RVV)
  if (TestCpuFlag(kCpuHasRVV)) {
    ScaleRowDown2Box = ScaleRowDown2Box_16_RVV;
  }
#endif
#if defined(HAS_SCALEROWDOWN2_16_WASMSIMD)
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    ScaleRowDown2Box = ScaleRowDown2Box_16_Any_WASMSIMD;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleRowDown2Box = ScaleRowDown2Box_16_WASMSIMD;
    }
  }
#endif
#if defined(HAS_SCALEROWDOWN2_16_HVX)
  if (TestCpuFlag(kCpuHasHVX)) {
    ScaleRowDown2Box = ScaleRowDown2Box_16_HVX;
  }
#endif
  (void)dst_width;
  return ScaleRowDown2Box;
}

static InterpolateRow_16Func GetInterpolateRow_16(int width) {
  InterpolateRow_16Func InterpolateRow = InterpolateRow_16_C;
#if defined(HAS_INTERPOLATEROW_16_AVX2)
  if (TestCpuFlag(kCpuHasAVX2)) {
    InterpolateRow = InterpolateRow_16_Any_AVX2;
    if (IS_ALIGNED(width, 16)) {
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
    if (IS_ALIGNED(width, 8)) {
      InterpolateRow = InterpolateRow_16_NEON;
    }
  }
#endif
#if defined(HAS_INTERPOLATEROW_16_SVE2)
  if (TestCpuFlag(kCpuHasSVE2)) {
    InterpolateRow = InterpolateRow_16_SVE2;
  }
#endif
// Avoid per-row SME/NEON streaming transitions inside row-wise scaling loops.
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
    if (IS_ALIGNED(width, 8)) {
      InterpolateRow = InterpolateRow_16_WASMSIMD;
    }
  }
#endif
#if defined(HAS_INTERPOLATEROW_16_LSX)
  if (TestCpuFlag(kCpuHasLSX)) {
    InterpolateRow = InterpolateRow_16_Any_LSX;
    if (IS_ALIGNED(width, 8)) {
      InterpolateRow = InterpolateRow_16_LSX;
    }
  }
#endif
#if defined(HAS_INTERPOLATEROW_16_LASX)
  if (TestCpuFlag(kCpuHasLASX)) {
    InterpolateRow = InterpolateRow_16_Any_LASX;
    if (IS_ALIGNED(width, 16)) {
      InterpolateRow = InterpolateRow_16_LASX;
    }
  }
#endif
  (void)width;
  return InterpolateRow;
}

static ScaleAddRow_16Func GetScaleAddRow_16(int width) {
  ScaleAddRow_16Func ScaleAddRow = ScaleAddRow_16_C;
#if defined(HAS_SCALEADDROW_16_SSE2)
  if (TestCpuFlag(kCpuHasSSE2)) {
    ScaleAddRow = ScaleAddRow_16_Any_SSE2;
    if (IS_ALIGNED(width, 8)) {
      ScaleAddRow = ScaleAddRow_16_SSE2;
    }
  }
#endif
#if defined(HAS_SCALEADDROW_16_AVX2)
  if (TestCpuFlag(kCpuHasAVX2)) {
    ScaleAddRow = ScaleAddRow_16_Any_AVX2;
    if (IS_ALIGNED(width, 16)) {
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
    if (IS_ALIGNED(width, 8)) {
      ScaleAddRow = ScaleAddRow_16_NEON;
    }
  }
#endif
#if defined(HAS_SCALEADDROW_16_LSX)
  if (TestCpuFlag(kCpuHasLSX)) {
    ScaleAddRow = ScaleAddRow_16_Any_LSX;
    if (IS_ALIGNED(width, 8)) {
      ScaleAddRow = ScaleAddRow_16_LSX;
    }
  }
#endif
#if defined(HAS_SCALEADDROW_16_LASX)
  if (TestCpuFlag(kCpuHasLASX)) {
    ScaleAddRow = ScaleAddRow_16_Any_LASX;
    if (IS_ALIGNED(width, 16)) {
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
    if (IS_ALIGNED(width, 8)) {
      ScaleAddRow = ScaleAddRow_16_WASMSIMD;
    }
  }
#endif
  (void)width;
  return ScaleAddRow;
}

// ScaleUV, 1/2
// This is an optimized version for scaling down a UV to 1/2 of
// its original size.
#if HAS_SCALEUVDOWN2
static void ScaleUVDown2(int src_width,
                         int src_height,
                         int dst_width,
                         int dst_height,
                         ptrdiff_t src_stride,
                         ptrdiff_t dst_stride,
                         const uint8_t* src_uv,
                         uint8_t* dst_uv,
                         int x,
                         int dx,
                         int y,
                         int dy,
                         enum FilterMode filtering) {
  int j;
  ptrdiff_t row_stride = src_stride * (dy >> 16);
  void (*ScaleUVRowDown2)(const uint8_t* src_uv, ptrdiff_t src_stride,
                          uint8_t* dst_uv, int dst_width) =
      ScaleUVRowDown2Box_C;
  (void)src_width;
  (void)src_height;
  (void)dx;
  assert(dx == 65536 * 2);      // Test scale factor of 2.
  assert((dy & 0x1ffff) == 0);  // Test vertical scale is multiple of 2.
  // Advance to odd row, even column.
  if (!filtering) {
    src_uv += (y >> 16) * src_stride + ((x >> 16) - 1) * 2;
    // An 8-bit UV pixel is 2 bytes, identical to a uint16_t pixel for point
    // sampling when pointers and strides are 2-byte aligned.
    if ((((uintptr_t)src_uv | (uintptr_t)dst_uv | (uintptr_t)row_stride |
          (uintptr_t)dst_stride) &
         1) == 0) {
      ScaleRowDown2_16Func ScaleRowDown2_16 = GetScaleRowDown2_16(dst_width);
      for (j = 0; j < dst_height; ++j) {
        ScaleRowDown2_16((const uint16_t*)src_uv, 0, (uint16_t*)dst_uv,
                         dst_width);
        src_uv += row_stride;
        dst_uv += dst_stride;
      }
      return;
    }
    for (j = 0; j < dst_height; ++j) {
      ScaleUVRowDown2_C(src_uv, 0, dst_uv, dst_width);
      src_uv += row_stride;
      dst_uv += dst_stride;
    }
    return;
  }
  src_uv += (y >> 16) * src_stride + (x >> 16) * 2;

#if defined(HAS_SCALEUVROWDOWN2BOX_AVX2)
  if (TestCpuFlag(kCpuHasAVX2)) {
    ScaleUVRowDown2 = ScaleUVRowDown2Box_Any_AVX2;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleUVRowDown2 = ScaleUVRowDown2Box_AVX2;
    }
  }
#endif
#if defined(HAS_SCALEUVROWDOWN2BOX_NEON)
  if (TestCpuFlag(kCpuHasNEON)) {
    ScaleUVRowDown2 = ScaleUVRowDown2Box_Any_NEON;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleUVRowDown2 = ScaleUVRowDown2Box_NEON;
    }
  }
#endif
#if defined(HAS_SCALEUVROWDOWN2BOX_SME)
  if (TestCpuFlag(kCpuHasSME)) {
    ScaleUVRowDown2 = ScaleUVRowDown2Box_SME;
  }
#endif
#if defined(HAS_SCALEUVROWDOWN2BOX_RVV)
  if (TestCpuFlag(kCpuHasRVV)) {
    ScaleUVRowDown2 = ScaleUVRowDown2Box_RVV;
  }
#endif
#if defined(HAS_SCALEUVROWDOWN2BOX_HVX)
  if (TestCpuFlag(kCpuHasHVX)) {
    ScaleUVRowDown2 = ScaleUVRowDown2Box_HVX;
  }
#endif
#if defined(HAS_SCALEUVROWDOWN2BOX_WASMSIMD)
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    ScaleUVRowDown2 = ScaleUVRowDown2Box_Any_WASMSIMD;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleUVRowDown2 = ScaleUVRowDown2Box_WASMSIMD;
    }
  }
#endif
#if defined(HAS_SCALEUVROWDOWN2BOX_LSX)
  if (TestCpuFlag(kCpuHasLSX)) {
    ScaleUVRowDown2 = ScaleUVRowDown2Box_Any_LSX;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleUVRowDown2 = ScaleUVRowDown2Box_LSX;
    }
  }
#endif
#if defined(HAS_SCALEUVROWDOWN2BOX_LASX)
  if (TestCpuFlag(kCpuHasLASX)) {
    ScaleUVRowDown2 = ScaleUVRowDown2Box_Any_LASX;
    if (IS_ALIGNED(dst_width, 16)) {
      ScaleUVRowDown2 = ScaleUVRowDown2Box_LASX;
    }
  }
#endif

  if (filtering == kFilterLinear) {
    src_stride = 0;
  }
  for (j = 0; j < dst_height; ++j) {
    ScaleUVRowDown2(src_uv, src_stride, dst_uv, dst_width);
    src_uv += row_stride;
    dst_uv += dst_stride;
  }
}

static int ScaleUVDown2_16(int src_width,
                           int src_height,
                           int dst_width,
                           int dst_height,
                           ptrdiff_t src_stride,
                           ptrdiff_t dst_stride,
                           const uint16_t* src_uv,
                           uint16_t* dst_uv,
                           int x,
                           int dx,
                           int y,
                           int dy,
                           enum FilterMode filtering,
                           int depth) {
  int j;
  ptrdiff_t row_stride = src_stride * (dy >> 16);
  (void)src_width;
  (void)src_height;
  (void)dx;
  assert(dx == 65536 * 2);      // Test scale factor of 2.
  assert((dy & 0x1ffff) == 0);  // Test vertical scale is multiple of 2.
  // Advance to odd row, even column.
  if (!filtering) {
    src_uv += (y >> 16) * src_stride + ((x >> 16) - 1) * 2;
    // A 16-bit UV pixel is 4 bytes, identical to ARGB for point sampling.
    void (*ScaleARGBRowDown2)(const uint8_t* src_argb, ptrdiff_t src_stride,
                              uint8_t* dst_argb, int dst_width) =
        ScaleARGBRowDown2_C;
#if defined(HAS_SCALEARGBROWDOWN2_AVX2)
    if (TestCpuFlag(kCpuHasAVX2)) {
      ScaleARGBRowDown2 = ScaleARGBRowDown2_Any_AVX2;
      if (IS_ALIGNED(dst_width, 8)) {
        ScaleARGBRowDown2 = ScaleARGBRowDown2_AVX2;
      }
    }
#endif
#if defined(HAS_SCALEARGBROWDOWN2_AVX512BW)
    if (TestCpuFlag(kCpuHasAVX512BW)) {
      ScaleARGBRowDown2 = ScaleARGBRowDown2_AVX512BW;
    }
#endif
#if defined(HAS_SCALEARGBROWDOWN2_NEON)
    if (TestCpuFlag(kCpuHasNEON)) {
      ScaleARGBRowDown2 = ScaleARGBRowDown2_Any_NEON;
      if (IS_ALIGNED(dst_width, 8)) {
        ScaleARGBRowDown2 = ScaleARGBRowDown2_NEON;
      }
    }
#endif
#if defined(HAS_SCALEARGBROWDOWN2_SME)
    if (TestCpuFlag(kCpuHasSME)) {
      ScaleARGBRowDown2 = ScaleARGBRowDown2_SME;
    }
#endif
#if defined(HAS_SCALEARGBROWDOWN2_LSX)
    if (TestCpuFlag(kCpuHasLSX)) {
      ScaleARGBRowDown2 = ScaleARGBRowDown2_Any_LSX;
      if (IS_ALIGNED(dst_width, 4)) {
        ScaleARGBRowDown2 = ScaleARGBRowDown2_LSX;
      }
    }
#endif
#if defined(HAS_SCALEARGBROWDOWN2_LASX)
    if (TestCpuFlag(kCpuHasLASX)) {
      ScaleARGBRowDown2 = ScaleARGBRowDown2_Any_LASX;
      if (IS_ALIGNED(dst_width, 8)) {
        ScaleARGBRowDown2 = ScaleARGBRowDown2_LASX;
      }
    }
#endif
#if defined(HAS_SCALEARGBROWDOWN2_RVV)
    if (TestCpuFlag(kCpuHasRVV)) {
      ScaleARGBRowDown2 = ScaleARGBRowDown2_RVV;
    }
#endif
#if defined(HAS_SCALEARGBROWDOWN2_WASMSIMD)
    if (TestCpuFlag(kCpuHasWASMSIMD)) {
      ScaleARGBRowDown2 = ScaleARGBRowDown2_Any_WASMSIMD;
      if (IS_ALIGNED(dst_width, 4)) {
        ScaleARGBRowDown2 = ScaleARGBRowDown2_WASMSIMD;
      }
    }
#endif
#if defined(HAS_SCALEARGBROWDOWN2_HVX)
    if (TestCpuFlag(kCpuHasHVX)) {
      ScaleARGBRowDown2 = ScaleARGBRowDown2_HVX;
    }
#endif
    for (j = 0; j < dst_height; ++j) {
      ScaleARGBRowDown2((const uint8_t*)src_uv, 0, (uint8_t*)dst_uv, dst_width);
      src_uv += row_stride;
      dst_uv += dst_stride;
    }
    return 0;
  }

  src_uv += (y >> 16) * src_stride + (x >> 16) * 2;
  {
    const int src_row_pixels = dst_width * 2;
    SplitUVRow_16Func SplitUVRow = NULL;
    ScaleRowDown2_16Func ScaleRowDown2Box = NULL;
    MergeUVRow_16Func MergeUVRow = NULL;
    int use_c_down2 = 0;
#if defined(__aarch64__)
    // For full 16-bit UV (depth == 16) on AArch64, the compiler
    // auto-vectorizes ScaleUVRowDown2Box_16_C directly to single-pass NEON
    // ld4/uaddl/st2, which is faster than 3-pass split/down2/merge.
    use_c_down2 = (depth == 16);
#endif
    if (!use_c_down2) {
      SplitUVRow = GetSplitUVRow_16(src_row_pixels);
      ScaleRowDown2Box = GetScaleRowDown2Box_16(dst_width);
      MergeUVRow = GetMergeUVRow_16(dst_width);
      // Avoid split/merge overhead when depth == 16 and SIMD is unavailable
      // (e.g. x86 SSE2 without AVX2).
      use_c_down2 =
          (depth == 16 &&
           (SplitUVRow == SplitUVRow_16_C || MergeUVRow == MergeUVRow_16_C ||
            ScaleRowDown2Box == ScaleRowDown2Box_16_C));
    }
    if (use_c_down2) {
      const ptrdiff_t box_stride =
          (filtering == kFilterLinear) ? 0 : src_stride;
      for (j = 0; j < dst_height; ++j) {
        ScaleUVRowDown2Box_16_C(src_uv, box_stride, dst_uv, dst_width);
        src_uv += row_stride;
        dst_uv += dst_stride;
      }
      return 0;
    }
    const int src_tmp_stride = (src_row_pixels + 31) & ~31;
    const int dst_tmp_stride = (dst_width + 31) & ~31;
    const size_t buf_words =
        (size_t)src_tmp_stride * 4 + (size_t)dst_tmp_stride * 2;
    align_buffer_64(row_buf, buf_words * sizeof(uint16_t));
    if (!row_buf) {
      return 1;
    }
    uint16_t* u0 = (uint16_t*)row_buf;
    uint16_t* v0 = u0 + (ptrdiff_t)src_tmp_stride * 2;
    uint16_t* du = v0 + (ptrdiff_t)src_tmp_stride * 2;
    uint16_t* dv = du + dst_tmp_stride;
    const ptrdiff_t row2_offset = (filtering == kFilterLinear) ? 0 : src_stride;

    for (j = 0; j < dst_height; ++j) {
      SplitUVRow(src_uv, u0, v0, depth, src_row_pixels);
      SplitUVRow(src_uv + row2_offset, u0 + src_tmp_stride, v0 + src_tmp_stride,
                 depth, src_row_pixels);
      ScaleRowDown2Box(u0, src_tmp_stride, du, dst_width);
      ScaleRowDown2Box(v0, src_tmp_stride, dv, dst_width);
      MergeUVRow(du, dv, dst_uv, depth, dst_width);
      src_uv += row_stride;
      dst_uv += dst_stride;
    }
    free_aligned_buffer_64(row_buf);
  }
  return 0;
}
#endif  // HAS_SCALEUVDOWN2

// ScaleUV, 1/4
// This is an optimized version for scaling down a UV to 1/4 of
// its original size.
#if HAS_SCALEUVDOWN4BOX
static int ScaleUVDown4Box(int src_width,
                           int src_height,
                           int dst_width,
                           int dst_height,
                           ptrdiff_t src_stride,
                           ptrdiff_t dst_stride,
                           const uint8_t* src_uv,
                           uint8_t* dst_uv,
                           int x,
                           int dx,
                           int y,
                           int dy) {
  int j;
  // Allocate 2 rows of UV.
  const int row_size = (dst_width * 2 * 2 + 15) & ~15;
  align_buffer_64(row, row_size * 2);
  if (!row)
    return 1;
  ptrdiff_t row_stride = src_stride * (dy >> 16);
  void (*ScaleUVRowDown2)(const uint8_t* src_uv, ptrdiff_t src_stride,
                          uint8_t* dst_uv, int dst_width) =
      ScaleUVRowDown2Box_C;
  // Advance to odd row, even column.
  src_uv += (y >> 16) * src_stride + (x >> 16) * 2;
  (void)src_width;
  (void)src_height;
  (void)dx;
  assert(dx == 65536 * 4);      // Test scale factor of 4.
  assert((dy & 0x3ffff) == 0);  // Test vertical scale is multiple of 4.

#if defined(HAS_SCALEUVROWDOWN2BOX_AVX2)
  if (TestCpuFlag(kCpuHasAVX2)) {
    ScaleUVRowDown2 = ScaleUVRowDown2Box_Any_AVX2;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleUVRowDown2 = ScaleUVRowDown2Box_AVX2;
    }
  }
#endif
#if defined(HAS_SCALEUVROWDOWN2BOX_NEON)
  if (TestCpuFlag(kCpuHasNEON)) {
    ScaleUVRowDown2 = ScaleUVRowDown2Box_Any_NEON;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleUVRowDown2 = ScaleUVRowDown2Box_NEON;
    }
  }
#endif
#if defined(HAS_SCALEUVROWDOWN2BOX_SME)
  if (TestCpuFlag(kCpuHasSME)) {
    ScaleUVRowDown2 = ScaleUVRowDown2Box_SME;
  }
#endif
#if defined(HAS_SCALEUVROWDOWN2BOX_RVV)
  if (TestCpuFlag(kCpuHasRVV)) {
    ScaleUVRowDown2 = ScaleUVRowDown2Box_RVV;
  }
#endif
#if defined(HAS_SCALEUVROWDOWN2BOX_HVX)
  if (TestCpuFlag(kCpuHasHVX)) {
    ScaleUVRowDown2 = ScaleUVRowDown2Box_HVX;
  }
#endif
#if defined(HAS_SCALEUVROWDOWN2BOX_WASMSIMD)
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    ScaleUVRowDown2 = ScaleUVRowDown2Box_Any_WASMSIMD;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleUVRowDown2 = ScaleUVRowDown2Box_WASMSIMD;
    }
  }
#endif
#if defined(HAS_SCALEUVROWDOWN2BOX_LSX)
  if (TestCpuFlag(kCpuHasLSX)) {
    ScaleUVRowDown2 = ScaleUVRowDown2Box_Any_LSX;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleUVRowDown2 = ScaleUVRowDown2Box_LSX;
    }
  }
#endif
#if defined(HAS_SCALEUVROWDOWN2BOX_LASX)
  if (TestCpuFlag(kCpuHasLASX)) {
    ScaleUVRowDown2 = ScaleUVRowDown2Box_Any_LASX;
    if (IS_ALIGNED(dst_width, 16)) {
      ScaleUVRowDown2 = ScaleUVRowDown2Box_LASX;
    }
  }
#endif

  for (j = 0; j < dst_height; ++j) {
    ScaleUVRowDown2(src_uv, src_stride, row, dst_width * 2);
    ScaleUVRowDown2(src_uv + src_stride * 2, src_stride, row + row_size,
                    dst_width * 2);
    ScaleUVRowDown2(row, row_size, dst_uv, dst_width);
    src_uv += row_stride;
    dst_uv += dst_stride;
  }
  free_aligned_buffer_64(row);
  return 0;
}

static int ScaleUVDown4Box_16(int src_width,
                              int src_height,
                              int dst_width,
                              int dst_height,
                              ptrdiff_t src_stride,
                              ptrdiff_t dst_stride,
                              const uint16_t* src_uv,
                              uint16_t* dst_uv,
                              int x,
                              int dx,
                              int y,
                              int dy,
                              int depth) {
  int j;
  const int src_row_pixels = dst_width * 4;
  const int mid_pixels = dst_width * 2;
  ptrdiff_t row_stride = src_stride * (dy >> 16);
  // Advance to odd row, even column.
  src_uv += (y >> 16) * src_stride + (x >> 16) * 2;
  (void)src_width;
  (void)src_height;
  (void)dx;
  assert(dx == 65536 * 4);      // Test scale factor of 4.
  assert((dy & 0x3ffff) == 0);  // Test vertical scale is multiple of 4.

  SplitUVRow_16Func SplitUVRow = NULL;
  ScaleRowDown2_16Func ScaleRowDown2BoxMid = NULL;
  ScaleRowDown2_16Func ScaleRowDown2BoxDst = NULL;
  MergeUVRow_16Func MergeUVRow = NULL;
  int use_c_down2 = 0;
#if defined(__aarch64__)
  use_c_down2 = (depth == 16);
#endif
  if (!use_c_down2) {
    SplitUVRow = GetSplitUVRow_16(src_row_pixels);
    ScaleRowDown2BoxMid = GetScaleRowDown2Box_16(mid_pixels);
    ScaleRowDown2BoxDst = GetScaleRowDown2Box_16(dst_width);
    MergeUVRow = GetMergeUVRow_16(dst_width);
    use_c_down2 =
        (depth == 16 &&
         (SplitUVRow == SplitUVRow_16_C || MergeUVRow == MergeUVRow_16_C ||
          ScaleRowDown2BoxMid == ScaleRowDown2Box_16_C));
  }
  if (use_c_down2) {
    const int row_words = (dst_width * 2 * 2 + 15) & ~15;
    align_buffer_64(mid_buf, (size_t)row_words * 2 * sizeof(uint16_t));
    if (!mid_buf) {
      return 1;
    }
    uint16_t* mid = (uint16_t*)mid_buf;
    for (j = 0; j < dst_height; ++j) {
      ScaleUVRowDown2Box_16_C(src_uv, src_stride, mid, mid_pixels);
      ScaleUVRowDown2Box_16_C(src_uv + src_stride * 2, src_stride,
                              mid + row_words, mid_pixels);
      ScaleUVRowDown2Box_16_C(mid, row_words, dst_uv, dst_width);
      src_uv += row_stride;
      dst_uv += dst_stride;
    }
    free_aligned_buffer_64(mid_buf);
    return 0;
  }

  {
    const int src_tmp_stride = (src_row_pixels + 31) & ~31;
    const int mid_tmp_stride = (mid_pixels + 31) & ~31;
    const int dst_tmp_stride = (dst_width + 31) & ~31;
    const size_t buf_words = (size_t)src_tmp_stride * 4 +
                             (size_t)mid_tmp_stride * 4 +
                             (size_t)dst_tmp_stride * 2;
    align_buffer_64(row, buf_words * sizeof(uint16_t));
    if (!row) {
      return 1;
    }
    uint16_t* u0 = (uint16_t*)row;
    uint16_t* v0 = u0 + (ptrdiff_t)src_tmp_stride * 2;
    uint16_t* mid_u0 = v0 + (ptrdiff_t)src_tmp_stride * 2;
    uint16_t* mid_v0 = mid_u0 + (ptrdiff_t)mid_tmp_stride * 2;
    uint16_t* du = mid_v0 + (ptrdiff_t)mid_tmp_stride * 2;
    uint16_t* dv = du + dst_tmp_stride;

    for (j = 0; j < dst_height; ++j) {
      SplitUVRow(src_uv, u0, v0, depth, src_row_pixels);
      SplitUVRow(src_uv + src_stride, u0 + src_tmp_stride, v0 + src_tmp_stride,
                 depth, src_row_pixels);
      ScaleRowDown2BoxMid(u0, src_tmp_stride, mid_u0, mid_pixels);
      ScaleRowDown2BoxMid(v0, src_tmp_stride, mid_v0, mid_pixels);

      SplitUVRow(src_uv + src_stride * 2, u0, v0, depth, src_row_pixels);
      SplitUVRow(src_uv + src_stride * 3, u0 + src_tmp_stride,
                 v0 + src_tmp_stride, depth, src_row_pixels);
      ScaleRowDown2BoxMid(u0, src_tmp_stride, mid_u0 + mid_tmp_stride,
                          mid_pixels);
      ScaleRowDown2BoxMid(v0, src_tmp_stride, mid_v0 + mid_tmp_stride,
                          mid_pixels);

      ScaleRowDown2BoxDst(mid_u0, mid_tmp_stride, du, dst_width);
      ScaleRowDown2BoxDst(mid_v0, mid_tmp_stride, dv, dst_width);
      MergeUVRow(du, dv, dst_uv, depth, dst_width);
      src_uv += row_stride;
      dst_uv += dst_stride;
    }
    free_aligned_buffer_64(row);
  }
  return 0;
}
#endif  // HAS_SCALEUVDOWN4BOX

// ScaleUV, any dimensions, box filter.
// The counterpart of ScalePlaneBox in scale.cc. Rows are summed into 16 bit
// accumulators, then each destination pixel averages its box of source pixels.
#if HAS_SCALEUVBOX
static void ScaleUVAddCols1_C(int dst_width,
                              int boxheight,
                              int x,
                              int dx,
                              const uint16_t* src_uv,
                              uint8_t* dst_uv) {
  int i, j;
  int boxwidth = MIN1(dx >> 16);
  int scaleval = 65536 / (boxwidth * boxheight);
  x >>= 16;
  for (i = 0; i < dst_width; ++i) {
    int u = 0;
    int v = 0;
    for (j = 0; j < boxwidth; ++j) {
      u += src_uv[(x + j) * 2];
      v += src_uv[(x + j) * 2 + 1];
    }
    x += boxwidth;
    *dst_uv++ = (uint8_t)(u * scaleval >> 16);
    *dst_uv++ = (uint8_t)(v * scaleval >> 16);
  }
}

static void ScaleUVAddCols2_C(int dst_width,
                              int boxheight,
                              int x,
                              int dx,
                              const uint16_t* src_uv,
                              uint8_t* dst_uv) {
  int i, j;
  int minboxwidth = dx >> 16;
  int scaletbl[2];
  scaletbl[0] = 65536 / (MIN1(minboxwidth) * boxheight);
  scaletbl[1] = 65536 / (MIN1(minboxwidth + 1) * boxheight);
  for (i = 0; i < dst_width; ++i) {
    int ix = x >> 16;
    int u = 0;
    int v = 0;
    int boxwidth;
    int scaleval;
    x += dx;
    boxwidth = MIN1((x >> 16) - ix);
    assert((boxwidth - minboxwidth == 0) || (boxwidth - minboxwidth == 1));
    scaleval = scaletbl[boxwidth - minboxwidth];
    for (j = 0; j < boxwidth; ++j) {
      u += src_uv[(ix + j) * 2];
      v += src_uv[(ix + j) * 2 + 1];
    }
    *dst_uv++ = (uint8_t)(u * scaleval >> 16);
    *dst_uv++ = (uint8_t)(v * scaleval >> 16);
  }
}

static int ScaleUVBox(int src_width,
                      int src_height,
                      int dst_width,
                      int dst_height,
                      ptrdiff_t src_stride,
                      ptrdiff_t dst_stride,
                      const uint8_t* src_uv,
                      uint8_t* dst_uv,
                      int x,
                      int dx,
                      int y,
                      int dy) {
  int j, k;
  const uint32_t max_y = (uint32_t)src_height << 16;
  // Sized on src_width to keep ScaleAddRow aligned.
  const int row_samples = src_width * 2;
  {
    // Row accumulator, two uint16_t per source pixel, plus two uint32_t per
    // source pixel for large boxes.
    const int large_box = ScaleBoxIsLarge(dx, dy);
    const int row16_size = (row_samples * 2 + 63) & ~63;
    align_buffer_64(row16, row16_size + (large_box ? row_samples * 4 : 0));
    if (!row16)
      return 1;
    uint32_t* row32 = (uint32_t*)(row16 + row16_size);
    {
      void (*ScaleUVAddCols)(int dst_width, int boxheight, int x, int dx,
                             const uint16_t* src_uv, uint8_t* dst_uv) =
          (dx & 0xffff) ? ScaleUVAddCols2_C : ScaleUVAddCols1_C;
      void (*ScaleUVAddCols3)(int dst_width, int scaleval,
                              const uint16_t* src_uv, uint8_t* dst_uv) = NULL;
      // Summing a row is position wise, so an interleaved UV row can be fed to
      // the plane accumulator as src_width * 2 samples.
      void (*ScaleAddRow)(const uint8_t* src_ptr, uint16_t* dst_ptr,
                          int src_width) = ScaleAddRow_C;
      if (dx == 0x30000) {
        ScaleUVAddCols3 = ScaleUVAddCols3_C;
#if defined(HAS_SCALEUVADDCOLS3_AVX2)
        if (TestCpuFlag(kCpuHasAVX2)) {
          ScaleUVAddCols3 = ScaleUVAddCols3_Any_AVX2;
          if (IS_ALIGNED(dst_width, 8)) {
            ScaleUVAddCols3 = ScaleUVAddCols3_AVX2;
          }
        }
#endif
#if defined(HAS_SCALEUVADDCOLS3_AVX512VBMI)
        if (TestCpuFlag(kCpuHasAVX512VBMI)) {
          ScaleUVAddCols3 = ScaleUVAddCols3_AVX512VBMI;
        }
#endif
#if defined(HAS_SCALEUVADDCOLS3_NEON)
        if (TestCpuFlag(kCpuHasNEON)) {
          ScaleUVAddCols3 = ScaleUVAddCols3_Any_NEON;
          if (IS_ALIGNED(dst_width, 8)) {
            ScaleUVAddCols3 = ScaleUVAddCols3_NEON;
          }
        }
#endif
#if defined(HAS_SCALEUVADDCOLS3_SME)
        if (TestCpuFlag(kCpuHasSME)) {
          ScaleUVAddCols3 = ScaleUVAddCols3_SME;
        }
#endif
#if defined(HAS_SCALEUVADDCOLS3_RVV)
        if (TestCpuFlag(kCpuHasRVV)) {
          ScaleUVAddCols3 = ScaleUVAddCols3_RVV;
        }
#endif
#if defined(HAS_SCALEUVADDCOLS3_LSX)
        if (TestCpuFlag(kCpuHasLSX)) {
          ScaleUVAddCols3 = ScaleUVAddCols3_Any_LSX;
          if (IS_ALIGNED(dst_width, 8)) {
            ScaleUVAddCols3 = ScaleUVAddCols3_LSX;
          }
        }
#endif
#if defined(HAS_SCALEUVADDCOLS3_LASX)
        if (TestCpuFlag(kCpuHasLASX)) {
          ScaleUVAddCols3 = ScaleUVAddCols3_Any_LASX;
          if (IS_ALIGNED(dst_width, 8)) {
            ScaleUVAddCols3 = ScaleUVAddCols3_LASX;
          }
        }
#endif
#if defined(HAS_SCALEUVADDCOLS3_WASMSIMD)
        if (TestCpuFlag(kCpuHasWASMSIMD)) {
          ScaleUVAddCols3 = ScaleUVAddCols3_Any_WASMSIMD;
          if (IS_ALIGNED(dst_width, 8)) {
            ScaleUVAddCols3 = ScaleUVAddCols3_WASMSIMD;
          }
        }
#endif
#if defined(HAS_SCALEUVADDCOLS3_HVX)
        if (TestCpuFlag(kCpuHasHVX)) {
          ScaleUVAddCols3 = ScaleUVAddCols3_HVX;
        }
#endif
      }
#if defined(HAS_SCALEADDROW_SSE2)
      if (TestCpuFlag(kCpuHasSSE2)) {
        ScaleAddRow = ScaleAddRow_Any_SSE2;
        if (IS_ALIGNED(row_samples, 16)) {
          ScaleAddRow = ScaleAddRow_SSE2;
        }
      }
#endif
#if defined(HAS_SCALEADDROW_AVX2)
      if (TestCpuFlag(kCpuHasAVX2)) {
        ScaleAddRow = ScaleAddRow_Any_AVX2;
        if (IS_ALIGNED(row_samples, 32)) {
          ScaleAddRow = ScaleAddRow_AVX2;
        }
      }
#endif
#if defined(HAS_SCALEADDROW_AVX512BW)
      if (TestCpuFlag(kCpuHasAVX512BW)) {
        ScaleAddRow = ScaleAddRow_AVX512BW;
      }
#endif
#if defined(HAS_SCALEADDROW_NEON)
      if (TestCpuFlag(kCpuHasNEON)) {
        ScaleAddRow = ScaleAddRow_Any_NEON;
        if (IS_ALIGNED(row_samples, 16)) {
          ScaleAddRow = ScaleAddRow_NEON;
        }
      }
#endif
#if defined(HAS_SCALEADDROW_LSX)
      if (TestCpuFlag(kCpuHasLSX)) {
        ScaleAddRow = ScaleAddRow_Any_LSX;
        if (IS_ALIGNED(row_samples, 16)) {
          ScaleAddRow = ScaleAddRow_LSX;
        }
      }
#endif
#if defined(HAS_SCALEADDROW_LASX)
      if (TestCpuFlag(kCpuHasLASX)) {
        ScaleAddRow = ScaleAddRow_Any_LASX;
        if (IS_ALIGNED(row_samples, 32)) {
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
        if (IS_ALIGNED(row_samples, 16)) {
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
        const uint8_t* src = src_uv + iy * src_stride;
        uy += dy;
        if (uy > max_y) {
          uy = max_y;
        }
        boxheight = MIN1((int)(uy >> 16) - iy);
        if (large_box) {
          ScaleAddRows_Large_C(src, src_stride, boxheight, row_samples,
                               (uint16_t*)(row16), row32, ScaleAddRow);
          ScaleAddCols_Large(dst_width, boxheight, x, dx, 2, row32, dst_uv);
          dst_uv += dst_stride;
          continue;
        }
        memset(row16, 0, row_samples * 2);
        for (k = 0; k < boxheight; ++k) {
          ScaleAddRow(src, (uint16_t*)(row16), row_samples);
          src += src_stride;
        }
        if (ScaleUVAddCols3 && boxheight <= 85) {
          ScaleUVAddCols3(dst_width, 65536 / (3 * boxheight),
                          (const uint16_t*)row16 + (ptrdiff_t)(x >> 16) * 2,
                          dst_uv);
        } else {
          ScaleUVAddCols(dst_width, boxheight, x, dx, (uint16_t*)(row16),
                         dst_uv);
        }
        dst_uv += dst_stride;
      }
    }
    free_aligned_buffer_64(row16);
  }
  return 0;
}

static void ScaleUVAddCols1_16_C(int dst_width,
                                 int boxheight,
                                 int x,
                                 int dx,
                                 const uint32_t* src_uv,
                                 uint16_t* dst_uv) {
  int i, j;
  int boxwidth = MIN1(dx >> 16);
  uint32_t scaleval = 65536u / (uint32_t)(boxwidth * boxheight);
  x >>= 16;
  if (boxwidth == 3) {
    const uint32_t* s = src_uv + (ptrdiff_t)x * 2;
    for (i = 0; i < dst_width; ++i) {
      uint32_t u = s[0] + s[2] + s[4];
      uint32_t v = s[1] + s[3] + s[5];
      s += 6;
      *dst_uv++ = (uint16_t)((u * scaleval) >> 16);
      *dst_uv++ = (uint16_t)((v * scaleval) >> 16);
    }
    return;
  }
  for (i = 0; i < dst_width; ++i) {
    uint32_t u = 0;
    uint32_t v = 0;
    for (j = 0; j < boxwidth; ++j) {
      u += src_uv[(x + j) * 2];
      v += src_uv[(x + j) * 2 + 1];
    }
    x += boxwidth;
    *dst_uv++ = (uint16_t)((u * scaleval) >> 16);
    *dst_uv++ = (uint16_t)((v * scaleval) >> 16);
  }
}

static void ScaleUVAddCols2_16_C(int dst_width,
                                 int boxheight,
                                 int x,
                                 int dx,
                                 const uint32_t* src_uv,
                                 uint16_t* dst_uv) {
  int i, j;
  int minboxwidth = dx >> 16;
  uint32_t scaletbl[2];
  scaletbl[0] = 65536u / (uint32_t)(MIN1(minboxwidth) * boxheight);
  scaletbl[1] = 65536u / (uint32_t)(MIN1(minboxwidth + 1) * boxheight);
  for (i = 0; i < dst_width; ++i) {
    int ix = x >> 16;
    uint32_t u = 0;
    uint32_t v = 0;
    int boxwidth;
    uint32_t scaleval;
    x += dx;
    boxwidth = MIN1((x >> 16) - ix);
    assert((boxwidth - minboxwidth == 0) || (boxwidth - minboxwidth == 1));
    scaleval = scaletbl[boxwidth - minboxwidth];
    for (j = 0; j < boxwidth; ++j) {
      u += src_uv[(ix + j) * 2];
      v += src_uv[(ix + j) * 2 + 1];
    }
    *dst_uv++ = (uint16_t)((u * scaleval) >> 16);
    *dst_uv++ = (uint16_t)((v * scaleval) >> 16);
  }
}

static int ScaleUVBox_16(int src_width,
                         int src_height,
                         int dst_width,
                         int dst_height,
                         ptrdiff_t src_stride,
                         ptrdiff_t dst_stride,
                         const uint16_t* src_uv,
                         uint16_t* dst_uv,
                         int x,
                         int dx,
                         int y,
                         int dy,
                         int depth) {
  int j, k;
  const uint32_t max_y = (uint32_t)src_height << 16;
  const int large_box = ScaleBoxIsLarge(dx, dy);
  const int row_samples = src_width * 2;
  const int dst_samples = dst_width * 2;
  const int src_tmp_stride = (row_samples + 31) & ~31;
  const int dst_tmp_stride = (dst_samples + 31) & ~31;
  const size_t row32_bytes = (size_t)src_tmp_stride * sizeof(uint32_t);
  const size_t lsb_bytes =
      (depth < 16)
          ? ((size_t)src_tmp_stride + (size_t)dst_tmp_stride) * sizeof(uint16_t)
          : 0;
  align_buffer_64(buf, row32_bytes + lsb_bytes);
  if (!buf) {
    return 1;
  }
  {
    uint32_t* row32 = (uint32_t*)buf;
    uint16_t* src_lsb = (depth < 16) ? (uint16_t*)(buf + row32_bytes) : NULL;
    uint16_t* dst_lsb = (depth < 16) ? (src_lsb + src_tmp_stride) : NULL;
    void (*ScaleUVAddCols)(int dst_width, int boxheight, int x, int dx,
                           const uint32_t* src_uv, uint16_t* dst_uv) =
        (dx & 0xffff) ? ScaleUVAddCols2_16_C : ScaleUVAddCols1_16_C;
    void (*ScaleAddCols_Large)(int dst_width, int boxheight, int x, int dx,
                               int channels, const uint32_t* src_ptr,
                               uint16_t* dst_ptr) = ScaleAddCols_Large_16_C;
#if defined(HAS_SCALEADDCOLS_LARGE_16_AVX2)
    if (TestCpuFlag(kCpuHasAVX2)) {
      ScaleAddCols_Large = ScaleAddCols_Large_16_AVX2;
    }
#endif
#if defined(HAS_SCALEADDCOLS_LARGE_16_NEON)
    if (TestCpuFlag(kCpuHasNEON)) {
      ScaleAddCols_Large = ScaleAddCols_Large_16_NEON;
    }
#endif
#if defined(HAS_SCALEADDCOLS_LARGE_16_RVV)
    if (TestCpuFlag(kCpuHasRVV)) {
      ScaleAddCols_Large = ScaleAddCols_Large_16_RVV;
    }
#endif
#if defined(HAS_SCALEADDCOLS_LARGE_16_HVX)
    if (TestCpuFlag(kCpuHasHVX)) {
      ScaleAddCols_Large = ScaleAddCols_Large_16_HVX;
    }
#endif
#if defined(HAS_SCALEADDCOLS_LARGE_16_WASMSIMD)
    if (TestCpuFlag(kCpuHasWASMSIMD)) {
      ScaleAddCols_Large = ScaleAddCols_Large_16_WASMSIMD;
    }
#endif
#if defined(HAS_SCALEADDCOLS_LARGE_16_LSX)
    if (TestCpuFlag(kCpuHasLSX)) {
      ScaleAddCols_Large = ScaleAddCols_Large_16_LSX;
    }
#endif
#if defined(HAS_SCALEADDCOLS_LARGE_16_LASX)
    if (TestCpuFlag(kCpuHasLASX)) {
      ScaleAddCols_Large = ScaleAddCols_Large_16_LASX;
    }
#endif
    ScaleAddRow_16Func ScaleAddRow = GetScaleAddRow_16(row_samples);
    DivideRow_16Func DivideRow =
        (depth < 16) ? GetDivideRow_16(row_samples) : NULL;
    MultiplyRow_16Func MultiplyRow =
        (depth < 16) ? GetMultiplyRow_16(dst_samples) : NULL;
    const int div_scale = 1 << depth;
    const int mul_scale = 1 << (16 - depth);

    uint32_t uy = y;
    for (j = 0; j < dst_height; ++j) {
      int boxheight;
      int iy = uy >> 16;
      const uint16_t* src = src_uv + iy * src_stride;
      uint16_t* out_row = (depth < 16) ? dst_lsb : dst_uv;
      uy += dy;
      if (uy > max_y) {
        uy = max_y;
      }
      boxheight = MIN1((int)(uy >> 16) - iy);
      memset(row32, 0, (size_t)row_samples * sizeof(uint32_t));
      for (k = 0; k < boxheight; ++k) {
        if (depth < 16) {
          DivideRow(src, src_lsb, div_scale, row_samples);
          ScaleAddRow(src_lsb, row32, row_samples);
        } else {
          ScaleAddRow(src, row32, row_samples);
        }
        src += src_stride;
      }
      if (large_box) {
        ScaleAddCols_Large(dst_width, boxheight, x, dx, 2, row32, out_row);
      } else {
        ScaleUVAddCols(dst_width, boxheight, x, dx, row32, out_row);
      }
      if (depth < 16) {
        MultiplyRow(dst_lsb, dst_uv, mul_scale, dst_samples);
      }
      dst_uv += dst_stride;
    }
  }
  free_aligned_buffer_64(buf);
  return 0;
}
#endif  // HAS_SCALEUVBOX

// ScaleUV Even
// This is an optimized version for scaling down a UV to even
// multiple of its original size.
#if HAS_SCALEUVDOWNEVEN
static void ScaleUVDownEven(int src_width,
                            int src_height,
                            int dst_width,
                            int dst_height,
                            ptrdiff_t src_stride,
                            ptrdiff_t dst_stride,
                            const uint8_t* src_uv,
                            uint8_t* dst_uv,
                            int x,
                            int dx,
                            int y,
                            int dy,
                            enum FilterMode filtering) {
  int j;
  int col_step = dx >> 16;
  ptrdiff_t row_stride = (dy >> 16) * src_stride;
  void (*ScaleUVRowDownEven)(const uint8_t* src_uv, ptrdiff_t src_stride,
                             int src_step, uint8_t* dst_uv, int dst_width) =
      filtering ? ScaleUVRowDownEvenBox_C : ScaleUVRowDownEven_C;
  (void)src_width;
  (void)src_height;
  assert(IS_ALIGNED(src_width, 2));
  assert(IS_ALIGNED(src_height, 2));
  src_uv += (y >> 16) * src_stride + (x >> 16) * 2;
#if defined(HAS_SCALEUVROWDOWNEVEN_AVX2)
  if (TestCpuFlag(kCpuHasAVX2) && !filtering) {
    ScaleUVRowDownEven = ScaleUVRowDownEven_Any_AVX2;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleUVRowDownEven = ScaleUVRowDownEven_AVX2;
    }
  }
#endif
#if defined(HAS_SCALEUVROWDOWNEVENBOX_AVX2)
  if (TestCpuFlag(kCpuHasAVX2) && filtering) {
    ScaleUVRowDownEven = ScaleUVRowDownEvenBox_Any_AVX2;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleUVRowDownEven = ScaleUVRowDownEvenBox_AVX2;
    }
  }
#endif
#if defined(HAS_SCALEUVROWDOWNEVEN_NEON)
  if (TestCpuFlag(kCpuHasNEON) && !filtering) {
    ScaleUVRowDownEven = ScaleUVRowDownEven_Any_NEON;
    if (IS_ALIGNED(dst_width, 4)) {
      ScaleUVRowDownEven = ScaleUVRowDownEven_NEON;
    }
  }
#endif
#if defined(HAS_SCALEUVROWDOWNEVENBOX_NEON)
  if (TestCpuFlag(kCpuHasNEON) && filtering) {
    ScaleUVRowDownEven = ScaleUVRowDownEvenBox_Any_NEON;
    if (IS_ALIGNED(dst_width, 4)) {
      ScaleUVRowDownEven = ScaleUVRowDownEvenBox_NEON;
    }
  }
#endif
#if defined(HAS_SCALEUVROWDOWNEVEN_RVV) || defined(HAS_SCALEUVROWDOWN4_RVV)
  if (TestCpuFlag(kCpuHasRVV) && !filtering) {
#if defined(HAS_SCALEUVROWDOWNEVEN_RVV)
    ScaleUVRowDownEven = ScaleUVRowDownEven_RVV;
#endif
#if defined(HAS_SCALEUVROWDOWN4_RVV)
    if (col_step == 4) {
      ScaleUVRowDownEven = ScaleUVRowDown4_RVV;
    }
#endif
  }
#endif
#if defined(HAS_SCALEUVROWDOWNEVENBOX_RVV)
  if (TestCpuFlag(kCpuHasRVV) && filtering) {
    ScaleUVRowDownEven = ScaleUVRowDownEvenBox_RVV;
  }
#endif
#if defined(HAS_SCALEUVROWDOWNEVEN_HVX)
  if (TestCpuFlag(kCpuHasHVX) && !filtering) {
    ScaleUVRowDownEven = ScaleUVRowDownEven_HVX;
  }
#endif
#if defined(HAS_SCALEUVROWDOWNEVENBOX_HVX)
  if (TestCpuFlag(kCpuHasHVX) && filtering) {
    ScaleUVRowDownEven = ScaleUVRowDownEvenBox_HVX;
  }
#endif
#if defined(HAS_SCALEUVROWDOWNEVEN_WASMSIMD)
  if (TestCpuFlag(kCpuHasWASMSIMD) && !filtering) {
    ScaleUVRowDownEven = ScaleUVRowDownEven_Any_WASMSIMD;
    if (IS_ALIGNED(dst_width, 4)) {
      ScaleUVRowDownEven = ScaleUVRowDownEven_WASMSIMD;
    }
  }
#endif
#if defined(HAS_SCALEUVROWDOWNEVENBOX_WASMSIMD)
  if (TestCpuFlag(kCpuHasWASMSIMD) && filtering) {
    ScaleUVRowDownEven = ScaleUVRowDownEvenBox_Any_WASMSIMD;
    if (IS_ALIGNED(dst_width, 4)) {
      ScaleUVRowDownEven = ScaleUVRowDownEvenBox_WASMSIMD;
    }
  }
#endif
#if defined(HAS_SCALEUVROWDOWNEVEN_LSX)
  if (TestCpuFlag(kCpuHasLSX) && !filtering) {
    ScaleUVRowDownEven = ScaleUVRowDownEven_Any_LSX;
    if (IS_ALIGNED(dst_width, 4)) {
      ScaleUVRowDownEven = ScaleUVRowDownEven_LSX;
    }
  }
#endif
#if defined(HAS_SCALEUVROWDOWNEVENBOX_LSX)
  if (TestCpuFlag(kCpuHasLSX) && filtering) {
    ScaleUVRowDownEven = ScaleUVRowDownEvenBox_Any_LSX;
    if (IS_ALIGNED(dst_width, 4)) {
      ScaleUVRowDownEven = ScaleUVRowDownEvenBox_LSX;
    }
  }
#endif
#if defined(HAS_SCALEUVROWDOWNEVEN_LASX)
  if (TestCpuFlag(kCpuHasLASX) && !filtering) {
    ScaleUVRowDownEven = ScaleUVRowDownEven_Any_LASX;
    if (IS_ALIGNED(dst_width, 16)) {
      ScaleUVRowDownEven = ScaleUVRowDownEven_LASX;
    }
  }
#endif
#if defined(HAS_SCALEUVROWDOWNEVENBOX_LASX)
  if (TestCpuFlag(kCpuHasLASX) && filtering) {
    ScaleUVRowDownEven = ScaleUVRowDownEvenBox_Any_LASX;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleUVRowDownEven = ScaleUVRowDownEvenBox_LASX;
    }
  }
#endif

  if (filtering == kFilterLinear) {
    src_stride = 0;
  }
  for (j = 0; j < dst_height; ++j) {
    ScaleUVRowDownEven(src_uv, src_stride, col_step, dst_uv, dst_width);
    src_uv += row_stride;
    dst_uv += dst_stride;
  }
}

static int ScaleUVDownEven_16(int src_width,
                              int src_height,
                              int dst_width,
                              int dst_height,
                              ptrdiff_t src_stride,
                              ptrdiff_t dst_stride,
                              const uint16_t* src_uv,
                              uint16_t* dst_uv,
                              int x,
                              int dx,
                              int y,
                              int dy,
                              enum FilterMode filtering,
                              int depth) {
  int j;
  int col_step = dx >> 16;
  ptrdiff_t row_stride = (dy >> 16) * src_stride;
  (void)src_width;
  (void)src_height;
  assert(IS_ALIGNED(src_width, 2));
  assert(IS_ALIGNED(src_height, 2));
  src_uv += (y >> 16) * src_stride + (x >> 16) * 2;

  if (!filtering) {
    // A 16-bit UV pixel is 4 bytes, identical to ARGB for point sampling.
    void (*ScaleARGBRowDownEven)(const uint8_t* src_argb, ptrdiff_t src_stride,
                                 int src_step, uint8_t* dst_argb,
                                 int dst_width) = ScaleARGBRowDownEven_C;
#if defined(HAS_SCALEARGBROWDOWNEVEN_AVX2)
    if (TestCpuFlag(kCpuHasAVX2)) {
      ScaleARGBRowDownEven = ScaleARGBRowDownEven_Any_AVX2;
      if (IS_ALIGNED(dst_width, 8)) {
        ScaleARGBRowDownEven = ScaleARGBRowDownEven_AVX2;
      }
    }
#endif
#if defined(HAS_SCALEARGBROWDOWNEVEN_NEON)
    if (TestCpuFlag(kCpuHasNEON)) {
      ScaleARGBRowDownEven = ScaleARGBRowDownEven_Any_NEON;
      if (IS_ALIGNED(dst_width, 4)) {
        ScaleARGBRowDownEven = ScaleARGBRowDownEven_NEON;
      }
    }
#endif
#if defined(HAS_SCALEARGBROWDOWNEVEN_LSX)
    if (TestCpuFlag(kCpuHasLSX)) {
      ScaleARGBRowDownEven = ScaleARGBRowDownEven_Any_LSX;
      if (IS_ALIGNED(dst_width, 4)) {
        ScaleARGBRowDownEven = ScaleARGBRowDownEven_LSX;
      }
    }
#endif
#if defined(HAS_SCALEARGBROWDOWNEVEN_LASX)
    if (TestCpuFlag(kCpuHasLASX)) {
      ScaleARGBRowDownEven = ScaleARGBRowDownEven_Any_LASX;
      if (IS_ALIGNED(dst_width, 8)) {
        ScaleARGBRowDownEven = ScaleARGBRowDownEven_LASX;
      }
    }
#endif
#if defined(HAS_SCALEARGBROWDOWNEVEN_RVV)
    if (TestCpuFlag(kCpuHasRVV)) {
      ScaleARGBRowDownEven = ScaleARGBRowDownEven_RVV;
    }
#endif
#if defined(HAS_SCALEARGBROWDOWNEVEN_HVX)
    if (TestCpuFlag(kCpuHasHVX)) {
      ScaleARGBRowDownEven = ScaleARGBRowDownEven_HVX;
    }
#endif
#if defined(HAS_SCALEARGBROWDOWNEVEN_WASMSIMD)
    if (TestCpuFlag(kCpuHasWASMSIMD)) {
      ScaleARGBRowDownEven = ScaleARGBRowDownEven_Any_WASMSIMD;
      if (IS_ALIGNED(dst_width, 4)) {
        ScaleARGBRowDownEven = ScaleARGBRowDownEven_WASMSIMD;
      }
    }
#endif
    for (j = 0; j < dst_height; ++j) {
      ScaleARGBRowDownEven((const uint8_t*)src_uv, 0, col_step,
                           (uint8_t*)dst_uv, dst_width);
      src_uv += row_stride;
      dst_uv += dst_stride;
    }
    return 0;
  }

  {
    const int read_width = (dst_width - 1) * col_step + 2;
    const int src_tmp_stride = (read_width + 31) & ~31;
    const int dst_tmp_stride = (dst_width + 31) & ~31;
    const int src_rows = (filtering == kFilterLinear) ? 1 : 2;
    const size_t buf_words =
        (size_t)src_tmp_stride * 2 * src_rows + (size_t)dst_tmp_stride * 2;
    align_buffer_64(row_buf, buf_words * sizeof(uint16_t));
    if (!row_buf) {
      return 1;
    }
    uint16_t* u0 = (uint16_t*)row_buf;
    uint16_t* u1 = (filtering == kFilterLinear) ? u0 : u0 + src_tmp_stride;
    uint16_t* v0 = u0 + (ptrdiff_t)src_tmp_stride * src_rows;
    uint16_t* v1 = (filtering == kFilterLinear) ? v0 : v0 + src_tmp_stride;
    uint16_t* du = v0 + (ptrdiff_t)src_tmp_stride * src_rows;
    uint16_t* dv = du + dst_tmp_stride;
    SplitUVRow_16Func SplitUVRow = GetSplitUVRow_16(read_width);
    MergeUVRow_16Func MergeUVRow = GetMergeUVRow_16(dst_width);
    for (j = 0; j < dst_height; ++j) {
      int i;
      SplitUVRow(src_uv, u0, v0, depth, read_width);
      if (filtering != kFilterLinear) {
        SplitUVRow(src_uv + src_stride, u1, v1, depth, read_width);
      }
      for (i = 0; i < dst_width; ++i) {
        int s = i * col_step;
        du[i] =
            (uint16_t)(((uint32_t)u0[s] + u0[s + 1] + u1[s] + u1[s + 1] + 2) >>
                       2);
        dv[i] =
            (uint16_t)(((uint32_t)v0[s] + v0[s + 1] + v1[s] + v1[s + 1] + 2) >>
                       2);
      }
      MergeUVRow(du, dv, dst_uv, depth, dst_width);
      src_uv += row_stride;
      dst_uv += dst_stride;
    }
    free_aligned_buffer_64(row_buf);
  }
  return 0;
}
#endif

// Scale UV down with bilinear interpolation.
#if HAS_SCALEUVBILINEARDOWN
static int ScaleUVBilinearDown(int src_width,
                               int src_height,
                               int dst_width,
                               int dst_height,
                               ptrdiff_t src_stride,
                               ptrdiff_t dst_stride,
                               const uint8_t* src_uv,
                               uint8_t* dst_uv,
                               int x,
                               int dx,
                               int y,
                               int dy,
                               enum FilterMode filtering) {
  int j;
  void (*InterpolateRow)(uint8_t* dst_uv, const uint8_t* src_uv,
                         ptrdiff_t src_stride, int dst_width,
                         int source_y_fraction) = InterpolateRow_C;
  void (*ScaleUVFilterCols)(uint8_t* dst_uv, const uint8_t* src_uv,
                            int dst_width, int x, int dx) = ScaleUVFilterCols_C;
  int64_t xlast = x + (int64_t)(dst_width - 1) * dx;
  int64_t xl = (dx >= 0) ? x : xlast;
  int64_t xr = (dx >= 0) ? xlast : x;
  int clip_src_width;
  xl = (xl >> 16) & ~3;    // Left edge aligned.
  xr = (xr >> 16) + 1;     // Right most pixel used.  Bilinear uses 2 pixels.
  xr = (xr + 1 + 3) & ~3;  // 1 beyond 4 pixel aligned right most pixel.
  if (xr > src_width) {
    xr = src_width;
  }
  clip_src_width = (int)(xr - xl) * 2;  // Width aligned to 2.
  src_uv += xl * 2;
  x -= (int)(xl << 16);
#if defined(HAS_INTERPOLATEROW_AVX2)
  if (TestCpuFlag(kCpuHasAVX2)) {
    InterpolateRow = InterpolateRow_Any_AVX2;
    if (IS_ALIGNED(clip_src_width, 32)) {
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
    if (IS_ALIGNED(clip_src_width, 16)) {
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
    if (IS_ALIGNED(clip_src_width, 16)) {
      InterpolateRow = InterpolateRow_LSX;
    }
  }
#endif
#if defined(HAS_INTERPOLATEROW_LASX)
  if (TestCpuFlag(kCpuHasLASX)) {
    InterpolateRow = InterpolateRow_Any_LASX;
    if (IS_ALIGNED(clip_src_width, 32)) {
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
    if (IS_ALIGNED(clip_src_width, 16)) {
      InterpolateRow = InterpolateRow_WASMSIMD;
    }
  }
#endif
#if defined(HAS_SCALEUVFILTERCOLS_AVX2)
  if (TestCpuFlag(kCpuHasAVX2) && src_width < 32768) {
    ScaleUVFilterCols = ScaleUVFilterCols_AVX2;
  }
#endif
#if defined(HAS_SCALEUVFILTERCOLS_AVX512BW)
  if (TestCpuFlag(kCpuHasAVX512BW) && src_width < 32768) {
    ScaleUVFilterCols = ScaleUVFilterCols_AVX512BW;
  }
#endif
#if defined(HAS_SCALEUVFILTERCOLS_NEON)
  if (TestCpuFlag(kCpuHasNEON) && src_width < 32768) {
    ScaleUVFilterCols = ScaleUVFilterCols_NEON;
  }
#endif
#if defined(HAS_SCALEUVFILTERCOLS_LSX)
  if (TestCpuFlag(kCpuHasLSX) && src_width < 32768) {
    ScaleUVFilterCols = ScaleUVFilterCols_LSX;
  }
#endif
#if defined(HAS_SCALEUVFILTERCOLS_LASX)
  if (TestCpuFlag(kCpuHasLASX) && src_width < 32768) {
    ScaleUVFilterCols = ScaleUVFilterCols_LASX;
  }
#endif
#if defined(HAS_SCALEUVFILTERCOLS_RVV)
  if (TestCpuFlag(kCpuHasRVV) && src_width < 32768) {
    ScaleUVFilterCols = ScaleUVFilterCols_RVV;
  }
#endif
#if defined(HAS_SCALEUVFILTERCOLS_HVX)
  if (TestCpuFlag(kCpuHasHVX) && src_width < 32768) {
    ScaleUVFilterCols = ScaleUVFilterCols_HVX;
  }
#endif
#if defined(HAS_SCALEUVFILTERCOLS_WASMSIMD)
  if (TestCpuFlag(kCpuHasWASMSIMD) && src_width < 32768) {
    ScaleUVFilterCols = ScaleUVFilterCols_WASMSIMD;
  }
#endif
  {
    const uint32_t max_y = (uint32_t)(src_height - 1) << 16;
    uint32_t uy = y;
    if (uy > max_y) {
      uy = max_y;
    }
    if (filtering == kFilterLinear) {
      for (j = 0; j < dst_height; ++j) {
        int yi = uy >> 16;
        ScaleUVFilterCols(dst_uv, src_uv + yi * src_stride, dst_width, x, dx);
        dst_uv += dst_stride;
        uy += dy;
        if (uy > max_y) {
          uy = max_y;
        }
      }
      return 0;
    }
    // Allocate a row of UV.
    // clip_src_width is already in bytes (2 per UV pixel).
    align_buffer_64(row, clip_src_width);
    if (!row)
      return 1;
    for (j = 0; j < dst_height; ++j) {
      int yi = uy >> 16;
      const uint8_t* src = src_uv + yi * src_stride;
      int yf = (uy >> 8) & 255;
      InterpolateRow(row, src, src_stride, clip_src_width, yf);
      ScaleUVFilterCols(dst_uv, row, dst_width, x, dx);
      dst_uv += dst_stride;
      uy += dy;
      if (uy > max_y) {
        uy = max_y;
      }
    }
    free_aligned_buffer_64(row);
  }
  return 0;
}

static int ScaleUVBilinearDown_16(int src_width,
                                  int src_height,
                                  int dst_width,
                                  int dst_height,
                                  ptrdiff_t src_stride,
                                  ptrdiff_t dst_stride,
                                  const uint16_t* src_uv,
                                  uint16_t* dst_uv,
                                  int x,
                                  int dx,
                                  int y,
                                  int dy,
                                  enum FilterMode filtering,
                                  int depth) {
  int j;
  int64_t xlast = x + (int64_t)(dst_width - 1) * dx;
  int64_t xl = (dx >= 0) ? x : xlast;
  int64_t xr = (dx >= 0) ? xlast : x;
  int clip_src_pixels;
  xl = (xl >> 16) & ~3;    // Left edge aligned.
  xr = (xr >> 16) + 1;     // Right most pixel used.  Bilinear uses 2 pixels.
  xr = (xr + 1 + 3) & ~3;  // 1 beyond 4 pixel aligned right most pixel.
  if (xr > src_width) {
    xr = src_width;
  }
  clip_src_pixels = (int)(xr - xl);
  src_uv += xl * 2;
  x -= (int)(xl << 16);
  {
    const uint32_t max_y = (uint32_t)(src_height - 1) << 16;
    uint32_t uy = y;
    // +1 extra slot so ScaleFilterCols_16_C can safely read src[xi + 1] when
    // xi == clip_src_pixels - 1 and xf == 0.
    const int src_tmp_stride = (clip_src_pixels + 1 + 31) & ~31;
    const int dst_tmp_stride = (dst_width + 31) & ~31;
    const int src_rows = (filtering == kFilterLinear) ? 1 : 3;
    const size_t buf_words =
        (size_t)src_tmp_stride * 2 * src_rows + (size_t)dst_tmp_stride * 2;
    align_buffer_64(row, buf_words * sizeof(uint16_t));
    if (!row) {
      return 1;
    }
    uint16_t* u0 = (uint16_t*)row;
    uint16_t* v0 = u0 + (ptrdiff_t)src_tmp_stride * src_rows;
    uint16_t* du = v0 + (ptrdiff_t)src_tmp_stride * src_rows;
    uint16_t* dv = du + dst_tmp_stride;
    SplitUVRow_16Func SplitUVRow = GetSplitUVRow_16(clip_src_pixels);
    InterpolateRow_16Func InterpolateRow =
        GetInterpolateRow_16(clip_src_pixels);
    MergeUVRow_16Func MergeUVRow = GetMergeUVRow_16(dst_width);
    ScaleFilterCols_16Func ScaleFilterCols = GetScaleFilterCols_16();

    if (uy > max_y) {
      uy = max_y;
    }
    if (filtering == kFilterLinear) {
      for (j = 0; j < dst_height; ++j) {
        int yi = uy >> 16;
        SplitUVRow(src_uv + yi * src_stride, u0, v0, depth, clip_src_pixels);
        u0[clip_src_pixels] = u0[clip_src_pixels - 1];
        v0[clip_src_pixels] = v0[clip_src_pixels - 1];
        ScaleFilterCols(du, u0, dst_width, x, dx);
        ScaleFilterCols(dv, v0, dst_width, x, dx);
        MergeUVRow(du, dv, dst_uv, depth, dst_width);
        dst_uv += dst_stride;
        uy += dy;
        if (uy > max_y) {
          uy = max_y;
        }
      }
      free_aligned_buffer_64(row);
      return 0;
    }
    {
      uint16_t* u1 = u0 + src_tmp_stride;
      uint16_t* u_interp = u1 + src_tmp_stride;
      uint16_t* v1 = v0 + src_tmp_stride;
      uint16_t* v_interp = v1 + src_tmp_stride;
      int s0_y = -2;
      int s1_y = -2;
      for (j = 0; j < dst_height; ++j) {
        int yi = uy >> 16;
        const uint16_t* src = src_uv + yi * src_stride;
        int yf = (uy >> 8) & 255;
        if (yi != s0_y) {
          if (yi == s1_y) {
            uint16_t* tmp = u0;
            u0 = u1;
            u1 = tmp;
            tmp = v0;
            v0 = v1;
            v1 = tmp;
            s1_y = s0_y;
            s0_y = yi;
          } else {
            SplitUVRow(src, u0, v0, depth, clip_src_pixels);
            s0_y = yi;
          }
        }
        if (yf != 0) {
          if (yi + 1 != s1_y) {
            SplitUVRow(src + src_stride, u1, v1, depth, clip_src_pixels);
            s1_y = yi + 1;
          }
          InterpolateRow(u_interp, u0, u1 - u0, clip_src_pixels, yf);
          InterpolateRow(v_interp, v0, v1 - v0, clip_src_pixels, yf);
          u_interp[clip_src_pixels] = u_interp[clip_src_pixels - 1];
          v_interp[clip_src_pixels] = v_interp[clip_src_pixels - 1];
          ScaleFilterCols(du, u_interp, dst_width, x, dx);
          ScaleFilterCols(dv, v_interp, dst_width, x, dx);
        } else {
          u0[clip_src_pixels] = u0[clip_src_pixels - 1];
          v0[clip_src_pixels] = v0[clip_src_pixels - 1];
          ScaleFilterCols(du, u0, dst_width, x, dx);
          ScaleFilterCols(dv, v0, dst_width, x, dx);
        }
        MergeUVRow(du, dv, dst_uv, depth, dst_width);
        dst_uv += dst_stride;
        uy += dy;
        if (uy > max_y) {
          uy = max_y;
        }
      }
    }
    free_aligned_buffer_64(row);
  }
  return 0;
}
#endif

// 2-byte-aligned UV point-sampling adapters shared by ScaleUVBilinearUp and
// ScaleUVSimple.
#if defined(HAS_SCALECOLS_16_AVX2)
static void ScaleUVCols_Via16_AVX2(uint8_t* dst_uv,
                                   const uint8_t* src_uv,
                                   int dst_width,
                                   int x,
                                   int dx) {
  ScaleCols_16_AVX2((uint16_t*)dst_uv, (const uint16_t*)src_uv, dst_width, x,
                    dx);
}
#endif
#if defined(HAS_SCALECOLSUP2_16_AVX2)
static void ScaleUVColsUp2_Via16_AVX2(uint8_t* dst_uv,
                                      const uint8_t* src_uv,
                                      int dst_width,
                                      int x,
                                      int dx) {
  ScaleColsUp2_16_AVX2((uint16_t*)dst_uv, (const uint16_t*)src_uv, dst_width, x,
                       dx);
}
#endif
#if defined(HAS_SCALECOLS_16_NEON)
static void ScaleUVCols_Via16_NEON(uint8_t* dst_uv,
                                   const uint8_t* src_uv,
                                   int dst_width,
                                   int x,
                                   int dx) {
  ScaleCols_16_NEON((uint16_t*)dst_uv, (const uint16_t*)src_uv, dst_width, x,
                    dx);
}
#endif
#if defined(HAS_SCALECOLSUP2_16_NEON)
static void ScaleUVColsUp2_Via16_NEON(uint8_t* dst_uv,
                                      const uint8_t* src_uv,
                                      int dst_width,
                                      int x,
                                      int dx) {
  ScaleColsUp2_16_NEON((uint16_t*)dst_uv, (const uint16_t*)src_uv, dst_width, x,
                       dx);
}
#endif
#if defined(HAS_SCALECOLS_16_RVV)
static void ScaleUVCols_Via16_RVV(uint8_t* dst_uv,
                                  const uint8_t* src_uv,
                                  int dst_width,
                                  int x,
                                  int dx) {
  ScaleCols_16_RVV((uint16_t*)dst_uv, (const uint16_t*)src_uv, dst_width, x,
                   dx);
}
#endif
#if defined(HAS_SCALECOLSUP2_16_RVV)
static void ScaleUVColsUp2_Via16_RVV(uint8_t* dst_uv,
                                     const uint8_t* src_uv,
                                     int dst_width,
                                     int x,
                                     int dx) {
  ScaleColsUp2_16_RVV((uint16_t*)dst_uv, (const uint16_t*)src_uv, dst_width, x,
                      dx);
}
#endif
#if defined(HAS_SCALECOLS_16_HVX)
static void ScaleUVCols_Via16_HVX(uint8_t* dst_uv,
                                  const uint8_t* src_uv,
                                  int dst_width,
                                  int x,
                                  int dx) {
  ScaleCols_16_HVX((uint16_t*)dst_uv, (const uint16_t*)src_uv, dst_width, x,
                   dx);
}
#endif
#if defined(HAS_SCALECOLSUP2_16_HVX)
static void ScaleUVColsUp2_Via16_HVX(uint8_t* dst_uv,
                                     const uint8_t* src_uv,
                                     int dst_width,
                                     int x,
                                     int dx) {
  ScaleColsUp2_16_HVX((uint16_t*)dst_uv, (const uint16_t*)src_uv, dst_width, x,
                      dx);
}
#endif
#if defined(HAS_SCALECOLS_16_WASMSIMD)
static void ScaleUVCols_Via16_WASMSIMD(uint8_t* dst_uv,
                                       const uint8_t* src_uv,
                                       int dst_width,
                                       int x,
                                       int dx) {
  ScaleCols_16_WASMSIMD((uint16_t*)dst_uv, (const uint16_t*)src_uv, dst_width,
                        x, dx);
}
#endif
#if defined(HAS_SCALECOLSUP2_16_WASMSIMD)
static void ScaleUVColsUp2_Via16_WASMSIMD(uint8_t* dst_uv,
                                          const uint8_t* src_uv,
                                          int dst_width,
                                          int x,
                                          int dx) {
  ScaleColsUp2_16_WASMSIMD((uint16_t*)dst_uv, (const uint16_t*)src_uv,
                           dst_width, x, dx);
}
#endif
#if defined(HAS_SCALECOLS_16_LSX)
static void ScaleUVCols_Via16_LSX(uint8_t* dst_uv,
                                  const uint8_t* src_uv,
                                  int dst_width,
                                  int x,
                                  int dx) {
  ScaleCols_16_LSX((uint16_t*)dst_uv, (const uint16_t*)src_uv, dst_width, x,
                   dx);
}
#endif
#if defined(HAS_SCALECOLSUP2_16_LSX)
static void ScaleUVColsUp2_Via16_LSX(uint8_t* dst_uv,
                                     const uint8_t* src_uv,
                                     int dst_width,
                                     int x,
                                     int dx) {
  ScaleColsUp2_16_LSX((uint16_t*)dst_uv, (const uint16_t*)src_uv, dst_width, x,
                      dx);
}
#endif
#if defined(HAS_SCALECOLS_16_LASX)
static void ScaleUVCols_Via16_LASX(uint8_t* dst_uv,
                                   const uint8_t* src_uv,
                                   int dst_width,
                                   int x,
                                   int dx) {
  ScaleCols_16_LASX((uint16_t*)dst_uv, (const uint16_t*)src_uv, dst_width, x,
                    dx);
}
#endif
#if defined(HAS_SCALECOLSUP2_16_LASX)
static void ScaleUVColsUp2_Via16_LASX(uint8_t* dst_uv,
                                      const uint8_t* src_uv,
                                      int dst_width,
                                      int x,
                                      int dx) {
  ScaleColsUp2_16_LASX((uint16_t*)dst_uv, (const uint16_t*)src_uv, dst_width, x,
                       dx);
}
#endif

// Scale UV up with bilinear interpolation.
#if HAS_SCALEUVBILINEARUP
static int ScaleUVBilinearUp(int src_width,
                             int src_height,
                             int dst_width,
                             int dst_height,
                             ptrdiff_t src_stride,
                             ptrdiff_t dst_stride,
                             const uint8_t* src_uv,
                             uint8_t* dst_uv,
                             int x,
                             int dx,
                             int y,
                             int dy,
                             enum FilterMode filtering) {
  assert(src_width > 0);
  assert(src_height > 0);
  assert(dst_width > 0);
  assert(dst_height > 0);
  assert(dy <= 65536);
  (void)src_width;

  int j;
  void (*InterpolateRow)(uint8_t* dst_uv, const uint8_t* src_uv,
                         ptrdiff_t src_stride, int dst_width,
                         int source_y_fraction) = InterpolateRow_C;
  void (*ScaleUVFilterCols)(uint8_t* dst_uv, const uint8_t* src_uv,
                            int dst_width, int x, int dx) =
      filtering ? ScaleUVFilterCols_C : ScaleUVCols_C;
  const uint32_t max_y = (uint32_t)(src_height - 1) << 16;
  uint32_t uy = y;
#if defined(HAS_INTERPOLATEROW_AVX2)
  if (TestCpuFlag(kCpuHasAVX2)) {
    InterpolateRow = InterpolateRow_Any_AVX2;
    if (IS_ALIGNED(dst_width, 16)) {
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
    if (IS_ALIGNED(dst_width, 8)) {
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
    if (IS_ALIGNED(dst_width, 8)) {
      InterpolateRow = InterpolateRow_LSX;
    }
  }
#endif
#if defined(HAS_INTERPOLATEROW_LASX)
  if (TestCpuFlag(kCpuHasLASX)) {
    InterpolateRow = InterpolateRow_Any_LASX;
    if (IS_ALIGNED(dst_width, 16)) {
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
    if (IS_ALIGNED(dst_width, 8)) {
      InterpolateRow = InterpolateRow_WASMSIMD;
    }
  }
#endif
#if defined(HAS_SCALEUVFILTERCOLS_AVX2)
  if (filtering && TestCpuFlag(kCpuHasAVX2) && src_width < 32768) {
    ScaleUVFilterCols = ScaleUVFilterCols_AVX2;
  }
#endif
#if defined(HAS_SCALEUVFILTERCOLS_AVX512BW)
  if (filtering && TestCpuFlag(kCpuHasAVX512BW) && src_width < 32768) {
    ScaleUVFilterCols = ScaleUVFilterCols_AVX512BW;
  }
#endif
#if defined(HAS_SCALEUVFILTERCOLS_NEON)
  if (filtering && TestCpuFlag(kCpuHasNEON) && src_width < 32768) {
    ScaleUVFilterCols = ScaleUVFilterCols_NEON;
  }
#endif
#if defined(HAS_SCALEUVFILTERCOLS_LSX)
  if (filtering && TestCpuFlag(kCpuHasLSX) && src_width < 32768) {
    ScaleUVFilterCols = ScaleUVFilterCols_LSX;
  }
#endif
#if defined(HAS_SCALEUVFILTERCOLS_LASX)
  if (filtering && TestCpuFlag(kCpuHasLASX) && src_width < 32768) {
    ScaleUVFilterCols = ScaleUVFilterCols_LASX;
  }
#endif
#if defined(HAS_SCALEUVFILTERCOLS_RVV)
  if (filtering && TestCpuFlag(kCpuHasRVV) && src_width < 32768) {
    ScaleUVFilterCols = ScaleUVFilterCols_RVV;
  }
#endif
#if defined(HAS_SCALEUVFILTERCOLS_HVX)
  if (filtering && TestCpuFlag(kCpuHasHVX) && src_width < 32768) {
    ScaleUVFilterCols = ScaleUVFilterCols_HVX;
  }
#endif
#if defined(HAS_SCALEUVFILTERCOLS_WASMSIMD)
  if (filtering && TestCpuFlag(kCpuHasWASMSIMD) && src_width < 32768) {
    ScaleUVFilterCols = ScaleUVFilterCols_WASMSIMD;
  }
#endif
#if defined(HAS_SCALECOLS_16_AVX2)
  if (!filtering && TestCpuFlag(kCpuHasAVX2) && src_width < 32768 &&
      (((uintptr_t)src_uv | (uintptr_t)src_stride) & 1) == 0) {
    ScaleUVFilterCols = ScaleUVCols_Via16_AVX2;
  }
#endif
#if defined(HAS_SCALECOLS_16_NEON)
  if (!filtering && TestCpuFlag(kCpuHasNEON) && src_width < 32768 &&
      (((uintptr_t)src_uv | (uintptr_t)src_stride) & 1) == 0) {
    ScaleUVFilterCols = ScaleUVCols_Via16_NEON;
  }
#endif
#if defined(HAS_SCALECOLS_16_RVV)
  if (!filtering && TestCpuFlag(kCpuHasRVV) && src_width < 32768 &&
      (((uintptr_t)src_uv | (uintptr_t)src_stride) & 1) == 0) {
    ScaleUVFilterCols = ScaleUVCols_Via16_RVV;
  }
#endif
#if defined(HAS_SCALECOLS_16_HVX)
  if (!filtering && TestCpuFlag(kCpuHasHVX) && src_width < 32768 &&
      (((uintptr_t)src_uv | (uintptr_t)src_stride) & 1) == 0) {
    ScaleUVFilterCols = ScaleUVCols_Via16_HVX;
  }
#endif
#if defined(HAS_SCALECOLS_16_WASMSIMD)
  if (!filtering && TestCpuFlag(kCpuHasWASMSIMD) && src_width < 32768 &&
      (((uintptr_t)src_uv | (uintptr_t)src_stride) & 1) == 0) {
    ScaleUVFilterCols = ScaleUVCols_Via16_WASMSIMD;
  }
#endif
#if defined(HAS_SCALECOLS_16_LSX)
  if (!filtering && TestCpuFlag(kCpuHasLSX) && src_width < 32768 &&
      (((uintptr_t)src_uv | (uintptr_t)src_stride) & 1) == 0) {
    ScaleUVFilterCols = ScaleUVCols_Via16_LSX;
  }
#endif
#if defined(HAS_SCALECOLS_16_LASX)
  if (!filtering && TestCpuFlag(kCpuHasLASX) && src_width < 32768 &&
      (((uintptr_t)src_uv | (uintptr_t)src_stride) & 1) == 0) {
    ScaleUVFilterCols = ScaleUVCols_Via16_LASX;
  }
#endif
  if (!filtering && dx == 0x8000 && x < 0x8000) {
    ScaleUVFilterCols = ScaleUVColsUp2_C;
#if defined(HAS_SCALECOLSUP2_16_AVX2)
    if (TestCpuFlag(kCpuHasAVX2) &&
        (((uintptr_t)src_uv | (uintptr_t)src_stride) & 1) == 0) {
      ScaleUVFilterCols = ScaleUVColsUp2_Via16_AVX2;
    }
#endif
#if defined(HAS_SCALECOLSUP2_16_NEON)
    if (TestCpuFlag(kCpuHasNEON) &&
        (((uintptr_t)src_uv | (uintptr_t)src_stride) & 1) == 0) {
      ScaleUVFilterCols = ScaleUVColsUp2_Via16_NEON;
    }
#endif
#if defined(HAS_SCALECOLSUP2_16_RVV)
    if (TestCpuFlag(kCpuHasRVV) &&
        (((uintptr_t)src_uv | (uintptr_t)src_stride) & 1) == 0) {
      ScaleUVFilterCols = ScaleUVColsUp2_Via16_RVV;
    }
#endif
#if defined(HAS_SCALECOLSUP2_16_HVX)
    if (TestCpuFlag(kCpuHasHVX) &&
        (((uintptr_t)src_uv | (uintptr_t)src_stride) & 1) == 0) {
      ScaleUVFilterCols = ScaleUVColsUp2_Via16_HVX;
    }
#endif
#if defined(HAS_SCALECOLSUP2_16_WASMSIMD)
    if (TestCpuFlag(kCpuHasWASMSIMD) &&
        (((uintptr_t)src_uv | (uintptr_t)src_stride) & 1) == 0) {
      ScaleUVFilterCols = ScaleUVColsUp2_Via16_WASMSIMD;
    }
#endif
#if defined(HAS_SCALECOLSUP2_16_LSX)
    if (TestCpuFlag(kCpuHasLSX) &&
        (((uintptr_t)src_uv | (uintptr_t)src_stride) & 1) == 0) {
      ScaleUVFilterCols = ScaleUVColsUp2_Via16_LSX;
    }
#endif
#if defined(HAS_SCALECOLSUP2_16_LASX)
    if (TestCpuFlag(kCpuHasLASX) &&
        (((uintptr_t)src_uv | (uintptr_t)src_stride) & 1) == 0) {
      ScaleUVFilterCols = ScaleUVColsUp2_Via16_LASX;
    }
#endif
  }

  if (uy > max_y) {
    uy = max_y;
  }

  {
    int yi = uy >> 16;
    const uint8_t* src = src_uv + yi * src_stride;

    // Allocate 2 rows of UV.
    const int row_size = (dst_width * 2 + 15) & ~15;
    align_buffer_64(row, row_size * 2);
    if (!row)
      return 1;

    uint8_t* rowptr = row;
    ptrdiff_t rowstride = row_size;
    int lasty = yi;

    ScaleUVFilterCols(rowptr, src, dst_width, x, dx);
    if (src_height > 1) {
      src += src_stride;
    }
    ScaleUVFilterCols(rowptr + rowstride, src, dst_width, x, dx);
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
        ScaleUVFilterCols(rowptr, src, dst_width, x, dx);
        rowptr += rowstride;
        rowstride = -rowstride;
        lasty = yi;
        if ((uy + 65536) < max_y) {
          src += src_stride;
        }
      }
      if (filtering == kFilterLinear) {
        InterpolateRow(dst_uv, rowptr, 0, dst_width * 2, 0);
      } else {
        int yf = (uy >> 8) & 255;
        InterpolateRow(dst_uv, rowptr, rowstride, dst_width * 2, yf);
      }
      dst_uv += dst_stride;
      uy += dy;
    }
    free_aligned_buffer_64(row);
  }
  return 0;
}

static int ScaleUVBilinearUp_16(int src_width,
                                int src_height,
                                int dst_width,
                                int dst_height,
                                ptrdiff_t src_stride,
                                ptrdiff_t dst_stride,
                                const uint16_t* src_uv,
                                uint16_t* dst_uv,
                                int x,
                                int dx,
                                int y,
                                int dy,
                                enum FilterMode filtering,
                                int depth) {
  assert(src_width > 0);
  assert(src_height > 0);
  assert(dst_width > 0);
  assert(dst_height > 0);
  assert(dy <= 65536);

  int j;
  int64_t xlast = x + (int64_t)(dst_width - 1) * dx;
  int64_t xl = (dx >= 0) ? x : xlast;
  int64_t xr = (dx >= 0) ? xlast : x;
  int clip_src_pixels;
  xl = (xl >> 16) & ~3;
  xr = (xr >> 16) + 2;
  if (xr > src_width) {
    xr = src_width;
  }
  clip_src_pixels = (int)(xr - xl);
  src_uv += xl * 2;
  x -= (int)(xl << 16);

  const uint32_t max_y = (uint32_t)(src_height - 1) << 16;
  uint32_t uy = y;
  if (uy > max_y) {
    uy = max_y;
  }

  {
    int yi = uy >> 16;
    const uint16_t* src = src_uv + yi * src_stride;
    // +1 extra slot for ScaleFilterCols_16_C right-edge clamp read.
    const int src_tmp_stride = (clip_src_pixels + 1 + 31) & ~31;
    const int dst_tmp_stride = (dst_width + 31) & ~31;
    const size_t buf_words =
        (size_t)src_tmp_stride * 2 + (size_t)dst_tmp_stride * 6;
    align_buffer_64(row, buf_words * sizeof(uint16_t));
    if (!row) {
      return 1;
    }

    uint16_t* src_u = (uint16_t*)row;
    uint16_t* src_v = src_u + src_tmp_stride;
    uint16_t* rowptr_u = src_v + src_tmp_stride;
    uint16_t* rowptr_v = rowptr_u + (ptrdiff_t)dst_tmp_stride * 2;
    uint16_t* out_u = rowptr_v + (ptrdiff_t)dst_tmp_stride * 2;
    uint16_t* out_v = out_u + dst_tmp_stride;
    ptrdiff_t rowstride = dst_tmp_stride;
    int lasty = yi;
    SplitUVRow_16Func SplitUVRow = GetSplitUVRow_16(clip_src_pixels);
    InterpolateRow_16Func InterpolateRow = GetInterpolateRow_16(dst_width);
    MergeUVRow_16Func MergeUVRow = GetMergeUVRow_16(dst_width);
    ScaleFilterCols_16Func ScaleFilterCols = GetScaleFilterCols_16();

    SplitUVRow(src, src_u, src_v, depth, clip_src_pixels);
    src_u[clip_src_pixels] = src_u[clip_src_pixels - 1];
    src_v[clip_src_pixels] = src_v[clip_src_pixels - 1];
    ScaleFilterCols(rowptr_u, src_u, dst_width, x, dx);
    ScaleFilterCols(rowptr_v, src_v, dst_width, x, dx);
    if (src_height > 1) {
      src += src_stride;
    }
    SplitUVRow(src, src_u, src_v, depth, clip_src_pixels);
    src_u[clip_src_pixels] = src_u[clip_src_pixels - 1];
    src_v[clip_src_pixels] = src_v[clip_src_pixels - 1];
    ScaleFilterCols(rowptr_u + rowstride, src_u, dst_width, x, dx);
    ScaleFilterCols(rowptr_v + rowstride, src_v, dst_width, x, dx);
    if (src_height > 2) {
      src += src_stride;
    }

    for (j = 0; j < dst_height; ++j) {
      if (uy > max_y) {
        uy = max_y;
      }
      yi = uy >> 16;
      if (yi != lasty) {
        SplitUVRow(src, src_u, src_v, depth, clip_src_pixels);
        src_u[clip_src_pixels] = src_u[clip_src_pixels - 1];
        src_v[clip_src_pixels] = src_v[clip_src_pixels - 1];
        ScaleFilterCols(rowptr_u, src_u, dst_width, x, dx);
        ScaleFilterCols(rowptr_v, src_v, dst_width, x, dx);
        rowptr_u += rowstride;
        rowptr_v += rowstride;
        rowstride = -rowstride;
        lasty = yi;
        if ((uy + 65536) < max_y) {
          src += src_stride;
        }
      }
      if (filtering == kFilterLinear) {
        MergeUVRow(rowptr_u, rowptr_v, dst_uv, depth, dst_width);
      } else {
        int yf = (uy >> 8) & 255;
        InterpolateRow(out_u, rowptr_u, rowstride, dst_width, yf);
        InterpolateRow(out_v, rowptr_v, rowstride, dst_width, yf);
        MergeUVRow(out_u, out_v, dst_uv, depth, dst_width);
      }
      dst_uv += dst_stride;
      uy += dy;
    }
    free_aligned_buffer_64(row);
  }
  return 0;
}
#endif  // HAS_SCALEUVBILINEARUP

// Scale UV, horizontally up by 2 times.
// Uses linear filter horizontally, nearest vertically.
// This is an optimized version for scaling up a plane to 2 times of
// its original width, using linear interpolation.
// This is used to scale U and V planes of NV16 to NV24.
static void ScaleUVLinearUp2(int src_width,
                             int src_height,
                             int dst_width,
                             int dst_height,
                             ptrdiff_t src_stride,
                             ptrdiff_t dst_stride,
                             const uint8_t* src_uv,
                             uint8_t* dst_uv) {
  void (*ScaleRowUp)(const uint8_t* src_uv, uint8_t* dst_uv, int dst_width) =
      ScaleUVRowUp2_Linear_Any_C;
  int i;

  // This function can only scale up by 2 times horizontally.
  (void)src_width;
  assert(src_width == ((dst_width + 1) / 2));

#ifdef HAS_SCALEUVROWUP2_LINEAR_SSSE3
  if (TestCpuFlag(kCpuHasSSSE3)) {
    ScaleRowUp = ScaleUVRowUp2_Linear_Any_SSSE3;
  }
#endif

#ifdef HAS_SCALEUVROWUP2_LINEAR_AVX2
  if (TestCpuFlag(kCpuHasAVX2)) {
    ScaleRowUp = ScaleUVRowUp2_Linear_Any_AVX2;
  }
#endif

#ifdef HAS_SCALEUVROWUP2_LINEAR_NEON
  if (TestCpuFlag(kCpuHasNEON)) {
    ScaleRowUp = ScaleUVRowUp2_Linear_Any_NEON;
  }
#endif

#ifdef HAS_SCALEUVROWUP2_LINEAR_RVV
  if (TestCpuFlag(kCpuHasRVV)) {
    ScaleRowUp = ScaleUVRowUp2_Linear_RVV;
  }
#endif

#ifdef HAS_SCALEUVROWUP2_LINEAR_HVX
  if (TestCpuFlag(kCpuHasHVX)) {
    ScaleRowUp = ScaleUVRowUp2_Linear_HVX;
  }
#endif

#ifdef HAS_SCALEUVROWUP2_LINEAR_WASMSIMD
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    ScaleRowUp = ScaleUVRowUp2_Linear_Any_WASMSIMD;
  }
#endif

#ifdef HAS_SCALEUVROWUP2_LINEAR_RELAXEDSIMD
  if (TestCpuFlag(kCpuHasRELAXEDSIMD)) {
    ScaleRowUp = ScaleUVRowUp2_Linear_Any_RELAXEDSIMD;
  }
#endif

#ifdef HAS_SCALEUVROWUP2_LINEAR_LSX
  if (TestCpuFlag(kCpuHasLSX)) {
    ScaleRowUp = ScaleUVRowUp2_Linear_Any_LSX;
  }
#endif

#ifdef HAS_SCALEUVROWUP2_LINEAR_LASX
  if (TestCpuFlag(kCpuHasLASX)) {
    ScaleRowUp = ScaleUVRowUp2_Linear_Any_LASX;
  }
#endif

  if (dst_height == 1) {
    ScaleRowUp(src_uv + ((src_height - 1) / 2) * src_stride, dst_uv, dst_width);
  } else {
    uint32_t uy = (1 << 15) - 1;
    int dy = FixedDiv(src_height - 1, dst_height - 1);
    for (i = 0; i < dst_height; ++i) {
      int yi = uy >> 16;
      ScaleRowUp(src_uv + yi * src_stride, dst_uv, dst_width);
      dst_uv += dst_stride;
      uy += dy;
    }
  }
}

// Scale plane, up by 2 times.
// This is an optimized version for scaling up a plane to 2 times of
// its original size, using bilinear interpolation.
// This is used to scale U and V planes of NV12 to NV24.
static void ScaleUVBilinearUp2(int src_width,
                               int src_height,
                               int dst_width,
                               int dst_height,
                               ptrdiff_t src_stride,
                               ptrdiff_t dst_stride,
                               const uint8_t* src_ptr,
                               uint8_t* dst_ptr) {
  void (*Scale2RowUp)(const uint8_t* src_ptr, ptrdiff_t src_stride,
                      uint8_t* dst_ptr, ptrdiff_t dst_stride, int dst_width) =
      ScaleUVRowUp2_Bilinear_Any_C;
  int x;

  // This function can only scale up by 2 times.
  (void)src_width;
  assert(src_width == ((dst_width + 1) / 2));
  assert(src_height == ((dst_height + 1) / 2));

#ifdef HAS_SCALEUVROWUP2_BILINEAR_SSSE3
  if (TestCpuFlag(kCpuHasSSSE3)) {
    Scale2RowUp = ScaleUVRowUp2_Bilinear_Any_SSSE3;
  }
#endif

#ifdef HAS_SCALEUVROWUP2_BILINEAR_AVX2
  if (TestCpuFlag(kCpuHasAVX2)) {
    Scale2RowUp = ScaleUVRowUp2_Bilinear_Any_AVX2;
  }
#endif

#ifdef HAS_SCALEUVROWUP2_BILINEAR_NEON
  if (TestCpuFlag(kCpuHasNEON)) {
    Scale2RowUp = ScaleUVRowUp2_Bilinear_Any_NEON;
  }
#endif

#ifdef HAS_SCALEUVROWUP2_BILINEAR_RVV
  if (TestCpuFlag(kCpuHasRVV)) {
    Scale2RowUp = ScaleUVRowUp2_Bilinear_RVV;
  }
#endif

#ifdef HAS_SCALEUVROWUP2_BILINEAR_HVX
  if (TestCpuFlag(kCpuHasHVX)) {
    Scale2RowUp = ScaleUVRowUp2_Bilinear_HVX;
  }
#endif

#ifdef HAS_SCALEUVROWUP2_BILINEAR_WASMSIMD
  if (TestCpuFlag(kCpuHasWASMSIMD)) {
    Scale2RowUp = ScaleUVRowUp2_Bilinear_Any_WASMSIMD;
  }
#endif

#ifdef HAS_SCALEUVROWUP2_BILINEAR_RELAXEDSIMD
  if (TestCpuFlag(kCpuHasRELAXEDSIMD)) {
    Scale2RowUp = ScaleUVRowUp2_Bilinear_Any_RELAXEDSIMD;
  }
#endif

#ifdef HAS_SCALEUVROWUP2_BILINEAR_LSX
  if (TestCpuFlag(kCpuHasLSX)) {
    Scale2RowUp = ScaleUVRowUp2_Bilinear_Any_LSX;
  }
#endif

#ifdef HAS_SCALEUVROWUP2_BILINEAR_LASX
  if (TestCpuFlag(kCpuHasLASX)) {
    Scale2RowUp = ScaleUVRowUp2_Bilinear_Any_LASX;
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

// Scale 16 bit UV, horizontally up by 2 times.
// Uses linear filter horizontally, nearest vertically.
// This is an optimized version for scaling up a plane to 2 times of
// its original width, using linear interpolation.
// This is used to scale U and V planes of P210 to P410.
static int ScaleUVLinearUp2_16(int src_width,
                               int src_height,
                               int dst_width,
                               int dst_height,
                               ptrdiff_t src_stride,
                               ptrdiff_t dst_stride,
                               const uint16_t* src_uv,
                               uint16_t* dst_uv,
                               int depth) {
  int i;

  // This function can only scale up by 2 times horizontally.
  assert(src_width == ((dst_width + 1) / 2));

  if (depth == 16) {
    void (*ScaleRowUp)(const uint16_t* src_uv, uint16_t* dst_uv,
                       int dst_width) = ScaleUVRowUp2_Linear_16_Any_C;
#ifdef HAS_SCALEUVROWUP2_LINEAR_16_SSE41
    if (TestCpuFlag(kCpuHasSSE41)) {
      ScaleRowUp = ScaleUVRowUp2_Linear_16_Any_SSE41;
    }
#endif
#ifdef HAS_SCALEUVROWUP2_LINEAR_16_AVX2
    if (TestCpuFlag(kCpuHasAVX2)) {
      ScaleRowUp = ScaleUVRowUp2_Linear_16_Any_AVX2;
    }
#endif
#ifdef HAS_SCALEUVROWUP2_LINEAR_16_NEON
    if (TestCpuFlag(kCpuHasNEON)) {
      ScaleRowUp = ScaleUVRowUp2_Linear_16_Any_NEON;
    }
#endif
#ifdef HAS_SCALEUVROWUP2_LINEAR_16_RVV
    if (TestCpuFlag(kCpuHasRVV)) {
      ScaleRowUp = ScaleUVRowUp2_Linear_16_RVV;
    }
#endif
#ifdef HAS_SCALEUVROWUP2_LINEAR_16_HVX
    if (TestCpuFlag(kCpuHasHVX)) {
      ScaleRowUp = ScaleUVRowUp2_Linear_16_HVX;
    }
#endif
#ifdef HAS_SCALEUVROWUP2_LINEAR_16_WASMSIMD
    if (TestCpuFlag(kCpuHasWASMSIMD)) {
      ScaleRowUp = ScaleUVRowUp2_Linear_16_Any_WASMSIMD;
    }
#endif
#ifdef HAS_SCALEUVROWUP2_LINEAR_16_LSX
    if (TestCpuFlag(kCpuHasLSX)) {
      ScaleRowUp = ScaleUVRowUp2_Linear_16_Any_LSX;
    }
#endif
#ifdef HAS_SCALEUVROWUP2_LINEAR_16_LASX
    if (TestCpuFlag(kCpuHasLASX)) {
      ScaleRowUp = ScaleUVRowUp2_Linear_16_Any_LASX;
    }
#endif
    if (dst_height == 1) {
      ScaleRowUp(src_uv + ((src_height - 1) / 2) * src_stride, dst_uv,
                 dst_width);
    } else {
      uint32_t uy = (1 << 15) - 1;
      int dy = FixedDiv(src_height - 1, dst_height - 1);
      for (i = 0; i < dst_height; ++i) {
        int yi = uy >> 16;
        ScaleRowUp(src_uv + yi * src_stride, dst_uv, dst_width);
        dst_uv += dst_stride;
        uy += dy;
      }
    }
    return 0;
  }

  {
    void (*ScaleRowUp)(const uint16_t* src_ptr, uint16_t* dst_ptr,
                       int dst_width) = ScaleRowUp2_Linear_16_Any_C;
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
    const int src_tmp_stride = (src_width + 31) & ~31;
    const int dst_tmp_stride = (dst_width + 31) & ~31;
    const size_t buf_words =
        (size_t)src_tmp_stride * 2 + (size_t)dst_tmp_stride * 2;
    align_buffer_64(row_buf, buf_words * sizeof(uint16_t));
    if (!row_buf) {
      return 1;
    }
    uint16_t* su = (uint16_t*)row_buf;
    uint16_t* sv = su + src_tmp_stride;
    uint16_t* du = sv + src_tmp_stride;
    uint16_t* dv = du + dst_tmp_stride;
    SplitUVRow_16Func SplitUVRow = GetSplitUVRow_16(src_width);
    MergeUVRow_16Func MergeUVRow = GetMergeUVRow_16(dst_width);

    if (dst_height == 1) {
      SplitUVRow(src_uv + ((src_height - 1) / 2) * src_stride, su, sv, depth,
                 src_width);
      ScaleRowUp(su, du, dst_width);
      ScaleRowUp(sv, dv, dst_width);
      MergeUVRow(du, dv, dst_uv, depth, dst_width);
    } else {
      uint32_t uy = (1 << 15) - 1;
      int dy = FixedDiv(src_height - 1, dst_height - 1);
      for (i = 0; i < dst_height; ++i) {
        int yi = uy >> 16;
        SplitUVRow(src_uv + yi * src_stride, su, sv, depth, src_width);
        ScaleRowUp(su, du, dst_width);
        ScaleRowUp(sv, dv, dst_width);
        MergeUVRow(du, dv, dst_uv, depth, dst_width);
        dst_uv += dst_stride;
        uy += dy;
      }
    }
    free_aligned_buffer_64(row_buf);
  }
  return 0;
}

// Scale 16 bit UV, up by 2 times.
// This is an optimized version for scaling up a plane to 2 times of
// its original size, using bilinear interpolation.
// This is used to scale U and V planes of P010 to P410.
static int ScaleUVBilinearUp2_16(int src_width,
                                 int src_height,
                                 int dst_width,
                                 int dst_height,
                                 ptrdiff_t src_stride,
                                 ptrdiff_t dst_stride,
                                 const uint16_t* src_ptr,
                                 uint16_t* dst_ptr,
                                 int depth) {
  int x;

  // This function can only scale up by 2 times.
  assert(src_width == ((dst_width + 1) / 2));
  assert(src_height == ((dst_height + 1) / 2));

  if (depth == 16) {
    void (*Scale2RowUp)(const uint16_t* src_ptr, ptrdiff_t src_stride,
                        uint16_t* dst_ptr, ptrdiff_t dst_stride,
                        int dst_width) = ScaleUVRowUp2_Bilinear_16_Any_C;
#ifdef HAS_SCALEUVROWUP2_BILINEAR_16_SSE41
    if (TestCpuFlag(kCpuHasSSE41)) {
      Scale2RowUp = ScaleUVRowUp2_Bilinear_16_Any_SSE41;
    }
#endif
#ifdef HAS_SCALEUVROWUP2_BILINEAR_16_AVX2
    if (TestCpuFlag(kCpuHasAVX2)) {
      Scale2RowUp = ScaleUVRowUp2_Bilinear_16_Any_AVX2;
    }
#endif
#ifdef HAS_SCALEUVROWUP2_BILINEAR_16_NEON
    if (TestCpuFlag(kCpuHasNEON)) {
      Scale2RowUp = ScaleUVRowUp2_Bilinear_16_Any_NEON;
    }
#endif
#ifdef HAS_SCALEUVROWUP2_BILINEAR_16_RVV
    if (TestCpuFlag(kCpuHasRVV)) {
      Scale2RowUp = ScaleUVRowUp2_Bilinear_16_RVV;
    }
#endif
#ifdef HAS_SCALEUVROWUP2_BILINEAR_16_HVX
    if (TestCpuFlag(kCpuHasHVX)) {
      Scale2RowUp = ScaleUVRowUp2_Bilinear_16_HVX;
    }
#endif
#ifdef HAS_SCALEUVROWUP2_BILINEAR_16_WASMSIMD
    if (TestCpuFlag(kCpuHasWASMSIMD)) {
      Scale2RowUp = ScaleUVRowUp2_Bilinear_16_Any_WASMSIMD;
    }
#endif
#ifdef HAS_SCALEUVROWUP2_BILINEAR_16_LSX
    if (TestCpuFlag(kCpuHasLSX)) {
      Scale2RowUp = ScaleUVRowUp2_Bilinear_16_Any_LSX;
    }
#endif
#ifdef HAS_SCALEUVROWUP2_BILINEAR_16_LASX
    if (TestCpuFlag(kCpuHasLASX)) {
      Scale2RowUp = ScaleUVRowUp2_Bilinear_16_Any_LASX;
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
    return 0;
  }

  {
    void (*Scale2RowUp)(const uint16_t* src_ptr, ptrdiff_t src_stride,
                        uint16_t* dst_ptr, ptrdiff_t dst_stride,
                        int dst_width) = ScaleRowUp2_Bilinear_16_Any_C;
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
    const int src_tmp_stride = (src_width + 31) & ~31;
    const int dst_tmp_stride = (dst_width + 31) & ~31;
    const size_t buf_words =
        (size_t)src_tmp_stride * 4 + (size_t)dst_tmp_stride * 4;
    align_buffer_64(row_buf, buf_words * sizeof(uint16_t));
    if (!row_buf) {
      return 1;
    }
    uint16_t* u0 = (uint16_t*)row_buf;
    uint16_t* u1 = u0 + src_tmp_stride;
    uint16_t* v0 = u1 + src_tmp_stride;
    uint16_t* v1 = v0 + src_tmp_stride;
    uint16_t* du0 = v1 + src_tmp_stride;
    uint16_t* du1 = du0 + dst_tmp_stride;
    uint16_t* dv0 = du1 + dst_tmp_stride;
    uint16_t* dv1 = dv0 + dst_tmp_stride;
    SplitUVRow_16Func SplitUVRow = GetSplitUVRow_16(src_width);
    MergeUVRow_16Func MergeUVRow = GetMergeUVRow_16(dst_width);

    SplitUVRow(src_ptr, u0, v0, depth, src_width);
    Scale2RowUp(u0, 0, du0, 0, dst_width);
    Scale2RowUp(v0, 0, dv0, 0, dst_width);
    MergeUVRow(du0, dv0, dst_ptr, depth, dst_width);
    dst_ptr += dst_stride;
    for (x = 0; x < src_height - 1; ++x) {
      src_ptr += src_stride;
      SplitUVRow(src_ptr, u1, v1, depth, src_width);
      Scale2RowUp(u0, src_tmp_stride, du0, dst_tmp_stride, dst_width);
      Scale2RowUp(v0, src_tmp_stride, dv0, dst_tmp_stride, dst_width);
      MergeUVRow(du0, dv0, dst_ptr, depth, dst_width);
      MergeUVRow(du1, dv1, dst_ptr + dst_stride, depth, dst_width);
      dst_ptr += 2 * dst_stride;
      memcpy(u0, u1, (size_t)src_width * sizeof(uint16_t));
      memcpy(v0, v1, (size_t)src_width * sizeof(uint16_t));
    }
    if (!(dst_height & 1)) {
      Scale2RowUp(u0, 0, du0, 0, dst_width);
      Scale2RowUp(v0, 0, dv0, 0, dst_width);
      MergeUVRow(du0, dv0, dst_ptr, depth, dst_width);
    }
    free_aligned_buffer_64(row_buf);
  }
  return 0;
}

static int ScaleUVVertical_16_Depth(int src_height,
                                    int dst_width,
                                    int dst_height,
                                    ptrdiff_t src_stride,
                                    ptrdiff_t dst_stride,
                                    const uint16_t* src_uv,
                                    uint16_t* dst_uv,
                                    int x,
                                    int y,
                                    int dy,
                                    int depth) {
  const int dst_width_words = dst_width * 2;
  const int row_tmp_stride = (dst_width_words + 31) & ~31;
  const int div_scale = 1 << depth;
  const int mul_scale = 1 << (16 - depth);
  int64_t max_y = 0;
  int64_t y64 = y;
  int j;
  if (src_height > 1) {
    max_y = (((int64_t)src_height - 1) << 16) - 1;
  }
  src_uv += (x >> 16) * 2;
  align_buffer_64(row_buf, (size_t)row_tmp_stride * 3 * sizeof(uint16_t));
  if (!row_buf) {
    return 1;
  }
  {
    uint16_t* row0 = (uint16_t*)row_buf;
    uint16_t* row1 = row0 + row_tmp_stride;
    uint16_t* out = row1 + row_tmp_stride;
    DivideRow_16Func DivideRow = GetDivideRow_16(dst_width_words);
    InterpolateRow_16Func InterpolateRow =
        GetInterpolateRow_16(dst_width_words);
    MultiplyRow_16Func MultiplyRow = GetMultiplyRow_16(dst_width_words);
    for (j = 0; j < dst_height; ++j) {
      int yi;
      int yf;
      const uint16_t* src;
      if (y64 > max_y) {
        y64 = max_y;
      }
      yi = (int)(y64 >> 16);
      yf = (int)((y64 >> 8) & 255);
      src = src_uv + (ptrdiff_t)yi * src_stride;
      DivideRow(src, row0, div_scale, dst_width_words);
      if (yf != 0) {
        DivideRow(src + src_stride, row1, div_scale, dst_width_words);
        InterpolateRow(out, row0, row_tmp_stride, dst_width_words, yf);
        MultiplyRow(out, dst_uv, mul_scale, dst_width_words);
      } else {
        MultiplyRow(row0, dst_uv, mul_scale, dst_width_words);
      }
      dst_uv += dst_stride;
      y64 += dy;
    }
  }
  free_aligned_buffer_64(row_buf);
  return 0;
}

// Scale UV to/from any dimensions, without interpolation.
// Fixed point math is used for performance: The upper 16 bits
// of x and dx is the integer part of the source position and
// the lower 16 bits are the fixed decimal part.

static void ScaleUVSimple(int src_width,
                          int src_height,
                          int dst_width,
                          int dst_height,
                          ptrdiff_t src_stride,
                          ptrdiff_t dst_stride,
                          const uint8_t* src_uv,
                          uint8_t* dst_uv,
                          int x,
                          int dx,
                          int y,
                          int dy) {
  int j;
  const int64_t max_y = (int64_t)(src_height - 1) << 16;
  void (*ScaleUVCols)(uint8_t* dst_uv, const uint8_t* src_uv, int dst_width,
                      int x, int dx) = ScaleUVCols_C;
#if defined(HAS_SCALECOLS_16_AVX2) || defined(HAS_SCALECOLSUP2_16_AVX2) ||    \
    defined(HAS_SCALECOLS_16_NEON) || defined(HAS_SCALECOLSUP2_16_NEON) ||    \
    defined(HAS_SCALECOLS_16_RVV) || defined(HAS_SCALECOLSUP2_16_RVV) ||      \
    defined(HAS_SCALECOLS_16_HVX) || defined(HAS_SCALECOLSUP2_16_HVX) ||      \
    defined(HAS_SCALECOLS_16_WASMSIMD) ||                                     \
    defined(HAS_SCALECOLSUP2_16_WASMSIMD) || defined(HAS_SCALECOLS_16_LSX) || \
    defined(HAS_SCALECOLSUP2_16_LSX) || defined(HAS_SCALECOLS_16_LASX) ||     \
    defined(HAS_SCALECOLSUP2_16_LASX)
  // An 8-bit UV pixel is 2 bytes, identical to uint16_t for point sampling
  // when pointers and strides are 2-byte aligned.
  const int aligned_uv = (((uintptr_t)src_uv | (uintptr_t)dst_uv |
                           (uintptr_t)src_stride | (uintptr_t)dst_stride) &
                          1) == 0;
#endif
#if defined(HAS_SCALECOLS_16_AVX2)
  if (aligned_uv && TestCpuFlag(kCpuHasAVX2) && src_width < 32768) {
    ScaleUVCols = ScaleUVCols_Via16_AVX2;
  }
#elif defined(HAS_SCALECOLS_16_NEON)
  if (aligned_uv && TestCpuFlag(kCpuHasNEON) && src_width < 32768) {
    ScaleUVCols = ScaleUVCols_Via16_NEON;
  }
#elif defined(HAS_SCALECOLS_16_RVV)
  if (aligned_uv && TestCpuFlag(kCpuHasRVV) && src_width < 32768) {
    ScaleUVCols = ScaleUVCols_Via16_RVV;
  }
#elif defined(HAS_SCALECOLS_16_HVX)
  if (aligned_uv && TestCpuFlag(kCpuHasHVX) && src_width < 32768) {
    ScaleUVCols = ScaleUVCols_Via16_HVX;
  }
#elif defined(HAS_SCALECOLS_16_WASMSIMD)
  if (aligned_uv && TestCpuFlag(kCpuHasWASMSIMD) && src_width < 32768) {
    ScaleUVCols = ScaleUVCols_Via16_WASMSIMD;
  }
#elif defined(HAS_SCALECOLS_16_LSX) || defined(HAS_SCALECOLS_16_LASX)
#if defined(HAS_SCALECOLS_16_LSX)
  if (aligned_uv && TestCpuFlag(kCpuHasLSX) && src_width < 32768) {
    ScaleUVCols = ScaleUVCols_Via16_LSX;
  }
#endif
#if defined(HAS_SCALECOLS_16_LASX)
  if (aligned_uv && TestCpuFlag(kCpuHasLASX) && src_width < 32768) {
    ScaleUVCols = ScaleUVCols_Via16_LASX;
  }
#endif
#else
  (void)src_width;
#endif
  if (dx == 0x8000 && x < 0x8000) {
    ScaleUVCols = ScaleUVColsUp2_C;
#if defined(HAS_SCALECOLSUP2_16_AVX2)
    if (aligned_uv && TestCpuFlag(kCpuHasAVX2)) {
      ScaleUVCols = ScaleUVColsUp2_Via16_AVX2;
    }
#endif
#if defined(HAS_SCALECOLSUP2_16_NEON)
    if (aligned_uv && TestCpuFlag(kCpuHasNEON)) {
      ScaleUVCols = ScaleUVColsUp2_Via16_NEON;
    }
#endif
#if defined(HAS_SCALECOLSUP2_16_RVV)
    if (aligned_uv && TestCpuFlag(kCpuHasRVV)) {
      ScaleUVCols = ScaleUVColsUp2_Via16_RVV;
    }
#endif
#if defined(HAS_SCALECOLSUP2_16_HVX)
    if (aligned_uv && TestCpuFlag(kCpuHasHVX)) {
      ScaleUVCols = ScaleUVColsUp2_Via16_HVX;
    }
#endif
#if defined(HAS_SCALECOLSUP2_16_WASMSIMD)
    if (aligned_uv && TestCpuFlag(kCpuHasWASMSIMD)) {
      ScaleUVCols = ScaleUVColsUp2_Via16_WASMSIMD;
    }
#endif
#if defined(HAS_SCALECOLSUP2_16_LSX)
    if (aligned_uv && TestCpuFlag(kCpuHasLSX)) {
      ScaleUVCols = ScaleUVColsUp2_Via16_LSX;
    }
#endif
#if defined(HAS_SCALECOLSUP2_16_LASX)
    if (aligned_uv && TestCpuFlag(kCpuHasLASX)) {
      ScaleUVCols = ScaleUVColsUp2_Via16_LASX;
    }
#endif
  }

  int64_t y64 = y;
  for (j = 0; j < dst_height; ++j) {
    if (y64 > max_y) {
      y64 = max_y;
    }
    ScaleUVCols(dst_uv, src_uv + (y64 >> 16) * src_stride, dst_width, x, dx);
    dst_uv += dst_stride;
    y64 += dy;
  }
}

static void ScaleUVSimple_16(int src_width,
                             int src_height,
                             int dst_width,
                             int dst_height,
                             ptrdiff_t src_stride,
                             ptrdiff_t dst_stride,
                             const uint16_t* src_uv,
                             uint16_t* dst_uv,
                             int x,
                             int dx,
                             int y,
                             int dy) {
  int j;
  const int64_t max_y = (int64_t)(src_height - 1) << 16;
  (void)src_width;
  // A 16-bit UV pixel is 4 bytes, identical to ARGB for point sampling.
  void (*ScaleARGBCols)(uint8_t* dst_argb, const uint8_t* src_argb,
                        int dst_width, int x, int dx) = ScaleARGBCols_C;
#if defined(HAS_SCALEARGBCOLS_AVX2)
  if (TestCpuFlag(kCpuHasAVX2) && src_width < 32768) {
    ScaleARGBCols = ScaleARGBCols_AVX2;
  }
#endif
#if defined(HAS_SCALEARGBCOLS_NEON)
  if (TestCpuFlag(kCpuHasNEON) && src_width < 32768) {
    ScaleARGBCols = ScaleARGBCols_Any_NEON;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleARGBCols = ScaleARGBCols_NEON;
    }
  }
#endif
#if defined(HAS_SCALEARGBCOLS_LSX)
  if (TestCpuFlag(kCpuHasLSX) && src_width < 32768) {
    ScaleARGBCols = ScaleARGBCols_Any_LSX;
    if (IS_ALIGNED(dst_width, 4)) {
      ScaleARGBCols = ScaleARGBCols_LSX;
    }
  }
#endif
#if defined(HAS_SCALEARGBCOLS_LASX)
  if (TestCpuFlag(kCpuHasLASX) && src_width < 32768) {
    ScaleARGBCols = ScaleARGBCols_Any_LASX;
    if (IS_ALIGNED(dst_width, 8)) {
      ScaleARGBCols = ScaleARGBCols_LASX;
    }
  }
#endif
#if defined(HAS_SCALEARGBCOLS_WASMSIMD)
  if (TestCpuFlag(kCpuHasWASMSIMD) && src_width < 32768) {
    ScaleARGBCols = ScaleARGBCols_Any_WASMSIMD;
    if (IS_ALIGNED(dst_width, 4)) {
      ScaleARGBCols = ScaleARGBCols_WASMSIMD;
    }
  }
#endif
#if defined(HAS_SCALEARGBCOLS_RVV)
  if (TestCpuFlag(kCpuHasRVV) && src_width < 32768) {
    ScaleARGBCols = ScaleARGBCols_RVV;
  }
#endif
#if defined(HAS_SCALEARGBCOLS_HVX)
  if (TestCpuFlag(kCpuHasHVX) && src_width < 32768) {
    ScaleARGBCols = ScaleARGBCols_HVX;
  }
#endif
  if (dx == 0x8000 && x < 0x8000) {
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

  int64_t y64 = y;
  for (j = 0; j < dst_height; ++j) {
    if (y64 > max_y) {
      y64 = max_y;
    }
    ScaleARGBCols((uint8_t*)dst_uv,
                  (const uint8_t*)(src_uv + (y64 >> 16) * src_stride),
                  dst_width, x, dx);
    dst_uv += dst_stride;
    y64 += dy;
  }
}

// Copy UV with optional flipping
#if HAS_UVCOPY
static int UVCopy(const uint8_t* src_uv,
                  int src_stride_uv,
                  uint8_t* dst_uv,
                  int dst_stride_uv,
                  int width,
                  int height) {
  if (!src_uv || !dst_uv || width <= 0 || height == 0 || height == INT_MIN) {
    return -1;
  }
  // Negative height means invert the image.
  if (height < 0) {
    height = -height;
    src_uv = src_uv + (height - 1) * (ptrdiff_t)src_stride_uv;
    src_stride_uv = -src_stride_uv;
  }

  CopyPlane(src_uv, src_stride_uv, dst_uv, dst_stride_uv, width * 2, height);
  return 0;
}

static int UVCopy_16(const uint16_t* src_uv,
                     int src_stride_uv,
                     uint16_t* dst_uv,
                     int dst_stride_uv,
                     int width,
                     int height) {
  if (!src_uv || !dst_uv || width <= 0 || height == 0 || height == INT_MIN) {
    return -1;
  }
  // Negative height means invert the image.
  if (height < 0) {
    height = -height;
    src_uv = src_uv + (height - 1) * (ptrdiff_t)src_stride_uv;
    src_stride_uv = -src_stride_uv;
  }

  CopyPlane_16(src_uv, src_stride_uv, dst_uv, dst_stride_uv, width * 2, height);
  return 0;
}
#endif  // HAS_UVCOPY

// Scale a UV plane (from NV12)
// This function in turn calls a scaling function
// suitable for handling the desired resolutions.
static int ScaleUV(const uint8_t* src,
                   int src_stride,
                   int src_width,
                   int src_height,
                   uint8_t* dst,
                   int dst_stride,
                   int dst_width,
                   int dst_height,
                   int clip_x,
                   int clip_y,
                   int clip_width,
                   int clip_height,
                   enum FilterMode filtering) {
  // Initial source x/y coordinate and step values as 16.16 fixed point.
  int x = 0;
  int y = 0;
  int dx = 0;
  int dy = 0;
  // Simplify filtering when possible.
  filtering = ScaleFilterReduce(src_width, src_height, dst_width, dst_height,
                                filtering);

  // Negative src_height means invert the image.
  if (src_height < 0) {
    src_height = -src_height;
    src = src + (src_height - 1) * (ptrdiff_t)src_stride;
    src_stride = -src_stride;
  }
  ScaleSlope(src_width, src_height, dst_width, dst_height, filtering, &x, &y,
             &dx, &dy);
  if (clip_x) {
    int64_t clipf = (int64_t)(clip_x)*dx;
    x += (clipf & 0xffff);
    src += (clipf >> 16) * 2;
    dst += clip_x * 2;
  }
  if (clip_y) {
    int64_t clipf = (int64_t)(clip_y)*dy;
    y += (clipf & 0xffff);
    src += (clipf >> 16) * (ptrdiff_t)src_stride;
    dst += clip_y * (ptrdiff_t)dst_stride;
  }

#if HAS_SCALEUVBOX
  // Exactly 4 goes to the faster ScaleUVDown4Box below. Clipping is excluded
  // because whole source rows are accumulated.
  if (filtering == kFilterBox && !(dx == 0x40000 && dy == 0x40000) &&
      clip_x == 0 && clip_y == 0) {
    return ScaleUVBox(src_width, src_height, clip_width, clip_height,
                      src_stride, dst_stride, src, dst, x, dx, y, dy);
  }
#endif

  // Special case for integer step values.
  if (((dx | dy) & 0xffff) == 0) {
    if (!dx || !dy) {  // 1 pixel wide and/or tall.
      filtering = kFilterNone;
    } else {
      // Optimized even scale down. ie 2, 4, 6, 8, 10x.
      if (!(dx & 0x10000) && !(dy & 0x10000)) {
#if HAS_SCALEUVDOWN2
        if (dx == 0x20000 && dy == 0x20000) {
          // Optimized 1/2 downsample.
          ScaleUVDown2(src_width, src_height, clip_width, clip_height,
                       src_stride, dst_stride, src, dst, x, dx, y, dy,
                       filtering);
          return 0;
        }
#endif
#if HAS_SCALEUVDOWN4BOX
        if (dx == 0x40000 && dy == 0x40000 && filtering == kFilterBox) {
          // Optimized 1/4 box downsample.
          return ScaleUVDown4Box(src_width, src_height, clip_width, clip_height,
                                 src_stride, dst_stride, src, dst, x, dx, y,
                                 dy);
        }
#endif
#if HAS_SCALEUVDOWNEVEN
        ScaleUVDownEven(src_width, src_height, clip_width, clip_height,
                        src_stride, dst_stride, src, dst, x, dx, y, dy,
                        filtering);
        return 0;
#endif
      }
      // Optimized odd scale down. ie 3, 5, 7, 9x.
      if ((dx & 0x10000) && (dy & 0x10000)) {
        filtering = kFilterNone;
#ifdef HAS_UVCOPY
        if (dx == 0x10000 && dy == 0x10000) {
          // Straight copy.
          return UVCopy(src + (y >> 16) * (ptrdiff_t)src_stride + (x >> 16) * 2,
                        src_stride, dst, dst_stride, clip_width, clip_height);
        }
#endif
      }
    }
  }
  // HAS_SCALEPLANEVERTICAL
  if (dx == 0x10000 && (filtering == kFilterNone || (x & 0xffff) == 0)) {
    // Arbitrary scale vertically, but unscaled horizontally.
    ScalePlaneVertical(src_height, clip_width, clip_height, src_stride,
                       dst_stride, src, dst, x, y, dy, /*bpp=*/2, filtering);
    return 0;
  }
  if ((filtering == kFilterLinear) && ((dst_width + 1) / 2 == src_width)) {
    ScaleUVLinearUp2(src_width, src_height, clip_width, clip_height, src_stride,
                     dst_stride, src, dst);
    return 0;
  }
  if ((clip_height + 1) / 2 == src_height &&
      (clip_width + 1) / 2 == src_width &&
      (filtering == kFilterBilinear || filtering == kFilterBox)) {
    ScaleUVBilinearUp2(src_width, src_height, clip_width, clip_height,
                       src_stride, dst_stride, src, dst);
    return 0;
  }
#if HAS_SCALEUVBILINEARUP
  if (filtering && dy < 65536) {
    return ScaleUVBilinearUp(src_width, src_height, clip_width, clip_height,
                             src_stride, dst_stride, src, dst, x, dx, y, dy,
                             filtering);
  }
#endif
#if HAS_SCALEUVBILINEARDOWN
  if (filtering) {
    return ScaleUVBilinearDown(src_width, src_height, clip_width, clip_height,
                               src_stride, dst_stride, src, dst, x, dx, y, dy,
                               filtering);
  }
#endif
  ScaleUVSimple(src_width, src_height, clip_width, clip_height, src_stride,
                dst_stride, src, dst, x, dx, y, dy);
  return 0;
}

// Scale an UV image.
LIBYUV_API
int UVScale(const uint8_t* src_uv,
            int src_stride_uv,
            int src_width,
            int src_height,
            uint8_t* dst_uv,
            int dst_stride_uv,
            int dst_width,
            int dst_height,
            enum FilterMode filtering) {
  if (!src_uv || src_width <= 0 || src_height == 0 || src_width > 32768 ||
      src_height < -32768 || src_height > 32768 || !dst_uv || dst_width <= 0 ||
      dst_height <= 0) {
    return -1;
  }
  return ScaleUV(src_uv, src_stride_uv, src_width, src_height, dst_uv,
                 dst_stride_uv, dst_width, dst_height, 0, 0, dst_width,
                 dst_height, filtering);
}

// Scale a 16-bit UV plane (from P010/P210/P410 or full 16-bit UV)
static int ScaleUV_16(const uint16_t* src,
                      int src_stride,
                      int src_width,
                      int src_height,
                      uint16_t* dst,
                      int dst_stride,
                      int dst_width,
                      int dst_height,
                      int clip_x,
                      int clip_y,
                      int clip_width,
                      int clip_height,
                      enum FilterMode filtering,
                      int depth) {
  // Initial source x/y coordinate and step values as 16.16 fixed point.
  int x = 0;
  int y = 0;
  int dx = 0;
  int dy = 0;
  const enum FilterMode orig_filtering = filtering;
  // Simplify filtering when possible.
  filtering = ScaleFilterReduce(src_width, src_height, dst_width, dst_height,
                                filtering);

  // Negative src_height means invert the image.
  if (src_height < 0) {
    src_height = -src_height;
    src = src + (src_height - 1) * (ptrdiff_t)src_stride;
    src_stride = -src_stride;
  }
  ScaleSlope(src_width, src_height, dst_width, dst_height, filtering, &x, &y,
             &dx, &dy);
  if (clip_x) {
    int64_t clipf = (int64_t)(clip_x)*dx;
    x += (clipf & 0xffff);
    src += (clipf >> 16) * 2;
    dst += clip_x * 2;
  }
  if (clip_y) {
    int64_t clipf = (int64_t)(clip_y)*dy;
    y += (clipf & 0xffff);
    src += (clipf >> 16) * (ptrdiff_t)src_stride;
    dst += clip_y * (ptrdiff_t)dst_stride;
  }

#if HAS_SCALEUVBOX
  // Exactly 4 goes to the faster ScaleUVDown4Box_16 below. Clipping is excluded
  // because whole source rows are accumulated.
  if (filtering == kFilterBox && !(dx == 0x40000 && dy == 0x40000) &&
      clip_x == 0 && clip_y == 0) {
    return ScaleUVBox_16(src_width, src_height, clip_width, clip_height,
                         src_stride, dst_stride, src, dst, x, dx, y, dy, depth);
  }
#endif

  // Special case for integer step values.
  if (((dx | dy) & 0xffff) == 0) {
    if (!dx || !dy) {  // 1 pixel wide and/or tall.
      filtering = kFilterNone;
    } else {
      // Optimized even scale down. ie 2, 4, 6, 8, 10x.
      if (!(dx & 0x10000) && !(dy & 0x10000)) {
#if HAS_SCALEUVDOWN2
        if (dx == 0x20000 && dy == 0x20000) {
          // Optimized 1/2 downsample.
          return ScaleUVDown2_16(src_width, src_height, clip_width, clip_height,
                                 src_stride, dst_stride, src, dst, x, dx, y, dy,
                                 filtering, depth);
        }
#endif
#if HAS_SCALEUVDOWN4BOX
        if (dx == 0x40000 && dy == 0x40000 && filtering == kFilterBox) {
          // Optimized 1/4 box downsample.
          return ScaleUVDown4Box_16(src_width, src_height, clip_width,
                                    clip_height, src_stride, dst_stride, src,
                                    dst, x, dx, y, dy, depth);
        }
#endif
#if HAS_SCALEUVDOWNEVEN
        return ScaleUVDownEven_16(src_width, src_height, clip_width,
                                  clip_height, src_stride, dst_stride, src, dst,
                                  x, dx, y, dy, filtering, depth);
#endif
      }
      // Optimized odd scale down. ie 3, 5, 7, 9x.
      if ((dx & 0x10000) && (dy & 0x10000)) {
        filtering = kFilterNone;
#ifdef HAS_UVCOPY
        if (dx == 0x10000 && dy == 0x10000) {
          // Straight copy.
          return UVCopy_16(
              src + (y >> 16) * (ptrdiff_t)src_stride + (x >> 16) * 2,
              src_stride, dst, dst_stride, clip_width, clip_height);
        }
#endif
      }
    }
  }

  // ScaleFilterReduce reduces a 1 pixel wide source to kFilterNone to avoid
  // reading a second source column. The Up2 kernels clamp their last pixel and
  // only read the 1 source column when dst_width <= 2, so restore Linear or
  // Bilinear for 2x upscales (e.g., P010ToP410 and P210ToP410 on 1-2 pixel wide
  // images) when the caller requested filtering.
  if (orig_filtering != kFilterNone && filtering == kFilterNone &&
      src_width == 1 && dst_width <= 2 && clip_x == 0 && clip_y == 0) {
    if (clip_height == src_height && (dst_width + 1) / 2 == src_width) {
      return ScaleUVLinearUp2_16(src_width, src_height, clip_width, clip_height,
                                 src_stride, dst_stride, src, dst, depth);
    }
    if ((clip_height + 1) / 2 == src_height &&
        (clip_width + 1) / 2 == src_width && orig_filtering != kFilterLinear) {
      return ScaleUVBilinearUp2_16(src_width, src_height, clip_width,
                                   clip_height, src_stride, dst_stride, src,
                                   dst, depth);
    }
  }

  // HAS_SCALEPLANEVERTICAL
  if (dx == 0x10000 && (filtering == kFilterNone || (x & 0xffff) == 0)) {
    // Arbitrary scale vertically, but unscaled horizontally.
    if (depth < 16 && filtering == kFilterBilinear) {
      return ScaleUVVertical_16_Depth(src_height, clip_width, clip_height,
                                      src_stride, dst_stride, src, dst, x, y,
                                      dy, depth);
    }
    ScalePlaneVertical_16(src_height, clip_width, clip_height, src_stride,
                          dst_stride, src, dst, x, y, dy, /*wpp=*/2, filtering);
    return 0;
  }
  if ((filtering == kFilterLinear) && ((dst_width + 1) / 2 == src_width)) {
    return ScaleUVLinearUp2_16(src_width, src_height, clip_width, clip_height,
                               src_stride, dst_stride, src, dst, depth);
  }
  if ((clip_height + 1) / 2 == src_height &&
      (clip_width + 1) / 2 == src_width &&
      (filtering == kFilterBilinear || filtering == kFilterBox)) {
    return ScaleUVBilinearUp2_16(src_width, src_height, clip_width, clip_height,
                                 src_stride, dst_stride, src, dst, depth);
  }
#if HAS_SCALEUVBILINEARUP
  if (filtering && dy < 65536) {
    return ScaleUVBilinearUp_16(src_width, src_height, clip_width, clip_height,
                                src_stride, dst_stride, src, dst, x, dx, y, dy,
                                filtering, depth);
  }
#endif
#if HAS_SCALEUVBILINEARDOWN
  if (filtering) {
    return ScaleUVBilinearDown_16(src_width, src_height, clip_width,
                                  clip_height, src_stride, dst_stride, src, dst,
                                  x, dx, y, dy, filtering, depth);
  }
#endif
  ScaleUVSimple_16(src_width, src_height, clip_width, clip_height, src_stride,
                   dst_stride, src, dst, x, dx, y, dy);
  return 0;
}

int UVScale_16_Depth(const uint16_t* src_uv,
                     int src_stride_uv,
                     int src_width,
                     int src_height,
                     uint16_t* dst_uv,
                     int dst_stride_uv,
                     int dst_width,
                     int dst_height,
                     enum FilterMode filtering,
                     int depth) {
  if (!src_uv || src_width <= 0 || src_height == 0 || src_width > 32768 ||
      src_height < -32768 || src_height > 32768 || !dst_uv || dst_width <= 0 ||
      dst_height <= 0 || depth < 8 || depth > 16) {
    return -1;
  }
  return ScaleUV_16(src_uv, src_stride_uv, src_width, src_height, dst_uv,
                    dst_stride_uv, dst_width, dst_height, 0, 0, dst_width,
                    dst_height, filtering, depth);
}

// Scale a 16 bit UV image.
LIBYUV_API
int UVScale_16(const uint16_t* src_uv,
               int src_stride_uv,
               int src_width,
               int src_height,
               uint16_t* dst_uv,
               int dst_stride_uv,
               int dst_width,
               int dst_height,
               enum FilterMode filtering) {
  return UVScale_16_Depth(src_uv, src_stride_uv, src_width, src_height, dst_uv,
                          dst_stride_uv, dst_width, dst_height, filtering, 16);
}

#ifdef __cplusplus
}  // extern "C"
}  // namespace libyuv
#endif
