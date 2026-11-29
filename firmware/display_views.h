#pragma once

#include <array>

#include "board_logic.h"
#include "esphome/components/api/api_connection.h"
#include "esphome/components/display/display.h"
#include "esphome/components/font/font.h"
#include "esphome/components/qr_code/qr_code.h"

namespace board {
inline esphome::Color display_text_color(size_t index) {
  using esphome::Color;
  // Palette order matches the options in settings.yaml.
  static const Color palette[] = {Color::WHITE, Color(255, 224, 64), Color(96, 208, 255),
                                  Color(120, 240, 128), Color(255, 176, 32)};
  return palette[index];
}

enum class DisplayView { Initial, Connecting, Hotspot, Updating, Portal, Pairing, Help, Info, Board };

inline void draw_setup_code(esphome::display::Display &it, esphome::qr_code::QrCode *code) {
  constexpr int max_box = 280;
  constexpr int quiet_modules = 4;
  const int modules = code->get_size();
  const int scale = max_box / (modules + 2 * quiet_modules);
  const int border = quiet_modules * scale;
  const int box = modules * scale + 2 * border;
  const int x = 12 + (max_box - box) / 2;
  const int y = (it.get_height() - box) / 2;
  it.filled_rectangle(x, y, box, box, esphome::Color::WHITE);
  it.qr_code(x + border, y + border, code, esphome::Color::BLACK, scale);
}

inline void draw_setup(esphome::display::Display &it, esphome::display::BaseFont *font,
                       DisplayView view, esphome::Color text_color, esphome::qr_code::QrCode *code = nullptr,
                       const std::string &address = {}, const std::string &credential = {},
                       const std::string &hostname = {}) {
  it.fill(esphome::Color::BLACK);
  if (code != nullptr) draw_setup_code(it, code);

  constexpr int text_x = 312;
  switch (view) {
    case DisplayView::Pairing:
      it.print(text_x, 24, font, text_color, "API-Schlüssel / Webmenü");
      it.print(text_x, 92, font, text_color, credential.substr(0, 22).c_str());
      it.print(text_x, 136, font, text_color, credential.substr(22).c_str());
      it.print(text_x, 200, font, text_color, hostname.c_str());
      it.print(text_x, 244, font, text_color, address.c_str());
      break;
    case DisplayView::Hotspot:
      it.print(text_x, 30, font, text_color, "Mit WLAN verbinden");
      it.print(text_x, 82, font, text_color, "WLAN-QR-Code scannen");
      it.printf(text_x, 137, font, text_color, "Passwort: %s", credential.c_str());
      it.print(text_x, 192, font, text_color, "http://192.168.4.1/");
      break;
    case DisplayView::Portal:
      it.print(text_x, 30, font, text_color, "Weboberfläche öffnen");
      it.print(text_x, 82, font, text_color, hostname.c_str());
      it.print(text_x, 136, font, text_color, address.c_str());
      break;
    case DisplayView::Connecting:
      it.print(it.get_width() / 2, it.get_height() / 2, font, text_color, esphome::display::TextAlign::CENTER, "WLAN wird verbunden ...");
      break;
    case DisplayView::Updating:
      it.print(it.get_width() / 2, it.get_height() / 2 - 24, font, text_color, esphome::display::TextAlign::CENTER, "Firmware-Update wird installiert");
      it.print(it.get_width() / 2, it.get_height() / 2 + 24, font, text_color, esphome::display::TextAlign::CENTER, "Bitte den Stecker nicht ziehen.");
      break;
    case DisplayView::Initial:
    case DisplayView::Help:
    case DisplayView::Info:
    case DisplayView::Board:
      break;
  }
}

inline void draw_help(esphome::display::Display &it, esphome::display::BaseFont *font, esphome::Color text_color, bool key_available) {
  it.fill(esphome::Color::BLACK);
  it.print(18, 16, font, text_color, "BOOT-Taste");
  it.print(18, 65, font, text_color, "Kurz: Hilfe öffnen oder schließen");
  it.print(18, 103, font, text_color, "1 bis unter 4 s: Systeminfo");
  it.print(18, 141, font, text_color, key_available ? "4 bis unter 10 s: API-Schlüssel" : "API-Schlüssel: nach dem Start verfügbar");
  it.print(18, 179, font, text_color, "Ab 10 s: Werkseinstellungen");
  it.print(18, 235, font, text_color, "Aktion startet beim Loslassen");
}

inline void draw_info(esphome::display::Display &it, esphome::display::BaseFont *font, esphome::Color text_color, bool fresh,
                      const char *status, const char *ip, const char *wifi,
                      bool home_assistant_connected, uint64_t uptime, bool web_open,
                      const std::string &update_message) {
  static std::array<std::string, 7> previous;
  if (fresh) {
    it.fill(esphome::Color::BLACK);
    it.print(18, 16, font, text_color, "Systeminfo");
  }
  const auto seconds = uptime / 1000;
  char elapsed[40];
  snprintf(elapsed, sizeof(elapsed), "%llu T %02u:%02u:%02u",
           static_cast<unsigned long long>(seconds / 86400), unsigned(seconds / 3600 % 24),
           unsigned(seconds / 60 % 60), unsigned(seconds % 60));
  const std::array<std::string, 7> values{
      status, ip, wifi, home_assistant_connected ? "Verbunden" : "Getrennt",
      elapsed, web_open ? "Aktiv" : "Deaktiviert", update_message.empty() ? "-" : update_message};
  constexpr const char *labels[] = {"Status", "IP-Adresse", "WLAN", "Home Assistant", "Laufzeit", "Webserver", "Updates"};
  constexpr int value_x = 276;
  for (size_t row = 0; row < values.size(); ++row) {
    if (!fresh && previous[row] == values[row]) continue;
    const int y = 56 + 36 * row;
    if (fresh) it.print(18, y, font, text_color, labels[row]);
    else it.filled_rectangle(value_x, y, it.get_width() - value_x, 36, esphome::Color::BLACK);
    const auto value = fit_label(values[row], it.get_width() - value_x - 12, [font](const std::string &text) {
      int width, offset, baseline, height;
      font->measure(text.c_str(), &width, &offset, &baseline, &height);
      return width;
    });
    it.print(value_x, y, font, text_color, value.c_str());
    previous[row] = values[row];
  }
}

inline constexpr int departure_rows = 5;

inline void draw_departures(esphome::display::Display &it, esphome::font::Font *face,
                            std::span<const Departure *> visible,
                            int64_t now, int walk, esphome::Color text_color,
                            std::string_view stop_prefix, bool fresh) {
  using esphome::Color;
  using esphome::display::TextAlign;
  // Cache the visible text. Updating only changed cells avoids blank frames
  // and keeps the RGB bus free while the Wi-Fi client receives departures.
  static std::array<std::array<std::string, 3>, departure_rows + 1> previous_cells;
  const int row_height = std::min(it.get_height() / (departure_rows + 1), face->get_height() + 4);
  if (fresh) it.fill(Color::BLACK);
  // Leave room for the heading and three-digit minute values in the largest font.
  const int x[] = {10, 160, 624, 810};
  for (int row = 0; row <= departure_rows; ++row) {
    std::array<std::string, 3> cells;
    if (row == 0) cells = {"Linie", "Fahrtziel", "Abfahrt"};
    else if (size_t(row) <= visible.size()) {
      const auto &dep = *visible[row - 1];
      int minutes = (dep.time - now) / 60 - walk;
      cells = {dep.line, std::string(stop_label(dep.destination, stop_prefix)),
               minutes == 0 ? "sofort" : std::to_string(minutes) + " Min"};
    }
    const int y = row * row_height;
    for (int col = 0; col < 3; ++col) {
      auto &old = previous_cells[row][col];
      if (!fresh && old == cells[col]) continue;
      const int height = std::min(row_height, 320 - y);
      if (height > 0 && (!cells[col].empty() || (!fresh && !old.empty()))) {
        // Reserve a gap between columns. Erase only the glyphs that were
        // actually drawn, into the driver's staging buffer.
        const int right = x[col+1] - (col == 0 ? 20 : col == 1 ? 10 : 0);
        it.start_clipping(x[col], y, right, y + height - 1);
        auto paint = [&](const std::string &text, Color color) {
          const auto label = board::fit_label(text, right - x[col], [face](const std::string &value) {
            int width, offset, baseline, measured_height;
            face->measure(value.c_str(), &width, &offset, &baseline, &measured_height);
            return width;
          });
          it.print(col == 2 ? right - 1 : x[col], y + (height - face->get_height()) / 2, face,
                   color, col == 2 ? TextAlign::TOP_RIGHT : TextAlign::TOP_LEFT, label.c_str());
        };
        if (!fresh && !old.empty()) paint(old, Color::BLACK);
        if (!cells[col].empty()) paint(cells[col], text_color);
        it.end_clipping();
      }
      old = cells[col];
    }
  }
}
}  // namespace board
