#pragma once
#include <cstdint>
namespace ColorDiagnostic {
constexpr unsigned PatternCount=12;
inline const char*name(unsigned pattern){
 static const char*names[]={"RGB-Verlauf","Graustufen","Dunkelgrau","RGB-Felder","Bewegung","Rohwerte (8 Zeilen)","Schwarz","Rot","Gruen","Blau","Weiss","Schachbrett"};
 return pattern<PatternCount?names[pattern]:"?";
}
inline uint16_t rgb(unsigned r,unsigned g,unsigned b,unsigned brightness){
 r=r*brightness/100;g=g*brightness/100;b=b*brightness/100;
 return uint16_t(((r&248)<<8)|((g&252)<<3)|(b>>3));
}
template<class Canvas>void draw(Canvas&c,unsigned pattern,unsigned brightness,uint32_t now){
 c.fillScreen(0);
 const int w=128,h=64,top=12;
 for(int y=top;y<h;++y)for(int x=0;x<w;++x){
  unsigned r=0,g=0,b=0;const unsigned v=unsigned(x)*255/(w-1);
  switch(pattern){
   case 0:if(y<25)r=v;else if(y<38)g=v;else if(y<51)b=v;else r=g=b=v;break;
   case 1:r=g=b=v;break;
   case 2:r=g=b=unsigned(x/8)*4;break;
   case 3:if(x<32)r=255;else if(x<64)g=255;else if(x<96)b=255;else r=g=b=255;break;
   case 4:{const int bar=(now/30)%w;if(x==bar||x==(bar+1)%w){r=255;g=160;}else if((x+y+int(now/80))%32<2){g=100;b=255;}break;}
   case 5:if(y>=20&&y<28){if(y<22)r=v;else if(y<24)g=v;else if(y<26)b=v;else r=g=b=v;}break;
   case 7:r=255;break;case 8:g=255;break;case 9:b=255;break;case 10:r=g=b=255;break;
   case 11:if((x/8+y/8)%2)r=g=b=255;break;
  }
  c.drawPixel(x,y,rgb(r,g,b,pattern==5?100:brightness));
 }
}
}
