#include "hardware_checks.hpp"

#include "hardware_file.hpp"

#include <amoled_175.hpp>
#include <card.hpp>
#include <net.hpp>
#include <phone.hpp>
#include <place.hpp>
#include <power.hpp>
#include <steps.hpp>

#include <crui/crui.hpp>
#include <crui/scenario.hpp>

#include <array>
#include <cstdint>
#include <cstdio>
#include <span>
#include <string_view>

namespace hardware {
namespace {

using namespace crui::units;

// How often a check looks whether what it waits for has come.
constexpr crui::duration looks_every = 250 * ms;
// A network in reach is joined well within this; the board's own pause before a second try is longer.
constexpr crui::duration joins_within = 40'000 * ms;
// The receiver says a whole report each second: three are enough to hear one.
constexpr crui::duration reports_within = 3'000 * ms;

std::uint32_t now_ms() { return board::since_start().ms; }

// How the checks went so far: one that could not run is left, and is no failure.
struct tally {
  int ran  = 0;
  int held = 0;
  int left = 0;

  void take(const crui::scenario& one) {
    if (one.was_skipped()) return void(++left);
    ++ran;
    held += one.succeeded() ? 1 : 0;
  }
};

// Says the result of a check and counts it.
void close(crui::scenario& one, tally& so_far) {
  one.done();
  so_far.take(one);
}

void power(void (*say)(std::string_view), tally& so_far) {
  crui::scenario s{"The power chip answers", say, {.name = "hardware_power"}};
  s.step("Ask the power chip on the touch chip's bus");
  s.expect("It answers", board::start_power());
  close(s, so_far);
}

void motion(void (*say)(std::string_view), tally& so_far) {
  crui::scenario s{"The motion chip counts steps", say, {.name = "hardware_motion"}};
  s.step("Start the step counter of the motion chip");
  s.expect("The chip answers", board::start_steps());
  close(s, so_far);
}

bool write_the_file() {
  static std::array<std::uint8_t, check_bytes> block;
  fill(block);
  std::FILE* file = std::fopen(check_file, "wb");
  if (file == nullptr) return false;
  const bool whole = std::fwrite(block.data(), 1, block.size(), file) == block.size();
  return (std::fclose(file) == 0) && whole;
}

bool read_the_file() {
  static std::array<std::uint8_t, check_bytes + 1> block;  // one more, to see a file that grew
  std::FILE* file = std::fopen(check_file, "rb");
  if (file == nullptr) return false;
  const std::size_t came = std::fread(block.data(), 1, block.size(), file);
  std::fclose(file);
  return came_back(std::span{block}.first(came));
}

bool the_file_is_gone() {
  std::FILE* file = std::fopen(check_file, "rb");
  if (file == nullptr) return true;
  std::fclose(file);
  return false;
}

void card(void (*say)(std::string_view), tally& so_far) {
  crui::scenario s{"The card keeps a file", say, {.name = "hardware_card"}};
  if (!board::start_card()) {
    s.skipped("no card the board reads is in the slot");
    return so_far.take(s);
  }
  s.step("Write a file of the check's own name");
  s.expect("The whole file was written", write_the_file());
  s.step("Read it back");
  s.expect("It holds what was written", read_the_file());
  s.step("Delete it");
  s.expect("The card took the deletion", std::remove(check_file) == 0);
  s.expect("The file is gone", the_file_is_gone());
  close(s, so_far);
}

crui::task<> receiver(void (*say)(std::string_view), tally& so_far) {
  crui::scenario s{"The satellite receiver talks", say, {.name = "hardware_receiver"}};
  s.step("Start the receiver");
  if (!s.expect("A receiver answers on its bus", board::start_place())) co_return close(s, so_far);
  s.step("Listen for three seconds");
  co_await crui::sleep(reports_within);
  s.measure("satellites heard", board::heard(), "satellites");  // none indoors is no failure
  close(s, so_far);
}

crui::task<> wifi(void (*say)(std::string_view), tally& so_far) {
  crui::scenario s{"The board joins its saved network", say, {.name = "hardware_wifi"}};
  s.step("Start Wi-Fi with the network the board keeps");
  if (!s.expect("The radio starts", board::start_net())) co_return close(s, so_far);
  const std::uint32_t began = now_ms();
  while (!board::online() && now_ms() - began < static_cast<std::uint32_t>(joins_within.ms))
    co_await crui::sleep(looks_every);
  s.measure("time to an address", now_ms() - began, "ms");
  s.expect("The board has an address", board::online());
  close(s, so_far);
}

void phone(void (*say)(std::string_view), tally& so_far) {
  crui::scenario s{"The link to a phone starts", say, {.name = "hardware_phone"}};
  s.step("Start the Bluetooth link, which only announces the watch");
  s.expect("The radio starts", board::start_phone());
  close(s, so_far);
}

}  // namespace

crui::task<> check_the_parts(void (*say)(std::string_view line)) {
  tally so_far;
  power(say, so_far);
  motion(say, so_far);
  card(say, so_far);
  co_await receiver(say, so_far);
  co_await wifi(say, so_far);
  phone(say, so_far);
  crui::scenario all{"the hardware", say};
  all.step("Every check of the board's parts that makes no sound ran");
  all.measure("checks", so_far.ran, "run");
  all.measure("checks left out", so_far.left, "left");
  all.expect("Every check held", so_far.held == so_far.ran);
  all.done();
}

}  // namespace hardware
