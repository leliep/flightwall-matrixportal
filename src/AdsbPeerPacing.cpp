#include "AdsbPeerPacing.hpp"
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <sys/time.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
namespace AdsbPeerPacing {
namespace {
constexpr uint16_t Port=47753;
SemaphoreHandle_t mutex=nullptr;TaskHandle_t task=nullptr;
AdsbPacing::State state(1);
uint64_t epochMs(){timeval t{};gettimeofday(&t,nullptr);return uint64_t(t.tv_sec)*1000+t.tv_usec/1000;}
void run(void*){
 WiFiUDP udp;bool bound=false;IPAddress lastIp;uint32_t sent=0;
 for(;;){
  const uint32_t now=millis();const bool connected=WiFi.status()==WL_CONNECTED;const IPAddress ip=WiFi.localIP();
  if(!connected || (bound&&ip!=lastIp)){if(bound)udp.stop();bound=false;}
  if(connected&&!bound){bound=udp.begin(Port)==1;if(bound)lastIp=ip;}
  xSemaphoreTake(mutex,portMAX_DELAY);state.online(bound,now);xSemaphoreGive(mutex);
  if(bound){
   for(unsigned count=0;count<8;++count){int bytes=udp.parsePacket();if(bytes<=0)break;
    const IPAddress remote=udp.remoteIP();const uint16_t port=udp.remotePort();
    AdsbPacing::Beacon b;bool valid=port==Port&&bytes==int(AdsbPacing::BeaconBytes)&&udp.read(reinterpret_cast<uint8_t*>(&b),AdsbPacing::BeaconBytes)==int(AdsbPacing::BeaconBytes);udp.flush();
    const IPAddress mask=WiFi.subnetMask();for(unsigned i=0;i<4;++i)valid&=(remote[i]&mask[i])==(ip[i]&mask[i]);
    if(valid){xSemaphoreTake(mutex,portMAX_DELAY);state.receive(b,now);xSemaphoreGive(mutex);}
   }
   if(uint32_t(now-sent)>=1000){sent=now;AdsbPacing::Beacon b;
    xSemaphoreTake(mutex,portMAX_DELAY);b=state.beacon(now);xSemaphoreGive(mutex);
    IPAddress mask=WiFi.subnetMask();IPAddress broadcast;
    for(unsigned i=0;i<4;++i)broadcast[i]=ip[i]|uint8_t(~mask[i]);
    if(udp.beginPacket(broadcast,Port)){udp.write(reinterpret_cast<const uint8_t*>(&b),AdsbPacing::BeaconBytes);udp.endPacket();}
   }
  }
  vTaskDelay(pdMS_TO_TICKS(50));
 }
}
}
bool begin(){if(mutex)return task;state=AdsbPacing::State(ESP.getEfuseMac(),esp_random());mutex=xSemaphoreCreateMutex();return mutex&&xTaskCreatePinnedToCore(run,"adsb-pace",4096,nullptr,tskIDLE_PRIORITY,&task,0)==pdPASS;}
AdsbPacing::Snapshot snapshot(){if(!mutex)return {};xSemaphoreTake(mutex,portMAX_DELAY);auto s=state.snapshot(millis(),epochMs());xSemaphoreGive(mutex);return s;}
bool acquire(){if(!task)return false;xSemaphoreTake(mutex,portMAX_DELAY);bool ok=state.acquire(millis(),epochMs());xSemaphoreGive(mutex);return ok;}
void limited(uint32_t seconds){if(!mutex)return;xSemaphoreTake(mutex,portMAX_DELAY);state.limited(millis(),seconds);xSemaphoreGive(mutex);}
void success(){if(!mutex)return;xSemaphoreTake(mutex,portMAX_DELAY);state.success(millis());xSemaphoreGive(mutex);}
uint32_t stackFreeBytes(){return task?uxTaskGetStackHighWaterMark(task)*sizeof(StackType_t):0;}
}
