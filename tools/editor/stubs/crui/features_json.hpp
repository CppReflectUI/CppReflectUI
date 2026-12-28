#pragma once

// Editor stub of crui/features_json.hpp: the features and journeys of a program as one JSON document.

#include "features.hpp"

#include <string>

namespace crui {

/// The features in the struct `Features` and the journeys in the struct `Journeys`, as one JSON document
/// that ends with a line break. Its form is docs/reference/features.schema.json.
template <class Features, class Journeys>
std::string features_json() {
  return {};
}

}  // namespace crui
