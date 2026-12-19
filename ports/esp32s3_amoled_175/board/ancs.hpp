// Apple's Notification Center Service, as phone.cpp uses it. Everything here runs in the Bluetooth host's task.

#pragma once

#include <host/ble_hs.h>

#include <cstdint>

namespace board::ancs {

// Looks for the service on the connected iPhone and subscribes to it.
void start(std::uint16_t connection);

// A notification of the phone, if `handle` is one of the service's.
void received(std::uint16_t handle, const os_mbuf* data);

// The connection is gone, and what it told with it.
void stop();

}  // namespace board::ancs
