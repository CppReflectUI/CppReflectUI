#include "calendar_link.hpp"

#include "fixed_rtos.hpp"
#include "link_text.hpp"

#include <esp_attr.h>
#include <esp_log.h>
#include <nvs.h>

#include <atomic>
#include <cstdio>
#include <cstring>
#include <mutex>

namespace board {
namespace {

constexpr const char* tag      = "calendar";
constexpr const char* kept_in  = "calendar";
constexpr const char* link_key = "link";

constinit std::atomic<unsigned> links_told{0};
constinit fixed_mutex guard;
EXT_RAM_BSS_ATTR char copy[link_bytes];  // of the link in the flash, under the guard

void put_the_copy(const char (&link)[link_bytes]) {
  const std::lock_guard held{guard};
  std::memcpy(copy, link, sizeof copy);
}

void say(const char* what) { ESP_LOGI(tag, "%s", what); }

esp_err_t write(nvs_handle_t store, const char* link) {
  if (*link != 0) return nvs_set_str(store, link_key, link);
  const esp_err_t gone = nvs_erase_key(store, link_key);
  return gone == ESP_ERR_NVS_NOT_FOUND ? ESP_OK : gone;
}

bool keep(const char* link) {
  nvs_handle_t store = 0;
  if (nvs_open(kept_in, NVS_READWRITE, &store) != ESP_OK) return false;
  const bool kept = write(store, link) == ESP_OK && nvs_commit(store) == ESP_OK;
  nvs_close(store);
  return kept;
}

}  // namespace

void keep_the_calendar_link(const char* link) {
  char whole[link_bytes]{};
  if (*link != 0) {
    const auto rest = after_the_scheme(link);
    const std::size_t room = sizeof whole - secure_scheme.size();
    if (!rest || rest->size() >= room) return say("that is no link the watch can keep");
    std::snprintf(whole, sizeof whole, "%s%s", secure_scheme.data(), rest->data());
  }
  if (!keep(whole)) return say("the link was not kept");
  say(*whole != 0 ? "a link is kept" : "the link is forgotten");
  put_the_copy(whole);
  ++links_told;
}

bool start_calendar_link() {
  nvs_handle_t store = 0;
  if (nvs_open(kept_in, NVS_READONLY, &store) != ESP_OK) return false;
  char found[link_bytes]{};
  std::size_t room  = sizeof found;
  const bool is_kept = nvs_get_str(store, link_key, found, &room) == ESP_OK;
  nvs_close(store);
  if (is_kept) put_the_copy(found);
  return is_kept;
}

bool read_the_calendar_link(std::span<char, link_bytes> into) {
  {
    const std::lock_guard held{guard};
    std::memcpy(into.data(), copy, into.size());
  }
  return into[0] != 0;
}

unsigned calendar_links_told() { return links_told; }

}  // namespace board
