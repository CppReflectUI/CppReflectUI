// A host check of the tile files, in a folder of its own.
#include "tile_store.hpp"
#include <array>
#include <cstdio>
#include <filesystem>
int main() {
  using watch::tile;
  const char* root = "board_tile_store_files";
  std::filesystem::remove_all(root);
  std::array<std::uint8_t, 8> into{};
  const tile there{.zoom = 15, .x = 100, .y = 200};
  if (tile_store::read(root, there, into)) return 1;
  const std::array<std::uint8_t, 4> first{1, 2, 3, 4}, second{5, 6, 7, 8};
  if (!tile_store::keep(root, there, first)) return 2;
  if (tile_store::read(root, there, into) != 4u || into[0] != 1 || into[3] != 4) return 3;
  if (!tile_store::keep(root, there, second)) return 4;
  if (tile_store::read(root, there, into) != 4u || into[0] != 5) return 5;
  if (tile_store::read(root, tile{.zoom = 15, .x = 100, .y = 201}, into)) return 6;
  // A file larger than the room for it is not read in part.
  std::array<std::uint8_t, 3> small{};
  if (tile_store::read(root, there, small)) return 7;
  if (std::filesystem::exists("board_tile_store_files/NEW.TMP")) return 8;
  if (tile_store::keep("board_tile_store_no/such/folder", there, first)) return 9;
  std::puts("ok");
  return 0;
}
