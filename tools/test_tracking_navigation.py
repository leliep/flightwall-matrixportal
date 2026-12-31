#!/usr/bin/env python3
"""Exercise real geometry, target/course separation and site-change reprojection."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
code=r'''
#include "TrackingNavigation.hpp"
#include <cassert>
#include <cstring>
#include <iostream>
using namespace TrackingNavigation;
int main(){
 Aircraft a;a.hasPosition=true;a.latitude=0;a.longitude=1;a.hasTrack=true;a.track=274;a.hasSpeed=true;a.speedKn=300;
 auto v=project(a,0,0,45);assert(v.distanceKm>111&&v.distanceKm<112);assert(v.bearing==90&&v.relative==45&&v.course==274);
 assert(!strcmp(compass(v.bearing,false),"O")&&!strcmp(compass(v.course,false),"W"));assert(!strcmp(relativeText(v.relative,false),"rechts vorne"));
 Cache c;v=c.get(a,0,0,45);v=c.get(a,0,2,225);assert(v.bearing==270&&v.relative==45&&v.course==274); // same observation, new site
 v=c.get(a,0,2,270);assert(v.relative==0&&v.course==274);
 a.longitude=0;a.latitude=1;v=c.get(a,0,0,90);assert(v.bearing==0&&v.relative==-90&&v.course==274);
 a.latitude=0;a.longitude=-179;v=c.get(a,0,179,350);assert(v.distanceKm>222&&v.distanceKm<223&&v.bearing==90&&v.relative==100);
 a.longitude=0;a.track=360;v=c.get(a,0,0,0);assert(v.distanceKm==0&&!std::isfinite(v.bearing)&&v.course==0);
 a.hasTrack=false;assert(!std::isfinite(c.get(a,0,1,0).course));a.hasTrack=true;a.track=999;assert(!std::isfinite(c.get(a,0,1,0).course));
 a.track=274;a.onGround=true;a.speedKn=0;assert(!std::isfinite(c.get(a,0,1,0).course));a.speedKn=10;assert(c.get(a,0,1,0).course==274);
 a.hasPosition=false;v=c.get(a,0,1,0);assert(!std::isfinite(v.distanceKm)&&!std::isfinite(v.course));a.hasPosition=true;a.latitude=NAN;assert(!std::isfinite(c.get(a,0,1,0).bearing));
 a.latitude=0;a.longitude=1;reproject(a,0,0,45);assert(a.distanceKm>111&&a.bearing==90&&a.hasCpa);reproject(a,0,2,225);assert(a.bearing==270&&a.track==274);
 assert(!strcmp(compass(NAN,false),"")&&!strcmp(relativeText(NAN,false),""));
 std::cout<<"Tracking navigation: real distance/azimuth, independent ground track, site/heading changes, date line, missing/stationary values passed\n";
}
'''
with tempfile.TemporaryDirectory()as d:
 p=Path(d);(p/'test.cpp').write_text(code)
 subprocess.run(['c++','-std=c++17','-fsanitize=address,undefined','-I'+str(root/'tools/test_support'),'-I'+str(root/'include'),str(p/'test.cpp'),str(root/'src/Geo.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
