/* SPDX-License-Identifier: Apache-2.0 */
#include "cube_development.h"
static const cube_surface_host *api;
static const cube_host_v1 *host;
static const char *const names[] = {"纯图标", "列表", "图标文字"};
static const int32_t order[] = {0, 2, 1};
static int failed;
static const char *title(uint32_t page) {
  return page == 0 ? "系统美化" : page == 1 ? "应用列表设置" : NULL;
}
static int32_t activate(const cube_host_v1 *h) {
  if (!cube_dev(h) || h->size < sizeof(*api) || !h->open_page)
    return -71;
  const cube_surface_host *bridge = (const void *)h;
  if (!bridge->launcher)
    return -95;
  api = bridge;
  host = h;
  failed = 0;
  return 0;
}
static int32_t stop(void) {
  api = NULL;
  host = NULL;
  return 0;
}
static int32_t render(uint32_t p, const cube_ui_v1 *u) {
  if (!host || p >= 2 || cube_layout(u, host->owner, 0, 2))
    return -22;
  int current = api->launcher(host->owner, -1);
  if (!p)
    u->row(u->parent, "启动器设置", NULL, 0, CUBE_ROW_INFO | CUBE_ROW_HEADING);
  if (current < 0 || current > 2) {
    u->row(u->parent, "无法读取应用布局", NULL, 0, CUBE_ROW_INFO);
    return 0;
  }
  if (!p)
    u->row(u->parent, "应用列表设置", names[current], 1, CUBE_ROW_LINK);
  else
    for (unsigned i = 0; i < 3; i++)
      u->row(u->parent, names[order[i]], NULL, i + 10,
             CUBE_ROW_RADIO | CUBE_ROW_AFTER(8) |
                 (order[i] == current ? CUBE_ROW_CHECKED : 0));
  if (failed)
    u->row(u->parent, "布局未更改", NULL, 0, CUBE_ROW_INFO);
  return 0;
}
static int32_t event(uint32_t p, uint32_t action) {
  if (!host)
    return -13;
  failed = 0;
  if (!p && action == 1)
    return host->open_page(host->owner, 1);
  if (p != 1 || action < 10 || action > 12)
    return -22;
  int next = order[action - 10];
  failed = api->launcher(host->owner, next) != next;
  host->redraw(host->owner);
  return 0;
}
const cube_plugin_v1 cube_plugin = {sizeof(cube_plugin_v1),
                                    CUBE_DESCRIPTOR_MAGIC,
                                    1,
                                    "system_appearance",
                                    2,
                                    activate,
                                    stop,
                                    title,
                                    render,
                                    event};
