#pragma once

#include <array>

#include "board_logic.h"
#include "esphome/components/api/api_connection.h"
#include "esphome/components/api/api_server.h"
#include "esphome/components/display/display.h"
#include "esphome/components/font/font.h"
#include "esphome/components/qr_code/qr_code.h"

namespace board {
inline Overlay overlay;

inline esphome::Color display_text_color(size_t index) {
  using esphome::Color;
  // Palette order matches the options in settings.yaml.
  static const Color palette[] = {Color::WHITE, Color(255, 224, 64), Color(96, 208, 255),
                                  Color(120, 240, 128), Color(255, 176, 32)};
  return palette[index];
}

enum class DisplayView { Initial, Connecting, Hotspot, Updating, Portal, Pairing, Help, Info, Board };

inline bool home_assistant_connected(const esphome::api::APIServer *api) {
  for (const auto &client : api->active_clients()) {
    if (client->is_authenticated() && !client->is_marked_for_removal() &&
        std::string_view(client->get_name()).starts_with("Home Assistant ")) return true;
  }
  return false;
}

struct Screen {
  esphome::display::Display &it;
  esphome::font::Font *font;
  esphome::Color color;

  void message(const char *first, const char *second = nullptr) const {
    using esphome::display::TextAlign;
    it.fill(esphome::Color::BLACK);
    const int x = it.get_width() / 2;
    const int y = it.get_height() / 2;
    it.print(x, second ? y - 24 : y, font, color, TextAlign::CENTER, first);
    if (second) it.print(x, y + 24, font, color, TextAlign::CENTER, second);
  }

  void setup_code(esphome::qr_code::QrCode *code) const {
    constexpr int max_box = 280;
    constexpr int quiet_modules = 4;
    const int modules = code->get_size() + 2 * quiet_modules;
    const int scale = max_box / modules;
    const int border = quiet_modules * scale;
    const int box = modules * scale;
    const int x = 12 + (max_box - box) / 2;
    const int y = (it.get_height() - box) / 2;
    it.fill(esphome::Color::BLACK);
    it.filled_rectangle(x, y, box, box, esphome::Color::WHITE);
    it.qr_code(x + border, y + border, code, esphome::Color::BLACK, scale);
    code->set_value("");
  }

  static constexpr int text_x = 312;

  void pairing(esphome::qr_code::QrCode *code, const std::string &key,
               const std::string &host, const std::string &address) const {
    code->set_value(key);
    setup_code(code);
    it.print(text_x, 24, font, color, "API-Schlüssel / Webmenü");
    it.print(text_x, 92, font, color, key.substr(0, 22).c_str());
    it.print(text_x, 136, font, color, key.substr(22).c_str());
    it.print(text_x, 200, font, color, host.c_str());
    it.print(text_x, 244, font, color, address.c_str());
  }

  void hotspot(esphome::qr_code::QrCode *code, const std::string &ssid, const std::string &password) const {
    code->set_value("WIFI:T:WPA;S:" + ssid + ";P:" + password + ";;");
    setup_code(code);
    it.print(text_x, 30, font, color, "Mit WLAN verbinden");
    it.print(text_x, 82, font, color, "WLAN-QR-Code scannen");
    it.printf(text_x, 137, font, color, "Passwort: %s", password.c_str());
    it.print(text_x, 192, font, color, "http://192.168.4.1/");
  }

  void portal(esphome::qr_code::QrCode *code, const std::string &host, const std::string &address) const {
    setup_code(code);
    it.print(text_x, 30, font, color, "Weboberfläche öffnen");
    it.print(text_x, 82, font, color, host.c_str());
    it.print(text_x, 136, font, color, address.c_str());
  }

  void help(bool key_available) const {
    it.fill(esphome::Color::BLACK);
    it.print(18, 16, font, color, "BOOT-Taste");
    it.print(18, 65, font, color, "Kurz: Hilfe öffnen oder schließen");
    it.print(18, 103, font, color, "1 bis unter 4 s: Systeminfo");
    it.print(18, 141, font, color, key_available ? "4 bis unter 10 s: API-Schlüssel" : "API-Schlüssel: nach dem Start verfügbar");
    it.print(18, 179, font, color, "Ab 10 s: Werkseinstellungen");
    it.print(18, 235, font, color, "Aktion startet beim Loslassen");
  }

