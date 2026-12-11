#!/usr/bin/env python3
"""Compile the real DNS/NTP shim against a deterministic TCPIP worker.
Exercise concurrent HTTP/HTTPS/MQTT-style lookups, errors and resolver ownership.
"""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
headers={
'IPAddress.h':r'''#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
class IPAddress{uint32_t value_=0;public:
 IPAddress()=default;explicit IPAddress(uint32_t value):value_(value){}
 operator uint32_t()const{return value_;}
 bool fromString(const char*text){if(std::strncmp(text,"partial.",8)==0){value_=123;return false;}unsigned a,b,c,d;char extra;
  if(std::sscanf(text,"%u.%u.%u.%u%c",&a,&b,&c,&d,&extra)!=4||a>255||b>255||c>255||d>255)return false;
  uint8_t bytes[]={uint8_t(a),uint8_t(b),uint8_t(c),uint8_t(d)};std::memcpy(&value_,bytes,4);return true;}
};''',
'lwip/netdb.h':r'''#pragma once
#include <netdb.h>
int lwip_getaddrinfo(const char*,const char*,const addrinfo*,addrinfo**);
void lwip_freeaddrinfo(addrinfo*);
''',
'esp_sntp.h':r'''#pragma once
#include <cstdint>
enum esp_sntp_operatingmode_t{ESP_SNTP_OPMODE_POLL};
bool esp_sntp_enabled();void esp_sntp_stop();void esp_sntp_init();
void esp_sntp_setoperatingmode(esp_sntp_operatingmode_t);
void esp_sntp_setservername(uint8_t,const char*);
'''}
code=r'''
#include "SafeNetwork.hpp"
#include <lwip/netdb.h>
#include <esp_sntp.h>
#include <cassert>
#include <atomic>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <future>
#include <mutex>
#include <memory>
#include <queue>
#include <string>
#include <thread>
#include <vector>
std::thread::id coreId;std::mutex queueMutex;std::condition_variable queueReady;
std::queue<std::function<void()>> queue;bool stopping=false;
std::atomic<int>queries{0},allocated{0},freed{0},ntpCalls{0};
bool enabled=false;int starts=0,stops=0;std::string servers[3];
void postToCore(std::function<void()> function){
 assert(std::this_thread::get_id()!=coreId);
 {std::lock_guard<std::mutex>lock(queueMutex);queue.push(function);}queueReady.notify_one();
}
void onCore(std::function<void()> function){
 assert(std::this_thread::get_id()!=coreId);
 auto done=std::make_shared<std::promise<void>>();auto finished=done->get_future();
 {std::lock_guard<std::mutex>lock(queueMutex);queue.push([function,done]{assert(std::this_thread::get_id()==coreId);function();done->set_value();});}
 queueReady.notify_one();finished.get();
}
addrinfo* address(int family,uint32_t value){
 auto*a=(addrinfo*)std::calloc(1,sizeof(addrinfo));a->ai_family=family;a->ai_addrlen=sizeof(sockaddr_in);
 a->ai_addr=(sockaddr*)std::calloc(1,sizeof(sockaddr_storage));
 reinterpret_cast<sockaddr_in*>(a->ai_addr)->sin_addr.s_addr=value;++allocated;return a;
}
int lwip_getaddrinfo(const char*host,const char*service,const addrinfo*hints,addrinfo**out){
 assert(!service&&hints->ai_family==AF_INET&&hints->ai_socktype==SOCK_STREAM);++queries;
 int status=0;onCore([&]{
  std::string name(host);
  if(name=="fail.invalid"||name=="partial.invalid"){status=EAI_NONAME;*out=nullptr;return;}
  if(name=="allocation.invalid"){status=EAI_MEMORY;*out=nullptr;return;}
  if(name=="empty.example"){*out=nullptr;return;}
  uint32_t value=0x0100007f;
  if(name=="https.example")value=0x0200007f;
  if(name=="mqtt.example")value=0x0300007f;
  *out=address(AF_INET,name=="zero.example"?0:value);
  if(name=="ipv6.example")(*out)->ai_family=AF_INET6;
  if(name=="short.example")(*out)->ai_addrlen=1;
  if(name=="null.example"){std::free((*out)->ai_addr);(*out)->ai_addr=nullptr;}
  if(name=="chain.example"){(*out)->ai_family=AF_INET6;(*out)->ai_next=address(AF_INET,value);}
  if(name=="partial-error.invalid")status=EAI_MEMORY;
 });return status;
}
void lwip_freeaddrinfo(addrinfo*a){while(a){auto*next=a->ai_next;std::free(a->ai_addr);std::free(a);++freed;a=next;}}
bool esp_sntp_enabled(){bool result;onCore([&]{++ntpCalls;result=enabled;});return result;}
void esp_sntp_stop(){postToCore([&]{++ntpCalls;enabled=false;++stops;});}
void esp_sntp_init(){postToCore([&]{++ntpCalls;assert(servers[0]=="pool.ntp.org"&&servers[1]=="time.cloudflare.com"&&servers[2].empty());enabled=true;++starts;});}
void esp_sntp_setoperatingmode(esp_sntp_operatingmode_t mode){postToCore([mode]{++ntpCalls;assert(mode==ESP_SNTP_OPMODE_POLL);});}
void esp_sntp_setservername(uint8_t index,const char*name){onCore([&]{++ntpCalls;assert(index<3);servers[index]=name?name:"";});}
extern "C" int __wrap__ZN16WiFiGenericClass10hostByNameEPKcR9IPAddress(const char*,IPAddress&);
int main(){
 std::promise<void> ready;auto started=ready.get_future();
 std::thread tcpip([&]{coreId=std::this_thread::get_id();ready.set_value();
  for(;;){std::function<void()>function;{std::unique_lock<std::mutex>lock(queueMutex);queueReady.wait(lock,[]{return stopping||!queue.empty();});if(stopping&&queue.empty())break;function=queue.front();queue.pop();}function();}
 });started.get();
 auto resolve=__wrap__ZN16WiFiGenericClass10hostByNameEPKcR9IPAddress;
 IPAddress ip(123);assert(!resolve(nullptr,ip)&&uint32_t(ip)==0);assert(!resolve("",ip));
 int count=queries;assert(resolve("192.168.10.1",ip)&&uint32_t(ip)==0x010aa8c0);assert(queries==count);
 assert(!resolve("0.0.0.0",ip)&&uint32_t(ip)==0&&queries==count);
 for(auto host:{"fail.invalid","partial.invalid","allocation.invalid","empty.example","ipv6.example","short.example","null.example","zero.example","partial-error.invalid"}){
  ip=IPAddress(123);assert(!resolve(host,ip)&&uint32_t(ip)==0);assert(allocated==freed);
 }
 assert(resolve("chain.example",ip)&&uint32_t(ip)==0x0100007f&&allocated==freed);
 SafeNetwork::configureTime("UTC0","pool.ntp.org","time.cloudflare.com");onCore([]{});assert(enabled&&starts==1&&stops==1&&std::string(std::getenv("TZ"))=="UTC0");
 std::vector<std::thread> clients;
 const char*hosts[]={"http.example","https.example","mqtt.example"};
 for(int client=0;client<3;++client)clients.emplace_back([&,client]{for(int n=0;n<150;++n){
  IPAddress result(0xffffffff);bool failure=n%7==0;
  assert(resolve(failure?"fail.invalid":hosts[client],result)==!failure);
  assert(uint32_t(result)==(failure?0:uint32_t(0x0100007f+client*0x01000000)));
 }});
 clients.emplace_back([]{for(int n=0;n<20;++n)SafeNetwork::configureTime("UTC0","pool.ntp.org","time.cloudflare.com");});
 for(auto&client:clients)client.join();onCore([]{});assert(allocated==freed&&starts==21&&stops==21);
 {std::lock_guard<std::mutex>lock(queueMutex);assert(queue.empty());stopping=true;}queueReady.notify_one();tcpip.join();
}
'''
with tempfile.TemporaryDirectory(prefix='flightwall-safe-network-') as folder:
 p=Path(folder)
 for name,text in headers.items():
  f=p/name;f.parent.mkdir(parents=True,exist_ok=True);f.write_text(text)
 (p/'test.cpp').write_text(code)
 subprocess.run(['c++','-std=c++11','-pthread','-Wall','-Wextra','-fsanitize=address,undefined','-I'+str(p),'-I'+str(root/'include'),str(root/'src/SafeNetwork.cpp'),str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
print('Safe DNS/NTP: real shim, IPv4 literals, per-request results, concurrent HTTP/HTTPS/MQTT, failures/OOM/invalid lists, cleanup and NTP core-dispatch/reconnect passed')
