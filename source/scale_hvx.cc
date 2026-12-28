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

#if !defined(LIBYUV_DISABLE_HVX) && defined(__HVX__)
#include <assert.h>
#include <hexagon_protos.h>
#include <hexagon_types.h>
#include <hvx_hexagon_protos.h>
#include <string.h>

#ifdef __cplusplus
namespace libyuv {
extern "C" {
#endif

static __inline HVX_Vector vloada(const void* ptr) {
  HVX_Vector v;
  memcpy(&v, (const HVX_Vector*)((uintptr_t)ptr & ~(uintptr_t)127), sizeof(v));
  return v;
}

static __inline HVX_UVector vloadu(const void* ptr) {
  HVX_UVector v;
  memcpy(&v, ptr, sizeof(v));
  return v;
}

static __inline void vstoreu(void* ptr, HVX_UVector v) {
  memcpy(ptr, &v, sizeof(v));
}

static __inline void vstoreu_partial(void* dst, HVX_Vector v, int n) {
  if (n >= 128) {
    vstoreu(dst, v);
  } else if (n > 0) {
    const uintptr_t addr = (uintptr_t)dst;
    const uintptr_t offset = addr & 127;
    HVX_Vector value = Q6_V_vlalign_VVR(v, v, addr);
    HVX_VectorPred ql_not = Q6_Q_vsetq_R(addr);
    HVX_VectorPred qr = Q6_Q_vsetq2_R(offset + (uintptr_t)n);
    if (offset + (uintptr_t)n > 128) {
      Q6_vmem_QRIV(qr, (uint8_t*)dst + 128, value);
      qr = Q6_Q_vcmp_eq_VbVb(value, value);
    }
    ql_not = Q6_Q_or_QQn(ql_not, qr);
    Q6_vmem_QnRIV(ql_not, dst, value);
  }
}

static __inline HVX_Vector vloadu_partial_zero(const void* src, int n) {
  if (n >= 128) {
    return vloadu(src);
  }
  if (n <= 0) {
    return Q6_V_vzero();
  }
  const uintptr_t addr = (uintptr_t)src;
  const uintptr_t offset = addr & 127;
  HVX_Vector v0 = vloada(src);
  HVX_Vector v1 =
      (offset + (uintptr_t)n > 128) ? vloada((const uint8_t*)src + 128) : v0;
  HVX_Vector v = Q6_V_valign_VVR(v1, v0, addr);
  return Q6_V_vmux_QVV(Q6_Q_vsetq_R(n), v, Q6_V_vzero());
}

void ScaleAddRow_HVX(const uint8_t* src_ptr, uint16_t* dst_ptr, int src_width) {
  while (src_width > 0) {
    int w = src_width >= 128 ? 128 : src_width;
    HVX_Vector s = vloadu_partial_zero(src_ptr, w);
    HVX_VectorPair s16 = Q6_Wuh_vunpack_Vub(s);
    int b0 = w > 64 ? 128 : w * 2;
    HVX_Vector d0 = vloadu_partial_zero(dst_ptr, b0);
    d0 = Q6_Vh_vadd_VhVh(d0, Q6_V_lo_W(s16));
    vstoreu_partial(dst_ptr, d0, b0);
    if (w > 64) {
      int b1 = (w - 64) * 2;
      HVX_Vector d1 = vloadu_partial_zero(dst_ptr + 64, b1);
      d1 = Q6_Vh_vadd_VhVh(d1, Q6_V_hi_W(s16));
      vstoreu_partial(dst_ptr + 64, d1, b1);
    }
    src_ptr += 128;
    dst_ptr += 128;
    src_width -= 128;
  }
}

void ScaleAddRow_16_HVX(const uint16_t* src_ptr,
                        uint32_t* dst_ptr,
                        int src_width) {
  while (src_width >= 64) {
    HVX_Vector s = vloadu(src_ptr);
    HVX_VectorPair s32 = Q6_Wuw_vunpack_Vuh(s);
    HVX_Vector d0 = vloadu(dst_ptr);
    HVX_Vector d1 = vloadu(dst_ptr + 32);
    d0 = Q6_Vw_vadd_VwVw(d0, Q6_V_lo_W(s32));
    d1 = Q6_Vw_vadd_VwVw(d1, Q6_V_hi_W(s32));
    vstoreu(dst_ptr, d0);
    vstoreu(dst_ptr + 32, d1);
    src_ptr += 64;
    dst_ptr += 64;
    src_width -= 64;
  }
  if (src_width > 0) {
    HVX_Vector s = vloadu_partial_zero(src_ptr, src_width * 2);
    HVX_VectorPair s32 = Q6_Wuw_vunpack_Vuh(s);
    int b0 = src_width > 32 ? 128 : src_width * 4;
    HVX_Vector d0 = vloadu_partial_zero(dst_ptr, b0);
    d0 = Q6_Vw_vadd_VwVw(d0, Q6_V_lo_W(s32));
    vstoreu_partial(dst_ptr, d0, b0);
    if (src_width > 32) {
      int b1 = (src_width - 32) * 4;
      HVX_Vector d1 = vloadu_partial_zero(dst_ptr + 32, b1);
      d1 = Q6_Vw_vadd_VwVw(d1, Q6_V_hi_W(s32));
      vstoreu_partial(dst_ptr + 32, d1, b1);
    }
  }
}

// vrdelta control vectors to compact 3 vectors of 3-column UV sums into 1
// vector of 32 UV pairs (64 uint16_t):
// kUVAddCols3P0 routes dwords 0, 3, ..., 30 -> dwords 0..10 (bytes 0..43)
static const uint8_t kUVAddCols3P0[128] __attribute__((aligned(128))) = {
    0x00, 0x00, 0x00, 0x00, 0x08, 0x08, 0x08, 0x08, 0x10, 0x10, 0x10, 0x10,
    0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20,
    0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40,
    0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x08, 0x08, 0x08, 0x08,
    0x00, 0x00, 0x00, 0x00, 0x08, 0x08, 0x08, 0x08, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x10, 0x10, 0x10, 0x10, 0x08, 0x08, 0x08, 0x08,
    0x00, 0x00, 0x00, 0x00, 0x08, 0x08, 0x08, 0x08, 0x10, 0x10, 0x10, 0x10,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
// kUVAddCols3P1 routes dwords 1, 4, ..., 31 -> dwords 11..21 (bytes 44..87)
static const uint8_t kUVAddCols3P1[128] __attribute__((aligned(128))) = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x08, 0x08, 0x08, 0x08, 0x00, 0x00, 0x00, 0x00, 0x08, 0x08, 0x08, 0x08,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x20, 0x20, 0x20, 0x20,
    0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x10, 0x10, 0x10, 0x10,
    0x08, 0x08, 0x08, 0x08, 0x00, 0x00, 0x00, 0x00, 0x08, 0x08, 0x08, 0x08,
    0x10, 0x10, 0x10, 0x10, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20,
    0x20, 0x20, 0x20, 0x20, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x08, 0x08, 0x08, 0x08, 0x00, 0x00, 0x00, 0x00, 0x08, 0x08, 0x08, 0x08,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
// kUVAddCols3P2 routes dwords 2, 5, ..., 29 -> dwords 22..31 (bytes 88..127)
static const uint8_t kUVAddCols3P2[128] __attribute__((aligned(128))) = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x10, 0x10, 0x10, 0x10, 0x08, 0x08, 0x08, 0x08, 0x00, 0x00, 0x00, 0x00,
    0x08, 0x08, 0x08, 0x08, 0x10, 0x10, 0x10, 0x10, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x08, 0x08, 0x08, 0x08, 0x00, 0x00, 0x00, 0x00,
    0x08, 0x08, 0x08, 0x08, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40,
    0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40,
    0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20,
    0x10, 0x10, 0x10, 0x10, 0x08, 0x08, 0x08, 0x08,
};

void ScaleUVAddCols3_HVX(int dst_width,
                         int scaleval,
                         const uint16_t* src_uv,
                         uint8_t* dst_uv) {
  const HVX_Vector p0 = vloada(kUVAddCols3P0);
  const HVX_Vector p1 = vloada(kUVAddCols3P1);
  const HVX_Vector p2 = vloada(kUVAddCols3P2);
  const HVX_VectorPred q44 = Q6_Q_vsetq_R(44);
  const HVX_VectorPred q88 = Q6_Q_vsetq_R(88);
  const uint32_t scale_splat =
      ((uint32_t)(uint16_t)scaleval << 16) | (uint16_t)scaleval;
  while (dst_width > 0) {
    int w = dst_width >= 32 ? 32 : dst_width;
    int src_bytes = w * 12;
    HVX_Vector v0 =
        vloadu_partial_zero(src_uv, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector v1 =
        src_bytes > 128
            ? vloadu_partial_zero((const uint8_t*)src_uv + 128,
                                  src_bytes > 256 ? 128 : src_bytes - 128)
            : Q6_V_vzero();
    HVX_Vector v2 =
        src_bytes > 256
            ? vloadu_partial_zero((const uint8_t*)src_uv + 256, src_bytes - 256)
            : Q6_V_vzero();

    HVX_Vector s0 =
        Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(v0, Q6_V_valign_VVR(v1, v0, 4)),
                        Q6_V_valign_VVR(v1, v0, 8));
    HVX_Vector s1 =
        Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(v1, Q6_V_valign_VVR(v2, v1, 4)),
                        Q6_V_valign_VVR(v2, v1, 8));
    HVX_Vector s2 =
        Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(v2, Q6_V_valign_VVR(v2, v2, 4)),
                        Q6_V_valign_VVR(v2, v2, 8));

    HVX_Vector sum = Q6_V_vmux_QVV(
        q44, Q6_V_vrdelta_VV(s0, p0),
        Q6_V_vmux_QVV(q88, Q6_V_vrdelta_VV(s1, p1), Q6_V_vrdelta_VV(s2, p2)));

    HVX_VectorPair prod = Q6_Wuw_vmpy_VuhRuh(sum, scale_splat);
    HVX_Vector scaled = Q6_Vh_vshuffo_VhVh(Q6_V_hi_W(prod), Q6_V_lo_W(prod));
    HVX_Vector out = Q6_Vub_vpack_VhVh_sat(scaled, scaled);
    vstoreu_partial(dst_uv, out, w * 2);
    src_uv += 192;
    dst_uv += 64;
    dst_width -= 32;
  }
}

