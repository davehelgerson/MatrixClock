#include "BootScreen.h"

namespace {
// Matches the menu: black background, orange accent (roller highlight).
const uint32_t COLOR_ACCENT = 0xF65920;
const uint32_t COLOR_TRACK  = 0x262626;
const uint32_t COLOR_STATUS = 0x9A9A9A;

lv_obj_t *s_overlay = nullptr;
lv_obj_t *s_status = nullptr;

void setOverlayOpa(void *obj, int32_t value)
{
  lv_obj_set_style_opa(static_cast<lv_obj_t *>(obj), static_cast<lv_opa_t>(value), LV_PART_MAIN);
}
}  // namespace

void BootScreen::show()
{
  s_overlay = lv_obj_create(lv_layer_top());
  lv_obj_remove_style_all(s_overlay);
  lv_obj_set_size(s_overlay, LV_PCT(100), LV_PCT(100));
  lv_obj_clear_flag(s_overlay, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_bg_color(s_overlay, lv_color_black(), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(s_overlay, LV_OPA_COVER, LV_PART_MAIN);

  // Spinner ring just inside the round bezel. It only redraws the small arc
  // segments that move, so it stays cheap on Task_TFT while WiFi connects.
  lv_obj_t *spinner = lv_spinner_create(s_overlay, 1200, 75);
  lv_obj_set_size(spinner, 224, 224);
  lv_obj_center(spinner);
  lv_obj_set_style_arc_width(spinner, 6, LV_PART_MAIN);
  lv_obj_set_style_arc_color(spinner, lv_color_hex(COLOR_TRACK), LV_PART_MAIN);
  lv_obj_set_style_arc_width(spinner, 6, LV_PART_INDICATOR);
  lv_obj_set_style_arc_color(spinner, lv_color_hex(COLOR_ACCENT), LV_PART_INDICATOR);

  lv_obj_t *title = lv_label_create(s_overlay);
  lv_label_set_text(title, "MatrixClock");
  lv_obj_set_style_text_font(title, &lv_font_montserrat_20, LV_PART_MAIN);
  lv_obj_set_style_text_color(title, lv_color_white(), LV_PART_MAIN);
  lv_obj_align(title, LV_ALIGN_CENTER, 0, -12);

  // The built-in fonts are ASCII-only: use "..." rather than an ellipsis glyph.
  s_status = lv_label_create(s_overlay);
  lv_obj_set_width(s_status, 176);
  lv_label_set_long_mode(s_status, LV_LABEL_LONG_DOT);
  lv_obj_set_style_text_align(s_status, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
  lv_obj_set_style_text_font(s_status, &lv_font_montserrat_14, LV_PART_MAIN);
  lv_obj_set_style_text_color(s_status, lv_color_hex(COLOR_STATUS), LV_PART_MAIN);
  lv_label_set_text(s_status, "Starting up...");
  lv_obj_align(s_status, LV_ALIGN_CENTER, 0, 18);
}

void BootScreen::setStatus(const char *text)
{
  if (s_status && text) {
    lv_label_set_text(s_status, text);
  }
}

bool BootScreen::finish(lv_obj_t *menu, uint32_t fadeMs)
{
  if (!s_overlay || !menu) {
    return true;
  }
  // A pending or running switch to the menu (the one ui_init() schedules) has
  // an animation on the menu screen. Let it finish rather than interrupt it.
  if (lv_anim_get(menu, nullptr)) {
    return false;
  }
  if (lv_scr_act() != menu) {
    lv_disp_load_scr(menu);  // nothing pending, so this is a plain switch
  }

  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, s_overlay);
  lv_anim_set_values(&a, LV_OPA_COVER, LV_OPA_TRANSP);
  lv_anim_set_time(&a, fadeMs);
  lv_anim_set_exec_cb(&a, setOverlayOpa);
  lv_anim_set_ready_cb(&a, lv_obj_del_anim_ready_cb);
  lv_anim_start(&a);

  s_overlay = nullptr;
  s_status = nullptr;
  return true;
}
