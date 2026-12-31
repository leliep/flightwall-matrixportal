#!/usr/bin/env python3
"""Compile and query the generated public-domain polygon geography."""
from pathlib import Path
import subprocess,tempfile,hashlib
root=Path(__file__).resolve().parents[1]
p=root/'src/FlightRegions.generated.inc';before=p.read_bytes()
subprocess.run(['python3',str(root/'tools/generate_flight_regions.py')],check=True);assert p.read_bytes()==before
code=r'''
#include "FlightRegions.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <string>
int main(){
 using FlightRegions::locate;
 for(auto test:{std::make_tuple(51.1,6.8,"Deutschland"),{51.5,-.12,"England"},{56.,-4.,"Schottland"},{48.85,2.35,"Frankreich"},{40.71,-74.,"Vereinigte Staaten"}}){auto p=locate(std::get<0>(test),std::get<1>(test));std::cout<<p.name<<"\n";assert(std::string(p.name)==std::get<2>(test));}
 assert(std::string(locate(51.5,-.12,true).name)=="England");
 for(auto test:{std::make_pair(55.,3.),{45.,-30.},{35.,18.},{0.,-150.},{44.,-87.}}){auto p=locate(test.first,test.second);std::cout<<test.first<<","<<test.second<<": "<<p.name<<"\n";assert(p.approximate);}
 assert(!locate(NAN,5).name[0]);assert(!locate(100,0).name[0]);
 assert(std::string(locate(55,3).name).find("Nordsee")!=std::string::npos);
 assert(std::string(locate(44,-87).name).find("Pazif") == std::string::npos);
}
'''.replace('#include <cmath>','#include <cmath>\n#include <tuple>')
with tempfile.TemporaryDirectory()as d:
 p=Path(d);(p/'test.cpp').write_text(code)
 subprocess.run(['c++','-std=c++17','-I'+str(root/'include'),str(p/'test.cpp'),str(root/'src/FlightRegions.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
