#include "../firmware/efa.h"
#include <cassert>

void test_response() {
  const std::string body = R"({
    "locations": [
      {"type":"street","id":"c","name":"Marktstraße"},
      {"type":"stop","id":"a\u0000x","name":"Ungültige ID"},
      {"type":"stop","id":"a","name":"Markt","coord":[1,2]},
      {"type":"stop","id":"a","name":"Doppelt"},
      {"type":"stop","id":"b","name":"Markt Ost"},
      {"type":"stop","id":"c","name":"Markt"}
    ],
    "stopEvents":[
      {"departureTimeEstimated":"2026-11-27T11:04:00Z","departureTimePlanned":"2026-11-27T11:00:00Z",
       "transportation":{"number":"A","destination":{"name":"Süd"}}},
      {"departureTimePlanned":"2026-11-27T11:02:00Z","transportation":{"number":"","disassembledName":"B","destination":{"name":"West"}}},
      {"realtimeStatus":["TRIP_CANCELLED"],"departureTimePlanned":"2026-11-27T11:01:00Z",
       "transportation":{"number":"C","destination":{"name":"Nord"}}},
      {"isCancelled":true,"departureTimePlanned":"2026-11-27T11:02:00Z",
       "transportation":{"number":"D","destination":{"name":"Ost"}}}
    ]})";
  JsonDocument doc;
  auto locations = board::parse_locations(body, doc);
  assert(doc["stopEvents"].isNull() && locations[2]["coord"].isNull());
  auto stops = board::stop_choices(locations, "Markt");
  assert(stops.size() == 3 && stops[0].name == "Markt" && stops[2].id == "c");
  auto exact = board::stop_choices(locations, "b");
  assert(exact.size() == 1 && exact.front().name == "Markt Ost");
  assert(board::parse_locations("{}", doc).isNull());
  assert(board::lookup_stop(stops, "b")->name == "Markt Ost");
  assert(!board::lookup_stop(stops, "unknown"));
  assert(board::stop_option(stops[1]) == "Markt Ost · b");
  assert(board::stop_option(stops[0]) != board::stop_option(stops[2]));
  assert(board::parse_locations(body.substr(0, body.size() - 3), doc).isNull());
  assert(board::stop_choices(board::parse_locations(R"({"locations":[]})", doc), "a").empty());
  auto many = doc.to<JsonArray>();
  for (int i = 0; i < 32; ++i) {
    auto stop = many.add<JsonObject>();
    stop["type"] = "stop";
    stop["id"] = std::to_string(i);
    stop["name"] = i == 0 ? std::string(121, 'x') : "Platz";
  }
  auto limited = board::stop_choices(many, "Platz");
  assert(limited.size() == 30 && limited.front().id == "1");
  auto last = board::stop_choices(many, "31");
  assert(last.size() == 1 && last.front().id == "31");
  board::DepartureFeed feed;
  assert(feed.receive(body, doc));
  const auto &rows = feed.rows;
  assert(doc["locations"].isNull());
  assert(rows.size() == 2 && rows[0].line == "B" && rows[1].line == "A");
  assert(rows[1].destination == "Süd");
  assert(!feed.receive(body.substr(0, body.size() / 2), doc));
  assert(!feed.receive("{}", doc));
  assert(rows.size() == 2 && rows[0].line == "B" && rows[1].destination == "Süd");
  assert(feed.receive(R"({"stopEvents":[]})", doc) && rows.empty());
}

void test_refresh() {
  board::DepartureFeed feed;
  JsonDocument doc;
  assert(feed.start_if_due(0));
  assert(feed.receive(R"({"stopEvents":[{"departureTimePlanned":"2026-11-27T11:00:00Z",
      "transportation":{"number":"1","destination":{"name":"Markt"}}}]})", doc));
  assert(feed.status.empty() && !feed.start_if_due(59999) && feed.start_if_due(60000));
  feed.failed(61000);
  assert(!feed.start_if_due(63999) && feed.start_if_due(64000));
  feed.failed(65000);
  assert(feed.status.empty() && feed.rows.size() == 1);
  assert(!feed.start_if_due(72999) && feed.start_if_due(73000));
  feed.failed(74000);
  assert(feed.status == "VRR ohne Antwort" && !feed.start_if_due(133999));
  feed.reconnected();
  assert(feed.start_if_due(133999));
  feed.refresh = true;  // Walking time changed during the request.
  assert(feed.receive(R"({"stopEvents":[]})", doc));
  assert(feed.status.empty() && feed.rows.empty() && feed.start_if_due(134000));

  feed = {};
  assert(feed.start_if_due(UINT32_MAX - 1000));
  assert(!feed.start_if_due(58998) && feed.start_if_due(58999));
}

int main() {
  test_response();
  test_refresh();
}
