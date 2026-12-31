#!/usr/bin/env python3
"""Exercise the real simplified renderer, bounded text regions and cycle at both sizes."""
from pathlib import Path
import subprocess,tempfile,re,os
root=Path(__file__).resolve().parents[1];s=(root/'src/main.cpp').read_text()
def function(sig):
 a=s.index(sig+' {');return s[a:s.index('\n}\n',a)+3]
# Share the realistic pixel/font fixture with the established large-page tests.
template=(root/'tools/test_large_pages.py').read_text()
fixture=template.split("code=r'''",1)[1].split("'''.replace('FONT'",1)[0]
fixture=fixture.replace('FONT',','.join(['127']*1280))
fixture=fixture.replace('#include "LargeMatrixLayout.hpp"','#include "LargeMatrixLayout.hpp"\n#include "SimpleMatrixPages.hpp"\n#include "AircraftFinder.hpp"')
fixture=fixture.replace('String verticalMotion=', 'float cpaMinutes=1.0;\n String verticalMotion=')
fixture=fixture.replace('assert(x>=2&&x<width-2&&y>=0&&y<64)','assert(x>=0&&x<width&&y>=0&&y<FLIGHTWALL_MATRIX_HEIGHT)')
fixture=fixture.replace('void drawRadarPage(){', 'void resetPageTransition(){}\nvoid showMatrix(){}\nvoid activatePage(int p,uint32_t n){activeRenderedPage=p;currentPageStarted=n;}\nvoid drawRadarPage(){')
fixture=fixture.replace('else{assert(radarDrawOffsetY==32);++persistentCalls;}', 'else{assert(FLIGHTWALL_MATRIX_HEIGHT==32);}')
fixture=fixture.replace('void drawPixel(int x,int y,uint16_t c)', '''void drawLine(int x,int y,int x1,int y1,uint16_t c){
 int dx=abs(x1-x),sx=x<x1?1:-1,dy=-abs(y1-y),sy=y<y1?1:-1,err=dx+dy;
 for(;;){drawPixel(x,y,c);if(x==x1&&y==y1)break;int e=2*err;if(e>=dy){err+=dy;x+=sx;}if(e<=dx){err+=dx;y+=sy;}}
 }
 void drawPixel(int x,int y,uint16_t c)''')
