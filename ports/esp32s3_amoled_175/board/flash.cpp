#include "flash.hpp"

#include <esp_log.h>
#include <nvs.h>
#include <nvs_flash.h>

namespace board {
namespace {
constexpr const char* tag = "flash";
}  // namespace

flash::flash(const char* space) : space_{space} {
  if (nvs_flash_init() != ESP_OK) ESP_LOGE(tag, "nothing is kept between starts");
}

std::optional<std::int32_t> flash::read(const char* key) const {
  nvs_handle_t store = 0;
  if (nvs_open(space_, NVS_READONLY, &store) != ESP_OK) return std::nullopt;
  std::int32_t number = 0;
  const bool found    = nvs_get_i32(store, key, &number) == ESP_OK;
  nvs_close(store);
  if (!found) return std::nullopt;
  return number;
}

bool flash::write(const char* key, std::int32_t number) const {
  nvs_handle_t store = 0;
  if (nvs_open(space_, NVS_READWRITE, &store) != ESP_OK) return false;
  const bool kept = nvs_set_i32(store, key, number) == ESP_OK && nvs_commit(store) == ESP_OK;
  nvs_close(store);
  if (!kept) ESP_LOGW(tag, "%s was not kept", key);
  return kept;
}

}  // namespace board
