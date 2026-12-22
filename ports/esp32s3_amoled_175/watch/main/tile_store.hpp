// The map's tiles as files, so that a place seen before shows again after a restart with no network:
// <root>/<zoom>/<x>/<y>.png, the files as the server sent them. Nothing here knows the board, so a desk
// checks it.

#pragma once

#include "tiles.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace tile_store {

// Reads the tile's file into `into` and says its bytes. Nothing when it is not stored or does not fit.
std::optional<std::size_t> read(const char* root, const watch::tile& which, std::span<std::uint8_t> into);

// Stores the tile's file, under another name first: a restart that cuts the write leaves no half tile. False
// when a step fails, as with no card.
bool keep(const char* root, const watch::tile& which, std::span<const std::uint8_t> file);

}  // namespace tile_store