fixture=fixture.replace('String compactRoute(){return flight.origin+">"+flight.destination;}', 'String compactRoute(){if(!flight.destination.length())return flight.origin;if(!flight.origin.length())return flight.destination;return flight.origin+">"+flight.destination;}')
fixture=fixture.replace('struct Canvas {','std::vector<std::string> printedTexts;\nstruct Canvas {void drawPixel(int x,int y,uint16_t c){assert(x>=0&&x<768&&y>=0&&y<8);pixels[y][x]=c;} void fillRect(int x,int y,int w,int h,uint16_t c){for(int dy=0;dy<h;++dy)for(int dx=0;dx<w;++dx)drawPixel(x+dx,y+dy,c);}').replace('void print(const String&s){','void print(const String&s){printedTexts.emplace_back(s.c_str());')
fixture=fixture.replace('red=63488;', 'red=63488,blue=31,violet=0x801f;').replace('const char*uiText(const char*a,const char*){return a;}', 'bool uiEnglish=false;const char*uiText(const char*a,const char*b){return uiEnglish?b:a;}')
extra=r'''
using std::isfinite;
constexpr float PI=3.14159265358979323846f;
bool operator!=(const String&a,const String&b){return !(a==b);}
int cpaCountdownSeconds(const Flight&f){return isfinite(f.cpaMinutes)&&f.cpaMinutes>=0&&f.cpaMinutes<=3?int(f.cpaMinutes*60):-1;}
int indicators=0;
void drawCompactAltitudeIndicatorAt(int x,int y){assert(x+7<=width&&y+7<=FLIGHTWALL_MATRIX_HEIGHT);++indicators;}
uint32_t airportScrollDuration(const String&t,int16_t w){return t.length()*6<=unsigned(w)?0:2400+(t.length()*6-w)*100;}
int16_t airportTextX(const String&t,int16_t w,uint32_t elapsed){return LargeMatrixLayout::offset(t.length(),w,1,elapsed);}
void drawAirportRegion(const String&t,int16_t rx,int16_t ry,int16_t w,int16_t tx,uint16_t c){
 airportTextCanvas.fillScreen(0);airportTextCanvas.print(t);
 for(int x=0;x<w;++x)for(int y=0;y<8;++y){int src=x+rx-tx;if(src>=0&&src<768&&airportTextCanvas.getPixel(src,y))matrix.drawPixel(rx+x,ry+y,c);}
}
'''
end=s.index('\n}\n',s.index('void drawSimpleMatrixPages() {'))+3
render=s[s.index('String simplePageAircraft;'):end]
fixture=fixture.replace('struct Matrix {','struct Matrix {uint16_t color565(uint8_t r,uint8_t g,uint8_t b){return ((r&248)<<8)|((g&252)<<3)|(b>>3);}')
a=s.index('struct TrackingView {');b=s.index('TrackingView networkTrackingView',a)
extra+='#include "TrackingNavigation.hpp"\n#include "TrackingDestination.hpp"\n#include "FlightTracking.hpp"\n#include "FlightRegions.hpp"\n'+s[a:b]+'TrackingView displayTrackingView;\n'
code=fixture+extra+function('String finderDirection(float angle)')+function('void drawFinderArrow(float angle, int x, int y, int radius)')
icons=s[s.index('enum class CompactIconKind :'):s.index('void drawHeader()')]
code+=icons
code+=function('void drawLargeText(const String &text, uint8_t y, uint8_t size, uint16_t color, uint16_t pixelMs = 80, int16_t regionWidth = 0, int16_t regionX = 2)')+render+r'''
int main(){
 bool mode=false;assert(SimpleMatrixPages::parse("simple",mode)&&mode);assert(SimpleMatrixPages::parse("classic",mode)&&!mode);
 assert(!SimpleMatrixPages::parse(nullptr,mode)&&!SimpleMatrixPages::parse("bad",mode));
 SimpleMatrixPages::Cycle c;assert(c.update(0,8000));assert(!c.update(7999,8000));assert(c.update(8000,8000)&&c.page==1);
 assert(c.update(14000,6000)&&c.page==2);assert(c.update(18000,4000)&&c.page==0);
 c.reset();assert(c.update(0xfffffff0,8000));assert(!c.update(100,8000));assert(c.update(8000,8000)&&c.page==1);
 assert(c.update(8001,6000,true)&&c.page==0);
 for(int w:{125,128}){
  flight.onGround=false;flight.altitudeFt=23375;
  width=w;simplePageCycle.reset();now=1000;drawSimpleMatrixPages();assert(activeRenderedPage==120&&indicators>0);
  assert(matrix.pixels[0][0]==cyan);assert(simplePageCycle.page==0);
  now=9000;drawSimpleMatrixPages();assert(simplePageCycle.page==1);
  const uint32_t duration=simpleInformationDuration();assert(duration>=6000);
  for(uint32_t t:{0U,800U,4000U,duration-1}){now=currentPageStarted+t;drawSimpleMatrixPages();assert(simplePageCycle.page==1);}
  now=currentPageStarted+duration;drawSimpleMatrixPages();assert(simplePageCycle.page==2&&radarCalls>0&&!radarFullHeight);
  now+=4000;drawSimpleMatrixPages();assert(simplePageCycle.page==0);
  flight.cpaMinutes=0.25f;simplePageCycle.reset();now+=1;drawSimpleMatrixPages();now+=8000;drawSimpleMatrixPages();assert(simplePageCycle.page==0);
  now+=4000;drawSimpleMatrixPages();assert(simplePageCycle.page==1);
  flight.hex="NEWHEX";now+=1;drawSimpleMatrixPages();assert(simplePageCycle.page==0);
  flight.hex="484ABC";flight.cpaMinutes=1;
  // Pending/no-route frames use observation values, never an unknown-route label.
  flight.routeCodes="";flight.routeNames="";flight.origin="";flight.destination="";
  flight.originName="";flight.destinationName="";
  assert(!simplePageHasRoute()&&simplePageRoute(false).isEmpty()&&simplePageRoute(true).isEmpty());
  simplePageCycle.reset();now+=1;drawSimpleMatrixPages();now+=8000;
  printedTexts.clear();const int oldIndicators=indicators;drawSimpleMatrixPages();
  assert(simplePageCycle.page==1);
  bool distanceShown=false,cpaShown=false,altitudeShown=false;
  for(const auto&t:printedTexts){
   assert(t.find("UNBEKANNT")==std::string::npos&&t.find("UNKNOWN")==std::string::npos);
   distanceShown|=t.find("6.8km")!=std::string::npos;cpaShown|=t.find("CPA")!=std::string::npos;
   altitudeShown|=t.find("23375ft")!=std::string::npos;
  }
  assert(distanceShown&&cpaShown);
#if FLIGHTWALL_MATRIX_HEIGHT == 64
  assert(altitudeShown&&indicators>oldIndicators);
#else
  assert(simplePageDistanceCpa().length()*6<=unsigned(width));
#endif
  now+=5900;drawSimpleMatrixPages();assert(simplePageCycle.page==1);
  flight.routeCodes="AMS>BOM";flight.routeNames="Amsterdam > Mumbai";
  printedTexts.clear();now+=1;drawSimpleMatrixPages();
  assert(simplePageCycle.page==1&&currentPageStarted==now&&simplePageCycle.started==now);
  bool routeShown=false;for(const auto&t:printedTexts)routeShown|=t.find("AMS>BOM")!=std::string::npos;
  assert(routeShown);assert(simplePageRouteLine()==String("AMS>BOM  Amsterdam > Mumbai"));
  // Partial route information is also shown without inventing placeholders.
  flight.routeCodes="";flight.routeNames="";flight.origin="AMS";flight.originName="Amsterdam";
  assert(simplePageHasRoute()&&simplePageRoute(false)==String("AMS")&&simplePageRoute(true)==String("Amsterdam"));
  flight.origin="AMS";flight.destination="BOM";flight.originName="Amsterdam";flight.destinationName="Mumbai";
  // Long independent fields, NaN and ground values must stay inside their regions.
  flight.airline=String(std::string(200,'A'));flight.typeDescription=String(std::string(200,'B'));
  flight.routeCodes="AMS>FRA>JFK>BOM";flight.routeNames=String(std::string(200,'C'));
  for(bool ground:{false,true})for(float altitude:{NAN,0.0f,100000.0f}){
   flight.onGround=ground;flight.altitudeFt=altitude;
   simplePageCycle.reset();now+=1;drawSimpleMatrixPages();now+=8000;drawSimpleMatrixPages();
   assert(simplePageCycle.page==1);auto d=simpleInformationDuration();assert(d>=6000);
   for(uint32_t t:{0U,800U,16000U,d-1}){now=currentPageStarted+t;drawSimpleMatrixPages();}
  }
  assert(pageOrder[0]==0&&pageEnabled[7]==false&&matrixLargeLayout==LargeMatrixLayout::Full);
 }

 // Real icon bitmaps remain intact beside scrolling callsigns on both data pages.
 for(int w:{125,128})for(bool english:{false,true}){
  width=w;uiEnglish=english;
  const char*classes[]={"Military","German Airforce","Police","Bundespolizei","Government","Helicopter","A380","Airship","Special"};
  const char*de[]={"MILITAER","LUFTWAFFE","POLIZEI","BUNDESPOLIZEI","REGIERUNG","HUBSCHRAUBER","A380","LUFTSCHIFF","SPECIAL"};
  const char*en[]={"MILITARY","AIR FORCE","POLICE","FEDERAL POLICE","GOVERNMENT","HELICOPTER","A380","AIRSHIP","SPECIAL"};
  for(int i=0;i<9;++i){
   flight.specialType=classes[i];flight.airline=classes[i];
   assert(simplePageSpecialClass()==String(english?en[i]:de[i]));
   assert(simplePageAirline()==simplePageSpecialClass());
   flight.airline="";assert(simplePageAirline()==simplePageSpecialClass());
   flight.airline="UNKNOWN";assert(simplePageAirline()==simplePageSpecialClass());
   flight.airline=String(std::string(120,'A'));flight.flight=String(std::string(40,'Z'));
   assert(simplePageAirline()==simplePageSpecialClass()+" | "+flight.airline);
   assert(simpleInformationDuration()>=airportScrollDuration(limitedAirportText(simplePageAirline()),w));
   for(int page:{0,1})for(uint32_t elapsed:{0U,800U,4000U,7000U}){
    simplePageAircraft=flight.hex+":"+flight.flight;simplePageHadRoute=simplePageHasRoute();
    simplePageCycle.active=true;simplePageCycle.page=page;simplePageCycle.started=now;
    currentPageStarted=now-elapsed;printedTexts.clear();drawSimpleMatrixPages();
    const auto kind=compactIconKind(flight.specialType);const auto bitmap=compactIconBitmap(kind);
#if FLIGHTWALL_MATRIX_HEIGHT == 64
    int x=w-14,y=4;
#else
    int x=w-42,y=0;
#endif
    for(int row=0;row<7;++row)for(int col=0;col<14;++col)
     assert(matrix.pixels[y+row][x+col]==((bitmap[row]&(1U<<(13-col)))?compactIconColor(kind):0));
    if(page==1){bool found=false;for(const auto&t:printedTexts)found|=t==limitedAirportText(simplePageAirline()).c_str();assert(found);}
   }
  }
  flight.specialType="";flight.airline="Ordinary Airline";assert(simplePageAirline()==flight.airline);
 }
 for(int w:{125,128}){
  width=w;uiEnglish=false;now=100000;activeRenderedPage=-1;strcpy(displayTrackingView.callsign,"DLH123");displayTrackingView.place.name="Großbritannien mit sehr langem Ortsnamen";displayTrackingView.seen=true;displayTrackingView.seenAt=now-30000;displayTrackingView.phase=FlightTracking::Phase::Approach;
  displayTrackingView.navigation.distanceKm=18.4;displayTrackingView.navigation.bearing=42;displayTrackingView.navigation.relative=24;displayTrackingView.navigation.course=274;
  printedTexts.clear();drawFlightTrackingPage(true);
  auto contains=[&](const char*part){for(const auto&t:printedTexts)if(t.find(part)!=std::string::npos)return true;return false;};
  assert(contains("KURS W 274"));
#if FLIGHTWALL_MATRIX_HEIGHT == 64
  assert(contains("ENTFERNUNG")&&contains("18.4km")&&!contains("ZIEL"));
#else
  assert(contains("ENTF 18.4km"));
#endif
  now+=8000;printedTexts.clear();drawFlightTrackingPage(true);assert(contains("2/2")&&!contains("KURS"));
  assert(contains("Landeanflug")&&contains("Großbritannien"));
  strcpy(displayTrackingView.destination.code,"FRA");strcpy(displayTrackingView.destination.name,"Frankfurt");
  printedTexts.clear();drawFlightTrackingPage(true);assert(contains("ZIEL FRA"));
#if FLIGHTWALL_MATRIX_HEIGHT == 64
  assert(contains("Frankfurt")&&contains("Großbritannien"));
#else
  assert(!contains("Großbritannien"));now+=4000;printedTexts.clear();drawFlightTrackingPage(true);assert(!contains("ZIEL FRA")&&contains("Großbritannien"));
  now-=4000;
#endif
  strcpy(displayTrackingView.destination.name,"Ein sehr langer Flughafenname mit mehreren Terminalbezeichnungen fuer den Laufschrift-Test");
  for(uint32_t t:{0U,3000U,7999U}){now=108000+t;drawFlightTrackingPage(true);}
  now=108000;
  displayTrackingView.destination={};printedTexts.clear();drawFlightTrackingPage(true);assert(!contains("ZIEL FRA")&&contains("Großbritannien"));
  now+=8000;printedTexts.clear();drawFlightTrackingPage(true);assert(contains("1/2")&&contains("KURS"));
  for(int angle=-180;angle<=180;angle+=15){displayTrackingView.navigation.relative=angle;drawFlightTrackingPage(true);}
  displayTrackingView.navigation.course=NAN;printedTexts.clear();drawFlightTrackingPage(true);assert(contains("KURS --"));
  printedTexts.clear();drawFlightTrackingPage(false);assert(!contains("KURS")&&!contains("ENTF"));
 }
 for(int scale:{1,2}){
  width=128;matrix.fillScreen(0);currentPageStarted=now;drawTrackingText("°",0,scale,white,6*scale,0);
  unsigned lit=0;for(int y=0;y<FLIGHTWALL_MATRIX_HEIGHT;++y)for(int x=0;x<128;++x)if(matrix.pixels[y][x])++lit;
  assert(lit==unsigned(8*scale*scale));
  for(int dy=0;dy<scale;++dy)for(int dx=0;dx<scale;++dx)assert(!matrix.pixels[scale+dy][2*scale+dx]);
  for(int y=3*scale;y<8*scale;++y)for(int x=0;x<6*scale;++x)assert(!matrix.pixels[y][x]);
  width=125;matrix.fillScreen(0);drawTrackingText("274°",0,scale,white,7,123);
 }
 assert(trackingDegrees(24,true)==String("+24°"));
 flight.cpaKm=NAN;assert(simplePageCpa()==String("CPA --"));
 std::cout<<"Simplified pages: 32/64 rows, 125/128 columns, fixed bands, long fields, missing/ground data, cycle/wrap, CPA extension, localized Special classes/icons and legacy state passed\n";
}
'''
preview_dir=os.environ.get('FLIGHTWALL_TRACKING_PREVIEW_DIR')
if preview_dir:
 out=Path(preview_dir).resolve();out.mkdir(parents=True,exist_ok=True)
 fonts=list((root/'.pio/libdeps').glob('*/Adafruit GFX Library*/glcdfont.c'))
 assert fonts,'Pinned GFX font unavailable for previews'
 text=fonts[0].read_text();text=text[text.index('static const unsigned char font[]'):];text=text[text.index('{')+1:text.index('};')];text=re.sub(r'//[^\n]*','',text)
 actual=[int(x,16)for x in re.findall(r'0x[0-9A-Fa-f]+',text)];assert len(actual)==1280
 code=code.replace('const uint8_t font[]','uint8_t font[]',1)
 export=r'''void exportTrackingPreview(const char*name){
  std::ofstream f(name,std::ios::binary);f<<"P6\n128 "<<FLIGHTWALL_MATRIX_HEIGHT<<"\n255\n";
  for(int y=0;y<FLIGHTWALL_MATRIX_HEIGHT;++y)for(int x=0;x<128;++x){uint16_t p=matrix.pixels[y][x];unsigned char rgb[]={static_cast<unsigned char>(((p>>11)&31)*255/31),static_cast<unsigned char>(((p>>5)&63)*255/63),static_cast<unsigned char>((p&31)*255/31)};f.write(reinterpret_cast<char*>(rgb),3);}
 }
'''
 code=code.replace('int main(){',export+'int main(){',1)
 preview=r'''
 const uint8_t realFont[]={REAL_FONT};std::copy(realFont,realFont+1280,font);
 width=128;now=200000;activeRenderedPage=-1;uiEnglish=false;
 strcpy(displayTrackingView.callsign,"ANE1320");displayTrackingView.phase=FlightTracking::Phase::Approach;displayTrackingView.place.name="Deutschland";displayTrackingView.seenAt=now-3000;
 displayTrackingView.navigation.distanceKm=18.4;displayTrackingView.navigation.bearing=42;displayTrackingView.navigation.relative=24;displayTrackingView.navigation.course=274;
 strcpy(displayTrackingView.destination.code,"FRA");strcpy(displayTrackingView.destination.name,"Frankfurt");
 flight.altitudeFt=2375;flight.speedKmh=262;drawFlightTrackingPage(true);
 const String path=String("OUT_DIR/tracking-")+String(FLIGHTWALL_MATRIX_HEIGHT);
 exportTrackingPreview((path+"-search.ppm").c_str());now+=8000;drawFlightTrackingPage(true);exportTrackingPreview((path+"-status.ppm").c_str());
'''.replace('REAL_FONT',','.join(str(x)for x in actual)).replace('OUT_DIR',str(out))
 code=code.replace(' flight.cpaKm=NAN;',preview+' flight.cpaKm=NAN;',1)

