#include "../firmware/efa.h"
#include <cassert>

int main() {
  JsonDocument doc;
  auto error = deserializeJson(doc, R"({
    "locations": [
      {"type":"stop","id":"a","name":"Markt"},
      {"type":"stop","id":"b","name":"Markt Ost"}
    ],
    "stopEvents":[
      {"departureTimeEstimated":"2026-11-27T11:04:00Z","departureTimePlanned":"2026-11-27T11:00:00Z",
       "transportation":{"number":"A","destination":{"name":"Süd"}}},
      {"departureTimePlanned":"2026-11-27T11:02:00Z","transportation":{"number":"","disassembledName":"B","destination":{"name":"West"}}},
      {"realtimeStatus":["TRIP_CANCELLED"],"departureTimePlanned":"2026-11-27T11:01:00Z",
       "transportation":{"number":"C","destination":{"name":"Nord"}}}
    ]})");
  assert(!error);
  auto root = doc.as<JsonObject>();
  assert(board::find_stop(root["locations"], "Markt").ambiguous);
  assert(board::find_stop(root["locations"], "b").selected.name == "Markt Ost");
  std::vector<board::Departure> rows;
  assert(board::read_departures(root, rows));
  assert(rows.size() == 2 && rows[0].line == "B" && rows[1].line == "A");
  assert(!board::read_departures(JsonObject{}, rows) && rows.size() == 2);
  root["stopEvents"].to<JsonArray>();
  assert(board::read_departures(root, rows) && rows.empty());
}