void ScaleRowDown2_HVX(const uint8_t* src_ptr,
                       ptrdiff_t src_stride,
                       uint8_t* dst,
                       int dst_width) {
  (void)src_stride;
  while (dst_width > 0) {
    int w = dst_width >= 128 ? 128 : dst_width;
    int src_bytes = w * 2;
    HVX_Vector s0 =
        vloadu_partial_zero(src_ptr, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector s1 = src_bytes > 128
                        ? vloadu_partial_zero(src_ptr + 128, src_bytes - 128)
                        : Q6_V_vzero();
    HVX_VectorPair d = Q6_W_vdeal_VVR(s1, s0, -1);
    vstoreu_partial(dst, Q6_V_hi_W(d), w);
    src_ptr += 256;
    dst += 128;
    dst_width -= 128;
  }
}

void ScaleRowDown2Box_HVX(const uint8_t* src_ptr,
                          ptrdiff_t src_stride,
                          uint8_t* dst,
                          int dst_width) {
  const uint8_t* s = src_ptr;
  const uint8_t* t = src_ptr + src_stride;
  const int32_t kOnes = 0x01010101;
  HVX_Vector vtwo = Q6_Vh_vsplat_R(2);
  while (dst_width > 0) {
    int w = dst_width >= 128 ? 128 : dst_width;
    int src_bytes = w * 2;
    HVX_Vector s0 = vloadu_partial_zero(s, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector t0 = vloadu_partial_zero(t, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector sum0 = Q6_Vh_vdmpy_VubRb(s0, kOnes);
    sum0 = Q6_Vh_vdmpyacc_VhVubRb(sum0, t0, kOnes);
    sum0 = Q6_Vh_vasr_VhR(Q6_Vh_vadd_VhVh(sum0, vtwo), 2);

    HVX_Vector sum1 = Q6_V_vzero();
    if (src_bytes > 128) {
      HVX_Vector s1 = vloadu_partial_zero(s + 128, src_bytes - 128);
      HVX_Vector t1 = vloadu_partial_zero(t + 128, src_bytes - 128);
      sum1 = Q6_Vh_vdmpy_VubRb(s1, kOnes);
      sum1 = Q6_Vh_vdmpyacc_VhVubRb(sum1, t1, kOnes);
      sum1 = Q6_Vh_vasr_VhR(Q6_Vh_vadd_VhVh(sum1, vtwo), 2);
    }
    HVX_Vector out = Q6_Vub_vpack_VhVh_sat(sum1, sum0);
    vstoreu_partial(dst, out, w);
    s += 256;
    t += 256;
    dst += 128;
    dst_width -= 128;
  }
}

void ScaleRowDown2_16_HVX(const uint16_t* src_ptr,
                          ptrdiff_t src_stride,
                          uint16_t* dst,
                          int dst_width) {
  (void)src_stride;
  while (dst_width > 0) {
    int w = dst_width >= 64 ? 64 : dst_width;
    int src_bytes = w * 4;
    HVX_Vector s0 =
        vloadu_partial_zero(src_ptr, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector s1 = src_bytes > 128
                        ? vloadu_partial_zero(src_ptr + 64, src_bytes - 128)
                        : Q6_V_vzero();
    HVX_VectorPair d = Q6_W_vdeal_VVR(s1, s0, -2);
    vstoreu_partial(dst, Q6_V_hi_W(d), w * 2);
    src_ptr += 128;
    dst += 64;
    dst_width -= 64;
  }
}

void ScaleRowDown2Box_16_HVX(const uint16_t* src_ptr,
                             ptrdiff_t src_stride,
                             uint16_t* dst,
                             int dst_width) {
  const uint16_t* s = src_ptr;
  const uint16_t* t = src_ptr + src_stride;
  HVX_Vector vtwo = Q6_V_vsplat_R(2);
  while (dst_width > 0) {
    int w = dst_width >= 64 ? 64 : dst_width;
    int src_bytes = w * 4;
    HVX_Vector s0 = vloadu_partial_zero(s, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector t0 = vloadu_partial_zero(t, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector s1 = src_bytes > 128
                        ? vloadu_partial_zero(s + 64, src_bytes - 128)
                        : Q6_V_vzero();
    HVX_Vector t1 = src_bytes > 128
                        ? vloadu_partial_zero(t + 64, src_bytes - 128)
                        : Q6_V_vzero();
    HVX_VectorPair ds = Q6_W_vdeal_VVR(s1, s0, -2);
    HVX_VectorPair dt = Q6_W_vdeal_VVR(t1, t0, -2);
    HVX_VectorPair s_even = Q6_Wuw_vunpack_Vuh(Q6_V_lo_W(ds));
    HVX_VectorPair s_odd = Q6_Wuw_vunpack_Vuh(Q6_V_hi_W(ds));
    HVX_VectorPair t_even = Q6_Wuw_vunpack_Vuh(Q6_V_lo_W(dt));
    HVX_VectorPair t_odd = Q6_Wuw_vunpack_Vuh(Q6_V_hi_W(dt));

    HVX_Vector sum_lo = Q6_Vw_vadd_VwVw(Q6_V_lo_W(s_even), Q6_V_lo_W(s_odd));
    sum_lo = Q6_Vw_vadd_VwVw(sum_lo, Q6_V_lo_W(t_even));
    sum_lo = Q6_Vw_vadd_VwVw(sum_lo, Q6_V_lo_W(t_odd));
    sum_lo = Q6_Vw_vasr_VwR(Q6_Vw_vadd_VwVw(sum_lo, vtwo), 2);

    HVX_Vector sum_hi = Q6_Vw_vadd_VwVw(Q6_V_hi_W(s_even), Q6_V_hi_W(s_odd));
    sum_hi = Q6_Vw_vadd_VwVw(sum_hi, Q6_V_hi_W(t_even));
    sum_hi = Q6_Vw_vadd_VwVw(sum_hi, Q6_V_hi_W(t_odd));
    sum_hi = Q6_Vw_vasr_VwR(Q6_Vw_vadd_VwVw(sum_hi, vtwo), 2);

    HVX_Vector out = Q6_Vuh_vpack_VwVw_sat(sum_hi, sum_lo);
    vstoreu_partial(dst, out, w * 2);
    s += 128;
    t += 128;
    dst += 64;
    dst_width -= 64;
  }
}

void ScaleRowDown4_HVX(const uint8_t* src_ptr,
                       ptrdiff_t src_stride,
                       uint8_t* dst_ptr,
                       int dst_width) {
  (void)src_stride;
  while (dst_width > 0) {
    int w = dst_width >= 128 ? 128 : dst_width;
    int src_bytes = w * 4;
    HVX_Vector s0 =
        vloadu_partial_zero(src_ptr, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector s1 =
        src_bytes > 128
            ? vloadu_partial_zero(src_ptr + 128,
                                  src_bytes > 256 ? 128 : src_bytes - 128)
            : Q6_V_vzero();
    HVX_Vector s2 =
        src_bytes > 256
            ? vloadu_partial_zero(src_ptr + 256,
                                  src_bytes > 384 ? 128 : src_bytes - 256)
            : Q6_V_vzero();
    HVX_Vector s3 = src_bytes > 384
                        ? vloadu_partial_zero(src_ptr + 384, src_bytes - 384)
                        : Q6_V_vzero();
    HVX_VectorPair d01 = Q6_W_vdeal_VVR(s1, s0, -1);
    HVX_VectorPair d23 = Q6_W_vdeal_VVR(s3, s2, -1);
    HVX_VectorPair d_even = Q6_W_vdeal_VVR(Q6_V_lo_W(d23), Q6_V_lo_W(d01), -1);
    vstoreu_partial(dst_ptr, Q6_V_hi_W(d_even), w);
    src_ptr += 512;
    dst_ptr += 128;
    dst_width -= 128;
  }
}

void ScaleRowDown4Box_HVX(const uint8_t* src_ptr,
                          ptrdiff_t src_stride,
                          uint8_t* dst_ptr,
                          int dst_width) {
  const uint8_t* r0 = src_ptr;
  const uint8_t* r1 = r0 + src_stride;
  const uint8_t* r2 = r1 + src_stride;
  const uint8_t* r3 = r2 + src_stride;
  const int32_t kOnes = 0x01010101;
  while (dst_width >= 128) {
    HVX_Vector sum[4];
    for (int c = 0; c < 4; ++c) {
      HVX_Vector s = Q6_Vw_vrmpy_VubRb(vloadu(r0 + c * 128), kOnes);
      s = Q6_Vw_vrmpyacc_VwVubRb(s, vloadu(r1 + c * 128), kOnes);
      s = Q6_Vw_vrmpyacc_VwVubRb(s, vloadu(r2 + c * 128), kOnes);
      s = Q6_Vw_vrmpyacc_VwVubRb(s, vloadu(r3 + c * 128), kOnes);
      sum[c] = s;
    }
    HVX_Vector s01 = Q6_Vh_vpack_VwVw_sat(sum[1], sum[0]);
    HVX_Vector s23 = Q6_Vh_vpack_VwVw_sat(sum[3], sum[2]);
    vstoreu(dst_ptr, Q6_Vb_vdeal_Vb(Q6_Vub_vasr_VhVhR_rnd_sat(s23, s01, 4)));
    r0 += 512;
    r1 += 512;
    r2 += 512;
    r3 += 512;
    dst_ptr += 128;
    dst_width -= 128;
  }
  if (dst_width > 0) {
    int src_bytes = dst_width * 4;
    HVX_Vector sum[4];
    for (int c = 0; c < 4; ++c) {
      int rem = src_bytes - c * 128;
      if (rem > 0) {
        int b = rem > 128 ? 128 : rem;
        HVX_Vector v0 = vloadu_partial_zero(r0 + c * 128, b);
        HVX_Vector v1 = vloadu_partial_zero(r1 + c * 128, b);
        HVX_Vector v2 = vloadu_partial_zero(r2 + c * 128, b);
        HVX_Vector v3 = vloadu_partial_zero(r3 + c * 128, b);
        HVX_Vector s = Q6_Vw_vrmpy_VubRb(v0, kOnes);
        s = Q6_Vw_vrmpyacc_VwVubRb(s, v1, kOnes);
        s = Q6_Vw_vrmpyacc_VwVubRb(s, v2, kOnes);
        s = Q6_Vw_vrmpyacc_VwVubRb(s, v3, kOnes);
        sum[c] = s;
      } else {
        sum[c] = Q6_V_vzero();
      }
    }
    HVX_Vector s01 = Q6_Vh_vpack_VwVw_sat(sum[1], sum[0]);
    HVX_Vector s23 = Q6_Vh_vpack_VwVw_sat(sum[3], sum[2]);
    vstoreu_partial(
        dst_ptr, Q6_Vb_vdeal_Vb(Q6_Vub_vasr_VhVhR_rnd_sat(s23, s01, 4)),
        dst_width);
  }
}

void ScaleARGBRowDown2_HVX(const uint8_t* src_argb,
                           ptrdiff_t src_stride,
                           uint8_t* dst_argb,
                           int dst_width) {
  (void)src_stride;
  while (dst_width > 0) {
    int w = dst_width >= 32 ? 32 : dst_width;
    int src_bytes = w * 8;
    HVX_Vector s0 =
        vloadu_partial_zero(src_argb, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector s1 = src_bytes > 128
                        ? vloadu_partial_zero(src_argb + 128, src_bytes - 128)
                        : Q6_V_vzero();
    HVX_VectorPair d = Q6_W_vdeal_VVR(s1, s0, -4);
    vstoreu_partial(dst_argb, Q6_V_hi_W(d), w * 4);
    src_argb += 256;
    dst_argb += 128;
    dst_width -= 32;
  }
}

void ScaleARGBRowDown2Box_HVX(const uint8_t* src_argb,
                              ptrdiff_t src_stride,
                              uint8_t* dst_argb,
                              int dst_width) {
  const uint8_t* s = src_argb;
  const uint8_t* t = src_argb + src_stride;
  HVX_Vector vtwo = Q6_Vh_vsplat_R(2);
  while (dst_width > 0) {
    int w = dst_width >= 32 ? 32 : dst_width;
    int src_bytes = w * 8;
    HVX_Vector s0 = vloadu_partial_zero(s, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector t0 = vloadu_partial_zero(t, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector s1 = src_bytes > 128
                        ? vloadu_partial_zero(s + 128, src_bytes - 128)
                        : Q6_V_vzero();
    HVX_Vector t1 = src_bytes > 128
                        ? vloadu_partial_zero(t + 128, src_bytes - 128)
                        : Q6_V_vzero();
    HVX_VectorPair ds = Q6_W_vdeal_VVR(s1, s0, -4);
    HVX_VectorPair dt = Q6_W_vdeal_VVR(t1, t0, -4);
    HVX_VectorPair s_even = Q6_Wuh_vunpack_Vub(Q6_V_lo_W(ds));
    HVX_VectorPair s_odd = Q6_Wuh_vunpack_Vub(Q6_V_hi_W(ds));
    HVX_VectorPair t_even = Q6_Wuh_vunpack_Vub(Q6_V_lo_W(dt));
    HVX_VectorPair t_odd = Q6_Wuh_vunpack_Vub(Q6_V_hi_W(dt));

    HVX_Vector sum_lo = Q6_Vh_vadd_VhVh(Q6_V_lo_W(s_even), Q6_V_lo_W(s_odd));
    sum_lo = Q6_Vh_vadd_VhVh(sum_lo, Q6_V_lo_W(t_even));
    sum_lo = Q6_Vh_vadd_VhVh(sum_lo, Q6_V_lo_W(t_odd));
    sum_lo = Q6_Vh_vasr_VhR(Q6_Vh_vadd_VhVh(sum_lo, vtwo), 2);

    HVX_Vector sum_hi = Q6_Vh_vadd_VhVh(Q6_V_hi_W(s_even), Q6_V_hi_W(s_odd));
    sum_hi = Q6_Vh_vadd_VhVh(sum_hi, Q6_V_hi_W(t_even));
    sum_hi = Q6_Vh_vadd_VhVh(sum_hi, Q6_V_hi_W(t_odd));
    sum_hi = Q6_Vh_vasr_VhR(Q6_Vh_vadd_VhVh(sum_hi, vtwo), 2);

    HVX_Vector out = Q6_Vub_vpack_VhVh_sat(sum_hi, sum_lo);
    vstoreu_partial(dst_argb, out, w * 4);
    s += 256;
    t += 256;
    dst_argb += 128;
    dst_width -= 32;
  }
}

void ScaleUVRowDown2Box_HVX(const uint8_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint8_t* dst_uv,
                            int dst_width) {
  const uint8_t* s = src_ptr;
  const uint8_t* t = src_ptr + src_stride;
  HVX_Vector vtwo = Q6_Vh_vsplat_R(2);
  while (dst_width > 0) {
    int w = dst_width >= 64 ? 64 : dst_width;
    int src_bytes = w * 4;
    HVX_Vector s0 = vloadu_partial_zero(s, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector t0 = vloadu_partial_zero(t, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector s1 = src_bytes > 128
                        ? vloadu_partial_zero(s + 128, src_bytes - 128)
                        : Q6_V_vzero();
    HVX_Vector t1 = src_bytes > 128
                        ? vloadu_partial_zero(t + 128, src_bytes - 128)
                        : Q6_V_vzero();
    HVX_VectorPair ds = Q6_W_vdeal_VVR(s1, s0, -2);
    HVX_VectorPair dt = Q6_W_vdeal_VVR(t1, t0, -2);
    HVX_VectorPair s_even = Q6_Wuh_vunpack_Vub(Q6_V_lo_W(ds));
    HVX_VectorPair s_odd = Q6_Wuh_vunpack_Vub(Q6_V_hi_W(ds));
    HVX_VectorPair t_even = Q6_Wuh_vunpack_Vub(Q6_V_lo_W(dt));
    HVX_VectorPair t_odd = Q6_Wuh_vunpack_Vub(Q6_V_hi_W(dt));

    HVX_Vector sum_lo = Q6_Vh_vadd_VhVh(Q6_V_lo_W(s_even), Q6_V_lo_W(s_odd));
    sum_lo = Q6_Vh_vadd_VhVh(sum_lo, Q6_V_lo_W(t_even));
    sum_lo = Q6_Vh_vadd_VhVh(sum_lo, Q6_V_lo_W(t_odd));
    sum_lo = Q6_Vh_vasr_VhR(Q6_Vh_vadd_VhVh(sum_lo, vtwo), 2);

    HVX_Vector sum_hi = Q6_Vh_vadd_VhVh(Q6_V_hi_W(s_even), Q6_V_hi_W(s_odd));
    sum_hi = Q6_Vh_vadd_VhVh(sum_hi, Q6_V_hi_W(t_even));
    sum_hi = Q6_Vh_vadd_VhVh(sum_hi, Q6_V_hi_W(t_odd));
    sum_hi = Q6_Vh_vasr_VhR(Q6_Vh_vadd_VhVh(sum_hi, vtwo), 2);

    HVX_Vector out = Q6_Vub_vpack_VhVh_sat(sum_hi, sum_lo);
    vstoreu_partial(dst_uv, out, w * 2);
    s += 256;
    t += 256;
    dst_uv += 128;
    dst_width -= 64;
  }
}

void ScaleFilterCols_HVX(uint8_t* dst_ptr,
                         const uint8_t* src_ptr,
                         int dst_width,
                         int x,
                         int dx) {
  uint16_t x_init[64] __attribute__((aligned(128)));
  uint32_t ux = (uint32_t)x;
  const uint32_t udx = (uint32_t)dx;
  for (int i = 0; i < 64; ++i) {
    x_init[i] = (uint16_t)(ux + (uint32_t)i * udx);
  }
  HVX_Vector v_x0 = vloada(x_init);
  HVX_Vector v_dx64 = Q6_Vh_vsplat_R((int16_t)(64u * udx));
  HVX_Vector v_x1 = Q6_Vh_vadd_VhVh(v_x0, v_dx64);
  HVX_Vector v_dx128 = Q6_Vh_vsplat_R((int16_t)(128u * udx));
  HVX_Vector v_7f = Q6_Vh_vsplat_R(0x7f);
  HVX_Vector v_64 = Q6_Vh_vsplat_R(64);

  while (dst_width > 0) {
    int w = dst_width >= 128 ? 128 : dst_width;
    int w0 = w >= 64 ? 64 : w;
    uint16_t pairs0[64] __attribute__((aligned(128)));
    for (int i = 0; i < w0; ++i) {
      memcpy(&pairs0[i], src_ptr + (x >> 16), 2);
      x = (int)((uint32_t)x + udx);
    }
    HVX_VectorPair ab0 = Q6_Wuh_vzxt_Vub(vloada(pairs0));
    HVX_Vector f0 = Q6_V_vand_VV(Q6_Vuh_vlsr_VuhR(v_x0, 9), v_7f);
    v_x0 = Q6_Vh_vadd_VhVh(v_x0, v_dx128);
    HVX_Vector diff0 = Q6_Vh_vsub_VhVh(Q6_V_hi_W(ab0), Q6_V_lo_W(ab0));
    HVX_Vector d0 = Q6_Vh_vadd_VhVh(
        Q6_V_lo_W(ab0),
        Q6_Vh_vasr_VhR(Q6_Vh_vmpyiacc_VhVhVh(v_64, diff0, f0), 7));

    HVX_Vector d1 = Q6_V_vzero();
    if (w > 64) {
      int w1 = w - 64;
      uint16_t pairs1[64] __attribute__((aligned(128)));
      for (int i = 0; i < w1; ++i) {
        memcpy(&pairs1[i], src_ptr + (x >> 16), 2);
        x = (int)((uint32_t)x + udx);
      }
      HVX_VectorPair ab1 = Q6_Wuh_vzxt_Vub(vloada(pairs1));
      HVX_Vector f1 = Q6_V_vand_VV(Q6_Vuh_vlsr_VuhR(v_x1, 9), v_7f);
      v_x1 = Q6_Vh_vadd_VhVh(v_x1, v_dx128);
      HVX_Vector diff1 = Q6_Vh_vsub_VhVh(Q6_V_hi_W(ab1), Q6_V_lo_W(ab1));
      d1 = Q6_Vh_vadd_VhVh(
          Q6_V_lo_W(ab1),
          Q6_Vh_vasr_VhR(Q6_Vh_vmpyiacc_VhVhVh(v_64, diff1, f1), 7));
    }
    HVX_Vector out = Q6_Vb_vpacke_VhVh(d1, d0);
    vstoreu_partial(dst_ptr, out, w);
    dst_ptr += 128;
    dst_width -= 128;
  }
}

void ScaleFilterCols_16_HVX(uint16_t* dst_ptr,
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
  uint16_t f_init[64] __attribute__((aligned(128)));
  uint32_t ux = (uint32_t)x;
  const uint32_t udx = (uint32_t)dx;
  for (int i = 0; i < 64; ++i) {
    f_init[i] = (uint16_t)(ux + (uint32_t)i * udx);
  }
  HVX_Vector v_f = vloada(f_init);
  HVX_Vector v_dx64 = Q6_Vh_vsplat_R((int16_t)(64u * udx));
  HVX_Vector v_8000 = Q6_V_vsplat_R(0x8000);

  if (dx >= 0 && dx <= 0x20000 && dst_width >= 64) {
    const int max_src = (int)(x_last >> 16) + 1;
    uint32_t x0_init[32] __attribute__((aligned(128)));
    uint32_t x1_init[32] __attribute__((aligned(128)));
    for (int i = 0; i < 32; ++i) {
      x0_init[i] = ux + (uint32_t)i * udx;
      x1_init[i] = ux + (uint32_t)(i + 32) * udx;
    }
    HVX_Vector vx0 = vloada(x0_init);
    HVX_Vector vx1 = vloada(x1_init);
    HVX_Vector v_dx64_w = Q6_V_vsplat_R((int32_t)(64u * udx));
    HVX_Vector v_one_h = Q6_Vh_vsplat_R(1);
    while (dst_width >= 64 && (int)(ux >> 16) + 127 <= max_src) {
      uint32_t base = ux >> 16;
      HVX_Vector v_base = Q6_V_vsplat_R((int32_t)base);
      HVX_Vector r0 = Q6_Vw_vsub_VwVw(Q6_Vuw_vlsr_VuwR(vx0, 16), v_base);
      HVX_Vector r1 = Q6_Vw_vsub_VwVw(Q6_Vuw_vlsr_VuwR(vx1, 16), v_base);
      vx0 = Q6_Vw_vadd_VwVw(vx0, v_dx64_w);
      vx1 = Q6_Vw_vadd_VwVw(vx1, v_dx64_w);
      HVX_Vector rh = Q6_Vh_vpacke_VwVw(r1, r0);
      HVX_Vector idx_ab =
          Q6_V_vor_VV(rh, Q6_Vh_vasl_VhR(Q6_Vh_vadd_VhVh(rh, v_one_h), 8));
      HVX_Vector tbl0 = Q6_Vh_vshuff_Vh(vloadu(src_ptr + base));
      HVX_Vector tbl1 = Q6_Vh_vshuff_Vh(vloadu(src_ptr + base + 64));
      HVX_VectorPair ab = Q6_Wh_vlut16_VbVhR(idx_ab, tbl0, 0);
      ab = Q6_Wh_vlut16or_WhVbVhR(ab, idx_ab, tbl0, 1);
      ab = Q6_Wh_vlut16or_WhVbVhR(ab, idx_ab, tbl0, 2);
      ab = Q6_Wh_vlut16or_WhVbVhR(ab, idx_ab, tbl0, 3);
      ab = Q6_Wh_vlut16or_WhVbVhR(ab, idx_ab, tbl1, 4);
      ab = Q6_Wh_vlut16or_WhVbVhR(ab, idx_ab, tbl1, 5);
      ab = Q6_Wh_vlut16or_WhVbVhR(ab, idx_ab, tbl1, 6);
      ab = Q6_Wh_vlut16or_WhVbVhR(ab, idx_ab, tbl1, 7);
      HVX_Vector va = Q6_V_lo_W(ab);
      HVX_Vector vb = Q6_V_hi_W(ab);
      HVX_VectorPair a_eo = Q6_Wuw_vzxt_Vuh(va);
      HVX_VectorPair pb = Q6_Wuw_vmpy_VuhVuh(vb, v_f);
      HVX_VectorPair pa = Q6_Wuw_vmpy_VuhVuh(va, v_f);
      v_f = Q6_Vh_vadd_VhVh(v_f, v_dx64);
      HVX_Vector s_lo = Q6_Vw_vadd_VwVw(
          Q6_Vw_vadd_VwVw(Q6_Vw_vasl_VwR(Q6_V_lo_W(a_eo), 16), v_8000),
          Q6_Vw_vsub_VwVw(Q6_V_lo_W(pb), Q6_V_lo_W(pa)));
      HVX_Vector s_hi = Q6_Vw_vadd_VwVw(
          Q6_Vw_vadd_VwVw(Q6_Vw_vasl_VwR(Q6_V_hi_W(a_eo), 16), v_8000),
          Q6_Vw_vsub_VwVw(Q6_V_hi_W(pb), Q6_V_hi_W(pa)));
      HVX_Vector out = Q6_Vh_vshuffo_VhVh(s_hi, s_lo);
      vstoreu(dst_ptr, out);
      ux += 64u * udx;
      dst_ptr += 64;
      dst_width -= 64;
    }
  } else if (dx > 0x20000 && dx <= 0x40000 && dst_width >= 32) {
    const int max_src = (int)(x_last >> 16) + 1;
    uint32_t x0_init[32] __attribute__((aligned(128)));
    for (int i = 0; i < 32; ++i) {
      x0_init[i] = ux + (uint32_t)i * udx;
    }
    HVX_Vector vx0 = vloada(x0_init);
    HVX_Vector v_dx32_w = Q6_V_vsplat_R((int32_t)(32u * udx));
    HVX_Vector v_dx32 = Q6_Vh_vsplat_R((int16_t)(32u * udx));
    HVX_Vector v_one_h = Q6_Vh_vsplat_R(1);
    while (dst_width >= 32 && (int)(ux >> 16) + 127 <= max_src) {
      uint32_t base = ux >> 16;
      HVX_Vector v_base = Q6_V_vsplat_R((int32_t)base);
      HVX_Vector r0 = Q6_Vw_vsub_VwVw(Q6_Vuw_vlsr_VuwR(vx0, 16), v_base);
      vx0 = Q6_Vw_vadd_VwVw(vx0, v_dx32_w);
      HVX_Vector rh = Q6_Vh_vpacke_VwVw(r0, r0);
      HVX_Vector idx_ab =
          Q6_V_vor_VV(rh, Q6_Vh_vasl_VhR(Q6_Vh_vadd_VhVh(rh, v_one_h), 8));
      HVX_Vector tbl0 = Q6_Vh_vshuff_Vh(vloadu(src_ptr + base));
      HVX_Vector tbl1 = Q6_Vh_vshuff_Vh(vloadu(src_ptr + base + 64));
      HVX_VectorPair ab = Q6_Wh_vlut16_VbVhR(idx_ab, tbl0, 0);
      ab = Q6_Wh_vlut16or_WhVbVhR(ab, idx_ab, tbl0, 1);
      ab = Q6_Wh_vlut16or_WhVbVhR(ab, idx_ab, tbl0, 2);
      ab = Q6_Wh_vlut16or_WhVbVhR(ab, idx_ab, tbl0, 3);
      ab = Q6_Wh_vlut16or_WhVbVhR(ab, idx_ab, tbl1, 4);
      ab = Q6_Wh_vlut16or_WhVbVhR(ab, idx_ab, tbl1, 5);
      ab = Q6_Wh_vlut16or_WhVbVhR(ab, idx_ab, tbl1, 6);
      ab = Q6_Wh_vlut16or_WhVbVhR(ab, idx_ab, tbl1, 7);
      HVX_Vector va = Q6_V_lo_W(ab);
      HVX_Vector vb = Q6_V_hi_W(ab);
      HVX_VectorPair a_eo = Q6_Wuw_vzxt_Vuh(va);
      HVX_VectorPair pb = Q6_Wuw_vmpy_VuhVuh(vb, v_f);
      HVX_VectorPair pa = Q6_Wuw_vmpy_VuhVuh(va, v_f);
      v_f = Q6_Vh_vadd_VhVh(v_f, v_dx32);
      HVX_Vector s_lo = Q6_Vw_vadd_VwVw(
          Q6_Vw_vadd_VwVw(Q6_Vw_vasl_VwR(Q6_V_lo_W(a_eo), 16), v_8000),
          Q6_Vw_vsub_VwVw(Q6_V_lo_W(pb), Q6_V_lo_W(pa)));
      HVX_Vector s_hi = Q6_Vw_vadd_VwVw(
          Q6_Vw_vadd_VwVw(Q6_Vw_vasl_VwR(Q6_V_hi_W(a_eo), 16), v_8000),
          Q6_Vw_vsub_VwVw(Q6_V_hi_W(pb), Q6_V_hi_W(pa)));
      HVX_Vector out = Q6_Vh_vshuffo_VhVh(s_hi, s_lo);
      vstoreu_partial(dst_ptr, out, 64);
      ux += 32u * udx;
      dst_ptr += 32;
      dst_width -= 32;
    }
  }

  while (dst_width > 0) {
    int w = dst_width >= 64 ? 64 : dst_width;
    int w0 = w >= 32 ? 32 : w;
    uint32_t pairs0[32] __attribute__((aligned(128)));
    uint32_t pairs1[32] __attribute__((aligned(128)));
    for (int i = 0; i < w0; ++i) {
      memcpy(&pairs0[i], src_ptr + (ux >> 16), 4);
      ux += udx;
    }
    if (w > 32) {
      int w1 = w - 32;
      for (int i = 0; i < w1; ++i) {
        memcpy(&pairs1[i], src_ptr + (ux >> 16), 4);
        ux += udx;
      }
    }
    HVX_Vector v0 = vloada(pairs0);
    HVX_Vector v1 = (w > 32) ? vloada(pairs1) : Q6_V_vzero();
    HVX_Vector va = Q6_Vh_vpacke_VwVw(v1, v0);
    HVX_Vector vb = Q6_Vh_vpacko_VwVw(v1, v0);
    HVX_VectorPair a_eo = Q6_Wuw_vzxt_Vuh(va);
    HVX_VectorPair pb = Q6_Wuw_vmpy_VuhVuh(vb, v_f);
    HVX_VectorPair pa = Q6_Wuw_vmpy_VuhVuh(va, v_f);
    v_f = Q6_Vh_vadd_VhVh(v_f, v_dx64);
    HVX_Vector s_lo = Q6_Vw_vadd_VwVw(
        Q6_Vw_vadd_VwVw(Q6_Vw_vasl_VwR(Q6_V_lo_W(a_eo), 16), v_8000),
        Q6_Vw_vsub_VwVw(Q6_V_lo_W(pb), Q6_V_lo_W(pa)));
    HVX_Vector s_hi = Q6_Vw_vadd_VwVw(
        Q6_Vw_vadd_VwVw(Q6_Vw_vasl_VwR(Q6_V_hi_W(a_eo), 16), v_8000),
        Q6_Vw_vsub_VwVw(Q6_V_hi_W(pb), Q6_V_hi_W(pa)));
    HVX_Vector out = Q6_Vh_vshuffo_VhVh(s_hi, s_lo);
    vstoreu_partial(dst_ptr, out, w * 2);
    dst_ptr += 64;
    dst_width -= 64;
  }
}

void ScaleARGBFilterCols_HVX(uint8_t* dst_argb,
                             const uint8_t* src_argb,
                             int dst_width,
                             int x,
                             int dx) {
  uint16_t x_init[64] __attribute__((aligned(128)));
  uint32_t ux = (uint32_t)x;
  const uint32_t udx = (uint32_t)dx;
  for (int i = 0; i < 32; ++i) {
    uint16_t xi = (uint16_t)(ux + (uint32_t)i * udx);
    x_init[2 * i + 0] = xi;
    x_init[2 * i + 1] = xi;
  }
  HVX_Vector v_x = vloada(x_init);
  HVX_Vector v_dx32 = Q6_Vh_vsplat_R((int16_t)(32u * udx));
  HVX_Vector v_007f = Q6_Vh_vsplat_R(0x7f);
  HVX_Vector v_7f_byte = Q6_Vb_vsplat_R(0x7f);

  while (dst_width > 0) {
    int w = dst_width >= 32 ? 32 : dst_width;
    uint32_t a_buf[32] __attribute__((aligned(128)));
    uint32_t b_buf[32] __attribute__((aligned(128)));
    for (int i = 0; i < w; ++i) {
      const uint8_t* p = src_argb + (x >> 16) * 4;
      memcpy(&a_buf[i], p, 4);
      memcpy(&b_buf[i], p + 4, 4);
      x = (int)((uint32_t)x + udx);
    }
    HVX_Vector v_a = vloada(a_buf);
    HVX_Vector v_b = vloada(b_buf);
    HVX_Vector f16 = Q6_V_vand_VV(Q6_Vuh_vlsr_VuhR(v_x, 9), v_007f);
    v_x = Q6_Vh_vadd_VhVh(v_x, v_dx32);
    HVX_Vector f8 = Q6_V_vor_VV(f16, Q6_Vh_vasl_VhR(f16, 8));
    HVX_Vector inv_f8 = Q6_V_vxor_VV(f8, v_7f_byte);
    HVX_VectorPair prod = Q6_Wuh_vmpy_VubVub(v_a, inv_f8);
    prod = Q6_Wuh_vmpyacc_WuhVubVub(prod, v_b, f8);
    HVX_Vector lo = Q6_Vuh_vlsr_VuhR(Q6_V_lo_W(prod), 7);
    HVX_Vector hi = Q6_Vuh_vlsr_VuhR(Q6_V_hi_W(prod), 7);
    HVX_Vector out = Q6_Vb_vshuffe_VbVb(hi, lo);
    vstoreu_partial(dst_argb, out, w * 4);
    dst_argb += 128;
    dst_width -= 32;
  }
}

void ScaleUVFilterCols_HVX(uint8_t* dst_uv,
                           const uint8_t* src_uv,
                           int dst_width,
                           int x,
                           int dx) {
  uint16_t x_init[64] __attribute__((aligned(128)));
  uint32_t ux = (uint32_t)x;
  const uint32_t udx = (uint32_t)dx;
  for (int i = 0; i < 64; ++i) {
    x_init[i] = (uint16_t)(ux + (uint32_t)i * udx);
  }
  HVX_Vector v_x = vloada(x_init);
  HVX_Vector v_dx64 = Q6_Vh_vsplat_R((int16_t)(64u * udx));
  HVX_Vector v_007f = Q6_Vh_vsplat_R(0x7f);
  HVX_Vector v_80_byte = Q6_Vb_vsplat_R((int8_t)0x80);
  HVX_Vector v_64 = Q6_Vh_vsplat_R(64);

  while (dst_width > 0) {
    int w = dst_width >= 64 ? 64 : dst_width;
    uint16_t a_buf[64] __attribute__((aligned(128)));
    uint16_t b_buf[64] __attribute__((aligned(128)));
    for (int i = 0; i < w; ++i) {
      const uint8_t* p = src_uv + (x >> 16) * 2;
      memcpy(&a_buf[i], p, 2);
      memcpy(&b_buf[i], p + 2, 2);
      x = (int)((uint32_t)x + udx);
    }
    HVX_Vector v_a = vloada(a_buf);
    HVX_Vector v_b = vloada(b_buf);
    HVX_Vector f16 = Q6_V_vand_VV(Q6_Vuh_vlsr_VuhR(v_x, 9), v_007f);
    v_x = Q6_Vh_vadd_VhVh(v_x, v_dx64);
    HVX_Vector f8 = Q6_V_vor_VV(f16, Q6_Vh_vasl_VhR(f16, 8));
    HVX_Vector inv_f8 = Q6_Vb_vsub_VbVb(v_80_byte, f8);
    HVX_VectorPair prod = Q6_Wuh_vmpy_VubVub(v_a, inv_f8);
    prod = Q6_Wuh_vmpyacc_WuhVubVub(prod, v_b, f8);
    HVX_Vector lo = Q6_Vuh_vlsr_VuhR(Q6_Vh_vadd_VhVh(Q6_V_lo_W(prod), v_64), 7);
    HVX_Vector hi = Q6_Vuh_vlsr_VuhR(Q6_Vh_vadd_VhVh(Q6_V_hi_W(prod), v_64), 7);
    HVX_Vector out = Q6_Vb_vshuffe_VbVb(hi, lo);
    vstoreu_partial(dst_uv, out, w * 2);
    dst_uv += 128;
    dst_width -= 64;
  }
}

static __inline HVX_Vector Blend31_u8_HVX(HVX_Vector a, HVX_Vector b) {
  HVX_Vector vtwo = Q6_Vh_vsplat_R(2);
  HVX_VectorPair pa = Q6_Wuh_vunpack_Vub(a);
  HVX_VectorPair pb = Q6_Wuh_vunpack_Vub(b);
  HVX_Vector a_lo = Q6_V_lo_W(pa);
  HVX_Vector a_hi = Q6_V_hi_W(pa);
  HVX_Vector s_lo = Q6_Vh_vadd_VhVh(
      Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(Q6_Vh_vasl_VhR(a_lo, 1), a_lo),
                      Q6_V_lo_W(pb)),
      vtwo);
  HVX_Vector s_hi = Q6_Vh_vadd_VhVh(
      Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(Q6_Vh_vasl_VhR(a_hi, 1), a_hi),
                      Q6_V_hi_W(pb)),
      vtwo);
  return Q6_Vub_vpack_VhVh_sat(Q6_Vh_vasr_VhR(s_hi, 2),
                               Q6_Vh_vasr_VhR(s_lo, 2));
}

static __inline HVX_Vector Blend31_u16_HVX(HVX_Vector a, HVX_Vector b) {
  HVX_Vector vtwo = Q6_V_vsplat_R(2);
  HVX_VectorPair pa = Q6_Wuw_vunpack_Vuh(a);
  HVX_VectorPair pb = Q6_Wuw_vunpack_Vuh(b);
  HVX_Vector a_lo = Q6_V_lo_W(pa);
  HVX_Vector a_hi = Q6_V_hi_W(pa);
  HVX_Vector s_lo = Q6_Vw_vadd_VwVw(
      Q6_Vw_vadd_VwVw(Q6_Vw_vadd_VwVw(Q6_Vw_vasl_VwR(a_lo, 1), a_lo),
                      Q6_V_lo_W(pb)),
      vtwo);
  HVX_Vector s_hi = Q6_Vw_vadd_VwVw(
      Q6_Vw_vadd_VwVw(Q6_Vw_vadd_VwVw(Q6_Vw_vasl_VwR(a_hi, 1), a_hi),
                      Q6_V_hi_W(pb)),
      vtwo);
  return Q6_Vh_vpacke_VwVw(Q6_Vuw_vlsr_VuwR(s_hi, 2),
                           Q6_Vuw_vlsr_VuwR(s_lo, 2));
}

static __inline void Load4Deinterleave_HVX(const void* src,
                                           int neg_elem,
                                           HVX_Vector c[4]) {
  const uint8_t* p = (const uint8_t*)src;
  HVX_Vector s0 = vloadu(p);
  HVX_Vector s1 = vloadu(p + 128);
  HVX_Vector s2 = vloadu(p + 256);
  HVX_Vector s3 = vloadu(p + 384);
  HVX_VectorPair d01 = Q6_W_vdeal_VVR(s1, s0, neg_elem);
  HVX_VectorPair d23 = Q6_W_vdeal_VVR(s3, s2, neg_elem);
  HVX_VectorPair ev = Q6_W_vdeal_VVR(Q6_V_lo_W(d23), Q6_V_lo_W(d01), neg_elem);
  HVX_VectorPair od = Q6_W_vdeal_VVR(Q6_V_hi_W(d23), Q6_V_hi_W(d01), neg_elem);
  c[0] = Q6_V_lo_W(ev);
  c[1] = Q6_V_lo_W(od);
  c[2] = Q6_V_hi_W(ev);
  c[3] = Q6_V_hi_W(od);
}

static __inline void Load8Deinterleave_HVX(const void* src,
                                           int neg_elem,
                                           HVX_Vector c[8]) {
  const uint8_t* p = (const uint8_t*)src;
  HVX_VectorPair e0 = Q6_W_vdeal_VVR(vloadu(p + 128), vloadu(p), neg_elem);
  HVX_VectorPair e1 =
      Q6_W_vdeal_VVR(vloadu(p + 384), vloadu(p + 256), neg_elem);
  HVX_VectorPair e2 =
      Q6_W_vdeal_VVR(vloadu(p + 640), vloadu(p + 512), neg_elem);
  HVX_VectorPair e3 =
      Q6_W_vdeal_VVR(vloadu(p + 896), vloadu(p + 768), neg_elem);
  HVX_VectorPair ee0 = Q6_W_vdeal_VVR(Q6_V_lo_W(e1), Q6_V_lo_W(e0), neg_elem);
  HVX_VectorPair ee1 = Q6_W_vdeal_VVR(Q6_V_lo_W(e3), Q6_V_lo_W(e2), neg_elem);
  HVX_VectorPair oo0 = Q6_W_vdeal_VVR(Q6_V_hi_W(e1), Q6_V_hi_W(e0), neg_elem);
  HVX_VectorPair oo1 = Q6_W_vdeal_VVR(Q6_V_hi_W(e3), Q6_V_hi_W(e2), neg_elem);
  HVX_VectorPair c04 = Q6_W_vdeal_VVR(Q6_V_lo_W(ee1), Q6_V_lo_W(ee0), neg_elem);
  HVX_VectorPair c26 = Q6_W_vdeal_VVR(Q6_V_hi_W(ee1), Q6_V_hi_W(ee0), neg_elem);
  HVX_VectorPair c15 = Q6_W_vdeal_VVR(Q6_V_lo_W(oo1), Q6_V_lo_W(oo0), neg_elem);
  HVX_VectorPair c37 = Q6_W_vdeal_VVR(Q6_V_hi_W(oo1), Q6_V_hi_W(oo0), neg_elem);
  c[0] = Q6_V_lo_W(c04);
  c[1] = Q6_V_lo_W(c15);
  c[2] = Q6_V_lo_W(c26);
  c[3] = Q6_V_lo_W(c37);
  c[4] = Q6_V_hi_W(c04);
  c[5] = Q6_V_hi_W(c15);
  c[6] = Q6_V_hi_W(c26);
  c[7] = Q6_V_hi_W(c37);
}

static __inline void StoreInterleaved3_u8_HVX(uint8_t* dst,
                                              HVX_Vector d0,
                                              HVX_Vector d1,
                                              HVX_Vector d2) {
  uint8_t b0[128] __attribute__((aligned(128)));
  uint8_t b1[128] __attribute__((aligned(128)));
  uint8_t b2[128] __attribute__((aligned(128)));
  vstoreu(b0, d0);
  vstoreu(b1, d1);
  vstoreu(b2, d2);
  for (int i = 0; i < 128; ++i) {
    dst[3 * i + 0] = b0[i];
    dst[3 * i + 1] = b1[i];
    dst[3 * i + 2] = b2[i];
  }
}

static __inline void StoreInterleaved3_u16_HVX(uint16_t* dst,
                                               HVX_Vector d0,
                                               HVX_Vector d1,
                                               HVX_Vector d2) {
  uint16_t b0[64] __attribute__((aligned(128)));
  uint16_t b1[64] __attribute__((aligned(128)));
  uint16_t b2[64] __attribute__((aligned(128)));
  vstoreu(b0, d0);
  vstoreu(b1, d1);
  vstoreu(b2, d2);
  for (int i = 0; i < 64; ++i) {
    dst[3 * i + 0] = b0[i];
    dst[3 * i + 1] = b1[i];
    dst[3 * i + 2] = b2[i];
  }
}

#ifdef HAS_SCALEROWDOWN4_16_HVX
void ScaleRowDown4_16_HVX(const uint16_t* src_ptr,
                          ptrdiff_t src_stride,
                          uint16_t* dst_ptr,
                          int dst_width) {
  (void)src_stride;
  for (int x = 0; x < dst_width; x += 64) {
    HVX_Vector c[4];
    Load4Deinterleave_HVX(src_ptr, -2, c);
    vstoreu(dst_ptr, c[2]);
    src_ptr += 256;
    dst_ptr += 64;
  }
}

void ScaleRowDown4Box_16_HVX(const uint16_t* src_ptr,
                             ptrdiff_t src_stride,
                             uint16_t* dst_ptr,
                             int dst_width) {
  const uint16_t* r0 = src_ptr;
  const uint16_t* r1 = r0 + src_stride;
  const uint16_t* r2 = r1 + src_stride;
  const uint16_t* r3 = r2 + src_stride;
  HVX_Vector veight = Q6_V_vsplat_R(8);
  for (int x = 0; x < dst_width; x += 64) {
    HVX_Vector q[4];
    for (int c = 0; c < 4; ++c) {
      HVX_VectorPair s01 =
          Q6_Ww_vadd_VuhVuh(vloadu(r0 + c * 64), vloadu(r1 + c * 64));
      HVX_VectorPair s23 =
          Q6_Ww_vadd_VuhVuh(vloadu(r2 + c * 64), vloadu(r3 + c * 64));
      HVX_VectorPair s = Q6_Ww_vadd_WwWw(s01, s23);
      q[c] = Q6_Vw_vadd_VwVw(Q6_V_lo_W(s), Q6_V_hi_W(s));
    }
    HVX_VectorPair d01 = Q6_W_vdeal_VVR(q[1], q[0], -4);
    HVX_VectorPair d23 = Q6_W_vdeal_VVR(q[3], q[2], -4);
    HVX_Vector sum01 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vadd_VwVw(Q6_Vw_vadd_VwVw(Q6_V_lo_W(d01), Q6_V_hi_W(d01)),
                        veight),
        4);
    HVX_Vector sum23 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vadd_VwVw(Q6_Vw_vadd_VwVw(Q6_V_lo_W(d23), Q6_V_hi_W(d23)),
                        veight),
        4);
    vstoreu(dst_ptr, Q6_Vh_vpacke_VwVw(sum23, sum01));
    r0 += 256;
    r1 += 256;
    r2 += 256;
    r3 += 256;
    dst_ptr += 64;
  }
}
#endif  // HAS_SCALEROWDOWN4_16_HVX

#ifdef HAS_SCALEROWDOWN4BILINEAR_HVX
void ScaleRowDown4Bilinear_HVX(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width) {
  const uint8_t* r0 = src_ptr;
  const uint8_t* r1 = src_ptr + src_stride;
  for (int x = 0; x < dst_width; x += 128) {
    HVX_Vector v0 = Q6_Vub_vavg_VubVub_rnd(vloadu(r0), vloadu(r1));
    HVX_Vector v1 = Q6_Vub_vavg_VubVub_rnd(vloadu(r0 + 128), vloadu(r1 + 128));
    HVX_Vector v2 = Q6_Vub_vavg_VubVub_rnd(vloadu(r0 + 256), vloadu(r1 + 256));
    HVX_Vector v3 = Q6_Vub_vavg_VubVub_rnd(vloadu(r0 + 384), vloadu(r1 + 384));
    HVX_VectorPair d01 = Q6_W_vdeal_VVR(v1, v0, -1);
    HVX_VectorPair d23 = Q6_W_vdeal_VVR(v3, v2, -1);
    HVX_Vector c2 =
        Q6_V_hi_W(Q6_W_vdeal_VVR(Q6_V_lo_W(d23), Q6_V_lo_W(d01), -1));
    HVX_Vector c1 =
        Q6_V_lo_W(Q6_W_vdeal_VVR(Q6_V_hi_W(d23), Q6_V_hi_W(d01), -1));
    vstoreu(dst_ptr, Q6_Vub_vavg_VubVub_rnd(c1, c2));
    r0 += 512;
    r1 += 512;
    dst_ptr += 128;
  }
}
#endif  // HAS_SCALEROWDOWN4BILINEAR_HVX

#ifdef HAS_SCALEROWDOWN4BILINEAR_16_HVX
void ScaleRowDown4Bilinear_16_HVX(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width) {
  const uint16_t* r0 = src_ptr;
  const uint16_t* r1 = src_ptr + src_stride;
  for (int x = 0; x < dst_width; x += 64) {
    HVX_Vector v0 = Q6_Vuh_vavg_VuhVuh_rnd(vloadu(r0), vloadu(r1));
    HVX_Vector v1 = Q6_Vuh_vavg_VuhVuh_rnd(vloadu(r0 + 64), vloadu(r1 + 64));
    HVX_Vector v2 = Q6_Vuh_vavg_VuhVuh_rnd(vloadu(r0 + 128), vloadu(r1 + 128));
    HVX_Vector v3 = Q6_Vuh_vavg_VuhVuh_rnd(vloadu(r0 + 192), vloadu(r1 + 192));
    HVX_VectorPair d01 = Q6_W_vdeal_VVR(v1, v0, -2);
    HVX_VectorPair d23 = Q6_W_vdeal_VVR(v3, v2, -2);
    HVX_Vector c2 =
        Q6_V_hi_W(Q6_W_vdeal_VVR(Q6_V_lo_W(d23), Q6_V_lo_W(d01), -2));
    HVX_Vector c1 =
        Q6_V_lo_W(Q6_W_vdeal_VVR(Q6_V_hi_W(d23), Q6_V_hi_W(d01), -2));
    vstoreu(dst_ptr, Q6_Vuh_vavg_VuhVuh_rnd(c1, c2));
    r0 += 256;
    r1 += 256;
    dst_ptr += 64;
  }
}
#endif  // HAS_SCALEROWDOWN4BILINEAR_16_HVX

#ifdef HAS_SCALEROWDOWN34_HVX
void ScaleRowDown34_HVX(const uint8_t* src_ptr,
                        ptrdiff_t src_stride,
                        uint8_t* dst_ptr,
                        int dst_width) {
  (void)src_stride;
  for (int x = 0; x < dst_width; x += 384) {
    HVX_Vector c[4];
    Load4Deinterleave_HVX(src_ptr, -1, c);
    StoreInterleaved3_u8_HVX(dst_ptr, c[0], c[1], c[3]);
    src_ptr += 512;
    dst_ptr += 384;
  }
}

void ScaleRowDown34_0_Box_HVX(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* dst_ptr,
                              int dst_width) {
  const uint8_t* s = src_ptr;
  const uint8_t* t = src_ptr + src_stride;
  for (int x = 0; x < dst_width; x += 384) {
    HVX_Vector cs[4], ct[4];
    Load4Deinterleave_HVX(s, -1, cs);
    Load4Deinterleave_HVX(t, -1, ct);
    HVX_Vector a0 = Blend31_u8_HVX(cs[0], cs[1]);
    HVX_Vector a1 = Q6_Vub_vavg_VubVub_rnd(cs[1], cs[2]);
    HVX_Vector a2 = Blend31_u8_HVX(cs[3], cs[2]);
    HVX_Vector b0 = Blend31_u8_HVX(ct[0], ct[1]);
    HVX_Vector b1 = Q6_Vub_vavg_VubVub_rnd(ct[1], ct[2]);
    HVX_Vector b2 = Blend31_u8_HVX(ct[3], ct[2]);
    StoreInterleaved3_u8_HVX(dst_ptr, Blend31_u8_HVX(a0, b0),
                             Blend31_u8_HVX(a1, b1), Blend31_u8_HVX(a2, b2));
    s += 512;
    t += 512;
    dst_ptr += 384;
  }
}

void ScaleRowDown34_1_Box_HVX(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* dst_ptr,
                              int dst_width) {
  const uint8_t* s = src_ptr;
  const uint8_t* t = src_ptr + src_stride;
  for (int x = 0; x < dst_width; x += 384) {
    HVX_Vector cs[4], ct[4];
    Load4Deinterleave_HVX(s, -1, cs);
    Load4Deinterleave_HVX(t, -1, ct);
    HVX_Vector a0 = Blend31_u8_HVX(cs[0], cs[1]);
    HVX_Vector a1 = Q6_Vub_vavg_VubVub_rnd(cs[1], cs[2]);
    HVX_Vector a2 = Blend31_u8_HVX(cs[3], cs[2]);
    HVX_Vector b0 = Blend31_u8_HVX(ct[0], ct[1]);
    HVX_Vector b1 = Q6_Vub_vavg_VubVub_rnd(ct[1], ct[2]);
    HVX_Vector b2 = Blend31_u8_HVX(ct[3], ct[2]);
    StoreInterleaved3_u8_HVX(dst_ptr, Q6_Vub_vavg_VubVub_rnd(a0, b0),
                             Q6_Vub_vavg_VubVub_rnd(a1, b1),
                             Q6_Vub_vavg_VubVub_rnd(a2, b2));
    s += 512;
    t += 512;
    dst_ptr += 384;
  }
}
#endif  // HAS_SCALEROWDOWN34_HVX

#ifdef HAS_SCALEROWDOWN34_16_HVX
void ScaleRowDown34_16_HVX(const uint16_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint16_t* dst_ptr,
                           int dst_width) {
  (void)src_stride;
  for (int x = 0; x < dst_width; x += 192) {
    HVX_Vector c[4];
    Load4Deinterleave_HVX(src_ptr, -2, c);
    StoreInterleaved3_u16_HVX(dst_ptr, c[0], c[1], c[3]);
    src_ptr += 256;
    dst_ptr += 192;
  }
}

void ScaleRowDown34_0_Box_16_HVX(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* dst_ptr,
                                 int dst_width) {
  const uint16_t* s = src_ptr;
  const uint16_t* t = src_ptr + src_stride;
  for (int x = 0; x < dst_width; x += 192) {
    HVX_Vector cs[4], ct[4];
    Load4Deinterleave_HVX(s, -2, cs);
    Load4Deinterleave_HVX(t, -2, ct);
    HVX_Vector a0 = Blend31_u16_HVX(cs[0], cs[1]);
    HVX_Vector a1 = Q6_Vuh_vavg_VuhVuh_rnd(cs[1], cs[2]);
    HVX_Vector a2 = Blend31_u16_HVX(cs[3], cs[2]);
    HVX_Vector b0 = Blend31_u16_HVX(ct[0], ct[1]);
    HVX_Vector b1 = Q6_Vuh_vavg_VuhVuh_rnd(ct[1], ct[2]);
    HVX_Vector b2 = Blend31_u16_HVX(ct[3], ct[2]);
    StoreInterleaved3_u16_HVX(dst_ptr, Blend31_u16_HVX(a0, b0),
                              Blend31_u16_HVX(a1, b1), Blend31_u16_HVX(a2, b2));
    s += 256;
    t += 256;
    dst_ptr += 192;
  }
}

void ScaleRowDown34_1_Box_16_HVX(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* dst_ptr,
                                 int dst_width) {
  const uint16_t* s = src_ptr;
  const uint16_t* t = src_ptr + src_stride;
  for (int x = 0; x < dst_width; x += 192) {
    HVX_Vector cs[4], ct[4];
    Load4Deinterleave_HVX(s, -2, cs);
    Load4Deinterleave_HVX(t, -2, ct);
    HVX_Vector a0 = Blend31_u16_HVX(cs[0], cs[1]);
    HVX_Vector a1 = Q6_Vuh_vavg_VuhVuh_rnd(cs[1], cs[2]);
    HVX_Vector a2 = Blend31_u16_HVX(cs[3], cs[2]);
    HVX_Vector b0 = Blend31_u16_HVX(ct[0], ct[1]);
    HVX_Vector b1 = Q6_Vuh_vavg_VuhVuh_rnd(ct[1], ct[2]);
    HVX_Vector b2 = Blend31_u16_HVX(ct[3], ct[2]);
    StoreInterleaved3_u16_HVX(dst_ptr, Q6_Vuh_vavg_VuhVuh_rnd(a0, b0),
                              Q6_Vuh_vavg_VuhVuh_rnd(a1, b1),
                              Q6_Vuh_vavg_VuhVuh_rnd(a2, b2));
    s += 256;
    t += 256;
    dst_ptr += 192;
  }
}
#endif  // HAS_SCALEROWDOWN34_16_HVX

#ifdef HAS_SCALEROWDOWN38_HVX
void ScaleRowDown38_HVX(const uint8_t* src_ptr,
                        ptrdiff_t src_stride,
                        uint8_t* dst_ptr,
                        int dst_width) {
  (void)src_stride;
  for (int x = 0; x < dst_width; x += 384) {
    HVX_Vector c[8];
    Load8Deinterleave_HVX(src_ptr, -1, c);
    StoreInterleaved3_u8_HVX(dst_ptr, c[0], c[3], c[6]);
    src_ptr += 1024;
    dst_ptr += 384;
  }
}
#endif  // HAS_SCALEROWDOWN38_HVX

static __inline HVX_Vector MulHi16ToU8_HVX(HVX_Vector sum_lo,
                                           HVX_Vector sum_hi,
                                           uint32_t coeff_splat) {
  HVX_VectorPair p_lo = Q6_Wuw_vmpy_VuhRuh(sum_lo, coeff_splat);
  HVX_VectorPair p_hi = Q6_Wuw_vmpy_VuhRuh(sum_hi, coeff_splat);
  HVX_Vector r_lo = Q6_Vh_vshuffo_VhVh(Q6_V_hi_W(p_lo), Q6_V_lo_W(p_lo));
  HVX_Vector r_hi = Q6_Vh_vshuffo_VhVh(Q6_V_hi_W(p_hi), Q6_V_lo_W(p_hi));
  return Q6_Vub_vpack_VhVh_sat(r_hi, r_lo);
}

static __inline HVX_Vector MulHi32ToU16_HVX(HVX_Vector sum_lo,
                                            HVX_Vector sum_hi,
                                            HVX_Vector v_coeff) {
  HVX_Vector p_lo = Q6_Vw_vmpyie_VwVuh(sum_lo, v_coeff);
  HVX_Vector p_hi = Q6_Vw_vmpyie_VwVuh(sum_hi, v_coeff);
  return Q6_Vh_vpacko_VwVw(p_hi, p_lo);
}

#ifdef HAS_SCALEROWDOWN38_HVX
void ScaleRowDown38_2_Box_HVX(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* dst_ptr,
                              int dst_width) {
  const uint8_t* s0 = src_ptr;
  const uint8_t* s1 = src_ptr + src_stride;
  const uint32_t ca = ((65536u / 6u) << 16) | (65536u / 6u);
  const uint32_t cb = ((65536u / 4u) << 16) | (65536u / 4u);
  for (int x = 0; x < dst_width; x += 384) {
    HVX_Vector c0[8], c1[8];
    Load8Deinterleave_HVX(s0, -1, c0);
    Load8Deinterleave_HVX(s1, -1, c1);
    HVX_Vector vsum_lo[8], vsum_hi[8];
    for (int k = 0; k < 8; ++k) {
      HVX_VectorPair p0 = Q6_Wuh_vunpack_Vub(c0[k]);
      HVX_VectorPair p1 = Q6_Wuh_vunpack_Vub(c1[k]);
      vsum_lo[k] = Q6_Vh_vadd_VhVh(Q6_V_lo_W(p0), Q6_V_lo_W(p1));
      vsum_hi[k] = Q6_Vh_vadd_VhVh(Q6_V_hi_W(p0), Q6_V_hi_W(p1));
    }
    HVX_Vector d0 = MulHi16ToU8_HVX(
        Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(vsum_lo[0], vsum_lo[1]), vsum_lo[2]),
        Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(vsum_hi[0], vsum_hi[1]), vsum_hi[2]),
        ca);
    HVX_Vector d1 = MulHi16ToU8_HVX(
        Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(vsum_lo[3], vsum_lo[4]), vsum_lo[5]),
        Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(vsum_hi[3], vsum_hi[4]), vsum_hi[5]),
        ca);
    HVX_Vector d2 =
        MulHi16ToU8_HVX(Q6_Vh_vadd_VhVh(vsum_lo[6], vsum_lo[7]),
                        Q6_Vh_vadd_VhVh(vsum_hi[6], vsum_hi[7]), cb);
    StoreInterleaved3_u8_HVX(dst_ptr, d0, d1, d2);
    s0 += 1024;
    s1 += 1024;
    dst_ptr += 384;
  }
}

void ScaleRowDown38_3_Box_HVX(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* dst_ptr,
                              int dst_width) {
  const uint8_t* s0 = src_ptr;
  const uint8_t* s1 = s0 + src_stride;
  const uint8_t* s2 = s1 + src_stride;
  const uint32_t ca = ((65536u / 9u) << 16) | (65536u / 9u);
  const uint32_t cb = ((65536u / 6u) << 16) | (65536u / 6u);
  for (int x = 0; x < dst_width; x += 384) {
    HVX_Vector c0[8], c1[8], c2[8];
    Load8Deinterleave_HVX(s0, -1, c0);
    Load8Deinterleave_HVX(s1, -1, c1);
    Load8Deinterleave_HVX(s2, -1, c2);
    HVX_Vector vsum_lo[8], vsum_hi[8];
    for (int k = 0; k < 8; ++k) {
      HVX_VectorPair p0 = Q6_Wuh_vunpack_Vub(c0[k]);
      HVX_VectorPair p1 = Q6_Wuh_vunpack_Vub(c1[k]);
      HVX_VectorPair p2 = Q6_Wuh_vunpack_Vub(c2[k]);
      vsum_lo[k] = Q6_Vh_vadd_VhVh(
          Q6_Vh_vadd_VhVh(Q6_V_lo_W(p0), Q6_V_lo_W(p1)), Q6_V_lo_W(p2));
      vsum_hi[k] = Q6_Vh_vadd_VhVh(
          Q6_Vh_vadd_VhVh(Q6_V_hi_W(p0), Q6_V_hi_W(p1)), Q6_V_hi_W(p2));
    }
    HVX_Vector d0 = MulHi16ToU8_HVX(
        Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(vsum_lo[0], vsum_lo[1]), vsum_lo[2]),
        Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(vsum_hi[0], vsum_hi[1]), vsum_hi[2]),
        ca);
    HVX_Vector d1 = MulHi16ToU8_HVX(
        Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(vsum_lo[3], vsum_lo[4]), vsum_lo[5]),
        Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(vsum_hi[3], vsum_hi[4]), vsum_hi[5]),
        ca);
    HVX_Vector d2 =
        MulHi16ToU8_HVX(Q6_Vh_vadd_VhVh(vsum_lo[6], vsum_lo[7]),
                        Q6_Vh_vadd_VhVh(vsum_hi[6], vsum_hi[7]), cb);
    StoreInterleaved3_u8_HVX(dst_ptr, d0, d1, d2);
    s0 += 1024;
    s1 += 1024;
    s2 += 1024;
    dst_ptr += 384;
  }
}
#endif  // HAS_SCALEROWDOWN38_HVX

