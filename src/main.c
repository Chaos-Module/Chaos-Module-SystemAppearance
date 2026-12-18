/* SPDX-License-Identifier: Apache-2.0 */
#include "cube_theme_page.h"
static cube_theme_page catalogs[2];
enum { FONT_PAGE = 7, ICON_PAGE, FONT_DELETE, ICON_DELETE, APP_ICON, PAGES };
static const cube_surface_host *api;
static const cube_grid_host *grid_host;
static const cube_split_scene_host *scene;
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
  NOTICE,
  CONTROL,
  WIDGET,
  GLASS,
  STYLE,
  BUTTON_RADIUS,
  BUTTON_LIGHT,
  BUTTON_OPACITY,
  STATE_OPACITY,
  BUTTON_SAT,
  BUTTON_CONTRAST,
  BUTTON_RED,
  BUTTON_GREEN,
  BUTTON_BLUE,
  BUTTON_TINT,
  BUTTON_PERIOD,
  COUNT
};
static const uint16_t defaults[COUNT] = {
    0, 1, 12, 70, 100, 100, 100, 0,  0,   0, 0, 500, 7, 1,  1,
    1, 0, 0,  12, 31,  75,  38,  75, 100, 0, 0, 0,   0, 500};
static const uint16_t limits[COUNT] = {
    3, 1, 40, 200, 100, 200, 200, 255, 255, 255, 100, 5000, 8,   1,   1,
    1, 1, 2,  40,  200, 100, 100, 200, 200, 255, 255, 255,  100, 5000};
static uint16_t cfg[COUNT];
extern int32_t appearance_import(const uint8_t *, uint32_t, uint16_t *);
extern int32_t appearance_filter(uint8_t *, uint32_t, uint32_t,
                                 const uint16_t *, uint32_t);
static int32_t filter(uint8_t *pixels, uint32_t w, uint32_t h) {
  return appearance_filter(pixels, w, h, cfg, 0);
}
static int32_t button_filter(uint8_t *pixels, uint32_t w, uint32_t h) {
  const uint16_t params[12] = {1,
                               1,
                               cfg[BUTTON_RADIUS],
                               cfg[BUTTON_LIGHT],
                               cfg[BUTTON_OPACITY],
                               cfg[BUTTON_SAT],
                               cfg[BUTTON_CONTRAST],
                               cfg[BUTTON_RED],
                               cfg[BUTTON_GREEN],
                               cfg[BUTTON_BLUE],
                               cfg[BUTTON_TINT],
                               cfg[BUTTON_PERIOD]};
  return appearance_filter(pixels, w, h, params, 1);
}
static const char *const modes[] = {"官方(关闭模糊)", "实时模糊", "静态背景",
                                    "全透(非模糊)"};
static const char *const styles[] = {"官方", "模糊", "s541同款按钮"};
static const char *const zones[] = {"通知列表", "启动器", "控制中心",
                                    "控制中心按钮", "小部件", "启动器按钮"};
static const uint8_t fields[] = {NOTICE, LAUNCHER, CONTROL, GLASS, WIDGET, STYLE};
static const uint8_t params[] = {
    INTENSITY,       BRIGHTNESS,    OPACITY,      BUTTON_RADIUS, BUTTON_LIGHT,
    BUTTON_OPACITY,  STATE_OPACITY, SAT,          CONTRAST,      RED,
    GREEN,           BLUE,          TINT,         PERIOD,        BUTTON_SAT,
    BUTTON_CONTRAST, BUTTON_RED,    BUTTON_GREEN, BUTTON_BLUE,   BUTTON_TINT,
    BUTTON_PERIOD};
static const char *const labels[] = {
    "模糊强度",    "背景亮度",     "背景不透明度",     "模糊强度",
    "按钮亮度",    "玻璃不透明度", "状态底色不透明度", "饱和度",
    "对比度",      "染色红色",     "染色绿色",         "染色蓝色",
    "染色比例",    "背景采集间隔", "饱和度",           "对比度",
    "染色红色",    "染色绿色",     "染色蓝色",         "染色比例",
    "按钮采集间隔"};
