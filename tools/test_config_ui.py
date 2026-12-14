#!/usr/bin/env python3
"""Compile the actual UI assets and save handler; check browser-JS syntax."""
from pathlib import Path
import subprocess,tempfile,re
root=Path(__file__).resolve().parents[1];main=(root/'src/main.cpp').read_text()
a=main.index('void handleWebSave()');save=main[a:main.index('\n}\n',a)+3]
code=r'''
#include "ConfigUi.hpp"
#include "SiteName.hpp"
#include <Arduino.h>
#include <cassert>
#include <iostream>
#include <map>
bool uiEnglish=false,wifiSettingsChanged=false,otaSettingsChanged=false,applyOk=true;
String wifiSettingsError,otaSettingsError;
int applies=0;
struct Server {int status=0;std::string body;std::map<std::string,String> args,headers;
 bool hasArg(const char*k){return args.count(k);}String arg(const char*k){return args[k];}String header(const char*k){return headers[k];}
 void sendHeader(const char*k,const char*v){headers[k]=v;}
 void send(int n,const char*,const String&v){status=n;body=v.c_str();}
}webServer;
const char *uiText(const char*d,const char*){return d;}String htmlEscape(String s){return s;}
bool applyWebSettings(){++applies;if(!applyOk)webServer.status=503;return applyOk;}
'''+save+r'''
void reset(){webServer={};wifiSettingsChanged=false;otaSettingsChanged=false;wifiSettingsError="";otaSettingsError="";applyOk=true;applies=0;}
int main(int argc,char**){
 if(argc>1){std::cout<<configUiStyle()<<"\n"<<configUiScript();return 0;}
 reset();webServer.headers["X-FlightWall-Config"]="1";handleWebSave();assert(webServer.status==200&&webServer.body=="{\"ok\":true,\"restart\":false}"&&applies==1);
 reset();webServer.headers["X-FlightWall-Config"]="1";wifiSettingsChanged=true;handleWebSave();assert(webServer.status==200&&webServer.body=="{\"ok\":true,\"restart\":true}");
 reset();webServer.headers["X-FlightWall-Config"]="1";otaSettingsChanged=true;handleWebSave();assert(webServer.status==200&&webServer.body=="{\"ok\":true,\"restart\":true}");
 reset();handleWebSave();assert(webServer.status==303&&webServer.headers["Location"]==String("/config"));
 reset();wifiSettingsError="Invalid Wi-Fi";handleWebSave();assert(webServer.status==400&&webServer.body.find("Invalid Wi-Fi")!=std::string::npos);
 reset();otaSettingsError="Invalid OTA";handleWebSave();assert(webServer.status==400&&webServer.body.find("Invalid OTA")!=std::string::npos);
 reset();webServer.args["siteName"]="bad\nname";handleWebSave();assert(webServer.status==400&&applies==0);
 reset();applyOk=false;handleWebSave();assert(webServer.status==503&&applies==1);
 std::cout<<"Config UI: real asset compilation and save responses, restart flags, old-client redirects and validation failures passed\n";
}
'''
with tempfile.TemporaryDirectory(prefix='flightwall-config-ui-')as tmp:
 p=Path(tmp);(p/'test.cpp').write_text(code)
 subprocess.run(['c++','-std=c++11','-DPROGMEM=','-fsanitize=address,undefined','-I'+str(root/'tools/test_support'),'-I'+str(root/'include'),str(p/'test.cpp'),str(root/'src/ConfigUi.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
 assets=subprocess.check_output([str(p/'test'),'assets'],text=True)
 js=re.search(r'<script>(.*?)</script>',assets,re.S)[1]
 subprocess.run(['node','--check','-'],input=js,text=True,check=True)
 print('Config UI: actual browser script syntax passed')
