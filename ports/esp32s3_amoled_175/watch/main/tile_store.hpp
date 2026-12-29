// The map's tiles as files, so that a place seen before shows again after a restart with no network:
// <root>/<zoom>/<x>/<y>.png, the files as the server sent them, and an index beside them of when each was
// fetched and last shown. The store holds at most so many bytes and lets the tile shown longest ago go
// first. Nothing here knows the board, so a desk checks it.

#pragma once

#include "tiles.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace tile_store {

// A time in seconds since 1970, and 0 when it is not known: the watch's clock was not set.
using seconds = std::uint32_t;

// How long a stored tile is shown before the server is asked whether it changed: the time OpenStreetMap's
// tile policy asks a tile to be kept when nothing else says.
inline constexpr seconds fresh_for = std::chrono::seconds{std::chrono::days{7}}.count();

// The mark OpenStreetMap's servers give a tile's file (HTTP's ETag): the MD5 of the file as 32 small hex
// digits in quotes. A stored file needs no kept mark: it is worked out from the file when the server is asked.
inline constexpr std::size_t digest_bytes = 16;
inline constexpr std::size_t mark_length  = 2 * digest_bytes + 2;
struct file_mark {
  char text[mark_length];
  // A view of a mark that has a name: one of a temporary would outlive it.
  operator std::string_view() const& { return {text, mark_length}; }
  operator std::string_view() const&& = delete;
};
file_mark mark_of(std::span<const std::uint8_t, digest_bytes> md5);

// What the index keeps of one tile.
struct entry {
  std::int32_t zoom;
  std::int32_t x;
  std::int32_t y;
  std::uint32_t bytes;
  seconds fetched;
  seconds shown;
};

class store {
 public:
  // `room` holds the index: it bounds the number of tiles as `most_bytes` bounds their size.
  store(const char* root, std::span<entry> room, std::uint64_t most_bytes)
      : root_(root), room_(room), most_bytes_(most_bytes) {}

  // Reads the index, or without one makes it from the files that are there, whose age is then unknown.
  void open();

  // Reads the tile's file into `into`, notes that it was shown at `now`, and says its bytes. Nothing when it
  // is not stored or does not fit. A file that the index does not list, as after a restart before the index
  // was written, is listed with an unknown age.
  std::optional<std::size_t> read(const watch::tile& which, std::span<std::uint8_t> into, seconds now);

  // Stores the tile's file, under another name first: a restart that cuts the write leaves no half tile. The
  // tiles shown longest ago go until it fits. False when a step fails, as with no card.
  bool keep(const watch::tile& which, std::span<const std::uint8_t> file, seconds now);

  // When the stored tile is due for asking the server whether it has another file: the time it was fetched,
  // more than `fresh_for` ago, or 0 for a time that is not known. Nothing while it is fresh, not stored, or
  // `now` is unknown.
  std::optional<seconds> due(const watch::tile& which, seconds now) const;

  // The tile is on the screen: it is not the next to go. For one that is shown from memory, with no read.
  void shown(const watch::tile& which, seconds now);

  // The server said that the stored tile has not changed.
  void renewed(const watch::tile& which, seconds now);

  // Writes the index if it changed since it was last written.
  void save();

  std::size_t tiles() const { return count_; }
  // Of them, the ones whose time of fetching is not known.
  std::size_t of_unknown_age() const;

 private:
  entry* find(const watch::tile& which) const;
  void add(const entry& one);
  void forget(entry& gone);  // out of the index, not off the card
  void make_room(std::uint64_t bytes);
  std::uint64_t held() const;
  bool load();
  void scan();
  void scan_zoom(int zoom);
  void scan_column(int zoom, std::int32_t x);

  const char* root_;
  std::span<entry> room_;
  std::uint64_t most_bytes_;
  std::size_t count_ = 0;
  bool changed_      = false;
};

}  // namespace tile_store
