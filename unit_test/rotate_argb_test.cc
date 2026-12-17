/*
 *  Copyright 2012 The LibYuv Project Authors. All rights reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS. All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#include <limits.h>
#include <stdlib.h>

#include "../unit_test/unit_test.h"
#include "libyuv/cpu_id.h"
#include "libyuv/planar_functions.h"
#include "libyuv/rotate.h"
#include "libyuv/rotate_argb.h"

#if defined(__has_feature)
#if __has_feature(memory_sanitizer)
#include <sanitizer/msan_interface.h>
#define MSAN_POISON(ptr, size) __msan_allocated_memory(ptr, size)
#endif
#endif
#ifndef MSAN_POISON
#define MSAN_POISON(ptr, size)
#endif

namespace libyuv {

static void TestRotateBpp(int src_width,
                          int src_height,
                          int dst_width,
                          int dst_height,
                          libyuv::RotationMode mode,
                          int benchmark_iterations,
                          int disable_cpu_flags,
                          int benchmark_cpu_info,
                          const int kBpp,
                          int off = 0) {
  if (src_width < 1) {
    src_width = 1;
  }
  if (src_height == 0) {
    src_height = 1;
  }
  if (dst_width < 1) {
    dst_width = 1;
  }
  if (dst_height < 1) {
    dst_height = 1;
  }
  int src_stride_argb = src_width * kBpp;
  int src_argb_plane_size = src_stride_argb * abs(src_height);
  align_buffer_page_end(src_argb, src_argb_plane_size + off);
  for (int i = 0; i < src_argb_plane_size; ++i) {
    src_argb[off + i] = fastrand() & 0xff;
  }

  int dst_stride_argb = dst_width * kBpp;
  int dst_argb_plane_size = dst_stride_argb * dst_height;
  align_buffer_page_end(dst_argb_c, dst_argb_plane_size + off);
  align_buffer_page_end(dst_argb_opt, dst_argb_plane_size + off);
  memset(dst_argb_c + off, 2, dst_argb_plane_size);
  memset(dst_argb_opt + off, 3, dst_argb_plane_size);

  if (kBpp == 1) {
    MaskCpuFlags(disable_cpu_flags);  // Disable all CPU optimization.
    RotatePlane(src_argb + off, src_stride_argb, dst_argb_c + off,
                dst_stride_argb, src_width, src_height, mode);

    MaskCpuFlags(benchmark_cpu_info);  // Enable all CPU optimization.
    for (int i = 0; i < benchmark_iterations; ++i) {
      RotatePlane(src_argb + off, src_stride_argb, dst_argb_opt + off,
                  dst_stride_argb, src_width, src_height, mode);
    }
  } else if (kBpp == 3) {
    MaskCpuFlags(disable_cpu_flags);  // Disable all CPU optimization.
    RGBRotate(src_argb + off, src_stride_argb, dst_argb_c + off,
              dst_stride_argb, src_width, src_height, mode);

    MaskCpuFlags(benchmark_cpu_info);  // Enable all CPU optimization.
    for (int i = 0; i < benchmark_iterations; ++i) {
      RGBRotate(src_argb + off, src_stride_argb, dst_argb_opt + off,
                dst_stride_argb, src_width, src_height, mode);
    }
  } else if (kBpp == 4) {
    MaskCpuFlags(disable_cpu_flags);  // Disable all CPU optimization.
    ARGBRotate(src_argb + off, src_stride_argb, dst_argb_c + off,
               dst_stride_argb, src_width, src_height, mode);

    MaskCpuFlags(benchmark_cpu_info);  // Enable all CPU optimization.
    for (int i = 0; i < benchmark_iterations; ++i) {
      ARGBRotate(src_argb + off, src_stride_argb, dst_argb_opt + off,
                 dst_stride_argb, src_width, src_height, mode);
    }
  }

  // Rotation should be exact.
  for (int i = 0; i < dst_argb_plane_size; ++i) {
    ASSERT_EQ(dst_argb_c[off + i], dst_argb_opt[off + i]);
  }

  free_aligned_buffer_page_end(dst_argb_c);
  free_aligned_buffer_page_end(dst_argb_opt);
  free_aligned_buffer_page_end(src_argb);
}

static void ARGBTestRotate(int src_width,
                           int src_height,
                           int dst_width,
                           int dst_height,
                           libyuv::RotationMode mode,
                           int benchmark_iterations,
                           int disable_cpu_flags,
                           int benchmark_cpu_info) {
  TestRotateBpp(src_width, src_height, dst_width, dst_height, mode,
                benchmark_iterations, disable_cpu_flags, benchmark_cpu_info, 4);
}

TEST_F(LibYUVRotateTest, ARGBRotate0_Opt) {
  ARGBTestRotate(benchmark_width_, benchmark_height_, benchmark_width_,
                 benchmark_height_, kRotate0, benchmark_iterations_,
                 disable_cpu_flags_, benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, ARGBRotate90_Opt) {
  ARGBTestRotate(benchmark_width_, benchmark_height_, benchmark_height_,
                 benchmark_width_, kRotate90, benchmark_iterations_,
                 disable_cpu_flags_, benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, ARGBRotate180_Opt) {
  ARGBTestRotate(benchmark_width_, benchmark_height_, benchmark_width_,
                 benchmark_height_, kRotate180, benchmark_iterations_,
                 disable_cpu_flags_, benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, ARGBRotate270_Opt) {
  ARGBTestRotate(benchmark_width_, benchmark_height_, benchmark_height_,
                 benchmark_width_, kRotate270, benchmark_iterations_,
                 disable_cpu_flags_, benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, ARGBRotate90_Odd) {
  ARGBTestRotate(benchmark_width_ + 1, benchmark_height_ + 1,
                 benchmark_height_ + 1, benchmark_width_ + 1, kRotate90,
                 benchmark_iterations_, disable_cpu_flags_,
                 benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, ARGBRotate270_Odd) {
  ARGBTestRotate(benchmark_width_ + 1, benchmark_height_ + 1,
                 benchmark_height_ + 1, benchmark_width_ + 1, kRotate270,
                 benchmark_iterations_, disable_cpu_flags_,
                 benchmark_cpu_info_);
}

static void RGBTestRotate(int src_width,
                          int src_height,
                          int dst_width,
                          int dst_height,
                          libyuv::RotationMode mode,
                          int benchmark_iterations,
                          int disable_cpu_flags,
                          int benchmark_cpu_info,
                          int off = 0) {
  TestRotateBpp(src_width, src_height, dst_width, dst_height, mode,
                benchmark_iterations, disable_cpu_flags, benchmark_cpu_info, 3,
                off);
}

TEST_F(LibYUVRotateTest, RGBRotate0_Opt) {
  RGBTestRotate(benchmark_width_, benchmark_height_, benchmark_width_,
                benchmark_height_, kRotate0, benchmark_iterations_,
                disable_cpu_flags_, benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, RGBRotate90_Opt) {
  RGBTestRotate(benchmark_width_, benchmark_height_, benchmark_height_,
                benchmark_width_, kRotate90, benchmark_iterations_,
                disable_cpu_flags_, benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, RGBRotate180_Opt) {
  RGBTestRotate(benchmark_width_, benchmark_height_, benchmark_width_,
                benchmark_height_, kRotate180, benchmark_iterations_,
                disable_cpu_flags_, benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, RGBRotate270_Opt) {
  RGBTestRotate(benchmark_width_, benchmark_height_, benchmark_height_,
                benchmark_width_, kRotate270, benchmark_iterations_,
                disable_cpu_flags_, benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, RGBRotate0_Any) {
  RGBTestRotate(benchmark_width_ - 1, benchmark_height_ - 1,
                benchmark_width_ - 1, benchmark_height_ - 1, kRotate0,
                benchmark_iterations_, disable_cpu_flags_, benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, RGBRotate90_Any) {
  RGBTestRotate(benchmark_width_ - 1, benchmark_height_ - 1,
                benchmark_height_ - 1, benchmark_width_ - 1, kRotate90,
                benchmark_iterations_, disable_cpu_flags_, benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, RGBRotate180_Any) {
  RGBTestRotate(benchmark_width_ - 1, benchmark_height_ - 1,
                benchmark_width_ - 1, benchmark_height_ - 1, kRotate180,
                benchmark_iterations_, disable_cpu_flags_, benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, RGBRotate270_Any) {
  RGBTestRotate(benchmark_width_ - 1, benchmark_height_ - 1,
                benchmark_height_ - 1, benchmark_width_ - 1, kRotate270,
                benchmark_iterations_, disable_cpu_flags_, benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, RGBRotate0_Odd) {
  RGBTestRotate(benchmark_width_ + 1, benchmark_height_ + 1,
                benchmark_width_ + 1, benchmark_height_ + 1, kRotate0,
                benchmark_iterations_, disable_cpu_flags_, benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, RGBRotate90_Odd) {
  RGBTestRotate(benchmark_width_ + 1, benchmark_height_ + 1,
                benchmark_height_ + 1, benchmark_width_ + 1, kRotate90,
                benchmark_iterations_, disable_cpu_flags_, benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, RGBRotate180_Odd) {
  RGBTestRotate(benchmark_width_ + 1, benchmark_height_ + 1,
                benchmark_width_ + 1, benchmark_height_ + 1, kRotate180,
                benchmark_iterations_, disable_cpu_flags_, benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, RGBRotate270_Odd) {
  RGBTestRotate(benchmark_width_ + 1, benchmark_height_ + 1,
                benchmark_height_ + 1, benchmark_width_ + 1, kRotate270,
                benchmark_iterations_, disable_cpu_flags_, benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, RGBRotate0_Unaligned) {
  RGBTestRotate(benchmark_width_, benchmark_height_, benchmark_width_,
                benchmark_height_, kRotate0, benchmark_iterations_,
                disable_cpu_flags_, benchmark_cpu_info_, 1);
}

TEST_F(LibYUVRotateTest, RGBRotate90_Unaligned) {
  RGBTestRotate(benchmark_width_, benchmark_height_, benchmark_height_,
                benchmark_width_, kRotate90, benchmark_iterations_,
                disable_cpu_flags_, benchmark_cpu_info_, 1);
}

TEST_F(LibYUVRotateTest, RGBRotate180_Unaligned) {
  RGBTestRotate(benchmark_width_, benchmark_height_, benchmark_width_,
                benchmark_height_, kRotate180, benchmark_iterations_,
                disable_cpu_flags_, benchmark_cpu_info_, 1);
}

TEST_F(LibYUVRotateTest, RGBRotate270_Unaligned) {
  RGBTestRotate(benchmark_width_, benchmark_height_, benchmark_height_,
                benchmark_width_, kRotate270, benchmark_iterations_,
                disable_cpu_flags_, benchmark_cpu_info_, 1);
}

TEST_F(LibYUVRotateTest, RGBRotate0_Invert) {
  RGBTestRotate(benchmark_width_, -benchmark_height_, benchmark_width_,
                benchmark_height_, kRotate0, benchmark_iterations_,
                disable_cpu_flags_, benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, RGBRotate90_Invert) {
  RGBTestRotate(benchmark_width_, -benchmark_height_, benchmark_height_,
                benchmark_width_, kRotate90, benchmark_iterations_,
                disable_cpu_flags_, benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, RGBRotate180_Invert) {
  RGBTestRotate(benchmark_width_, -benchmark_height_, benchmark_width_,
                benchmark_height_, kRotate180, benchmark_iterations_,
                disable_cpu_flags_, benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, RGBRotate270_Invert) {
  RGBTestRotate(benchmark_width_, -benchmark_height_, benchmark_height_,
                benchmark_width_, kRotate270, benchmark_iterations_,
                disable_cpu_flags_, benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, RGBRotate_AnySizes) {
  static const int kSizes[] = {1,  2,  3,  4,  5,  6,  7,  8,  9,  12, 15, 16,
                               17, 19, 24, 31, 32, 33, 47, 48, 49, 64, 65};
  static const libyuv::RotationMode kModes[] = {kRotate0, kRotate90, kRotate180,
                                                kRotate270};
  for (size_t wi = 0; wi < sizeof(kSizes) / sizeof(kSizes[0]); ++wi) {
    const int w = kSizes[wi];
    for (size_t hi = 0; hi < sizeof(kSizes) / sizeof(kSizes[0]); ++hi) {
      const int h = kSizes[hi];
      if ((w > 24 && h > 24) && w != h && w != 33 && h != 31) {
        continue;
      }
      const int src_stride = w * 3 + (wi & 1);
      const int src_size = src_stride * h;
      align_buffer_page_end(src, src_size);
      for (int i = 0; i < src_size; ++i) {
        src[i] = fastrand() & 0xff;
      }
      // RGBRotate 0/90/180/270 with tight/padded byte strides and +/- heights.
      for (int m = 0; m < 4; ++m) {
        const libyuv::RotationMode mode = kModes[m];
        const bool swap_wh = (mode == kRotate90 || mode == kRotate270);
        const int dw = swap_wh ? h : w;
        const int dh = swap_wh ? w : h;
        const int dst_stride = dw * 3 + ((m ^ hi) & 1);
        const int dst_size = dst_stride * dh;
        align_buffer_page_end(dst_c, dst_size);
        align_buffer_page_end(dst_opt, dst_size);
        for (int sign = 0; sign < 2; ++sign) {
          const int sh = sign ? -h : h;
          memset(dst_c, 0xa5, dst_size);
          memset(dst_opt, 0xa5, dst_size);
          MaskCpuFlags(disable_cpu_flags_);
          ASSERT_EQ(0,
                    RGBRotate(src, src_stride, dst_c, dst_stride, w, sh, mode));
          MaskCpuFlags(benchmark_cpu_info_);
          ASSERT_EQ(
              0, RGBRotate(src, src_stride, dst_opt, dst_stride, w, sh, mode));
          ASSERT_EQ(0, memcmp(dst_c, dst_opt, dst_size))
              << "RGBRotate mode=" << mode << " w=" << w << " h=" << sh;
        }
        free_aligned_buffer_page_end(dst_c);
        free_aligned_buffer_page_end(dst_opt);
      }
      free_aligned_buffer_page_end(src);
    }
  }
  MaskCpuFlags(benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, RGBRotate_MatchesARGB) {
  const int w = 37;
  const int h = 29;
  const int src_stride = w * 3;
  align_buffer_page_end(src_rgb, src_stride * h);
  for (int i = 0; i < src_stride * h; ++i) {
    src_rgb[i] = fastrand() & 0xff;
  }
  static const libyuv::RotationMode kModes[] = {kRotate0, kRotate90, kRotate180,
                                                kRotate270};
  for (int m = 0; m < 4; ++m) {
    const libyuv::RotationMode mode = kModes[m];
    const bool swap_wh = (mode == kRotate90 || mode == kRotate270);
    const int dw = swap_wh ? h : w;
    const int dh = swap_wh ? w : h;
    align_buffer_page_end(dst_rgb, dw * 3 * dh);
    align_buffer_page_end(ref_rgb, dw * 3 * dh);
    memset(dst_rgb, 0x33, dw * 3 * dh);
    memset(ref_rgb, 0x44, dw * 3 * dh);
    MaskCpuFlags(benchmark_cpu_info_);
    ASSERT_EQ(0, RGBRotate(src_rgb, src_stride, dst_rgb, dw * 3, w, h, mode));
    // Independent coordinate reference verification.
    for (int y = 0; y < h; ++y) {
      for (int x = 0; x < w; ++x) {
        int dx = x, dy = y;
        if (mode == kRotate90) {
          dx = h - 1 - y;
          dy = x;
        } else if (mode == kRotate180) {
          dx = w - 1 - x;
          dy = h - 1 - y;
        } else if (mode == kRotate270) {
          dx = y;
          dy = w - 1 - x;
        }
        for (int c = 0; c < 3; ++c) {
          ref_rgb[(dy * dw + dx) * 3 + c] = src_rgb[(y * w + x) * 3 + c];
        }
      }
    }
    ASSERT_EQ(0, memcmp(ref_rgb, dst_rgb, dw * 3 * dh)) << "mode=" << mode;
    free_aligned_buffer_page_end(dst_rgb);
    free_aligned_buffer_page_end(ref_rgb);
  }
  // Invalid arguments should return -1.
  uint8_t dummy[12] = {0};
  EXPECT_EQ(-1, RGBRotate(nullptr, 3, dummy, 3, 1, 1, kRotate90));
  EXPECT_EQ(-1, RGBRotate(dummy, 3, nullptr, 3, 1, 1, kRotate90));
  EXPECT_EQ(-1, RGBRotate(dummy, 3, dummy, 3, 0, 1, kRotate90));
  EXPECT_EQ(-1, RGBRotate(dummy, 3, dummy, 3, 1, 0, kRotate90));
  free_aligned_buffer_page_end(src_rgb);
}

static void TestRotatePlane(int src_width,
                            int src_height,
                            int dst_width,
                            int dst_height,
                            libyuv::RotationMode mode,
                            int benchmark_iterations,
                            int disable_cpu_flags,
                            int benchmark_cpu_info) {
  TestRotateBpp(src_width, src_height, dst_width, dst_height, mode,
                benchmark_iterations, disable_cpu_flags, benchmark_cpu_info, 1);
}

TEST_F(LibYUVRotateTest, RotatePlane0_Opt) {
  TestRotatePlane(benchmark_width_, benchmark_height_, benchmark_width_,
                  benchmark_height_, kRotate0, benchmark_iterations_,
                  disable_cpu_flags_, benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, RotatePlane90_Opt) {
  TestRotatePlane(benchmark_width_, benchmark_height_, benchmark_height_,
                  benchmark_width_, kRotate90, benchmark_iterations_,
                  disable_cpu_flags_, benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, RotatePlane180_Opt) {
  TestRotatePlane(benchmark_width_, benchmark_height_, benchmark_width_,
                  benchmark_height_, kRotate180, benchmark_iterations_,
                  disable_cpu_flags_, benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, RotatePlane270_Opt) {
  TestRotatePlane(benchmark_width_, benchmark_height_, benchmark_height_,
                  benchmark_width_, kRotate270, benchmark_iterations_,
                  disable_cpu_flags_, benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, RotatePlane0_Odd) {
  TestRotatePlane(benchmark_width_ + 1, benchmark_height_ + 1,
                  benchmark_width_ + 1, benchmark_height_ + 1, kRotate0,
                  benchmark_iterations_, disable_cpu_flags_,
                  benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, RotatePlane90_Odd) {
  TestRotatePlane(benchmark_width_ + 1, benchmark_height_ + 1,
                  benchmark_height_ + 1, benchmark_width_ + 1, kRotate90,
                  benchmark_iterations_, disable_cpu_flags_,
                  benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, RotatePlane180_Odd) {
  TestRotatePlane(benchmark_width_ + 1, benchmark_height_ + 1,
                  benchmark_width_ + 1, benchmark_height_ + 1, kRotate180,
                  benchmark_iterations_, disable_cpu_flags_,
                  benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, RotatePlane270_Odd) {
  TestRotatePlane(benchmark_width_ + 1, benchmark_height_ + 1,
                  benchmark_height_ + 1, benchmark_width_ + 1, kRotate270,
                  benchmark_iterations_, disable_cpu_flags_,
                  benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, RotatePlane90_TestStride) {
  // The odd stride cases rotate benchmark_width_ - 1 pixels.
  if (benchmark_width_ < 2) {
    GTEST_SKIP() << "width must be at least 2";
  }
  int argb_plane_size = benchmark_width_ * 4 * abs(benchmark_height_);

  align_buffer_page_end(src_argb, argb_plane_size);
  align_buffer_page_end(dst_argb, argb_plane_size);

  ASSERT_EQ(0, ARGBRotate(src_argb, benchmark_width_ * 4, dst_argb,
                          benchmark_width_ * 4, benchmark_width_,
                          benchmark_height_, kRotate0));

  ASSERT_EQ(0, ARGBRotate(src_argb, benchmark_width_ * 4 - 1, dst_argb,
                          benchmark_width_ * 4 - 1, benchmark_width_ - 1,
                          benchmark_height_, kRotate0));

  ASSERT_EQ(0, ARGBRotate(src_argb, benchmark_width_ * 4, dst_argb,
                          benchmark_width_ * 4, benchmark_width_,
                          benchmark_height_, kRotate180));

  ASSERT_EQ(0, ARGBRotate(src_argb, benchmark_width_ * 4 - 1, dst_argb,
                          benchmark_width_ * 4 - 1, benchmark_width_ - 1,
                          benchmark_height_, kRotate180));

  ASSERT_EQ(0, ARGBRotate(src_argb, benchmark_width_ * 4, dst_argb,
                          abs(benchmark_height_) * 4, benchmark_width_,
                          benchmark_height_, kRotate90));

  ASSERT_EQ(-1, ARGBRotate(src_argb, benchmark_width_ * 4 - 1, dst_argb,
                           abs(benchmark_height_) * 4, benchmark_width_ - 1,
                           benchmark_height_, kRotate90));

  ASSERT_EQ(0, ARGBRotate(src_argb, benchmark_width_ * 4, dst_argb,
                          abs(benchmark_height_) * 4, benchmark_width_,
                          benchmark_height_, kRotate270));

  ASSERT_EQ(-1, ARGBRotate(src_argb, benchmark_width_ * 4 - 1, dst_argb,
                           abs(benchmark_height_) * 4, benchmark_width_ - 1,
                           benchmark_height_, kRotate270));

  free_aligned_buffer_page_end(dst_argb);
  free_aligned_buffer_page_end(src_argb);
}

static void TestRotatePlane_16(int src_width,
                               int src_height,
                               int dst_width,
                               int dst_height,
                               libyuv::RotationMode mode,
                               int benchmark_iterations,
                               int disable_cpu_flags,
                               int benchmark_cpu_info) {
  if (src_width < 1) {
    src_width = 1;
  }
  if (src_height < 1) {
    src_height = 1;
  }
  if (dst_width < 1) {
    dst_width = 1;
  }
  if (dst_height < 1) {
    dst_height = 1;
  }
  int src_stride = src_width;
  int src_plane_size = src_stride * abs(src_height);
  align_buffer_page_end_16(src, src_plane_size);
  for (int i = 0; i < src_plane_size; ++i) {
    src[i] = fastrand() & 0xffff;
  }

  int dst_stride = dst_width;
  int dst_plane_size = dst_stride * dst_height;
  align_buffer_page_end_16(dst_c, dst_plane_size);
  align_buffer_page_end_16(dst_opt, dst_plane_size);
  memset(dst_c, 2, dst_plane_size * 2);
  memset(dst_opt, 3, dst_plane_size * 2);

  MaskCpuFlags(disable_cpu_flags);  // Disable all CPU optimization.
  RotatePlane_16(src, src_stride, dst_c, dst_stride, src_width, src_height,
                 mode);

  MaskCpuFlags(benchmark_cpu_info);  // Enable all CPU optimization.
  for (int i = 0; i < benchmark_iterations; ++i) {
    RotatePlane_16(src, src_stride, dst_opt, dst_stride, src_width, src_height,
                   mode);
  }

  // Rotation should be exact.
  for (int i = 0; i < dst_plane_size; ++i) {
    ASSERT_EQ(dst_c[i], dst_opt[i]);
  }

  free_aligned_buffer_page_end_16(dst_c);
  free_aligned_buffer_page_end_16(dst_opt);
  free_aligned_buffer_page_end_16(src);
}

TEST_F(LibYUVRotateTest, RotatePlane0_16_Opt) {
  TestRotatePlane_16(benchmark_width_, benchmark_height_, benchmark_width_,
                     benchmark_height_, kRotate0, benchmark_iterations_,
                     disable_cpu_flags_, benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, RotatePlane90_16_Opt) {
  TestRotatePlane_16(benchmark_width_, benchmark_height_, benchmark_height_,
                     benchmark_width_, kRotate90, benchmark_iterations_,
                     disable_cpu_flags_, benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, RotatePlane180_16_Opt) {
  TestRotatePlane_16(benchmark_width_, benchmark_height_, benchmark_width_,
                     benchmark_height_, kRotate180, benchmark_iterations_,
                     disable_cpu_flags_, benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, RotatePlane270_16_Opt) {
  TestRotatePlane_16(benchmark_width_, benchmark_height_, benchmark_height_,
                     benchmark_width_, kRotate270, benchmark_iterations_,
                     disable_cpu_flags_, benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, RotatePlane0_16_Odd) {
  TestRotatePlane_16(benchmark_width_ + 1, benchmark_height_ + 1,
                     benchmark_width_ + 1, benchmark_height_ + 1, kRotate0,
                     benchmark_iterations_, disable_cpu_flags_,
                     benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, RotatePlane90_16_Odd) {
  TestRotatePlane_16(benchmark_width_ + 1, benchmark_height_ + 1,
                     benchmark_height_ + 1, benchmark_width_ + 1, kRotate90,
                     benchmark_iterations_, disable_cpu_flags_,
                     benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, RotatePlane180_16_Odd) {
  TestRotatePlane_16(benchmark_width_ + 1, benchmark_height_ + 1,
                     benchmark_width_ + 1, benchmark_height_ + 1, kRotate180,
                     benchmark_iterations_, disable_cpu_flags_,
                     benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, RotatePlane270_16_Odd) {
  TestRotatePlane_16(benchmark_width_ + 1, benchmark_height_ + 1,
                     benchmark_height_ + 1, benchmark_width_ + 1, kRotate270,
                     benchmark_iterations_, disable_cpu_flags_,
                     benchmark_cpu_info_);
}

static void TestRotatePlane16_SplitMergeUV(int src_width,
                                           int src_height,
                                           int dst_width,
                                           int dst_height,
                                           libyuv::RotationMode mode,
                                           int benchmark_cpu_info) {
  if (src_width < 1) {
    src_width = 1;
  }
  if (src_height < 1) {
    src_height = 1;
  }
  if (dst_width < 1) {
    dst_width = 1;
  }
  if (dst_height < 1) {
    dst_height = 1;
  }
  const int src_pixels = src_width * src_height;
  const int dst_pixels = dst_width * dst_height;
  align_buffer_page_end(src_16, src_pixels * 2);
  align_buffer_page_end(dst_16, dst_pixels * 2);
  align_buffer_page_end(ref_16, dst_pixels * 2);
  align_buffer_page_end(src_lo, src_pixels);
  align_buffer_page_end(src_hi, src_pixels);
  align_buffer_page_end(dst_lo, dst_pixels);
  align_buffer_page_end(dst_hi, dst_pixels);
  for (int i = 0; i < src_pixels * 2; ++i) {
    src_16[i] = fastrand() & 0xff;
  }
  memset(dst_16, 2, dst_pixels * 2);
  memset(ref_16, 3, dst_pixels * 2);

  MaskCpuFlags(benchmark_cpu_info);
  SplitUVPlane(src_16, src_width * 2, src_lo, src_width, src_hi, src_width,
               src_width, src_height);
  RotatePlane(src_lo, src_width, dst_lo, dst_width, src_width, src_height,
              mode);
  RotatePlane(src_hi, src_width, dst_hi, dst_width, src_width, src_height,
              mode);
  MergeUVPlane(dst_lo, dst_width, dst_hi, dst_width, ref_16, dst_width * 2,
               dst_width, dst_height);

  I410Rotate(reinterpret_cast<const uint16_t*>(src_16), src_width,
             reinterpret_cast<const uint16_t*>(src_16), src_width,
             reinterpret_cast<const uint16_t*>(src_16), src_width,
             reinterpret_cast<uint16_t*>(dst_16), dst_width,
             reinterpret_cast<uint16_t*>(dst_16), dst_width,
             reinterpret_cast<uint16_t*>(dst_16), dst_width, src_width,
             src_height, mode);

  EXPECT_EQ(0, memcmp(ref_16, dst_16, dst_pixels * 2));

  free_aligned_buffer_page_end(dst_hi);
  free_aligned_buffer_page_end(dst_lo);
  free_aligned_buffer_page_end(src_hi);
  free_aligned_buffer_page_end(src_lo);
  free_aligned_buffer_page_end(ref_16);
  free_aligned_buffer_page_end(dst_16);
  free_aligned_buffer_page_end(src_16);
}

TEST_F(LibYUVRotateTest, RotatePlane16_SplitMergeUV_Opt) {
  TestRotatePlane16_SplitMergeUV(benchmark_width_, benchmark_height_,
                                 benchmark_width_, benchmark_height_, kRotate0,
                                 benchmark_cpu_info_);
  TestRotatePlane16_SplitMergeUV(benchmark_width_, benchmark_height_,
                                 benchmark_height_, benchmark_width_, kRotate90,
                                 benchmark_cpu_info_);
  TestRotatePlane16_SplitMergeUV(benchmark_width_, benchmark_height_,
                                 benchmark_width_, benchmark_height_,
                                 kRotate180, benchmark_cpu_info_);
  TestRotatePlane16_SplitMergeUV(benchmark_width_, benchmark_height_,
                                 benchmark_height_, benchmark_width_,
                                 kRotate270, benchmark_cpu_info_);
}

TEST_F(LibYUVRotateTest, RotatePlane16_SplitMergeUV_Odd) {
  TestRotatePlane16_SplitMergeUV(benchmark_width_ + 3, benchmark_height_ + 5,
                                 benchmark_width_ + 3, benchmark_height_ + 5,
                                 kRotate0, benchmark_cpu_info_);
  TestRotatePlane16_SplitMergeUV(benchmark_width_ + 3, benchmark_height_ + 5,
                                 benchmark_height_ + 5, benchmark_width_ + 3,
                                 kRotate90, benchmark_cpu_info_);
  TestRotatePlane16_SplitMergeUV(benchmark_width_ + 3, benchmark_height_ + 5,
                                 benchmark_width_ + 3, benchmark_height_ + 5,
                                 kRotate180, benchmark_cpu_info_);
  TestRotatePlane16_SplitMergeUV(benchmark_width_ + 3, benchmark_height_ + 5,
                                 benchmark_height_ + 5, benchmark_width_ + 3,
                                 kRotate270, benchmark_cpu_info_);
}

// AR30 and AB30 are 4 bytes per pixel and rotate with the ARGB row functions.
// Check that every 32 bit pixel, including the 2 bit alpha and 10 bit
// channels, lands in the right place for all rotations, plus mirror.
TEST_F(LibYUVRotateTest, AR30Rotate_AllModes) {
  const int kWidth = benchmark_width_ + 3;
  const int kHeight = benchmark_height_ + 5;
  const int kSize = kWidth * kHeight;
  align_buffer_page_end(src, kSize * 4);
  align_buffer_page_end(dst, kSize * 4);
  uint32_t* src32 = reinterpret_cast<uint32_t*>(src);
  uint32_t* dst32 = reinterpret_cast<uint32_t*>(dst);
  for (int i = 0; i < kSize; ++i) {
    src32[i] = static_cast<uint32_t>(fastrand()) ^
               (static_cast<uint32_t>(fastrand()) << 16);
  }
  const RotationMode kModes[] = {kRotate0, kRotate90, kRotate180, kRotate270};
  for (RotationMode mode : kModes) {
    const bool swap = mode == kRotate90 || mode == kRotate270;
    const int dst_width = swap ? kHeight : kWidth;
    memset(dst, 0, kSize * 4);
    ASSERT_EQ(0, AR30Rotate(src, kWidth * 4, dst, dst_width * 4, kWidth,
                            kHeight, mode));
    for (int y = 0; y < kHeight; ++y) {
      for (int x = 0; x < kWidth; ++x) {
        int dx = x, dy = y;
        if (mode == kRotate90) {
          dx = kHeight - 1 - y;
          dy = x;
        } else if (mode == kRotate180) {
          dx = kWidth - 1 - x;
          dy = kHeight - 1 - y;
        } else if (mode == kRotate270) {
          dx = y;
          dy = kWidth - 1 - x;
        }
        ASSERT_EQ(src32[y * kWidth + x], dst32[dy * dst_width + dx])
            << "mode " << mode << " x " << x << " y " << y;
      }
    }
    memset(dst, 0, kSize * 4);
    ASSERT_EQ(0, AB30Rotate(src, kWidth * 4, dst, dst_width * 4, kWidth,
                            kHeight, mode));
  }
  memset(dst, 0, kSize * 4);
  ASSERT_EQ(0, AR30Mirror(src, kWidth * 4, dst, kWidth * 4, kWidth, kHeight));
  for (int y = 0; y < kHeight; ++y) {
    for (int x = 0; x < kWidth; ++x) {
      ASSERT_EQ(src32[y * kWidth + x], dst32[y * kWidth + kWidth - 1 - x]);
    }
  }
  free_aligned_buffer_page_end(src);
  free_aligned_buffer_page_end(dst);
}

// Pure byte-movement rotation must not trigger MSan on uninitialized source
// buffers (exercises ARGB and RGB24 SIMD transpose helpers).
TEST_F(LibYUVRotateTest, ARGBAndRGBRotate_Uninit_MSan) {
  struct Size {
    int w;
    int h;
  };
  const Size kSizes[] = {{64, 64}, {31, 19}};
  const RotationMode kModes[] = {kRotate90, kRotate270};
  MaskCpuFlags(benchmark_cpu_info_);
  for (const Size& sz : kSizes) {
    const int w = sz.w;
    const int h = sz.h;
    align_buffer_page_end(src_argb, w * h * 4);
    align_buffer_page_end(dst_argb, w * h * 4);
    align_buffer_page_end(src_rgb, w * h * 3);
    align_buffer_page_end(dst_rgb, w * h * 3);
    memset(src_argb, 0, w * h * 4);
    memset(src_rgb, 0, w * h * 3);
    MSAN_POISON(src_argb, w * h * 4);
    MSAN_POISON(src_rgb, w * h * 3);
    for (RotationMode mode : kModes) {
      EXPECT_EQ(0, ARGBRotate(src_argb, w * 4, dst_argb, h * 4, w, h, mode));
      EXPECT_EQ(0, RGBRotate(src_rgb, w * 3, dst_rgb, h * 3, w, h, mode));
    }
    free_aligned_buffer_page_end(src_argb);
    free_aligned_buffer_page_end(dst_argb);
    free_aligned_buffer_page_end(src_rgb);
    free_aligned_buffer_page_end(dst_rgb);
  }
}

TEST_F(LibYUVRotateTest, Rotate180AndMirror_InPlace_AllTypes) {
  const int kWidths[] = {1,    2,    15,   16,   31,   32,    63,   64,   2047,
                         2048, 2049, 2687, 2688, 2689, 4095,  4096, 4097, 4098,
                         5376, 8191, 8192, 8193, 8194, 16384, 16386};
  const int kHeights[] = {1, 2, 3, 4, 5};
  const int kCpuModes[] = {disable_cpu_flags_, benchmark_cpu_info_};

  for (int cpu_mode : kCpuModes) {
    MaskCpuFlags(cpu_mode);
    for (int width : kWidths) {
      for (int height : kHeights) {
        // 8-bit: RotatePlane (kRotate180, +/-height) and MirrorPlane.
        {
          const int stride = width + 7;
          const int size = stride * height;
          align_buffer_page_end(src, size);
          align_buffer_page_end(dst_disjoint, size);
          align_buffer_page_end(buf_inplace, size);
          for (int i = 0; i < size; ++i) {
            src[i] = static_cast<uint8_t>((i * 37 + 13) & 0xff);
          }

          // Disjoint + in-place RotatePlane180 (+height).
          memset(dst_disjoint, 0x5a, size);
          memcpy(buf_inplace, src, size);
          ASSERT_EQ(0, RotatePlane(src, stride, dst_disjoint, stride, width,
                                   height, kRotate180));
          ASSERT_EQ(0, RotatePlane(buf_inplace, stride, buf_inplace, stride,
                                   width, height, kRotate180));
          for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
              uint8_t expected =
                  src[(height - 1 - y) * stride + (width - 1 - x)];
              ASSERT_EQ(expected, dst_disjoint[y * stride + x]);
              ASSERT_EQ(expected, buf_inplace[y * stride + x]);
            }
            for (int x = width; x < stride; ++x) {
              ASSERT_EQ(0x5a, dst_disjoint[y * stride + x]);
              ASSERT_EQ(src[y * stride + x], buf_inplace[y * stride + x]);
            }
          }

          // In-place RotatePlane180 (-height) and MirrorPlane (+height).
          memcpy(buf_inplace, src, size);
          ASSERT_EQ(0, RotatePlane(buf_inplace, stride, buf_inplace, stride,
                                   width, -height, kRotate180));
          for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
              ASSERT_EQ(src[y * stride + (width - 1 - x)],
                        buf_inplace[y * stride + x]);
            }
          }
          MirrorPlane(buf_inplace, stride, buf_inplace, stride, width, height);
          ASSERT_EQ(0, memcmp(src, buf_inplace, size));

          free_aligned_buffer_page_end(src);
          free_aligned_buffer_page_end(dst_disjoint);
          free_aligned_buffer_page_end(buf_inplace);
        }

        // 16-bit: RotatePlane_16 (kRotate180, +/-height) and MirrorPlane_16.
        {
          const int stride = width + 5;
          const int size = stride * height;
          align_buffer_page_end_16(src, size);
          align_buffer_page_end_16(dst_disjoint, size);
          align_buffer_page_end_16(buf_inplace, size);
          for (int i = 0; i < size; ++i) {
            src[i] = static_cast<uint16_t>((i * 257 + 19) & 0xffff);
          }

          memset(dst_disjoint, 0x5a, size * sizeof(uint16_t));
          memcpy(buf_inplace, src, size * sizeof(uint16_t));
          ASSERT_EQ(0, RotatePlane_16(src, stride, dst_disjoint, stride, width,
                                      height, kRotate180));
          ASSERT_EQ(0, RotatePlane_16(buf_inplace, stride, buf_inplace, stride,
                                      width, height, kRotate180));
          for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
              uint16_t expected =
                  src[(height - 1 - y) * stride + (width - 1 - x)];
              ASSERT_EQ(expected, dst_disjoint[y * stride + x]);
              ASSERT_EQ(expected, buf_inplace[y * stride + x]);
            }
            for (int x = width; x < stride; ++x) {
              ASSERT_EQ(0x5a5a, dst_disjoint[y * stride + x]);
              ASSERT_EQ(src[y * stride + x], buf_inplace[y * stride + x]);
            }
          }

          memcpy(buf_inplace, src, size * sizeof(uint16_t));
          MirrorPlane_16(buf_inplace, stride, buf_inplace, stride, width,
                         height);
          for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
              ASSERT_EQ(src[y * stride + (width - 1 - x)],
                        buf_inplace[y * stride + x]);
            }
          }
          MirrorPlane_16(buf_inplace, stride, buf_inplace, stride, width,
                         -height);
          ASSERT_EQ(0, RotatePlane_16(buf_inplace, stride, buf_inplace, stride,
                                      width, -height, kRotate180));
          // Mirror (+h), Mirror (-h), Rotate180 (-h) nets a 180-degree rotate.
          for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
              ASSERT_EQ(src[(height - 1 - y) * stride + (width - 1 - x)],
                        buf_inplace[y * stride + x]);
            }
          }

          free_aligned_buffer_page_end_16(src);
          free_aligned_buffer_page_end_16(dst_disjoint);
          free_aligned_buffer_page_end_16(buf_inplace);
        }

        // UV (2 bpp): MirrorUVPlane (+/-height) in-place.
        {
          const int stride = width * 2 + 6;
          const int size = stride * height;
          align_buffer_page_end(src, size);
          align_buffer_page_end(buf_inplace, size);
          for (int i = 0; i < size; ++i) {
            src[i] = static_cast<uint8_t>((i * 53 + 7) & 0xff);
          }

          memcpy(buf_inplace, src, size);
          MirrorUVPlane(buf_inplace, stride, buf_inplace, stride, width,
                        -height);
          for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
              int sx = (height - 1 - y) * stride + (width - 1 - x) * 2;
              int dx = y * stride + x * 2;
              ASSERT_EQ(src[sx], buf_inplace[dx]);
              ASSERT_EQ(src[sx + 1], buf_inplace[dx + 1]);
            }
          }
          MirrorUVPlane(buf_inplace, stride, buf_inplace, stride, width,
                        -height);
          ASSERT_EQ(0, memcmp(src, buf_inplace, size));

          MirrorUVPlane(buf_inplace, stride, buf_inplace, stride, width,
                        height);
          for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
              int sx = y * stride + (width - 1 - x) * 2;
              int dx = y * stride + x * 2;
              ASSERT_EQ(src[sx], buf_inplace[dx]);
              ASSERT_EQ(src[sx + 1], buf_inplace[dx + 1]);
            }
          }

          free_aligned_buffer_page_end(src);
          free_aligned_buffer_page_end(buf_inplace);
        }

        // 24-bit (RGB24): RGBRotate (kRotate180, +/-height) and
        // RGB24Mirror (+/-height).
        {
          const int stride = width * 3 + 5;
          const int size = stride * height;
          align_buffer_page_end(src, size);
          align_buffer_page_end(buf_inplace, size);
          for (int i = 0; i < size; ++i) {
            src[i] = static_cast<uint8_t>((i * 29 + 3) & 0xff);
          }

          memcpy(buf_inplace, src, size);
          ASSERT_EQ(0, RGBRotate(buf_inplace, stride, buf_inplace, stride,
                                 width, height, kRotate180));
          for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
              int sx = (height - 1 - y) * stride + (width - 1 - x) * 3;
              int dx = y * stride + x * 3;
              ASSERT_EQ(src[sx], buf_inplace[dx]);
              ASSERT_EQ(src[sx + 1], buf_inplace[dx + 1]);
              ASSERT_EQ(src[sx + 2], buf_inplace[dx + 2]);
            }
          }
          ASSERT_EQ(0, RGB24Mirror(buf_inplace, stride, buf_inplace, stride,
                                   width, -height));
          ASSERT_EQ(0, memcmp(src, buf_inplace, size));

          ASSERT_EQ(0, RGBRotate(buf_inplace, stride, buf_inplace, stride,
                                 width, -height, kRotate180));
          for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
              int sx = y * stride + (width - 1 - x) * 3;
              int dx = y * stride + x * 3;
              ASSERT_EQ(src[sx], buf_inplace[dx]);
              ASSERT_EQ(src[sx + 1], buf_inplace[dx + 1]);
              ASSERT_EQ(src[sx + 2], buf_inplace[dx + 2]);
            }
          }
          ASSERT_EQ(0, RGB24Mirror(buf_inplace, stride, buf_inplace, stride,
                                   width, height));
          ASSERT_EQ(0, memcmp(src, buf_inplace, size));

          free_aligned_buffer_page_end(src);
          free_aligned_buffer_page_end(buf_inplace);
        }

        // 32-bit (ARGB): ARGBRotate (kRotate180, +/-height) and
        // ARGBMirror (+/-height).
        {
          const int stride = width * 4 + 8;
          const int size = stride * height;
          align_buffer_page_end(src, size);
          align_buffer_page_end(buf_inplace, size);
          for (int i = 0; i < size; ++i) {
            src[i] = static_cast<uint8_t>((i * 41 + 11) & 0xff);
          }

          memcpy(buf_inplace, src, size);
          ASSERT_EQ(0, ARGBRotate(buf_inplace, stride, buf_inplace, stride,
                                  width, height, kRotate180));
          for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
              int sx = (height - 1 - y) * stride + (width - 1 - x) * 4;
              int dx = y * stride + x * 4;
              ASSERT_EQ(0, memcmp(src + sx, buf_inplace + dx, 4));
            }
          }
          ASSERT_EQ(0, ARGBMirror(buf_inplace, stride, buf_inplace, stride,
                                  width, -height));
          ASSERT_EQ(0, memcmp(src, buf_inplace, size));

          ASSERT_EQ(0, ARGBRotate(buf_inplace, stride, buf_inplace, stride,
                                  width, -height, kRotate180));
          for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
              int sx = y * stride + (width - 1 - x) * 4;
              int dx = y * stride + x * 4;
              ASSERT_EQ(0, memcmp(src + sx, buf_inplace + dx, 4));
            }
          }
          ASSERT_EQ(0, ARGBMirror(buf_inplace, stride, buf_inplace, stride,
                                  width, height));
          ASSERT_EQ(0, memcmp(src, buf_inplace, size));

          free_aligned_buffer_page_end(src);
          free_aligned_buffer_page_end(buf_inplace);
        }
      }
    }
  }
}

TEST_F(LibYUVRotateTest, Rotate180AndMirror_InPlace_EdgeCases) {
  const int kCpuModes[] = {disable_cpu_flags_, benchmark_cpu_info_};
  const int kWidths[] = {1, 2, 17, 64};
  const int kHeights[] = {1, 2, 3, 4};

  // Invalid arguments should return -1 (or leave dst untouched for void APIs).
  {
    uint8_t src[16];
    uint8_t dst[16];
    uint16_t src16[16];
    uint16_t dst16[16];
    memset(src, 0x11, sizeof(src));
    memset(dst, 0x5a, sizeof(dst));
    memset(src16, 0x11, sizeof(src16));
    memset(dst16, 0x5a, sizeof(dst16));

    const int kBadWidths[] = {0, -1};
    const int kBadHeights[] = {0, INT_MIN};
    EXPECT_EQ(-1, ARGBMirror(NULL, 4, dst, 4, 1, 1));
    EXPECT_EQ(-1, ARGBMirror(src, 4, NULL, 4, 1, 1));
    EXPECT_EQ(-1, RGB24Mirror(NULL, 3, dst, 3, 1, 1));
    EXPECT_EQ(-1, RGB24Mirror(src, 3, NULL, 3, 1, 1));
    MirrorPlane(NULL, 4, dst, 4, 4, 1);
    MirrorPlane(src, 4, NULL, 4, 4, 1);
    MirrorPlane_16(NULL, 4, dst16, 4, 4, 1);
    MirrorPlane_16(src16, 4, NULL, 4, 4, 1);
    MirrorUVPlane(NULL, 8, dst, 8, 4, 1);
    MirrorUVPlane(src, 8, NULL, 8, 4, 1);
    RotatePlane180(NULL, 4, dst, 4, 4, 1);
    RotatePlane180(src, 4, NULL, 4, 4, 1);

    for (int bw : kBadWidths) {
      EXPECT_EQ(-1, ARGBMirror(src, 4, dst, 4, bw, 1));
      EXPECT_EQ(-1, RGB24Mirror(src, 3, dst, 3, bw, 1));
      MirrorPlane(src, 4, dst, 4, bw, 1);
      MirrorPlane_16(src16, 4, dst16, 4, bw, 1);
      MirrorUVPlane(src, 8, dst, 8, bw, 1);
      RotatePlane180(src, 4, dst, 4, bw, 1);
    }
    for (int bh : kBadHeights) {
      EXPECT_EQ(-1, ARGBMirror(src, 4, dst, 4, 1, bh));
      EXPECT_EQ(-1, RGB24Mirror(src, 3, dst, 3, 1, bh));
      MirrorPlane(src, 4, dst, 4, 1, bh);
      MirrorPlane_16(src16, 4, dst16, 4, 1, bh);
      MirrorUVPlane(src, 8, dst, 8, 1, bh);
      RotatePlane180(src, 4, dst, 4, 1, bh);
    }
    for (size_t i = 0; i < sizeof(dst); ++i) {
      ASSERT_EQ(0x5a, dst[i]);
    }
    for (size_t i = 0; i < 16; ++i) {
      ASSERT_EQ(0x5a5a, dst16[i]);
    }
  }

  for (int cpu_mode : kCpuModes) {
    MaskCpuFlags(cpu_mode);
    for (int width : kWidths) {
      for (int height : kHeights) {
        const int stride = width + 5;
        const int size = stride * height;
        align_buffer_page_end(src, size);
        align_buffer_page_end(dst, size);
        align_buffer_page_end(buf, size);
        for (int i = 0; i < size; ++i) {
          src[i] = static_cast<uint8_t>((i * 61 + 17) & 0xff);
        }

        // Direct RotatePlane180 (+height and -height, disjoint and in-place).
        memcpy(buf, src, size);
        RotatePlane180(src, stride, dst, stride, width, height);
        RotatePlane180(buf, stride, buf, stride, width, height);
        for (int y = 0; y < height; ++y) {
          for (int x = 0; x < width; ++x) {
            uint8_t expected = src[(height - 1 - y) * stride + (width - 1 - x)];
            ASSERT_EQ(expected, dst[y * stride + x]);
            ASSERT_EQ(expected, buf[y * stride + x]);
          }
          for (int x = width; x < stride; ++x) {
            ASSERT_EQ(src[y * stride + x], buf[y * stride + x]);
          }
        }
        RotatePlane180(src, stride, dst, stride, width, -height);
        memcpy(buf, src, size);
        RotatePlane180(buf, stride, buf, stride, width, -height);
        for (int y = 0; y < height; ++y) {
          for (int x = 0; x < width; ++x) {
            uint8_t expected = src[y * stride + (width - 1 - x)];
            ASSERT_EQ(expected, dst[y * stride + x]);
            ASSERT_EQ(expected, buf[y * stride + x]);
          }
        }

        // Negative-stride in-place cases: opposite strides and both negative.
        memcpy(buf, src, size);
        MirrorPlane(buf + (height - 1) * stride, -stride, buf, stride, width,
                    height);
        for (int y = 0; y < height; ++y) {
          for (int x = 0; x < width; ++x) {
            ASSERT_EQ(src[(height - 1 - y) * stride + (width - 1 - x)],
                      buf[y * stride + x]);
          }
        }
        MirrorPlane(buf, stride, buf + (height - 1) * stride, -stride, width,
                    height);
        ASSERT_EQ(0, memcmp(src, buf, size));

        MirrorPlane(buf + (height - 1) * stride, -stride,
                    buf + (height - 1) * stride, -stride, width, height);
        for (int y = 0; y < height; ++y) {
          for (int x = 0; x < width; ++x) {
            ASSERT_EQ(src[y * stride + (width - 1 - x)], buf[y * stride + x]);
          }
        }
        MirrorPlane(buf + (height - 1) * stride, -stride,
                    buf + (height - 1) * stride, -stride, width, -height);
        MirrorPlane(buf, stride, buf, stride, width, -height);
        MirrorPlane(buf, stride, buf, stride, width, height);
        ASSERT_EQ(0, memcmp(src, buf, size));

        // Negative-stride in-place for RotatePlane180 (both strides negative).
        RotatePlane180(buf + (height - 1) * stride, -stride,
                       buf + (height - 1) * stride, -stride, width, height);
        RotatePlane180(buf, stride, buf, stride, width, height);
        ASSERT_EQ(0, memcmp(src, buf, size));

        free_aligned_buffer_page_end(src);
        free_aligned_buffer_page_end(dst);
        free_aligned_buffer_page_end(buf);

        // Tightly packed (stride == width * bpp) for all 5 formats.
        const int kBpps[] = {1, 2, 2, 3, 4};
        for (int fmt = 0; fmt < 5; ++fmt) {
          const int bpp = kBpps[fmt];
          const int packed_stride = width * bpp;
          const int packed_size = packed_stride * height;
          align_buffer_page_end(p_src, packed_size);
          align_buffer_page_end(p_buf, packed_size);
          for (int i = 0; i < packed_size; ++i) {
            p_src[i] = static_cast<uint8_t>((i * 73 + fmt * 19 + 5) & 0xff);
          }
          memcpy(p_buf, p_src, packed_size);
          if (fmt == 0) {
            MirrorPlane(p_buf, packed_stride, p_buf, packed_stride, width,
                        -height);
          } else if (fmt == 1) {
            MirrorPlane_16(reinterpret_cast<uint16_t*>(p_buf), width,
                           reinterpret_cast<uint16_t*>(p_buf), width, width,
                           -height);
          } else if (fmt == 2) {
            MirrorUVPlane(p_buf, packed_stride, p_buf, packed_stride, width,
                          -height);
          } else if (fmt == 3) {
            ASSERT_EQ(0, RGB24Mirror(p_buf, packed_stride, p_buf, packed_stride,
                                     width, -height));
          } else {
            ASSERT_EQ(0, ARGBMirror(p_buf, packed_stride, p_buf, packed_stride,
                                    width, -height));
          }
          for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
              ASSERT_EQ(0, memcmp(p_src + (height - 1 - y) * packed_stride +
                                      (width - 1 - x) * bpp,
                                  p_buf + y * packed_stride + x * bpp, bpp));
            }
          }
          free_aligned_buffer_page_end(p_src);
          free_aligned_buffer_page_end(p_buf);
        }
      }

      // height == 1 with src_stride != dst_stride (in-place).
      {
        const int row_bytes = width * 4;
        const int buf_bytes = row_bytes * 2;
        align_buffer_page_end(src, row_bytes);
        align_buffer_page_end(buf, buf_bytes);
        for (int i = 0; i < row_bytes; ++i) {
          src[i] = static_cast<uint8_t>((i * 47 + 23) & 0xff);
        }
        memset(buf, 0x5a, buf_bytes);
        uint8_t* row1 = buf + row_bytes;
        memcpy(row1, src, row_bytes);
        MirrorPlane(row1, width, row1, 0, width, 1);
        for (int x = 0; x < width; ++x) {
          ASSERT_EQ(src[width - 1 - x], row1[x]);
        }
        memcpy(row1, src, row_bytes);
        MirrorPlane(row1, width, row1, -width, width, 1);
        for (int x = 0; x < width; ++x) {
          ASSERT_EQ(src[width - 1 - x], row1[x]);
        }
        memcpy(row1, src, row_bytes);
        ASSERT_EQ(0, ARGBMirror(row1, row_bytes, row1, -row_bytes, width, -1));
        for (int x = 0; x < width; ++x) {
          ASSERT_EQ(0, memcmp(src + (width - 1 - x) * 4, row1 + x * 4, 4));
        }
        memcpy(row1, src, row_bytes);
        ASSERT_EQ(0, RGB24Mirror(row1, width * 3, row1, 0, width, 1));
        for (int x = 0; x < width; ++x) {
          ASSERT_EQ(0, memcmp(src + (width - 1 - x) * 3, row1 + x * 3, 3));
        }
        memcpy(row1, src, row_bytes);
        MirrorUVPlane(row1, width * 2, row1, 0, width, -1);
        for (int x = 0; x < width; ++x) {
          ASSERT_EQ(0, memcmp(src + (width - 1 - x) * 2, row1 + x * 2, 2));
        }
        memcpy(row1, src, row_bytes);
        MirrorPlane_16(reinterpret_cast<uint16_t*>(row1), width,
                       reinterpret_cast<uint16_t*>(row1), -width, width, 1);
        for (int x = 0; x < width; ++x) {
          ASSERT_EQ(0, memcmp(src + (width - 1 - x) * 2, row1 + x * 2, 2));
        }
        for (int i = 0; i < row_bytes; ++i) {
          ASSERT_EQ(0x5a, buf[i]);
        }
        free_aligned_buffer_page_end(src);
        free_aligned_buffer_page_end(buf);
      }
    }
  }
}

}  // namespace libyuv
