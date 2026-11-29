#include "../firmware/board_logic.h"
#include <array>
#include <cassert>

using namespace board;

static_assert(setup_time_left(0) == 600000);
static_assert(setup_time_left(120000) == 480000);
static_assert(setup_time_left(599999) == 1);
static_assert(setup_time_left(600000) == 0);
static_assert(setup_time_left(600001) == 0);
static_assert(setup_time_left(1ULL << 32) == 0);

void test_labels() {
  assert(trim(" \tKöln Hbf\r\n") == "Köln Hbf");
  assert(!has_stop(" \t", "Markt") && !has_stop("123", "\r\n"));
  assert(stop_label("Essen  Hbf ", " Essen ") == "Hbf");
  assert(stop_label("Essenheim", "Essen") == "Essenheim");
  assert(stop_label("Essen ", "Essen") == "Essen ");
  assert(stop_label("D-Hbf", "D-") == "Hbf");
  assert(listed(" , 11, 1 , ", "1") && !listed("11", "1"));
  assert(!listed(", ,", ""));
  std::string label;
  fit_label("Köln", 5, label);
  assert(label == "Köln");
  fit_label("Köln", 4, label);
  assert(label == "Köln");
  fit_label("Köln Hauptbahnhof", 3, label);
  assert(label == "Kö…");
  fit_label("Köln Hauptbahnhof", 2, label);
  assert(label == "K…");
  fit_label("Köln", 1, label);
  assert(label == "…");
  fit_label("Köln", 0, label);
  assert(label.empty());
}

void test_boot_button() {
  assert(boot_action(49) == BootAction::None);
  assert(boot_action(50) == BootAction::Help && boot_action(999) == BootAction::Help);
  assert(boot_action(1000) == BootAction::Info && boot_action(3999) == BootAction::Info);
  assert(boot_action(4000) == BootAction::Key && boot_action(9999) == BootAction::Key);
  assert(boot_action(10000) == BootAction::FactoryReset);
  Overlay overlay;
  overlay.show(BootAction::Help, 100, true);
  assert(overlay.active(100) == BootAction::Help);
  overlay.show(BootAction::Help, 200, true);
  assert(overlay.active(200) == BootAction::None);
  overlay.show(BootAction::Info, 1000, true);
  assert(overlay.active(60999) == BootAction::Info && overlay.active(61000) == BootAction::None);
  overlay.show(BootAction::Key, 70000, false);
  assert(overlay.active(70000) == BootAction::Help);
  overlay.show(BootAction::Key, 80000, true);
  assert(overlay.active(109999) == BootAction::Key && overlay.active(110000) == BootAction::None);
  overlay.show(BootAction::Key, 599000, true);
  assert(overlay.active(599999) == BootAction::Key && overlay.active(600000) == BootAction::None);
  overlay.show(BootAction::Key, 600000, true);
  assert(overlay.active(600000) == BootAction::Help);
}

void test_visible_departures() {
  const auto earliest = earliest_departure(60, 1);
  assert(earliest == 120 && earliest_departure(60, 0) == 60);
  std::vector<Departure> rows{{"1","A",119},{"11","B",120},{"1","C",120},{"2","D",180}};
  std::array<const Departure *, 5> slots{};
  auto result = visible(rows, earliest, " 1, 2 ", "2", slots);
  assert(result.size() == 1 && result.front()->destination == "C");
  assert(visible(rows, earliest, "\r\n, ", "", slots).size() == 3);
  assert(visible(rows, earliest, "", "", std::span(slots).first(1)).front()->line == "11");
}

int main() {
  test_labels();
  test_boot_button();
  test_visible_departures();
  assert(utc_seconds("1970-01-02T01:02:03Z") == 90123);
  assert(utc_seconds("2026-02-30T00:00:00Z") == -1);
  assert(utc_seconds("2026-01-01T12:00:00") == -1);
  assert(encode("Hbf & Süd") == "Hbf%20%26%20S%C3%BCd");
  assert(night(23, 23, 5) && night(0, 23, 5) && !night(5, 23, 5));
  assert(night(14, 13, 17) && !night(14, 13, 13));
}
