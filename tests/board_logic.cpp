#include "../firmware/board_logic.h"
#include <array>
#include <cassert>

int main() {
  using namespace board;
  auto width = [](const std::string &s) {
    return std::count_if(s.begin(), s.end(), [](unsigned char c) { return (c & 0xc0) != 0x80; });
  };
  assert(fit_label("Köln", 5, width) == "Köln");
  assert(fit_label("Köln Hauptbahnhof", 3, width) == "Kö…");
  assert(fit_label("Köln Hauptbahnhof", 2, width) == "K…");
  assert(fit_label("Köln", 0, width).empty());
  assert(utc_seconds("1970-01-02T01:02:03Z") == 90123);
  assert(utc_seconds("2026-02-30T00:00:00Z") == -1);
  assert(utc_seconds("2026-01-01T12:00:00") == -1);
  assert(encode("Hbf & Süd") == "Hbf%20%26%20S%C3%BCd");
  assert(night(23, 23, 5) && night(0, 23, 5) && !night(5, 23, 5));
  assert(night(14, 13, 17) && !night(14, 13, 13));
  std::vector<Departure> rows{{"1","A",119},{"11","B",120},{"1","C",120},{"2","D",180}};
  std::array<const Departure *, 5> slots{};
  auto result = visible(rows, 60, 1, " 1, 2 ", "2", slots);
  assert(result.size() == 1 && result.front()->destination == "C");
  assert(visible(rows, 60, 1, "\r\n, ", "", slots).size() == 3);
  assert(visible(rows, 60, 1, "", "", std::span(slots).first(1)).front()->line == "11");
}
