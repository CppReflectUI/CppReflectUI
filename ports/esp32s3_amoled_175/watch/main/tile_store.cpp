#include "tile_store.hpp"

#include <array>
#include <cstdio>
#include <sys/stat.h>

namespace tile_store {
namespace {

// Every name is a short one (eight characters, a dot and three), which every FAT reads.
constexpr std::size_t longest_path = 64;
constexpr ::mode_t folder_rights   = 0777;
using path = std::array<char, longest_path>;

// The path of the tile's file, and with `levels` of 1 or 2 that of its zoom's or its column's folder.
path of(const char* root, const watch::tile& which, int levels) {
  path out{};
  const long x = which.x, y = which.y;
  if (levels == 1) std::snprintf(out.data(), out.size(), "%s/%d", root, which.zoom);
  else if (levels == 2) std::snprintf(out.data(), out.size(), "%s/%d/%ld", root, which.zoom, x);
  else std::snprintf(out.data(), out.size(), "%s/%d/%ld/%ld.png", root, which.zoom, x, y);
  return out;
}

constexpr int the_file = 3;

bool wrote(const char* to, std::span<const std::uint8_t> file) {
  std::FILE* out = std::fopen(to, "wb");
  if (out == nullptr) return false;
  const bool all = std::fwrite(file.data(), 1, file.size(), out) == file.size();
  return (std::fclose(out) == 0) && all;
}

}  // namespace

std::optional<std::size_t> read(const char* root, const watch::tile& which, std::span<std::uint8_t> into) {
  std::FILE* file = std::fopen(of(root, which, the_file).data(), "rb");
  if (file == nullptr) return std::nullopt;
  const std::size_t came = std::fread(into.data(), 1, into.size(), file);
  const bool whole       = std::fgetc(file) == EOF && !std::ferror(file);
  std::fclose(file);
  return whole && came != 0 ? std::optional{came} : std::nullopt;
}

bool keep(const char* root, const watch::tile& which, std::span<const std::uint8_t> file) {
  ::mkdir(root, folder_rights);  // each may be there already: the write below says whether all are
  ::mkdir(of(root, which, 1).data(), folder_rights);
  ::mkdir(of(root, which, 2).data(), folder_rights);
  path arriving{};
  std::snprintf(arriving.data(), arriving.size(), "%s/NEW.TMP", root);
  if (!wrote(arriving.data(), file)) return false;
  const path to = of(root, which, the_file);
  std::remove(to.data());  // FAT renames onto no file that is there
  return std::rename(arriving.data(), to.data()) == 0;
}

}  // namespace tile_store
