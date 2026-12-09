#!/usr/bin/env python3
"""Exercise LIS3DH protocol, stable gravity decisions and RAM-only rotation."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
s=(root/'src/main.cpp').read_text()
assert 'orientationSensor.begin(environmentWire)' in s
assert 'serviceMatrixOrientation(now)' in s
assert 'const bool rotated = matrixEffectiveRotation180.load' in s
service=s[s.index('void serviceMatrixOrientation('):s.index('\n#endif',s.index('void serviceMatrixOrientation('))]
assert 'preferences.' not in service and '100U' in service and '30000U' in service
for key in ['matrix_orientation','matrix_auto_invert','matrix_effective_rotation_180','orientation_sensor_available','orientation_stable']:
 assert key in s
code=r'''
#include "AutoMatrixOrientation.hpp"
#include <cassert>
#include <array>
#include <vector>
using namespace AutoMatrixOrientation;
struct Bus {
 std::array<std::array<uint8_t,256>,2> regs{};
 std::vector<uint8_t> tx,rx;size_t cursor=0;uint8_t addr=0,reg=0;
 int writes=0;bool nack=false,shortRead=false;
 void beginTransmission(uint8_t a){addr=a;tx.clear();}
 size_t write(uint8_t b){tx.push_back(b);return 1;}
 int endTransmission(bool=true){
  if(nack||addr<0x18||addr>0x19)return 4;
  reg=tx[0];if(tx.size()==2){++writes;regs[addr-0x18][reg]=tx[1];}return 0;
 }
 int requestFrom(uint8_t a,uint8_t n){rx.clear();cursor=0;if(shortRead)--n;
  for(int i=0;i<n;++i)rx.push_back(regs[a-0x18][(reg&0x7f)+i]);return n;}
 int available(){return int(rx.size()-cursor);}int read(){assert(available());return rx[cursor++];}
 void axis(int offset,int value){regs[1][0x28+offset]=value&255;regs[1][0x29+offset]=(value>>8)&255;}
};
int main(){
 static_assert(sizeof(Detector)<=40,"bounded fixed state");
 uint8_t mode=99;assert(parse("auto",mode)&&mode==Auto);assert(parse("normal",mode)&&mode==Normal);
 assert(parse("180",mode)&&mode==Rotated);assert(!parse(nullptr,mode)&&!parse("AUTO",mode)&&!parse("90",mode));
 Bus bus;Lis3dh sensor;assert(!sensor.begin(bus)&&bus.writes==0&&sensor.address()==0);
 bus.regs[1][0x0f]=0x33;assert(sensor.begin(bus)&&sensor.address()==0x19);
 assert(bus.regs[1][0x20]==0x47&&bus.regs[1][0x23]==0x88&&bus.writes==2);
 float x=9,y=9,z=9;assert(sensor.read(bus,x,y,z)==Lis3dh::NoData);
 bus.regs[1][0x27]=8;bus.axis(0,16000);bus.axis(2,-16000);bus.axis(4,0);
 assert(sensor.read(bus,x,y,z)==Lis3dh::Sample&&x==1&&y==-1&&z==0);
 bus.shortRead=true;assert(sensor.read(bus,x,y,z)==Lis3dh::Error&&!bus.available());
 bus.shortRead=false;bus.nack=true;assert(sensor.read(bus,x,y,z)==Lis3dh::Error);
 Bus alternate;alternate.regs[0][0x0f]=0x33;assert(sensor.begin(alternate)&&sensor.address()==0x18);
 Bus wrong;wrong.regs[1][0x0f]=0x3f;assert(!sensor.begin(wrong)&&wrong.writes==0);
 for(bool useX:{false,true})for(bool negative:{false,true}){
  Detector d;
  assert(d.effective(Auto,false,true)&&d.effective(Auto,true,true));
  assert(!d.effective(Auto,false,false)&&!d.effective(Normal,true,true)&&d.effective(Rotated,true,false));
  const float sign=negative?-1.f:1.f;
  uint32_t now=0xffffff00U;
  for(int n=0;n<20;++n,now+=100){d.sample(now,useX?sign:0,useX?0:sign,0);assert(!d.stable());}
  d.sample(now,useX?sign:0,useX?0:sign,0);assert(d.stable());
  assert(d.effective(Auto,false,!negative)==negative&&d.effective(Auto,true,!negative)!=negative);
  d.missing();assert(!d.stable()&&d.effective(Auto,false,!negative)==negative);
  // Flat, diagonal, NaN, free fall and vibration retain the previous decision.
  for(auto v:{std::array<float,3>{0,0,1},{0.707f,0.707f,0},{NAN,0,0},{0,0,0},{2,0,0}}){
   d.sample(now+=100,v[0],v[1],v[2]);assert(!d.stable()&&d.effective(Auto,false,!negative)==negative);
  }
  // A brief opposing reading never flips. A long sample gap resets debounce.
  d.sample(now+=100,useX?-sign:0,useX?0:-sign,0);
  d.sample(now+=1000,useX?-sign:0,useX?0:-sign,0);assert(!d.stable());
  for(int n=0;n<19;++n)d.sample(now+=100,useX?-sign:0,useX?0:-sign,0);
  assert(!d.stable());d.sample(now+=100,useX?-sign:0,useX?0:-sign,0);
  assert(d.stable()&&d.effective(Auto,false,negative)!=negative);
 }
}
'''
with tempfile.TemporaryDirectory(prefix='flightwall-orientation-') as d:
 p=Path(d);(p/'test.cpp').write_text(code)
 subprocess.run(['c++','-std=c++11','-Wall','-Wextra','-pedantic','-fsanitize=address,undefined','-I'+str(root/'include'),str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
print('Auto orientation: LIS3DH identity/addresses/registers/BDU/signed reads/errors, modes, inversion, 2s stability, flat/motion/missing fallback, time gaps and rollover passed')
