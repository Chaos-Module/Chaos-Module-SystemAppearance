/* SPDX-License-Identifier: Apache-2.0 */
#ifndef CHAOS_DIAL_FILTER_H
#define CHAOS_DIAL_FILTER_H
/* Separable box filter with truncated kernels at the borders. Prefix sums
 * keep the cost independent of radius, including on the longest axis. */
static void line(uint8_t *first, unsigned step, unsigned count,
                 unsigned radius) {
  uint16_t sums[121];
  sums[0] = 0;
  for (unsigned i = 0; i < count; i++)
    sums[i + 1] = sums[i] + first[i * step];
  for (unsigned i = 0; i < count; i++) {
    unsigned left = i > radius ? i - radius : 0;
    unsigned right = i + radius + 1 < count ? i + radius + 1 : count;
    unsigned n = right - left;
    first[i * step] = (sums[right] - sums[left] + n / 2) / n;
  }
}
static int32_t filter(uint8_t *pixels, uint32_t w, uint32_t h) {
  if (!pixels || w != 84 || h != 120)
    return -22;
  unsigned radius = (cfg[INTENSITY] + 3) / 4;
  if (radius && cfg[MODE] == 1) {
    for (unsigned channel = 0; channel < 3; channel++) {
      for (unsigned y = 0; y < h; y++)
        line(pixels + y * w * 4 + channel, 4, w, radius);
      for (unsigned x = 0; x < w; x++)
        line(pixels + x * 4 + channel, w * 4, h, radius);
    }
  }
  for (unsigned i = 0; i < w * h; i++) {
    for (unsigned c = 0; c < 3; c++) {
      unsigned value = (pixels[4 * i + c] * cfg[BRIGHTNESS] + 50) / 100;
      pixels[4 * i + c] = value > 255 ? 255 : value;
    }
    pixels[4 * i + 3] = (cfg[OPACITY] * 255 + 50) / 100;
  }
  return 0;
}
#endif