static const char *const suffix[] = {
    " (0-40)",      "% (0-200)", "% (0-100)", " (0-40)",       "% (0-200)",
    "% (0-100)",    "% (0-100)", "% (0-200)", "% (0-200)",     " (0-255)",
    " (0-255)",     " (0-255)",  "% (0-100)", "ms (100-5000)", "% (0-200)",
    "% (0-200)",    " (0-255)",  " (0-255)",  " (0-255)",      "% (0-100)",
    "ms (100-5000)"};
#define PARAM_COUNT (sizeof params / sizeof *params)
_Static_assert(PARAM_COUNT == 21 && sizeof labels == sizeof suffix &&
                   sizeof labels / sizeof *labels == PARAM_COUNT,
               "parameter UI");
static int period_field(unsigned i) {
  return i == PERIOD || i == BUTTON_PERIOD;
}
extern int32_t appearance_import_glass(const uint8_t *, uint32_t, uint16_t *);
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
static int theme(unsigned op, unsigned kind, unsigned value) {
  const cube_theme_host *t = cube_theme(host);
  return t ? t->theme(host->owner, op, kind, value, NULL) : -95;
}
static const uint8_t restart_bits[] = {2, 1, 4};
static const char *title(uint32_t page) {
  static const char *const pages[] = {
      "系统美化", "应用列表设置", "模糊模式",  "模糊区域",
      "模糊参数", "控制按钮样式", "重启后设置", "更换字体", "更换图标",
      "删除字体", "删除图标包", "应用图标"};
  return page < PAGES ? pages[page] : NULL;
}
static int apply(void) {
  uint32_t mask = cfg[MODE] ? (cfg[LAUNCHER] | (cfg[CONTROL] << 1) |
                               (cfg[WIDGET] << 2) | (cfg[NOTICE] << 3))
                            : 0;
  uint32_t fx = cfg[STYLE] == 2 && cfg[GRID] != 8 ? 128 : 0;
  if (cfg[MODE] == 3 && mask)
    fx |= 64;
  if (cfg[GLASS] && (cfg[MODE] == 1 || cfg[MODE] == 2))
    fx |= 16;
  if (cfg[STYLE] == 1)
    fx |= 32;
  if (fx & 48)
    fx |= CUBE_SCENE_BUTTON_ATLAS;
  else if (!mask && cfg[MODE] == 2)
    fx |= CUBE_SCENE_KEEP_SNAPSHOT;
  return scene->scene_split(
      host->owner, mask | fx, cfg[MODE] == 1 ? cfg[PERIOD] : 0,
      mask && cfg[MODE] != 3 ? filter : NULL, (fx & 48) ? button_filter : NULL,
      cfg[STATE_OPACITY], (fx & 48) && cfg[MODE] != 2 ? cfg[BUTTON_PERIOD] : 0);
}
static void migrate(uint32_t owner, int bytes) {
  uint8_t b[6];
  // 0.4 already saved the selected grid in the thirteenth word.
  if (bytes != 26)
    cfg[GRID] = read_grid(owner);
  if (!grid_host->legacy_slot)
    return;
  if (grid_host->legacy_slot(owner, 3, b, 1) == 1 && b[0] == 1)
    cfg[STYLE] = 1;
  if (grid_host->legacy_slot(owner, 4, b, 6) == 6 && b[0] == 'S' &&
      b[1] == '5' && b[2] == '4' && b[3] == '1' && b[4] == 1 && b[5] < 3)
    cfg[STYLE] = 2;
  if (grid_host->legacy_slot(owner, 5, b, 1) == 1 && b[0] <= 15) {
    if (bytes == -2)
      cfg[LAUNCHER] = b[0] & 1;
    cfg[CONTROL] = (b[0] >> 1) & 1;
    cfg[WIDGET] = (b[0] >> 2) & 1;
    cfg[NOTICE] = (b[0] >> 3) & 1;
  }
  if (grid_host->legacy_slot(owner, 6, b, 1) == 1 && b[0] <= 1)
    cfg[GLASS] = b[0];
  if (bytes == -2 && grid_host->legacy_slot(owner, 7, b, 1) == 1 &&
      b[0] >= 1 && b[0] <= 3)
    cfg[MODE] = 1;
}
static int32_t activate(const cube_host_v1 *h) {
  if (!cube_dev(h) || !cube_theme(h) ||
      !h->open_page || !h->request_numeric || !h->read_input)
    return -71;
  const cube_surface_host *bridge = (const void *)h;
  scene = (const void *)h;
  grid_host = (const void *)h;
  if (!grid_host->grid || !scene->scene_split)
    return -95;
  api = bridge;
  uint8_t raw[sizeof cfg];
  int n = storage.read_config(h->owner, raw, sizeof raw);
  if (n != -2 && n != 5 && n != 24 && n != 26 && n != 44 && n != sizeof cfg)
    return -22;
  for (unsigned i = 0; i < COUNT; i++) {
    cfg[i] = (n >= 24 && i < (unsigned)n / 2)
                 ? raw[2 * i] | ((uint16_t)raw[2 * i + 1] << 8)
             : n == 5 && i < 5 ? raw[i]
                               : defaults[i];
    if (cfg[i] > limits[i] || (period_field(i) && cfg[i] < 100))
      return -22;
  }
  if (n == -2) {
    int len = cube_previous(h, raw, sizeof raw);
    if (len > 0) {
      appearance_import(raw, len, cfg + INTENSITY);
      appearance_import_glass(raw, len, cfg + BUTTON_RADIUS);
    }
  }
  if (n == 44)
    cfg[BUTTON_PERIOD] = cfg[PERIOD];
  if (n < 44)
    migrate(h->owner, n);
  host = h;
  int restart = theme(THEME_RESTORE, THEME_SETTINGS, 0);
  if (restart >= 0 && !(restart & 4)) {
    cfg[MODE] = 0;
    if (cfg[STYLE] == 1)
      cfg[STYLE] = 0;
  }
  if (apply()) {
    host = NULL;
    return -5;
  }
  if (set_grid(cfg[GRID])) {
    scene->scene_split(host->owner, 0, 0, NULL, NULL, 0, 0);
    host = NULL;
    return -16;
  }
  int rc = theme(THEME_ATTACH, THEME_SETTINGS, APP_ICON);
  if (rc) {
    set_grid(0);
    scene->scene_split(host->owner, 0, 0, NULL, NULL, 0, 0);
    host = NULL;
    return rc;
  }
  for (unsigned k = 0; k < 2; ++k) {
    catalogs[k].host = h;
    catalogs[k].api = cube_theme(h);
    catalogs[k].kind = THEME_FONT + k;
    catalogs[k].confirm_page = FONT_DELETE + k;
    catalogs[k].confirm = 0;
    catalogs[k].error = 0;
  }
  failed = 0;
  return 0;
}
static int32_t stop(void) {
  if (host && scene->scene_split(host->owner, 0, 0, NULL, NULL, 0, 0))
    return -16;
  if (host && set_grid(0)) {
    apply();
    return -16;
  }
  if (host && theme(THEME_DETACH, THEME_SETTINGS, 0)) {
    set_grid(cfg[GRID]);
    apply();
    return -16;
  }
  catalogs[0].host = catalogs[1].host = NULL;
  api = NULL;
  host = NULL;
  return 0;
}
static int32_t render_icon(const cube_ui_v1 *u) {
  if (!catalogs[1].host || cube_layout(u, catalogs[1].host->owner, 2, 2))
    return -22;
  static const char *const labels[] = {"原版", "动态", "暗色土豆", "暗色图标"};
  int selected = theme_call(&catalogs[1], THEME_APP_GET, 0);
  if (selected < 0)
    return selected;
  for (int i = 0; i < 4; i++)
    u->row(u->parent, labels[i], NULL, 40 + i,
           CUBE_ROW_RADIO | CUBE_ROW_AFTER(10) |
               (i == selected ? CUBE_ROW_CHECKED : 0));
  if (catalogs[1].error < 0)
    u->row(u->parent, "图标未更改", NULL, 0, CUBE_ROW_INFO);
  return 0;
}
static int32_t render(uint32_t p, const cube_ui_v1 *u) {
  if (p == APP_ICON)
    return render_icon(u);
  if (p >= FONT_PAGE && p <= ICON_DELETE) {
    unsigned k = (p - FONT_PAGE) & 1;
    return theme_render(&catalogs[k], p >= FONT_DELETE, u,
                        k ? "官方图标" : "官方字体");
  }
  if (!host || p >= 7 ||
      cube_layout(u, host->owner, p == 1 || p == 5 ? 11 : (p ? 3 : 0),
                  p == 5 ? 5 : 2))
    return -22;
  if (!p) {
    u->row(u->parent, "字体&图标", NULL, 0, CUBE_ROW_INFO | CUBE_ROW_HEADING);
    u->row(u->parent, "更换字体", NULL, FONT_PAGE, CUBE_ROW_LINK | CUBE_ROW_AFTER(6));
    u->row(u->parent, "更换图标", NULL, ICON_PAGE, CUBE_ROW_LINK | CUBE_ROW_AFTER(6));
    u->row(u->parent, "启动器设置", NULL, 0, CUBE_ROW_INFO | CUBE_ROW_HEADING);
    u->row(u->parent, "应用列表设置", NULL, 1, CUBE_ROW_LINK);
    u->row(u->parent, "控制按钮样式", NULL, 5, CUBE_ROW_LINK);
    u->row(u->parent, "背景模糊", NULL, 0, CUBE_ROW_INFO | CUBE_ROW_HEADING);
    u->row(u->parent, "模糊模式", NULL, 2, CUBE_ROW_LINK);
    u->row(u->parent, "模糊区域设置", NULL, 3, CUBE_ROW_LINK);
    u->row(u->parent, "模糊参数", NULL, 4, CUBE_ROW_LINK);
    if (cube_theme(host)) {
      u->row(u->parent, "其他", NULL, 0, CUBE_ROW_INFO | CUBE_ROW_HEADING);
      u->row(u->parent, "重启后设置", "设置重启后的操作", 6, CUBE_ROW_LINK);
    }
  } else if (p == 6) {
    static const char *const titles[] = {"恢复自定义图标", "恢复自定义字体",
                                         "恢复模糊设定"};
    int flags = theme(THEME_RESTORE, THEME_SETTINGS, 0);
    if (flags < 0)
      return flags;
    for (int i = 0; i < 3; i++)
      u->row(u->parent, titles[i], NULL, 91 + i,
             CUBE_ROW_SWITCH | CUBE_ROW_AFTER(8) |
                 (flags & restart_bits[i] ? CUBE_ROW_CHECKED : 0));
  } else if (p == 1) {
    for (int i = 0; i < 4; i++)
      u->row(u->parent, effects[i], NULL, 10 + i,
             CUBE_ROW_SWITCH | CUBE_ROW_AFTER(8) |
                 (cfg[GRID] & bits[i] ? CUBE_ROW_CHECKED : 0));
  } else if (p == 2 || p == 5) {
    unsigned selected = cfg[p == 2 ? MODE : STYLE];
    for (unsigned i = 0; i < (p == 2 ? 4u : 3u); i++)
      u->row(u->parent, p == 2 ? modes[i] : styles[i], NULL, 10 + i,
             CUBE_ROW_RADIO | CUBE_ROW_AFTER(10) |
                 (i == selected ? CUBE_ROW_CHECKED : 0));
  } else if (p == 3) {
    for (unsigned i = 0; i < sizeof fields; i++)
      u->row(u->parent, zones[i], NULL, 20 + i,
             CUBE_ROW_SWITCH | CUBE_ROW_AFTER(8) |
                 (cfg[fields[i]] == 1 ? CUBE_ROW_CHECKED : 0));
  } else {
    for (unsigned i = 0; i < PARAM_COUNT; i++) {
      if (i == 0 || i == 3 || i == 7 || i == 14)
        u->row(u->parent,
               i == 0   ? "背景模糊"
               : i == 3 ? "按钮模糊"
               : i == 7 ? "背景调色"
                        : "按钮调色",
               NULL, 0, CUBE_ROW_INFO | CUBE_ROW_HEADING);
      uint8_t text[24];
      unsigned n = cube_format_u32(text, cfg[params[i]]);
      const char *end = suffix[i];
      do {
        text[n++] = *end;
      } while (*end++);
      u->row(u->parent, labels[i], (const char *)text, 30 + i,
             CUBE_ROW_LINK | CUBE_ROW_AFTER(6));
    }
    u->row(u->parent, "恢复背景默认参数", NULL, 53, CUBE_ROW_LINK);
    u->row(u->parent, "恢复按钮默认参数", NULL, 54, CUBE_ROW_LINK);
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
  if (p == APP_ICON) {
    if (action < 40 || action > 43)
      return -22;
    catalogs[1].error = theme_call(&catalogs[1], THEME_APP_SET, action - 40);
    host->redraw(host->owner);
    return 0;
  }
  if (p >= FONT_PAGE && p <= ICON_DELETE)
    return theme_event(&catalogs[(p - FONT_PAGE) & 1], p >= FONT_DELETE, action);
  if (p == 6 && action >= 91 && action <= 93) {
    int flags = theme(THEME_RESTORE, THEME_SETTINGS, 0);
    failed = flags < 0 || theme(THEME_SAVE_RESTORE, THEME_SETTINGS,
                                flags ^ restart_bits[action - 91]) != 0;
    host->redraw(host->owner);
    return 0;
  }
  if (!p && action >= 1 && action <= ICON_PAGE)
    return host->open_page(host->owner, action);
  uint16_t old[COUNT];
  uint8_t text[16];
  for (int j = 0; j < COUNT; j++)
    old[j] = cfg[j];
  if (p == 1 && action >= 10 && action <= 13) {
    uint16_t bit = bits[action - 10];
    cfg[GRID] = bit == 8 ? (cfg[GRID] == 8 ? 0 : 8) : ((cfg[GRID] & 7) ^ bit);
  } else if (p == 5 && action >= 10 && action <= 12) {
    cfg[STYLE] = action - 10;
    if (cfg[STYLE] == 2 && cfg[GRID] == 8)
      cfg[GRID] = 0;
  } else if (p == 2 && action >= 10 && action <= 13)
    cfg[MODE] = action - 10;
  else if (p == 3 && action >= 20 && action < 20 + sizeof fields) {
    unsigned field = fields[action - 20];
    cfg[field] = cfg[field] != 1;
  }
  else if (p == 4 && action >= 30 && action < 30 + PARAM_COUNT) {
    unsigned n = cube_format_u32(text, cfg[params[action - 30]]);
    return host->request_numeric(host->owner, text, n, action + 40);
  } else if (p == 4 && action >= 70 && action < 70 + PARAM_COUNT) {
    unsigned i = params[action - 70];
    uint32_t state = 0, value = 0;
    int n = host->read_input(host->owner, text, sizeof text, &state);
    if (state == CUBE_INPUT_CANCELLED)
      return 0;
    if (state != CUBE_INPUT_ACCEPTED || n < 1 || n > 4 ||
        cube_input_u32(text, n, period_field(i) ? 100 : 0, limits[i], &value))
      failed = 1;
    else
      cfg[i] = value;
  } else if (p == 4 && action >= 53 && action <= 55) {
    for (unsigned j = 0; j < PARAM_COUNT; j++) {
      int button = params[j] >= BUTTON_RADIUS;
      if (action == 55 || button == (action == 54))
        cfg[params[j]] = defaults[params[j]];
    }
  } else
    return -22;
  if (!failed) {
    int changed = old[GRID] != cfg[GRID];
    int rc = changed ? set_grid(cfg[GRID]) : 0;
    int repaint = p != 1 || cfg[STYLE] == 2;
    int applied = !rc && (!repaint || !apply());
    if (!applied ||
        storage.write_config(host->owner, (const uint8_t *)cfg, sizeof cfg)) {
      for (int j = 0; j < COUNT; j++)
        cfg[j] = old[j];
      if (!rc && changed)
        set_grid(cfg[GRID]);
      if (applied && repaint)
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
                                    PAGES,
                                    activate,
                                    stop,
                                    title,
                                    render,
                                    event};
