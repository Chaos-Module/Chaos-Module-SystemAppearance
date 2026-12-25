/* SPDX-License-Identifier: Apache-2.0 */
/* 系统美化 — Cube 插件主入口。
 * 页面布局：
 *   0 系统美化（主菜单）  1 应用列表设置  2 模糊模式
 *   3 模糊区域           4 模糊参数      5 控制按钮样式
 *   6 重启后设置  7–11 字体、图标、删除确认和应用图标
 */
#include "catalog.h"
#if CHAOS_DISPLAY_WIDTH == 432
#include "cube_grid_planes.h"
#endif

static const cube_surface_host      *api;
static const cube_grid_host         *grid_host;
static const cube_split_scene_host  *scene;
#define storage (api->base.base.input.terminal.settings)

/* ── 配置字段索引 ─────────────────────────────────────────────── */
enum {
  MODE,           /* 0  模糊档位: 0关闭 1实时 2静态 3全透 */
  LAUNCHER,       /* 1  启动器区域开关 */
  INTENSITY,      /* 2  背景模糊强度  (0-40) */
  BRIGHTNESS,     /* 3  背景亮度      (0-200) */
  OPACITY,        /* 4  背景不透明度  (0-100) */
  SAT,            /* 5  背景饱和度    (0-200) */
  CONTRAST,       /* 6  背景对比度    (0-200) */
  RED,            /* 7  背景染色 R    (0-255) */
  GREEN,          /* 8  背景染色 G    (0-255) */
  BLUE,           /* 9  背景染色 B    (0-255) */
  TINT,           /* 10 背景染色比例  (0-100) */
  PERIOD,         /* 11 背景采集间隔  (100-5000 ms) */
  GRID,           /* 12 启动器布局    (0-10) */
  NOTICE,         /* 13 通知区域开关 */
  CONTROL,        /* 14 控制中心区域开关 */
  WIDGET,         /* 15 小部件区域开关 */
  GLASS,          /* 16 控制中心按钮玻璃开关 */
  STYLE,          /* 17 控制按钮样式: 0官方 1模糊 2三键控制条 */
  BUTTON_RADIUS,  /* 18 按钮模糊强度  (0-40) */
  BUTTON_LIGHT,   /* 19 按钮亮度      (0-200) */
  BUTTON_OPACITY, /* 20 玻璃不透明度  (0-100) */
  STATE_OPACITY,  /* 21 状态底色不透明度 (0-100) */
  BUTTON_SAT,     /* 22 按钮饱和度    (0-200) */
  BUTTON_CONTRAST,/* 23 按钮对比度    (0-200) */
  BUTTON_RED,     /* 24 按钮染色 R    (0-255) */
  BUTTON_GREEN,   /* 25 按钮染色 G    (0-255) */
  BUTTON_BLUE,    /* 26 按钮染色 B    (0-255) */
  BUTTON_TINT,    /* 27 按钮染色比例  (0-100) */
  BUTTON_PERIOD,  /* 28 按钮采集间隔  (100-5000 ms) */
  LAST_GRID,      /* 29  蜂窝视图切换前的 RW6 选项 */
  COUNT
};

enum { GRID_CLOUD = 8, GRID_VERTICAL = 9, GRID_DYNAMIC = 10 };
static int honeycomb(uint16_t grid) {
  return grid == GRID_CLOUD || grid == GRID_VERTICAL || grid == GRID_DYNAMIC;
}

static const uint16_t defaults[COUNT] = {
    0, 1, 12, 70, 100, 100, 100, 0,  0,   0,  0, 500, 7, 1, 1,
    1, 0, 0,  12, 31,  75,  38,  75, 100, 0,  0, 0,   0, 500, 7};
/* STYLE: 0=官方 1=模糊 2=s541同款按钮（bit7→Core controls::selector） */
static const uint16_t limits[COUNT] = {
    3, 1, 40, 200, 100, 200, 200, 255, 255, 255, 100, 5000, GRID_DYNAMIC, 1, 1,
    1, 1, 2,  40,  200, 100, 100, 200, 200, 255, 255, 255,  100, 5000, 7};
static uint16_t cfg[COUNT];

