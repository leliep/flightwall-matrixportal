#!/usr/bin/env python3
"""Compile the actual bounded phase model: transitions, gaps and identity safety."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
code=r'''
#include "FlightTracking.hpp"
#include <cassert>
#include <iostream>
using namespace FlightTracking;
int main(){
 char out[13];assert(normalize(" dlh00123 ",out,13));assert(!normalize("DLH 123",out,13));assert(!normalize("<script>",out,13));
 Tracker t;assert(!t.start("AA",0,60));assert(!t.start("DLH123",0,1441));assert(t.start("DLH123",0,60));
 assert(std::string(t.state(1))=="waiting");Sample s;s.latitude=51;s.longitude=6;s.groundKnown=true;s.onGround=true;s.speedKn=0;s.positionEpoch=100;
 auto obs=[&](uint32_t now){++s.positionEpoch;return t.observe("DLH00123","ABCDEF",s,now);};
 assert(obs(10000));assert(t.phase(10000)==Phase::Standing);assert(!t.observe("DLH123","123456",s,15000));assert(!t.observe("DLH123","",s,15000));
 assert(!t.observe("DLH123","ABCDEF",s,15000)); // repeated source timestamp
 assert(obs(20000));assert(t.phase(20000)==Phase::Standing);
 s.speedKn=10;assert(obs(30000));assert(obs(40000));assert(t.phase(40000)==Phase::Taxiing);
 s.airportKm=2;s.airportElevationFt=100;s.altitudeFt=100;s.speedKn=80;assert(obs(50000));
 s.speedKn=90;assert(obs(60000));assert(t.phase(60000)==Phase::Takeoff);
 s.onGround=false;s.altitudeFt=500;s.verticalFpm=1800;assert(obs(70000));assert(obs(80000));assert(t.phase(80000)==Phase::Departed);
 assert(t.phase(105000)==Phase::Climb);
 s.altitudeFt=35000;s.verticalFpm=0;assert(obs(110000));assert(obs(120000));assert(t.phase(120000)==Phase::Cruise);
 s.altitudeFt=3000;s.verticalFpm=-700;s.speedKn=180;s.airportKm=15;strcpy(s.airport,"DUS");assert(obs(130000));
 s.airportKm=14;assert(obs(140000));s.airportKm=13;assert(obs(150000));assert(t.phase(150000)==Phase::Approach);
 s.airportKm=3;s.altitudeFt=500;s.speedKn=140;assert(obs(160000));s.airportKm=2;assert(obs(170000));assert(t.phase(170000)==Phase::Landing);
 s.onGround=true;s.speedKn=40;assert(obs(180000));assert(obs(190000));assert(t.phase(190000)==Phase::Landed);
 assert(!t.fresh(240001));assert(std::string(t.state(240001))=="lost");
 s.onGround=false;s.altitudeFt=5000;assert(obs(300000));assert(t.phase(300000)==Phase::Airborne);assert(obs(310000));assert(t.phase(310000)!=Phase::Departed); // missed transition isn't reconstructed
 Sample unknown;unknown.latitude=51;unknown.longitude=6;unknown.positionEpoch=999;assert(t.observe("DLH123","ABCDEF",unknown,320000));unknown.positionEpoch++;assert(t.observe("DLH123","ABCDEF",unknown,330000));assert(t.phase(330000)==Phase::Unknown);
 assert(t.expire(3600000));assert(!t.active(3600000));assert(t.start("N829TD",UINT32_MAX-1000,1));assert(t.active(1000));assert(t.expire(60000));
 assert(t.start("DLH123",0,0));assert(t.active(86400001));t.stop();assert(!t.active(86400001));
 assert(t.start("DLH123",0,60));Sample delayed;delayed.latitude=51;delayed.longitude=6;delayed.positionAgeMs=15000;
 assert(t.observe("DLH123","ABCDEF",delayed,20000));assert(t.age(20000)==15000&&t.seenAt()==5000);assert(!t.fresh(50001));
 std::cout<<"Flight phases, timestamps, identity, gaps and timeout: OK\n";
}
'''
with tempfile.TemporaryDirectory()as d:
 p=Path(d);(p/'test.cpp').write_text(code)
 subprocess.run(['c++','-std=c++17','-Wall','-Wextra','-I'+str(root/'include'),str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
