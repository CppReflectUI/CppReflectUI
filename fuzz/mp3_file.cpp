// Fuzz target for the MP3 file reader of the board (ports/esp32s3_amoled_175/board/mp3_file.cpp): a card's
// file is input from outside.
//
// The reader is plain C++, so this target is built with Clang and libFuzzer:
//   clang++ -std=c++23 -g -O1 -fsanitize=fuzzer,address,undefined -Iports/esp32s3_amoled_175/board/include
//       fuzz/mp3_file.cpp ports/esp32s3_amoled_175/board/mp3_file.cpp -o build/fuzz/mp3_file   (one command line)
//   build/fuzz/mp3_file fuzz/corpus/mp3 -max_total_time=60
//
// Beyond "no crash, no sanitizer report" it checks that the texts end inside their room and that the sound it
// says it found lies inside the file.

#include "mp3_file.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace {

void require(bool ok) {
  if (!ok) __builtin_trap();
}

class in_memory final : public board::file_bytes {
 public:
  explicit in_memory(std::span<const std::uint8_t> all) : all_(all) {}
  std::size_t read(std::uint64_t at, std::span<std::uint8_t> to) override {
    if (at >= all_.size()) return 0;
    const std::size_t count = std::min<std::size_t>(to.size(), all_.size() - static_cast<std::size_t>(at));
    std::copy_n(all_.begin() + static_cast<std::ptrdiff_t>(at), count, to.begin());
    return count;
  }

 private:
  std::span<const std::uint8_t> all_;
};

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  in_memory file{{data, size}};
  const auto facts = board::read_mp3(file, size);
  if (!facts) return 0;
  require(facts->title.back() == 0 && facts->artist.back() == 0);
  require(facts->sound_from < facts->sound_to && facts->sound_to <= size);
  require(facts->length.count() >= 0);
  return 0;
}