/* ── 外部 Rust 滤镜 ──────────────────────────────────────────── */
extern int32_t appearance_import(const uint8_t *, uint32_t, uint16_t *);
extern int32_t appearance_filter(uint8_t *, uint32_t, uint32_t,
                                 const uint16_t *);
extern int32_t appearance_buttons(uint8_t *, uint32_t, uint32_t,
                                  const uint16_t *);
extern int32_t appearance_import_glass(const uint8_t *, uint32_t, uint16_t *);
extern void    appearance_curves(uint32_t, float *);
extern uint32_t appearance_camera(uint32_t, uint32_t, int32_t, int32_t,
                                  cube_grid_frame *);

extern uint32_t appearance_dynamic_camera(uint32_t, uint32_t, int32_t, int32_t,
                                          cube_grid_frame *);
extern uint32_t appearance_vertical_camera(uint32_t, uint32_t, int32_t, int32_t,
                                           cube_grid_frame *);

static int32_t filter(uint8_t *pixels, uint32_t w, uint32_t h) {
  return appearance_filter(pixels, w, h, cfg);
}
static int32_t button_filter(uint8_t *pixels, uint32_t w, uint32_t h) {
  const uint16_t params[12] = {
      1, 1,
      cfg[BUTTON_RADIUS], cfg[BUTTON_LIGHT],  cfg[BUTTON_OPACITY],
      cfg[BUTTON_SAT],    cfg[BUTTON_CONTRAST],
      cfg[BUTTON_RED],    cfg[BUTTON_GREEN],   cfg[BUTTON_BLUE],
      cfg[BUTTON_TINT],   cfg[BUTTON_PERIOD]};
  return appearance_buttons(pixels, w, h, params);
}

/* ── 界面字符串 ───────────────────────────────────────────────── */
/* 模糊模式：与旧版 Chaos 命名对齐，去掉"V3"版本号后缀 */
static const char *const modes[] = {
    "官方(关闭模糊)", "实时模糊", "静态背景", "全透(非模糊)"};
/* 控制按钮样式：0=官方 1=模糊(bit5) 2=s541同款按钮(bit7) */
static const char *const styles[] = {"官方", "模糊", "s541同款按钮"};
static const char *const zones[] = {
    "通知列表", "启动器", "控制中心", "控制中心按钮", "小部件", "启动器按钮"};
static const uint8_t zone_fields[] = {NOTICE, LAUNCHER, CONTROL, GLASS, WIDGET, STYLE};
enum { ZONES = sizeof(zones) / sizeof(*zones) };
_Static_assert(ZONES == sizeof(zone_fields) / sizeof(*zone_fields), "zone map");

/* The sixth switch and the style radio group share one persisted value.
 * Selecting either custom control needs the stock layout button anchor. */
static void select_style(uint16_t style) {
  cfg[STYLE] = style;
  if (style && honeycomb(cfg[GRID]))
    cfg[GRID] = cfg[LAST_GRID];
}

/* 应用列表效果选项（启动器布局） */
static const struct {
  const char *name;
  uint8_t action, value;
} effects[] = {
    {"蜂窝视图", 10, GRID_CLOUD}, {"OS26蜂窝", 14, GRID_VERTICAL},
    {"OS27蜂窝", 15, GRID_DYNAMIC},
#if CHAOS_DISPLAY_WIDTH == 432
    {"边缘缩放", 11, 1}, {"动态排距", 12, 2}, {"边缘内缩", 13, 4},
#else
    {"缩放同RW6", 11, 1}, {"排距同RW6", 12, 2}, {"内缩同RW6", 13, 4},
#endif
};
enum { EFFECTS = sizeof effects / sizeof *effects };

static int toggle_grid(uint32_t action) {
  for (unsigned i = 0; i < EFFECTS; i++) {
    if (effects[i].action != action) continue;
    uint16_t value = effects[i].value;
    uint16_t grid = cfg[GRID];
    if (honeycomb(value)) {
      if (!honeycomb(grid)) cfg[LAST_GRID] = grid;
      cfg[GRID] = grid != value ? value : (value == GRID_CLOUD ? 0 : cfg[LAST_GRID]);
    } else {
      cfg[GRID] = honeycomb(grid) ? value : (grid ^ value);
    }
    return 0;
  }
  return -22;
}

