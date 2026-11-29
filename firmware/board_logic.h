#pragma once

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace board {
inline constexpr uint64_t setup_window_ms = 10 * 60 * 1000;
inline constexpr uint64_t overlay_duration_ms = 30 * 1000;
inline constexpr std::string_view whitespace = " \t\r\n";

inline bool has_stop(std::string_view id, std::string_view name) {
  return id.find_first_not_of(whitespace) != id.npos && name.find_first_not_of(whitespace) != name.npos;
}

inline std::string_view stop_label(std::string_view name, std::string_view prefix) {
  const auto first = prefix.find_first_not_of(whitespace);
  if (first == prefix.npos) return name;
  prefix = prefix.substr(first, prefix.find_last_not_of(whitespace) - first + 1);
  if (!name.starts_with(prefix) || name.size() == prefix.size()) return name;
  // A prefix such as "D-" already ends in a separator.
  if (!prefix.ends_with('-') && whitespace.find(name[prefix.size()]) == whitespace.npos) return name;
  const auto start = name.find_first_not_of(whitespace, prefix.size());
  if (start == name.npos) return name;
  return name.substr(start, name.find_last_not_of(whitespace) - start + 1);
}

enum class BootAction { None, Help, Info, Key, FactoryReset };

inline BootAction boot_action(uint32_t held_ms) {
  if (held_ms < 50) return BootAction::None;
  if (held_ms < 1000) return BootAction::Help;
  if (held_ms < 4000) return BootAction::Info;
  if (held_ms < 10000) return BootAction::Key;
  return BootAction::FactoryReset;
}

inline BootAction active_overlay(uint8_t selected, uint64_t until, uint64_t now) {
  if (now >= until) return BootAction::None;
  const auto overlay = static_cast<BootAction>(selected);
  return overlay == BootAction::Key && now >= setup_window_ms ? BootAction::None : overlay;
}

// Keep UTF-8 characters intact when shortening a label to its pixel budget.
template<class Measure>
inline std::string fit_label(const std::string &text, int available, Measure width) {
  if (width(text) <= available) return text;
  std::string prefix;
  for (size_t i = 0; i < text.size();) {
    size_t next = i + 1;
    while (next < text.size() && (static_cast<unsigned char>(text[next]) & 0xc0) == 0x80) ++next;
    auto candidate = text.substr(0, next);
    if (width(candidate + "…") > available) break;
    prefix = std::move(candidate);
    i = next;
  }
  return prefix.empty() && width("…") > available ? "" : prefix + "…";
}

struct Departure {
  std::string line;
  std::string destination;
  int64_t time;
};

inline int64_t utc_seconds(const char *value) {
  using namespace std::chrono;
  int y, m, d, h, min, sec, end = 0;
  if (!value || std::sscanf(value, "%4d-%2d-%2dT%2d:%2d:%2dZ%n",
      &y, &m, &d, &h, &min, &sec, &end) != 6 || end != 20 || value[end]) return -1;
  const year_month_day date{year{y}, month{unsigned(m)}, day{unsigned(d)}};
  if (!date.ok() || h < 0 || h > 23 || min < 0 || min > 59 || sec < 0 || sec > 59) return -1;
  return duration_cast<seconds>(sys_days{date}.time_since_epoch()).count() + h*3600 + min*60 + sec;
}

inline bool listed(std::string_view csv, std::string_view line) {
  size_t start = 0;
  while (start < csv.size()) {
    const auto end = csv.find(',', start);
    const auto token = csv.substr(start, end - start);
    const auto first = token.find_first_not_of(whitespace);
    if (first != std::string::npos &&
        token.substr(first, token.find_last_not_of(whitespace) - first + 1) == line) return true;
    if (end == std::string::npos) break;
    start = end + 1;
  }
  return false;
}

// The caller supplies departures sorted by effective departure time.
inline std::span<const Departure *> visible(const std::vector<Departure> &rows, int64_t now,
    int walk, const std::string &include, const std::string &exclude, std::span<const Departure *> output) {
  const bool has_include_filter = include.find_first_not_of(" ,\t\r\n") != std::string::npos;
  size_t count = 0;
  for (const auto &row : rows) {
    if (count >= output.size()) break;
    if (row.time < now + walk*60 || listed(exclude, row.line)) continue;
    if (has_include_filter && !listed(include, row.line)) continue;
    output[count++] = &row;
  }
  return output.first(count);
}

inline bool night(int hour, int start, int end) {
  return start <= end ? hour >= start && hour < end : hour >= start || hour < end;
}

inline std::string encode(const std::string &input) {
  static constexpr char hex[] = "0123456789ABCDEF";
  std::string result;
  for (unsigned char c : input) {
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
        c == '-' || c == '.' || c == '_' || c == '~') result += c;
    else { result += '%'; result += hex[c >> 4]; result += hex[c & 15]; }
  }
  return result;
}
}  // namespace board