#ifdef HAS_SCALEROWDOWN38_16_HVX
void ScaleRowDown38_16_HVX(const uint16_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint16_t* dst_ptr,
                           int dst_width) {
  (void)src_stride;
  for (int x = 0; x < dst_width; x += 192) {
    HVX_Vector c[8];
    Load8Deinterleave_HVX(src_ptr, -2, c);
    StoreInterleaved3_u16_HVX(dst_ptr, c[0], c[3], c[6]);
    src_ptr += 512;
    dst_ptr += 192;
  }
}

void ScaleRowDown38_2_Box_16_HVX(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* dst_ptr,
                                 int dst_width) {
  const uint16_t* s0 = src_ptr;
  const uint16_t* s1 = src_ptr + src_stride;
  HVX_Vector v_ca = Q6_Vh_vsplat_R((int16_t)(65536u / 6u));
  HVX_Vector v_cb = Q6_Vh_vsplat_R((int16_t)(65536u / 4u));
  for (int x = 0; x < dst_width; x += 192) {
    HVX_Vector c0[8], c1[8];
    Load8Deinterleave_HVX(s0, -2, c0);
    Load8Deinterleave_HVX(s1, -2, c1);
    HVX_Vector vsum_lo[8], vsum_hi[8];
    for (int k = 0; k < 8; ++k) {
      HVX_VectorPair p0 = Q6_Wuw_vunpack_Vuh(c0[k]);
      HVX_VectorPair p1 = Q6_Wuw_vunpack_Vuh(c1[k]);
      vsum_lo[k] = Q6_Vw_vadd_VwVw(Q6_V_lo_W(p0), Q6_V_lo_W(p1));
      vsum_hi[k] = Q6_Vw_vadd_VwVw(Q6_V_hi_W(p0), Q6_V_hi_W(p1));
    }
    HVX_Vector d0 = MulHi32ToU16_HVX(
        Q6_Vw_vadd_VwVw(Q6_Vw_vadd_VwVw(vsum_lo[0], vsum_lo[1]), vsum_lo[2]),
        Q6_Vw_vadd_VwVw(Q6_Vw_vadd_VwVw(vsum_hi[0], vsum_hi[1]), vsum_hi[2]),
        v_ca);
    HVX_Vector d1 = MulHi32ToU16_HVX(
        Q6_Vw_vadd_VwVw(Q6_Vw_vadd_VwVw(vsum_lo[3], vsum_lo[4]), vsum_lo[5]),
        Q6_Vw_vadd_VwVw(Q6_Vw_vadd_VwVw(vsum_hi[3], vsum_hi[4]), vsum_hi[5]),
        v_ca);
    HVX_Vector d2 =
        MulHi32ToU16_HVX(Q6_Vw_vadd_VwVw(vsum_lo[6], vsum_lo[7]),
                         Q6_Vw_vadd_VwVw(vsum_hi[6], vsum_hi[7]), v_cb);
    StoreInterleaved3_u16_HVX(dst_ptr, d0, d1, d2);
    s0 += 512;
    s1 += 512;
    dst_ptr += 192;
  }
}