  void info(bool fresh, const char *status, const char *ip, const char *wifi, bool ha_connected,
            uint64_t uptime, bool web_open, std::string_view update_message) const {
    static std::array<std::string, 7> previous;
    static std::string value;
    if (fresh) {
      it.fill(esphome::Color::BLACK);
      it.print(18, 16, font, color, "Systeminfo");
    }
    const auto seconds = uptime / 1000;
    char elapsed[40];
    snprintf(elapsed, sizeof(elapsed), "%llu T %02u:%02u:%02u",
             static_cast<unsigned long long>(seconds / 86400), unsigned(seconds / 3600 % 24),
             unsigned(seconds / 60 % 60), unsigned(seconds % 60));
    const std::array<std::string_view, 7> values{
        status, ip, wifi, ha_connected ? "Verbunden" : "Getrennt",
        elapsed, web_open ? "Aktiv" : "Deaktiviert", update_message.empty() ? "-" : update_message};
    constexpr const char *labels[] = {"Status", "IP-Adresse", "WLAN", "Home Assistant", "Laufzeit", "Webserver", "Updates"};
    constexpr int value_x = 300;
    const int columns = (it.get_width() - value_x - 12) / font->get_glyphs()[0].advance;
    for (size_t row = 0; row < values.size(); ++row) {
      if (!fresh && previous[row] == values[row]) continue;
      fit_label(values[row], columns, value);
      if (!fresh && previous[row] == value) continue;
      const int y = 56 + 36 * row;
      if (fresh) it.print(18, y, font, color, labels[row]);
      else it.filled_rectangle(value_x, y, it.get_width() - value_x, 36, esphome::Color::BLACK);
      it.print(value_x, y, font, color, value.c_str());
      previous[row] = value;
    }
  }
};

inline constexpr int departure_rows = 5;

inline void draw_departures(esphome::display::Display &it, esphome::font::Font *font,
                            std::span<const Departure *> visible, int64_t earliest,
                            esphome::Color color, std::string_view prefix, bool fresh) {
  using esphome::Color;
  using esphome::display::TextAlign;
  // Only repaint changed cells to avoid flicker and unnecessary RGB traffic.
  static std::array<std::array<std::string, 3>, departure_rows + 1> previous;
  static std::string label;
  struct Column { int x, width; TextAlign align; };
  constexpr Column columns[] = {{10, 130, TextAlign::TOP_LEFT},
                                {160, 456, TextAlign::TOP_LEFT},
                                {809, 186, TextAlign::TOP_RIGHT}};
  const int advance = font->get_glyphs()[0].advance;
  const int height = it.get_height() / (departure_rows + 1);
  if (fresh) it.fill(Color::BLACK);

  for (size_t row = 0; row < previous.size(); ++row) {
    std::array<std::string_view, 3> cells{};
    char remaining[24];
    if (row == 0) cells = {"Linie", "Fahrtziel", "Abfahrt"};
    else if (row <= visible.size()) {
      const auto &dep = *visible[row - 1];
      const auto minutes = (dep.time - earliest) / 60;
      if (minutes) snprintf(remaining, sizeof(remaining), "%lld Min", static_cast<long long>(minutes));
      cells = {dep.line, stop_label(dep.destination, prefix), minutes ? remaining : "sofort"};
    }

    const int y = row * height + (height - font->get_height()) / 2;
    for (size_t col = 0; col < cells.size(); ++col) {
      const auto &column = columns[col];
      auto &old = previous[row][col];
      if (!fresh && old == cells[col]) continue;
      fit_label(cells[col], column.width / advance, label);
      if (!fresh && old == label) continue;
      if (!fresh && !old.empty()) it.print(column.x, y, font, Color::BLACK, column.align, old.c_str());
      if (!label.empty()) it.print(column.x, y, font, color, column.align, label.c_str());
      old = label;
    }
  }
}
}  // namespace board
