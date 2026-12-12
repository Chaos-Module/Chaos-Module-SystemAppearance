/* SPDX-License-Identifier: Apache-2.0 */
#include "src/main.c"
#include <assert.h>
static int current, denied;
static int32_t layout(uint32_t owner, int32_t value) {
  assert(owner == 33 && value >= -1 && value < 3);
  if (value >= 0 && !denied)
    current = value;
  return current;
}
static void redraw(uint32_t owner) { assert(owner == 33); }
static int32_t open_page(uint32_t owner, uint32_t p) {
  assert(owner == 33 && p == 1);
  return 0;
}
static int32_t load(uint32_t o, uint8_t *b, uint32_t n) {
  (void)o;
  (void)b;
  (void)n;
  return -2;
}
static int32_t save(uint32_t o, const uint8_t *b, uint32_t n) {
  (void)o;
  (void)b;
  (void)n;
  return -13;
}
int main(void) {
  cube_surface_host service = {0};
  cube_settings_host_v1 *s = &service.base.base.input.terminal.settings;
  cube_host_v1 *h = &s->display.calendar.host;
  h->size = sizeof(service.base);
  h->abi = 1;
  h->owner = 33;
  h->open_page = open_page;
  h->redraw = redraw;
  s->read_config = load;
  s->write_config = save;
  assert(activate(h) < 0);
  h->size = sizeof(service);
  assert(activate(h) < 0);
  service.launcher = layout;
  assert(!activate(h) && !event(0, 1));
  for (unsigned i = 0; i < 3; i++) {
    assert(!event(1, 10 + i));
    assert(!failed && current == order[i]);
  }
  denied = 1;
  assert(!event(1, 10) && failed && current == 1);
  assert(event(1, 13) < 0);
  assert(!stop() && event(1, 11) < 0);
}
