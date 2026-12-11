#include "SafeNetwork.hpp"
#include <lwip/netdb.h>
#include <esp_sntp.h>
#include <cstdlib>
#include <ctime>

namespace SafeNetwork {
int resolveIPv4(const char* hostname, IPAddress& result) {
  result = IPAddress(static_cast<uint32_t>(0));
  if (!hostname || !*hostname) return 0;
  // Preserve the Arduino IPv4-only contract and avoid DNS for numeric addresses.
  IPAddress literal;
  if (literal.fromString(hostname)) {
    if (!static_cast<uint32_t>(literal)) return 0;
    result = literal;
    return 1;
  }
  addrinfo hints{};
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  addrinfo* addresses = nullptr;
  const int status = lwip_getaddrinfo(hostname, nullptr, &hints, &addresses);
  bool found = false;
  if (status == 0) {
    for (const addrinfo* address = addresses; address; address = address->ai_next) {
      if (address->ai_family != AF_INET || !address->ai_addr ||
          address->ai_addrlen < sizeof(sockaddr_in)) continue;
      const auto* ipv4 = reinterpret_cast<const sockaddr_in*>(address->ai_addr);
      if (!ipv4->sin_addr.s_addr) continue;
      result = IPAddress(ipv4->sin_addr.s_addr);
      found = true; break;
    }
  }
  if (addresses) lwip_freeaddrinfo(addresses);
  return found ? 1 : 0;
}

void configureTime(const char* timezone, const char* primary, const char* secondary) {
  // The esp_ APIs dispatch to the TCPIP thread. Do not use Arduino configTzTime,
  // which calls the raw sntp_* API from the application task in this core version.
  // Queue stop unconditionally, even if a previous asynchronous init is pending.
  esp_sntp_stop();
  esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
  esp_sntp_setservername(0, primary);
  esp_sntp_setservername(1, secondary);
  esp_sntp_setservername(2, nullptr);
  setenv("TZ", timezone, 1);
  tzset();
  esp_sntp_init();
}
} // namespace SafeNetwork

// Cover the calls inside WiFiClient, WiFiClientSecure and MQTT alike. This is a
// static Arduino method: no implicit this parameter. Link checks verify every
// reference uses this shim, and that the unsafe original is not in the image.
extern "C" int __wrap__ZN16WiFiGenericClass10hostByNameEPKcR9IPAddress(
    const char* hostname, IPAddress& result) {
  return SafeNetwork::resolveIPv4(hostname, result);
}
