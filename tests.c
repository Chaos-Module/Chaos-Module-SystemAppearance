/* SPDX-License-Identifier: Apache-2.0 */
#include "src/main.c"
#include <assert.h>
static int current, denied;
static int fail_save;
static cube_background_filter attached;
static uint32_t interval;
static int32_t bind(uint32_t owner, cube_background_filter fn, uint32_t ms) {
  assert(owner == 33);
  attached = fn;
  interval = ms;
  return 0;
}
static int32_t numeric(uint32_t o, const uint8_t *b, uint32_t n, uint32_t a) {
  assert(o == 33 && b && n && a == 40);
  return 0;
}
static int32_t read_value(uint32_t o, uint8_t *b, uint32_t n, uint32_t *state) {
  assert(o == 33 && n >= 2);
  *state = CUBE_INPUT_ACCEPTED;
  b[0] = '4';
  b[1] = '0';
  return 2;
}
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
  return fail_save ? -13 : 0;
}
int main(void) {
  cube_model_host model = {0};
#define service model.base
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
  service.overlay.surface.launcher = layout;
  service.background = bind;
  assert(!activate(h) && !event(0, 1));
  for (unsigned i = 0; i < 3; i++) {
    assert(!event(1, 10 + i));
    assert(!failed && current == order[i]);
  }
  denied = 1;
  assert(!event(1, 10) && failed && current == 1);
  assert(event(1, 13) < 0);
  assert(!event(2, 11) && attached && interval == 500);
  static uint8_t pixels[84 * 120 * 4];
  assert(attached(pixels, 84, 121) < 0);
  pixels[0] = 255;
  assert(!attached(pixels, 84, 120));
  assert(pixels[0] > 0 && pixels[0] < 255 && pixels[4] > 0 && !pixels[1] &&
         pixels[3] == 255);
  assert(!event(4, 30) && !event(4, 40) && cfg[INTENSITY] == 40);
  assert(!event(4, 55) && cfg[INTENSITY] == defaults[INTENSITY]);
  assert(!event(3, 20) && !attached);
  assert(!event(3, 20) && attached);
  fail_save = 1;
  assert(!event(2, 10) && failed && attached && cfg[MODE] == 1);
  fail_save = 0;
  assert(!event(2, 12) && attached && !interval);
  pixels[0] = 255;
  assert(!attached(pixels, 84, 120) && pixels[0] == 179);
  cfg[TINT] = 100;
  cfg[RED] = 251;
  assert(!attached(pixels, 84, 120) && pixels[0] == 0 && pixels[2] == 251);
  uint8_t bvp[17] = {'B', 'V', 'P', '1', 12, 0,   70, 0,  30,
                     0,   75,  0,   38,  0,  244, 1,  165};
  for (unsigned i = 0; i < 16; i++)
    bvp[16] ^= bvp[i];
  assert(!appearance_import(bvp, sizeof bvp, cfg + INTENSITY));
  assert(cfg[INTENSITY] == 12 && cfg[PERIOD] == 500 && cfg[TINT] == 0);
  bvp[4]++;
  assert(appearance_import(bvp, sizeof bvp, cfg + INTENSITY) < 0);
  assert(!stop() && !attached && event(1, 11) < 0);
}
