/* SPDX-License-Identifier: Apache-2.0 */
#include "cube_development.h"
static const cube_surface_host *api;
static const cube_grid_host *grid_host;
static const cube_background_host *background;
#define storage (api->base.base.input.terminal.settings)
enum {
  MODE,
  LAUNCHER,
  INTENSITY,
  BRIGHTNESS,
  OPACITY,
  SAT,
  CONTRAST,
  RED,
  GREEN,
  BLUE,
  TINT,
  PERIOD,
  GRID,
  COUNT
};
static const uint16_t defaults[COUNT] = {0, 1, 12, 70, 100, 100, 100,
                                         0, 0, 0,  0,  500, 7};
static const uint16_t limits[COUNT] = {2,   1,   40,  200, 100,  200, 200,
                                       255, 255, 255, 100, 5000, 8};
static uint16_t cfg[COUNT];
extern int32_t appearance_import(const uint8_t *, uint32_t, uint16_t *);
extern int32_t appearance_filter(uint8_t *, uint32_t, uint32_t,
                                 const uint16_t *);
static int32_t filter(uint8_t *pixels, uint32_t w, uint32_t h) {
  return appearance_filter(pixels, w, h, cfg);
}
static const char *const modes[] = {"官方(关闭模糊)", "实时模糊", "静态背景"};
static const cube_host_v1 *host;
static const char *const effects[] = {"蜂窝视图", "缩放同RW6", "排距同RW6",
                                      "内缩同RW6"};
static const uint8_t bits[] = {8, 1, 2, 4};
extern void appearance_curves(uint32_t, float *);
extern uint32_t appearance_camera(uint32_t, uint32_t, int32_t, int32_t,
                                  cube_grid_frame *);
