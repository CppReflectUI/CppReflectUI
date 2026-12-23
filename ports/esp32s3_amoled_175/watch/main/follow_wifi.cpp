#include "follow_wifi.hpp"

#include "drawable.hpp"
#include "wifi.hpp"

#include <esp_attr.h>
#include <net.hpp>

#include <algorithm>
#include <array>
#include <meta>
#include <span>
#include <utility>

namespace {

// The board knows no screen and the watch no board, so each has its own word for how it stands with a network. The
// compiler holds the two lists together: the same names in the same order.
consteval bool same_enumerators(std::meta::info a, std::meta::info b) {
  return std::ranges::equal(std::meta::enumerators_of(a), std::meta::enumerators_of(b), {},
                            std::meta::identifier_of, std::meta::identifier_of);
}
static_assert(same_enumerators(^^board::net_is, ^^watch::wifi_is), "a state of a network was added on one side only");
static_assert(board::most_told == watch::most_networks);

EXT_RAM_BSS_ATTR board::told_networks around;
EXT_RAM_BSS_ATTR std::array<std::array<char, watch::wifi_name_bytes>, board::most_told> names;

// The screens copy the names.
void show(const board::told_networks& told) {
  std::array<watch::wifi_told, board::most_told> rows{};
  for (std::size_t i = 0; i < told.count; ++i) {
    const board::told_network& one = told.all[i];
    drawable(board::text_of(one.name), names[i]);
    rows[i] = {.id    = {one.id},
               .name  = names[i].data(),
               .is    = static_cast<watch::wifi_is>(std::to_underlying(one.is)),
               .bars  = one.bars,
               .known = one.known,
               .open  = one.open};
  }
  watch::set_wifi(std::span{rows}.first(told.count), told.looking);
}

}  // namespace

void follow_the_wifi() {
  if (board::take_the_networks(around)) show(around);
  const watch::wifi_wishes wishes = watch::take_wifi_wishes();
  if (wishes.look) board::look_for_networks();
  if (wishes.forget) board::forget_network(wishes.forget->value);
  if (wishes.join) board::join(wishes.join->id.value, wishes.join->password);
}