void ScaleRowDown38_3_Box_16_HVX(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* dst_ptr,
                                 int dst_width) {
  const uint16_t* s0 = src_ptr;
  const uint16_t* s1 = s0 + src_stride;
  const uint16_t* s2 = s1 + src_stride;
  HVX_Vector v_ca = Q6_Vh_vsplat_R((int16_t)(65536u / 9u));
  HVX_Vector v_cb = Q6_Vh_vsplat_R((int16_t)(65536u / 6u));
  for (int x = 0; x < dst_width; x += 192) {
    HVX_Vector c0[8], c1[8], c2[8];
    Load8Deinterleave_HVX(s0, -2, c0);
    Load8Deinterleave_HVX(s1, -2, c1);
    Load8Deinterleave_HVX(s2, -2, c2);
    HVX_Vector vsum_lo[8], vsum_hi[8];
    for (int k = 0; k < 8; ++k) {
      HVX_VectorPair p0 = Q6_Wuw_vunpack_Vuh(c0[k]);
      HVX_VectorPair p1 = Q6_Wuw_vunpack_Vuh(c1[k]);
      HVX_VectorPair p2 = Q6_Wuw_vunpack_Vuh(c2[k]);
      vsum_lo[k] = Q6_Vw_vadd_VwVw(
          Q6_Vw_vadd_VwVw(Q6_V_lo_W(p0), Q6_V_lo_W(p1)), Q6_V_lo_W(p2));
      vsum_hi[k] = Q6_Vw_vadd_VwVw(
          Q6_Vw_vadd_VwVw(Q6_V_hi_W(p0), Q6_V_hi_W(p1)), Q6_V_hi_W(p2));
    }
    HVX_Vector d0 = MulHi32ToU16_HVX(
        Q6_Vw_vadd_VwVw(Q6_Vw_vadd_VwVw(vsum_lo[0], vsum_lo[1]), vsum_lo[2]),
        Q6_Vw_vadd_VwVw(Q6_Vw_vadd_VwVw(vsum_hi[0], vsum_hi[1]), vsum_hi[2]),
        v_ca);
    HVX_Vector d1 = MulHi32ToU16_HVX(
        Q6_Vw_vadd_VwVw(Q6_Vw_vadd_VwVw(vsum_lo[3], vsum_lo[4]), vsum_lo[5]),
        Q6_Vw_vadd_VwVw(Q6_Vw_vadd_VwVw(vsum_hi[3], vsum_hi[4]), vsum_hi[5]),
        v_ca);
    HVX_Vector d2 =
        MulHi32ToU16_HVX(Q6_Vw_vadd_VwVw(vsum_lo[6], vsum_lo[7]),
                         Q6_Vw_vadd_VwVw(vsum_hi[6], vsum_hi[7]), v_cb);
    StoreInterleaved3_u16_HVX(dst_ptr, d0, d1, d2);
    s0 += 512;
    s1 += 512;
    s2 += 512;
    dst_ptr += 192;
  }
}
#endif  // HAS_SCALEROWDOWN38_16_HVX

#if defined(HAS_SCALEROWUP2_LINEAR_HVX) ||                               \
    defined(HAS_SCALEROWUP2_BILINEAR_HVX) ||                             \
    defined(HAS_SCALEROWUP2_LINEAR_16_HVX) ||                            \
    defined(HAS_SCALEROWUP2_BILINEAR_16_HVX) ||                          \
    defined(HAS_SCALEUVROWUP2_LINEAR_HVX) ||                             \
    defined(HAS_SCALEUVROWUP2_BILINEAR_HVX) ||                           \
    defined(HAS_SCALEUVROWUP2_LINEAR_16_HVX) ||                          \
    defined(HAS_SCALEUVROWUP2_BILINEAR_16_HVX) ||                        \
    defined(HAS_SCALECOLSUP2_HVX) || defined(HAS_SCALECOLSUP2_16_HVX) || \
    defined(HAS_SCALEARGBCOLSUP2_HVX)
static __attribute__((noinline)) void StorePairTail_HVX(void* dst,
                                                        HVX_VectorPair vp,
                                                        int dst_bytes) {
  vstoreu_partial(dst, Q6_V_lo_W(vp), dst_bytes > 128 ? 128 : dst_bytes);
  if (dst_bytes > 128) {
    vstoreu_partial((uint8_t*)dst + 128, Q6_V_hi_W(vp), dst_bytes - 128);
  }
}
#endif

static __inline void BilinearUp2Block_u8_HVX(HVX_Vector s0,
                                             HVX_Vector s1,
                                             HVX_Vector t0,
                                             HVX_Vector t1,
                                             HVX_Vector* d_even,
                                             HVX_Vector* d_odd,
                                             HVX_Vector* e_even,
                                             HVX_Vector* e_odd) {
  HVX_Vector vtwo = Q6_Vh_vsplat_R(2);
  HVX_VectorPair ps0 = Q6_Wuh_vunpack_Vub(s0);
  HVX_VectorPair ps1 = Q6_Wuh_vunpack_Vub(s1);
  HVX_VectorPair pt0 = Q6_Wuh_vunpack_Vub(t0);
  HVX_VectorPair pt1 = Q6_Wuh_vunpack_Vub(t1);
  HVX_Vector de[2], do_[2], ee[2], eo[2];
  for (int h = 0; h < 2; ++h) {
    HVX_Vector a0 = h ? Q6_V_hi_W(ps0) : Q6_V_lo_W(ps0);
    HVX_Vector a1 = h ? Q6_V_hi_W(ps1) : Q6_V_lo_W(ps1);
    HVX_Vector b0 = h ? Q6_V_hi_W(pt0) : Q6_V_lo_W(pt0);
    HVX_Vector b1 = h ? Q6_V_hi_W(pt1) : Q6_V_lo_W(pt1);
    HVX_Vector hs0 = Q6_Vh_vadd_VhVh(
        Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(Q6_Vh_vasl_VhR(a0, 1), a0), a1), vtwo);
    HVX_Vector hs1 = Q6_Vh_vadd_VhVh(
        Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(Q6_Vh_vasl_VhR(a1, 1), a1), a0), vtwo);
    HVX_Vector ht0 = Q6_Vh_vadd_VhVh(
        Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(Q6_Vh_vasl_VhR(b0, 1), b0), b1), vtwo);
    HVX_Vector ht1 = Q6_Vh_vadd_VhVh(
        Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(Q6_Vh_vasl_VhR(b1, 1), b1), b0), vtwo);
    de[h] = Q6_Vh_vasr_VhR(
        Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(Q6_Vh_vasl_VhR(hs0, 1), hs0), ht0), 4);
    do_[h] = Q6_Vh_vasr_VhR(
        Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(Q6_Vh_vasl_VhR(hs1, 1), hs1), ht1), 4);
    ee[h] = Q6_Vh_vasr_VhR(
        Q6_Vh_vadd_VhVh(hs0, Q6_Vh_vadd_VhVh(Q6_Vh_vasl_VhR(ht0, 1), ht0)), 4);
    eo[h] = Q6_Vh_vasr_VhR(
        Q6_Vh_vadd_VhVh(hs1, Q6_Vh_vadd_VhVh(Q6_Vh_vasl_VhR(ht1, 1), ht1)), 4);
  }
  *d_even = Q6_Vub_vpack_VhVh_sat(de[1], de[0]);
  *d_odd = Q6_Vub_vpack_VhVh_sat(do_[1], do_[0]);
  *e_even = Q6_Vub_vpack_VhVh_sat(ee[1], ee[0]);
  *e_odd = Q6_Vub_vpack_VhVh_sat(eo[1], eo[0]);
}

static __inline void BilinearUp2Block_u16_HVX(HVX_Vector s0,
                                              HVX_Vector s1,
                                              HVX_Vector t0,
                                              HVX_Vector t1,
                                              HVX_Vector* d_even,
                                              HVX_Vector* d_odd,
                                              HVX_Vector* e_even,
                                              HVX_Vector* e_odd) {
  HVX_Vector vtwo = Q6_V_vsplat_R(2);
  HVX_VectorPair ps0 = Q6_Wuw_vunpack_Vuh(s0);
  HVX_VectorPair ps1 = Q6_Wuw_vunpack_Vuh(s1);
  HVX_VectorPair pt0 = Q6_Wuw_vunpack_Vuh(t0);
  HVX_VectorPair pt1 = Q6_Wuw_vunpack_Vuh(t1);
  HVX_Vector de[2], do_[2], ee[2], eo[2];
  for (int h = 0; h < 2; ++h) {
    HVX_Vector a0 = h ? Q6_V_hi_W(ps0) : Q6_V_lo_W(ps0);
    HVX_Vector a1 = h ? Q6_V_hi_W(ps1) : Q6_V_lo_W(ps1);
    HVX_Vector b0 = h ? Q6_V_hi_W(pt0) : Q6_V_lo_W(pt0);
    HVX_Vector b1 = h ? Q6_V_hi_W(pt1) : Q6_V_lo_W(pt1);
    HVX_Vector hs0 = Q6_Vw_vadd_VwVw(
        Q6_Vw_vadd_VwVw(Q6_Vw_vadd_VwVw(Q6_Vw_vasl_VwR(a0, 1), a0), a1), vtwo);
    HVX_Vector hs1 = Q6_Vw_vadd_VwVw(
        Q6_Vw_vadd_VwVw(Q6_Vw_vadd_VwVw(Q6_Vw_vasl_VwR(a1, 1), a1), a0), vtwo);
    HVX_Vector ht0 = Q6_Vw_vadd_VwVw(
        Q6_Vw_vadd_VwVw(Q6_Vw_vadd_VwVw(Q6_Vw_vasl_VwR(b0, 1), b0), b1), vtwo);
    HVX_Vector ht1 = Q6_Vw_vadd_VwVw(
        Q6_Vw_vadd_VwVw(Q6_Vw_vadd_VwVw(Q6_Vw_vasl_VwR(b1, 1), b1), b0), vtwo);
    de[h] = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vadd_VwVw(Q6_Vw_vadd_VwVw(Q6_Vw_vasl_VwR(hs0, 1), hs0), ht0), 4);
    do_[h] = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vadd_VwVw(Q6_Vw_vadd_VwVw(Q6_Vw_vasl_VwR(hs1, 1), hs1), ht1), 4);
    ee[h] = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vadd_VwVw(hs0, Q6_Vw_vadd_VwVw(Q6_Vw_vasl_VwR(ht0, 1), ht0)), 4);
    eo[h] = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vadd_VwVw(hs1, Q6_Vw_vadd_VwVw(Q6_Vw_vasl_VwR(ht1, 1), ht1)), 4);
  }
  *d_even = Q6_Vh_vpacke_VwVw(de[1], de[0]);
  *d_odd = Q6_Vh_vpacke_VwVw(do_[1], do_[0]);
  *e_even = Q6_Vh_vpacke_VwVw(ee[1], ee[0]);
  *e_odd = Q6_Vh_vpacke_VwVw(eo[1], eo[0]);
}

#ifdef HAS_SCALEROWUP2_LINEAR_HVX
void ScaleRowUp2_Linear_HVX(const uint8_t* src_ptr,
                            uint8_t* dst_ptr,
                            int dst_width) {
  int rem = (dst_width - 1) >> 1;
  dst_ptr[0] = src_ptr[0];
  uint8_t* work_dst = dst_ptr + 1;
  while (rem >= 128) {
    HVX_Vector s0 = vloadu(src_ptr);
    HVX_Vector s1 = vloadu(src_ptr + 1);
    HVX_VectorPair out =
        Q6_W_vshuff_VVR(Blend31_u8_HVX(s1, s0), Blend31_u8_HVX(s0, s1), -1);
    vstoreu(work_dst, Q6_V_lo_W(out));
    vstoreu(work_dst + 128, Q6_V_hi_W(out));
    src_ptr += 128;
    work_dst += 256;
    rem -= 128;
  }
  if (rem > 0) {
    HVX_Vector s0 = vloadu_partial_zero(src_ptr, rem);
    HVX_Vector s1 = vloadu_partial_zero(src_ptr + 1, rem);
    StorePairTail_HVX(
        work_dst,
        Q6_W_vshuff_VVR(Blend31_u8_HVX(s1, s0), Blend31_u8_HVX(s0, s1), -1),
        rem * 2);
    src_ptr += rem;
  }
  dst_ptr[dst_width - 1] = src_ptr[0];
}
#endif  // HAS_SCALEROWUP2_LINEAR_HVX

#ifdef HAS_SCALEROWUP2_BILINEAR_HVX
void ScaleRowUp2_Bilinear_HVX(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* dst_ptr,
                              ptrdiff_t dst_stride,
                              int dst_width) {
  int rem = (dst_width - 1) >> 1;
  const uint8_t* t = src_ptr + src_stride;
  uint8_t* e = dst_ptr + dst_stride;
  dst_ptr[0] = (uint8_t)((3 * src_ptr[0] + t[0] + 2) >> 2);
  e[0] = (uint8_t)((src_ptr[0] + 3 * t[0] + 2) >> 2);
  uint8_t* work_d = dst_ptr + 1;
  uint8_t* work_e = e + 1;
  while (rem >= 128) {
    HVX_Vector de, do_, ee, eo;
    BilinearUp2Block_u8_HVX(vloadu(src_ptr), vloadu(src_ptr + 1), vloadu(t),
                            vloadu(t + 1), &de, &do_, &ee, &eo);
    HVX_VectorPair pd = Q6_W_vshuff_VVR(do_, de, -1);
    HVX_VectorPair pe = Q6_W_vshuff_VVR(eo, ee, -1);
    vstoreu(work_d, Q6_V_lo_W(pd));
    vstoreu(work_d + 128, Q6_V_hi_W(pd));
    vstoreu(work_e, Q6_V_lo_W(pe));
    vstoreu(work_e + 128, Q6_V_hi_W(pe));
    src_ptr += 128;
    t += 128;
    work_d += 256;
    work_e += 256;
    rem -= 128;
  }
  if (rem > 0) {
    HVX_Vector de, do_, ee, eo;
    BilinearUp2Block_u8_HVX(
        vloadu_partial_zero(src_ptr, rem),
        vloadu_partial_zero(src_ptr + 1, rem), vloadu_partial_zero(t, rem),
        vloadu_partial_zero(t + 1, rem), &de, &do_, &ee, &eo);
    StorePairTail_HVX(work_d, Q6_W_vshuff_VVR(do_, de, -1), rem * 2);
    StorePairTail_HVX(work_e, Q6_W_vshuff_VVR(eo, ee, -1), rem * 2);
    src_ptr += rem;
    t += rem;
  }
  dst_ptr[dst_width - 1] = (uint8_t)((3 * src_ptr[0] + t[0] + 2) >> 2);
  e[dst_width - 1] = (uint8_t)((src_ptr[0] + 3 * t[0] + 2) >> 2);
}
#endif  // HAS_SCALEROWUP2_BILINEAR_HVX

#ifdef HAS_SCALEROWUP2_LINEAR_16_HVX
void ScaleRowUp2_Linear_16_HVX(const uint16_t* src_ptr,
                               uint16_t* dst_ptr,
                               int dst_width) {
  int rem = (dst_width - 1) >> 1;
  dst_ptr[0] = src_ptr[0];
  uint16_t* work_dst = dst_ptr + 1;
  while (rem >= 64) {
    HVX_Vector s0 = vloadu(src_ptr);
    HVX_Vector s1 = vloadu(src_ptr + 1);
    HVX_VectorPair out =
        Q6_W_vshuff_VVR(Blend31_u16_HVX(s1, s0), Blend31_u16_HVX(s0, s1), -2);
    vstoreu(work_dst, Q6_V_lo_W(out));
    vstoreu(work_dst + 64, Q6_V_hi_W(out));
    src_ptr += 64;
    work_dst += 128;
    rem -= 64;
  }
  if (rem > 0) {
    HVX_Vector s0 = vloadu_partial_zero(src_ptr, rem * 2);
    HVX_Vector s1 = vloadu_partial_zero(src_ptr + 1, rem * 2);
    StorePairTail_HVX(
        work_dst,
        Q6_W_vshuff_VVR(Blend31_u16_HVX(s1, s0), Blend31_u16_HVX(s0, s1), -2),
        rem * 4);
    src_ptr += rem;
  }
  dst_ptr[dst_width - 1] = src_ptr[0];
}
#endif  // HAS_SCALEROWUP2_LINEAR_16_HVX

