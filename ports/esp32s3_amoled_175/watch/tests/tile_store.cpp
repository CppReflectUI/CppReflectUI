// A host check of the tile files, in a folder of its own.
#include "tile_store.hpp"
#include <array>
#include <cstdio>
#include <filesystem>
#include <string_view>

namespace {

using tile_store::entry;
using tile_store::fresh_for;
using watch::tile;

constexpr const char* root = "board_tile_store_files";
constexpr tile one{.zoom = 15, .x = 100, .y = 200}, two{.zoom = 15, .x = 100, .y = 201},
  three{.zoom = 14, .x = 50, .y = 100};
constexpr std::array<std::uint8_t, 4> first{1, 2, 3, 4}, second{5, 6, 7, 8};
constexpr std::uint64_t room_for_two = 8;
constexpr tile_store::seconds then = 1'000'000;

std::array<std::uint8_t, 8> into{};

int stores_and_reads() {
  std::array<entry, 8> index{};
  tile_store::store store{root, index, room_for_two};
  store.open();
  if (store.read(one, into, then)) return 1;
  if (!store.keep(one, first, then)) return 2;
  if (store.read(one, into, then) != 4u || into[0] != 1 || into[3] != 4) return 3;
  if (!store.keep(one, second, then) || store.tiles() != 1) return 4;
  if (store.read(one, into, then) != 4u || into[0] != 5) return 5;
  std::array<std::uint8_t, 3> small{};
  if (store.read(one, small, then)) return 6;
  if (std::filesystem::exists("board_tile_store_files/NEW.TMP")) return 7;
  return 0;
}

int asks_again_after_a_week() {
  std::array<entry, 8> index{};
  tile_store::store store{root, index, room_for_two};
  store.open();  // no index was written: the file is found, and its age is not known
  if (store.tiles() != 1 || store.of_unknown_age() != 1 || store.due(one, then) != 0u) return 11;
  if (store.due(one, 0) || store.due(two, then)) return 12;
  store.renewed(one, then);
  if (store.of_unknown_age() != 0) return 16;
  if (store.due(one, then + fresh_for)) return 13;
  if (store.due(one, then + fresh_for + 1) != then) return 14;
  store.save();
  std::array<entry, 8> read_back{};
  tile_store::store again{root, read_back, room_for_two};
  again.open();
  if (again.tiles() != 1 || again.due(one, then)) return 15;
  return 0;
}

// A restart before the index was written leaves a file that the index does not list.
int lists_a_file_it_did_not_know() {
  std::array<entry, 8> index{};
  tile_store::store writer{root, index, 100};
  writer.open();
  if (!writer.keep(three, first, then)) return 17;  // and no save
  std::array<entry, 8> read_back{};
  tile_store::store store{root, read_back, 100};
  store.open();
  if (store.tiles() != 1 || !store.read(three, into, then) || store.tiles() != 2) return 18;
  if (store.due(three, then) != 0u) return 19;
  std::remove("board_tile_store_files/14/50/100.png");
  return 0;
}

// A tile fetched from OpenStreetMap on 2026-12-29: its ETag was the MD5 of its file, written like this.
int writes_the_mark_as_the_server_does() {
  constexpr std::array<std::uint8_t, tile_store::digest_bytes> md5{0x27, 0x2c, 0xd1, 0x0b, 0xc9, 0x99, 0x68, 0xd4,
                                                                  0x86, 0xda, 0x38, 0x00, 0x93, 0x1d, 0x40, 0xb1};
  const tile_store::file_mark mark = tile_store::mark_of(md5);
  return std::string_view{mark} == R"("272cd10bc99968d486da3800931d40b1")" ? 0 : 41;
}

int lets_the_tile_shown_longest_ago_go() {
  std::array<entry, 8> index{};
  tile_store::store store{root, index, room_for_two};
  store.open();
  if (!store.keep(two, first, then + 1)) return 21;
  if (!store.read(one, into, then + 2)) return 22;  // the first is now the newer of the two
  if (!store.keep(three, first, then + 3)) return 23;
  if (store.tiles() != 2 || store.read(two, into, then) || !store.read(one, into, then)) return 24;
  std::array<entry, 1> small{};
  tile_store::store narrow{root, small, room_for_two};
  narrow.open();
  if (narrow.tiles() != 1) return 25;
  return 0;
}

}  // namespace

int main() {
  std::filesystem::remove_all(root);
  if (const int wrong = stores_and_reads()) return wrong;
  if (const int wrong = asks_again_after_a_week()) return wrong;
  if (const int wrong = lists_a_file_it_did_not_know()) return wrong;
  if (const int wrong = lets_the_tile_shown_longest_ago_go()) return wrong;
  if (const int wrong = writes_the_mark_as_the_server_does()) return wrong;
  std::array<entry, 2> index{};
  tile_store::store nowhere{"board_tile_store_no/such/folder", index, room_for_two};
  if (nowhere.keep(one, first, then)) return 30;
  std::puts("ok");
  return 0;
}