/* Both modes edit this one list. Field IDs are independent of row order. */
typedef struct {
  uint8_t field;
  const char *name;
} parameter;
static const parameter params[] = {
    {INTENSITY, "模糊强度"}, {BRIGHTNESS, "背景亮度"}, {OPACITY, "背景不透明度"},
    {SAT, "背景饱和度"}, {CONTRAST, "背景对比度"}, {TINT, "背景染色比例"},
    {RED, "背景染色 R"}, {GREEN, "背景染色 G"}, {BLUE, "背景染色 B"},
    {PERIOD, "背景采集间隔"},
    {BUTTON_RADIUS, "模糊强度"}, {BUTTON_LIGHT, "按钮亮度"},
    {BUTTON_OPACITY, "玻璃不透明度"}, {STATE_OPACITY, "状态底色不透明度"},
    {BUTTON_SAT, "按钮饱和度"}, {BUTTON_CONTRAST, "按钮对比度"},
    {BUTTON_TINT, "按钮染色比例"}, {BUTTON_RED, "按钮染色 R"},
    {BUTTON_GREEN, "按钮染色 G"}, {BUTTON_BLUE, "按钮染色 B"},
    {BUTTON_PERIOD, "按钮采集间隔"}};
enum { BUTTON_FIRST = 10, PARAMS = sizeof(params) / sizeof(*params) };
_Static_assert(PARAMS == 21, "BVP3 parameter count");

/* 重启后设置各位含义：icons=bit1 fonts=bit2 blur=bit4（THEME_SETTINGS 位图） */
static const uint8_t restart_bits[] = {2, 1, 4};

static const cube_host_v1 *host;
static int failed;

/* ── 工具函数 ─────────────────────────────────────────────────── */
static int theme(unsigned op, unsigned kind, unsigned value) {
  const cube_theme_host *t = cube_theme(host);
  return t ? t->theme(host->owner, op, kind, value, NULL) : -95;
}

static int period_field(unsigned i) {
  return i == PERIOD || i == BUTTON_PERIOD;
}

static const char *title(uint32_t page) {
  static const char *const pages[] = {
      "系统美化", "应用列表设置", "模糊模式",  "模糊区域",
      "模糊参数", "控制按钮样式", "重启后设置", "更换字体", "更换图标",
      "删除字体", "删除图标包", "应用图标"};
  return page < PAGE_COUNT ? pages[page] : NULL;
}

/* ── 启动器布局 ───────────────────────────────────────────────── */
static uint16_t read_grid(uint32_t owner) {
  uint8_t raw[5];
  if (!grid_host->legacy_slot)
    return 7;
  if (grid_host->legacy_slot(owner, 2, raw, 5) == 5 && raw[0] == 'H' &&
      raw[1] == 'C' && raw[2] == 'B' && raw[3] == '1' && raw[4] == 1)
    return GRID_CLOUD;
  if (grid_host->legacy_slot(owner, 1, raw, 1) == 1 && raw[0] <= 7)
    return raw[0];
  return 7;
}
static int release_grid(void) {
  return grid_host->grid(host->owner, NULL, NULL);
}
static int set_grid(uint16_t mask) {
  if (mask == GRID_DYNAMIC)
    return grid_host->grid(host->owner, NULL, appearance_dynamic_camera);
  if (mask == GRID_VERTICAL)
    return grid_host->grid(host->owner, NULL, appearance_vertical_camera);
  if (mask == GRID_CLOUD)
    return grid_host->grid(host->owner, NULL, appearance_camera);
#if CHAOS_DISPLAY_WIDTH == 432
  /* All three effects already match the stock four-column watch. */
  if (mask == 7)
    return release_grid();
  const cube_grid_planes_host *wide = cube_grid_planes(host);
  if (!wide)
    return -95;
  float planes[3 * 7 * 4 * 2];
  appearance_curves(mask, planes);
  return wide->grid_planes(host->owner, 4, sizeof planes / sizeof *planes, planes);
#else
  if (!mask)
    return release_grid();
  float curves[126];
  appearance_curves(mask, curves);
  return grid_host->grid(host->owner, curves, NULL);
#endif
}

