#pragma once

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace board {
inline constexpr uint64_t setup_window_ms = 10 * 60 * 1000;
inline constexpr uint32_t setup_time_left(uint64_t uptime_ms) {
  return uptime_ms < setup_window_ms ? static_cast<uint32_t>(setup_window_ms - uptime_ms) : 0;
}

inline constexpr std::string_view whitespace = " \t\r\n";

inline std::string_view trim(std::string_view text) {
  const auto first = text.find_first_not_of(whitespace);
  if (first == text.npos) return {};
  return text.substr(first, text.find_last_not_of(whitespace) - first + 1);
}

inline bool has_stop(std::string_view id, std::string_view name) {
  return !trim(id).empty() && !trim(name).empty() &&
         id.find('\0') == id.npos && name.find('\0') == name.npos;
}

inline std::string_view stop_label(std::string_view name, std::string_view prefix) {
  prefix = trim(prefix);
  if (prefix.empty() || !name.starts_with(prefix) || name.size() == prefix.size()) return name;
  // A prefix such as "D-" already ends in a separator.
  if (!prefix.ends_with('-') && whitespace.find(name[prefix.size()]) == whitespace.npos) return name;
  const auto label = trim(name.substr(prefix.size()));
  return label.empty() ? name : label;
}

enum class BootAction { None, Help, Info, Key, FactoryReset };

inline BootAction boot_action(uint32_t held_ms) {
  if (held_ms < 50) return BootAction::None;
  if (held_ms < 1000) return BootAction::Help;
  if (held_ms < 4000) return BootAction::Info;
  if (held_ms < 10000) return BootAction::Key;
  return BootAction::FactoryReset;
}

class Overlay {
 public:
  BootAction active(uint64_t now) const {
    return now < until_ ? action_ : BootAction::None;
  }

  void show(BootAction action, uint64_t now, bool has_key) {
    if (action == BootAction::Help && active(now) == action) action = BootAction::None;
    if (action == BootAction::Key && (!has_key || now >= setup_window_ms)) action = BootAction::Help;
    action_ = action;
    until_ = now + (action == BootAction::Info ? 60000 : 30000);
    if (action == BootAction::Key) until_ = std::min(until_, setup_window_ms);
  }

 private:
  BootAction action_{BootAction::None};
  uint64_t until_{0};
};

// Doto is monospaced. Count UTF-8 characters and reserve the last cell for "…".
inline void fit_label(std::string_view text, size_t columns, std::string &out) {
  out.clear();
  if (!columns) return;
  if (text.size() <= columns) {
    out.assign(text);
    return;
  }
  size_t count = 0, last = 0;
  for (size_t i = 0; i < text.size(); ++i) {
    if ((static_cast<unsigned char>(text[i]) & 0xc0) == 0x80) continue;
    if (++count > columns) {
      out.assign(text.substr(0, last));
      out += "…";
      return;
    }
    last = i;
  }
  out.assign(text);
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
  while (!csv.empty()) {
    const auto comma = csv.find(',');
    const auto token = trim(csv.substr(0, comma));
    if (!token.empty() && token == line) return true;
    if (comma == csv.npos) break;
    csv.remove_prefix(comma + 1);
  }
  return false;
}

inline int64_t earliest_departure(int64_t now, int walk_minutes) {
  return now + walk_minutes * 60;
}

// The caller supplies departures sorted by effective departure time.
inline std::span<const Departure *> visible(const std::vector<Departure> &rows, int64_t earliest,
    std::string_view include, std::string_view exclude, std::span<const Departure *> output) {
  const bool has_include_filter = include.find_first_not_of(" ,\t\r\n") != include.npos;
  size_t count = 0;
  for (const auto &row : rows) {
    if (count >= output.size()) break;
    if (row.time < earliest || listed(exclude, row.line)) continue;
    if (has_include_filter && !listed(include, row.line)) continue;
    output[count++] = &row;
  }
  return output.first(count);
}

inline bool night(int hour, int start, int end) {
  return start <= end ? hour >= start && hour < end : hour >= start || hour < end;
}

inline std::string encode(std::string_view input) {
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
