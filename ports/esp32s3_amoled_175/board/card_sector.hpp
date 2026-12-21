// What the first sector of a card says of the card, for a card whose file system the board does not read.
// Nothing here knows the board: the compiler runs the checks below.

#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace board {

inline constexpr std::size_t sector_bytes = 512;

// What a card holds, as far as its first sector tells.
enum class card_holds : std::uint8_t {
  nothing,        // no boot sector and no partition table
  exfat,          // an exFAT volume with no partition table
  exfat_or_ntfs,  // a partition of the type the two share
  guid_table,     // a GUID partition table, behind its protective partition
  fat,            // a FAT partition, which the board reads when it is sound
  another,
};

namespace card_sector {

// Every boot sector and every master boot record ends with these two bytes.
inline constexpr std::size_t signature_at = 510;
inline constexpr std::array<std::uint8_t, 2> signature{0x55, 0xAA};
// A boot sector names its file system after its jump.
inline constexpr std::size_t name_at        = 3;
inline constexpr std::string_view exfat_name = "EXFAT   ";
// The type of the first of the four partitions of a master boot record.
inline constexpr std::size_t first_type_at        = 446 + 4;
inline constexpr std::uint8_t exfat_or_ntfs_type  = 0x07;
inline constexpr std::uint8_t guid_protective_type = 0xEE;
inline constexpr std::array<std::uint8_t, 6> fat_types{0x01, 0x04, 0x06, 0x0B, 0x0C, 0x0E};

constexpr bool has(std::span<const std::uint8_t, sector_bytes> sector, std::size_t at, std::string_view text) {
  return std::ranges::equal(sector.subspan(at, text.size()), text,
                            [](std::uint8_t byte, char c) { return byte == static_cast<std::uint8_t>(c); });
}

constexpr card_holds of_type(std::uint8_t type) {
  if (type == exfat_or_ntfs_type) return card_holds::exfat_or_ntfs;
  if (type == guid_protective_type) return card_holds::guid_table;
  return std::ranges::find(fat_types, type) != fat_types.end() ? card_holds::fat : card_holds::another;
}

}  // namespace card_sector

constexpr card_holds what_holds(std::span<const std::uint8_t, sector_bytes> sector) {
  using namespace card_sector;
  if (!std::ranges::equal(sector.subspan(signature_at, signature.size()), signature)) return card_holds::nothing;
  if (has(sector, name_at, exfat_name)) return card_holds::exfat;
  return of_type(sector[first_type_at]);
}

namespace card_sector {

// A sector of zeros with the given bytes written at the given places, for the checks. The bytes are a
// literal's, so they outlive every use.
struct written {
  std::size_t at;
  std::string_view bytes;
};
constexpr card_holds holds(std::initializer_list<written> all) {
  std::array<std::uint8_t, sector_bytes> sector{};
  for (const written& w : all)
    std::ranges::transform(w.bytes, sector.begin() + static_cast<std::ptrdiff_t>(w.at),
                           [](char c) { return static_cast<std::uint8_t>(c); });
  return what_holds(sector);
}
inline constexpr written ends_as_a_sector{signature_at, "\x55\xAA"};

static_assert(holds({}) == card_holds::nothing);
static_assert(holds({{name_at, exfat_name}}) == card_holds::nothing, "a name with no signature is no boot sector");
static_assert(holds({ends_as_a_sector, {name_at, exfat_name}}) == card_holds::exfat);
static_assert(holds({ends_as_a_sector, {first_type_at, "\x07"}}) == card_holds::exfat_or_ntfs);
static_assert(holds({ends_as_a_sector, {first_type_at, "\xEE"}}) == card_holds::guid_table);
static_assert(holds({ends_as_a_sector, {first_type_at, "\x0C"}}) == card_holds::fat);
static_assert(holds({ends_as_a_sector, {first_type_at, "\x0B"}}) == card_holds::fat);
static_assert(holds({ends_as_a_sector, {first_type_at, "\x83"}}) == card_holds::another);
static_assert(holds({ends_as_a_sector}) == card_holds::another, "an empty partition table holds nothing we know");

}  // namespace card_sector

}  // namespace board