/* The selector uses the published launcher background. It must never
 * request the mutually exclusive native layout-button texture. */
static int apply(void) {
  uint32_t mode = cfg[MODE];
  uint32_t mask = mode ? cfg[LAUNCHER] | cfg[CONTROL] << 1 |
                         cfg[WIDGET] << 2 | cfg[NOTICE] << 3 : 0;
  uint32_t flags = mask;
  if (mode == 3 && mask)
    flags |= 64;
  if (cfg[GLASS] && (mode == 1 || mode == 2))
    flags |= 16;
  if (!honeycomb(cfg[GRID])) {
    if (cfg[STYLE] == 1)
      flags |= 32;
    if (cfg[STYLE] == 2)
      flags |= 128;
  }
  int background = mask && mode != 3;
  int glass = flags & 48;
  if (glass) flags |= CUBE_SCENE_BUTTON_ATLAS;
  if (mode == 2 && !background && !glass)
    flags |= CUBE_SCENE_KEEP_SNAPSHOT;
  return scene->scene_split(host->owner, flags,
      background && mode == 1 ? cfg[PERIOD] : 0,
      background ? filter : NULL, glass ? button_filter : NULL,
      cfg[STATE_OPACITY], glass && mode != 2 ? cfg[BUTTON_PERIOD] : 0);
}

/* ── 旧版配置迁移：恢复 s541 slot 读取 ──────────────────────── */
static void migrate(uint32_t owner, int bytes) {
  uint8_t b[6];
  if (bytes != 26)
    cfg[GRID] = read_grid(owner);
  if (!grid_host->legacy_slot)
    return;
  /* slot 3: 旧版"模糊按钮"开关 → style=1 */
  if (grid_host->legacy_slot(owner, 3, b, 1) == 1 && b[0] == 1)
    cfg[STYLE] = 1;
  /* slot 4: 旧版 s541 配置（S541 header + enabled + mode） */
  if (grid_host->legacy_slot(owner, 4, b, 6) == 6 && b[0] == 'S' &&
      b[1] == '5' && b[2] == '4' && b[3] == '1' && b[4] == 1 && b[5] < 3)
    cfg[STYLE] = 2;
  /* slot 5: 旧版区域位图 */
  uint8_t z[1];
  if (grid_host->legacy_slot(owner, 5, z, 1) == 1 && z[0] <= 15) {
    if (bytes == -2) cfg[LAUNCHER] = z[0] & 1;
    cfg[CONTROL] = (z[0] >> 1) & 1;
    cfg[WIDGET]  = (z[0] >> 2) & 1;
    cfg[NOTICE]  = (z[0] >> 3) & 1;
  }
  /* slot 6: 旧版玻璃开关 */
  if (grid_host->legacy_slot(owner, 6, b, 1) == 1 && b[0] <= 1)
    cfg[GLASS] = b[0];
}

