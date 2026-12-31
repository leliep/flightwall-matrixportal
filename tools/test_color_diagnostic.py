#!/usr/bin/env python3
"""Standalone color-test patterns and options, with no board or NVS writes."""
from pathlib import Path
import subprocess,tempfile,re
root=Path(__file__).resolve().parents[1]
s=(root/'src/MatrixColorDiagnostic.cpp').read_text()
a=s.index('bool number(');b=s.index('\nvoid applyOptions()',a)
code=r'''
#include <Arduino.h>
#include "ColorDiagnosticPatterns.hpp"
#include <cassert>
#include <array>
#include <set>
#include <iostream>
struct Canvas{
 std::array<uint16_t,128*64>pixels{};
 void fillScreen(uint16_t c){pixels.fill(c);}
 void drawPixel(int x,int y,uint16_t c){assert(x>=0&&x<128&&y>=0&&y<64);pixels[y*128+x]=c;}
};
'''+s[a:b]+r'''
int main(){
 using namespace ColorDiagnostic;
 Canvas c;
 for(unsigned pattern=0;pattern<PatternCount;++pattern)for(unsigned b:{1U,14U,43U,100U})for(uint32_t t:{0U,1000U,8000U,0xffffffffU})draw(c,pattern,b,t);
 draw(c,6,100,0);for(auto p:c.pixels)assert(!p);
 draw(c,5,10,0);const auto raw=c.pixels;draw(c,5,100,0);assert(c.pixels==raw);
 unsigned litRows=0;for(int y=0;y<64;++y){bool lit=false;for(int x=0;x<128;++x)lit|=c.pixels[y*128+x]!=0;litRows+=lit;}assert(litRows==8);
 assert(rgb(255,0,0,100)==0xf800&&rgb(0,255,0,100)==0x07e0&&rgb(0,0,255,100)==31&&rgb(255,255,255,100)==65535);
 std::set<uint16_t>reds,greens,blues;for(unsigned i=0;i<256;++i){reds.insert(rgb(i,0,0,100));greens.insert(rgb(0,i,0,100));blues.insert(rgb(0,0,i,100));}assert(reds.size()==32&&greens.size()==64&&blues.size()==32);
 unsigned v=0;assert(number("3",3,6,v)&&v==3);assert(number("6",3,6,v)&&v==6);for(const char*x:{"","-1","0","7","3x","9999"})assert(!number(x,3,6,v));
 assert(number("100",1,100,v)&&v==100);assert(!number("101",1,100,v));
 std::cout<<"12 patterns bounded, raw ramps limited to 8 rows, RGB565 quantization, animation wrap and strict option bounds passed\n";
}
'''
with tempfile.TemporaryDirectory()as d:
 p=Path(d);(p/'test.cpp').write_text(code)
 subprocess.run(['c++','-std=c++11','-fsanitize=address,undefined','-I'+str(root/'include'),'-I'+str(root/'tools/test_support'),str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
assert s.startswith('// Standalone')and '#ifdef FLIGHTWALL_COLOR_DIAGNOSTIC'in s and s.rstrip().endswith('#endif')
assert 'preferences.begin("flightwall",true)'in s and not re.search(r'preferences\.(put\w*|clear|remove)\(',s)
assert 'U_FLASH'in s and 'Update.abort()'in s and 'server.authenticate("admin",otaPassword.c_str())'in s
assert 'WiFi.persistent(false)'in s and 'ESP_RST_SW' in s and 'retained.check==checksum(retained)'in s
print('Read-only settings, application-only authenticated OTA and volatile checked test settings verified')
