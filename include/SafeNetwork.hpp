#pragma once
#include <IPAddress.h>

namespace SafeNetwork {
// Non-TCPIP application tasks only. lwIP marshals this synchronous call to its
// core thread, and owns the asynchronous DNS callback lifetime internally.
int resolveIPv4(const char* hostname, IPAddress& result);
// Server strings must remain alive (the application passes static literals).
void configureTime(const char* timezone, const char* primary, const char* secondary);
} // namespace SafeNetwork