/* ── 激活 ──────────────────────────────────────────────────────── */
static int32_t activate(const cube_host_v1 *h) {
  if (!cube_dev(h) || !cube_theme(h) ||
      !h->open_page || !h->redraw || !h->request_numeric || !h->read_input)
    return -71;
  const cube_surface_host *bridge = (const void *)h;
  scene     = (const void *)h;
  grid_host = (const void *)h;
  if (!grid_host->grid || !scene->scene_split)
    return -95;
#if CHAOS_DISPLAY_WIDTH == 432
  if (!cube_grid_planes(h))
    return -95;
#endif
  api = bridge;

  uint8_t raw[sizeof cfg];
  int n = storage.read_config(h->owner, raw, sizeof raw);
  if (n != -2 && n != 5 && n != 24 && n != 26 && n != 44 && n != 58 && n != (int)sizeof cfg)
    return -22;
  for (unsigned i = 0; i < COUNT; i++) {
    cfg[i] = (n >= 24 && i < (unsigned)n / 2)
                 ? (uint16_t)(raw[2 * i] | ((uint16_t)raw[2 * i + 1] << 8))
             : (n == 5 && i < 5) ? raw[i]
                                 : defaults[i];
    if (cfg[i] > limits[i] || (period_field(i) && cfg[i] < 100))
      return -22;
  }

  if (n == -2) {
    int len = cube_previous(h, raw, sizeof raw);
    if (len > 0) {
      appearance_import(raw, (uint32_t)len, cfg + INTENSITY);
      appearance_import_glass(raw, (uint32_t)len, cfg + BUTTON_RADIUS);
    }
  }
  if (n == 44)
    cfg[BUTTON_PERIOD] = cfg[PERIOD];
  if (n < 44)
    migrate(h->owner, n);

  if (n < 60) {
    if (cfg[GRID] >= GRID_VERTICAL) return -22;
    if (!honeycomb(cfg[GRID]))
      cfg[LAST_GRID] = cfg[GRID];
    else if (grid_host->legacy_slot && grid_host->legacy_slot(h->owner, 1, raw, 1) == 1 && raw[0] < 8)
      cfg[LAST_GRID] = raw[0];
  }
  if (n == -2 && grid_host->legacy_slot &&
      grid_host->legacy_slot(h->owner, 7, raw, 1) == 1 && raw[0] >= 1 && raw[0] <= 3)
    cfg[MODE] = 1;
  host = h;
  int restart = theme(THEME_RESTORE, THEME_SETTINGS, 0);
  if (restart >= 0 && !(restart & 4)) {
    cfg[MODE] = 0;
    if (cfg[STYLE] == 1)
      cfg[STYLE] = 0;
  }
  if (apply()) { host = NULL; return -5; }
  if (set_grid(cfg[GRID])) {
    scene->scene_split(host->owner, 0, 0, NULL, NULL, 0, 0);
    host = NULL;
    return -16;
  }
  int rc = attach_catalogs(h);
  if (rc) {
    release_grid();
    scene->scene_split(h->owner, 0, 0, NULL, NULL, 0, 0);
    host = NULL;
    return rc;
  }
  failed = 0;
  return 0;
}

/* ── 停止 ──────────────────────────────────────────────────────── */
static int32_t stop(void) {
  if (host && scene->scene_split(host->owner, 0, 0, NULL, NULL, 0, 0))
    return -16;
  if (host && release_grid()) {
    apply();
    return -16;
  }
  if (detach_catalogs()) {
    set_grid(cfg[GRID]);
    apply();
    return -16;
  }
  api = NULL;
  host = NULL;
  return 0;
}

