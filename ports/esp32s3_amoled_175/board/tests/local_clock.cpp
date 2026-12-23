// A desk check of the clock: what each source tells, in every order, with invented times.
#include "local_clock.hpp"

#include <cstdio>
#include <optional>

namespace {

using namespace std::chrono_literals;
using board::local_clock;

int failures = 0;
void check(bool ok, int line) {
  if (!ok) std::printf("local_clock.cpp:%d: check failed\n", line), ++failures;
}
#define CHECK(what) check((what), __LINE__)

constexpr local_clock::seconds noon{1'900'000'800};  // a universal time

void nothing_told_is_no_time() {
  local_clock c;
  CHECK(!c.local(5s) && !c.zone() && !c.knows_universal());
  c.told_zone(1h);
  CHECK(!c.local(5s));
}

void a_server_needs_a_zone() {
  local_clock c;
  c.told_universal(noon, 10s);
  CHECK(c.knows_universal() && !c.local(10s));
  c.told_zone(1h);
  CHECK(c.local(10s) == noon + 1h);
  CHECK(c.local(70s) == noon + 1h + 60s);
  c.told_zone(-9h - 30min);
  CHECK(c.local(10s) == noon - 9h - 30min);
}

void a_phone_alone_is_enough() {
  local_clock c;
  c.told_local(noon + 2h, 10s);
  CHECK(c.local(40s) == noon + 2h + 30s);
  CHECK(!c.zone() && !c.knows_universal());
}

// The phone is a few seconds off, and the zone is still whole.
void a_phone_and_a_server_tell_the_zone() {
  local_clock phone_first;
  phone_first.told_local(noon + 5h + 45min + 4s, 10s);
  phone_first.told_universal(noon + 90s, 100s);
  CHECK(phone_first.zone() == 5h + 45min);
  CHECK(phone_first.local(100s) == noon + 90s + 5h + 45min);

  local_clock server_first;
  server_first.told_universal(noon, 10s);
  server_first.told_local(noon - 3h - 30min - 3s, 10s);
  CHECK(server_first.zone() == -3h - 30min);
}

// Summer time begins: the weather service says so, and the phone's old time does not take it back.
void an_old_phone_changes_no_newer_zone() {
  local_clock c;
  c.told_local(noon + 1h, 10s);
  c.told_universal(noon, 10s);
  c.told_zone(2h);
  c.told_universal(noon + 3600s, 3610s);
  CHECK(c.zone() == 2h);
  c.told_local(noon + 1h + 3600s, 3610s);
  CHECK(c.zone() == 1h);
}

void a_zone_that_no_place_has_is_ignored() {
  local_clock c;
  c.told_universal(noon, 0s);
  c.told_zone(1h);
  for (const local_clock::seconds wrong : {-12h - 1s, 14h + 1s, 9999h + 0s}) c.told_zone(wrong);
  CHECK(c.zone() == 1h);
  c.told_local(noon + 48h, 0s);  // a phone whose date is wrong
  CHECK(c.zone() == 1h && c.local(0s) == noon + 1h);
  c.told_zone(14h);
  CHECK(c.zone() == 14h);
  c.told_zone(-12h);
  CHECK(c.zone() == -12h);
}

}  // namespace

int main() {
  nothing_told_is_no_time();
  a_server_needs_a_zone();
  a_phone_alone_is_enough();
  a_phone_and_a_server_tell_the_zone();
  an_old_phone_changes_no_newer_zone();
  a_zone_that_no_place_has_is_ignored();
  if (failures == 0) std::puts("ok");
  return failures;
}