static int set_grid(uint16_t mask) {
  if (mask == 8)
    return grid_host->grid(host->owner, NULL, appearance_camera);
  if (!mask)
    return grid_host->grid(host->owner, NULL, NULL);
  float curves[126];
  appearance_curves(mask, curves);
  return grid_host->grid(host->owner, curves, NULL);
}
static uint16_t read_grid(uint32_t owner) {
  uint8_t raw[5];
  if (!grid_host->legacy_slot)
    return 7;
  if (grid_host->legacy_slot(owner, 2, raw, 5) == 5 && raw[0] == 'H' &&
      raw[1] == 'C' && raw[2] == 'B' && raw[3] == '1' && raw[4] == 1)
    return 8;
  if (grid_host->legacy_slot(owner, 1, raw, 1) == 1 && raw[0] <= 7)
    return raw[0];
  return 7;
}
static int failed;
static const char *title(uint32_t page) {
  static const char *const pages[] = {"系统美化", "应用列表设置", "模糊模式",
                                      "模糊区域", "模糊参数"};
  return page < 5 ? pages[page] : NULL;
}
static int apply(void) {
  int enable = cfg[MODE] && cfg[LAUNCHER];
  return background->background(host->owner, enable ? filter : NULL,
                                enable && cfg[MODE] == 1 ? cfg[PERIOD] : 0);
}
static int32_t activate(const cube_host_v1 *h) {
  if (!cube_dev(h) || h->size < sizeof(cube_grid_host) || !h->open_page ||
      !h->request_numeric || !h->read_input)
    return -71;
  const cube_surface_host *bridge = (const void *)h;
  background = (const void *)h;
  grid_host = (const void *)h;
  if (!grid_host->grid || !background->background)
    return -95;
  api = bridge;
  uint8_t raw[47];
  int n = storage.read_config(h->owner, raw, sizeof raw);
  if (n != -2 && n != 5 && n != 24 && n != sizeof cfg)
    return -22;
  for (unsigned i = 0; i < COUNT; i++) {
    cfg[i] = (n == sizeof cfg || (n == 24 && i < GRID))
                 ? raw[2 * i] | ((uint16_t)raw[2 * i + 1] << 8)
             : n == 5 && i < 5 ? raw[i]
                               : defaults[i];
    if (cfg[i] > limits[i] || (i == PERIOD && cfg[i] < 100))
      return -22;
  }
  if (n == -2) {
    int len = cube_previous(h, raw, sizeof raw);
    if (len > 0)
      appearance_import(raw, len, cfg + INTENSITY);
  }
  if (n != sizeof cfg)
    cfg[GRID] = read_grid(h->owner);
  host = h;
  if (cfg[MODE] && cfg[LAUNCHER] && apply()) {
    host = NULL;
    return -5;
  }
  if (set_grid(cfg[GRID])) {
    if (cfg[MODE] && cfg[LAUNCHER])
      background->background(host->owner, NULL, 0);
    host = NULL;
    return -16;
  }
  failed = 0;
  return 0;
}
static int32_t stop(void) {
  if (host && cfg[MODE] && cfg[LAUNCHER] &&
      background->background(host->owner, NULL, 0))
    return -16;
  if (host && set_grid(0)) {
    apply();
    return -16;
  }
  api = NULL;
  host = NULL;
  return 0;
}
static int32_t render(uint32_t p, const cube_ui_v1 *u) {
  if (!host || p >= 5 || cube_layout(u, host->owner, p == 1 ? 11 : 0, 2))
    return -22;
  if (!p) {
    u->row(u->parent, "启动器设置", NULL, 0, CUBE_ROW_INFO | CUBE_ROW_HEADING);
    u->row(u->parent, "应用列表设置", NULL, 1, CUBE_ROW_LINK);
    u->row(u->parent, "背景模糊", NULL, 0, CUBE_ROW_INFO | CUBE_ROW_HEADING);
    u->row(u->parent, "模糊模式", NULL, 2, CUBE_ROW_LINK);
    u->row(u->parent, "模糊区域设置", NULL, 3, CUBE_ROW_LINK);
    u->row(u->parent, "模糊参数", NULL, 4, CUBE_ROW_LINK);
  } else if (p == 1) {
    for (int i = 0; i < 4; i++)
      u->row(u->parent, effects[i], NULL, 10 + i,
             CUBE_ROW_SWITCH | CUBE_ROW_AFTER(8) |
                 (cfg[GRID] & bits[i] ? CUBE_ROW_CHECKED : 0));
  } else if (p == 2) {
    for (int i = 0; i < 3; i++)
      u->row(u->parent, modes[i], NULL, 10 + i,
             CUBE_ROW_RADIO | CUBE_ROW_AFTER(8) |
                 (cfg[MODE] == i ? CUBE_ROW_CHECKED : 0));
  } else if (p == 3) {
    u->row(u->parent, "启动器", NULL, 20,
           CUBE_ROW_SWITCH | (cfg[LAUNCHER] ? CUBE_ROW_CHECKED : 0));
  } else {
    const char *labels[] = {
        "模糊强度", "背景亮度", "背景不透明度", "饱和度",   "对比度",
        "染色红色", "染色绿色", "染色蓝色",     "染色比例", "背景采集间隔"};
    const char *suffix[] = {
        " (0-40)",  "% (0-200)", "% (0-100)", "% (0-200)", "% (0-200)",
        " (0-255)", " (0-255)",  " (0-255)",  "% (0-100)", "ms (100-5000)"};
    u->row(u->parent, "背景模糊", NULL, 0, CUBE_ROW_INFO | CUBE_ROW_HEADING);
    for (int i = 0; i < GRID - INTENSITY; i++) {
      uint8_t text[20];
      unsigned n = cube_format_u32(text, cfg[INTENSITY + i]);
      const char *end = suffix[i];
      do {
        text[n++] = *end;
      } while (*end++);
      u->row(u->parent, labels[i], (const char *)text, 30 + i,
             CUBE_ROW_LINK | CUBE_ROW_AFTER(6));
    }
    u->row(u->parent, "恢复默认参数", NULL, 55, CUBE_ROW_LINK);
  }
  if (failed)
    u->row(u->parent, "设置未更改", NULL, 0, CUBE_ROW_INFO);
  return 0;
}
static int32_t event(uint32_t p, uint32_t action) {
  if (!host)
    return -13;
  failed = 0;
  if (!p && action >= 1 && action <= 4)
    return host->open_page(host->owner, action);
  if (p == 1 && action >= 10 && action <= 13) {
    const uint16_t previous = cfg[GRID], bit = bits[action - 10];
    cfg[GRID] = bit == 8 ? (previous == 8 ? 0 : 8) : ((previous & 7) ^ bit);
    if (set_grid(cfg[GRID])) {
      cfg[GRID] = previous;
      failed = 1;
    } else if (storage.write_config(host->owner, (const uint8_t *)cfg,
                                    sizeof cfg)) {
      cfg[GRID] = previous;
      set_grid(previous);
      failed = 1;
    }
    host->redraw(host->owner);
    return 0;
  }
  uint16_t old[COUNT];
  uint8_t text[16];
  for (int j = 0; j < COUNT; j++)
    old[j] = cfg[j];
  if (p == 2 && action >= 10 && action <= 12)
    cfg[MODE] = action - 10;
  else if (p == 3 && action == 20)
    cfg[LAUNCHER] = !cfg[LAUNCHER];
  else if (p == 4 && action >= 30 && action <= 39) {
    unsigned n = cube_format_u32(text, cfg[INTENSITY + action - 30]);
    return host->request_numeric(host->owner, text, n, action + 10);
  } else if (p == 4 && action >= 40 && action <= 49) {
    unsigned i = INTENSITY + action - 40;
    uint32_t state = 0, value = 0;
    int n = host->read_input(host->owner, text, sizeof text, &state);
    if (state == CUBE_INPUT_CANCELLED)
      return 0;
    if (state != CUBE_INPUT_ACCEPTED || n < 1 || n > 4 ||
        cube_input_u32(text, n, i == PERIOD ? 100 : 0, limits[i], &value))
      failed = 1;
    else
      cfg[i] = value;
  } else if (p == 4 && action == 55) {
    for (int j = INTENSITY; j < GRID; j++)
      cfg[j] = defaults[j];
  } else
    return -22;
  if (!failed) {
    int bound = (old[MODE] && old[LAUNCHER]) || (cfg[MODE] && cfg[LAUNCHER]);
    int rc = bound ? apply() : 0;
    if (rc ||
        storage.write_config(host->owner, (const uint8_t *)cfg, sizeof cfg)) {
      for (int j = 0; j < COUNT; j++)
        cfg[j] = old[j];
      if (!rc && bound)
        apply();
      failed = 1;
    }
  }
  host->redraw(host->owner);
  return 0;
}
const cube_plugin_v1 cube_plugin = {sizeof(cube_plugin_v1),
                                    CUBE_DESCRIPTOR_MAGIC,
                                    1,
                                    "system_appearance",
                                    5,
                                    activate,
                                    stop,
                                    title,
                                    render,
                                    event};
