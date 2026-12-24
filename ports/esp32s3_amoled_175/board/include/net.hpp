// The board's Wi-Fi: the networks around it and the few it knows, and text fetched over HTTPS.

#pragma once

#include "networks.hpp"

#include <cstddef>
#include <cstdint>
#include <ctime>
#include <optional>
#include <span>
#include <string_view>

namespace board {

// Starts Wi-Fi. It joins the strongest network the board knows, and joins again when the link is lost, after a
// pause that grows to a minute while none is in reach.
bool start_net();

// Joins a network by the number `take_the_networks` told, also while the board still tries another. An empty
// password is for one that is open or known. The board keeps the name and the password (in its NVS, not
// encrypted) once it was joined, and never writes them to the console.
void join(std::uint32_t id, const char* password);
// The same for one that is told by name, out of reach or not: it is kept at once.
void join(const char* name, const char* password);
void forget_network(std::uint32_t id);

// Looks around, which takes a few seconds: what it finds comes with `take_the_networks`.
void look_for_networks();
// The networks as they stand, if anything changed since the last call.
bool take_the_networks(told_networks& into);

// Whether the board has an address on the network.
bool online();

// Fetches `url` over HTTPS, checked against the certificates ESP-IDF ships, into `into`, and says how many
// bytes came. Nothing when the board is not online, the server does not say 200, or the answer does not fit.
// It waits for the answer: call it from a task that may wait.
std::optional<std::size_t> fetch(const char* url, std::span<char> into);

// The same for an answer that may be larger than the memory: `take` gets it in pieces, with `to`. Gives the
// server's status, or 0 when no answer came or it was cut: `take` may have had some of it then. The address is a
// secret that no line of the console names. A server may send the request on, but only over HTTPS.
int fetch_long(const char* url, void (*take)(void* to, std::string_view piece), void* to);

// Several fetches over HTTPS under a name the server is told (its User-Agent), over one connection while
// the server keeps it. A fetch waits for its answer: use a session from a task that may wait. A server that sends
// a request on is not followed, so what is posted reaches the named server only: the answer is its status, 30x.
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

  // Sends `json` to `url` and takes the answer as `get` does. What is secret belongs in `json`, never in `url`.
  std::optional<std::size_t> post(const char* url, std::string_view json, std::span<std::uint8_t> into);

  // The status of the last answer, and 0 when none came: the board was not online, or no connection was made
  // or it broke.
  int answered() const { return status_; }

  // For the client's events: takes a piece of the answer.
  void take(const void* piece, std::size_t bytes);

 private:
  void forget();  // ends the connection
  // One request: with `json` it is sent, without it is asked for.
  std::optional<std::size_t> ask(const char* url, std::span<std::uint8_t> into, std::optional<std::time_t> since,
                                 std::string_view json);
  std::optional<std::size_t> ask_again_if_closed(const char* url, std::span<std::uint8_t> into,
                                                 std::optional<std::time_t> since, std::string_view json);

  const char* agent_;
  void* client_ = nullptr;
  std::span<std::uint8_t> into_;
  std::size_t came_ = 0;
  bool fits_        = true;
  int status_       = 0;
};

}  // namespace board
