#pragma once
#include "Aircraft.hpp"
#include "AircraftFinder.hpp"
#include "Geo.hpp"
#include <cmath>

namespace TrackingNavigation {
struct Values {
  float distanceKm=NAN,bearing=NAN,relative=NAN,course=NAN;
};
inline bool coordinates(double lat,double lon){return std::isfinite(lat)&&std::isfinite(lon)&&std::abs(lat)<=90&&std::abs(lon)<=180;}
inline float reportedCourse(const Aircraft&a){
  if(!a.hasTrack||!std::isfinite(a.track)||a.track<0||a.track>360||aircraftIsStanding(a))return NAN;
  return a.track==360?0:a.track;
}
inline Values project(const Aircraft&a,double siteLat,double siteLon,float heading){
  Values v;
  if(!a.hasPosition||!coordinates(a.latitude,a.longitude)||!coordinates(siteLat,siteLon))return v;
  v.distanceKm=distanceKm(siteLat,siteLon,a.latitude,a.longitude);
  v.course=reportedCourse(a);
  // At the observer's own position there is no meaningful azimuth.
  if(std::isfinite(v.distanceKm)&&v.distanceKm>=.001f){
    v.bearing=bearingDegrees(siteLat,siteLon,a.latitude,a.longitude);
    if(std::isfinite(heading))v.relative=relativeBearing(v.bearing,heading);
  }
  return v;
}
inline const char*compass(float degrees,bool en){
  static const char*de[]={"N","NO","O","SO","S","SW","W","NW"};
  static const char*eng[]={"N","NE","E","SE","S","SW","W","NW"};
  int i=AircraftFinder::directionSector(degrees);return i<0?"":(en?eng[i]:de[i]);
}
inline const char*relativeText(float degrees,bool en){
  static const char*de[]={"vorne","rechts vorne","rechts","rechts hinten","hinten","links hinten","links","links vorne"};
  static const char*eng[]={"front","front right","right","rear right","rear","rear left","left","front left"};
  int i=AircraftFinder::directionSector(degrees);return i<0?"":(en?eng[i]:de[i]);
}
inline void reproject(Aircraft&a,double siteLat,double siteLon,float heading){
  const Values v=project(a,siteLat,siteLon,heading);
  a.distanceKm=v.distanceKm;a.bearing=v.bearing;
  a.direction=std::isfinite(v.bearing)?compassDirection(v.bearing):String("");
  a.hasCpa=a.hasCpaMinutes=false;a.motion="unknown";
  if(a.hasPosition&&a.hasSpeed&&std::isfinite(v.course)){
    const auto cpa=calculateCpa(siteLat,siteLon,a.latitude,a.longitude,a.speedKn,v.course);
    a.hasCpa=a.hasCpaMinutes=cpa.valid;a.cpaKm=cpa.distanceKm;a.cpaMinutes=cpa.minutes;a.motion=cpa.motion;
  }
}
// All callers use the application lock. Reproject only when position, course or
// active site changes; the display receives just the resulting four floats.
class Cache {
  bool valid_=false,position_=false;double lat_=0,lon_=0,siteLat_=0,siteLon_=0;
  float heading_=0,course_=NAN;Values values_;
 public:
  Values get(const Aircraft&a,double lat,double lon,float heading){
    const float course=reportedCourse(a);
    const bool sameCourse=course==course_||(std::isnan(course)&&std::isnan(course_));
    if(!valid_||position_!=a.hasPosition||lat_!=a.latitude||lon_!=a.longitude||siteLat_!=lat||siteLon_!=lon||heading_!=heading||!sameCourse){
      values_=project(a,lat,lon,heading);valid_=true;position_=a.hasPosition;
      lat_=a.latitude;lon_=a.longitude;siteLat_=lat;siteLon_=lon;heading_=heading;course_=course;
    }
    return values_;
  }
};
}
