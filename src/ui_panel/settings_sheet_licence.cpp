// The settings sheet's licence view: whose work this is and on what terms,
// with the sources of the data it shows. Opened from the Device page.

#include <stdio.h>

#include "settings_sheet_internal.h"

namespace sheet_kit {

namespace {

lv_obj_t* s_modal = nullptr;

const char* const kTerms =
    "Permission is hereby granted, free of charge, to any person obtaining a copy of this software and "
    "associated documentation files (the \"Software\"), to deal in the Software without restriction, "
    "including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, "
    "and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, "
    "subject to the following conditions:\n"
    "The above copyright notice and this permission notice shall be included in all copies or substantial "
    "portions of the Software.\n"
    "THE SOFTWARE IS PROVIDED \"AS IS\", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT "
    "NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND "
    "NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES "
    "OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN "
    "CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.";

const char* const kOthers =
    "Aircraft positions: adsb.fi and airplanes.live. Operators and routes: adsbdb. Photographs: planespotters.net, "
    "each \xC2\xA9 its photographer. Rain: RainViewer. Map: Natural Earth. Airfields: OurAirports. Typeface: Montserrat (SIL Open "
    "Font Licence). Built with LVGL, ArduinoJson and stb (MIT).";

}  // namespace

void licence_build_modal(lv_obj_t* root) {
  s_modal = modal_backdrop(root);
  lv_obj_t* box = card(s_modal, 900, LV_SIZE_CONTENT);
  lv_obj_center(box);
  lv_obj_set_style_border_width(box, 1, LV_PART_MAIN);
  lv_obj_set_style_border_color(box, lv_color_hex(COLOUR_CONTROL), LV_PART_MAIN);
  lv_obj_set_style_pad_row(box, 10, LV_PART_MAIN);

  caption(box, "LICENCE");
  text(box, FONT_TEXT, PUCK_COLOUR_TEXT,
       "SkyRadar " PUCK_FW_VERSION "  \xC2\xB7  By Mark Bateman  \xC2\xB7  MIT licence");
  text(box, FONT_HINT, PUCK_COLOUR_MUTED, "Copyright \xC2\xA9 2026 Mark Bateman");
  lv_obj_t* terms = text(box, &puck_font_14, PUCK_COLOUR_MUTED, kTerms);
  lv_obj_set_width(terms, LV_PCT(100));
  lv_label_set_long_mode(terms, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_text_line_space(terms, 3, LV_PART_MAIN);
  caption(box, "WITH THANKS TO");
  lv_obj_t* others = text(box, &puck_font_14, PUCK_COLOUR_MUTED, kOthers);
  lv_obj_set_width(others, LV_PCT(100));
  lv_label_set_long_mode(others, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_text_line_space(others, 3, LV_PART_MAIN);

  lv_obj_t* buttons = row(box);
  text(buttons, &puck_font_14, PUCK_COLOUR_MUTED, "github.com/markab/SkyRadar");
  lv_obj_t* close = button(buttons, "Close", COLOUR_CONTROL, PUCK_COLOUR_TEXT);
  lv_obj_add_event_cb(close, [](lv_event_t*) { licence_close(); }, LV_EVENT_CLICKED, nullptr);
  lv_obj_add_flag(s_modal, LV_OBJ_FLAG_HIDDEN);
}

void licence_open() {
  if (s_modal == nullptr) {
    return;
  }
  lv_obj_clear_flag(s_modal, LV_OBJ_FLAG_HIDDEN);
  lv_obj_move_foreground(s_modal);
}

bool licence_modal_open() {
  return s_modal != nullptr && !lv_obj_has_flag(s_modal, LV_OBJ_FLAG_HIDDEN);
}

void licence_close() {
  if (s_modal != nullptr) {
    lv_obj_add_flag(s_modal, LV_OBJ_FLAG_HIDDEN);
  }
}

}  // namespace sheet_kit