/* ── 渲染 ──────────────────────────────────────────────────────── */
static int32_t render(uint32_t p, const cube_ui_v1 *u) {
  if (!host || !u || u->owner != host->owner || p >= PAGE_COUNT)
    return -22;
  if (p >= FONTS)
    return catalog_render(p, u);
  if (cube_layout(u, host->owner,
                  /* 应用列表/控制按钮用略宽标题偏移，其余居中 */
                  (p == 1 || p == 5) ? 11 : (p ? 3 : 0),
                  p == 5 ? 5 : 2))
    return -22;

  /* ── 页0: 系统美化主菜单 ─────────────────────────────────────── */
  if (p == 0) {
    u->row(u->parent, "字体&图标", NULL, 0, CUBE_ROW_INFO | CUBE_ROW_HEADING);
    u->row(u->parent, "更换字体", NULL, FONTS, CUBE_ROW_LINK | CUBE_ROW_AFTER(6));
    u->row(u->parent, "更换图标", NULL, ICONS, CUBE_ROW_LINK | CUBE_ROW_AFTER(6));
    u->row(u->parent, "启动器设置", NULL, 0, CUBE_ROW_INFO | CUBE_ROW_HEADING);
    u->row(u->parent, "应用列表设置", NULL, 1, CUBE_ROW_LINK);
    u->row(u->parent, "控制按钮样式", NULL, 5, CUBE_ROW_LINK);
    u->row(u->parent, "背景模糊", NULL, 0, CUBE_ROW_INFO | CUBE_ROW_HEADING);
    u->row(u->parent, "模糊模式",    NULL, 2, CUBE_ROW_LINK);
    u->row(u->parent, "模糊区域设置", NULL, 3, CUBE_ROW_LINK);
    u->row(u->parent, "模糊参数",    NULL, 4, CUBE_ROW_LINK);
    if (cube_theme(host)) {
      u->row(u->parent, "其他", NULL, 0, CUBE_ROW_INFO | CUBE_ROW_HEADING);
      u->row(u->parent, "重启后设置", "设置重启后的操作", 6, CUBE_ROW_LINK);
    }

  /* ── 页1: 应用列表设置 ──────────────────────────────────────── */
  } else if (p == 1) {
    for (unsigned i = 0; i < EFFECTS; i++) {
      uint16_t value = effects[i].value;
      int checked = honeycomb(value) ? cfg[GRID] == value
                                     : !honeycomb(cfg[GRID]) && (cfg[GRID] & value);
      u->row(u->parent, effects[i].name, NULL, effects[i].action,
             CUBE_ROW_SWITCH | CUBE_ROW_AFTER(8) | (checked ? CUBE_ROW_CHECKED : 0));
    }

  /* ── 页2: 模糊模式 ──────────────────────────────────────────── */
  } else if (p == 2) {
    unsigned sel = cfg[MODE];
    for (unsigned i = 0; i < 4; i++)
      u->row(u->parent, modes[i], NULL, 10 + i,
             CUBE_ROW_RADIO | CUBE_ROW_AFTER(10) | (i == sel ? CUBE_ROW_CHECKED : 0));

  /* ── 页3: 模糊区域 ──────────────────────────────────────────── */
  } else if (p == 3) {
    for (unsigned i = 0; i < ZONES; i++)
      u->row(u->parent, zones[i], NULL, 20 + i,
             CUBE_ROW_SWITCH | CUBE_ROW_AFTER(8) |
                 (cfg[zone_fields[i]] == 1 ? CUBE_ROW_CHECKED : 0));

  } else if (p == 4) {
    for (unsigned i = 0; i < PARAMS; i++) {
      if (i == 0 || i == BUTTON_FIRST)
        u->row(u->parent, i ? "按钮模糊" : "背景模糊", NULL, 0,
               CUBE_ROW_INFO | CUBE_ROW_HEADING);
      unsigned key = params[i].field;
      uint8_t text[32];
      unsigned n = cube_format_u32(text, cfg[key]);
      const char *suffix = period_field(key) ? " ms (100-5000)"
                           : limits[key] == 40 ? " (0-40)"
                           : limits[key] == 255 ? " (0-255)"
                           : limits[key] == 200 ? "% (0-200)" : "% (0-100)";
      do { text[n++] = *suffix; } while (*suffix++);
      u->row(u->parent, params[i].name, (const char *)text, 30 + i,
             CUBE_ROW_LINK | CUBE_ROW_AFTER(6));
      if (i + 1 == BUTTON_FIRST || i + 1 == PARAMS) {
        int buttons = i >= BUTTON_FIRST;
        u->row(u->parent, buttons ? "恢复按钮默认参数" : "恢复背景默认参数",
               NULL, 53 + buttons, CUBE_ROW_LINK | CUBE_ROW_AFTER(6));
      }
    }
    u->row(u->parent, "恢复默认参数", NULL, 55, CUBE_ROW_LINK);

  } else if (p == 5) {
    unsigned sel = cfg[STYLE];
    for (unsigned i = 0; i < 3; i++)
      u->row(u->parent, styles[i], NULL, 10 + i,
             CUBE_ROW_RADIO | CUBE_ROW_AFTER(10) | (i == sel ? CUBE_ROW_CHECKED : 0));

  /* ── 页6: 重启后设置 ─────────────────────────────────────────── */
  } else if (p == 6) {
    static const char *const rtitles[] = {
        "恢复自定义图标", "恢复自定义字体", "恢复模糊设定"};
    int flags = theme(THEME_RESTORE, THEME_SETTINGS, 0);
    if (flags < 0)
      return flags;
    for (int i = 0; i < 3; i++)
      u->row(u->parent, rtitles[i], NULL, 91 + i,
             CUBE_ROW_SWITCH | CUBE_ROW_AFTER(8) |
                 (flags & restart_bits[i] ? CUBE_ROW_CHECKED : 0));
  }

  if (failed)
    u->row(u->parent, "设置未更改", NULL, 0, CUBE_ROW_INFO);
  return 0;
}

