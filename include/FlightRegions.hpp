#pragma once
namespace FlightRegions {
struct Place{const char*code="";const char*name="";bool approximate=true;bool nearBoundary=false;};
Place locate(double latitude,double longitude,bool english=false);
}
