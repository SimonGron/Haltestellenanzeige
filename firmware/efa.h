#pragma once
#include "board_logic.h"
#include <ArduinoJson.h>

namespace board {
inline std::vector<Departure> departures;

inline bool read_departures(JsonObject root, std::vector<Departure> &out) {
  auto events = root["stopEvents"].as<JsonArray>();
  if (events.isNull()) return false;
  std::vector<Departure> fresh;
  for (JsonObject event : events) {
    bool cancelled = false;
    auto statuses = event["realtimeStatus"].as<JsonArray>();
    for (const char *status : statuses)
      if (status && std::string_view(status) == "TRIP_CANCELLED") cancelled = true;
    if (cancelled || (event["isCancelled"] | false)) continue;
    auto vehicle = event["transportation"];
    const char *line = vehicle["number"] | "";
    if (!*line) line = vehicle["disassembledName"] | "";
    const char *target = vehicle["destination"]["name"] | "";
    auto t = utc_seconds(event["departureTimeEstimated"]);
    if (t < 0) t = utc_seconds(event["departureTimePlanned"]);
    if (*line && *target && t >= 0) fresh.push_back({line, target, t});
  }
  std::stable_sort(fresh.begin(), fresh.end(), [](const auto &a, const auto &b) { return a.time < b.time; });
  out.swap(fresh);
  return true;
}

struct Stop { std::string id, name; };
struct StopSelection {
  Stop selected;
  bool ambiguous{};
};

inline StopSelection find_stop(JsonArray locations, const std::string &query) {
  StopSelection result;
  for (JsonObject location : locations) {
    if (std::string_view(location["type"] | "") != "stop") continue;
    const char *id = location["id"] | "";
    const char *name = location["name"] | "";
    if (!*id || !*name) continue;
    if (query == id) return {{id, name}, false};
    if (result.selected.id.empty()) result.selected = {id, name};
    else result.ambiguous = true;
  }
  return result;
}
}  // namespace board
