#include <pebble.h>
#include "../../fixtures/synthetic.h"

enum { MISSING, FRESH, STALE, INVALID };
enum { SCHEDULE, DAY, NIGHT };
static Window *window;
static Layer *face;
static int fixture, theme, temperature_visible;
static time_t sample_time;
static int reading;
static GColor ink, accent;

static void label(GContext *ctx, GRect box, const char *value, const char *font,
                  GColor color, GTextAlignment align) {
  graphics_context_set_text_color(ctx, color);
  graphics_draw_text(ctx, value, fonts_get_system_font(font), box,
                     GTextOverflowModeTrailingEllipsis, align, NULL);
}

static void draw(Layer *layer, GContext *ctx) {
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, layer_get_bounds(layer), 0, GCornerNone);
  time_t now = time(NULL);
  struct tm *local = localtime(&now);
  bool night = theme == NIGHT || (theme == SCHEDULE &&
               (local->tm_hour >= 22 || local->tm_hour < 7));
  ink = night ? GColorRed : GColorWhite;
  accent = night ? GColorRed : GColorFromRGB(85,170,85);
  char clock[8], date[32], detail[40], age[32];
  strftime(clock, sizeof(clock), "%H:%M", local);
  strftime(date, sizeof(date), "%a  %d %b", local);
  label(ctx, GRect(38,12,184,20), "SYNTHETIC", FONT_KEY_GOTHIC_14_BOLD, accent, GTextAlignmentCenter);
  label(ctx, GRect(20,33,220,55), clock, FONT_KEY_BITHAM_42_BOLD, ink, GTextAlignmentCenter);
  label(ctx, GRect(25,81,210,28), date, FONT_KEY_GOTHIC_24, ink, GTextAlignmentCenter);
  int minutes = (now - sample_time) / 60;
  bool valid = fixture != MISSING && reading > 0 && sample_time <= now;
  bool fresh = valid && minutes < 15;
  if (valid) {
    snprintf(detail, sizeof(detail), "%d.%d mmol/L", reading / 10, reading % 10);
    snprintf(age, sizeof(age), "%s%d min ago", fresh ? "" : "STALE  ", minutes);
  } else {
    snprintf(detail, sizeof(detail), "%s", fixture == MISSING ? "No reading" : "Invalid reading");
    age[0] = 0;
  }
  label(ctx, GRect(36,110,132,28), detail, FONT_KEY_GOTHIC_24_BOLD, ink, GTextAlignmentLeft);
  graphics_context_set_stroke_color(ctx, accent);
  graphics_context_set_stroke_width(ctx, 2);
  if (fresh) {
    graphics_draw_line(ctx,GPoint(147,134),GPoint(155,126));
    graphics_draw_line(ctx,GPoint(149,126),GPoint(155,126));
    graphics_draw_line(ctx,GPoint(155,126),GPoint(155,132));
  }
  label(ctx, GRect(37,139,132,20), age, FONT_KEY_GOTHIC_18, accent, GTextAlignmentLeft);
  // Watch case with strap; phone with earpiece.
  graphics_draw_rect(ctx,GRect(177,118,10,10));
  graphics_draw_line(ctx,GPoint(180,115),GPoint(184,115));
  graphics_draw_line(ctx,GPoint(180,131),GPoint(184,131));
  graphics_draw_rect(ctx,GRect(177,141,10,15));
  graphics_draw_line(ctx,GPoint(180,144),GPoint(184,144));
  label(ctx,GRect(193,112,44,22),"80%",FONT_KEY_GOTHIC_18,ink,GTextAlignmentLeft);
  label(ctx,GRect(193,136,44,22),"65%",FONT_KEY_GOTHIC_18,ink,GTextAlignmentLeft);
  graphics_context_set_fill_color(ctx, accent);
  if (valid) {
    for (int i = 0; i < (int)ARRAY_LENGTH(history); i++) {
      int sample_age = minutes + 5 * (35 - i);
      if (history[i] && sample_age <= 180) {
        graphics_fill_circle(ctx,GPoint(209 - sample_age * 158 / 180,
                                        188 - (history[i] - 52)),1);
      }
    }
  }
  graphics_draw_line(ctx,GPoint(51,194),GPoint(209,194));
  label(ctx,GRect(51,194,158,19),"3h",FONT_KEY_GOTHIC_14,accent,GTextAlignmentLeft);
  label(ctx,GRect(51,194,158,19),"now",FONT_KEY_GOTHIC_14,accent,GTextAlignmentRight);
  label(ctx,GRect(38,212,184,25),temperature_visible ? "3,240 steps   18°C" : "3,240 steps",
        FONT_KEY_GOTHIC_18,ink,GTextAlignmentCenter);
}

static int setting(DictionaryIterator *dict, int key, int previous, int max) {
  Tuple *t = dict_find(dict,key);
  if (!t || t->type != TUPLE_UINT || t->length != 4 || t->value->uint32 > (uint32_t)max)
    return previous;
  return (int)t->value->uint32;
}

static void receive(DictionaryIterator *dict, void *context) {
  int next = setting(dict, MESSAGE_KEY_Fixture, -1, INVALID);
  if (next >= 0) {
    fixture = next;
    reading = next == INVALID ? -1 : history[ARRAY_LENGTH(history)-1];
    sample_time = time(NULL) - (next == STALE ? 22 : 2) * 60;
  }
  theme = setting(dict, MESSAGE_KEY_Theme, theme, NIGHT);
  temperature_visible = setting(dict, MESSAGE_KEY_Weather, temperature_visible, 1);
  layer_mark_dirty(face);
}

static void tick(struct tm *now, TimeUnits changed) { layer_mark_dirty(face); }

int main(void) {
  window = window_create();
  window_set_background_color(window, GColorBlack);
  face = window_get_root_layer(window);
  layer_set_update_proc(face, draw);
  app_message_register_inbox_received(receive);
  app_message_open(128,64);
  tick_timer_service_subscribe(MINUTE_UNIT,tick);
  window_stack_push(window,true);
  app_event_loop();
  tick_timer_service_unsubscribe();
  app_message_deregister_callbacks();
  window_destroy(window);
}