#ifdef HAS_SCALEROWUP2_BILINEAR_16_HVX
void ScaleRowUp2_Bilinear_16_HVX(const uint16_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint16_t* dst_ptr,
                                 ptrdiff_t dst_stride,
                                 int dst_width) {
  int rem = (dst_width - 1) >> 1;
  const uint16_t* t = src_ptr + src_stride;
  uint16_t* e = dst_ptr + dst_stride;
  dst_ptr[0] = (uint16_t)((3u * src_ptr[0] + t[0] + 2u) >> 2);
  e[0] = (uint16_t)((src_ptr[0] + 3u * t[0] + 2u) >> 2);
  uint16_t* work_d = dst_ptr + 1;
  uint16_t* work_e = e + 1;
  while (rem >= 64) {
    HVX_Vector de, do_, ee, eo;
    BilinearUp2Block_u16_HVX(vloadu(src_ptr), vloadu(src_ptr + 1), vloadu(t),
                             vloadu(t + 1), &de, &do_, &ee, &eo);
    HVX_VectorPair pd = Q6_W_vshuff_VVR(do_, de, -2);
    HVX_VectorPair pe = Q6_W_vshuff_VVR(eo, ee, -2);
    vstoreu(work_d, Q6_V_lo_W(pd));
    vstoreu(work_d + 64, Q6_V_hi_W(pd));
    vstoreu(work_e, Q6_V_lo_W(pe));
    vstoreu(work_e + 64, Q6_V_hi_W(pe));
    src_ptr += 64;
    t += 64;
    work_d += 128;
    work_e += 128;
    rem -= 64;
  }
  if (rem > 0) {
    HVX_Vector de, do_, ee, eo;
    BilinearUp2Block_u16_HVX(vloadu_partial_zero(src_ptr, rem * 2),
                             vloadu_partial_zero(src_ptr + 1, rem * 2),
                             vloadu_partial_zero(t, rem * 2),
                             vloadu_partial_zero(t + 1, rem * 2), &de, &do_,
                             &ee, &eo);
    StorePairTail_HVX(work_d, Q6_W_vshuff_VVR(do_, de, -2), rem * 4);
    StorePairTail_HVX(work_e, Q6_W_vshuff_VVR(eo, ee, -2), rem * 4);
    src_ptr += rem;
    t += rem;
  }
  dst_ptr[dst_width - 1] = (uint16_t)((3u * src_ptr[0] + t[0] + 2u) >> 2);
  e[dst_width - 1] = (uint16_t)((src_ptr[0] + 3u * t[0] + 2u) >> 2);
}
#endif  // HAS_SCALEROWUP2_BILINEAR_16_HVX

#ifdef HAS_SCALEUVROWUP2_LINEAR_HVX
void ScaleUVRowUp2_Linear_HVX(const uint8_t* src_ptr,
                              uint8_t* dst_ptr,
                              int dst_width) {
  int rem_bytes = ((dst_width - 1) >> 1) * 2;
  dst_ptr[0] = src_ptr[0];
  dst_ptr[1] = src_ptr[1];
  uint8_t* work_dst = dst_ptr + 2;
  while (rem_bytes >= 128) {
    HVX_Vector s0 = vloadu(src_ptr);
    HVX_Vector s1 = vloadu(src_ptr + 2);
    HVX_VectorPair out =
        Q6_W_vshuff_VVR(Blend31_u8_HVX(s1, s0), Blend31_u8_HVX(s0, s1), -2);
    vstoreu(work_dst, Q6_V_lo_W(out));
    vstoreu(work_dst + 128, Q6_V_hi_W(out));
    src_ptr += 128;
    work_dst += 256;
    rem_bytes -= 128;
  }
  if (rem_bytes > 0) {
    HVX_Vector s0 = vloadu_partial_zero(src_ptr, rem_bytes);
    HVX_Vector s1 = vloadu_partial_zero(src_ptr + 2, rem_bytes);
    StorePairTail_HVX(
        work_dst,
        Q6_W_vshuff_VVR(Blend31_u8_HVX(s1, s0), Blend31_u8_HVX(s0, s1), -2),
        rem_bytes * 2);
    src_ptr += rem_bytes;
  }
  dst_ptr[2 * dst_width - 2] = src_ptr[0];
  dst_ptr[2 * dst_width - 1] = src_ptr[1];
}
#endif  // HAS_SCALEUVROWUP2_LINEAR_HVX

#ifdef HAS_SCALEUVROWUP2_BILINEAR_HVX
void ScaleUVRowUp2_Bilinear_HVX(const uint8_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint8_t* dst_ptr,
                                ptrdiff_t dst_stride,
                                int dst_width) {
  int rem_bytes = ((dst_width - 1) >> 1) * 2;
  const uint8_t* t = src_ptr + src_stride;
  uint8_t* e = dst_ptr + dst_stride;
  dst_ptr[0] = (uint8_t)((3 * src_ptr[0] + t[0] + 2) >> 2);
  dst_ptr[1] = (uint8_t)((3 * src_ptr[1] + t[1] + 2) >> 2);
  e[0] = (uint8_t)((src_ptr[0] + 3 * t[0] + 2) >> 2);
  e[1] = (uint8_t)((src_ptr[1] + 3 * t[1] + 2) >> 2);
  uint8_t* work_d = dst_ptr + 2;
  uint8_t* work_e = e + 2;
  while (rem_bytes >= 128) {
    HVX_Vector de, do_, ee, eo;
    BilinearUp2Block_u8_HVX(vloadu(src_ptr), vloadu(src_ptr + 2), vloadu(t),
                            vloadu(t + 2), &de, &do_, &ee, &eo);
    HVX_VectorPair pd = Q6_W_vshuff_VVR(do_, de, -2);
    HVX_VectorPair pe = Q6_W_vshuff_VVR(eo, ee, -2);
    vstoreu(work_d, Q6_V_lo_W(pd));
    vstoreu(work_d + 128, Q6_V_hi_W(pd));
    vstoreu(work_e, Q6_V_lo_W(pe));
    vstoreu(work_e + 128, Q6_V_hi_W(pe));
    src_ptr += 128;
    t += 128;
    work_d += 256;
    work_e += 256;
    rem_bytes -= 128;
  }
  if (rem_bytes > 0) {
    HVX_Vector de, do_, ee, eo;
    BilinearUp2Block_u8_HVX(vloadu_partial_zero(src_ptr, rem_bytes),
                            vloadu_partial_zero(src_ptr + 2, rem_bytes),
                            vloadu_partial_zero(t, rem_bytes),
                            vloadu_partial_zero(t + 2, rem_bytes), &de, &do_,
                            &ee, &eo);
    StorePairTail_HVX(work_d, Q6_W_vshuff_VVR(do_, de, -2), rem_bytes * 2);
    StorePairTail_HVX(work_e, Q6_W_vshuff_VVR(eo, ee, -2), rem_bytes * 2);
    src_ptr += rem_bytes;
    t += rem_bytes;
  }
  dst_ptr[2 * dst_width - 2] = (uint8_t)((3 * src_ptr[0] + t[0] + 2) >> 2);
  dst_ptr[2 * dst_width - 1] = (uint8_t)((3 * src_ptr[1] + t[1] + 2) >> 2);
  e[2 * dst_width - 2] = (uint8_t)((src_ptr[0] + 3 * t[0] + 2) >> 2);
  e[2 * dst_width - 1] = (uint8_t)((src_ptr[1] + 3 * t[1] + 2) >> 2);
}
#endif  // HAS_SCALEUVROWUP2_BILINEAR_HVX

#ifdef HAS_SCALEUVROWUP2_LINEAR_16_HVX
void ScaleUVRowUp2_Linear_16_HVX(const uint16_t* src_ptr,
                                 uint16_t* dst_ptr,
                                 int dst_width) {
  int rem_elems = ((dst_width - 1) >> 1) * 2;
  dst_ptr[0] = src_ptr[0];
  dst_ptr[1] = src_ptr[1];
  uint16_t* work_dst = dst_ptr + 2;
  while (rem_elems >= 64) {
    HVX_Vector s0 = vloadu(src_ptr);
    HVX_Vector s1 = vloadu(src_ptr + 2);
    HVX_VectorPair out =
        Q6_W_vshuff_VVR(Blend31_u16_HVX(s1, s0), Blend31_u16_HVX(s0, s1), -4);
    vstoreu(work_dst, Q6_V_lo_W(out));
    vstoreu(work_dst + 64, Q6_V_hi_W(out));
    src_ptr += 64;
    work_dst += 128;
    rem_elems -= 64;
  }
  if (rem_elems > 0) {
    HVX_Vector s0 = vloadu_partial_zero(src_ptr, rem_elems * 2);
    HVX_Vector s1 = vloadu_partial_zero(src_ptr + 2, rem_elems * 2);
    StorePairTail_HVX(
        work_dst,
        Q6_W_vshuff_VVR(Blend31_u16_HVX(s1, s0), Blend31_u16_HVX(s0, s1), -4),
        rem_elems * 4);
    src_ptr += rem_elems;
  }
  dst_ptr[2 * dst_width - 2] = src_ptr[0];
  dst_ptr[2 * dst_width - 1] = src_ptr[1];
}
#endif  // HAS_SCALEUVROWUP2_LINEAR_16_HVX

#ifdef HAS_SCALEUVROWUP2_BILINEAR_16_HVX
void ScaleUVRowUp2_Bilinear_16_HVX(const uint16_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint16_t* dst_ptr,
                                   ptrdiff_t dst_stride,
                                   int dst_width) {
  int rem_elems = ((dst_width - 1) >> 1) * 2;
  const uint16_t* t = src_ptr + src_stride;
  uint16_t* e = dst_ptr + dst_stride;
  dst_ptr[0] = (uint16_t)((3u * src_ptr[0] + t[0] + 2u) >> 2);
  dst_ptr[1] = (uint16_t)((3u * src_ptr[1] + t[1] + 2u) >> 2);
  e[0] = (uint16_t)((src_ptr[0] + 3u * t[0] + 2u) >> 2);
  e[1] = (uint16_t)((src_ptr[1] + 3u * t[1] + 2u) >> 2);
  uint16_t* work_d = dst_ptr + 2;
  uint16_t* work_e = e + 2;
  while (rem_elems >= 64) {
    HVX_Vector de, do_, ee, eo;
    BilinearUp2Block_u16_HVX(vloadu(src_ptr), vloadu(src_ptr + 2), vloadu(t),
                             vloadu(t + 2), &de, &do_, &ee, &eo);
    HVX_VectorPair pd = Q6_W_vshuff_VVR(do_, de, -4);
    HVX_VectorPair pe = Q6_W_vshuff_VVR(eo, ee, -4);
    vstoreu(work_d, Q6_V_lo_W(pd));
    vstoreu(work_d + 64, Q6_V_hi_W(pd));
    vstoreu(work_e, Q6_V_lo_W(pe));
    vstoreu(work_e + 64, Q6_V_hi_W(pe));
    src_ptr += 64;
    t += 64;
    work_d += 128;
    work_e += 128;
    rem_elems -= 64;
  }
  if (rem_elems > 0) {
    HVX_Vector de, do_, ee, eo;
    BilinearUp2Block_u16_HVX(vloadu_partial_zero(src_ptr, rem_elems * 2),
                             vloadu_partial_zero(src_ptr + 2, rem_elems * 2),
                             vloadu_partial_zero(t, rem_elems * 2),
                             vloadu_partial_zero(t + 2, rem_elems * 2), &de,
                             &do_, &ee, &eo);
    StorePairTail_HVX(work_d, Q6_W_vshuff_VVR(do_, de, -4), rem_elems * 4);
    StorePairTail_HVX(work_e, Q6_W_vshuff_VVR(eo, ee, -4), rem_elems * 4);
    src_ptr += rem_elems;
    t += rem_elems;
  }
  dst_ptr[2 * dst_width - 2] = (uint16_t)((3u * src_ptr[0] + t[0] + 2u) >> 2);
  dst_ptr[2 * dst_width - 1] = (uint16_t)((3u * src_ptr[1] + t[1] + 2u) >> 2);
  e[2 * dst_width - 2] = (uint16_t)((src_ptr[0] + 3u * t[0] + 2u) >> 2);
  e[2 * dst_width - 1] = (uint16_t)((src_ptr[1] + 3u * t[1] + 2u) >> 2);
}
#endif  // HAS_SCALEUVROWUP2_BILINEAR_16_HVX

#ifdef HAS_SCALECOLS_HVX
void ScaleCols_HVX(uint8_t* dst_ptr,
                   const uint8_t* src_ptr,
                   int dst_width,
                   int x,
                   int dx) {
  const uint32_t udx = (uint32_t)dx;
  int64_t x_last = (int64_t)x + (int64_t)(dst_width - 1) * (int64_t)dx;
  if (dx >= 0 && dx <= 0x20000 && x >= 0 && x_last <= 0x7fff0000LL &&
      dst_width >= 128) {
    uint32_t ux = (uint32_t)x;
    const int max_src = (int)(x_last >> 16);
    uint32_t x0_init[32] __attribute__((aligned(128)));
    uint32_t x1_init[32] __attribute__((aligned(128)));
    uint32_t x2_init[32] __attribute__((aligned(128)));
    uint32_t x3_init[32] __attribute__((aligned(128)));
    for (int i = 0; i < 32; ++i) {
      x0_init[i] = ux + (uint32_t)i * udx;
      x1_init[i] = ux + (uint32_t)(i + 32) * udx;
      x2_init[i] = ux + (uint32_t)(i + 64) * udx;
      x3_init[i] = ux + (uint32_t)(i + 96) * udx;
    }
    HVX_Vector vx0 = vloada(x0_init);
    HVX_Vector vx1 = vloada(x1_init);
    HVX_Vector vx2 = vloada(x2_init);
    HVX_Vector vx3 = vloada(x3_init);
    HVX_Vector v_dx128 = Q6_V_vsplat_R((int32_t)(128u * udx));
    while (dst_width >= 128 && (int)(ux >> 16) + 255 <= max_src) {
      uint32_t base = ux >> 16;
      HVX_Vector v_base = Q6_V_vsplat_R((int32_t)base);
      HVX_Vector r0 = Q6_Vw_vsub_VwVw(Q6_Vuw_vlsr_VuwR(vx0, 16), v_base);
      HVX_Vector r1 = Q6_Vw_vsub_VwVw(Q6_Vuw_vlsr_VuwR(vx1, 16), v_base);
      HVX_Vector r2 = Q6_Vw_vsub_VwVw(Q6_Vuw_vlsr_VuwR(vx2, 16), v_base);
      HVX_Vector r3 = Q6_Vw_vsub_VwVw(Q6_Vuw_vlsr_VuwR(vx3, 16), v_base);
      vx0 = Q6_Vw_vadd_VwVw(vx0, v_dx128);
      vx1 = Q6_Vw_vadd_VwVw(vx1, v_dx128);
      vx2 = Q6_Vw_vadd_VwVw(vx2, v_dx128);
      vx3 = Q6_Vw_vadd_VwVw(vx3, v_dx128);
      HVX_Vector idx = Q6_Vb_vpacke_VhVh(Q6_Vh_vpacke_VwVw(r3, r2),
                                         Q6_Vh_vpacke_VwVw(r1, r0));
      HVX_Vector tbl0 = Q6_Vb_vshuff_Vb(vloadu(src_ptr + base));
      HVX_Vector tbl1 = Q6_Vb_vshuff_Vb(vloadu(src_ptr + base + 128));
      HVX_Vector out = Q6_Vb_vlut32_VbVbI(idx, tbl0, 0);
      out = Q6_Vb_vlut32or_VbVbVbI(out, idx, tbl0, 1);
      out = Q6_Vb_vlut32or_VbVbVbI(out, idx, tbl0, 2);
      out = Q6_Vb_vlut32or_VbVbVbI(out, idx, tbl0, 3);
      out = Q6_Vb_vlut32or_VbVbVbI(out, idx, tbl1, 4);
      out = Q6_Vb_vlut32or_VbVbVbI(out, idx, tbl1, 5);
      out = Q6_Vb_vlut32or_VbVbVbI(out, idx, tbl1, 6);
      out = Q6_Vb_vlut32or_VbVbVbI(out, idx, tbl1, 7);
      vstoreu(dst_ptr, out);
      ux += 128u * udx;
      dst_ptr += 128;
      dst_width -= 128;
    }
    x = (int)ux;
  }
  for (int i = 0; i < dst_width; ++i) {
    dst_ptr[i] = src_ptr[x >> 16];
    x = (int)((uint32_t)x + udx);
  }
}
#endif  // HAS_SCALECOLS_HVX

#ifdef HAS_SCALECOLS_16_HVX
void ScaleCols_16_HVX(uint16_t* dst_ptr,
                      const uint16_t* src_ptr,
                      int dst_width,
                      int x,
                      int dx) {
  const uint32_t udx = (uint32_t)dx;
  int64_t x_last = (int64_t)x + (int64_t)(dst_width - 1) * (int64_t)dx;
  if (dx >= 0 && dx <= 0x20000 && x >= 0 && x_last <= 0x7fff0000LL &&
      dst_width >= 64) {
    uint32_t ux = (uint32_t)x;
    const int max_src = (int)(x_last >> 16);
    uint32_t x0_init[32] __attribute__((aligned(128)));
    uint32_t x1_init[32] __attribute__((aligned(128)));
    for (int i = 0; i < 32; ++i) {
      x0_init[i] = ux + (uint32_t)i * udx;
      x1_init[i] = ux + (uint32_t)(i + 32) * udx;
    }
    HVX_Vector vx0 = vloada(x0_init);
    HVX_Vector vx1 = vloada(x1_init);
    HVX_Vector v_dx64_w = Q6_V_vsplat_R((int32_t)(64u * udx));
    while (dst_width >= 64 && (int)(ux >> 16) + 127 <= max_src) {
      uint32_t base = ux >> 16;
      HVX_Vector v_base = Q6_V_vsplat_R((int32_t)base);
      HVX_Vector r0 = Q6_Vw_vsub_VwVw(Q6_Vuw_vlsr_VuwR(vx0, 16), v_base);
      HVX_Vector r1 = Q6_Vw_vsub_VwVw(Q6_Vuw_vlsr_VuwR(vx1, 16), v_base);
      vx0 = Q6_Vw_vadd_VwVw(vx0, v_dx64_w);
      vx1 = Q6_Vw_vadd_VwVw(vx1, v_dx64_w);
      HVX_Vector idx = Q6_Vh_vpacke_VwVw(r1, r0);
      HVX_Vector tbl0 = Q6_Vh_vshuff_Vh(vloadu(src_ptr + base));
      HVX_Vector tbl1 = Q6_Vh_vshuff_Vh(vloadu(src_ptr + base + 64));
      HVX_VectorPair out = Q6_Wh_vlut16_VbVhR(idx, tbl0, 0);
      out = Q6_Wh_vlut16or_WhVbVhR(out, idx, tbl0, 1);
      out = Q6_Wh_vlut16or_WhVbVhR(out, idx, tbl0, 2);
      out = Q6_Wh_vlut16or_WhVbVhR(out, idx, tbl0, 3);
      out = Q6_Wh_vlut16or_WhVbVhR(out, idx, tbl1, 4);
      out = Q6_Wh_vlut16or_WhVbVhR(out, idx, tbl1, 5);
      out = Q6_Wh_vlut16or_WhVbVhR(out, idx, tbl1, 6);
      out = Q6_Wh_vlut16or_WhVbVhR(out, idx, tbl1, 7);
      vstoreu(dst_ptr, Q6_V_lo_W(out));
      ux += 64u * udx;
      dst_ptr += 64;
      dst_width -= 64;
    }
    x = (int)ux;
  }
  for (int i = 0; i < dst_width; ++i) {
    dst_ptr[i] = src_ptr[x >> 16];
    x = (int)((uint32_t)x + udx);
  }
}
#endif  // HAS_SCALECOLS_16_HVX

#ifdef HAS_SCALECOLSUP2_HVX
void ScaleColsUp2_HVX(uint8_t* dst_ptr,
                      const uint8_t* src_ptr,
                      int dst_width,
                      int x,
                      int dx) {
  (void)x;
  (void)dx;
  int pairs = dst_width >> 1;
  while (pairs >= 128) {
    HVX_Vector v = vloadu(src_ptr);
    HVX_VectorPair out = Q6_W_vshuff_VVR(v, v, -1);
    vstoreu(dst_ptr, Q6_V_lo_W(out));
    vstoreu(dst_ptr + 128, Q6_V_hi_W(out));
    src_ptr += 128;
    dst_ptr += 256;
    pairs -= 128;
  }
  if (pairs > 0) {
    HVX_Vector v = vloadu_partial_zero(src_ptr, pairs);
    StorePairTail_HVX(dst_ptr, Q6_W_vshuff_VVR(v, v, -1), pairs * 2);
    src_ptr += pairs;
    dst_ptr += pairs * 2;
  }
  if (dst_width & 1) {
    dst_ptr[0] = src_ptr[0];
  }
}
#endif  // HAS_SCALECOLSUP2_HVX

#ifdef HAS_SCALECOLSUP2_16_HVX
void ScaleColsUp2_16_HVX(uint16_t* dst_ptr,
                         const uint16_t* src_ptr,
                         int dst_width,
                         int x,
                         int dx) {
  (void)x;
  (void)dx;
  int pairs = dst_width >> 1;
  while (pairs >= 64) {
    HVX_Vector v = vloadu(src_ptr);
    HVX_VectorPair out = Q6_W_vshuff_VVR(v, v, -2);
    vstoreu(dst_ptr, Q6_V_lo_W(out));
    vstoreu(dst_ptr + 64, Q6_V_hi_W(out));
    src_ptr += 64;
    dst_ptr += 128;
    pairs -= 64;
  }
  if (pairs > 0) {
    HVX_Vector v = vloadu_partial_zero(src_ptr, pairs * 2);
    StorePairTail_HVX(dst_ptr, Q6_W_vshuff_VVR(v, v, -2), pairs * 4);
    src_ptr += pairs;
    dst_ptr += pairs * 2;
  }
  if (dst_width & 1) {
    dst_ptr[0] = src_ptr[0];
  }
}
#endif  // HAS_SCALECOLSUP2_16_HVX

