#include "tile_store.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <string_view>
#include <dirent.h>
#include <sys/stat.h>

namespace tile_store {
namespace {

// Every name is a short one (eight characters, a dot and three), which every FAT reads.
constexpr std::size_t longest_path = 64;
constexpr ::mode_t folder_rights   = 0777;
constexpr std::uint32_t index_mark = 0x31584449;  // "IDX1": the form of the index file
using path = std::array<char, longest_path>;

path folder_of(const char* root, int zoom) {
  path out{};
  std::snprintf(out.data(), out.size(), "%s/%d", root, zoom);
  return out;
}
path folder_of(const char* root, int zoom, std::int32_t x) {
  path out{};
  std::snprintf(out.data(), out.size(), "%s/%d/%ld", root, zoom, static_cast<long>(x));
  return out;
}
path file_of(const char* root, int zoom, std::int32_t x, std::int32_t y) {
  path out{};
  std::snprintf(out.data(), out.size(), "%s/%d/%ld/%ld.png", root, zoom, static_cast<long>(x),
                static_cast<long>(y));
  return out;
}
path named(const char* root, const char* name) {
  path out{};
  std::snprintf(out.data(), out.size(), "%s/%s", root, name);
  return out;
}

// Writes the parts one after another under another name, then gives them the name `to`.
bool replace(const char* root, const path& to, std::span<const std::span<const std::uint8_t>> parts) {
  const path arriving = named(root, "NEW.TMP");
  std::FILE* out      = std::fopen(arriving.data(), "wb");
  if (out == nullptr) return false;
  bool all = true;
  for (const auto part : parts)
    all = all && std::fwrite(part.data(), 1, part.size(), out) == part.size();
  if (std::fclose(out) != 0 || !all) return false;
  std::remove(to.data());  // FAT renames onto no file that is there
  return std::rename(arriving.data(), to.data()) == 0;
}

std::span<const std::uint8_t> bytes_of(const void* what, std::size_t bytes) {
  return {static_cast<const std::uint8_t*>(what), bytes};
}

bool is(const entry& one, const watch::tile& which) {
  return one.zoom == which.zoom && one.x == which.x && one.y == which.y;
}

// Calls `each` with the number that every name in the folder begins with.
template <class Each>
void for_each_number(const char* folder, Each each) {
  DIR* open = ::opendir(folder);
  if (open == nullptr) return;
  while (const ::dirent* found = ::readdir(open)) {
    char* end         = nullptr;
    const long number = std::strtol(found->d_name, &end, 10);
    if (end != found->d_name) each(number);
  }
  ::closedir(open);
}

}  // namespace

file_mark mark_of(std::span<const std::uint8_t, digest_bytes> md5) {
  constexpr std::string_view digits = "0123456789abcdef";
  constexpr int bits_a_digit        = 4;
  constexpr std::uint8_t low_digit  = 0x0f;
  file_mark out{};
  char* at = out.text;
  *at++    = '"';
  for (const std::uint8_t byte : md5) {
    *at++ = digits[byte >> bits_a_digit];
    *at++ = digits[byte & low_digit];
  }
  *at = '"';
  return out;
}

entry* store::find(const watch::tile& which) const {
  const auto used  = room_.first(count_);
  const auto found = std::ranges::find_if(used, [&](const entry& one) { return is(one, which); });
  return found == used.end() ? nullptr : &*found;
}

void store::forget(entry& gone) {
  gone     = room_[--count_];
  changed_ = true;
}

std::uint64_t store::held() const {
  std::uint64_t sum = 0;
  for (const entry& one : room_.first(count_)) sum += one.bytes;
  return sum;
}

// Lets the tiles shown longest ago go until one more of `bytes` bytes fits.
void store::make_room(std::uint64_t bytes) {
  std::uint64_t sum = held();
  while (count_ != 0 && (count_ == room_.size() || sum + bytes > most_bytes_)) {
    entry& oldest = *std::ranges::min_element(room_.first(count_), {}, &entry::shown);
    std::remove(file_of(root_, oldest.zoom, oldest.x, oldest.y).data());
    sum -= oldest.bytes;
    forget(oldest);
  }
}

void store::add(const entry& one) {
  if (count_ == room_.size()) return;
  room_[count_++] = one;
  changed_        = true;
}

std::size_t store::of_unknown_age() const {
  return static_cast<std::size_t>(std::ranges::count(room_.first(count_), seconds{0}, &entry::fetched));
}

std::optional<std::size_t> store::read(const watch::tile& which, std::span<std::uint8_t> into, seconds now) {
  std::FILE* file = std::fopen(file_of(root_, which.zoom, which.x, which.y).data(), "rb");
  if (file == nullptr) return std::nullopt;
  const std::size_t came = std::fread(into.data(), 1, into.size(), file);
  const bool whole       = std::fgetc(file) == EOF && !std::ferror(file);
  std::fclose(file);
  if (!whole || came == 0) return std::nullopt;
  if (find(which) == nullptr)
    add({.zoom = which.zoom, .x = which.x, .y = which.y, .bytes = static_cast<std::uint32_t>(came),
         .fetched = 0, .shown = 0});
  shown(which, now);
  return came;
}

void store::shown(const watch::tile& which, seconds now) {
  if (entry* one = find(which); one != nullptr && now != 0) one->shown = now, changed_ = true;
}

bool store::keep(const watch::tile& which, std::span<const std::uint8_t> file, seconds now) {
  if (entry* old = find(which)) forget(*old);
  make_room(file.size());
  ::mkdir(root_, folder_rights);  // each may be there already: the write below says whether all are
  ::mkdir(folder_of(root_, which.zoom).data(), folder_rights);
  ::mkdir(folder_of(root_, which.zoom, which.x).data(), folder_rights);
  const std::array parts{file};
  if (!replace(root_, file_of(root_, which.zoom, which.x, which.y), parts)) return false;
  add({.zoom    = which.zoom,
       .x       = which.x,
       .y       = which.y,
       .bytes   = static_cast<std::uint32_t>(file.size()),
       .fetched = now,
       .shown   = now});
  return true;
}

std::optional<seconds> store::due(const watch::tile& which, seconds now) const {
  const entry* one = find(which);
  if (one == nullptr || now == 0) return std::nullopt;
  if (one->fetched != 0 && now - one->fetched <= fresh_for) return std::nullopt;
  return one->fetched;
}

void store::renewed(const watch::tile& which, seconds now) {
  if (entry* one = find(which)) one->fetched = now, changed_ = true;
}

bool store::load() {
  std::FILE* file = std::fopen(named(root_, "INDEX.BIN").data(), "rb");
  if (file == nullptr) return false;
  std::uint32_t mark = 0;
  const bool known   = std::fread(&mark, sizeof mark, 1, file) == 1 && mark == index_mark;
  if (known) count_ = std::fread(room_.data(), sizeof(entry), room_.size(), file);
  std::fclose(file);
  return known;
}

void store::scan_column(int zoom, std::int32_t x) {
  for_each_number(folder_of(root_, zoom, x).data(), [&](long y) {
    struct ::stat found {};
    if (::stat(file_of(root_, zoom, x, static_cast<std::int32_t>(y)).data(), &found) != 0) return;
    add({.zoom    = zoom,
         .x       = x,
         .y       = static_cast<std::int32_t>(y),
         .bytes   = static_cast<std::uint32_t>(found.st_size),
         .fetched = 0,
         .shown   = 0});
  });
}

void store::scan_zoom(int zoom) {
  for_each_number(folder_of(root_, zoom).data(),
                  [&](long x) { scan_column(zoom, static_cast<std::int32_t>(x)); });
}

void store::scan() {
  for_each_number(root_, [&](long zoom) { scan_zoom(static_cast<int>(zoom)); });
}

void store::open() {
  count_ = 0;
  if (!load()) scan();
}

void store::save() {
  if (!changed_) return;
  const std::array parts{bytes_of(&index_mark, sizeof index_mark), bytes_of(room_.data(), count_ * sizeof(entry))};
  changed_ = !replace(root_, named(root_, "INDEX.BIN"), parts);
}

}  // namespace tile_store