/* ── 事件 ──────────────────────────────────────────────────────── */
static int32_t event(uint32_t p, uint32_t action) {
  if (!host) return -13;
  failed = 0;

  /* 字体/图标入口（主菜单 → theme 管理页） */
  if (p >= FONTS)
    return catalog_event(p, action);
  if (p == 0 && (action == FONTS || action == ICONS))
    return host->open_page(host->owner, action);
  /* 重启后设置开关 */
  if (p == 6 && action >= 91 && action <= 93) {
    int flags = theme(THEME_RESTORE, THEME_SETTINGS, 0);
    failed = flags < 0 ||
        theme(THEME_SAVE_RESTORE, THEME_SETTINGS,
              flags ^ restart_bits[action - 91]) != 0;
    host->redraw(host->owner);
    return 0;
  }
  /* 主菜单导航 */
  if (p == 0 && action >= 1 && action <= 6)
    return host->open_page(host->owner, action);

  uint16_t old[COUNT];
  uint8_t  text[16];
  for (int j = 0; j < COUNT; j++) old[j] = cfg[j];

  /* 页1: 应用列表（启动器布局） */
  if (p == 1) {
    if (toggle_grid(action)) return -22;

  /* 页2: 模糊模式 */
  } else if (p == 2 && action >= 10 && action <= 13) {
    cfg[MODE] = action - 10;

  /* 页3: 模糊区域开关 */
  } else if (p == 3 && action >= 20 && action < 20 + ZONES) {
    unsigned field = zone_fields[action - 20];
    if (field == STYLE)
      select_style(cfg[STYLE] != 1);
    else
      cfg[field] ^= 1;

  /* 页4: 模糊参数 — 点击参数行打开数字键盘 */
  } else if (p == 4 && action >= 30 && action < 30 + PARAMS) {
    unsigned n = cube_format_u32(text, cfg[params[action - 30].field]);
    return host->request_numeric(host->owner, text, n, action + 40);

  /* 页4: 模糊参数 — 接收输入（completion_action = action+40） */
  } else if (p == 4 && action >= 70 && action < 70 + PARAMS) {
    unsigned ki = params[action - 70].field;
    uint32_t state = 0, value = 0;
    int n = host->read_input(host->owner, text, sizeof text, &state);
    if (state == CUBE_INPUT_CANCELLED) return 0;
    if (state != CUBE_INPUT_ACCEPTED || n < 1 || n > 5 ||
        cube_input_u32(text, (uint32_t)n, period_field(ki) ? 100 : 0, limits[ki], &value))
      failed = 1;
    else
      cfg[ki] = (uint16_t)value;

  } else if (p == 4 && action >= 53 && action <= 55) {
    for (unsigned j = 0; j < PARAMS; j++) {
      if (action == 55 || (action == 54) == (j >= BUTTON_FIRST)) {
        unsigned key = params[j].field;
        cfg[key] = defaults[key];
      }
    }

  /* 页5: 控制按钮样式（0官方 / 1模糊 / 2=s541同款按钮） */
  } else if (p == 5 && action >= 10 && action <= 12) {
    select_style((uint16_t)(action - 10));

  } else {
    return -22;
  }

  if (!failed) {
    int changed  = old[GRID] != cfg[GRID];
    int rc       = changed ? set_grid(cfg[GRID]) : 0;
    int repaint = p != 1 || (honeycomb(old[GRID]) != honeycomb(cfg[GRID]) && cfg[STYLE]);
    int applied  = !rc && (!repaint || !apply());
    if (!applied ||
        storage.write_config(host->owner, (const uint8_t *)cfg, sizeof cfg)) {
      for (int j = 0; j < COUNT; j++) cfg[j] = old[j];
      if (!rc && changed) set_grid(cfg[GRID]);
      if (applied && repaint) apply();
      failed = 1;
    }
  }
  host->redraw(host->owner);
  return 0;
}

/* ── 插件描述符 ───────────────────────────────────────────────── */
const cube_plugin_v1 cube_plugin = {
    sizeof(cube_plugin_v1), CUBE_DESCRIPTOR_MAGIC, 1,
    "system_appearance", PAGE_COUNT,
    activate, stop, title, render, event};
