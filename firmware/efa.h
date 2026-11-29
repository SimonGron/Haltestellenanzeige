#pragma once
#include "board_logic.h"
#include <ArduinoJson.h>

namespace board {
struct DepartureFeed {
  std::vector<Departure> rows;
  // The display caches these views. Only use string literals here.
  std::string_view status{"Warte auf Abfahrten"};
  bool refresh{true};

  void reconnected() {
    failures = 0;
    refresh = true;
  }

  bool start_if_due(uint32_t now) {
    // Retry twice before returning to the normal one-minute interval.
    constexpr uint32_t delay_ms[] = {60000, 3000, 8000, 60000};
    if (!refresh && now - last_attempt < delay_ms[failures]) return false;
    refresh = false;
    last_attempt = now;
    return true;
  }

  bool receive(std::string_view body, JsonDocument &doc);

  void failed(uint32_t now) {
    last_attempt = now;
    if (failures < 3) ++failures;
    if (failures == 3) status = "VRR ohne Antwort";
  }

 private:
  uint32_t last_attempt{0};
  unsigned failures{0};
};
inline DepartureFeed feed;

inline bool cancelled(JsonObject event) {
  if (event["isCancelled"] | false) return true;
  auto statuses = event["realtimeStatus"].as<JsonArray>();
  for (const char *status : statuses)
    if (status && std::string_view(status) == "TRIP_CANCELLED") return true;
  return false;
}

// Keep only the fields needed for the board, even for large VRR responses.
inline bool DepartureFeed::receive(std::string_view body, JsonDocument &doc) {
  JsonDocument filter;
  auto fields = filter["stopEvents"][0].to<JsonObject>();
  fields["realtimeStatus"] = true;
  fields["isCancelled"] = true;
  fields["departureTimeEstimated"] = true;
  fields["departureTimePlanned"] = true;
  fields["transportation"]["number"] = true;
  fields["transportation"]["disassembledName"] = true;
  fields["transportation"]["destination"]["name"] = true;
  if (filter.overflowed() || deserializeJson(doc, body, DeserializationOption::Filter(filter))) return false;
  auto events = doc["stopEvents"].as<JsonArray>();
  if (events.isNull()) return false;

  // Keep the last board on errors. Reuse its storage only after validation.
  rows.clear();
  rows.reserve(std::min<size_t>(events.size(), 50));
  for (JsonObject event : events) {
    if (cancelled(event)) continue;
    auto vehicle = event["transportation"];
    const char *line = vehicle["number"] | "";
    if (!*line) line = vehicle["disassembledName"] | "";
    const char *target = vehicle["destination"]["name"] | "";
    auto t = utc_seconds(event["departureTimeEstimated"]);
    if (t < 0) t = utc_seconds(event["departureTimePlanned"]);
    if (*line && *target && t >= 0) rows.push_back({line, target, t});
  }
  std::stable_sort(rows.begin(), rows.end(), [](const auto &a, const auto &b) { return a.time < b.time; });
  failures = 0;
  status = {};
  return true;
}

inline JsonArray parse_locations(const std::string &body, JsonDocument &doc) {
  JsonDocument filter;
  auto fields = filter["locations"][0].to<JsonObject>();
  fields["type"] = true;
  fields["id"] = true;
  fields["name"] = true;
  if (filter.overflowed() || deserializeJson(doc, body, DeserializationOption::Filter(filter))) return {};
  return doc["locations"].as<JsonArray>();
}

// Own the strings after the HTTP response and its JSON document are gone.
struct StopChoice {
  std::string id, name;
};

inline const StopChoice *lookup_stop(const std::vector<StopChoice> &stops, std::string_view id) {
  for (const auto &stop : stops)
    if (stop.id == id) return &stop;
  return nullptr;
}

inline std::vector<StopChoice> stop_choices(JsonArray locations, std::string_view query) {
  std::vector<StopChoice> stops;
  for (JsonObject location : locations) {
    if (location["type"].as<std::string_view>() != "stop") continue;
    const auto id = location["id"].as<std::string_view>();
    const auto name = location["name"].as<std::string_view>();
    if (!has_stop(id, name) || id.size() > 80 || name.size() > 120) continue;
    if (id == query) return {{std::string(id), std::string(name)}};
    if (stops.size() < 30 && !lookup_stop(stops, id))
      stops.push_back({std::string(id), std::string(name)});
  }
  return stops;
}

inline std::string stop_option(const StopChoice &stop) {
  return stop.name + " · " + encode(stop.id);
}
}  // namespace board
