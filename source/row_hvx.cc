/*
 *  Copyright 2026 The LibYuv Project Authors. All rights reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS. All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#include "libyuv/row.h"

#if !defined(LIBYUV_DISABLE_HVX) && defined(__HVX__)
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

void CopyRow_HVX(const uint8_t* src, uint8_t* dst, int count) {
  while (count >= 128) {
    vstoreu(dst, vloadu(src));
    src += 128;
    dst += 128;
    count -= 128;
  }
  if (count > 0) {
    vstoreu_partial(dst, vloadu_partial_zero(src, count), count);
  }
}

void CopyRow_16_HVX(const uint16_t* src, uint16_t* dst, int count) {
  CopyRow_HVX((const uint8_t*)src, (uint8_t*)dst, count * 2);
}

void SetRow_HVX(uint8_t* dst, uint8_t v8, int width) {
  HVX_Vector v = Q6_Vb_vsplat_R(v8);
  while (width >= 128) {
    vstoreu(dst, v);
    dst += 128;
    width -= 128;
  }
  if (width > 0) {
    vstoreu_partial(dst, v, width);
  }
}

void ARGBSetRow_HVX(uint8_t* dst_argb, uint32_t v32, int width) {
  HVX_Vector v = Q6_V_vsplat_R(v32);
  int bytes = width * 4;
  while (bytes >= 128) {
    vstoreu(dst_argb, v);
    dst_argb += 128;
    bytes -= 128;
  }
  if (bytes > 0) {
    vstoreu_partial(dst_argb, v, bytes);
  }
}

void ARGBOrRow_HVX(const uint8_t* src_argb,
                   uint8_t* dst_argb,
                   uint32_t value,
                   int width) {
  HVX_Vector v = Q6_V_vsplat_R(value);
  int bytes = width * 4;
  while (bytes >= 128) {
    HVX_Vector s = vloadu(src_argb);
    vstoreu(dst_argb, Q6_V_vor_VV(s, v));
    src_argb += 128;
    dst_argb += 128;
    bytes -= 128;
  }
  if (bytes > 0) {
    HVX_Vector s = vloadu_partial_zero(src_argb, bytes);
    vstoreu_partial(dst_argb, Q6_V_vor_VV(s, v), bytes);
  }
}

void MirrorRow_HVX(const uint8_t* src, uint8_t* dst, int width) {
  HVX_Vector ctrl = Q6_Vb_vsplat_R(0x7F);
  src += width;
  while (width >= 128) {
    src -= 128;
    HVX_Vector v = vloadu(src);
    v = Q6_V_vdelta_VV(v, ctrl);
    vstoreu(dst, v);
    dst += 128;
    width -= 128;
  }
  if (width > 0) {
    src -= width;
    HVX_Vector v = vloadu_partial_zero(src, width);
    v = Q6_V_vdelta_VV(v, ctrl);
    v = Q6_V_valign_VVR(v, v, 128 - width);
    vstoreu_partial(dst, v, width);
  }
}

void MirrorRow_16_HVX(const uint16_t* src, uint16_t* dst, int width) {
  HVX_Vector ctrl = Q6_Vb_vsplat_R(0x7E);
  const uint8_t* s = (const uint8_t*)(src + width);
  uint8_t* d = (uint8_t*)dst;
  int bytes = width * 2;
  while (bytes >= 128) {
    s -= 128;
    HVX_Vector v = vloadu(s);
    v = Q6_V_vdelta_VV(v, ctrl);
    vstoreu(d, v);
    d += 128;
    bytes -= 128;
  }
  if (bytes > 0) {
    s -= bytes;
    HVX_Vector v = vloadu_partial_zero(s, bytes);
    v = Q6_V_vdelta_VV(v, ctrl);
    v = Q6_V_valign_VVR(v, v, 128 - bytes);
    vstoreu_partial(d, v, bytes);
  }
}

void MirrorUVRow_HVX(const uint8_t* src_uv, uint8_t* dst_uv, int width) {
  MirrorRow_16_HVX((const uint16_t*)src_uv, (uint16_t*)dst_uv, width);
}

void MirrorSplitUVRow_HVX(const uint8_t* src_uv,
                          uint8_t* dst_u,
                          uint8_t* dst_v,
                          int width) {
  HVX_Vector ctrl = Q6_Vb_vsplat_R(0x7F);
  src_uv += width * 2;
  while (width >= 128) {
    src_uv -= 256;
    HVX_Vector s0 = vloadu(src_uv);
    HVX_Vector s1 = vloadu(src_uv + 128);
    HVX_VectorPair uv = Q6_W_vdeal_VVR(s1, s0, -1);
    HVX_Vector u = Q6_V_vdelta_VV(Q6_V_lo_W(uv), ctrl);
    HVX_Vector v = Q6_V_vdelta_VV(Q6_V_hi_W(uv), ctrl);
    vstoreu(dst_u, u);
    vstoreu(dst_v, v);
    dst_u += 128;
    dst_v += 128;
    width -= 128;
  }
  if (width > 0) {
    int src_bytes = width * 2;
    src_uv -= src_bytes;
    HVX_Vector s0 =
        vloadu_partial_zero(src_uv, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector s1 = src_bytes > 128
                        ? vloadu_partial_zero(src_uv + 128, src_bytes - 128)
                        : Q6_V_vzero();
    HVX_VectorPair uv = Q6_W_vdeal_VVR(s1, s0, -1);
    HVX_Vector u = Q6_V_vdelta_VV(Q6_V_lo_W(uv), ctrl);
    HVX_Vector v = Q6_V_vdelta_VV(Q6_V_hi_W(uv), ctrl);
    u = Q6_V_valign_VVR(u, u, 128 - width);
    v = Q6_V_valign_VVR(v, v, 128 - width);
    vstoreu_partial(dst_u, u, width);
    vstoreu_partial(dst_v, v, width);
  }
}

void ARGBMirrorRow_HVX(const uint8_t* src, uint8_t* dst, int width) {
  HVX_Vector ctrl = Q6_Vb_vsplat_R(0x7C);
  int bytes = width * 4;
  src += bytes;
  while (bytes >= 128) {
    src -= 128;
    HVX_Vector v = vloadu(src);
    v = Q6_V_vdelta_VV(v, ctrl);
    vstoreu(dst, v);
    dst += 128;
    bytes -= 128;
  }
  if (bytes > 0) {
    src -= bytes;
    HVX_Vector v = vloadu_partial_zero(src, bytes);
    v = Q6_V_vdelta_VV(v, ctrl);
    v = Q6_V_valign_VVR(v, v, 128 - bytes);
    vstoreu_partial(dst, v, bytes);
  }
}

void SplitUVRow_HVX(const uint8_t* src_uv,
                    uint8_t* dst_u,
                    uint8_t* dst_v,
                    int width) {
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    int src_bytes = w * 2;
    HVX_Vector s0 =
        vloadu_partial_zero(src_uv, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector s1 = src_bytes > 128
                        ? vloadu_partial_zero(src_uv + 128, src_bytes - 128)
                        : Q6_V_vzero();
    HVX_VectorPair uv = Q6_W_vdeal_VVR(s1, s0, -1);
    vstoreu_partial(dst_u, Q6_V_lo_W(uv), w);
    vstoreu_partial(dst_v, Q6_V_hi_W(uv), w);
    src_uv += 256;
    dst_u += 128;
    dst_v += 128;
    width -= 128;
  }
}

void MergeUVRow_HVX(const uint8_t* src_u,
                    const uint8_t* src_v,
                    uint8_t* dst_uv,
                    int width) {
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    HVX_Vector u = vloadu_partial_zero(src_u, w);
    HVX_Vector v = vloadu_partial_zero(src_v, w);
    HVX_VectorPair uv = Q6_W_vshuff_VVR(v, u, -1);
    int dst_bytes = w * 2;
    vstoreu_partial(dst_uv, Q6_V_lo_W(uv), dst_bytes > 128 ? 128 : dst_bytes);
    if (dst_bytes > 128) {
      vstoreu_partial(dst_uv + 128, Q6_V_hi_W(uv), dst_bytes - 128);
    }
    src_u += 128;
    src_v += 128;
    dst_uv += 256;
    width -= 128;
  }
}

void HalfRow_HVX(const uint8_t* src_uv,
                 ptrdiff_t src_uv_stride,
                 uint8_t* dst_uv,
                 int width) {
  const uint8_t* src_uv1 = src_uv + src_uv_stride;
  while (width >= 128) {
    HVX_Vector s0 = vloadu(src_uv);
    HVX_Vector s1 = vloadu(src_uv1);
    vstoreu(dst_uv, Q6_Vub_vavg_VubVub_rnd(s0, s1));
    src_uv += 128;
    src_uv1 += 128;
    dst_uv += 128;
    width -= 128;
  }
  if (width > 0) {
    HVX_Vector s0 = vloadu_partial_zero(src_uv, width);
    HVX_Vector s1 = vloadu_partial_zero(src_uv1, width);
    vstoreu_partial(dst_uv, Q6_Vub_vavg_VubVub_rnd(s0, s1), width);
  }
}

void HalfRow_16_HVX(const uint16_t* src_uv,
                    ptrdiff_t src_uv_stride,
                    uint16_t* dst_uv,
                    int width) {
  const uint16_t* src_uv1 = src_uv + src_uv_stride;
  while (width >= 64) {
    HVX_Vector s0 = vloadu(src_uv);
    HVX_Vector s1 = vloadu(src_uv1);
    vstoreu(dst_uv, Q6_Vuh_vavg_VuhVuh_rnd(s0, s1));
    src_uv += 64;
    src_uv1 += 64;
    dst_uv += 64;
    width -= 64;
  }
  if (width > 0) {
    int bytes = width * 2;
    HVX_Vector s0 = vloadu_partial_zero(src_uv, bytes);
    HVX_Vector s1 = vloadu_partial_zero(src_uv1, bytes);
    vstoreu_partial(dst_uv, Q6_Vuh_vavg_VuhVuh_rnd(s0, s1), bytes);
  }
}

void HalfWidthRow_HVX(const uint8_t* src_ptr, uint8_t* dst_ptr, int width) {
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    int src_bytes = w * 2;
    HVX_Vector s0 =
        vloadu_partial_zero(src_ptr, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector s1 = src_bytes > 128
                        ? vloadu_partial_zero(src_ptr + 128, src_bytes - 128)
                        : Q6_V_vzero();
    HVX_VectorPair d = Q6_W_vdeal_VVR(s1, s0, -1);
    HVX_Vector avg = Q6_Vub_vavg_VubVub_rnd(Q6_V_lo_W(d), Q6_V_hi_W(d));
    vstoreu_partial(dst_ptr, avg, w);
    src_ptr += 256;
    dst_ptr += 128;
    width -= 128;
  }
}

void HalfWidthRow_Odd_HVX(const uint8_t* src_ptr, uint8_t* dst_ptr, int width) {
  width -= 1;
  if (width > 0) {
    HalfWidthRow_HVX(src_ptr, dst_ptr, width);
    src_ptr += (ptrdiff_t)width * 2;
    dst_ptr += width;
  }
  dst_ptr[0] = src_ptr[0];
}

void HalfWidthRow_16_HVX(const uint16_t* src_ptr,
                         uint16_t* dst_ptr,
                         int width) {
  while (width > 0) {
    int w = width >= 64 ? 64 : width;
    int src_bytes = w * 4;
    HVX_Vector s0 =
        vloadu_partial_zero(src_ptr, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector s1 = src_bytes > 128
                        ? vloadu_partial_zero(src_ptr + 64, src_bytes - 128)
                        : Q6_V_vzero();
    HVX_VectorPair d = Q6_W_vdeal_VVR(s1, s0, -2);
    HVX_Vector avg = Q6_Vuh_vavg_VuhVuh_rnd(Q6_V_lo_W(d), Q6_V_hi_W(d));
    vstoreu_partial(dst_ptr, avg, w * 2);
    src_ptr += 128;
    dst_ptr += 64;
    width -= 64;
  }
}

void HalfWidthRow_16_Odd_HVX(const uint16_t* src_ptr,
                             uint16_t* dst_ptr,
                             int width) {
  width -= 1;
  if (width > 0) {
    HalfWidthRow_16_HVX(src_ptr, dst_ptr, width);
    src_ptr += (ptrdiff_t)width * 2;
    dst_ptr += width;
  }
  dst_ptr[0] = src_ptr[0];
}

void HalfWidthUVRow_HVX(const uint8_t* src_uv, uint8_t* dst_uv, int width) {
  while (width > 0) {
    int w = width >= 64 ? 64 : width;
    int src_bytes = w * 4;
    HVX_Vector s0 =
        vloadu_partial_zero(src_uv, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector s1 = src_bytes > 128
                        ? vloadu_partial_zero(src_uv + 128, src_bytes - 128)
                        : Q6_V_vzero();
    HVX_VectorPair d = Q6_W_vdeal_VVR(s1, s0, -2);
    HVX_Vector avg = Q6_Vub_vavg_VubVub_rnd(Q6_V_lo_W(d), Q6_V_hi_W(d));
    vstoreu_partial(dst_uv, avg, w * 2);
    src_uv += 256;
    dst_uv += 128;
    width -= 64;
  }
}

void HalfWidthUVRow_Odd_HVX(const uint8_t* src_uv, uint8_t* dst_uv, int width) {
  width -= 1;
  if (width > 0) {
    HalfWidthUVRow_HVX(src_uv, dst_uv, width);
    src_uv += (ptrdiff_t)width * 4;
    dst_uv += (ptrdiff_t)width * 2;
  }
  dst_uv[0] = src_uv[0];
  dst_uv[1] = src_uv[1];
}

void HalfWidthUVRow_16_HVX(const uint16_t* src_uv,
                           uint16_t* dst_uv,
                           int width) {
  while (width > 0) {
    int w = width >= 32 ? 32 : width;
    int src_bytes = w * 8;
    HVX_Vector s0 =
        vloadu_partial_zero(src_uv, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector s1 = src_bytes > 128
                        ? vloadu_partial_zero(src_uv + 64, src_bytes - 128)
                        : Q6_V_vzero();
    HVX_VectorPair d = Q6_W_vdeal_VVR(s1, s0, -4);
    HVX_Vector avg = Q6_Vuh_vavg_VuhVuh_rnd(Q6_V_lo_W(d), Q6_V_hi_W(d));
    vstoreu_partial(dst_uv, avg, w * 4);
    src_uv += 128;
    dst_uv += 64;
    width -= 32;
  }
}

void HalfWidthUVRow_16_Odd_HVX(const uint16_t* src_uv,
                               uint16_t* dst_uv,
                               int width) {
  width -= 1;
  if (width > 0) {
    HalfWidthUVRow_16_HVX(src_uv, dst_uv, width);
    src_uv += (ptrdiff_t)width * 4;
    dst_uv += (ptrdiff_t)width * 2;
  }
  dst_uv[0] = src_uv[0];
  dst_uv[1] = src_uv[1];
}

void HalfBoxRow_HVX(const uint8_t* src_ptr,
                    ptrdiff_t src_stride,
                    uint8_t* dst_ptr,
                    int width) {
  const uint8_t* s = src_ptr;
  const uint8_t* t = src_ptr + src_stride;
  const int32_t kOnes = 0x01010101;
  HVX_Vector vtwo = Q6_Vh_vsplat_R(2);
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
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
    vstoreu_partial(dst_ptr, out, w);
    s += 256;
    t += 256;
    dst_ptr += 128;
    width -= 128;
  }
}

void HalfBoxRow_Odd_HVX(const uint8_t* src_ptr,
                        ptrdiff_t src_stride,
                        uint8_t* dst_ptr,
                        int width) {
  width -= 1;
  if (width > 0) {
    HalfBoxRow_HVX(src_ptr, src_stride, dst_ptr, width);
    src_ptr += (ptrdiff_t)width * 2;
    dst_ptr += width;
  }
  const uint8_t* t = src_ptr + src_stride;
  dst_ptr[0] = (uint8_t)((src_ptr[0] + t[0] + 1) >> 1);
}

void HalfBoxRow_16_HVX(const uint16_t* src_ptr,
                       ptrdiff_t src_stride,
                       uint16_t* dst_ptr,
                       int width) {
  const uint16_t* s = src_ptr;
  const uint16_t* t = src_ptr + src_stride;
  HVX_Vector vtwo = Q6_V_vsplat_R(2);
  while (width > 0) {
    int w = width >= 64 ? 64 : width;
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
    vstoreu_partial(dst_ptr, out, w * 2);
    s += 128;
    t += 128;
    dst_ptr += 64;
    width -= 64;
  }
}

void HalfBoxRow_16_Odd_HVX(const uint16_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint16_t* dst_ptr,
                           int width) {
  width -= 1;
  if (width > 0) {
    HalfBoxRow_16_HVX(src_ptr, src_stride, dst_ptr, width);
    src_ptr += (ptrdiff_t)width * 2;
    dst_ptr += width;
  }
  const uint16_t* t = src_ptr + src_stride;
  dst_ptr[0] = (uint16_t)(((uint32_t)src_ptr[0] + (uint32_t)t[0] + 1u) >> 1);
}

void HalfBoxUVRow_HVX(const uint8_t* src_uv,
                      ptrdiff_t src_stride_uv,
                      uint8_t* dst_uv,
                      int width) {
  const uint8_t* s = src_uv;
  const uint8_t* t = src_uv + src_stride_uv;
  HVX_Vector vtwo = Q6_Vh_vsplat_R(2);
  while (width > 0) {
    int w = width >= 64 ? 64 : width;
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
    width -= 64;
  }
}

void HalfBoxUVRow_Odd_HVX(const uint8_t* src_uv,
                          ptrdiff_t src_stride_uv,
                          uint8_t* dst_uv,
                          int width) {
  width -= 1;
  if (width > 0) {
    HalfBoxUVRow_HVX(src_uv, src_stride_uv, dst_uv, width);
    src_uv += (ptrdiff_t)width * 4;
    dst_uv += (ptrdiff_t)width * 2;
  }
  const uint8_t* t_uv = src_uv + src_stride_uv;
  dst_uv[0] = (uint8_t)((src_uv[0] + t_uv[0] + 1) >> 1);
  dst_uv[1] = (uint8_t)((src_uv[1] + t_uv[1] + 1) >> 1);
}

void HalfBoxUVRow_16_HVX(const uint16_t* src_uv,
                         ptrdiff_t src_stride_uv,
                         uint16_t* dst_uv,
                         int width) {
  const uint16_t* s = src_uv;
  const uint16_t* t = src_uv + src_stride_uv;
  HVX_Vector vtwo = Q6_V_vsplat_R(2);
  while (width > 0) {
    int w = width >= 32 ? 32 : width;
    int src_bytes = w * 8;
    HVX_Vector s0 = vloadu_partial_zero(s, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector t0 = vloadu_partial_zero(t, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector s1 = src_bytes > 128
                        ? vloadu_partial_zero(s + 64, src_bytes - 128)
                        : Q6_V_vzero();
    HVX_Vector t1 = src_bytes > 128
                        ? vloadu_partial_zero(t + 64, src_bytes - 128)
                        : Q6_V_vzero();
    HVX_VectorPair ds = Q6_W_vdeal_VVR(s1, s0, -4);
    HVX_VectorPair dt = Q6_W_vdeal_VVR(t1, t0, -4);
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
    vstoreu_partial(dst_uv, out, w * 4);
    s += 128;
    t += 128;
    dst_uv += 64;
    width -= 32;
  }
}

void HalfBoxUVRow_16_Odd_HVX(const uint16_t* src_uv,
                             ptrdiff_t src_stride_uv,
                             uint16_t* dst_uv,
                             int width) {
  width -= 1;
  if (width > 0) {
    HalfBoxUVRow_16_HVX(src_uv, src_stride_uv, dst_uv, width);
    src_uv += (ptrdiff_t)width * 4;
    dst_uv += (ptrdiff_t)width * 2;
  }
  const uint16_t* t_uv = src_uv + src_stride_uv;
  dst_uv[0] = (uint16_t)(((uint32_t)src_uv[0] + (uint32_t)t_uv[0] + 1u) >> 1);
  dst_uv[1] = (uint16_t)(((uint32_t)src_uv[1] + (uint32_t)t_uv[1] + 1u) >> 1);
}

void HalfUVRow_HVX(const uint8_t* src_u,
                   ptrdiff_t src_stride_u,
                   const uint8_t* src_v,
                   ptrdiff_t src_stride_v,
                   uint8_t* dst_uv,
                   int width) {
  const uint8_t* src_u1 = src_u + src_stride_u;
  const uint8_t* src_v1 = src_v + src_stride_v;
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    HVX_Vector u = Q6_Vub_vavg_VubVub_rnd(vloadu_partial_zero(src_u, w),
                                          vloadu_partial_zero(src_u1, w));
    HVX_Vector v = Q6_Vub_vavg_VubVub_rnd(vloadu_partial_zero(src_v, w),
                                          vloadu_partial_zero(src_v1, w));
    HVX_VectorPair uv = Q6_W_vshuff_VVR(v, u, -1);
    int dst_bytes = w * 2;
    vstoreu_partial(dst_uv, Q6_V_lo_W(uv), dst_bytes > 128 ? 128 : dst_bytes);
    if (dst_bytes > 128) {
      vstoreu_partial(dst_uv + 128, Q6_V_hi_W(uv), dst_bytes - 128);
    }
    src_u += 128;
    src_u1 += 128;
    src_v += 128;
    src_v1 += 128;
    dst_uv += 256;
    width -= 128;
  }
}

void SplitUVRow_16_HVX(const uint16_t* src_uv,
                       uint16_t* dst_u,
                       uint16_t* dst_v,
                       int depth,
                       int width) {
  int shift = 16 - depth;
  while (width > 0) {
    int w = width >= 64 ? 64 : width;
    int src_bytes = w * 4;
    HVX_Vector s0 =
        vloadu_partial_zero(src_uv, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector s1 =
        src_bytes > 128
            ? vloadu_partial_zero((const uint8_t*)src_uv + 128, src_bytes - 128)
            : Q6_V_vzero();
    HVX_VectorPair uv = Q6_W_vdeal_VVR(s1, s0, -2);
    HVX_Vector u = Q6_Vuh_vlsr_VuhR(Q6_V_lo_W(uv), shift);
    HVX_Vector v = Q6_Vuh_vlsr_VuhR(Q6_V_hi_W(uv), shift);
    vstoreu_partial(dst_u, u, w * 2);
    vstoreu_partial(dst_v, v, w * 2);
    src_uv += 128;
    dst_u += 64;
    dst_v += 64;
    width -= 64;
  }
}

void MergeUVRow_16_HVX(const uint16_t* src_u,
                       const uint16_t* src_v,
                       uint16_t* dst_uv,
                       int depth,
                       int width) {
  int shift = 16 - depth;
  while (width > 0) {
    int w = width >= 64 ? 64 : width;
    HVX_Vector u = vloadu_partial_zero(src_u, w * 2);
    HVX_Vector v = vloadu_partial_zero(src_v, w * 2);
    u = Q6_Vh_vasl_VhR(u, shift);
    v = Q6_Vh_vasl_VhR(v, shift);
    HVX_VectorPair uv = Q6_W_vshuff_VVR(v, u, -2);
    int dst_bytes = w * 4;
    vstoreu_partial(dst_uv, Q6_V_lo_W(uv), dst_bytes > 128 ? 128 : dst_bytes);
    if (dst_bytes > 128) {
      vstoreu_partial((uint8_t*)dst_uv + 128, Q6_V_hi_W(uv), dst_bytes - 128);
    }
    src_u += 64;
    src_v += 64;
    dst_uv += 128;
    width -= 64;
  }
}

void SplitARGBRow_HVX(const uint8_t* src_argb,
                      uint8_t* dst_r,
                      uint8_t* dst_g,
                      uint8_t* dst_b,
                      uint8_t* dst_a,
                      int width) {
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    int src_bytes = w * 4;
    HVX_Vector s0 =
        vloadu_partial_zero(src_argb, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector s1 =
        src_bytes > 128
            ? vloadu_partial_zero(src_argb + 128,
                                  src_bytes > 256 ? 128 : src_bytes - 128)
            : Q6_V_vzero();
    HVX_Vector s2 =
        src_bytes > 256
            ? vloadu_partial_zero(src_argb + 256,
                                  src_bytes > 384 ? 128 : src_bytes - 256)
            : Q6_V_vzero();
    HVX_Vector s3 = src_bytes > 384
                        ? vloadu_partial_zero(src_argb + 384, src_bytes - 384)
                        : Q6_V_vzero();
    HVX_VectorPair p01 = Q6_W_vdeal_VVR(s1, s0, -1);
    HVX_VectorPair p23 = Q6_W_vdeal_VVR(s3, s2, -1);
    HVX_VectorPair br = Q6_W_vdeal_VVR(Q6_V_lo_W(p23), Q6_V_lo_W(p01), -1);
    HVX_VectorPair ga = Q6_W_vdeal_VVR(Q6_V_hi_W(p23), Q6_V_hi_W(p01), -1);
    vstoreu_partial(dst_b, Q6_V_lo_W(br), w);
    vstoreu_partial(dst_g, Q6_V_lo_W(ga), w);
    vstoreu_partial(dst_r, Q6_V_hi_W(br), w);
    vstoreu_partial(dst_a, Q6_V_hi_W(ga), w);
    src_argb += 512;
    dst_b += 128;
    dst_g += 128;
    dst_r += 128;
    dst_a += 128;
    width -= 128;
  }
}

void MergeARGBRow_HVX(const uint8_t* src_r,
                      const uint8_t* src_g,
                      const uint8_t* src_b,
                      const uint8_t* src_a,
                      uint8_t* dst_argb,
                      int width) {
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    HVX_Vector b = vloadu_partial_zero(src_b, w);
    HVX_Vector g = vloadu_partial_zero(src_g, w);
    HVX_Vector r = vloadu_partial_zero(src_r, w);
    HVX_Vector a = vloadu_partial_zero(src_a, w);
    HVX_VectorPair br = Q6_W_vshuff_VVR(r, b, -1);
    HVX_VectorPair ga = Q6_W_vshuff_VVR(a, g, -1);
    HVX_VectorPair p01 = Q6_W_vshuff_VVR(Q6_V_lo_W(ga), Q6_V_lo_W(br), -1);
    HVX_VectorPair p23 = Q6_W_vshuff_VVR(Q6_V_hi_W(ga), Q6_V_hi_W(br), -1);
    int dst_bytes = w * 4;
    vstoreu_partial(dst_argb, Q6_V_lo_W(p01),
                    dst_bytes > 128 ? 128 : dst_bytes);
    if (dst_bytes > 128) {
      vstoreu_partial(dst_argb + 128, Q6_V_hi_W(p01),
                      dst_bytes > 256 ? 128 : dst_bytes - 128);
    }
    if (dst_bytes > 256) {
      vstoreu_partial(dst_argb + 256, Q6_V_lo_W(p23),
                      dst_bytes > 384 ? 128 : dst_bytes - 256);
    }
    if (dst_bytes > 384) {
      vstoreu_partial(dst_argb + 384, Q6_V_hi_W(p23), dst_bytes - 384);
    }
    src_b += 128;
    src_g += 128;
    src_r += 128;
    src_a += 128;
    dst_argb += 512;
    width -= 128;
  }
}

void SplitXRGBRow_HVX(const uint8_t* src_argb,
                      uint8_t* dst_r,
                      uint8_t* dst_g,
                      uint8_t* dst_b,
                      int width) {
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    int src_bytes = w * 4;
    HVX_Vector s0 =
        vloadu_partial_zero(src_argb, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector s1 =
        src_bytes > 128
            ? vloadu_partial_zero(src_argb + 128,
                                  src_bytes > 256 ? 128 : src_bytes - 128)
            : Q6_V_vzero();
    HVX_Vector s2 =
        src_bytes > 256
            ? vloadu_partial_zero(src_argb + 256,
                                  src_bytes > 384 ? 128 : src_bytes - 256)
            : Q6_V_vzero();
    HVX_Vector s3 = src_bytes > 384
                        ? vloadu_partial_zero(src_argb + 384, src_bytes - 384)
                        : Q6_V_vzero();
    HVX_VectorPair p01 = Q6_W_vdeal_VVR(s1, s0, -1);
    HVX_VectorPair p23 = Q6_W_vdeal_VVR(s3, s2, -1);
    HVX_VectorPair br = Q6_W_vdeal_VVR(Q6_V_lo_W(p23), Q6_V_lo_W(p01), -1);
    HVX_VectorPair ga = Q6_W_vdeal_VVR(Q6_V_hi_W(p23), Q6_V_hi_W(p01), -1);
    vstoreu_partial(dst_b, Q6_V_lo_W(br), w);
    vstoreu_partial(dst_g, Q6_V_lo_W(ga), w);
    vstoreu_partial(dst_r, Q6_V_hi_W(br), w);
    src_argb += 512;
    dst_b += 128;
    dst_g += 128;
    dst_r += 128;
    width -= 128;
  }
}

void MergeXRGBRow_HVX(const uint8_t* src_r,
                      const uint8_t* src_g,
                      const uint8_t* src_b,
                      uint8_t* dst_argb,
                      int width) {
  HVX_Vector a = Q6_Vb_vsplat_R(0xff);
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    HVX_Vector b = vloadu_partial_zero(src_b, w);
    HVX_Vector g = vloadu_partial_zero(src_g, w);
    HVX_Vector r = vloadu_partial_zero(src_r, w);
    HVX_VectorPair br = Q6_W_vshuff_VVR(r, b, -1);
    HVX_VectorPair ga = Q6_W_vshuff_VVR(a, g, -1);
    HVX_VectorPair p01 = Q6_W_vshuff_VVR(Q6_V_lo_W(ga), Q6_V_lo_W(br), -1);
    HVX_VectorPair p23 = Q6_W_vshuff_VVR(Q6_V_hi_W(ga), Q6_V_hi_W(br), -1);
    int dst_bytes = w * 4;
    vstoreu_partial(dst_argb, Q6_V_lo_W(p01),
                    dst_bytes > 128 ? 128 : dst_bytes);
    if (dst_bytes > 128) {
      vstoreu_partial(dst_argb + 128, Q6_V_hi_W(p01),
                      dst_bytes > 256 ? 128 : dst_bytes - 128);
    }
    if (dst_bytes > 256) {
      vstoreu_partial(dst_argb + 256, Q6_V_lo_W(p23),
                      dst_bytes > 384 ? 128 : dst_bytes - 256);
    }
    if (dst_bytes > 384) {
      vstoreu_partial(dst_argb + 384, Q6_V_hi_W(p23), dst_bytes - 384);
    }
    src_b += 128;
    src_g += 128;
    src_r += 128;
    dst_argb += 512;
    width -= 128;
  }
}

void MergeXR30Row_HVX(const uint16_t* src_r,
                      const uint16_t* src_g,
                      const uint16_t* src_b,
                      uint8_t* dst_ar30,
                      int depth,
                      int width) {
  int shift = depth - 10;
  HVX_Vector vmax = Q6_Vh_vsplat_R(1023);
  HVX_Vector valpha = Q6_Vh_vsplat_R(0xc000);
  while (width > 0) {
    int w = width >= 64 ? 64 : width;
    HVX_Vector b = vloadu_partial_zero(src_b, w * 2);
    HVX_Vector g = vloadu_partial_zero(src_g, w * 2);
    HVX_Vector r = vloadu_partial_zero(src_r, w * 2);
    b = Q6_Vuh_vmin_VuhVuh(Q6_Vuh_vlsr_VuhR(b, shift), vmax);
    g = Q6_Vuh_vmin_VuhVuh(Q6_Vuh_vlsr_VuhR(g, shift), vmax);
    r = Q6_Vuh_vmin_VuhVuh(Q6_Vuh_vlsr_VuhR(r, shift), vmax);
    // lo = b | (g << 10), hi = (g >> 6) | (r << 4) | 0xc000
    HVX_Vector lo = Q6_Vh_vaslacc_VhVhR(b, g, 10);
    HVX_Vector hi = Q6_Vh_vaslacc_VhVhR(valpha, r, 4);
    hi = Q6_Vh_vasracc_VhVhR(hi, g, 6);
    HVX_VectorPair ar30 = Q6_W_vshuff_VVR(hi, lo, -2);
    int dst_bytes = w * 4;
    vstoreu_partial(dst_ar30, Q6_V_lo_W(ar30),
                    dst_bytes > 128 ? 128 : dst_bytes);
    if (dst_bytes > 128) {
      vstoreu_partial(dst_ar30 + 128, Q6_V_hi_W(ar30), dst_bytes - 128);
    }
    src_b += 64;
    src_g += 64;
    src_r += 64;
    dst_ar30 += 256;
    width -= 64;
  }
}

#ifndef LIBYUV_DISABLE_AR64
void MergeAR64Row_HVX(const uint16_t* src_r,
                      const uint16_t* src_g,
                      const uint16_t* src_b,
                      const uint16_t* src_a,
                      uint16_t* dst_ar64,
                      int depth,
                      int width) {
  int shift = 16 - depth;
  HVX_Vector vmax = Q6_Vh_vsplat_R((1 << depth) - 1);
  uint8_t* dst = (uint8_t*)dst_ar64;
  while (width > 0) {
    int w = width >= 64 ? 64 : width;
    HVX_Vector b = vloadu_partial_zero(src_b, w * 2);
    HVX_Vector g = vloadu_partial_zero(src_g, w * 2);
    HVX_Vector r = vloadu_partial_zero(src_r, w * 2);
    HVX_Vector a = vloadu_partial_zero(src_a, w * 2);
    b = Q6_Vh_vasl_VhR(Q6_Vuh_vmin_VuhVuh(b, vmax), shift);
    g = Q6_Vh_vasl_VhR(Q6_Vuh_vmin_VuhVuh(g, vmax), shift);
    r = Q6_Vh_vasl_VhR(Q6_Vuh_vmin_VuhVuh(r, vmax), shift);
    a = Q6_Vh_vasl_VhR(Q6_Vuh_vmin_VuhVuh(a, vmax), shift);
    HVX_VectorPair br = Q6_W_vshuff_VVR(r, b, -2);
    HVX_VectorPair ga = Q6_W_vshuff_VVR(a, g, -2);
    HVX_VectorPair p01 = Q6_W_vshuff_VVR(Q6_V_lo_W(ga), Q6_V_lo_W(br), -2);
    HVX_VectorPair p23 = Q6_W_vshuff_VVR(Q6_V_hi_W(ga), Q6_V_hi_W(br), -2);
    int dst_bytes = w * 8;
    vstoreu_partial(dst, Q6_V_lo_W(p01), dst_bytes > 128 ? 128 : dst_bytes);
    if (dst_bytes > 128) {
      vstoreu_partial(dst + 128, Q6_V_hi_W(p01),
                      dst_bytes > 256 ? 128 : dst_bytes - 128);
    }
    if (dst_bytes > 256) {
      vstoreu_partial(dst + 256, Q6_V_lo_W(p23),
                      dst_bytes > 384 ? 128 : dst_bytes - 256);
    }
    if (dst_bytes > 384) {
      vstoreu_partial(dst + 384, Q6_V_hi_W(p23), dst_bytes - 384);
    }
    src_b += 64;
    src_g += 64;
    src_r += 64;
    src_a += 64;
    dst += 512;
    width -= 64;
  }
}

void MergeXR64Row_HVX(const uint16_t* src_r,
                      const uint16_t* src_g,
                      const uint16_t* src_b,
                      uint16_t* dst_ar64,
                      int depth,
                      int width) {
  int shift = 16 - depth;
  HVX_Vector vmax = Q6_Vh_vsplat_R((1 << depth) - 1);
  HVX_Vector a = Q6_Vb_vsplat_R(0xff);
  uint8_t* dst = (uint8_t*)dst_ar64;
  while (width > 0) {
    int w = width >= 64 ? 64 : width;
    HVX_Vector b = vloadu_partial_zero(src_b, w * 2);
    HVX_Vector g = vloadu_partial_zero(src_g, w * 2);
    HVX_Vector r = vloadu_partial_zero(src_r, w * 2);
    b = Q6_Vh_vasl_VhR(Q6_Vuh_vmin_VuhVuh(b, vmax), shift);
    g = Q6_Vh_vasl_VhR(Q6_Vuh_vmin_VuhVuh(g, vmax), shift);
    r = Q6_Vh_vasl_VhR(Q6_Vuh_vmin_VuhVuh(r, vmax), shift);
    HVX_VectorPair br = Q6_W_vshuff_VVR(r, b, -2);
    HVX_VectorPair ga = Q6_W_vshuff_VVR(a, g, -2);
    HVX_VectorPair p01 = Q6_W_vshuff_VVR(Q6_V_lo_W(ga), Q6_V_lo_W(br), -2);
    HVX_VectorPair p23 = Q6_W_vshuff_VVR(Q6_V_hi_W(ga), Q6_V_hi_W(br), -2);
    int dst_bytes = w * 8;
    vstoreu_partial(dst, Q6_V_lo_W(p01), dst_bytes > 128 ? 128 : dst_bytes);
    if (dst_bytes > 128) {
      vstoreu_partial(dst + 128, Q6_V_hi_W(p01),
                      dst_bytes > 256 ? 128 : dst_bytes - 128);
    }
    if (dst_bytes > 256) {
      vstoreu_partial(dst + 256, Q6_V_lo_W(p23),
                      dst_bytes > 384 ? 128 : dst_bytes - 256);
    }
    if (dst_bytes > 384) {
      vstoreu_partial(dst + 384, Q6_V_hi_W(p23), dst_bytes - 384);
    }
    src_b += 64;
    src_g += 64;
    src_r += 64;
    dst += 512;
    width -= 64;
  }
}

// Returns bytes of clamp255(lo >> shift) and clamp255(hi >> shift) interleaved.
// The narrowing shift uses only the low 3 bits of shift, so a shift of 8
// selects the high bytes instead.
static __inline HVX_Vector Merge16To8_HVX(HVX_Vector hi,
                                          HVX_Vector lo,
                                          int shift) {
  return shift == 8 ? Q6_Vb_vshuffo_VbVb(hi, lo)
                    : Q6_Vub_vasr_VuhVuhR_sat(hi, lo, shift);
}

void MergeARGB16To8Row_HVX(const uint16_t* src_r,
                           const uint16_t* src_g,
                           const uint16_t* src_b,
                           const uint16_t* src_a,
                           uint8_t* dst_argb,
                           int depth,
                           int width) {
  int shift = depth - 8;
  while (width > 0) {
    int w = width >= 64 ? 64 : width;
    HVX_Vector b = vloadu_partial_zero(src_b, w * 2);
    HVX_Vector g = vloadu_partial_zero(src_g, w * 2);
    HVX_Vector r = vloadu_partial_zero(src_r, w * 2);
    HVX_Vector a = vloadu_partial_zero(src_a, w * 2);
    HVX_Vector bg = Merge16To8_HVX(g, b, shift);
    HVX_Vector ra = Merge16To8_HVX(a, r, shift);
    HVX_VectorPair argb = Q6_W_vshuff_VVR(ra, bg, -2);
    int dst_bytes = w * 4;
    vstoreu_partial(dst_argb, Q6_V_lo_W(argb),
                    dst_bytes > 128 ? 128 : dst_bytes);
    if (dst_bytes > 128) {
      vstoreu_partial(dst_argb + 128, Q6_V_hi_W(argb), dst_bytes - 128);
    }
    src_b += 64;
    src_g += 64;
    src_r += 64;
    src_a += 64;
    dst_argb += 256;
    width -= 64;
  }
}

void MergeXRGB16To8Row_HVX(const uint16_t* src_r,
                           const uint16_t* src_g,
                           const uint16_t* src_b,
                           uint8_t* dst_argb,
                           int depth,
                           int width) {
  int shift = depth - 8;
  HVX_Vector a = Q6_Vb_vsplat_R(0xff);
  while (width > 0) {
    int w = width >= 64 ? 64 : width;
    HVX_Vector b = vloadu_partial_zero(src_b, w * 2);
    HVX_Vector g = vloadu_partial_zero(src_g, w * 2);
    HVX_Vector r = vloadu_partial_zero(src_r, w * 2);
    HVX_Vector bg = Merge16To8_HVX(g, b, shift);
    HVX_Vector ra = Merge16To8_HVX(a, r, shift);
    HVX_VectorPair argb = Q6_W_vshuff_VVR(ra, bg, -2);
    int dst_bytes = w * 4;
    vstoreu_partial(dst_argb, Q6_V_lo_W(argb),
                    dst_bytes > 128 ? 128 : dst_bytes);
    if (dst_bytes > 128) {
      vstoreu_partial(dst_argb + 128, Q6_V_hi_W(argb), dst_bytes - 128);
    }
    src_b += 64;
    src_g += 64;
    src_r += 64;
    dst_argb += 256;
    width -= 64;
  }
}
#endif  // LIBYUV_DISABLE_AR64

void SwapUVRow_HVX(const uint8_t* src_uv, uint8_t* dst_vu, int width) {
  HVX_Vector ctrl = Q6_Vb_vsplat_R(0x01);
  int bytes = width * 2;
  while (bytes >= 128) {
    HVX_Vector v = vloadu(src_uv);
    vstoreu(dst_vu, Q6_V_vdelta_VV(v, ctrl));
    src_uv += 128;
    dst_vu += 128;
    bytes -= 128;
  }
  if (bytes > 0) {
    HVX_Vector v = vloadu_partial_zero(src_uv, bytes);
    vstoreu_partial(dst_vu, Q6_V_vdelta_VV(v, ctrl), bytes);
  }
}

void InterpolateRow_HVX(uint8_t* dst_ptr,
                        const uint8_t* src_ptr,
                        ptrdiff_t src_stride,
                        int width,
                        int source_y_fraction) {
  int y1_fraction = source_y_fraction;
  int y0_fraction = 256 - y1_fraction;
  const uint8_t* src_ptr1 = src_ptr + src_stride;
  if (y1_fraction == 0) {
    CopyRow_HVX(src_ptr, dst_ptr, width);
    return;
  }
  if (y1_fraction == 128) {
    while (width >= 128) {
      HVX_Vector s0 = vloadu(src_ptr);
      HVX_Vector s1 = vloadu(src_ptr1);
      vstoreu(dst_ptr, Q6_Vub_vavg_VubVub_rnd(s0, s1));
      src_ptr += 128;
      src_ptr1 += 128;
      dst_ptr += 128;
      width -= 128;
    }
    if (width > 0) {
      HVX_Vector s0 = vloadu_partial_zero(src_ptr, width);
      HVX_Vector s1 = vloadu_partial_zero(src_ptr1, width);
      vstoreu_partial(dst_ptr, Q6_Vub_vavg_VubVub_rnd(s0, s1), width);
    }
    return;
  }
  uint32_t y0_32 = (uint32_t)y0_fraction * 0x01010101u;
  uint32_t y1_32 = (uint32_t)y1_fraction * 0x01010101u;
  HVX_Vector v128 = Q6_Vh_vsplat_R(128);
  while (width >= 128) {
    HVX_Vector s0 = vloadu(src_ptr);
    HVX_Vector s1 = vloadu(src_ptr1);
    HVX_VectorPair p = Q6_Wuh_vmpy_VubRub(s0, y0_32);
    p = Q6_Wuh_vmpyacc_WuhVubRub(p, s1, y1_32);
    HVX_Vector lo = Q6_Vuh_vadd_VuhVuh_sat(Q6_V_lo_W(p), v128);
    HVX_Vector hi = Q6_Vuh_vadd_VuhVuh_sat(Q6_V_hi_W(p), v128);
    vstoreu(dst_ptr, Q6_Vb_vshuffo_VbVb(hi, lo));
    src_ptr += 128;
    src_ptr1 += 128;
    dst_ptr += 128;
    width -= 128;
  }
  if (width > 0) {
    HVX_Vector s0 = vloadu_partial_zero(src_ptr, width);
    HVX_Vector s1 = vloadu_partial_zero(src_ptr1, width);
    HVX_VectorPair p = Q6_Wuh_vmpy_VubRub(s0, y0_32);
    p = Q6_Wuh_vmpyacc_WuhVubRub(p, s1, y1_32);
    HVX_Vector lo = Q6_Vuh_vadd_VuhVuh_sat(Q6_V_lo_W(p), v128);
    HVX_Vector hi = Q6_Vuh_vadd_VuhVuh_sat(Q6_V_hi_W(p), v128);
    vstoreu_partial(dst_ptr, Q6_Vb_vshuffo_VbVb(hi, lo), width);
  }
}

void InterpolateRow_16_HVX(uint16_t* dst_ptr,
                           const uint16_t* src_ptr,
                           ptrdiff_t src_stride,
                           int width,
                           int source_y_fraction) {
  int y1_fraction = source_y_fraction;
  int y0_fraction = 256 - y1_fraction;
  const uint16_t* src_ptr1 = src_ptr + src_stride;
  if (y1_fraction == 0) {
    CopyRow_16_HVX(src_ptr, dst_ptr, width);
    return;
  }
  if (y1_fraction == 128) {
    int bytes = width * 2;
    const uint8_t* s0_p = (const uint8_t*)src_ptr;
    const uint8_t* s1_p = (const uint8_t*)src_ptr1;
    uint8_t* d_p = (uint8_t*)dst_ptr;
    while (bytes >= 128) {
      HVX_Vector s0 = vloadu(s0_p);
      HVX_Vector s1 = vloadu(s1_p);
      vstoreu(d_p, Q6_Vuh_vavg_VuhVuh_rnd(s0, s1));
      s0_p += 128;
      s1_p += 128;
      d_p += 128;
      bytes -= 128;
    }
    if (bytes > 0) {
      HVX_Vector s0 = vloadu_partial_zero(s0_p, bytes);
      HVX_Vector s1 = vloadu_partial_zero(s1_p, bytes);
      vstoreu_partial(d_p, Q6_Vuh_vavg_VuhVuh_rnd(s0, s1), bytes);
    }
    return;
  }
  uint32_t y0_32 = ((uint32_t)y0_fraction << 16) | (uint32_t)y0_fraction;
  uint32_t y1_32 = ((uint32_t)y1_fraction << 16) | (uint32_t)y1_fraction;
  HVX_Vector v128 = Q6_V_vsplat_R(128);
  while (width >= 64) {
    HVX_Vector s0 = vloadu(src_ptr);
    HVX_Vector s1 = vloadu(src_ptr1);
    HVX_VectorPair p = Q6_Wuw_vmpy_VuhRuh(s0, y0_32);
    p = Q6_Wuw_vmpyacc_WuwVuhRuh(p, s1, y1_32);
    HVX_Vector lo = Q6_Vuw_vlsr_VuwR(Q6_Vw_vadd_VwVw(Q6_V_lo_W(p), v128), 8);
    HVX_Vector hi = Q6_Vuw_vlsr_VuwR(Q6_Vw_vadd_VwVw(Q6_V_hi_W(p), v128), 8);
    vstoreu(dst_ptr, Q6_Vh_vshuffe_VhVh(hi, lo));
    src_ptr += 64;
    src_ptr1 += 64;
    dst_ptr += 64;
    width -= 64;
  }
  if (width > 0) {
    int bytes = width * 2;
    HVX_Vector s0 = vloadu_partial_zero(src_ptr, bytes);
    HVX_Vector s1 = vloadu_partial_zero(src_ptr1, bytes);
    HVX_VectorPair p = Q6_Wuw_vmpy_VuhRuh(s0, y0_32);
    p = Q6_Wuw_vmpyacc_WuwVuhRuh(p, s1, y1_32);
    HVX_Vector lo = Q6_Vuw_vlsr_VuwR(Q6_Vw_vadd_VwVw(Q6_V_lo_W(p), v128), 8);
    HVX_Vector hi = Q6_Vuw_vlsr_VuwR(Q6_Vw_vadd_VwVw(Q6_V_hi_W(p), v128), 8);
    vstoreu_partial(dst_ptr, Q6_Vh_vshuffe_VhVh(hi, lo), bytes);
  }
}

void BlendPlaneRow_HVX(const uint8_t* src0,
                       const uint8_t* src1,
                       const uint8_t* alpha,
                       uint8_t* dst,
                       int width) {
  HVX_Vector v255 = Q6_Vh_vsplat_R(255);
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    HVX_Vector f = vloadu_partial_zero(src0, w);
    HVX_Vector b = vloadu_partial_zero(src1, w);
    HVX_Vector a = vloadu_partial_zero(alpha, w);
    HVX_Vector not_a = Q6_V_vnot_V(a);
    HVX_VectorPair p = Q6_Wuh_vmpy_VubVub(f, a);
    p = Q6_Wuh_vmpyacc_WuhVubVub(p, b, not_a);
    HVX_Vector lo = Q6_Vuh_vadd_VuhVuh_sat(Q6_V_lo_W(p), v255);
    HVX_Vector hi = Q6_Vuh_vadd_VuhVuh_sat(Q6_V_hi_W(p), v255);
    HVX_Vector out = Q6_Vb_vshuffo_VbVb(hi, lo);
    vstoreu_partial(dst, out, w);
    src0 += 128;
    src1 += 128;
    alpha += 128;
    dst += 128;
    width -= 128;
  }
}

void ARGBBlendRow_HVX(const uint8_t* src_argb,
                      const uint8_t* src_argb1,
                      uint8_t* dst_argb,
                      int width) {
  HVX_Vector v255 = Q6_Vh_vsplat_R(255);
  HVX_Vector v_alpha_mask = Q6_V_vsplat_R(0xFF000000u);
  int bytes = width * 4;
  while (bytes > 0) {
    int b_cnt = bytes >= 128 ? 128 : bytes;
    HVX_Vector fg = vloadu_partial_zero(src_argb, b_cnt);
    HVX_Vector bg = vloadu_partial_zero(src_argb1, b_cnt);
    HVX_Vector t = Q6_Vb_vshuffo_VbVb(fg, fg);
    HVX_Vector a_vec = Q6_Vh_vshuffo_VhVh(t, t);
    HVX_VectorPair p = Q6_Wuh_vmpy_VubVub(bg, a_vec);
    HVX_Vector lo = Q6_Vuh_vadd_VuhVuh_sat(Q6_V_lo_W(p), v255);
    HVX_Vector hi = Q6_Vuh_vadd_VuhVuh_sat(Q6_V_hi_W(p), v255);
    HVX_Vector atten_bg = Q6_Vb_vshuffo_VbVb(hi, lo);
    HVX_Vector scaled_bg = Q6_Vub_vsub_VubVub_sat(bg, atten_bg);
    HVX_Vector out = Q6_Vub_vadd_VubVub_sat(scaled_bg, fg);
    out = Q6_V_vor_VV(out, v_alpha_mask);
    vstoreu_partial(dst_argb, out, b_cnt);
    src_argb += 128;
    src_argb1 += 128;
    dst_argb += 128;
    bytes -= 128;
  }
}

void ARGBAlphaBlendRow_HVX(const uint8_t* src_argb0,
                           const uint8_t* src_argb1,
                           uint8_t* dst_argb,
                           int width) {
  HVX_Vector vzero = Q6_V_vzero();
  HVX_Vector v0001 = Q6_Vh_vsplat_R(1);
  HVX_Vector v00ff = Q6_Vh_vsplat_R(255);
  HVX_Vector vffff = Q6_Vh_vsplat_R(-1);
  HVX_Vector v_rgb_mask = Q6_V_vsplat_R(0x00FFFFFFu);
  int bytes = width * 4;
  while (bytes > 0) {
    int b_cnt = bytes >= 128 ? 128 : bytes;
    HVX_Vector fg = vloadu_partial_zero(src_argb0, b_cnt);
    HVX_Vector bg = vloadu_partial_zero(src_argb1, b_cnt);

    // Broadcast sa and da to all 4 byte lanes of each 32-bit pixel.
    HVX_Vector t_fg = Q6_Vb_vshuffo_VbVb(fg, fg);
    HVX_Vector sa_vec = Q6_Vh_vshuffo_VhVh(t_fg, t_fg);
    HVX_Vector t_bg = Q6_Vb_vshuffo_VbVb(bg, bg);
    HVX_Vector da_vec = Q6_Vh_vshuffo_VhVh(t_bg, t_bg);

    // Both uint16_t halfwords of each pixel hold sa and da (0..255).
    HVX_Vector sa16 = Q6_V_vand_VV(sa_vec, v00ff);
    HVX_Vector da16 = Q6_V_vand_VV(da_vec, v00ff);

    // x = da * sa in both uint16_t halfwords of each pixel.
    HVX_Vector x = Q6_V_lo_W(Q6_Wuh_vmpy_VubVub(da_vec, sa_vec));
    // prod_div255 = (x + 1 + (x >> 8)) >> 8.
    HVX_Vector prod_div255 = Q6_Vuh_vlsr_VuhR(
        Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(x, v0001), Q6_Vuh_vlsr_VuhR(x, 8)), 8);
    // out_a = da + sa - (da * sa) / 255.
    HVX_Vector out_a16 =
        Q6_Vh_vadd_VhVh(da16, Q6_Vh_vsub_VhVh(sa16, prod_div255));

    // 8-step restoring division: ratio = (da == 0) ? 255 : (sa * 255) / out_a.
    HVX_Vector rem = Q6_Vh_vsub_VhVh(Q6_Vh_vasl_VhR(sa16, 8), sa16);
    HVX_VectorPred q_da_zero = Q6_Q_vcmp_eq_VhVh(da16, vzero);
    rem = Q6_V_vmux_QVV(q_da_zero, vffff, rem);
    HVX_Vector ratio = vzero;

    for (int bit = 7; bit >= 0; --bit) {
      HVX_Vector d_sh = Q6_Vh_vasl_VhR(out_a16, bit);
      HVX_VectorPred q_gt = Q6_Q_vcmp_gt_VuhVuh(d_sh, rem);
      rem = Q6_V_vmux_QVV(q_gt, rem, Q6_Vh_vsub_VhVh(rem, d_sh));
      ratio = Q6_V_vmux_QVV(q_gt, ratio,
                            Q6_V_vor_VV(ratio, Q6_Vb_vsplat_R(1 << bit)));
    }

    // Exact RGB lerp: (bg * (255 - ratio) + fg * ratio) / 255.
    HVX_Vector inv_ratio = Q6_V_vnot_V(ratio);
    HVX_VectorPair p_rgb = Q6_Wuh_vmpy_VubVub(fg, ratio);
    p_rgb = Q6_Wuh_vmpyacc_WuhVubVub(p_rgb, bg, inv_ratio);
    HVX_Vector lo = Q6_V_lo_W(p_rgb);
    HVX_Vector hi = Q6_V_hi_W(p_rgb);
    lo = Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(lo, v0001), Q6_Vuh_vlsr_VuhR(lo, 8));
    hi = Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(hi, v0001), Q6_Vuh_vlsr_VuhR(hi, 8));
    HVX_Vector out = Q6_Vb_vshuffo_VbVb(hi, lo);
    out =
        Q6_V_vor_VV(Q6_V_vand_VV(out, v_rgb_mask), Q6_Vw_vasl_VwR(out_a16, 24));
    vstoreu_partial(dst_argb, out, b_cnt);
    src_argb0 += 128;
    src_argb1 += 128;
    dst_argb += 128;
    bytes -= 128;
  }
}

void ARGBAttenuateRow_HVX(const uint8_t* src_argb,
                          uint8_t* dst_argb,
                          int width) {
  HVX_Vector v255 = Q6_Vh_vsplat_R(255);
  HVX_Vector v_rgb_mask = Q6_V_vsplat_R(0x00FFFFFFu);
  HVX_Vector v_a_mask = Q6_V_vsplat_R(0xFF000000u);
  int bytes = width * 4;
  while (bytes > 0) {
    int b_cnt = bytes >= 128 ? 128 : bytes;
    HVX_Vector src = vloadu_partial_zero(src_argb, b_cnt);
    HVX_Vector t = Q6_Vb_vshuffo_VbVb(src, src);
    HVX_Vector a_vec = Q6_Vh_vshuffo_VhVh(t, t);
    HVX_VectorPair p = Q6_Wuh_vmpy_VubVub(src, a_vec);
    HVX_Vector lo = Q6_Vuh_vadd_VuhVuh_sat(Q6_V_lo_W(p), v255);
    HVX_Vector hi = Q6_Vuh_vadd_VuhVuh_sat(Q6_V_hi_W(p), v255);
    HVX_Vector out = Q6_Vb_vshuffo_VbVb(hi, lo);
    out =
        Q6_V_vor_VV(Q6_V_vand_VV(out, v_rgb_mask), Q6_V_vand_VV(src, v_a_mask));
    vstoreu_partial(dst_argb, out, b_cnt);
    src_argb += 128;
    dst_argb += 128;
    bytes -= 128;
  }
}

void ARGBUnattenuateRow_HVX(const uint8_t* src_argb,
                            uint8_t* dst_argb,
                            int width) {
  HVX_Vector v255 = Q6_Vh_vsplat_R(255);
  HVX_Vector v_a_mask = Q6_V_vsplat_R(0xFF000000u);
  HVX_Vector tbl0 = Q6_Vh_vshuff_Vh(vloadu(&fixed_invtbl16[0]));
  HVX_Vector tbl1 = Q6_Vh_vshuff_Vh(vloadu(&fixed_invtbl16[64]));
  HVX_Vector tbl2 = Q6_Vh_vshuff_Vh(vloadu(&fixed_invtbl16[128]));
  HVX_Vector tbl3 = Q6_Vh_vshuff_Vh(vloadu(&fixed_invtbl16[192]));
  int bytes = width * 4;
  while (bytes > 0) {
    int b_cnt = bytes >= 128 ? 128 : bytes;
    HVX_Vector src = vloadu_partial_zero(src_argb, b_cnt);
    HVX_Vector t = Q6_Vb_vshuffo_VbVb(src, src);
    HVX_Vector a_idx = Q6_V_vor_VV(Q6_Vh_vshuffo_VhVh(t, t), v_a_mask);

    HVX_VectorPair ia = Q6_Wh_vlut16_VbVhR(a_idx, tbl0, 0);
    ia = Q6_Wh_vlut16or_WhVbVhR(ia, a_idx, tbl0, 1);
    ia = Q6_Wh_vlut16or_WhVbVhR(ia, a_idx, tbl0, 2);
    ia = Q6_Wh_vlut16or_WhVbVhR(ia, a_idx, tbl0, 3);
    ia = Q6_Wh_vlut16or_WhVbVhR(ia, a_idx, tbl1, 4);
    ia = Q6_Wh_vlut16or_WhVbVhR(ia, a_idx, tbl1, 5);
    ia = Q6_Wh_vlut16or_WhVbVhR(ia, a_idx, tbl1, 6);
    ia = Q6_Wh_vlut16or_WhVbVhR(ia, a_idx, tbl1, 7);
    ia = Q6_Wh_vlut16or_WhVbVhR(ia, a_idx, tbl2, 8);
    ia = Q6_Wh_vlut16or_WhVbVhR(ia, a_idx, tbl2, 9);
    ia = Q6_Wh_vlut16or_WhVbVhR(ia, a_idx, tbl2, 10);
    ia = Q6_Wh_vlut16or_WhVbVhR(ia, a_idx, tbl2, 11);
    ia = Q6_Wh_vlut16or_WhVbVhR(ia, a_idx, tbl3, 12);
    ia = Q6_Wh_vlut16or_WhVbVhR(ia, a_idx, tbl3, 13);
    ia = Q6_Wh_vlut16or_WhVbVhR(ia, a_idx, tbl3, 14);
    ia = Q6_Wh_vlut16or_WhVbVhR(ia, a_idx, tbl3, 15);

    HVX_VectorPair w_src = Q6_Wuh_vzxt_Vub(src);
    HVX_Vector f_even = Q6_V_lo_W(w_src);
    HVX_Vector f_odd = Q6_V_hi_W(w_src);
    f_even = Q6_V_vor_VV(f_even, Q6_Vh_vasl_VhR(f_even, 8));
    f_odd = Q6_V_vor_VV(f_odd, Q6_Vh_vasl_VhR(f_odd, 8));

    HVX_Vector res_even = Q6_Vuh_vmin_VuhVuh(
        Q6_Vuh_vmpy_VuhVuh_rs16(f_even, Q6_V_lo_W(ia)), v255);
    HVX_Vector res_odd = Q6_Vuh_vmin_VuhVuh(
        Q6_Vuh_vmpy_VuhVuh_rs16(f_odd, Q6_V_hi_W(ia)), v255);
    HVX_Vector out = Q6_Vb_vshuffe_VbVb(res_odd, res_even);
    vstoreu_partial(dst_argb, out, b_cnt);
    src_argb += 128;
    dst_argb += 128;
    bytes -= 128;
  }
}

void ARGBMultiplyRow_HVX(const uint8_t* src_argb,
                         const uint8_t* src_argb1,
                         uint8_t* dst_argb,
                         int width) {
  HVX_Vector v128 = Q6_Vh_vsplat_R(128);
  int bytes = width * 4;
  while (bytes > 0) {
    int b_cnt = bytes >= 128 ? 128 : bytes;
    HVX_Vector s0 = vloadu_partial_zero(src_argb, b_cnt);
    HVX_Vector s1 = vloadu_partial_zero(src_argb1, b_cnt);
    HVX_VectorPair p = Q6_Wuh_vmpy_VubVub(s0, s1);
    HVX_Vector lo = Q6_Vuh_vadd_VuhVuh_sat(Q6_V_lo_W(p), v128);
    HVX_Vector hi = Q6_Vuh_vadd_VuhVuh_sat(Q6_V_hi_W(p), v128);
    HVX_Vector out = Q6_Vb_vshuffo_VbVb(hi, lo);
    vstoreu_partial(dst_argb, out, b_cnt);
    src_argb += 128;
    src_argb1 += 128;
    dst_argb += 128;
    bytes -= 128;
  }
}

void ARGBAddRow_HVX(const uint8_t* src_argb,
                    const uint8_t* src_argb1,
                    uint8_t* dst_argb,
                    int width) {
  int bytes = width * 4;
  while (bytes > 0) {
    int b_cnt = bytes >= 128 ? 128 : bytes;
    HVX_Vector s0 = vloadu_partial_zero(src_argb, b_cnt);
    HVX_Vector s1 = vloadu_partial_zero(src_argb1, b_cnt);
    vstoreu_partial(dst_argb, Q6_Vub_vadd_VubVub_sat(s0, s1), b_cnt);
    src_argb += 128;
    src_argb1 += 128;
    dst_argb += 128;
    bytes -= 128;
  }
}

void ARGBSubtractRow_HVX(const uint8_t* src_argb,
                         const uint8_t* src_argb1,
                         uint8_t* dst_argb,
                         int width) {
  int bytes = width * 4;
  while (bytes > 0) {
    int b_cnt = bytes >= 128 ? 128 : bytes;
    HVX_Vector s0 = vloadu_partial_zero(src_argb, b_cnt);
    HVX_Vector s1 = vloadu_partial_zero(src_argb1, b_cnt);
    vstoreu_partial(dst_argb, Q6_Vub_vsub_VubVub_sat(s0, s1), b_cnt);
    src_argb += 128;
    src_argb1 += 128;
    dst_argb += 128;
    bytes -= 128;
  }
}

void ARGBExtractAlphaRow_HVX(const uint8_t* src_argb,
                             uint8_t* dst_a,
                             int width) {
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    int src_bytes = w * 4;
    HVX_Vector s0 =
        vloadu_partial_zero(src_argb, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector s1 =
        src_bytes > 128
            ? vloadu_partial_zero(src_argb + 128,
                                  src_bytes > 256 ? 128 : src_bytes - 128)
            : Q6_V_vzero();
    HVX_Vector s2 =
        src_bytes > 256
            ? vloadu_partial_zero(src_argb + 256,
                                  src_bytes > 384 ? 128 : src_bytes - 256)
            : Q6_V_vzero();
    HVX_Vector s3 = src_bytes > 384
                        ? vloadu_partial_zero(src_argb + 384, src_bytes - 384)
                        : Q6_V_vzero();
    HVX_Vector ga01 = Q6_V_hi_W(Q6_W_vdeal_VVR(s1, s0, -1));
    HVX_Vector ga23 = Q6_V_hi_W(Q6_W_vdeal_VVR(s3, s2, -1));
    HVX_Vector a = Q6_V_hi_W(Q6_W_vdeal_VVR(ga23, ga01, -1));
    vstoreu_partial(dst_a, a, w);
    src_argb += 512;
    dst_a += 128;
    width -= 128;
  }
}

void ARGBCopyAlphaRow_HVX(const uint8_t* src, uint8_t* dst, int width) {
  HVX_VectorPred q_alpha =
      Q6_Q_vcmp_gt_VubVub(Q6_V_vsplat_R(0x01000000u), Q6_V_vzero());
  int bytes = width * 4;
  while (bytes >= 128) {
    HVX_Vector s = vloadu(src);
    HVX_Vector d = vloadu(dst);
    vstoreu(dst, Q6_V_vmux_QVV(q_alpha, s, d));
    src += 128;
    dst += 128;
    bytes -= 128;
  }
  if (bytes > 0) {
    HVX_Vector s = vloadu_partial_zero(src, bytes);
    HVX_Vector d = vloadu_partial_zero(dst, bytes);
    vstoreu_partial(dst, Q6_V_vmux_QVV(q_alpha, s, d), bytes);
  }
}

void ARGBCopyYToAlphaRow_HVX(const uint8_t* src, uint8_t* dst, int width) {
  HVX_Vector v_rgb_mask = Q6_V_vsplat_R(0x00FFFFFFu);
  HVX_Vector z = Q6_V_vzero();
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    HVX_Vector y = vloadu_partial_zero(src, w);
    HVX_VectorPair ga = Q6_W_vshuff_VVR(y, z, -1);
    HVX_VectorPair p01 = Q6_W_vshuff_VVR(Q6_V_lo_W(ga), z, -1);
    HVX_VectorPair p23 = Q6_W_vshuff_VVR(Q6_V_hi_W(ga), z, -1);
    int dst_bytes = w * 4;
    int b0 = dst_bytes > 128 ? 128 : dst_bytes;
    HVX_Vector d0 = vloadu_partial_zero(dst, b0);
    vstoreu_partial(
        dst, Q6_V_vor_VV(Q6_V_vand_VV(d0, v_rgb_mask), Q6_V_lo_W(p01)), b0);
    if (dst_bytes > 128) {
      int b1 = dst_bytes > 256 ? 128 : dst_bytes - 128;
      HVX_Vector d1 = vloadu_partial_zero(dst + 128, b1);
      vstoreu_partial(dst + 128,
                      Q6_V_vor_VV(Q6_V_vand_VV(d1, v_rgb_mask), Q6_V_hi_W(p01)),
                      b1);
    }
    if (dst_bytes > 256) {
      int b2 = dst_bytes > 384 ? 128 : dst_bytes - 256;
      HVX_Vector d2 = vloadu_partial_zero(dst + 256, b2);
      vstoreu_partial(dst + 256,
                      Q6_V_vor_VV(Q6_V_vand_VV(d2, v_rgb_mask), Q6_V_lo_W(p23)),
                      b2);
    }
    if (dst_bytes > 384) {
      int b3 = dst_bytes - 384;
      HVX_Vector d3 = vloadu_partial_zero(dst + 384, b3);
      vstoreu_partial(dst + 384,
                      Q6_V_vor_VV(Q6_V_vand_VV(d3, v_rgb_mask), Q6_V_hi_W(p23)),
                      b3);
    }
    src += 128;
    dst += 512;
    width -= 128;
  }
}

void Convert16To8Row_HVX(const uint16_t* src_y,
                         uint8_t* dst_y,
                         int scale,
                         int width) {
  uint32_t scale32 = ((uint32_t)(uint16_t)scale << 16) | (uint16_t)scale;
  HVX_Vector v255 = Q6_Vh_vsplat_R(255);
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    int src_bytes = w * 2;
    HVX_Vector s0 =
        vloadu_partial_zero(src_y, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector s1 =
        src_bytes > 128
            ? vloadu_partial_zero((const uint8_t*)src_y + 128, src_bytes - 128)
            : Q6_V_vzero();
    HVX_VectorPair p0 = Q6_Wuw_vmpy_VuhRuh(s0, scale32);
    HVX_VectorPair p1 = Q6_Wuw_vmpy_VuhRuh(s1, scale32);
    HVX_Vector h0 = Q6_Vuh_vmin_VuhVuh(
        Q6_Vh_vshuffo_VhVh(Q6_V_hi_W(p0), Q6_V_lo_W(p0)), v255);
    HVX_Vector h1 = Q6_Vuh_vmin_VuhVuh(
        Q6_Vh_vshuffo_VhVh(Q6_V_hi_W(p1), Q6_V_lo_W(p1)), v255);
    HVX_Vector out = Q6_Vb_vpacke_VhVh(h1, h0);
    vstoreu_partial(dst_y, out, w);
    src_y += 128;
    dst_y += 128;
    width -= 128;
  }
}

void Convert16To8MSBRow_HVX(const uint16_t* src_y, uint8_t* dst_y, int width) {
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    int src_bytes = w * 2;
    HVX_Vector s0 =
        vloadu_partial_zero(src_y, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector s1 =
        src_bytes > 128
            ? vloadu_partial_zero((const uint8_t*)src_y + 128, src_bytes - 128)
            : Q6_V_vzero();
    vstoreu_partial(dst_y, Q6_Vb_vpacko_VhVh(s1, s0), w);
    src_y += 128;
    dst_y += 128;
    width -= 128;
  }
}

void Convert8To16Row_HVX(const uint8_t* src_y,
                         uint16_t* dst_y,
                         int bits,
                         int width) {
  int shift = 16 - bits;
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    HVX_Vector s = vloadu_partial_zero(src_y, w);
    HVX_VectorPair d16 = Q6_W_vshuff_VVR(s, s, -1);
    HVX_Vector d0 = Q6_Vuh_vlsr_VuhR(Q6_V_lo_W(d16), shift);
    HVX_Vector d1 = Q6_Vuh_vlsr_VuhR(Q6_V_hi_W(d16), shift);
    int dst_bytes = w * 2;
    vstoreu_partial(dst_y, d0, dst_bytes > 128 ? 128 : dst_bytes);
    if (dst_bytes > 128) {
      vstoreu_partial((uint8_t*)dst_y + 128, d1, dst_bytes - 128);
    }
    src_y += 128;
    dst_y += 128;
    width -= 128;
  }
}

void Convert8To8Row_HVX(const uint8_t* src_y,
                        uint8_t* dst_y,
                        int scale,
                        int bias,
                        int width) {
  uint32_t scale32 = (uint32_t)(uint8_t)scale * 0x01010101u;
  HVX_Vector vbias = Q6_Vb_vsplat_R(bias);
  while (width >= 128) {
    HVX_Vector s = vloadu(src_y);
    HVX_VectorPair p = Q6_Wuh_vmpy_VubRub(s, scale32);
    HVX_Vector out =
        Q6_Vb_vadd_VbVb(Q6_Vb_vshuffo_VbVb(Q6_V_hi_W(p), Q6_V_lo_W(p)), vbias);
    vstoreu(dst_y, out);
    src_y += 128;
    dst_y += 128;
    width -= 128;
  }
  if (width > 0) {
    HVX_Vector s = vloadu_partial_zero(src_y, width);
    HVX_VectorPair p = Q6_Wuh_vmpy_VubRub(s, scale32);
    HVX_Vector out =
        Q6_Vb_vadd_VbVb(Q6_Vb_vshuffo_VbVb(Q6_V_hi_W(p), Q6_V_lo_W(p)), vbias);
    vstoreu_partial(dst_y, out, width);
  }
}

void MultiplyRow_16_HVX(const uint16_t* src_y,
                        uint16_t* dst_y,
                        int scale,
                        int width) {
  uint32_t scale32 = ((uint32_t)(uint16_t)scale << 16) | (uint16_t)scale;
  while (width > 0) {
    int w = width >= 64 ? 64 : width;
    int bytes = w * 2;
    HVX_Vector s = vloadu_partial_zero(src_y, bytes);
    HVX_VectorPair p = Q6_Wuw_vmpy_VuhRuh(s, scale32);
    HVX_Vector out = Q6_Vh_vshuffe_VhVh(Q6_V_hi_W(p), Q6_V_lo_W(p));
    vstoreu_partial(dst_y, out, bytes);
    src_y += 64;
    dst_y += 64;
    width -= 64;
  }
}

void DivideRow_16_HVX(const uint16_t* src_y,
                      uint16_t* dst_y,
                      int scale,
                      int width) {
  if (scale == 65536) {  // Divide by 1, so do copy.
    if (src_y != dst_y) {
      CopyRow_16_HVX(src_y, dst_y, width);
    }
    return;
  }
  uint32_t scale32 = ((uint32_t)(uint16_t)scale << 16) | (uint16_t)scale;
  while (width >= 64) {
    HVX_Vector s = vloadu(src_y);
    HVX_VectorPair p = Q6_Wuw_vmpy_VuhRuh(s, scale32);
    vstoreu(dst_y, Q6_Vh_vshuffo_VhVh(Q6_V_hi_W(p), Q6_V_lo_W(p)));
    src_y += 64;
    dst_y += 64;
    width -= 64;
  }
  if (width > 0) {
    int bytes = width * 2;
    HVX_Vector s = vloadu_partial_zero(src_y, bytes);
    HVX_VectorPair p = Q6_Wuw_vmpy_VuhRuh(s, scale32);
    vstoreu_partial(dst_y, Q6_Vh_vshuffo_VhVh(Q6_V_hi_W(p), Q6_V_lo_W(p)),
                    bytes);
  }
}

void HalfRow_16To8_HVX(const uint16_t* src_uv,
                       ptrdiff_t src_uv_stride,
                       uint8_t* dst_uv,
                       int scale,
                       int width) {
  uint32_t scale32 = ((uint32_t)(uint16_t)scale << 16) | (uint16_t)scale;
  HVX_Vector v255 = Q6_Vh_vsplat_R(255);
  const uint16_t* src_uv1 = src_uv + src_uv_stride;
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    int src_bytes = w * 2;
    HVX_Vector s0 =
        vloadu_partial_zero(src_uv, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector s1 =
        src_bytes > 128
            ? vloadu_partial_zero((const uint8_t*)src_uv + 128, src_bytes - 128)
            : Q6_V_vzero();
    HVX_Vector t0 =
        vloadu_partial_zero(src_uv1, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector t1 = src_bytes > 128
                        ? vloadu_partial_zero((const uint8_t*)src_uv1 + 128,
                                              src_bytes - 128)
                        : Q6_V_vzero();
    HVX_Vector a0 = Q6_Vuh_vavg_VuhVuh_rnd(s0, t0);
    HVX_Vector a1 = Q6_Vuh_vavg_VuhVuh_rnd(s1, t1);
    HVX_VectorPair p0 = Q6_Wuw_vmpy_VuhRuh(a0, scale32);
    HVX_VectorPair p1 = Q6_Wuw_vmpy_VuhRuh(a1, scale32);
    HVX_Vector h0 = Q6_Vuh_vmin_VuhVuh(
        Q6_Vh_vshuffo_VhVh(Q6_V_hi_W(p0), Q6_V_lo_W(p0)), v255);
    HVX_Vector h1 = Q6_Vuh_vmin_VuhVuh(
        Q6_Vh_vshuffo_VhVh(Q6_V_hi_W(p1), Q6_V_lo_W(p1)), v255);
    HVX_Vector out = Q6_Vb_vpacke_VhVh(h1, h0);
    vstoreu_partial(dst_uv, out, w);
    src_uv += 128;
    src_uv1 += 128;
    dst_uv += 128;
    width -= 128;
  }
}

// 2x2 box filter of two pairs of 16 bit source vectors, scaled:
// (((s[0] + s[1] + t[0] + t[1] + 2) >> 2) * scale) >> 16.
// Returns 64 results as 16 bit lanes: the 32 results of s0/t0 in the even
// lanes and the 32 results of s1/t1 in the odd lanes.
static __inline HVX_Vector HalfWidth16To8_HVX(HVX_Vector s0,
                                              HVX_Vector s1,
                                              HVX_Vector t0,
                                              HVX_Vector t1,
                                              HVX_Vector vscale) {
  // Widening vertical add: even columns in lo, odd columns in hi.
  HVX_VectorPair c0 = Q6_Ww_vadd_VuhVuh(s0, t0);
  HVX_VectorPair c1 = Q6_Ww_vadd_VuhVuh(s1, t1);
  HVX_Vector sum0 = Q6_Vw_vadd_VwVw(Q6_V_lo_W(c0), Q6_V_hi_W(c0));
  HVX_Vector sum1 = Q6_Vw_vadd_VwVw(Q6_V_lo_W(c1), Q6_V_hi_W(c1));
  // (sum + 2) >> 2 narrowed to 16 bit: sum0 to even lanes, sum1 to odd lanes.
  HVX_Vector avg = Q6_Vuh_vasr_VwVwR_rnd_sat(sum1, sum0, 2);
  return Q6_Vuh_vmpy_VuhVuh_rs16(avg, vscale);
}

// scale is 1 << (24 - depth) and must not exceed 32768 (depth 9 or more).
void HalfWidthRow_16To8_HVX(const uint16_t* src_uv,
                            ptrdiff_t src_uv_stride,
                            uint8_t* dst_uv,
                            int scale,
                            int width) {
  const uint8_t* s = (const uint8_t*)src_uv;
  const uint8_t* t = (const uint8_t*)(src_uv + src_uv_stride);
  HVX_Vector vscale = Q6_Vh_vsplat_R(scale);
  // Each 128 byte source vector makes 32 pixels.  Vectors 0 and 2 are paired
  // and vectors 1 and 3 are paired, so that after packing to bytes a single
  // deal of even and odd bytes puts the 128 pixels in order.
  while (width >= 128) {
    HVX_Vector h0 = HalfWidth16To8_HVX(vloadu(s), vloadu(s + 256), vloadu(t),
                                       vloadu(t + 256), vscale);
    HVX_Vector h1 =
        HalfWidth16To8_HVX(vloadu(s + 128), vloadu(s + 384), vloadu(t + 128),
                           vloadu(t + 384), vscale);
    vstoreu(dst_uv, Q6_Vb_vdeal_Vb(Q6_Vub_vpack_VhVh_sat(h1, h0)));
    s += 512;
    t += 512;
    dst_uv += 128;
    width -= 128;
  }
  if (width > 0) {
    // Source bytes per row.  vloadu_partial_zero() returns zero without
    // reading when its length is 0 or less.
    int n = width * 4;
    HVX_Vector h0 = HalfWidth16To8_HVX(
        vloadu_partial_zero(s, n), vloadu_partial_zero(s + 256, n - 256),
        vloadu_partial_zero(t, n), vloadu_partial_zero(t + 256, n - 256),
        vscale);
    HVX_Vector h1 =
        HalfWidth16To8_HVX(vloadu_partial_zero(s + 128, n - 128),
                           vloadu_partial_zero(s + 384, n - 384),
                           vloadu_partial_zero(t + 128, n - 128),
                           vloadu_partial_zero(t + 384, n - 384), vscale);
    vstoreu_partial(dst_uv, Q6_Vb_vdeal_Vb(Q6_Vub_vpack_VhVh_sat(h1, h0)),
                    width);
  }
}

void HalfWidthRow_16To8_Odd_HVX(const uint16_t* src_uv,
                                ptrdiff_t src_uv_stride,
                                uint8_t* dst_uv,
                                int scale,
                                int width) {
  int n = width - 1;
  if (n > 0) {
    HalfWidthRow_16To8_HVX(src_uv, src_uv_stride, dst_uv, scale, n);
    src_uv += (ptrdiff_t)n * 2;
    dst_uv += n;
  }
  HalfWidthRow_16To8_Odd_C(src_uv, src_uv_stride, dst_uv, scale, 1);
}

void YUY2ToYRow_HVX(const uint8_t* src_yuy2, uint8_t* dst_y, int width) {
  while (width >= 128) {
    HVX_Vector s0 = vloadu(src_yuy2);
    HVX_Vector s1 = vloadu(src_yuy2 + 128);
    vstoreu(dst_y, Q6_V_lo_W(Q6_W_vdeal_VVR(s1, s0, -1)));
    src_yuy2 += 256;
    dst_y += 128;
    width -= 128;
  }
  if (width > 0) {
    int src_bytes = width * 2;
    HVX_Vector s0 =
        vloadu_partial_zero(src_yuy2, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector s1 = src_bytes > 128
                        ? vloadu_partial_zero(src_yuy2 + 128, src_bytes - 128)
                        : Q6_V_vzero();
    vstoreu_partial(dst_y, Q6_V_lo_W(Q6_W_vdeal_VVR(s1, s0, -1)), width);
  }
}

void YUY2ToUV422Row_HVX(const uint8_t* src_yuy2,
                        uint8_t* dst_u,
                        uint8_t* dst_v,
                        int width) {
  int uv_width = (width + 1) >> 1;
  while (uv_width >= 128) {
    HVX_Vector s0 = vloadu(src_yuy2);
    HVX_Vector s1 = vloadu(src_yuy2 + 128);
    HVX_Vector s2 = vloadu(src_yuy2 + 256);
    HVX_Vector s3 = vloadu(src_yuy2 + 384);
    HVX_Vector uv0 = Q6_V_hi_W(Q6_W_vdeal_VVR(s1, s0, -1));
    HVX_Vector uv1 = Q6_V_hi_W(Q6_W_vdeal_VVR(s3, s2, -1));
    HVX_VectorPair u_v = Q6_W_vdeal_VVR(uv1, uv0, -1);
    vstoreu(dst_u, Q6_V_lo_W(u_v));
    vstoreu(dst_v, Q6_V_hi_W(u_v));
    src_yuy2 += 512;
    dst_u += 128;
    dst_v += 128;
    uv_width -= 128;
  }
  if (uv_width > 0) {
    int src_bytes = uv_width * 4;
    HVX_Vector s0 =
        vloadu_partial_zero(src_yuy2, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector s1 =
        src_bytes > 128
            ? vloadu_partial_zero(src_yuy2 + 128,
                                  src_bytes > 256 ? 128 : src_bytes - 128)
            : Q6_V_vzero();
    HVX_Vector s2 =
        src_bytes > 256
            ? vloadu_partial_zero(src_yuy2 + 256,
                                  src_bytes > 384 ? 128 : src_bytes - 256)
            : Q6_V_vzero();
    HVX_Vector s3 = src_bytes > 384
                        ? vloadu_partial_zero(src_yuy2 + 384, src_bytes - 384)
                        : Q6_V_vzero();
    HVX_Vector uv0 = Q6_V_hi_W(Q6_W_vdeal_VVR(s1, s0, -1));
    HVX_Vector uv1 = Q6_V_hi_W(Q6_W_vdeal_VVR(s3, s2, -1));
    HVX_VectorPair u_v = Q6_W_vdeal_VVR(uv1, uv0, -1);
    vstoreu_partial(dst_u, Q6_V_lo_W(u_v), uv_width);
    vstoreu_partial(dst_v, Q6_V_hi_W(u_v), uv_width);
  }
}

void YUY2ToUVRow_HVX(const uint8_t* src_yuy2,
                     int src_stride_yuy2,
                     uint8_t* dst_u,
                     uint8_t* dst_v,
                     int width) {
  const uint8_t* src_yuy2_1 = src_yuy2 + src_stride_yuy2;
  int uv_width = (width + 1) >> 1;
  while (uv_width >= 128) {
    HVX_Vector a0 =
        Q6_Vub_vavg_VubVub_rnd(vloadu(src_yuy2), vloadu(src_yuy2_1));
    HVX_Vector a1 = Q6_Vub_vavg_VubVub_rnd(vloadu(src_yuy2 + 128),
                                           vloadu(src_yuy2_1 + 128));
    HVX_Vector a2 = Q6_Vub_vavg_VubVub_rnd(vloadu(src_yuy2 + 256),
                                           vloadu(src_yuy2_1 + 256));
    HVX_Vector a3 = Q6_Vub_vavg_VubVub_rnd(vloadu(src_yuy2 + 384),
                                           vloadu(src_yuy2_1 + 384));
    HVX_Vector uv0 = Q6_V_hi_W(Q6_W_vdeal_VVR(a1, a0, -1));
    HVX_Vector uv1 = Q6_V_hi_W(Q6_W_vdeal_VVR(a3, a2, -1));
    HVX_VectorPair u_v = Q6_W_vdeal_VVR(uv1, uv0, -1);
    vstoreu(dst_u, Q6_V_lo_W(u_v));
    vstoreu(dst_v, Q6_V_hi_W(u_v));
    src_yuy2 += 512;
    src_yuy2_1 += 512;
    dst_u += 128;
    dst_v += 128;
    uv_width -= 128;
  }
  if (uv_width > 0) {
    int src_bytes = uv_width * 4;
    HVX_Vector s0 =
        vloadu_partial_zero(src_yuy2, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector t0 =
        vloadu_partial_zero(src_yuy2_1, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector a0 = Q6_Vub_vavg_VubVub_rnd(s0, t0);
    HVX_Vector a1 = Q6_V_vzero();
    HVX_Vector a2 = Q6_V_vzero();
    HVX_Vector a3 = Q6_V_vzero();
    if (src_bytes > 128) {
      int n = src_bytes > 256 ? 128 : src_bytes - 128;
      a1 = Q6_Vub_vavg_VubVub_rnd(vloadu_partial_zero(src_yuy2 + 128, n),
                                  vloadu_partial_zero(src_yuy2_1 + 128, n));
    }
    if (src_bytes > 256) {
      int n = src_bytes > 384 ? 128 : src_bytes - 256;
      a2 = Q6_Vub_vavg_VubVub_rnd(vloadu_partial_zero(src_yuy2 + 256, n),
                                  vloadu_partial_zero(src_yuy2_1 + 256, n));
    }
    if (src_bytes > 384) {
      int n = src_bytes - 384;
      a3 = Q6_Vub_vavg_VubVub_rnd(vloadu_partial_zero(src_yuy2 + 384, n),
                                  vloadu_partial_zero(src_yuy2_1 + 384, n));
    }
    HVX_Vector uv0 = Q6_V_hi_W(Q6_W_vdeal_VVR(a1, a0, -1));
    HVX_Vector uv1 = Q6_V_hi_W(Q6_W_vdeal_VVR(a3, a2, -1));
    HVX_VectorPair u_v = Q6_W_vdeal_VVR(uv1, uv0, -1);
    vstoreu_partial(dst_u, Q6_V_lo_W(u_v), uv_width);
    vstoreu_partial(dst_v, Q6_V_hi_W(u_v), uv_width);
  }
}

void UYVYToYRow_HVX(const uint8_t* src_uyvy, uint8_t* dst_y, int width) {
  while (width >= 128) {
    HVX_Vector s0 = vloadu(src_uyvy);
    HVX_Vector s1 = vloadu(src_uyvy + 128);
    vstoreu(dst_y, Q6_V_hi_W(Q6_W_vdeal_VVR(s1, s0, -1)));
    src_uyvy += 256;
    dst_y += 128;
    width -= 128;
  }
  if (width > 0) {
    int src_bytes = width * 2;
    HVX_Vector s0 =
        vloadu_partial_zero(src_uyvy, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector s1 = src_bytes > 128
                        ? vloadu_partial_zero(src_uyvy + 128, src_bytes - 128)
                        : Q6_V_vzero();
    vstoreu_partial(dst_y, Q6_V_hi_W(Q6_W_vdeal_VVR(s1, s0, -1)), width);
  }
}

void UYVYToUV422Row_HVX(const uint8_t* src_uyvy,
                        uint8_t* dst_u,
                        uint8_t* dst_v,
                        int width) {
  int uv_width = (width + 1) >> 1;
  while (uv_width >= 128) {
    HVX_Vector s0 = vloadu(src_uyvy);
    HVX_Vector s1 = vloadu(src_uyvy + 128);
    HVX_Vector s2 = vloadu(src_uyvy + 256);
    HVX_Vector s3 = vloadu(src_uyvy + 384);
    HVX_Vector uv0 = Q6_V_lo_W(Q6_W_vdeal_VVR(s1, s0, -1));
    HVX_Vector uv1 = Q6_V_lo_W(Q6_W_vdeal_VVR(s3, s2, -1));
    HVX_VectorPair u_v = Q6_W_vdeal_VVR(uv1, uv0, -1);
    vstoreu(dst_u, Q6_V_lo_W(u_v));
    vstoreu(dst_v, Q6_V_hi_W(u_v));
    src_uyvy += 512;
    dst_u += 128;
    dst_v += 128;
    uv_width -= 128;
  }
  if (uv_width > 0) {
    int src_bytes = uv_width * 4;
    HVX_Vector s0 =
        vloadu_partial_zero(src_uyvy, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector s1 =
        src_bytes > 128
            ? vloadu_partial_zero(src_uyvy + 128,
                                  src_bytes > 256 ? 128 : src_bytes - 128)
            : Q6_V_vzero();
    HVX_Vector s2 =
        src_bytes > 256
            ? vloadu_partial_zero(src_uyvy + 256,
                                  src_bytes > 384 ? 128 : src_bytes - 256)
            : Q6_V_vzero();
    HVX_Vector s3 = src_bytes > 384
                        ? vloadu_partial_zero(src_uyvy + 384, src_bytes - 384)
                        : Q6_V_vzero();
    HVX_Vector uv0 = Q6_V_lo_W(Q6_W_vdeal_VVR(s1, s0, -1));
    HVX_Vector uv1 = Q6_V_lo_W(Q6_W_vdeal_VVR(s3, s2, -1));
    HVX_VectorPair u_v = Q6_W_vdeal_VVR(uv1, uv0, -1);
    vstoreu_partial(dst_u, Q6_V_lo_W(u_v), uv_width);
    vstoreu_partial(dst_v, Q6_V_hi_W(u_v), uv_width);
  }
}

void UYVYToUVRow_HVX(const uint8_t* src_uyvy,
                     int src_stride_uyvy,
                     uint8_t* dst_u,
                     uint8_t* dst_v,
                     int width) {
  const uint8_t* src_uyvy_1 = src_uyvy + src_stride_uyvy;
  int uv_width = (width + 1) >> 1;
  while (uv_width >= 128) {
    HVX_Vector a0 =
        Q6_Vub_vavg_VubVub_rnd(vloadu(src_uyvy), vloadu(src_uyvy_1));
    HVX_Vector a1 = Q6_Vub_vavg_VubVub_rnd(vloadu(src_uyvy + 128),
                                           vloadu(src_uyvy_1 + 128));
    HVX_Vector a2 = Q6_Vub_vavg_VubVub_rnd(vloadu(src_uyvy + 256),
                                           vloadu(src_uyvy_1 + 256));
    HVX_Vector a3 = Q6_Vub_vavg_VubVub_rnd(vloadu(src_uyvy + 384),
                                           vloadu(src_uyvy_1 + 384));
    HVX_Vector uv0 = Q6_V_lo_W(Q6_W_vdeal_VVR(a1, a0, -1));
    HVX_Vector uv1 = Q6_V_lo_W(Q6_W_vdeal_VVR(a3, a2, -1));
    HVX_VectorPair u_v = Q6_W_vdeal_VVR(uv1, uv0, -1);
    vstoreu(dst_u, Q6_V_lo_W(u_v));
    vstoreu(dst_v, Q6_V_hi_W(u_v));
    src_uyvy += 512;
    src_uyvy_1 += 512;
    dst_u += 128;
    dst_v += 128;
    uv_width -= 128;
  }
  if (uv_width > 0) {
    int src_bytes = uv_width * 4;
    HVX_Vector s0 =
        vloadu_partial_zero(src_uyvy, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector t0 =
        vloadu_partial_zero(src_uyvy_1, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector a0 = Q6_Vub_vavg_VubVub_rnd(s0, t0);
    HVX_Vector a1 = Q6_V_vzero();
    HVX_Vector a2 = Q6_V_vzero();
    HVX_Vector a3 = Q6_V_vzero();
    if (src_bytes > 128) {
      int n = src_bytes > 256 ? 128 : src_bytes - 128;
      a1 = Q6_Vub_vavg_VubVub_rnd(vloadu_partial_zero(src_uyvy + 128, n),
                                  vloadu_partial_zero(src_uyvy_1 + 128, n));
    }
    if (src_bytes > 256) {
      int n = src_bytes > 384 ? 128 : src_bytes - 256;
      a2 = Q6_Vub_vavg_VubVub_rnd(vloadu_partial_zero(src_uyvy + 256, n),
                                  vloadu_partial_zero(src_uyvy_1 + 256, n));
    }
    if (src_bytes > 384) {
      int n = src_bytes - 384;
      a3 = Q6_Vub_vavg_VubVub_rnd(vloadu_partial_zero(src_uyvy + 384, n),
                                  vloadu_partial_zero(src_uyvy_1 + 384, n));
    }
    HVX_Vector uv0 = Q6_V_lo_W(Q6_W_vdeal_VVR(a1, a0, -1));
    HVX_Vector uv1 = Q6_V_lo_W(Q6_W_vdeal_VVR(a3, a2, -1));
    HVX_VectorPair u_v = Q6_W_vdeal_VVR(uv1, uv0, -1);
    vstoreu_partial(dst_u, Q6_V_lo_W(u_v), uv_width);
    vstoreu_partial(dst_v, Q6_V_hi_W(u_v), uv_width);
  }
}

void J400ToARGBRow_HVX(const uint8_t* src_y, uint8_t* dst_argb, int width) {
  HVX_Vector a = Q6_Vb_vsplat_R(0xff);
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    HVX_Vector y = vloadu_partial_zero(src_y, w);
    HVX_VectorPair yy = Q6_W_vshuff_VVR(y, y, -1);
    HVX_VectorPair ya = Q6_W_vshuff_VVR(a, y, -1);
    HVX_VectorPair p01 = Q6_W_vshuff_VVR(Q6_V_lo_W(ya), Q6_V_lo_W(yy), -1);
    HVX_VectorPair p23 = Q6_W_vshuff_VVR(Q6_V_hi_W(ya), Q6_V_hi_W(yy), -1);
    int dst_bytes = w * 4;
    vstoreu_partial(dst_argb, Q6_V_lo_W(p01),
                    dst_bytes > 128 ? 128 : dst_bytes);
    if (dst_bytes > 128) {
      vstoreu_partial(dst_argb + 128, Q6_V_hi_W(p01),
                      dst_bytes > 256 ? 128 : dst_bytes - 128);
    }
    if (dst_bytes > 256) {
      vstoreu_partial(dst_argb + 256, Q6_V_lo_W(p23),
                      dst_bytes > 384 ? 128 : dst_bytes - 256);
    }
    if (dst_bytes > 384) {
      vstoreu_partial(dst_argb + 384, Q6_V_hi_W(p23), dst_bytes - 384);
    }
    src_y += 128;
    dst_argb += 512;
    width -= 128;
  }
}

void I400ToARGBRow_HVX(const uint8_t* src_y,
                       uint8_t* dst_argb,
                       const struct YuvConstants* yuvconstants,
                       int width) {
  uint16_t yg = (uint16_t)yuvconstants->kYToRgb[0];
  int16_t yb = yuvconstants->kYBiasToRgb[0];
  uint32_t yg32 = ((uint32_t)yg << 16) | yg;
  HVX_Vector v_yb = Q6_Vh_vsplat_R(yb);
  HVX_Vector a = Q6_Vb_vsplat_R(0xff);
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    HVX_Vector y = vloadu_partial_zero(src_y, w);
    HVX_Vector y_even_0101 = Q6_Vb_vshuffe_VbVb(y, y);
    HVX_Vector y_odd_0101 = Q6_Vb_vshuffo_VbVb(y, y);
    HVX_VectorPair p_even = Q6_Wuw_vmpy_VuhRuh(y_even_0101, yg32);
    HVX_VectorPair p_odd = Q6_Wuw_vmpy_VuhRuh(y_odd_0101, yg32);
    HVX_Vector y_lo = Q6_Vh_vasr_VhR(
        Q6_Vh_vadd_VhVh(
            Q6_Vh_vshuffo_VhVh(Q6_V_hi_W(p_even), Q6_V_lo_W(p_even)), v_yb),
        6);
    HVX_Vector y_hi = Q6_Vh_vasr_VhR(
        Q6_Vh_vadd_VhVh(Q6_Vh_vshuffo_VhVh(Q6_V_hi_W(p_odd), Q6_V_lo_W(p_odd)),
                        v_yb),
        6);
    HVX_Vector y_out = Q6_Vub_vsat_VhVh(y_hi, y_lo);
    HVX_VectorPair yy = Q6_W_vshuff_VVR(y_out, y_out, -1);
    HVX_VectorPair ya = Q6_W_vshuff_VVR(a, y_out, -1);
    HVX_VectorPair p01 = Q6_W_vshuff_VVR(Q6_V_lo_W(ya), Q6_V_lo_W(yy), -1);
    HVX_VectorPair p23 = Q6_W_vshuff_VVR(Q6_V_hi_W(ya), Q6_V_hi_W(yy), -1);
    int dst_bytes = w * 4;
    vstoreu_partial(dst_argb, Q6_V_lo_W(p01),
                    dst_bytes > 128 ? 128 : dst_bytes);
    if (dst_bytes > 128) {
      vstoreu_partial(dst_argb + 128, Q6_V_hi_W(p01),
                      dst_bytes > 256 ? 128 : dst_bytes - 128);
    }
    if (dst_bytes > 256) {
      vstoreu_partial(dst_argb + 256, Q6_V_lo_W(p23),
                      dst_bytes > 384 ? 128 : dst_bytes - 256);
    }
    if (dst_bytes > 384) {
      vstoreu_partial(dst_argb + 384, Q6_V_hi_W(p23), dst_bytes - 384);
    }
    src_y += 128;
    dst_argb += 512;
    width -= 128;
  }
}

// Packed (vrdelta_ctrl | (vdelta_ctrl << 8)) table for all 256 4-byte shuffles.
// Each 8-bit half packs four 2-bit control lanes (b0 | b1<<2 | b2<<4 | b3<<6).
// Entries with vrdelta_ctrl == 0 execute a single vdelta instruction.
static const uint16_t kARGBShuffleHVXCtrl[256] = {
    0x6400u, 0x6500u, 0x6204u, 0x6d00u, 0x6000u, 0x6100u, 0x6200u, 0x9d05u,
    0x6704u, 0x6700u, 0x6600u, 0x6f00u, 0x6800u, 0x9805u, 0x6a00u, 0x6900u,
    0xf400u, 0xf500u, 0xa205u, 0xfd00u, 0xf000u, 0xf100u, 0xf200u, 0xad05u,
    0xa705u, 0xf700u, 0xf600u, 0xff00u, 0xf800u, 0xa805u, 0xfa00u, 0xf900u,
    0x8004u, 0x8005u, 0x8204u, 0x8d04u, 0x8505u, 0x8405u, 0x7240u, 0x8d05u,
    0x8704u, 0x7740u, 0x8604u, 0x8f04u, 0x8804u, 0x8805u, 0x8a04u, 0x8904u,
    0x7400u, 0x7500u, 0x7204u, 0x7d00u, 0x7000u, 0x7100u, 0x7200u, 0x7210u,
    0x7704u, 0x7700u, 0x7600u, 0x7f00u, 0x7800u, 0x7710u, 0x7a00u, 0x7900u,
    0xa400u, 0xa500u, 0xf205u, 0xad00u, 0xa000u, 0xa100u, 0xa200u, 0xfd05u,
    0xf705u, 0xa700u, 0xa600u, 0xaf00u, 0xa800u, 0xf805u, 0xaa00u, 0xa900u,
    0x9400u, 0x9500u, 0x6205u, 0x9d00u, 0x9000u, 0x9100u, 0x9200u, 0x6d01u,
    0x6705u, 0x9700u, 0x9600u, 0x9f00u, 0x9800u, 0x6801u, 0x9a00u, 0x9900u,
    0x8400u, 0x8500u, 0x8d40u, 0x8d00u, 0x8000u, 0x8100u, 0x8200u, 0x8d01u,
    0x8840u, 0x8700u, 0x8600u, 0x8f00u, 0x8800u, 0x8801u, 0x8a00u, 0x8900u,
    0x7105u, 0x7005u, 0x7205u, 0x8d10u, 0x7505u, 0x7001u, 0x7201u, 0x7d01u,
    0x7705u, 0x7701u, 0x7601u, 0x7f01u, 0x8810u, 0x7801u, 0x7a01u, 0x7901u,
    0xd004u, 0xd005u, 0xd204u, 0xdd04u, 0xd505u, 0xd405u, 0x2240u, 0xdd05u,
    0xd704u, 0x2740u, 0xd604u, 0xdf04u, 0xd804u, 0xd805u, 0xda04u, 0xd904u,
    0xd400u, 0xd500u, 0xdd40u, 0xdd00u, 0xd000u, 0xd100u, 0xd200u, 0xdd01u,
    0xd840u, 0xd700u, 0xd600u, 0xdf00u, 0xd800u, 0xd801u, 0xda00u, 0xd900u,
    0x4400u, 0x4500u, 0x4204u, 0x4d00u, 0x4000u, 0x4100u, 0x4200u, 0x4d01u,
    0x4704u, 0x4700u, 0x4600u, 0x4f00u, 0x4800u, 0x4801u, 0x4a00u, 0x4900u,
    0x5400u, 0x5500u, 0x5204u, 0x5d00u, 0x5000u, 0x5100u, 0x5200u, 0x5d01u,
    0x5704u, 0x5700u, 0x5600u, 0x5f00u, 0x5800u, 0x5801u, 0x5a00u, 0x5900u,
    0x2400u, 0x2500u, 0x2204u, 0x2d00u, 0x2000u, 0x2100u, 0x2200u, 0x2210u,
    0x2704u, 0x2700u, 0x2600u, 0x2f00u, 0x2800u, 0x2710u, 0x2a00u, 0x2900u,
    0x2105u, 0x2005u, 0x2205u, 0xdd10u, 0x2505u, 0x2001u, 0x2201u, 0x2d01u,
    0x2705u, 0x2701u, 0x2601u, 0x2f01u, 0xd810u, 0x2801u, 0x2a01u, 0x2901u,
    0x0400u, 0x0500u, 0x0204u, 0x0d00u, 0x0000u, 0x0100u, 0x0200u, 0x0d01u,
    0x0704u, 0x0700u, 0x0600u, 0x0f00u, 0x0800u, 0x0801u, 0x0a00u, 0x0900u,
    0x1400u, 0x1500u, 0x1204u, 0x1d00u, 0x1000u, 0x1100u, 0x1200u, 0x1d01u,
    0x1704u, 0x1700u, 0x1600u, 0x1f00u, 0x1800u, 0x1801u, 0x1a00u, 0x1900u,
};

static __inline uint32_t UnpackHVXCtrl4(uint8_t packed) {
  return (uint32_t)(packed & 3u) | ((uint32_t)((packed >> 2) & 3u) << 8) |
         ((uint32_t)((packed >> 4) & 3u) << 16) |
         ((uint32_t)((packed >> 6) & 3u) << 24);
}

#ifndef LIBYUV_DISABLE_AR64
static __inline HVX_Vector Splat64_HVX(uint64_t val64) {
  uint64_t buf[16];
  for (int i = 0; i < 16; ++i) {
    buf[i] = val64;
  }
  return vloadu(buf);
}
#endif  // LIBYUV_DISABLE_AR64

void ARGBShuffleRow_HVX(const uint8_t* src_argb,
                        uint8_t* dst_argb,
                        const uint8_t* shuffler,
                        int width) {
  uint8_t key =
      (uint8_t)((shuffler[0] & 3u) | ((shuffler[1] & 3u) << 2) |
                ((shuffler[2] & 3u) << 4) | ((shuffler[3] & 3u) << 6));
  uint16_t entry = kARGBShuffleHVXCtrl[key];
  uint8_t p0 = (uint8_t)entry;
  HVX_Vector v_c1 =
      Q6_V_vsplat_R((int32_t)UnpackHVXCtrl4((uint8_t)(entry >> 8)));
  int bytes = width * 4;
  if (p0 == 0) {
    while (bytes >= 128) {
      vstoreu(dst_argb, Q6_V_vdelta_VV(vloadu(src_argb), v_c1));
      src_argb += 128;
      dst_argb += 128;
      bytes -= 128;
    }

    if (bytes > 0) {
      HVX_Vector v = vloadu_partial_zero(src_argb, bytes);
      vstoreu_partial(dst_argb, Q6_V_vdelta_VV(v, v_c1), bytes);
    }
  } else {
    HVX_Vector v_c0 = Q6_V_vsplat_R((int32_t)UnpackHVXCtrl4(p0));
    while (bytes >= 128) {
      HVX_Vector v = Q6_V_vrdelta_VV(vloadu(src_argb), v_c0);
      vstoreu(dst_argb, Q6_V_vdelta_VV(v, v_c1));
      src_argb += 128;
      dst_argb += 128;
      bytes -= 128;
    }

    if (bytes > 0) {
      HVX_Vector v =
          Q6_V_vrdelta_VV(vloadu_partial_zero(src_argb, bytes), v_c0);
      vstoreu_partial(dst_argb, Q6_V_vdelta_VV(v, v_c1), bytes);
    }
  }
}

#ifndef LIBYUV_DISABLE_AR64
void ARGBToAR64Row_HVX(const uint8_t* src_argb, uint16_t* dst_ar64, int width) {
  Convert8To16Row_HVX(src_argb, dst_ar64, 16, width * 4);
}

void ARGBToAB64Row_HVX(const uint8_t* src_argb, uint16_t* dst_ab64, int width) {
  HVX_Vector ctrl = Q6_V_vsplat_R(0x00020002);
  int bytes = width * 4;
  uint8_t* dst = (uint8_t*)dst_ab64;
  while (bytes > 0) {
    int b_cnt = bytes >= 128 ? 128 : bytes;
    HVX_Vector v = Q6_V_vdelta_VV(vloadu_partial_zero(src_argb, b_cnt), ctrl);
    HVX_VectorPair d16 = Q6_W_vshuff_VVR(v, v, -1);
    int dst_bytes = b_cnt * 2;
    vstoreu_partial(dst, Q6_V_lo_W(d16), dst_bytes > 128 ? 128 : dst_bytes);
    if (dst_bytes > 128) {
      vstoreu_partial(dst + 128, Q6_V_hi_W(d16), dst_bytes - 128);
    }
    src_argb += 128;
    dst += 256;
    bytes -= 128;
  }
}

void AR64ToARGBRow_HVX(const uint16_t* src_ar64, uint8_t* dst_argb, int width) {
  int bytes = width * 4;
  const uint8_t* src = (const uint8_t*)src_ar64;
  while (bytes > 0) {
    int b_cnt = bytes >= 128 ? 128 : bytes;
    int src_bytes = b_cnt * 2;
    HVX_Vector s0 = vloadu_partial_zero(src, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector s1 = src_bytes > 128
                        ? vloadu_partial_zero(src + 128, src_bytes - 128)
                        : Q6_V_vzero();
    vstoreu_partial(dst_argb, Q6_Vb_vpacko_VhVh(s1, s0), b_cnt);
    src += 256;
    dst_argb += 128;
    bytes -= 128;
  }
}

void AB64ToARGBRow_HVX(const uint16_t* src_ab64, uint8_t* dst_argb, int width) {
  HVX_Vector ctrl = Q6_V_vsplat_R(0x00020002);
  int bytes = width * 4;
  const uint8_t* src = (const uint8_t*)src_ab64;
  while (bytes > 0) {
    int b_cnt = bytes >= 128 ? 128 : bytes;
    int src_bytes = b_cnt * 2;
    HVX_Vector s0 = vloadu_partial_zero(src, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector s1 = src_bytes > 128
                        ? vloadu_partial_zero(src + 128, src_bytes - 128)
                        : Q6_V_vzero();
    HVX_Vector out = Q6_V_vdelta_VV(Q6_Vb_vpacko_VhVh(s1, s0), ctrl);
    vstoreu_partial(dst_argb, out, b_cnt);
    src += 256;
    dst_argb += 128;
    bytes -= 128;
  }
}

void AR64ShuffleRow_HVX(const uint8_t* src_ar64,
                        uint8_t* dst_ar64,
                        const uint8_t* shuffler,
                        int width) {
  uint8_t s[8];
  uint8_t cand[8];
  uint8_t test8[8] = {0, 1, 2, 3, 4, 5, 6, 7};
  for (int i = 0; i < 8; ++i) {
    s[i] = shuffler[i] & 7u;
    cand[i] = (uint8_t)(s[i] ^ (uint8_t)i);
  }
  for (int st = 4; st >= 1; st >>= 1) {
    uint8_t next8[8];
    for (int i = 0; i < 8; ++i) {
      next8[i] = (cand[i] & st) ? test8[i ^ st] : test8[i];
    }
    memcpy(test8, next8, 8);
  }
  int bytes = width * 8;
  if (memcmp(test8, s, 8) == 0) {
    uint64_t c64;
    memcpy(&c64, cand, sizeof(c64));
    HVX_Vector v_ctrl = Splat64_HVX(c64);
    while (bytes >= 128) {
      vstoreu(dst_ar64, Q6_V_vdelta_VV(vloadu(src_ar64), v_ctrl));
      src_ar64 += 128;
      dst_ar64 += 128;
      bytes -= 128;
    }

    if (bytes > 0) {
      HVX_Vector v = vloadu_partial_zero(src_ar64, bytes);
      vstoreu_partial(dst_ar64, Q6_V_vdelta_VV(v, v_ctrl), bytes);
    }
  } else {
    uint8_t k_lo = (uint8_t)((s[0] & 3u) | ((s[1] & 3u) << 2) |
                             ((s[2] & 3u) << 4) | ((s[3] & 3u) << 6));
    uint8_t k_hi = (uint8_t)((s[4] & 3u) | ((s[5] & 3u) << 2) |
                             ((s[6] & 3u) << 4) | ((s[7] & 3u) << 6));
    uint16_t e0 = kARGBShuffleHVXCtrl[k_lo];
    uint16_t e1 = kARGBShuffleHVXCtrl[k_hi];
    uint64_t c0_64 = (uint64_t)UnpackHVXCtrl4((uint8_t)e0) |
                     ((uint64_t)UnpackHVXCtrl4((uint8_t)e1) << 32);
    uint64_t c1_64 = (uint64_t)UnpackHVXCtrl4((uint8_t)(e0 >> 8)) |
                     ((uint64_t)UnpackHVXCtrl4((uint8_t)(e1 >> 8)) << 32);
    uint64_t sel_64 = 0;
    for (int i = 0; i < 8; ++i) {
      if (s[i] >= 4u) {
        sel_64 |= (0xffULL << (i * 8));
      }
    }
    HVX_Vector v_swap_lo = Splat64_HVX(0x0404040400000000ULL);
    HVX_Vector v_swap_hi = Splat64_HVX(0x0000000004040404ULL);
    HVX_Vector v_c0 = Splat64_HVX(c0_64);
    HVX_Vector v_c1 = Splat64_HVX(c1_64);
    HVX_VectorPred q_hi =
        Q6_Q_vcmp_gt_VubVub(Splat64_HVX(sel_64), Q6_V_vzero());
    while (bytes >= 128) {
      HVX_Vector v = vloadu(src_ar64);
      HVX_Vector lo = Q6_V_vdelta_VV(
          Q6_V_vrdelta_VV(Q6_V_vdelta_VV(v, v_swap_lo), v_c0), v_c1);
      HVX_Vector hi = Q6_V_vdelta_VV(
          Q6_V_vrdelta_VV(Q6_V_vdelta_VV(v, v_swap_hi), v_c0), v_c1);
      vstoreu(dst_ar64, Q6_V_vmux_QVV(q_hi, hi, lo));
      src_ar64 += 128;
      dst_ar64 += 128;
      bytes -= 128;
    }

    if (bytes > 0) {
      HVX_Vector v = vloadu_partial_zero(src_ar64, bytes);
      HVX_Vector lo = Q6_V_vdelta_VV(
          Q6_V_vrdelta_VV(Q6_V_vdelta_VV(v, v_swap_lo), v_c0), v_c1);
      HVX_Vector hi = Q6_V_vdelta_VV(
          Q6_V_vrdelta_VV(Q6_V_vdelta_VV(v, v_swap_hi), v_c0), v_c1);
      vstoreu_partial(dst_ar64, Q6_V_vmux_QVV(q_hi, hi, lo), bytes);
    }
  }
}
#endif  // LIBYUV_DISABLE_AR64

// Computes 16 bit B, G and R (8.6 fixed point, before the final shift) for
// 128 pixels.  _lo holds the even pixels and _hi the odd pixels.  yb_adjust
// is added to the Y bias (AR30 uses -24 to match YuvPixel8_16).
static __inline void YuvToRgb16_HVX(HVX_Vector y,
                                    HVX_Vector u,
                                    HVX_Vector v,
                                    HVX_Vector* b_lo,
                                    HVX_Vector* b_hi,
                                    HVX_Vector* g_lo,
                                    HVX_Vector* g_hi,
                                    HVX_Vector* r_lo,
                                    HVX_Vector* r_hi,
                                    const struct YuvConstants* yuvconstants,
                                    int yb_adjust) {
  uint8_t ub = yuvconstants->kUVToB[0];
  uint8_t ug = yuvconstants->kUVToG[0];
  uint8_t vg = yuvconstants->kUVToG[1];
  uint8_t vr = yuvconstants->kUVToR[1];
  uint16_t yg = (uint16_t)yuvconstants->kYToRgb[0];
  int16_t yb = (int16_t)(yuvconstants->kYBiasToRgb[0] + yb_adjust);

  uint32_t yg32 = ((uint32_t)yg << 16) | yg;
  HVX_Vector v_yb = Q6_Vh_vsplat_R(yb);
  HVX_Vector v_ub = Q6_Vb_vsplat_R(ub);
  HVX_Vector v_ug = Q6_Vb_vsplat_R(ug);
  HVX_Vector v_vg = Q6_Vb_vsplat_R(vg);
  HVX_Vector v_vr = Q6_Vb_vsplat_R(vr);
  HVX_Vector v80 = Q6_Vb_vsplat_R(0x80);

  HVX_Vector ui = Q6_Vb_vsub_VbVb(u, v80);
  HVX_Vector vi = Q6_Vb_vsub_VbVb(v, v80);

  HVX_Vector y_even_0101 = Q6_Vb_vshuffe_VbVb(y, y);
  HVX_Vector y_odd_0101 = Q6_Vb_vshuffo_VbVb(y, y);
  HVX_VectorPair p_even = Q6_Wuw_vmpy_VuhRuh(y_even_0101, yg32);
  HVX_VectorPair p_odd = Q6_Wuw_vmpy_VuhRuh(y_odd_0101, yg32);
  HVX_Vector y1_lo = Q6_Vh_vadd_VhVh(
      Q6_Vh_vshuffo_VhVh(Q6_V_hi_W(p_even), Q6_V_lo_W(p_even)), v_yb);
  HVX_Vector y1_hi = Q6_Vh_vadd_VhVh(
      Q6_Vh_vshuffo_VhVh(Q6_V_hi_W(p_odd), Q6_V_lo_W(p_odd)), v_yb);

  HVX_VectorPair b_uv = Q6_Wh_vmpy_VubVb(v_ub, ui);
  *b_lo = Q6_Vh_vadd_VhVh_sat(y1_lo, Q6_V_lo_W(b_uv));
  *b_hi = Q6_Vh_vadd_VhVh_sat(y1_hi, Q6_V_hi_W(b_uv));

  HVX_VectorPair g_uv =
      Q6_Wh_vmpyacc_WhVubVb(Q6_Wh_vmpy_VubVb(v_ug, ui), v_vg, vi);
  *g_lo = Q6_Vh_vsub_VhVh_sat(y1_lo, Q6_V_lo_W(g_uv));
  *g_hi = Q6_Vh_vsub_VhVh_sat(y1_hi, Q6_V_hi_W(g_uv));

  HVX_VectorPair r_uv = Q6_Wh_vmpy_VubVb(v_vr, vi);
  *r_lo = Q6_Vh_vadd_VhVh_sat(y1_lo, Q6_V_lo_W(r_uv));
  *r_hi = Q6_Vh_vadd_VhVh_sat(y1_hi, Q6_V_hi_W(r_uv));
}

static __inline void YuvToRgb_HVX(HVX_Vector y,
                                  HVX_Vector u,
                                  HVX_Vector v,
                                  HVX_Vector* b_out,
                                  HVX_Vector* g_out,
                                  HVX_Vector* r_out,
                                  const struct YuvConstants* yuvconstants) {
  HVX_Vector b_lo, b_hi, g_lo, g_hi, r_lo, r_hi;
  YuvToRgb16_HVX(y, u, v, &b_lo, &b_hi, &g_lo, &g_hi, &r_lo, &r_hi,
                 yuvconstants, 0);
  *b_out = Q6_Vub_vsat_VhVh(Q6_Vh_vasr_VhR(b_hi, 6), Q6_Vh_vasr_VhR(b_lo, 6));
  *g_out = Q6_Vub_vsat_VhVh(Q6_Vh_vasr_VhR(g_hi, 6), Q6_Vh_vasr_VhR(g_lo, 6));
  *r_out = Q6_Vub_vsat_VhVh(Q6_Vh_vasr_VhR(r_hi, 6), Q6_Vh_vasr_VhR(r_lo, 6));
}

// Converts 16 bit 8.6 fixed point to 10 bit, clamped to [0, 1023].
static __inline HVX_Vector Clamp10_HVX(HVX_Vector x, HVX_Vector v1023) {
  return Q6_Vh_vmin_VhVh(Q6_Vh_vmax_VhVh(Q6_Vh_vasr_VhR(x, 4), Q6_V_vzero()),
                         v1023);
}

// Packs 10 bit B, G, R halfwords into the low and high halfwords of AR30.
static __inline void PackAR30_HVX(HVX_Vector b,
                                  HVX_Vector g,
                                  HVX_Vector r,
                                  HVX_Vector* lo,
                                  HVX_Vector* hi) {
  *lo = Q6_V_vor_VV(b, Q6_Vh_vasl_VhR(g, 10));
  *hi = Q6_V_vor_VV(Q6_V_vor_VV(Q6_Vh_vasr_VhR(g, 6), Q6_Vh_vasl_VhR(r, 4)),
                    Q6_Vh_vsplat_R(0xc000));
}

// Stores up to 128 AR30 pixels from 16 bit B, G, R (even and odd pixels).
static __inline void StoreAR30_HVX(uint8_t* dst_ar30,
                                   HVX_Vector b_lo,
                                   HVX_Vector b_hi,
                                   HVX_Vector g_lo,
                                   HVX_Vector g_hi,
                                   HVX_Vector r_lo,
                                   HVX_Vector r_hi,
                                   int w) {
  HVX_Vector v1023 = Q6_Vh_vsplat_R(1023);
  HVX_Vector lo_e, hi_e, lo_o, hi_o;
  PackAR30_HVX(Clamp10_HVX(b_lo, v1023), Clamp10_HVX(g_lo, v1023),
               Clamp10_HVX(r_lo, v1023), &lo_e, &hi_e);
  PackAR30_HVX(Clamp10_HVX(b_hi, v1023), Clamp10_HVX(g_hi, v1023),
               Clamp10_HVX(r_hi, v1023), &lo_o, &hi_o);
  // Interleave even and odd pixels, then low and high halfwords.
  HVX_VectorPair l = Q6_W_vshuff_VVR(lo_o, lo_e, -2);
  HVX_VectorPair h = Q6_W_vshuff_VVR(hi_o, hi_e, -2);
  HVX_VectorPair w0 = Q6_W_vshuff_VVR(Q6_V_lo_W(h), Q6_V_lo_W(l), -2);
  HVX_VectorPair w1 = Q6_W_vshuff_VVR(Q6_V_hi_W(h), Q6_V_hi_W(l), -2);
  int dst_bytes = w * 4;
  vstoreu_partial(dst_ar30, Q6_V_lo_W(w0), dst_bytes > 128 ? 128 : dst_bytes);
  if (dst_bytes > 128) {
    vstoreu_partial(dst_ar30 + 128, Q6_V_hi_W(w0),
                    dst_bytes > 256 ? 128 : dst_bytes - 128);
  }
  if (dst_bytes > 256) {
    vstoreu_partial(dst_ar30 + 256, Q6_V_lo_W(w1),
                    dst_bytes > 384 ? 128 : dst_bytes - 256);
  }
  if (dst_bytes > 384) {
    vstoreu_partial(dst_ar30 + 384, Q6_V_hi_W(w1), dst_bytes - 384);
  }
}

static __inline void StoreARGB_HVX(uint8_t* dst_argb,
                                   HVX_Vector b,
                                   HVX_Vector g,
                                   HVX_Vector r,
                                   HVX_Vector a,
                                   int w) {
  HVX_VectorPair br = Q6_W_vshuff_VVR(r, b, -1);
  HVX_VectorPair ga = Q6_W_vshuff_VVR(a, g, -1);
  HVX_VectorPair p01 = Q6_W_vshuff_VVR(Q6_V_lo_W(ga), Q6_V_lo_W(br), -1);
  HVX_VectorPair p23 = Q6_W_vshuff_VVR(Q6_V_hi_W(ga), Q6_V_hi_W(br), -1);
  int dst_bytes = w * 4;
  vstoreu_partial(dst_argb, Q6_V_lo_W(p01), dst_bytes > 128 ? 128 : dst_bytes);
  if (dst_bytes > 128) {
    vstoreu_partial(dst_argb + 128, Q6_V_hi_W(p01),
                    dst_bytes > 256 ? 128 : dst_bytes - 128);
  }
  if (dst_bytes > 256) {
    vstoreu_partial(dst_argb + 256, Q6_V_lo_W(p23),
                    dst_bytes > 384 ? 128 : dst_bytes - 256);
  }
  if (dst_bytes > 384) {
    vstoreu_partial(dst_argb + 384, Q6_V_hi_W(p23), dst_bytes - 384);
  }
}

// Loads up to 128 uint16_t elements (256 bytes) into two HVX vectors,
// zero-filling any lanes past count.
static __inline void LoadU16x2_HVX(const uint16_t* src,
                                   int count,
                                   HVX_Vector* v0,
                                   HVX_Vector* v1) {
  int bytes = count * 2;
  *v0 = vloadu_partial_zero(src, bytes > 128 ? 128 : bytes);
  *v1 = bytes > 128
            ? vloadu_partial_zero((const uint8_t*)src + 128, bytes - 128)
            : Q6_V_vzero();
}

// Computes 16 bit B, G and R (8.6 fixed point, before the final shift) for
// 128 pixels from 16 bit Y (y0 = pixels 0..63, y1 = pixels 64..127) and
// 8 bit U, V.  _lo holds the even pixels and _hi the odd pixels.
static __inline void Yuv16ToRgb16Bias_HVX(
    HVX_Vector y0,
    HVX_Vector y1,
    HVX_Vector u,
    HVX_Vector v,
    HVX_Vector* b_lo,
    HVX_Vector* b_hi,
    HVX_Vector* g_lo,
    HVX_Vector* g_hi,
    HVX_Vector* r_lo,
    HVX_Vector* r_hi,
    const struct YuvConstants* yuvconstants,
    int yb_adjust) {
  uint8_t ub = yuvconstants->kUVToB[0];
  uint8_t ug = yuvconstants->kUVToG[0];
  uint8_t vg = yuvconstants->kUVToG[1];
  uint8_t vr = yuvconstants->kUVToR[1];
  uint16_t yg = (uint16_t)yuvconstants->kYToRgb[0];
  int16_t yb = yuvconstants->kYBiasToRgb[0] - yb_adjust;

  uint32_t yg32 = ((uint32_t)yg << 16) | yg;
  HVX_Vector v_yb = Q6_Vh_vsplat_R(yb);
  HVX_Vector v_ub = Q6_Vb_vsplat_R(ub);
  HVX_Vector v_ug = Q6_Vb_vsplat_R(ug);
  HVX_Vector v_vg = Q6_Vb_vsplat_R(vg);
  HVX_Vector v_vr = Q6_Vb_vsplat_R(vr);
  HVX_Vector v80 = Q6_Vb_vsplat_R(0x80);

  HVX_Vector ui = Q6_Vb_vsub_VbVb(u, v80);
  HVX_Vector vi = Q6_Vb_vsub_VbVb(v, v80);

  HVX_VectorPair y_eo = Q6_W_vdeal_VVR(y1, y0, -2);
  HVX_VectorPair p_even = Q6_Wuw_vmpy_VuhRuh(Q6_V_lo_W(y_eo), yg32);
  HVX_VectorPair p_odd = Q6_Wuw_vmpy_VuhRuh(Q6_V_hi_W(y_eo), yg32);
  HVX_Vector y1_lo = Q6_Vh_vadd_VhVh(
      Q6_Vh_vshuffo_VhVh(Q6_V_hi_W(p_even), Q6_V_lo_W(p_even)), v_yb);
  HVX_Vector y1_hi = Q6_Vh_vadd_VhVh(
      Q6_Vh_vshuffo_VhVh(Q6_V_hi_W(p_odd), Q6_V_lo_W(p_odd)), v_yb);

  HVX_VectorPair b_uv = Q6_Wh_vmpy_VubVb(v_ub, ui);
  *b_lo = Q6_Vh_vadd_VhVh_sat(y1_lo, Q6_V_lo_W(b_uv));
  *b_hi = Q6_Vh_vadd_VhVh_sat(y1_hi, Q6_V_hi_W(b_uv));

  HVX_VectorPair g_uv =
      Q6_Wh_vmpyacc_WhVubVb(Q6_Wh_vmpy_VubVb(v_ug, ui), v_vg, vi);
  *g_lo = Q6_Vh_vsub_VhVh_sat(y1_lo, Q6_V_lo_W(g_uv));
  *g_hi = Q6_Vh_vsub_VhVh_sat(y1_hi, Q6_V_hi_W(g_uv));

  HVX_VectorPair r_uv = Q6_Wh_vmpy_VubVb(v_vr, vi);
  *r_lo = Q6_Vh_vadd_VhVh_sat(y1_lo, Q6_V_lo_W(r_uv));
  *r_hi = Q6_Vh_vadd_VhVh_sat(y1_hi, Q6_V_hi_W(r_uv));
}

static __inline void Yuv16ToRgb16_HVX(HVX_Vector y0,
                                      HVX_Vector y1,
                                      HVX_Vector u,
                                      HVX_Vector v,
                                      HVX_Vector* b_lo,
                                      HVX_Vector* b_hi,
                                      HVX_Vector* g_lo,
                                      HVX_Vector* g_hi,
                                      HVX_Vector* r_lo,
                                      HVX_Vector* r_hi,
                                      const struct YuvConstants* yuvconstants) {
  Yuv16ToRgb16Bias_HVX(y0, y1, u, v, b_lo, b_hi, g_lo, g_hi, r_lo, r_hi,
                       yuvconstants, 0);
}

static __inline void Yuv16ToRgb_HVX(HVX_Vector y0,
                                    HVX_Vector y1,
                                    HVX_Vector u,
                                    HVX_Vector v,
                                    HVX_Vector* b_out,
                                    HVX_Vector* g_out,
                                    HVX_Vector* r_out,
                                    const struct YuvConstants* yuvconstants) {
  HVX_Vector b_lo, b_hi, g_lo, g_hi, r_lo, r_hi;
  Yuv16ToRgb16_HVX(y0, y1, u, v, &b_lo, &b_hi, &g_lo, &g_hi, &r_lo, &r_hi,
                   yuvconstants);
  *b_out = Q6_Vub_vsat_VhVh(Q6_Vh_vasr_VhR(b_hi, 6), Q6_Vh_vasr_VhR(b_lo, 6));
  *g_out = Q6_Vub_vsat_VhVh(Q6_Vh_vasr_VhR(g_hi, 6), Q6_Vh_vasr_VhR(g_lo, 6));
  *r_out = Q6_Vub_vsat_VhVh(Q6_Vh_vasr_VhR(r_hi, 6), Q6_Vh_vasr_VhR(r_lo, 6));
}

// vrdelta control vectors to pack 32 4-byte lanes into 32 RGB24 pixels
// (96 bytes) starting at output byte 0, 96, 64 or 32, wrapping at 128
// (out[(start + 3*i + c) & 127] = in[4*i + c] for c = 0..2).
static const uint8_t kARGBToRGB24Ctrl0[128] __attribute__((aligned(128))) = {
    0x00, 0x00, 0x00, 0x04, 0x01, 0x03, 0x08, 0x0b, 0x02, 0x04, 0x06, 0x06,
    0x11, 0x11, 0x16, 0x15, 0x04, 0x04, 0x08, 0x08, 0x0d, 0x0f, 0x0c, 0x0b,
    0x22, 0x20, 0x22, 0x22, 0x2d, 0x29, 0x2a, 0x29, 0x08, 0x08, 0x08, 0x0c,
    0x11, 0x13, 0x10, 0x13, 0x1a, 0x1c, 0x1e, 0x1e, 0x19, 0x19, 0x16, 0x15,
    0x44, 0x44, 0x40, 0x40, 0x45, 0x47, 0x44, 0x43, 0x5a, 0x58, 0x52, 0x52,
    0x55, 0x51, 0x52, 0x51, 0x10, 0x10, 0x10, 0x14, 0x11, 0x13, 0x18, 0x1b,
    0x22, 0x24, 0x26, 0x26, 0x21, 0x21, 0x26, 0x25, 0x34, 0x34, 0x38, 0x38,
    0x3d, 0x3f, 0x3c, 0x3b, 0x32, 0x30, 0x32, 0x32, 0x2d, 0x29, 0x2a, 0x29,
    0x08, 0x08, 0x08, 0x0c, 0x01, 0x03, 0x00, 0x03, 0x0a, 0x0c, 0x0e, 0x0e,
    0x09, 0x09, 0x06, 0x05, 0x34, 0x34, 0x30, 0x30, 0x25, 0x27, 0x24, 0x23,
    0x2a, 0x28, 0x22, 0x22, 0x25, 0x21, 0x22, 0x21,
};
static const uint8_t kARGBToRGB24Ctrl96[128] __attribute__((aligned(128))) = {
    0x20, 0x20, 0x20, 0x24, 0x21, 0x23, 0x28, 0x2b, 0x22, 0x24, 0x26, 0x26,
    0x31, 0x31, 0x36, 0x35, 0x44, 0x44, 0x48, 0x48, 0x4d, 0x4f, 0x4c, 0x4b,
    0x42, 0x40, 0x42, 0x42, 0x4d, 0x49, 0x4a, 0x49, 0x68, 0x68, 0x68, 0x6c,
    0x71, 0x73, 0x70, 0x73, 0x7a, 0x7c, 0x7e, 0x7e, 0x79, 0x79, 0x76, 0x75,
    0x64, 0x64, 0x60, 0x60, 0x65, 0x67, 0x64, 0x63, 0x5a, 0x58, 0x52, 0x52,
    0x55, 0x51, 0x52, 0x51, 0x10, 0x10, 0x10, 0x14, 0x11, 0x13, 0x18, 0x1b,
    0x02, 0x04, 0x06, 0x06, 0x01, 0x01, 0x06, 0x05, 0x14, 0x14, 0x18, 0x18,
    0x1d, 0x1f, 0x1c, 0x1b, 0x12, 0x10, 0x12, 0x12, 0x0d, 0x09, 0x0a, 0x09,
    0x68, 0x68, 0x68, 0x6c, 0x61, 0x63, 0x60, 0x63, 0x4a, 0x4c, 0x4e, 0x4e,
    0x49, 0x49, 0x46, 0x45, 0x54, 0x54, 0x50, 0x50, 0x45, 0x47, 0x44, 0x43,
    0x4a, 0x48, 0x42, 0x42, 0x45, 0x41, 0x42, 0x41,
};
static const uint8_t kARGBToRGB24Ctrl64[128] __attribute__((aligned(128))) = {
    0x40, 0x40, 0x40, 0x44, 0x41, 0x43, 0x48, 0x4b, 0x42, 0x44, 0x46, 0x46,
    0x51, 0x51, 0x56, 0x55, 0x44, 0x44, 0x48, 0x48, 0x4d, 0x4f, 0x4c, 0x4b,
    0x62, 0x60, 0x62, 0x62, 0x6d, 0x69, 0x6a, 0x69, 0x08, 0x08, 0x08, 0x0c,
    0x11, 0x13, 0x10, 0x13, 0x1a, 0x1c, 0x1e, 0x1e, 0x19, 0x19, 0x16, 0x15,
    0x04, 0x04, 0x00, 0x00, 0x05, 0x07, 0x04, 0x03, 0x1a, 0x18, 0x12, 0x12,
    0x15, 0x11, 0x12, 0x11, 0x50, 0x50, 0x50, 0x54, 0x51, 0x53, 0x58, 0x5b,
    0x62, 0x64, 0x66, 0x66, 0x61, 0x61, 0x66, 0x65, 0x74, 0x74, 0x78, 0x78,
    0x7d, 0x7f, 0x7c, 0x7b, 0x72, 0x70, 0x72, 0x72, 0x6d, 0x69, 0x6a, 0x69,
    0x48, 0x48, 0x48, 0x4c, 0x41, 0x43, 0x40, 0x43, 0x4a, 0x4c, 0x4e, 0x4e,
    0x49, 0x49, 0x46, 0x45, 0x34, 0x34, 0x30, 0x30, 0x25, 0x27, 0x24, 0x23,
    0x2a, 0x28, 0x22, 0x22, 0x25, 0x21, 0x22, 0x21,
};
static const uint8_t kARGBToRGB24Ctrl32[128] __attribute__((aligned(128))) = {
    0x20, 0x20, 0x20, 0x24, 0x21, 0x23, 0x28, 0x2b, 0x22, 0x24, 0x26, 0x26,
    0x31, 0x31, 0x36, 0x35, 0x04, 0x04, 0x08, 0x08, 0x0d, 0x0f, 0x0c, 0x0b,
    0x02, 0x00, 0x02, 0x02, 0x0d, 0x09, 0x0a, 0x09, 0x28, 0x28, 0x28, 0x2c,
    0x31, 0x33, 0x30, 0x33, 0x3a, 0x3c, 0x3e, 0x3e, 0x39, 0x39, 0x36, 0x35,
    0x24, 0x24, 0x20, 0x20, 0x25, 0x27, 0x24, 0x23, 0x1a, 0x18, 0x12, 0x12,
    0x15, 0x11, 0x12, 0x11, 0x50, 0x50, 0x50, 0x54, 0x51, 0x53, 0x58, 0x5b,
    0x42, 0x44, 0x46, 0x46, 0x41, 0x41, 0x46, 0x45, 0x14, 0x14, 0x18, 0x18,
    0x1d, 0x1f, 0x1c, 0x1b, 0x12, 0x10, 0x12, 0x12, 0x0d, 0x09, 0x0a, 0x09,
    0x28, 0x28, 0x28, 0x2c, 0x21, 0x23, 0x20, 0x23, 0x0a, 0x0c, 0x0e, 0x0e,
    0x09, 0x09, 0x06, 0x05, 0x14, 0x14, 0x10, 0x10, 0x05, 0x07, 0x04, 0x03,
    0x0a, 0x08, 0x02, 0x02, 0x05, 0x01, 0x02, 0x01,
};

// Stores up to 128 3-byte pixels in memory order [b, g, r].
static __inline void StoreRGB24_HVX(uint8_t* dst_rgb24,
                                    HVX_Vector b,
                                    HVX_Vector g,
                                    HVX_Vector r,
                                    int w) {
  HVX_Vector v_ctrl0 = vloada(kARGBToRGB24Ctrl0);
  HVX_Vector v_ctrl1 = vloada(kARGBToRGB24Ctrl96);
  HVX_Vector v_ctrl2 = vloada(kARGBToRGB24Ctrl64);
  HVX_Vector v_ctrl3 = vloada(kARGBToRGB24Ctrl32);
  HVX_VectorPred q96 = Q6_Q_vsetq_R(96);
  HVX_VectorPred q64 = Q6_Q_vsetq_R(64);
  HVX_VectorPred q32 = Q6_Q_vsetq_R(32);
  HVX_VectorPair br = Q6_W_vshuff_VVR(r, b, -1);
  HVX_VectorPair gx = Q6_W_vshuff_VVR(g, g, -1);
  HVX_VectorPair p01 = Q6_W_vshuff_VVR(Q6_V_lo_W(gx), Q6_V_lo_W(br), -1);
  HVX_VectorPair p23 = Q6_W_vshuff_VVR(Q6_V_hi_W(gx), Q6_V_hi_W(br), -1);
  // Pack each 32 pixels of BGRX to 96 bytes of BGR, rotated so that
  // consecutive vectors can be combined with a mux.
  HVX_Vector p0 = Q6_V_vrdelta_VV(Q6_V_lo_W(p01), v_ctrl0);
  HVX_Vector p1 = Q6_V_vrdelta_VV(Q6_V_hi_W(p01), v_ctrl1);
  HVX_Vector p2 = Q6_V_vrdelta_VV(Q6_V_lo_W(p23), v_ctrl2);
  HVX_Vector p3 = Q6_V_vrdelta_VV(Q6_V_hi_W(p23), v_ctrl3);
  int dst_bytes = w * 3;
  vstoreu_partial(dst_rgb24, Q6_V_vmux_QVV(q96, p0, p1),
                  dst_bytes > 128 ? 128 : dst_bytes);
  if (dst_bytes > 128) {
    vstoreu_partial(dst_rgb24 + 128, Q6_V_vmux_QVV(q64, p1, p2),
                    dst_bytes > 256 ? 128 : dst_bytes - 128);
  }
  if (dst_bytes > 256) {
    vstoreu_partial(dst_rgb24 + 256, Q6_V_vmux_QVV(q32, p2, p3),
                    dst_bytes - 256);
  }
}

void I444ToARGBRow_HVX(const uint8_t* src_y,
                       const uint8_t* src_u,
                       const uint8_t* src_v,
                       uint8_t* dst_argb,
                       const struct YuvConstants* yuvconstants,
                       int width) {
  HVX_Vector a = Q6_Vb_vsplat_R(0xff);
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    HVX_Vector y = vloadu_partial_zero(src_y, w);
    HVX_Vector u = vloadu_partial_zero(src_u, w);
    HVX_Vector v = vloadu_partial_zero(src_v, w);
    HVX_Vector b, g, r;
    YuvToRgb_HVX(y, u, v, &b, &g, &r, yuvconstants);
    StoreARGB_HVX(dst_argb, b, g, r, a, w);
    src_y += 128;
    src_u += 128;
    src_v += 128;
    dst_argb += 512;
    width -= 128;
  }
}

void I444AlphaToARGBRow_HVX(const uint8_t* src_y,
                            const uint8_t* src_u,
                            const uint8_t* src_v,
                            const uint8_t* src_a,
                            uint8_t* dst_argb,
                            const struct YuvConstants* yuvconstants,
                            int width) {
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    HVX_Vector y = vloadu_partial_zero(src_y, w);
    HVX_Vector u = vloadu_partial_zero(src_u, w);
    HVX_Vector v = vloadu_partial_zero(src_v, w);
    HVX_Vector a = vloadu_partial_zero(src_a, w);
    HVX_Vector b, g, r;
    YuvToRgb_HVX(y, u, v, &b, &g, &r, yuvconstants);
    StoreARGB_HVX(dst_argb, b, g, r, a, w);
    src_y += 128;
    src_u += 128;
    src_v += 128;
    src_a += 128;
    dst_argb += 512;
    width -= 128;
  }
}

void I422ToARGBRow_HVX(const uint8_t* src_y,
                       const uint8_t* src_u,
                       const uint8_t* src_v,
                       uint8_t* dst_argb,
                       const struct YuvConstants* yuvconstants,
                       int width) {
  HVX_Vector a = Q6_Vb_vsplat_R(0xff);
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    int uv_w = (w + 1) >> 1;
    HVX_Vector y = vloadu_partial_zero(src_y, w);
    HVX_Vector u_sub = vloadu_partial_zero(src_u, uv_w);
    HVX_Vector v_sub = vloadu_partial_zero(src_v, uv_w);
    HVX_Vector u = Q6_V_lo_W(Q6_W_vshuff_VVR(u_sub, u_sub, -1));
    HVX_Vector v = Q6_V_lo_W(Q6_W_vshuff_VVR(v_sub, v_sub, -1));
    HVX_Vector b, g, r;
    YuvToRgb_HVX(y, u, v, &b, &g, &r, yuvconstants);
    StoreARGB_HVX(dst_argb, b, g, r, a, w);
    src_y += 128;
    src_u += 64;
    src_v += 64;
    dst_argb += 512;
    width -= 128;
  }
}

void I422AlphaToARGBRow_HVX(const uint8_t* src_y,
                            const uint8_t* src_u,
                            const uint8_t* src_v,
                            const uint8_t* src_a,
                            uint8_t* dst_argb,
                            const struct YuvConstants* yuvconstants,
                            int width) {
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    int uv_w = (w + 1) >> 1;
    HVX_Vector y = vloadu_partial_zero(src_y, w);
    HVX_Vector u_sub = vloadu_partial_zero(src_u, uv_w);
    HVX_Vector v_sub = vloadu_partial_zero(src_v, uv_w);
    HVX_Vector a = vloadu_partial_zero(src_a, w);
    HVX_Vector u = Q6_V_lo_W(Q6_W_vshuff_VVR(u_sub, u_sub, -1));
    HVX_Vector v = Q6_V_lo_W(Q6_W_vshuff_VVR(v_sub, v_sub, -1));
    HVX_Vector b, g, r;
    YuvToRgb_HVX(y, u, v, &b, &g, &r, yuvconstants);
    StoreARGB_HVX(dst_argb, b, g, r, a, w);
    src_y += 128;
    src_u += 64;
    src_v += 64;
    src_a += 128;
    dst_argb += 512;
    width -= 128;
  }
}

void I422ToAR30Row_HVX(const uint8_t* src_y,
                       const uint8_t* src_u,
                       const uint8_t* src_v,
                       uint8_t* dst_ar30,
                       const struct YuvConstants* yuvconstants,
                       int width) {
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    int uv_w = (w + 1) >> 1;
    HVX_Vector y = vloadu_partial_zero(src_y, w);
    HVX_Vector u_sub = vloadu_partial_zero(src_u, uv_w);
    HVX_Vector v_sub = vloadu_partial_zero(src_v, uv_w);
    HVX_Vector u = Q6_V_lo_W(Q6_W_vshuff_VVR(u_sub, u_sub, -1));
    HVX_Vector v = Q6_V_lo_W(Q6_W_vshuff_VVR(v_sub, v_sub, -1));
    HVX_Vector b_lo, b_hi, g_lo, g_hi, r_lo, r_hi;
    YuvToRgb16_HVX(y, u, v, &b_lo, &b_hi, &g_lo, &g_hi, &r_lo, &r_hi,
                   yuvconstants, -24);
    StoreAR30_HVX(dst_ar30, b_lo, b_hi, g_lo, g_hi, r_lo, r_hi, w);
    src_y += 128;
    src_u += 64;
    src_v += 64;
    dst_ar30 += 512;
    width -= 128;
  }
}

void I422ToRGBARow_HVX(const uint8_t* src_y,
                       const uint8_t* src_u,
                       const uint8_t* src_v,
                       uint8_t* dst_rgba,
                       const struct YuvConstants* yuvconstants,
                       int width) {
  HVX_Vector a = Q6_Vb_vsplat_R(0xff);
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    int uv_w = (w + 1) >> 1;
    HVX_Vector y = vloadu_partial_zero(src_y, w);
    HVX_Vector u_sub = vloadu_partial_zero(src_u, uv_w);
    HVX_Vector v_sub = vloadu_partial_zero(src_v, uv_w);
    HVX_Vector u = Q6_V_lo_W(Q6_W_vshuff_VVR(u_sub, u_sub, -1));
    HVX_Vector v = Q6_V_lo_W(Q6_W_vshuff_VVR(v_sub, v_sub, -1));
    HVX_Vector b, g, r;
    YuvToRgb_HVX(y, u, v, &b, &g, &r, yuvconstants);
    StoreARGB_HVX(dst_rgba, a, b, g, r, w);
    src_y += 128;
    src_u += 64;
    src_v += 64;
    dst_rgba += 512;
    width -= 128;
  }
}

void NV12ToARGBRow_HVX(const uint8_t* src_y,
                       const uint8_t* src_uv,
                       uint8_t* dst_argb,
                       const struct YuvConstants* yuvconstants,
                       int width) {
  HVX_Vector a = Q6_Vb_vsplat_R(0xff);
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    int uv_bytes = ((w + 1) >> 1) * 2;
    HVX_Vector y = vloadu_partial_zero(src_y, w);
    HVX_Vector uv = vloadu_partial_zero(src_uv, uv_bytes);
    HVX_VectorPair u_v = Q6_W_vdeal_VVR(uv, uv, -1);
    HVX_Vector u_sub = Q6_V_lo_W(u_v);
    HVX_Vector v_sub = Q6_V_hi_W(u_v);
    HVX_Vector u = Q6_V_lo_W(Q6_W_vshuff_VVR(u_sub, u_sub, -1));
    HVX_Vector v = Q6_V_lo_W(Q6_W_vshuff_VVR(v_sub, v_sub, -1));
    HVX_Vector b, g, r;
    YuvToRgb_HVX(y, u, v, &b, &g, &r, yuvconstants);
    StoreARGB_HVX(dst_argb, b, g, r, a, w);
    src_y += 128;
    src_uv += 128;
    dst_argb += 512;
    width -= 128;
  }
}

void NV21ToARGBRow_HVX(const uint8_t* src_y,
                       const uint8_t* src_vu,
                       uint8_t* dst_argb,
                       const struct YuvConstants* yuvconstants,
                       int width) {
  HVX_Vector a = Q6_Vb_vsplat_R(0xff);
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    int uv_bytes = ((w + 1) >> 1) * 2;
    HVX_Vector y = vloadu_partial_zero(src_y, w);
    HVX_Vector vu = vloadu_partial_zero(src_vu, uv_bytes);
    HVX_VectorPair v_u = Q6_W_vdeal_VVR(vu, vu, -1);
    HVX_Vector v_sub = Q6_V_lo_W(v_u);
    HVX_Vector u_sub = Q6_V_hi_W(v_u);
    HVX_Vector u = Q6_V_lo_W(Q6_W_vshuff_VVR(u_sub, u_sub, -1));
    HVX_Vector v = Q6_V_lo_W(Q6_W_vshuff_VVR(v_sub, v_sub, -1));
    HVX_Vector b, g, r;
    YuvToRgb_HVX(y, u, v, &b, &g, &r, yuvconstants);
    StoreARGB_HVX(dst_argb, b, g, r, a, w);
    src_y += 128;
    src_vu += 128;
    dst_argb += 512;
    width -= 128;
  }
}

#ifdef HAS_I444TORGB24ROW_HVX
void I444ToRGB24Row_HVX(const uint8_t* src_y,
                        const uint8_t* src_u,
                        const uint8_t* src_v,
                        uint8_t* dst_rgb24,
                        const struct YuvConstants* yuvconstants,
                        int width) {
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    HVX_Vector y = vloadu_partial_zero(src_y, w);
    HVX_Vector u = vloadu_partial_zero(src_u, w);
    HVX_Vector v = vloadu_partial_zero(src_v, w);
    HVX_Vector b, g, r;
    YuvToRgb_HVX(y, u, v, &b, &g, &r, yuvconstants);
    StoreRGB24_HVX(dst_rgb24, b, g, r, w);
    src_y += 128;
    src_u += 128;
    src_v += 128;
    dst_rgb24 += 384;
    width -= 128;
  }
}
#endif  // HAS_I444TORGB24ROW_HVX

#ifdef HAS_I422TORGB24ROW_HVX
void I422ToRGB24Row_HVX(const uint8_t* src_y,
                        const uint8_t* src_u,
                        const uint8_t* src_v,
                        uint8_t* dst_rgb24,
                        const struct YuvConstants* yuvconstants,
                        int width) {
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    int uv_w = (w + 1) >> 1;
    HVX_Vector y = vloadu_partial_zero(src_y, w);
    HVX_Vector u_sub = vloadu_partial_zero(src_u, uv_w);
    HVX_Vector v_sub = vloadu_partial_zero(src_v, uv_w);
    HVX_Vector u = Q6_V_lo_W(Q6_W_vshuff_VVR(u_sub, u_sub, -1));
    HVX_Vector v = Q6_V_lo_W(Q6_W_vshuff_VVR(v_sub, v_sub, -1));
    HVX_Vector b, g, r;
    YuvToRgb_HVX(y, u, v, &b, &g, &r, yuvconstants);
    StoreRGB24_HVX(dst_rgb24, b, g, r, w);
    src_y += 128;
    src_u += 64;
    src_v += 64;
    dst_rgb24 += 384;
    width -= 128;
  }
}
#endif  // HAS_I422TORGB24ROW_HVX

#ifdef HAS_NV12TORGB24ROW_HVX
void NV12ToRGB24Row_HVX(const uint8_t* src_y,
                        const uint8_t* src_uv,
                        uint8_t* dst_rgb24,
                        const struct YuvConstants* yuvconstants,
                        int width) {
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    int uv_bytes = ((w + 1) >> 1) * 2;
    HVX_Vector y = vloadu_partial_zero(src_y, w);
    HVX_Vector uv = vloadu_partial_zero(src_uv, uv_bytes);
    HVX_Vector u = Q6_Vb_vshuffe_VbVb(uv, uv);
    HVX_Vector v = Q6_Vb_vshuffo_VbVb(uv, uv);
    HVX_Vector b, g, r;
    YuvToRgb_HVX(y, u, v, &b, &g, &r, yuvconstants);
    StoreRGB24_HVX(dst_rgb24, b, g, r, w);
    src_y += 128;
    src_uv += 128;
    dst_rgb24 += 384;
    width -= 128;
  }
}
#endif  // HAS_NV12TORGB24ROW_HVX

#ifdef HAS_NV21TORGB24ROW_HVX
void NV21ToRGB24Row_HVX(const uint8_t* src_y,
                        const uint8_t* src_vu,
                        uint8_t* dst_rgb24,
                        const struct YuvConstants* yuvconstants,
                        int width) {
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    int uv_bytes = ((w + 1) >> 1) * 2;
    HVX_Vector y = vloadu_partial_zero(src_y, w);
    HVX_Vector vu = vloadu_partial_zero(src_vu, uv_bytes);
    HVX_Vector v = Q6_Vb_vshuffe_VbVb(vu, vu);
    HVX_Vector u = Q6_Vb_vshuffo_VbVb(vu, vu);
    HVX_Vector b, g, r;
    YuvToRgb_HVX(y, u, v, &b, &g, &r, yuvconstants);
    StoreRGB24_HVX(dst_rgb24, b, g, r, w);
    src_y += 128;
    src_vu += 128;
    dst_rgb24 += 384;
    width -= 128;
  }
}
#endif  // HAS_NV21TORGB24ROW_HVX

#ifdef HAS_I210TOARGBROW_HVX
void I210ToARGBRow_HVX(const uint16_t* src_y,
                       const uint16_t* src_u,
                       const uint16_t* src_v,
                       uint8_t* dst_argb,
                       const struct YuvConstants* yuvconstants,
                       int width) {
  HVX_Vector a = Q6_Vb_vsplat_R(0xff);
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    int uv_bytes = ((w + 1) >> 1) * 2;
    HVX_Vector y0, y1;
    LoadU16x2_HVX(src_y, w, &y0, &y1);
    y0 = Q6_V_vor_VV(Q6_Vh_vasl_VhR(y0, 6), Q6_Vuh_vlsr_VuhR(y0, 4));
    y1 = Q6_V_vor_VV(Q6_Vh_vasl_VhR(y1, 6), Q6_Vuh_vlsr_VuhR(y1, 4));
    HVX_Vector u16 = Q6_Vuh_vlsr_VuhR(vloadu_partial_zero(src_u, uv_bytes), 2);
    HVX_Vector v16 = Q6_Vuh_vlsr_VuhR(vloadu_partial_zero(src_v, uv_bytes), 2);
    HVX_Vector u = Q6_Vub_vsat_VhVh(u16, u16);
    HVX_Vector v = Q6_Vub_vsat_VhVh(v16, v16);
    HVX_Vector b, g, r;
    Yuv16ToRgb_HVX(y0, y1, u, v, &b, &g, &r, yuvconstants);
    StoreARGB_HVX(dst_argb, b, g, r, a, w);
    src_y += 128;
    src_u += 64;
    src_v += 64;
    dst_argb += 512;
    width -= 128;
  }
}
#endif  // HAS_I210TOARGBROW_HVX

#ifdef HAS_I210TOAR30ROW_HVX
void I210ToAR30Row_HVX(const uint16_t* src_y,
                       const uint16_t* src_u,
                       const uint16_t* src_v,
                       uint8_t* dst_ar30,
                       const struct YuvConstants* yuvconstants,
                       int width) {
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    int uv_bytes = ((w + 1) >> 1) * 2;
    HVX_Vector y0, y1;
    LoadU16x2_HVX(src_y, w, &y0, &y1);
    y0 = Q6_V_vor_VV(Q6_Vh_vasl_VhR(y0, 6), Q6_Vuh_vlsr_VuhR(y0, 4));
    y1 = Q6_V_vor_VV(Q6_Vh_vasl_VhR(y1, 6), Q6_Vuh_vlsr_VuhR(y1, 4));
    HVX_Vector u16 = Q6_Vuh_vlsr_VuhR(vloadu_partial_zero(src_u, uv_bytes), 2);
    HVX_Vector v16 = Q6_Vuh_vlsr_VuhR(vloadu_partial_zero(src_v, uv_bytes), 2);
    HVX_Vector u = Q6_Vub_vsat_VhVh(u16, u16);
    HVX_Vector v = Q6_Vub_vsat_VhVh(v16, v16);
    HVX_Vector b_lo, b_hi, g_lo, g_hi, r_lo, r_hi;
    Yuv16ToRgb16_HVX(y0, y1, u, v, &b_lo, &b_hi, &g_lo, &g_hi, &r_lo, &r_hi,
                     yuvconstants);
    StoreAR30_HVX(dst_ar30, b_lo, b_hi, g_lo, g_hi, r_lo, r_hi, w);
    src_y += 128;
    src_u += 64;
    src_v += 64;
    dst_ar30 += 512;
    width -= 128;
  }
}
#endif  // HAS_I210TOAR30ROW_HVX

#ifdef HAS_I210TOAB4HROW_HVX
// Converts 16-bit 8.6 fixed point in [0, 16320] to exact IEEE-754 FP16
// v * 2^-11 where v = (clamp(c, 0, 16320) * 4112 + 16384) >> 15 in [0, 2048].
// Pure 16-bit integer conversion via clz16: exact for every v in [0, 2048].
static __inline HVX_Vector Fixed14ToHalf_HVX(HVX_Vector c,
                                             HVX_Vector zero,
                                             HVX_Vector v16320,
                                             HVX_Vector v4112,
                                             HVX_Vector v18) {
  HVX_Vector clamped = Q6_Vh_vmin_VhVh(Q6_Vh_vmax_VhVh(c, zero), v16320);
  HVX_Vector v = Q6_Vh_vmpy_VhVh_s1_rnd_sat(clamped, v4112);
  HVX_Vector lz = Q6_Vuh_vcl0_Vuh(v);
  HVX_Vector mant = Q6_Vuh_vlsr_VuhR(Q6_Vh_vasl_VhVh(v, lz), 5);
  HVX_Vector exp = Q6_Vh_vasl_VhR(Q6_Vh_vsub_VhVh(v18, lz), 10);
  HVX_Vector fp16 = Q6_Vh_vadd_VhVh(exp, mant);
  return Q6_V_vmux_QVV(Q6_Q_vcmp_eq_VhVh(v, zero), zero, fp16);
}

static __inline void StoreAB4H64_HVX(uint8_t* dst_ab4h,
                                     HVX_Vector r,
                                     HVX_Vector g,
                                     HVX_Vector b,
                                     HVX_Vector a,
                                     int dst_bytes) {
  HVX_VectorPair rg = Q6_W_vshuff_VVR(g, r, -2);
  HVX_VectorPair ba = Q6_W_vshuff_VVR(a, b, -2);
  HVX_VectorPair q0 = Q6_W_vshuff_VVR(Q6_V_lo_W(ba), Q6_V_lo_W(rg), -4);
  HVX_VectorPair q1 = Q6_W_vshuff_VVR(Q6_V_hi_W(ba), Q6_V_hi_W(rg), -4);
  vstoreu_partial(dst_ab4h, Q6_V_lo_W(q0), dst_bytes > 128 ? 128 : dst_bytes);
  if (dst_bytes > 128) {
    vstoreu_partial(dst_ab4h + 128, Q6_V_hi_W(q0),
                    dst_bytes > 256 ? 128 : dst_bytes - 128);
  }
  if (dst_bytes > 256) {
    vstoreu_partial(dst_ab4h + 256, Q6_V_lo_W(q1),
                    dst_bytes > 384 ? 128 : dst_bytes - 256);
  }
  if (dst_bytes > 384) {
    vstoreu_partial(dst_ab4h + 384, Q6_V_hi_W(q1),
                    dst_bytes > 512 ? 128 : dst_bytes - 384);
  }
}

void I210ToAB4HRow_HVX(const uint16_t* src_y,
                       const uint16_t* src_u,
                       const uint16_t* src_v,
                       uint8_t* dst_ab4h,
                       const struct YuvConstants* yuvconstants,
                       int width) {
  HVX_Vector zero = Q6_V_vzero();
  HVX_Vector v16320 = Q6_Vh_vsplat_R(16320);
  HVX_Vector v4112 = Q6_Vh_vsplat_R(4112);
  HVX_Vector v18 = Q6_Vh_vsplat_R(18);
  HVX_Vector a = Q6_Vh_vsplat_R(0x3c00);
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    int uv_bytes = ((w + 1) >> 1) * 2;
    HVX_Vector y0, y1;
    LoadU16x2_HVX(src_y, w, &y0, &y1);
    y0 = Q6_V_vor_VV(Q6_Vh_vasl_VhR(y0, 6), Q6_Vuh_vlsr_VuhR(y0, 4));
    y1 = Q6_V_vor_VV(Q6_Vh_vasl_VhR(y1, 6), Q6_Vuh_vlsr_VuhR(y1, 4));
    HVX_Vector u16 = Q6_Vuh_vlsr_VuhR(vloadu_partial_zero(src_u, uv_bytes), 2);
    HVX_Vector v16 = Q6_Vuh_vlsr_VuhR(vloadu_partial_zero(src_v, uv_bytes), 2);
    HVX_Vector u = Q6_Vub_vsat_VhVh(u16, u16);
    HVX_Vector v = Q6_Vub_vsat_VhVh(v16, v16);
    HVX_Vector b_lo, b_hi, g_lo, g_hi, r_lo, r_hi;
    Yuv16ToRgb16Bias_HVX(y0, y1, u, v, &b_lo, &b_hi, &g_lo, &g_hi, &r_lo, &r_hi,
                         yuvconstants, 32);
    HVX_Vector rf_lo = Fixed14ToHalf_HVX(r_lo, zero, v16320, v4112, v18);
    HVX_Vector rf_hi = Fixed14ToHalf_HVX(r_hi, zero, v16320, v4112, v18);
    HVX_Vector gf_lo = Fixed14ToHalf_HVX(g_lo, zero, v16320, v4112, v18);
    HVX_Vector gf_hi = Fixed14ToHalf_HVX(g_hi, zero, v16320, v4112, v18);
    HVX_Vector bf_lo = Fixed14ToHalf_HVX(b_lo, zero, v16320, v4112, v18);
    HVX_Vector bf_hi = Fixed14ToHalf_HVX(b_hi, zero, v16320, v4112, v18);
    HVX_VectorPair r = Q6_W_vshuff_VVR(rf_hi, rf_lo, -2);
    HVX_VectorPair g = Q6_W_vshuff_VVR(gf_hi, gf_lo, -2);
    HVX_VectorPair b = Q6_W_vshuff_VVR(bf_hi, bf_lo, -2);
    int dst_bytes = w * 8;
    StoreAB4H64_HVX(dst_ab4h, Q6_V_lo_W(r), Q6_V_lo_W(g), Q6_V_lo_W(b), a,
                    dst_bytes);
    if (dst_bytes > 512) {
      StoreAB4H64_HVX(dst_ab4h + 512, Q6_V_hi_W(r), Q6_V_hi_W(g), Q6_V_hi_W(b),
                      a, dst_bytes - 512);
    }
    src_y += 128;
    src_u += 64;
    src_v += 64;
    dst_ab4h += 1024;
    width -= 128;
  }
}
#endif  // HAS_I210TOAB4HROW_HVX

#ifdef HAS_I210ALPHATOARGBROW_HVX
void I210AlphaToARGBRow_HVX(const uint16_t* src_y,
                            const uint16_t* src_u,
                            const uint16_t* src_v,
                            const uint16_t* src_a,
                            uint8_t* dst_argb,
                            const struct YuvConstants* yuvconstants,
                            int width) {
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    int uv_bytes = ((w + 1) >> 1) * 2;
    HVX_Vector y0, y1, a0, a1;
    LoadU16x2_HVX(src_y, w, &y0, &y1);
    LoadU16x2_HVX(src_a, w, &a0, &a1);
    y0 = Q6_V_vor_VV(Q6_Vh_vasl_VhR(y0, 6), Q6_Vuh_vlsr_VuhR(y0, 4));
    y1 = Q6_V_vor_VV(Q6_Vh_vasl_VhR(y1, 6), Q6_Vuh_vlsr_VuhR(y1, 4));
    HVX_Vector u16 = Q6_Vuh_vlsr_VuhR(vloadu_partial_zero(src_u, uv_bytes), 2);
    HVX_Vector v16 = Q6_Vuh_vlsr_VuhR(vloadu_partial_zero(src_v, uv_bytes), 2);
    HVX_Vector u = Q6_Vub_vsat_VhVh(u16, u16);
    HVX_Vector v = Q6_Vub_vsat_VhVh(v16, v16);
    HVX_Vector a = Q6_Vub_vpack_VhVh_sat(Q6_Vuh_vlsr_VuhR(a1, 2),
                                         Q6_Vuh_vlsr_VuhR(a0, 2));
    HVX_Vector b, g, r;
    Yuv16ToRgb_HVX(y0, y1, u, v, &b, &g, &r, yuvconstants);
    StoreARGB_HVX(dst_argb, b, g, r, a, w);
    src_y += 128;
    src_u += 64;
    src_v += 64;
    src_a += 128;
    dst_argb += 512;
    width -= 128;
  }
}
#endif  // HAS_I210ALPHATOARGBROW_HVX

#ifdef HAS_I410TOARGBROW_HVX
void I410ToARGBRow_HVX(const uint16_t* src_y,
                       const uint16_t* src_u,
                       const uint16_t* src_v,
                       uint8_t* dst_argb,
                       const struct YuvConstants* yuvconstants,
                       int width) {
  HVX_Vector a = Q6_Vb_vsplat_R(0xff);
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    HVX_Vector y0, y1, u0, u1, v0, v1;
    LoadU16x2_HVX(src_y, w, &y0, &y1);
    LoadU16x2_HVX(src_u, w, &u0, &u1);
    LoadU16x2_HVX(src_v, w, &v0, &v1);
    y0 = Q6_V_vor_VV(Q6_Vh_vasl_VhR(y0, 6), Q6_Vuh_vlsr_VuhR(y0, 4));
    y1 = Q6_V_vor_VV(Q6_Vh_vasl_VhR(y1, 6), Q6_Vuh_vlsr_VuhR(y1, 4));
    HVX_Vector u = Q6_Vub_vpack_VhVh_sat(Q6_Vuh_vlsr_VuhR(u1, 2),
                                         Q6_Vuh_vlsr_VuhR(u0, 2));
    HVX_Vector v = Q6_Vub_vpack_VhVh_sat(Q6_Vuh_vlsr_VuhR(v1, 2),
                                         Q6_Vuh_vlsr_VuhR(v0, 2));
    HVX_Vector b, g, r;
    Yuv16ToRgb_HVX(y0, y1, u, v, &b, &g, &r, yuvconstants);
    StoreARGB_HVX(dst_argb, b, g, r, a, w);
    src_y += 128;
    src_u += 128;
    src_v += 128;
    dst_argb += 512;
    width -= 128;
  }
}
#endif  // HAS_I410TOARGBROW_HVX

#ifdef HAS_I410TOAR30ROW_HVX
void I410ToAR30Row_HVX(const uint16_t* src_y,
                       const uint16_t* src_u,
                       const uint16_t* src_v,
                       uint8_t* dst_ar30,
                       const struct YuvConstants* yuvconstants,
                       int width) {
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    HVX_Vector y0, y1, u0, u1, v0, v1;
    LoadU16x2_HVX(src_y, w, &y0, &y1);
    LoadU16x2_HVX(src_u, w, &u0, &u1);
    LoadU16x2_HVX(src_v, w, &v0, &v1);
    y0 = Q6_V_vor_VV(Q6_Vh_vasl_VhR(y0, 6), Q6_Vuh_vlsr_VuhR(y0, 4));
    y1 = Q6_V_vor_VV(Q6_Vh_vasl_VhR(y1, 6), Q6_Vuh_vlsr_VuhR(y1, 4));
    HVX_Vector u = Q6_Vub_vpack_VhVh_sat(Q6_Vuh_vlsr_VuhR(u1, 2),
                                         Q6_Vuh_vlsr_VuhR(u0, 2));
    HVX_Vector v = Q6_Vub_vpack_VhVh_sat(Q6_Vuh_vlsr_VuhR(v1, 2),
                                         Q6_Vuh_vlsr_VuhR(v0, 2));
    HVX_Vector b_lo, b_hi, g_lo, g_hi, r_lo, r_hi;
    Yuv16ToRgb16_HVX(y0, y1, u, v, &b_lo, &b_hi, &g_lo, &g_hi, &r_lo, &r_hi,
                     yuvconstants);
    StoreAR30_HVX(dst_ar30, b_lo, b_hi, g_lo, g_hi, r_lo, r_hi, w);
    src_y += 128;
    src_u += 128;
    src_v += 128;
    dst_ar30 += 512;
    width -= 128;
  }
}
#endif  // HAS_I410TOAR30ROW_HVX

#ifdef HAS_I410ALPHATOARGBROW_HVX
void I410AlphaToARGBRow_HVX(const uint16_t* src_y,
                            const uint16_t* src_u,
                            const uint16_t* src_v,
                            const uint16_t* src_a,
                            uint8_t* dst_argb,
                            const struct YuvConstants* yuvconstants,
                            int width) {
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    HVX_Vector y0, y1, u0, u1, v0, v1, a0, a1;
    LoadU16x2_HVX(src_y, w, &y0, &y1);
    LoadU16x2_HVX(src_u, w, &u0, &u1);
    LoadU16x2_HVX(src_v, w, &v0, &v1);
    LoadU16x2_HVX(src_a, w, &a0, &a1);
    y0 = Q6_V_vor_VV(Q6_Vh_vasl_VhR(y0, 6), Q6_Vuh_vlsr_VuhR(y0, 4));
    y1 = Q6_V_vor_VV(Q6_Vh_vasl_VhR(y1, 6), Q6_Vuh_vlsr_VuhR(y1, 4));
    HVX_Vector u = Q6_Vub_vpack_VhVh_sat(Q6_Vuh_vlsr_VuhR(u1, 2),
                                         Q6_Vuh_vlsr_VuhR(u0, 2));
    HVX_Vector v = Q6_Vub_vpack_VhVh_sat(Q6_Vuh_vlsr_VuhR(v1, 2),
                                         Q6_Vuh_vlsr_VuhR(v0, 2));
    HVX_Vector a = Q6_Vub_vpack_VhVh_sat(Q6_Vuh_vlsr_VuhR(a1, 2),
                                         Q6_Vuh_vlsr_VuhR(a0, 2));
    HVX_Vector b, g, r;
    Yuv16ToRgb_HVX(y0, y1, u, v, &b, &g, &r, yuvconstants);
    StoreARGB_HVX(dst_argb, b, g, r, a, w);
    src_y += 128;
    src_u += 128;
    src_v += 128;
    src_a += 128;
    dst_argb += 512;
    width -= 128;
  }
}
#endif  // HAS_I410ALPHATOARGBROW_HVX

#ifdef HAS_I212TOARGBROW_HVX
void I212ToARGBRow_HVX(const uint16_t* src_y,
                       const uint16_t* src_u,
                       const uint16_t* src_v,
                       uint8_t* dst_argb,
                       const struct YuvConstants* yuvconstants,
                       int width) {
  HVX_Vector a = Q6_Vb_vsplat_R(0xff);
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    int uv_bytes = ((w + 1) >> 1) * 2;
    HVX_Vector y0, y1;
    LoadU16x2_HVX(src_y, w, &y0, &y1);
    y0 = Q6_V_vor_VV(Q6_Vh_vasl_VhR(y0, 4), Q6_Vuh_vlsr_VuhR(y0, 8));
    y1 = Q6_V_vor_VV(Q6_Vh_vasl_VhR(y1, 4), Q6_Vuh_vlsr_VuhR(y1, 8));
    HVX_Vector u16 = Q6_Vuh_vlsr_VuhR(vloadu_partial_zero(src_u, uv_bytes), 4);
    HVX_Vector v16 = Q6_Vuh_vlsr_VuhR(vloadu_partial_zero(src_v, uv_bytes), 4);
    HVX_Vector u = Q6_Vub_vsat_VhVh(u16, u16);
    HVX_Vector v = Q6_Vub_vsat_VhVh(v16, v16);
    HVX_Vector b, g, r;
    Yuv16ToRgb_HVX(y0, y1, u, v, &b, &g, &r, yuvconstants);
    StoreARGB_HVX(dst_argb, b, g, r, a, w);
    src_y += 128;
    src_u += 64;
    src_v += 64;
    dst_argb += 512;
    width -= 128;
  }
}
#endif  // HAS_I212TOARGBROW_HVX

#ifdef HAS_I212TOAR30ROW_HVX
void I212ToAR30Row_HVX(const uint16_t* src_y,
                       const uint16_t* src_u,
                       const uint16_t* src_v,
                       uint8_t* dst_ar30,
                       const struct YuvConstants* yuvconstants,
                       int width) {
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    int uv_bytes = ((w + 1) >> 1) * 2;
    HVX_Vector y0, y1;
    LoadU16x2_HVX(src_y, w, &y0, &y1);
    y0 = Q6_V_vor_VV(Q6_Vh_vasl_VhR(y0, 4), Q6_Vuh_vlsr_VuhR(y0, 8));
    y1 = Q6_V_vor_VV(Q6_Vh_vasl_VhR(y1, 4), Q6_Vuh_vlsr_VuhR(y1, 8));
    HVX_Vector u16 = Q6_Vuh_vlsr_VuhR(vloadu_partial_zero(src_u, uv_bytes), 4);
    HVX_Vector v16 = Q6_Vuh_vlsr_VuhR(vloadu_partial_zero(src_v, uv_bytes), 4);
    HVX_Vector u = Q6_Vub_vsat_VhVh(u16, u16);
    HVX_Vector v = Q6_Vub_vsat_VhVh(v16, v16);
    HVX_Vector b_lo, b_hi, g_lo, g_hi, r_lo, r_hi;
    Yuv16ToRgb16_HVX(y0, y1, u, v, &b_lo, &b_hi, &g_lo, &g_hi, &r_lo, &r_hi,
                     yuvconstants);
    StoreAR30_HVX(dst_ar30, b_lo, b_hi, g_lo, g_hi, r_lo, r_hi, w);
    src_y += 128;
    src_u += 64;
    src_v += 64;
    dst_ar30 += 512;
    width -= 128;
  }
}
#endif  // HAS_I212TOAR30ROW_HVX

#ifdef HAS_P210TOARGBROW_HVX
void P210ToARGBRow_HVX(const uint16_t* src_y,
                       const uint16_t* src_uv,
                       uint8_t* dst_argb,
                       const struct YuvConstants* yuvconstants,
                       int width) {
  HVX_Vector a = Q6_Vb_vsplat_R(0xff);
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    int uv_count = ((w + 1) >> 1) * 2;
    HVX_Vector y0, y1, uv0, uv1;
    LoadU16x2_HVX(src_y, w, &y0, &y1);
    LoadU16x2_HVX(src_uv, uv_count, &uv0, &uv1);
    HVX_Vector uv = Q6_Vb_vpacko_VhVh(uv1, uv0);
    HVX_Vector u = Q6_Vb_vshuffe_VbVb(uv, uv);
    HVX_Vector v = Q6_Vb_vshuffo_VbVb(uv, uv);
    HVX_Vector b, g, r;
    Yuv16ToRgb_HVX(y0, y1, u, v, &b, &g, &r, yuvconstants);
    StoreARGB_HVX(dst_argb, b, g, r, a, w);
    src_y += 128;
    src_uv += 128;
    dst_argb += 512;
    width -= 128;
  }
}
#endif  // HAS_P210TOARGBROW_HVX

#ifdef HAS_P210TOAR30ROW_HVX
void P210ToAR30Row_HVX(const uint16_t* src_y,
                       const uint16_t* src_uv,
                       uint8_t* dst_ar30,
                       const struct YuvConstants* yuvconstants,
                       int width) {
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    int uv_count = ((w + 1) >> 1) * 2;
    HVX_Vector y0, y1, uv0, uv1;
    LoadU16x2_HVX(src_y, w, &y0, &y1);
    LoadU16x2_HVX(src_uv, uv_count, &uv0, &uv1);
    HVX_Vector uv = Q6_Vb_vpacko_VhVh(uv1, uv0);
    HVX_Vector u = Q6_Vb_vshuffe_VbVb(uv, uv);
    HVX_Vector v = Q6_Vb_vshuffo_VbVb(uv, uv);
    HVX_Vector b_lo, b_hi, g_lo, g_hi, r_lo, r_hi;
    Yuv16ToRgb16_HVX(y0, y1, u, v, &b_lo, &b_hi, &g_lo, &g_hi, &r_lo, &r_hi,
                     yuvconstants);
    StoreAR30_HVX(dst_ar30, b_lo, b_hi, g_lo, g_hi, r_lo, r_hi, w);
    src_y += 128;
    src_uv += 128;
    dst_ar30 += 512;
    width -= 128;
  }
}
#endif  // HAS_P210TOAR30ROW_HVX

#ifdef HAS_P410TOARGBROW_HVX
void P410ToARGBRow_HVX(const uint16_t* src_y,
                       const uint16_t* src_uv,
                       uint8_t* dst_argb,
                       const struct YuvConstants* yuvconstants,
                       int width) {
  HVX_Vector a = Q6_Vb_vsplat_R(0xff);
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    int uv_bytes = w * 4;
    HVX_Vector y0, y1;
    LoadU16x2_HVX(src_y, w, &y0, &y1);
    HVX_Vector uv0 = vloadu_partial_zero(src_uv, uv_bytes > 128 ? 128 : uv_bytes);
    HVX_Vector uv1 =
        uv_bytes > 128
            ? vloadu_partial_zero((const uint8_t*)src_uv + 128,
                                  uv_bytes > 256 ? 128 : uv_bytes - 128)
            : Q6_V_vzero();
    HVX_Vector uv2 =
        uv_bytes > 256
            ? vloadu_partial_zero((const uint8_t*)src_uv + 256,
                                  uv_bytes > 384 ? 128 : uv_bytes - 256)
            : Q6_V_vzero();
    HVX_Vector uv3 = uv_bytes > 384
                         ? vloadu_partial_zero((const uint8_t*)src_uv + 384,
                                               uv_bytes - 384)
                         : Q6_V_vzero();
    HVX_Vector uv01 = Q6_Vb_vpacko_VhVh(uv1, uv0);
    HVX_Vector uv23 = Q6_Vb_vpacko_VhVh(uv3, uv2);
    HVX_VectorPair uv_de = Q6_W_vdeal_VVR(uv23, uv01, -1);
    HVX_Vector u = Q6_V_lo_W(uv_de);
    HVX_Vector v = Q6_V_hi_W(uv_de);
    HVX_Vector b, g, r;
    Yuv16ToRgb_HVX(y0, y1, u, v, &b, &g, &r, yuvconstants);
    StoreARGB_HVX(dst_argb, b, g, r, a, w);
    src_y += 128;
    src_uv += 256;
    dst_argb += 512;
    width -= 128;
  }
}
#endif  // HAS_P410TOARGBROW_HVX

#ifdef HAS_P410TOAR30ROW_HVX
void P410ToAR30Row_HVX(const uint16_t* src_y,
                       const uint16_t* src_uv,
                       uint8_t* dst_ar30,
                       const struct YuvConstants* yuvconstants,
                       int width) {
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    int uv_bytes = w * 4;
    HVX_Vector y0, y1;
    LoadU16x2_HVX(src_y, w, &y0, &y1);
    HVX_Vector uv0 = vloadu_partial_zero(src_uv, uv_bytes > 128 ? 128 : uv_bytes);
    HVX_Vector uv1 =
        uv_bytes > 128
            ? vloadu_partial_zero((const uint8_t*)src_uv + 128,
                                  uv_bytes > 256 ? 128 : uv_bytes - 128)
            : Q6_V_vzero();
    HVX_Vector uv2 =
        uv_bytes > 256
            ? vloadu_partial_zero((const uint8_t*)src_uv + 256,
                                  uv_bytes > 384 ? 128 : uv_bytes - 256)
            : Q6_V_vzero();
    HVX_Vector uv3 = uv_bytes > 384
                         ? vloadu_partial_zero((const uint8_t*)src_uv + 384,
                                               uv_bytes - 384)
                         : Q6_V_vzero();
    HVX_Vector uv01 = Q6_Vb_vpacko_VhVh(uv1, uv0);
    HVX_Vector uv23 = Q6_Vb_vpacko_VhVh(uv3, uv2);
    HVX_VectorPair uv_de = Q6_W_vdeal_VVR(uv23, uv01, -1);
    HVX_Vector u = Q6_V_lo_W(uv_de);
    HVX_Vector v = Q6_V_hi_W(uv_de);
    HVX_Vector b_lo, b_hi, g_lo, g_hi, r_lo, r_hi;
    Yuv16ToRgb16_HVX(y0, y1, u, v, &b_lo, &b_hi, &g_lo, &g_hi, &r_lo, &r_hi,
                     yuvconstants);
    StoreAR30_HVX(dst_ar30, b_lo, b_hi, g_lo, g_hi, r_lo, r_hi, w);
    src_y += 128;
    src_uv += 256;
    dst_ar30 += 512;
    width -= 128;
  }
}
#endif  // HAS_P410TOAR30ROW_HVX

void ARGBToYMatrixRow_HVX(const uint8_t* src_argb,
                          uint8_t* dst_y,
                          int width,
                          const struct ArgbConstants* c) {
  uint32_t coeff_y;
  uint16_t add_y;
  memcpy(&coeff_y, c->kRGBToY, sizeof(coeff_y));
  memcpy(&add_y, c->kAddY, sizeof(add_y));
  HVX_Vector v_add_y = Q6_V_vsplat_R((uint32_t)add_y);
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    int src_bytes = w * 4;
    HVX_Vector s0 =
        vloadu_partial_zero(src_argb, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector s1 =
        src_bytes > 128
            ? vloadu_partial_zero(src_argb + 128,
                                  src_bytes > 256 ? 128 : src_bytes - 128)
            : Q6_V_vzero();
    HVX_Vector s2 =
        src_bytes > 256
            ? vloadu_partial_zero(src_argb + 256,
                                  src_bytes > 384 ? 128 : src_bytes - 256)
            : Q6_V_vzero();
    HVX_Vector s3 = src_bytes > 384
                        ? vloadu_partial_zero(src_argb + 384, src_bytes - 384)
                        : Q6_V_vzero();
    HVX_Vector y0 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vadd_VwVw(Q6_Vuw_vrmpy_VubRub(s0, coeff_y), v_add_y), 8);
    HVX_Vector y1 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vadd_VwVw(Q6_Vuw_vrmpy_VubRub(s1, coeff_y), v_add_y), 8);
    HVX_Vector y2 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vadd_VwVw(Q6_Vuw_vrmpy_VubRub(s2, coeff_y), v_add_y), 8);
    HVX_Vector y3 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vadd_VwVw(Q6_Vuw_vrmpy_VubRub(s3, coeff_y), v_add_y), 8);
    HVX_Vector y01 = Q6_Vh_vpacke_VwVw(y1, y0);
    HVX_Vector y23 = Q6_Vh_vpacke_VwVw(y3, y2);
    HVX_Vector out = Q6_Vb_vpacke_VhVh(y23, y01);
    vstoreu_partial(dst_y, out, w);
    src_argb += 512;
    dst_y += 128;
    width -= 128;
  }
}

void ARGBToUV444MatrixRow_HVX(const uint8_t* src_argb,
                              uint8_t* dst_u,
                              uint8_t* dst_v,
                              int width,
                              const struct ArgbConstants* c) {
  int32_t coeff_u;
  int32_t coeff_v;
  uint16_t add_uv;
  memcpy(&coeff_u, c->kRGBToU, sizeof(coeff_u));
  memcpy(&coeff_v, c->kRGBToV, sizeof(coeff_v));
  memcpy(&add_uv, c->kAddUV, sizeof(add_uv));
  HVX_Vector v_add_uv = Q6_V_vsplat_R((uint32_t)add_uv);
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    int src_bytes = w * 4;
    HVX_Vector s0 =
        vloadu_partial_zero(src_argb, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector s1 =
        src_bytes > 128
            ? vloadu_partial_zero(src_argb + 128,
                                  src_bytes > 256 ? 128 : src_bytes - 128)
            : Q6_V_vzero();
    HVX_Vector s2 =
        src_bytes > 256
            ? vloadu_partial_zero(src_argb + 256,
                                  src_bytes > 384 ? 128 : src_bytes - 256)
            : Q6_V_vzero();
    HVX_Vector s3 = src_bytes > 384
                        ? vloadu_partial_zero(src_argb + 384, src_bytes - 384)
                        : Q6_V_vzero();

    HVX_Vector u0 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vsub_VwVw(v_add_uv, Q6_Vw_vrmpy_VubRb(s0, coeff_u)), 8);
    HVX_Vector u1 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vsub_VwVw(v_add_uv, Q6_Vw_vrmpy_VubRb(s1, coeff_u)), 8);
    HVX_Vector u2 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vsub_VwVw(v_add_uv, Q6_Vw_vrmpy_VubRb(s2, coeff_u)), 8);
    HVX_Vector u3 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vsub_VwVw(v_add_uv, Q6_Vw_vrmpy_VubRb(s3, coeff_u)), 8);
    HVX_Vector u_out =
        Q6_Vb_vpacke_VhVh(Q6_Vh_vpacke_VwVw(u3, u2), Q6_Vh_vpacke_VwVw(u1, u0));
    vstoreu_partial(dst_u, u_out, w);

    HVX_Vector v0 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vsub_VwVw(v_add_uv, Q6_Vw_vrmpy_VubRb(s0, coeff_v)), 8);
    HVX_Vector v1 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vsub_VwVw(v_add_uv, Q6_Vw_vrmpy_VubRb(s1, coeff_v)), 8);
    HVX_Vector v2 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vsub_VwVw(v_add_uv, Q6_Vw_vrmpy_VubRb(s2, coeff_v)), 8);
    HVX_Vector v3 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vsub_VwVw(v_add_uv, Q6_Vw_vrmpy_VubRb(s3, coeff_v)), 8);
    HVX_Vector v_out =
        Q6_Vb_vpacke_VhVh(Q6_Vh_vpacke_VwVw(v3, v2), Q6_Vh_vpacke_VwVw(v1, v0));
    vstoreu_partial(dst_v, v_out, w);

    src_argb += 512;
    dst_u += 128;
    dst_v += 128;
    width -= 128;
  }
}

void ARGBToUVMatrixRow_HVX(const uint8_t* src_argb,
                           int src_stride_argb,
                           uint8_t* dst_u,
                           uint8_t* dst_v,
                           int width,
                           const struct ArgbConstants* c) {
  int32_t coeff_u;
  int32_t coeff_v;
  uint16_t add_uv;
  memcpy(&coeff_u, c->kRGBToU, sizeof(coeff_u));
  memcpy(&coeff_v, c->kRGBToV, sizeof(coeff_v));
  memcpy(&add_uv, c->kAddUV, sizeof(add_uv));
  HVX_Vector v_add_uv = Q6_V_vsplat_R((uint32_t)add_uv);
  HVX_Vector vtwo = Q6_Vh_vsplat_R(2);
  const uint8_t* src_argb1 = src_argb + src_stride_argb;

  int even_width = width & ~1;
  while (even_width > 0) {
    int w = even_width >= 64 ? 64 : even_width;
    int uv_w = w >> 1;
    int src_bytes = w * 4;
    HVX_Vector s0 =
        vloadu_partial_zero(src_argb, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector s1 = src_bytes > 128
                        ? vloadu_partial_zero(src_argb + 128, src_bytes - 128)
                        : Q6_V_vzero();
    HVX_Vector t0 =
        vloadu_partial_zero(src_argb1, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector t1 = src_bytes > 128
                        ? vloadu_partial_zero(src_argb1 + 128, src_bytes - 128)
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

    HVX_Vector avg = Q6_Vub_vpack_VhVh_sat(sum_hi, sum_lo);
    HVX_Vector u0 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vsub_VwVw(v_add_uv, Q6_Vw_vrmpy_VubRb(avg, coeff_u)), 8);
    HVX_Vector v0 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vsub_VwVw(v_add_uv, Q6_Vw_vrmpy_VubRb(avg, coeff_v)), 8);
    HVX_Vector u_out =
        Q6_Vb_vpacke_VhVh(Q6_V_vzero(), Q6_Vh_vpacke_VwVw(Q6_V_vzero(), u0));
    HVX_Vector v_out =
        Q6_Vb_vpacke_VhVh(Q6_V_vzero(), Q6_Vh_vpacke_VwVw(Q6_V_vzero(), v0));
    vstoreu_partial(dst_u, u_out, uv_w);
    vstoreu_partial(dst_v, v_out, uv_w);

    src_argb += w * 4;
    src_argb1 += w * 4;
    dst_u += uv_w;
    dst_v += uv_w;
    even_width -= w;
  }
  if (width & 1) {
    HVX_Vector s0 = vloadu_partial_zero(src_argb, 4);
    HVX_Vector t0 = vloadu_partial_zero(src_argb1, 4);
    HVX_Vector avg = Q6_Vub_vavg_VubVub_rnd(s0, t0);
    HVX_Vector u0 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vsub_VwVw(v_add_uv, Q6_Vw_vrmpy_VubRb(avg, coeff_u)), 8);
    HVX_Vector v0 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vsub_VwVw(v_add_uv, Q6_Vw_vrmpy_VubRb(avg, coeff_v)), 8);
    vstoreu_partial(dst_u, u0, 1);
    vstoreu_partial(dst_v, v0, 1);
  }
}

// vdelta control vector to expand 32 RGB24 pixels (96 bytes) into 32 4-byte
// lanes (out[4*i + c] = in[3*i + c] for c = 0..2).
static const uint8_t kRGB24ToARGBCtrl[128] __attribute__((aligned(128))) = {
    0x00, 0x00, 0x00, 0x00, 0x01, 0x03, 0x01, 0x06, 0x02, 0x02, 0x06, 0x04,
    0x03, 0x05, 0x0d, 0x0c, 0x04, 0x04, 0x04, 0x00, 0x0d, 0x0f, 0x09, 0x0a,
    0x06, 0x02, 0x0a, 0x08, 0x1b, 0x19, 0x19, 0x18, 0x08, 0x08, 0x08, 0x08,
    0x09, 0x0b, 0x01, 0x06, 0x1a, 0x1a, 0x1e, 0x1c, 0x13, 0x15, 0x15, 0x14,
    0x0c, 0x0c, 0x04, 0x00, 0x15, 0x17, 0x11, 0x12, 0x36, 0x32, 0x32, 0x30,
    0x33, 0x31, 0x31, 0x30, 0x10, 0x10, 0x10, 0x10, 0x11, 0x13, 0x11, 0x16,
    0x12, 0x12, 0x16, 0x14, 0x03, 0x05, 0x0d, 0x0c, 0x34, 0x34, 0x34, 0x30,
    0x3d, 0x3f, 0x39, 0x3a, 0x26, 0x22, 0x2a, 0x28, 0x2b, 0x29, 0x29, 0x28,
    0x18, 0x18, 0x18, 0x18, 0x09, 0x0b, 0x01, 0x06, 0x2a, 0x2a, 0x2e, 0x2c,
    0x23, 0x25, 0x25, 0x24, 0x6c, 0x6c, 0x64, 0x60, 0x65, 0x67, 0x61, 0x62,
    0x66, 0x62, 0x62, 0x60, 0x63, 0x61, 0x61, 0x60,
};

static __inline HVX_Vector ExpandRGB24ToARGB_HVX(const uint8_t* src_rgb,
                                                 int n_pixels,
                                                 HVX_Vector v_ctrl,
                                                 HVX_Vector v_rgb_mask) {
  if (n_pixels <= 0) {
    return Q6_V_vzero();
  }
  int n_bytes = n_pixels >= 32 ? 96 : n_pixels * 3;
  HVX_Vector raw = vloadu_partial_zero(src_rgb, n_bytes);
  return Q6_V_vand_VV(Q6_V_vdelta_VV(raw, v_ctrl), v_rgb_mask);
}

void RGBToYMatrixRow_HVX(const uint8_t* src_rgb,
                         uint8_t* dst_y,
                         int width,
                         const struct ArgbConstants* c) {
  uint32_t coeff_y;
  uint16_t add_y;
  memcpy(&coeff_y, c->kRGBToY, sizeof(coeff_y));
  memcpy(&add_y, c->kAddY, sizeof(add_y));
  HVX_Vector v_add_y = Q6_V_vsplat_R((uint32_t)add_y);
  HVX_Vector v_ctrl = vloada(kRGB24ToARGBCtrl);
  HVX_Vector v_rgb_mask = Q6_V_vsplat_R(0x00FFFFFFu);
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    HVX_Vector s0 = ExpandRGB24ToARGB_HVX(src_rgb, w, v_ctrl, v_rgb_mask);
    HVX_Vector s1 =
        ExpandRGB24ToARGB_HVX(src_rgb + 96, w - 32, v_ctrl, v_rgb_mask);
    HVX_Vector s2 =
        ExpandRGB24ToARGB_HVX(src_rgb + 192, w - 64, v_ctrl, v_rgb_mask);
    HVX_Vector s3 =
        ExpandRGB24ToARGB_HVX(src_rgb + 288, w - 96, v_ctrl, v_rgb_mask);
    HVX_Vector y0 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vadd_VwVw(Q6_Vuw_vrmpy_VubRub(s0, coeff_y), v_add_y), 8);
    HVX_Vector y1 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vadd_VwVw(Q6_Vuw_vrmpy_VubRub(s1, coeff_y), v_add_y), 8);
    HVX_Vector y2 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vadd_VwVw(Q6_Vuw_vrmpy_VubRub(s2, coeff_y), v_add_y), 8);
    HVX_Vector y3 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vadd_VwVw(Q6_Vuw_vrmpy_VubRub(s3, coeff_y), v_add_y), 8);
    HVX_Vector y01 = Q6_Vh_vpacke_VwVw(y1, y0);
    HVX_Vector y23 = Q6_Vh_vpacke_VwVw(y3, y2);
    HVX_Vector out = Q6_Vb_vpacke_VhVh(y23, y01);
    vstoreu_partial(dst_y, out, w);
    src_rgb += 384;
    dst_y += 128;
    width -= 128;
  }
}

void RGBToUV444MatrixRow_HVX(const uint8_t* src_rgb,
                             uint8_t* dst_u,
                             uint8_t* dst_v,
                             int width,
                             const struct ArgbConstants* c) {
  int32_t coeff_u;
  int32_t coeff_v;
  uint16_t add_uv;
  memcpy(&coeff_u, c->kRGBToU, sizeof(coeff_u));
  memcpy(&coeff_v, c->kRGBToV, sizeof(coeff_v));
  memcpy(&add_uv, c->kAddUV, sizeof(add_uv));
  HVX_Vector v_add_uv = Q6_V_vsplat_R((uint32_t)add_uv);
  HVX_Vector v_ctrl = vloada(kRGB24ToARGBCtrl);
  HVX_Vector v_rgb_mask = Q6_V_vsplat_R(0x00FFFFFFu);
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    HVX_Vector s0 = ExpandRGB24ToARGB_HVX(src_rgb, w, v_ctrl, v_rgb_mask);
    HVX_Vector s1 =
        ExpandRGB24ToARGB_HVX(src_rgb + 96, w - 32, v_ctrl, v_rgb_mask);
    HVX_Vector s2 =
        ExpandRGB24ToARGB_HVX(src_rgb + 192, w - 64, v_ctrl, v_rgb_mask);
    HVX_Vector s3 =
        ExpandRGB24ToARGB_HVX(src_rgb + 288, w - 96, v_ctrl, v_rgb_mask);

    HVX_Vector u0 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vsub_VwVw(v_add_uv, Q6_Vw_vrmpy_VubRb(s0, coeff_u)), 8);
    HVX_Vector u1 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vsub_VwVw(v_add_uv, Q6_Vw_vrmpy_VubRb(s1, coeff_u)), 8);
    HVX_Vector u2 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vsub_VwVw(v_add_uv, Q6_Vw_vrmpy_VubRb(s2, coeff_u)), 8);
    HVX_Vector u3 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vsub_VwVw(v_add_uv, Q6_Vw_vrmpy_VubRb(s3, coeff_u)), 8);
    HVX_Vector u_out =
        Q6_Vb_vpacke_VhVh(Q6_Vh_vpacke_VwVw(u3, u2), Q6_Vh_vpacke_VwVw(u1, u0));
    vstoreu_partial(dst_u, u_out, w);

    HVX_Vector v0 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vsub_VwVw(v_add_uv, Q6_Vw_vrmpy_VubRb(s0, coeff_v)), 8);
    HVX_Vector v1 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vsub_VwVw(v_add_uv, Q6_Vw_vrmpy_VubRb(s1, coeff_v)), 8);
    HVX_Vector v2 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vsub_VwVw(v_add_uv, Q6_Vw_vrmpy_VubRb(s2, coeff_v)), 8);
    HVX_Vector v3 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vsub_VwVw(v_add_uv, Q6_Vw_vrmpy_VubRb(s3, coeff_v)), 8);
    HVX_Vector v_out =
        Q6_Vb_vpacke_VhVh(Q6_Vh_vpacke_VwVw(v3, v2), Q6_Vh_vpacke_VwVw(v1, v0));
    vstoreu_partial(dst_v, v_out, w);

    src_rgb += 384;
    dst_u += 128;
    dst_v += 128;
    width -= 128;
  }
}

void RGBToUVMatrixRow_HVX(const uint8_t* src_rgb,
                          int src_stride_rgb,
                          uint8_t* dst_u,
                          uint8_t* dst_v,
                          int width,
                          const struct ArgbConstants* c) {
  int32_t coeff_u;
  int32_t coeff_v;
  uint16_t add_uv;
  memcpy(&coeff_u, c->kRGBToU, sizeof(coeff_u));
  memcpy(&coeff_v, c->kRGBToV, sizeof(coeff_v));
  memcpy(&add_uv, c->kAddUV, sizeof(add_uv));
  HVX_Vector v_add_uv = Q6_V_vsplat_R((uint32_t)add_uv);
  HVX_Vector v_ctrl = vloada(kRGB24ToARGBCtrl);
  HVX_Vector v_rgb_mask = Q6_V_vsplat_R(0x00FFFFFFu);
  HVX_Vector vtwo = Q6_Vh_vsplat_R(2);
  const uint8_t* src_rgb1 = src_rgb + src_stride_rgb;

  int even_width = width & ~1;
  while (even_width > 0) {
    int w = even_width >= 64 ? 64 : even_width;
    int uv_w = w >> 1;
    HVX_Vector s0 = ExpandRGB24ToARGB_HVX(src_rgb, w, v_ctrl, v_rgb_mask);
    HVX_Vector s1 =
        ExpandRGB24ToARGB_HVX(src_rgb + 96, w - 32, v_ctrl, v_rgb_mask);
    HVX_Vector t0 = ExpandRGB24ToARGB_HVX(src_rgb1, w, v_ctrl, v_rgb_mask);
    HVX_Vector t1 =
        ExpandRGB24ToARGB_HVX(src_rgb1 + 96, w - 32, v_ctrl, v_rgb_mask);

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

    HVX_Vector avg = Q6_Vub_vpack_VhVh_sat(sum_hi, sum_lo);
    HVX_Vector u0 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vsub_VwVw(v_add_uv, Q6_Vw_vrmpy_VubRb(avg, coeff_u)), 8);
    HVX_Vector v0 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vsub_VwVw(v_add_uv, Q6_Vw_vrmpy_VubRb(avg, coeff_v)), 8);
    HVX_Vector u_out =
        Q6_Vb_vpacke_VhVh(Q6_V_vzero(), Q6_Vh_vpacke_VwVw(Q6_V_vzero(), u0));
    HVX_Vector v_out =
        Q6_Vb_vpacke_VhVh(Q6_V_vzero(), Q6_Vh_vpacke_VwVw(Q6_V_vzero(), v0));
    vstoreu_partial(dst_u, u_out, uv_w);
    vstoreu_partial(dst_v, v_out, uv_w);

    src_rgb += w * 3;
    src_rgb1 += w * 3;
    dst_u += uv_w;
    dst_v += uv_w;
    even_width -= w;
  }
  if (width & 1) {
    HVX_Vector s0 = vloadu_partial_zero(src_rgb, 3);
    HVX_Vector t0 = vloadu_partial_zero(src_rgb1, 3);
    HVX_Vector avg = Q6_Vub_vavg_VubVub_rnd(s0, t0);
    HVX_Vector u0 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vsub_VwVw(v_add_uv, Q6_Vw_vrmpy_VubRb(avg, coeff_u)), 8);
    HVX_Vector v0 = Q6_Vuw_vlsr_VuwR(
        Q6_Vw_vsub_VwVw(v_add_uv, Q6_Vw_vrmpy_VubRb(avg, coeff_v)), 8);
    vstoreu_partial(dst_u, u0, 1);
    vstoreu_partial(dst_v, v0, 1);
  }
}

void SplitRGBRow_HVX(const uint8_t* src_rgb,
                     uint8_t* dst_r,
                     uint8_t* dst_g,
                     uint8_t* dst_b,
                     int width) {
  HVX_Vector v_ctrl = vloada(kRGB24ToARGBCtrl);
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    int src_bytes = w * 3;
    HVX_Vector s0 =
        vloadu_partial_zero(src_rgb, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector s1 =
        src_bytes > 128
            ? vloadu_partial_zero(src_rgb + 128,
                                  src_bytes > 256 ? 128 : src_bytes - 128)
            : Q6_V_vzero();
    HVX_Vector s2 = src_bytes > 256
                        ? vloadu_partial_zero(src_rgb + 256, src_bytes - 256)
                        : Q6_V_vzero();
    // Expand each 96 bytes of RGB to 32 pixels of RGBX.
    HVX_Vector p0 = Q6_V_vdelta_VV(s0, v_ctrl);
    HVX_Vector p1 = Q6_V_vdelta_VV(Q6_V_valign_VVR(s1, s0, 96), v_ctrl);
    HVX_Vector p2 = Q6_V_vdelta_VV(Q6_V_valign_VVR(s2, s1, 64), v_ctrl);
    HVX_Vector p3 = Q6_V_vdelta_VV(Q6_V_valign_VVR(s2, s2, 32), v_ctrl);
    HVX_VectorPair p01 = Q6_W_vdeal_VVR(p1, p0, -1);
    HVX_VectorPair p23 = Q6_W_vdeal_VVR(p3, p2, -1);
    HVX_VectorPair rb = Q6_W_vdeal_VVR(Q6_V_lo_W(p23), Q6_V_lo_W(p01), -1);
    HVX_VectorPair gx = Q6_W_vdeal_VVR(Q6_V_hi_W(p23), Q6_V_hi_W(p01), -1);
    vstoreu_partial(dst_r, Q6_V_lo_W(rb), w);
    vstoreu_partial(dst_g, Q6_V_lo_W(gx), w);
    vstoreu_partial(dst_b, Q6_V_hi_W(rb), w);
    src_rgb += 384;
    dst_r += 128;
    dst_g += 128;
    dst_b += 128;
    width -= 128;
  }
}

void MergeRGBRow_HVX(const uint8_t* src_r,
                     const uint8_t* src_g,
                     const uint8_t* src_b,
                     uint8_t* dst_rgb,
                     int width) {
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    HVX_Vector r = vloadu_partial_zero(src_r, w);
    HVX_Vector g = vloadu_partial_zero(src_g, w);
    HVX_Vector b = vloadu_partial_zero(src_b, w);
    StoreRGB24_HVX(dst_rgb, r, g, b, w);
    src_r += 128;
    src_g += 128;
    src_b += 128;
    dst_rgb += 384;
    width -= 128;
  }
}

void RGB24MirrorRow_HVX(const uint8_t* src_rgb24,
                        uint8_t* dst_rgb24,
                        int width) {
  HVX_Vector v_exp = vloada(kRGB24ToARGBCtrl);
  HVX_Vector v_rgb_mask = Q6_V_vsplat_R(0x00FFFFFFu);
  HVX_Vector v_rev = Q6_Vb_vsplat_R(0x7C);
  HVX_Vector v_pack0 = vloada(kARGBToRGB24Ctrl0);
  HVX_Vector v_pack1 = vloada(kARGBToRGB24Ctrl96);
  HVX_Vector v_pack2 = vloada(kARGBToRGB24Ctrl64);
  HVX_Vector v_pack3 = vloada(kARGBToRGB24Ctrl32);
  HVX_VectorPred q96 = Q6_Q_vsetq_R(96);
  HVX_VectorPred q64 = Q6_Q_vsetq_R(64);
  HVX_VectorPred q32 = Q6_Q_vsetq_R(32);
  src_rgb24 += (ptrdiff_t)width * 3;
  while (width >= 128) {
    src_rgb24 -= 384;
    HVX_Vector s3 = Q6_V_vdelta_VV(
        ExpandRGB24ToARGB_HVX(src_rgb24 + 288, 32, v_exp, v_rgb_mask), v_rev);
    HVX_Vector s2 = Q6_V_vdelta_VV(
        ExpandRGB24ToARGB_HVX(src_rgb24 + 192, 32, v_exp, v_rgb_mask), v_rev);
    HVX_Vector s1 = Q6_V_vdelta_VV(
        ExpandRGB24ToARGB_HVX(src_rgb24 + 96, 32, v_exp, v_rgb_mask), v_rev);
    HVX_Vector s0 = Q6_V_vdelta_VV(
        ExpandRGB24ToARGB_HVX(src_rgb24, 32, v_exp, v_rgb_mask), v_rev);
    HVX_Vector p0 = Q6_V_vrdelta_VV(s3, v_pack0);
    HVX_Vector p1 = Q6_V_vrdelta_VV(s2, v_pack1);
    HVX_Vector p2 = Q6_V_vrdelta_VV(s1, v_pack2);
    HVX_Vector p3 = Q6_V_vrdelta_VV(s0, v_pack3);
    vstoreu(dst_rgb24, Q6_V_vmux_QVV(q96, p0, p1));
    vstoreu(dst_rgb24 + 128, Q6_V_vmux_QVV(q64, p1, p2));
    vstoreu(dst_rgb24 + 256, Q6_V_vmux_QVV(q32, p2, p3));
    dst_rgb24 += 384;
    width -= 128;
  }
  while (width > 0) {
    int w = width >= 32 ? 32 : width;
    int bytes = w * 3;
    src_rgb24 -= bytes;
    HVX_Vector s = Q6_V_vdelta_VV(
        ExpandRGB24ToARGB_HVX(src_rgb24, w, v_exp, v_rgb_mask), v_rev);
    if (w < 32) {
      s = Q6_V_valign_VVR(s, s, (32 - w) * 4);
    }
    HVX_Vector p = Q6_V_vrdelta_VV(s, v_pack0);
    vstoreu_partial(dst_rgb24, p, bytes);
    dst_rgb24 += bytes;
    width -= w;
  }
}

void HalfMergeUVRow_HVX(const uint8_t* src_u,
                        int src_stride_u,
                        const uint8_t* src_v,
                        int src_stride_v,
                        uint8_t* dst_uv,
                        int width) {
  const uint8_t* src_u1 = src_u + src_stride_u;
  const uint8_t* src_v1 = src_v + src_stride_v;
  const int32_t kOnes = 0x01010101;
  HVX_Vector vtwo = Q6_Vh_vsplat_R(2);
  int pairs = width >> 1;
  while (pairs >= 64) {
    HVX_Vector su = Q6_Vh_vdmpy_VubRb(vloadu(src_u), kOnes);
    su = Q6_Vh_vdmpyacc_VhVubRb(su, vloadu(src_u1), kOnes);
    su = Q6_Vh_vasr_VhR(Q6_Vh_vadd_VhVh(su, vtwo), 2);
    HVX_Vector sv = Q6_Vh_vdmpy_VubRb(vloadu(src_v), kOnes);
    sv = Q6_Vh_vdmpyacc_VhVubRb(sv, vloadu(src_v1), kOnes);
    sv = Q6_Vh_vasr_VhR(Q6_Vh_vadd_VhVh(sv, vtwo), 2);
    vstoreu(dst_uv, Q6_Vb_vshuffe_VbVb(sv, su));
    src_u += 128;
    src_u1 += 128;
    src_v += 128;
    src_v1 += 128;
    dst_uv += 128;
    pairs -= 64;
  }
  if (pairs > 0) {
    int n = pairs * 2;
    HVX_Vector su = Q6_Vh_vdmpy_VubRb(vloadu_partial_zero(src_u, n), kOnes);
    su = Q6_Vh_vdmpyacc_VhVubRb(su, vloadu_partial_zero(src_u1, n), kOnes);
    su = Q6_Vh_vasr_VhR(Q6_Vh_vadd_VhVh(su, vtwo), 2);
    HVX_Vector sv = Q6_Vh_vdmpy_VubRb(vloadu_partial_zero(src_v, n), kOnes);
    sv = Q6_Vh_vdmpyacc_VhVubRb(sv, vloadu_partial_zero(src_v1, n), kOnes);
    sv = Q6_Vh_vasr_VhR(Q6_Vh_vadd_VhVh(sv, vtwo), 2);
    vstoreu_partial(dst_uv, Q6_Vb_vshuffe_VbVb(sv, su), n);
    src_u += n;
    src_u1 += n;
    src_v += n;
    src_v1 += n;
    dst_uv += n;
  }
  if (width & 1) {
    dst_uv[0] = (uint8_t)((src_u[0] + src_u1[0] + 1) >> 1);
    dst_uv[1] = (uint8_t)((src_v[0] + src_v1[0] + 1) >> 1);
  }
}

void YUY2ToNVUVRow_HVX(const uint8_t* src_yuy2,
                       int src_stride_yuy2,
                       uint8_t* dst_uv,
                       int width) {
  const uint8_t* src_yuy2_1 = src_yuy2 + src_stride_yuy2;
  int uv_bytes = ((width + 1) >> 1) * 2;
  while (uv_bytes >= 128) {
    HVX_Vector a0 =
        Q6_Vub_vavg_VubVub_rnd(vloadu(src_yuy2), vloadu(src_yuy2_1));
    HVX_Vector a1 = Q6_Vub_vavg_VubVub_rnd(vloadu(src_yuy2 + 128),
                                           vloadu(src_yuy2_1 + 128));
    vstoreu(dst_uv, Q6_V_hi_W(Q6_W_vdeal_VVR(a1, a0, -1)));
    src_yuy2 += 256;
    src_yuy2_1 += 256;
    dst_uv += 128;
    uv_bytes -= 128;
  }
  if (uv_bytes > 0) {
    int src_bytes = uv_bytes * 2;
    int n0 = src_bytes > 128 ? 128 : src_bytes;
    HVX_Vector a0 = Q6_Vub_vavg_VubVub_rnd(vloadu_partial_zero(src_yuy2, n0),
                                           vloadu_partial_zero(src_yuy2_1, n0));
    HVX_Vector a1 = Q6_V_vzero();
    if (src_bytes > 128) {
      int n1 = src_bytes - 128;
      a1 = Q6_Vub_vavg_VubVub_rnd(vloadu_partial_zero(src_yuy2 + 128, n1),
                                  vloadu_partial_zero(src_yuy2_1 + 128, n1));
    }
    vstoreu_partial(dst_uv, Q6_V_hi_W(Q6_W_vdeal_VVR(a1, a0, -1)), uv_bytes);
  }
}

void AYUVToYRow_HVX(const uint8_t* src_ayuv, uint8_t* dst_y, int width) {
  while (width >= 128) {
    HVX_Vector s0 = vloadu(src_ayuv);
    HVX_Vector s1 = vloadu(src_ayuv + 128);
    HVX_Vector s2 = vloadu(src_ayuv + 256);
    HVX_Vector s3 = vloadu(src_ayuv + 384);
    HVX_VectorPair p01 = Q6_W_vdeal_VVR(s1, s0, -1);
    HVX_VectorPair p23 = Q6_W_vdeal_VVR(s3, s2, -1);
    HVX_VectorPair vy = Q6_W_vdeal_VVR(Q6_V_lo_W(p23), Q6_V_lo_W(p01), -1);
    vstoreu(dst_y, Q6_V_hi_W(vy));
    src_ayuv += 512;
    dst_y += 128;
    width -= 128;
  }
  if (width > 0) {
    int src_bytes = width * 4;
    HVX_Vector s0 =
        vloadu_partial_zero(src_ayuv, src_bytes > 128 ? 128 : src_bytes);
    HVX_Vector s1 =
        src_bytes > 128
            ? vloadu_partial_zero(src_ayuv + 128,
                                  src_bytes > 256 ? 128 : src_bytes - 128)
            : Q6_V_vzero();
    HVX_Vector s2 =
        src_bytes > 256
            ? vloadu_partial_zero(src_ayuv + 256,
                                  src_bytes > 384 ? 128 : src_bytes - 256)
            : Q6_V_vzero();
    HVX_Vector s3 = src_bytes > 384
                        ? vloadu_partial_zero(src_ayuv + 384, src_bytes - 384)
                        : Q6_V_vzero();
    HVX_VectorPair p01 = Q6_W_vdeal_VVR(s1, s0, -1);
    HVX_VectorPair p23 = Q6_W_vdeal_VVR(s3, s2, -1);
    HVX_VectorPair vy = Q6_W_vdeal_VVR(Q6_V_lo_W(p23), Q6_V_lo_W(p01), -1);
    vstoreu_partial(dst_y, Q6_V_hi_W(vy), width);
  }
}

static __inline void AYUVToUVOrVURow_HVX(const uint8_t* src_ayuv,
                                         int src_stride_ayuv,
                                         uint8_t* dst_uv,
                                         int width,
                                         int swap_uv) {
  const uint8_t* src_ayuv1 = src_ayuv + src_stride_ayuv;
  const int32_t kOnes = 0x01010101;
  HVX_Vector vtwo = Q6_Vh_vsplat_R(2);
  int pairs = width >> 1;
  while (pairs >= 64) {
    HVX_Vector vu0a =
        Q6_V_lo_W(Q6_W_vdeal_VVR(vloadu(src_ayuv + 128), vloadu(src_ayuv), -2));
    HVX_Vector vu0b = Q6_V_lo_W(
        Q6_W_vdeal_VVR(vloadu(src_ayuv + 384), vloadu(src_ayuv + 256), -2));
    HVX_VectorPair r0 = Q6_W_vdeal_VVR(vu0b, vu0a, -1);
    HVX_Vector vu1a = Q6_V_lo_W(
        Q6_W_vdeal_VVR(vloadu(src_ayuv1 + 128), vloadu(src_ayuv1), -2));
    HVX_Vector vu1b = Q6_V_lo_W(
        Q6_W_vdeal_VVR(vloadu(src_ayuv1 + 384), vloadu(src_ayuv1 + 256), -2));
    HVX_VectorPair r1 = Q6_W_vdeal_VVR(vu1b, vu1a, -1);
    HVX_Vector sv = Q6_Vh_vdmpy_VubRb(Q6_V_lo_W(r0), kOnes);
    sv = Q6_Vh_vdmpyacc_VhVubRb(sv, Q6_V_lo_W(r1), kOnes);
    sv = Q6_Vh_vasr_VhR(Q6_Vh_vadd_VhVh(sv, vtwo), 2);
    HVX_Vector su = Q6_Vh_vdmpy_VubRb(Q6_V_hi_W(r0), kOnes);
    su = Q6_Vh_vdmpyacc_VhVubRb(su, Q6_V_hi_W(r1), kOnes);
    su = Q6_Vh_vasr_VhR(Q6_Vh_vadd_VhVh(su, vtwo), 2);
    vstoreu(dst_uv,
            swap_uv ? Q6_Vb_vshuffe_VbVb(sv, su) : Q6_Vb_vshuffe_VbVb(su, sv));
    src_ayuv += 512;
    src_ayuv1 += 512;
    dst_uv += 128;
    pairs -= 64;
  }
  if (pairs > 0) {
    int src_bytes = pairs * 8;
    int dst_bytes = pairs * 2;
    int n0 = src_bytes > 128 ? 128 : src_bytes;
    int n1 = src_bytes > 128 ? (src_bytes > 256 ? 128 : src_bytes - 128) : 0;
    int n2 = src_bytes > 256 ? (src_bytes > 384 ? 128 : src_bytes - 256) : 0;
    int n3 = src_bytes > 384 ? src_bytes - 384 : 0;
    HVX_Vector vu0a =
        Q6_V_lo_W(Q6_W_vdeal_VVR(vloadu_partial_zero(src_ayuv + 128, n1),
                                 vloadu_partial_zero(src_ayuv, n0), -2));
    HVX_Vector vu0b =
        Q6_V_lo_W(Q6_W_vdeal_VVR(vloadu_partial_zero(src_ayuv + 384, n3),
                                 vloadu_partial_zero(src_ayuv + 256, n2), -2));
    HVX_VectorPair r0 = Q6_W_vdeal_VVR(vu0b, vu0a, -1);
    HVX_Vector vu1a =
        Q6_V_lo_W(Q6_W_vdeal_VVR(vloadu_partial_zero(src_ayuv1 + 128, n1),
                                 vloadu_partial_zero(src_ayuv1, n0), -2));
    HVX_Vector vu1b =
        Q6_V_lo_W(Q6_W_vdeal_VVR(vloadu_partial_zero(src_ayuv1 + 384, n3),
                                 vloadu_partial_zero(src_ayuv1 + 256, n2), -2));
    HVX_VectorPair r1 = Q6_W_vdeal_VVR(vu1b, vu1a, -1);
    HVX_Vector sv = Q6_Vh_vdmpy_VubRb(Q6_V_lo_W(r0), kOnes);
    sv = Q6_Vh_vdmpyacc_VhVubRb(sv, Q6_V_lo_W(r1), kOnes);
    sv = Q6_Vh_vasr_VhR(Q6_Vh_vadd_VhVh(sv, vtwo), 2);
    HVX_Vector su = Q6_Vh_vdmpy_VubRb(Q6_V_hi_W(r0), kOnes);
    su = Q6_Vh_vdmpyacc_VhVubRb(su, Q6_V_hi_W(r1), kOnes);
    su = Q6_Vh_vasr_VhR(Q6_Vh_vadd_VhVh(su, vtwo), 2);
    vstoreu_partial(
        dst_uv,
        swap_uv ? Q6_Vb_vshuffe_VbVb(sv, su) : Q6_Vb_vshuffe_VbVb(su, sv),
        dst_bytes);
    src_ayuv += src_bytes;
    src_ayuv1 += src_bytes;
    dst_uv += dst_bytes;
  }
  if (width & 1) {
    if (swap_uv) {
      dst_uv[0] = (uint8_t)((src_ayuv[1] + src_ayuv1[1] + 1) >> 1);
      dst_uv[1] = (uint8_t)((src_ayuv[0] + src_ayuv1[0] + 1) >> 1);
    } else {
      dst_uv[0] = (uint8_t)((src_ayuv[0] + src_ayuv1[0] + 1) >> 1);
      dst_uv[1] = (uint8_t)((src_ayuv[1] + src_ayuv1[1] + 1) >> 1);
    }
  }
}

void AYUVToUVRow_HVX(const uint8_t* src_ayuv,
                     int src_stride_ayuv,
                     uint8_t* dst_uv,
                     int width) {
  AYUVToUVOrVURow_HVX(src_ayuv, src_stride_ayuv, dst_uv, width, 1);
}

void AYUVToVURow_HVX(const uint8_t* src_ayuv,
                     int src_stride_ayuv,
                     uint8_t* dst_vu,
                     int width) {
  AYUVToUVOrVURow_HVX(src_ayuv, src_stride_ayuv, dst_vu, width, 0);
}

void I422ToYUY2Row_HVX(const uint8_t* src_y,
                       const uint8_t* src_u,
                       const uint8_t* src_v,
                       uint8_t* dst_frame,
                       int width) {
  int pairs = width >> 1;
  while (pairs >= 128) {
    HVX_Vector y0 = vloadu(src_y);
    HVX_Vector y1 = vloadu(src_y + 128);
    HVX_Vector u = vloadu(src_u);
    HVX_Vector v = vloadu(src_v);
    HVX_VectorPair uv = Q6_W_vshuff_VVR(v, u, -1);
    HVX_VectorPair p01 = Q6_W_vshuff_VVR(Q6_V_lo_W(uv), y0, -1);
    HVX_VectorPair p23 = Q6_W_vshuff_VVR(Q6_V_hi_W(uv), y1, -1);
    vstoreu(dst_frame, Q6_V_lo_W(p01));
    vstoreu(dst_frame + 128, Q6_V_hi_W(p01));
    vstoreu(dst_frame + 256, Q6_V_lo_W(p23));
    vstoreu(dst_frame + 384, Q6_V_hi_W(p23));
    src_y += 256;
    src_u += 128;
    src_v += 128;
    dst_frame += 512;
    pairs -= 128;
  }
  if (pairs > 0) {
    int y_bytes = pairs * 2;
    int dst_bytes = pairs * 4;
    HVX_Vector y0 = vloadu_partial_zero(src_y, y_bytes > 128 ? 128 : y_bytes);
    HVX_Vector y1 = y_bytes > 128
                        ? vloadu_partial_zero(src_y + 128, y_bytes - 128)
                        : Q6_V_vzero();
    HVX_Vector u = vloadu_partial_zero(src_u, pairs);
    HVX_Vector v = vloadu_partial_zero(src_v, pairs);
    HVX_VectorPair uv = Q6_W_vshuff_VVR(v, u, -1);
    HVX_VectorPair p01 = Q6_W_vshuff_VVR(Q6_V_lo_W(uv), y0, -1);
    HVX_VectorPair p23 = Q6_W_vshuff_VVR(Q6_V_hi_W(uv), y1, -1);
    vstoreu_partial(dst_frame, Q6_V_lo_W(p01),
                    dst_bytes > 128 ? 128 : dst_bytes);
    if (dst_bytes > 128) {
      vstoreu_partial(dst_frame + 128, Q6_V_hi_W(p01),
                      dst_bytes > 256 ? 128 : dst_bytes - 128);
    }
    if (dst_bytes > 256) {
      vstoreu_partial(dst_frame + 256, Q6_V_lo_W(p23),
                      dst_bytes > 384 ? 128 : dst_bytes - 256);
    }
    if (dst_bytes > 384) {
      vstoreu_partial(dst_frame + 384, Q6_V_hi_W(p23), dst_bytes - 384);
    }
    src_y += y_bytes;
    src_u += pairs;
    src_v += pairs;
    dst_frame += dst_bytes;
  }
  if (width & 1) {
    dst_frame[0] = src_y[0];
    dst_frame[1] = src_u[0];
    dst_frame[2] = 0;
    dst_frame[3] = src_v[0];
  }
}

void I422ToUYVYRow_HVX(const uint8_t* src_y,
                       const uint8_t* src_u,
                       const uint8_t* src_v,
                       uint8_t* dst_frame,
                       int width) {
  int pairs = width >> 1;
  while (pairs >= 128) {
    HVX_Vector y0 = vloadu(src_y);
    HVX_Vector y1 = vloadu(src_y + 128);
    HVX_Vector u = vloadu(src_u);
    HVX_Vector v = vloadu(src_v);
    HVX_VectorPair uv = Q6_W_vshuff_VVR(v, u, -1);
    HVX_VectorPair p01 = Q6_W_vshuff_VVR(y0, Q6_V_lo_W(uv), -1);
    HVX_VectorPair p23 = Q6_W_vshuff_VVR(y1, Q6_V_hi_W(uv), -1);
    vstoreu(dst_frame, Q6_V_lo_W(p01));
    vstoreu(dst_frame + 128, Q6_V_hi_W(p01));
    vstoreu(dst_frame + 256, Q6_V_lo_W(p23));
    vstoreu(dst_frame + 384, Q6_V_hi_W(p23));
    src_y += 256;
    src_u += 128;
    src_v += 128;
    dst_frame += 512;
    pairs -= 128;
  }
  if (pairs > 0) {
    int y_bytes = pairs * 2;
    int dst_bytes = pairs * 4;
    HVX_Vector y0 = vloadu_partial_zero(src_y, y_bytes > 128 ? 128 : y_bytes);
    HVX_Vector y1 = y_bytes > 128
                        ? vloadu_partial_zero(src_y + 128, y_bytes - 128)
                        : Q6_V_vzero();
    HVX_Vector u = vloadu_partial_zero(src_u, pairs);
    HVX_Vector v = vloadu_partial_zero(src_v, pairs);
    HVX_VectorPair uv = Q6_W_vshuff_VVR(v, u, -1);
    HVX_VectorPair p01 = Q6_W_vshuff_VVR(y0, Q6_V_lo_W(uv), -1);
    HVX_VectorPair p23 = Q6_W_vshuff_VVR(y1, Q6_V_hi_W(uv), -1);
    vstoreu_partial(dst_frame, Q6_V_lo_W(p01),
                    dst_bytes > 128 ? 128 : dst_bytes);
    if (dst_bytes > 128) {
      vstoreu_partial(dst_frame + 128, Q6_V_hi_W(p01),
                      dst_bytes > 256 ? 128 : dst_bytes - 128);
    }
    if (dst_bytes > 256) {
      vstoreu_partial(dst_frame + 256, Q6_V_lo_W(p23),
                      dst_bytes > 384 ? 128 : dst_bytes - 256);
    }
    if (dst_bytes > 384) {
      vstoreu_partial(dst_frame + 384, Q6_V_hi_W(p23), dst_bytes - 384);
    }
    src_y += y_bytes;
    src_u += pairs;
    src_v += pairs;
    dst_frame += dst_bytes;
  }
  if (width & 1) {
    dst_frame[0] = src_u[0];
    dst_frame[1] = src_y[0];
    dst_frame[2] = src_v[0];
    dst_frame[3] = 0;
  }
}

#if defined(HAS_HALFFLOATROW_HVX) || defined(HAS_BYTETOFLOATROW_HVX)
#if defined(__HVX_ARCH__) && __HVX_ARCH__ < 81
// Exact IEEE-754 float32 product of uint16_t values (in uint32_t lanes) by a
// normal finite float scale (1 <= exp_s <= 238), avoiding the 1-ULP rounding
// error of pre-v81 qf32 multiply instructions.
static __inline HVX_Vector hvx_u16_mul_scale_f32_exact(HVX_Vector u32,
                                                       HVX_Vector vm_hi,
                                                       HVX_Vector vm_lo,
                                                       HVX_Vector vexp_base,
                                                       HVX_Vector vsign) {
  const HVX_Vector vzero = Q6_V_vzero();
  const HVX_Vector vone = Q6_V_vsplat_R(1);
  const HVX_Vector v7 = Q6_V_vsplat_R(7);
  const HVX_Vector v8 = Q6_V_vsplat_R(8);
  const HVX_Vector v24 = Q6_V_vsplat_R(24);
  const HVX_Vector v0x80 = Q6_V_vsplat_R(0x80);
  const HVX_Vector v0xff = Q6_V_vsplat_R(0xff);
  HVX_Vector hi = Q6_Vw_vmpyie_VwVuh(vm_hi, u32);
  HVX_Vector lo = Q6_Vw_vmpyie_VwVuh(vm_lo, u32);
  HVX_Vector p_hi = Q6_Vw_vadd_VwVw(hi, Q6_Vuw_vlsr_VuwR(lo, 8));
  HVX_Vector p_lo = Q6_V_vand_VV(lo, v0xff);
  HVX_Vector lz = Q6_Vuw_vcl0_Vuw(p_hi);
  HVX_Vector top = Q6_Vw_vasl_VwVw(p_hi, lz);
  HVX_VectorPred lz_ge_8 = Q6_Q_vcmp_gt_VwVw(lz, v7);
  HVX_Vector lo_in =
      Q6_V_vmux_QVV(lz_ge_8, Q6_Vw_vasl_VwVw(p_lo, Q6_Vw_vsub_VwVw(lz, v8)),
                    Q6_Vw_vasr_VwVw(p_lo, Q6_Vw_vsub_VwVw(v8, lz)));
  HVX_Vector lo_out = Q6_V_vmux_QVV(
      lz_ge_8, vzero, Q6_Vw_vasl_VwVw(p_lo, Q6_Vw_vadd_VwVw(v24, lz)));
  HVX_Vector norm = Q6_V_vor_VV(top, lo_in);
  HVX_Vector mant24 = Q6_Vuw_vlsr_VuwR(norm, 8);
  HVX_Vector has_lo =
      Q6_V_vmux_QVV(Q6_Q_vcmp_eq_VwVw(lo_out, vzero), vzero, vone);
  HVX_Vector rem = Q6_V_vor_VV(Q6_V_vand_VV(norm, v0xff), has_lo);
  HVX_VectorPred round_up = Q6_Q_vcmp_gt_VuwVuw(
      Q6_Vw_vadd_VwVw(rem, Q6_V_vand_VV(mant24, vone)), v0x80);
  HVX_Vector mant =
      Q6_Vw_vadd_VwVw(mant24, Q6_V_vmux_QVV(round_up, vone, vzero));
  HVX_Vector exp_bits = Q6_Vw_vasl_VwR(Q6_Vw_vsub_VwVw(vexp_base, lz), 23);
  HVX_Vector f32_abs = Q6_Vw_vadd_VwVw(exp_bits, mant);
  HVX_VectorPred is_zero = Q6_Q_vcmp_eq_VwVw(u32, vzero);
  return Q6_V_vor_VV(Q6_V_vmux_QVV(is_zero, vzero, f32_abs), vsign);
}
#endif
#endif

#ifdef HAS_HALFFLOATROW_HVX
#if defined(__HVX_ARCH__) && __HVX_ARCH__ >= 81
static __inline HVX_Vector hvx_f32_to_f16_bits(HVX_Vector u32,
                                               HVX_Vector vscale,
                                               HVX_Vector v_min_norm,
                                               HVX_Vector v_exp_bias) {
  // Multiply in normal float32 range, then bias exponent without producing
  // float32 subnormals (which HVX flushes to zero). For x < 2^-14, adding
  // 2^-14 aligns x to ULP 2^-37 == 2^-149 / 2^-112 before >> 13.
  HVX_Vector x = Q6_Vsf_vmpy_VsfVsf(Q6_Vsf_equals_Vw(u32), vscale);
  HVX_VectorPred is_sub = Q6_Q_vcmp_gt_VuwVuw(v_min_norm, x);
  HVX_Vector norm = Q6_Vw_vsub_VwVw(x, v_exp_bias);
  HVX_Vector sub =
      Q6_Vw_vsub_VwVw(Q6_Vsf_vadd_VsfVsf(x, v_min_norm), v_min_norm);
  HVX_Vector res = Q6_V_vmux_QVV(is_sub, sub, norm);
  return Q6_Vuw_vlsr_VuwR(res, 13);
}
#else
static __inline HVX_Vector hvx_f32_to_f16_bits_exact(HVX_Vector x) {
  const HVX_Vector vzero = Q6_V_vzero();
  const HVX_Vector vone = Q6_V_vsplat_R(1);
  const HVX_Vector v24 = Q6_V_vsplat_R(24);
  const HVX_Vector v32 = Q6_V_vsplat_R(32);
  const HVX_Vector v113 = Q6_V_vsplat_R(113);
  const HVX_Vector v_min_norm = Q6_V_vsplat_R(0x38800000u);  // 2^-14
  const HVX_Vector v_exp_bias = Q6_V_vsplat_R(0x38000000u);  // 112 << 23
  const HVX_Vector v_mant_mask = Q6_V_vsplat_R(0x007fffffu);
  const HVX_Vector v_hidden = Q6_V_vsplat_R(0x00800000u);
  const HVX_Vector v_half = Q6_V_vsplat_R(0x80000000u);
  HVX_VectorPred is_zero = Q6_Q_vcmp_eq_VwVw(x, vzero);
  HVX_VectorPred is_sub = Q6_Q_vcmp_gt_VuwVuw(v_min_norm, x);
  HVX_Vector norm_fp16 = Q6_Vuw_vlsr_VuwR(Q6_Vw_vsub_VwVw(x, v_exp_bias), 13);
  HVX_Vector exp_e = Q6_Vuw_vlsr_VuwR(x, 23);
  HVX_Vector shift = Q6_Vw_vsub_VwVw(v113, exp_e);
  HVX_Vector sig = Q6_V_vor_VV(Q6_V_vand_VV(x, v_mant_mask), v_hidden);
  HVX_Vector q = Q6_Vw_vasr_VwVw(sig, shift);
  HVX_Vector rem = Q6_Vw_vasl_VwVw(sig, Q6_Vw_vsub_VwVw(v32, shift));
  HVX_VectorPred gt_half = Q6_Q_vcmp_gt_VuwVuw(rem, v_half);
  HVX_VectorPred eq_half = Q6_Q_vcmp_eq_VwVw(rem, v_half);
  HVX_VectorPred q_odd = Q6_Q_vcmp_eq_VwVw(Q6_V_vand_VV(q, vone), vone);
  HVX_VectorPred sub_ru = Q6_Q_or_QQ(gt_half, Q6_Q_and_QQ(eq_half, q_odd));
  HVX_Vector sub_f32 = Q6_Vw_vadd_VwVw(q, Q6_V_vmux_QVV(sub_ru, vone, vzero));
  HVX_VectorPred shift_ok = Q6_Q_vcmp_gt_VwVw(v24, shift);
  HVX_Vector sub_fp16 =
      Q6_V_vmux_QVV(shift_ok, Q6_Vuw_vlsr_VuwR(sub_f32, 13), vzero);
  return Q6_V_vmux_QVV(is_zero, vzero,
                       Q6_V_vmux_QVV(is_sub, sub_fp16, norm_fp16));
}
#endif

void HalfFloatRow_HVX(const uint16_t* src,
                      uint16_t* dst,
                      float scale,
                      int width) {
  uint32_t scale_bits;
  memcpy(&scale_bits, &scale, sizeof(scale_bits));
  int exp_s = (int)((scale_bits >> 23) & 0xffu);
  if ((scale_bits & 0x80000000u) || exp_s < 1 || exp_s > 238) {
    HalfFloatRow_C(src, dst, scale, width);
    return;
  }
#if defined(__HVX_ARCH__) && __HVX_ARCH__ >= 81
  HVX_Vector vscale = Q6_V_vsplat_R(scale_bits);
  HVX_Vector v_min_norm = Q6_V_vsplat_R(0x38800000u);  // 2^-14
  HVX_Vector v_exp_bias = Q6_V_vsplat_R(0x38000000u);  // 112 << 23
  while (width >= 64) {
    HVX_VectorPair u = Q6_Wuw_vunpack_Vuh(vloadu(src));
    HVX_Vector lo =
        hvx_f32_to_f16_bits(Q6_V_lo_W(u), vscale, v_min_norm, v_exp_bias);
    HVX_Vector hi =
        hvx_f32_to_f16_bits(Q6_V_hi_W(u), vscale, v_min_norm, v_exp_bias);
    vstoreu(dst, Q6_Vh_vpacke_VwVw(hi, lo));
    src += 64;
    dst += 64;
    width -= 64;
  }
  if (width > 0) {
    int bytes = width * 2;
    HVX_VectorPair u = Q6_Wuw_vunpack_Vuh(vloadu_partial_zero(src, bytes));
    HVX_Vector lo =
        hvx_f32_to_f16_bits(Q6_V_lo_W(u), vscale, v_min_norm, v_exp_bias);
    HVX_Vector hi =
        hvx_f32_to_f16_bits(Q6_V_hi_W(u), vscale, v_min_norm, v_exp_bias);
    vstoreu_partial(dst, Q6_Vh_vpacke_VwVw(hi, lo), bytes);
  }
#else
  uint32_t m = (scale_bits & 0x007fffffu) | 0x00800000u;
  HVX_Vector vm_hi = Q6_V_vsplat_R(m >> 8);
  HVX_Vector vm_lo = Q6_V_vsplat_R(m & 0xffu);
  HVX_Vector vexp_base = Q6_V_vsplat_R(exp_s + 15);
  HVX_Vector vsign = Q6_V_vzero();
  while (width >= 64) {
    HVX_VectorPair u = Q6_Wuw_vunpack_Vuh(vloadu(src));
    HVX_Vector lo = hvx_f32_to_f16_bits_exact(hvx_u16_mul_scale_f32_exact(
        Q6_V_lo_W(u), vm_hi, vm_lo, vexp_base, vsign));
    HVX_Vector hi = hvx_f32_to_f16_bits_exact(hvx_u16_mul_scale_f32_exact(
        Q6_V_hi_W(u), vm_hi, vm_lo, vexp_base, vsign));
    vstoreu(dst, Q6_Vh_vpacke_VwVw(hi, lo));
    src += 64;
    dst += 64;
    width -= 64;
  }
  if (width > 0) {
    int bytes = width * 2;
    HVX_VectorPair u = Q6_Wuw_vunpack_Vuh(vloadu_partial_zero(src, bytes));
    HVX_Vector lo = hvx_f32_to_f16_bits_exact(hvx_u16_mul_scale_f32_exact(
        Q6_V_lo_W(u), vm_hi, vm_lo, vexp_base, vsign));
    HVX_Vector hi = hvx_f32_to_f16_bits_exact(hvx_u16_mul_scale_f32_exact(
        Q6_V_hi_W(u), vm_hi, vm_lo, vexp_base, vsign));
    vstoreu_partial(dst, Q6_Vh_vpacke_VwVw(hi, lo), bytes);
  }
#endif
}
#endif  // HAS_HALFFLOATROW_HVX

#ifdef HAS_BYTETOFLOATROW_HVX
void ByteToFloatRow_HVX(const uint8_t* src,
                        float* dst,
                        float scale,
                        int width) {
  uint32_t scale_bits;
  memcpy(&scale_bits, &scale, sizeof(scale_bits));
  uint8_t* dst_b = (uint8_t*)dst;
#if defined(__HVX_ARCH__) && __HVX_ARCH__ >= 81
  HVX_Vector vscale = Q6_V_vsplat_R(scale_bits);
  while (width >= 128) {
    HVX_VectorPair h = Q6_Wuh_vunpack_Vub(vloadu(src));
    HVX_VectorPair w01 = Q6_Wuw_vunpack_Vuh(Q6_V_lo_W(h));
    HVX_VectorPair w23 = Q6_Wuw_vunpack_Vuh(Q6_V_hi_W(h));
    HVX_Vector f0 =
        Q6_Vsf_vmpy_VsfVsf(Q6_Vsf_equals_Vw(Q6_V_lo_W(w01)), vscale);
    HVX_Vector f1 =
        Q6_Vsf_vmpy_VsfVsf(Q6_Vsf_equals_Vw(Q6_V_hi_W(w01)), vscale);
    HVX_Vector f2 =
        Q6_Vsf_vmpy_VsfVsf(Q6_Vsf_equals_Vw(Q6_V_lo_W(w23)), vscale);
    HVX_Vector f3 =
        Q6_Vsf_vmpy_VsfVsf(Q6_Vsf_equals_Vw(Q6_V_hi_W(w23)), vscale);
    vstoreu(dst_b, f0);
    vstoreu(dst_b + 128, f1);
    vstoreu(dst_b + 256, f2);
    vstoreu(dst_b + 384, f3);
    src += 128;
    dst_b += 512;
    width -= 128;
  }
  if (width > 0) {
    int dst_bytes = width * 4;
    HVX_VectorPair h = Q6_Wuh_vunpack_Vub(vloadu_partial_zero(src, width));
    HVX_VectorPair w01 = Q6_Wuw_vunpack_Vuh(Q6_V_lo_W(h));
    HVX_Vector f0 =
        Q6_Vsf_vmpy_VsfVsf(Q6_Vsf_equals_Vw(Q6_V_lo_W(w01)), vscale);
    vstoreu_partial(dst_b, f0, dst_bytes > 128 ? 128 : dst_bytes);
    if (dst_bytes > 128) {
      HVX_Vector f1 =
          Q6_Vsf_vmpy_VsfVsf(Q6_Vsf_equals_Vw(Q6_V_hi_W(w01)), vscale);
      vstoreu_partial(dst_b + 128, f1, dst_bytes > 256 ? 128 : dst_bytes - 128);
    }
    if (dst_bytes > 256) {
      HVX_VectorPair w23 = Q6_Wuw_vunpack_Vuh(Q6_V_hi_W(h));
      HVX_Vector f2 =
          Q6_Vsf_vmpy_VsfVsf(Q6_Vsf_equals_Vw(Q6_V_lo_W(w23)), vscale);
      vstoreu_partial(dst_b + 256, f2, dst_bytes > 384 ? 128 : dst_bytes - 256);
      if (dst_bytes > 384) {
        HVX_Vector f3 =
            Q6_Vsf_vmpy_VsfVsf(Q6_Vsf_equals_Vw(Q6_V_hi_W(w23)), vscale);
        vstoreu_partial(dst_b + 384, f3, dst_bytes - 384);
      }
    }
  }
#else
#if defined(__HVX_ARCH__) && __HVX_ARCH__ >= 73
  if (scale_bits == 0x3f800000u) {
    while (width >= 128) {
      HVX_VectorPair h = Q6_Wuh_vunpack_Vub(vloadu(src));
      HVX_VectorPair w01 = Q6_Wuw_vunpack_Vuh(Q6_V_lo_W(h));
      HVX_VectorPair w23 = Q6_Wuw_vunpack_Vuh(Q6_V_hi_W(h));
      vstoreu(dst_b, Q6_Vsf_equals_Vw(Q6_V_lo_W(w01)));
      vstoreu(dst_b + 128, Q6_Vsf_equals_Vw(Q6_V_hi_W(w01)));
      vstoreu(dst_b + 256, Q6_Vsf_equals_Vw(Q6_V_lo_W(w23)));
      vstoreu(dst_b + 384, Q6_Vsf_equals_Vw(Q6_V_hi_W(w23)));
      src += 128;
      dst_b += 512;
      width -= 128;
    }
    if (width > 0) {
      int dst_bytes = width * 4;
      HVX_VectorPair h = Q6_Wuh_vunpack_Vub(vloadu_partial_zero(src, width));
      HVX_VectorPair w01 = Q6_Wuw_vunpack_Vuh(Q6_V_lo_W(h));
      vstoreu_partial(dst_b, Q6_Vsf_equals_Vw(Q6_V_lo_W(w01)),
                      dst_bytes > 128 ? 128 : dst_bytes);
      if (dst_bytes > 128) {
        vstoreu_partial(dst_b + 128, Q6_Vsf_equals_Vw(Q6_V_hi_W(w01)),
                        dst_bytes > 256 ? 128 : dst_bytes - 128);
      }
      if (dst_bytes > 256) {
        HVX_VectorPair w23 = Q6_Wuw_vunpack_Vuh(Q6_V_hi_W(h));
        vstoreu_partial(dst_b + 256, Q6_Vsf_equals_Vw(Q6_V_lo_W(w23)),
                        dst_bytes > 384 ? 128 : dst_bytes - 256);
        if (dst_bytes > 384) {
          vstoreu_partial(dst_b + 384, Q6_Vsf_equals_Vw(Q6_V_hi_W(w23)),
                          dst_bytes - 384);
        }
      }
    }
    return;
  }
#endif
  int exp_s = (int)((scale_bits >> 23) & 0xffu);
  if (exp_s < 1 || exp_s > 246) {
    ByteToFloatRow_C(src, dst, scale, width);
    return;
  }
  uint32_t m = (scale_bits & 0x007fffffu) | 0x00800000u;
  HVX_Vector vm_hi = Q6_V_vsplat_R(m >> 8);
  HVX_Vector vm_lo = Q6_V_vsplat_R(m & 0xffu);
  HVX_Vector vexp_base = Q6_V_vsplat_R(exp_s + 15);
  HVX_Vector vsign = Q6_V_vsplat_R(scale_bits & 0x80000000u);
  while (width >= 128) {
    HVX_VectorPair h = Q6_Wuh_vunpack_Vub(vloadu(src));
    HVX_VectorPair w01 = Q6_Wuw_vunpack_Vuh(Q6_V_lo_W(h));
    HVX_VectorPair w23 = Q6_Wuw_vunpack_Vuh(Q6_V_hi_W(h));
    vstoreu(dst_b, hvx_u16_mul_scale_f32_exact(Q6_V_lo_W(w01), vm_hi, vm_lo,
                                               vexp_base, vsign));
    vstoreu(dst_b + 128, hvx_u16_mul_scale_f32_exact(Q6_V_hi_W(w01), vm_hi,
                                                     vm_lo, vexp_base, vsign));
    vstoreu(dst_b + 256, hvx_u16_mul_scale_f32_exact(Q6_V_lo_W(w23), vm_hi,
                                                     vm_lo, vexp_base, vsign));
    vstoreu(dst_b + 384, hvx_u16_mul_scale_f32_exact(Q6_V_hi_W(w23), vm_hi,
                                                     vm_lo, vexp_base, vsign));
    src += 128;
    dst_b += 512;
    width -= 128;
  }
  if (width > 0) {
    int dst_bytes = width * 4;
    HVX_VectorPair h = Q6_Wuh_vunpack_Vub(vloadu_partial_zero(src, width));
    HVX_VectorPair w01 = Q6_Wuw_vunpack_Vuh(Q6_V_lo_W(h));
    vstoreu_partial(dst_b,
                    hvx_u16_mul_scale_f32_exact(Q6_V_lo_W(w01), vm_hi, vm_lo,
                                                vexp_base, vsign),
                    dst_bytes > 128 ? 128 : dst_bytes);
    if (dst_bytes > 128) {
      vstoreu_partial(dst_b + 128,
                      hvx_u16_mul_scale_f32_exact(Q6_V_hi_W(w01), vm_hi, vm_lo,
                                                  vexp_base, vsign),
                      dst_bytes > 256 ? 128 : dst_bytes - 128);
    }
    if (dst_bytes > 256) {
      HVX_VectorPair w23 = Q6_Wuw_vunpack_Vuh(Q6_V_hi_W(h));
      vstoreu_partial(dst_b + 256,
                      hvx_u16_mul_scale_f32_exact(Q6_V_lo_W(w23), vm_hi, vm_lo,
                                                  vexp_base, vsign),
                      dst_bytes > 384 ? 128 : dst_bytes - 256);
      if (dst_bytes > 384) {
        vstoreu_partial(dst_b + 384,
                        hvx_u16_mul_scale_f32_exact(Q6_V_hi_W(w23), vm_hi,
                                                    vm_lo, vexp_base, vsign),
                        dst_bytes - 384);
      }
    }
  }
#endif
}
#endif  // HAS_BYTETOFLOATROW_HVX

#ifdef HAS_ARGBGRAYROW_HVX
void ARGBGrayRow_HVX(const uint8_t* src_argb, uint8_t* dst_argb, int width) {
  HVX_Vector v128 = Q6_V_vsplat_R(128);
  HVX_Vector v_alpha_mask = Q6_V_vsplat_R(0xff000000u);
  while (width >= 32) {
    HVX_Vector s = vloadu(src_argb);
    HVX_Vector y = Q6_Vw_vasr_VwR(
        Q6_Vw_vadd_VwVw(Q6_Vuw_vrmpy_VubRub(s, 0x004d961du), v128), 8);
    HVX_Vector y_rgb = Q6_V_vor_VV(Q6_V_vor_VV(y, Q6_Vw_vasl_VwR(y, 8)),
                                   Q6_Vw_vasl_VwR(y, 16));
    HVX_Vector out = Q6_V_vor_VV(y_rgb, Q6_V_vand_VV(s, v_alpha_mask));
    vstoreu(dst_argb, out);
    src_argb += 128;
    dst_argb += 128;
    width -= 32;
  }
  if (width > 0) {
    int bytes = width * 4;
    HVX_Vector s = vloadu_partial_zero(src_argb, bytes);
    HVX_Vector y = Q6_Vw_vasr_VwR(
        Q6_Vw_vadd_VwVw(Q6_Vuw_vrmpy_VubRub(s, 0x004d961du), v128), 8);
    HVX_Vector y_rgb = Q6_V_vor_VV(Q6_V_vor_VV(y, Q6_Vw_vasl_VwR(y, 8)),
                                   Q6_Vw_vasl_VwR(y, 16));
    HVX_Vector out = Q6_V_vor_VV(y_rgb, Q6_V_vand_VV(s, v_alpha_mask));
    vstoreu_partial(dst_argb, out, bytes);
  }
}
#endif  // HAS_ARGBGRAYROW_HVX

#ifdef HAS_ARGBSEPIAROW_HVX
void ARGBSepiaRow_HVX(uint8_t* dst_argb, int width) {
  HVX_Vector v255 = Q6_V_vsplat_R(255);
  HVX_Vector v_alpha_mask = Q6_V_vsplat_R(0xff000000u);
  while (width >= 32) {
    HVX_Vector s = vloadu(dst_argb);
    HVX_Vector sb = Q6_Vw_vasr_VwR(Q6_Vuw_vrmpy_VubRub(s, 0x00234411u), 7);
    HVX_Vector sg = Q6_Vw_vmin_VwVw(
        Q6_Vw_vasr_VwR(Q6_Vuw_vrmpy_VubRub(s, 0x002d5816u), 7), v255);
    HVX_Vector sr = Q6_Vw_vmin_VwVw(
        Q6_Vw_vasr_VwR(Q6_Vuw_vrmpy_VubRub(s, 0x00326218u), 7), v255);
    HVX_Vector out = Q6_V_vor_VV(
        Q6_V_vor_VV(sb, Q6_Vw_vasl_VwR(sg, 8)),
        Q6_V_vor_VV(Q6_Vw_vasl_VwR(sr, 16), Q6_V_vand_VV(s, v_alpha_mask)));
    vstoreu(dst_argb, out);
    dst_argb += 128;
    width -= 32;
  }
  if (width > 0) {
    int bytes = width * 4;
    HVX_Vector s = vloadu_partial_zero(dst_argb, bytes);
    HVX_Vector sb = Q6_Vw_vasr_VwR(Q6_Vuw_vrmpy_VubRub(s, 0x00234411u), 7);
    HVX_Vector sg = Q6_Vw_vmin_VwVw(
        Q6_Vw_vasr_VwR(Q6_Vuw_vrmpy_VubRub(s, 0x002d5816u), 7), v255);
    HVX_Vector sr = Q6_Vw_vmin_VwVw(
        Q6_Vw_vasr_VwR(Q6_Vuw_vrmpy_VubRub(s, 0x00326218u), 7), v255);
    HVX_Vector out = Q6_V_vor_VV(
        Q6_V_vor_VV(sb, Q6_Vw_vasl_VwR(sg, 8)),
        Q6_V_vor_VV(Q6_Vw_vasl_VwR(sr, 16), Q6_V_vand_VV(s, v_alpha_mask)));
    vstoreu_partial(dst_argb, out, bytes);
  }
}
#endif  // HAS_ARGBSEPIAROW_HVX

#ifdef HAS_ARGBTOAR30ROW_HVX
void ARGBToAR30Row_HVX(const uint8_t* src_argb, uint8_t* dst_ar30, int width) {
  HVX_Vector vff = Q6_V_vsplat_R(0xffu);
  HVX_Vector vff00 = Q6_V_vsplat_R(0xff00u);
  HVX_Vector v0c00 = Q6_V_vsplat_R(0x0c00u);
  HVX_Vector vff0000 = Q6_V_vsplat_R(0xff0000u);
  HVX_Vector v300000 = Q6_V_vsplat_R(0x300000u);
  HVX_Vector vc0000000 = Q6_V_vsplat_R(0xc0000000u);
  while (width > 0) {
    int w = width >= 32 ? 32 : width;
    int bytes = w * 4;
    HVX_Vector s = w == 32 ? vloadu(src_argb) : vloadu_partial_zero(src_argb, bytes);
    HVX_Vector b = Q6_V_vand_VV(s, vff);
    HVX_Vector b10 = Q6_V_vor_VV(Q6_Vw_vasl_VwR(b, 2), Q6_Vuw_vlsr_VuwR(b, 6));
    HVX_Vector g = Q6_V_vand_VV(s, vff00);
    HVX_Vector g10 = Q6_V_vor_VV(
        Q6_Vw_vasl_VwR(g, 4), Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(g, 4), v0c00));
    HVX_Vector r = Q6_V_vand_VV(s, vff0000);
    HVX_Vector r10 = Q6_V_vor_VV(
        Q6_Vw_vasl_VwR(r, 6), Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(r, 2), v300000));
    HVX_Vector a = Q6_V_vand_VV(s, vc0000000);
    HVX_Vector out = Q6_V_vor_VV(Q6_V_vor_VV(b10, g10), Q6_V_vor_VV(r10, a));
    if (w == 32) {
      vstoreu(dst_ar30, out);
    } else {
      vstoreu_partial(dst_ar30, out, bytes);
    }
    src_argb += 128;
    dst_ar30 += 128;
    width -= 32;
  }
}
#endif  // HAS_ARGBTOAR30ROW_HVX

#ifdef HAS_ABGRTOAR30ROW_HVX
void ABGRToAR30Row_HVX(const uint8_t* src_abgr, uint8_t* dst_ar30, int width) {
  HVX_Vector vff = Q6_V_vsplat_R(0xffu);
  HVX_Vector vff00 = Q6_V_vsplat_R(0xff00u);
  HVX_Vector v0c00 = Q6_V_vsplat_R(0x0c00u);
  HVX_Vector v300000 = Q6_V_vsplat_R(0x300000u);
  HVX_Vector vc0000000 = Q6_V_vsplat_R(0xc0000000u);
  while (width > 0) {
    int w = width >= 32 ? 32 : width;
    int bytes = w * 4;
    HVX_Vector s = w == 32 ? vloadu(src_abgr) : vloadu_partial_zero(src_abgr, bytes);
    HVX_Vector b = Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(s, 16), vff);
    HVX_Vector b10 = Q6_V_vor_VV(Q6_Vw_vasl_VwR(b, 2), Q6_Vuw_vlsr_VuwR(b, 6));
    HVX_Vector g = Q6_V_vand_VV(s, vff00);
    HVX_Vector g10 = Q6_V_vor_VV(
        Q6_Vw_vasl_VwR(g, 4), Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(g, 4), v0c00));
    HVX_Vector r = Q6_V_vand_VV(s, vff);
    HVX_Vector r10 = Q6_V_vor_VV(
        Q6_Vw_vasl_VwR(r, 22), Q6_V_vand_VV(Q6_Vw_vasl_VwR(r, 14), v300000));
    HVX_Vector a = Q6_V_vand_VV(s, vc0000000);
    HVX_Vector out = Q6_V_vor_VV(Q6_V_vor_VV(b10, g10), Q6_V_vor_VV(r10, a));
    if (w == 32) {
      vstoreu(dst_ar30, out);
    } else {
      vstoreu_partial(dst_ar30, out, bytes);
    }
    src_abgr += 128;
    dst_ar30 += 128;
    width -= 32;
  }
}
#endif  // HAS_ABGRTOAR30ROW_HVX

#ifdef HAS_AR30TOARGBROW_HVX
void AR30ToARGBRow_HVX(const uint8_t* src_ar30, uint8_t* dst_argb, int width) {
  HVX_Vector vff = Q6_V_vsplat_R(0xffu);
  HVX_Vector vff00 = Q6_V_vsplat_R(0xff00u);
  HVX_Vector vff0000 = Q6_V_vsplat_R(0xff0000u);
  while (width > 0) {
    int w = width >= 32 ? 32 : width;
    int bytes = w * 4;
    HVX_Vector s = w == 32 ? vloadu(src_ar30) : vloadu_partial_zero(src_ar30, bytes);
    HVX_Vector b = Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(s, 2), vff);
    HVX_Vector g = Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(s, 4), vff00);
    HVX_Vector r = Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(s, 6), vff0000);
    HVX_Vector a = Q6_Vuw_vlsr_VuwR(s, 30);
    a = Q6_V_vor_VV(a, Q6_Vw_vasl_VwR(a, 2));
    a = Q6_V_vor_VV(a, Q6_Vw_vasl_VwR(a, 4));
    a = Q6_Vw_vasl_VwR(a, 24);
    HVX_Vector out = Q6_V_vor_VV(Q6_V_vor_VV(b, g), Q6_V_vor_VV(r, a));
    if (w == 32) {
      vstoreu(dst_argb, out);
    } else {
      vstoreu_partial(dst_argb, out, bytes);
    }
    src_ar30 += 128;
    dst_argb += 128;
    width -= 32;
  }
}
#endif  // HAS_AR30TOARGBROW_HVX

#ifdef HAS_AR30TOABGRROW_HVX
void AR30ToABGRRow_HVX(const uint8_t* src_ar30, uint8_t* dst_abgr, int width) {
  HVX_Vector vff = Q6_V_vsplat_R(0xffu);
  HVX_Vector vff00 = Q6_V_vsplat_R(0xff00u);
  HVX_Vector vff0000 = Q6_V_vsplat_R(0xff0000u);
  while (width > 0) {
    int w = width >= 32 ? 32 : width;
    int bytes = w * 4;
    HVX_Vector s = w == 32 ? vloadu(src_ar30) : vloadu_partial_zero(src_ar30, bytes);
    HVX_Vector r = Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(s, 22), vff);
    HVX_Vector g = Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(s, 4), vff00);
    HVX_Vector b = Q6_V_vand_VV(Q6_Vw_vasl_VwR(s, 14), vff0000);
    HVX_Vector a = Q6_Vuw_vlsr_VuwR(s, 30);
    a = Q6_V_vor_VV(a, Q6_Vw_vasl_VwR(a, 2));
    a = Q6_V_vor_VV(a, Q6_Vw_vasl_VwR(a, 4));
    a = Q6_Vw_vasl_VwR(a, 24);
    HVX_Vector out = Q6_V_vor_VV(Q6_V_vor_VV(r, g), Q6_V_vor_VV(b, a));
    if (w == 32) {
      vstoreu(dst_abgr, out);
    } else {
      vstoreu_partial(dst_abgr, out, bytes);
    }
    src_ar30 += 128;
    dst_abgr += 128;
    width -= 32;
  }
}
#endif  // HAS_AR30TOABGRROW_HVX

#ifdef HAS_AR30TOAB30ROW_HVX
void AR30ToAB30Row_HVX(const uint8_t* src_ar30, uint8_t* dst_ab30, int width) {
  HVX_Vector v3ff = Q6_V_vsplat_R(0x3ffu);
  HVX_Vector vga = Q6_V_vsplat_R(0xc00ffc00u);
  while (width > 0) {
    int w = width >= 32 ? 32 : width;
    int bytes = w * 4;
    HVX_Vector s = w == 32 ? vloadu(src_ar30) : vloadu_partial_zero(src_ar30, bytes);
    HVX_Vector b = Q6_Vw_vasl_VwR(Q6_V_vand_VV(s, v3ff), 20);
    HVX_Vector ga = Q6_V_vand_VV(s, vga);
    HVX_Vector r = Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(s, 20), v3ff);
    HVX_Vector out = Q6_V_vor_VV(Q6_V_vor_VV(b, ga), r);
    if (w == 32) {
      vstoreu(dst_ab30, out);
    } else {
      vstoreu_partial(dst_ab30, out, bytes);
    }
    src_ar30 += 128;
    dst_ab30 += 128;
    width -= 32;
  }
}
#endif  // HAS_AR30TOAB30ROW_HVX

#ifdef HAS_YUY2TOARGBROW_HVX
void YUY2ToARGBRow_HVX(const uint8_t* src_yuy2,
                       uint8_t* dst_argb,
                       const struct YuvConstants* yuvconstants,
                       int width) {
  HVX_Vector a = Q6_Vb_vsplat_R(0xff);
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    int yuy2_bytes = ((w + 1) >> 1) * 4;
    HVX_Vector v0 =
        vloadu_partial_zero(src_yuy2, yuy2_bytes > 128 ? 128 : yuy2_bytes);
    HVX_Vector v1 = yuy2_bytes > 128
                        ? vloadu_partial_zero(src_yuy2 + 128, yuy2_bytes - 128)
                        : Q6_V_vzero();
    HVX_VectorPair y_uv = Q6_W_vdeal_VVR(v1, v0, -1);
    HVX_Vector y = Q6_V_lo_W(y_uv);
    HVX_Vector uv = Q6_V_hi_W(y_uv);
    HVX_VectorPair u_v = Q6_W_vdeal_VVR(uv, uv, -1);
    HVX_Vector u_sub = Q6_V_lo_W(u_v);
    HVX_Vector v_sub = Q6_V_hi_W(u_v);
    HVX_Vector u = Q6_V_lo_W(Q6_W_vshuff_VVR(u_sub, u_sub, -1));
    HVX_Vector v = Q6_V_lo_W(Q6_W_vshuff_VVR(v_sub, v_sub, -1));
    HVX_Vector b, g, r;
    YuvToRgb_HVX(y, u, v, &b, &g, &r, yuvconstants);
    StoreARGB_HVX(dst_argb, b, g, r, a, w);
    src_yuy2 += 256;
    dst_argb += 512;
    width -= 128;
  }
}
#endif  // HAS_YUY2TOARGBROW_HVX

#ifdef HAS_UYVYTOARGBROW_HVX
void UYVYToARGBRow_HVX(const uint8_t* src_uyvy,
                       uint8_t* dst_argb,
                       const struct YuvConstants* yuvconstants,
                       int width) {
  HVX_Vector a = Q6_Vb_vsplat_R(0xff);
  while (width > 0) {
    int w = width >= 128 ? 128 : width;
    int uyvy_bytes = ((w + 1) >> 1) * 4;
    HVX_Vector v0 =
        vloadu_partial_zero(src_uyvy, uyvy_bytes > 128 ? 128 : uyvy_bytes);
    HVX_Vector v1 = uyvy_bytes > 128
                        ? vloadu_partial_zero(src_uyvy + 128, uyvy_bytes - 128)
                        : Q6_V_vzero();
    HVX_VectorPair uv_y = Q6_W_vdeal_VVR(v1, v0, -1);
    HVX_Vector uv = Q6_V_lo_W(uv_y);
    HVX_Vector y = Q6_V_hi_W(uv_y);
    HVX_VectorPair u_v = Q6_W_vdeal_VVR(uv, uv, -1);
    HVX_Vector u_sub = Q6_V_lo_W(u_v);
    HVX_Vector v_sub = Q6_V_hi_W(u_v);
    HVX_Vector u = Q6_V_lo_W(Q6_W_vshuff_VVR(u_sub, u_sub, -1));
    HVX_Vector v = Q6_V_lo_W(Q6_W_vshuff_VVR(v_sub, v_sub, -1));
    HVX_Vector b, g, r;
    YuvToRgb_HVX(y, u, v, &b, &g, &r, yuvconstants);
    StoreARGB_HVX(dst_argb, b, g, r, a, w);
    src_uyvy += 256;
    dst_argb += 512;
    width -= 128;
  }
}
#endif  // HAS_UYVYTOARGBROW_HVX

static __inline HVX_Vector SwapBR32_HVX(HVX_Vector v) {
  HVX_Vector m_ga = Q6_V_vsplat_R((int32_t)0xff00ff00u);
  HVX_Vector m_b = Q6_V_vsplat_R(0x000000ff);
  HVX_Vector m_r = Q6_V_vsplat_R(0x00ff0000);
  HVX_Vector ga = Q6_V_vand_VV(v, m_ga);
  HVX_Vector b_to_r = Q6_Vw_vasl_VwR(Q6_V_vand_VV(v, m_b), 16);
  HVX_Vector r_to_b = Q6_Vuw_vlsr_VuwR(Q6_V_vand_VV(v, m_r), 16);
  return Q6_V_vor_VV(ga, Q6_V_vor_VV(b_to_r, r_to_b));
}

static __inline HVX_Vector RawToRgba32_HVX(HVX_Vector s,
                                           HVX_Vector m_r,
                                           HVX_Vector m_g,
                                           HVX_Vector m_b) {
  HVX_Vector r = Q6_Vw_vasl_VwR(Q6_V_vand_VV(s, m_r), 24);
  HVX_Vector g = Q6_Vw_vasl_VwR(Q6_V_vand_VV(s, m_g), 8);
  HVX_Vector b = Q6_Vuw_vlsr_VuwR(Q6_V_vand_VV(s, m_b), 8);
  return Q6_V_vor_VV(Q6_V_vor_VV(r, g), Q6_V_vor_VV(b, m_r));
}

// Expands 128 3-byte RGB pixels (384 bytes) into 4 vectors of 4-byte [c0, c1,
// c2, 0] pixels using 3 full unaligned vector loads with no branches.
static __inline void ExpandRGB24x4Full_HVX(const uint8_t* src_rgb,
                                           HVX_Vector v_ctrl,
                                           HVX_Vector v_rgb_mask,
                                           HVX_Vector* s0,
                                           HVX_Vector* s1,
                                           HVX_Vector* s2,
                                           HVX_Vector* s3) {
  HVX_Vector raw0 = vloadu(src_rgb);
  HVX_Vector raw1 = vloadu(src_rgb + 128);
  HVX_Vector raw2 = vloadu(src_rgb + 256);
  HVX_Vector c1 = Q6_V_valign_VVR(raw1, raw0, 96);
  HVX_Vector c2 = Q6_V_valign_VVR(raw2, raw1, 64);
  HVX_Vector c3 = Q6_V_valign_VVR(raw2, raw2, 32);
  *s0 = Q6_V_vand_VV(Q6_V_vdelta_VV(raw0, v_ctrl), v_rgb_mask);
  *s1 = Q6_V_vand_VV(Q6_V_vdelta_VV(c1, v_ctrl), v_rgb_mask);
  *s2 = Q6_V_vand_VV(Q6_V_vdelta_VV(c2, v_ctrl), v_rgb_mask);
  *s3 = Q6_V_vand_VV(Q6_V_vdelta_VV(c3, v_ctrl), v_rgb_mask);
}

static __attribute__((noinline)) void StoreV4Partial_HVX(uint8_t* dst,
                                                         HVX_Vector v0,
                                                         HVX_Vector v1,
                                                         HVX_Vector v2,
                                                         HVX_Vector v3,
                                                         int dst_bytes) {
  vstoreu_partial(dst, v0, dst_bytes > 128 ? 128 : dst_bytes);
  if (dst_bytes > 128) {
    vstoreu_partial(dst + 128, v1, dst_bytes > 256 ? 128 : dst_bytes - 128);
  }
  if (dst_bytes > 256) {
    vstoreu_partial(dst + 256, v2, dst_bytes > 384 ? 128 : dst_bytes - 256);
  }
  if (dst_bytes > 384) {
    vstoreu_partial(dst + 384, v3, dst_bytes - 384);
  }
}

static __attribute__((noinline)) void LoadV4Partial_HVX(const uint8_t* src,
                                                        int src_bytes,
                                                        HVX_Vector* s0,
                                                        HVX_Vector* s1,
                                                        HVX_Vector* s2,
                                                        HVX_Vector* s3) {
  *s0 = vloadu_partial_zero(src, src_bytes > 128 ? 128 : src_bytes);
  *s1 = src_bytes > 128
            ? vloadu_partial_zero(src + 128,
                                  src_bytes > 256 ? 128 : src_bytes - 128)
            : Q6_V_vzero();
  *s2 = src_bytes > 256
            ? vloadu_partial_zero(src + 256,
                                  src_bytes > 384 ? 128 : src_bytes - 256)
            : Q6_V_vzero();
  *s3 = src_bytes > 384 ? vloadu_partial_zero(src + 384, src_bytes - 384)
                        : Q6_V_vzero();
}

// Packs 128 4-byte pixels [c0, c1, c2, x] into 384 bytes of [c0, c1, c2].
static __inline void StoreARGBAsRGB24Full_HVX(uint8_t* dst_rgb24,
                                              HVX_Vector s0,
                                              HVX_Vector s1,
                                              HVX_Vector s2,
                                              HVX_Vector s3) {
  HVX_Vector v_ctrl0 = vloada(kARGBToRGB24Ctrl0);
  HVX_Vector v_ctrl1 = vloada(kARGBToRGB24Ctrl96);
  HVX_Vector v_ctrl2 = vloada(kARGBToRGB24Ctrl64);
  HVX_Vector v_ctrl3 = vloada(kARGBToRGB24Ctrl32);
  HVX_VectorPred q96 = Q6_Q_vsetq_R(96);
  HVX_VectorPred q64 = Q6_Q_vsetq_R(64);
  HVX_VectorPred q32 = Q6_Q_vsetq_R(32);
  HVX_Vector p0 = Q6_V_vrdelta_VV(s0, v_ctrl0);
  HVX_Vector p1 = Q6_V_vrdelta_VV(s1, v_ctrl1);
  HVX_Vector p2 = Q6_V_vrdelta_VV(s2, v_ctrl2);
  HVX_Vector p3 = Q6_V_vrdelta_VV(s3, v_ctrl3);
  vstoreu(dst_rgb24, Q6_V_vmux_QVV(q96, p0, p1));
  vstoreu(dst_rgb24 + 128, Q6_V_vmux_QVV(q64, p1, p2));
  vstoreu(dst_rgb24 + 256, Q6_V_vmux_QVV(q32, p2, p3));
}

// Tail helper: packs 1..127 4-byte pixels into 3-byte [c0, c1, c2].
static __attribute__((noinline)) void StoreARGBAsRGB24Tail_HVX(
    uint8_t* dst_rgb24,
    HVX_Vector s0,
    HVX_Vector s1,
    HVX_Vector s2,
    HVX_Vector s3,
    int w) {
  HVX_Vector v_ctrl0 = vloada(kARGBToRGB24Ctrl0);
  HVX_Vector v_ctrl1 = vloada(kARGBToRGB24Ctrl96);
  HVX_Vector v_ctrl2 = vloada(kARGBToRGB24Ctrl64);
  HVX_Vector v_ctrl3 = vloada(kARGBToRGB24Ctrl32);
  HVX_VectorPred q96 = Q6_Q_vsetq_R(96);
  HVX_VectorPred q64 = Q6_Q_vsetq_R(64);
  HVX_VectorPred q32 = Q6_Q_vsetq_R(32);
  HVX_Vector p0 = Q6_V_vrdelta_VV(s0, v_ctrl0);
  HVX_Vector p1 = Q6_V_vrdelta_VV(s1, v_ctrl1);
  HVX_Vector p2 = Q6_V_vrdelta_VV(s2, v_ctrl2);
  HVX_Vector p3 = Q6_V_vrdelta_VV(s3, v_ctrl3);
  int dst_bytes = w * 3;
  vstoreu_partial(dst_rgb24, Q6_V_vmux_QVV(q96, p0, p1),
                  dst_bytes > 128 ? 128 : dst_bytes);
  if (dst_bytes > 128) {
    vstoreu_partial(dst_rgb24 + 128, Q6_V_vmux_QVV(q64, p1, p2),
                    dst_bytes > 256 ? 128 : dst_bytes - 128);
  }
  if (dst_bytes > 256) {
    vstoreu_partial(dst_rgb24 + 256, Q6_V_vmux_QVV(q32, p2, p3),
                    dst_bytes - 256);
  }
}

#ifndef LIBYUV_DISABLE_EFFECTS
static __inline void StoreARGBFull_HVX(uint8_t* dst_argb,
                                       HVX_Vector b,
                                       HVX_Vector g,
                                       HVX_Vector r,
                                       HVX_Vector a) {
  HVX_VectorPair br = Q6_W_vshuff_VVR(r, b, -1);
  HVX_VectorPair ga = Q6_W_vshuff_VVR(a, g, -1);
  HVX_VectorPair p01 = Q6_W_vshuff_VVR(Q6_V_lo_W(ga), Q6_V_lo_W(br), -1);
  HVX_VectorPair p23 = Q6_W_vshuff_VVR(Q6_V_hi_W(ga), Q6_V_hi_W(br), -1);
  vstoreu(dst_argb, Q6_V_lo_W(p01));
  vstoreu(dst_argb + 128, Q6_V_hi_W(p01));
  vstoreu(dst_argb + 256, Q6_V_lo_W(p23));
  vstoreu(dst_argb + 384, Q6_V_hi_W(p23));
}
#endif  // LIBYUV_DISABLE_EFFECTS

static __inline void StoreRGB24Full_HVX(uint8_t* dst_rgb24,
                                        HVX_Vector b,
                                        HVX_Vector g,
                                        HVX_Vector r) {
  HVX_VectorPair br = Q6_W_vshuff_VVR(r, b, -1);
  HVX_VectorPair gx = Q6_W_vshuff_VVR(g, g, -1);
  HVX_VectorPair p01 = Q6_W_vshuff_VVR(Q6_V_lo_W(gx), Q6_V_lo_W(br), -1);
  HVX_VectorPair p23 = Q6_W_vshuff_VVR(Q6_V_hi_W(gx), Q6_V_hi_W(br), -1);
  StoreARGBAsRGB24Full_HVX(dst_rgb24, Q6_V_lo_W(p01), Q6_V_hi_W(p01),
                           Q6_V_lo_W(p23), Q6_V_hi_W(p23));
}

#ifdef HAS_RGB24TOARGBROW_HVX
void RGB24ToARGBRow_HVX(const uint8_t* src_rgb24,
                        uint8_t* dst_argb,
                        int width) {
  HVX_Vector v_ctrl = vloada(kRGB24ToARGBCtrl);
  HVX_Vector v_rgb_mask = Q6_V_vsplat_R(0x00ffffff);
  HVX_Vector v_alpha = Q6_V_vsplat_R((int32_t)0xff000000u);
  while (width >= 128) {
    HVX_Vector s0, s1, s2, s3;
    ExpandRGB24x4Full_HVX(src_rgb24, v_ctrl, v_rgb_mask, &s0, &s1, &s2, &s3);
    vstoreu(dst_argb, Q6_V_vor_VV(s0, v_alpha));
    vstoreu(dst_argb + 128, Q6_V_vor_VV(s1, v_alpha));
    vstoreu(dst_argb + 256, Q6_V_vor_VV(s2, v_alpha));
    vstoreu(dst_argb + 384, Q6_V_vor_VV(s3, v_alpha));
    src_rgb24 += 384;
    dst_argb += 512;
    width -= 128;
  }
  if (width > 0) {
    HVX_Vector s0 = Q6_V_vor_VV(
        ExpandRGB24ToARGB_HVX(src_rgb24, width, v_ctrl, v_rgb_mask), v_alpha);
    HVX_Vector s1 = Q6_V_vor_VV(
        ExpandRGB24ToARGB_HVX(src_rgb24 + 96, width - 32, v_ctrl, v_rgb_mask),
        v_alpha);
    HVX_Vector s2 = Q6_V_vor_VV(
        ExpandRGB24ToARGB_HVX(src_rgb24 + 192, width - 64, v_ctrl, v_rgb_mask),
        v_alpha);
    HVX_Vector s3 = Q6_V_vor_VV(
        ExpandRGB24ToARGB_HVX(src_rgb24 + 288, width - 96, v_ctrl, v_rgb_mask),
        v_alpha);
    StoreV4Partial_HVX(dst_argb, s0, s1, s2, s3, width * 4);
  }
}
#endif  // HAS_RGB24TOARGBROW_HVX

#ifdef HAS_RAWTOARGBROW_HVX
void RAWToARGBRow_HVX(const uint8_t* src_raw, uint8_t* dst_argb, int width) {
  HVX_Vector v_ctrl = vloada(kRGB24ToARGBCtrl);
  HVX_Vector v_rgb_mask = Q6_V_vsplat_R(0x00ffffff);
  HVX_Vector v_alpha = Q6_V_vsplat_R((int32_t)0xff000000u);
  while (width >= 128) {
    HVX_Vector s0, s1, s2, s3;
    ExpandRGB24x4Full_HVX(src_raw, v_ctrl, v_rgb_mask, &s0, &s1, &s2, &s3);
    vstoreu(dst_argb, Q6_V_vor_VV(SwapBR32_HVX(s0), v_alpha));
    vstoreu(dst_argb + 128, Q6_V_vor_VV(SwapBR32_HVX(s1), v_alpha));
    vstoreu(dst_argb + 256, Q6_V_vor_VV(SwapBR32_HVX(s2), v_alpha));
    vstoreu(dst_argb + 384, Q6_V_vor_VV(SwapBR32_HVX(s3), v_alpha));
    src_raw += 384;
    dst_argb += 512;
    width -= 128;
  }
  if (width > 0) {
    HVX_Vector s0 = Q6_V_vor_VV(
        SwapBR32_HVX(ExpandRGB24ToARGB_HVX(src_raw, width, v_ctrl, v_rgb_mask)),
        v_alpha);
    HVX_Vector s1 =
        Q6_V_vor_VV(SwapBR32_HVX(ExpandRGB24ToARGB_HVX(src_raw + 96, width - 32,
                                                       v_ctrl, v_rgb_mask)),
                    v_alpha);
    HVX_Vector s2 =
        Q6_V_vor_VV(SwapBR32_HVX(ExpandRGB24ToARGB_HVX(
                        src_raw + 192, width - 64, v_ctrl, v_rgb_mask)),
                    v_alpha);
    HVX_Vector s3 =
        Q6_V_vor_VV(SwapBR32_HVX(ExpandRGB24ToARGB_HVX(
                        src_raw + 288, width - 96, v_ctrl, v_rgb_mask)),
                    v_alpha);
    StoreV4Partial_HVX(dst_argb, s0, s1, s2, s3, width * 4);
  }
}
#endif  // HAS_RAWTOARGBROW_HVX

#ifdef HAS_RAWTORGBAROW_HVX
void RAWToRGBARow_HVX(const uint8_t* src_raw, uint8_t* dst_rgba, int width) {
  HVX_Vector v_ctrl = vloada(kRGB24ToARGBCtrl);
  HVX_Vector v_rgb_mask = Q6_V_vsplat_R(0x00ffffff);
  HVX_Vector m_r = Q6_V_vsplat_R(0x000000ff);
  HVX_Vector m_g = Q6_V_vsplat_R(0x0000ff00);
  HVX_Vector m_b = Q6_V_vsplat_R(0x00ff0000);
  while (width >= 128) {
    HVX_Vector s0, s1, s2, s3;
    ExpandRGB24x4Full_HVX(src_raw, v_ctrl, v_rgb_mask, &s0, &s1, &s2, &s3);
    vstoreu(dst_rgba, RawToRgba32_HVX(s0, m_r, m_g, m_b));
    vstoreu(dst_rgba + 128, RawToRgba32_HVX(s1, m_r, m_g, m_b));
    vstoreu(dst_rgba + 256, RawToRgba32_HVX(s2, m_r, m_g, m_b));
    vstoreu(dst_rgba + 384, RawToRgba32_HVX(s3, m_r, m_g, m_b));
    src_raw += 384;
    dst_rgba += 512;
    width -= 128;
  }
  if (width > 0) {
    HVX_Vector s0 = RawToRgba32_HVX(
        ExpandRGB24ToARGB_HVX(src_raw, width, v_ctrl, v_rgb_mask), m_r, m_g,
        m_b);
    HVX_Vector s1 = RawToRgba32_HVX(
        ExpandRGB24ToARGB_HVX(src_raw + 96, width - 32, v_ctrl, v_rgb_mask),
        m_r, m_g, m_b);
    HVX_Vector s2 = RawToRgba32_HVX(
        ExpandRGB24ToARGB_HVX(src_raw + 192, width - 64, v_ctrl, v_rgb_mask),
        m_r, m_g, m_b);
    HVX_Vector s3 = RawToRgba32_HVX(
        ExpandRGB24ToARGB_HVX(src_raw + 288, width - 96, v_ctrl, v_rgb_mask),
        m_r, m_g, m_b);
    StoreV4Partial_HVX(dst_rgba, s0, s1, s2, s3, width * 4);
  }
}
#endif  // HAS_RAWTORGBAROW_HVX

#ifdef HAS_RAWTORGB24ROW_HVX
void RAWToRGB24Row_HVX(const uint8_t* src_raw, uint8_t* dst_rgb24, int width) {
  HVX_Vector v_ctrl = vloada(kRGB24ToARGBCtrl);
  HVX_Vector v_rgb_mask = Q6_V_vsplat_R(0x00ffffff);
  while (width >= 128) {
    HVX_Vector s0, s1, s2, s3;
    ExpandRGB24x4Full_HVX(src_raw, v_ctrl, v_rgb_mask, &s0, &s1, &s2, &s3);
    StoreARGBAsRGB24Full_HVX(dst_rgb24, SwapBR32_HVX(s0), SwapBR32_HVX(s1),
                             SwapBR32_HVX(s2), SwapBR32_HVX(s3));
    src_raw += 384;
    dst_rgb24 += 384;
    width -= 128;
  }
  if (width > 0) {
    HVX_Vector s0 =
        SwapBR32_HVX(ExpandRGB24ToARGB_HVX(src_raw, width, v_ctrl, v_rgb_mask));
    HVX_Vector s1 = SwapBR32_HVX(
        ExpandRGB24ToARGB_HVX(src_raw + 96, width - 32, v_ctrl, v_rgb_mask));
    HVX_Vector s2 = SwapBR32_HVX(
        ExpandRGB24ToARGB_HVX(src_raw + 192, width - 64, v_ctrl, v_rgb_mask));
    HVX_Vector s3 = SwapBR32_HVX(
        ExpandRGB24ToARGB_HVX(src_raw + 288, width - 96, v_ctrl, v_rgb_mask));
    StoreARGBAsRGB24Tail_HVX(dst_rgb24, s0, s1, s2, s3, width);
  }
}
#endif  // HAS_RAWTORGB24ROW_HVX

#ifdef HAS_ARGBTORGB24ROW_HVX
void ARGBToRGB24Row_HVX(const uint8_t* src_argb, uint8_t* dst_rgb, int width) {
  while (width >= 128) {
    StoreARGBAsRGB24Full_HVX(dst_rgb, vloadu(src_argb), vloadu(src_argb + 128),
                             vloadu(src_argb + 256), vloadu(src_argb + 384));
    src_argb += 512;
    dst_rgb += 384;
    width -= 128;
  }
  if (width > 0) {
    HVX_Vector s0, s1, s2, s3;
    LoadV4Partial_HVX(src_argb, width * 4, &s0, &s1, &s2, &s3);
    StoreARGBAsRGB24Tail_HVX(dst_rgb, s0, s1, s2, s3, width);
  }
}
#endif  // HAS_ARGBTORGB24ROW_HVX

#ifdef HAS_ARGBTORAWROW_HVX
void ARGBToRAWRow_HVX(const uint8_t* src_argb, uint8_t* dst_rgb, int width) {
  while (width >= 128) {
    StoreARGBAsRGB24Full_HVX(dst_rgb, SwapBR32_HVX(vloadu(src_argb)),
                             SwapBR32_HVX(vloadu(src_argb + 128)),
                             SwapBR32_HVX(vloadu(src_argb + 256)),
                             SwapBR32_HVX(vloadu(src_argb + 384)));
    src_argb += 512;
    dst_rgb += 384;
    width -= 128;
  }
  if (width > 0) {
    HVX_Vector s0, s1, s2, s3;
    LoadV4Partial_HVX(src_argb, width * 4, &s0, &s1, &s2, &s3);
    StoreARGBAsRGB24Tail_HVX(dst_rgb, SwapBR32_HVX(s0), SwapBR32_HVX(s1),
                             SwapBR32_HVX(s2), SwapBR32_HVX(s3), width);
  }
}
#endif  // HAS_ARGBTORAWROW_HVX

static __inline HVX_Vector PackRGB565_HVX(HVX_Vector s,
                                          HVX_Vector m1f,
                                          HVX_Vector m7e0,
                                          HVX_Vector mf800) {
  return Q6_V_vor_VV(Q6_V_vor_VV(Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(s, 3), m1f),
                                 Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(s, 5), m7e0)),
                     Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(s, 8), mf800));
}

#ifdef HAS_RGB565TOARGBROW_HVX
void RGB565ToARGBRow_HVX(const uint8_t* src_rgb565,
                         uint8_t* dst_argb,
                         int width) {
  HVX_Vector m1f = Q6_Vh_vsplat_R(0x1f);
  HVX_Vector m3f = Q6_Vh_vsplat_R(0x3f);
  HVX_Vector v_a = Q6_Vh_vsplat_R((int16_t)0xff00);
  for (int x = 0; x < width; x += 64) {
    HVX_Vector v = vloadu(src_rgb565);
    HVX_Vector b5 = Q6_V_vand_VV(v, m1f);
    HVX_Vector b8 = Q6_V_vor_VV(Q6_Vh_vasl_VhR(b5, 3), Q6_Vuh_vlsr_VuhR(b5, 2));
    HVX_Vector g6 = Q6_V_vand_VV(Q6_Vuh_vlsr_VuhR(v, 5), m3f);
    HVX_Vector g8 = Q6_V_vor_VV(Q6_Vh_vasl_VhR(g6, 2), Q6_Vuh_vlsr_VuhR(g6, 4));
    HVX_Vector r5 = Q6_Vuh_vlsr_VuhR(v, 11);
    HVX_Vector r8 = Q6_V_vor_VV(Q6_Vh_vasl_VhR(r5, 3), Q6_Vuh_vlsr_VuhR(r5, 2));
    HVX_Vector bg = Q6_V_vor_VV(b8, Q6_Vh_vasl_VhR(g8, 8));
    HVX_Vector ra = Q6_V_vor_VV(r8, v_a);
    HVX_VectorPair out = Q6_W_vshuff_VVR(ra, bg, -2);
    vstoreu(dst_argb, Q6_V_lo_W(out));
    vstoreu(dst_argb + 128, Q6_V_hi_W(out));
    src_rgb565 += 128;
    dst_argb += 256;
  }
}
#endif  // HAS_RGB565TOARGBROW_HVX

#ifdef HAS_ARGB1555TOARGBROW_HVX
void ARGB1555ToARGBRow_HVX(const uint8_t* src_argb1555,
                           uint8_t* dst_argb,
                           int width) {
  HVX_Vector m1f = Q6_Vh_vsplat_R(0x1f);
  HVX_Vector mff00 = Q6_Vh_vsplat_R((int16_t)0xff00);
  for (int x = 0; x < width; x += 64) {
    HVX_Vector v = vloadu(src_argb1555);
    HVX_Vector b5 = Q6_V_vand_VV(v, m1f);
    HVX_Vector b8 = Q6_V_vor_VV(Q6_Vh_vasl_VhR(b5, 3), Q6_Vuh_vlsr_VuhR(b5, 2));
    HVX_Vector g5 = Q6_V_vand_VV(Q6_Vuh_vlsr_VuhR(v, 5), m1f);
    HVX_Vector g8 = Q6_V_vor_VV(Q6_Vh_vasl_VhR(g5, 3), Q6_Vuh_vlsr_VuhR(g5, 2));
    HVX_Vector r5 = Q6_V_vand_VV(Q6_Vuh_vlsr_VuhR(v, 10), m1f);
    HVX_Vector r8 = Q6_V_vor_VV(Q6_Vh_vasl_VhR(r5, 3), Q6_Vuh_vlsr_VuhR(r5, 2));
    HVX_Vector a_hi = Q6_V_vand_VV(Q6_Vh_vasr_VhR(v, 15), mff00);
    HVX_Vector bg = Q6_V_vor_VV(b8, Q6_Vh_vasl_VhR(g8, 8));
    HVX_Vector ra = Q6_V_vor_VV(r8, a_hi);
    HVX_VectorPair out = Q6_W_vshuff_VVR(ra, bg, -2);
    vstoreu(dst_argb, Q6_V_lo_W(out));
    vstoreu(dst_argb + 128, Q6_V_hi_W(out));
    src_argb1555 += 128;
    dst_argb += 256;
  }
}
#endif  // HAS_ARGB1555TOARGBROW_HVX

#ifdef HAS_ARGB4444TOARGBROW_HVX
void ARGB4444ToARGBRow_HVX(const uint8_t* src_argb4444,
                           uint8_t* dst_argb,
                           int width) {
  HVX_Vector m0f = Q6_Vh_vsplat_R(0x0f);
  for (int x = 0; x < width; x += 64) {
    HVX_Vector v = vloadu(src_argb4444);
    HVX_Vector b4 = Q6_V_vand_VV(v, m0f);
    HVX_Vector b8 = Q6_V_vor_VV(Q6_Vh_vasl_VhR(b4, 4), b4);
    HVX_Vector g4 = Q6_V_vand_VV(Q6_Vuh_vlsr_VuhR(v, 4), m0f);
    HVX_Vector g8 = Q6_V_vor_VV(Q6_Vh_vasl_VhR(g4, 4), g4);
    HVX_Vector r4 = Q6_V_vand_VV(Q6_Vuh_vlsr_VuhR(v, 8), m0f);
    HVX_Vector r8 = Q6_V_vor_VV(Q6_Vh_vasl_VhR(r4, 4), r4);
    HVX_Vector a4 = Q6_Vuh_vlsr_VuhR(v, 12);
    HVX_Vector a8 = Q6_V_vor_VV(Q6_Vh_vasl_VhR(a4, 4), a4);
    HVX_Vector bg = Q6_V_vor_VV(b8, Q6_Vh_vasl_VhR(g8, 8));
    HVX_Vector ra = Q6_V_vor_VV(r8, Q6_Vh_vasl_VhR(a8, 8));
    HVX_VectorPair out = Q6_W_vshuff_VVR(ra, bg, -2);
    vstoreu(dst_argb, Q6_V_lo_W(out));
    vstoreu(dst_argb + 128, Q6_V_hi_W(out));
    src_argb4444 += 128;
    dst_argb += 256;
  }
}
#endif  // HAS_ARGB4444TOARGBROW_HVX

#ifdef HAS_ARGBTORGB565ROW_HVX
void ARGBToRGB565Row_HVX(const uint8_t* src_argb, uint8_t* dst_rgb, int width) {
  HVX_Vector m1f = Q6_V_vsplat_R(0x001f);
  HVX_Vector m7e0 = Q6_V_vsplat_R(0x07e0);
  HVX_Vector mf800 = Q6_V_vsplat_R(0xf800);
  for (int x = 0; x < width; x += 64) {
    HVX_Vector p0 = PackRGB565_HVX(vloadu(src_argb), m1f, m7e0, mf800);
    HVX_Vector p1 = PackRGB565_HVX(vloadu(src_argb + 128), m1f, m7e0, mf800);
    vstoreu(dst_rgb, Q6_Vh_vpacke_VwVw(p1, p0));
    src_argb += 256;
    dst_rgb += 128;
  }
}
#endif  // HAS_ARGBTORGB565ROW_HVX

#ifdef HAS_ARGBTORGB565DITHERROW_HVX
void ARGBToRGB565DitherRow_HVX(const uint8_t* src_argb,
                               uint8_t* dst_rgb,
                               const uint32_t dither4,
                               int width) {
  uint32_t d0 = (dither4 & 0xffu) * 0x00010101u;
  uint32_t d1 = ((dither4 >> 8) & 0xffu) * 0x00010101u;
  uint32_t d2 = ((dither4 >> 16) & 0xffu) * 0x00010101u;
  uint32_t d3 = ((dither4 >> 24) & 0xffu) * 0x00010101u;
  uint32_t dith_buf[32] __attribute__((aligned(128)));
  for (int i = 0; i < 32; i += 4) {
    dith_buf[i + 0] = d0;
    dith_buf[i + 1] = d1;
    dith_buf[i + 2] = d2;
    dith_buf[i + 3] = d3;
  }
  HVX_Vector v_dith = vloada(dith_buf);
  HVX_Vector m1f = Q6_V_vsplat_R(0x001f);
  HVX_Vector m7e0 = Q6_V_vsplat_R(0x07e0);
  HVX_Vector mf800 = Q6_V_vsplat_R(0xf800);
  for (int x = 0; x < width; x += 64) {
    HVX_Vector s0 = Q6_Vub_vadd_VubVub_sat(vloadu(src_argb), v_dith);
    HVX_Vector s1 = Q6_Vub_vadd_VubVub_sat(vloadu(src_argb + 128), v_dith);
    HVX_Vector p0 = PackRGB565_HVX(s0, m1f, m7e0, mf800);
    HVX_Vector p1 = PackRGB565_HVX(s1, m1f, m7e0, mf800);
    vstoreu(dst_rgb, Q6_Vh_vpacke_VwVw(p1, p0));
    src_argb += 256;
    dst_rgb += 128;
  }
}
#endif  // HAS_ARGBTORGB565DITHERROW_HVX

#ifdef HAS_ARGBTOARGB1555ROW_HVX
void ARGBToARGB1555Row_HVX(const uint8_t* src_argb,
                           uint8_t* dst_rgb,
                           int width) {
  HVX_Vector m1f = Q6_V_vsplat_R(0x001f);
  HVX_Vector m3e0 = Q6_V_vsplat_R(0x03e0);
  HVX_Vector m7c00 = Q6_V_vsplat_R(0x7c00);
  HVX_Vector m8000 = Q6_V_vsplat_R(0x8000);
  for (int x = 0; x < width; x += 64) {
    HVX_Vector s0 = vloadu(src_argb);
    HVX_Vector s1 = vloadu(src_argb + 128);
    HVX_Vector p0 =
        Q6_V_vor_VV(Q6_V_vor_VV(Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(s0, 3), m1f),
                                Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(s0, 6), m3e0)),
                    Q6_V_vor_VV(Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(s0, 9), m7c00),
                                Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(s0, 16), m8000)));
    HVX_Vector p1 =
        Q6_V_vor_VV(Q6_V_vor_VV(Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(s1, 3), m1f),
                                Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(s1, 6), m3e0)),
                    Q6_V_vor_VV(Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(s1, 9), m7c00),
                                Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(s1, 16), m8000)));
    vstoreu(dst_rgb, Q6_Vh_vpacke_VwVw(p1, p0));
    src_argb += 256;
    dst_rgb += 128;
  }
}
#endif  // HAS_ARGBTOARGB1555ROW_HVX

#ifdef HAS_ARGBTOARGB4444ROW_HVX
void ARGBToARGB4444Row_HVX(const uint8_t* src_argb,
                           uint8_t* dst_rgb,
                           int width) {
  HVX_Vector m0f = Q6_V_vsplat_R(0x000f);
  HVX_Vector mf0 = Q6_V_vsplat_R(0x00f0);
  HVX_Vector mf00 = Q6_V_vsplat_R(0x0f00);
  HVX_Vector mf000 = Q6_V_vsplat_R(0xf000);
  for (int x = 0; x < width; x += 64) {
    HVX_Vector s0 = vloadu(src_argb);
    HVX_Vector s1 = vloadu(src_argb + 128);
    HVX_Vector p0 =
        Q6_V_vor_VV(Q6_V_vor_VV(Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(s0, 4), m0f),
                                Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(s0, 8), mf0)),
                    Q6_V_vor_VV(Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(s0, 12), mf00),
                                Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(s0, 16), mf000)));
    HVX_Vector p1 =
        Q6_V_vor_VV(Q6_V_vor_VV(Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(s1, 4), m0f),
                                Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(s1, 8), mf0)),
                    Q6_V_vor_VV(Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(s1, 12), mf00),
                                Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(s1, 16), mf000)));
    vstoreu(dst_rgb, Q6_Vh_vpacke_VwVw(p1, p0));
    src_argb += 256;
    dst_rgb += 128;
  }
}
#endif  // HAS_ARGBTOARGB4444ROW_HVX

#ifdef HAS_DETILEROW_HVX
void DetileRow_HVX(const uint8_t* src,
                   ptrdiff_t src_tile_stride,
                   uint8_t* dst,
                   int width) {
  while (width >= 16) {
    memcpy(dst, src, 16);
    src += src_tile_stride;
    dst += 16;
    width -= 16;
  }
  if (width > 0) {
    memcpy(dst, src, (size_t)width);
  }
}
#endif  // HAS_DETILEROW_HVX

#ifdef HAS_DETILEROW_16_HVX
void DetileRow_16_HVX(const uint16_t* src,
                      ptrdiff_t src_tile_stride,
                      uint16_t* dst,
                      int width) {
  while (width >= 16) {
    memcpy(dst, src, 32);
    src += src_tile_stride;
    dst += 16;
    width -= 16;
  }
  if (width > 0) {
    memcpy(dst, src, (size_t)width * 2);
  }
}
#endif  // HAS_DETILEROW_16_HVX

#ifdef HAS_DETILESPLITUVROW_HVX
void DetileSplitUVRow_HVX(const uint8_t* src_uv,
                          ptrdiff_t src_tile_stride,
                          uint8_t* dst_u,
                          uint8_t* dst_v,
                          int width) {
  int pairs = (width + 1) >> 1;
  uint8_t sbuf[128] __attribute__((aligned(128))) = {0};
  uint8_t ubuf[128] __attribute__((aligned(128)));
  uint8_t vbuf[128] __attribute__((aligned(128)));
  while (pairs >= 8) {
    memcpy(sbuf, src_uv, 16);
    HVX_Vector v = vloada(sbuf);
    vstoreu(ubuf, Q6_Vb_vpacke_VhVh(v, v));
    vstoreu(vbuf, Q6_Vb_vpacko_VhVh(v, v));
    memcpy(dst_u, ubuf, 8);
    memcpy(dst_v, vbuf, 8);
    src_uv += src_tile_stride;
    dst_u += 8;
    dst_v += 8;
    pairs -= 8;
  }
  if (pairs > 0) {
    HVX_Vector v = vloadu_partial_zero(src_uv, pairs * 2);
    vstoreu_partial(dst_u, Q6_Vb_vpacke_VhVh(v, v), pairs);
    vstoreu_partial(dst_v, Q6_Vb_vpacko_VhVh(v, v), pairs);
  }
}
#endif  // HAS_DETILESPLITUVROW_HVX

#ifdef HAS_DETILETOYUY2_HVX
void DetileToYUY2_HVX(const uint8_t* src_y,
                      ptrdiff_t src_y_tile_stride,
                      const uint8_t* src_uv,
                      ptrdiff_t src_uv_tile_stride,
                      uint8_t* dst_yuy2,
                      int width) {
  int w_even = (width + 1) & ~1;
  uint8_t ybuf[128] __attribute__((aligned(128))) = {0};
  uint8_t uvbuf[128] __attribute__((aligned(128))) = {0};
  uint8_t obuf[128] __attribute__((aligned(128)));
  while (w_even >= 16) {
    memcpy(ybuf, src_y, 16);
    memcpy(uvbuf, src_uv, 16);
    HVX_Vector yuy2 =
        Q6_V_lo_W(Q6_W_vshuff_VVR(vloada(uvbuf), vloada(ybuf), -1));
    vstoreu(obuf, yuy2);
    memcpy(dst_yuy2, obuf, 32);
    src_y += src_y_tile_stride;
    src_uv += src_uv_tile_stride;
    dst_yuy2 += 32;
    w_even -= 16;
  }
  if (w_even > 0) {
    HVX_Vector vy = vloadu_partial_zero(src_y, w_even);
    HVX_Vector vuv = vloadu_partial_zero(src_uv, w_even);
    HVX_Vector yuy2 = Q6_V_lo_W(Q6_W_vshuff_VVR(vuv, vy, -1));
    vstoreu_partial(dst_yuy2, yuy2, w_even * 2);
  }
}
#endif  // HAS_DETILETOYUY2_HVX

#ifdef HAS_UNPACKMT2T_HVX
void UnpackMT2T_HVX(const uint8_t* src, uint16_t* dst, size_t size) {
  HVX_Vector m3 = Q6_Vh_vsplat_R(3);
  uint8_t lbuf[128] __attribute__((aligned(128))) = {0};
  uint8_t ubuf[128] __attribute__((aligned(128))) = {0};
  uint8_t obuf[128] __attribute__((aligned(128)));
  while (size >= 80) {
    memcpy(lbuf, src, 16);
    HVX_Vector lo = Q6_V_lo_W(Q6_Wuh_vunpack_Vub(vloada(lbuf)));
    for (int j = 0; j < 4; ++j) {
      memcpy(ubuf, src + 16 + j * 16, 16);
      HVX_Vector up = Q6_V_lo_W(Q6_Wuh_vunpack_Vub(vloada(ubuf)));
      HVX_Vector lbits =
          Q6_Vh_vasl_VhR(Q6_V_vand_VV(Q6_Vuh_vlsr_VuhR(lo, j * 2), m3), 6);
      HVX_Vector out = Q6_V_vor_VV(
          Q6_V_vor_VV(Q6_Vh_vasl_VhR(up, 8), Q6_Vuh_vlsr_VuhR(up, 2)), lbits);
      vstoreu(obuf, out);
      memcpy(dst, obuf, 32);
      dst += 16;
    }
    src += 80;
    size -= 80;
  }
}
#endif  // HAS_UNPACKMT2T_HVX

#ifdef HAS_NV21TOYUV24ROW_HVX
void NV21ToYUV24Row_HVX(const uint8_t* src_y,
                        const uint8_t* src_vu,
                        uint8_t* dst_yuv24,
                        int width) {
  while (width >= 128) {
    HVX_Vector y = vloadu(src_y);
    HVX_Vector vu = vloadu(src_vu);
    HVX_Vector v_sub = Q6_Vb_vpacke_VhVh(vu, vu);
    HVX_Vector u_sub = Q6_Vb_vpacko_VhVh(vu, vu);
    HVX_Vector v = Q6_V_lo_W(Q6_W_vshuff_VVR(v_sub, v_sub, -1));
    HVX_Vector u = Q6_V_lo_W(Q6_W_vshuff_VVR(u_sub, u_sub, -1));
    StoreRGB24Full_HVX(dst_yuv24, v, u, y);
    src_y += 128;
    src_vu += 128;
    dst_yuv24 += 384;
    width -= 128;
  }
  if (width > 0) {
    int vu_bytes = ((width + 1) >> 1) * 2;
    HVX_Vector y = vloadu_partial_zero(src_y, width);
    HVX_Vector vu = vloadu_partial_zero(src_vu, vu_bytes);
    HVX_Vector v_sub = Q6_Vb_vpacke_VhVh(vu, vu);
    HVX_Vector u_sub = Q6_Vb_vpacko_VhVh(vu, vu);
    HVX_Vector v = Q6_V_lo_W(Q6_W_vshuff_VVR(v_sub, v_sub, -1));
    HVX_Vector u = Q6_V_lo_W(Q6_W_vshuff_VVR(u_sub, u_sub, -1));
    StoreRGB24_HVX(dst_yuv24, v, u, y, width);
  }
}
#endif  // HAS_NV21TOYUV24ROW_HVX

#ifdef HAS_ARGBCOLORMATRIXROW_HVX
void ARGBColorMatrixRow_HVX(const uint8_t* src_argb,
                            uint8_t* dst_argb,
                            const int8_t* matrix_argb,
                            int width) {
  int32_t mb, mg, mr, ma;
  memcpy(&mb, matrix_argb + 0, 4);
  memcpy(&mg, matrix_argb + 4, 4);
  memcpy(&mr, matrix_argb + 8, 4);
  memcpy(&ma, matrix_argb + 12, 4);
  HVX_Vector vzero = Q6_V_vzero();
  HVX_Vector v255 = Q6_V_vsplat_R(255);
  for (int x = 0; x < width; x += 32) {
    HVX_Vector s = vloadu(src_argb);
    HVX_Vector b = Q6_Vw_vmin_VwVw(
        Q6_Vw_vmax_VwVw(Q6_Vw_vasr_VwR(Q6_Vw_vrmpy_VubRb(s, mb), 6), vzero),
        v255);
    HVX_Vector g = Q6_Vw_vmin_VwVw(
        Q6_Vw_vmax_VwVw(Q6_Vw_vasr_VwR(Q6_Vw_vrmpy_VubRb(s, mg), 6), vzero),
        v255);
    HVX_Vector r = Q6_Vw_vmin_VwVw(
        Q6_Vw_vmax_VwVw(Q6_Vw_vasr_VwR(Q6_Vw_vrmpy_VubRb(s, mr), 6), vzero),
        v255);
    HVX_Vector a = Q6_Vw_vmin_VwVw(
        Q6_Vw_vmax_VwVw(Q6_Vw_vasr_VwR(Q6_Vw_vrmpy_VubRb(s, ma), 6), vzero),
        v255);
    HVX_Vector out =
        Q6_V_vor_VV(Q6_V_vor_VV(b, Q6_Vw_vasl_VwR(g, 8)),
                    Q6_V_vor_VV(Q6_Vw_vasl_VwR(r, 16), Q6_Vw_vasl_VwR(a, 24)));
    vstoreu(dst_argb, out);
    src_argb += 128;
    dst_argb += 128;
  }
}
#endif  // HAS_ARGBCOLORMATRIXROW_HVX

#ifndef LIBYUV_DISABLE_EFFECTS
static __inline HVX_Vector Vlut256_HVX(HVX_Vector idx,
                                       HVX_Vector tbl_lo_s,
                                       HVX_Vector tbl_hi_s) {
  HVX_Vector out = Q6_Vb_vlut32_VbVbI(idx, tbl_lo_s, 0);
  out = Q6_Vb_vlut32or_VbVbVbI(out, idx, tbl_lo_s, 1);
  out = Q6_Vb_vlut32or_VbVbVbI(out, idx, tbl_lo_s, 2);
  out = Q6_Vb_vlut32or_VbVbVbI(out, idx, tbl_lo_s, 3);
  out = Q6_Vb_vlut32or_VbVbVbI(out, idx, tbl_hi_s, 4);
  out = Q6_Vb_vlut32or_VbVbVbI(out, idx, tbl_hi_s, 5);
  out = Q6_Vb_vlut32or_VbVbVbI(out, idx, tbl_hi_s, 6);
  return Q6_Vb_vlut32or_VbVbVbI(out, idx, tbl_hi_s, 7);
}

static __inline void DeinterleaveARGB128Vecs_HVX(HVX_Vector s0,
                                                 HVX_Vector s1,
                                                 HVX_Vector s2,
                                                 HVX_Vector s3,
                                                 HVX_Vector* b,
                                                 HVX_Vector* g,
                                                 HVX_Vector* r,
                                                 HVX_Vector* a) {
  HVX_VectorPair p01 = Q6_W_vdeal_VVR(s1, s0, -1);
  HVX_VectorPair p23 = Q6_W_vdeal_VVR(s3, s2, -1);
  HVX_VectorPair br = Q6_W_vdeal_VVR(Q6_V_lo_W(p23), Q6_V_lo_W(p01), -1);
  HVX_VectorPair ga = Q6_W_vdeal_VVR(Q6_V_hi_W(p23), Q6_V_hi_W(p01), -1);
  *b = Q6_V_lo_W(br);
  *r = Q6_V_hi_W(br);
  *g = Q6_V_lo_W(ga);
  *a = Q6_V_hi_W(ga);
}

static __inline void DeinterleaveARGB128Full_HVX(const uint8_t* src,
                                                 HVX_Vector* b,
                                                 HVX_Vector* g,
                                                 HVX_Vector* r,
                                                 HVX_Vector* a) {
  DeinterleaveARGB128Vecs_HVX(vloadu(src), vloadu(src + 128), vloadu(src + 256),
                              vloadu(src + 384), b, g, r, a);
}

#ifdef HAS_ARGBCOLORTABLEROW_HVX
void ARGBColorTableRow_HVX(uint8_t* dst_argb,
                           const uint8_t* table_argb,
                           int width) {
  HVX_Vector tb0, tg0, tr0, ta0, tb1, tg1, tr1, ta1;
  DeinterleaveARGB128Full_HVX(table_argb, &tb0, &tg0, &tr0, &ta0);
  DeinterleaveARGB128Full_HVX(table_argb + 512, &tb1, &tg1, &tr1, &ta1);
  tb0 = Q6_Vb_vshuff_Vb(tb0);
  tb1 = Q6_Vb_vshuff_Vb(tb1);
  tg0 = Q6_Vb_vshuff_Vb(tg0);
  tg1 = Q6_Vb_vshuff_Vb(tg1);
  tr0 = Q6_Vb_vshuff_Vb(tr0);
  tr1 = Q6_Vb_vshuff_Vb(tr1);
  ta0 = Q6_Vb_vshuff_Vb(ta0);
  ta1 = Q6_Vb_vshuff_Vb(ta1);
  while (width >= 128) {
    HVX_Vector b, g, r, a;
    DeinterleaveARGB128Full_HVX(dst_argb, &b, &g, &r, &a);
    StoreARGBFull_HVX(dst_argb, Vlut256_HVX(b, tb0, tb1),
                      Vlut256_HVX(g, tg0, tg1), Vlut256_HVX(r, tr0, tr1),
                      Vlut256_HVX(a, ta0, ta1));
    dst_argb += 512;
    width -= 128;
  }
  if (width > 0) {
    HVX_Vector s0, s1, s2, s3, b, g, r, a;
    LoadV4Partial_HVX(dst_argb, width * 4, &s0, &s1, &s2, &s3);
    DeinterleaveARGB128Vecs_HVX(s0, s1, s2, s3, &b, &g, &r, &a);
    StoreARGB_HVX(dst_argb, Vlut256_HVX(b, tb0, tb1), Vlut256_HVX(g, tg0, tg1),
                  Vlut256_HVX(r, tr0, tr1), Vlut256_HVX(a, ta0, ta1), width);
  }
}
#endif  // HAS_ARGBCOLORTABLEROW_HVX

#ifdef HAS_RGBCOLORTABLEROW_HVX
void RGBColorTableRow_HVX(uint8_t* dst_argb,
                          const uint8_t* table_argb,
                          int width) {
  HVX_Vector tb0, tg0, tr0, ta0, tb1, tg1, tr1, ta1;
  DeinterleaveARGB128Full_HVX(table_argb, &tb0, &tg0, &tr0, &ta0);
  DeinterleaveARGB128Full_HVX(table_argb + 512, &tb1, &tg1, &tr1, &ta1);
  tb0 = Q6_Vb_vshuff_Vb(tb0);
  tb1 = Q6_Vb_vshuff_Vb(tb1);
  tg0 = Q6_Vb_vshuff_Vb(tg0);
  tg1 = Q6_Vb_vshuff_Vb(tg1);
  tr0 = Q6_Vb_vshuff_Vb(tr0);
  tr1 = Q6_Vb_vshuff_Vb(tr1);
  while (width >= 128) {
    HVX_Vector b, g, r, a;
    DeinterleaveARGB128Full_HVX(dst_argb, &b, &g, &r, &a);
    StoreARGBFull_HVX(dst_argb, Vlut256_HVX(b, tb0, tb1),
                      Vlut256_HVX(g, tg0, tg1), Vlut256_HVX(r, tr0, tr1), a);
    dst_argb += 512;
    width -= 128;
  }
  if (width > 0) {
    HVX_Vector s0, s1, s2, s3, b, g, r, a;
    LoadV4Partial_HVX(dst_argb, width * 4, &s0, &s1, &s2, &s3);
    DeinterleaveARGB128Vecs_HVX(s0, s1, s2, s3, &b, &g, &r, &a);
    StoreARGB_HVX(dst_argb, Vlut256_HVX(b, tb0, tb1), Vlut256_HVX(g, tg0, tg1),
                  Vlut256_HVX(r, tr0, tr1), a, width);
  }
}
#endif  // HAS_RGBCOLORTABLEROW_HVX

#ifdef HAS_ARGBLUMACOLORTABLEROW_HVX
void ARGBLumaColorTableRow_HVX(const uint8_t* src_argb,
                               uint8_t* dst_argb,
                               int width,
                               const uint8_t* luma,
                               const uint32_t lumacoeff) {
  uint32_t coeff = lumacoeff & 0x00ffffffu;
  HVX_Vector m7f00 = Q6_V_vsplat_R(0x7f00);
  uint32_t loff[32] __attribute__((aligned(128)));
  uint8_t sbuf[128] __attribute__((aligned(128)));
  uint8_t dbuf[128] __attribute__((aligned(128)));
  for (int x = 0; x < width; x += 32) {
    HVX_Vector s = vloadu(src_argb);
    HVX_Vector l = Q6_V_vand_VV(Q6_Vuw_vrmpy_VubRub(s, coeff), m7f00);
    vstoreu(loff, l);
    vstoreu(sbuf, s);
    for (int i = 0; i < 32; ++i) {
      const uint8_t* row_luma = luma + loff[i];
      dbuf[i * 4 + 0] = row_luma[sbuf[i * 4 + 0]];
      dbuf[i * 4 + 1] = row_luma[sbuf[i * 4 + 1]];
      dbuf[i * 4 + 2] = row_luma[sbuf[i * 4 + 2]];
      dbuf[i * 4 + 3] = sbuf[i * 4 + 3];
    }
    vstoreu(dst_argb, vloada(dbuf));
    src_argb += 128;
    dst_argb += 128;
  }
}
#endif  // HAS_ARGBLUMACOLORTABLEROW_HVX

#ifdef HAS_ARGBQUANTIZEROW_HVX
void ARGBQuantizeRow_HVX(uint8_t* dst_argb,
                         int scale,
                         int interval_size,
                         int interval_offset,
                         int width) {
  HVX_Vector v_sc = Q6_V_vsplat_R(scale);
  HVX_Vector v_isz = Q6_V_vsplat_R(interval_size);
  HVX_Vector v_ioff = Q6_V_vsplat_R(interval_offset);
  HVX_Vector m_rgb = Q6_V_vsplat_R(0x00ffffff);
  HVX_Vector m_a = Q6_V_vsplat_R((int32_t)0xff000000u);
  for (int x = 0; x < width; x += 32) {
    HVX_Vector s = vloadu(dst_argb);
    HVX_VectorPair h = Q6_Wuh_vunpack_Vub(s);
    HVX_VectorPair w01 = Q6_Wuw_vunpack_Vuh(Q6_V_lo_W(h));
    HVX_VectorPair w23 = Q6_Wuw_vunpack_Vuh(Q6_V_hi_W(h));
    HVX_Vector q0 = Q6_Vw_vadd_VwVw(
        Q6_Vw_vmpyie_VwVuh(
            Q6_Vw_vasr_VwR(Q6_Vw_vmpyie_VwVuh(v_sc, Q6_V_lo_W(w01)), 16),
            v_isz),
        v_ioff);
    HVX_Vector q1 = Q6_Vw_vadd_VwVw(
        Q6_Vw_vmpyie_VwVuh(
            Q6_Vw_vasr_VwR(Q6_Vw_vmpyie_VwVuh(v_sc, Q6_V_hi_W(w01)), 16),
            v_isz),
        v_ioff);
    HVX_Vector q2 = Q6_Vw_vadd_VwVw(
        Q6_Vw_vmpyie_VwVuh(
            Q6_Vw_vasr_VwR(Q6_Vw_vmpyie_VwVuh(v_sc, Q6_V_lo_W(w23)), 16),
            v_isz),
        v_ioff);
    HVX_Vector q3 = Q6_Vw_vadd_VwVw(
        Q6_Vw_vmpyie_VwVuh(
            Q6_Vw_vasr_VwR(Q6_Vw_vmpyie_VwVuh(v_sc, Q6_V_hi_W(w23)), 16),
            v_isz),
        v_ioff);
    HVX_Vector out =
        Q6_Vb_vpacke_VhVh(Q6_Vh_vpacke_VwVw(q3, q2), Q6_Vh_vpacke_VwVw(q1, q0));
    out = Q6_V_vor_VV(Q6_V_vand_VV(out, m_rgb), Q6_V_vand_VV(s, m_a));
    vstoreu(dst_argb, out);
    dst_argb += 128;
  }
}
#endif  // HAS_ARGBQUANTIZEROW_HVX

#ifdef HAS_ARGBSHADEROW_HVX
void ARGBShadeRow_HVX(const uint8_t* src_argb,
                      uint8_t* dst_argb,
                      int width,
                      uint32_t value) {
  HVX_Vector v_val = Q6_V_vsplat_R((int32_t)value);
  HVX_VectorPair vh = Q6_Wuh_vunpack_Vub(v_val);
  HVX_VectorPair vw01 = Q6_Wuw_vunpack_Vuh(Q6_V_lo_W(vh));
  HVX_Vector v_rs =
      Q6_V_vor_VV(Q6_V_lo_W(vw01), Q6_Vw_vasl_VwR(Q6_V_lo_W(vw01), 8));
  for (int x = 0; x < width; x += 32) {
    HVX_Vector s = vloadu(src_argb);
    HVX_VectorPair h = Q6_Wuh_vunpack_Vub(s);
    HVX_VectorPair w01 = Q6_Wuw_vunpack_Vuh(Q6_V_lo_W(h));
    HVX_VectorPair w23 = Q6_Wuw_vunpack_Vuh(Q6_V_hi_W(h));
    HVX_Vector x0 =
        Q6_V_vor_VV(Q6_V_lo_W(w01), Q6_Vw_vasl_VwR(Q6_V_lo_W(w01), 8));
    HVX_Vector x1 =
        Q6_V_vor_VV(Q6_V_hi_W(w01), Q6_Vw_vasl_VwR(Q6_V_hi_W(w01), 8));
    HVX_Vector x2 =
        Q6_V_vor_VV(Q6_V_lo_W(w23), Q6_Vw_vasl_VwR(Q6_V_lo_W(w23), 8));
    HVX_Vector x3 =
        Q6_V_vor_VV(Q6_V_hi_W(w23), Q6_Vw_vasl_VwR(Q6_V_hi_W(w23), 8));
    HVX_Vector o0 = Q6_Vuw_vlsr_VuwR(Q6_Vw_vmpyie_VwVuh(x0, v_rs), 24);
    HVX_Vector o1 = Q6_Vuw_vlsr_VuwR(Q6_Vw_vmpyie_VwVuh(x1, v_rs), 24);
    HVX_Vector o2 = Q6_Vuw_vlsr_VuwR(Q6_Vw_vmpyie_VwVuh(x2, v_rs), 24);
    HVX_Vector o3 = Q6_Vuw_vlsr_VuwR(Q6_Vw_vmpyie_VwVuh(x3, v_rs), 24);
    HVX_Vector out =
        Q6_Vb_vpacke_VhVh(Q6_Vh_vpacke_VwVw(o3, o2), Q6_Vh_vpacke_VwVw(o1, o0));
    vstoreu(dst_argb, out);
    src_argb += 128;
    dst_argb += 128;
  }
}
#endif  // HAS_ARGBSHADEROW_HVX

#ifdef HAS_COMPUTECUMULATIVESUMROW_HVX
void ComputeCumulativeSumRow_HVX(const uint8_t* row,
                                 int32_t* cumsum,
                                 const int32_t* previous_cumsum,
                                 int width) {
  HVX_Vector vzero = Q6_V_vzero();
  HVX_Vector v_carry = vzero;
  uint8_t rbuf[128] __attribute__((aligned(128))) = {0};
  while (width >= 8) {
    memcpy(rbuf, row, 32);
    HVX_Vector v16 = Q6_V_lo_W(Q6_Wuh_vunpack_Vub(vloada(rbuf)));
    HVX_Vector p = Q6_V_lo_W(Q6_Wuw_vunpack_Vuh(v16));
    // Inclusive prefix sum across 8 16-byte ARGB pixels.
    p = Q6_Vw_vadd_VwVw(p, Q6_V_vlalign_VVR(p, vzero, 16));
    p = Q6_Vw_vadd_VwVw(p, Q6_V_vlalign_VVR(p, vzero, 32));
    p = Q6_Vw_vadd_VwVw(p, Q6_V_vlalign_VVR(p, vzero, 64));
    p = Q6_Vw_vadd_VwVw(p, v_carry);
    vstoreu(cumsum, Q6_Vw_vadd_VwVw(p, vloadu(previous_cumsum)));
    // Broadcast last pixel sum (bytes 112..127) across all 8 lanes.
    HVX_Vector c = Q6_V_valign_VVR(vzero, p, 112);
    c = Q6_V_vor_VV(c, Q6_V_vlalign_VVR(c, vzero, 16));
    c = Q6_V_vor_VV(c, Q6_V_vlalign_VVR(c, vzero, 32));
    v_carry = Q6_V_vor_VV(c, Q6_V_vlalign_VVR(c, vzero, 64));
    row += 32;
    cumsum += 32;
    previous_cumsum += 32;
    width -= 8;
  }
  if (width > 0) {
    HVX_Vector v8 = vloadu_partial_zero(row, width * 4);
    HVX_Vector v16 = Q6_V_lo_W(Q6_Wuh_vunpack_Vub(v8));
    HVX_Vector p = Q6_V_lo_W(Q6_Wuw_vunpack_Vuh(v16));
    p = Q6_Vw_vadd_VwVw(p, Q6_V_vlalign_VVR(p, vzero, 16));
    p = Q6_Vw_vadd_VwVw(p, Q6_V_vlalign_VVR(p, vzero, 32));
    p = Q6_Vw_vadd_VwVw(p, Q6_V_vlalign_VVR(p, vzero, 64));
    p = Q6_Vw_vadd_VwVw(p, v_carry);
    HVX_Vector prev = vloadu_partial_zero(previous_cumsum, width * 16);
    vstoreu_partial(cumsum, Q6_Vw_vadd_VwVw(p, prev), width * 16);
  }
}
#endif  // HAS_COMPUTECUMULATIVESUMROW_HVX

static __inline HVX_Vector SobelGradVec_HVX(HVX_Vector a0,
                                            HVX_Vector a1,
                                            HVX_Vector a2,
                                            HVX_Vector b0,
                                            HVX_Vector b1,
                                            HVX_Vector b2) {
  HVX_VectorPair l0 = Q6_Wuh_vunpack_Vub(a0);
  HVX_VectorPair l1 = Q6_Wuh_vunpack_Vub(a1);
  HVX_VectorPair l2 = Q6_Wuh_vunpack_Vub(a2);
  HVX_VectorPair r0 = Q6_Wuh_vunpack_Vub(b0);
  HVX_VectorPair r1 = Q6_Wuh_vunpack_Vub(b1);
  HVX_VectorPair r2 = Q6_Wuh_vunpack_Vub(b2);
  HVX_Vector a_lo =
      Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(Q6_V_lo_W(l0), Q6_V_lo_W(l2)),
                      Q6_Vh_vadd_VhVh(Q6_V_lo_W(l1), Q6_V_lo_W(l1)));
  HVX_Vector a_hi =
      Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(Q6_V_hi_W(l0), Q6_V_hi_W(l2)),
                      Q6_Vh_vadd_VhVh(Q6_V_hi_W(l1), Q6_V_hi_W(l1)));
  HVX_Vector b_lo =
      Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(Q6_V_lo_W(r0), Q6_V_lo_W(r2)),
                      Q6_Vh_vadd_VhVh(Q6_V_lo_W(r1), Q6_V_lo_W(r1)));
  HVX_Vector b_hi =
      Q6_Vh_vadd_VhVh(Q6_Vh_vadd_VhVh(Q6_V_hi_W(r0), Q6_V_hi_W(r2)),
                      Q6_Vh_vadd_VhVh(Q6_V_hi_W(r1), Q6_V_hi_W(r1)));
  HVX_Vector d_lo = Q6_Vh_vabs_Vh(Q6_Vh_vsub_VhVh(a_lo, b_lo));
  HVX_Vector d_hi = Q6_Vh_vabs_Vh(Q6_Vh_vsub_VhVh(a_hi, b_hi));
  return Q6_Vub_vpack_VhVh_sat(d_hi, d_lo);
}

#ifdef HAS_SOBELXROW_HVX
void SobelXRow_HVX(const uint8_t* src_y0,
                   const uint8_t* src_y1,
                   const uint8_t* src_y2,
                   uint8_t* dst_sobelx,
                   int width) {
  while (width >= 128) {
    HVX_Vector out = SobelGradVec_HVX(vloadu(src_y0), vloadu(src_y1),
                                      vloadu(src_y2), vloadu(src_y0 + 2),
                                      vloadu(src_y1 + 2), vloadu(src_y2 + 2));
    vstoreu(dst_sobelx, out);
    src_y0 += 128;
    src_y1 += 128;
    src_y2 += 128;
    dst_sobelx += 128;
    width -= 128;
  }
  if (width > 0) {
    HVX_Vector out = SobelGradVec_HVX(vloadu_partial_zero(src_y0, width),
                                      vloadu_partial_zero(src_y1, width),
                                      vloadu_partial_zero(src_y2, width),
                                      vloadu_partial_zero(src_y0 + 2, width),
                                      vloadu_partial_zero(src_y1 + 2, width),
                                      vloadu_partial_zero(src_y2 + 2, width));
    vstoreu_partial(dst_sobelx, out, width);
  }
}
#endif  // HAS_SOBELXROW_HVX

#ifdef HAS_SOBELYROW_HVX
void SobelYRow_HVX(const uint8_t* src_y0,
                   const uint8_t* src_y1,
                   uint8_t* dst_sobely,
                   int width) {
  while (width >= 128) {
    HVX_Vector out = SobelGradVec_HVX(vloadu(src_y0), vloadu(src_y0 + 1),
                                      vloadu(src_y0 + 2), vloadu(src_y1),
                                      vloadu(src_y1 + 1), vloadu(src_y1 + 2));
    vstoreu(dst_sobely, out);
    src_y0 += 128;
    src_y1 += 128;
    dst_sobely += 128;
    width -= 128;
  }
  if (width > 0) {
    HVX_Vector out = SobelGradVec_HVX(vloadu_partial_zero(src_y0, width),
                                      vloadu_partial_zero(src_y0 + 1, width),
                                      vloadu_partial_zero(src_y0 + 2, width),
                                      vloadu_partial_zero(src_y1, width),
                                      vloadu_partial_zero(src_y1 + 1, width),
                                      vloadu_partial_zero(src_y1 + 2, width));
    vstoreu_partial(dst_sobely, out, width);
  }
}
#endif  // HAS_SOBELYROW_HVX

#ifdef HAS_SOBELROW_HVX
void SobelRow_HVX(const uint8_t* src_sobelx,
                  const uint8_t* src_sobely,
                  uint8_t* dst_argb,
                  int width) {
  HVX_Vector v_ff = Q6_Vb_vsplat_R(0xff);
  while (width >= 128) {
    HVX_Vector g =
        Q6_Vub_vadd_VubVub_sat(vloadu(src_sobelx), vloadu(src_sobely));
    StoreARGBFull_HVX(dst_argb, g, g, g, v_ff);
    src_sobelx += 128;
    src_sobely += 128;
    dst_argb += 512;
    width -= 128;
  }
  if (width > 0) {
    HVX_Vector sx = vloadu_partial_zero(src_sobelx, width);
    HVX_Vector sy = vloadu_partial_zero(src_sobely, width);
    HVX_Vector g = Q6_Vub_vadd_VubVub_sat(sx, sy);
    StoreARGB_HVX(dst_argb, g, g, g, v_ff, width);
  }
}
#endif  // HAS_SOBELROW_HVX

#ifdef HAS_SOBELTOPLANEROW_HVX
void SobelToPlaneRow_HVX(const uint8_t* src_sobelx,
                         const uint8_t* src_sobely,
                         uint8_t* dst_y,
                         int width) {
  for (int x = 0; x < width; x += 128) {
    vstoreu(dst_y,
            Q6_Vub_vadd_VubVub_sat(vloadu(src_sobelx), vloadu(src_sobely)));
    src_sobelx += 128;
    src_sobely += 128;
    dst_y += 128;
  }
}
#endif  // HAS_SOBELTOPLANEROW_HVX

#ifdef HAS_SOBELXYROW_HVX
void SobelXYRow_HVX(const uint8_t* src_sobelx,
                    const uint8_t* src_sobely,
                    uint8_t* dst_argb,
                    int width) {
  HVX_Vector v_ff = Q6_Vb_vsplat_R(0xff);
  while (width >= 128) {
    HVX_Vector sx = vloadu(src_sobelx);
    HVX_Vector sy = vloadu(src_sobely);
    HVX_Vector g = Q6_Vub_vadd_VubVub_sat(sx, sy);
    StoreARGBFull_HVX(dst_argb, sy, g, sx, v_ff);
    src_sobelx += 128;
    src_sobely += 128;
    dst_argb += 512;
    width -= 128;
  }
  if (width > 0) {
    HVX_Vector sx = vloadu_partial_zero(src_sobelx, width);
    HVX_Vector sy = vloadu_partial_zero(src_sobely, width);
    HVX_Vector g = Q6_Vub_vadd_VubVub_sat(sx, sy);
    StoreARGB_HVX(dst_argb, sy, g, sx, v_ff, width);
  }
}
#endif  // HAS_SOBELXYROW_HVX

static __inline HVX_Vector Gauss5xU32_HVX(HVX_Vector v0,
                                          HVX_Vector v1,
                                          HVX_Vector v2,
                                          HVX_Vector v3,
                                          HVX_Vector v4) {
  HVX_Vector acc = Q6_Vw_vadd_VwVw(v0, v4);
  acc = Q6_Vw_vadd_VwVw(acc, Q6_Vw_vasl_VwR(Q6_Vw_vadd_VwVw(v1, v3), 2));
  return Q6_Vw_vadd_VwVw(
      acc, Q6_Vw_vadd_VwVw(Q6_Vw_vasl_VwR(v2, 2), Q6_Vw_vasl_VwR(v2, 1)));
}

#ifdef HAS_GAUSSROW_HVX
void GaussRow_HVX(const uint32_t* src, uint16_t* dst, int width) {
  HVX_Vector v128 = Q6_V_vsplat_R(128);
  HVX_Vector vzero = Q6_V_vzero();
  uint16_t obuf[64] __attribute__((aligned(128)));
  while (width >= 32) {
    HVX_Vector acc =
        Gauss5xU32_HVX(vloadu(src + 0), vloadu(src + 1), vloadu(src + 2),
                       vloadu(src + 3), vloadu(src + 4));
    acc = Q6_Vuw_vlsr_VuwR(Q6_Vw_vadd_VwVw(acc, v128), 8);
    vstoreu(obuf, Q6_Vh_vpacke_VwVw(vzero, acc));
    memcpy(dst, obuf, 64);
    src += 32;
    dst += 32;
    width -= 32;
  }
  if (width > 0) {
    int bytes = width * 4;
    HVX_Vector acc = Gauss5xU32_HVX(vloadu_partial_zero(src + 0, bytes),
                                    vloadu_partial_zero(src + 1, bytes),
                                    vloadu_partial_zero(src + 2, bytes),
                                    vloadu_partial_zero(src + 3, bytes),
                                    vloadu_partial_zero(src + 4, bytes));
    acc = Q6_Vuw_vlsr_VuwR(Q6_Vw_vadd_VwVw(acc, v128), 8);
    vstoreu_partial(dst, Q6_Vh_vpacke_VwVw(vzero, acc), width * 2);
  }
}
#endif  // HAS_GAUSSROW_HVX

#ifdef HAS_GAUSSCOL_HVX
void GaussCol_HVX(const uint16_t* src0,
                  const uint16_t* src1,
                  const uint16_t* src2,
                  const uint16_t* src3,
                  const uint16_t* src4,
                  uint32_t* dst,
                  int width) {
  while (width >= 64) {
    HVX_VectorPair p0 = Q6_Wuw_vunpack_Vuh(vloadu(src0));
    HVX_VectorPair p1 = Q6_Wuw_vunpack_Vuh(vloadu(src1));
    HVX_VectorPair p2 = Q6_Wuw_vunpack_Vuh(vloadu(src2));
    HVX_VectorPair p3 = Q6_Wuw_vunpack_Vuh(vloadu(src3));
    HVX_VectorPair p4 = Q6_Wuw_vunpack_Vuh(vloadu(src4));
    HVX_Vector lo = Gauss5xU32_HVX(Q6_V_lo_W(p0), Q6_V_lo_W(p1), Q6_V_lo_W(p2),
                                   Q6_V_lo_W(p3), Q6_V_lo_W(p4));
    HVX_Vector hi = Gauss5xU32_HVX(Q6_V_hi_W(p0), Q6_V_hi_W(p1), Q6_V_hi_W(p2),
                                   Q6_V_hi_W(p3), Q6_V_hi_W(p4));
    vstoreu(dst, lo);
    vstoreu(dst + 32, hi);
    src0 += 64;
    src1 += 64;
    src2 += 64;
    src3 += 64;
    src4 += 64;
    dst += 64;
    width -= 64;
  }
  if (width > 0) {
    int sbytes = width * 2;
    HVX_VectorPair p0 = Q6_Wuw_vunpack_Vuh(vloadu_partial_zero(src0, sbytes));
    HVX_VectorPair p1 = Q6_Wuw_vunpack_Vuh(vloadu_partial_zero(src1, sbytes));
    HVX_VectorPair p2 = Q6_Wuw_vunpack_Vuh(vloadu_partial_zero(src2, sbytes));
    HVX_VectorPair p3 = Q6_Wuw_vunpack_Vuh(vloadu_partial_zero(src3, sbytes));
    HVX_VectorPair p4 = Q6_Wuw_vunpack_Vuh(vloadu_partial_zero(src4, sbytes));
    HVX_Vector lo = Gauss5xU32_HVX(Q6_V_lo_W(p0), Q6_V_lo_W(p1), Q6_V_lo_W(p2),
                                   Q6_V_lo_W(p3), Q6_V_lo_W(p4));
    HVX_Vector hi = Gauss5xU32_HVX(Q6_V_hi_W(p0), Q6_V_hi_W(p1), Q6_V_hi_W(p2),
                                   Q6_V_hi_W(p3), Q6_V_hi_W(p4));
    int dbytes = width * 4;
    vstoreu_partial(dst, lo, dbytes > 128 ? 128 : dbytes);
    if (dbytes > 128) {
      vstoreu_partial((uint8_t*)dst + 128, hi, dbytes - 128);
    }
  }
}
#endif  // HAS_GAUSSCOL_HVX

#if defined(__HVX_ARCH__) && (__HVX_ARCH__ >= 68)
static __inline HVX_Vector hvx_splat_f32(float f) {
  uint32_t bits;
  memcpy(&bits, &f, sizeof(bits));
  return Q6_V_vsplat_R((int32_t)bits);
}

#if __HVX_ARCH__ >= 81 && defined(Q6_Vsf_vadd_VsfVsf) && \
    defined(Q6_Vsf_vmpy_VsfVsf)
#define LIBYUV_HVX_NATIVE_F32 1
#endif

static __inline HVX_Vector hvx_f32_add(HVX_Vector a, HVX_Vector b) {
#ifdef LIBYUV_HVX_NATIVE_F32
  return Q6_Vsf_vadd_VsfVsf(a, b);
#else
  return Q6_Vsf_equals_Vqf32(Q6_Vqf32_vadd_VsfVsf(a, b));
#endif
}

static __inline HVX_Vector hvx_f32_mul(HVX_Vector a, HVX_Vector b) {
#ifdef LIBYUV_HVX_NATIVE_F32
  return Q6_Vsf_vmpy_VsfVsf(a, b);
#else
  return Q6_Vsf_equals_Vqf32(Q6_Vqf32_vmpy_VsfVsf(a, b));
#endif
}

static __inline HVX_Vector hvx_u32_to_f32(HVX_Vector u) {
#if __HVX_ARCH__ >= 73
  // Q6_Vsf_equals_Vw is signed int32->float; for u >= 2^31, convert
  // (u >> 1) | (u & 1) and add 1 to the float exponent for exact IEEE-754
  // round-to-nearest-even without double rounding.
  HVX_Vector vzero = Q6_V_vzero();
  HVX_VectorPred is_hi = Q6_Q_vcmp_gt_VwVw(vzero, u);
  HVX_Vector f_lo = Q6_Vsf_equals_Vw(u);
  HVX_Vector u_half =
      Q6_V_vor_VV(Q6_Vuw_vlsr_VuwR(u, 1), Q6_V_vand_VV(u, Q6_V_vsplat_R(1)));
  HVX_Vector f_hi =
      Q6_Vw_vadd_VwVw(Q6_Vsf_equals_Vw(u_half), Q6_V_vsplat_R(1 << 23));
  return Q6_V_vmux_QVV(is_hi, f_hi, f_lo);
#else
  HVX_Vector vzero = Q6_V_vzero();
  HVX_Vector v_clz = Q6_Vuw_vcl0_Vuw(u);
  HVX_Vector v_half = Q6_Vuw_vlsr_VuwR(Q6_Vw_vasl_VwVw(u, v_clz), 1);
  HVX_Vector v_lsb =
      Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(v_half, 7), Q6_V_vsplat_R(1));
  HVX_Vector v_mant = Q6_Vuw_vlsr_VuwR(
      Q6_Vw_vadd_VwVw(v_half, Q6_Vw_vadd_VwVw(Q6_V_vsplat_R(0x3f), v_lsb)), 7);
  HVX_Vector v_exp =
      Q6_Vw_vasl_VwR(Q6_Vw_vsub_VwVw(Q6_V_vsplat_R(157), v_clz), 23);
  return Q6_V_vmux_QVV(Q6_Q_vcmp_eq_VwVw(u, vzero), vzero,
                       Q6_Vw_vadd_VwVw(v_exp, v_mant));
#endif
}

static __inline HVX_Vector hvx_f32_to_u8_clamp(HVX_Vector f) {
  HVX_Vector vzero = Q6_V_vzero();
  HVX_Vector v255 = Q6_V_vsplat_R(255);
#if __HVX_ARCH__ >= 73
  HVX_Vector i = Q6_Vw_equals_Vsf(f);
  return Q6_Vw_vmin_VwVw(Q6_Vw_vmax_VwVw(i, vzero), v255);
#else
  HVX_VectorPred is_neg = Q6_Q_vcmp_gt_VwVw(vzero, f);
  HVX_Vector e = Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(f, 23), Q6_V_vsplat_R(0xff));
  HVX_Vector frac = Q6_V_vand_VV(f, Q6_V_vsplat_R(0x007fffff));
  HVX_Vector m = Q6_V_vor_VV(frac, Q6_V_vsplat_R(0x00800000));
  HVX_Vector shift = Q6_Vw_vsub_VwVw(Q6_V_vsplat_R(150), e);
  HVX_Vector val = Q6_Vw_vlsr_VwVw(m, shift);
  HVX_VectorPred lt1 = Q6_Q_vcmp_gt_VwVw(Q6_V_vsplat_R(127), e);
  HVX_VectorPred ge256 = Q6_Q_vcmp_gt_VwVw(e, Q6_V_vsplat_R(134));
  HVX_VectorPred is_nan = Q6_Q_and_QQ(
      Q6_Q_vcmp_eq_VwVw(e, v255), Q6_Q_not_Q(Q6_Q_vcmp_eq_VwVw(frac, vzero)));
  val = Q6_V_vmux_QVV(ge256, v255, val);
  val = Q6_V_vmux_QVV(Q6_Q_or_QQ(Q6_Q_or_QQ(is_neg, lt1), is_nan), vzero, val);
  return val;
#endif
}

#ifdef HAS_CUMULATIVESUMTOAVERAGEROW_HVX
void CumulativeSumToAverageRow_HVX(const int32_t* tl,
                                   const int32_t* bl,
                                   int w,
                                   int area,
                                   uint8_t* dst,
                                   int count) {
  HVX_Vector v_ooa = hvx_splat_f32(1.0f / (float)area);
  HVX_Vector vzero = Q6_V_vzero();
  uint8_t obuf[128] __attribute__((aligned(128)));
  while (count >= 8) {
    HVX_Vector sum =
        Q6_Vw_vsub_VwVw(Q6_Vw_vadd_VwVw(vloadu(bl + w), vloadu(tl)),
                        Q6_Vw_vadd_VwVw(vloadu(bl), vloadu(tl + w)));
    HVX_Vector avg =
        hvx_f32_to_u8_clamp(hvx_f32_mul(hvx_u32_to_f32(sum), v_ooa));
    HVX_Vector out = Q6_Vb_vpacke_VhVh(vzero, Q6_Vh_vpacke_VwVw(vzero, avg));
    vstoreu(obuf, out);
    memcpy(dst, obuf, 32);
    tl += 32;
    bl += 32;
    dst += 32;
    count -= 8;
  }
  if (count > 0) {
    int bytes = count * 16;
    HVX_Vector v_tl0 = vloadu_partial_zero(tl, bytes);
    HVX_Vector v_tl1 = vloadu_partial_zero(tl + w, bytes);
    HVX_Vector v_bl0 = vloadu_partial_zero(bl, bytes);
    HVX_Vector v_bl1 = vloadu_partial_zero(bl + w, bytes);
    HVX_Vector sum = Q6_Vw_vsub_VwVw(Q6_Vw_vadd_VwVw(v_bl1, v_tl0),
                                     Q6_Vw_vadd_VwVw(v_bl0, v_tl1));
    HVX_Vector avg =
        hvx_f32_to_u8_clamp(hvx_f32_mul(hvx_u32_to_f32(sum), v_ooa));
    HVX_Vector out = Q6_Vb_vpacke_VhVh(vzero, Q6_Vh_vpacke_VwVw(vzero, avg));
    vstoreu_partial(dst, out, count * 4);
  }
}
#endif  // HAS_CUMULATIVESUMTOAVERAGEROW_HVX

#ifdef HAS_ARGBPOLYNOMIALROW_HVX
void ARGBPolynomialRow_HVX(const uint8_t* src_argb,
                           uint8_t* dst_argb,
                           const float* poly,
                           int width) {
  HVX_Vector c0_b = hvx_splat_f32(poly[0]), c1_b = hvx_splat_f32(poly[4]),
             c2_b = hvx_splat_f32(poly[8]), c3_b = hvx_splat_f32(poly[12]);
  HVX_Vector c0_g = hvx_splat_f32(poly[1]), c1_g = hvx_splat_f32(poly[5]),
             c2_g = hvx_splat_f32(poly[9]), c3_g = hvx_splat_f32(poly[13]);
  HVX_Vector c0_r = hvx_splat_f32(poly[2]), c1_r = hvx_splat_f32(poly[6]),
             c2_r = hvx_splat_f32(poly[10]), c3_r = hvx_splat_f32(poly[14]);
  HVX_Vector c0_a = hvx_splat_f32(poly[3]), c1_a = hvx_splat_f32(poly[7]),
             c2_a = hvx_splat_f32(poly[11]), c3_a = hvx_splat_f32(poly[15]);
  HVX_Vector mff = Q6_V_vsplat_R(0xff);
  for (int x = 0; x < width; x += 32) {
    HVX_Vector s = vloadu(src_argb);
    HVX_Vector fb = hvx_u32_to_f32(Q6_V_vand_VV(s, mff));
    HVX_Vector fb2 = hvx_f32_mul(fb, fb);
    HVX_Vector fb3 = hvx_f32_mul(fb2, fb);
    HVX_Vector db =
        hvx_f32_add(hvx_f32_add(hvx_f32_add(c0_b, hvx_f32_mul(c1_b, fb)),
                                hvx_f32_mul(c2_b, fb2)),
                    hvx_f32_mul(c3_b, fb3));
    HVX_Vector ob = hvx_f32_to_u8_clamp(db);

    HVX_Vector fg = hvx_u32_to_f32(Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(s, 8), mff));
    HVX_Vector fg2 = hvx_f32_mul(fg, fg);
    HVX_Vector fg3 = hvx_f32_mul(fg2, fg);
    HVX_Vector dg =
        hvx_f32_add(hvx_f32_add(hvx_f32_add(c0_g, hvx_f32_mul(c1_g, fg)),
                                hvx_f32_mul(c2_g, fg2)),
                    hvx_f32_mul(c3_g, fg3));
    HVX_Vector og = hvx_f32_to_u8_clamp(dg);

    HVX_Vector fr = hvx_u32_to_f32(Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(s, 16), mff));
    HVX_Vector fr2 = hvx_f32_mul(fr, fr);
    HVX_Vector fr3 = hvx_f32_mul(fr2, fr);
    HVX_Vector dr =
        hvx_f32_add(hvx_f32_add(hvx_f32_add(c0_r, hvx_f32_mul(c1_r, fr)),
                                hvx_f32_mul(c2_r, fr2)),
                    hvx_f32_mul(c3_r, fr3));
    HVX_Vector or_ch = hvx_f32_to_u8_clamp(dr);

    HVX_Vector fa = hvx_u32_to_f32(Q6_Vuw_vlsr_VuwR(s, 24));
    HVX_Vector fa2 = hvx_f32_mul(fa, fa);
    HVX_Vector fa3 = hvx_f32_mul(fa2, fa);
    HVX_Vector da =
        hvx_f32_add(hvx_f32_add(hvx_f32_add(c0_a, hvx_f32_mul(c1_a, fa)),
                                hvx_f32_mul(c2_a, fa2)),
                    hvx_f32_mul(c3_a, fa3));
    HVX_Vector oa = hvx_f32_to_u8_clamp(da);

    HVX_Vector out = Q6_V_vor_VV(
        Q6_V_vor_VV(ob, Q6_Vw_vasl_VwR(og, 8)),
        Q6_V_vor_VV(Q6_Vw_vasl_VwR(or_ch, 16), Q6_Vw_vasl_VwR(oa, 24)));
    vstoreu(dst_argb, out);
    src_argb += 128;
    dst_argb += 128;
  }
}
#endif  // HAS_ARGBPOLYNOMIALROW_HVX

#if defined(HAS_GAUSSROW_F32_HVX) || defined(HAS_GAUSSCOL_F32_HVX)
#ifndef LIBYUV_HVX_NATIVE_F32
// Exact IEEE-754 float32 scale by 2^exp_delta for normal finite floats,
// avoiding pre-v81 qf32 Von Neumann rounding bias (implicit LSB = 1).
static __inline HVX_Vector hvx_f32_scale_pow2(HVX_Vector v, int exp_delta) {
  HVX_Vector vzero = Q6_V_vzero();
  HVX_Vector vsign_mask = Q6_V_vsplat_R((int)0x80000000u);
  HVX_Vector exp = Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(v, 23), Q6_V_vsplat_R(0xff));
  HVX_Vector new_exp = Q6_Vw_vadd_VwVw(exp, Q6_V_vsplat_R(exp_delta));
  HVX_VectorPred is_zero = Q6_Q_vcmp_eq_VwVw(exp, vzero);
  HVX_VectorPred is_inf = Q6_Q_vcmp_eq_VwVw(exp, Q6_V_vsplat_R(255));
  HVX_VectorPred underflow = Q6_Q_vcmp_gt_VwVw(Q6_V_vsplat_R(1), new_exp);
  HVX_VectorPred overflow = Q6_Q_vcmp_gt_VwVw(new_exp, Q6_V_vsplat_R(254));
  HVX_Vector sign = Q6_V_vand_VV(v, vsign_mask);
  HVX_Vector scaled = Q6_Vw_vadd_VwVw(v, Q6_V_vsplat_R(exp_delta << 23));
  HVX_Vector res = Q6_V_vmux_QVV(
      overflow, Q6_V_vor_VV(sign, Q6_V_vsplat_R(0x7f800000)), scaled);
  res = Q6_V_vmux_QVV(Q6_Q_or_QQ(is_zero, underflow), sign, res);
  return Q6_V_vmux_QVV(is_inf, v, res);
}

// Exact IEEE-754 float32 addition (round-to-nearest-even, FTZ subnormals),
// avoiding pre-v81 qf32 23-bit mantissa + Von Neumann implicit-1 rounding.
static __attribute__((noinline)) HVX_Vector hvx_f32_add_exact(HVX_Vector a,
                                                              HVX_Vector b) {
  HVX_Vector vzero = Q6_V_vzero();
  HVX_Vector vone = Q6_V_vsplat_R(1);
  HVX_Vector vsign_mask = Q6_V_vsplat_R((int)0x80000000u);
  HVX_Vector vabs_mask = Q6_V_vsplat_R(0x7fffffff);
  HVX_Vector vabs_a = Q6_V_vand_VV(a, vabs_mask);
  HVX_Vector vabs_b = Q6_V_vand_VV(b, vabs_mask);
  HVX_VectorPred swap = Q6_Q_vcmp_gt_VuwVuw(vabs_b, vabs_a);
  HVX_Vector big = Q6_V_vmux_QVV(swap, b, a);
  HVX_Vector sml = Q6_V_vmux_QVV(swap, a, b);
  HVX_Vector sign_big = Q6_V_vand_VV(big, vsign_mask);
  HVX_VectorPred sub = Q6_Q_vcmp_gt_VwVw(vzero, Q6_V_vxor_VV(a, b));

  HVX_Vector exp_b =
      Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(big, 23), Q6_V_vsplat_R(0xff));
  HVX_Vector exp_s =
      Q6_V_vand_VV(Q6_Vuw_vlsr_VuwR(sml, 23), Q6_V_vsplat_R(0xff));
  HVX_Vector vmant_mask = Q6_V_vsplat_R(0x007fffff);
  HVX_Vector vimp = Q6_V_vsplat_R(0x00800000);
  HVX_Vector m_b =
      Q6_Vw_vasl_VwR(Q6_V_vor_VV(Q6_V_vand_VV(big, vmant_mask), vimp), 3);
  HVX_Vector m_s =
      Q6_Vw_vasl_VwR(Q6_V_vor_VV(Q6_V_vand_VV(sml, vmant_mask), vimp), 3);
  HVX_VectorPred b_zero = Q6_Q_vcmp_eq_VwVw(exp_b, vzero);
  HVX_VectorPred s_zero = Q6_Q_vcmp_eq_VwVw(exp_s, vzero);
  m_b = Q6_V_vmux_QVV(b_zero, vzero, m_b);
  m_s = Q6_V_vmux_QVV(s_zero, vzero, m_s);

  HVX_Vector diff = Q6_Vw_vsub_VwVw(exp_b, exp_s);
  HVX_Vector shifted = Q6_Vw_vlsr_VwVw(m_s, diff);
  HVX_VectorPred lost =
      Q6_Q_not_Q(Q6_Q_vcmp_eq_VwVw(Q6_Vw_vasl_VwVw(shifted, diff), m_s));
  HVX_Vector m_s_al = Q6_V_vor_VV(shifted, Q6_V_vmux_QVV(lost, vone, vzero));
  HVX_VectorPred diff_ge_27 = Q6_Q_vcmp_gt_VwVw(diff, Q6_V_vsplat_R(26));
  m_s_al =
      Q6_V_vmux_QVV(diff_ge_27, Q6_V_vmux_QVV(s_zero, vzero, vone), m_s_al);

  HVX_Vector m_sum = Q6_V_vmux_QVV(sub, Q6_Vw_vsub_VwVw(m_b, m_s_al),
                                   Q6_Vw_vadd_VwVw(m_b, m_s_al));
  HVX_VectorPred sum_zero = Q6_Q_vcmp_eq_VwVw(m_sum, vzero);

  HVX_Vector lz = Q6_Vuw_vcl0_Vuw(m_sum);
  HVX_VectorPred carry = Q6_Q_vcmp_eq_VwVw(lz, Q6_V_vsplat_R(4));
  HVX_Vector lsh = Q6_Vw_vsub_VwVw(lz, Q6_V_vsplat_R(5));
  HVX_Vector m_norm = Q6_V_vmux_QVV(
      carry, Q6_V_vor_VV(Q6_Vuw_vlsr_VuwR(m_sum, 1), Q6_V_vand_VV(m_sum, vone)),
      Q6_Vw_vasl_VwVw(m_sum, lsh));
  HVX_Vector exp_out = Q6_V_vmux_QVV(carry, Q6_Vw_vadd_VwVw(exp_b, vone),
                                     Q6_Vw_vsub_VwVw(exp_b, lsh));

  HVX_Vector rem = Q6_V_vand_VV(m_norm, Q6_V_vsplat_R(7));
  HVX_Vector mant24 = Q6_Vuw_vlsr_VuwR(m_norm, 3);
  HVX_Vector lsb = Q6_V_vand_VV(mant24, vone);
  HVX_VectorPred round_up =
      Q6_Q_vcmp_gt_VwVw(Q6_Vw_vadd_VwVw(rem, lsb), Q6_V_vsplat_R(4));
  mant24 = Q6_Vw_vadd_VwVw(mant24, Q6_V_vmux_QVV(round_up, vone, vzero));

  // ((exp_out - 1) << 23) + mant24 automatically carries mant24 == 0x01000000
  // into exp_out + 1 with zeroed fraction bits.
  HVX_Vector res_abs = Q6_Vw_vadd_VwVw(
      Q6_Vw_vasl_VwR(Q6_Vw_vsub_VwVw(exp_out, vone), 23), mant24);
  HVX_VectorPred underflow = Q6_Q_vcmp_gt_VwVw(vone, exp_out);
  HVX_VectorPred overflow =
      Q6_Q_vcmp_gt_VwVw(res_abs, Q6_V_vsplat_R(0x7f7fffff));
  res_abs = Q6_V_vmux_QVV(overflow, Q6_V_vsplat_R(0x7f800000), res_abs);
  res_abs = Q6_V_vmux_QVV(underflow, vzero, res_abs);

  HVX_Vector res = Q6_V_vor_VV(sign_big, res_abs);
  HVX_Vector zero_res = Q6_V_vand_VV(Q6_V_vand_VV(a, b), vsign_mask);
  res = Q6_V_vmux_QVV(sum_zero, zero_res, res);
  res = Q6_V_vmux_QVV(Q6_Q_and_QQ(s_zero, Q6_Q_not_Q(b_zero)), big, res);

  HVX_VectorPred b_inf = Q6_Q_vcmp_eq_VwVw(exp_b, Q6_V_vsplat_R(255));
  HVX_VectorPred s_inf = Q6_Q_vcmp_eq_VwVw(exp_s, Q6_V_vsplat_R(255));
  HVX_VectorPred inf_sub = Q6_Q_and_QQ(Q6_Q_and_QQ(b_inf, s_inf), sub);
  HVX_Vector inf_res = Q6_V_vmux_QVV(inf_sub, Q6_V_vsplat_R(0x7fc00000), big);
  return Q6_V_vmux_QVV(b_inf, inf_res, res);
}
#endif  // !LIBYUV_HVX_NATIVE_F32

static __inline HVX_Vector Gauss5xF32_HVX(HVX_Vector v0,
                                          HVX_Vector v1,
                                          HVX_Vector v2,
                                          HVX_Vector v3,
                                          HVX_Vector v4) {
#ifdef LIBYUV_HVX_NATIVE_F32
  HVX_Vector k4 = hvx_splat_f32(4.0f);
  HVX_Vector k6 = hvx_splat_f32(6.0f);
  HVX_Vector acc = hvx_f32_add(v0, hvx_f32_mul(v1, k4));
  acc = hvx_f32_add(acc, hvx_f32_mul(v2, k6));
  acc = hvx_f32_add(acc, hvx_f32_mul(v3, k4));
  return hvx_f32_add(acc, v4);
#else
  HVX_Vector v1_4 = hvx_f32_scale_pow2(v1, 2);
  HVX_Vector v2_6 =
      hvx_f32_add_exact(hvx_f32_scale_pow2(v2, 2), hvx_f32_scale_pow2(v2, 1));
  HVX_Vector v3_4 = hvx_f32_scale_pow2(v3, 2);
  HVX_Vector acc = hvx_f32_add_exact(v0, v1_4);
  acc = hvx_f32_add_exact(acc, v2_6);
  acc = hvx_f32_add_exact(acc, v3_4);
  return hvx_f32_add_exact(acc, v4);
#endif
}
#endif  // defined(HAS_GAUSSROW_F32_HVX) || defined(HAS_GAUSSCOL_F32_HVX)

#ifdef HAS_GAUSSROW_F32_HVX
void GaussRow_F32_HVX(const float* src, float* dst, int width) {
#ifdef LIBYUV_HVX_NATIVE_F32
  HVX_Vector ks = hvx_splat_f32(1.0f / 256.0f);
#endif
  while (width >= 32) {
    HVX_Vector acc =
        Gauss5xF32_HVX(vloadu(src + 0), vloadu(src + 1), vloadu(src + 2),
                       vloadu(src + 3), vloadu(src + 4));
#ifdef LIBYUV_HVX_NATIVE_F32
    vstoreu(dst, hvx_f32_mul(acc, ks));
#else
    vstoreu(dst, hvx_f32_scale_pow2(acc, -8));
#endif
    src += 32;
    dst += 32;
    width -= 32;
  }
  if (width > 0) {
    int bytes = width * 4;
    HVX_Vector acc = Gauss5xF32_HVX(vloadu_partial_zero(src + 0, bytes),
                                    vloadu_partial_zero(src + 1, bytes),
                                    vloadu_partial_zero(src + 2, bytes),
                                    vloadu_partial_zero(src + 3, bytes),
                                    vloadu_partial_zero(src + 4, bytes));
#ifdef LIBYUV_HVX_NATIVE_F32
    vstoreu_partial(dst, hvx_f32_mul(acc, ks), bytes);
#else
    vstoreu_partial(dst, hvx_f32_scale_pow2(acc, -8), bytes);
#endif
  }
}
#endif  // HAS_GAUSSROW_F32_HVX

#ifdef HAS_GAUSSCOL_F32_HVX
void GaussCol_F32_HVX(const float* src0,
                      const float* src1,
                      const float* src2,
                      const float* src3,
                      const float* src4,
                      float* dst,
                      int width) {
  while (width >= 32) {
    HVX_Vector acc = Gauss5xF32_HVX(vloadu(src0), vloadu(src1), vloadu(src2),
                                    vloadu(src3), vloadu(src4));
    vstoreu(dst, acc);
    src0 += 32;
    src1 += 32;
    src2 += 32;
    src3 += 32;
    src4 += 32;
    dst += 32;
    width -= 32;
  }
  if (width > 0) {
    int bytes = width * 4;
    HVX_Vector acc = Gauss5xF32_HVX(
        vloadu_partial_zero(src0, bytes), vloadu_partial_zero(src1, bytes),
        vloadu_partial_zero(src2, bytes), vloadu_partial_zero(src3, bytes),
        vloadu_partial_zero(src4, bytes));
    vstoreu_partial(dst, acc, bytes);
  }
}
#endif  // HAS_GAUSSCOL_F32_HVX
#undef LIBYUV_HVX_NATIVE_F32
#endif  // __HVX_ARCH__ >= 68
#endif  // LIBYUV_DISABLE_EFFECTS

#ifdef __cplusplus
}  // extern "C"
}  // namespace libyuv
#endif

#endif  // !defined(LIBYUV_DISABLE_HVX) && defined(__HVX__)