#ifdef HAS_SCALEARGBROWDOWNEVEN_HVX
void ScaleARGBRowDownEven_HVX(const uint8_t* src_argb,
                              ptrdiff_t src_stride,
                              int src_stepx,
                              uint8_t* dst_argb,
                              int dst_width) {
  (void)src_stride;
  ptrdiff_t step = (ptrdiff_t)src_stepx * 4;
  for (int i = 0; i < dst_width; ++i) {
    memcpy(dst_argb, src_argb, 4);
    src_argb += step;
    dst_argb += 4;
  }
}
#endif  // HAS_SCALEARGBROWDOWNEVEN_HVX

static __inline HVX_Vector BoxAvg4Vecs_u8_HVX(HVX_Vector a0,
                                              HVX_Vector a1,
                                              HVX_Vector b0,
                                              HVX_Vector b1,
                                              HVX_Vector vtwo) {
  HVX_VectorPair pa0 = Q6_Wuh_vunpack_Vub(a0);
  HVX_VectorPair pa1 = Q6_Wuh_vunpack_Vub(a1);
  HVX_VectorPair pb0 = Q6_Wuh_vunpack_Vub(b0);
  HVX_VectorPair pb1 = Q6_Wuh_vunpack_Vub(b1);
  HVX_Vector sum_lo =
      Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(Q6_V_lo_W(pa0), Q6_V_lo_W(pa1)),
                      Q6_Vh_vadd_VhVh(Q6_V_lo_W(pb0), Q6_V_lo_W(pb1)));
  HVX_Vector sum_hi =
      Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(Q6_V_hi_W(pa0), Q6_V_hi_W(pa1)),
                      Q6_Vh_vadd_VhVh(Q6_V_hi_W(pb0), Q6_V_hi_W(pb1)));
  sum_lo = Q6_Vh_vasr_VhR(Q6_Vh_vadd_VhVh(sum_lo, vtwo), 2);
  sum_hi = Q6_Vh_vasr_VhR(Q6_Vh_vadd_VhVh(sum_hi, vtwo), 2);
  return Q6_Vub_vpack_VhVh_sat(sum_hi, sum_lo);
}

#ifdef HAS_SCALEARGBROWDOWNEVEN_HVX
void ScaleARGBRowDownEvenBox_HVX(const uint8_t* src_argb,
                                 ptrdiff_t src_stride,
                                 int src_stepx,
                                 uint8_t* dst_argb,
                                 int dst_width) {
  const uint8_t* s0 = src_argb;
  const uint8_t* s1 = src_argb + src_stride;
  ptrdiff_t step = (ptrdiff_t)src_stepx * 4;
  HVX_Vector vtwo = Q6_Vh_vsplat_R(2);
  uint32_t a0_b[32] __attribute__((aligned(128)));
  uint32_t a1_b[32] __attribute__((aligned(128)));
  uint32_t b0_b[32] __attribute__((aligned(128)));
  uint32_t b1_b[32] __attribute__((aligned(128)));
  while (dst_width >= 32) {
    for (int i = 0; i < 32; ++i) {
      memcpy(&a0_b[i], s0, 4);
      memcpy(&a1_b[i], s0 + 4, 4);
      memcpy(&b0_b[i], s1, 4);
      memcpy(&b1_b[i], s1 + 4, 4);
      s0 += step;
      s1 += step;
    }
    vstoreu(dst_argb, BoxAvg4Vecs_u8_HVX(vloada(a0_b), vloada(a1_b),
                                         vloada(b0_b), vloada(b1_b), vtwo));
    dst_argb += 128;
    dst_width -= 32;
  }
  if (dst_width > 0) {
    for (int i = 0; i < dst_width; ++i) {
      memcpy(&a0_b[i], s0, 4);
      memcpy(&a1_b[i], s0 + 4, 4);
      memcpy(&b0_b[i], s1, 4);
      memcpy(&b1_b[i], s1 + 4, 4);
      s0 += step;
      s1 += step;
    }
    size_t rem_bytes = (size_t)(32 - dst_width) * sizeof(uint32_t);
    memset(a0_b + dst_width, 0, rem_bytes);
    memset(a1_b + dst_width, 0, rem_bytes);
    memset(b0_b + dst_width, 0, rem_bytes);
    memset(b1_b + dst_width, 0, rem_bytes);
    vstoreu_partial(dst_argb,
                    BoxAvg4Vecs_u8_HVX(vloada(a0_b), vloada(a1_b), vloada(b0_b),
                                       vloada(b1_b), vtwo),
                    dst_width * 4);
  }
}
#endif  // HAS_SCALEARGBROWDOWNEVEN_HVX

#ifdef HAS_SCALEARGBCOLS_HVX
void ScaleARGBCols_HVX(uint8_t* dst_argb,
                       const uint8_t* src_argb,
                       int dst_width,
                       int x,
                       int dx) {
  const uint32_t udx = (uint32_t)dx;
  for (int i = 0; i < dst_width; ++i) {
    memcpy(dst_argb, src_argb + (ptrdiff_t)(x >> 16) * 4, 4);
    x = (int)((uint32_t)x + udx);
    dst_argb += 4;
  }
}
#endif  // HAS_SCALEARGBCOLS_HVX

#ifdef HAS_SCALEARGBCOLSUP2_HVX
void ScaleARGBColsUp2_HVX(uint8_t* dst_argb,
                          const uint8_t* src_argb,
                          int dst_width,
                          int x,
                          int dx) {
  (void)x;
  (void)dx;
  int pairs = dst_width >> 1;
  while (pairs >= 32) {
    HVX_Vector v = vloadu(src_argb);
    HVX_VectorPair out = Q6_W_vshuff_VVR(v, v, -4);
    vstoreu(dst_argb, Q6_V_lo_W(out));
    vstoreu(dst_argb + 128, Q6_V_hi_W(out));
    src_argb += 128;
    dst_argb += 256;
    pairs -= 32;
  }
  if (pairs > 0) {
    HVX_Vector v = vloadu_partial_zero(src_argb, pairs * 4);
    StorePairTail_HVX(dst_argb, Q6_W_vshuff_VVR(v, v, -4), pairs * 8);
    src_argb += pairs * 4;
    dst_argb += pairs * 8;
  }
  if (dst_width & 1) {
    memcpy(dst_argb, src_argb, 4);
  }
}
#endif  // HAS_SCALEARGBCOLSUP2_HVX

#ifdef HAS_SCALEUVROWDOWNEVEN_HVX
void ScaleUVRowDownEven_HVX(const uint8_t* src_uv,
                            ptrdiff_t src_stride,
                            int src_stepx,
                            uint8_t* dst_uv,
                            int dst_width) {
  (void)src_stride;
  ptrdiff_t step = (ptrdiff_t)src_stepx * 2;
  for (int i = 0; i < dst_width; ++i) {
    memcpy(dst_uv, src_uv, 2);
    src_uv += step;
    dst_uv += 2;
  }
}
#endif  // HAS_SCALEUVROWDOWNEVEN_HVX

#ifdef HAS_SCALEUVROWDOWNEVENBOX_HVX
void ScaleUVRowDownEvenBox_HVX(const uint8_t* src_uv,
                               ptrdiff_t src_stride,
                               int src_stepx,
                               uint8_t* dst_uv,
                               int dst_width) {
  const uint8_t* s0 = src_uv;
  const uint8_t* s1 = src_uv + src_stride;
  ptrdiff_t step = (ptrdiff_t)src_stepx * 2;
  HVX_Vector vtwo = Q6_Vh_vsplat_R(2);
  uint16_t a0_b[64] __attribute__((aligned(128)));
  uint16_t a1_b[64] __attribute__((aligned(128)));
  uint16_t b0_b[64] __attribute__((aligned(128)));
  uint16_t b1_b[64] __attribute__((aligned(128)));
  while (dst_width >= 64) {
    for (int i = 0; i < 64; ++i) {
      memcpy(&a0_b[i], s0, 2);
      memcpy(&a1_b[i], s0 + 2, 2);
      memcpy(&b0_b[i], s1, 2);
      memcpy(&b1_b[i], s1 + 2, 2);
      s0 += step;
      s1 += step;
    }
    vstoreu(dst_uv, BoxAvg4Vecs_u8_HVX(vloada(a0_b), vloada(a1_b), vloada(b0_b),
                                       vloada(b1_b), vtwo));
    dst_uv += 128;
    dst_width -= 64;
  }
  if (dst_width > 0) {
    for (int i = 0; i < dst_width; ++i) {
      memcpy(&a0_b[i], s0, 2);
      memcpy(&a1_b[i], s0 + 2, 2);
      memcpy(&b0_b[i], s1, 2);
      memcpy(&b1_b[i], s1 + 2, 2);
      s0 += step;
      s1 += step;
    }
    size_t rem_bytes = (size_t)(64 - dst_width) * sizeof(uint16_t);
    memset(a0_b + dst_width, 0, rem_bytes);
    memset(a1_b + dst_width, 0, rem_bytes);
    memset(b0_b + dst_width, 0, rem_bytes);
    memset(b1_b + dst_width, 0, rem_bytes);
    vstoreu_partial(dst_uv,
                    BoxAvg4Vecs_u8_HVX(vloada(a0_b), vloada(a1_b), vloada(b0_b),
                                       vloada(b1_b), vtwo),
                    dst_width * 2);
  }
}
#endif  // HAS_SCALEUVROWDOWNEVENBOX_HVX

#ifdef HAS_SCALEUVROWDOWNEVENBOX_16_HVX
static __inline HVX_Vector BoxAvg4Vecs_u16_HVX(HVX_Vector a0,
                                               HVX_Vector a1,
                                               HVX_Vector b0,
                                               HVX_Vector b1,
                                               HVX_Vector vtwo) {
  HVX_VectorPair s01 = Q6_Ww_vadd_VuhVuh(a0, a1);
  HVX_VectorPair s23 = Q6_Ww_vadd_VuhVuh(b0, b1);
  HVX_Vector lo = Q6_Vuw_vlsr_VuwR(
      Q6_Vw_vadd_VwVw(Q6_Vw_vadd_VwVw(Q6_V_lo_W(s01), Q6_V_lo_W(s23)), vtwo),
      2);
  HVX_Vector hi = Q6_Vuw_vlsr_VuwR(
      Q6_Vw_vadd_VwVw(Q6_Vw_vadd_VwVw(Q6_V_hi_W(s01), Q6_V_hi_W(s23)), vtwo),
      2);
  return Q6_Vh_vshuffe_VhVh(hi, lo);
}

void ScaleUVRowDownEvenBox_16_HVX(const uint16_t* src_uv,
                                  ptrdiff_t src_stride,
                                  int src_stepx,
                                  uint16_t* dst_uv,
                                  int dst_width) {
  const uint16_t* s0 = src_uv;
  const uint16_t* s1 = src_uv + src_stride;
  ptrdiff_t step = (ptrdiff_t)src_stepx * 2;
  HVX_Vector vtwo = Q6_V_vsplat_R(2);
  if (src_stepx == 2) {
    while (dst_width >= 32) {
      HVX_VectorPair d0 = Q6_W_vdeal_VVR(vloadu(s0 + 64), vloadu(s0), -4);
      HVX_VectorPair d1 = Q6_W_vdeal_VVR(vloadu(s1 + 64), vloadu(s1), -4);
      vstoreu(dst_uv, BoxAvg4Vecs_u16_HVX(Q6_V_lo_W(d0), Q6_V_hi_W(d0),
                                          Q6_V_lo_W(d1), Q6_V_hi_W(d1), vtwo));
      s0 += 128;
      s1 += 128;
      dst_uv += 64;
      dst_width -= 32;
    }
  } else if (src_stepx == 4) {
    // Require dst_width > 32 so 512-byte Load4Deinterleave_HVX never reads past
    // the last 2 accessed UV16 pixels (124..125) on the final chunk.
    while (dst_width > 32) {
      HVX_Vector c0[4], c1[4];
      Load4Deinterleave_HVX(s0, -4, c0);
      Load4Deinterleave_HVX(s1, -4, c1);
      vstoreu(dst_uv, BoxAvg4Vecs_u16_HVX(c0[0], c0[1], c1[0], c1[1], vtwo));
      s0 += 256;
      s1 += 256;
      dst_uv += 64;
      dst_width -= 32;
    }
  }
  uint32_t a0_b[32] __attribute__((aligned(128)));
  uint32_t a1_b[32] __attribute__((aligned(128)));
  uint32_t b0_b[32] __attribute__((aligned(128)));
  uint32_t b1_b[32] __attribute__((aligned(128)));
  while (dst_width >= 32) {
    for (int i = 0; i < 32; ++i) {
      memcpy(&a0_b[i], s0, 4);
      memcpy(&a1_b[i], s0 + 2, 4);
      memcpy(&b0_b[i], s1, 4);
      memcpy(&b1_b[i], s1 + 2, 4);
      s0 += step;
      s1 += step;
    }
    vstoreu(dst_uv, BoxAvg4Vecs_u16_HVX(vloada(a0_b), vloada(a1_b),
                                        vloada(b0_b), vloada(b1_b), vtwo));
    dst_uv += 64;
    dst_width -= 32;
  }
  if (dst_width > 0) {
    for (int i = 0; i < dst_width; ++i) {
      memcpy(&a0_b[i], s0, 4);
      memcpy(&a1_b[i], s0 + 2, 4);
      memcpy(&b0_b[i], s1, 4);
      memcpy(&b1_b[i], s1 + 2, 4);
      s0 += step;
      s1 += step;
    }
    size_t rem_bytes = (size_t)(32 - dst_width) * sizeof(uint32_t);
    memset(a0_b + dst_width, 0, rem_bytes);
    memset(a1_b + dst_width, 0, rem_bytes);
    memset(b0_b + dst_width, 0, rem_bytes);
    memset(b1_b + dst_width, 0, rem_bytes);
    vstoreu_partial(dst_uv,
                    BoxAvg4Vecs_u16_HVX(vloada(a0_b), vloada(a1_b),
                                        vloada(b0_b), vloada(b1_b), vtwo),
                    dst_width * 4);
  }
}
#endif  // HAS_SCALEUVROWDOWNEVENBOX_16_HVX

static __inline uint32_t SumU32_HVX(const uint32_t* p, int n) {
  uint32_t total = 0;
  if (n >= 32) {
    HVX_Vector acc = Q6_V_vzero();
    while (n >= 32) {
      acc = Q6_Vw_vadd_VwVw(acc, vloadu(p));
      p += 32;
      n -= 32;
    }
    uint32_t lanes[32] __attribute__((aligned(128)));
    vstoreu(lanes, acc);
    for (int i = 0; i < 32; ++i) {
      total += lanes[i];
    }
  }
  for (int i = 0; i < n; ++i) {
    total += p[i];
  }
  return total;
}

#ifdef HAS_SCALEADDCOLS3_HVX
// vrdelta control vectors to compact 3 vectors of 3-column 16-bit sums into 1
// vector of 64 uint16_t:
// kAddCols3P0 routes halfwords 0, 3, ..., 63 -> 0..21 (bytes 0..43)
static const uint8_t kAddCols3P0[128] __attribute__((aligned(128))) = {
    0x00, 0x00, 0x04, 0x04, 0x08, 0x08, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10,
    0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x44, 0x44,
    0x40, 0x40, 0x44, 0x44, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40,
    0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x08, 0x08, 0x04, 0x04,
    0x00, 0x00, 0x04, 0x04, 0x08, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x04,
    0x00, 0x00, 0x04, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x08, 0x08, 0x04, 0x04,
    0x00, 0x00, 0x04, 0x04, 0x08, 0x08, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x04,
    0x00, 0x00, 0x04, 0x04, 0x00, 0x00, 0x00, 0x00,
};
// kAddCols3P1 routes halfwords 2, 5, ..., 62 -> 22..42 (bytes 44..85)
static const uint8_t kAddCols3P1[128] __attribute__((aligned(128))) = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x08, 0x08, 0x04, 0x04, 0x00, 0x00, 0x04, 0x04, 0x08, 0x08, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x04, 0x04, 0x00, 0x00, 0x04, 0x04, 0x20, 0x20, 0x20, 0x20,
    0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10,
    0x08, 0x08, 0x04, 0x04, 0x00, 0x00, 0x04, 0x04, 0x08, 0x08, 0x10, 0x10,
    0x10, 0x10, 0x10, 0x10, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20,
    0x20, 0x20, 0x04, 0x04, 0x00, 0x00, 0x04, 0x04, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x08, 0x08, 0x04, 0x04, 0x00, 0x00, 0x04, 0x04, 0x08, 0x08, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
// kAddCols3P2 routes halfwords 1, 4, ..., 61 -> 43..63 (bytes 86..127)
static const uint8_t kAddCols3P2[128] __attribute__((aligned(128))) = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x04, 0x00, 0x00, 0x04, 0x04,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x10,
    0x10, 0x10, 0x10, 0x10, 0x08, 0x08, 0x04, 0x04, 0x00, 0x00, 0x04, 0x04,
    0x08, 0x08, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x04, 0x00, 0x00, 0x04, 0x04,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x08, 0x08, 0x04, 0x04, 0x00, 0x00, 0x04, 0x04,
    0x08, 0x08, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40,
    0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x44, 0x44, 0x40, 0x40, 0x44, 0x44,
    0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x10, 0x10,
    0x10, 0x10, 0x10, 0x10, 0x08, 0x08, 0x04, 0x04,
};

void ScaleAddCols3_HVX(int dst_width,
                       int scaleval,
                       const uint16_t* src_ptr,
                       uint8_t* dst_ptr) {
  const HVX_Vector p0 = vloada(kAddCols3P0);
  const HVX_Vector p1 = vloada(kAddCols3P1);
  const HVX_Vector p2 = vloada(kAddCols3P2);
  const HVX_VectorPred q44 = Q6_Q_vsetq_R(44);
  const HVX_VectorPred q86 = Q6_Q_vsetq_R(86);
  const uint32_t scale_splat =
      ((uint32_t)(uint16_t)scaleval << 16) | (uint16_t)scaleval;
  while (dst_width >= 64) {
    HVX_Vector v0 = vloadu(src_ptr);
    HVX_Vector v1 = vloadu(src_ptr + 64);
    HVX_Vector v2 = vloadu(src_ptr + 128);
    HVX_Vector s0 =
        Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(v0, Q6_V_valign_VVR(v1, v0, 2)),
                        Q6_V_valign_VVR(v1, v0, 4));
    HVX_Vector s1 =
        Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(v1, Q6_V_valign_VVR(v2, v1, 2)),
                        Q6_V_valign_VVR(v2, v1, 4));
    HVX_Vector s2 =
        Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(v2, Q6_V_valign_VVR(v2, v2, 2)),
                        Q6_V_valign_VVR(v2, v2, 4));
    HVX_Vector sum = Q6_V_vmux_QVV(
        q44, Q6_V_vrdelta_VV(s0, p0),
        Q6_V_vmux_QVV(q86, Q6_V_vrdelta_VV(s1, p1), Q6_V_vrdelta_VV(s2, p2)));
    HVX_VectorPair prod = Q6_Wuw_vmpy_VuhRuh(sum, scale_splat);
    HVX_Vector scaled = Q6_Vh_vshuffo_VhVh(Q6_V_hi_W(prod), Q6_V_lo_W(prod));
    vstoreu_partial(dst_ptr, Q6_Vb_vpacke_VhVh(scaled, scaled), 64);
    src_ptr += 192;
    dst_ptr += 64;
    dst_width -= 64;
  }
  if (dst_width > 0) {
    int src_bytes = dst_width * 6;
    HVX_Vector v0 =
        vloadu_partial_zero(src_ptr, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector v1 =
        src_bytes > 128
            ? vloadu_partial_zero((const uint8_t*)src_ptr + 128,
                                  src_bytes > 256 ? 128 : src_bytes - 128)
            : Q6_V_vzero();
    HVX_Vector v2 = src_bytes > 256
                        ? vloadu_partial_zero((const uint8_t*)src_ptr + 256,
                                              src_bytes - 256)
                        : Q6_V_vzero();
    HVX_Vector s0 =
        Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(v0, Q6_V_valign_VVR(v1, v0, 2)),
                        Q6_V_valign_VVR(v1, v0, 4));
    HVX_Vector s1 =
        Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(v1, Q6_V_valign_VVR(v2, v1, 2)),
                        Q6_V_valign_VVR(v2, v1, 4));
    HVX_Vector s2 =
        Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(v2, Q6_V_valign_VVR(v2, v2, 2)),
                        Q6_V_valign_VVR(v2, v2, 4));
    HVX_Vector sum = Q6_V_vmux_QVV(
        q44, Q6_V_vrdelta_VV(s0, p0),
        Q6_V_vmux_QVV(q86, Q6_V_vrdelta_VV(s1, p1), Q6_V_vrdelta_VV(s2, p2)));
    HVX_VectorPair prod = Q6_Wuw_vmpy_VuhRuh(sum, scale_splat);
    HVX_Vector scaled = Q6_Vh_vshuffo_VhVh(Q6_V_hi_W(prod), Q6_V_lo_W(prod));
    vstoreu_partial(dst_ptr, Q6_Vb_vpacke_VhVh(scaled, scaled), dst_width);
  }
}
#endif  // HAS_SCALEADDCOLS3_HVX

#if defined(HAS_SCALEADDCOLS4_HVX) || defined(HAS_SCALEADDCOLS1_HVX)
static __inline HVX_Vector PairSumU16_HVX(HVX_Vector lo, HVX_Vector hi) {
  return Q6_Vh_vadd_VhVh(Q6_Vh_vpacke_VwVw(hi, lo), Q6_Vh_vpacko_VwVw(hi, lo));
}
#endif

#ifdef HAS_SCALEADDCOLS4_HVX
void ScaleAddCols4_HVX(int dst_width,
                       int scaleval,
                       const uint16_t* src_ptr,
                       uint8_t* dst_ptr) {
  const uint32_t scale_splat =
      ((uint32_t)(uint16_t)scaleval << 16) | (uint16_t)scaleval;
  while (dst_width >= 64) {
    HVX_Vector p01 = PairSumU16_HVX(vloadu(src_ptr), vloadu(src_ptr + 64));
    HVX_Vector p23 =
        PairSumU16_HVX(vloadu(src_ptr + 128), vloadu(src_ptr + 192));
    HVX_Vector sum = PairSumU16_HVX(p01, p23);
    HVX_VectorPair prod = Q6_Wuw_vmpy_VuhRuh(sum, scale_splat);
    HVX_Vector scaled = Q6_Vh_vshuffo_VhVh(Q6_V_hi_W(prod), Q6_V_lo_W(prod));
    vstoreu_partial(dst_ptr, Q6_Vb_vpacke_VhVh(scaled, scaled), 64);
    src_ptr += 256;
    dst_ptr += 64;
    dst_width -= 64;
  }
  if (dst_width > 0) {
    int sb = dst_width * 8;
    const uint8_t* sp = (const uint8_t*)src_ptr;
    HVX_Vector v0 = vloadu_partial_zero(sp, sb > 128 ? 128 : sb);
    HVX_Vector v1 =
        sb > 128 ? vloadu_partial_zero(sp + 128, sb > 256 ? 128 : sb - 128)
                 : Q6_V_vzero();
    HVX_Vector v2 =
        sb > 256 ? vloadu_partial_zero(sp + 256, sb > 384 ? 128 : sb - 256)
                 : Q6_V_vzero();
    HVX_Vector v3 =
        sb > 384 ? vloadu_partial_zero(sp + 384, sb - 384) : Q6_V_vzero();
    HVX_Vector sum =
        PairSumU16_HVX(PairSumU16_HVX(v0, v1), PairSumU16_HVX(v2, v3));
    HVX_VectorPair prod = Q6_Wuw_vmpy_VuhRuh(sum, scale_splat);
    HVX_Vector scaled = Q6_Vh_vshuffo_VhVh(Q6_V_hi_W(prod), Q6_V_lo_W(prod));
    vstoreu_partial(dst_ptr, Q6_Vb_vpacke_VhVh(scaled, scaled), dst_width);
  }
}
#endif  // HAS_SCALEADDCOLS4_HVX

