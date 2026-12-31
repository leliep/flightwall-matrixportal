#pragma once
#include "AdsbPacing.hpp"
namespace AdsbPeerPacing {
bool begin();
bool acquire();
void limited(uint32_t retryAfterSeconds);
void success();
AdsbPacing::Snapshot snapshot();
uint32_t stackFreeBytes();
}
