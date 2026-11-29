#pragma once

#include <cstring>
#include "board_logic.h"
#include "esphome/core/preferences.h"

namespace board {
struct StationRecord {
  char id[81]{};
  char name[121]{};
};
inline StationRecord station_record;

inline auto station_preference() {
  return esphome::global_preferences->make_preference<StationRecord>(0x48414C53U, true);
}

inline const char *store_station(const std::string &id, const std::string &name) {
  StationRecord next;
  if (!has_stop(id, name) || id.size() >= sizeof(next.id) || name.size() >= sizeof(next.name) ||
      id.find(char(0)) != id.npos || name.find(char(0)) != name.npos)
    return "Haltestellen-ID oder Name ungültig oder zu lang.";
  id.copy(next.id, id.size());
  name.copy(next.name, name.size());
  if (!station_preference().save(&next) || !esphome::global_preferences->sync())
    return "Haltestelle konnte nicht gespeichert werden.";
  station_record = next;
  return nullptr;
}

inline void restore_station(const std::string &legacy_id, const std::string &legacy_name) {
  StationRecord stored;
  if (station_preference().load(&stored) && stored.id[80] == 0 && stored.name[120] == 0 &&
      has_stop(stored.id, stored.name)) {
    station_record = stored;
  } else if (has_stop(legacy_id, legacy_name)) {
    if (const auto *error = store_station(legacy_id, legacy_name)) ESP_LOGW("station", "%s", error);
  }
}
}  // namespace board