#if defined(HAS_SCALEADDCOLS1_HVX) || defined(HAS_SCALEADDCOLS2_HVX)
// Streaming 16-bit inclusive prefix sum and vlut32 gather for 1..64 boxes.
// Caller guarantees each box sum <= 65280 (< 65536), so mod-2^16 subtraction
// recovers exact box sums even when the running prefix sum wraps, and
// total_src <= 32768 so decremented uint16_t vrel offsets never wrap back < 64.
static __inline HVX_Vector PrefixGatherBoxSums_HVX(const uint16_t* src_base,
                                                   int total_src,
                                                   HVX_Vector v_end_rel) {
  const HVX_Vector zero = Q6_V_vzero();
  const HVX_Vector v64 = Q6_Vh_vsplat_R(64);
  const HVX_Vector v0x0100 = Q6_Vh_vsplat_R(0x0100);
  const HVX_Vector v_ff = Q6_V_vsplat_R(-1);
  const HVX_Vector v_last = Q6_Vh_vsplat_R(0x7f7e);
  HVX_Vector sum_inc = zero;
  HVX_Vector carry = zero;
  HVX_Vector vrel = v_end_rel;
  for (int off = 0; off < total_src; off += 64) {
    int n = total_src - off;
    HVX_Vector v = (n >= 64) ? vloadu(src_base + off)
                             : vloadu_partial_zero(src_base + off, n * 2);
    v = Q6_Vh_vadd_VhVh(v, Q6_V_vlalign_VVR(v, zero, 2));
    v = Q6_Vh_vadd_VhVh(v, Q6_V_vlalign_VVR(v, zero, 4));
    v = Q6_Vh_vadd_VhVh(v, Q6_V_vlalign_VVR(v, zero, 8));
    v = Q6_Vh_vadd_VhVh(v, Q6_V_vlalign_VVR(v, zero, 16));
    v = Q6_Vh_vadd_VhVh(v, Q6_V_vlalign_VVR(v, zero, 32));
    v = Q6_Vh_vadd_VhVh(v, Q6_V_vlalign_VVR(v, zero, 64));
    HVX_Vector pv = Q6_Vh_vadd_VhVh(v, carry);

    HVX_Vector vb2 = Q6_Vh_vasl_VhR(vrel, 1);
    HVX_Vector vidx =
        Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(vb2, Q6_Vh_vasl_VhR(vb2, 8)), v0x0100);
    vidx = Q6_V_vmux_QVV(Q6_Q_vcmp_gt_VuhVuh(v64, vrel), vidx, v_ff);
    HVX_Vector tbl = Q6_Vb_vshuff_Vb(pv);
    carry = Q6_Vb_vlut32_VbVbI(v_last, tbl, 3);
    sum_inc = Q6_Vb_vlut32or_VbVbVbI(sum_inc, vidx, tbl, 0);
    sum_inc = Q6_Vb_vlut32or_VbVbVbI(sum_inc, vidx, tbl, 1);
    sum_inc = Q6_Vb_vlut32or_VbVbVbI(sum_inc, vidx, tbl, 2);
    sum_inc = Q6_Vb_vlut32or_VbVbVbI(sum_inc, vidx, tbl, 3);
    vrel = Q6_Vh_vsub_VhVh(vrel, v64);
  }
  return Q6_Vh_vsub_VhVh(sum_inc, Q6_V_vlalign_VVR(sum_inc, zero, 2));
}

static __inline uint32_t SumU16_HVX(const uint16_t* p, int n) {
  HVX_Vector acc = Q6_V_vzero();
  while (n >= 64) {
    acc = Q6_Vh_vadd_VhVh(acc, vloadu(p));
    p += 64;
    n -= 64;
  }
  if (n > 0) {
    acc = Q6_Vh_vadd_VhVh(acc, vloadu_partial_zero(p, n * 2));
  }
  acc = Q6_Vh_vadd_VhVh(acc, Q6_V_valign_VVR(acc, acc, 64));
  acc = Q6_Vh_vadd_VhVh(acc, Q6_V_valign_VVR(acc, acc, 32));
  acc = Q6_Vh_vadd_VhVh(acc, Q6_V_valign_VVR(acc, acc, 16));
  acc = Q6_Vh_vadd_VhVh(acc, Q6_V_valign_VVR(acc, acc, 8));
  acc = Q6_Vh_vadd_VhVh(acc, Q6_V_valign_VVR(acc, acc, 4));
  acc = Q6_Vh_vadd_VhVh(acc, Q6_V_valign_VVR(acc, acc, 2));
  return (uint32_t)Q6_R_vextract_VR(acc, 0) & 0xffffu;
}
#endif

#ifdef HAS_SCALEADDCOLS1_HVX
void ScaleAddCols1_HVX(int dst_width,
                       int boxheight,
                       int x,
                       int dx,
                       const uint16_t* src_ptr,
                       uint8_t* dst_ptr) {
  if (dst_width <= 0) {
    return;
  }
  const int bw = dx >> 16;
  const int scaleval = (int)(65536u / (uint32_t)(bw * boxheight));
  const uint16_t* s = src_ptr + (x >> 16);
#ifdef HAS_SCALEADDCOLS3_HVX
  if (bw == 3) {
    ScaleAddCols3_HVX(dst_width, scaleval, s, dst_ptr);
    return;
  }
#endif
#ifdef HAS_SCALEADDCOLS4_HVX
  if (bw == 4) {
    ScaleAddCols4_HVX(dst_width, scaleval, s, dst_ptr);
    return;
  }
#endif
  const uint32_t scale_splat =
      ((uint32_t)(uint16_t)scaleval << 16) | (uint16_t)scaleval;
  if (bw == 8) {
    const HVX_Vector zero = Q6_V_vzero();
    while (dst_width >= 32) {
      HVX_Vector p01 = PairSumU16_HVX(vloadu(s), vloadu(s + 64));
      HVX_Vector p23 = PairSumU16_HVX(vloadu(s + 128), vloadu(s + 192));
      HVX_Vector q = PairSumU16_HVX(p01, p23);
      HVX_Vector sum = PairSumU16_HVX(q, zero);
      HVX_VectorPair prod = Q6_Wuw_vmpy_VuhRuh(sum, scale_splat);
      HVX_Vector scaled = Q6_Vh_vshuffo_VhVh(Q6_V_hi_W(prod), Q6_V_lo_W(prod));
      vstoreu_partial(dst_ptr, Q6_Vb_vpacke_VhVh(scaled, scaled), 32);
      s += 256;
      dst_ptr += 32;
      dst_width -= 32;
    }
    if (dst_width > 0) {
      int sb = dst_width * 16;
      const uint8_t* sp = (const uint8_t*)s;
      HVX_Vector v0 = vloadu_partial_zero(sp, sb > 128 ? 128 : sb);
      HVX_Vector v1 =
          sb > 128 ? vloadu_partial_zero(sp + 128, sb > 256 ? 128 : sb - 128)
                   : zero;
      HVX_Vector v2 =
          sb > 256 ? vloadu_partial_zero(sp + 256, sb > 384 ? 128 : sb - 256)
                   : zero;
      HVX_Vector v3 = sb > 384 ? vloadu_partial_zero(sp + 384, sb - 384) : zero;
      HVX_Vector q =
          PairSumU16_HVX(PairSumU16_HVX(v0, v1), PairSumU16_HVX(v2, v3));
      HVX_Vector sum = PairSumU16_HVX(q, zero);
      HVX_VectorPair prod = Q6_Wuw_vmpy_VuhRuh(sum, scale_splat);
      HVX_Vector scaled = Q6_Vh_vshuffo_VhVh(Q6_V_hi_W(prod), Q6_V_lo_W(prod));
      vstoreu_partial(dst_ptr, Q6_Vb_vpacke_VhVh(scaled, scaled), dst_width);
    }
    return;
  }
  if (bw <= 128) {
    uint16_t end_init[64] __attribute__((aligned(128)));
    for (int i = 0; i < 64; ++i) {
      end_init[i] = (uint16_t)((i + 1) * bw - 1);
    }
    const HVX_Vector v_end_rel = vloada(end_init);
    while (dst_width > 0) {
      int w = dst_width >= 64 ? 64 : dst_width;
      HVX_Vector sum = PrefixGatherBoxSums_HVX(s, w * bw, v_end_rel);
      HVX_VectorPair prod = Q6_Wuw_vmpy_VuhRuh(sum, scale_splat);
      HVX_Vector scaled = Q6_Vh_vshuffo_VhVh(Q6_V_hi_W(prod), Q6_V_lo_W(prod));
      vstoreu_partial(dst_ptr, Q6_Vb_vpacke_VhVh(scaled, scaled), w);
      s += (ptrdiff_t)w * bw;
      dst_ptr += w;
      dst_width -= w;
    }
    return;
  }
  for (int i = 0; i < dst_width; ++i) {
    uint32_t total = SumU16_HVX(s, bw);
    *dst_ptr++ = (uint8_t)((total * (uint32_t)scaleval) >> 16);
    s += bw;
  }
}
#endif  // HAS_SCALEADDCOLS1_HVX

#ifdef HAS_SCALEADDCOLS2_HVX
void ScaleAddCols2_HVX(int dst_width,
                       int boxheight,
                       int x,
                       int dx,
                       const uint16_t* src_ptr,
                       uint8_t* dst_ptr) {
  if (dst_width <= 0) {
    return;
  }
  const int minbw = dx >> 16;
  const uint32_t sc0 = 65536u / (uint32_t)(minbw * boxheight);
  const uint32_t sc1 = 65536u / (uint32_t)((minbw + 1) * boxheight);
  uint32_t ux = (uint32_t)x;
  const uint32_t udx = (uint32_t)dx;
  if (minbw <= 128) {
    uint32_t e0_init[32] __attribute__((aligned(128)));
    uint32_t e1_init[32] __attribute__((aligned(128)));
    for (int i = 0; i < 32; ++i) {
      e0_init[i] = ux + (uint32_t)(i + 1) * udx;
      e1_init[i] = ux + (uint32_t)(i + 33) * udx;
    }
    HVX_Vector ve0 = vloada(e0_init);
    HVX_Vector ve1 = vloada(e1_init);
    const HVX_Vector v_dx64 = Q6_V_vsplat_R((int32_t)(64u * udx));
    const HVX_Vector v_one = Q6_Vh_vsplat_R(1);
    const HVX_Vector v_neg1 = Q6_Vh_vsplat_R(-1);
    const HVX_Vector v_minbw = Q6_Vh_vsplat_R((int16_t)minbw);
    const HVX_Vector v_sc0 = Q6_Vh_vsplat_R((int16_t)sc0);
    const HVX_Vector v_sc1 = Q6_Vh_vsplat_R((int16_t)sc1);
    while (dst_width > 0) {
      int w = dst_width >= 64 ? 64 : dst_width;
      const int base = (int)(ux >> 16);
      const int end_excl = (int)(((uint64_t)ux + (uint64_t)w * udx) >> 16);
      const HVX_Vector v_base = Q6_Vh_vsplat_R((int16_t)base);
      const HVX_Vector v_end_ix = Q6_Vh_vpacko_VwVw(ve1, ve0);
      const HVX_Vector v_end_rel =
          Q6_Vh_vsub_VhVh(Q6_Vh_vsub_VhVh(v_end_ix, v_base), v_one);
      HVX_Vector sum =
          PrefixGatherBoxSums_HVX(src_ptr + base, end_excl - base, v_end_rel);
      HVX_Vector vbw =
          Q6_Vh_vsub_VhVh(v_end_rel, Q6_V_vlalign_VVR(v_end_rel, v_neg1, 2));
      HVX_Vector vscale =
          Q6_V_vmux_QVV(Q6_Q_vcmp_eq_VhVh(vbw, v_minbw), v_sc0, v_sc1);
      HVX_VectorPair prod = Q6_Wuw_vmpy_VuhVuh(sum, vscale);
      HVX_Vector scaled = Q6_Vh_vshuffo_VhVh(Q6_V_hi_W(prod), Q6_V_lo_W(prod));
      vstoreu_partial(dst_ptr, Q6_Vb_vpacke_VhVh(scaled, scaled), w);
      ve0 = Q6_Vw_vadd_VwVw(ve0, v_dx64);
      ve1 = Q6_Vw_vadd_VwVw(ve1, v_dx64);
      ux += (uint32_t)w * udx;
      dst_ptr += w;
      dst_width -= w;
    }
    return;
  }
  for (int i = 0; i < dst_width; ++i) {
    int ix = (int)(ux >> 16);
    ux += udx;
    int bw = (int)(ux >> 16) - ix;
    uint32_t sc = (bw == minbw) ? sc0 : sc1;
    uint32_t total = SumU16_HVX(src_ptr + ix, bw);
    *dst_ptr++ = (uint8_t)((total * sc) >> 16);
  }
}
#endif  // HAS_SCALEADDCOLS2_HVX

#ifdef HAS_SCALEADDCOLS1_16_HVX
void ScaleAddCols1_16_HVX(int dst_width,
                          int boxheight,
                          int x,
                          int dx,
                          const uint32_t* src_ptr,
                          uint16_t* dst_ptr) {
  int boxwidth = (dx >> 16) < 1 ? 1 : (dx >> 16);
  uint32_t scaleval = 65536u / (uint32_t)(boxwidth * boxheight);
  const uint32_t* s = src_ptr + (x >> 16);
  if (scaleval == 65536u) {
    while (dst_width >= 64) {
      vstoreu(dst_ptr, Q6_Vh_vpacke_VwVw(vloadu(s + 32), vloadu(s)));
      s += 64;
      dst_ptr += 64;
      dst_width -= 64;
    }
    for (int i = 0; i < dst_width; ++i) {
      dst_ptr[i] = (uint16_t)s[i];
    }
    return;
  }
  HVX_Vector v_scale = Q6_Vh_vsplat_R((int16_t)scaleval);
  uint32_t sums0[32] __attribute__((aligned(128)));
  uint32_t sums1[32] __attribute__((aligned(128)));
  while (dst_width >= 64) {
    for (int i = 0; i < 32; ++i) {
      sums0[i] = SumU32_HVX(s, boxwidth);
      s += boxwidth;
    }
    for (int i = 0; i < 32; ++i) {
      sums1[i] = SumU32_HVX(s, boxwidth);
      s += boxwidth;
    }
    vstoreu(dst_ptr, MulHi32ToU16_HVX(vloada(sums0), vloada(sums1), v_scale));
    dst_ptr += 64;
    dst_width -= 64;
  }
  for (int i = 0; i < dst_width; ++i) {
    dst_ptr[i] = (uint16_t)((SumU32_HVX(s, boxwidth) * scaleval) >> 16);
    s += boxwidth;
  }
}
#endif  // HAS_SCALEADDCOLS1_16_HVX

#ifdef HAS_SCALEADDCOLS2_16_HVX
void ScaleAddCols2_16_HVX(int dst_width,
                          int boxheight,
                          int x,
                          int dx,
                          const uint32_t* src_ptr,
                          uint16_t* dst_ptr) {
  int minboxwidth = dx >> 16;
  int w0_bw = minboxwidth < 1 ? 1 : minboxwidth;
  int w1_bw = (minboxwidth + 1) < 1 ? 1 : (minboxwidth + 1);
  uint32_t scaletbl[2];
  scaletbl[0] = 65536u / (uint32_t)(w0_bw * boxheight);
  scaletbl[1] = 65536u / (uint32_t)(w1_bw * boxheight);
  if (scaletbl[0] == 65536u || scaletbl[1] == 65536u) {
    for (int i = 0; i < dst_width; ++i) {
      int ix = x >> 16;
      x += dx;
      int bw = (x >> 16) - ix;
      bw = bw < 1 ? 1 : bw;
      dst_ptr[i] = (uint16_t)((SumU32_HVX(src_ptr + ix, bw) *
                               scaletbl[bw - minboxwidth]) >>
                              16);
    }
    return;
  }
  uint32_t sums0[32] __attribute__((aligned(128)));
  uint32_t sums1[32] __attribute__((aligned(128)));
  uint32_t sc0[32] __attribute__((aligned(128)));
  uint32_t sc1[32] __attribute__((aligned(128)));
  while (dst_width >= 64) {
    for (int i = 0; i < 32; ++i) {
      int ix = x >> 16;
      x += dx;
      int bw = (x >> 16) - ix;
      bw = bw < 1 ? 1 : bw;
      sums0[i] = SumU32_HVX(src_ptr + ix, bw);
      sc0[i] = scaletbl[bw - minboxwidth];
    }
    for (int i = 0; i < 32; ++i) {
      int ix = x >> 16;
      x += dx;
      int bw = (x >> 16) - ix;
      bw = bw < 1 ? 1 : bw;
      sums1[i] = SumU32_HVX(src_ptr + ix, bw);
      sc1[i] = scaletbl[bw - minboxwidth];
    }
    HVX_Vector p0 = Q6_Vw_vmpyie_VwVuh(vloada(sums0), vloada(sc0));
    HVX_Vector p1 = Q6_Vw_vmpyie_VwVuh(vloada(sums1), vloada(sc1));
    vstoreu(dst_ptr, Q6_Vh_vpacko_VwVw(p1, p0));
    dst_ptr += 64;
    dst_width -= 64;
  }
  for (int i = 0; i < dst_width; ++i) {
    int ix = x >> 16;
    x += dx;
    int bw = (x >> 16) - ix;
    bw = bw < 1 ? 1 : bw;
    dst_ptr[i] = (uint16_t)((SumU32_HVX(src_ptr + ix, bw) *
                             scaletbl[bw - minboxwidth]) >>
                            16);
  }
}
#endif  // HAS_SCALEADDCOLS2_16_HVX

#ifdef HAS_SCALEUVADDCOLS_HVX
static __inline void SumUV_HVX(const uint16_t* p,
                               int bw,
                               uint32_t* out_u,
                               uint32_t* out_v) {
  uint32_t u = 0;
  uint32_t v = 0;
  int n = bw * 2;
  if (n >= 64) {
    HVX_Vector acc = Q6_V_vzero();
    while (n >= 64) {
      HVX_VectorPair s32 = Q6_Wuw_vunpack_Vuh(vloadu(p));
      acc =
          Q6_Vw_vadd_VwVw(acc, Q6_Vw_vadd_VwVw(Q6_V_lo_W(s32), Q6_V_hi_W(s32)));
      p += 64;
      n -= 64;
    }
    uint32_t lanes[32] __attribute__((aligned(128)));
    vstoreu(lanes, acc);
    for (int i = 0; i < 32; i += 2) {
      u += lanes[i];
      v += lanes[i + 1];
    }
  }
  for (int i = 0; i < n; i += 2) {
    u += p[i];
    v += p[i + 1];
  }
  *out_u = u;
  *out_v = v;
}

void ScaleUVAddCols_HVX(int dst_width,
                        int boxheight,
                        int x,
                        int dx,
                        const uint16_t* src_uv,
                        uint8_t* dst_uv) {
  if (dst_width <= 0) {
    return;
  }
  int minbw = dx >> 16;
  if (boxheight <= 0 || x < 0 || dx <= 0 || minbw < 1) {
    ScaleUVAddCols_C(dst_width, boxheight, x, dx, src_uv, dst_uv);
    return;
  }
  uint32_t scaletbl[2];
  scaletbl[0] = 65536u / (uint32_t)(minbw * boxheight);
  scaletbl[1] = 65536u / (uint32_t)((minbw + 1) * boxheight);
  if (scaletbl[0] == 65536u || scaletbl[1] == 65536u) {
    ScaleUVAddCols_C(dst_width, boxheight, x, dx, src_uv, dst_uv);
    return;
  }
  int64_t x64 = x;
  uint32_t sums0[32] __attribute__((aligned(128)));
  uint32_t sums1[32] __attribute__((aligned(128)));
  uint32_t sc0[32] __attribute__((aligned(128)));
  uint32_t sc1[32] __attribute__((aligned(128)));
  while (dst_width >= 32) {
    for (int i = 0; i < 16; ++i) {
      int ix = (int)(x64 >> 16);
      x64 += dx;
      int bw = (int)(x64 >> 16) - ix;
      uint32_t sc = scaletbl[bw - minbw];
      SumUV_HVX(src_uv + (ptrdiff_t)ix * 2, bw, &sums0[2 * i],
                &sums0[2 * i + 1]);
      sc0[2 * i] = sc;
      sc0[2 * i + 1] = sc;
    }
    for (int i = 0; i < 16; ++i) {
      int ix = (int)(x64 >> 16);
      x64 += dx;
      int bw = (int)(x64 >> 16) - ix;
      uint32_t sc = scaletbl[bw - minbw];
      SumUV_HVX(src_uv + (ptrdiff_t)ix * 2, bw, &sums1[2 * i],
                &sums1[2 * i + 1]);
      sc1[2 * i] = sc;
      sc1[2 * i + 1] = sc;
    }
    HVX_Vector p0 = Q6_Vw_vmpyie_VwVuh(vloada(sums0), vloada(sc0));
    HVX_Vector p1 = Q6_Vw_vmpyie_VwVuh(vloada(sums1), vloada(sc1));
    HVX_Vector h = Q6_Vh_vpacko_VwVw(p1, p0);
    vstoreu_partial(dst_uv, Q6_Vb_vpacke_VhVh(h, h), 64);
    dst_uv += 64;
    dst_width -= 32;
  }
  for (int i = 0; i < dst_width; ++i) {
    int ix = (int)(x64 >> 16);
    x64 += dx;
    int bw = (int)(x64 >> 16) - ix;
    uint32_t sc = scaletbl[bw - minbw];
    uint32_t u, v;
    SumUV_HVX(src_uv + (ptrdiff_t)ix * 2, bw, &u, &v);
    *dst_uv++ = (uint8_t)((u * sc) >> 16);
    *dst_uv++ = (uint8_t)((v * sc) >> 16);
  }
}
#endif  // HAS_SCALEUVADDCOLS_HVX

