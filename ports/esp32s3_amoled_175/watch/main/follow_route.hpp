// The route the wearer asked for, fetched while the watch is online.

#pragma once

// Starts the task that fetches. It tells the routing service the exact place of the wearer and of the goal, and
// only for a route the wearer asked for; no line of the console names either.
bool follow_the_route();

// Tells the guidance where the receiver is, gives it the answer that came and takes its next request. For the
// task that draws, once a second.
void pass_the_route_on();
