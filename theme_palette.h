#pragma once
// Panel color themes (Material-3-style color roles), shared by theme_colors.yaml,
// weather_detail.yaml, weather_clock.yaml and music_player.yaml.
//
// Every color on the panel comes from one Palette. To restyle the panel, edit
// the three tables below; apply_theme_colors (theme_colors.yaml) pushes the
// active palette to the LVGL styles and widgets.
//
// Contrast (WCAG) was checked for every text/background pair in Dark and Light:
// text and text2 >= 8:1 on bg and card, accent/warm >= 5.5:1 on card. Night is
// the dim red night-vision mode and is intentionally low contrast.
//
// Weather icons are Meteocons "flat" with separate Dark and Light versions
// (pages/images/weather/generate_icons.py writes them and weather_icons.yaml);
// set_weather_icon picks the right one, and Night recolors the dark set red.

#include <cstdint>
#include <map>
#include <string>

namespace panel_theme {

struct Palette {
  uint32_t bg;         // page background
  uint32_t card;       // cards: weather details, forecast, album art, search popup
  uint32_t card2;      // raised card: popup title bar
  uint32_t text;       // main text (time, temperatures, titles)
  uint32_t text2;      // secondary text (date, AM/PM, lows, artist/album)
  uint32_t accent;     // tappable / "on": play button, slider fill, clock colon
  uint32_t on_accent;  // icon or text drawn on accent
  uint32_t warm;       // sun, today's high
  uint32_t track;      // slider / progress track, inactive page dots
  uint32_t pill;       // selected tab, active shuffle/repeat background
  uint32_t on_pill;    // text/icon on pill
};

enum Mode { DARK = 0, LIGHT = 1, NIGHT = 2 };

// clang-format off
static const Palette PALETTES[3] = {
  // DARK
  { 0x111418, 0x1D2024, 0x272A2F, 0xE1E2E8, 0xC3C6CF, 0xA0CAFD, 0x003258,
    0xFFB95C, 0x43474E, 0x3B4858, 0xD7E3F7 },
  // LIGHT
  { 0xF8F9FF, 0xECEEF4, 0xE1E2E8, 0x191C20, 0x43474E, 0x36618E, 0xFFFFFF,
    0x7C5800, 0xC3C6CF, 0xD7E3F7, 0x101C2B },
  // NIGHT (everything dim red on black)
  { 0x000000, 0x140A0A, 0x1E0E0E, 0x851717, 0x851717, 0x851717, 0x0D0D0D,
    0x851717, 0x2A1414, 0x2A1010, 0x851717 },
};
// clang-format on

inline int &mode() {
  static int m = DARK;
  return m;
}
inline const Palette &pal() { return PALETTES[mode()]; }
inline lv_color_t col(uint32_t hex) { return lv_color_hex(hex); }

// --- Weather icons: Meteocons flat, Dark and Light versions -----------------

struct WeatherIconPair {
  esphome::image::Image *dark;
  esphome::image::Image *light;
};

// "<key>_<size>" -> images; filled at boot by weather_icons.yaml.
inline std::map<std::string, WeatherIconPair> &weather_icon_table() {
  static std::map<std::string, WeatherIconPair> m;
  return m;
}

inline void register_weather_icon(const char *key, int size, esphome::image::Image *dark,
                                  esphome::image::Image *light) {
  weather_icon_table()[std::string(key) + "_" + std::to_string(size)] = {dark, light};
}

// Home Assistant weather condition -> icon key (see generate_icons.py).
inline const char *weather_icon_key(const std::string &c) {
  if (c == "sunny") return "sunny";
  if (c == "clear-night") return "clear_night";
  if (c == "partlycloudy") return "partlycloudy";
  if (c == "cloudy") return "cloudy";
  if (c == "fog") return "fog";
  if (c == "windy" || c == "windy-variant") return "windy";
  if (c == "rainy") return "rainy";
  if (c == "pouring") return "pouring";
  if (c == "lightning") return "lightning";
  if (c == "lightning-rainy") return "lightning_rainy";
  if (c == "snowy") return "snowy";
  if (c == "snowy-rainy") return "snowy_rainy";
  if (c == "hail") return "hail";
  return "na";  // unknown, unavailable, exceptional
}

struct ShownIcon {
  std::string cond;
  int size;
};

// Every weather image widget and what it shows, so a theme change can swap it.
inline std::map<lv_obj_t *, ShownIcon> &shown_icons() {
  static std::map<lv_obj_t *, ShownIcon> m;
  return m;
}

inline void draw_weather_icon(lv_obj_t *img, const ShownIcon &s) {
  auto &table = weather_icon_table();
  auto it = table.find(std::string(weather_icon_key(s.cond)) + "_" + std::to_string(s.size));
  if (it == table.end()) it = table.find("na_" + std::to_string(s.size));
  if (it == table.end()) return;  // not registered yet
  ::lv_image_set_src(img, (mode() == LIGHT ? it->second.light : it->second.dark)->get_lv_image_dsc());
  if (mode() == NIGHT) {
    lv_obj_set_style_image_recolor(img, col(pal().text), LV_PART_MAIN);
    lv_obj_set_style_image_recolor_opa(img, LV_OPA_COVER, LV_PART_MAIN);
  } else {
    lv_obj_set_style_image_recolor_opa(img, LV_OPA_TRANSP, LV_PART_MAIN);
  }
}

// Show the icon for an HA condition at the given size (100, 80 or 40).
inline void set_weather_icon(lv_obj_t *img, const std::string &cond, int size) {
  ShownIcon &s = shown_icons()[img];
  s.cond = cond;
  s.size = size;
  draw_weather_icon(img, s);
}

// Re-draw every weather icon for the current theme.
inline void refresh_weather_icons() {
  for (auto &kv : shown_icons()) draw_weather_icon(kv.first, kv.second);
}

// --- Weather page "hi / lo" label: high in the warm color -------------------

inline std::string &hilo_raw() {
  static std::string s = "--° / --°";
  return s;
}

// Text is "<hi> / <lo>". Draw it as two spans: hi in warm (bold look comes
// from the color only; one font), " / lo" in secondary text.
inline void render_hilo(lv_obj_t *label) {
  const std::string &raw = hilo_raw();
  size_t slash = raw.find(" / ");
  char buf[64];
  if (slash == std::string::npos) {
    snprintf(buf, sizeof(buf), "%s", raw.c_str());
  } else {
    snprintf(buf, sizeof(buf), "#%06X %s##%06X %s#", (unsigned) pal().warm,
             raw.substr(0, slash).c_str(), (unsigned) pal().text2, raw.substr(slash).c_str());
  }
  lv_label_set_recolor(label, true);
  lv_label_set_text(label, buf);
}

inline void set_hilo(lv_obj_t *label, const std::string &text) {
  hilo_raw() = text;
  render_hilo(label);
}

// --- Weather page tabs: selected tab is a filled pill ------------------------

inline void style_tab_bar(lv_obj_t *tabview) {
  const Palette &p = pal();
  lv_obj_t *bar = lv_tabview_get_tab_bar(tabview);
  lv_obj_set_style_bg_opa(bar, LV_OPA_TRANSP, LV_PART_MAIN);
  lv_obj_set_style_border_width(bar, 0, LV_PART_MAIN);
  lv_obj_set_style_pad_all(bar, 4, LV_PART_MAIN);
  lv_obj_set_style_pad_column(bar, 8, LV_PART_MAIN);
  lv_obj_set_flex_align(bar, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  uint32_t active = lv_tabview_get_tab_active(tabview);
  uint32_t n = lv_obj_get_child_count(bar);
  for (uint32_t i = 0; i < n; i++) {
    lv_obj_t *btn = lv_obj_get_child(bar, i);
    bool sel = (i == active);
    lv_obj_set_flex_grow(btn, 0);
    lv_obj_set_width(btn, LV_SIZE_CONTENT);
    lv_obj_set_height(btn, LV_PCT(100));
    lv_obj_set_style_pad_hor(btn, 22, LV_PART_MAIN);
    lv_obj_set_style_pad_ver(btn, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(btn, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_shadow_width(btn, 0, LV_PART_MAIN);
    for (lv_style_selector_t st : {(lv_style_selector_t) LV_STATE_DEFAULT,
                                   (lv_style_selector_t) LV_STATE_CHECKED,
                                   (lv_style_selector_t) LV_STATE_PRESSED}) {
      lv_style_selector_t sel_part = (lv_style_selector_t) LV_PART_MAIN | st;
      lv_obj_set_style_border_width(btn, 0, sel_part);
      lv_obj_set_style_bg_color(btn, col(p.pill), sel_part);
      lv_obj_set_style_bg_opa(btn, sel ? LV_OPA_COVER : LV_OPA_TRANSP, sel_part);
    }
    // The label carries its own (theme) text color, so color it directly.
    lv_obj_t *label = lv_obj_get_child(btn, 0);
    if (label != nullptr) {
      lv_obj_set_style_text_color(label, col(sel ? p.on_pill : p.text2), LV_PART_MAIN);
      lv_obj_center(label);
    }
  }
}

// Music page toggle buttons (shuffle, repeat) sit on card_style. Active =
// pill fill with on_pill icon; inactive = drop the local fill so the card
// color shows, with a text2 icon.
inline void style_toggle_button(lv_obj_t *btn, lv_obj_t *icon, bool active) {
  if (active) {
    lv_obj_set_style_bg_color(btn, col(pal().pill), LV_PART_MAIN);
  } else {
    lv_obj_remove_local_style_prop(btn, LV_STYLE_BG_COLOR, LV_PART_MAIN);
  }
  lv_obj_set_style_text_color(icon, col(active ? pal().on_pill : pal().text2), LV_PART_MAIN);
}

}  // namespace panel_theme
