// The board's Wi-Fi: one network, whose name and password the board keeps, and text fetched over HTTPS.

#pragma once

#include <cstddef>
#include <cstdint>
#include <ctime>
#include <optional>
#include <span>

namespace board {

// Starts Wi-Fi and joins the network the board keeps, if it keeps one. It joins again when the link is lost, after
// a pause that grows to a minute while the network is out of reach.
bool start_net();

// Keeps the network's name and password on the board (in its NVS, not encrypted) and joins it, also while the
// board still tries to join another. It does not wait for the network. Neither is written to the console.
void join(const char* name, const char* password);

// Whether the board has an address on the network.
bool online();

// Fetches `url` over HTTPS, checked against the certificates ESP-IDF ships, into `into`, and says how many
// bytes came. Nothing when the board is not online, the server does not say 200, or the answer does not fit.
// It waits for the answer: call it from a task that may wait.
std::optional<std::size_t> fetch(const char* url, std::span<char> into);

// Several fetches over HTTPS under a name the server is told (its User-Agent), over one connection while
// the server keeps it. A fetch waits for its answer: use a session from a task that may wait.
class session {
 public:
  explicit session(const char* agent) : agent_(agent) {}
  ~session();
  session(const session&)            = delete;
  session& operator=(const session&) = delete;

  // Fetches `url` into `into` and says how many bytes came. Nothing when the board is not online, the
  // server does not say 200, or the answer does not fit. With `since` the server is asked to send the file
  // only if it changed after that time: one that did not is answered with 304 and no bytes.
  std::optional<std::size_t> get(const char* url, std::span<std::uint8_t> into,
                                 std::optional<std::time_t> since = std::nullopt);

  // The status of the last answer, and 0 when none came: the board was not online, or no connection was made
  // or it broke.
  int answered() const { return status_; }

  // For the client's events: takes a piece of the answer.
  void take(const void* piece, std::size_t bytes);

 private:
  void forget();  // ends the connection
  std::optional<std::size_t> ask(const char* url, std::span<std::uint8_t> into,
                                 std::optional<std::time_t> since);  // one request

  const char* agent_;
  void* client_ = nullptr;
  std::span<std::uint8_t> into_;
  std::size_t came_ = 0;
  bool fits_        = true;
  int status_       = 0;
};

}  // namespace board
