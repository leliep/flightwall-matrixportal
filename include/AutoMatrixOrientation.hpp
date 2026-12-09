#pragma once
#include <cmath>
#include <initializer_list>
#include <cstdint>
#include <cstring>

namespace AutoMatrixOrientation {
enum Mode : uint8_t { Auto = 0, Normal = 1, Rotated = 2 };
inline const char* name(uint8_t mode) { return mode == Auto ? "auto" : mode == Rotated ? "180" : "normal"; }
inline bool parse(const char* value, uint8_t& mode) {
  if (!value) return false;
  for (uint8_t candidate : {uint8_t(Auto), uint8_t(Normal), uint8_t(Rotated)})
    if (!std::strcmp(value, name(candidate))) { mode = candidate; return true; }
  return false;
}
// All runtime state is fixed-size. No NVS writes and no extra image buffer.
class Detector {
 public:
  void missing() { pending_ = filtered_ = stable_ = false; }
  void sample(uint32_t now, float x, float y, float z) {
    const float magnitude = x*x + y*y + z*z;
    if (!std::isfinite(magnitude) || magnitude < 0.64f || magnitude > 1.44f ||
        std::fabs(z) > 0.6f || (filtered_ &&
        ((x-x_)*(x-x_) + (y-y_)*(y-y_) + (z-z_)*(z-z_) > 0.04f))) {
      missing(); return;
    }
    if (!filtered_) { x_=x; y_=y; z_=z; filtered_=true; }
    else { x_ += (x-x_)*0.25f; y_ += (y-y_)*0.25f; z_ += (z-z_)*0.25f; }
    const float ax=std::fabs(x_), ay=std::fabs(y_);
    const bool xAxis=ax>ay;
    const float main=xAxis?ax:ay, other=xAxis?ay:ax;
    if (main < 0.65f || main < other*1.4f) { pending_=stable_=false; return; }
    const uint8_t candidate=uint8_t((xAxis?2:0) | ((xAxis?x_:y_)<0?1:0));
    if (!pending_ || candidate != candidate_ || uint32_t(now-last_)>300U) {
      candidate_=candidate; since_=now; pending_=true; stable_=false;
    }
    last_=now;
    if (uint32_t(now-since_)>=2000U) {
      rotation_=(candidate&1)!=0; known_=stable_=true;
    }
  }
  bool effective(uint8_t mode, bool invert, bool fallback) const {
    if (mode != Auto) return mode == Rotated;
    return known_ ? rotation_ != invert : fallback;
  }
  bool stable() const { return stable_; }
 private:
  float x_=0,y_=0,z_=0;
  uint32_t since_=0,last_=0;
  uint8_t candidate_=0;
  bool pending_=false,filtered_=false,stable_=false,known_=false,rotation_=false;
};

// LIS3DH: WHO_AM_I=0x33, 50Hz XYZ, +/-2g high-resolution, BDU.
// Adafruit's onboard address is 0x19; accept 0x18 only after identity check.
class Lis3dh {
 public:
  enum Result { Error, NoData, Sample };
  uint8_t address() const { return address_; }
  template<class Bus> bool begin(Bus& bus) {
    address_=0;
    for (uint8_t address : {uint8_t(0x19),uint8_t(0x18)}) {
      address_=address; uint8_t identity=0;
      if (readRegisters(bus,0x0f,&identity,1) && identity==0x33 &&
          writeRegister(bus,0x23,0x88) && writeRegister(bus,0x20,0x47)) return true;
    }
    address_=0; return false;
  }
  template<class Bus> Result read(Bus& bus, float& x, float& y, float& z) {
    uint8_t status=0,data[6];
    if (!address_ || !readRegisters(bus,0x27,&status,1)) return Error;
    if (!(status&0x08)) return NoData;
    if (!readRegisters(bus,0xa8,data,6)) return Error;
    x=decode(data);y=decode(data+2);z=decode(data+4);return Sample;
  }
 private:
  static float decode(const uint8_t* p) {
    const uint16_t raw=uint16_t(p[0]) | (uint16_t(p[1])<<8);
    const int value=raw&0x8000 ? int(raw)-65536 : int(raw);
    return value/16000.0f;
  }
  template<class Bus> bool writeRegister(Bus& bus,uint8_t reg,uint8_t value) {
    bus.beginTransmission(address_);bus.write(reg);bus.write(value);
    return bus.endTransmission()==0;
  }
  template<class Bus> bool readRegisters(Bus& bus,uint8_t reg,uint8_t* out,uint8_t size) {
    bus.beginTransmission(address_);bus.write(reg);
    if(bus.endTransmission(false)!=0)return false;
    if(bus.requestFrom(address_,size)!=size){while(bus.available())bus.read();return false;}
    for(uint8_t i=0;i<size;++i)out[i]=uint8_t(bus.read());return true;
  }
  uint8_t address_=0;
};
} // namespace AutoMatrixOrientation
