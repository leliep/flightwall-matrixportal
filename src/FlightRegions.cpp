#include "FlightRegions.hpp"
#include <cmath>
#include <cstddef>
#include <cstdint>
namespace FlightRegions {
namespace{
struct Point{int16_t x,y;};
struct Ring{uint32_t start;uint16_t size;int16_t minX,maxX,minY,maxY;};
struct Region{const char*code,*de,*en;uint16_t start,size;bool subregion;};
#include "FlightRegions.generated.inc"
bool inside(const Ring&r,double x,double y){
 if(x<r.minX||x>r.maxX||y<r.minY||y>r.maxY)return false;
 bool in=false;for(unsigned i=0,j=r.size-1;i<r.size;j=i++){
  const Point&a=points[r.start+i],&b=points[r.start+j];
  if((a.y>y)!=(b.y>y) && x<(double(b.x)-a.x)*(y-a.y)/(double(b.y)-a.y)+a.x)in=!in;
 }
 return in;
}
}
Place locate(double lat,double lon,bool en){
 if(!std::isfinite(lat)||!std::isfinite(lon)||std::abs(lat)>90||std::abs(lon)>180)return {};
 double x=lon*100,y=lat*100;
 for(const auto&r:regions){bool in=false;for(unsigned j=0;j<r.size;++j)if(inside(rings[r.start+j],x,y))in=!in;
  if(in){Place p;p.code=r.code;p.name=en?r.en:r.de;return p;}
 }
 return {};
}
}
