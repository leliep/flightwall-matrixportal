#!/usr/bin/env python3
"""Exercise finder timing, selected-snapshot matching, geometry and actual rendering."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
source = (root / "src/main.cpp").read_text()

def function(signature):
    start = source.index(signature + " {")
    return source[start:source.index("\n}\n", start) + 3]

renderer = "\n".join(function(name) for name in [
    "String finderDirection(float angle)",
    "void drawFinderArrow(float angle, int x, int y, int radius)",
    "bool serviceAircraftFinder()",
])
code = r"""
#include <Arduino.h>
#include "AircraftFinder.hpp"
#include <atomic>
#include <cassert>
#include <cmath>
#include <string>
#include <vector>
#include <iostream>
using std::isfinite;
constexpr float PI = 3.14159265358979323846f;
uint32_t clockMs=1000;
uint32_t millis(){return clockMs;}
bool uiEnglish=false;
const char *uiText(const char *de,const char *en){return uiEnglish?en:de;}
namespace ChristmasIdle {enum class Figure {None, Santa};}
std::atomic<uint8_t>christmasPreviewRequest{0};
ChristmasIdle::Figure christmasPreviewFigure=ChristmasIdle::Figure::None;
bool displayEnabled=true,otaPreparing=false,otaInProgress=false,wifiSetupAccessPointActive=false;
bool bootScreenVisible=false,displayTestActive=false,displayTestCommand=false;
bool settingsWritePreparing=false,settingsWriteInProgress=false;
bool routeCacheWritePreparing=false,routeCacheWriteInProgress=false;
bool quiet=false;
bool quietHoursAreActive(){return quiet;}
std::atomic<bool>quietMatrixDim{false},aircraftFinderEnabled{true};
std::atomic<uint32_t>finderRequestRevision{1};
uint32_t brightnessMessageUntil=0,lastSuccessfulPoll=1;
float observerElevationM=40;
AircraftFinder::Overlay aircraftFinderOverlay;
struct Flight{
 bool available=true,hasPosition=true,emergency=false,onGround=false;
 uint32_t finderSelectionRevision=1,finderRequestedAt=900;
 String flight="DLH123",motion="approaching";
 float relativeBearing=45,altitudeFt=15000,distanceKm=10;
}flight;
constexpr uint16_t yellow=1,cyan=2,white=3,green=4;
std::vector<std::string>texts;
int shows=0;
int width=128;
int16_t matrixLayoutWidth(){return width;}
struct Display{
 void fillScreen(int){texts.clear();}
 int height(){return FLIGHTWALL_MATRIX_HEIGHT;}
 void drawLine(int x,int y,int x2,int y2,uint16_t){
  assert(x>=0&&x<width&&x2>=0&&x2<width);
  assert(y>=0&&y<height()&&y2>=0&&y2<height());
 }
}matrix;
void drawLine(int x,int y,const String &text,uint16_t,uint8_t size=1){
 assert(x>=0&&y>=0&&y+8*size<=FLIGHTWALL_MATRIX_HEIGHT);
 assert(x+int(text.length())*6*size<=width);
 texts.emplace_back(text.c_str());
}
void resetPageTransition(){}
void showMatrix(){++shows;}
int32_t cpaCountdownSeconds(const Flight&){return 18;}
bool contains(const char *text){
 for(const auto &row:texts)if(row.find(text)!=std::string::npos)return true;
 return false;
}
""" + renderer + r"""
int main(){
 using namespace AircraftFinder;
 assert(std::fabs(elevationDegrees(15000,10,40)-24.4f)<0.2f);
 assert(std::isnan(elevationDegrees(NAN,10,0)));
 assert(std::isnan(elevationDegrees(1000,-1,0)));
 assert(std::isnan(elevationDegrees(0,0,0)));
 assert(elevationDegrees(1000,0,0)>89);
 assert(elevationDegrees(0,10,100)<0);
 assert(directionSector(0)==0&&directionSector(45)==1&&directionSector(-45)==7);
 assert(directionSector(360)==0&&directionSector(180)==4&&directionSector(NAN)==-1);

 Overlay state;
 assert(!state.update(100,1,0,100,true,true,false));
 assert(!state.update(200,1,2,100,true,true,true));
 assert(state.update(300,1,1,100,true,true,true));
 assert(state.update(8299,1,1,100,true,true,true));
 assert(!state.update(8300,1,1,100,true,true,true));
 assert(!state.update(8400,1,1,100,true,true,true));
 assert(state.update(8500,2,2,8500,true,true,true));
 assert(!state.update(8501,2,2,8500,true,false,true));
 assert(!state.update(8502,2,2,8500,true,true,true));
 assert(!state.update(8503,3,3,8503,false,true,true));
 assert(!state.update(8504,3,3,8503,true,true,true));
 assert(!state.update(25000,4,4,9000,true,true,true));
 assert(state.update(UINT32_MAX-1000,5,5,UINT32_MAX-1001,true,true,true));
 assert(state.update(0,5,5,UINT32_MAX-1001,true,true,true));
 assert(!state.update(7000,5,5,UINT32_MAX-1001,true,true,true));
 assert(state.update(8000,6,6,8000,true,true,true));
 assert(!state.update(8001,6,0,8000,true,true,false));
 assert(!state.update(8002,6,6,8000,true,true,true));

 for(int w:{125,128}){
  width=w;clockMs=1000;lastSuccessfulPoll=1;aircraftFinderOverlay={};
  finderRequestRevision=1;flight={};
  assert(serviceAircraftFinder()&&contains("DLH123")&&contains("RECHTS VORNE"));
  if(FLIGHTWALL_MATRIX_HEIGHT==64)assert(contains("24 GRAD HOCH")&&contains("CPA 18s"));
  clockMs=3000;
  assert(serviceAircraftFinder()&&contains("24 GRAD HOCH")&&contains("CPA 18s"));
  clockMs=5000;flight.relativeBearing=-45;
  assert(serviceAircraftFinder());
  if(FLIGHTWALL_MATRIX_HEIGHT==64)assert(contains("LINKS VORNE"));
  flight.altitudeFt=NAN;clockMs=7000;
  assert(serviceAircraftFinder()&&!contains("GRAD"));
  clockMs=9000;assert(!serviceAircraftFinder());
  assert(!aircraftFinderOverlay.active());

  finderRequestRevision=2;flight.finderSelectionRevision=2;flight.finderRequestedAt=clockMs;
  flight.emergency=true;assert(!serviceAircraftFinder());
  flight.emergency=false;assert(!serviceAircraftFinder());
  finderRequestRevision=3;flight.finderSelectionRevision=3;flight.finderRequestedAt=clockMs;
  quiet=true;assert(!serviceAircraftFinder());
  quietMatrixDim=true;
  finderRequestRevision=4;flight.finderSelectionRevision=4;flight.finderRequestedAt=clockMs;
  assert(serviceAircraftFinder());
  quiet=false;quietMatrixDim=false;
 }
 std::cout<<"Finder: eight-second timing, click matching, repeat/cancel, stale data, priorities, wrap, elevation and 125/128 pixel rendering passed\n";
}
"""
with tempfile.TemporaryDirectory(prefix="flightwall-finder-") as directory:
    path = Path(directory)
    (path / "test.cpp").write_text(code)
    for height in (32, 64):
        subprocess.run([
            "c++", "-std=c++11", "-Wall", "-Wextra", "-pedantic",
            "-fsanitize=address,undefined", f"-DFLIGHTWALL_MATRIX_HEIGHT={height}",
            "-I" + str(root / "include"), "-I" + str(root / "tools/test_support"),
            str(path / "test.cpp"), "-o", str(path / "test"),
        ], check=True)
        subprocess.run([str(path / "test")], check=True)
