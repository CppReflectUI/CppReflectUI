// The weather of where the watch is, fetched while it is online and knows its place.

#pragma once

#include "forecast.hpp"

#include <optional>

// Starts the task that fetches. It asks Open-Meteo for the place made coarse (about a kilometre), four times
// an hour, and says on the console only whether an answer was read.
bool follow_the_weather();

// What was fetched since the last call, for the task that draws.
std::optional<forecast::weather> take_the_weather();
