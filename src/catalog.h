/* SPDX-License-Identifier: Apache-2.0
 * One provider, two independent snapshots. Neither a font nor an icon prompt
 * can consume a confirmation granted to the other catalog. */
#include "cube_theme_page.h"

enum { FONTS = 7, ICONS, DELETE_FONT, DELETE_ICONS, APP_ICON, PAGE_COUNT };
static cube_theme_page fonts, icons;

static int attach_catalogs(const cube_host_v1 *h) {
  const cube_theme_host *t = cube_theme(h);
  if (!t)
    return -71;
  int rc = t->theme(h->owner, THEME_ATTACH, THEME_SETTINGS, APP_ICON, NULL);
  if (rc)
    return rc;
  fonts = (cube_theme_page){.host = h, .api = t, .kind = THEME_FONT,
                            .confirm_page = DELETE_FONT};
  icons = (cube_theme_page){.host = h, .api = t, .kind = THEME_ICONS,
                            .confirm_page = DELETE_ICONS};
  return 0;
}

static int detach_catalogs(void) {
  if (!fonts.host)
    return 0;
  int rc = fonts.api->theme(fonts.host->owner, THEME_DETACH,
                            THEME_SETTINGS, 0, NULL);
  if (!rc)
    fonts.host = icons.host = NULL;
  return rc;
}

static int catalog_render(uint32_t p, const cube_ui_v1 *u) {
  if (p == FONTS || p == DELETE_FONT)
    return theme_render(&fonts, p == DELETE_FONT, u, "官方字体");
  if (p == ICONS || p == DELETE_ICONS)
    return theme_render(&icons, p == DELETE_ICONS, u, "官方图标");
  if (p != APP_ICON || !icons.host || !u || u->owner != icons.host->owner ||
      cube_layout(u, u->owner, 2, 2))
    return -22;
  static const char *const names[] = {"原版", "动态", "暗色土豆", "暗色图标"};
  int selected = theme_call(&icons, THEME_APP_GET, 0);
  if (selected < 0)
    return selected;
  for (int i = 0; i < 4; i++)
    u->row(u->parent, names[i], NULL, 40 + i,
           CUBE_ROW_RADIO | CUBE_ROW_AFTER(10) |
               (selected == i ? CUBE_ROW_CHECKED : 0));
  if (icons.error < 0)
    u->row(u->parent, "图标未更改", NULL, 0, CUBE_ROW_INFO);
  return 0;
}

static int catalog_event(uint32_t p, uint32_t a) {
  if (p == FONTS || p == DELETE_FONT)
    return theme_event(&fonts, p == DELETE_FONT, a);
  if (p == ICONS || p == DELETE_ICONS)
    return theme_event(&icons, p == DELETE_ICONS, a);
  if (p != APP_ICON || !icons.host || a < 40 || a > 43)
    return -22;
  icons.error = theme_call(&icons, THEME_APP_SET, a - 40);
  icons.host->redraw(icons.host->owner);
  return 0;
}