with tempfile.TemporaryDirectory()as tmp:
 p=Path(tmp);(p/'test.cpp').write_text(code)
 h=(root/'tools/test_support/Arduino.h').read_text().replace('  const char *c_str()', '  String(const std::string&s):value_(s) {}\n  String(float n,int places){char out[64];std::snprintf(out,sizeof(out),"%.*f",places,n);value_=out;}\n  const char *c_str()')
 h=h.replace('  int indexOf(char value', '  int indexOf(const char*text,unsigned int from=0)const{auto p=value_.find(text,from);return p==std::string::npos?-1:int(p);}\n  int indexOf(char value')
 h=h.replace('  const char *c_str()', '  bool reserve(unsigned int n){value_.reserve(n);return true;}\n  const char *c_str()')
 (p/'Arduino.h').write_text('#include <cstdio>\n'+h)
 for h in [32,64]:
  subprocess.run(['c++','-std=c++11','-fsanitize=address,undefined','-DFLIGHTWALL_HAS_MATRIX=1',f'-DFLIGHTWALL_MATRIX_HEIGHT={h}','-I'+str(p),'-I'+str(root/'include'),'-I'+str(root/'tools/test_support'),str(p/'test.cpp'),'-o',str(p/'test')],check=True)
  subprocess.run([str(p/'test')],check=True)
# Integration priority: quiet/off/setup/stale/emergency branches precede new rendering.
draw=function('void drawDisplay()');branch=draw.index('drawSimpleMatrixPages()')
for guard in ['wifiSetupAccessPointActive','quietHoursAreActive()','!displayEnabled','bootScreenVisible','!aircraftIsInsideDisplayRadius()','STALE_AFTER_MS','flight.emergency && emergencyPagePending']:assert draw.index(guard)<branch
assert branch<draw.index('selectEnabledPage()')