#ifdef HAS_SCALEUVADDCOLS_16_HVX
static __inline void SumUV_16_HVX(const uint32_t* p,
                                  int bw,
                                  uint32_t* out_u,
                                  uint32_t* out_v) {
  uint32_t u = 0;
  uint32_t v = 0;
  int n = bw * 2;
  if (n >= 32) {
    HVX_Vector acc = Q6_V_vzero();
    while (n >= 32) {
      acc = Q6_Vw_vadd_VwVw(acc, vloadu(p));
      p += 32;
      n -= 32;
    }
    uint32_t lanes[32] __attribute__((aligned(128)));
    vstoreu(lanes, acc);
    for (int i = 0; i < 32; i += 2) {
      u += lanes[i];
      v += lanes[i + 1];
    }
  }
  for (int i = 0; i < n; i += 2) {
    u += p[i];
    v += p[i + 1];
  }
  *out_u = u;
  *out_v = v;
}

void ScaleUVAddCols_16_HVX(int dst_width,
                           int boxheight,
                           int x,
                           int dx,
                           const uint32_t* src_uv,
                           uint16_t* dst_uv) {
  if (dst_width <= 0) {
    return;
  }
  int minbw = dx >> 16;
  if (boxheight <= 0 || x < 0 || dx <= 0 || minbw < 1) {
    ScaleUVAddCols_16_C(dst_width, boxheight, x, dx, src_uv, dst_uv);
    return;
  }
  uint32_t scaletbl[2];
  scaletbl[0] = 65536u / (uint32_t)(minbw * boxheight);
  scaletbl[1] = 65536u / (uint32_t)((minbw + 1) * boxheight);
  if (scaletbl[0] == 65536u || scaletbl[1] == 65536u) {
    ScaleUVAddCols_16_C(dst_width, boxheight, x, dx, src_uv, dst_uv);
    return;
  }
  uint32_t sums0[32] __attribute__((aligned(128)));
  uint32_t sums1[32] __attribute__((aligned(128)));
  if (dx == 0x30000) {
    const uint32_t* s = src_uv + (ptrdiff_t)(x >> 16) * 2;
    uint32_t sc = scaletbl[0];
    HVX_Vector v_scale = Q6_Vh_vsplat_R((int16_t)sc);
    while (dst_width >= 32) {
      for (int i = 0; i < 16; ++i) {
        sums0[2 * i] = s[0] + s[2] + s[4];
        sums0[2 * i + 1] = s[1] + s[3] + s[5];
        s += 6;
      }
      for (int i = 0; i < 16; ++i) {
        sums1[2 * i] = s[0] + s[2] + s[4];
        sums1[2 * i + 1] = s[1] + s[3] + s[5];
        s += 6;
      }
      vstoreu(dst_uv, MulHi32ToU16_HVX(vloada(sums0), vloada(sums1), v_scale));
      dst_uv += 64;
      dst_width -= 32;
    }
    for (int i = 0; i < dst_width; ++i) {
      *dst_uv++ = (uint16_t)(((s[0] + s[2] + s[4]) * sc) >> 16);
      *dst_uv++ = (uint16_t)(((s[1] + s[3] + s[5]) * sc) >> 16);
      s += 6;
    }
    return;
  }
  int64_t x64 = x;
  uint32_t sc0[32] __attribute__((aligned(128)));
  uint32_t sc1[32] __attribute__((aligned(128)));
  while (dst_width >= 32) {
    for (int i = 0; i < 16; ++i) {
      int ix = (int)(x64 >> 16);
      x64 += dx;
      int bw = (int)(x64 >> 16) - ix;
      uint32_t sc = scaletbl[bw - minbw];
      SumUV_16_HVX(src_uv + (ptrdiff_t)ix * 2, bw, &sums0[2 * i],
                   &sums0[2 * i + 1]);
      sc0[2 * i] = sc;
      sc0[2 * i + 1] = sc;
    }
    for (int i = 0; i < 16; ++i) {
      int ix = (int)(x64 >> 16);
      x64 += dx;
      int bw = (int)(x64 >> 16) - ix;
      uint32_t sc = scaletbl[bw - minbw];
      SumUV_16_HVX(src_uv + (ptrdiff_t)ix * 2, bw, &sums1[2 * i],
                   &sums1[2 * i + 1]);
      sc1[2 * i] = sc;
      sc1[2 * i + 1] = sc;
    }
    HVX_Vector p0 = Q6_Vw_vmpyie_VwVuh(vloada(sums0), vloada(sc0));
    HVX_Vector p1 = Q6_Vw_vmpyie_VwVuh(vloada(sums1), vloada(sc1));
    vstoreu(dst_uv, Q6_Vh_vpacko_VwVw(p1, p0));
    dst_uv += 64;
    dst_width -= 32;
  }
  for (int i = 0; i < dst_width; ++i) {
    int ix = (int)(x64 >> 16);
    x64 += dx;
    int bw = (int)(x64 >> 16) - ix;
    uint32_t sc = scaletbl[bw - minbw];
    uint32_t u, v;
    SumUV_16_HVX(src_uv + (ptrdiff_t)ix * 2, bw, &u, &v);
    *dst_uv++ = (uint16_t)((u * sc) >> 16);
    *dst_uv++ = (uint16_t)((v * sc) >> 16);
  }
}
#endif  // HAS_SCALEUVADDCOLS_16_HVX

// Sums boxwidth uint32_t elements into 64-bit total(s) without 32-bit lane
// overflow by splitting into low/high 16-bit halves
// (up to 32768 * 65535 < 2^31 per lane).
static __inline uint64_t SumColsLarge1_HVX(const uint32_t* src, int boxwidth) {
  HVX_Vector v_mask = Q6_V_vsplat_R(0xffff);
  HVX_Vector acc_lo = Q6_V_vzero();
  HVX_Vector acc_hi = Q6_V_vzero();
  while (boxwidth >= 32) {
    HVX_Vector v = vloadu(src);
    acc_lo = Q6_Vw_vadd_VwVw(acc_lo, Q6_V_vand_VV(v, v_mask));
    acc_hi = Q6_Vw_vadd_VwVw(acc_hi, Q6_Vuw_vlsr_VuwR(v, 16));
    src += 32;
    boxwidth -= 32;
  }
  uint32_t lo_lanes[32] __attribute__((aligned(128)));
  uint32_t hi_lanes[32] __attribute__((aligned(128)));
  vstoreu(lo_lanes, acc_lo);
  vstoreu(hi_lanes, acc_hi);
  uint64_t lo = 0, hi = 0;
  for (int i = 0; i < 32; ++i) {
    lo += lo_lanes[i];
    hi += hi_lanes[i];
  }
  uint64_t total = lo + (hi << 16);
  for (int i = 0; i < boxwidth; ++i) {
    total += src[i];
  }
  return total;
}

static __inline void SumColsLarge2_HVX(const uint32_t* src,
                                       int boxwidth,
                                       uint64_t* sum0,
                                       uint64_t* sum1) {
  HVX_Vector v_mask = Q6_V_vsplat_R(0xffff);
  HVX_Vector acc_lo = Q6_V_vzero();
  HVX_Vector acc_hi = Q6_V_vzero();
  int n = boxwidth * 2;
  while (n >= 32) {
    HVX_Vector v = vloadu(src);
    acc_lo = Q6_Vw_vadd_VwVw(acc_lo, Q6_V_vand_VV(v, v_mask));
    acc_hi = Q6_Vw_vadd_VwVw(acc_hi, Q6_Vuw_vlsr_VuwR(v, 16));
    src += 32;
    n -= 32;
  }
  uint32_t lo_lanes[32] __attribute__((aligned(128)));
  uint32_t hi_lanes[32] __attribute__((aligned(128)));
  vstoreu(lo_lanes, acc_lo);
  vstoreu(hi_lanes, acc_hi);
  uint64_t lo0 = 0, hi0 = 0, lo1 = 0, hi1 = 0;
  for (int i = 0; i < 32; i += 2) {
    lo0 += lo_lanes[i];
    hi0 += hi_lanes[i];
    lo1 += lo_lanes[i + 1];
    hi1 += hi_lanes[i + 1];
  }
  uint64_t t0 = lo0 + (hi0 << 16);
  uint64_t t1 = lo1 + (hi1 << 16);
  for (int i = 0; i < n; i += 2) {
    t0 += src[i];
    t1 += src[i + 1];
  }
  *sum0 = t0;
  *sum1 = t1;
}

#ifdef HAS_SCALEADDCOLS_LARGE_HVX
void ScaleAddCols_Large_HVX(int dst_width,
                            int boxheight,
                            int x,
                            int dx,
                            int channels,
                            const uint32_t* src_ptr,
                            uint8_t* dst_ptr) {
  assert(channels == 1 || channels == 2);
  uint64_t ux = (uint32_t)x;
  uint64_t udx = (uint32_t)dx;
  if (channels == 1) {
    for (int i = 0; i < dst_width; ++i) {
      int ix = (int)(ux >> 16);
      ux += udx;
      int boxwidth = (int)(ux >> 16) - ix;
      boxwidth = boxwidth < 1 ? 1 : boxwidth;
      uint64_t area = (uint64_t)boxwidth * (uint32_t)boxheight;
      uint64_t half = area >> 1;
      uint64_t sum0 = SumColsLarge1_HVX(src_ptr + ix, boxwidth);
      *dst_ptr++ = (uint8_t)((sum0 + half) / area);
    }
  } else {
    for (int i = 0; i < dst_width; ++i) {
      int ix = (int)(ux >> 16);
      ux += udx;
      int boxwidth = (int)(ux >> 16) - ix;
      boxwidth = boxwidth < 1 ? 1 : boxwidth;
      uint64_t area = (uint64_t)boxwidth * (uint32_t)boxheight;
      uint64_t half = area >> 1;
      uint64_t sum0, sum1;
      SumColsLarge2_HVX(src_ptr + (ptrdiff_t)ix * 2, boxwidth, &sum0, &sum1);
      *dst_ptr++ = (uint8_t)((sum0 + half) / area);
      *dst_ptr++ = (uint8_t)((sum1 + half) / area);
    }
  }
}
#endif  // HAS_SCALEADDCOLS_LARGE_HVX

#ifdef HAS_SCALEADDCOLS_LARGE_16_HVX
void ScaleAddCols_Large_16_HVX(int dst_width,
                               int boxheight,
                               int x,
                               int dx,
                               int channels,
                               const uint32_t* src_ptr,
                               uint16_t* dst_ptr) {
  assert(channels == 1 || channels == 2);
  uint64_t ux = (uint32_t)x;
  uint64_t udx = (uint32_t)dx;
  if (channels == 1) {
    for (int i = 0; i < dst_width; ++i) {
      int ix = (int)(ux >> 16);
      ux += udx;
      int boxwidth = (int)(ux >> 16) - ix;
      boxwidth = boxwidth < 1 ? 1 : boxwidth;
      uint64_t area = (uint64_t)boxwidth * (uint32_t)boxheight;
      uint64_t half = area >> 1;
      uint64_t sum0 = SumColsLarge1_HVX(src_ptr + ix, boxwidth);
      *dst_ptr++ = (uint16_t)((sum0 + half) / area);
    }
  } else {
    for (int i = 0; i < dst_width; ++i) {
      int ix = (int)(ux >> 16);
      ux += udx;
      int boxwidth = (int)(ux >> 16) - ix;
      boxwidth = boxwidth < 1 ? 1 : boxwidth;
      uint64_t area = (uint64_t)boxwidth * (uint32_t)boxheight;
      uint64_t half = area >> 1;
      uint64_t sum0, sum1;
      SumColsLarge2_HVX(src_ptr + (ptrdiff_t)ix * 2, boxwidth, &sum0, &sum1);
      *dst_ptr++ = (uint16_t)((sum0 + half) / area);
      *dst_ptr++ = (uint16_t)((sum1 + half) / area);
    }
  }
}
#endif  // HAS_SCALEADDCOLS_LARGE_16_HVX

#ifdef HAS_SCALEARGBROWDOWN4BOX_HVX
void ScaleARGBRowDown4Box_HVX(const uint8_t* src_argb,
                              ptrdiff_t src_stride,
                              uint8_t* dst_argb,
                              int dst_width) {
  const uint8_t* r[4] = {src_argb, src_argb + src_stride,
                         src_argb + src_stride * 2, src_argb + src_stride * 3};
  while (dst_width >= 32) {
    HVX_VectorPair sum = Q6_W_vcombine_VV(Q6_V_vzero(), Q6_V_vzero());
    for (int row = 0; row < 4; ++row) {
      HVX_Vector v0 = vloadu(r[row]);
      HVX_Vector v1 = vloadu(r[row] + 128);
      HVX_Vector v2 = vloadu(r[row] + 256);
      HVX_Vector v3 = vloadu(r[row] + 384);
      HVX_VectorPair d01 = Q6_W_vdeal_VVR(v1, v0, -4);
      HVX_VectorPair d23 = Q6_W_vdeal_VVR(v3, v2, -4);
      HVX_VectorPair e = Q6_W_vdeal_VVR(Q6_V_lo_W(d23), Q6_V_lo_W(d01), -4);
      HVX_VectorPair o = Q6_W_vdeal_VVR(Q6_V_hi_W(d23), Q6_V_hi_W(d01), -4);
      HVX_VectorPair s01 = Q6_Wh_vadd_VubVub(Q6_V_lo_W(e), Q6_V_hi_W(e));
      HVX_VectorPair s23 = Q6_Wh_vadd_VubVub(Q6_V_lo_W(o), Q6_V_hi_W(o));
      sum = Q6_Wh_vadd_WhWh(sum, Q6_Wh_vadd_WhWh(s01, s23));
    }
    vstoreu(dst_argb,
            Q6_Vub_vasr_VhVhR_rnd_sat(Q6_V_hi_W(sum), Q6_V_lo_W(sum), 4));
    for (int row = 0; row < 4; ++row) {
      r[row] += 512;
    }
    dst_argb += 128;
    dst_width -= 32;
  }
  if (dst_width > 0) {
    int src_bytes = dst_width * 16;
    HVX_VectorPair sum = Q6_W_vcombine_VV(Q6_V_vzero(), Q6_V_vzero());
    for (int row = 0; row < 4; ++row) {
      HVX_Vector v[4];
      for (int c = 0; c < 4; ++c) {
        int rem = src_bytes - c * 128;
        v[c] = rem > 0 ? vloadu_partial_zero(r[row] + c * 128,
                                             rem > 128 ? 128 : rem)
                       : Q6_V_vzero();
      }
      HVX_VectorPair d01 = Q6_W_vdeal_VVR(v[1], v[0], -4);
      HVX_VectorPair d23 = Q6_W_vdeal_VVR(v[3], v[2], -4);
      HVX_VectorPair e = Q6_W_vdeal_VVR(Q6_V_lo_W(d23), Q6_V_lo_W(d01), -4);
      HVX_VectorPair o = Q6_W_vdeal_VVR(Q6_V_hi_W(d23), Q6_V_hi_W(d01), -4);
      HVX_VectorPair s01 = Q6_Wh_vadd_VubVub(Q6_V_lo_W(e), Q6_V_hi_W(e));
      HVX_VectorPair s23 = Q6_Wh_vadd_VubVub(Q6_V_lo_W(o), Q6_V_hi_W(o));
      sum = Q6_Wh_vadd_WhWh(sum, Q6_Wh_vadd_WhWh(s01, s23));
    }
    vstoreu_partial(
        dst_argb, Q6_Vub_vasr_VhVhR_rnd_sat(Q6_V_hi_W(sum), Q6_V_lo_W(sum), 4),
        dst_width * 4);
  }
}
#endif  // HAS_SCALEARGBROWDOWN4BOX_HVX

#ifdef HAS_SCALEUVROWDOWN4BOX_HVX
void ScaleUVRowDown4Box_HVX(const uint8_t* src_uv,
                            ptrdiff_t src_stride,
                            uint8_t* dst_uv,
                            int dst_width) {
  const uint8_t* r[4] = {src_uv, src_uv + src_stride, src_uv + src_stride * 2,
                         src_uv + src_stride * 3};
  while (dst_width >= 64) {
    HVX_VectorPair sum = Q6_W_vcombine_VV(Q6_V_vzero(), Q6_V_vzero());
    for (int row = 0; row < 4; ++row) {
      HVX_Vector v0 = vloadu(r[row]);
      HVX_Vector v1 = vloadu(r[row] + 128);
      HVX_Vector v2 = vloadu(r[row] + 256);
      HVX_Vector v3 = vloadu(r[row] + 384);
      HVX_VectorPair d01 = Q6_W_vdeal_VVR(v1, v0, -2);
      HVX_VectorPair d23 = Q6_W_vdeal_VVR(v3, v2, -2);
      HVX_VectorPair e = Q6_W_vdeal_VVR(Q6_V_lo_W(d23), Q6_V_lo_W(d01), -2);
      HVX_VectorPair o = Q6_W_vdeal_VVR(Q6_V_hi_W(d23), Q6_V_hi_W(d01), -2);
      HVX_VectorPair s01 = Q6_Wh_vadd_VubVub(Q6_V_lo_W(e), Q6_V_hi_W(e));
      HVX_VectorPair s23 = Q6_Wh_vadd_VubVub(Q6_V_lo_W(o), Q6_V_hi_W(o));
      sum = Q6_Wh_vadd_WhWh(sum, Q6_Wh_vadd_WhWh(s01, s23));
    }
    vstoreu(dst_uv,
            Q6_Vub_vasr_VhVhR_rnd_sat(Q6_V_hi_W(sum), Q6_V_lo_W(sum), 4));
    for (int row = 0; row < 4; ++row) {
      r[row] += 512;
    }
    dst_uv += 128;
    dst_width -= 64;
  }
  if (dst_width > 0) {
    int src_bytes = dst_width * 8;
    HVX_VectorPair sum = Q6_W_vcombine_VV(Q6_V_vzero(), Q6_V_vzero());
    for (int row = 0; row < 4; ++row) {
      HVX_Vector v[4];
      for (int c = 0; c < 4; ++c) {
        int rem = src_bytes - c * 128;
        v[c] = rem > 0 ? vloadu_partial_zero(r[row] + c * 128,
                                             rem > 128 ? 128 : rem)
                       : Q6_V_vzero();
      }
      HVX_VectorPair d01 = Q6_W_vdeal_VVR(v[1], v[0], -2);
      HVX_VectorPair d23 = Q6_W_vdeal_VVR(v[3], v[2], -2);
      HVX_VectorPair e = Q6_W_vdeal_VVR(Q6_V_lo_W(d23), Q6_V_lo_W(d01), -2);
      HVX_VectorPair o = Q6_W_vdeal_VVR(Q6_V_hi_W(d23), Q6_V_hi_W(d01), -2);
      HVX_VectorPair s01 = Q6_Wh_vadd_VubVub(Q6_V_lo_W(e), Q6_V_hi_W(e));
      HVX_VectorPair s23 = Q6_Wh_vadd_VubVub(Q6_V_lo_W(o), Q6_V_hi_W(o));
      sum = Q6_Wh_vadd_WhWh(sum, Q6_Wh_vadd_WhWh(s01, s23));
    }
    vstoreu_partial(
        dst_uv, Q6_Vub_vasr_VhVhR_rnd_sat(Q6_V_hi_W(sum), Q6_V_lo_W(sum), 4),
        dst_width * 2);
  }
}
#endif  // HAS_SCALEUVROWDOWN4BOX_HVX

#ifdef HAS_SCALEUVROWDOWN4BOX_16_HVX
void ScaleUVRowDown4Box_16_HVX(const uint16_t* src_uv,
                               ptrdiff_t src_stride,
                               uint16_t* dst_uv,
                               int dst_width) {
  const uint16_t* r[4] = {src_uv, src_uv + src_stride, src_uv + src_stride * 2,
                          src_uv + src_stride * 3};
  while (dst_width >= 32) {
    HVX_VectorPair sum = Q6_W_vcombine_VV(Q6_V_vzero(), Q6_V_vzero());
    for (int row = 0; row < 4; ++row) {
      HVX_Vector v0 = vloadu(r[row]);
      HVX_Vector v1 = vloadu(r[row] + 64);
      HVX_Vector v2 = vloadu(r[row] + 128);
      HVX_Vector v3 = vloadu(r[row] + 192);
      HVX_VectorPair d01 = Q6_W_vdeal_VVR(v1, v0, -4);
      HVX_VectorPair d23 = Q6_W_vdeal_VVR(v3, v2, -4);
      HVX_VectorPair e = Q6_W_vdeal_VVR(Q6_V_lo_W(d23), Q6_V_lo_W(d01), -4);
      HVX_VectorPair o = Q6_W_vdeal_VVR(Q6_V_hi_W(d23), Q6_V_hi_W(d01), -4);
      HVX_VectorPair s01 = Q6_Ww_vadd_VuhVuh(Q6_V_lo_W(e), Q6_V_hi_W(e));
      HVX_VectorPair s23 = Q6_Ww_vadd_VuhVuh(Q6_V_lo_W(o), Q6_V_hi_W(o));
      sum = Q6_Ww_vadd_WwWw(sum, Q6_Ww_vadd_WwWw(s01, s23));
    }
    vstoreu(dst_uv,
            Q6_Vuh_vasr_VwVwR_rnd_sat(Q6_V_hi_W(sum), Q6_V_lo_W(sum), 4));
    for (int row = 0; row < 4; ++row) {
      r[row] += 256;
    }
    dst_uv += 64;
    dst_width -= 32;
  }
  if (dst_width > 0) {
    int src_bytes = dst_width * 16;
    HVX_VectorPair sum = Q6_W_vcombine_VV(Q6_V_vzero(), Q6_V_vzero());
    for (int row = 0; row < 4; ++row) {
      HVX_Vector v[4];
      for (int c = 0; c < 4; ++c) {
        int rem = src_bytes - c * 128;
        v[c] = rem > 0
                   ? vloadu_partial_zero(r[row] + c * 64, rem > 128 ? 128 : rem)
                   : Q6_V_vzero();
      }
      HVX_VectorPair d01 = Q6_W_vdeal_VVR(v[1], v[0], -4);
      HVX_VectorPair d23 = Q6_W_vdeal_VVR(v[3], v[2], -4);
      HVX_VectorPair e = Q6_W_vdeal_VVR(Q6_V_lo_W(d23), Q6_V_lo_W(d01), -4);
      HVX_VectorPair o = Q6_W_vdeal_VVR(Q6_V_hi_W(d23), Q6_V_hi_W(d01), -4);
      HVX_VectorPair s01 = Q6_Ww_vadd_VuhVuh(Q6_V_lo_W(e), Q6_V_hi_W(e));
      HVX_VectorPair s23 = Q6_Ww_vadd_VuhVuh(Q6_V_lo_W(o), Q6_V_hi_W(o));
      sum = Q6_Ww_vadd_WwWw(sum, Q6_Ww_vadd_WwWw(s01, s23));
    }
    vstoreu_partial(
        dst_uv, Q6_Vuh_vasr_VwVwR_rnd_sat(Q6_V_hi_W(sum), Q6_V_lo_W(sum), 4),
        dst_width * 4);
  }
}
#endif  // HAS_SCALEUVROWDOWN4BOX_16_HVX

#ifdef __cplusplus
}  // extern "C"
}  // namespace libyuv
#endif

#endif  // !defined(LIBYUV_DISABLE_HVX) && defined(__HVX__)
