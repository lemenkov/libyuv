/*
 *  Copyright 2013 The LibYuv Project Authors. All rights reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS. All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#include <assert.h>

#include "libyuv/row.h"
#include "libyuv/scale_row.h"

#if !defined(LIBYUV_DISABLE_X86) &&                                 \
    (defined(__x86_64__) || defined(__i386__) || defined(_M_X64) || \
     defined(_M_IX86)) &&                                           \
    ((defined(_MSC_VER) && !defined(__clang__)) ||                  \
     defined(LIBYUV_ENABLE_ROWWIN))
#include <emmintrin.h>
#include <immintrin.h>
#include <string.h>
#include <tmmintrin.h>
#if defined(_MSC_VER) && !defined(__clang__)
#include <intrin.h>
#endif
#endif

#ifdef __cplusplus
namespace libyuv {
extern "C" {
#endif

// This module is for 32 bit Visual C x86
#if !defined(LIBYUV_DISABLE_X86) && defined(_MSC_VER) && defined(_M_IX86) && \
    !defined(__clang__) && !defined(LIBYUV_ENABLE_ROWWIN)

#ifdef HAS_SCALEROWDOWN2_SSSE3
// Reads 32 pixels, throws half away and writes 16 pixels.
__declspec(naked) void ScaleRowDown2_SSSE3(const uint8_t* src_ptr,
                                           ptrdiff_t src_stride,
                                           uint8_t* dst_ptr,
                                           int dst_width) {
  __asm {
    mov        eax, [esp + 4]  // src_ptr
    // src_stride ignored
    mov        edx, [esp + 12]  // dst_ptr
    mov        ecx, [esp + 16]  // dst_width

  wloop:
    movdqu     xmm0, [eax]
    movdqu     xmm1, [eax + 16]
    lea        eax,  [eax + 32]
    psrlw      xmm0, 8       // isolate odd pixels.
    psrlw      xmm1, 8
    packuswb   xmm0, xmm1
    movdqu     [edx], xmm0
    lea        edx, [edx + 16]
    sub        ecx, 16
    jg         wloop

    ret
  }
}

// Blends 32x2 rectangle to 16x1.
__declspec(naked) void ScaleRowDown2Box_SSSE3(const uint8_t* src_ptr,
                                              ptrdiff_t src_stride,
                                              uint8_t* dst_ptr,
                                              int dst_width) {
  __asm {
    push       esi
    mov        eax, [esp + 4 + 4]  // src_ptr
    mov        esi, [esp + 4 + 8]  // src_stride
    mov        edx, [esp + 4 + 12]  // dst_ptr
    mov        ecx, [esp + 4 + 16]  // dst_width

    pcmpeqb    xmm4, xmm4  // constant 0x0101
    psrlw      xmm4, 15
    packuswb   xmm4, xmm4
    pxor       xmm5, xmm5  // constant 0

  wloop:
    movdqu     xmm0, [eax]
    movdqu     xmm1, [eax + 16]
    movdqu     xmm2, [eax + esi]
    movdqu     xmm3, [eax + esi + 16]
    lea        eax,  [eax + 32]
    pmaddubsw  xmm0, xmm4  // horizontal add
    pmaddubsw  xmm1, xmm4
    pmaddubsw  xmm2, xmm4
    pmaddubsw  xmm3, xmm4
    paddw      xmm0, xmm2  // vertical add
    paddw      xmm1, xmm3
    psrlw      xmm0, 1
    psrlw      xmm1, 1
    pavgw      xmm0, xmm5  // (x + 1) / 2
    pavgw      xmm1, xmm5
    packuswb   xmm0, xmm1
    movdqu     [edx], xmm0
    lea        edx, [edx + 16]
    sub        ecx, 16
    jg         wloop

    pop        esi
    ret
  }
}
#endif  // HAS_SCALEROWDOWN2_SSSE3

#ifdef HAS_SCALEROWDOWN4_SSSE3
// Point samples 32 pixels to 8 pixels.
__declspec(naked) void ScaleRowDown4_SSSE3(const uint8_t* src_ptr,
                                           ptrdiff_t src_stride,
                                           uint8_t* dst_ptr,
                                           int dst_width) {
  __asm {
    mov        eax, [esp + 4]  // src_ptr
    // src_stride ignored
    mov        edx, [esp + 12]  // dst_ptr
    mov        ecx, [esp + 16]  // dst_width
    pcmpeqb    xmm5, xmm5     // generate mask 0x00ff0000
    psrld      xmm5, 24
    pslld      xmm5, 16

  wloop:
    movdqu     xmm0, [eax]
    movdqu     xmm1, [eax + 16]
    lea        eax,  [eax + 32]
    pand       xmm0, xmm5
    pand       xmm1, xmm5
    packuswb   xmm0, xmm1
    psrlw      xmm0, 8
    packuswb   xmm0, xmm0
    movq       qword ptr [edx], xmm0
    lea        edx, [edx + 8]
    sub        ecx, 8
    jg         wloop

    ret
  }
}

// Blends 32x4 rectangle to 8x1.
__declspec(naked) void ScaleRowDown4Box_SSSE3(const uint8_t* src_ptr,
                                              ptrdiff_t src_stride,
                                              uint8_t* dst_ptr,
                                              int dst_width) {
  __asm {
    push       esi
    push       edi
    mov        eax, [esp + 8 + 4]  // src_ptr
    mov        esi, [esp + 8 + 8]  // src_stride
    mov        edx, [esp + 8 + 12]  // dst_ptr
    mov        ecx, [esp + 8 + 16]  // dst_width
    lea        edi, [esi + esi * 2]  // src_stride * 3
    pcmpeqb    xmm4, xmm4  // constant 0x0101
    psrlw      xmm4, 15
    movdqa     xmm5, xmm4
    packuswb   xmm4, xmm4
    psllw      xmm5, 3  // constant 0x0008

  wloop:
    movdqu     xmm0, [eax]  // average rows
    movdqu     xmm1, [eax + 16]
    movdqu     xmm2, [eax + esi]
    movdqu     xmm3, [eax + esi + 16]
    pmaddubsw  xmm0, xmm4  // horizontal add
    pmaddubsw  xmm1, xmm4
    pmaddubsw  xmm2, xmm4
    pmaddubsw  xmm3, xmm4
    paddw      xmm0, xmm2  // vertical add rows 0, 1
    paddw      xmm1, xmm3
    movdqu     xmm2, [eax + esi * 2]
    movdqu     xmm3, [eax + esi * 2 + 16]
    pmaddubsw  xmm2, xmm4
    pmaddubsw  xmm3, xmm4
    paddw      xmm0, xmm2  // add row 2
    paddw      xmm1, xmm3
    movdqu     xmm2, [eax + edi]
    movdqu     xmm3, [eax + edi + 16]
    lea        eax, [eax + 32]
    pmaddubsw  xmm2, xmm4
    pmaddubsw  xmm3, xmm4
    paddw      xmm0, xmm2  // add row 3
    paddw      xmm1, xmm3
    phaddw     xmm0, xmm1
    paddw      xmm0, xmm5  // + 8 for round
    psrlw      xmm0, 4  // /16 for average of 4 * 4
    packuswb   xmm0, xmm0
    movq       qword ptr [edx], xmm0
    lea        edx, [edx + 8]
    sub        ecx, 8
    jg         wloop

    pop        edi
    pop        esi
    ret
  }
}
#endif  // HAS_SCALEROWDOWN4_SSSE3

#ifdef HAS_FIXEDDIV_X86
// Divide num by div and return as 16.16 fixed point result.
__declspec(naked) int FixedDiv_X86(int num, int div) {
  __asm {
    mov        eax, [esp + 4]  // num
    cdq  // extend num to 64 bits
    shld       edx, eax, 16  // 32.16
    shl        eax, 16
    idiv       dword ptr [esp + 8]
    ret
  }
}

// Divide num by div and return as 16.16 fixed point result.
__declspec(naked) int FixedDiv1_X86(int num, int div) {
  __asm {
    mov        eax, [esp + 4]  // num
    mov        ecx, [esp + 8]  // denom
    cdq  // extend num to 64 bits
    shld       edx, eax, 16  // 32.16
    shl        eax, 16
    sub        eax, 0x00010001
    sbb        edx, 0
    sub        ecx, 1
    idiv       ecx
    ret
  }
}
#endif  // HAS_FIXEDDIV_X86
#endif  // !defined(LIBYUV_DISABLE_X86) && defined(_MSC_VER) && defined(_M_IX86)

// The following are available for Visual C 32/64 bit, and for clang with
// LIBYUV_ENABLE_ROWWIN:
#if !defined(LIBYUV_DISABLE_X86) &&                                 \
    (defined(__x86_64__) || defined(__i386__) || defined(_M_X64) || \
     defined(_M_IX86)) &&                                           \
    ((defined(_MSC_VER) && !defined(__clang__)) ||                  \
     defined(LIBYUV_ENABLE_ROWWIN))

#if defined(__clang__) || defined(__GNUC__)
#define LIBYUV_TARGET_AVX2 __attribute__((target("avx2")))
#define LIBYUV_TARGET_AVXVNNI __attribute__((target("avxvnni,avx2")))
#define LIBYUV_TARGET_AVX512BW \
  __attribute__((target("avx512bw,avx512vl,avx512f")))
#define LIBYUV_TARGET_AVX512VBMI \
  __attribute__((target("avx512vbmi,avx512bw,avx512vl,avx512f")))
#define LIBYUV_TARGET_AVX512VNNI \
  __attribute__((target("avx512vnni,avx512bw,avx512vl,avx512f")))
#else
#define LIBYUV_TARGET_AVX2
#define LIBYUV_TARGET_AVXVNNI
#define LIBYUV_TARGET_AVX512BW
#define LIBYUV_TARGET_AVX512VBMI
#define LIBYUV_TARGET_AVX512VNNI
#endif  // defined(__clang__) || defined(__GNUC__)

static inline uint16_t LoadU16(const void* p) {
  uint16_t v;
  memcpy(&v, p, sizeof(v));
  return v;
}

static inline uint32_t LoadU32(const void* p) {
  uint32_t v;
  memcpy(&v, p, sizeof(v));
  return v;
}

static inline uint64_t LoadU64(const void* p) {
  uint64_t v;
  memcpy(&v, p, sizeof(v));
  return v;
}

static inline void StoreU32(void* p, uint32_t v) {
  memcpy(p, &v, sizeof(v));
}

#if defined(HAS_FIXEDDIV_X86) &&                                      \
    !(defined(_MSC_VER) && defined(_M_IX86) && !defined(__clang__) && \
      !defined(LIBYUV_ENABLE_ROWWIN))
int FixedDiv_X86(int num, int div) {
  return (int)(((int64_t)num * 65536) / div);
}
#endif

#if defined(HAS_FIXEDDIV1_X86) &&                                     \
    !(defined(_MSC_VER) && defined(_M_IX86) && !defined(__clang__) && \
      !defined(LIBYUV_ENABLE_ROWWIN))
int FixedDiv1_X86(int num, int div) {
  return (int)((((int64_t)num * 65536) - 0x00010001) / (div - 1));
}
#endif

#ifdef HAS_SCALEROWDOWN2_16_SSE2
void ScaleRowDown2_16_SSE2(const uint16_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint16_t* dst_ptr,
                           int dst_width) {
  (void)src_stride;
  while (dst_width > 0) {
    __m128i s0 = _mm_srai_epi32(_mm_loadu_si128((const __m128i*)src_ptr), 16);
    __m128i s1 =
        _mm_srai_epi32(_mm_loadu_si128((const __m128i*)(src_ptr + 8)), 16);
    src_ptr += 16;
    _mm_storeu_si128((__m128i*)dst_ptr, _mm_packs_epi32(s0, s1));
    dst_ptr += 8;
    dst_width -= 8;
  }
}

void ScaleRowDown2Box_16_SSE2(const uint16_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint16_t* dst_ptr,
                              int dst_width) {
  const __m128i bias = _mm_set1_epi16((short)0x8000);
  const __m128i ones = _mm_set1_epi16(1);
  const __m128i round2 = _mm_set1_epi32(2);
  while (dst_width > 0) {
    __m128i s0 = _mm_madd_epi16(
        _mm_xor_si128(_mm_loadu_si128((const __m128i*)src_ptr), bias), ones);
    __m128i s1 = _mm_madd_epi16(
        _mm_xor_si128(_mm_loadu_si128((const __m128i*)(src_ptr + 8)), bias),
        ones);
    __m128i t0 = _mm_madd_epi16(
        _mm_xor_si128(_mm_loadu_si128((const __m128i*)(src_ptr + src_stride)),
                      bias),
        ones);
    __m128i t1 = _mm_madd_epi16(
        _mm_xor_si128(
            _mm_loadu_si128((const __m128i*)(src_ptr + src_stride + 8)), bias),
        ones);
    src_ptr += 16;
    s0 = _mm_srai_epi32(_mm_add_epi32(_mm_add_epi32(s0, t0), round2), 2);
    s1 = _mm_srai_epi32(_mm_add_epi32(_mm_add_epi32(s1, t1), round2), 2);
    _mm_storeu_si128((__m128i*)dst_ptr,
                     _mm_xor_si128(_mm_packs_epi32(s0, s1), bias));
    dst_ptr += 8;
    dst_width -= 8;
  }
}
#endif  // HAS_SCALEROWDOWN2_16_SSE2

#ifdef HAS_SCALEROWDOWN2_AVX2
LIBYUV_TARGET_AVX2
void ScaleRowDown2_AVX2(const uint8_t* src_ptr,
                        ptrdiff_t src_stride,
                        uint8_t* dst_ptr,
                        int dst_width) {
  (void)src_stride;
  while (dst_width > 0) {
    __m256i s0 = _mm256_srli_epi16(
        _mm256_loadu_si256((const __m256i*)src_ptr), 8);
    __m256i s1 = _mm256_srli_epi16(
        _mm256_loadu_si256((const __m256i*)(src_ptr + 32)), 8);
    src_ptr += 64;
    __m256i d = _mm256_permute4x64_epi64(_mm256_packus_epi16(s0, s1), 0xd8);
    _mm256_storeu_si256((__m256i*)dst_ptr, d);
    dst_ptr += 32;
    dst_width -= 32;
  }
}

LIBYUV_TARGET_AVX2
void ScaleRowDown2Box_AVX2(const uint8_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint8_t* dst_ptr,
                           int dst_width) {
  const __m256i ones = _mm256_set1_epi8(1);
  const __m256i zero = _mm256_setzero_si256();
  while (dst_width > 0) {
    __m256i s0 = _mm256_maddubs_epi16(
        _mm256_loadu_si256((const __m256i*)src_ptr), ones);
    __m256i s1 = _mm256_maddubs_epi16(
        _mm256_loadu_si256((const __m256i*)(src_ptr + 32)), ones);
    __m256i s2 = _mm256_maddubs_epi16(
        _mm256_loadu_si256((const __m256i*)(src_ptr + src_stride)), ones);
    __m256i s3 = _mm256_maddubs_epi16(
        _mm256_loadu_si256((const __m256i*)(src_ptr + src_stride + 32)), ones);
    src_ptr += 64;
    s0 = _mm256_avg_epu16(_mm256_srli_epi16(_mm256_add_epi16(s0, s2), 1), zero);
    s1 = _mm256_avg_epu16(_mm256_srli_epi16(_mm256_add_epi16(s1, s3), 1), zero);
    __m256i d = _mm256_permute4x64_epi64(_mm256_packus_epi16(s0, s1), 0xd8);
    _mm256_storeu_si256((__m256i*)dst_ptr, d);
    dst_ptr += 32;
    dst_width -= 32;
  }
}
#endif  // HAS_SCALEROWDOWN2_AVX2

#ifdef HAS_SCALEROWDOWN2_16_AVX2
LIBYUV_TARGET_AVX2
void ScaleRowDown2_16_AVX2(const uint16_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint16_t* dst_ptr,
                           int dst_width) {
  (void)src_stride;
  while (dst_width > 0) {
    __m256i s0 = _mm256_srli_epi32(
        _mm256_loadu_si256((const __m256i*)src_ptr), 16);
    __m256i s1 = _mm256_srli_epi32(
        _mm256_loadu_si256((const __m256i*)(src_ptr + 16)), 16);
    src_ptr += 32;
    __m256i d = _mm256_permute4x64_epi64(_mm256_packus_epi32(s0, s1), 0xd8);
    _mm256_storeu_si256((__m256i*)dst_ptr, d);
    dst_ptr += 16;
    dst_width -= 16;
  }
}

LIBYUV_TARGET_AVX2
void ScaleRowDown2Box_16_AVX2(const uint16_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint16_t* dst_ptr,
                              int dst_width) {
  const __m256i bias = _mm256_set1_epi16((short)0x8000);
  const __m256i ones = _mm256_set1_epi16(1);
  const __m256i round2 = _mm256_set1_epi32(0x00020002);
  while (dst_width > 0) {
    __m256i s0 = _mm256_madd_epi16(
        _mm256_xor_si256(_mm256_loadu_si256((const __m256i*)src_ptr), bias),
        ones);
    __m256i s1 = _mm256_madd_epi16(
        _mm256_xor_si256(_mm256_loadu_si256((const __m256i*)(src_ptr + 16)),
                         bias),
        ones);
    __m256i t0 = _mm256_madd_epi16(
        _mm256_xor_si256(
            _mm256_loadu_si256((const __m256i*)(src_ptr + src_stride)), bias),
        ones);
    __m256i t1 = _mm256_madd_epi16(
        _mm256_xor_si256(
            _mm256_loadu_si256((const __m256i*)(src_ptr + src_stride + 16)),
            bias),
        ones);
    src_ptr += 32;
    s0 = _mm256_srli_epi32(_mm256_add_epi32(_mm256_add_epi32(s0, t0), round2),
                           2);
    s1 = _mm256_srli_epi32(_mm256_add_epi32(_mm256_add_epi32(s1, t1), round2),
                           2);
    __m256i d = _mm256_permute4x64_epi64(_mm256_packus_epi32(s0, s1), 0xd8);
    _mm256_storeu_si256((__m256i*)dst_ptr, d);
    dst_ptr += 16;
    dst_width -= 16;
  }
}
#endif  // HAS_SCALEROWDOWN2_16_AVX2

#ifdef HAS_SCALEROWDOWN2_AVX512BW
LIBYUV_TARGET_AVX512BW
void ScaleRowDown2_AVX512BW(const uint8_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint8_t* dst_ptr,
                            int dst_width) {
  (void)src_stride;
  while (dst_width >= 64) {
    __m512i s0 =
        _mm512_srli_epi16(_mm512_loadu_si512((const __m512i*)src_ptr), 8);
    __m512i s1 = _mm512_srli_epi16(
        _mm512_loadu_si512((const __m512i*)(src_ptr + 64)), 8);
    src_ptr += 128;
    _mm256_storeu_si256((__m256i*)dst_ptr, _mm512_cvtepi16_epi8(s0));
    _mm256_storeu_si256((__m256i*)(dst_ptr + 32), _mm512_cvtepi16_epi8(s1));
    dst_ptr += 64;
    dst_width -= 64;
  }
  if (dst_width >= 32) {
    __m512i s =
        _mm512_srli_epi16(_mm512_loadu_si512((const __m512i*)src_ptr), 8);
    src_ptr += 64;
    _mm256_storeu_si256((__m256i*)dst_ptr, _mm512_cvtepi16_epi8(s));
    dst_ptr += 32;
    dst_width -= 32;
  }
  if (dst_width > 0) {
    __mmask32 k = (__mmask32)((1ULL << dst_width) - 1);
    __m512i s = _mm512_srli_epi16(_mm512_maskz_loadu_epi16(k, src_ptr), 8);
    _mm256_mask_storeu_epi8(dst_ptr, k, _mm512_cvtepi16_epi8(s));
  }
}

LIBYUV_TARGET_AVX512BW
void ScaleRowDown2Box_AVX512BW(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width) {
  const __m512i ones = _mm512_set1_epi8(1);
  const __m512i zero = _mm512_setzero_si512();
  while (dst_width >= 64) {
    __m512i s0 =
        _mm512_maddubs_epi16(_mm512_loadu_si512((const __m512i*)src_ptr), ones);
    __m512i s1 = _mm512_maddubs_epi16(
        _mm512_loadu_si512((const __m512i*)(src_ptr + 64)), ones);
    __m512i t0 = _mm512_maddubs_epi16(
        _mm512_loadu_si512((const __m512i*)(src_ptr + src_stride)), ones);
    __m512i t1 = _mm512_maddubs_epi16(
        _mm512_loadu_si512((const __m512i*)(src_ptr + src_stride + 64)), ones);
    src_ptr += 128;
    s0 = _mm512_avg_epu16(_mm512_srli_epi16(_mm512_add_epi16(s0, t0), 1), zero);
    s1 = _mm512_avg_epu16(_mm512_srli_epi16(_mm512_add_epi16(s1, t1), 1), zero);
    _mm256_storeu_si256((__m256i*)dst_ptr, _mm512_cvtepi16_epi8(s0));
    _mm256_storeu_si256((__m256i*)(dst_ptr + 32), _mm512_cvtepi16_epi8(s1));
    dst_ptr += 64;
    dst_width -= 64;
  }
  if (dst_width >= 32) {
    __m512i s0 = _mm512_maddubs_epi16(
        _mm512_loadu_si512((const __m512i*)src_ptr), ones);
    __m512i s1 = _mm512_maddubs_epi16(
        _mm512_loadu_si512((const __m512i*)(src_ptr + src_stride)), ones);
    src_ptr += 64;
    __m512i s =
        _mm512_avg_epu16(_mm512_srli_epi16(_mm512_add_epi16(s0, s1), 1), zero);
    _mm256_storeu_si256((__m256i*)dst_ptr, _mm512_cvtepi16_epi8(s));
    dst_ptr += 32;
    dst_width -= 32;
  }
  if (dst_width > 0) {
    __mmask32 k = (__mmask32)((1ULL << dst_width) - 1);
    __m512i s0 =
        _mm512_maddubs_epi16(_mm512_maskz_loadu_epi16(k, src_ptr), ones);
    __m512i s1 = _mm512_maddubs_epi16(
        _mm512_maskz_loadu_epi16(k, src_ptr + src_stride), ones);
    __m512i s =
        _mm512_avg_epu16(_mm512_srli_epi16(_mm512_add_epi16(s0, s1), 1), zero);
    _mm256_mask_storeu_epi8(dst_ptr, k, _mm512_cvtepi16_epi8(s));
  }
}
#endif  // HAS_SCALEROWDOWN2_AVX512BW

#ifdef HAS_SCALEROWDOWN2_16_AVX512BW
LIBYUV_TARGET_AVX512BW
void ScaleRowDown2_16_AVX512BW(const uint16_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint16_t* dst_ptr,
                               int dst_width) {
  (void)src_stride;
  while (dst_width >= 32) {
    __m512i s0 =
        _mm512_srli_epi32(_mm512_loadu_si512((const __m512i*)src_ptr), 16);
    __m512i s1 = _mm512_srli_epi32(
        _mm512_loadu_si512((const __m512i*)(src_ptr + 32)), 16);
    src_ptr += 64;
    _mm256_storeu_si256((__m256i*)dst_ptr, _mm512_cvtepi32_epi16(s0));
    _mm256_storeu_si256((__m256i*)(dst_ptr + 16), _mm512_cvtepi32_epi16(s1));
    dst_ptr += 32;
    dst_width -= 32;
  }
  if (dst_width >= 16) {
    __m512i s =
        _mm512_srli_epi32(_mm512_loadu_si512((const __m512i*)src_ptr), 16);
    src_ptr += 32;
    _mm256_storeu_si256((__m256i*)dst_ptr, _mm512_cvtepi32_epi16(s));
    dst_ptr += 16;
    dst_width -= 16;
  }
  if (dst_width > 0) {
    __mmask16 k = (__mmask16)((1U << dst_width) - 1);
    __m512i s = _mm512_srli_epi32(_mm512_maskz_loadu_epi32(k, src_ptr), 16);
    _mm256_mask_storeu_epi16(dst_ptr, k, _mm512_cvtepi32_epi16(s));
  }
}

LIBYUV_TARGET_AVX512BW
void ScaleRowDown2Box_16_AVX512BW(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width) {
  const __m512i bias = _mm512_set1_epi16((short)0x8000);
  const __m512i ones = _mm512_set1_epi16(1);
  const __m512i round2 = _mm512_set1_epi32(0x00020002);
  while (dst_width >= 32) {
    __m512i s0 = _mm512_madd_epi16(
        _mm512_xor_si512(_mm512_loadu_si512((const __m512i*)src_ptr), bias),
        ones);
    __m512i s1 = _mm512_madd_epi16(
        _mm512_xor_si512(_mm512_loadu_si512((const __m512i*)(src_ptr + 32)),
                         bias),
        ones);
    __m512i t0 = _mm512_madd_epi16(
        _mm512_xor_si512(
            _mm512_loadu_si512((const __m512i*)(src_ptr + src_stride)), bias),
        ones);
    __m512i t1 = _mm512_madd_epi16(
        _mm512_xor_si512(
            _mm512_loadu_si512((const __m512i*)(src_ptr + src_stride + 32)),
            bias),
        ones);
    src_ptr += 64;
    s0 = _mm512_srli_epi32(_mm512_add_epi32(_mm512_add_epi32(s0, t0), round2),
                           2);
    s1 = _mm512_srli_epi32(_mm512_add_epi32(_mm512_add_epi32(s1, t1), round2),
                           2);
    _mm256_storeu_si256((__m256i*)dst_ptr, _mm512_cvtepi32_epi16(s0));
    _mm256_storeu_si256((__m256i*)(dst_ptr + 16), _mm512_cvtepi32_epi16(s1));
    dst_ptr += 32;
    dst_width -= 32;
  }
  if (dst_width >= 16) {
    __m512i s0 = _mm512_madd_epi16(
        _mm512_xor_si512(_mm512_loadu_si512((const __m512i*)src_ptr), bias),
        ones);
    __m512i t0 = _mm512_madd_epi16(
        _mm512_xor_si512(
            _mm512_loadu_si512((const __m512i*)(src_ptr + src_stride)), bias),
        ones);
    src_ptr += 32;
    s0 = _mm512_srli_epi32(_mm512_add_epi32(_mm512_add_epi32(s0, t0), round2),
                           2);
    _mm256_storeu_si256((__m256i*)dst_ptr, _mm512_cvtepi32_epi16(s0));
    dst_ptr += 16;
    dst_width -= 16;
  }
  if (dst_width > 0) {
    __mmask16 k = (__mmask16)((1U << dst_width) - 1);
    __m512i s0 = _mm512_madd_epi16(
        _mm512_xor_si512(_mm512_maskz_loadu_epi32(k, src_ptr), bias), ones);
    __m512i t0 = _mm512_madd_epi16(
        _mm512_xor_si512(_mm512_maskz_loadu_epi32(k, src_ptr + src_stride),
                         bias),
        ones);
    s0 = _mm512_srli_epi32(_mm512_add_epi32(_mm512_add_epi32(s0, t0), round2),
                           2);
    _mm256_mask_storeu_epi16(dst_ptr, k, _mm512_cvtepi32_epi16(s0));
  }
}
#endif  // HAS_SCALEROWDOWN2_16_AVX512BW

#ifdef HAS_SCALEROWDOWN4_AVX2
LIBYUV_TARGET_AVX2
void ScaleRowDown4_AVX2(const uint8_t* src_ptr,
                        ptrdiff_t src_stride,
                        uint8_t* dst_ptr,
                        int dst_width) {
  (void)src_stride;
  const __m256i mask = _mm256_set1_epi32(0x00ff0000);
  while (dst_width > 0) {
    __m256i s0 =
        _mm256_and_si256(_mm256_loadu_si256((const __m256i*)src_ptr), mask);
    __m256i s1 = _mm256_and_si256(
        _mm256_loadu_si256((const __m256i*)(src_ptr + 32)), mask);
    src_ptr += 64;
    __m256i t = _mm256_srli_epi16(
        _mm256_permute4x64_epi64(_mm256_packus_epi16(s0, s1), 0xd8), 8);
    __m256i d = _mm256_permute4x64_epi64(_mm256_packus_epi16(t, t), 0xd8);
    _mm_storeu_si128((__m128i*)dst_ptr, _mm256_castsi256_si128(d));
    dst_ptr += 16;
    dst_width -= 16;
  }
}

LIBYUV_TARGET_AVX2
void ScaleRowDown4Box_AVX2(const uint8_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint8_t* dst_ptr,
                           int dst_width) {
  const __m256i ones = _mm256_set1_epi8(1);
  const __m256i round8 = _mm256_set1_epi16(8);
  const ptrdiff_t stridex3 = src_stride * 3;
  while (dst_width > 0) {
    __m256i s0 = _mm256_maddubs_epi16(
        _mm256_loadu_si256((const __m256i*)src_ptr), ones);
    __m256i s1 = _mm256_maddubs_epi16(
        _mm256_loadu_si256((const __m256i*)(src_ptr + 32)), ones);
    s0 = _mm256_add_epi16(
        s0, _mm256_maddubs_epi16(
                _mm256_loadu_si256((const __m256i*)(src_ptr + src_stride)),
                ones));
    s1 = _mm256_add_epi16(
        s1, _mm256_maddubs_epi16(
                _mm256_loadu_si256((const __m256i*)(src_ptr + src_stride + 32)),
                ones));
    s0 = _mm256_add_epi16(
        s0, _mm256_maddubs_epi16(
                _mm256_loadu_si256((const __m256i*)(src_ptr + src_stride * 2)),
                ones));
    s1 = _mm256_add_epi16(
        s1,
        _mm256_maddubs_epi16(
            _mm256_loadu_si256((const __m256i*)(src_ptr + src_stride * 2 + 32)),
            ones));
    s0 = _mm256_add_epi16(
        s0,
        _mm256_maddubs_epi16(
            _mm256_loadu_si256((const __m256i*)(src_ptr + stridex3)), ones));
    s1 = _mm256_add_epi16(
        s1, _mm256_maddubs_epi16(
                _mm256_loadu_si256((const __m256i*)(src_ptr + stridex3 + 32)),
                ones));
    src_ptr += 64;
    __m256i t = _mm256_permute4x64_epi64(_mm256_hadd_epi16(s0, s1), 0xd8);
    t = _mm256_srli_epi16(_mm256_add_epi16(t, round8), 4);
    __m256i d = _mm256_permute4x64_epi64(_mm256_packus_epi16(t, t), 0xd8);
    _mm_storeu_si128((__m128i*)dst_ptr, _mm256_castsi256_si128(d));
    dst_ptr += 16;
    dst_width -= 16;
  }
}
#endif  // HAS_SCALEROWDOWN4_AVX2

#ifdef HAS_SCALEROWDOWN4BILINEAR_AVX2
LIBYUV_TARGET_AVX2
void ScaleRowDown4Bilinear_AVX2(const uint8_t* src_ptr,
                                ptrdiff_t src_stride,
                                uint8_t* dst_ptr,
                                int dst_width) {
  const __m256i mask_ff = _mm256_set1_epi32(0x000000ff);
  while (dst_width > 0) {
    __m256i v0 = _mm256_avg_epu8(
        _mm256_loadu_si256((const __m256i*)src_ptr),
        _mm256_loadu_si256((const __m256i*)(src_ptr + src_stride)));
    __m256i v1 = _mm256_avg_epu8(
        _mm256_loadu_si256((const __m256i*)(src_ptr + 32)),
        _mm256_loadu_si256((const __m256i*)(src_ptr + src_stride + 32)));
    src_ptr += 64;
    v0 = _mm256_and_si256(
        _mm256_avg_epu8(_mm256_srli_epi32(v0, 8), _mm256_srli_epi32(v0, 16)),
        mask_ff);
    v1 = _mm256_and_si256(
        _mm256_avg_epu8(_mm256_srli_epi32(v1, 8), _mm256_srli_epi32(v1, 16)),
        mask_ff);
    __m256i p = _mm256_permute4x64_epi64(_mm256_packus_epi32(v0, v1), 0xd8);
    __m128i d = _mm_packus_epi16(_mm256_castsi256_si128(p),
                                 _mm256_extracti128_si256(p, 1));
    _mm_storeu_si128((__m128i*)dst_ptr, d);
    dst_ptr += 16;
    dst_width -= 16;
  }
  _mm256_zeroupper();
}
#endif  // HAS_SCALEROWDOWN4BILINEAR_AVX2

#ifdef HAS_SCALEROWDOWN4_16_AVX2
static const uvec8 kShufDown4_16 = {4,   5,   12,  13,  128, 128, 128, 128,
                                    128, 128, 128, 128, 128, 128, 128, 128};
static const int32_t kPermDown4_16[8] = {0, 4, 1, 5, 0, 0, 0, 0};

LIBYUV_TARGET_AVX2
void ScaleRowDown4_16_AVX2(const uint16_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint16_t* dst_ptr,
                           int dst_width) {
  (void)src_stride;
  const __m256i shuf = _mm256_broadcastsi128_si256(
      _mm_loadu_si128((const __m128i*)&kShufDown4_16));
  const __m256i perm = _mm256_loadu_si256((const __m256i*)kPermDown4_16);
  while (dst_width > 0) {
    __m256i s0 =
        _mm256_shuffle_epi8(_mm256_loadu_si256((const __m256i*)src_ptr), shuf);
    __m256i s1 = _mm256_shuffle_epi8(
        _mm256_loadu_si256((const __m256i*)(src_ptr + 16)), shuf);
    src_ptr += 32;
    __m256i t =
        _mm256_permutevar8x32_epi32(_mm256_unpacklo_epi32(s0, s1), perm);
    _mm_storeu_si128((__m128i*)dst_ptr, _mm256_castsi256_si128(t));
    dst_ptr += 8;
    dst_width -= 8;
  }
}

LIBYUV_TARGET_AVX2
void ScaleRowDown4Box_16_AVX2(const uint16_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint16_t* dst_ptr,
                              int dst_width) {
  const ptrdiff_t stridex2 = src_stride * 2;
  const ptrdiff_t stridex3 = src_stride * 3;
  const __m256i mask16 = _mm256_set1_epi32(0x0000ffff);
  const __m256i round8 = _mm256_set1_epi32(8);
  while (dst_width > 0) {
    __m256i r0 = _mm256_loadu_si256((const __m256i*)src_ptr);
    __m256i r1 = _mm256_loadu_si256((const __m256i*)(src_ptr + 16));
    __m256i s0 = _mm256_add_epi32(_mm256_and_si256(r0, mask16),
                                  _mm256_srli_epi32(r0, 16));
    __m256i s1 = _mm256_add_epi32(_mm256_and_si256(r1, mask16),
                                  _mm256_srli_epi32(r1, 16));

    r0 = _mm256_loadu_si256((const __m256i*)(src_ptr + src_stride));
    r1 = _mm256_loadu_si256((const __m256i*)(src_ptr + src_stride + 16));
    s0 = _mm256_add_epi32(s0, _mm256_add_epi32(_mm256_and_si256(r0, mask16),
                                               _mm256_srli_epi32(r0, 16)));
    s1 = _mm256_add_epi32(s1, _mm256_add_epi32(_mm256_and_si256(r1, mask16),
                                               _mm256_srli_epi32(r1, 16)));

    r0 = _mm256_loadu_si256((const __m256i*)(src_ptr + stridex2));
    r1 = _mm256_loadu_si256((const __m256i*)(src_ptr + stridex2 + 16));
    s0 = _mm256_add_epi32(s0, _mm256_add_epi32(_mm256_and_si256(r0, mask16),
                                               _mm256_srli_epi32(r0, 16)));
    s1 = _mm256_add_epi32(s1, _mm256_add_epi32(_mm256_and_si256(r1, mask16),
                                               _mm256_srli_epi32(r1, 16)));

    r0 = _mm256_loadu_si256((const __m256i*)(src_ptr + stridex3));
    r1 = _mm256_loadu_si256((const __m256i*)(src_ptr + stridex3 + 16));
    src_ptr += 32;
    s0 = _mm256_add_epi32(s0, _mm256_add_epi32(_mm256_and_si256(r0, mask16),
                                               _mm256_srli_epi32(r0, 16)));
    s1 = _mm256_add_epi32(s1, _mm256_add_epi32(_mm256_and_si256(r1, mask16),
                                               _mm256_srli_epi32(r1, 16)));

    __m256i t = _mm256_permute4x64_epi64(_mm256_hadd_epi32(s0, s1), 0xd8);
    t = _mm256_srli_epi32(_mm256_add_epi32(t, round8), 4);
    __m256i d = _mm256_permute4x64_epi64(_mm256_packus_epi32(t, t), 0xd8);
    _mm_storeu_si128((__m128i*)dst_ptr, _mm256_castsi256_si128(d));
    dst_ptr += 8;
    dst_width -= 8;
  }
}
#endif  // HAS_SCALEROWDOWN4_16_AVX2

#ifdef HAS_SCALEROWDOWN4BILINEAR_16_AVX2
LIBYUV_TARGET_AVX2
void ScaleRowDown4Bilinear_16_AVX2(const uint16_t* src_ptr,
                                   ptrdiff_t src_stride,
                                   uint16_t* dst_ptr,
                                   int dst_width) {
  const uint16_t* src_ptr1 = src_ptr + src_stride;
  const __m256i mask_ffff = _mm256_set1_epi32(0x0000ffff);
  while (dst_width > 0) {
    __m256i v0 = _mm256_avg_epu16(_mm256_loadu_si256((const __m256i*)src_ptr),
                                  _mm256_loadu_si256((const __m256i*)src_ptr1));
    __m256i v1 =
        _mm256_avg_epu16(_mm256_loadu_si256((const __m256i*)(src_ptr + 16)),
                         _mm256_loadu_si256((const __m256i*)(src_ptr1 + 16)));
    src_ptr += 32;
    src_ptr1 += 32;
    v0 = _mm256_shuffle_epi32(
        _mm256_avg_epu16(_mm256_srli_epi64(v0, 16), _mm256_srli_epi64(v0, 32)),
        0x08);
    v1 = _mm256_shuffle_epi32(
        _mm256_avg_epu16(_mm256_srli_epi64(v1, 16), _mm256_srli_epi64(v1, 32)),
        0x08);
    __m256i p = _mm256_and_si256(_mm256_unpacklo_epi64(v0, v1), mask_ffff);
    p = _mm256_permute4x64_epi64(p, 0xd8);
    __m128i d = _mm_packus_epi32(_mm256_castsi256_si128(p),
                                 _mm256_extracti128_si256(p, 1));
    _mm_storeu_si128((__m128i*)dst_ptr, d);
    dst_ptr += 8;
    dst_width -= 8;
  }
  _mm256_zeroupper();
}
#endif  // HAS_SCALEROWDOWN4BILINEAR_16_AVX2

#ifdef HAS_SCALEROWDOWN34_AVX2
static const uvec8 kShuf0 = {0,   1,   3,   4,   5,   7,   8,   9,
                             128, 128, 128, 128, 128, 128, 128, 128};
static const uvec8 kShuf1 = {3,   4,   5,   7,   8,   9,   11,  12,
                             128, 128, 128, 128, 128, 128, 128, 128};
static const uvec8 kShuf2 = {5,   7,   8,   9,   11,  12,  13,  15,
                             128, 128, 128, 128, 128, 128, 128, 128};
static const uvec8 kShuf01 = {0, 1, 1, 2, 2, 3, 4, 5, 5, 6, 6, 7, 8, 9, 9, 10};
static const uvec8 kShuf11 = {2, 3, 4, 5,  5,  6,  6,  7,
                              8, 9, 9, 10, 10, 11, 12, 13};
static const uvec8 kShuf21 = {5,  6,  6,  7,  8,  9,  9,  10,
                              10, 11, 12, 13, 13, 14, 14, 15};
static const uvec8 kMadd01 = {3, 1, 2, 2, 1, 3, 3, 1, 2, 2, 1, 3, 3, 1, 2, 2};
static const uvec8 kMadd11 = {1, 3, 3, 1, 2, 2, 1, 3, 3, 1, 2, 2, 1, 3, 3, 1};
static const uvec8 kMadd21 = {2, 2, 1, 3, 3, 1, 2, 2, 1, 3, 3, 1, 2, 2, 1, 3};

LIBYUV_TARGET_AVX2
void ScaleRowDown34_AVX2(const uint8_t* src_ptr,
                         ptrdiff_t src_stride,
                         uint8_t* dst_ptr,
                         int dst_width) {
  (void)src_stride;
  const __m256i shuf0 =
      _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i*)&kShuf0));
  const __m256i shuf1 =
      _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i*)&kShuf1));
  const __m256i shuf2 =
      _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i*)&kShuf2));
  while (dst_width >= 48) {
    __m256i s0 = _mm256_loadu_si256((const __m256i*)src_ptr);
    __m256i s1 = _mm256_loadu_si256((const __m256i*)(src_ptr + 32));
    src_ptr += 64;
    __m256i lo = _mm256_permute2x128_si256(s0, s1, 0x20);
    __m256i hi = _mm256_permute2x128_si256(s0, s1, 0x31);
    __m256i mid = _mm256_alignr_epi8(hi, lo, 8);
    __m256i d0 = _mm256_shuffle_epi8(lo, shuf0);
    __m256i d1 = _mm256_shuffle_epi8(mid, shuf1);
    __m256i d2 = _mm256_shuffle_epi8(hi, shuf2);
    __m256i d01 = _mm256_unpacklo_epi64(d0, d1);
    _mm_storeu_si128((__m128i*)dst_ptr, _mm256_castsi256_si128(d01));
    _mm_storel_epi64((__m128i*)(dst_ptr + 16), _mm256_castsi256_si128(d2));
    _mm_storeu_si128((__m128i*)(dst_ptr + 24), _mm256_extracti128_si256(d01, 1));
    _mm_storel_epi64((__m128i*)(dst_ptr + 40), _mm256_extracti128_si256(d2, 1));
    dst_ptr += 48;
    dst_width -= 48;
  }
  if (dst_width > 0) {
    __m256i s0 = _mm256_loadu_si256((const __m256i*)src_ptr);
    __m128i lo = _mm256_castsi256_si128(s0);
    __m128i hi = _mm256_extracti128_si256(s0, 1);
    __m128i mid = _mm_alignr_epi8(hi, lo, 8);
    __m128i d0 = _mm_shuffle_epi8(lo, _mm256_castsi256_si128(shuf0));
    __m128i d1 = _mm_shuffle_epi8(mid, _mm256_castsi256_si128(shuf1));
    __m128i d2 = _mm_shuffle_epi8(hi, _mm256_castsi256_si128(shuf2));
    _mm_storeu_si128((__m128i*)dst_ptr, _mm_unpacklo_epi64(d0, d1));
    _mm_storel_epi64((__m128i*)(dst_ptr + 16), d2);
  }
}

LIBYUV_TARGET_AVX2
void ScaleRowDown34_1_Box_AVX2(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width) {
  const __m256i shuf01 =
      _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i*)&kShuf01));
  const __m256i shuf11 =
      _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i*)&kShuf11));
  const __m256i shuf21 =
      _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i*)&kShuf21));
  const __m256i madd01 =
      _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i*)&kMadd01));
  const __m256i madd11 =
      _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i*)&kMadd11));
  const __m256i madd21 =
      _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i*)&kMadd21));
  const __m256i round2 = _mm256_set1_epi16(2);
  while (dst_width >= 48) {
    __m256i s0 = _mm256_avg_epu8(
        _mm256_loadu_si256((const __m256i*)src_ptr),
        _mm256_loadu_si256((const __m256i*)(src_ptr + src_stride)));
    __m256i s1 = _mm256_avg_epu8(
        _mm256_loadu_si256((const __m256i*)(src_ptr + 32)),
        _mm256_loadu_si256((const __m256i*)(src_ptr + src_stride + 32)));
    src_ptr += 64;
    __m256i lo = _mm256_permute2x128_si256(s0, s1, 0x20);
    __m256i hi = _mm256_permute2x128_si256(s0, s1, 0x31);
    __m256i mid = _mm256_alignr_epi8(hi, lo, 8);
    __m256i p0 = _mm256_srli_epi16(
        _mm256_adds_epi16(
            _mm256_maddubs_epi16(_mm256_shuffle_epi8(lo, shuf01), madd01),
            round2),
        2);
    __m256i p1 = _mm256_srli_epi16(
        _mm256_adds_epi16(
            _mm256_maddubs_epi16(_mm256_shuffle_epi8(mid, shuf11), madd11),
            round2),
        2);
    __m256i p2 = _mm256_srli_epi16(
        _mm256_adds_epi16(
            _mm256_maddubs_epi16(_mm256_shuffle_epi8(hi, shuf21), madd21),
            round2),
        2);
    p0 = _mm256_packus_epi16(p0, p0);
    p1 = _mm256_packus_epi16(p1, p1);
    p2 = _mm256_packus_epi16(p2, p2);
    __m256i d01 = _mm256_unpacklo_epi64(p0, p1);
    _mm_storeu_si128((__m128i*)dst_ptr, _mm256_castsi256_si128(d01));
    _mm_storel_epi64((__m128i*)(dst_ptr + 16), _mm256_castsi256_si128(p2));
    _mm_storeu_si128((__m128i*)(dst_ptr + 24), _mm256_extracti128_si256(d01, 1));
    _mm_storel_epi64((__m128i*)(dst_ptr + 40), _mm256_extracti128_si256(p2, 1));
    dst_ptr += 48;
    dst_width -= 48;
  }
  if (dst_width > 0) {
    __m256i s0 = _mm256_avg_epu8(
        _mm256_loadu_si256((const __m256i*)src_ptr),
        _mm256_loadu_si256((const __m256i*)(src_ptr + src_stride)));
    __m128i lo = _mm256_castsi256_si128(s0);
    __m128i hi = _mm256_extracti128_si256(s0, 1);
    __m128i mid = _mm_alignr_epi8(hi, lo, 8);
    __m128i r2 = _mm256_castsi256_si128(round2);
    __m128i p0 = _mm_srli_epi16(
        _mm_adds_epi16(
            _mm_maddubs_epi16(_mm_shuffle_epi8(lo, _mm256_castsi256_si128(shuf01)),
                              _mm256_castsi256_si128(madd01)),
            r2),
        2);
    __m128i p1 = _mm_srli_epi16(
        _mm_adds_epi16(
            _mm_maddubs_epi16(
                _mm_shuffle_epi8(mid, _mm256_castsi256_si128(shuf11)),
                _mm256_castsi256_si128(madd11)),
            r2),
        2);
    __m128i p2 = _mm_srli_epi16(
        _mm_adds_epi16(
            _mm_maddubs_epi16(_mm_shuffle_epi8(hi, _mm256_castsi256_si128(shuf21)),
                              _mm256_castsi256_si128(madd21)),
            r2),
        2);
    p0 = _mm_packus_epi16(p0, p0);
    p1 = _mm_packus_epi16(p1, p1);
    p2 = _mm_packus_epi16(p2, p2);
    _mm_storeu_si128((__m128i*)dst_ptr, _mm_unpacklo_epi64(p0, p1));
    _mm_storel_epi64((__m128i*)(dst_ptr + 16), p2);
  }
}

LIBYUV_TARGET_AVX2
void ScaleRowDown34_0_Box_AVX2(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width) {
  const __m256i shuf01 =
      _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i*)&kShuf01));
  const __m256i shuf11 =
      _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i*)&kShuf11));
  const __m256i shuf21 =
      _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i*)&kShuf21));
  const __m256i madd01 =
      _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i*)&kMadd01));
  const __m256i madd11 =
      _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i*)&kMadd11));
  const __m256i madd21 =
      _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i*)&kMadd21));
  const __m256i round2 = _mm256_set1_epi16(2);
  while (dst_width >= 48) {
    __m256i a0 = _mm256_loadu_si256((const __m256i*)src_ptr);
    __m256i b0 = _mm256_loadu_si256((const __m256i*)(src_ptr + src_stride));
    __m256i s0 = _mm256_avg_epu8(a0, _mm256_avg_epu8(a0, b0));
    __m256i a1 = _mm256_loadu_si256((const __m256i*)(src_ptr + 32));
    __m256i b1 = _mm256_loadu_si256((const __m256i*)(src_ptr + src_stride + 32));
    __m256i s1 = _mm256_avg_epu8(a1, _mm256_avg_epu8(a1, b1));
    src_ptr += 64;
    __m256i lo = _mm256_permute2x128_si256(s0, s1, 0x20);
    __m256i hi = _mm256_permute2x128_si256(s0, s1, 0x31);
    __m256i mid = _mm256_alignr_epi8(hi, lo, 8);
    __m256i p0 = _mm256_srli_epi16(
        _mm256_adds_epi16(
            _mm256_maddubs_epi16(_mm256_shuffle_epi8(lo, shuf01), madd01),
            round2),
        2);
    __m256i p1 = _mm256_srli_epi16(
        _mm256_adds_epi16(
            _mm256_maddubs_epi16(_mm256_shuffle_epi8(mid, shuf11), madd11),
            round2),
        2);
    __m256i p2 = _mm256_srli_epi16(
        _mm256_adds_epi16(
            _mm256_maddubs_epi16(_mm256_shuffle_epi8(hi, shuf21), madd21),
            round2),
        2);
    p0 = _mm256_packus_epi16(p0, p0);
    p1 = _mm256_packus_epi16(p1, p1);
    p2 = _mm256_packus_epi16(p2, p2);
    __m256i d01 = _mm256_unpacklo_epi64(p0, p1);
    _mm_storeu_si128((__m128i*)dst_ptr, _mm256_castsi256_si128(d01));
    _mm_storel_epi64((__m128i*)(dst_ptr + 16), _mm256_castsi256_si128(p2));
    _mm_storeu_si128((__m128i*)(dst_ptr + 24), _mm256_extracti128_si256(d01, 1));
    _mm_storel_epi64((__m128i*)(dst_ptr + 40), _mm256_extracti128_si256(p2, 1));
    dst_ptr += 48;
    dst_width -= 48;
  }
  if (dst_width > 0) {
    __m256i a0 = _mm256_loadu_si256((const __m256i*)src_ptr);
    __m256i b0 = _mm256_loadu_si256((const __m256i*)(src_ptr + src_stride));
    __m256i s0 = _mm256_avg_epu8(a0, _mm256_avg_epu8(a0, b0));
    __m128i lo = _mm256_castsi256_si128(s0);
    __m128i hi = _mm256_extracti128_si256(s0, 1);
    __m128i mid = _mm_alignr_epi8(hi, lo, 8);
    __m128i r2 = _mm256_castsi256_si128(round2);
    __m128i p0 = _mm_srli_epi16(
        _mm_adds_epi16(
            _mm_maddubs_epi16(_mm_shuffle_epi8(lo, _mm256_castsi256_si128(shuf01)),
                              _mm256_castsi256_si128(madd01)),
            r2),
        2);
    __m128i p1 = _mm_srli_epi16(
        _mm_adds_epi16(
            _mm_maddubs_epi16(
                _mm_shuffle_epi8(mid, _mm256_castsi256_si128(shuf11)),
                _mm256_castsi256_si128(madd11)),
            r2),
        2);
    __m128i p2 = _mm_srli_epi16(
        _mm_adds_epi16(
            _mm_maddubs_epi16(_mm_shuffle_epi8(hi, _mm256_castsi256_si128(shuf21)),
                              _mm256_castsi256_si128(madd21)),
            r2),
        2);
    p0 = _mm_packus_epi16(p0, p0);
    p1 = _mm_packus_epi16(p1, p1);
    p2 = _mm_packus_epi16(p2, p2);
    _mm_storeu_si128((__m128i*)dst_ptr, _mm_unpacklo_epi64(p0, p1));
    _mm_storel_epi64((__m128i*)(dst_ptr + 16), p2);
  }
}
#endif  // HAS_SCALEROWDOWN34_AVX2

#ifdef HAS_SCALEROWDOWN34_16_AVX2
static const uvec8 kShuf34_16 = {0,  1,  2,  3,  6,   7,   8,   9,
                                 10, 11, 14, 15, 128, 128, 128, 128};
static const uint8_t kShuf34Box16[32] = {
    0,  1,  2,  3,  2,  3,  4,  5,  4,   5,   6,   7,   8,   9,   10,  11,
    10, 11, 12, 13, 12, 13, 14, 15, 128, 128, 128, 128, 128, 128, 128, 128};
static const int16_t kMadd34Box16[16] = {3, 1, 2, 2, 1, 3, 3, 1,
                                         2, 2, 1, 3, 0, 0, 0, 0};

LIBYUV_TARGET_AVX2
void ScaleRowDown34_16_AVX2(const uint16_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint16_t* dst_ptr,
                            int dst_width) {
  (void)src_stride;
  const __m256i shuf =
      _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i*)&kShuf34_16));
  while (dst_width > 0) {
    __m256i s =
        _mm256_shuffle_epi8(_mm256_loadu_si256((const __m256i*)src_ptr), shuf);
    src_ptr += 16;
    __m128i lo = _mm256_castsi256_si128(s);
    __m128i hi = _mm256_extracti128_si256(s, 1);
    _mm_storeu_si128((__m128i*)dst_ptr,
                     _mm_or_si128(lo, _mm_slli_si128(hi, 12)));
    _mm_storel_epi64((__m128i*)(dst_ptr + 8), _mm_srli_si128(hi, 4));
    dst_ptr += 12;
    dst_width -= 12;
  }
}

LIBYUV_TARGET_AVX2
void ScaleRowDown34_0_Box_16_AVX2(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width) {
  const __m256i shuf = _mm256_loadu_si256((const __m256i*)kShuf34Box16);
  const __m256i bias = _mm256_set1_epi16((short)0x8000);
  const __m256i madd = _mm256_loadu_si256((const __m256i*)kMadd34Box16);
  const __m256i add_bias = _mm256_set1_epi32(0x20002);
  const __m256i round2 = _mm256_set1_epi32(2);
  while (dst_width > 0) {
    __m256i s0 =
        _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i*)src_ptr));
    __m256i s1 = _mm256_broadcastsi128_si256(
        _mm_loadu_si128((const __m128i*)(src_ptr + src_stride)));
    src_ptr += 8;
    __m256i a = _mm256_srli_epi32(
        _mm256_add_epi32(
            _mm256_madd_epi16(
                _mm256_xor_si256(_mm256_shuffle_epi8(s0, shuf), bias), madd),
            add_bias),
        2);
    __m256i b = _mm256_srli_epi32(
        _mm256_add_epi32(
            _mm256_madd_epi16(
                _mm256_xor_si256(_mm256_shuffle_epi8(s1, shuf), bias), madd),
            add_bias),
        2);
    __m256i v = _mm256_srli_epi32(
        _mm256_add_epi32(
            _mm256_add_epi32(_mm256_add_epi32(_mm256_add_epi32(a, a), a), b),
            round2),
        2);
    __m128i d = _mm256_castsi256_si128(
        _mm256_permute4x64_epi64(_mm256_packus_epi32(v, v), 0xd8));
    _mm_storel_epi64((__m128i*)dst_ptr, d);
    StoreU32(dst_ptr + 4, (uint32_t)_mm_cvtsi128_si32(_mm_srli_si128(d, 8)));
    dst_ptr += 6;
    dst_width -= 6;
  }
}

LIBYUV_TARGET_AVX2
void ScaleRowDown34_1_Box_16_AVX2(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width) {
  const __m256i shuf = _mm256_loadu_si256((const __m256i*)kShuf34Box16);
  const __m256i bias = _mm256_set1_epi16((short)0x8000);
  const __m256i madd = _mm256_loadu_si256((const __m256i*)kMadd34Box16);
  const __m256i add_bias = _mm256_set1_epi32(0x20002);
  const __m256i round1 = _mm256_set1_epi32(1);
  while (dst_width > 0) {
    __m256i s0 =
        _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i*)src_ptr));
    __m256i s1 = _mm256_broadcastsi128_si256(
        _mm_loadu_si128((const __m128i*)(src_ptr + src_stride)));
    src_ptr += 8;
    __m256i a = _mm256_srli_epi32(
        _mm256_add_epi32(
            _mm256_madd_epi16(
                _mm256_xor_si256(_mm256_shuffle_epi8(s0, shuf), bias), madd),
            add_bias),
        2);
    __m256i b = _mm256_srli_epi32(
        _mm256_add_epi32(
            _mm256_madd_epi16(
                _mm256_xor_si256(_mm256_shuffle_epi8(s1, shuf), bias), madd),
            add_bias),
        2);
    __m256i v =
        _mm256_srli_epi32(_mm256_add_epi32(_mm256_add_epi32(a, b), round1), 1);
    __m128i d = _mm256_castsi256_si128(
        _mm256_permute4x64_epi64(_mm256_packus_epi32(v, v), 0xd8));
    _mm_storel_epi64((__m128i*)dst_ptr, d);
    StoreU32(dst_ptr + 4, (uint32_t)_mm_cvtsi128_si32(_mm_srli_si128(d, 8)));
    dst_ptr += 6;
    dst_width -= 6;
  }
}
#endif  // HAS_SCALEROWDOWN34_16_AVX2

#ifdef HAS_SCALEROWDOWN38_AVX2
static const uvec8 kShuf38a = {0,   3,   6,   8,   11,  14,  128, 128,
                               128, 128, 128, 128, 128, 128, 128, 128};
static const uvec8 kShuf38b = {128, 128, 128, 128, 128, 128, 0,   3,
                               6,   8,   11,  14,  128, 128, 128, 128};
static const uvec8 kShufAc = {0,   1,   6,   7,   12,  13,  128, 128,
                              128, 128, 128, 128, 128, 128, 128, 128};
static const uvec8 kShufAc3 = {128, 128, 128, 128, 128, 128, 0,   1,
                               6,   7,   12,  13,  128, 128, 128, 128};
static const uvec16 kScaleAc33 = {65536 / 9, 65536 / 9, 65536 / 6, 65536 / 9,
                                  65536 / 9, 65536 / 6, 0,         0};
static const uvec8 kShufAb0 = {0,  128, 3,  128, 6,   128, 8,   128,
                               11, 128, 14, 128, 128, 128, 128, 128};
static const uvec8 kShufAb1 = {1,  128, 4,  128, 7,   128, 9,   128,
                               12, 128, 15, 128, 128, 128, 128, 128};
static const uvec8 kShufAb2 = {2,  128, 5,   128, 128, 128, 10,  128,
                               13, 128, 128, 128, 128, 128, 128, 128};
static const uvec16 kScaleAb2 = {65536 / 3, 65536 / 3, 65536 / 2, 65536 / 3,
                                 65536 / 3, 65536 / 2, 0,         0};

LIBYUV_TARGET_AVX2
void ScaleRowDown38_AVX2(const uint8_t* src_ptr,
                         ptrdiff_t src_stride,
                         uint8_t* dst_ptr,
                         int dst_width) {
  (void)src_stride;
  const __m256i shuf38 = _mm256_inserti128_si256(
      _mm256_zextsi128_si256(_mm_loadu_si128((const __m128i*)&kShuf38a)),
      _mm_loadu_si128((const __m128i*)&kShuf38b), 1);
  while (dst_width >= 24) {
    __m256i s0 =
        _mm256_shuffle_epi8(_mm256_loadu_si256((const __m256i*)src_ptr), shuf38);
    __m256i s1 = _mm256_shuffle_epi8(
        _mm256_loadu_si256((const __m256i*)(src_ptr + 32)), shuf38);
    src_ptr += 64;
    __m128i d0 =
        _mm_or_si128(_mm256_castsi256_si128(s0), _mm256_extracti128_si256(s0, 1));
    __m128i d1 =
        _mm_or_si128(_mm256_castsi256_si128(s1), _mm256_extracti128_si256(s1, 1));
    _mm_storel_epi64((__m128i*)dst_ptr, d0);
    StoreU32(dst_ptr + 8, (uint32_t)_mm_cvtsi128_si32(_mm_srli_si128(d0, 8)));
    _mm_storel_epi64((__m128i*)(dst_ptr + 12), d1);
    StoreU32(dst_ptr + 20, (uint32_t)_mm_cvtsi128_si32(_mm_srli_si128(d1, 8)));
    dst_ptr += 24;
    dst_width -= 24;
  }
  if (dst_width > 0) {
    __m256i s0 =
        _mm256_shuffle_epi8(_mm256_loadu_si256((const __m256i*)src_ptr), shuf38);
    __m128i d0 =
        _mm_or_si128(_mm256_castsi256_si128(s0), _mm256_extracti128_si256(s0, 1));
    _mm_storel_epi64((__m128i*)dst_ptr, d0);
    StoreU32(dst_ptr + 8, (uint32_t)_mm_cvtsi128_si32(_mm_srli_si128(d0, 8)));
  }
}

LIBYUV_TARGET_AVX2
void ScaleRowDown38_2_Box_AVX2(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width) {
  const __m256i shuf_ab0 =
      _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i*)&kShufAb0));
  const __m256i shuf_ab1 =
      _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i*)&kShufAb1));
  const __m256i shuf_ab2 =
      _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i*)&kShufAb2));
  const __m256i scale_ab2 =
      _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i*)&kScaleAb2));
  const __m256i zero = _mm256_setzero_si256();
  while (dst_width > 0) {
    __m256i r = _mm256_avg_epu8(
        _mm256_loadu_si256((const __m256i*)src_ptr),
        _mm256_loadu_si256((const __m256i*)(src_ptr + src_stride)));
    src_ptr += 32;
    __m256i t = _mm256_adds_epu16(
        _mm256_adds_epu16(_mm256_shuffle_epi8(r, shuf_ab0),
                          _mm256_shuffle_epi8(r, shuf_ab1)),
        _mm256_shuffle_epi8(r, shuf_ab2));
    t = _mm256_packus_epi16(_mm256_mulhi_epu16(t, scale_ab2), zero);
    __m128i d = _mm_or_si128(_mm256_castsi256_si128(t),
                             _mm_slli_si128(_mm256_extracti128_si256(t, 1), 6));
    _mm_storel_epi64((__m128i*)dst_ptr, d);
    StoreU32(dst_ptr + 8, (uint32_t)_mm_cvtsi128_si32(_mm_srli_si128(d, 8)));
    dst_ptr += 12;
    dst_width -= 12;
  }
}

LIBYUV_TARGET_AVX2
void ScaleRowDown38_3_Box_AVX2(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width) {
  const __m256i shuf_ac =
      _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i*)&kShufAc));
  const __m256i shuf_ac3 =
      _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i*)&kShufAc3));
  const __m256i scale_ac33 =
      _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i*)&kScaleAc33));
  const __m256i zero = _mm256_setzero_si256();
  while (dst_width > 0) {
    __m256i r0 = _mm256_loadu_si256((const __m256i*)src_ptr);
    __m256i r1 = _mm256_loadu_si256((const __m256i*)(src_ptr + src_stride));
    __m256i r2 =
        _mm256_loadu_si256((const __m256i*)(src_ptr + src_stride * 2));
    src_ptr += 32;
    __m256i s0 =
        _mm256_adds_epu16(_mm256_adds_epu16(_mm256_unpacklo_epi8(r0, zero),
                                            _mm256_unpacklo_epi8(r1, zero)),
                          _mm256_unpacklo_epi8(r2, zero));
    __m256i s1 =
        _mm256_adds_epu16(_mm256_adds_epu16(_mm256_unpackhi_epi8(r0, zero),
                                            _mm256_unpackhi_epi8(r1, zero)),
                          _mm256_unpackhi_epi8(r2, zero));
    __m256i t0 = _mm256_shuffle_epi8(
        _mm256_adds_epu16(_mm256_adds_epu16(s0, _mm256_srli_si256(s0, 2)),
                          _mm256_srli_si256(s0, 4)),
        shuf_ac);
    __m256i t1 = _mm256_shuffle_epi8(
        _mm256_adds_epu16(_mm256_adds_epu16(s1, _mm256_srli_si256(s1, 2)),
                          _mm256_srli_si256(s1, 4)),
        shuf_ac3);
    __m256i t = _mm256_packus_epi16(
        _mm256_mulhi_epu16(_mm256_adds_epu16(t0, t1), scale_ac33), zero);
    __m128i d = _mm_or_si128(_mm256_castsi256_si128(t),
                             _mm_slli_si128(_mm256_extracti128_si256(t, 1), 6));
    _mm_storel_epi64((__m128i*)dst_ptr, d);
    StoreU32(dst_ptr + 8, (uint32_t)_mm_cvtsi128_si32(_mm_srli_si128(d, 8)));
    dst_ptr += 12;
    dst_width -= 12;
  }
}
#endif  // HAS_SCALEROWDOWN38_AVX2

#ifdef HAS_SCALEROWDOWN38_16_AVX2
static const uvec8 kShuf38_16 = {0,   1,   6,   7,   12,  13,  128, 128,
                                 128, 128, 128, 128, 128, 128, 128, 128};
static const uvec8 kShuf38Box16A = {0,  1,  128, 128, 6,   7,   128, 128,
                                    12, 13, 128, 128, 128, 128, 128, 128};
static const uvec8 kShuf38Box16B = {2,  3,  128, 128, 8,   9,   128, 128,
                                    14, 15, 128, 128, 128, 128, 128, 128};
static const uvec8 kShuf38Box16C = {4,   5,   128, 128, 10,  11,  128, 128,
                                    128, 128, 128, 128, 128, 128, 128, 128};
static const uint32_t kScale38_3_16[4] = {65536u / 9u, 65536u / 9u, 65536u / 6u,
                                          0u};
static const uint32_t kScale38_2_16[4] = {65536u / 6u, 65536u / 6u, 65536u / 4u,
                                          0u};

LIBYUV_TARGET_AVX2
void ScaleRowDown38_16_AVX2(const uint16_t* src_ptr,
                            ptrdiff_t src_stride,
                            uint16_t* dst_ptr,
                            int dst_width) {
  (void)src_stride;
  const __m256i shuf =
      _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i*)&kShuf38_16));
  while (dst_width > 0) {
    __m256i s =
        _mm256_shuffle_epi8(_mm256_loadu_si256((const __m256i*)src_ptr), shuf);
    src_ptr += 16;
    __m128i d = _mm_or_si128(_mm256_castsi256_si128(s),
                             _mm_slli_si128(_mm256_extracti128_si256(s, 1), 6));
    _mm_storel_epi64((__m128i*)dst_ptr, d);
    StoreU32(dst_ptr + 4, (uint32_t)_mm_cvtsi128_si32(_mm_srli_si128(d, 8)));
    dst_ptr += 6;
    dst_width -= 6;
  }
}

LIBYUV_TARGET_AVX2
void ScaleRowDown38_3_Box_16_AVX2(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width) {
  const __m256i shuf_a = _mm256_broadcastsi128_si256(
      _mm_loadu_si128((const __m128i*)&kShuf38Box16A));
  const __m256i shuf_b = _mm256_broadcastsi128_si256(
      _mm_loadu_si128((const __m128i*)&kShuf38Box16B));
  const __m256i shuf_c = _mm256_broadcastsi128_si256(
      _mm_loadu_si128((const __m128i*)&kShuf38Box16C));
  const __m256i scale = _mm256_broadcastsi128_si256(
      _mm_loadu_si128((const __m128i*)kScale38_3_16));
  const __m256i zero = _mm256_setzero_si256();
  while (dst_width > 0) {
    __m256i r0 = _mm256_loadu_si256((const __m256i*)src_ptr);
    __m256i r1 = _mm256_loadu_si256((const __m256i*)(src_ptr + src_stride));
    __m256i r2 = _mm256_loadu_si256((const __m256i*)(src_ptr + src_stride * 2));
    src_ptr += 16;
    __m256i sum =
        _mm256_add_epi32(_mm256_add_epi32(_mm256_shuffle_epi8(r0, shuf_a),
                                          _mm256_shuffle_epi8(r0, shuf_b)),
                         _mm256_shuffle_epi8(r0, shuf_c));
    sum = _mm256_add_epi32(
        sum, _mm256_add_epi32(_mm256_add_epi32(_mm256_shuffle_epi8(r1, shuf_a),
                                               _mm256_shuffle_epi8(r1, shuf_b)),
                              _mm256_shuffle_epi8(r1, shuf_c)));
    sum = _mm256_add_epi32(
        sum, _mm256_add_epi32(_mm256_add_epi32(_mm256_shuffle_epi8(r2, shuf_a),
                                               _mm256_shuffle_epi8(r2, shuf_b)),
                              _mm256_shuffle_epi8(r2, shuf_c)));
    __m256i t = _mm256_packus_epi32(
        _mm256_srli_epi32(_mm256_mullo_epi32(sum, scale), 16), zero);
    __m128i d = _mm_or_si128(_mm256_castsi256_si128(t),
                             _mm_slli_si128(_mm256_extracti128_si256(t, 1), 6));
    _mm_storel_epi64((__m128i*)dst_ptr, d);
    StoreU32(dst_ptr + 4, (uint32_t)_mm_cvtsi128_si32(_mm_srli_si128(d, 8)));
    dst_ptr += 6;
    dst_width -= 6;
  }
}

LIBYUV_TARGET_AVX2
void ScaleRowDown38_2_Box_16_AVX2(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width) {
  const __m256i shuf_a = _mm256_broadcastsi128_si256(
      _mm_loadu_si128((const __m128i*)&kShuf38Box16A));
  const __m256i shuf_b = _mm256_broadcastsi128_si256(
      _mm_loadu_si128((const __m128i*)&kShuf38Box16B));
  const __m256i shuf_c = _mm256_broadcastsi128_si256(
      _mm_loadu_si128((const __m128i*)&kShuf38Box16C));
  const __m256i scale = _mm256_broadcastsi128_si256(
      _mm_loadu_si128((const __m128i*)kScale38_2_16));
  const __m256i zero = _mm256_setzero_si256();
  while (dst_width > 0) {
    __m256i r0 = _mm256_loadu_si256((const __m256i*)src_ptr);
    __m256i r1 = _mm256_loadu_si256((const __m256i*)(src_ptr + src_stride));
    src_ptr += 16;
    __m256i sum =
        _mm256_add_epi32(_mm256_add_epi32(_mm256_shuffle_epi8(r0, shuf_a),
                                          _mm256_shuffle_epi8(r0, shuf_b)),
                         _mm256_shuffle_epi8(r0, shuf_c));
    sum = _mm256_add_epi32(
        sum, _mm256_add_epi32(_mm256_add_epi32(_mm256_shuffle_epi8(r1, shuf_a),
                                               _mm256_shuffle_epi8(r1, shuf_b)),
                              _mm256_shuffle_epi8(r1, shuf_c)));
    __m256i t = _mm256_packus_epi32(
        _mm256_srli_epi32(_mm256_mullo_epi32(sum, scale), 16), zero);
    __m128i d = _mm_or_si128(_mm256_castsi256_si128(t),
                             _mm_slli_si128(_mm256_extracti128_si256(t, 1), 6));
    _mm_storel_epi64((__m128i*)dst_ptr, d);
    StoreU32(dst_ptr + 4, (uint32_t)_mm_cvtsi128_si32(_mm_srli_si128(d, 8)));
    dst_ptr += 6;
    dst_width -= 6;
  }
}
#endif  // HAS_SCALEROWDOWN38_16_AVX2

#ifdef HAS_SCALEADDROW_SSE2
// Reads 16 bytes and accumulates to 16 shorts at a time.
void ScaleAddRow_SSE2(const uint8_t* src_ptr,
                      uint16_t* dst_ptr,
                      int src_width) {
  const __m128i zero = _mm_setzero_si128();
  while (src_width > 0) {
    __m128i s = _mm_loadu_si128((const __m128i*)src_ptr);
    src_ptr += 16;
    __m128i d0 = _mm_loadu_si128((const __m128i*)dst_ptr);
    __m128i d1 = _mm_loadu_si128((const __m128i*)(dst_ptr + 8));
    d0 = _mm_adds_epu16(d0, _mm_unpacklo_epi8(s, zero));
    d1 = _mm_adds_epu16(d1, _mm_unpackhi_epi8(s, zero));
    _mm_storeu_si128((__m128i*)dst_ptr, d0);
    _mm_storeu_si128((__m128i*)(dst_ptr + 8), d1);
    dst_ptr += 16;
    src_width -= 16;
  }
}
#endif  // HAS_SCALEADDROW_SSE2

#ifdef HAS_SCALEADDROW_AVX2
// Reads 32 bytes and accumulates to 32 shorts at a time.
LIBYUV_TARGET_AVX2
void ScaleAddRow_AVX2(const uint8_t* src_ptr,
                      uint16_t* dst_ptr,
                      int src_width) {
  while (src_width > 0) {
    __m256i s0 = _mm256_cvtepu8_epi16(_mm_loadu_si128((const __m128i*)src_ptr));
    __m256i s1 =
        _mm256_cvtepu8_epi16(_mm_loadu_si128((const __m128i*)(src_ptr + 16)));
    src_ptr += 32;
    __m256i d0 = _mm256_loadu_si256((const __m256i*)dst_ptr);
    __m256i d1 = _mm256_loadu_si256((const __m256i*)(dst_ptr + 16));
    d0 = _mm256_adds_epu16(d0, s0);
    d1 = _mm256_adds_epu16(d1, s1);
    _mm256_storeu_si256((__m256i*)dst_ptr, d0);
    _mm256_storeu_si256((__m256i*)(dst_ptr + 16), d1);
    dst_ptr += 32;
    src_width -= 32;
  }
}
#endif  // HAS_SCALEADDROW_AVX2

#ifdef HAS_SCALEADDROW_AVX512BW
// Reads 64 bytes and accumulates to 64 shorts at a time, with masked tail.
LIBYUV_TARGET_AVX512BW
void ScaleAddRow_AVX512BW(const uint8_t* src_ptr,
                          uint16_t* dst_ptr,
                          int src_width) {
  while (src_width >= 64) {
    __m512i s0 =
        _mm512_cvtepu8_epi16(_mm256_loadu_si256((const __m256i*)src_ptr));
    __m512i s1 = _mm512_cvtepu8_epi16(
        _mm256_loadu_si256((const __m256i*)(src_ptr + 32)));
    src_ptr += 64;
    __m512i d0 = _mm512_loadu_si512((const __m512i*)dst_ptr);
    __m512i d1 = _mm512_loadu_si512((const __m512i*)(dst_ptr + 32));
    d0 = _mm512_adds_epu16(d0, s0);
    d1 = _mm512_adds_epu16(d1, s1);
    _mm512_storeu_si512((__m512i*)dst_ptr, d0);
    _mm512_storeu_si512((__m512i*)(dst_ptr + 32), d1);
    dst_ptr += 64;
    src_width -= 64;
  }
  if (src_width >= 32) {
    __m512i s0 =
        _mm512_cvtepu8_epi16(_mm256_loadu_si256((const __m256i*)src_ptr));
    src_ptr += 32;
    __m512i d0 = _mm512_loadu_si512((const __m512i*)dst_ptr);
    d0 = _mm512_adds_epu16(d0, s0);
    _mm512_storeu_si512((__m512i*)dst_ptr, d0);
    dst_ptr += 32;
    src_width -= 32;
  }
  if (src_width > 0) {
    __mmask32 k = (__mmask32)((1ULL << src_width) - 1);
    __m512i s0 = _mm512_maskz_cvtepu8_epi16(
        k, _mm256_maskz_loadu_epi8(k, (const void*)src_ptr));
    __m512i d0 = _mm512_maskz_loadu_epi16(k, (const void*)dst_ptr);
    d0 = _mm512_maskz_adds_epu16(k, d0, s0);
    _mm512_mask_storeu_epi16((void*)dst_ptr, k, d0);
  }
}
#endif  // HAS_SCALEADDROW_AVX512BW

#ifdef HAS_SCALEADDROW_16_SSE2
void ScaleAddRow_16_SSE2(const uint16_t* src_ptr,
                         uint32_t* dst_ptr,
                         int src_width) {
  const __m128i zero = _mm_setzero_si128();
  while (src_width > 0) {
    __m128i s = _mm_loadu_si128((const __m128i*)src_ptr);
    __m128i d0 = _mm_loadu_si128((const __m128i*)dst_ptr);
    __m128i d1 = _mm_loadu_si128((const __m128i*)(dst_ptr + 4));
    d0 = _mm_add_epi32(d0, _mm_unpacklo_epi16(s, zero));
    d1 = _mm_add_epi32(d1, _mm_unpackhi_epi16(s, zero));
    _mm_storeu_si128((__m128i*)dst_ptr, d0);
    _mm_storeu_si128((__m128i*)(dst_ptr + 4), d1);
    src_ptr += 8;
    dst_ptr += 8;
    src_width -= 8;
  }
}
#endif  // HAS_SCALEADDROW_16_SSE2

#ifdef HAS_SCALEADDROW_16_AVX2
LIBYUV_TARGET_AVX2
void ScaleAddRow_16_AVX2(const uint16_t* src_ptr,
                         uint32_t* dst_ptr,
                         int src_width) {
  while (src_width > 0) {
    __m256i s0 =
        _mm256_cvtepu16_epi32(_mm_loadu_si128((const __m128i*)src_ptr));
    __m256i s1 =
        _mm256_cvtepu16_epi32(_mm_loadu_si128((const __m128i*)(src_ptr + 8)));
    __m256i d0 = _mm256_loadu_si256((const __m256i*)dst_ptr);
    __m256i d1 = _mm256_loadu_si256((const __m256i*)(dst_ptr + 8));
    _mm256_storeu_si256((__m256i*)dst_ptr, _mm256_add_epi32(d0, s0));
    _mm256_storeu_si256((__m256i*)(dst_ptr + 8), _mm256_add_epi32(d1, s1));
    src_ptr += 16;
    dst_ptr += 16;
    src_width -= 16;
  }
}
#endif  // HAS_SCALEADDROW_16_AVX2

#ifdef HAS_SCALEADDROW_16_AVX512BW
LIBYUV_TARGET_AVX512BW
void ScaleAddRow_16_AVX512BW(const uint16_t* src_ptr,
                             uint32_t* dst_ptr,
                             int src_width) {
  while (src_width >= 64) {
    __m512i s0 =
        _mm512_cvtepu16_epi32(_mm256_loadu_si256((const __m256i*)src_ptr));
    __m512i s1 = _mm512_cvtepu16_epi32(
        _mm256_loadu_si256((const __m256i*)(src_ptr + 16)));
    __m512i s2 = _mm512_cvtepu16_epi32(
        _mm256_loadu_si256((const __m256i*)(src_ptr + 32)));
    __m512i s3 = _mm512_cvtepu16_epi32(
        _mm256_loadu_si256((const __m256i*)(src_ptr + 48)));
    src_ptr += 64;
    __m512i d0 = _mm512_loadu_si512((const __m512i*)dst_ptr);
    __m512i d1 = _mm512_loadu_si512((const __m512i*)(dst_ptr + 16));
    __m512i d2 = _mm512_loadu_si512((const __m512i*)(dst_ptr + 32));
    __m512i d3 = _mm512_loadu_si512((const __m512i*)(dst_ptr + 48));
    _mm512_storeu_si512((__m512i*)dst_ptr, _mm512_add_epi32(d0, s0));
    _mm512_storeu_si512((__m512i*)(dst_ptr + 16), _mm512_add_epi32(d1, s1));
    _mm512_storeu_si512((__m512i*)(dst_ptr + 32), _mm512_add_epi32(d2, s2));
    _mm512_storeu_si512((__m512i*)(dst_ptr + 48), _mm512_add_epi32(d3, s3));
    dst_ptr += 64;
    src_width -= 64;
  }
  if (src_width >= 32) {
    __m512i s0 =
        _mm512_cvtepu16_epi32(_mm256_loadu_si256((const __m256i*)src_ptr));
    __m512i s1 = _mm512_cvtepu16_epi32(
        _mm256_loadu_si256((const __m256i*)(src_ptr + 16)));
    src_ptr += 32;
    __m512i d0 = _mm512_loadu_si512((const __m512i*)dst_ptr);
    __m512i d1 = _mm512_loadu_si512((const __m512i*)(dst_ptr + 16));
    _mm512_storeu_si512((__m512i*)dst_ptr, _mm512_add_epi32(d0, s0));
    _mm512_storeu_si512((__m512i*)(dst_ptr + 16), _mm512_add_epi32(d1, s1));
    dst_ptr += 32;
    src_width -= 32;
  }
  if (src_width >= 16) {
    __m512i s0 =
        _mm512_cvtepu16_epi32(_mm256_loadu_si256((const __m256i*)src_ptr));
    src_ptr += 16;
    __m512i d0 = _mm512_loadu_si512((const __m512i*)dst_ptr);
    _mm512_storeu_si512((__m512i*)dst_ptr, _mm512_add_epi32(d0, s0));
    dst_ptr += 16;
    src_width -= 16;
  }
  if (src_width > 0) {
    __mmask16 k = (__mmask16)((1U << src_width) - 1);
    __m512i s0 = _mm512_maskz_cvtepu16_epi32(
        k, _mm256_maskz_loadu_epi16(k, (const void*)src_ptr));
    __m512i d0 = _mm512_maskz_loadu_epi32(k, (const void*)dst_ptr);
    d0 = _mm512_maskz_add_epi32(k, d0, s0);
    _mm512_mask_storeu_epi32((void*)dst_ptr, k, d0);
  }
}
#endif  // HAS_SCALEADDROW_16_AVX512BW

#if defined(HAS_SCALEADDCOLS1_AVX2) || defined(HAS_SCALEADDCOLS2_AVX2)
static const uint16_t kBoxMask8[5][8] = {
    {0xffff, 0xffff, 0xffff, 0xffff, 0, 0, 0, 0},
    {0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0, 0, 0},
    {0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0, 0},
    {0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0},
    {0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff},
};

LIBYUV_TARGET_AVX2
static inline uint32_t SumPixels_AVX2(const uint16_t* p, int n) {
  uint32_t sum = 0u;
  if (n >= 8) {
    const __m256i mask_ffff = _mm256_set1_epi32(0x0000ffff);
    __m256i acc = _mm256_setzero_si256();
    while (n >= 16) {
      __m256i s = _mm256_loadu_si256((const __m256i*)p);
      p += 16;
      n -= 16;
      acc =
          _mm256_add_epi32(acc, _mm256_add_epi32(_mm256_and_si256(s, mask_ffff),
                                                 _mm256_srli_epi32(s, 16)));
    }
    __m128i acc128 = _mm_add_epi32(_mm256_castsi256_si128(acc),
                                   _mm256_extracti128_si256(acc, 1));
    if (n >= 8) {
      __m128i s = _mm_loadu_si128((const __m128i*)p);
      p += 8;
      n -= 8;
      __m128i m = _mm256_castsi256_si128(mask_ffff);
      acc128 = _mm_add_epi32(
          acc128, _mm_add_epi32(_mm_and_si128(s, m), _mm_srli_epi32(s, 16)));
    }
    acc128 = _mm_add_epi32(acc128, _mm_shuffle_epi32(acc128, 0xee));
    acc128 = _mm_add_epi32(acc128, _mm_shuffle_epi32(acc128, 0x55));
    sum = (uint32_t)_mm_cvtsi128_si32(acc128);
  }
  while (n-- > 0) {
    sum += *p++;
  }
  return sum;
}
#endif

#ifdef HAS_SCALEADDCOLS1_AVX2
static const uvec8 kShufAddCols3X = {0,   1,   6,   7,   12,  13,  128, 128,
                                     128, 128, 128, 128, 128, 128, 128, 128};
static const uvec8 kShufAddCols3Y = {128, 128, 128, 128, 128, 128, 2,   3,
                                     8,   9,   14,  15,  128, 128, 128, 128};
static const uvec8 kShufAddCols3Z = {128, 128, 128, 128, 128, 128, 128, 128,
                                     128, 128, 128, 128, 4,   5,   10,  11};

LIBYUV_TARGET_AVX2
void ScaleAddCols1_AVX2(int dst_width,
                        int boxheight,
                        int x,
                        int dx,
                        const uint16_t* src_ptr,
                        uint8_t* dst_ptr) {
  if (dst_width <= 0) {
    return;
  }
  int boxwidth = dx >> 16;
  if (boxwidth < 1) {
    boxwidth = 1;
  }
  int scaleval = 65536 / (boxwidth * boxheight);
  src_ptr += (x >> 16);

  if (boxwidth == 3 && boxheight <= 85 && scaleval <= 65535 &&
      dst_width >= 16) {
    const __m256i vscale16 = _mm256_set1_epi16((int16_t)scaleval);
    const __m256i shuf_x = _mm256_broadcastsi128_si256(
        _mm_loadu_si128((const __m128i*)&kShufAddCols3X));
    const __m256i shuf_y = _mm256_broadcastsi128_si256(
        _mm_loadu_si128((const __m128i*)&kShufAddCols3Y));
    const __m256i shuf_z = _mm256_broadcastsi128_si256(
        _mm_loadu_si128((const __m128i*)&kShufAddCols3Z));
    while (dst_width >= 16) {
      __m256i sx = _mm256_inserti128_si256(
          _mm256_castsi128_si256(_mm_loadu_si128((const __m128i*)(src_ptr))),
          _mm_loadu_si128((const __m128i*)(src_ptr + 24)), 1);
      __m256i sy = _mm256_inserti128_si256(
          _mm256_castsi128_si256(
              _mm_loadu_si128((const __m128i*)(src_ptr + 8))),
          _mm_loadu_si128((const __m128i*)(src_ptr + 32)), 1);
      __m256i sz = _mm256_inserti128_si256(
          _mm256_castsi128_si256(
              _mm_loadu_si128((const __m128i*)(src_ptr + 16))),
          _mm_loadu_si128((const __m128i*)(src_ptr + 40)), 1);
      src_ptr += 48;
      __m256i sum_x =
          _mm256_add_epi16(_mm256_add_epi16(sx, _mm256_alignr_epi8(sy, sx, 2)),
                           _mm256_alignr_epi8(sy, sx, 4));
      __m256i sum_y =
          _mm256_add_epi16(_mm256_add_epi16(sy, _mm256_alignr_epi8(sz, sy, 2)),
                           _mm256_alignr_epi8(sz, sy, 4));
      __m256i sum_z =
          _mm256_add_epi16(_mm256_add_epi16(sz, _mm256_srli_si256(sz, 2)),
                           _mm256_srli_si256(sz, 4));
      __m256i sum =
          _mm256_or_si256(_mm256_or_si256(_mm256_shuffle_epi8(sum_x, shuf_x),
                                          _mm256_shuffle_epi8(sum_y, shuf_y)),
                          _mm256_shuffle_epi8(sum_z, shuf_z));
      __m256i res = _mm256_mulhi_epu16(sum, vscale16);
      __m128i out = _mm_packus_epi16(_mm256_castsi256_si128(res),
                                     _mm256_extracti128_si256(res, 1));
      _mm_storeu_si128((__m128i*)dst_ptr, out);
      dst_ptr += 16;
      dst_width -= 16;
    }
  } else if (boxwidth == 2 && dst_width >= 16) {
    const __m256i mask_ffff = _mm256_set1_epi32(0x0000ffff);
    const __m256i vscale = _mm256_set1_epi32(scaleval);
    while (dst_width >= 16) {
      __m256i v0 = _mm256_loadu_si256((const __m256i*)src_ptr);
      __m256i v1 = _mm256_loadu_si256((const __m256i*)(src_ptr + 16));
      src_ptr += 32;
      __m256i s0 = _mm256_add_epi32(_mm256_and_si256(v0, mask_ffff),
                                    _mm256_srli_epi32(v0, 16));
      __m256i s1 = _mm256_add_epi32(_mm256_and_si256(v1, mask_ffff),
                                    _mm256_srli_epi32(v1, 16));
      s0 = _mm256_srli_epi32(_mm256_mullo_epi32(s0, vscale), 16);
      s1 = _mm256_srli_epi32(_mm256_mullo_epi32(s1, vscale), 16);
      __m256i w = _mm256_permute4x64_epi64(_mm256_packus_epi32(s0, s1), 0xd8);
      __m128i out = _mm_packus_epi16(_mm256_castsi256_si128(w),
                                     _mm256_extracti128_si256(w, 1));
      _mm_storeu_si128((__m128i*)dst_ptr, out);
      dst_ptr += 16;
      dst_width -= 16;
    }
  } else if (boxwidth == 4 && dst_width >= 8) {
    const __m256i mask_ffff = _mm256_set1_epi32(0x0000ffff);
    const __m256i vscale = _mm256_set1_epi32(scaleval);
    while (dst_width >= 8) {
      __m256i v0 = _mm256_loadu_si256((const __m256i*)src_ptr);
      __m256i v1 = _mm256_loadu_si256((const __m256i*)(src_ptr + 16));
      src_ptr += 32;
      __m256i t0 = _mm256_add_epi32(_mm256_and_si256(v0, mask_ffff),
                                    _mm256_srli_epi32(v0, 16));
      __m256i t1 = _mm256_add_epi32(_mm256_and_si256(v1, mask_ffff),
                                    _mm256_srli_epi32(v1, 16));
      __m256 f0 = _mm256_castsi256_ps(t0);
      __m256 f1 = _mm256_castsi256_ps(t1);
      __m256i sum = _mm256_permute4x64_epi64(
          _mm256_add_epi32(
              _mm256_castps_si256(_mm256_shuffle_ps(f0, f1, 0x88)),
              _mm256_castps_si256(_mm256_shuffle_ps(f0, f1, 0xdd))),
          0xd8);
      sum = _mm256_srli_epi32(_mm256_mullo_epi32(sum, vscale), 16);
      __m256i w = _mm256_permute4x64_epi64(_mm256_packus_epi32(sum, sum), 0xd8);
      __m128i lo = _mm256_castsi256_si128(w);
      _mm_storel_epi64((__m128i*)dst_ptr, _mm_packus_epi16(lo, lo));
      dst_ptr += 8;
      dst_width -= 8;
    }
  } else if (boxwidth >= 5 && boxwidth <= 8 && dst_width >= 5) {
    const __m256i vmask = _mm256_broadcastsi128_si256(
        _mm_loadu_si128((const __m128i*)kBoxMask8[boxwidth - 4]));
    const __m256i mask_ffff = _mm256_set1_epi32(0x0000ffff);
    const __m128i vscale = _mm_set1_epi32(scaleval);
    while (dst_width >= 5) {
      __m128i p0 = _mm_loadu_si128((const __m128i*)src_ptr);
      src_ptr += boxwidth;
      __m128i p1 = _mm_loadu_si128((const __m128i*)src_ptr);
      src_ptr += boxwidth;
      __m128i p2 = _mm_loadu_si128((const __m128i*)src_ptr);
      src_ptr += boxwidth;
      __m128i p3 = _mm_loadu_si128((const __m128i*)src_ptr);
      src_ptr += boxwidth;
      __m256i v0 = _mm256_and_si256(
          _mm256_inserti128_si256(_mm256_castsi128_si256(p0), p1, 1), vmask);
      __m256i v1 = _mm256_and_si256(
          _mm256_inserti128_si256(_mm256_castsi128_si256(p2), p3, 1), vmask);
      __m256i s0 = _mm256_add_epi32(_mm256_and_si256(v0, mask_ffff),
                                    _mm256_srli_epi32(v0, 16));
      __m256i s1 = _mm256_add_epi32(_mm256_and_si256(v1, mask_ffff),
                                    _mm256_srli_epi32(v1, 16));
      s0 = _mm256_add_epi32(s0, _mm256_shuffle_epi32(s0, 0xee));
      s1 = _mm256_add_epi32(s1, _mm256_shuffle_epi32(s1, 0xee));
      s0 = _mm256_add_epi32(s0, _mm256_shuffle_epi32(s0, 0x55));
      s1 = _mm256_add_epi32(s1, _mm256_shuffle_epi32(s1, 0x55));
      __m256i c = _mm256_unpacklo_epi32(s0, s1);
      __m128i sum = _mm_unpacklo_epi32(_mm256_castsi256_si128(c),
                                       _mm256_extracti128_si256(c, 1));
      sum = _mm_srli_epi32(_mm_mullo_epi32(sum, vscale), 16);
      __m128i w = _mm_packus_epi32(sum, sum);
      StoreU32(dst_ptr, (uint32_t)_mm_cvtsi128_si32(_mm_packus_epi16(w, w)));
      dst_ptr += 4;
      dst_width -= 4;
    }
  } else if (boxwidth >= 9) {
    while (dst_width > 0) {
      uint32_t sum = SumPixels_AVX2(src_ptr, boxwidth);
      *dst_ptr++ = (uint8_t)((sum * (uint32_t)scaleval) >> 16);
      src_ptr += boxwidth;
      --dst_width;
    }
    return;
  }

  while (dst_width > 0) {
    uint32_t sum = 0u;
    for (int j = 0; j < boxwidth; ++j) {
      sum += src_ptr[j];
    }
    *dst_ptr++ = (uint8_t)((sum * (uint32_t)scaleval) >> 16);
    src_ptr += boxwidth;
    --dst_width;
  }
}
#endif  // HAS_SCALEADDCOLS1_AVX2

#ifdef HAS_SCALEADDCOLS2_AVX2
static const uint16_t kBoxDiff8[4][8] = {
    {0, 0, 0, 0, 0xffff, 0, 0, 0},
    {0, 0, 0, 0, 0, 0xffff, 0, 0},
    {0, 0, 0, 0, 0, 0, 0xffff, 0},
    {0, 0, 0, 0, 0, 0, 0, 0xffff},
};

LIBYUV_TARGET_AVX2
void ScaleAddCols2_AVX2(int dst_width,
                        int boxheight,
                        int x,
                        int dx,
                        const uint16_t* src_ptr,
                        uint8_t* dst_ptr) {
  if (dst_width <= 0) {
    return;
  }
  int minboxwidth = dx >> 16;
  int scaletbl[2];
  scaletbl[0] = 65536 / ((minboxwidth < 1 ? 1 : minboxwidth) * boxheight);
  scaletbl[1] =
      65536 / (((minboxwidth + 1) < 1 ? 1 : (minboxwidth + 1)) * boxheight);

  int64_t x_end = (int64_t)x + (int64_t)dst_width * (int64_t)dx;
  if (x >= 0 && dx > 0 && x_end <= 0x7fff0000LL) {
    int max_valid_end = (int)(x_end >> 16);
    int64_t limit = ((int64_t)(max_valid_end - 7) << 16) - 1;
    if (minboxwidth >= 1 && minboxwidth <= 3 && dst_width >= 8) {
      int64_t first_x6 = (int64_t)x + 6LL * dx;
      if (first_x6 <= limit) {
        int64_t max_iters = (limit - first_x6) / (8LL * dx) + 1;
        int fast_iters = dst_width >> 3;
        if (max_iters < fast_iters) {
          fast_iters = (int)max_iters;
        }
        if (fast_iters > 0) {
          const __m256i step = _mm256_setr_epi32(0, 1, 2, 3, 4, 5, 6, 7);
          const __m256i vdx = _mm256_set1_epi32(dx);
          const __m256i vdx8 = _mm256_slli_epi32(vdx, 3);
          __m256i vx = _mm256_add_epi32(_mm256_set1_epi32(x),
                                        _mm256_mullo_epi32(vdx, step));
          const __m256i vminbw = _mm256_set1_epi32(minboxwidth);
          const __m256i mask_ffff = _mm256_set1_epi32(0x0000ffff);
          const __m256i vscale0 = _mm256_set1_epi32(scaletbl[0]);
          const __m256i vscale1 = _mm256_set1_epi32(scaletbl[1]);
          const uint64_t mask0_val = (1ULL << (minboxwidth * 16)) - 1;
          const uint64_t mask_diff_val = 0xffffULL << (minboxwidth * 16);
          const __m256i vmask0 = _mm256_set1_epi64x((long long)mask0_val);
          const __m256i vmask_diff =
              _mm256_set1_epi64x((long long)mask_diff_val);
          const __m256i dup_q0 =
              _mm256_setr_epi8(0, 0, 0, 0, 0, 0, 0, 0, 8, 8, 8, 8, 8, 8, 8, 8,
                               0, 0, 0, 0, 0, 0, 0, 0, 8, 8, 8, 8, 8, 8, 8, 8);
          const __m256i ramp8 =
              _mm256_setr_epi8(0, 1, 2, 3, 4, 5, 6, 7, 0, 1, 2, 3, 4, 5, 6, 7,
                               0, 1, 2, 3, 4, 5, 6, 7, 0, 1, 2, 3, 4, 5, 6, 7);
          int dx2 = dx << 1;
          for (int it = 0; it < fast_iters; ++it) {
            __m256i xi_cur = _mm256_srli_epi32(vx, 16);
            __m256i xi_nxt = _mm256_srli_epi32(_mm256_add_epi32(vx, vdx), 16);
            vx = _mm256_add_epi32(vx, vdx8);
            __m256i bw = _mm256_sub_epi32(xi_nxt, xi_cur);
            __m256i gt = _mm256_cmpgt_epi32(bw, vminbw);

            int b0 = x >> 16;
            x += dx2;
            int b2 = x >> 16;
            x += dx2;
            __m256i raw_lo = _mm256_inserti128_si256(
                _mm256_castsi128_si256(
                    _mm_loadu_si128((const __m128i*)(src_ptr + b0))),
                _mm_loadu_si128((const __m128i*)(src_ptr + b2)), 1);
            __m256i off_lo = _mm256_slli_si256(
                _mm256_cvtepu32_epi64(_mm256_castsi256_si128(bw)), 8);
            off_lo = _mm256_add_epi8(
                _mm256_shuffle_epi8(_mm256_add_epi8(off_lo, off_lo), dup_q0),
                ramp8);
            raw_lo = _mm256_shuffle_epi8(raw_lo, off_lo);
            __m256i gt64_lo = _mm256_cvtepi32_epi64(_mm256_castsi256_si128(gt));
            raw_lo = _mm256_and_si256(
                raw_lo,
                _mm256_or_si256(vmask0, _mm256_and_si256(gt64_lo, vmask_diff)));
            __m256i s_lo = _mm256_add_epi32(_mm256_and_si256(raw_lo, mask_ffff),
                                            _mm256_srli_epi32(raw_lo, 16));
            s_lo = _mm256_add_epi32(s_lo, _mm256_srli_epi64(s_lo, 32));

            int b4 = x >> 16;
            x += dx2;
            int b6 = x >> 16;
            x += dx2;
            __m256i raw_hi = _mm256_inserti128_si256(
                _mm256_castsi128_si256(
                    _mm_loadu_si128((const __m128i*)(src_ptr + b4))),
                _mm_loadu_si128((const __m128i*)(src_ptr + b6)), 1);
            __m256i off_hi = _mm256_slli_si256(
                _mm256_cvtepu32_epi64(_mm256_extracti128_si256(bw, 1)), 8);
            off_hi = _mm256_add_epi8(
                _mm256_shuffle_epi8(_mm256_add_epi8(off_hi, off_hi), dup_q0),
                ramp8);
            raw_hi = _mm256_shuffle_epi8(raw_hi, off_hi);
            __m256i gt64_hi =
                _mm256_cvtepi32_epi64(_mm256_extracti128_si256(gt, 1));
            raw_hi = _mm256_and_si256(
                raw_hi,
                _mm256_or_si256(vmask0, _mm256_and_si256(gt64_hi, vmask_diff)));
            __m256i s_hi = _mm256_add_epi32(_mm256_and_si256(raw_hi, mask_ffff),
                                            _mm256_srli_epi32(raw_hi, 16));
            s_hi = _mm256_add_epi32(s_hi, _mm256_srli_epi64(s_hi, 32));

            __m256i sum =
                _mm256_permute4x64_epi64(_mm256_castps_si256(_mm256_shuffle_ps(
                                             _mm256_castsi256_ps(s_lo),
                                             _mm256_castsi256_ps(s_hi), 0x88)),
                                         0xd8);
            __m256i vsc = _mm256_blendv_epi8(vscale0, vscale1, gt);
            sum = _mm256_srli_epi32(_mm256_mullo_epi32(sum, vsc), 16);
            __m256i w =
                _mm256_permute4x64_epi64(_mm256_packus_epi32(sum, sum), 0xd8);
            __m128i lo = _mm256_castsi256_si128(w);
            _mm_storel_epi64((__m128i*)dst_ptr, _mm_packus_epi16(lo, lo));
            dst_ptr += 8;
          }
          dst_width -= fast_iters * 8;
        }
      }
    } else if (minboxwidth >= 4 && minboxwidth <= 7 && dst_width >= 4) {
      int64_t first_x3 = (int64_t)x + 3LL * dx;
      if (first_x3 <= limit) {
        int64_t max_iters = (limit - first_x3) / (4LL * dx) + 1;
        int fast_iters = dst_width >> 2;
        if (max_iters < fast_iters) {
          fast_iters = (int)max_iters;
        }
        if (fast_iters > 0) {
          const __m128i step = _mm_setr_epi32(0, 1, 2, 3);
          const __m128i vdx = _mm_set1_epi32(dx);
          const __m128i vdx4 = _mm_slli_epi32(vdx, 2);
          __m128i vx =
              _mm_add_epi32(_mm_set1_epi32(x), _mm_mullo_epi32(vdx, step));
          const __m128i vminbw = _mm_set1_epi32(minboxwidth);
          const __m256i mask_ffff = _mm256_set1_epi32(0x0000ffff);
          const __m128i vscale0 = _mm_set1_epi32(scaletbl[0]);
          const __m128i vscale1 = _mm_set1_epi32(scaletbl[1]);
          const __m256i vmask0 = _mm256_broadcastsi128_si256(
              _mm_loadu_si128((const __m128i*)kBoxMask8[minboxwidth - 4]));
          const __m256i vdiff = _mm256_broadcastsi128_si256(
              _mm_loadu_si128((const __m128i*)kBoxDiff8[minboxwidth - 4]));
          for (int it = 0; it < fast_iters; ++it) {
            __m128i xi_cur = _mm_srli_epi32(vx, 16);
            __m128i xi_nxt = _mm_srli_epi32(_mm_add_epi32(vx, vdx), 16);
            vx = _mm_add_epi32(vx, vdx4);
            __m128i bw = _mm_sub_epi32(xi_nxt, xi_cur);
            __m128i gt = _mm_cmpgt_epi32(bw, vminbw);

            int b0 = x >> 16;
            x += dx;
            int b1 = x >> 16;
            x += dx;
            int b2 = x >> 16;
            x += dx;
            int b3 = x >> 16;
            x += dx;
            __m256i v0 = _mm256_inserti128_si256(
                _mm256_castsi128_si256(
                    _mm_loadu_si128((const __m128i*)(src_ptr + b0))),
                _mm_loadu_si128((const __m128i*)(src_ptr + b1)), 1);
            __m256i v1 = _mm256_inserti128_si256(
                _mm256_castsi128_si256(
                    _mm_loadu_si128((const __m128i*)(src_ptr + b2))),
                _mm_loadu_si128((const __m128i*)(src_ptr + b3)), 1);
            __m256i m01 = _mm256_or_si256(
                vmask0,
                _mm256_and_si256(vdiff, _mm256_inserti128_si256(
                                            _mm256_castsi128_si256(
                                                _mm_shuffle_epi32(gt, 0x00)),
                                            _mm_shuffle_epi32(gt, 0x55), 1)));
            __m256i m23 = _mm256_or_si256(
                vmask0,
                _mm256_and_si256(vdiff, _mm256_inserti128_si256(
                                            _mm256_castsi128_si256(
                                                _mm_shuffle_epi32(gt, 0xaa)),
                                            _mm_shuffle_epi32(gt, 0xff), 1)));
            v0 = _mm256_and_si256(v0, m01);
            v1 = _mm256_and_si256(v1, m23);
            __m256i s0 = _mm256_add_epi32(_mm256_and_si256(v0, mask_ffff),
                                          _mm256_srli_epi32(v0, 16));
            __m256i s1 = _mm256_add_epi32(_mm256_and_si256(v1, mask_ffff),
                                          _mm256_srli_epi32(v1, 16));
            s0 = _mm256_add_epi32(s0, _mm256_shuffle_epi32(s0, 0xee));
            s1 = _mm256_add_epi32(s1, _mm256_shuffle_epi32(s1, 0xee));
            s0 = _mm256_add_epi32(s0, _mm256_shuffle_epi32(s0, 0x55));
            s1 = _mm256_add_epi32(s1, _mm256_shuffle_epi32(s1, 0x55));
            __m256i c = _mm256_unpacklo_epi32(s0, s1);
            __m128i sum = _mm_unpacklo_epi32(_mm256_castsi256_si128(c),
                                             _mm256_extracti128_si256(c, 1));
            __m128i vsc = _mm_blendv_epi8(vscale0, vscale1, gt);
            sum = _mm_srli_epi32(_mm_mullo_epi32(sum, vsc), 16);
            __m128i w = _mm_packus_epi32(sum, sum);
            StoreU32(dst_ptr,
                     (uint32_t)_mm_cvtsi128_si32(_mm_packus_epi16(w, w)));
            dst_ptr += 4;
          }
          dst_width -= fast_iters * 4;
        }
      }
    }
  }

  if (minboxwidth >= 8 && dst_width > 0) {
    int64_t x64 = x;
    while (dst_width > 0) {
      int ix = (int)(x64 >> 16);
      x64 += dx;
      int bw = (int)(x64 >> 16) - ix;
      if (bw < 1) {
        bw = 1;
      }
      int idx = bw - minboxwidth;
      uint32_t sum = SumPixels_AVX2(src_ptr + ix, bw);
      *dst_ptr++ = (uint8_t)((sum * (uint32_t)scaletbl[idx]) >> 16);
      --dst_width;
    }
    return;
  }

  int64_t x64 = x;
  while (dst_width > 0) {
    int ix = (int)(x64 >> 16);
    x64 += dx;
    int bw = (int)(x64 >> 16) - ix;
    if (bw < 1) {
      bw = 1;
    }
    int idx = bw - minboxwidth;
    uint32_t sum = 0u;
    for (int j = 0; j < bw; ++j) {
      sum += src_ptr[ix + j];
    }
    *dst_ptr++ = (uint8_t)((sum * (uint32_t)scaletbl[idx]) >> 16);
    --dst_width;
  }
}
#endif  // HAS_SCALEADDCOLS2_AVX2

#ifdef HAS_SCALEADDCOLS1_16_AVX2
LIBYUV_TARGET_AVX2
void ScaleAddCols1_16_AVX2(int dst_width,
                           int boxheight,
                           int x,
                           int dx,
                           const uint32_t* src_ptr,
                           uint16_t* dst_ptr) {
  int boxwidth = dx >> 16;
  if (boxwidth < 1) {
    boxwidth = 1;
  }
  uint32_t scaleval = 65536u / (uint32_t)(boxwidth * boxheight);
  src_ptr += (x >> 16);
  const __m256i vscale = _mm256_set1_epi32((int)scaleval);

  if (boxwidth == 3) {
    while (dst_width >= 8) {
      __m256i v0 = _mm256_inserti128_si256(
          _mm256_castsi128_si256(_mm_loadu_si128((const __m128i*)src_ptr)),
          _mm_loadu_si128((const __m128i*)(src_ptr + 12)), 1);
      __m256i v1 = _mm256_inserti128_si256(
          _mm256_castsi128_si256(
              _mm_loadu_si128((const __m128i*)(src_ptr + 4))),
          _mm_loadu_si128((const __m128i*)(src_ptr + 16)), 1);
      __m256i v2 = _mm256_inserti128_si256(
          _mm256_castsi128_si256(
              _mm_loadu_si128((const __m128i*)(src_ptr + 8))),
          _mm_loadu_si128((const __m128i*)(src_ptr + 20)), 1);
      src_ptr += 24;
      __m256i a =
          _mm256_add_epi32(_mm256_add_epi32(v0, _mm256_alignr_epi8(v1, v0, 4)),
                           _mm256_alignr_epi8(v1, v0, 8));
      __m256i b =
          _mm256_add_epi32(_mm256_add_epi32(v2, _mm256_alignr_epi8(v2, v1, 8)),
                           _mm256_alignr_epi8(v2, v1, 12));
      __m256i sum = _mm256_castps_si256(_mm256_shuffle_ps(
          _mm256_castsi256_ps(a), _mm256_castsi256_ps(b), 0xcc));
      __m256i res = _mm256_srli_epi32(_mm256_mullo_epi32(sum, vscale), 16);
      __m256i p = _mm256_permute4x64_epi64(_mm256_packus_epi32(res, res), 0xd8);
      _mm_storeu_si128((__m128i*)dst_ptr, _mm256_castsi256_si128(p));
      dst_ptr += 8;
      dst_width -= 8;
    }
  } else if (boxwidth == 2) {
    while (dst_width >= 8) {
      __m256i v0 = _mm256_loadu_si256((const __m256i*)src_ptr);
      __m256i v1 = _mm256_loadu_si256((const __m256i*)(src_ptr + 8));
      src_ptr += 16;
      __m256i sum = _mm256_permute4x64_epi64(_mm256_hadd_epi32(v0, v1), 0xd8);
      __m256i res = _mm256_srli_epi32(_mm256_mullo_epi32(sum, vscale), 16);
      __m256i p = _mm256_permute4x64_epi64(_mm256_packus_epi32(res, res), 0xd8);
      _mm_storeu_si128((__m128i*)dst_ptr, _mm256_castsi256_si128(p));
      dst_ptr += 8;
      dst_width -= 8;
    }
  } else if (boxwidth == 4) {
    const __m128i vscale128 = _mm256_castsi256_si128(vscale);
    while (dst_width >= 4) {
      __m256i v0 = _mm256_loadu_si256((const __m256i*)src_ptr);
      __m256i v1 = _mm256_loadu_si256((const __m256i*)(src_ptr + 8));
      src_ptr += 16;
      __m256i h = _mm256_hadd_epi32(v0, v1);
      h = _mm256_hadd_epi32(h, h);
      __m128i sum = _mm_unpacklo_epi32(_mm256_castsi256_si128(h),
                                       _mm256_extracti128_si256(h, 1));
      __m128i res = _mm_srli_epi32(_mm_mullo_epi32(sum, vscale128), 16);
      _mm_storel_epi64((__m128i*)dst_ptr, _mm_packus_epi32(res, res));
      dst_ptr += 4;
      dst_width -= 4;
    }
  } else if (boxwidth >= 5) {
    while (dst_width > 0) {
      const uint32_t* s = src_ptr;
      int rem = boxwidth;
      __m256i acc = _mm256_setzero_si256();
      while (rem >= 8) {
        acc = _mm256_add_epi32(acc, _mm256_loadu_si256((const __m256i*)s));
        s += 8;
        rem -= 8;
      }
      __m128i acc128 = _mm_add_epi32(_mm256_castsi256_si128(acc),
                                     _mm256_extracti128_si256(acc, 1));
      while (rem >= 4) {
        acc128 = _mm_add_epi32(acc128, _mm_loadu_si128((const __m128i*)s));
        s += 4;
        rem -= 4;
      }
      acc128 = _mm_add_epi32(acc128, _mm_shuffle_epi32(acc128, 0xee));
      acc128 = _mm_add_epi32(acc128, _mm_shuffle_epi32(acc128, 0x55));
      uint32_t sum = (uint32_t)_mm_cvtsi128_si32(acc128);
      while (rem-- > 0) {
        sum += *s++;
      }
      src_ptr += boxwidth;
      *dst_ptr++ = (uint16_t)((sum * scaleval) >> 16);
      --dst_width;
    }
    return;
  }

  while (dst_width > 0) {
    uint32_t sum = 0u;
    for (int j = 0; j < boxwidth; ++j) {
      sum += src_ptr[j];
    }
    src_ptr += boxwidth;
    *dst_ptr++ = (uint16_t)((sum * scaleval) >> 16);
    --dst_width;
  }
}
#endif  // HAS_SCALEADDCOLS1_16_AVX2

#if defined(HAS_SCALEADDCOLS2_16_AVX2) || defined(HAS_SCALEUVADDCOLS_AVX2)
static const uint32_t kMask32_8[16] = {
    0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu,
    0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu,
    0u,          0u,          0u,          0u,
    0u,          0u,          0u,          0u};
#endif

#ifdef HAS_SCALEADDCOLS2_16_AVX2

LIBYUV_TARGET_AVX2
void ScaleAddCols2_16_AVX2(int dst_width,
                           int boxheight,
                           int x,
                           int dx,
                           const uint32_t* src_ptr,
                           uint16_t* dst_ptr) {
  int minboxwidth = dx >> 16;
  int minbw1 = minboxwidth + 1;
  uint32_t scale_rev[2];
  scale_rev[0] = 65536u / (uint32_t)((minbw1 < 1 ? 1 : minbw1) * boxheight);
  scale_rev[1] =
      65536u / (uint32_t)((minboxwidth < 1 ? 1 : minboxwidth) * boxheight);
  int64_t x64 = x;
  int64_t dx64 = dx;

  if (x64 >= 0 && minboxwidth >= 1 && minboxwidth <= 7) {
    const uint32_t* mptr1 = &kMask32_8[7 - minboxwidth];
    int64_t x_end = (x64 + (int64_t)dst_width * dx64) >> 16;
    int64_t limit = (((x_end - 7) << 16) - 1) - dx64;
    while (dst_width >= 2 && x64 <= limit) {
      int ix0 = (int)(x64 >> 16);
      x64 += dx64;
      int ix1 = (int)(x64 >> 16);
      int idx0 = minbw1 - (ix1 - ix0);
      x64 += dx64;
      int ix2 = (int)(x64 >> 16);
      int idx1 = minbw1 - (ix2 - ix1);

      __m256i v0 =
          _mm256_and_si256(_mm256_loadu_si256((const __m256i*)(src_ptr + ix0)),
                           _mm256_loadu_si256((const __m256i*)(mptr1 + idx0)));
      __m256i v1 =
          _mm256_and_si256(_mm256_loadu_si256((const __m256i*)(src_ptr + ix1)),
                           _mm256_loadu_si256((const __m256i*)(mptr1 + idx1)));
      __m256i h = _mm256_hadd_epi32(v0, v1);
      __m128i s = _mm_add_epi32(_mm256_castsi256_si128(h),
                                _mm256_extracti128_si256(h, 1));
      s = _mm_hadd_epi32(s, s);
      __m128i sc =
          _mm_setr_epi32((int)scale_rev[idx0], (int)scale_rev[idx1], 0, 0);
      __m128i res = _mm_srli_epi32(_mm_mullo_epi32(s, sc), 16);
      StoreU32(dst_ptr,
               (uint32_t)_mm_cvtsi128_si32(_mm_packus_epi32(res, res)));
      dst_ptr += 2;
      dst_width -= 2;
    }
  } else if (x64 >= 0 && minboxwidth >= 8) {
    while (dst_width > 0) {
      int ix = (int)(x64 >> 16);
      x64 += dx64;
      int bw = (int)(x64 >> 16) - ix;
      int idx = minbw1 - bw;
      const uint32_t* s = src_ptr + ix;
      int rem = bw;
      __m256i acc = _mm256_setzero_si256();
      while (rem >= 8) {
        acc = _mm256_add_epi32(acc, _mm256_loadu_si256((const __m256i*)s));
        s += 8;
        rem -= 8;
      }
      __m128i acc128 = _mm_add_epi32(_mm256_castsi256_si128(acc),
                                     _mm256_extracti128_si256(acc, 1));
      while (rem >= 4) {
        acc128 = _mm_add_epi32(acc128, _mm_loadu_si128((const __m128i*)s));
        s += 4;
        rem -= 4;
      }
      acc128 = _mm_add_epi32(acc128, _mm_shuffle_epi32(acc128, 0xee));
      acc128 = _mm_add_epi32(acc128, _mm_shuffle_epi32(acc128, 0x55));
      uint32_t sum = (uint32_t)_mm_cvtsi128_si32(acc128);
      while (rem-- > 0) {
        sum += *s++;
      }
      *dst_ptr++ = (uint16_t)((sum * scale_rev[idx]) >> 16);
      --dst_width;
    }
    return;
  }

  while (dst_width > 0) {
    int ix = (int)(x64 >> 16);
    x64 += dx64;
    int bw = (int)(x64 >> 16) - ix;
    bw = bw < 1 ? 1 : bw;
    int idx = bw <= minboxwidth ? 1 : 0;
    uint32_t sum = 0u;
    for (int j = 0; j < bw; ++j) {
      sum += src_ptr[ix + j];
    }
    *dst_ptr++ = (uint16_t)((sum * scale_rev[idx]) >> 16);
    --dst_width;
  }
}
#endif  // HAS_SCALEADDCOLS2_16_AVX2

#ifdef HAS_SCALEUVADDCOLS_AVX2
LIBYUV_TARGET_AVX2
void ScaleUVAddCols_AVX2(int dst_width,
                         int boxheight,
                         int x,
                         int dx,
                         const uint16_t* src_uv,
                         uint8_t* dst_uv) {
  if (dst_width <= 0) {
    return;
  }
  int minbw = dx >> 16;
  if (x < 0 || dx <= 0 || minbw < 1) {
    ScaleUVAddCols_C(dst_width, boxheight, x, dx, src_uv, dst_uv);
    return;
  }
  int64_t x64 = x;
  int64_t dx64 = dx;
  int64_t x_end_fp = x64 + (int64_t)dst_width * dx64;
  if (minbw <= 7 && x_end_fp > 0x7fffffffLL) {
    ScaleUVAddCols_C(dst_width, boxheight, x, dx, src_uv, dst_uv);
    return;
  }
  int minbw1 = minbw + 1;
  uint32_t scale_rev[2];
  scale_rev[0] = 65536u / (uint32_t)(minbw1 * boxheight);
  scale_rev[1] = 65536u / (uint32_t)(minbw * boxheight);
  const __m128i kPack = _mm_cvtsi32_si128(0x0602);
  if (minbw <= 7) {
    int64_t x_end = x_end_fp >> 16;
    if (x_end >= 8) {
      int64_t limit = ((x_end - 7) << 16) - 1;
      const uint32_t* mptr1 = &kMask32_8[7 - minbw];
      while (dst_width > 0 && x64 <= limit) {
        int ix = (int)(x64 >> 16);
        x64 += dx64;
        int bw = (int)(x64 >> 16) - ix;
        int idx = minbw1 - bw;
        __m256i v = _mm256_and_si256(
            _mm256_loadu_si256((const __m256i*)(src_uv + (ptrdiff_t)ix * 2)),
            _mm256_loadu_si256((const __m256i*)(mptr1 + idx)));
        __m128i s = _mm_add_epi16(_mm256_castsi256_si128(v),
                                  _mm256_extracti128_si256(v, 1));
        s = _mm_add_epi16(s, _mm_shuffle_epi32(s, 0x4e));
        s = _mm_add_epi16(s, _mm_shuffle_epi32(s, 0x55));
        __m128i sc = _mm_set1_epi32((int)scale_rev[idx]);
        __m128i r =
            _mm_shuffle_epi8(_mm_mullo_epi32(_mm_cvtepu16_epi32(s), sc), kPack);
        uint32_t uv = (uint32_t)_mm_cvtsi128_si32(r);
        dst_uv[0] = (uint8_t)uv;
        dst_uv[1] = (uint8_t)(uv >> 8);
        dst_uv += 2;
        --dst_width;
      }
    }
  } else {
    while (dst_width > 0) {
      int ix = (int)(x64 >> 16);
      x64 += dx64;
      int bw = (int)(x64 >> 16) - ix;
      int idx = minbw1 - bw;
      const uint16_t* p = src_uv + (ptrdiff_t)ix * 2;
      int rem = bw;
      __m256i acc = _mm256_setzero_si256();
      while (rem >= 8) {
        acc = _mm256_add_epi16(acc, _mm256_loadu_si256((const __m256i*)p));
        p += 16;
        rem -= 8;
      }
      __m128i s = _mm_add_epi16(_mm256_castsi256_si128(acc),
                                _mm256_extracti128_si256(acc, 1));
      if (rem >= 4) {
        s = _mm_add_epi16(s, _mm_loadu_si128((const __m128i*)p));
        p += 8;
        rem -= 4;
      }
      s = _mm_add_epi16(s, _mm_shuffle_epi32(s, 0x4e));
      s = _mm_add_epi16(s, _mm_shuffle_epi32(s, 0x55));
      while (rem-- > 0) {
        s = _mm_add_epi16(s, _mm_cvtsi32_si128((int)LoadU32(p)));
        p += 2;
      }
      __m128i sc = _mm_set1_epi32((int)scale_rev[idx]);
      __m128i r =
          _mm_shuffle_epi8(_mm_mullo_epi32(_mm_cvtepu16_epi32(s), sc), kPack);
      uint32_t uv = (uint32_t)_mm_cvtsi128_si32(r);
      dst_uv[0] = (uint8_t)uv;
      dst_uv[1] = (uint8_t)(uv >> 8);
      dst_uv += 2;
      --dst_width;
    }
  }
  _mm256_zeroupper();
  if (dst_width > 0) {
    ScaleUVAddCols_C(dst_width, boxheight, (int)x64, dx, src_uv, dst_uv);
  }
}
#endif  // HAS_SCALEUVADDCOLS_AVX2

#ifdef HAS_SCALEUVADDCOLS_16_AVX2
static const uint64_t kMask64_4[7] = {~0ULL, ~0ULL, ~0ULL, ~0ULL,
                                      0ULL,  0ULL,  0ULL};

LIBYUV_TARGET_AVX2
void ScaleUVAddCols_16_AVX2(int dst_width,
                            int boxheight,
                            int x,
                            int dx,
                            const uint32_t* src_uv,
                            uint16_t* dst_uv) {
  if (dst_width <= 0) {
    return;
  }
  int minbw = dx >> 16;
  if (x < 0 || dx <= 0 || minbw < 1) {
    ScaleUVAddCols_16_C(dst_width, boxheight, x, dx, src_uv, dst_uv);
    return;
  }
  int64_t x64 = x;
  int64_t dx64 = dx;
  int64_t x_end_fp = x64 + (int64_t)dst_width * dx64;
  if (minbw <= 3 && x_end_fp > 0x7fffffffLL) {
    ScaleUVAddCols_16_C(dst_width, boxheight, x, dx, src_uv, dst_uv);
    return;
  }
  int minbw1 = minbw + 1;
  uint32_t scale_rev[2];
  scale_rev[0] = 65536u / (uint32_t)(minbw1 * boxheight);
  scale_rev[1] = 65536u / (uint32_t)(minbw * boxheight);
  const __m128i kPack = _mm_cvtsi32_si128(0x07060302);
  if (minbw <= 3) {
    int64_t x_end = x_end_fp >> 16;
    if (x_end >= 4) {
      int64_t limit = ((x_end - 3) << 16) - 1;
      const uint64_t* mptr1 = &kMask64_4[3 - minbw];
      while (dst_width > 0 && x64 <= limit) {
        int ix = (int)(x64 >> 16);
        x64 += dx64;
        int bw = (int)(x64 >> 16) - ix;
        int idx = minbw1 - bw;
        __m256i v = _mm256_and_si256(
            _mm256_loadu_si256((const __m256i*)(src_uv + (ptrdiff_t)ix * 2)),
            _mm256_loadu_si256((const __m256i*)(mptr1 + idx)));
        __m128i s = _mm_add_epi32(_mm256_castsi256_si128(v),
                                  _mm256_extracti128_si256(v, 1));
        s = _mm_add_epi32(s, _mm_shuffle_epi32(s, 0x4e));
        __m128i sc = _mm_set1_epi32((int)scale_rev[idx]);
        __m128i r = _mm_shuffle_epi8(_mm_mullo_epi32(s, sc), kPack);
        StoreU32(dst_uv, (uint32_t)_mm_cvtsi128_si32(r));
        dst_uv += 2;
        --dst_width;
      }
    }
  } else {
    while (dst_width > 0) {
      int ix = (int)(x64 >> 16);
      x64 += dx64;
      int bw = (int)(x64 >> 16) - ix;
      int idx = minbw1 - bw;
      const uint32_t* p = src_uv + (ptrdiff_t)ix * 2;
      int rem = bw;
      __m256i acc = _mm256_setzero_si256();
      while (rem >= 4) {
        acc = _mm256_add_epi32(acc, _mm256_loadu_si256((const __m256i*)p));
        p += 8;
        rem -= 4;
      }
      __m128i s = _mm_add_epi32(_mm256_castsi256_si128(acc),
                                _mm256_extracti128_si256(acc, 1));
      if (rem >= 2) {
        s = _mm_add_epi32(s, _mm_loadu_si128((const __m128i*)p));
        p += 4;
        rem -= 2;
      }
      s = _mm_add_epi32(s, _mm_shuffle_epi32(s, 0x4e));
      if (rem > 0) {
        s = _mm_add_epi32(s, _mm_loadl_epi64((const __m128i*)p));
      }
      __m128i sc = _mm_set1_epi32((int)scale_rev[idx]);
      __m128i r = _mm_shuffle_epi8(_mm_mullo_epi32(s, sc), kPack);
      StoreU32(dst_uv, (uint32_t)_mm_cvtsi128_si32(r));
      dst_uv += 2;
      --dst_width;
    }
  }
  _mm256_zeroupper();
  if (dst_width > 0) {
    ScaleUVAddCols_16_C(dst_width, boxheight, (int)x64, dx, src_uv, dst_uv);
  }
}
#endif  // HAS_SCALEUVADDCOLS_16_AVX2

#ifdef HAS_SCALEADDCOLS_LARGE_AVX2
LIBYUV_TARGET_AVX2
void ScaleAddCols_Large_AVX2(int dst_width,
                             int boxheight,
                             int x,
                             int dx,
                             int channels,
                             const uint32_t* src_ptr,
                             uint8_t* dst_ptr) {
  assert(channels == 1 || channels == 2);
  uint64_t ux = (uint32_t)x;
  uint64_t udx = (uint32_t)dx;
  SIMD_ALIGNED(uint64_t lane_sums[2]);
  if (channels == 1) {
    for (int i = 0; i < dst_width; ++i) {
      int ix = (int)(ux >> 16);
      ux += udx;
      int bw = (int)(ux >> 16) - ix;
      bw = bw < 1 ? 1 : bw;
      uint64_t area = (uint64_t)bw * (uint64_t)boxheight;
      const uint32_t* p = src_ptr + ix;
      int rem = bw;
      __m256i acc0 = _mm256_setzero_si256();
      __m256i acc1 = _mm256_setzero_si256();
      while (rem >= 8) {
        acc0 = _mm256_add_epi64(
            acc0, _mm256_cvtepu32_epi64(_mm_loadu_si128((const __m128i*)p)));
        acc1 = _mm256_add_epi64(
            acc1,
            _mm256_cvtepu32_epi64(_mm_loadu_si128((const __m128i*)(p + 4))));
        p += 8;
        rem -= 8;
      }
      acc0 = _mm256_add_epi64(acc0, acc1);
      __m128i s = _mm_add_epi64(_mm256_castsi256_si128(acc0),
                                _mm256_extracti128_si256(acc0, 1));
      _mm_store_si128((__m128i*)lane_sums, s);
      uint64_t sum = lane_sums[0] + lane_sums[1];
      while (rem-- > 0) {
        sum += *p++;
      }
      *dst_ptr++ = (uint8_t)((sum + area / 2) / area);
    }
  } else {
    for (int i = 0; i < dst_width; ++i) {
      int ix = (int)(ux >> 16);
      ux += udx;
      int bw = (int)(ux >> 16) - ix;
      bw = bw < 1 ? 1 : bw;
      uint64_t area = (uint64_t)bw * (uint64_t)boxheight;
      const uint32_t* p = src_ptr + (ptrdiff_t)ix * 2;
      int rem = bw;
      __m256i acc0 = _mm256_setzero_si256();
      __m256i acc1 = _mm256_setzero_si256();
      while (rem >= 4) {
        acc0 = _mm256_add_epi64(
            acc0, _mm256_cvtepu32_epi64(_mm_loadu_si128((const __m128i*)p)));
        acc1 = _mm256_add_epi64(
            acc1,
            _mm256_cvtepu32_epi64(_mm_loadu_si128((const __m128i*)(p + 4))));
        p += 8;
        rem -= 4;
      }
      acc0 = _mm256_add_epi64(acc0, acc1);
      __m128i s = _mm_add_epi64(_mm256_castsi256_si128(acc0),
                                _mm256_extracti128_si256(acc0, 1));
      _mm_store_si128((__m128i*)lane_sums, s);
      uint64_t sum_u = lane_sums[0];
      uint64_t sum_v = lane_sums[1];
      while (rem-- > 0) {
        sum_u += p[0];
        sum_v += p[1];
        p += 2;
      }
      *dst_ptr++ = (uint8_t)((sum_u + area / 2) / area);
      *dst_ptr++ = (uint8_t)((sum_v + area / 2) / area);
    }
  }
}
#endif  // HAS_SCALEADDCOLS_LARGE_AVX2

#ifdef HAS_SCALEADDCOLS_LARGE_16_AVX2
LIBYUV_TARGET_AVX2
void ScaleAddCols_Large_16_AVX2(int dst_width,
                                int boxheight,
                                int x,
                                int dx,
                                int channels,
                                const uint32_t* src_ptr,
                                uint16_t* dst_ptr) {
  assert(channels == 1 || channels == 2);
  uint64_t ux = (uint32_t)x;
  uint64_t udx = (uint32_t)dx;
  SIMD_ALIGNED(uint64_t lane_sums[2]);
  if (channels == 1) {
    for (int i = 0; i < dst_width; ++i) {
      int ix = (int)(ux >> 16);
      ux += udx;
      int bw = (int)(ux >> 16) - ix;
      bw = bw < 1 ? 1 : bw;
      uint64_t area = (uint64_t)bw * (uint64_t)boxheight;
      const uint32_t* p = src_ptr + ix;
      int rem = bw;
      __m256i acc0 = _mm256_setzero_si256();
      __m256i acc1 = _mm256_setzero_si256();
      while (rem >= 8) {
        acc0 = _mm256_add_epi64(
            acc0, _mm256_cvtepu32_epi64(_mm_loadu_si128((const __m128i*)p)));
        acc1 = _mm256_add_epi64(
            acc1,
            _mm256_cvtepu32_epi64(_mm_loadu_si128((const __m128i*)(p + 4))));
        p += 8;
        rem -= 8;
      }
      acc0 = _mm256_add_epi64(acc0, acc1);
      __m128i s = _mm_add_epi64(_mm256_castsi256_si128(acc0),
                                _mm256_extracti128_si256(acc0, 1));
      _mm_store_si128((__m128i*)lane_sums, s);
      uint64_t sum = lane_sums[0] + lane_sums[1];
      while (rem-- > 0) {
        sum += *p++;
      }
      *dst_ptr++ = (uint16_t)((sum + area / 2) / area);
    }
  } else {
    for (int i = 0; i < dst_width; ++i) {
      int ix = (int)(ux >> 16);
      ux += udx;
      int bw = (int)(ux >> 16) - ix;
      bw = bw < 1 ? 1 : bw;
      uint64_t area = (uint64_t)bw * (uint64_t)boxheight;
      const uint32_t* p = src_ptr + (ptrdiff_t)ix * 2;
      int rem = bw;
      __m256i acc0 = _mm256_setzero_si256();
      __m256i acc1 = _mm256_setzero_si256();
      while (rem >= 4) {
        acc0 = _mm256_add_epi64(
            acc0, _mm256_cvtepu32_epi64(_mm_loadu_si128((const __m128i*)p)));
        acc1 = _mm256_add_epi64(
            acc1,
            _mm256_cvtepu32_epi64(_mm_loadu_si128((const __m128i*)(p + 4))));
        p += 8;
        rem -= 4;
      }
      acc0 = _mm256_add_epi64(acc0, acc1);
      __m128i s = _mm_add_epi64(_mm256_castsi256_si128(acc0),
                                _mm256_extracti128_si256(acc0, 1));
      _mm_store_si128((__m128i*)lane_sums, s);
      uint64_t sum_u = lane_sums[0];
      uint64_t sum_v = lane_sums[1];
      while (rem-- > 0) {
        sum_u += p[0];
        sum_v += p[1];
        p += 2;
      }
      *dst_ptr++ = (uint16_t)((sum_u + area / 2) / area);
      *dst_ptr++ = (uint16_t)((sum_v + area / 2) / area);
    }
  }
}
#endif  // HAS_SCALEADDCOLS_LARGE_16_AVX2

#if defined(HAS_SCALEADDCOLS1_AVX512BW) || defined(HAS_SCALEADDCOLS2_AVX512BW)
static const uint8_t kSequence0_15[16] = {0, 1, 2,  3,  4,  5,  6,  7,
                                          8, 9, 10, 11, 12, 13, 14, 15};
#endif

#ifdef HAS_SCALEADDCOLS1_AVX512BW
LIBYUV_TARGET_AVX512BW
void ScaleAddCols1_AVX512BW(int dst_width,
                            int boxheight,
                            int x,
                            int dx,
                            const uint16_t* src_ptr,
                            uint8_t* dst_ptr) {
  int boxwidth = dx >> 16;
  if (boxwidth < 1) {
    boxwidth = 1;
  }
  int scaleval = 65536 / (boxwidth * boxheight);
  src_ptr += (x >> 16);
  const __m512i mask_ffff = _mm512_set1_epi32(0x0000ffff);
  const __m512i vscale = _mm512_set1_epi32(scaleval);
  if (boxwidth <= 4) {
    __m512i seq =
        _mm512_cvtepu8_epi32(_mm_loadu_si128((const __m128i*)kSequence0_15));
    seq = _mm512_or_si512(seq, _mm512_slli_epi32(seq, 16));
    __m512i vbw = _mm512_set1_epi16((int16_t)boxwidth);
    __m512i base = _mm512_mullo_epi16(seq, vbw);
    __m512i c01 = _mm512_set1_epi32(0x00010000);
    __m512i c23 = _mm512_set1_epi32(0x00030002);
    __m512i idx01 = _mm512_add_epi16(base, c01);
    __m512i idx23 = _mm512_add_epi16(base, c23);
    __mmask32 k2 = _mm512_cmpgt_epu16_mask(vbw, c01);
    __mmask32 k3 = _mm512_cmpgt_epu16_mask(vbw, c23);
    int span = boxwidth * 16;
    uint64_t m64 = (span >= 64) ? ~0ULL : ((1ULL << span) - 1);
    __mmask32 k1 = (__mmask32)m64;
    __mmask32 k4 = (__mmask32)(m64 >> 32);
    while (dst_width >= 16) {
      __m512i s0 = _mm512_maskz_loadu_epi16(k1, src_ptr);
      __m512i s1 = _mm512_maskz_loadu_epi16(k4, src_ptr + 32);
      src_ptr += span;
      __m512i p01 = _mm512_maskz_permutex2var_epi16(k2, s0, idx01, s1);
      __m512i p23 = _mm512_maskz_permutex2var_epi16(k3, s0, idx23, s1);
      __m512i sum01 = _mm512_add_epi32(_mm512_and_si512(p01, mask_ffff),
                                       _mm512_srli_epi32(p01, 16));
      __m512i sum23 = _mm512_add_epi32(_mm512_and_si512(p23, mask_ffff),
                                       _mm512_srli_epi32(p23, 16));
      __m512i sum = _mm512_add_epi32(sum01, sum23);
      sum = _mm512_srli_epi32(_mm512_mullo_epi32(sum, vscale), 16);
      _mm_storeu_si128((__m128i*)dst_ptr, _mm512_cvtepi32_epi8(sum));
      dst_ptr += 16;
      dst_width -= 16;
    }
    if (dst_width > 0) {
      int rem_span = dst_width * boxwidth;
      uint64_t rm64 = (rem_span >= 64) ? ~0ULL : ((1ULL << rem_span) - 1);
      __m512i s0 = _mm512_maskz_loadu_epi16((__mmask32)rm64, src_ptr);
      __m512i s1 =
          _mm512_maskz_loadu_epi16((__mmask32)(rm64 >> 32), src_ptr + 32);
      __m512i p01 = _mm512_maskz_permutex2var_epi16(k2, s0, idx01, s1);
      __m512i p23 = _mm512_maskz_permutex2var_epi16(k3, s0, idx23, s1);
      __m512i sum01 = _mm512_add_epi32(_mm512_and_si512(p01, mask_ffff),
                                       _mm512_srli_epi32(p01, 16));
      __m512i sum23 = _mm512_add_epi32(_mm512_and_si512(p23, mask_ffff),
                                       _mm512_srli_epi32(p23, 16));
      __m512i sum = _mm512_add_epi32(sum01, sum23);
      sum = _mm512_srli_epi32(_mm512_mullo_epi32(sum, vscale), 16);
      __mmask16 km = (__mmask16)((1U << dst_width) - 1);
      // Use _mm_mask_storeu_epi8 instead of _mm512_mask_cvtepi32_storeu_epi8
      // because LLVM MSan does not instrument @llvm.x86.avx512.mask.pmov.db.mem
      // to unpoison destination shadow memory.
      _mm_mask_storeu_epi8(dst_ptr, km, _mm512_cvtepi32_epi8(sum));
    }
  } else if (boxwidth <= 8) {
    __m512i seq =
        _mm512_cvtepu8_epi64(_mm_loadu_si128((const __m128i*)kSequence0_15));
    seq = _mm512_or_si512(seq, _mm512_slli_epi64(seq, 16));
    seq = _mm512_or_si512(seq, _mm512_slli_epi64(seq, 32));
    __m512i vbw = _mm512_set1_epi16((int16_t)boxwidth);
    __m512i base = _mm512_mullo_epi16(seq, vbw);
    __m512i c03 = _mm512_set1_epi64(0x0003000200010000ULL);
    __m512i c47 = _mm512_set1_epi64(0x0007000600050004ULL);
    __m512i idx03 = _mm512_add_epi16(base, c03);
    __m512i idx47 = _mm512_add_epi16(base, c47);
    __mmask32 k3 = _mm512_cmpgt_epu16_mask(vbw, c47);
    int span = boxwidth * 8;
    uint64_t m64 = (span >= 64) ? ~0ULL : ((1ULL << span) - 1);
    __mmask32 k1 = (__mmask32)m64;
    __mmask32 k4 = (__mmask32)(m64 >> 32);
    while (dst_width >= 8) {
      __m512i s0 = _mm512_maskz_loadu_epi16(k1, src_ptr);
      __m512i s1 = _mm512_maskz_loadu_epi16(k4, src_ptr + 32);
      src_ptr += span;
      __m512i p03 = _mm512_permutex2var_epi16(s0, idx03, s1);
      __m512i p47 = _mm512_maskz_permutex2var_epi16(k3, s0, idx47, s1);
      __m512i sum03 = _mm512_add_epi32(_mm512_and_si512(p03, mask_ffff),
                                       _mm512_srli_epi32(p03, 16));
      __m512i sum47 = _mm512_add_epi32(_mm512_and_si512(p47, mask_ffff),
                                       _mm512_srli_epi32(p47, 16));
      __m512i sum = _mm512_add_epi32(sum03, sum47);
      sum = _mm512_add_epi32(sum, _mm512_srli_epi64(sum, 32));
      sum = _mm512_srli_epi32(_mm512_mullo_epi32(sum, vscale), 16);
      _mm_storel_epi64((__m128i*)dst_ptr, _mm512_cvtepi64_epi8(sum));
      dst_ptr += 8;
      dst_width -= 8;
    }
    if (dst_width > 0) {
      int rem_span = dst_width * boxwidth;
      uint64_t rm64 = (rem_span >= 64) ? ~0ULL : ((1ULL << rem_span) - 1);
      __m512i s0 = _mm512_maskz_loadu_epi16((__mmask32)rm64, src_ptr);
      __m512i s1 =
          _mm512_maskz_loadu_epi16((__mmask32)(rm64 >> 32), src_ptr + 32);
      __m512i p03 = _mm512_permutex2var_epi16(s0, idx03, s1);
      __m512i p47 = _mm512_maskz_permutex2var_epi16(k3, s0, idx47, s1);
      __m512i sum03 = _mm512_add_epi32(_mm512_and_si512(p03, mask_ffff),
                                       _mm512_srli_epi32(p03, 16));
      __m512i sum47 = _mm512_add_epi32(_mm512_and_si512(p47, mask_ffff),
                                       _mm512_srli_epi32(p47, 16));
      __m512i sum = _mm512_add_epi32(sum03, sum47);
      sum = _mm512_add_epi32(sum, _mm512_srli_epi64(sum, 32));
      sum = _mm512_srli_epi32(_mm512_mullo_epi32(sum, vscale), 16);
      __mmask8 km = (__mmask8)((1U << dst_width) - 1);
      // Use _mm_mask_storeu_epi8 instead of _mm512_mask_cvtepi64_storeu_epi8
      // because LLVM MSan does not instrument @llvm.x86.avx512.mask.pmov.qb.mem
      // to unpoison destination shadow memory.
      _mm_mask_storeu_epi8(dst_ptr, km, _mm512_cvtepi64_epi8(sum));
    }
  } else {
    int rem = boxwidth & 31;
    __mmask32 k1 = (__mmask32)((1ULL << rem) - 1);
    while (dst_width > 0) {
      __m512i acc = _mm512_setzero_si512();
      const uint16_t* p = src_ptr;
      src_ptr += boxwidth;
      int n = boxwidth;
      while (n >= 32) {
        __m512i s = _mm512_loadu_si512((const __m512i*)p);
        p += 32;
        acc = _mm512_add_epi32(acc,
                               _mm512_add_epi32(_mm512_and_si512(s, mask_ffff),
                                                _mm512_srli_epi32(s, 16)));
        n -= 32;
      }
      if (n > 0) {
        __m512i s = _mm512_maskz_loadu_epi16(k1, p);
        acc = _mm512_add_epi32(acc,
                               _mm512_add_epi32(_mm512_and_si512(s, mask_ffff),
                                                _mm512_srli_epi32(s, 16)));
      }
      uint32_t total = (uint32_t)_mm512_reduce_add_epi32(acc);
      *dst_ptr++ = (uint8_t)((total * (uint32_t)scaleval) >> 16);
      --dst_width;
    }
  }
}
#endif  // HAS_SCALEADDCOLS1_AVX512BW

#ifdef HAS_SCALEADDCOLS2_AVX512BW
LIBYUV_TARGET_AVX512BW
void ScaleAddCols2_AVX512BW(int dst_width,
                            int boxheight,
                            int x,
                            int dx,
                            const uint16_t* src_ptr,
                            uint8_t* dst_ptr) {
  int minboxwidth = dx >> 16;
  int scale0 = 65536 / ((minboxwidth < 1 ? 1 : minboxwidth) * boxheight);
  int scale1 =
      65536 / (((minboxwidth + 1) < 1 ? 1 : (minboxwidth + 1)) * boxheight);
  const __m512i mask_ffff = _mm512_set1_epi32(0x0000ffff);
  const __m512i vscale0 = _mm512_set1_epi32(scale0);
  const __m512i vscale1 = _mm512_set1_epi32(scale1);
  if (minboxwidth >= 1 && minboxwidth <= 3) {
    __m512i seq =
        _mm512_cvtepu8_epi32(_mm_loadu_si128((const __m128i*)kSequence0_15));
    __m512i vdx = _mm512_set1_epi32(dx);
    __m512i step0 = _mm512_mullo_epi32(seq, vdx);
    __m512i step1 = _mm512_add_epi32(step0, vdx);
    __m512i c01 = _mm512_set1_epi32(0x00010000);
    __m512i c23 = _mm512_set1_epi32(0x00030002);
    __m512i vminbw = _mm512_set1_epi32(minboxwidth);
    while (dst_width >= 16) {
      int base_ix = x >> 16;
      __m512i xfrac = _mm512_set1_epi32(x & 0xffff);
      x += dx * 16;
      int span = (x >> 16) - base_ix;
      uint64_t m64 = (span >= 64) ? ~0ULL : ((1ULL << span) - 1);
      __m512i s0 = _mm512_maskz_loadu_epi16((__mmask32)m64, src_ptr + base_ix);
      __m512i s1 = _mm512_maskz_loadu_epi16((__mmask32)(m64 >> 32),
                                            src_ptr + base_ix + 32);
      __m512i ix0 = _mm512_srli_epi32(_mm512_add_epi32(xfrac, step0), 16);
      __m512i ix1 = _mm512_srli_epi32(_mm512_add_epi32(xfrac, step1), 16);
      __m512i bw = _mm512_sub_epi32(ix1, ix0);
      __mmask16 k4 = _mm512_cmpgt_epi32_mask(bw, vminbw);
      __m512i ix0_16 = _mm512_or_si512(ix0, _mm512_slli_epi32(ix0, 16));
      __m512i bw_16 = _mm512_or_si512(bw, _mm512_slli_epi32(bw, 16));
      __m512i idx01 = _mm512_add_epi16(ix0_16, c01);
      __m512i idx23 = _mm512_add_epi16(ix0_16, c23);
      __mmask32 k2 = _mm512_cmpgt_epu16_mask(bw_16, c01);
      __mmask32 k3 = _mm512_cmpgt_epu16_mask(bw_16, c23);
      __m512i p01 = _mm512_maskz_permutex2var_epi16(k2, s0, idx01, s1);
      __m512i p23 = _mm512_maskz_permutex2var_epi16(k3, s0, idx23, s1);
      __m512i sum01 = _mm512_add_epi32(_mm512_and_si512(p01, mask_ffff),
                                       _mm512_srli_epi32(p01, 16));
      __m512i sum23 = _mm512_add_epi32(_mm512_and_si512(p23, mask_ffff),
                                       _mm512_srli_epi32(p23, 16));
      __m512i sum = _mm512_add_epi32(sum01, sum23);
      __m512i vsc = _mm512_mask_blend_epi32(k4, vscale0, vscale1);
      sum = _mm512_srli_epi32(_mm512_mullo_epi32(sum, vsc), 16);
      _mm_storeu_si128((__m128i*)dst_ptr, _mm512_cvtepi32_epi8(sum));
      dst_ptr += 16;
      dst_width -= 16;
    }
    if (dst_width > 0) {
      int base_ix = x >> 16;
      __m512i xfrac = _mm512_set1_epi32(x & 0xffff);
      int end_x = x + dx * dst_width;
      int span = (end_x >> 16) - base_ix;
      uint64_t m64 = (span >= 64) ? ~0ULL : ((1ULL << span) - 1);
      __m512i s0 = _mm512_maskz_loadu_epi16((__mmask32)m64, src_ptr + base_ix);
      __m512i s1 = _mm512_maskz_loadu_epi16((__mmask32)(m64 >> 32),
                                            src_ptr + base_ix + 32);
      __m512i ix0 = _mm512_srli_epi32(_mm512_add_epi32(xfrac, step0), 16);
      __m512i ix1 = _mm512_srli_epi32(_mm512_add_epi32(xfrac, step1), 16);
      __m512i bw = _mm512_sub_epi32(ix1, ix0);
      __mmask16 k4 = _mm512_cmpgt_epi32_mask(bw, vminbw);
      __m512i ix0_16 = _mm512_or_si512(ix0, _mm512_slli_epi32(ix0, 16));
      __m512i bw_16 = _mm512_or_si512(bw, _mm512_slli_epi32(bw, 16));
      __m512i idx01 = _mm512_add_epi16(ix0_16, c01);
      __m512i idx23 = _mm512_add_epi16(ix0_16, c23);
      __mmask32 k2 = _mm512_cmpgt_epu16_mask(bw_16, c01);
      __mmask32 k3 = _mm512_cmpgt_epu16_mask(bw_16, c23);
      __m512i p01 = _mm512_maskz_permutex2var_epi16(k2, s0, idx01, s1);
      __m512i p23 = _mm512_maskz_permutex2var_epi16(k3, s0, idx23, s1);
      __m512i sum01 = _mm512_add_epi32(_mm512_and_si512(p01, mask_ffff),
                                       _mm512_srli_epi32(p01, 16));
      __m512i sum23 = _mm512_add_epi32(_mm512_and_si512(p23, mask_ffff),
                                       _mm512_srli_epi32(p23, 16));
      __m512i sum = _mm512_add_epi32(sum01, sum23);
      __m512i vsc = _mm512_mask_blend_epi32(k4, vscale0, vscale1);
      sum = _mm512_srli_epi32(_mm512_mullo_epi32(sum, vsc), 16);
      __mmask16 km = (__mmask16)((1U << dst_width) - 1);
      // Use _mm_mask_storeu_epi8 instead of _mm512_mask_cvtepi32_storeu_epi8
      // because LLVM MSan does not instrument @llvm.x86.avx512.mask.pmov.db.mem
      // to unpoison destination shadow memory.
      _mm_mask_storeu_epi8(dst_ptr, km, _mm512_cvtepi32_epi8(sum));
    }
  } else if (minboxwidth >= 4 && minboxwidth <= 7) {
    __m512i seq =
        _mm512_cvtepu8_epi64(_mm_loadu_si128((const __m128i*)kSequence0_15));
    __m512i vdx = _mm512_set1_epi64(dx);
    __m512i step0 = _mm512_mullo_epi32(seq, vdx);
    __m512i step1 = _mm512_add_epi64(step0, vdx);
    __m512i c03 = _mm512_set1_epi64(0x0003000200010000ULL);
    __m512i c47 = _mm512_set1_epi64(0x0007000600050004ULL);
    __m512i vminbw = _mm512_set1_epi64(minboxwidth);
    while (dst_width >= 8) {
      int base_ix = x >> 16;
      __m512i xfrac = _mm512_set1_epi64(x & 0xffff);
      x += dx * 8;
      int span = (x >> 16) - base_ix;
      uint64_t m64 = (span >= 64) ? ~0ULL : ((1ULL << span) - 1);
      __m512i s0 = _mm512_maskz_loadu_epi16((__mmask32)m64, src_ptr + base_ix);
      __m512i s1 = _mm512_maskz_loadu_epi16((__mmask32)(m64 >> 32),
                                            src_ptr + base_ix + 32);
      __m512i ix0 = _mm512_srli_epi32(_mm512_add_epi32(xfrac, step0), 16);
      __m512i ix1 = _mm512_srli_epi32(_mm512_add_epi32(xfrac, step1), 16);
      __m512i bw = _mm512_sub_epi32(ix1, ix0);
      __mmask8 k4 = _mm512_cmpgt_epi64_mask(bw, vminbw);
      __m512i ix0_16 = _mm512_or_si512(ix0, _mm512_slli_epi64(ix0, 16));
      ix0_16 = _mm512_or_si512(ix0_16, _mm512_slli_epi64(ix0_16, 32));
      __m512i bw_16 = _mm512_or_si512(bw, _mm512_slli_epi64(bw, 16));
      bw_16 = _mm512_or_si512(bw_16, _mm512_slli_epi64(bw_16, 32));
      __m512i idx03 = _mm512_add_epi16(ix0_16, c03);
      __m512i idx47 = _mm512_add_epi16(ix0_16, c47);
      __mmask32 k3 = _mm512_cmpgt_epu16_mask(bw_16, c47);
      __m512i p03 = _mm512_permutex2var_epi16(s0, idx03, s1);
      __m512i p47 = _mm512_maskz_permutex2var_epi16(k3, s0, idx47, s1);
      __m512i sum03 = _mm512_add_epi32(_mm512_and_si512(p03, mask_ffff),
                                       _mm512_srli_epi32(p03, 16));
      __m512i sum47 = _mm512_add_epi32(_mm512_and_si512(p47, mask_ffff),
                                       _mm512_srli_epi32(p47, 16));
      __m512i sum = _mm512_add_epi32(sum03, sum47);
      sum = _mm512_add_epi32(sum, _mm512_srli_epi64(sum, 32));
      __m512i vsc = _mm512_mask_blend_epi64(k4, vscale0, vscale1);
      sum = _mm512_srli_epi32(_mm512_mullo_epi32(sum, vsc), 16);
      _mm_storel_epi64((__m128i*)dst_ptr, _mm512_cvtepi64_epi8(sum));
      dst_ptr += 8;
      dst_width -= 8;
    }
    if (dst_width > 0) {
      int base_ix = x >> 16;
      __m512i xfrac = _mm512_set1_epi64(x & 0xffff);
      int end_x = x + dx * dst_width;
      int span = (end_x >> 16) - base_ix;
      uint64_t m64 = (span >= 64) ? ~0ULL : ((1ULL << span) - 1);
      __m512i s0 = _mm512_maskz_loadu_epi16((__mmask32)m64, src_ptr + base_ix);
      __m512i s1 = _mm512_maskz_loadu_epi16((__mmask32)(m64 >> 32),
                                            src_ptr + base_ix + 32);
      __m512i ix0 = _mm512_srli_epi32(_mm512_add_epi32(xfrac, step0), 16);
      __m512i ix1 = _mm512_srli_epi32(_mm512_add_epi32(xfrac, step1), 16);
      __m512i bw = _mm512_sub_epi32(ix1, ix0);
      __mmask8 k4 = _mm512_cmpgt_epi64_mask(bw, vminbw);
      __m512i ix0_16 = _mm512_or_si512(ix0, _mm512_slli_epi64(ix0, 16));
      ix0_16 = _mm512_or_si512(ix0_16, _mm512_slli_epi64(ix0_16, 32));
      __m512i bw_16 = _mm512_or_si512(bw, _mm512_slli_epi64(bw, 16));
      bw_16 = _mm512_or_si512(bw_16, _mm512_slli_epi64(bw_16, 32));
      __m512i idx03 = _mm512_add_epi16(ix0_16, c03);
      __m512i idx47 = _mm512_add_epi16(ix0_16, c47);
      __mmask32 k3 = _mm512_cmpgt_epu16_mask(bw_16, c47);
      __m512i p03 = _mm512_permutex2var_epi16(s0, idx03, s1);
      __m512i p47 = _mm512_maskz_permutex2var_epi16(k3, s0, idx47, s1);
      __m512i sum03 = _mm512_add_epi32(_mm512_and_si512(p03, mask_ffff),
                                       _mm512_srli_epi32(p03, 16));
      __m512i sum47 = _mm512_add_epi32(_mm512_and_si512(p47, mask_ffff),
                                       _mm512_srli_epi32(p47, 16));
      __m512i sum = _mm512_add_epi32(sum03, sum47);
      sum = _mm512_add_epi32(sum, _mm512_srli_epi64(sum, 32));
      __m512i vsc = _mm512_mask_blend_epi64(k4, vscale0, vscale1);
      sum = _mm512_srli_epi32(_mm512_mullo_epi32(sum, vsc), 16);
      __mmask8 km = (__mmask8)((1U << dst_width) - 1);
      // Use _mm_mask_storeu_epi8 instead of _mm512_mask_cvtepi64_storeu_epi8
      // because LLVM MSan does not instrument @llvm.x86.avx512.mask.pmov.qb.mem
      // to unpoison destination shadow memory.
      _mm_mask_storeu_epi8(dst_ptr, km, _mm512_cvtepi64_epi8(sum));
    }
  } else {
    while (dst_width > 0) {
      int ix = x >> 16;
      x += dx;
      int bw = (x >> 16) - ix;
      if (bw < 1) {
        bw = 1;
      }
      int sc = (bw > minboxwidth) ? scale1 : scale0;
      __m512i acc = _mm512_setzero_si512();
      const uint16_t* p = src_ptr + ix;
      int n = bw;
      while (n >= 32) {
        __m512i s = _mm512_loadu_si512((const __m512i*)p);
        p += 32;
        acc = _mm512_add_epi32(acc,
                               _mm512_add_epi32(_mm512_and_si512(s, mask_ffff),
                                                _mm512_srli_epi32(s, 16)));
        n -= 32;
      }
      if (n > 0) {
        __mmask32 k1 = (__mmask32)((1ULL << n) - 1);
        __m512i s = _mm512_maskz_loadu_epi16(k1, p);
        acc = _mm512_add_epi32(acc,
                               _mm512_add_epi32(_mm512_and_si512(s, mask_ffff),
                                                _mm512_srli_epi32(s, 16)));
      }
      uint32_t total = (uint32_t)_mm512_reduce_add_epi32(acc);
      *dst_ptr++ = (uint8_t)((total * (uint32_t)sc) >> 16);
      --dst_width;
    }
  }
}
#endif  // HAS_SCALEADDCOLS2_AVX512BW

#ifdef HAS_SCALEUVADDCOLS3_AVX2
static const ulvec32 kPermUV3_0 = {0, 3, 6, 1, 4, 7, 2, 5};
static const ulvec32 kPermUV3_1 = {3, 4, 5, 6, 7, 0, 1, 2};
static const ulvec32 kPermUV3_2 = {6, 7, 0, 1, 2, 3, 4, 5};

// Scale UV columns by 3 box filter.
// Reads 96 bytes (24 UV pixels) and writes 16 bytes (8 UV pixels) per block.
LIBYUV_TARGET_AVX2
void ScaleUVAddCols3_AVX2(int dst_width,
                          int scaleval,
                          const uint16_t* src_uv,
                          uint8_t* dst_uv) {
  const __m256i vscale = _mm256_set1_epi16((int16_t)scaleval);
  const __m256i perm0 = _mm256_loadu_si256((const __m256i*)&kPermUV3_0);
  const __m256i perm1 = _mm256_loadu_si256((const __m256i*)&kPermUV3_1);
  const __m256i perm2 = _mm256_loadu_si256((const __m256i*)&kPermUV3_2);
  while (dst_width >= 16) {
    __m256i a0 = _mm256_permutevar8x32_epi32(
        _mm256_loadu_si256((const __m256i*)src_uv), perm0);
    __m256i a1 = _mm256_permutevar8x32_epi32(
        _mm256_loadu_si256((const __m256i*)(src_uv + 16)), perm0);
    __m256i a2 = _mm256_permutevar8x32_epi32(
        _mm256_loadu_si256((const __m256i*)(src_uv + 32)), perm0);
    __m256i c0 = _mm256_blend_epi32(_mm256_blend_epi32(a0, a1, 0x38), a2, 0xc0);
    __m256i c1 = _mm256_permutevar8x32_epi32(
        _mm256_blend_epi32(_mm256_blend_epi32(a0, a1, 0xc0), a2, 0x07), perm1);
    __m256i c2 = _mm256_permutevar8x32_epi32(
        _mm256_blend_epi32(_mm256_blend_epi32(a0, a1, 0x07), a2, 0x38), perm2);
    __m256i sum0 = _mm256_mulhi_epu16(
        _mm256_add_epi16(_mm256_add_epi16(c0, c1), c2), vscale);

    __m256i b0 = _mm256_permutevar8x32_epi32(
        _mm256_loadu_si256((const __m256i*)(src_uv + 48)), perm0);
    __m256i b1 = _mm256_permutevar8x32_epi32(
        _mm256_loadu_si256((const __m256i*)(src_uv + 64)), perm0);
    __m256i b2 = _mm256_permutevar8x32_epi32(
        _mm256_loadu_si256((const __m256i*)(src_uv + 80)), perm0);
    src_uv += 96;
    __m256i d0 = _mm256_blend_epi32(_mm256_blend_epi32(b0, b1, 0x38), b2, 0xc0);
    __m256i d1 = _mm256_permutevar8x32_epi32(
        _mm256_blend_epi32(_mm256_blend_epi32(b0, b1, 0xc0), b2, 0x07), perm1);
    __m256i d2 = _mm256_permutevar8x32_epi32(
        _mm256_blend_epi32(_mm256_blend_epi32(b0, b1, 0x07), b2, 0x38), perm2);
    __m256i sum1 = _mm256_mulhi_epu16(
        _mm256_add_epi16(_mm256_add_epi16(d0, d1), d2), vscale);

    __m256i packed =
        _mm256_permute4x64_epi64(_mm256_packus_epi16(sum0, sum1), 0xd8);
    _mm256_storeu_si256((__m256i*)dst_uv, packed);
    dst_uv += 32;
    dst_width -= 16;
  }
  while (dst_width > 0) {
    __m256i a0 = _mm256_permutevar8x32_epi32(
        _mm256_loadu_si256((const __m256i*)src_uv), perm0);
    __m256i a1 = _mm256_permutevar8x32_epi32(
        _mm256_loadu_si256((const __m256i*)(src_uv + 16)), perm0);
    __m256i a2 = _mm256_permutevar8x32_epi32(
        _mm256_loadu_si256((const __m256i*)(src_uv + 32)), perm0);
    src_uv += 48;
    __m256i c0 = _mm256_blend_epi32(_mm256_blend_epi32(a0, a1, 0x38), a2, 0xc0);
    __m256i c1 = _mm256_permutevar8x32_epi32(
        _mm256_blend_epi32(_mm256_blend_epi32(a0, a1, 0xc0), a2, 0x07), perm1);
    __m256i c2 = _mm256_permutevar8x32_epi32(
        _mm256_blend_epi32(_mm256_blend_epi32(a0, a1, 0x07), a2, 0x38), perm2);
    __m256i sum = _mm256_mulhi_epu16(
        _mm256_add_epi16(_mm256_add_epi16(c0, c1), c2), vscale);
    __m128i lo = _mm256_castsi256_si128(sum);
    __m128i hi = _mm256_extracti128_si256(sum, 1);
    _mm_storeu_si128((__m128i*)dst_uv, _mm_packus_epi16(lo, hi));
    dst_uv += 16;
    dst_width -= 8;
  }
}
#endif  // HAS_SCALEUVADDCOLS3_AVX2

#ifdef HAS_SCALEUVADDCOLS3_AVX512VBMI
static const uint8_t kPerm512_Col0[16] = {0,  3,  6,  9, 12, 15, 18, 21,
                                          24, 27, 30, 1, 4,  7,  10, 13};
static const uint8_t kPerm512_Col1[16] = {1,  4,  7,  10, 13, 16, 19, 22,
                                          25, 28, 31, 2,  5,  8,  11, 14};
static const uint8_t kPerm512_Col2[16] = {2,  5,  8, 11, 14, 17, 20, 23,
                                          26, 29, 0, 3,  6,  9,  12, 15};
static const uint8_t kPackEvenBytes[64] = {
    0,   2,   4,   6,   8,   10,  12,  14,  16,  18,  20,  22,  24,
    26,  28,  30,  32,  34,  36,  38,  40,  42,  44,  46,  48,  50,
    52,  54,  56,  58,  60,  62,  64,  66,  68,  70,  72,  74,  76,
    78,  80,  82,  84,  86,  88,  90,  92,  94,  96,  98,  100, 102,
    104, 106, 108, 110, 112, 114, 116, 118, 120, 122, 124, 126};

// Under MemorySanitizer, use a portable lane-by-lane C loop so shadow
// propagation relies only on standard C memory/array semantics rather than
// target-specific LLVM intrinsic modeling. In non-MSan builds, call the native
// AVX-512 intrinsic directly.
//
// Force inlining (LIBYUV_ALWAYS_INLINE) so MSan builds with raised inline cost
// thresholds do not outline these helpers and emit `noundef` checks on vector
// arguments/returns (unlike scale_gcc.cc, which uses inline assembly and is
// not built under MSan).
LIBYUV_TARGET_AVX512BW
static LIBYUV_ALWAYS_INLINE __m512i PermutexvarEpi16(__m512i idx, __m512i v) {
#if defined(LIBYUV_MSAN)
  uint16_t idx_arr[32];
  uint16_t v_arr[32];
  uint16_t out_arr[32];
  _mm512_storeu_si512((__m512i*)idx_arr, idx);
  _mm512_storeu_si512((__m512i*)v_arr, v);
  for (int i = 0; i < 32; ++i) {
    out_arr[i] = v_arr[idx_arr[i] & 31];
  }
  return _mm512_loadu_si512((const __m512i*)out_arr);
#else
  return _mm512_permutexvar_epi16(idx, v);
#endif
}

LIBYUV_TARGET_AVX512BW
static LIBYUV_ALWAYS_INLINE __m512i Permutex2varEpi16(__m512i a,
                                                      __m512i idx,
                                                      __m512i b) {
#if defined(LIBYUV_MSAN)
  uint16_t a_arr[32];
  uint16_t b_arr[32];
  uint16_t idx_arr[32];
  uint16_t out_arr[32];
  _mm512_storeu_si512((__m512i*)a_arr, a);
  _mm512_storeu_si512((__m512i*)b_arr, b);
  _mm512_storeu_si512((__m512i*)idx_arr, idx);
  for (int i = 0; i < 32; ++i) {
    uint16_t s = idx_arr[i] & 63;
    out_arr[i] = (s < 32) ? a_arr[s] : b_arr[s - 32];
  }
  return _mm512_loadu_si512((const __m512i*)out_arr);
#else
  return _mm512_permutex2var_epi16(a, idx, b);
#endif
}

LIBYUV_TARGET_AVX512BW
static LIBYUV_ALWAYS_INLINE __m512i Permutex2varEpi32(__m512i a,
                                                      __m512i idx,
                                                      __m512i b) {
#if defined(LIBYUV_MSAN)
  uint32_t a_arr[16];
  uint32_t b_arr[16];
  uint32_t idx_arr[16];
  uint32_t out_arr[16];
  _mm512_storeu_si512((__m512i*)a_arr, a);
  _mm512_storeu_si512((__m512i*)b_arr, b);
  _mm512_storeu_si512((__m512i*)idx_arr, idx);
  for (int i = 0; i < 16; ++i) {
    uint32_t s = idx_arr[i] & 31;
    out_arr[i] = (s < 16) ? a_arr[s] : b_arr[s - 16];
  }
  return _mm512_loadu_si512((const __m512i*)out_arr);
#else
  return _mm512_permutex2var_epi32(a, idx, b);
#endif
}

LIBYUV_TARGET_AVX512VBMI
static LIBYUV_ALWAYS_INLINE __m512i PermutexvarEpi8(__m512i idx, __m512i v) {
#if defined(LIBYUV_MSAN)
  uint8_t idx_arr[64];
  uint8_t v_arr[64];
  uint8_t out_arr[64];
  _mm512_storeu_si512((__m512i*)idx_arr, idx);
  _mm512_storeu_si512((__m512i*)v_arr, v);
  for (int i = 0; i < 64; ++i) {
    out_arr[i] = v_arr[idx_arr[i] & 63];
  }
  return _mm512_loadu_si512((const __m512i*)out_arr);
#else
  return _mm512_permutexvar_epi8(idx, v);
#endif
}

LIBYUV_TARGET_AVX512VBMI
static LIBYUV_ALWAYS_INLINE __m512i Permutex2varEpi8(__m512i a,
                                                     __m512i idx,
                                                     __m512i b) {
#if defined(LIBYUV_MSAN)
  uint8_t a_arr[64];
  uint8_t b_arr[64];
  uint8_t idx_arr[64];
  uint8_t out_arr[64];
  _mm512_storeu_si512((__m512i*)a_arr, a);
  _mm512_storeu_si512((__m512i*)b_arr, b);
  _mm512_storeu_si512((__m512i*)idx_arr, idx);
  for (int i = 0; i < 64; ++i) {
    uint8_t s = idx_arr[i] & 127;
    out_arr[i] = (s < 64) ? a_arr[s] : b_arr[s - 64];
  }
  return _mm512_loadu_si512((const __m512i*)out_arr);
#else
  return _mm512_permutex2var_epi8(a, idx, b);
#endif
}

LIBYUV_TARGET_AVX512VBMI
static LIBYUV_ALWAYS_INLINE __m512i MaskPermutexvarEpi32(__m512i src,
                                                         __mmask16 k,
                                                         __m512i idx,
                                                         __m512i v) {
#if defined(LIBYUV_MSAN)
  uint32_t src_arr[16];
  uint32_t idx_arr[16];
  uint32_t v_arr[16];
  uint32_t out_arr[16];
  _mm512_storeu_si512((__m512i*)src_arr, src);
  _mm512_storeu_si512((__m512i*)idx_arr, idx);
  _mm512_storeu_si512((__m512i*)v_arr, v);
  for (int i = 0; i < 16; ++i) {
    out_arr[i] = ((k >> i) & 1) ? v_arr[idx_arr[i] & 15] : src_arr[i];
  }
  return _mm512_loadu_si512((const __m512i*)out_arr);
#else
  return _mm512_mask_permutexvar_epi32(src, k, idx, v);
#endif
}

// Scale UV columns by 3 box filter using AVX512VBMI.
// Processes 32 UV pixels (384 input bytes -> 64 output bytes) per main loop
// iteration, followed by a 16-pixel block and a k-masked tail (1..15 pixels).
LIBYUV_TARGET_AVX512VBMI
void ScaleUVAddCols3_AVX512VBMI(int dst_width,
                                int scaleval,
                                const uint16_t* src_uv,
                                uint8_t* dst_uv) {
  const __m512i vscale = _mm512_set1_epi16((int16_t)scaleval);
  const __m512i col0 =
      _mm512_cvtepu8_epi32(_mm_loadu_si128((const __m128i*)kPerm512_Col0));
  const __m512i col1 =
      _mm512_cvtepu8_epi32(_mm_loadu_si128((const __m128i*)kPerm512_Col1));
  const __m512i col2 =
      _mm512_cvtepu8_epi32(_mm_loadu_si128((const __m128i*)kPerm512_Col2));
  const __m512i pack_even = _mm512_loadu_si512((const __m512i*)kPackEvenBytes);
  const __mmask16 k5 = 0xf800;
  const __mmask16 k6 = 0xfc00;

  while (dst_width >= 32) {
    __m512i s0 = _mm512_loadu_si512((const __m512i*)src_uv);
    __m512i s1 = _mm512_loadu_si512((const __m512i*)(src_uv + 32));
    __m512i s2 = _mm512_loadu_si512((const __m512i*)(src_uv + 64));
    __m512i a0 = MaskPermutexvarEpi32(_mm512_permutex2var_epi32(s0, col0, s1),
                                      k5, col0, s2);
    __m512i a1 = MaskPermutexvarEpi32(_mm512_permutex2var_epi32(s0, col1, s1),
                                      k5, col1, s2);
    __m512i a2 = MaskPermutexvarEpi32(_mm512_permutex2var_epi32(s0, col2, s1),
                                      k6, col2, s2);
    __m512i sum0 = _mm512_mulhi_epu16(
        _mm512_add_epi16(_mm512_add_epi16(a0, a1), a2), vscale);

    __m512i s3 = _mm512_loadu_si512((const __m512i*)(src_uv + 96));
    __m512i s4 = _mm512_loadu_si512((const __m512i*)(src_uv + 128));
    __m512i s5 = _mm512_loadu_si512((const __m512i*)(src_uv + 160));
    src_uv += 192;
    __m512i b0 = MaskPermutexvarEpi32(_mm512_permutex2var_epi32(s3, col0, s4),
                                      k5, col0, s5);
    __m512i b1 = MaskPermutexvarEpi32(_mm512_permutex2var_epi32(s3, col1, s4),
                                      k5, col1, s5);
    __m512i b2 = MaskPermutexvarEpi32(_mm512_permutex2var_epi32(s3, col2, s4),
                                      k6, col2, s5);
    __m512i sum1 = _mm512_mulhi_epu16(
        _mm512_add_epi16(_mm512_add_epi16(b0, b1), b2), vscale);

    __m512i out = _mm512_permutex2var_epi8(sum0, pack_even, sum1);
    _mm512_storeu_si512((__m512i*)dst_uv, out);
    dst_uv += 64;
    dst_width -= 32;
  }
  if (dst_width >= 16) {
    __m512i s0 = _mm512_loadu_si512((const __m512i*)src_uv);
    __m512i s1 = _mm512_loadu_si512((const __m512i*)(src_uv + 32));
    __m512i s2 = _mm512_loadu_si512((const __m512i*)(src_uv + 64));
    src_uv += 96;
    __m512i a0 = MaskPermutexvarEpi32(_mm512_permutex2var_epi32(s0, col0, s1),
                                      k5, col0, s2);
    __m512i a1 = MaskPermutexvarEpi32(_mm512_permutex2var_epi32(s0, col1, s1),
                                      k5, col1, s2);
    __m512i a2 = MaskPermutexvarEpi32(_mm512_permutex2var_epi32(s0, col2, s1),
                                      k6, col2, s2);
    __m512i sum0 = _mm512_mulhi_epu16(
        _mm512_add_epi16(_mm512_add_epi16(a0, a1), a2), vscale);
    _mm256_storeu_si256((__m256i*)dst_uv, _mm512_cvtepi16_epi8(sum0));
    dst_uv += 32;
    dst_width -= 16;
  }
  if (dst_width > 0) {
    uint64_t m64 = (1ULL << (dst_width * 3)) - 1;
    __mmask16 k1 = (__mmask16)m64;
    __mmask16 k2 = (__mmask16)(m64 >> 16);
    __mmask16 k3 = (__mmask16)(m64 >> 32);
    __mmask16 k4 = (__mmask16)((1U << dst_width) - 1);
    __m512i s0 = _mm512_maskz_loadu_epi32(k1, src_uv);
    __m512i s1 = _mm512_maskz_loadu_epi32(k2, src_uv + 32);
    __m512i s2 = _mm512_maskz_loadu_epi32(k3, src_uv + 64);
    __m512i a0 = MaskPermutexvarEpi32(_mm512_permutex2var_epi32(s0, col0, s1),
                                      k5, col0, s2);
    __m512i a1 = MaskPermutexvarEpi32(_mm512_permutex2var_epi32(s0, col1, s1),
                                      k5, col1, s2);
    __m512i a2 = MaskPermutexvarEpi32(_mm512_permutex2var_epi32(s0, col2, s1),
                                      k6, col2, s2);
    __m512i sum0 = _mm512_mulhi_epu16(
        _mm512_add_epi16(_mm512_add_epi16(a0, a1), a2), vscale);
    _mm256_mask_storeu_epi16(dst_uv, k4, _mm512_cvtepi16_epi8(sum0));
  }
}
#endif  // HAS_SCALEUVADDCOLS3_AVX512VBMI

#if defined(HAS_SCALEROWUP2_LINEAR_AVX2) || \
    defined(HAS_SCALEROWUP2_BILINEAR_AVX2)
static const uvec8 kLinearMadd31 = {3, 1, 1, 3, 3, 1, 1, 3,
                                    3, 1, 1, 3, 3, 1, 1, 3};
#endif

#if defined(HAS_SCALEROWUP2_LINEAR_12_AVX2) || \
    defined(HAS_SCALEROWUP2_BILINEAR_12_AVX2)
static const uvec8 kLinearShuffleFar = {2,  3,  0, 1, 6,  7,  4,  5,
                                        10, 11, 8, 9, 14, 15, 12, 13};
#endif

#ifdef HAS_SCALEROWUP2_LINEAR_AVX2
LIBYUV_TARGET_AVX2
void ScaleRowUp2_Linear_AVX2(const uint8_t* src_ptr,
                             uint8_t* dst_ptr,
                             int dst_width) {
  const __m256i madd31 = _mm256_broadcastsi128_si256(
      _mm_loadu_si128((const __m128i*)&kLinearMadd31));
  const __m256i round2 = _mm256_set1_epi16(2);
  while (dst_width > 0) {
    __m256i s0 = _mm256_permute4x64_epi64(
        _mm256_zextsi128_si256(_mm_loadu_si128((const __m128i*)src_ptr)), 0xd8);
    __m256i s1 = _mm256_permute4x64_epi64(
        _mm256_zextsi128_si256(_mm_loadu_si128((const __m128i*)(src_ptr + 1))),
        0xd8);
    src_ptr += 16;
    s0 = _mm256_unpacklo_epi16(s0, s0);
    s1 = _mm256_unpacklo_epi16(s1, s1);
    __m256i lo = _mm256_maddubs_epi16(_mm256_unpacklo_epi32(s0, s1), madd31);
    __m256i hi = _mm256_maddubs_epi16(_mm256_unpackhi_epi32(s0, s1), madd31);
    lo = _mm256_srli_epi16(_mm256_add_epi16(lo, round2), 2);
    hi = _mm256_srli_epi16(_mm256_add_epi16(hi, round2), 2);
    _mm256_storeu_si256((__m256i*)dst_ptr, _mm256_packus_epi16(lo, hi));
    dst_ptr += 32;
    dst_width -= 32;
  }
}
#endif  // HAS_SCALEROWUP2_LINEAR_AVX2

#ifdef HAS_SCALEROWUP2_BILINEAR_AVX2
LIBYUV_TARGET_AVX2
void ScaleRowUp2_Bilinear_AVX2(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               ptrdiff_t dst_stride,
                               int dst_width) {
  const __m256i madd31 = _mm256_broadcastsi128_si256(
      _mm_loadu_si128((const __m128i*)&kLinearMadd31));
  const __m256i round8 = _mm256_set1_epi16(8);
  while (dst_width > 0) {
    __m256i a0 = _mm256_permute4x64_epi64(
        _mm256_zextsi128_si256(_mm_loadu_si128((const __m128i*)src_ptr)), 0xd8);
    __m256i a1 = _mm256_permute4x64_epi64(
        _mm256_zextsi128_si256(_mm_loadu_si128((const __m128i*)(src_ptr + 1))),
        0xd8);
    a0 = _mm256_unpacklo_epi16(a0, a0);
    a1 = _mm256_unpacklo_epi16(a1, a1);
    __m256i r0_lo = _mm256_maddubs_epi16(_mm256_unpacklo_epi32(a0, a1), madd31);
    __m256i r0_hi = _mm256_maddubs_epi16(_mm256_unpackhi_epi32(a0, a1), madd31);

    __m256i b0 = _mm256_permute4x64_epi64(
        _mm256_zextsi128_si256(
            _mm_loadu_si128((const __m128i*)(src_ptr + src_stride))),
        0xd8);
    __m256i b1 = _mm256_permute4x64_epi64(
        _mm256_zextsi128_si256(
            _mm_loadu_si128((const __m128i*)(src_ptr + src_stride + 1))),
        0xd8);
    src_ptr += 16;
    b0 = _mm256_unpacklo_epi16(b0, b0);
    b1 = _mm256_unpacklo_epi16(b1, b1);
    __m256i r1_lo = _mm256_maddubs_epi16(_mm256_unpacklo_epi32(b0, b1), madd31);
    __m256i r1_hi = _mm256_maddubs_epi16(_mm256_unpackhi_epi32(b0, b1), madd31);

    __m256i d0_lo = _mm256_srli_epi16(
        _mm256_add_epi16(_mm256_add_epi16(_mm256_add_epi16(r0_lo, r0_lo), r0_lo),
                         _mm256_add_epi16(r1_lo, round8)),
        4);
    __m256i d1_lo = _mm256_srli_epi16(
        _mm256_add_epi16(_mm256_add_epi16(_mm256_add_epi16(r1_lo, r1_lo), r1_lo),
                         _mm256_add_epi16(r0_lo, round8)),
        4);
    __m256i d0_hi = _mm256_srli_epi16(
        _mm256_add_epi16(_mm256_add_epi16(_mm256_add_epi16(r0_hi, r0_hi), r0_hi),
                         _mm256_add_epi16(r1_hi, round8)),
        4);
    __m256i d1_hi = _mm256_srli_epi16(
        _mm256_add_epi16(_mm256_add_epi16(_mm256_add_epi16(r1_hi, r1_hi), r1_hi),
                         _mm256_add_epi16(r0_hi, round8)),
        4);

    _mm256_storeu_si256((__m256i*)dst_ptr, _mm256_packus_epi16(d0_lo, d0_hi));
    _mm256_storeu_si256((__m256i*)(dst_ptr + dst_stride),
                        _mm256_packus_epi16(d1_lo, d1_hi));
    dst_ptr += 32;
    dst_width -= 32;
  }
}
#endif  // HAS_SCALEROWUP2_BILINEAR_AVX2

#ifdef HAS_SCALEROWUP2_LINEAR_12_AVX2
LIBYUV_TARGET_AVX2
void ScaleRowUp2_Linear_12_AVX2(const uint16_t* src_ptr,
                                uint16_t* dst_ptr,
                                int dst_width) {
  const __m256i shuf_far = _mm256_broadcastsi128_si256(
      _mm_loadu_si128((const __m128i*)&kLinearShuffleFar));
  const __m256i round2 = _mm256_set1_epi16(2);
  while (dst_width > 0) {
    __m256i s0 =
        _mm256_permute4x64_epi64(_mm256_loadu_si256((const __m256i*)src_ptr),
                                 0xd8);
    __m256i s1 = _mm256_permute4x64_epi64(
        _mm256_loadu_si256((const __m256i*)(src_ptr + 1)), 0xd8);
    src_ptr += 16;
    __m256i near_lo = _mm256_unpacklo_epi16(s0, s1);
    __m256i near_hi = _mm256_unpackhi_epi16(s0, s1);
    __m256i far_lo = _mm256_shuffle_epi8(near_lo, shuf_far);
    __m256i far_hi = _mm256_shuffle_epi8(near_hi, shuf_far);
    __m256i d_lo = _mm256_srli_epi16(
        _mm256_add_epi16(_mm256_add_epi16(near_lo, near_lo),
                         _mm256_add_epi16(near_lo, _mm256_add_epi16(far_lo, round2))),
        2);
    __m256i d_hi = _mm256_srli_epi16(
        _mm256_add_epi16(_mm256_add_epi16(near_hi, near_hi),
                         _mm256_add_epi16(near_hi, _mm256_add_epi16(far_hi, round2))),
        2);
    _mm256_storeu_si256((__m256i*)dst_ptr, d_lo);
    _mm256_storeu_si256((__m256i*)(dst_ptr + 16), d_hi);
    dst_ptr += 32;
    dst_width -= 32;
  }
}
#endif  // HAS_SCALEROWUP2_LINEAR_12_AVX2

#ifdef HAS_SCALEROWUP2_BILINEAR_12_AVX2
LIBYUV_TARGET_AVX2
void ScaleRowUp2_Bilinear_12_AVX2(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  ptrdiff_t dst_stride,
                                  int dst_width) {
  const __m256i shuf_far = _mm256_broadcastsi128_si256(
      _mm_loadu_si128((const __m128i*)&kLinearShuffleFar));
  const __m256i round8 = _mm256_set1_epi16(8);
  while (dst_width > 0) {
    __m256i a0 = _mm256_permute4x64_epi64(
        _mm256_zextsi128_si256(_mm_loadu_si128((const __m128i*)src_ptr)), 0xd8);
    __m256i a1 = _mm256_permute4x64_epi64(
        _mm256_zextsi128_si256(_mm_loadu_si128((const __m128i*)(src_ptr + 1))),
        0xd8);
    __m256i near0 = _mm256_unpacklo_epi16(a0, a1);
    __m256i far0 = _mm256_shuffle_epi8(near0, shuf_far);
    __m256i r0 = _mm256_add_epi16(_mm256_add_epi16(near0, near0),
                                  _mm256_add_epi16(near0, far0));

    __m256i b0 = _mm256_permute4x64_epi64(
        _mm256_zextsi128_si256(
            _mm_loadu_si128((const __m128i*)(src_ptr + src_stride))),
        0xd8);
    __m256i b1 = _mm256_permute4x64_epi64(
        _mm256_zextsi128_si256(
            _mm_loadu_si128((const __m128i*)(src_ptr + src_stride + 1))),
        0xd8);
    src_ptr += 8;
    __m256i near1 = _mm256_unpacklo_epi16(b0, b1);
    __m256i far1 = _mm256_shuffle_epi8(near1, shuf_far);
    __m256i r1 = _mm256_add_epi16(_mm256_add_epi16(near1, near1),
                                  _mm256_add_epi16(near1, far1));

    __m256i d0 = _mm256_srli_epi16(
        _mm256_add_epi16(_mm256_add_epi16(_mm256_add_epi16(r0, r0), r0),
                         _mm256_add_epi16(r1, round8)),
        4);
    __m256i d1 = _mm256_srli_epi16(
        _mm256_add_epi16(_mm256_add_epi16(_mm256_add_epi16(r1, r1), r1),
                         _mm256_add_epi16(r0, round8)),
        4);
    _mm256_storeu_si256((__m256i*)dst_ptr, d0);
    _mm256_storeu_si256((__m256i*)(dst_ptr + dst_stride), d1);
    dst_ptr += 16;
    dst_width -= 16;
  }
}
#endif  // HAS_SCALEROWUP2_BILINEAR_12_AVX2

#ifdef HAS_SCALEROWUP2_LINEAR_16_AVX2
LIBYUV_TARGET_AVX2
void ScaleRowUp2_Linear_16_AVX2(const uint16_t* src_ptr,
                                uint16_t* dst_ptr,
                                int dst_width) {
  const __m256i round2 = _mm256_set1_epi32(2);
  while (dst_width > 0) {
    __m256i near_lo =
        _mm256_cvtepu16_epi32(_mm_loadu_si128((const __m128i*)src_ptr));
    __m256i near_hi =
        _mm256_cvtepu16_epi32(_mm_loadu_si128((const __m128i*)(src_ptr + 1)));
    src_ptr += 8;
    __m256i far_lo = _mm256_shuffle_epi32(near_lo, 0xb1);
    __m256i far_hi = _mm256_shuffle_epi32(near_hi, 0xb1);
    __m256i d_lo = _mm256_srli_epi32(
        _mm256_add_epi32(_mm256_add_epi32(near_lo, near_lo),
                         _mm256_add_epi32(near_lo, _mm256_add_epi32(far_lo, round2))),
        2);
    __m256i d_hi = _mm256_srli_epi32(
        _mm256_add_epi32(_mm256_add_epi32(near_hi, near_hi),
                         _mm256_add_epi32(near_hi, _mm256_add_epi32(far_hi, round2))),
        2);
    __m256i d = _mm256_shuffle_epi32(_mm256_packus_epi32(d_lo, d_hi), 0xd8);
    _mm256_storeu_si256((__m256i*)dst_ptr, d);
    dst_ptr += 16;
    dst_width -= 16;
  }
}
#endif  // HAS_SCALEROWUP2_LINEAR_16_AVX2

#ifdef HAS_SCALEROWUP2_BILINEAR_16_AVX2
LIBYUV_TARGET_AVX2
void ScaleRowUp2_Bilinear_16_AVX2(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  ptrdiff_t dst_stride,
                                  int dst_width) {
  const __m256i round8 = _mm256_set1_epi32(8);
  while (dst_width > 0) {
    __m256i a0 =
        _mm256_cvtepu16_epi32(_mm_loadu_si128((const __m128i*)src_ptr));
    __m256i a1 =
        _mm256_cvtepu16_epi32(_mm_loadu_si128((const __m128i*)(src_ptr + 1)));
    __m256i r0_lo = _mm256_add_epi32(
        _mm256_add_epi32(a0, a0),
        _mm256_add_epi32(a0, _mm256_shuffle_epi32(a0, 0xb1)));
    __m256i r0_hi = _mm256_add_epi32(
        _mm256_add_epi32(a1, a1),
        _mm256_add_epi32(a1, _mm256_shuffle_epi32(a1, 0xb1)));

    __m256i b0 = _mm256_cvtepu16_epi32(
        _mm_loadu_si128((const __m128i*)(src_ptr + src_stride)));
    __m256i b1 = _mm256_cvtepu16_epi32(
        _mm_loadu_si128((const __m128i*)(src_ptr + src_stride + 1)));
    src_ptr += 8;
    __m256i r1_lo = _mm256_add_epi32(
        _mm256_add_epi32(b0, b0),
        _mm256_add_epi32(b0, _mm256_shuffle_epi32(b0, 0xb1)));
    __m256i r1_hi = _mm256_add_epi32(
        _mm256_add_epi32(b1, b1),
        _mm256_add_epi32(b1, _mm256_shuffle_epi32(b1, 0xb1)));

    __m256i d0_lo = _mm256_srli_epi32(
        _mm256_add_epi32(_mm256_add_epi32(_mm256_add_epi32(r0_lo, r0_lo), r0_lo),
                         _mm256_add_epi32(r1_lo, round8)),
        4);
    __m256i d1_lo = _mm256_srli_epi32(
        _mm256_add_epi32(_mm256_add_epi32(_mm256_add_epi32(r1_lo, r1_lo), r1_lo),
                         _mm256_add_epi32(r0_lo, round8)),
        4);
    __m256i d0_hi = _mm256_srli_epi32(
        _mm256_add_epi32(_mm256_add_epi32(_mm256_add_epi32(r0_hi, r0_hi), r0_hi),
                         _mm256_add_epi32(r1_hi, round8)),
        4);
    __m256i d1_hi = _mm256_srli_epi32(
        _mm256_add_epi32(_mm256_add_epi32(_mm256_add_epi32(r1_hi, r1_hi), r1_hi),
                         _mm256_add_epi32(r0_hi, round8)),
        4);

    _mm256_storeu_si256(
        (__m256i*)dst_ptr,
        _mm256_shuffle_epi32(_mm256_packus_epi32(d0_lo, d0_hi), 0xd8));
    _mm256_storeu_si256(
        (__m256i*)(dst_ptr + dst_stride),
        _mm256_shuffle_epi32(_mm256_packus_epi32(d1_lo, d1_hi), 0xd8));
    dst_ptr += 16;
    dst_width -= 16;
  }
}
#endif  // HAS_SCALEROWUP2_BILINEAR_16_AVX2

#ifdef HAS_SCALEFILTERCOLS_AVX2
static const int32_t kStep0_7_Filter[8] = {0, 1, 2, 3, 4, 5, 6, 7};
static const int32_t kStep0_15_PrePerm_Filter[16] = {
    0, 1, 2, 3, 8, 9, 10, 11, 4, 5, 6, 7, 12, 13, 14, 15};
static const uvec8 kShufFracCols = {0,   0,   4,   4,   8,   8,   12,  12,
                                    128, 128, 128, 128, 128, 128, 128, 128};

LIBYUV_TARGET_AVX2
void ScaleFilterCols_AVX2(uint8_t* dst_ptr,
                          const uint8_t* src_ptr,
                          int dst_width,
                          int x,
                          int dx) {
  if (dst_width >= 8 && dx > 0 && dx <= 0x48000 && x >= 0) {
    int64_t x_last = (int64_t)x + (int64_t)(dst_width - 1) * (int64_t)dx;
    if (x_last < 0x7f000000LL) {
      int max_valid_end = (int)(x_last >> 16) + 2;
      int64_t limit = ((int64_t)(max_valid_end - 15) << 16) - 1;
      if (dx <= 0x20000 && dst_width >= 16) {
        int64_t first_x8 = (int64_t)x + 8LL * dx;
        if (first_x8 <= limit) {
          int64_t max_iters = (limit - first_x8) / (16LL * dx) + 1;
          int fast_iters = dst_width >> 4;
          if (max_iters < fast_iters) {
            fast_iters = (int)max_iters;
          }
          if (fast_iters > 0) {
            const __m256i vdx = _mm256_set1_epi32(dx);
            const __m256i vdx16 = _mm256_slli_epi32(vdx, 4);
            __m256i vx0 = _mm256_add_epi32(
                _mm256_set1_epi32(x),
                _mm256_mullo_epi32(
                    vdx, _mm256_loadu_si256(
                             (const __m256i*)kStep0_15_PrePerm_Filter)));
            __m256i vx1 = _mm256_add_epi32(
                _mm256_set1_epi32(x),
                _mm256_mullo_epi32(
                    vdx, _mm256_loadu_si256(
                             (const __m256i*)(kStep0_15_PrePerm_Filter + 8))));
            const __m256i add_hi1 = _mm256_set1_epi16(0x0100);
            const __m256i mask_7f32 = _mm256_set1_epi32(0x0000007f);
            const __m256i mask_7f = _mm256_set1_epi16(0x007f);
            const __m256i mask_ff = _mm256_set1_epi16(0x00ff);
            const __m256i round_40 = _mm256_set1_epi16(0x0040);
            int x8 = (int)first_x8;
            int dx16 = dx << 4;
            for (int it = 0; it < fast_iters; ++it) {
              ptrdiff_t base0 = (ptrdiff_t)(x >> 16);
              ptrdiff_t base8 = (ptrdiff_t)(x8 >> 16);
              x += dx16;
              x8 += dx16;
              __m256i xi0 = _mm256_srli_epi32(vx0, 16);
              __m256i xi1 = _mm256_srli_epi32(vx1, 16);
              __m256i vbase = _mm256_shuffle_epi32(xi0, 0x00);
              __m256i rel = _mm256_packus_epi32(_mm256_sub_epi32(xi0, vbase),
                                                _mm256_sub_epi32(xi1, vbase));
              __m256i idx = _mm256_add_epi8(
                  _mm256_or_si256(rel, _mm256_slli_epi16(rel, 8)), add_hi1);
              __m256i f0 =
                  _mm256_and_si256(_mm256_srli_epi32(vx0, 9), mask_7f32);
              __m256i f1 =
                  _mm256_and_si256(_mm256_srli_epi32(vx1, 9), mask_7f32);
              vx0 = _mm256_add_epi32(vx0, vdx16);
              vx1 = _mm256_add_epi32(vx1, vdx16);
              __m256i f = _mm256_packus_epi32(f0, f1);
              __m256i w = _mm256_xor_si256(
                  _mm256_or_si256(f, _mm256_slli_epi16(f, 8)), mask_7f);
              __m256i s = _mm256_inserti128_si256(
                  _mm256_castsi128_si256(
                      _mm_loadu_si128((const __m128i*)(src_ptr + base0))),
                  _mm_loadu_si128((const __m128i*)(src_ptr + base8)), 1);
              __m256i pix = _mm256_shuffle_epi8(s, idx);
              __m256i a = _mm256_and_si256(pix, mask_ff);
              __m256i res = _mm256_srli_epi16(
                  _mm256_add_epi16(
                      _mm256_add_epi16(_mm256_maddubs_epi16(pix, w), a),
                      round_40),
                  7);
              res =
                  _mm256_permute4x64_epi64(_mm256_packus_epi16(res, res), 0xd8);
              _mm_storeu_si128((__m128i*)dst_ptr, _mm256_castsi256_si128(res));
              dst_ptr += 16;
            }
            dst_width -= fast_iters * 16;
          }
        }
      } else if (dx > 0x20000) {
        int64_t first_x4 = (int64_t)x + 4LL * dx;
        if (first_x4 <= limit) {
          int64_t max_iters = (limit - first_x4) / (8LL * dx) + 1;
          int fast_iters = dst_width >> 3;
          if (max_iters < fast_iters) {
            fast_iters = (int)max_iters;
          }
          if (fast_iters > 0) {
            __m256i vx = _mm256_add_epi32(
                _mm256_set1_epi32(x),
                _mm256_mullo_epi32(
                    _mm256_set1_epi32(dx),
                    _mm256_loadu_si256((const __m256i*)kStep0_7_Filter)));
            const __m256i vdx8 = _mm256_slli_epi32(_mm256_set1_epi32(dx), 3);
            const __m256i shuf_frac = _mm256_broadcastsi128_si256(
                _mm_loadu_si128((const __m128i*)&kShufFracCols));
            const __m256i add_hi1 = _mm256_set1_epi16(0x0100);
            const __m128i mask_7f = _mm_set1_epi16(0x007f);
            const __m128i mask_ff = _mm_set1_epi16(0x00ff);
            const __m128i round_40 = _mm_set1_epi16(0x0040);
            int x4 = (int)first_x4;
            int dx8 = dx << 3;
            for (int it = 0; it < fast_iters; ++it) {
              ptrdiff_t base0 = (ptrdiff_t)(x >> 16);
              ptrdiff_t base4 = (ptrdiff_t)(x4 >> 16);
              x += dx8;
              x4 += dx8;
              __m256i xi = _mm256_srli_epi32(vx, 16);
              __m256i rel =
                  _mm256_sub_epi32(xi, _mm256_shuffle_epi32(xi, 0x00));
              __m256i idx =
                  _mm256_add_epi8(_mm256_shuffle_epi8(rel, shuf_frac), add_hi1);
              __m256i f256 = _mm256_permute4x64_epi64(
                  _mm256_shuffle_epi8(_mm256_srli_epi16(vx, 9), shuf_frac),
                  0xd8);
              vx = _mm256_add_epi32(vx, vdx8);
              __m128i weights =
                  _mm_xor_si128(_mm256_castsi256_si128(f256), mask_7f);
              __m256i s = _mm256_inserti128_si256(
                  _mm256_castsi128_si256(
                      _mm_loadu_si128((const __m128i*)(src_ptr + base0))),
                  _mm_loadu_si128((const __m128i*)(src_ptr + base4)), 1);
              __m256i pix256 =
                  _mm256_permute4x64_epi64(_mm256_shuffle_epi8(s, idx), 0xd8);
              __m128i pix = _mm256_castsi256_si128(pix256);
              __m128i a = _mm_and_si128(pix, mask_ff);
              __m128i res = _mm_srli_epi16(
                  _mm_add_epi16(
                      _mm_add_epi16(_mm_maddubs_epi16(pix, weights), a),
                      round_40),
                  7);
              _mm_storel_epi64((__m128i*)dst_ptr, _mm_packus_epi16(res, res));
              dst_ptr += 8;
            }
            dst_width -= fast_iters * 8;
          }
        }
      }
    }
  }
  int n = dst_width & ~7;
  int r = dst_width & 7;
  if (n > 0) {
    SIMD_ALIGNED(int32_t xi_buf[8]);
    SIMD_ALIGNED(uint16_t pix_buf[8]);
    __m256i vx = _mm256_add_epi32(
        _mm256_set1_epi32(x),
        _mm256_mullo_epi32(
            _mm256_set1_epi32(dx),
            _mm256_loadu_si256((const __m256i*)kStep0_7_Filter)));
    const __m256i vdx8 = _mm256_slli_epi32(_mm256_set1_epi32(dx), 3);
    const __m256i shuf_frac = _mm256_broadcastsi128_si256(
        _mm_loadu_si128((const __m128i*)&kShufFracCols));
    const __m128i mask_7f = _mm_set1_epi16(0x007f);
    const __m128i mask_ff = _mm_set1_epi16(0x00ff);
    const __m128i round_40 = _mm_set1_epi16(0x0040);
    for (int i = 0; i < n; i += 8) {
      _mm256_storeu_si256((__m256i*)xi_buf, _mm256_srai_epi32(vx, 16));
      __m256i f256 = _mm256_permute4x64_epi64(
          _mm256_shuffle_epi8(_mm256_srli_epi16(vx, 9), shuf_frac), 0xd8);
      vx = _mm256_add_epi32(vx, vdx8);
      __m128i weights = _mm_xor_si128(_mm256_castsi256_si128(f256), mask_7f);
      pix_buf[0] = LoadU16(src_ptr + xi_buf[0]);
      pix_buf[1] = LoadU16(src_ptr + xi_buf[1]);
      pix_buf[2] = LoadU16(src_ptr + xi_buf[2]);
      pix_buf[3] = LoadU16(src_ptr + xi_buf[3]);
      pix_buf[4] = LoadU16(src_ptr + xi_buf[4]);
      pix_buf[5] = LoadU16(src_ptr + xi_buf[5]);
      pix_buf[6] = LoadU16(src_ptr + xi_buf[6]);
      pix_buf[7] = LoadU16(src_ptr + xi_buf[7]);
      __m128i pix = _mm_load_si128((const __m128i*)pix_buf);
      __m128i a = _mm_and_si128(pix, mask_ff);
      __m128i res = _mm_srli_epi16(
          _mm_add_epi16(_mm_add_epi16(_mm_maddubs_epi16(pix, weights), a),
                        round_40),
          7);
      _mm_storel_epi64((__m128i*)dst_ptr, _mm_packus_epi16(res, res));
      dst_ptr += 8;
    }
    x = (int)((uint32_t)x + (uint32_t)n * (uint32_t)dx);
  }
  for (int j = 0; j < r; ++j) {
    int xi = x >> 16;
    int a = src_ptr[xi];
    int b = src_ptr[xi + 1];
    dst_ptr[j] = (uint8_t)(a + ((((x & 0xffff) >> 9) * (b - a) + 0x40) >> 7));
    x = (int)((uint32_t)x + (uint32_t)dx);
  }
}
#endif  // HAS_SCALEFILTERCOLS_AVX2

#ifdef HAS_SCALEFILTERCOLS_AVX512BW
static const int32_t kStep0_15_Filter[16] = {0, 1, 2,  3,  4,  5,  6,  7,
                                             8, 9, 10, 11, 12, 13, 14, 15};

LIBYUV_TARGET_AVX512BW
void ScaleFilterCols_AVX512BW(uint8_t* dst_ptr,
                              const uint8_t* src_ptr,
                              int dst_width,
                              int x,
                              int dx) {
#if defined(HAS_SCALEFILTERCOLS_AVX2)
  if (dst_width >= 8 && x >= 0 && dx > 0 && dx <= 0x40000) {
    ScaleFilterCols_AVX2(dst_ptr, src_ptr, dst_width, x, dx);
    return;
  }
#endif
  int n = dst_width & ~15;
  int r = dst_width & 15;
  if (n > 0) {
    SIMD_ALIGNED(int32_t xi_buf[16]);
    __m512i vx = _mm512_add_epi32(
        _mm512_set1_epi32(x),
        _mm512_mullo_epi32(
            _mm512_set1_epi32(dx),
            _mm512_loadu_si512((const __m512i*)kStep0_15_Filter)));
    const __m512i vdx16 = _mm512_slli_epi32(_mm512_set1_epi32(dx), 4);
    const __m512i mask_7f_32 = _mm512_set1_epi32(0x0000007f);
    const __m256i mask_7f = _mm256_set1_epi16(0x007f);
    const __m256i mask_ff = _mm256_set1_epi16(0x00ff);
    const __m256i round_40 = _mm256_set1_epi16(0x0040);
    for (int i = 0; i < n; i += 16) {
      _mm512_storeu_si512((__m512i*)xi_buf, _mm512_srai_epi32(vx, 16));
      __m256i f = _mm512_cvtepi32_epi16(
          _mm512_and_si512(_mm512_srli_epi32(vx, 9), mask_7f_32));
      vx = _mm512_add_epi32(vx, vdx16);
      __m256i weights =
          _mm256_xor_si256(_mm256_or_si256(f, _mm256_slli_epi16(f, 8)),
                           mask_7f);
      __m256i pix = _mm256_setr_epi16((short)LoadU16(src_ptr + xi_buf[0]),
                                      (short)LoadU16(src_ptr + xi_buf[1]),
                                      (short)LoadU16(src_ptr + xi_buf[2]),
                                      (short)LoadU16(src_ptr + xi_buf[3]),
                                      (short)LoadU16(src_ptr + xi_buf[4]),
                                      (short)LoadU16(src_ptr + xi_buf[5]),
                                      (short)LoadU16(src_ptr + xi_buf[6]),
                                      (short)LoadU16(src_ptr + xi_buf[7]),
                                      (short)LoadU16(src_ptr + xi_buf[8]),
                                      (short)LoadU16(src_ptr + xi_buf[9]),
                                      (short)LoadU16(src_ptr + xi_buf[10]),
                                      (short)LoadU16(src_ptr + xi_buf[11]),
                                      (short)LoadU16(src_ptr + xi_buf[12]),
                                      (short)LoadU16(src_ptr + xi_buf[13]),
                                      (short)LoadU16(src_ptr + xi_buf[14]),
                                      (short)LoadU16(src_ptr + xi_buf[15]));
      __m256i a = _mm256_and_si256(pix, mask_ff);
      __m256i res = _mm256_srli_epi16(
          _mm256_add_epi16(_mm256_add_epi16(_mm256_maddubs_epi16(pix, weights),
                                            a),
                           round_40),
          7);
      _mm_storeu_si128((__m128i*)dst_ptr, _mm256_cvtepi16_epi8(res));
      dst_ptr += 16;
    }
    x = (int)((uint32_t)x + (uint32_t)n * (uint32_t)dx);
  }
  for (int j = 0; j < r; ++j) {
    int xi = x >> 16;
    int a = src_ptr[xi];
    int b = src_ptr[xi + 1];
    dst_ptr[j] = (uint8_t)(a + ((((x & 0xffff) >> 9) * (b - a) + 0x40) >> 7));
    x = (int)((uint32_t)x + (uint32_t)dx);
  }
}
#endif  // HAS_SCALEFILTERCOLS_AVX512BW

#ifdef HAS_SCALEFILTERCOLS_AVX512VBMI
LIBYUV_TARGET_AVX512VBMI
void ScaleFilterCols_AVX512VBMI(uint8_t* dst_ptr,
                                const uint8_t* src_ptr,
                                int dst_width,
                                int x,
                                int dx) {
  if (dst_width <= 0) {
    return;
  }
  int64_t x_last = (int64_t)x + (int64_t)(dst_width - 1) * (int64_t)dx;
  if (dx <= 0 || dx > 0x40000 || x < 0 || x_last >= 0x7f000000LL) {
    ScaleFilterCols_AVX512BW(dst_ptr, src_ptr, dst_width, x, dx);
    return;
  }
  const int max_valid_end = (int)(x_last >> 16) + 2;
  const __m512i vdx = _mm512_set1_epi32(dx);
  const __m512i vdx16 = _mm512_slli_epi32(vdx, 4);
  const __m512i vdx32 = _mm512_slli_epi32(vdx, 5);
  __m512i vx0 = _mm512_add_epi32(
      _mm512_set1_epi32(x),
      _mm512_mullo_epi32(vdx,
                         _mm512_loadu_si512((const __m512i*)kStep0_15_Filter)));
  __m512i vx1 = _mm512_add_epi32(vx0, vdx16);
  const __m512i add_hi1 = _mm512_set1_epi16(0x0100);
  const __m512i mask_7f = _mm512_set1_epi16(0x007f);
  const __m512i mask_ff = _mm512_set1_epi16(0x00ff);
  const __m512i round_40 = _mm512_set1_epi16(0x0040);
  const int dx32 = dx << 5;

  if (dx <= 0x20000) {
    while (dst_width >= 32) {
      int base = x >> 16;
      if (base + 64 > max_valid_end) {
        break;
      }
      x += dx32;
      __m512i vbase = _mm512_set1_epi32(base);
      __m256i r0 = _mm512_cvtepi32_epi16(
          _mm512_sub_epi32(_mm512_srli_epi32(vx0, 16), vbase));
      __m256i r1 = _mm512_cvtepi32_epi16(
          _mm512_sub_epi32(_mm512_srli_epi32(vx1, 16), vbase));
      __m512i rel = _mm512_inserti64x4(_mm512_castsi256_si512(r0), r1, 1);
      __m512i idx = _mm512_add_epi8(
          _mm512_or_si512(rel, _mm512_slli_epi16(rel, 8)), add_hi1);
      __m256i f0 = _mm512_cvtepi32_epi16(_mm512_srli_epi16(vx0, 9));
      __m256i f1 = _mm512_cvtepi32_epi16(_mm512_srli_epi16(vx1, 9));
      vx0 = _mm512_add_epi32(vx0, vdx32);
      vx1 = _mm512_add_epi32(vx1, vdx32);
      __m512i f = _mm512_inserti64x4(_mm512_castsi256_si512(f0), f1, 1);
      __m512i w = _mm512_xor_si512(_mm512_or_si512(f, _mm512_slli_epi16(f, 8)),
                                   mask_7f);
      __m512i src = _mm512_loadu_si512((const __m512i*)(src_ptr + base));
      __m512i pix = PermutexvarEpi8(idx, src);
      __m512i a = _mm512_and_si512(pix, mask_ff);
      __m512i res = _mm512_srli_epi16(
          _mm512_add_epi16(_mm512_add_epi16(_mm512_maddubs_epi16(pix, w), a),
                           round_40),
          7);
      _mm256_storeu_si256((__m256i*)dst_ptr, _mm512_cvtepi16_epi8(res));
      dst_ptr += 32;
      dst_width -= 32;
    }
    while (dst_width > 0) {
      int base = x >> 16;
      int avail = max_valid_end - base;
      __mmask64 km = (avail >= 64) ? ~0ULL : ((1ULL << avail) - 1);
      int n_out = (dst_width >= 32) ? 32 : dst_width;
      __mmask32 kout = (n_out >= 32) ? 0xffffffffU : ((1U << n_out) - 1);
      x += dx32;
      __m512i vbase = _mm512_set1_epi32(base);
      __m256i r0 = _mm512_cvtepi32_epi16(
          _mm512_sub_epi32(_mm512_srli_epi32(vx0, 16), vbase));
      __m256i r1 = _mm512_cvtepi32_epi16(
          _mm512_sub_epi32(_mm512_srli_epi32(vx1, 16), vbase));
      __m512i rel = _mm512_inserti64x4(_mm512_castsi256_si512(r0), r1, 1);
      __m512i idx = _mm512_add_epi8(
          _mm512_or_si512(rel, _mm512_slli_epi16(rel, 8)), add_hi1);
      __m256i f0 = _mm512_cvtepi32_epi16(_mm512_srli_epi16(vx0, 9));
      __m256i f1 = _mm512_cvtepi32_epi16(_mm512_srli_epi16(vx1, 9));
      vx0 = _mm512_add_epi32(vx0, vdx32);
      vx1 = _mm512_add_epi32(vx1, vdx32);
      __m512i f = _mm512_inserti64x4(_mm512_castsi256_si512(f0), f1, 1);
      __m512i w = _mm512_xor_si512(_mm512_or_si512(f, _mm512_slli_epi16(f, 8)),
                                   mask_7f);
      __m512i src = _mm512_maskz_loadu_epi8(km, src_ptr + base);
      __m512i pix = PermutexvarEpi8(idx, src);
      __m512i a = _mm512_and_si512(pix, mask_ff);
      __m512i res = _mm512_srli_epi16(
          _mm512_add_epi16(_mm512_add_epi16(_mm512_maddubs_epi16(pix, w), a),
                           round_40),
          7);
      _mm256_mask_storeu_epi8(dst_ptr, kout, _mm512_cvtepi16_epi8(res));
      dst_ptr += 32;
      dst_width -= 32;
    }
    return;
  }

  // 0x20000 < dx <= 0x40000: 2-ZMM (128-byte) gather via vpermi2b.
  while (dst_width >= 32) {
    int base = x >> 16;
    if (base + 128 > max_valid_end) {
      break;
    }
    x += dx32;
    __m512i vbase = _mm512_set1_epi32(base);
    __m256i r0 = _mm512_cvtepi32_epi16(
        _mm512_sub_epi32(_mm512_srli_epi32(vx0, 16), vbase));
    __m256i r1 = _mm512_cvtepi32_epi16(
        _mm512_sub_epi32(_mm512_srli_epi32(vx1, 16), vbase));
    __m512i rel = _mm512_inserti64x4(_mm512_castsi256_si512(r0), r1, 1);
    __m512i idx = _mm512_add_epi8(
        _mm512_or_si512(rel, _mm512_slli_epi16(rel, 8)), add_hi1);
    __m256i f0 = _mm512_cvtepi32_epi16(_mm512_srli_epi16(vx0, 9));
    __m256i f1 = _mm512_cvtepi32_epi16(_mm512_srli_epi16(vx1, 9));
    vx0 = _mm512_add_epi32(vx0, vdx32);
    vx1 = _mm512_add_epi32(vx1, vdx32);
    __m512i f = _mm512_inserti64x4(_mm512_castsi256_si512(f0), f1, 1);
    __m512i w =
        _mm512_xor_si512(_mm512_or_si512(f, _mm512_slli_epi16(f, 8)), mask_7f);
    __m512i s0 = _mm512_loadu_si512((const __m512i*)(src_ptr + base));
    __m512i s1 = _mm512_loadu_si512((const __m512i*)(src_ptr + base + 64));
    __m512i pix = Permutex2varEpi8(s0, idx, s1);
    __m512i a = _mm512_and_si512(pix, mask_ff);
    __m512i res = _mm512_srli_epi16(
        _mm512_add_epi16(_mm512_add_epi16(_mm512_maddubs_epi16(pix, w), a),
                         round_40),
        7);
    _mm256_storeu_si256((__m256i*)dst_ptr, _mm512_cvtepi16_epi8(res));
    dst_ptr += 32;
    dst_width -= 32;
  }
  while (dst_width > 0) {
    int base = x >> 16;
    int avail = max_valid_end - base;
    __mmask64 k0 = (avail >= 64) ? ~0ULL : ((1ULL << avail) - 1);
    __mmask64 k1 =
        (avail <= 64) ? 0ULL
                      : ((avail >= 128) ? ~0ULL : ((1ULL << (avail - 64)) - 1));
    int n_out = (dst_width >= 32) ? 32 : dst_width;
    __mmask32 kout = (n_out >= 32) ? 0xffffffffU : ((1U << n_out) - 1);
    x += dx32;
    __m512i vbase = _mm512_set1_epi32(base);
    __m256i r0 = _mm512_cvtepi32_epi16(
        _mm512_sub_epi32(_mm512_srli_epi32(vx0, 16), vbase));
    __m256i r1 = _mm512_cvtepi32_epi16(
        _mm512_sub_epi32(_mm512_srli_epi32(vx1, 16), vbase));
    __m512i rel = _mm512_inserti64x4(_mm512_castsi256_si512(r0), r1, 1);
    __m512i idx = _mm512_add_epi8(
        _mm512_or_si512(rel, _mm512_slli_epi16(rel, 8)), add_hi1);
    __m256i f0 = _mm512_cvtepi32_epi16(_mm512_srli_epi16(vx0, 9));
    __m256i f1 = _mm512_cvtepi32_epi16(_mm512_srli_epi16(vx1, 9));
    vx0 = _mm512_add_epi32(vx0, vdx32);
    vx1 = _mm512_add_epi32(vx1, vdx32);
    __m512i f = _mm512_inserti64x4(_mm512_castsi256_si512(f0), f1, 1);
    __m512i w =
        _mm512_xor_si512(_mm512_or_si512(f, _mm512_slli_epi16(f, 8)), mask_7f);
    __m512i s0 = _mm512_maskz_loadu_epi8(k0, src_ptr + base);
    __m512i s1 = _mm512_maskz_loadu_epi8(k1, src_ptr + base + 64);
    __m512i pix = Permutex2varEpi8(s0, idx, s1);
    __m512i a = _mm512_and_si512(pix, mask_ff);
    __m512i res = _mm512_srli_epi16(
        _mm512_add_epi16(_mm512_add_epi16(_mm512_maddubs_epi16(pix, w), a),
                         round_40),
        7);
    _mm256_mask_storeu_epi8(dst_ptr, kout, _mm512_cvtepi16_epi8(res));
    dst_ptr += 32;
    dst_width -= 32;
  }
}
#endif  // HAS_SCALEFILTERCOLS_AVX512VBMI

#ifdef HAS_SCALEFILTERCOLS_16_SSE2
void ScaleFilterCols_16_SSE2(uint16_t* dst_ptr,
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
  int n = dst_width & ~7;
  int r = dst_width & 7;
  if (n > 0) {
    uint32_t ux = (uint32_t)x;
    uint32_t udx = (uint32_t)dx;
    __m128i vf =
        _mm_set_epi16((int16_t)(ux + 7u * udx), (int16_t)(ux + 6u * udx),
                      (int16_t)(ux + 5u * udx), (int16_t)(ux + 4u * udx),
                      (int16_t)(ux + 3u * udx), (int16_t)(ux + 2u * udx),
                      (int16_t)(ux + 1u * udx), (int16_t)(ux));
    __m128i vdx8 = _mm_set1_epi16((int16_t)(8u * udx));
    __m128i sign16 = _mm_set1_epi16((int16_t)0x8000);
    for (int i = 0; i < n; i += 8) {
      uint32_t p0, p1, p2, p3, p4, p5, p6, p7;
      memcpy(&p0, src_ptr + (ux >> 16), 4);
      ux += udx;
      memcpy(&p1, src_ptr + (ux >> 16), 4);
      ux += udx;
      memcpy(&p2, src_ptr + (ux >> 16), 4);
      ux += udx;
      memcpy(&p3, src_ptr + (ux >> 16), 4);
      ux += udx;
      memcpy(&p4, src_ptr + (ux >> 16), 4);
      ux += udx;
      memcpy(&p5, src_ptr + (ux >> 16), 4);
      ux += udx;
      memcpy(&p6, src_ptr + (ux >> 16), 4);
      ux += udx;
      memcpy(&p7, src_ptr + (ux >> 16), 4);
      ux += udx;
      __m128i v0 = _mm_set_epi32((int)p3, (int)p2, (int)p1, (int)p0);
      __m128i v1 = _mm_set_epi32((int)p7, (int)p6, (int)p5, (int)p4);
      __m128i t0 = _mm_unpacklo_epi16(v0, v1);
      __m128i t1 = _mm_unpackhi_epi16(v0, v1);
      __m128i u0 = _mm_unpacklo_epi16(t0, t1);
      __m128i u1 = _mm_unpackhi_epi16(t0, t1);
      __m128i a = _mm_unpacklo_epi16(u0, u1);
      __m128i b = _mm_unpackhi_epi16(u0, u1);
      __m128i hi_b = _mm_mulhi_epu16(b, vf);
      __m128i hi_a = _mm_mulhi_epu16(a, vf);
      __m128i lo_b = _mm_mullo_epi16(b, vf);
      __m128i lo_a = _mm_mullo_epi16(a, vf);
      __m128i c1 = _mm_srli_epi16(lo_b, 15);
      __m128i neg_b1 = _mm_cmpgt_epi16(_mm_xor_si128(lo_a, sign16), lo_b);
      __m128i res = _mm_add_epi16(
          _mm_add_epi16(_mm_sub_epi16(_mm_add_epi16(a, hi_b), hi_a), c1),
          neg_b1);
      _mm_storeu_si128((__m128i*)dst_ptr, res);
      vf = _mm_add_epi16(vf, vdx8);
      dst_ptr += 8;
    }
    x = (int)ux;
  }
  if (r > 0) {
    ScaleFilterCols_16_C(dst_ptr, src_ptr, r, x, dx);
  }
}
#endif  // HAS_SCALEFILTERCOLS_16_SSE2

#ifdef HAS_SCALEFILTERCOLS_16_AVX2
LIBYUV_TARGET_AVX2
void ScaleFilterCols_16_AVX2(uint16_t* dst_ptr,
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
  __m256i mask_ffff = _mm256_set1_epi32(0xffff);
  __m256i half = _mm256_set1_epi32(0x8000);
  __m256i pack_lo = _mm256_setr_epi8(0, 1, 4, 5, 8, 9, 12, 13, -1, -1, -1, -1,
                                     -1, -1, -1, -1, 0, 1, 4, 5, 8, 9, 12, 13,
                                     -1, -1, -1, -1, -1, -1, -1, -1);
  if (dst_width >= 8 && dx > 0 && dx <= 0x20000) {
    int max_valid_end = (int)(x_last >> 16) + 2;
    int64_t limit = ((int64_t)(max_valid_end - 7) << 16) - 1;
    int64_t first_x4 = (int64_t)x + 4LL * dx;
    if (first_x4 <= limit) {
      int64_t max_iters = (limit - first_x4) / (8LL * dx) + 1;
      int fast_iters = dst_width >> 3;
      if (max_iters < fast_iters) {
        fast_iters = (int)max_iters;
      }
      if (fast_iters > 0) {
        __m256i step = _mm256_setr_epi32(0, 1, 2, 3, 4, 5, 6, 7);
        __m256i vx =
            _mm256_add_epi32(_mm256_set1_epi32(x),
                             _mm256_mullo_epi32(_mm256_set1_epi32(dx), step));
        __m256i vdx8 = _mm256_set1_epi32(dx << 3);
        __m256i shuf_pair = _mm256_setr_epi8(0, 0, 0, 0, 4, 4, 4, 4, 8, 8, 8, 8,
                                             12, 12, 12, 12, 0, 0, 0, 0, 4, 4,
                                             4, 4, 8, 8, 8, 8, 12, 12, 12, 12);
        __m256i byte_ramp = _mm256_set1_epi32(0x03020100);
        int x4 = (int)first_x4;
        int dx8 = dx << 3;
        for (int i = 0; i < fast_iters; ++i) {
          int b0 = x >> 16;
          int b1 = x4 >> 16;
          x += dx8;
          x4 += dx8;
          __m256i xi = _mm256_srli_epi32(vx, 16);
          __m256i base_v = _mm256_shuffle_epi32(xi, 0);
          __m256i rel = _mm256_slli_epi32(_mm256_sub_epi32(xi, base_v), 1);
          __m256i shuf =
              _mm256_add_epi8(_mm256_shuffle_epi8(rel, shuf_pair), byte_ramp);
          __m256i f = _mm256_and_si256(vx, mask_ffff);
          vx = _mm256_add_epi32(vx, vdx8);
          __m128i lo = _mm_loadu_si128((const __m128i*)(src_ptr + b0));
          __m128i hi = _mm_loadu_si128((const __m128i*)(src_ptr + b1));
          __m256i raw = _mm256_shuffle_epi8(
              _mm256_inserti128_si256(_mm256_castsi128_si256(lo), hi, 1), shuf);
          __m256i a = _mm256_and_si256(raw, mask_ffff);
          __m256i b = _mm256_srli_epi32(raw, 16);
          __m256i prod = _mm256_mullo_epi32(_mm256_sub_epi32(b, a), f);
          __m256i sum = _mm256_add_epi32(
              _mm256_add_epi32(_mm256_slli_epi32(a, 16), half), prod);
          __m256i res = _mm256_permute4x64_epi64(
              _mm256_shuffle_epi8(_mm256_srli_epi32(sum, 16), pack_lo), 0xd8);
          _mm_storeu_si128((__m128i*)dst_ptr, _mm256_castsi256_si128(res));
          dst_ptr += 8;
        }
        dst_width -= fast_iters * 8;
      }
    }
  }
  int n = dst_width & ~7;
  int r = dst_width & 7;
  if (n > 0) {
    uint32_t ux = (uint32_t)x;
    uint32_t udx = (uint32_t)dx;
    __m256i step = _mm256_setr_epi32(0, 1, 2, 3, 4, 5, 6, 7);
    __m256i vx = _mm256_add_epi32(
        _mm256_set1_epi32(x), _mm256_mullo_epi32(_mm256_set1_epi32(dx), step));
    __m256i vdx8 = _mm256_set1_epi32((int)(8u * udx));
    for (int i = 0; i < n; i += 8) {
      uint32_t p0, p1, p2, p3, p4, p5, p6, p7;
      memcpy(&p0, src_ptr + (ux >> 16), 4);
      ux += udx;
      memcpy(&p1, src_ptr + (ux >> 16), 4);
      ux += udx;
      memcpy(&p2, src_ptr + (ux >> 16), 4);
      ux += udx;
      memcpy(&p3, src_ptr + (ux >> 16), 4);
      ux += udx;
      memcpy(&p4, src_ptr + (ux >> 16), 4);
      ux += udx;
      memcpy(&p5, src_ptr + (ux >> 16), 4);
      ux += udx;
      memcpy(&p6, src_ptr + (ux >> 16), 4);
      ux += udx;
      memcpy(&p7, src_ptr + (ux >> 16), 4);
      ux += udx;
      __m256i raw = _mm256_setr_epi32((int)p0, (int)p1, (int)p2, (int)p3,
                                      (int)p4, (int)p5, (int)p6, (int)p7);
      __m256i f = _mm256_and_si256(vx, mask_ffff);
      vx = _mm256_add_epi32(vx, vdx8);
      __m256i a = _mm256_and_si256(raw, mask_ffff);
      __m256i b = _mm256_srli_epi32(raw, 16);
      __m256i prod = _mm256_mullo_epi32(_mm256_sub_epi32(b, a), f);
      __m256i sum = _mm256_add_epi32(
          _mm256_add_epi32(_mm256_slli_epi32(a, 16), half), prod);
      __m256i res = _mm256_permute4x64_epi64(
          _mm256_shuffle_epi8(_mm256_srli_epi32(sum, 16), pack_lo), 0xd8);
      _mm_storeu_si128((__m128i*)dst_ptr, _mm256_castsi256_si128(res));
      dst_ptr += 8;
    }
    x = (int)ux;
  }
  if (r > 0) {
    ScaleFilterCols_16_C(dst_ptr, src_ptr, r, x, dx);
  }
}
#endif  // HAS_SCALEFILTERCOLS_16_AVX2

#ifdef HAS_SCALEFILTERCOLS_16_AVX512BW
LIBYUV_TARGET_AVX512BW
void ScaleFilterCols_16_AVX512BW(uint16_t* dst_ptr,
                                 const uint16_t* src_ptr,
                                 int dst_width,
                                 int x,
                                 int dx) {
  if (dst_width <= 0) {
    return;
  }
  int64_t x_last = (int64_t)x + (int64_t)(dst_width - 1) * (int64_t)dx;
  if (dx <= 0 || dx > 0x40000 || x < 0 || x_last > 0x7fff0000LL) {
#if defined(HAS_SCALEFILTERCOLS_16_AVX2)
    ScaleFilterCols_16_AVX2(dst_ptr, src_ptr, dst_width, x, dx);
#else
    ScaleFilterCols_16_C(dst_ptr, src_ptr, dst_width, x, dx);
#endif
    return;
  }
  int max_valid_end = (int)(x_last >> 16) + 2;
  int win = (dx <= 0x20000) ? 32 : 64;
  int fast_iters = 0;
  if (max_valid_end >= win) {
    int64_t limit = ((int64_t)(max_valid_end - win + 1) << 16) - 1;
    if ((int64_t)x <= limit) {
      int64_t max_iters = (limit - (int64_t)x) / (16LL * dx) + 1;
      fast_iters = dst_width >> 4;
      if (max_iters < fast_iters) {
        fast_iters = (int)max_iters;
      }
    }
  }
  int tail_width = dst_width - (fast_iters << 4);
  __m512i step =
      _mm512_setr_epi32(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15);
  __m512i vx = _mm512_add_epi32(
      _mm512_set1_epi32(x), _mm512_mullo_epi32(_mm512_set1_epi32(dx), step));
  __m512i vdx16 = _mm512_set1_epi32(dx << 4);
  __m512i mask_ffff = _mm512_set1_epi32(0xffff);
  __m512i half = _mm512_set1_epi32(0x8000);
  __m512i hi_one = _mm512_set1_epi32(0x00010000);
  uint32_t ux = (uint32_t)x;
  uint32_t dx16 = (uint32_t)dx << 4;

  if (dx <= 0x20000) {
    for (int i = 0; i < fast_iters; ++i) {
      int base = (int)(ux >> 16);
      ux += dx16;
      __m512i s0 = _mm512_loadu_si512((const __m512i*)(src_ptr + base));
      __m512i rel =
          _mm512_sub_epi32(_mm512_srli_epi32(vx, 16), _mm512_set1_epi32(base));
      __m512i idx = _mm512_or_si512(
          rel, _mm512_add_epi32(_mm512_slli_epi32(rel, 16), hi_one));
      __m512i raw = PermutexvarEpi16(idx, s0);
      __m512i f = _mm512_and_si512(vx, mask_ffff);
      vx = _mm512_add_epi32(vx, vdx16);
      __m512i a = _mm512_and_si512(raw, mask_ffff);
      __m512i b = _mm512_srli_epi32(raw, 16);
      __m512i prod = _mm512_mullo_epi32(_mm512_sub_epi32(b, a), f);
      __m512i sum = _mm512_add_epi32(
          _mm512_add_epi32(_mm512_slli_epi32(a, 16), half), prod);
      _mm256_storeu_si256((__m256i*)dst_ptr,
                          _mm512_cvtepi32_epi16(_mm512_srli_epi32(sum, 16)));
      dst_ptr += 16;
    }
  } else {
    for (int i = 0; i < fast_iters; ++i) {
      int base = (int)(ux >> 16);
      ux += dx16;
      __m512i s0 = _mm512_loadu_si512((const __m512i*)(src_ptr + base));
      __m512i s1 = _mm512_loadu_si512((const __m512i*)(src_ptr + base + 32));
      __m512i rel =
          _mm512_sub_epi32(_mm512_srli_epi32(vx, 16), _mm512_set1_epi32(base));
      __m512i idx = _mm512_or_si512(
          rel, _mm512_add_epi32(_mm512_slli_epi32(rel, 16), hi_one));
      __m512i raw = Permutex2varEpi16(s0, idx, s1);
      __m512i f = _mm512_and_si512(vx, mask_ffff);
      vx = _mm512_add_epi32(vx, vdx16);
      __m512i a = _mm512_and_si512(raw, mask_ffff);
      __m512i b = _mm512_srli_epi32(raw, 16);
      __m512i prod = _mm512_mullo_epi32(_mm512_sub_epi32(b, a), f);
      __m512i sum = _mm512_add_epi32(
          _mm512_add_epi32(_mm512_slli_epi32(a, 16), half), prod);
      _mm256_storeu_si256((__m256i*)dst_ptr,
                          _mm512_cvtepi32_epi16(_mm512_srli_epi32(sum, 16)));
      dst_ptr += 16;
    }
  }
  while (tail_width > 0) {
    int base = (int)(ux >> 16);
    ux += dx16;
    int avail = max_valid_end - base;
    if (avail > 64) {
      avail = 64;
    }
    uint64_t m = (avail >= 64) ? ~0ULL : ((1ULL << avail) - 1u);
    __mmask32 k0 = (__mmask32)m;
    __mmask32 k1 = (__mmask32)(m >> 32);
    int out_n = tail_width >= 16 ? 16 : tail_width;
    __mmask16 kout =
        (out_n >= 16) ? (__mmask16)0xffffu : (__mmask16)((1u << out_n) - 1u);
    __m512i s0 = _mm512_maskz_loadu_epi16(k0, src_ptr + base);
    __m512i s1 = _mm512_maskz_loadu_epi16(k1, src_ptr + base + 32);
    __m512i rel =
        _mm512_sub_epi32(_mm512_srli_epi32(vx, 16), _mm512_set1_epi32(base));
    __m512i idx = _mm512_or_si512(
        rel, _mm512_add_epi32(_mm512_slli_epi32(rel, 16), hi_one));
    __m512i raw = Permutex2varEpi16(s0, idx, s1);
    __m512i f = _mm512_and_si512(vx, mask_ffff);
    vx = _mm512_add_epi32(vx, vdx16);
    __m512i a = _mm512_and_si512(raw, mask_ffff);
    __m512i b = _mm512_srli_epi32(raw, 16);
    __m512i prod = _mm512_mullo_epi32(_mm512_sub_epi32(b, a), f);
    __m512i sum = _mm512_add_epi32(
        _mm512_add_epi32(_mm512_slli_epi32(a, 16), half), prod);
    _mm256_mask_storeu_epi16(dst_ptr, kout,
                             _mm512_cvtepi32_epi16(_mm512_srli_epi32(sum, 16)));
    dst_ptr += 16;
    tail_width -= 16;
  }
  _mm256_zeroupper();
}
#endif  // HAS_SCALEFILTERCOLS_16_AVX512BW

#ifdef HAS_SCALEUVFILTERCOLS_AVX2
static const int32_t kStep0_7_UVFilter[8] = {0, 1, 2, 3, 4, 5, 6, 7};
static const uvec8 kShuffleColUV = {0u, 2u,  1u, 3u,  4u,  6u,  5u,  7u,
                                    8u, 10u, 9u, 11u, 12u, 14u, 13u, 15u};
static const uvec8 kShuffleFracUV = {0u, 0u, 0u, 0u,  4u,  4u,  4u,  4u,
                                     8u, 8u, 8u, 8u, 12u, 12u, 12u, 12u};

LIBYUV_TARGET_AVX2
void ScaleUVFilterCols_AVX2(uint8_t* dst_uv,
                            const uint8_t* src_uv,
                            int dst_width,
                            int x,
                            int dx) {
  if (dst_width >= 4 && dx > 0 && dx <= 0x40000 && x >= 0) {
    int64_t x_last = (int64_t)x + (int64_t)(dst_width - 1) * (int64_t)dx;
    if (x_last < 0x7f000000LL) {
      int max_valid_end = (int)(x_last >> 16) + 2;
      int64_t limit = ((int64_t)(max_valid_end - 7) << 16) - 1;
      if (dx <= 0x20000 && dst_width >= 8) {
        int64_t first_x4 = (int64_t)x + 4LL * dx;
        if (first_x4 <= limit) {
          int64_t max_iters = (limit - first_x4) / (8LL * dx) + 1;
          int fast_iters = dst_width >> 3;
          if (max_iters < fast_iters) {
            fast_iters = (int)max_iters;
          }
          if (fast_iters > 0) {
            const __m256i shuf_frac = _mm256_broadcastsi128_si256(
                _mm_loadu_si128((const __m128i*)&kShuffleFracUV));
            const __m256i mask_7f = _mm256_set1_epi16(0x007f);
            const __m256i mask_ff = _mm256_set1_epi16(0x00ff);
            const __m256i round_40 = _mm256_set1_epi16(0x0040);
            const __m256i off0213 = _mm256_set1_epi32(0x03010200);
            __m256i vx = _mm256_add_epi32(
                _mm256_set1_epi32(x),
                _mm256_mullo_epi32(
                    _mm256_set1_epi32(dx),
                    _mm256_loadu_si256((const __m256i*)kStep0_7_UVFilter)));
            const __m256i vdx8 = _mm256_slli_epi32(_mm256_set1_epi32(dx), 3);
            int x4 = (int)first_x4;
            const int dx8 = dx << 3;
            for (int it = 0; it < fast_iters; ++it) {
              ptrdiff_t base0 = (ptrdiff_t)(x >> 16);
              ptrdiff_t base4 = (ptrdiff_t)(x4 >> 16);
              x += dx8;
              x4 += dx8;
              __m256i xi = _mm256_srli_epi32(vx, 16);
              __m256i rel =
                  _mm256_sub_epi32(xi, _mm256_shuffle_epi32(xi, 0x00));
              __m256i shuf = _mm256_add_epi8(
                  _mm256_shuffle_epi8(_mm256_slli_epi32(rel, 1), shuf_frac),
                  off0213);
              __m256i weights = _mm256_xor_si256(
                  _mm256_shuffle_epi8(_mm256_srli_epi16(vx, 9), shuf_frac),
                  mask_7f);
              vx = _mm256_add_epi32(vx, vdx8);
              __m256i s = _mm256_inserti128_si256(
                  _mm256_castsi128_si256(
                      _mm_loadu_si128((const __m128i*)(src_uv + base0 * 2))),
                  _mm_loadu_si128((const __m128i*)(src_uv + base4 * 2)), 1);
              __m256i pix = _mm256_shuffle_epi8(s, shuf);
              __m256i a = _mm256_and_si256(pix, mask_ff);
              __m256i res = _mm256_srli_epi16(
                  _mm256_add_epi16(
                      _mm256_add_epi16(_mm256_maddubs_epi16(pix, weights), a),
                      round_40),
                  7);
              res =
                  _mm256_permute4x64_epi64(_mm256_packus_epi16(res, res), 0xd8);
              _mm_storeu_si128((__m128i*)dst_uv, _mm256_castsi256_si128(res));
              dst_uv += 16;
            }
            dst_width -= fast_iters * 8;
          }
        }
      } else if (dx > 0x20000) {
        int64_t first_x2 = (int64_t)x + 2LL * dx;
        if (first_x2 <= limit) {
          int64_t max_iters = (limit - first_x2) / (4LL * dx) + 1;
          int fast_iters = dst_width >> 2;
          if (max_iters < fast_iters) {
            fast_iters = (int)max_iters;
          }
          if (fast_iters > 0) {
            static const int32_t kStep0_3_Dup_UVFilter[8] = {0, 1, 0, 1,
                                                             2, 3, 2, 3};
            const __m256i shuf_frac = _mm256_broadcastsi128_si256(
                _mm_loadu_si128((const __m128i*)&kShuffleFracUV));
            const __m256i mask_7f = _mm256_set1_epi16(0x007f);
            const __m256i mask_ff = _mm256_set1_epi16(0x00ff);
            const __m256i round_40 = _mm256_set1_epi16(0x0040);
            const __m256i off0213 = _mm256_set1_epi32(0x03010200);
            __m256i vx = _mm256_add_epi32(
                _mm256_set1_epi32(x),
                _mm256_mullo_epi32(
                    _mm256_set1_epi32(dx),
                    _mm256_loadu_si256(
                        (const __m256i*)kStep0_3_Dup_UVFilter)));
            const __m256i vdx4 = _mm256_slli_epi32(_mm256_set1_epi32(dx), 2);
            int x2 = (int)first_x2;
            const int dx4 = dx << 2;
            for (int it = 0; it < fast_iters; ++it) {
              ptrdiff_t base0 = (ptrdiff_t)(x >> 16);
              ptrdiff_t base2 = (ptrdiff_t)(x2 >> 16);
              x += dx4;
              x2 += dx4;
              __m256i xi = _mm256_srli_epi32(vx, 16);
              __m256i rel =
                  _mm256_sub_epi32(xi, _mm256_shuffle_epi32(xi, 0x00));
              __m256i shuf = _mm256_add_epi8(
                  _mm256_shuffle_epi8(_mm256_slli_epi32(rel, 1), shuf_frac),
                  off0213);
              __m256i weights = _mm256_xor_si256(
                  _mm256_shuffle_epi8(_mm256_srli_epi16(vx, 9), shuf_frac),
                  mask_7f);
              vx = _mm256_add_epi32(vx, vdx4);
              __m256i s = _mm256_inserti128_si256(
                  _mm256_castsi128_si256(
                      _mm_loadu_si128((const __m128i*)(src_uv + base0 * 2))),
                  _mm_loadu_si128((const __m128i*)(src_uv + base2 * 2)), 1);
              __m256i pix = _mm256_shuffle_epi8(s, shuf);
              __m256i a = _mm256_and_si256(pix, mask_ff);
              __m256i res = _mm256_srli_epi16(
                  _mm256_add_epi16(
                      _mm256_add_epi16(_mm256_maddubs_epi16(pix, weights), a),
                      round_40),
                  7);
              res =
                  _mm256_permute4x64_epi64(_mm256_packus_epi16(res, res), 0xd8);
              __m128i out =
                  _mm_shuffle_epi32(_mm256_castsi256_si128(res), 0x08);
              _mm_storel_epi64((__m128i*)dst_uv, out);
              dst_uv += 8;
            }
            dst_width -= fast_iters * 4;
          }
        }
      }
    }
  }
  int n = dst_width & ~7;
  int r = dst_width & 7;
  if (n > 0) {
    SIMD_ALIGNED(int32_t xi_buf[8]);
    SIMD_ALIGNED(uint32_t pix_buf[8]);
    const __m256i shuf_uv = _mm256_broadcastsi128_si256(
        _mm_loadu_si128((const __m128i*)&kShuffleColUV));
    const __m256i shuf_frac = _mm256_broadcastsi128_si256(
        _mm_loadu_si128((const __m128i*)&kShuffleFracUV));
    const __m256i mask_7f = _mm256_set1_epi16(0x007f);
    const __m256i mask_ff = _mm256_set1_epi16(0x00ff);
    const __m256i round_40 = _mm256_set1_epi16(0x0040);
    __m256i vx = _mm256_add_epi32(
        _mm256_set1_epi32(x),
        _mm256_mullo_epi32(
            _mm256_set1_epi32(dx),
            _mm256_loadu_si256((const __m256i*)kStep0_7_UVFilter)));
    const __m256i vdx8 = _mm256_slli_epi32(_mm256_set1_epi32(dx), 3);
    for (int i = 0; i < n; i += 8) {
      _mm256_storeu_si256((__m256i*)xi_buf, _mm256_srai_epi32(vx, 16));
      __m256i weights = _mm256_xor_si256(
          _mm256_shuffle_epi8(_mm256_srli_epi16(vx, 9), shuf_frac), mask_7f);
      vx = _mm256_add_epi32(vx, vdx8);
      pix_buf[0] = LoadU32(src_uv + (ptrdiff_t)xi_buf[0] * 2);
      pix_buf[1] = LoadU32(src_uv + (ptrdiff_t)xi_buf[1] * 2);
      pix_buf[2] = LoadU32(src_uv + (ptrdiff_t)xi_buf[2] * 2);
      pix_buf[3] = LoadU32(src_uv + (ptrdiff_t)xi_buf[3] * 2);
      pix_buf[4] = LoadU32(src_uv + (ptrdiff_t)xi_buf[4] * 2);
      pix_buf[5] = LoadU32(src_uv + (ptrdiff_t)xi_buf[5] * 2);
      pix_buf[6] = LoadU32(src_uv + (ptrdiff_t)xi_buf[6] * 2);
      pix_buf[7] = LoadU32(src_uv + (ptrdiff_t)xi_buf[7] * 2);
      __m256i pix = _mm256_shuffle_epi8(
          _mm256_loadu_si256((const __m256i*)pix_buf), shuf_uv);
      __m256i a = _mm256_and_si256(pix, mask_ff);
      __m256i res = _mm256_srli_epi16(
          _mm256_add_epi16(_mm256_add_epi16(_mm256_maddubs_epi16(pix, weights),
                                            a),
                           round_40),
          7);
      res = _mm256_permute4x64_epi64(_mm256_packus_epi16(res, res), 0xd8);
      _mm_storeu_si128((__m128i*)dst_uv, _mm256_castsi256_si128(res));
      dst_uv += 16;
    }
    x = (int)((uint32_t)x + (uint32_t)n * (uint32_t)dx);
  }
  _mm256_zeroupper();
  for (int j = 0; j < r; ++j) {
    ptrdiff_t xi = (ptrdiff_t)(x >> 16) * 2;
    int xf = (x >> 9) & 0x7f;
    const uint8_t* a = src_uv + xi;
    const uint8_t* b = a + 2;
    dst_uv[0] = (uint8_t)(a[0] + ((xf * (b[0] - a[0]) + 64) >> 7));
    dst_uv[1] = (uint8_t)(a[1] + ((xf * (b[1] - a[1]) + 64) >> 7));
    dst_uv += 2;
    x = (int)((uint32_t)x + (uint32_t)dx);
  }
}
#endif  // HAS_SCALEUVFILTERCOLS_AVX2

#ifdef HAS_SCALEUVFILTERCOLS_AVX512BW
static const int32_t kStep0_15_UVFilter[16] = {0, 1, 2,  3,  4,  5,  6,  7,
                                               8, 9, 10, 11, 12, 13, 14, 15};

LIBYUV_TARGET_AVX512BW
void ScaleUVFilterCols_AVX512BW(uint8_t* dst_uv,
                                const uint8_t* src_uv,
                                int dst_width,
                                int x,
                                int dx) {
  if (dst_width <= 0) {
    return;
  }
  int64_t x_last = (int64_t)x + (int64_t)(dst_width - 1) * (int64_t)dx;
  if (dx <= 0 || dx > 0x40000 || x < 0 || x_last >= 0x7f000000LL) {
    ScaleUVFilterCols_AVX2(dst_uv, src_uv, dst_width, x, dx);
    return;
  }
  const int max_valid_end = (int)(x_last >> 16) + 2;
  const __m512i shuf_uv = _mm512_broadcast_i32x4(
      _mm_loadu_si128((const __m128i*)&kShuffleColUV));
  const __m512i shuf_frac = _mm512_broadcast_i32x4(
      _mm_loadu_si128((const __m128i*)&kShuffleFracUV));
  const __m512i mask_7f = _mm512_set1_epi16(0x007f);
  const __m512i mask_ff = _mm512_set1_epi16(0x00ff);
  const __m512i round_40 = _mm512_set1_epi16(0x0040);
  const __m512i hi_one = _mm512_set1_epi32(0x00010000);
  const __m512i vdx = _mm512_set1_epi32(dx);
  const __m512i vdx16 = _mm512_slli_epi32(vdx, 4);
  __m512i vx = _mm512_add_epi32(
      _mm512_set1_epi32(x),
      _mm512_mullo_epi32(
          vdx, _mm512_loadu_si512((const __m512i*)kStep0_15_UVFilter)));
  const int dx16 = dx << 4;
  if (dx <= 0x20000) {
    while (dst_width >= 16) {
      int base = x >> 16;
      if (base + 32 > max_valid_end) {
        break;
      }
      x += dx16;
      __m512i s0 =
          _mm512_loadu_si512((const __m512i*)(src_uv + (ptrdiff_t)base * 2));
      __m512i rel = _mm512_sub_epi32(_mm512_srli_epi32(vx, 16),
                                     _mm512_set1_epi32(base));
      __m512i idx = _mm512_or_si512(
          rel, _mm512_add_epi32(_mm512_slli_epi32(rel, 16), hi_one));
      __m512i raw = PermutexvarEpi16(idx, s0);
      __m512i weights = _mm512_xor_si512(
          _mm512_shuffle_epi8(_mm512_srli_epi16(vx, 9), shuf_frac), mask_7f);
      vx = _mm512_add_epi32(vx, vdx16);
      __m512i pix = _mm512_shuffle_epi8(raw, shuf_uv);
      __m512i a = _mm512_and_si512(pix, mask_ff);
      __m512i res = _mm512_srli_epi16(
          _mm512_add_epi16(_mm512_add_epi16(_mm512_maddubs_epi16(pix, weights),
                                            a),
                           round_40),
          7);
      _mm256_storeu_si256((__m256i*)dst_uv, _mm512_cvtepi16_epi8(res));
      dst_uv += 32;
      dst_width -= 16;
    }
    while (dst_width > 0) {
      int base = x >> 16;
      int avail = max_valid_end - base;
      if (avail > 32) {
        avail = 32;
      }
      __mmask32 k0 =
          (avail >= 32) ? 0xffffffffU : (__mmask32)((1ULL << avail) - 1);
      int n_out = (dst_width >= 16) ? 16 : dst_width;
      __mmask16 kout = (n_out >= 16) ? 0xffffU : (__mmask16)((1U << n_out) - 1);
      x += dx16;
      __m512i s0 = _mm512_maskz_loadu_epi16(k0, src_uv + (ptrdiff_t)base * 2);
      __m512i rel = _mm512_sub_epi32(_mm512_srli_epi32(vx, 16),
                                     _mm512_set1_epi32(base));
      __m512i idx = _mm512_or_si512(
          rel, _mm512_add_epi32(_mm512_slli_epi32(rel, 16), hi_one));
      __m512i raw = PermutexvarEpi16(idx, s0);
      __m512i weights = _mm512_xor_si512(
          _mm512_shuffle_epi8(_mm512_srli_epi16(vx, 9), shuf_frac), mask_7f);
      vx = _mm512_add_epi32(vx, vdx16);
      __m512i pix = _mm512_shuffle_epi8(raw, shuf_uv);
      __m512i a = _mm512_and_si512(pix, mask_ff);
      __m512i res = _mm512_srli_epi16(
          _mm512_add_epi16(_mm512_add_epi16(_mm512_maddubs_epi16(pix, weights),
                                            a),
                           round_40),
          7);
      _mm256_mask_storeu_epi16(dst_uv, kout, _mm512_cvtepi16_epi8(res));
      dst_uv += 32;
      dst_width -= 16;
    }
    _mm256_zeroupper();
    return;
  }
  // 0x20000 < dx <= 0x40000: 2-ZMM (64 UV pixels = 128 bytes) gather via
  // Permutex2varEpi16, 16 UV pixels/iter.
  while (dst_width >= 16) {
    int base = x >> 16;
    if (base + 64 > max_valid_end) {
      break;
    }
    x += dx16;
    __m512i s0 =
        _mm512_loadu_si512((const __m512i*)(src_uv + (ptrdiff_t)base * 2));
    __m512i s1 = _mm512_loadu_si512(
        (const __m512i*)(src_uv + (ptrdiff_t)(base + 32) * 2));
    __m512i rel = _mm512_sub_epi32(_mm512_srli_epi32(vx, 16),
                                   _mm512_set1_epi32(base));
    __m512i idx = _mm512_or_si512(
        rel, _mm512_add_epi32(_mm512_slli_epi32(rel, 16), hi_one));
    __m512i raw = Permutex2varEpi16(s0, idx, s1);
    __m512i weights = _mm512_xor_si512(
        _mm512_shuffle_epi8(_mm512_srli_epi16(vx, 9), shuf_frac), mask_7f);
    vx = _mm512_add_epi32(vx, vdx16);
    __m512i pix = _mm512_shuffle_epi8(raw, shuf_uv);
    __m512i a = _mm512_and_si512(pix, mask_ff);
    __m512i res = _mm512_srli_epi16(
        _mm512_add_epi16(_mm512_add_epi16(_mm512_maddubs_epi16(pix, weights),
                                          a),
                         round_40),
        7);
    _mm256_storeu_si256((__m256i*)dst_uv, _mm512_cvtepi16_epi8(res));
    dst_uv += 32;
    dst_width -= 16;
  }
  while (dst_width > 0) {
    int base = x >> 16;
    int avail = max_valid_end - base;
    if (avail > 64) {
      avail = 64;
    }
    uint64_t m = (avail >= 64) ? ~0ULL : ((1ULL << avail) - 1);
    __mmask32 k0 = (__mmask32)m;
    __mmask32 k1 = (__mmask32)(m >> 32);
    int n_out = (dst_width >= 16) ? 16 : dst_width;
    __mmask16 kout = (n_out >= 16) ? 0xffffU : (__mmask16)((1U << n_out) - 1);
    x += dx16;
    __m512i s0 = _mm512_maskz_loadu_epi16(k0, src_uv + (ptrdiff_t)base * 2);
    __m512i s1 =
        _mm512_maskz_loadu_epi16(k1, src_uv + (ptrdiff_t)(base + 32) * 2);
    __m512i rel = _mm512_sub_epi32(_mm512_srli_epi32(vx, 16),
                                   _mm512_set1_epi32(base));
    __m512i idx = _mm512_or_si512(
        rel, _mm512_add_epi32(_mm512_slli_epi32(rel, 16), hi_one));
    __m512i raw = Permutex2varEpi16(s0, idx, s1);
    __m512i weights = _mm512_xor_si512(
        _mm512_shuffle_epi8(_mm512_srli_epi16(vx, 9), shuf_frac), mask_7f);
    vx = _mm512_add_epi32(vx, vdx16);
    __m512i pix = _mm512_shuffle_epi8(raw, shuf_uv);
    __m512i a = _mm512_and_si512(pix, mask_ff);
    __m512i res = _mm512_srli_epi16(
        _mm512_add_epi16(_mm512_add_epi16(_mm512_maddubs_epi16(pix, weights),
                                          a),
                         round_40),
        7);
    _mm256_mask_storeu_epi16(dst_uv, kout, _mm512_cvtepi16_epi8(res));
    dst_uv += 32;
    dst_width -= 16;
  }
  _mm256_zeroupper();
}
#endif  // HAS_SCALEUVFILTERCOLS_AVX512BW

#ifdef HAS_SCALECOLS_AVX2
LIBYUV_TARGET_AVX2
void ScaleCols_AVX2(uint8_t* dst_ptr,
                    const uint8_t* src_ptr,
                    int dst_width,
                    int x,
                    int dx) {
  if (dst_width <= 0) {
    return;
  }
  int64_t x_last = (int64_t)x + (int64_t)(dst_width - 1) * (int64_t)dx;
  if (x < 0 || dx <= 0 || x_last < 0 || x_last > 0x7fff0000LL) {
    ScaleCols_C(dst_ptr, src_ptr, dst_width, x, dx);
    return;
  }
  int max_valid_end = (int)(x_last >> 16) + 1;
  int64_t limit = ((int64_t)(max_valid_end - 15) << 16) - 1;
  if (dx <= 0x20000 && dst_width >= 16) {
    int64_t first_x8 = (int64_t)x + 8LL * dx;
    if (first_x8 <= limit) {
      int64_t max_iters = (limit - first_x8) / (16LL * dx) + 1;
      int fast_iters = dst_width >> 4;
      if (max_iters < fast_iters) {
        fast_iters = (int)max_iters;
      }
      if (fast_iters > 0) {
        const __m256i vdx = _mm256_set1_epi32(dx);
        const __m256i vdx16 = _mm256_slli_epi32(vdx, 4);
        __m256i vx0 = _mm256_add_epi32(
            _mm256_set1_epi32(x),
            _mm256_mullo_epi32(vdx,
                               _mm256_setr_epi32(0, 1, 2, 3, 8, 9, 10, 11)));
        __m256i vx1 = _mm256_add_epi32(
            _mm256_set1_epi32(x),
            _mm256_mullo_epi32(vdx,
                               _mm256_setr_epi32(4, 5, 6, 7, 12, 13, 14, 15)));
        int x8 = (int)first_x8;
        int dx16 = dx << 4;
        for (int it = 0; it < fast_iters; ++it) {
          ptrdiff_t base0 = (ptrdiff_t)(x >> 16);
          ptrdiff_t base8 = (ptrdiff_t)(x8 >> 16);
          x += dx16;
          x8 += dx16;
          __m256i xi0 = _mm256_srli_epi32(vx0, 16);
          __m256i xi1 = _mm256_srli_epi32(vx1, 16);
          vx0 = _mm256_add_epi32(vx0, vdx16);
          vx1 = _mm256_add_epi32(vx1, vdx16);
          __m256i vbase = _mm256_shuffle_epi32(xi0, 0x00);
          __m256i rel = _mm256_packus_epi32(_mm256_sub_epi32(xi0, vbase),
                                            _mm256_sub_epi32(xi1, vbase));
          __m256i idx = _mm256_packus_epi16(rel, rel);
          __m256i s = _mm256_inserti128_si256(
              _mm256_castsi128_si256(
                  _mm_loadu_si128((const __m128i*)(src_ptr + base0))),
              _mm_loadu_si128((const __m128i*)(src_ptr + base8)), 1);
          __m256i res =
              _mm256_permute4x64_epi64(_mm256_shuffle_epi8(s, idx), 0xd8);
          _mm_storeu_si128((__m128i*)dst_ptr, _mm256_castsi256_si128(res));
          dst_ptr += 16;
        }
        dst_width -= fast_iters * 16;
      }
    }
  } else if (dx <= 0x50000 && dst_width >= 8) {
    int64_t first_x4 = (int64_t)x + 4LL * dx;
    if (first_x4 <= limit) {
      int64_t max_iters = (limit - first_x4) / (8LL * dx) + 1;
      int fast_iters = dst_width >> 3;
      if (max_iters < fast_iters) {
        fast_iters = (int)max_iters;
      }
      if (fast_iters > 0) {
        const __m256i vdx = _mm256_set1_epi32(dx);
        const __m256i vdx8 = _mm256_slli_epi32(vdx, 3);
        __m256i vx = _mm256_add_epi32(
            _mm256_set1_epi32(x),
            _mm256_mullo_epi32(vdx, _mm256_setr_epi32(0, 1, 2, 3, 4, 5, 6, 7)));
        const __m256i pack_d2b = _mm256_setr_epi8(
            0, 4, 8, 12, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 0, 4,
            8, 12, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1);
        int x4 = (int)first_x4;
        int dx8 = dx << 3;
        for (int it = 0; it < fast_iters; ++it) {
          ptrdiff_t base0 = (ptrdiff_t)(x >> 16);
          ptrdiff_t base4 = (ptrdiff_t)(x4 >> 16);
          x += dx8;
          x4 += dx8;
          __m256i xi = _mm256_srli_epi32(vx, 16);
          vx = _mm256_add_epi32(vx, vdx8);
          __m256i vbase = _mm256_shuffle_epi32(xi, 0x00);
          __m256i idx =
              _mm256_shuffle_epi8(_mm256_sub_epi32(xi, vbase), pack_d2b);
          __m256i s = _mm256_inserti128_si256(
              _mm256_castsi128_si256(
                  _mm_loadu_si128((const __m128i*)(src_ptr + base0))),
              _mm_loadu_si128((const __m128i*)(src_ptr + base4)), 1);
          __m256i pix = _mm256_shuffle_epi8(s, idx);
          __m128i out = _mm_unpacklo_epi32(_mm256_castsi256_si128(pix),
                                           _mm256_extracti128_si256(pix, 1));
          _mm_storel_epi64((__m128i*)dst_ptr, out);
          dst_ptr += 8;
        }
        dst_width -= fast_iters * 8;
      }
    }
  }
  if (dst_width > 0) {
    ScaleCols_C(dst_ptr, src_ptr, dst_width, x, dx);
  }
}
#endif  // HAS_SCALECOLS_AVX2

#ifdef HAS_SCALECOLS_16_AVX2
LIBYUV_TARGET_AVX2
void ScaleCols_16_AVX2(uint16_t* dst_ptr,
                       const uint16_t* src_ptr,
                       int dst_width,
                       int x,
                       int dx) {
  if (dst_width <= 0) {
    return;
  }
  int64_t x_last = (int64_t)x + (int64_t)(dst_width - 1) * (int64_t)dx;
  if (x < 0 || dx <= 0 || x_last < 0 || x_last > 0x7fff0000LL) {
    ScaleCols_16_C(dst_ptr, src_ptr, dst_width, x, dx);
    return;
  }
  int max_valid_end = (int)(x_last >> 16) + 1;
  int64_t limit = ((int64_t)(max_valid_end - 7) << 16) - 1;
  if (dx <= 0x25555 && dst_width >= 8) {
    int64_t first_x4 = (int64_t)x + 4LL * dx;
    if (first_x4 <= limit) {
      int64_t max_iters = (limit - first_x4) / (8LL * dx) + 1;
      int fast_iters = dst_width >> 3;
      if (max_iters < fast_iters) {
        fast_iters = (int)max_iters;
      }
      if (fast_iters > 0) {
        const __m256i vdx = _mm256_set1_epi32(dx);
        const __m256i vdx8 = _mm256_slli_epi32(vdx, 3);
        __m256i vx = _mm256_add_epi32(
            _mm256_set1_epi32(x),
            _mm256_mullo_epi32(vdx, _mm256_setr_epi32(0, 1, 2, 3, 4, 5, 6, 7)));
        const __m256i shuf_w4 = _mm256_setr_epi8(
            0, 0, 4, 4, 8, 8, 12, 12, -1, -1, -1, -1, -1, -1, -1, -1, 0, 0, 4,
            4, 8, 8, 12, 12, -1, -1, -1, -1, -1, -1, -1, -1);
        const __m256i add_hi1 = _mm256_set1_epi16(0x0100);
        int x4 = (int)first_x4;
        int dx8 = dx << 3;
        for (int it = 0; it < fast_iters; ++it) {
          ptrdiff_t base0 = (ptrdiff_t)(x >> 16);
          ptrdiff_t base4 = (ptrdiff_t)(x4 >> 16);
          x += dx8;
          x4 += dx8;
          __m256i xi = _mm256_srli_epi32(vx, 16);
          vx = _mm256_add_epi32(vx, vdx8);
          __m256i vbase = _mm256_shuffle_epi32(xi, 0x00);
          __m256i rel = _mm256_slli_epi32(_mm256_sub_epi32(xi, vbase), 1);
          __m256i idx =
              _mm256_add_epi8(_mm256_shuffle_epi8(rel, shuf_w4), add_hi1);
          __m256i s = _mm256_inserti128_si256(
              _mm256_castsi128_si256(
                  _mm_loadu_si128((const __m128i*)(src_ptr + base0))),
              _mm_loadu_si128((const __m128i*)(src_ptr + base4)), 1);
          __m256i res =
              _mm256_permute4x64_epi64(_mm256_shuffle_epi8(s, idx), 0xd8);
          _mm_storeu_si128((__m128i*)dst_ptr, _mm256_castsi256_si128(res));
          dst_ptr += 8;
        }
        dst_width -= fast_iters * 8;
      }
    }
  } else if (dx <= 0x70000 && dst_width >= 4) {
    int64_t first_x2 = (int64_t)x + 2LL * dx;
    if (first_x2 <= limit) {
      int64_t max_iters = (limit - first_x2) / (4LL * dx) + 1;
      int fast_iters = dst_width >> 2;
      if (max_iters < fast_iters) {
        fast_iters = (int)max_iters;
      }
      if (fast_iters > 0) {
        const __m256i vdx = _mm256_set1_epi32(dx);
        const __m256i vdx4 = _mm256_slli_epi32(vdx, 2);
        __m256i vx = _mm256_add_epi32(
            _mm256_set1_epi32(x),
            _mm256_mullo_epi32(vdx, _mm256_setr_epi32(0, 1, 0, 0, 2, 3, 0, 0)));
        const __m256i shuf_w2 = _mm256_setr_epi8(
            0, 0, 4, 4, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 0, 0, 4,
            4, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1);
        const __m256i add_hi1 = _mm256_set1_epi16(0x0100);
        int x2 = (int)first_x2;
        int dx4 = dx << 2;
        for (int it = 0; it < fast_iters; ++it) {
          ptrdiff_t base0 = (ptrdiff_t)(x >> 16);
          ptrdiff_t base2 = (ptrdiff_t)(x2 >> 16);
          x += dx4;
          x2 += dx4;
          __m256i xi = _mm256_srli_epi32(vx, 16);
          vx = _mm256_add_epi32(vx, vdx4);
          __m256i vbase = _mm256_shuffle_epi32(xi, 0x00);
          __m256i rel = _mm256_slli_epi32(_mm256_sub_epi32(xi, vbase), 1);
          __m256i idx =
              _mm256_add_epi8(_mm256_shuffle_epi8(rel, shuf_w2), add_hi1);
          __m256i s = _mm256_inserti128_si256(
              _mm256_castsi128_si256(
                  _mm_loadu_si128((const __m128i*)(src_ptr + base0))),
              _mm_loadu_si128((const __m128i*)(src_ptr + base2)), 1);
          __m256i pix = _mm256_shuffle_epi8(s, idx);
          __m128i out = _mm_unpacklo_epi32(_mm256_castsi256_si128(pix),
                                           _mm256_extracti128_si256(pix, 1));
          _mm_storel_epi64((__m128i*)dst_ptr, out);
          dst_ptr += 4;
        }
        dst_width -= fast_iters * 4;
      }
    }
  }
  if (dst_width > 0) {
    ScaleCols_16_C(dst_ptr, src_ptr, dst_width, x, dx);
  }
}
#endif  // HAS_SCALECOLS_16_AVX2

#ifdef HAS_SCALECOLSUP2_AVX2
LIBYUV_TARGET_AVX2
void ScaleColsUp2_AVX2(uint8_t* dst_ptr,
                       const uint8_t* src_ptr,
                       int dst_width,
                       int x,
                       int dx) {
  (void)x;
  (void)dx;
  while (dst_width >= 32) {
    __m256i s = _mm256_permute4x64_epi64(
        _mm256_zextsi128_si256(_mm_loadu_si128((const __m128i*)src_ptr)), 0xd8);
    src_ptr += 16;
    _mm256_storeu_si256((__m256i*)dst_ptr, _mm256_unpacklo_epi8(s, s));
    dst_ptr += 32;
    dst_width -= 32;
  }
  if (dst_width & 16) {
    __m128i s = _mm_loadl_epi64((const __m128i*)src_ptr);
    src_ptr += 8;
    _mm_storeu_si128((__m128i*)dst_ptr, _mm_unpacklo_epi8(s, s));
    dst_ptr += 16;
  }
  if (dst_width & 8) {
    __m128i s = _mm_cvtsi32_si128((int)LoadU32(src_ptr));
    src_ptr += 4;
    _mm_storel_epi64((__m128i*)dst_ptr, _mm_unpacklo_epi8(s, s));
    dst_ptr += 8;
  }
  if (dst_width & 7) {
    ScaleColsUp2_C(dst_ptr, src_ptr, dst_width & 7, 0, 0);
  }
}
#endif  // HAS_SCALECOLSUP2_AVX2

#ifdef HAS_SCALECOLSUP2_16_AVX2
LIBYUV_TARGET_AVX2
void ScaleColsUp2_16_AVX2(uint16_t* dst_ptr,
                          const uint16_t* src_ptr,
                          int dst_width,
                          int x,
                          int dx) {
  (void)x;
  (void)dx;
  while (dst_width >= 32) {
    __m256i s = _mm256_loadu_si256((const __m256i*)src_ptr);
    src_ptr += 16;
    __m256i lo = _mm256_unpacklo_epi16(s, s);
    __m256i hi = _mm256_unpackhi_epi16(s, s);
    _mm256_storeu_si256((__m256i*)dst_ptr,
                        _mm256_permute2x128_si256(lo, hi, 0x20));
    _mm256_storeu_si256((__m256i*)(dst_ptr + 16),
                        _mm256_permute2x128_si256(lo, hi, 0x31));
    dst_ptr += 32;
    dst_width -= 32;
  }
  if (dst_width & 16) {
    __m256i s = _mm256_permute4x64_epi64(
        _mm256_zextsi128_si256(_mm_loadu_si128((const __m128i*)src_ptr)), 0xd8);
    src_ptr += 8;
    _mm256_storeu_si256((__m256i*)dst_ptr, _mm256_unpacklo_epi16(s, s));
    dst_ptr += 16;
  }
  if (dst_width & 8) {
    __m128i s = _mm_loadl_epi64((const __m128i*)src_ptr);
    src_ptr += 4;
    _mm_storeu_si128((__m128i*)dst_ptr, _mm_unpacklo_epi16(s, s));
    dst_ptr += 8;
  }
  if (dst_width & 4) {
    __m128i s = _mm_cvtsi32_si128((int)LoadU32(src_ptr));
    src_ptr += 2;
    _mm_storel_epi64((__m128i*)dst_ptr, _mm_unpacklo_epi16(s, s));
    dst_ptr += 4;
  }
  if (dst_width & 3) {
    ScaleColsUp2_16_C(dst_ptr, src_ptr, dst_width & 3, 0, 0);
  }
}
#endif  // HAS_SCALECOLSUP2_16_AVX2

#ifdef HAS_SCALEARGBROWDOWN2_AVX2
LIBYUV_TARGET_AVX2
void ScaleARGBRowDown2_AVX2(const uint8_t* src_argb,
                            ptrdiff_t src_stride,
                            uint8_t* dst_argb,
                            int dst_width) {
  (void)src_stride;
  while (dst_width > 0) {
    __m256 s0 = _mm256_loadu_ps((const float*)src_argb);
    __m256 s1 = _mm256_loadu_ps((const float*)(src_argb + 32));
    src_argb += 64;
    __m256i d = _mm256_permute4x64_epi64(
        _mm256_castps_si256(_mm256_shuffle_ps(s0, s1, 0xdd)), 0xd8);
    _mm256_storeu_si256((__m256i*)dst_argb, d);
    dst_argb += 32;
    dst_width -= 8;
  }
}

LIBYUV_TARGET_AVX2
void ScaleARGBRowDown2Box_AVX2(const uint8_t* src_argb,
                               ptrdiff_t src_stride,
                               uint8_t* dst_argb,
                               int dst_width) {
  const __m256i zero = _mm256_setzero_si256();
  while (dst_width > 0) {
    __m256 s0 = _mm256_loadu_ps((const float*)src_argb);
    __m256 s1 = _mm256_loadu_ps((const float*)(src_argb + 32));
    __m256 t0 = _mm256_loadu_ps((const float*)(src_argb + src_stride));
    __m256 t1 = _mm256_loadu_ps((const float*)(src_argb + src_stride + 32));
    src_argb += 64;
    __m256i se = _mm256_castps_si256(_mm256_shuffle_ps(s0, s1, 0x88));
    __m256i so = _mm256_castps_si256(_mm256_shuffle_ps(s0, s1, 0xdd));
    __m256i te = _mm256_castps_si256(_mm256_shuffle_ps(t0, t1, 0x88));
    __m256i to = _mm256_castps_si256(_mm256_shuffle_ps(t0, t1, 0xdd));
    __m256i sum_lo = _mm256_add_epi16(
        _mm256_add_epi16(_mm256_unpacklo_epi8(se, zero),
                         _mm256_unpacklo_epi8(so, zero)),
        _mm256_add_epi16(_mm256_unpacklo_epi8(te, zero),
                         _mm256_unpacklo_epi8(to, zero)));
    __m256i sum_hi = _mm256_add_epi16(
        _mm256_add_epi16(_mm256_unpackhi_epi8(se, zero),
                         _mm256_unpackhi_epi8(so, zero)),
        _mm256_add_epi16(_mm256_unpackhi_epi8(te, zero),
                         _mm256_unpackhi_epi8(to, zero)));
    sum_lo = _mm256_avg_epu16(_mm256_srli_epi16(sum_lo, 1), zero);
    sum_hi = _mm256_avg_epu16(_mm256_srli_epi16(sum_hi, 1), zero);
    __m256i d =
        _mm256_permute4x64_epi64(_mm256_packus_epi16(sum_lo, sum_hi), 0xd8);
    _mm256_storeu_si256((__m256i*)dst_argb, d);
    dst_argb += 32;
    dst_width -= 8;
  }
}
#endif  // HAS_SCALEARGBROWDOWN2_AVX2

#ifdef HAS_SCALEARGBROWDOWN2_AVX512BW
static const int32_t kPermEvenARGB_AVX512[16] = {
    0, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 24, 26, 28, 30};
static const int32_t kPermOddARGB_AVX512[16] = {
    1, 3, 5, 7, 9, 11, 13, 15, 17, 19, 21, 23, 25, 27, 29, 31};

LIBYUV_TARGET_AVX512BW
void ScaleARGBRowDown2_AVX512BW(const uint8_t* src_argb,
                                ptrdiff_t src_stride,
                                uint8_t* dst_argb,
                                int dst_width) {
  (void)src_stride;
  const __m512i perm_odd =
      _mm512_loadu_si512((const __m512i*)kPermOddARGB_AVX512);
  while (dst_width >= 16) {
    __m512i s0 = _mm512_loadu_si512((const __m512i*)src_argb);
    __m512i s1 = _mm512_loadu_si512((const __m512i*)(src_argb + 64));
    src_argb += 128;
    _mm512_storeu_si512((__m512i*)dst_argb,
                        _mm512_permutex2var_epi32(s0, perm_odd, s1));
    dst_argb += 64;
    dst_width -= 16;
  }
  if (dst_width > 0) {
    __mmask16 k_out = (__mmask16)((1u << dst_width) - 1u);
    uint32_t m = (1u << (dst_width * 2)) - 1u;
    __mmask16 k_lo = (__mmask16)m;
    __mmask16 k_hi = (__mmask16)(m >> 16);
    __m512i s0 = _mm512_maskz_loadu_epi32(k_lo, src_argb);
    __m512i s1 = _mm512_maskz_loadu_epi32(k_hi, src_argb + 64);
    _mm512_mask_storeu_epi32(dst_argb, k_out,
                             _mm512_permutex2var_epi32(s0, perm_odd, s1));
  }
}

LIBYUV_TARGET_AVX512BW
void ScaleARGBRowDown2Box_AVX512BW(const uint8_t* src_argb,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_argb,
                                   int dst_width) {
  const __m512i perm_even =
      _mm512_loadu_si512((const __m512i*)kPermEvenARGB_AVX512);
  const __m512i perm_odd =
      _mm512_loadu_si512((const __m512i*)kPermOddARGB_AVX512);
  const __m512i zero = _mm512_setzero_si512();
  while (dst_width >= 16) {
    __m512i s0 = _mm512_loadu_si512((const __m512i*)src_argb);
    __m512i s1 = _mm512_loadu_si512((const __m512i*)(src_argb + 64));
    __m512i t0 = _mm512_loadu_si512((const __m512i*)(src_argb + src_stride));
    __m512i t1 =
        _mm512_loadu_si512((const __m512i*)(src_argb + src_stride + 64));
    src_argb += 128;
    __m512i se = _mm512_permutex2var_epi32(s0, perm_even, s1);
    __m512i so = _mm512_permutex2var_epi32(s0, perm_odd, s1);
    __m512i te = _mm512_permutex2var_epi32(t0, perm_even, t1);
    __m512i to = _mm512_permutex2var_epi32(t0, perm_odd, t1);
    __m512i sum_lo = _mm512_add_epi16(
        _mm512_add_epi16(_mm512_unpacklo_epi8(se, zero),
                         _mm512_unpacklo_epi8(so, zero)),
        _mm512_add_epi16(_mm512_unpacklo_epi8(te, zero),
                         _mm512_unpacklo_epi8(to, zero)));
    __m512i sum_hi = _mm512_add_epi16(
        _mm512_add_epi16(_mm512_unpackhi_epi8(se, zero),
                         _mm512_unpackhi_epi8(so, zero)),
        _mm512_add_epi16(_mm512_unpackhi_epi8(te, zero),
                         _mm512_unpackhi_epi8(to, zero)));
    sum_lo = _mm512_avg_epu16(_mm512_srli_epi16(sum_lo, 1), zero);
    sum_hi = _mm512_avg_epu16(_mm512_srli_epi16(sum_hi, 1), zero);
    _mm512_storeu_si512((__m512i*)dst_argb,
                        _mm512_packus_epi16(sum_lo, sum_hi));
    dst_argb += 64;
    dst_width -= 16;
  }
  if (dst_width > 0) {
    __mmask16 k_out = (__mmask16)((1u << dst_width) - 1u);
    uint32_t m = (1u << (dst_width * 2)) - 1u;
    __mmask16 k_lo = (__mmask16)m;
    __mmask16 k_hi = (__mmask16)(m >> 16);
    __m512i s0 = _mm512_maskz_loadu_epi32(k_lo, src_argb);
    __m512i s1 = _mm512_maskz_loadu_epi32(k_hi, src_argb + 64);
    __m512i t0 = _mm512_maskz_loadu_epi32(k_lo, src_argb + src_stride);
    __m512i t1 = _mm512_maskz_loadu_epi32(k_hi, src_argb + src_stride + 64);
    __m512i se = _mm512_permutex2var_epi32(s0, perm_even, s1);
    __m512i so = _mm512_permutex2var_epi32(s0, perm_odd, s1);
    __m512i te = _mm512_permutex2var_epi32(t0, perm_even, t1);
    __m512i to = _mm512_permutex2var_epi32(t0, perm_odd, t1);
    __m512i sum_lo = _mm512_add_epi16(
        _mm512_add_epi16(_mm512_unpacklo_epi8(se, zero),
                         _mm512_unpacklo_epi8(so, zero)),
        _mm512_add_epi16(_mm512_unpacklo_epi8(te, zero),
                         _mm512_unpacklo_epi8(to, zero)));
    __m512i sum_hi = _mm512_add_epi16(
        _mm512_add_epi16(_mm512_unpackhi_epi8(se, zero),
                         _mm512_unpackhi_epi8(so, zero)),
        _mm512_add_epi16(_mm512_unpackhi_epi8(te, zero),
                         _mm512_unpackhi_epi8(to, zero)));
    sum_lo = _mm512_avg_epu16(_mm512_srli_epi16(sum_lo, 1), zero);
    sum_hi = _mm512_avg_epu16(_mm512_srli_epi16(sum_hi, 1), zero);
    _mm512_mask_storeu_epi32(dst_argb, k_out,
                             _mm512_packus_epi16(sum_lo, sum_hi));
  }
}
#endif  // HAS_SCALEARGBROWDOWN2_AVX512BW

#ifdef HAS_SCALEARGBROWDOWNEVEN_AVX2
LIBYUV_TARGET_AVX2
void ScaleARGBRowDownEven_AVX2(const uint8_t* src_argb,
                               ptrdiff_t src_stride,
                               int src_stepx,
                               uint8_t* dst_argb,
                               int dst_width) {
  (void)src_stride;
  const ptrdiff_t step = (ptrdiff_t)src_stepx * 4;
  SIMD_ALIGNED(uint32_t pix_buf[8]);
  while (dst_width > 0) {
    pix_buf[0] = LoadU32(src_argb);
    pix_buf[1] = LoadU32(src_argb + step);
    pix_buf[2] = LoadU32(src_argb + step * 2);
    pix_buf[3] = LoadU32(src_argb + step * 3);
    pix_buf[4] = LoadU32(src_argb + step * 4);
    pix_buf[5] = LoadU32(src_argb + step * 5);
    pix_buf[6] = LoadU32(src_argb + step * 6);
    pix_buf[7] = LoadU32(src_argb + step * 7);
    src_argb += step * 8;
    _mm256_storeu_si256((__m256i*)dst_argb,
                        _mm256_loadu_si256((const __m256i*)pix_buf));
    dst_argb += 32;
    dst_width -= 8;
  }
}

LIBYUV_TARGET_AVX2
void ScaleARGBRowDownEvenBox_AVX2(const uint8_t* src_argb,
                                  ptrdiff_t src_stride,
                                  int src_stepx,
                                  uint8_t* dst_argb,
                                  int dst_width) {
  const uint8_t* row1 = src_argb + src_stride;
  const ptrdiff_t step = (ptrdiff_t)src_stepx * 4;
  SIMD_ALIGNED(uint64_t r0_lo[4]);
  SIMD_ALIGNED(uint64_t r0_hi[4]);
  SIMD_ALIGNED(uint64_t r1_lo[4]);
  SIMD_ALIGNED(uint64_t r1_hi[4]);
  while (dst_width > 0) {
    r0_lo[0] = LoadU64(src_argb);
    r0_lo[1] = LoadU64(src_argb + step);
    r0_lo[2] = LoadU64(src_argb + step * 2);
    r0_lo[3] = LoadU64(src_argb + step * 3);
    r0_hi[0] = LoadU64(src_argb + step * 4);
    r0_hi[1] = LoadU64(src_argb + step * 5);
    r0_hi[2] = LoadU64(src_argb + step * 6);
    r0_hi[3] = LoadU64(src_argb + step * 7);
    r1_lo[0] = LoadU64(row1);
    r1_lo[1] = LoadU64(row1 + step);
    r1_lo[2] = LoadU64(row1 + step * 2);
    r1_lo[3] = LoadU64(row1 + step * 3);
    r1_hi[0] = LoadU64(row1 + step * 4);
    r1_hi[1] = LoadU64(row1 + step * 5);
    r1_hi[2] = LoadU64(row1 + step * 6);
    r1_hi[3] = LoadU64(row1 + step * 7);
    src_argb += step * 8;
    row1 += step * 8;
    const __m256i zero = _mm256_setzero_si256();
    __m256 s0 = _mm256_loadu_ps((const float*)r0_lo);
    __m256 s1 = _mm256_loadu_ps((const float*)r0_hi);
    __m256 t0 = _mm256_loadu_ps((const float*)r1_lo);
    __m256 t1 = _mm256_loadu_ps((const float*)r1_hi);
    __m256i se = _mm256_castps_si256(_mm256_shuffle_ps(s0, s1, 0x88));
    __m256i so = _mm256_castps_si256(_mm256_shuffle_ps(s0, s1, 0xdd));
    __m256i te = _mm256_castps_si256(_mm256_shuffle_ps(t0, t1, 0x88));
    __m256i to = _mm256_castps_si256(_mm256_shuffle_ps(t0, t1, 0xdd));
    __m256i sum_lo = _mm256_add_epi16(
        _mm256_add_epi16(_mm256_unpacklo_epi8(se, zero),
                         _mm256_unpacklo_epi8(so, zero)),
        _mm256_add_epi16(_mm256_unpacklo_epi8(te, zero),
                         _mm256_unpacklo_epi8(to, zero)));
    __m256i sum_hi = _mm256_add_epi16(
        _mm256_add_epi16(_mm256_unpackhi_epi8(se, zero),
                         _mm256_unpackhi_epi8(so, zero)),
        _mm256_add_epi16(_mm256_unpackhi_epi8(te, zero),
                         _mm256_unpackhi_epi8(to, zero)));
    sum_lo = _mm256_avg_epu16(_mm256_srli_epi16(sum_lo, 1), zero);
    sum_hi = _mm256_avg_epu16(_mm256_srli_epi16(sum_hi, 1), zero);
    __m256i d =
        _mm256_permute4x64_epi64(_mm256_packus_epi16(sum_lo, sum_hi), 0xd8);
    _mm256_storeu_si256((__m256i*)dst_argb, d);
    dst_argb += 32;
    dst_width -= 8;
  }
}
#endif  // HAS_SCALEARGBROWDOWNEVEN_AVX2

#ifdef HAS_SCALEARGBCOLS_AVX2
static const int32_t kStep0_7_Cols[8] = {0, 1, 2, 3, 4, 5, 6, 7};

LIBYUV_TARGET_AVX2
void ScaleARGBCols_AVX2(uint8_t* dst_argb,
                        const uint8_t* src_argb,
                        int dst_width,
                        int x,
                        int dx) {
  if (dst_width <= 0) {
    return;
  }
  int64_t x_last = (int64_t)x + (int64_t)(dst_width - 1) * (int64_t)dx;
  if (x >= 0 && dx > 0 && x_last >= 0 && x_last <= 0x7fff0000LL) {
    int max_valid_end = (int)(x_last >> 16) + 1;
    int64_t limit = ((int64_t)(max_valid_end - 7) << 16) - 1;
    if (dx <= 0x10000 && dst_width >= 8) {
      if ((int64_t)x <= limit) {
        int64_t max_iters = (limit - (int64_t)x) / (8LL * dx) + 1;
        int fast_iters = dst_width >> 3;
        if (max_iters < fast_iters) {
          fast_iters = (int)max_iters;
        }
        if (fast_iters > 0) {
          const __m256i vdx = _mm256_set1_epi32(dx);
          const __m256i vdx8 = _mm256_slli_epi32(vdx, 3);
          __m256i vx = _mm256_add_epi32(
              _mm256_set1_epi32(x),
              _mm256_mullo_epi32(
                  vdx, _mm256_loadu_si256((const __m256i*)kStep0_7_Cols)));
          int dx8 = dx << 3;
          for (int it = 0; it < fast_iters; ++it) {
            ptrdiff_t base0 = (ptrdiff_t)(x >> 16);
            x += dx8;
            __m256i xi = _mm256_srli_epi32(vx, 16);
            vx = _mm256_add_epi32(vx, vdx8);
            __m256i vbase = _mm256_broadcastd_epi32(_mm256_castsi256_si128(xi));
            __m256i rel = _mm256_sub_epi32(xi, vbase);
            __m256i s =
                _mm256_loadu_si256((const __m256i*)(src_argb + base0 * 4));
            _mm256_storeu_si256((__m256i*)dst_argb,
                                _mm256_permutevar8x32_epi32(s, rel));
            dst_argb += 32;
          }
          dst_width -= fast_iters * 8;
        }
      }
    } else if (dx <= 0x25555 && dst_width >= 8) {
      int64_t first_x4 = (int64_t)x + 4LL * dx;
      if (first_x4 <= limit) {
        int64_t max_iters = (limit - first_x4) / (8LL * dx) + 1;
        int fast_iters = dst_width >> 3;
        if (max_iters < fast_iters) {
          fast_iters = (int)max_iters;
        }
        if (fast_iters > 0) {
          const __m256i vdx = _mm256_set1_epi32(dx);
          const __m256i vdx8 = _mm256_slli_epi32(vdx, 3);
          __m256i vx = _mm256_add_epi32(
              _mm256_set1_epi32(x),
              _mm256_mullo_epi32(
                  vdx, _mm256_loadu_si256((const __m256i*)kStep0_7_Cols)));
          int x4 = (int)first_x4;
          int dx8 = dx << 3;
          for (int it = 0; it < fast_iters; ++it) {
            ptrdiff_t base0 = (ptrdiff_t)(x >> 16);
            ptrdiff_t base4 = (ptrdiff_t)(x4 >> 16);
            x += dx8;
            x4 += dx8;
            __m256i xi = _mm256_srli_epi32(vx, 16);
            vx = _mm256_add_epi32(vx, vdx8);
            __m256i vbase = _mm256_shuffle_epi32(xi, 0x00);
            __m256i rel = _mm256_sub_epi32(xi, vbase);
            __m256i s0 =
                _mm256_loadu_si256((const __m256i*)(src_argb + base0 * 4));
            __m256i s1 =
                _mm256_loadu_si256((const __m256i*)(src_argb + base4 * 4));
            __m256i p0 = _mm256_permutevar8x32_epi32(s0, rel);
            __m256i p1 = _mm256_permutevar8x32_epi32(s1, rel);
            _mm256_storeu_si256((__m256i*)dst_argb,
                                _mm256_blend_epi32(p0, p1, 0xf0));
            dst_argb += 32;
          }
          dst_width -= fast_iters * 8;
        }
      }
    }
  }
  int n = dst_width & ~7;
  int r = dst_width & 7;
  if (n > 0) {
    __m256i vx = _mm256_add_epi32(
        _mm256_set1_epi32(x),
        _mm256_mullo_epi32(
            _mm256_set1_epi32(dx),
            _mm256_loadu_si256((const __m256i*)kStep0_7_Cols)));
    const __m256i vdx8 = _mm256_slli_epi32(_mm256_set1_epi32(dx), 3);
    for (int i = 0; i < n; i += 8) {
      __m256i vxi = _mm256_srai_epi32(vx, 16);
      vx = _mm256_add_epi32(vx, vdx8);
      __m128i lo_xi = _mm256_castsi256_si128(vxi);
      __m128i hi_xi = _mm256_extracti128_si256(vxi, 1);
      __m128i lo = _mm_set_epi32(
          (int)LoadU32(src_argb + (ptrdiff_t)_mm_extract_epi32(lo_xi, 3) * 4),
          (int)LoadU32(src_argb + (ptrdiff_t)_mm_extract_epi32(lo_xi, 2) * 4),
          (int)LoadU32(src_argb + (ptrdiff_t)_mm_extract_epi32(lo_xi, 1) * 4),
          (int)LoadU32(src_argb + (ptrdiff_t)_mm_cvtsi128_si32(lo_xi) * 4));
      __m128i hi = _mm_set_epi32(
          (int)LoadU32(src_argb + (ptrdiff_t)_mm_extract_epi32(hi_xi, 3) * 4),
          (int)LoadU32(src_argb + (ptrdiff_t)_mm_extract_epi32(hi_xi, 2) * 4),
          (int)LoadU32(src_argb + (ptrdiff_t)_mm_extract_epi32(hi_xi, 1) * 4),
          (int)LoadU32(src_argb + (ptrdiff_t)_mm_cvtsi128_si32(hi_xi) * 4));
      _mm256_storeu_si256(
          (__m256i*)dst_argb,
          _mm256_inserti128_si256(_mm256_castsi128_si256(lo), hi, 1));
      dst_argb += 32;
    }
    x = (int)((uint32_t)x + (uint32_t)n * (uint32_t)dx);
  }
  for (int j = 0; j < r; ++j) {
    const uint8_t* src = src_argb + (ptrdiff_t)(x >> 16) * 4;
    dst_argb[0] = src[0];
    dst_argb[1] = src[1];
    dst_argb[2] = src[2];
    dst_argb[3] = src[3];
    dst_argb += 4;
    x = (int)((uint32_t)x + (uint32_t)dx);
  }
}
#endif  // HAS_SCALEARGBCOLS_AVX2

#ifdef HAS_SCALEARGBCOLSUP2_AVX2
LIBYUV_TARGET_AVX2
void ScaleARGBColsUp2_AVX2(uint8_t* dst_argb,
                           const uint8_t* src_argb,
                           int dst_width,
                           int x,
                           int dx) {
  (void)x;
  (void)dx;
  int n = dst_width & ~7;
  int r = dst_width & 7;
  while (n > 0) {
    __m256i s = _mm256_permute4x64_epi64(
        _mm256_zextsi128_si256(_mm_loadu_si128((const __m128i*)src_argb)),
        0xd8);
    src_argb += 16;
    _mm256_storeu_si256((__m256i*)dst_argb, _mm256_unpacklo_epi32(s, s));
    dst_argb += 32;
    n -= 8;
  }
  if (r > 0) {
    ScaleARGBColsUp2_C(dst_argb, src_argb, r, 0, 0);
  }
}
#endif  // HAS_SCALEARGBCOLSUP2_AVX2

#ifdef HAS_SCALEARGBFILTERCOLS_AVX2
static const int32_t kStep0_3_ARGB[4] = {0, 1, 2, 3};
static const uvec8 kShuffleColARGB = {
    0u, 4u,  1u, 5u,  2u,  6u,  3u,  7u,
    8u, 12u, 9u, 13u, 10u, 14u, 11u, 15u};
static const uint8_t kShuffleFractionsAVX2[32] = {
    0u, 0u, 0u, 0u, 0u,  0u,  0u,  0u,  4u,  4u,  4u,  4u,  4u,  4u,  4u,  4u,
    8u, 8u, 8u, 8u, 8u,  8u,  8u,  8u,  12u, 12u, 12u, 12u, 12u, 12u, 12u, 12u,
};

LIBYUV_TARGET_AVX2
void ScaleARGBFilterCols_AVX2(uint8_t* dst_argb,
                              const uint8_t* src_argb,
                              int dst_width,
                              int x,
                              int dx) {
  if (dst_width >= 8 && dx > 0 && dx <= 0x20000 && x >= 0) {
    int64_t x_last = (int64_t)x + (int64_t)(dst_width - 1) * (int64_t)dx;
    if (x_last < 0x7f000000LL) {
      int max_valid_end = (int)(x_last >> 16) + 2;
      int64_t limit = ((int64_t)(max_valid_end - 7) << 16) - 1;
      int64_t first_x4 = (int64_t)x + 4LL * dx;
      if (first_x4 <= limit) {
        int64_t max_iters = (limit - first_x4) / (8LL * dx) + 1;
        int fast_iters = dst_width >> 3;
        if (max_iters < fast_iters) {
          fast_iters = (int)max_iters;
        }
        if (fast_iters > 0) {
          static const int32_t kStep0_7_ARGB[8] = {0, 1, 2, 3, 4, 5, 6, 7};
          static const uvec8 kShufFracLo = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
                                            4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u};
          static const uvec8 kShufFracHi = {8u,  8u,  8u,  8u,  8u,  8u,
                                            8u,  8u,  12u, 12u, 12u, 12u,
                                            12u, 12u, 12u, 12u};
          const __m256i shuf_lo = _mm256_broadcastsi128_si256(
              _mm_loadu_si128((const __m128i*)&kShufFracLo));
          const __m256i shuf_hi = _mm256_broadcastsi128_si256(
              _mm_loadu_si128((const __m128i*)&kShufFracHi));
          const __m256i mask_7f = _mm256_set1_epi16(0x007f);
          const __m256i one32 = _mm256_set1_epi32(1);
          const __m256i vdx = _mm256_set1_epi32(dx);
          const __m256i vdx8 = _mm256_slli_epi32(vdx, 3);
          __m256i vx = _mm256_add_epi32(
              _mm256_set1_epi32(x),
              _mm256_mullo_epi32(
                  vdx, _mm256_loadu_si256((const __m256i*)kStep0_7_ARGB)));
          int x4 = (int)first_x4;
          const int dx8 = dx << 3;
          for (int it = 0; it < fast_iters; ++it) {
            ptrdiff_t base0 = (ptrdiff_t)(x >> 16);
            ptrdiff_t base4 = (ptrdiff_t)(x4 >> 16);
            x += dx8;
            x4 += dx8;
            __m256i xi = _mm256_srli_epi32(vx, 16);
            __m256i rel_a =
                _mm256_sub_epi32(xi, _mm256_shuffle_epi32(xi, 0x00));
            __m256i rel_b = _mm256_add_epi32(rel_a, one32);
            __m256i idx0 = _mm256_permute2x128_si256(rel_a, rel_b, 0x20);
            __m256i idx1 = _mm256_permute2x128_si256(rel_a, rel_b, 0x31);
            __m256i s0 =
                _mm256_loadu_si256((const __m256i*)(src_argb + base0 * 4));
            __m256i s1 =
                _mm256_loadu_si256((const __m256i*)(src_argb + base4 * 4));
            __m256i ab0 = _mm256_permutevar8x32_epi32(s0, idx0);
            __m256i ab1 = _mm256_permutevar8x32_epi32(s1, idx1);
            __m256i va = _mm256_permute2x128_si256(ab0, ab1, 0x20);
            __m256i vb = _mm256_permute2x128_si256(ab0, ab1, 0x31);
            __m256i f = _mm256_srli_epi16(vx, 9);
            vx = _mm256_add_epi32(vx, vdx8);
            __m256i w_lo =
                _mm256_xor_si256(_mm256_shuffle_epi8(f, shuf_lo), mask_7f);
            __m256i w_hi =
                _mm256_xor_si256(_mm256_shuffle_epi8(f, shuf_hi), mask_7f);
            __m256i lo = _mm256_srli_epi16(
                _mm256_maddubs_epi16(_mm256_unpacklo_epi8(va, vb), w_lo), 7);
            __m256i hi = _mm256_srli_epi16(
                _mm256_maddubs_epi16(_mm256_unpackhi_epi8(va, vb), w_hi), 7);
            _mm256_storeu_si256((__m256i*)dst_argb,
                                _mm256_packus_epi16(lo, hi));
            dst_argb += 32;
          }
          dst_width -= fast_iters * 8;
        }
      }
    }
  }
  int n = dst_width & ~3;
  int r = dst_width & 3;
  if (n > 0) {
    SIMD_ALIGNED(int32_t xi_buf[4]);
    SIMD_ALIGNED(uint64_t pix_buf[4]);
    const __m256i shuf_argb = _mm256_broadcastsi128_si256(
        _mm_loadu_si128((const __m128i*)&kShuffleColARGB));
    const __m256i shuf_frac =
        _mm256_loadu_si256((const __m256i*)kShuffleFractionsAVX2);
    const __m256i mask_7f = _mm256_set1_epi16(0x007f);
    __m128i vx = _mm_add_epi32(
        _mm_set1_epi32(x),
        _mm_mullo_epi32(_mm_set1_epi32(dx),
                        _mm_loadu_si128((const __m128i*)kStep0_3_ARGB)));
    const __m128i vdx4 = _mm_slli_epi32(_mm_set1_epi32(dx), 2);
    for (int i = 0; i < n; i += 4) {
      _mm_store_si128((__m128i*)xi_buf, _mm_srai_epi32(vx, 16));
      __m128i f128 = _mm_srli_epi16(vx, 9);
      vx = _mm_add_epi32(vx, vdx4);
      pix_buf[0] = LoadU64(src_argb + (ptrdiff_t)xi_buf[0] * 4);
      pix_buf[1] = LoadU64(src_argb + (ptrdiff_t)xi_buf[1] * 4);
      pix_buf[2] = LoadU64(src_argb + (ptrdiff_t)xi_buf[2] * 4);
      pix_buf[3] = LoadU64(src_argb + (ptrdiff_t)xi_buf[3] * 4);
      __m256i pix = _mm256_shuffle_epi8(
          _mm256_loadu_si256((const __m256i*)pix_buf), shuf_argb);
      __m256i weights = _mm256_xor_si256(
          _mm256_shuffle_epi8(
              _mm256_inserti128_si256(_mm256_zextsi128_si256(f128), f128, 1),
              shuf_frac),
          mask_7f);
      __m256i res = _mm256_srli_epi16(_mm256_maddubs_epi16(pix, weights), 7);
      res = _mm256_permute4x64_epi64(_mm256_packus_epi16(res, res), 0xd8);
      _mm_storeu_si128((__m128i*)dst_argb, _mm256_castsi256_si128(res));
      dst_argb += 16;
    }
    x = (int)((uint32_t)x + (uint32_t)n * (uint32_t)dx);
  }
  for (int j = 0; j < r; ++j) {
    ptrdiff_t xi = (ptrdiff_t)(x >> 16) * 4;
    int xf = (x >> 9) & 0x7f;
    const uint8_t* a = src_argb + xi;
    const uint8_t* b = a + 4;
    dst_argb[0] = (uint8_t)((a[0] * (0x7f ^ xf) + b[0] * xf) >> 7);
    dst_argb[1] = (uint8_t)((a[1] * (0x7f ^ xf) + b[1] * xf) >> 7);
    dst_argb[2] = (uint8_t)((a[2] * (0x7f ^ xf) + b[2] * xf) >> 7);
    dst_argb[3] = (uint8_t)((a[3] * (0x7f ^ xf) + b[3] * xf) >> 7);
    dst_argb += 4;
    x = (int)((uint32_t)x + (uint32_t)dx);
  }
}
#endif  // HAS_SCALEARGBFILTERCOLS_AVX2

#ifdef HAS_SCALEARGBFILTERCOLS_AVX512BW
static const int32_t kStep0_7_ARGB_AVX512[8] = {0, 1, 2, 3, 4, 5, 6, 7};
static const uvec8 kShuffleFracARGB_AVX512 = {
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    8u, 8u, 8u, 8u, 8u, 8u, 8u, 8u};

static const int32_t kStep0_15_ARGB_AVX512[16] = {0, 1, 2,  3,  4,  5,  6,  7,
                                                  8, 9, 10, 11, 12, 13, 14, 15};
static const uvec8 kShuffleFracARGBLo_AVX512 = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
                                                4u, 4u, 4u, 4u, 4u, 4u, 4u, 4u};
static const uvec8 kShuffleFracARGBHi_AVX512 = {
    8u, 8u, 8u, 8u, 8u, 8u, 8u, 8u, 12u, 12u, 12u, 12u, 12u, 12u, 12u, 12u};

LIBYUV_TARGET_AVX512BW
void ScaleARGBFilterCols_AVX512BW(uint8_t* dst_argb,
                                  const uint8_t* src_argb,
                                  int dst_width,
                                  int x,
                                  int dx) {
  if (dst_width <= 0) {
    return;
  }
  if (dx > 0 && dx <= 0x44000 && x >= 0) {
    int64_t x_last = (int64_t)x + (int64_t)(dst_width - 1) * (int64_t)dx;
    if (x_last < 0x7f000000LL) {
      const int max_valid_end = (int)(x_last >> 16) + 2;
      if (dx <= 0x20000) {
        const __m512i shuf_lo = _mm512_broadcast_i32x4(
            _mm_loadu_si128((const __m128i*)&kShuffleFracARGBLo_AVX512));
        const __m512i shuf_hi = _mm512_broadcast_i32x4(
            _mm_loadu_si128((const __m128i*)&kShuffleFracARGBHi_AVX512));
        const __m512i mask_7f = _mm512_set1_epi16(0x007f);
        const __m512i one32 = _mm512_set1_epi32(1);
        const __m512i vdx = _mm512_set1_epi32(dx);
        const __m512i vdx16 = _mm512_slli_epi32(vdx, 4);
        __m512i vx = _mm512_add_epi32(
            _mm512_set1_epi32(x),
            _mm512_mullo_epi32(vdx, _mm512_loadu_si512((
                                        const __m512i*)kStep0_15_ARGB_AVX512)));
        const int dx16 = dx << 4;
        while (dst_width >= 16) {
          int base = x >> 16;
          if (base + 32 > max_valid_end) {
            break;
          }
          x += dx16;
          __m512i s0 = _mm512_loadu_si512(
              (const __m512i*)(src_argb + (ptrdiff_t)base * 4));
          __m512i s1 = _mm512_loadu_si512(
              (const __m512i*)(src_argb + (ptrdiff_t)(base + 16) * 4));
          __m512i rel_a = _mm512_sub_epi32(_mm512_srli_epi32(vx, 16),
                                           _mm512_set1_epi32(base));
          __m512i rel_b = _mm512_add_epi32(rel_a, one32);
          __m512i va = Permutex2varEpi32(s0, rel_a, s1);
          __m512i vb = Permutex2varEpi32(s0, rel_b, s1);
          __m512i f = _mm512_srli_epi16(vx, 9);
          vx = _mm512_add_epi32(vx, vdx16);
          __m512i w_lo =
              _mm512_xor_si512(_mm512_shuffle_epi8(f, shuf_lo), mask_7f);
          __m512i w_hi =
              _mm512_xor_si512(_mm512_shuffle_epi8(f, shuf_hi), mask_7f);
          __m512i lo = _mm512_srli_epi16(
              _mm512_maddubs_epi16(_mm512_unpacklo_epi8(va, vb), w_lo), 7);
          __m512i hi = _mm512_srli_epi16(
              _mm512_maddubs_epi16(_mm512_unpackhi_epi8(va, vb), w_hi), 7);
          _mm512_storeu_si512((__m512i*)dst_argb, _mm512_packus_epi16(lo, hi));
          dst_argb += 64;
          dst_width -= 16;
        }
        while (dst_width > 0) {
          int base = x >> 16;
          int avail = max_valid_end - base;
          if (avail > 32) {
            avail = 32;
          }
          uint64_t m = (avail == 32) ? 0xffffffffULL : ((1ULL << avail) - 1);
          __mmask16 k0 = (__mmask16)m;
          __mmask16 k1 = (__mmask16)(m >> 16);
          int n_out = (dst_width >= 16) ? 16 : dst_width;
          __mmask16 kout =
              (n_out >= 16) ? 0xffffU : (__mmask16)((1U << n_out) - 1);
          x += dx16;
          __m512i s0 =
              _mm512_maskz_loadu_epi32(k0, src_argb + (ptrdiff_t)base * 4);
          __m512i s1 = _mm512_maskz_loadu_epi32(
              k1, src_argb + (ptrdiff_t)(base + 16) * 4);
          __m512i rel_a = _mm512_sub_epi32(_mm512_srli_epi32(vx, 16),
                                           _mm512_set1_epi32(base));
          __m512i rel_b = _mm512_add_epi32(rel_a, one32);
          __m512i va = Permutex2varEpi32(s0, rel_a, s1);
          __m512i vb = Permutex2varEpi32(s0, rel_b, s1);
          __m512i f = _mm512_srli_epi16(vx, 9);
          vx = _mm512_add_epi32(vx, vdx16);
          __m512i w_lo =
              _mm512_xor_si512(_mm512_shuffle_epi8(f, shuf_lo), mask_7f);
          __m512i w_hi =
              _mm512_xor_si512(_mm512_shuffle_epi8(f, shuf_hi), mask_7f);
          __m512i lo = _mm512_srli_epi16(
              _mm512_maddubs_epi16(_mm512_unpacklo_epi8(va, vb), w_lo), 7);
          __m512i hi = _mm512_srli_epi16(
              _mm512_maddubs_epi16(_mm512_unpackhi_epi8(va, vb), w_hi), 7);
          _mm512_mask_storeu_epi32(dst_argb, kout, _mm512_packus_epi16(lo, hi));
          dst_argb += 64;
          dst_width -= 16;
        }
        return;
      }
      // 0x20000 < dx <= 0x44000: 8 ARGB pixels/iter from 2 ZMMs.
      const __m256i shuf_lo = _mm256_broadcastsi128_si256(
          _mm_loadu_si128((const __m128i*)&kShuffleFracARGBLo_AVX512));
      const __m256i shuf_hi = _mm256_broadcastsi128_si256(
          _mm_loadu_si128((const __m128i*)&kShuffleFracARGBHi_AVX512));
      const __m256i mask_7f = _mm256_set1_epi16(0x007f);
      const __m256i one32 = _mm256_set1_epi32(1);
      const __m256i vdx = _mm256_set1_epi32(dx);
      const __m256i vdx8 = _mm256_slli_epi32(vdx, 3);
      __m256i vx = _mm256_add_epi32(
          _mm256_set1_epi32(x),
          _mm256_mullo_epi32(
              vdx, _mm256_loadu_si256((const __m256i*)kStep0_7_ARGB_AVX512)));
      const int dx8 = dx << 3;
      while (dst_width >= 8) {
        int base = x >> 16;
        if (base + 32 > max_valid_end) {
          break;
        }
        x += dx8;
        __m512i s0 = _mm512_loadu_si512(
            (const __m512i*)(src_argb + (ptrdiff_t)base * 4));
        __m512i s1 = _mm512_loadu_si512(
            (const __m512i*)(src_argb + (ptrdiff_t)(base + 16) * 4));
        __m256i rel_a = _mm256_sub_epi32(_mm256_srli_epi32(vx, 16),
                                         _mm256_set1_epi32(base));
        __m256i rel_b = _mm256_add_epi32(rel_a, one32);
        __m512i idx =
            _mm512_inserti64x4(_mm512_castsi256_si512(rel_a), rel_b, 1);
        __m512i ab = Permutex2varEpi32(s0, idx, s1);
        __m256i va = _mm512_castsi512_si256(ab);
        __m256i vb = _mm512_extracti64x4_epi64(ab, 1);
        __m256i f = _mm256_srli_epi16(vx, 9);
        vx = _mm256_add_epi32(vx, vdx8);
        __m256i w_lo =
            _mm256_xor_si256(_mm256_shuffle_epi8(f, shuf_lo), mask_7f);
        __m256i w_hi =
            _mm256_xor_si256(_mm256_shuffle_epi8(f, shuf_hi), mask_7f);
        __m256i lo = _mm256_srli_epi16(
            _mm256_maddubs_epi16(_mm256_unpacklo_epi8(va, vb), w_lo), 7);
        __m256i hi = _mm256_srli_epi16(
            _mm256_maddubs_epi16(_mm256_unpackhi_epi8(va, vb), w_hi), 7);
        _mm256_storeu_si256((__m256i*)dst_argb, _mm256_packus_epi16(lo, hi));
        dst_argb += 32;
        dst_width -= 8;
      }
      while (dst_width > 0) {
        int base = x >> 16;
        int avail = max_valid_end - base;
        if (avail > 32) {
          avail = 32;
        }
        uint64_t m = (avail == 32) ? 0xffffffffULL : ((1ULL << avail) - 1);
        __mmask16 k0 = (__mmask16)m;
        __mmask16 k1 = (__mmask16)(m >> 16);
        int n_out = (dst_width >= 8) ? 8 : dst_width;
        __mmask8 kout = (n_out >= 8) ? 0xffU : (__mmask8)((1U << n_out) - 1);
        x += dx8;
        __m512i s0 =
            _mm512_maskz_loadu_epi32(k0, src_argb + (ptrdiff_t)base * 4);
        __m512i s1 =
            _mm512_maskz_loadu_epi32(k1, src_argb + (ptrdiff_t)(base + 16) * 4);
        __m256i rel_a = _mm256_sub_epi32(_mm256_srli_epi32(vx, 16),
                                         _mm256_set1_epi32(base));
        __m256i rel_b = _mm256_add_epi32(rel_a, one32);
        __m512i idx =
            _mm512_inserti64x4(_mm512_castsi256_si512(rel_a), rel_b, 1);
        __m512i ab = Permutex2varEpi32(s0, idx, s1);
        __m256i va = _mm512_castsi512_si256(ab);
        __m256i vb = _mm512_extracti64x4_epi64(ab, 1);
        __m256i f = _mm256_srli_epi16(vx, 9);
        vx = _mm256_add_epi32(vx, vdx8);
        __m256i w_lo =
            _mm256_xor_si256(_mm256_shuffle_epi8(f, shuf_lo), mask_7f);
        __m256i w_hi =
            _mm256_xor_si256(_mm256_shuffle_epi8(f, shuf_hi), mask_7f);
        __m256i lo = _mm256_srli_epi16(
            _mm256_maddubs_epi16(_mm256_unpacklo_epi8(va, vb), w_lo), 7);
        __m256i hi = _mm256_srli_epi16(
            _mm256_maddubs_epi16(_mm256_unpackhi_epi8(va, vb), w_hi), 7);
        _mm256_mask_storeu_epi32(dst_argb, kout, _mm256_packus_epi16(lo, hi));
        dst_argb += 32;
        dst_width -= 8;
      }
      return;
    }
  }
  int n = dst_width & ~7;
  int r = dst_width & 7;
  if (n > 0) {
    const __m512i shuf_argb = _mm512_broadcast_i32x4(
        _mm_loadu_si128((const __m128i*)&kShuffleColARGB));
    const __m512i shuf_frac = _mm512_broadcast_i32x4(
        _mm_loadu_si128((const __m128i*)&kShuffleFracARGB_AVX512));
    const __m512i mask_7f = _mm512_set1_epi16(0x007f);
    __m256i vx = _mm256_add_epi32(
        _mm256_set1_epi32(x),
        _mm256_mullo_epi32(
            _mm256_set1_epi32(dx),
            _mm256_loadu_si256((const __m256i*)kStep0_7_ARGB_AVX512)));
    const __m256i vdx8 = _mm256_slli_epi32(_mm256_set1_epi32(dx), 3);
    for (int i = 0; i < n; i += 8) {
      __m512i weights = _mm512_xor_si512(
          _mm512_shuffle_epi8(
              _mm512_cvtepu32_epi64(_mm256_srli_epi16(vx, 9)), shuf_frac),
          mask_7f);
      vx = _mm256_add_epi32(vx, vdx8);
      int64_t p0 = (int64_t)LoadU64(src_argb + (ptrdiff_t)(x >> 16) * 4);
      x = (int)((uint32_t)x + (uint32_t)dx);
      int64_t p1 = (int64_t)LoadU64(src_argb + (ptrdiff_t)(x >> 16) * 4);
      x = (int)((uint32_t)x + (uint32_t)dx);
      int64_t p2 = (int64_t)LoadU64(src_argb + (ptrdiff_t)(x >> 16) * 4);
      x = (int)((uint32_t)x + (uint32_t)dx);
      int64_t p3 = (int64_t)LoadU64(src_argb + (ptrdiff_t)(x >> 16) * 4);
      x = (int)((uint32_t)x + (uint32_t)dx);
      int64_t p4 = (int64_t)LoadU64(src_argb + (ptrdiff_t)(x >> 16) * 4);
      x = (int)((uint32_t)x + (uint32_t)dx);
      int64_t p5 = (int64_t)LoadU64(src_argb + (ptrdiff_t)(x >> 16) * 4);
      x = (int)((uint32_t)x + (uint32_t)dx);
      int64_t p6 = (int64_t)LoadU64(src_argb + (ptrdiff_t)(x >> 16) * 4);
      x = (int)((uint32_t)x + (uint32_t)dx);
      int64_t p7 = (int64_t)LoadU64(src_argb + (ptrdiff_t)(x >> 16) * 4);
      x = (int)((uint32_t)x + (uint32_t)dx);
      __m512i pix = _mm512_shuffle_epi8(
          _mm512_set_epi64(p7, p6, p5, p4, p3, p2, p1, p0), shuf_argb);
      __m512i res = _mm512_srli_epi16(_mm512_maddubs_epi16(pix, weights), 7);
      _mm256_storeu_si256((__m256i*)dst_argb, _mm512_cvtepi16_epi8(res));
      dst_argb += 32;
    }
  }
  for (int j = 0; j < r; ++j) {
    ptrdiff_t xi = (ptrdiff_t)(x >> 16) * 4;
    int xf = (x >> 9) & 0x7f;
    const uint8_t* a = src_argb + xi;
    const uint8_t* b = a + 4;
    dst_argb[0] = (uint8_t)((a[0] * (0x7f ^ xf) + b[0] * xf) >> 7);
    dst_argb[1] = (uint8_t)((a[1] * (0x7f ^ xf) + b[1] * xf) >> 7);
    dst_argb[2] = (uint8_t)((a[2] * (0x7f ^ xf) + b[2] * xf) >> 7);
    dst_argb[3] = (uint8_t)((a[3] * (0x7f ^ xf) + b[3] * xf) >> 7);
    dst_argb += 4;
    x = (int)((uint32_t)x + (uint32_t)dx);
  }
}
#endif  // HAS_SCALEARGBFILTERCOLS_AVX512BW

#ifdef HAS_SCALEUVROWDOWN2BOX_AVX2
static const uvec8 kShuffleSplitUV = {0u, 2u, 4u, 6u, 8u, 10u, 12u, 14u,
                                      1u, 3u, 5u, 7u, 9u, 11u, 13u, 15u};
static const uvec8 kShuffleMergeUV = {0u,   8u,   2u,   10u,  4u,   12u,
                                      6u,   14u,  0x80, 0x80, 0x80, 0x80,
                                      0x80, 0x80, 0x80, 0x80};

LIBYUV_TARGET_AVX2
void ScaleUVRowDown2Box_AVX2(const uint8_t* src_ptr,
                             ptrdiff_t src_stride,
                             uint8_t* dst_ptr,
                             int dst_width) {
  const __m256i split = _mm256_broadcastsi128_si256(
      _mm_loadu_si128((const __m128i*)&kShuffleSplitUV));
  const __m256i merge = _mm256_broadcastsi128_si256(
      _mm_loadu_si128((const __m128i*)&kShuffleMergeUV));
  const __m256i ones = _mm256_set1_epi8(1);
  const __m256i zero = _mm256_setzero_si256();
  while (dst_width > 0) {
    __m256i r0 = _mm256_maddubs_epi16(
        _mm256_shuffle_epi8(_mm256_loadu_si256((const __m256i*)src_ptr), split),
        ones);
    __m256i r1 = _mm256_maddubs_epi16(
        _mm256_shuffle_epi8(
            _mm256_loadu_si256((const __m256i*)(src_ptr + src_stride)), split),
        ones);
    src_ptr += 32;
    __m256i s =
        _mm256_avg_epu16(_mm256_srli_epi16(_mm256_add_epi16(r0, r1), 1), zero);
    __m256i d = _mm256_permute4x64_epi64(_mm256_shuffle_epi8(s, merge), 0xd8);
    _mm_storeu_si128((__m128i*)dst_ptr, _mm256_castsi256_si128(d));
    dst_ptr += 16;
    dst_width -= 8;
  }
}
#endif  // HAS_SCALEUVROWDOWN2BOX_AVX2

#ifdef HAS_SCALEUVROWDOWNEVEN_AVX2
LIBYUV_TARGET_AVX2
void ScaleUVRowDownEven_AVX2(const uint8_t* src_uv,
                             ptrdiff_t src_stride,
                             int src_stepx,
                             uint8_t* dst_uv,
                             int dst_width) {
  (void)src_stride;
  const ptrdiff_t step = (ptrdiff_t)src_stepx * 2;
  SIMD_ALIGNED(uint16_t uv_buf[8]);
  while (dst_width > 0) {
    uv_buf[0] = LoadU16(src_uv);
    uv_buf[1] = LoadU16(src_uv + step);
    uv_buf[2] = LoadU16(src_uv + step * 2);
    uv_buf[3] = LoadU16(src_uv + step * 3);
    uv_buf[4] = LoadU16(src_uv + step * 4);
    uv_buf[5] = LoadU16(src_uv + step * 5);
    uv_buf[6] = LoadU16(src_uv + step * 6);
    uv_buf[7] = LoadU16(src_uv + step * 7);
    src_uv += step * 8;
    _mm_storeu_si128((__m128i*)dst_uv, _mm_load_si128((const __m128i*)uv_buf));
    dst_uv += 16;
    dst_width -= 8;
  }
}
#endif  // HAS_SCALEUVROWDOWNEVEN_AVX2

#ifdef HAS_SCALEUVROWDOWNEVENBOX_AVX2
static const uvec8 kShufUVPair = {0, 2,  1, 3,  4,  6,  5,  7,
                                  8, 10, 9, 11, 12, 14, 13, 15};

LIBYUV_TARGET_AVX2
void ScaleUVRowDownEvenBox_AVX2(const uint8_t* src_uv,
                                ptrdiff_t src_stride,
                                int src_stepx,
                                uint8_t* dst_uv,
                                int dst_width) {
  const uint8_t* src_uv1 = src_uv + src_stride;
  const ptrdiff_t step = (ptrdiff_t)src_stepx * 2;
  const __m256i shuf = _mm256_broadcastsi128_si256(
      _mm_loadu_si128((const __m128i*)&kShufUVPair));
  const __m256i ones = _mm256_set1_epi8(1);
  const __m256i round2 = _mm256_set1_epi16(2);
  while (dst_width > 0) {
    __m256i v0 = _mm256_setr_epi32(
        (int)LoadU32(src_uv), (int)LoadU32(src_uv + step),
        (int)LoadU32(src_uv + step * 2), (int)LoadU32(src_uv + step * 3),
        (int)LoadU32(src_uv + step * 4), (int)LoadU32(src_uv + step * 5),
        (int)LoadU32(src_uv + step * 6), (int)LoadU32(src_uv + step * 7));
    __m256i v1 = _mm256_setr_epi32(
        (int)LoadU32(src_uv1), (int)LoadU32(src_uv1 + step),
        (int)LoadU32(src_uv1 + step * 2), (int)LoadU32(src_uv1 + step * 3),
        (int)LoadU32(src_uv1 + step * 4), (int)LoadU32(src_uv1 + step * 5),
        (int)LoadU32(src_uv1 + step * 6), (int)LoadU32(src_uv1 + step * 7));
    src_uv += step * 8;
    src_uv1 += step * 8;
    __m256i r0 = _mm256_maddubs_epi16(_mm256_shuffle_epi8(v0, shuf), ones);
    __m256i r1 = _mm256_maddubs_epi16(_mm256_shuffle_epi8(v1, shuf), ones);
    __m256i sum = _mm256_srli_epi16(
        _mm256_add_epi16(_mm256_add_epi16(r0, r1), round2), 2);
    __m128i d = _mm_packus_epi16(_mm256_castsi256_si128(sum),
                                 _mm256_extracti128_si256(sum, 1));
    _mm_storeu_si128((__m128i*)dst_uv, d);
    dst_uv += 16;
    dst_width -= 8;
  }
}
#endif  // HAS_SCALEUVROWDOWNEVENBOX_AVX2

#ifdef HAS_SCALEUVROWDOWNEVENBOX_16_AVX2
LIBYUV_TARGET_AVX2
void ScaleUVRowDownEvenBox_16_AVX2(const uint16_t* src_uv,
                                   ptrdiff_t src_stride,
                                   int src_stepx,
                                   uint16_t* dst_uv,
                                   int dst_width) {
  const uint16_t* src_uv1 = src_uv + src_stride;
  const ptrdiff_t step = (ptrdiff_t)src_stepx * 2;
  const __m128i round2 = _mm_set1_epi32(2);
  while (dst_width > 0) {
    SIMD_ALIGNED(uint64_t r0[2]);
    SIMD_ALIGNED(uint64_t r1[2]);
    r0[0] = LoadU64(src_uv);
    r0[1] = LoadU64(src_uv + step);
    r1[0] = LoadU64(src_uv1);
    r1[1] = LoadU64(src_uv1 + step);
    src_uv += step * 2;
    src_uv1 += step * 2;
    __m256i v0 = _mm256_cvtepu16_epi32(_mm_loadu_si128((const __m128i*)r0));
    __m256i v1 = _mm256_cvtepu16_epi32(_mm_loadu_si128((const __m128i*)r1));
    __m256i s = _mm256_add_epi32(v0, v1);
    s = _mm256_add_epi32(s, _mm256_srli_si256(s, 8));
    __m128i p = _mm_unpacklo_epi64(_mm256_castsi256_si128(s),
                                   _mm256_extracti128_si256(s, 1));
    p = _mm_srli_epi32(_mm_add_epi32(p, round2), 2);
    _mm_storel_epi64((__m128i*)dst_uv, _mm_packus_epi32(p, p));
    dst_uv += 4;
    dst_width -= 2;
  }
  _mm256_zeroupper();
}
#endif  // HAS_SCALEUVROWDOWNEVENBOX_16_AVX2

#if defined(HAS_SCALEUVROWUP2_LINEAR_AVX2) || \
    defined(HAS_SCALEUVROWUP2_BILINEAR_AVX2)
static const uvec8 kUVLinearMadd31 = {3, 1, 3, 1, 1, 3, 1, 3,
                                      3, 1, 3, 1, 1, 3, 1, 3};
#endif

#ifdef HAS_SCALEUVROWUP2_LINEAR_AVX2
LIBYUV_TARGET_AVX2
void ScaleUVRowUp2_Linear_AVX2(const uint8_t* src_ptr,
                               uint8_t* dst_ptr,
                               int dst_width) {
  const __m256i madd31 = _mm256_broadcastsi128_si256(
      _mm_loadu_si128((const __m128i*)&kUVLinearMadd31));
  const __m256i round2 = _mm256_set1_epi16(2);
  while (dst_width > 0) {
    __m256i s0 = _mm256_permute4x64_epi64(
        _mm256_zextsi128_si256(_mm_loadu_si128((const __m128i*)src_ptr)), 0xd8);
    __m256i s1 = _mm256_permute4x64_epi64(
        _mm256_zextsi128_si256(_mm_loadu_si128((const __m128i*)(src_ptr + 2))),
        0xd8);
    src_ptr += 16;
    __m256i p = _mm256_unpacklo_epi8(s0, s1);
    __m256i lo = _mm256_maddubs_epi16(_mm256_unpacklo_epi32(p, p), madd31);
    __m256i hi = _mm256_maddubs_epi16(_mm256_unpackhi_epi32(p, p), madd31);
    lo = _mm256_srli_epi16(_mm256_add_epi16(lo, round2), 2);
    hi = _mm256_srli_epi16(_mm256_add_epi16(hi, round2), 2);
    _mm256_storeu_si256((__m256i*)dst_ptr, _mm256_packus_epi16(lo, hi));
    dst_ptr += 32;
    dst_width -= 16;
  }
}
#endif  // HAS_SCALEUVROWUP2_LINEAR_AVX2

#ifdef HAS_SCALEUVROWUP2_BILINEAR_AVX2
LIBYUV_TARGET_AVX2
void ScaleUVRowUp2_Bilinear_AVX2(const uint8_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint8_t* dst_ptr,
                                 ptrdiff_t dst_stride,
                                 int dst_width) {
  const __m256i madd31 = _mm256_broadcastsi128_si256(
      _mm_loadu_si128((const __m128i*)&kUVLinearMadd31));
  const __m256i round8 = _mm256_set1_epi16(8);
  while (dst_width > 0) {
    __m256i a0 = _mm256_permute4x64_epi64(
        _mm256_zextsi128_si256(_mm_loadu_si128((const __m128i*)src_ptr)), 0xd8);
    __m256i a1 = _mm256_permute4x64_epi64(
        _mm256_zextsi128_si256(_mm_loadu_si128((const __m128i*)(src_ptr + 2))),
        0xd8);
    __m256i pa = _mm256_unpacklo_epi8(a0, a1);
    __m256i r0_lo = _mm256_maddubs_epi16(_mm256_unpacklo_epi32(pa, pa), madd31);
    __m256i r0_hi = _mm256_maddubs_epi16(_mm256_unpackhi_epi32(pa, pa), madd31);

    __m256i b0 = _mm256_permute4x64_epi64(
        _mm256_zextsi128_si256(
            _mm_loadu_si128((const __m128i*)(src_ptr + src_stride))),
        0xd8);
    __m256i b1 = _mm256_permute4x64_epi64(
        _mm256_zextsi128_si256(
            _mm_loadu_si128((const __m128i*)(src_ptr + src_stride + 2))),
        0xd8);
    src_ptr += 16;
    __m256i pb = _mm256_unpacklo_epi8(b0, b1);
    __m256i r1_lo = _mm256_maddubs_epi16(_mm256_unpacklo_epi32(pb, pb), madd31);
    __m256i r1_hi = _mm256_maddubs_epi16(_mm256_unpackhi_epi32(pb, pb), madd31);

    __m256i d0_lo = _mm256_srli_epi16(
        _mm256_add_epi16(_mm256_add_epi16(_mm256_add_epi16(r0_lo, r0_lo), r0_lo),
                         _mm256_add_epi16(r1_lo, round8)),
        4);
    __m256i d1_lo = _mm256_srli_epi16(
        _mm256_add_epi16(_mm256_add_epi16(_mm256_add_epi16(r1_lo, r1_lo), r1_lo),
                         _mm256_add_epi16(r0_lo, round8)),
        4);
    __m256i d0_hi = _mm256_srli_epi16(
        _mm256_add_epi16(_mm256_add_epi16(_mm256_add_epi16(r0_hi, r0_hi), r0_hi),
                         _mm256_add_epi16(r1_hi, round8)),
        4);
    __m256i d1_hi = _mm256_srli_epi16(
        _mm256_add_epi16(_mm256_add_epi16(_mm256_add_epi16(r1_hi, r1_hi), r1_hi),
                         _mm256_add_epi16(r0_hi, round8)),
        4);

    _mm256_storeu_si256((__m256i*)dst_ptr, _mm256_packus_epi16(d0_lo, d0_hi));
    _mm256_storeu_si256((__m256i*)(dst_ptr + dst_stride),
                        _mm256_packus_epi16(d1_lo, d1_hi));
    dst_ptr += 32;
    dst_width -= 16;
  }
}
#endif  // HAS_SCALEUVROWUP2_BILINEAR_AVX2

#ifdef HAS_SCALEUVROWUP2_LINEAR_16_AVX2
LIBYUV_TARGET_AVX2
void ScaleUVRowUp2_Linear_16_AVX2(const uint16_t* src_ptr,
                                  uint16_t* dst_ptr,
                                  int dst_width) {
  const __m256i round2 = _mm256_set1_epi32(2);
  while (dst_width > 0) {
    __m256i near_lo =
        _mm256_cvtepu16_epi32(_mm_loadu_si128((const __m128i*)src_ptr));
    __m256i near_hi =
        _mm256_cvtepu16_epi32(_mm_loadu_si128((const __m128i*)(src_ptr + 2)));
    src_ptr += 8;
    __m256i far_lo = _mm256_shuffle_epi32(near_lo, 0x4e);
    __m256i far_hi = _mm256_shuffle_epi32(near_hi, 0x4e);
    __m256i d_lo = _mm256_srli_epi32(
        _mm256_add_epi32(_mm256_add_epi32(near_lo, near_lo),
                         _mm256_add_epi32(near_lo, _mm256_add_epi32(far_lo, round2))),
        2);
    __m256i d_hi = _mm256_srli_epi32(
        _mm256_add_epi32(_mm256_add_epi32(near_hi, near_hi),
                         _mm256_add_epi32(near_hi, _mm256_add_epi32(far_hi, round2))),
        2);
    _mm256_storeu_si256((__m256i*)dst_ptr, _mm256_packus_epi32(d_lo, d_hi));
    dst_ptr += 16;
    dst_width -= 8;
  }
}
#endif  // HAS_SCALEUVROWUP2_LINEAR_16_AVX2

#ifdef HAS_SCALEUVROWUP2_BILINEAR_16_AVX2
LIBYUV_TARGET_AVX2
void ScaleUVRowUp2_Bilinear_16_AVX2(const uint16_t* src_ptr,
                                    ptrdiff_t src_stride,
                                    uint16_t* dst_ptr,
                                    ptrdiff_t dst_stride,
                                    int dst_width) {
  const __m256i round8 = _mm256_set1_epi32(8);
  while (dst_width > 0) {
    __m256i a0 =
        _mm256_cvtepu16_epi32(_mm_loadu_si128((const __m128i*)src_ptr));
    __m256i a1 =
        _mm256_cvtepu16_epi32(_mm_loadu_si128((const __m128i*)(src_ptr + 2)));
    __m256i r0_lo = _mm256_add_epi32(
        _mm256_add_epi32(a0, a0),
        _mm256_add_epi32(a0, _mm256_shuffle_epi32(a0, 0x4e)));
    __m256i r0_hi = _mm256_add_epi32(
        _mm256_add_epi32(a1, a1),
        _mm256_add_epi32(a1, _mm256_shuffle_epi32(a1, 0x4e)));

    __m256i b0 = _mm256_cvtepu16_epi32(
        _mm_loadu_si128((const __m128i*)(src_ptr + src_stride)));
    __m256i b1 = _mm256_cvtepu16_epi32(
        _mm_loadu_si128((const __m128i*)(src_ptr + src_stride + 2)));
    src_ptr += 8;
    __m256i r1_lo = _mm256_add_epi32(
        _mm256_add_epi32(b0, b0),
        _mm256_add_epi32(b0, _mm256_shuffle_epi32(b0, 0x4e)));
    __m256i r1_hi = _mm256_add_epi32(
        _mm256_add_epi32(b1, b1),
        _mm256_add_epi32(b1, _mm256_shuffle_epi32(b1, 0x4e)));

    __m256i d0_lo = _mm256_srli_epi32(
        _mm256_add_epi32(_mm256_add_epi32(_mm256_add_epi32(r0_lo, r0_lo), r0_lo),
                         _mm256_add_epi32(r1_lo, round8)),
        4);
    __m256i d1_lo = _mm256_srli_epi32(
        _mm256_add_epi32(_mm256_add_epi32(_mm256_add_epi32(r1_lo, r1_lo), r1_lo),
                         _mm256_add_epi32(r0_lo, round8)),
        4);
    __m256i d0_hi = _mm256_srli_epi32(
        _mm256_add_epi32(_mm256_add_epi32(_mm256_add_epi32(r0_hi, r0_hi), r0_hi),
                         _mm256_add_epi32(r1_hi, round8)),
        4);
    __m256i d1_hi = _mm256_srli_epi32(
        _mm256_add_epi32(_mm256_add_epi32(_mm256_add_epi32(r1_hi, r1_hi), r1_hi),
                         _mm256_add_epi32(r0_hi, round8)),
        4);

    _mm256_storeu_si256((__m256i*)dst_ptr, _mm256_packus_epi32(d0_lo, d0_hi));
    _mm256_storeu_si256((__m256i*)(dst_ptr + dst_stride),
                        _mm256_packus_epi32(d1_lo, d1_hi));
    dst_ptr += 16;
    dst_width -= 8;
  }
}
#endif  // HAS_SCALEUVROWUP2_BILINEAR_16_AVX2

#ifdef HAS_SCALEROWDOWN4_16_SSE2
void ScaleRowDown4_16_SSE2(const uint16_t* src_ptr,
                           ptrdiff_t src_stride,
                           uint16_t* dst_ptr,
                           int dst_width) {
  (void)src_stride;
  while (dst_width > 0) {
    __m128i s0 = _mm_loadu_si128((const __m128i*)src_ptr);
    __m128i s1 = _mm_loadu_si128((const __m128i*)(src_ptr + 8));
    src_ptr += 16;
    __m128i t = _mm_castps_si128(
        _mm_shuffle_ps(_mm_castsi128_ps(s0), _mm_castsi128_ps(s1), 0xdd));
    t = _mm_srai_epi32(_mm_slli_epi32(t, 16), 16);
    _mm_storel_epi64((__m128i*)dst_ptr, _mm_packs_epi32(t, t));
    dst_ptr += 4;
    dst_width -= 4;
  }
}

void ScaleRowDown4Box_16_SSE2(const uint16_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint16_t* dst_ptr,
                              int dst_width) {
  const ptrdiff_t s2 = src_stride * 2;
  const ptrdiff_t s3 = src_stride * 3;
  const __m128i bias = _mm_set1_epi16((short)0x8000);
  const __m128i ones = _mm_set1_epi16(1);
  const __m128i round8 = _mm_set1_epi32(8);
  while (dst_width > 0) {
    __m128i a0 = _mm_madd_epi16(
        _mm_xor_si128(_mm_loadu_si128((const __m128i*)src_ptr), bias), ones);
    __m128i a1 = _mm_madd_epi16(
        _mm_xor_si128(_mm_loadu_si128((const __m128i*)(src_ptr + 8)), bias),
        ones);
    a0 = _mm_add_epi32(
        a0,
        _mm_madd_epi16(
            _mm_xor_si128(
                _mm_loadu_si128((const __m128i*)(src_ptr + src_stride)), bias),
            ones));
    a1 = _mm_add_epi32(
        a1, _mm_madd_epi16(
                _mm_xor_si128(
                    _mm_loadu_si128((const __m128i*)(src_ptr + src_stride + 8)),
                    bias),
                ones));
    a0 = _mm_add_epi32(
        a0, _mm_madd_epi16(
                _mm_xor_si128(_mm_loadu_si128((const __m128i*)(src_ptr + s2)),
                              bias),
                ones));
    a1 = _mm_add_epi32(
        a1, _mm_madd_epi16(
                _mm_xor_si128(
                    _mm_loadu_si128((const __m128i*)(src_ptr + s2 + 8)), bias),
                ones));
    a0 = _mm_add_epi32(
        a0, _mm_madd_epi16(
                _mm_xor_si128(_mm_loadu_si128((const __m128i*)(src_ptr + s3)),
                              bias),
                ones));
    a1 = _mm_add_epi32(
        a1, _mm_madd_epi16(
                _mm_xor_si128(
                    _mm_loadu_si128((const __m128i*)(src_ptr + s3 + 8)), bias),
                ones));
    src_ptr += 16;
    __m128i even = _mm_castps_si128(
        _mm_shuffle_ps(_mm_castsi128_ps(a0), _mm_castsi128_ps(a1), 0x88));
    __m128i odd = _mm_castps_si128(
        _mm_shuffle_ps(_mm_castsi128_ps(a0), _mm_castsi128_ps(a1), 0xdd));
    __m128i sum =
        _mm_srai_epi32(_mm_add_epi32(_mm_add_epi32(even, odd), round8), 4);
    _mm_storel_epi64((__m128i*)dst_ptr,
                     _mm_xor_si128(_mm_packs_epi32(sum, sum), bias));
    dst_ptr += 4;
    dst_width -= 4;
  }
}
#endif  // HAS_SCALEROWDOWN4_16_SSE2

#ifdef HAS_SCALEROWDOWN4BOX_AVXVNNI
LIBYUV_TARGET_AVXVNNI
void ScaleRowDown4Box_AVXVNNI(const uint8_t* src_ptr,
                              ptrdiff_t src_stride,
                              uint8_t* dst_ptr,
                              int dst_width) {
  const ptrdiff_t s2 = src_stride * 2;
  const ptrdiff_t s3 = src_stride * 3;
  const __m256i mul16 = _mm256_set1_epi8(16);
  const __m256i round128 = _mm256_set1_epi32(128);
  const __m256i pack_odd =
      _mm256_setr_epi8(1, 3, 5, 7, 9, 11, 13, 15, -128, -128, -128, -128, -128,
                       -128, -128, -128, 1, 3, 5, 7, 9, 11, 13, 15, -128, -128,
                       -128, -128, -128, -128, -128, -128);
  const __m256i perm = _mm256_setr_epi32(0, 4, 1, 5, 2, 6, 3, 7);
  while (dst_width > 0) {
    __m256i a0 = _mm256_dpbusd_avx_epi32(
        round128, _mm256_loadu_si256((const __m256i*)src_ptr), mul16);
    __m256i a1 = _mm256_dpbusd_avx_epi32(
        round128, _mm256_loadu_si256((const __m256i*)(src_ptr + 32)), mul16);
    a0 = _mm256_dpbusd_avx_epi32(
        a0, _mm256_loadu_si256((const __m256i*)(src_ptr + src_stride)), mul16);
    a1 = _mm256_dpbusd_avx_epi32(
        a1, _mm256_loadu_si256((const __m256i*)(src_ptr + src_stride + 32)),
        mul16);
    a0 = _mm256_dpbusd_avx_epi32(
        a0, _mm256_loadu_si256((const __m256i*)(src_ptr + s2)), mul16);
    a1 = _mm256_dpbusd_avx_epi32(
        a1, _mm256_loadu_si256((const __m256i*)(src_ptr + s2 + 32)), mul16);
    a0 = _mm256_dpbusd_avx_epi32(
        a0, _mm256_loadu_si256((const __m256i*)(src_ptr + s3)), mul16);
    a1 = _mm256_dpbusd_avx_epi32(
        a1, _mm256_loadu_si256((const __m256i*)(src_ptr + s3 + 32)), mul16);
    src_ptr += 64;
    __m256i p16 = _mm256_packus_epi32(a0, a1);
    __m256i p8 =
        _mm256_permutevar8x32_epi32(_mm256_shuffle_epi8(p16, pack_odd), perm);
    _mm_storeu_si128((__m128i*)dst_ptr, _mm256_castsi256_si128(p8));
    dst_ptr += 16;
    dst_width -= 16;
  }
}
#endif  // HAS_SCALEROWDOWN4BOX_AVXVNNI

#ifdef HAS_SCALEROWDOWN4BOX_AVX512BW
LIBYUV_TARGET_AVX512BW
void ScaleRowDown4Box_AVX512BW(const uint8_t* src_ptr,
                               ptrdiff_t src_stride,
                               uint8_t* dst_ptr,
                               int dst_width) {
  const ptrdiff_t s2 = src_stride * 2;
  const ptrdiff_t s3 = src_stride * 3;
  const __m512i ones8 = _mm512_set1_epi8(1);
  const __m512i ones16 = _mm512_set1_epi16(1);
  const __m512i round8 = _mm512_set1_epi32(8);
  while (dst_width >= 16) {
    __m512i a = _mm512_maddubs_epi16(
        _mm512_loadu_si512((const __m512i*)src_ptr), ones8);
    a = _mm512_add_epi16(
        a,
        _mm512_maddubs_epi16(
            _mm512_loadu_si512((const __m512i*)(src_ptr + src_stride)), ones8));
    a = _mm512_add_epi16(
        a, _mm512_maddubs_epi16(
               _mm512_loadu_si512((const __m512i*)(src_ptr + s2)), ones8));
    a = _mm512_add_epi16(
        a, _mm512_maddubs_epi16(
               _mm512_loadu_si512((const __m512i*)(src_ptr + s3)), ones8));
    src_ptr += 64;
    __m512i s = _mm512_srli_epi32(
        _mm512_add_epi32(_mm512_madd_epi16(a, ones16), round8), 4);
    _mm_storeu_si128((__m128i*)dst_ptr, _mm512_cvtepi32_epi8(s));
    dst_ptr += 16;
    dst_width -= 16;
  }
  if (dst_width > 0) {
    __mmask16 k = (__mmask16)((1U << dst_width) - 1);
    __m512i a =
        _mm512_maddubs_epi16(_mm512_maskz_loadu_epi32(k, src_ptr), ones8);
    a = _mm512_add_epi16(
        a, _mm512_maddubs_epi16(
               _mm512_maskz_loadu_epi32(k, src_ptr + src_stride), ones8));
    a = _mm512_add_epi16(
        a,
        _mm512_maddubs_epi16(_mm512_maskz_loadu_epi32(k, src_ptr + s2), ones8));
    a = _mm512_add_epi16(
        a,
        _mm512_maddubs_epi16(_mm512_maskz_loadu_epi32(k, src_ptr + s3), ones8));
    __m512i s = _mm512_srli_epi32(
        _mm512_add_epi32(_mm512_madd_epi16(a, ones16), round8), 4);
    // Use _mm_mask_storeu_epi8 instead of _mm512_mask_cvtepi32_storeu_epi8
    // because LLVM MSan does not instrument @llvm.x86.avx512.mask.pmov.db.mem
    // to unpoison destination shadow memory.
    _mm_mask_storeu_epi8(dst_ptr, k, _mm512_cvtepi32_epi8(s));
  }
}
#endif  // HAS_SCALEROWDOWN4BOX_AVX512BW

#if defined(HAS_SCALEROWDOWN4BOX_AVX512VNNI) ||     \
    defined(HAS_SCALEARGBROWDOWN4BOX_AVX512VNNI) || \
    defined(HAS_SCALEUVROWDOWN4BOX_AVX512VNNI)
LIBYUV_TARGET_AVX512VNNI
static LIBYUV_ALWAYS_INLINE __m512i PermutexvarEpi32(__m512i idx, __m512i v) {
#if defined(LIBYUV_MSAN)
  uint32_t idx_arr[16];
  uint32_t v_arr[16];
  uint32_t out_arr[16];
  _mm512_storeu_si512((__m512i*)idx_arr, idx);
  _mm512_storeu_si512((__m512i*)v_arr, v);
  for (int i = 0; i < 16; ++i) {
    out_arr[i] = v_arr[idx_arr[i] & 15];
  }
  return _mm512_loadu_si512((const __m512i*)out_arr);
#else
  return _mm512_permutexvar_epi32(idx, v);
#endif
}
#endif

#ifdef HAS_SCALEROWDOWN4BOX_AVX512VNNI

LIBYUV_TARGET_AVX512VNNI
void ScaleRowDown4Box_AVX512VNNI(const uint8_t* src_ptr,
                                 ptrdiff_t src_stride,
                                 uint8_t* dst_ptr,
                                 int dst_width) {
  const ptrdiff_t s2 = src_stride * 2;
  const ptrdiff_t s3 = src_stride * 3;
  const __m512i mul16 = _mm512_set1_epi8(16);
  const __m512i round128 = _mm512_set1_epi32(128);
  const __m512i pack_odd = _mm512_broadcast_i32x4(
      _mm_setr_epi8(1, 3, 5, 7, 9, 11, 13, 15, -128, -128, -128, -128, -128,
                    -128, -128, -128));
  const __m512i perm =
      _mm512_setr_epi32(0, 4, 8, 12, 1, 5, 9, 13, 0, 0, 0, 0, 0, 0, 0, 0);
  while (dst_width >= 32) {
    __m512i s0 = _mm512_dpbusd_epi32(
        round128, _mm512_loadu_si512((const __m512i*)src_ptr), mul16);
    __m512i s1 = _mm512_dpbusd_epi32(
        round128, _mm512_loadu_si512((const __m512i*)(src_ptr + 64)), mul16);
    s0 = _mm512_dpbusd_epi32(
        s0, _mm512_loadu_si512((const __m512i*)(src_ptr + src_stride)), mul16);
    s1 = _mm512_dpbusd_epi32(
        s1, _mm512_loadu_si512((const __m512i*)(src_ptr + src_stride + 64)),
        mul16);
    s0 = _mm512_dpbusd_epi32(
        s0, _mm512_loadu_si512((const __m512i*)(src_ptr + s2)), mul16);
    s1 = _mm512_dpbusd_epi32(
        s1, _mm512_loadu_si512((const __m512i*)(src_ptr + s2 + 64)), mul16);
    s0 = _mm512_dpbusd_epi32(
        s0, _mm512_loadu_si512((const __m512i*)(src_ptr + s3)), mul16);
    s1 = _mm512_dpbusd_epi32(
        s1, _mm512_loadu_si512((const __m512i*)(src_ptr + s3 + 64)), mul16);
    src_ptr += 128;
    __m512i p16 = _mm512_packus_epi32(s0, s1);
    __m512i p8 = PermutexvarEpi32(perm, _mm512_shuffle_epi8(p16, pack_odd));
    _mm256_storeu_si256((__m256i*)dst_ptr, _mm512_castsi512_si256(p8));
    dst_ptr += 32;
    dst_width -= 32;
  }
  if (dst_width >= 16) {
    __m512i s = _mm512_dpbusd_epi32(
        round128, _mm512_loadu_si512((const __m512i*)src_ptr), mul16);
    s = _mm512_dpbusd_epi32(
        s, _mm512_loadu_si512((const __m512i*)(src_ptr + src_stride)), mul16);
    s = _mm512_dpbusd_epi32(
        s, _mm512_loadu_si512((const __m512i*)(src_ptr + s2)), mul16);
    s = _mm512_dpbusd_epi32(
        s, _mm512_loadu_si512((const __m512i*)(src_ptr + s3)), mul16);
    src_ptr += 64;
    _mm_storeu_si128((__m128i*)dst_ptr,
                     _mm512_cvtepi32_epi8(_mm512_srli_epi32(s, 8)));
    dst_ptr += 16;
    dst_width -= 16;
  }
  if (dst_width > 0) {
    __mmask16 k = (__mmask16)((1U << dst_width) - 1);
    __m512i s = _mm512_dpbusd_epi32(
        round128, _mm512_maskz_loadu_epi32(k, src_ptr), mul16);
    s = _mm512_dpbusd_epi32(
        s, _mm512_maskz_loadu_epi32(k, src_ptr + src_stride), mul16);
    s = _mm512_dpbusd_epi32(s, _mm512_maskz_loadu_epi32(k, src_ptr + s2),
                            mul16);
    s = _mm512_dpbusd_epi32(s, _mm512_maskz_loadu_epi32(k, src_ptr + s3),
                            mul16);
    // Use _mm_mask_storeu_epi8 instead of _mm512_mask_cvtepi32_storeu_epi8
    // (unmodeled by LLVM MSan; see GEMINI.md).
    _mm_mask_storeu_epi8(dst_ptr, k,
                         _mm512_cvtepi32_epi8(_mm512_srli_epi32(s, 8)));
  }
}
#endif  // HAS_SCALEROWDOWN4BOX_AVX512VNNI

#ifdef HAS_SCALEROWDOWN4BOX_16_AVX512BW
LIBYUV_TARGET_AVX512BW
void ScaleRowDown4Box_16_AVX512BW(const uint16_t* src_ptr,
                                  ptrdiff_t src_stride,
                                  uint16_t* dst_ptr,
                                  int dst_width) {
  const ptrdiff_t s2 = src_stride * 2;
  const ptrdiff_t s3 = src_stride * 3;
  const __m512i bias = _mm512_set1_epi16((short)0x8000);
  const __m512i ones = _mm512_set1_epi16(1);
  const __m512i round_bias = _mm512_set1_epi32(0x00080008);
  while (dst_width >= 8) {
    __m512i a = _mm512_madd_epi16(
        _mm512_xor_si512(_mm512_loadu_si512((const __m512i*)src_ptr), bias),
        ones);
    a = _mm512_add_epi32(
        a, _mm512_madd_epi16(
               _mm512_xor_si512(
                   _mm512_loadu_si512((const __m512i*)(src_ptr + src_stride)),
                   bias),
               ones));
    a = _mm512_add_epi32(
        a, _mm512_madd_epi16(
               _mm512_xor_si512(
                   _mm512_loadu_si512((const __m512i*)(src_ptr + s2)), bias),
               ones));
    a = _mm512_add_epi32(
        a, _mm512_madd_epi16(
               _mm512_xor_si512(
                   _mm512_loadu_si512((const __m512i*)(src_ptr + s3)), bias),
               ones));
    src_ptr += 32;
    a = _mm512_add_epi32(a, _mm512_srli_epi64(a, 32));
    a = _mm512_srli_epi32(_mm512_add_epi32(a, round_bias), 4);
    _mm_storeu_si128((__m128i*)dst_ptr, _mm512_cvtepi64_epi16(a));
    dst_ptr += 8;
    dst_width -= 8;
  }
  if (dst_width > 0) {
    __mmask8 k = (__mmask8)((1U << dst_width) - 1);
    __m512i a = _mm512_madd_epi16(
        _mm512_xor_si512(_mm512_maskz_loadu_epi64(k, src_ptr), bias), ones);
    a = _mm512_add_epi32(
        a, _mm512_madd_epi16(
               _mm512_xor_si512(
                   _mm512_maskz_loadu_epi64(k, src_ptr + src_stride), bias),
               ones));
    a = _mm512_add_epi32(
        a,
        _mm512_madd_epi16(
            _mm512_xor_si512(_mm512_maskz_loadu_epi64(k, src_ptr + s2), bias),
            ones));
    a = _mm512_add_epi32(
        a,
        _mm512_madd_epi16(
            _mm512_xor_si512(_mm512_maskz_loadu_epi64(k, src_ptr + s3), bias),
            ones));
    a = _mm512_add_epi32(a, _mm512_srli_epi64(a, 32));
    a = _mm512_srli_epi32(_mm512_add_epi32(a, round_bias), 4);
    // Use _mm_mask_storeu_epi16 instead of _mm512_mask_cvtepi64_storeu_epi16
    // (unmodeled by LLVM MSan; see GEMINI.md).
    _mm_mask_storeu_epi16(dst_ptr, k, _mm512_cvtepi64_epi16(a));
  }
}
#endif  // HAS_SCALEROWDOWN4BOX_16_AVX512BW

#ifdef HAS_SCALEARGBROWDOWN4BOX_SSE2
void ScaleARGBRowDown4Box_SSE2(const uint8_t* src_argb,
                               ptrdiff_t src_stride,
                               uint8_t* dst_argb,
                               int dst_width) {
  const __m128i zero = _mm_setzero_si128();
  const __m128i round8 = _mm_set1_epi16(8);
  while (dst_width > 0) {
    __m128i a0 = zero;
    __m128i a1 = zero;
    for (int r = 0; r < 4; ++r) {
      const uint8_t* s = src_argb + r * src_stride;
      __m128i v0 = _mm_loadu_si128((const __m128i*)s);
      __m128i v1 = _mm_loadu_si128((const __m128i*)(s + 16));
      a0 = _mm_add_epi16(a0, _mm_add_epi16(_mm_unpacklo_epi8(v0, zero),
                                           _mm_unpackhi_epi8(v0, zero)));
      a1 = _mm_add_epi16(a1, _mm_add_epi16(_mm_unpacklo_epi8(v1, zero),
                                           _mm_unpackhi_epi8(v1, zero)));
    }
    src_argb += 32;
    __m128i sum =
        _mm_add_epi16(_mm_unpacklo_epi64(a0, a1), _mm_unpackhi_epi64(a0, a1));
    sum = _mm_srli_epi16(_mm_add_epi16(sum, round8), 4);
    _mm_storel_epi64((__m128i*)dst_argb, _mm_packus_epi16(sum, sum));
    dst_argb += 8;
    dst_width -= 2;
  }
}
#endif  // HAS_SCALEARGBROWDOWN4BOX_SSE2

#ifdef HAS_SCALEARGBROWDOWN4BOX_AVX2
LIBYUV_TARGET_AVX2
void ScaleARGBRowDown4Box_AVX2(const uint8_t* src_argb,
                               ptrdiff_t src_stride,
                               uint8_t* dst_argb,
                               int dst_width) {
  const __m256i zero = _mm256_setzero_si256();
  const __m256i round8 = _mm256_set1_epi16(8);
  while (dst_width > 0) {
    __m256i a0 = zero;
    __m256i a1 = zero;
    for (int r = 0; r < 4; ++r) {
      const uint8_t* s = src_argb + r * src_stride;
      __m256i v0 = _mm256_loadu_si256((const __m256i*)s);
      __m256i v1 = _mm256_loadu_si256((const __m256i*)(s + 32));
      a0 = _mm256_add_epi16(a0,
                            _mm256_add_epi16(_mm256_unpacklo_epi8(v0, zero),
                                             _mm256_unpackhi_epi8(v0, zero)));
      a1 = _mm256_add_epi16(a1,
                            _mm256_add_epi16(_mm256_unpacklo_epi8(v1, zero),
                                             _mm256_unpackhi_epi8(v1, zero)));
    }
    src_argb += 64;
    __m256i sum = _mm256_add_epi16(_mm256_unpacklo_epi64(a0, a1),
                                   _mm256_unpackhi_epi64(a0, a1));
    sum = _mm256_srli_epi16(_mm256_add_epi16(sum, round8), 4);
    __m256i packed = _mm256_packus_epi16(sum, sum);
    __m128i out = _mm_unpacklo_epi32(_mm256_castsi256_si128(packed),
                                     _mm256_extracti128_si256(packed, 1));
    _mm_storeu_si128((__m128i*)dst_argb, out);
    dst_argb += 16;
    dst_width -= 4;
  }
}
#endif  // HAS_SCALEARGBROWDOWN4BOX_AVX2

#ifdef HAS_SCALEARGBROWDOWN4BOX_AVXVNNI
LIBYUV_TARGET_AVXVNNI
void ScaleARGBRowDown4Box_AVXVNNI(const uint8_t* src_argb,
                                  ptrdiff_t src_stride,
                                  uint8_t* dst_argb,
                                  int dst_width) {
  const ptrdiff_t s2 = src_stride * 2;
  const ptrdiff_t s3 = src_stride * 3;
  const __m256i mul16 = _mm256_set1_epi8(16);
  const __m256i round128 = _mm256_set1_epi32(128);
  const __m256i shuf =
      _mm256_setr_epi8(0, 4, 8, 12, 1, 5, 9, 13, 2, 6, 10, 14, 3, 7, 11, 15, 0,
                       4, 8, 12, 1, 5, 9, 13, 2, 6, 10, 14, 3, 7, 11, 15);
  const __m256i pack_odd =
      _mm256_setr_epi8(1, 3, 5, 7, 9, 11, 13, 15, -128, -128, -128, -128, -128,
                       -128, -128, -128, 1, 3, 5, 7, 9, 11, 13, 15, -128, -128,
                       -128, -128, -128, -128, -128, -128);
  const __m256i perm = _mm256_setr_epi32(0, 4, 1, 5, 2, 6, 3, 7);
  while (dst_width > 0) {
    __m256i a0 = _mm256_dpbusd_avx_epi32(
        round128,
        _mm256_shuffle_epi8(_mm256_loadu_si256((const __m256i*)src_argb), shuf),
        mul16);
    __m256i a1 = _mm256_dpbusd_avx_epi32(
        round128,
        _mm256_shuffle_epi8(_mm256_loadu_si256((const __m256i*)(src_argb + 32)),
                            shuf),
        mul16);
    a0 = _mm256_dpbusd_avx_epi32(
        a0,
        _mm256_shuffle_epi8(
            _mm256_loadu_si256((const __m256i*)(src_argb + src_stride)), shuf),
        mul16);
    a1 = _mm256_dpbusd_avx_epi32(
        a1,
        _mm256_shuffle_epi8(
            _mm256_loadu_si256((const __m256i*)(src_argb + src_stride + 32)),
            shuf),
        mul16);
    a0 = _mm256_dpbusd_avx_epi32(
        a0,
        _mm256_shuffle_epi8(_mm256_loadu_si256((const __m256i*)(src_argb + s2)),
                            shuf),
        mul16);
    a1 = _mm256_dpbusd_avx_epi32(
        a1,
        _mm256_shuffle_epi8(
            _mm256_loadu_si256((const __m256i*)(src_argb + s2 + 32)), shuf),
        mul16);
    a0 = _mm256_dpbusd_avx_epi32(
        a0,
        _mm256_shuffle_epi8(_mm256_loadu_si256((const __m256i*)(src_argb + s3)),
                            shuf),
        mul16);
    a1 = _mm256_dpbusd_avx_epi32(
        a1,
        _mm256_shuffle_epi8(
            _mm256_loadu_si256((const __m256i*)(src_argb + s3 + 32)), shuf),
        mul16);
    src_argb += 64;
    __m256i p16 = _mm256_packus_epi32(a0, a1);
    __m256i p8 =
        _mm256_permutevar8x32_epi32(_mm256_shuffle_epi8(p16, pack_odd), perm);
    _mm_storeu_si128((__m128i*)dst_argb, _mm256_castsi256_si128(p8));
    dst_argb += 16;
    dst_width -= 4;
  }
}
#endif  // HAS_SCALEARGBROWDOWN4BOX_AVXVNNI

#ifdef HAS_SCALEARGBROWDOWN4BOX_AVX512BW
LIBYUV_TARGET_AVX512BW
void ScaleARGBRowDown4Box_AVX512BW(const uint8_t* src_argb,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_argb,
                                   int dst_width) {
  const __m512i ones_b = _mm512_set1_epi8(1);
  const __m512i ones_w = _mm512_set1_epi16(1);
  const __m512i round8 = _mm512_set1_epi32(8);
  const __m512i shuf = _mm512_broadcast_i32x4(_mm_setr_epi8(
      0, 4, 8, 12, 1, 5, 9, 13, 2, 6, 10, 14, 3, 7, 11, 15));
  while (dst_width >= 8) {
    __m512i s0 = _mm512_maddubs_epi16(
        _mm512_shuffle_epi8(_mm512_loadu_si512((const __m512i*)src_argb), shuf),
        ones_b);
    __m512i s1 = _mm512_maddubs_epi16(
        _mm512_shuffle_epi8(_mm512_loadu_si512((const __m512i*)(src_argb + 64)),
                            shuf),
        ones_b);
    for (int r = 1; r < 4; ++r) {
      const uint8_t* s = src_argb + r * src_stride;
      s0 = _mm512_add_epi16(
          s0, _mm512_maddubs_epi16(
                  _mm512_shuffle_epi8(_mm512_loadu_si512((const __m512i*)s),
                                      shuf),
                  ones_b));
      s1 = _mm512_add_epi16(
          s1, _mm512_maddubs_epi16(
                  _mm512_shuffle_epi8(
                      _mm512_loadu_si512((const __m512i*)(s + 64)), shuf),
                  ones_b));
    }
    src_argb += 128;
    __m512i d0 =
        _mm512_srli_epi32(_mm512_add_epi32(_mm512_madd_epi16(s0, ones_w),
                                           round8),
                          4);
    __m512i d1 =
        _mm512_srli_epi32(_mm512_add_epi32(_mm512_madd_epi16(s1, ones_w),
                                           round8),
                          4);
    _mm_storeu_si128((__m128i*)dst_argb, _mm512_cvtepi32_epi8(d0));
    _mm_storeu_si128((__m128i*)(dst_argb + 16), _mm512_cvtepi32_epi8(d1));
    dst_argb += 32;
    dst_width -= 8;
  }
  if (dst_width >= 4) {
    __m512i s0 = _mm512_maddubs_epi16(
        _mm512_shuffle_epi8(_mm512_loadu_si512((const __m512i*)src_argb), shuf),
        ones_b);
    for (int r = 1; r < 4; ++r) {
      s0 = _mm512_add_epi16(
          s0,
          _mm512_maddubs_epi16(
              _mm512_shuffle_epi8(
                  _mm512_loadu_si512((const __m512i*)(src_argb + r * src_stride)),
                  shuf),
              ones_b));
    }
    src_argb += 64;
    __m512i d0 =
        _mm512_srli_epi32(_mm512_add_epi32(_mm512_madd_epi16(s0, ones_w),
                                           round8),
                          4);
    _mm_storeu_si128((__m128i*)dst_argb, _mm512_cvtepi32_epi8(d0));
    dst_argb += 16;
    dst_width -= 4;
  }
  if (dst_width > 0) {
    __mmask16 k = (__mmask16)((1U << (dst_width * 4)) - 1);
    __m512i s0 = _mm512_maddubs_epi16(
        _mm512_shuffle_epi8(_mm512_maskz_loadu_epi32(k, src_argb), shuf),
        ones_b);
    for (int r = 1; r < 4; ++r) {
      s0 = _mm512_add_epi16(
          s0, _mm512_maddubs_epi16(
                  _mm512_shuffle_epi8(
                      _mm512_maskz_loadu_epi32(k, src_argb + r * src_stride),
                      shuf),
                  ones_b));
    }
    __m512i d0 =
        _mm512_srli_epi32(_mm512_add_epi32(_mm512_madd_epi16(s0, ones_w),
                                           round8),
                          4);
    // Use _mm_mask_storeu_epi8 instead of _mm512_mask_cvtepi32_storeu_epi8
    // (unmodeled by LLVM MSan; see GEMINI.md).
    _mm_mask_storeu_epi8(dst_argb, k, _mm512_cvtepi32_epi8(d0));
  }
}
#endif  // HAS_SCALEARGBROWDOWN4BOX_AVX512BW

#ifdef HAS_SCALEARGBROWDOWN4BOX_AVX512VNNI
LIBYUV_TARGET_AVX512VNNI
void ScaleARGBRowDown4Box_AVX512VNNI(const uint8_t* src_argb,
                                     ptrdiff_t src_stride,
                                     uint8_t* dst_argb,
                                     int dst_width) {
  const ptrdiff_t s2 = src_stride * 2;
  const ptrdiff_t s3 = src_stride * 3;
  const __m512i mul16 = _mm512_set1_epi8(16);
  const __m512i round128 = _mm512_set1_epi32(128);
  const __m512i shuf = _mm512_broadcast_i32x4(
      _mm_setr_epi8(0, 4, 8, 12, 1, 5, 9, 13, 2, 6, 10, 14, 3, 7, 11, 15));
  const __m512i pack_odd = _mm512_broadcast_i32x4(
      _mm_setr_epi8(1, 3, 5, 7, 9, 11, 13, 15, -128, -128, -128, -128, -128,
                    -128, -128, -128));
  const __m512i perm =
      _mm512_setr_epi32(0, 4, 8, 12, 1, 5, 9, 13, 0, 0, 0, 0, 0, 0, 0, 0);
  while (dst_width >= 8) {
    __m512i a0 = _mm512_dpbusd_epi32(
        round128,
        _mm512_shuffle_epi8(_mm512_loadu_si512((const __m512i*)src_argb), shuf),
        mul16);
    __m512i a1 = _mm512_dpbusd_epi32(
        round128,
        _mm512_shuffle_epi8(_mm512_loadu_si512((const __m512i*)(src_argb + 64)),
                            shuf),
        mul16);
    a0 = _mm512_dpbusd_epi32(
        a0,
        _mm512_shuffle_epi8(
            _mm512_loadu_si512((const __m512i*)(src_argb + src_stride)), shuf),
        mul16);
    a1 = _mm512_dpbusd_epi32(
        a1,
        _mm512_shuffle_epi8(
            _mm512_loadu_si512((const __m512i*)(src_argb + src_stride + 64)),
            shuf),
        mul16);
    a0 = _mm512_dpbusd_epi32(
        a0,
        _mm512_shuffle_epi8(_mm512_loadu_si512((const __m512i*)(src_argb + s2)),
                            shuf),
        mul16);
    a1 = _mm512_dpbusd_epi32(
        a1,
        _mm512_shuffle_epi8(
            _mm512_loadu_si512((const __m512i*)(src_argb + s2 + 64)), shuf),
        mul16);
    a0 = _mm512_dpbusd_epi32(
        a0,
        _mm512_shuffle_epi8(_mm512_loadu_si512((const __m512i*)(src_argb + s3)),
                            shuf),
        mul16);
    a1 = _mm512_dpbusd_epi32(
        a1,
        _mm512_shuffle_epi8(
            _mm512_loadu_si512((const __m512i*)(src_argb + s3 + 64)), shuf),
        mul16);
    src_argb += 128;
    __m512i p16 = _mm512_packus_epi32(a0, a1);
    __m512i p8 = PermutexvarEpi32(perm, _mm512_shuffle_epi8(p16, pack_odd));
    _mm256_storeu_si256((__m256i*)dst_argb, _mm512_castsi512_si256(p8));
    dst_argb += 32;
    dst_width -= 8;
  }
  if (dst_width >= 4) {
    __m512i s = _mm512_dpbusd_epi32(
        round128,
        _mm512_shuffle_epi8(_mm512_loadu_si512((const __m512i*)src_argb), shuf),
        mul16);
    s = _mm512_dpbusd_epi32(
        s,
        _mm512_shuffle_epi8(
            _mm512_loadu_si512((const __m512i*)(src_argb + src_stride)), shuf),
        mul16);
    s = _mm512_dpbusd_epi32(
        s,
        _mm512_shuffle_epi8(_mm512_loadu_si512((const __m512i*)(src_argb + s2)),
                            shuf),
        mul16);
    s = _mm512_dpbusd_epi32(
        s,
        _mm512_shuffle_epi8(_mm512_loadu_si512((const __m512i*)(src_argb + s3)),
                            shuf),
        mul16);
    src_argb += 64;
    _mm_storeu_si128((__m128i*)dst_argb,
                     _mm512_cvtepi32_epi8(_mm512_srli_epi32(s, 8)));
    dst_argb += 16;
    dst_width -= 4;
  }
  if (dst_width > 0) {
    __mmask16 k = (__mmask16)((1U << (dst_width * 4)) - 1);
    __m512i s = _mm512_dpbusd_epi32(
        round128,
        _mm512_shuffle_epi8(_mm512_maskz_loadu_epi32(k, src_argb), shuf),
        mul16);
    s = _mm512_dpbusd_epi32(
        s,
        _mm512_shuffle_epi8(_mm512_maskz_loadu_epi32(k, src_argb + src_stride),
                            shuf),
        mul16);
    s = _mm512_dpbusd_epi32(
        s,
        _mm512_shuffle_epi8(_mm512_maskz_loadu_epi32(k, src_argb + s2), shuf),
        mul16);
    s = _mm512_dpbusd_epi32(
        s,
        _mm512_shuffle_epi8(_mm512_maskz_loadu_epi32(k, src_argb + s3), shuf),
        mul16);
    _mm_mask_storeu_epi8(dst_argb, k,
                         _mm512_cvtepi32_epi8(_mm512_srli_epi32(s, 8)));
  }
}
#endif  // HAS_SCALEARGBROWDOWN4BOX_AVX512VNNI

#ifdef HAS_SCALEUVROWDOWN4BOX_SSE2
void ScaleUVRowDown4Box_SSE2(const uint8_t* src_uv,
                             ptrdiff_t src_stride,
                             uint8_t* dst_uv,
                             int dst_width) {
  const __m128i zero = _mm_setzero_si128();
  const __m128i round8 = _mm_set1_epi16(8);
  while (dst_width > 0) {
    __m128i a0 = zero, a1 = zero, a2 = zero, a3 = zero;
    for (int r = 0; r < 4; ++r) {
      const uint8_t* s = src_uv + r * src_stride;
      __m128i v0 = _mm_loadu_si128((const __m128i*)s);
      __m128i v1 = _mm_loadu_si128((const __m128i*)(s + 16));
      a0 = _mm_add_epi16(a0, _mm_unpacklo_epi8(v0, zero));
      a1 = _mm_add_epi16(a1, _mm_unpackhi_epi8(v0, zero));
      a2 = _mm_add_epi16(a2, _mm_unpacklo_epi8(v1, zero));
      a3 = _mm_add_epi16(a3, _mm_unpackhi_epi8(v1, zero));
    }
    src_uv += 32;
    __m128i s01 =
        _mm_add_epi16(_mm_unpacklo_epi64(a0, a1), _mm_unpackhi_epi64(a0, a1));
    __m128i s23 =
        _mm_add_epi16(_mm_unpacklo_epi64(a2, a3), _mm_unpackhi_epi64(a2, a3));
    __m128i ev = _mm_castps_si128(
        _mm_shuffle_ps(_mm_castsi128_ps(s01), _mm_castsi128_ps(s23), 0x88));
    __m128i od = _mm_castps_si128(
        _mm_shuffle_ps(_mm_castsi128_ps(s01), _mm_castsi128_ps(s23), 0xdd));
    __m128i sum =
        _mm_srli_epi16(_mm_add_epi16(_mm_add_epi16(ev, od), round8), 4);
    _mm_storel_epi64((__m128i*)dst_uv, _mm_packus_epi16(sum, sum));
    dst_uv += 8;
    dst_width -= 4;
  }
}
#endif  // HAS_SCALEUVROWDOWN4BOX_SSE2

#ifdef HAS_SCALEUVROWDOWN4BOX_AVX2
LIBYUV_TARGET_AVX2
void ScaleUVRowDown4Box_AVX2(const uint8_t* src_uv,
                             ptrdiff_t src_stride,
                             uint8_t* dst_uv,
                             int dst_width) {
  const __m256i zero = _mm256_setzero_si256();
  const __m256i round8 = _mm256_set1_epi16(8);
  while (dst_width > 0) {
    __m256i a0 = zero, a1 = zero, a2 = zero, a3 = zero;
    for (int r = 0; r < 4; ++r) {
      const uint8_t* s = src_uv + r * src_stride;
      __m256i v0 = _mm256_loadu_si256((const __m256i*)s);
      __m256i v1 = _mm256_loadu_si256((const __m256i*)(s + 32));
      a0 = _mm256_add_epi16(a0, _mm256_unpacklo_epi8(v0, zero));
      a1 = _mm256_add_epi16(a1, _mm256_unpackhi_epi8(v0, zero));
      a2 = _mm256_add_epi16(a2, _mm256_unpacklo_epi8(v1, zero));
      a3 = _mm256_add_epi16(a3, _mm256_unpackhi_epi8(v1, zero));
    }
    src_uv += 64;
    __m256i s01 = _mm256_add_epi16(_mm256_unpacklo_epi64(a0, a1),
                                   _mm256_unpackhi_epi64(a0, a1));
    __m256i s23 = _mm256_add_epi16(_mm256_unpacklo_epi64(a2, a3),
                                   _mm256_unpackhi_epi64(a2, a3));
    __m256i ev = _mm256_castps_si256(_mm256_shuffle_ps(
        _mm256_castsi256_ps(s01), _mm256_castsi256_ps(s23), 0x88));
    __m256i od = _mm256_castps_si256(_mm256_shuffle_ps(
        _mm256_castsi256_ps(s01), _mm256_castsi256_ps(s23), 0xdd));
    __m256i sum = _mm256_add_epi16(ev, od);
    sum = _mm256_srli_epi16(_mm256_add_epi16(sum, round8), 4);
    __m256i packed = _mm256_packus_epi16(sum, sum);
    __m128i out = _mm_unpacklo_epi32(_mm256_castsi256_si128(packed),
                                     _mm256_extracti128_si256(packed, 1));
    _mm_storeu_si128((__m128i*)dst_uv, out);
    dst_uv += 16;
    dst_width -= 8;
  }
}
#endif  // HAS_SCALEUVROWDOWN4BOX_AVX2

#ifdef HAS_SCALEUVROWDOWN4BOX_AVXVNNI
LIBYUV_TARGET_AVXVNNI
void ScaleUVRowDown4Box_AVXVNNI(const uint8_t* src_uv,
                                ptrdiff_t src_stride,
                                uint8_t* dst_uv,
                                int dst_width) {
  const ptrdiff_t s2 = src_stride * 2;
  const ptrdiff_t s3 = src_stride * 3;
  const __m256i mul16 = _mm256_set1_epi8(16);
  const __m256i round128 = _mm256_set1_epi32(128);
  const __m256i shuf =
      _mm256_setr_epi8(0, 2, 4, 6, 1, 3, 5, 7, 8, 10, 12, 14, 9, 11, 13, 15, 0,
                       2, 4, 6, 1, 3, 5, 7, 8, 10, 12, 14, 9, 11, 13, 15);
  const __m256i pack_odd =
      _mm256_setr_epi8(1, 3, 5, 7, 9, 11, 13, 15, -128, -128, -128, -128, -128,
                       -128, -128, -128, 1, 3, 5, 7, 9, 11, 13, 15, -128, -128,
                       -128, -128, -128, -128, -128, -128);
  const __m256i perm = _mm256_setr_epi32(0, 4, 1, 5, 2, 6, 3, 7);
  while (dst_width > 0) {
    __m256i a0 = _mm256_dpbusd_avx_epi32(
        round128,
        _mm256_shuffle_epi8(_mm256_loadu_si256((const __m256i*)src_uv), shuf),
        mul16);
    __m256i a1 = _mm256_dpbusd_avx_epi32(
        round128,
        _mm256_shuffle_epi8(_mm256_loadu_si256((const __m256i*)(src_uv + 32)),
                            shuf),
        mul16);
    a0 = _mm256_dpbusd_avx_epi32(
        a0,
        _mm256_shuffle_epi8(
            _mm256_loadu_si256((const __m256i*)(src_uv + src_stride)), shuf),
        mul16);
    a1 = _mm256_dpbusd_avx_epi32(
        a1,
        _mm256_shuffle_epi8(
            _mm256_loadu_si256((const __m256i*)(src_uv + src_stride + 32)),
            shuf),
        mul16);
    a0 = _mm256_dpbusd_avx_epi32(
        a0,
        _mm256_shuffle_epi8(_mm256_loadu_si256((const __m256i*)(src_uv + s2)),
                            shuf),
        mul16);
    a1 = _mm256_dpbusd_avx_epi32(
        a1,
        _mm256_shuffle_epi8(
            _mm256_loadu_si256((const __m256i*)(src_uv + s2 + 32)), shuf),
        mul16);
    a0 = _mm256_dpbusd_avx_epi32(
        a0,
        _mm256_shuffle_epi8(_mm256_loadu_si256((const __m256i*)(src_uv + s3)),
                            shuf),
        mul16);
    a1 = _mm256_dpbusd_avx_epi32(
        a1,
        _mm256_shuffle_epi8(
            _mm256_loadu_si256((const __m256i*)(src_uv + s3 + 32)), shuf),
        mul16);
    src_uv += 64;
    __m256i p16 = _mm256_packus_epi32(a0, a1);
    __m256i p8 =
        _mm256_permutevar8x32_epi32(_mm256_shuffle_epi8(p16, pack_odd), perm);
    _mm_storeu_si128((__m128i*)dst_uv, _mm256_castsi256_si128(p8));
    dst_uv += 16;
    dst_width -= 8;
  }
}
#endif  // HAS_SCALEUVROWDOWN4BOX_AVXVNNI

#ifdef HAS_SCALEUVROWDOWN4BOX_AVX512BW
LIBYUV_TARGET_AVX512BW
void ScaleUVRowDown4Box_AVX512BW(const uint8_t* src_uv,
                                 ptrdiff_t src_stride,
                                 uint8_t* dst_uv,
                                 int dst_width) {
  const __m512i ones_b = _mm512_set1_epi8(1);
  const __m512i ones_w = _mm512_set1_epi16(1);
  const __m512i round8 = _mm512_set1_epi32(8);
  const __m512i shuf = _mm512_broadcast_i32x4(_mm_setr_epi8(
      0, 2, 4, 6, 1, 3, 5, 7, 8, 10, 12, 14, 9, 11, 13, 15));
  while (dst_width >= 16) {
    __m512i s0 = _mm512_maddubs_epi16(
        _mm512_shuffle_epi8(_mm512_loadu_si512((const __m512i*)src_uv), shuf),
        ones_b);
    __m512i s1 = _mm512_maddubs_epi16(
        _mm512_shuffle_epi8(_mm512_loadu_si512((const __m512i*)(src_uv + 64)),
                            shuf),
        ones_b);
    for (int r = 1; r < 4; ++r) {
      const uint8_t* s = src_uv + r * src_stride;
      s0 = _mm512_add_epi16(
          s0, _mm512_maddubs_epi16(
                  _mm512_shuffle_epi8(_mm512_loadu_si512((const __m512i*)s),
                                      shuf),
                  ones_b));
      s1 = _mm512_add_epi16(
          s1, _mm512_maddubs_epi16(
                  _mm512_shuffle_epi8(
                      _mm512_loadu_si512((const __m512i*)(s + 64)), shuf),
                  ones_b));
    }
    src_uv += 128;
    __m512i d0 =
        _mm512_srli_epi32(_mm512_add_epi32(_mm512_madd_epi16(s0, ones_w),
                                           round8),
                          4);
    __m512i d1 =
        _mm512_srli_epi32(_mm512_add_epi32(_mm512_madd_epi16(s1, ones_w),
                                           round8),
                          4);
    _mm_storeu_si128((__m128i*)dst_uv, _mm512_cvtepi32_epi8(d0));
    _mm_storeu_si128((__m128i*)(dst_uv + 16), _mm512_cvtepi32_epi8(d1));
    dst_uv += 32;
    dst_width -= 16;
  }
  if (dst_width >= 8) {
    __m512i s0 = _mm512_maddubs_epi16(
        _mm512_shuffle_epi8(_mm512_loadu_si512((const __m512i*)src_uv), shuf),
        ones_b);
    for (int r = 1; r < 4; ++r) {
      s0 = _mm512_add_epi16(
          s0,
          _mm512_maddubs_epi16(
              _mm512_shuffle_epi8(
                  _mm512_loadu_si512((const __m512i*)(src_uv + r * src_stride)),
                  shuf),
              ones_b));
    }
    src_uv += 64;
    __m512i d0 =
        _mm512_srli_epi32(_mm512_add_epi32(_mm512_madd_epi16(s0, ones_w),
                                           round8),
                          4);
    _mm_storeu_si128((__m128i*)dst_uv, _mm512_cvtepi32_epi8(d0));
    dst_uv += 16;
    dst_width -= 8;
  }
  if (dst_width > 0) {
    __mmask8 k = (__mmask8)((1U << dst_width) - 1);
    __m512i s0 = _mm512_maddubs_epi16(
        _mm512_shuffle_epi8(_mm512_maskz_loadu_epi64(k, src_uv), shuf), ones_b);
    for (int r = 1; r < 4; ++r) {
      s0 = _mm512_add_epi16(
          s0, _mm512_maddubs_epi16(
                  _mm512_shuffle_epi8(
                      _mm512_maskz_loadu_epi64(k, src_uv + r * src_stride),
                      shuf),
                  ones_b));
    }
    __m512i d0 =
        _mm512_srli_epi32(_mm512_add_epi32(_mm512_madd_epi16(s0, ones_w),
                                           round8),
                          4);
    _mm_mask_storeu_epi16(dst_uv, k, _mm512_cvtepi32_epi8(d0));
  }
}
#endif  // HAS_SCALEUVROWDOWN4BOX_AVX512BW

#ifdef HAS_SCALEUVROWDOWN4BOX_AVX512VNNI
LIBYUV_TARGET_AVX512VNNI
void ScaleUVRowDown4Box_AVX512VNNI(const uint8_t* src_uv,
                                   ptrdiff_t src_stride,
                                   uint8_t* dst_uv,
                                   int dst_width) {
  const ptrdiff_t s2 = src_stride * 2;
  const ptrdiff_t s3 = src_stride * 3;
  const __m512i mul16 = _mm512_set1_epi8(16);
  const __m512i round128 = _mm512_set1_epi32(128);
  const __m512i shuf = _mm512_broadcast_i32x4(
      _mm_setr_epi8(0, 2, 4, 6, 1, 3, 5, 7, 8, 10, 12, 14, 9, 11, 13, 15));
  const __m512i pack_odd = _mm512_broadcast_i32x4(
      _mm_setr_epi8(1, 3, 5, 7, 9, 11, 13, 15, -128, -128, -128, -128, -128,
                    -128, -128, -128));
  const __m512i perm =
      _mm512_setr_epi32(0, 4, 8, 12, 1, 5, 9, 13, 0, 0, 0, 0, 0, 0, 0, 0);
  while (dst_width >= 16) {
    __m512i a0 = _mm512_dpbusd_epi32(
        round128,
        _mm512_shuffle_epi8(_mm512_loadu_si512((const __m512i*)src_uv), shuf),
        mul16);
    __m512i a1 = _mm512_dpbusd_epi32(
        round128,
        _mm512_shuffle_epi8(_mm512_loadu_si512((const __m512i*)(src_uv + 64)),
                            shuf),
        mul16);
    a0 = _mm512_dpbusd_epi32(
        a0,
        _mm512_shuffle_epi8(
            _mm512_loadu_si512((const __m512i*)(src_uv + src_stride)), shuf),
        mul16);
    a1 = _mm512_dpbusd_epi32(
        a1,
        _mm512_shuffle_epi8(
            _mm512_loadu_si512((const __m512i*)(src_uv + src_stride + 64)),
            shuf),
        mul16);
    a0 = _mm512_dpbusd_epi32(
        a0,
        _mm512_shuffle_epi8(_mm512_loadu_si512((const __m512i*)(src_uv + s2)),
                            shuf),
        mul16);
    a1 = _mm512_dpbusd_epi32(
        a1,
        _mm512_shuffle_epi8(
            _mm512_loadu_si512((const __m512i*)(src_uv + s2 + 64)), shuf),
        mul16);
    a0 = _mm512_dpbusd_epi32(
        a0,
        _mm512_shuffle_epi8(_mm512_loadu_si512((const __m512i*)(src_uv + s3)),
                            shuf),
        mul16);
    a1 = _mm512_dpbusd_epi32(
        a1,
        _mm512_shuffle_epi8(
            _mm512_loadu_si512((const __m512i*)(src_uv + s3 + 64)), shuf),
        mul16);
    src_uv += 128;
    __m512i p16 = _mm512_packus_epi32(a0, a1);
    __m512i p8 = PermutexvarEpi32(perm, _mm512_shuffle_epi8(p16, pack_odd));
    _mm256_storeu_si256((__m256i*)dst_uv, _mm512_castsi512_si256(p8));
    dst_uv += 32;
    dst_width -= 16;
  }
  if (dst_width >= 8) {
    __m512i s = _mm512_dpbusd_epi32(
        round128,
        _mm512_shuffle_epi8(_mm512_loadu_si512((const __m512i*)src_uv), shuf),
        mul16);
    s = _mm512_dpbusd_epi32(
        s,
        _mm512_shuffle_epi8(
            _mm512_loadu_si512((const __m512i*)(src_uv + src_stride)), shuf),
        mul16);
    s = _mm512_dpbusd_epi32(
        s,
        _mm512_shuffle_epi8(_mm512_loadu_si512((const __m512i*)(src_uv + s2)),
                            shuf),
        mul16);
    s = _mm512_dpbusd_epi32(
        s,
        _mm512_shuffle_epi8(_mm512_loadu_si512((const __m512i*)(src_uv + s3)),
                            shuf),
        mul16);
    src_uv += 64;
    _mm_storeu_si128((__m128i*)dst_uv,
                     _mm512_cvtepi32_epi8(_mm512_srli_epi32(s, 8)));
    dst_uv += 16;
    dst_width -= 8;
  }
  if (dst_width > 0) {
    __mmask8 k = (__mmask8)((1U << dst_width) - 1);
    __m512i s = _mm512_dpbusd_epi32(
        round128,
        _mm512_shuffle_epi8(_mm512_maskz_loadu_epi64(k, src_uv), shuf), mul16);
    s = _mm512_dpbusd_epi32(
        s,
        _mm512_shuffle_epi8(_mm512_maskz_loadu_epi64(k, src_uv + src_stride),
                            shuf),
        mul16);
    s = _mm512_dpbusd_epi32(
        s, _mm512_shuffle_epi8(_mm512_maskz_loadu_epi64(k, src_uv + s2), shuf),
        mul16);
    s = _mm512_dpbusd_epi32(
        s, _mm512_shuffle_epi8(_mm512_maskz_loadu_epi64(k, src_uv + s3), shuf),
        mul16);
    _mm_mask_storeu_epi16(dst_uv, k,
                          _mm512_cvtepi32_epi8(_mm512_srli_epi32(s, 8)));
  }
}
#endif  // HAS_SCALEUVROWDOWN4BOX_AVX512VNNI

#ifdef HAS_SCALEUVROWDOWN4BOX_16_SSE2
void ScaleUVRowDown4Box_16_SSE2(const uint16_t* src_uv,
                                ptrdiff_t src_stride,
                                uint16_t* dst_uv,
                                int dst_width) {
  const __m128i zero = _mm_setzero_si128();
  const __m128i round_bias = _mm_set1_epi32(-524280);
  const __m128i bias16 = _mm_set1_epi16((short)0x8000);
  while (dst_width > 0) {
    __m128i a0 = zero, a1 = zero;
    for (int r = 0; r < 4; ++r) {
      const uint16_t* s = src_uv + r * src_stride;
      __m128i v0 = _mm_loadu_si128((const __m128i*)s);
      __m128i v1 = _mm_loadu_si128((const __m128i*)(s + 8));
      a0 = _mm_add_epi32(a0, _mm_add_epi32(_mm_unpacklo_epi16(v0, zero),
                                           _mm_unpackhi_epi16(v0, zero)));
      a1 = _mm_add_epi32(a1, _mm_add_epi32(_mm_unpacklo_epi16(v1, zero),
                                           _mm_unpackhi_epi16(v1, zero)));
    }
    src_uv += 16;
    __m128i sum =
        _mm_add_epi32(_mm_unpacklo_epi64(a0, a1), _mm_unpackhi_epi64(a0, a1));
    sum = _mm_srai_epi32(_mm_add_epi32(sum, round_bias), 4);
    _mm_storel_epi64((__m128i*)dst_uv,
                     _mm_xor_si128(_mm_packs_epi32(sum, sum), bias16));
    dst_uv += 4;
    dst_width -= 2;
  }
}
#endif  // HAS_SCALEUVROWDOWN4BOX_16_SSE2

#ifdef HAS_SCALEUVROWDOWN4BOX_16_AVX2
LIBYUV_TARGET_AVX2
void ScaleUVRowDown4Box_16_AVX2(const uint16_t* src_uv,
                                ptrdiff_t src_stride,
                                uint16_t* dst_uv,
                                int dst_width) {
  const __m256i zero = _mm256_setzero_si256();
  const __m256i round8 = _mm256_set1_epi32(8);
  while (dst_width > 0) {
    __m256i a0 = zero, a1 = zero;
    for (int r = 0; r < 4; ++r) {
      const uint16_t* s = src_uv + r * src_stride;
      __m256i v0 = _mm256_loadu_si256((const __m256i*)s);
      __m256i v1 = _mm256_loadu_si256((const __m256i*)(s + 16));
      a0 = _mm256_add_epi32(a0,
                            _mm256_add_epi32(_mm256_unpacklo_epi16(v0, zero),
                                             _mm256_unpackhi_epi16(v0, zero)));
      a1 = _mm256_add_epi32(a1,
                            _mm256_add_epi32(_mm256_unpacklo_epi16(v1, zero),
                                             _mm256_unpackhi_epi16(v1, zero)));
    }
    src_uv += 32;
    __m256i sum = _mm256_add_epi32(_mm256_unpacklo_epi64(a0, a1),
                                   _mm256_unpackhi_epi64(a0, a1));
    sum = _mm256_srli_epi32(_mm256_add_epi32(sum, round8), 4);
    __m256i packed = _mm256_packus_epi32(sum, sum);
    __m128i out = _mm_unpacklo_epi32(_mm256_castsi256_si128(packed),
                                     _mm256_extracti128_si256(packed, 1));
    _mm_storeu_si128((__m128i*)dst_uv, out);
    dst_uv += 8;
    dst_width -= 4;
  }
}
#endif  // HAS_SCALEUVROWDOWN4BOX_16_AVX2

#ifdef HAS_SCALEUVROWDOWN4BOX_16_AVX512BW
LIBYUV_TARGET_AVX512BW
void ScaleUVRowDown4Box_16_AVX512BW(const uint16_t* src_uv,
                                    ptrdiff_t src_stride,
                                    uint16_t* dst_uv,
                                    int dst_width) {
  const __m512i zero = _mm512_setzero_si512();
  const __m512i round8 = _mm512_set1_epi32(8);
  const __m256i perm8 = _mm256_setr_epi32(0, 2, 4, 6, 1, 3, 5, 7);
  const __m256i perm4 = _mm256_setr_epi32(0, 2, 4, 6, 0, 0, 0, 0);
  while (dst_width >= 8) {
    __m512i a0 = zero, a1 = zero;
    for (int r = 0; r < 4; ++r) {
      const uint16_t* s = src_uv + r * src_stride;
      __m512i v0 = _mm512_loadu_si512((const __m512i*)s);
      __m512i v1 = _mm512_loadu_si512((const __m512i*)(s + 32));
      a0 = _mm512_add_epi32(a0,
                            _mm512_add_epi32(_mm512_unpacklo_epi16(v0, zero),
                                             _mm512_unpackhi_epi16(v0, zero)));
      a1 = _mm512_add_epi32(a1,
                            _mm512_add_epi32(_mm512_unpacklo_epi16(v1, zero),
                                             _mm512_unpackhi_epi16(v1, zero)));
    }
    src_uv += 64;
    __m512i sum = _mm512_add_epi32(_mm512_unpacklo_epi64(a0, a1),
                                   _mm512_unpackhi_epi64(a0, a1));
    sum = _mm512_srli_epi32(_mm512_add_epi32(sum, round8), 4);
    __m256i out =
        _mm256_permutevar8x32_epi32(_mm512_cvtepi32_epi16(sum), perm8);
    _mm256_storeu_si256((__m256i*)dst_uv, out);
    dst_uv += 16;
    dst_width -= 8;
  }
  if (dst_width >= 4) {
    __m512i a0 = zero;
    for (int r = 0; r < 4; ++r) {
      __m512i v0 =
          _mm512_loadu_si512((const __m512i*)(src_uv + r * src_stride));
      a0 = _mm512_add_epi32(a0,
                            _mm512_add_epi32(_mm512_unpacklo_epi16(v0, zero),
                                             _mm512_unpackhi_epi16(v0, zero)));
    }
    src_uv += 32;
    a0 = _mm512_add_epi32(a0, _mm512_bsrli_epi128(a0, 8));
    a0 = _mm512_srli_epi32(_mm512_add_epi32(a0, round8), 4);
    __m256i out = _mm256_permutevar8x32_epi32(_mm512_cvtepi32_epi16(a0), perm4);
    _mm_storeu_si128((__m128i*)dst_uv, _mm256_castsi256_si128(out));
    dst_uv += 8;
    dst_width -= 4;
  }
  if (dst_width > 0) {
    __mmask8 kd = (__mmask8)((1U << dst_width) - 1);
    __mmask16 ks = (__mmask16)((1U << (dst_width * 4)) - 1);
    __m512i a0 = zero;
    for (int r = 0; r < 4; ++r) {
      __m512i v0 = _mm512_maskz_loadu_epi32(ks, src_uv + r * src_stride);
      a0 = _mm512_add_epi32(a0,
                            _mm512_add_epi32(_mm512_unpacklo_epi16(v0, zero),
                                             _mm512_unpackhi_epi16(v0, zero)));
    }
    a0 = _mm512_add_epi32(a0, _mm512_bsrli_epi128(a0, 8));
    a0 = _mm512_srli_epi32(_mm512_add_epi32(a0, round8), 4);
    __m256i out = _mm256_permutevar8x32_epi32(_mm512_cvtepi32_epi16(a0), perm4);
    _mm_mask_storeu_epi32(dst_uv, kd, _mm256_castsi256_si128(out));
  }
}
#endif  // HAS_SCALEUVROWDOWN4BOX_16_AVX512BW

#undef LIBYUV_TARGET_AVX2
#undef LIBYUV_TARGET_AVXVNNI
#undef LIBYUV_TARGET_AVX512BW
#undef LIBYUV_TARGET_AVX512VBMI
#undef LIBYUV_TARGET_AVX512VNNI

#endif  // !defined(LIBYUV_DISABLE_X86) && ...

#ifdef __cplusplus
}  // extern "C"
}  // namespace libyuv
#endif
