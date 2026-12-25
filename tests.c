/* SPDX-License-Identifier: Apache-2.0 */
#ifndef CHAOS_DISPLAY_WIDTH
#define CHAOS_DISPLAY_WIDTH 336
#define CHAOS_DISPLAY_HEIGHT 480
#endif
enum {
  SAMPLE_W = (CHAOS_DISPLAY_WIDTH + 3) / 4,
  SAMPLE_H = (CHAOS_DISPLAY_HEIGHT + 3) / 4,
  ATLAS_W = CHAOS_DISPLAY_WIDTH / 2,
  ATLAS_H = CHAOS_DISPLAY_HEIGHT / 2,
};
#include "src/main.c"
#include <assert.h>
#include <string.h>
static int denied;
static int fail_save;
static cube_background_filter attached;
static uint32_t interval, glass_interval;
static uint32_t areas;
static cube_background_filter glass_filter;
static int32_t bind(uint32_t owner, uint32_t mask, uint32_t ms,
                    cube_background_filter fn, cube_background_filter buttons,
                    uint32_t opacity, uint32_t glass_ms) {
  glass_interval = glass_ms;
  assert(opacity <= 100);
  assert(!!(mask & CUBE_SCENE_BUTTON_ATLAS) == !!buttons);
  areas = mask & ~CUBE_SCENE_BUTTON_ATLAS;
  glass_filter = buttons;
  assert(owner == 33);
  attached = fn;
  interval = ms;
  return 0;
}
static int32_t numeric(uint32_t o, const uint8_t *b, uint32_t n, uint32_t a) {
  assert(o == 33 && b && n && a == 70);
  return 0;
}
static int32_t read_value(uint32_t o, uint8_t *b, uint32_t n, uint32_t *state) {
  assert(o == 33 && n >= 2);
  *state = CUBE_INPUT_ACCEPTED;
  b[0] = '4';
  b[1] = '0';
  return 2;
}
static cube_grid_model live;
static int flags, legacy_enabled;
enum { STOCK = CHAOS_DISPLAY_WIDTH == 432 ? 7 : 0 };
#if CHAOS_DISPLAY_WIDTH == 432
static int32_t register_planes(uint32_t owner, uint32_t cols, uint32_t n, const float *p) {
  assert(owner == 33 && cols == 4 && n == 168 && p);
  if (denied)
    return -5;
  flags = (p[113] == 256.f ? 0 : 1) | (p[57] == -58.f ? 0 : 2) | (p[1] == 56.f ? 0 : 4);
  live = NULL;
  return 0;
}
#endif
static int32_t register_grid(uint32_t owner, const float *tables,
                             cube_grid_model model) {
  assert(owner == 33 && !(model && tables));
  if (denied)
    return -5;

  live = model;
  if (tables) {
    flags = (tables[85] == 256.0f ? 0 : 1) | (tables[43] == -46.0f ? 0 : 2) |
            (tables[1] == 54.f ? 0 : 4);
  } else
    flags = model == appearance_dynamic_camera ? 10 : model == appearance_vertical_camera ? 9 : model ? 8 : STOCK;
  if (model) assert(model(CUBE_GRID_RESET, 0, 1, 0, NULL) == (flags == 10 ? 3u : flags == 9 ? 2u : 1u));
  return 0;
}
static int32_t legacy(uint32_t o, uint32_t slot, uint8_t *v, uint32_t n) {
  assert(o == 33);
  if (!legacy_enabled)
    return -2;
  if ((slot == 3 || slot == 6) && n >= 1 && legacy_enabled == 4) {
    *v = 1;
    return 1;
  }
  if (slot == 7 && n >= 1 && legacy_enabled == 3) {
    *v = 3;
    return 1;
  }
  if (slot == 5 && n >= 1) {
    *v = 15;
    return 1;
  }
  if (slot == 1 && n >= 1) {
    *v = 3;
    return 1;
  }
  if (slot == 2 && n >= 5 && legacy_enabled == 2) {
    v[0] = 'H';
    v[1] = 'C';
    v[2] = 'B';
    v[3] = '1';
    v[4] = 1;
    return 5;
  }
  return -2;
}
static unsigned rows;
static uint32_t row(uint32_t parent, const char *name, const char *value,
                    uint32_t action, uint32_t style) {
  (void)parent;
  static const unsigned actions[] = {10, 14, 15, 11, 12, 13};
  assert(rows < 6 && action == actions[rows] && name && !value);
  if (rows == 1) assert(!strcmp(name, "OS26蜂窝"));
  if (rows == 2) assert(!strcmp(name, "OS27蜂窝"));
  int checked = rows < 3 ? flags == 8 + (int)rows : flags < 8 && (flags & (1 << (rows - 3)));
  assert(style == (CUBE_ROW_SWITCH | CUBE_ROW_AFTER(8) |
                   (checked ? CUBE_ROW_CHECKED : 0)));
  rows++;
  return 1;
}
static int32_t layout(uint32_t owner, int32_t x, uint32_t top) {
  assert(owner == 33 && x == 11 && top == 2);
  return 0;
}
static void check_rows(void) {
  cube_preference_ui_v1 ui = {0};
  cube_ui_v1 *u = (void *)&ui;
  u->size = sizeof ui;
  u->abi = 1;
  u->owner = 33;
  u->row = row;
  ((cube_page_layout_ui_v1 *)(void *)u)->configure_page = layout;
  rows = 0;
  assert(!render(1, u) && rows == 6);
}
static void redraw(uint32_t owner) { assert(owner == 33); }
static unsigned opened;
static int32_t open_page(uint32_t owner, uint32_t p) {
  assert(owner == 33 && (p == 1 || p == FONTS || p == ICONS));
  opened = p;
  return 0;
}
static int saved_size = -2;
static uint16_t saved[COUNT];
static int32_t load(uint32_t o, uint8_t *b, uint32_t n) {
  assert(o == 33 && n >= sizeof saved);
  for (int i = 0; i < saved_size; i++)
    b[i] = ((const uint8_t *)saved)[i];
  return saved_size;
}
static int32_t save(uint32_t o, const uint8_t *b, uint32_t n) {
  assert(o == 33 && n == sizeof saved);
  if (fail_save)
    return -13;
  for (unsigned i = 0; i < n; i++)
    ((uint8_t *)saved)[i] = b[i];
  return 0;
}
static unsigned restart = 7;
static int32_t theme_stub(uint32_t owner, uint32_t op, uint32_t kind,
                          uint32_t value, cube_theme_list *list) {
  assert(owner == 33 && !list);
  if (op == THEME_ATTACH || op == THEME_DETACH) {
    assert(kind == THEME_SETTINGS && value == (op == THEME_ATTACH ? APP_ICON : 0));
    return 0;
  }
  assert(kind == THEME_SETTINGS);
  if (op == THEME_RESTORE)
    return restart;
  assert(op == THEME_SAVE_RESTORE);
  restart = value;
  return 0;
}
int main(void) {
#if CHAOS_DISPLAY_WIDTH == 432
  cube_grid_planes_host wide = {0};
#define extended wide.prefix.prefix.prefix.prefix.prefix.base.base
#else
  cube_theme_host extended = {0};
#endif
#define split extended.base
#define model split.base.base
#define service model.base.base.base
  cube_settings_host_v1 *s =
      &service.overlay.surface.base.base.input.terminal.settings;
  cube_host_v1 *h = &s->display.calendar.host;
  h->size = sizeof(service.overlay);
  h->request_numeric = numeric;
  h->read_input = read_value;
  h->abi = 1;
  h->owner = 33;
  h->open_page = open_page;
  h->redraw = redraw;
  s->read_config = load;
  s->write_config = save;
  assert(activate(h) < 0);
  h->size = sizeof(model);
  assert(activate(h) < 0);
  model.base.grid = register_grid;
  model.base.legacy_slot = legacy;
  assert(activate(h) < 0);
  h->size = sizeof(split);
  split.scene_split = bind;
  assert(activate(h) < 0 && !flags);
  extended.theme = theme_stub;
  h->size = sizeof extended;
#if CHAOS_DISPLAY_WIDTH == 432
  assert(activate(h) < 0);
  h->size = sizeof wide;
  assert(activate(h) < 0);
  wide.grid_planes = register_planes;
#endif
  assert(!activate(h) && !event(0, 1));
  assert(flags == 7 && !live);
  check_rows();
  assert(!event(1, 10) && live && flags == 8);
  check_rows();
  cube_grid_frame f = {0};
  live(CUBE_GRID_FRAME, 0, 0, 0, &f);
  assert(f.visible && f.x == CHAOS_DISPLAY_WIDTH / 2 && f.y == CHAOS_DISPLAY_HEIGHT / 2);
  live(CUBE_GRID_PRESS, 0, f.x, f.y, NULL);
  assert(live(CUBE_GRID_DRAG, 50, 45, 30, NULL));
  live(CUBE_GRID_RELEASE, 0, 0, 0, NULL);
  assert(!live(CUBE_GRID_CLICKABLE, 0, 0, 0, NULL));
  assert(!event(1, 10) && !live && !flags);
  assert(!event(1, 10) && live);
  for (int i = 0; i < 3; i++) {
    assert(!event(1, 11 + i) && !live && flags == ((2 << i) - 1));
    check_rows();
  }
  fail_save = 1;
  assert(!event(1, 10) && failed && flags == 7 && cfg[GRID] == 7);
  fail_save = 0;
  denied = 1;
  assert(!event(1, 12) && failed && flags == 7 && cfg[GRID] == 7);
  denied = 0;
  assert(event(1, 16) < 0);
  assert(!event(1, 15) && live && flags == 10 && saved[LAST_GRID] == 7);
  check_rows();
  for (int i=0;i<39;i++) assert(live(CUBE_GRID_IDENTITY, i, 100+i, 39, NULL));
  assert(live(CUBE_GRID_PRESENT,39,0,0,&f) && f.visible);
  assert(live(CUBE_GRID_FOREGROUND,117,0,0,NULL));
  assert(live(CUBE_GRID_FRAME,17,39,0,&f) && f.visible && f.x == CHAOS_DISPLAY_WIDTH/2 && f.y == CHAOS_DISPLAY_HEIGHT/2);
  assert(live(CUBE_GRID_RESET,0,0,0,NULL)==2);
  assert(live(CUBE_GRID_FRAME,8,39,0,&f) && f.visible);
  assert(!event(1, 15) && flags == 7);
  assert(!event(1, 14) && flags == 9 && saved[GRID] == 9 && saved[LAST_GRID] == 7);
  check_rows();
  assert(live(CUBE_GRID_FRAME, 0, 0, 0, &f) && f.visible);
  assert(live(CUBE_GRID_FRAME, 7, 8, 0, &f) && f.x == CHAOS_DISPLAY_WIDTH / 2);
  assert(!live(CUBE_GRID_FRAME, 7, 7, 0, &f));
  assert(!live(CUBE_GRID_FRAME, 0, 129, 0, &f));
  assert(!live(CUBE_GRID_FRAME, 128, 0, 0, &f));
  live(CUBE_GRID_PRESS, 0, f.x, f.y, NULL);
  assert(live(CUBE_GRID_CLICKABLE, 0, 0, 0, NULL));
  assert(live(CUBE_GRID_DRAG, 8, 60, 0, NULL));
  assert(!live(CUBE_GRID_CLICKABLE, 0, 0, 0, NULL));
  assert(live(CUBE_GRID_CANCEL, 0, 0, 0, NULL) == 2);
  assert(!live(CUBE_GRID_MOVING, 0, 0, 0, NULL));
  cube_grid_frame start = {90, 90, 30, 1};
  live(CUBE_GRID_RETURN_FROM, 0, 0, 0, &start);
  live(CUBE_GRID_RETURN_BEGIN, 5, 8, 0, NULL);
  assert(live(CUBE_GRID_FRAME, 0, 8, 0, &f) && f.x == 90 && f.y == 90);
  assert(live(CUBE_GRID_RETURN_TICK, 245, 0, 0, NULL));
  assert(!live(CUBE_GRID_RETURN_ACTIVE, 0, 0, 0, NULL));
  assert(live(CUBE_GRID_FRAME, 0, 8, 0, &f) && f.y != 90);
  fail_save = 1;
  assert(!event(1, 10) && failed && flags == 9 && cfg[GRID] == 9);
  fail_save = 0;
  assert(!event(1, 10) && flags == 8 && saved[LAST_GRID] == 7);
  check_rows();
  assert(!event(1, 14) && flags == 9);
  assert(!event(1, 14) && flags == 7 && !live);
  assert(!event(1, 14) && !event(1, 12) && flags == 2);
  assert(!event(1, 11) && !event(1, 13) && flags == 7);
  assert(!event(2, 11) && attached && interval == 500);
  static uint8_t pixels[SAMPLE_W * SAMPLE_H * 4];
  assert(attached(pixels, SAMPLE_W, SAMPLE_H + 1) < 0);
  pixels[0] = 255;
  assert(!attached(pixels, SAMPLE_W, SAMPLE_H));
  assert(pixels[0] > 0 && pixels[0] < 255 && pixels[4] > 0 && !pixels[1] &&
         pixels[3] == 255);
  assert(!event(4, 30) && !event(4, 70) && cfg[INTENSITY] == 40);
  assert(!event(4, 55) && cfg[INTENSITY] == defaults[INTENSITY]);
  assert(areas == 15 && !glass_filter && !cfg[GLASS] && !cfg[STYLE]);
  assert(!event(3, 23) && areas == 31 && glass_filter);
  assert(!event(3, 25) && cfg[STYLE] == 1 && areas == 63);
  assert(!event(5, 12) && cfg[STYLE] == 2 && areas == (128 | 31));
  assert(!event(1, 14) && flags == 9 && areas == 31);
  assert(!event(1, 14) && flags == 7 && areas == (128 | 31));
  assert(!event(1, 14) && flags == 9 && areas == 31);
  assert(!event(3, 25) && flags == 7 && cfg[STYLE] == 1 && areas == 63);
  assert(!event(3, 25) && !cfg[STYLE] && areas == 31);
  assert(event(3, 26) < 0 && areas == 31);
  assert(!event(1, 10) && live && flags == 8);
  fail_save = 1;
  assert(!event(3, 25) && failed && live && !cfg[STYLE] && flags == 8);
  fail_save = 0;
  assert(!event(3, 25) && !live && flags == 7 && areas == 63);
  assert(!event(5, 10) && !cfg[STYLE] && areas == 31);
  assert(!event(3, 20) && areas == 23 && glass_filter);
  cfg[BUTTON_TINT] = 100;
  cfg[BUTTON_RED] = 239;
  cfg[BUTTON_PERIOD] = 1300;
  cfg[PERIOD] = 200;
  assert(!apply() && interval == 200 && glass_interval == 1300);
  static uint8_t atlas[ATLAS_W * ATLAS_H * 4];
  assert(!glass_filter(pixels, SAMPLE_W, SAMPLE_H) && !pixels[2]);
  assert(glass_filter(atlas, ATLAS_W, ATLAS_H - 1) < 0);
  assert(!glass_filter(atlas, ATLAS_W, ATLAS_H) && !atlas[0] && atlas[2] == 239 &&
         atlas[3] == 191 && atlas[sizeof atlas - 2] == 239);
  assert(!event(4, 53) && interval == 500 && glass_interval == 1300 &&
         cfg[BUTTON_RED] == 239);
  assert(!event(4, 54) && glass_interval == 500 && !cfg[BUTTON_RED]);
  assert(!event(4, 90) && failed && cfg[BUTTON_PERIOD] == 500);
  assert(!event(3, 20) && areas == 31);
  assert(!event(3, 21) && areas == 30);
  assert(!event(3, 22) && areas == 28);
  assert(!event(3, 23) && areas == 12 && !glass_filter);
  assert(!event(3, 24) && areas == 8);
  assert(!event(2, 13) && !attached && areas == 72);
  assert(!event(5, 11) && glass_filter && areas == 104);
  assert(!event(1, 10) && live);
  assert(!event(5, 12) && !live && areas == 200);
  assert(!event(1, 10) && live && areas == 72);
  assert(!event(1, 11) && !live && areas == 200);
  assert(!event(5, 10) && !event(2, 11) && areas == 8);
  assert(!event(3, 20) && !attached);
  assert(!event(3, 21) && attached);
  fail_save = 1;
  assert(!event(2, 10) && failed && attached && cfg[MODE] == 1);
  fail_save = 0;
  static uint8_t reference[sizeof pixels];
  reference[0] = 255;
  assert(!attached(reference, SAMPLE_W, SAMPLE_H));
  assert(!event(3, 23) && !event(2, 12) && attached && !interval &&
         glass_filter && !glass_interval);
  memset(pixels, 0, sizeof pixels);
  pixels[0] = 255;
  assert(!attached(pixels, SAMPLE_W, SAMPLE_H) && pixels[4] &&
         !memcmp(pixels, reference, sizeof pixels));
  assert(!event(5, 12) && areas == (128 | 16 | 1) && !interval && !glass_interval);
  assert(!event(5, 10));
  cfg[TINT] = 100;
  cfg[RED] = 251;
  assert(!attached(pixels, SAMPLE_W, SAMPLE_H) && pixels[0] == 0 && pixels[2] == 251);
  uint8_t bvp[17] = {'B', 'V', 'P', '1', 12, 0,   70, 0,  30,
                     0,   75,  0,   38,  0,  244, 1,  165};
  for (unsigned i = 0; i < 16; i++)
    bvp[16] ^= bvp[i];
  assert(!appearance_import(bvp, sizeof bvp, cfg + INTENSITY));
  assert(cfg[INTENSITY] == 12 && cfg[PERIOD] == 500 && cfg[TINT] == 0);
  uint8_t v3[47] = {'B', 'V', 'P', '3'};
  v3[14] = 200;
  v3[44] = 0xdc;
  v3[45] = 5;
  v3[36] = 221;
  v3[46] = 0xa5;
  for (unsigned i = 0; i < 46; i++)
    v3[46] ^= v3[i];
  assert(!appearance_import(v3, sizeof v3, cfg + INTENSITY));
  assert(!appearance_import_glass(v3, sizeof v3, cfg + BUTTON_RADIUS));
  assert(cfg[PERIOD] == 1500 && cfg[BUTTON_PERIOD] == 200 &&
         cfg[BUTTON_RED] == 221);
  bvp[4]++;
  assert(appearance_import(bvp, sizeof bvp, cfg + INTENSITY) < 0);
  assert(!stop() && !attached && event(1, 11) < 0 && flags == STOCK);
  legacy_enabled = 1;
  assert(!activate(h) && flags == 3);
  assert(!stop() && flags == STOCK);
  legacy_enabled = 2;
  assert(!activate(h) && live && flags == 8);
  assert(!stop() && !live && flags == STOCK);
  legacy_enabled = 3;
  assert(!activate(h) && cfg[MODE] == 1 && attached && interval == 500);
  assert(!stop());
  legacy_enabled = 4;
  assert(!activate(h) && cfg[GLASS] == 1 && cfg[STYLE] == 1);
  assert(!event(2, 11) && areas == 63 && !stop());
  legacy_enabled = 2;
  saved_size = 26;
  saved[GRID] = 4;
  saved[LAUNCHER] = 0;
  assert(!activate(h) && flags == 4 && !cfg[LAUNCHER] && cfg[NOTICE]);
  assert(!stop());
  saved_size = 24;
  assert(!activate(h) && flags == 8 && !cfg[LAUNCHER]);
  assert(!event(1, 12) && !event(2, 12) && !event(5, 11));
  assert(attached && glass_filter && !interval && !stop());
  saved_size = sizeof saved;
  assert(!activate(h) && flags == 2 && !cfg[LAUNCHER]);
  assert(attached && glass_filter && !interval && !stop());
  saved_size = 44;
  saved[PERIOD] = 800;
  saved[NOTICE] = 0;
  assert(!activate(h) && flags == 2 && !cfg[NOTICE]);
  assert(cfg[BUTTON_PERIOD] == 800 && cfg[BUTTON_SAT] == 75 && !stop());
  saved_size = 58;
  saved[BUTTON_PERIOD] = 100;
  assert(!activate(h) && cfg[LAST_GRID] == 2 && !stop());
  saved_size = sizeof saved;
  saved[BUTTON_PERIOD] = 99;
  assert(activate(h) == -22);
  saved[BUTTON_PERIOD] = 100;
  extended.theme = theme_stub;
  assert(!activate(h));
  assert(!event(0, 7) && opened == FONTS);
  assert(!event(0, 8) && opened == ICONS);
  assert(!event(6, 91) && restart == 5 && !event(6, 92) && restart == 4 &&
         !event(6, 93) && restart == 0);
  assert(!stop() && !activate(h) && !cfg[MODE] && !attached && !glass_filter &&
         !stop());
  saved[GRID] = 9;
  saved_size = 58;
  assert(activate(h) == -22 && !live);
  saved_size = sizeof saved;
  assert(!activate(h) && flags == 9 && !stop());
  saved[GRID] = 10;
  assert(!activate(h) && flags == 10 && !stop());
  saved[GRID] = 11;
  assert(activate(h) == -22 && !live && !attached);
}
