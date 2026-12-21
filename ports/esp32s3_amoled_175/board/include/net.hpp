// The board's Wi-Fi: one network, whose name and password the board keeps, and text fetched over HTTPS.

#pragma once

#include <cstddef>
#include <optional>
#include <span>

namespace board {

// Starts Wi-Fi and joins the network the board keeps, if it keeps one. It joins again when the link is lost.
bool start_net();

// Keeps the network's name and password on the board (in its NVS, not encrypted) and joins it. Neither is
// written to the console.
void join(const char* name, const char* password);

// Whether the board has an address on the network.
bool online();

// Fetches `url` over HTTPS, checked against the certificates ESP-IDF ships, into `into`, and says how many
// bytes came. Nothing when the board is not online, the server does not say 200, or the answer does not fit.
// It waits for the answer: call it from a task that may wait.
std::optional<std::size_t> fetch(const char* url, std::span<char> into);

}  // namespace board
