#pragma once
#include "RouteCallsign.hpp"
#include <cstdio>
#include <cstring>

namespace TrackingDestination {
struct Value { char code[8]={},name[96]={}; };
inline Value resolve(const char*requested,const char*hex,const char*shown,const char*shownHex,
                     bool tracked,bool available,const char*route,const char*origin,
                     const char*destination,const char*name) {
  Value result;
  if(!tracked||!available||!requested||!*requested||!hex||!*hex||
     !routeCallsignMatches(requested,shown)||std::strcmp(hex,shownHex)||
     !destination||!*destination||std::strlen(destination)>7||
     !std::strcmp(origin,destination))return result;
  for(const char*p=destination;*p;++p)if(!((*p>='A'&&*p<='Z')||(*p>='0'&&*p<='9')))return result;
  // More than two route points do not identify the active leg. Never guess.
  unsigned separators=0;for(const char*p=route;*p;++p)if(*p=='-'||*p=='>')++separators;
  if(separators>1)return result;
  std::snprintf(result.code,sizeof(result.code),"%s",destination);
  if(name){
    size_t n=std::strlen(name);if(n>=sizeof(result.name)){
      n=sizeof(result.name)-1;while(n&&((static_cast<unsigned char>(name[n])&0xc0)==0x80))--n;
    }
    std::memcpy(result.name,name,n);result.name[n]=0;
  }
  return result;
}
}
