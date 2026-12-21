// The map of where the watch is: its tiles are fetched from OpenStreetMap while the map is open, the watch
// is online and knows its place.

#pragma once

// Starts the task that fetches. It asks only for the nine tiles around the place, one after another over
// one connection, keeps what it fetched, and says on the console only how many tiles it asks for.
bool follow_the_map();

// For the task that draws, at each look: says whether the map is open, and draws tiles that came.
void show_the_map(bool open);
