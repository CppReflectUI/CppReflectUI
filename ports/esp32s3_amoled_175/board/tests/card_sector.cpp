// A host check of what a card's first sector tells. The header's static_asserts are the checks of each
// kind; here one sector is written at run time, so that the reading is not only the compiler's.
#include "card_sector.hpp"
#include <array>
#include <cstdio>
#include <cstring>
int main() {
  using board::card_holds;
  namespace at = board::card_sector;
  std::array<std::uint8_t, board::sector_bytes> sector{};
  if (board::what_holds(sector) != card_holds::nothing) return 1;
  std::memcpy(&sector[at::signature_at], at::signature.data(), at::signature.size());
  std::memcpy(&sector[at::name_at], at::exfat_name.data(), at::exfat_name.size());
  if (board::what_holds(sector) != card_holds::exfat) return 2;
  sector[at::name_at]       = 0;
  sector[at::first_type_at] = at::guid_protective_type;
  if (board::what_holds(sector) != card_holds::guid_table) return 3;
  std::puts("ok");
  return 0;
}
