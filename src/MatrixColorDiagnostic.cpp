// Standalone application: built only by matrixportal_color_diagnostic_128x64.
#ifdef FLIGHTWALL_COLOR_DIAGNOSTIC
#include <Arduino.h>
#include <Adafruit_Protomatter.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <Update.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <esp_ota_ops.h>
#include "secrets.h"
#include "ColorDiagnosticPatterns.hpp"
#include <new>
#include <atomic>

constexpr char Version[]="FlightWall-ColorDiag-1.0";
constexpr char Variant[]="matrixportal_s3_128x64";
constexpr uint32_t Magic=0x43443188;
struct Options {uint32_t magic,check;uint8_t depth,brightness,rotation,pattern;};
RTC_NOINIT_ATTR Options retained;
Options options;
uint32_t checksum(const Options&o){return Magic^(o.depth<<24)^(o.brightness<<16)^(o.rotation<<8)^o.pattern;}
void remember(){retained=options;retained.magic=Magic;retained.check=checksum(retained);}
// Pins exactly match the running .148 128x64 build, including the R/B swap.
uint8_t rgbPins[]={40,41,42,37,39,38},addrPins[]={45,36,48,35,21};
Adafruit_Protomatter*panel=nullptr;
WebServer server(80);
String ssid,password,otaPassword;
int matrixStatus=-1;uint8_t activeDepth=3;std::atomic<uint32_t> allocationsFailed{0},lastFailedSize{0},lastFailedCaps{0};
uint32_t beforeInternal=0,afterInternal=0,beforeDma=0,afterDma=0;
uint32_t rendered=0,httpRequests=0,wifiDisconnects=0,rebootAt=0;
uint32_t previousLoop=0,maxLoopUs=0,lastFrameAt=0,sampleAt=0,sampleCount=0;
float refreshHz=0,minRefresh=100000,maxRefresh=0,meanRefresh=0,renderFps=0;
uint32_t lastRendered=0,startedAt=0;bool uploading=false,uploadOk=false,apActive=false;
size_t uploadBytes=0;String uploadError;
uint32_t offlineAt=0;bool wasConnected=false;
char logs[3072]={};size_t logBytes=0;
void logLine(const char*line){
 Serial.printf("%lu %s\r\n",static_cast<unsigned long>(millis()),line);
 char entry[256];const int n=snprintf(entry,sizeof(entry),"%lu %s\n",static_cast<unsigned long>(millis()),line);
 const size_t count=min(size_t(max(0,n)),sizeof(entry)-1);
 if(logBytes+count>=sizeof(logs)){logBytes=0;logs[0]=0;}
 memcpy(logs+logBytes,entry,count);logBytes+=count;logs[logBytes]=0;
}
void allocationFailed(size_t size,uint32_t caps,const char*){++allocationsFailed;lastFailedSize=size;lastFailedCaps=caps;}
uint32_t internalFree(){return heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);}
uint32_t dmaFree(){return heap_caps_get_free_size(MALLOC_CAP_DMA|MALLOC_CAP_8BIT);}
unsigned patternNow(){return options.pattern==255?(millis()/8000)%6:options.pattern;}
void drawPattern(){
 if(!panel||matrixStatus!=PROTOMATTER_OK||uploading)return;
 panel->setRotation(options.rotation?2:0);
 ColorDiagnostic::draw(*panel,patternNow(),options.brightness,millis());
 panel->setTextSize(1);panel->setTextWrap(false);panel->setTextColor(ColorDiagnostic::rgb(255,255,255,options.brightness));panel->setCursor(0,0);
 panel->printf("%u BP %s",options.depth,ColorDiagnostic::name(patternNow()));
 panel->show();++rendered;
}
bool auth(){
 if(otaPassword.length()>=8&&server.authenticate("admin",otaPassword.c_str()))return true;
 server.requestAuthentication();return false;
}
bool changeAuth(){if(!auth())return false;if(server.header("X-FlightWall-Diagnostic")!="1"){server.send(403,"text/plain","Diagnostic header required");return false;}return true;}
String statusJson(){
 String j;j.reserve(2200);
 j="{\"version\":\"";j+=Version;j+="\",\"device_variant\":\"";j+=Variant;
 j+="\",\"diagnostic\":true,\"stored_configuration_read_only\":true,\"bitplanes\":"+String(activeDepth);
 j+=",\"rgb_input\":\"RGB565 (max. 65536 colors)\",\"clock_configured_hz\":17777778";
 j+=",\"matrix_status\":"+String(matrixStatus)+",\"refresh_hz\":"+String(refreshHz,2);
 j+=",\"refresh_min_hz\":"+String(sampleCount?minRefresh:0,2)+",\"refresh_max_hz\":"+String(maxRefresh,2)+",\"refresh_mean_hz\":"+String(meanRefresh,2);
 j+=",\"refresh_samples\":"+String(sampleCount)+",\"render_fps\":"+String(renderFps,2)+",\"rendered_frames\":"+String(rendered);
 j+=",\"brightness_percent\":"+String(options.brightness)+",\"rotation_180\":"+(options.rotation?String("true"):String("false"));
 j+=",\"pattern\":"+String(options.pattern)+",\"current_pattern\":"+String(patternNow());
 j+=",\"free_internal_bytes\":"+String(internalFree())+",\"largest_internal_block_bytes\":"+String(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));
 j+=",\"minimum_internal_bytes\":"+String(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));
 j+=",\"dma_free_bytes\":"+String(dmaFree())+",\"dma_largest_block_bytes\":"+String(heap_caps_get_largest_free_block(MALLOC_CAP_DMA|MALLOC_CAP_8BIT));
 j+=",\"matrix_internal_allocation_delta\":"+String(beforeInternal-afterInternal)+",\"matrix_dma_allocation_delta\":"+String(beforeDma-afterDma);
 j+=",\"psram_size_bytes\":"+String(ESP.getPsramSize())+",\"psram_free_bytes\":"+String(ESP.getFreePsram());
 j+=",\"allocation_failures\":"+String(allocationsFailed.load())+",\"last_failed_allocation_bytes\":"+String(lastFailedSize.load())+",\"last_failed_allocation_caps\":"+String(lastFailedCaps.load());
 j+=",\"wifi_connected\":"+String(WiFi.status()==WL_CONNECTED?"true":"false")+",\"wifi_rssi\":"+String(WiFi.RSSI());
 j+=",\"local_ip\":\""+WiFi.localIP().toString()+"\",\"setup_ap_active\":"+String(apActive?"true":"false");
 j+=",\"wifi_disconnects\":"+String(wifiDisconnects)+",\"http_requests\":"+String(httpRequests)+",\"max_loop_us\":"+String(maxLoopUs);
 j+=",\"restart_pending\":"+String(rebootAt?"true":"false");
 j+=",\"uptime_seconds\":"+String(millis()/1000)+",\"reset_reason\":"+String(int(esp_reset_reason()));
 const esp_partition_t*running=esp_ota_get_running_partition();
 j+=",\"application_partition\":\""+String(running?running->label:"")+"\",\"ota_ready\":"+String(otaPassword.length()>=8?"true":"false")+"}";
 return j;
}
void sendStatus(){++httpRequests;server.sendHeader("Cache-Control","no-store");server.send(200,"application/json",statusJson());}
const char Page[] PROGMEM=R"PAGE(<!doctype html><html lang="de"><meta charset="utf-8"><meta name="viewport" content="width=device-width"><title>FlightWall Farbtest .188</title><style>body{font:17px system-ui;background:#10151d;color:#eef3f8;max-width:950px;margin:25px auto;padding:15px}fieldset{border:1px solid #536a7b;border-radius:12px;margin:18px 0;padding:16px}label{display:inline-block;margin:8px}select,input,button{font:inherit;padding:8px}a{color:#7ee7f0}pre{white-space:pre-wrap;overflow-wrap:anywhere;font-size:14px}.hint{color:#acc0cf}button{cursor:pointer}</style><h1>FlightWall Farbtest · .188</h1><p>Eigenständiger Test für 128×64. FlightWall-Konfiguration, Profile und Lookups bleiben gespeichert. Keine ADS-B-, MQTT- oder Routenabfragen während des Tests.</p><fieldset><legend>Testbild und Farbtiefe</legend><form id="options"><label>Bitplanes<select id="depth"><option>3</option><option>4</option><option>5</option><option>6</option></select></label><label>Testbild<select id="pattern"><option value="255">Automatischer Wechsel</option><option value="0">RGB-Verlauf</option><option value="1">Graustufen</option><option value="2">Dunkelgrau</option><option value="3">RGB-Felder</option><option value="4">Bewegung</option><option value="5">Rohwerte (8 Zeilen)</option><option value="6">Schwarz</option><option value="7">Rot</option><option value="8">Grün</option><option value="9">Blau</option><option value="10">Weiß</option><option value="11">Schachbrett</option></select></label><label>Helligkeit %<input id="brightness" type="number" min="1" max="100" required style="width:75px"></label><label><input id="rotation" type="checkbox">180°</label><p><button>Test übernehmen</button> <a href="/control">Anmelden</a></p></form><p id="message" role="status"></p><p class="hint">Ein Wechsel der Bitplanes startet nur die Testsoftware neu. Testeinstellungen gelten vorübergehend; beim Einschalten startet der Test mit 3 Bitplanes. Reduzierte Helligkeit vermindert die sichtbaren Stufen. Die Rohwert-Rampen verwenden unabhängig davon 0–255 auf insgesamt acht Zeilen. RGB565 begrenzt Rot/Blau auf 32 und Grün auf 64 Eingangsstufen.</p></fieldset><fieldset><legend>Messwerte (alle 3 Sekunden)</legend><pre id="metrics">Lädt…</pre><p><a href="/api/diagnostic">JSON</a> · <a href="/api/log">Diagnoselog</a></p></fieldset><fieldset><legend>Zurück zu FlightWall</legend><p>Das gesicherte <b>matrixportal_s3_128x64-3.6.1-dual-target.148.bin</b> auswählen. Es wird nur die Anwendung aktualisiert; gespeicherte Einstellungen bleiben erhalten.</p><form method="post" action="/update" enctype="multipart/form-data"><input type="file" name="firmware" accept=".bin" required><button>FlightWall installieren</button></form></fieldset><script>
let initialized=false,busy=false;const id=s=>document.getElementById(s);
async function refresh(){if(busy)return;try{const r=await fetch('/api/diagnostic',{cache:'no-store'});if(!r.ok)throw Error('HTTP '+r.status);const s=await r.json();id('metrics').textContent=JSON.stringify(s,null,2);if(!initialized){id('depth').value=s.bitplanes;id('pattern').value=s.pattern;id('brightness').value=s.brightness_percent;id('rotation').checked=s.rotation_180;initialized=true}}catch(e){id('metrics').textContent='Noch nicht erreichbar: '+e.message}}
id('options').addEventListener('submit',async e=>{e.preventDefault();busy=true;try{const body=new URLSearchParams({depth:id('depth').value,pattern:id('pattern').value,brightness:id('brightness').value,rotation:id('rotation').checked?'1':'0'});const r=await fetch('/api/options',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded','X-FlightWall-Diagnostic':'1'},body});const s=await r.json();if(!r.ok)throw Error(s.error||'HTTP '+r.status);id('message').textContent=s.restarting?'Bitplanes geändert. Warte auf Neustart…':'Testbild übernommen.';if(s.restarting)initialized=false}catch(e){id('message').textContent='Fehler: '+e.message}finally{busy=false}});setInterval(refresh,3000);refresh();
</script></html>)PAGE";
bool number(const String&s,unsigned lo,unsigned hi,unsigned&out){if(!s.length()||s.length()>3)return false;unsigned v=0;for(size_t i=0;i<s.length();++i){if(s[i]<'0'||s[i]>'9')return false;v=v*10+s[i]-'0';}if(v<lo||v>hi)return false;out=v;return true;}
void applyOptions(){
 ++httpRequests;if(!changeAuth())return;unsigned depth,brightness,rotation,pattern;
 if(!number(server.arg("depth"),3,6,depth)||!number(server.arg("brightness"),1,100,brightness)||!number(server.arg("rotation"),0,1,rotation)||!number(server.arg("pattern"),0,255,pattern)||(pattern>=ColorDiagnostic::PatternCount&&pattern!=255)){
  server.send(400,"application/json","{\"error\":\"Ungültige Testoptionen\"}");return;
 }
 const bool restart=depth!=options.depth;options.depth=depth;options.brightness=brightness;options.rotation=rotation;options.pattern=pattern;remember();
 server.send(200,"application/json",restart?"{\"ok\":true,\"restarting\":true}":"{\"ok\":true,\"restarting\":false}");
 if(restart){rebootAt=millis()+1000;logLine("Bitplane switch requested; software restart");}else drawPattern();
}
void otaUpload(){
 if(otaPassword.length()<8||!server.authenticate("admin",otaPassword.c_str()))return;
 auto&u=server.upload();
 if(u.status==UPLOAD_FILE_START){
  uploadOk=false;uploadBytes=0;uploadError="";if(!u.filename.endsWith(".bin")){uploadError="Expected .bin application image";return;}
  uploading=true;if(panel&&matrixStatus==PROTOMATTER_OK)panel->stop();
  uploadOk=Update.begin(UPDATE_SIZE_UNKNOWN,U_FLASH);if(!uploadOk)uploadError="Cannot open OTA partition";
  logLine("Authenticated application OTA started; display stopped");
 }else if(u.status==UPLOAD_FILE_WRITE){
  if(!uploadOk)return;
  if(!uploadBytes&&(!u.currentSize||u.buf[0]!=0xe9)){Update.abort();uploadOk=false;uploadError="Invalid ESP32 image header";return;}
  const size_t n=Update.write(u.buf,u.currentSize);uploadBytes+=n;if(n!=u.currentSize){uploadOk=false;uploadError="Flash write failed";Update.abort();}
 }else if(u.status==UPLOAD_FILE_END){
  if(!uploadOk||!uploadBytes||!Update.end(true)){uploadOk=false;uploadError="Image validation failed";}else logLine("Application OTA verified; ready to restart");
 }else if(u.status==UPLOAD_FILE_ABORTED){Update.abort();uploadOk=false;uploadError="Upload aborted";uploading=false;if(panel&&matrixStatus==PROTOMATTER_OK)panel->resume();}
}
void finishOta(){
 ++httpRequests;if(!auth())return;
 const bool ok=uploadOk&&!Update.hasError()&&Update.isFinished();
 server.send(ok?200:500,"application/json",ok?"{\"ok\":true,\"message\":\"Firmware installed; restarting\"}":"{\"ok\":false,\"message\":\"Application update failed\"}");
 if(ok)rebootAt=millis()+1500;
 else{uploading=false;logLine(uploadError.c_str());if(panel&&matrixStatus==PROTOMATTER_OK)panel->resume();}
}
void setup(){
 Serial.begin(115200);startedAt=millis();heap_caps_register_failed_alloc_callback(allocationFailed);
 Preferences preferences;preferences.begin("flightwall",true); // READ ONLY, no migration/erase/write.
 ssid=preferences.getString("wifiSsid",WIFI_SSID);password=preferences.getString("wifiPass",WIFI_PASSWORD);otaPassword=preferences.getString("otaPass",OTA_PASSWORD);
 constexpr uint8_t levels[]={14,29,43,57,71,86,100};const uint8_t index=preferences.getUChar("brightness",1);
 options={Magic,0,3,levels[min<unsigned>(index,6)],1,255};
 // This .188 installation is currently effectively rotated 180 degrees.
 // The temporary checkbox can override this; production orientation is untouched.
 preferences.end();
 if(esp_reset_reason()==ESP_RST_SW&&retained.magic==Magic&&retained.check==checksum(retained)&&retained.depth>=3&&retained.depth<=6&&retained.brightness>=1&&retained.brightness<=100&&retained.rotation<=1&&(retained.pattern<ColorDiagnostic::PatternCount||retained.pattern==255))options=retained;
 remember();activeDepth=options.depth;beforeInternal=internalFree();beforeDma=dmaFree();
 panel=new(std::nothrow)Adafruit_Protomatter(128,options.depth,1,rgbPins,5,addrPins,2,47,14,true);
 matrixStatus=panel&&panel->getBuffer()?int(panel->begin()):int(PROTOMATTER_ERR_MALLOC);
 afterInternal=internalFree();afterDma=dmaFree();
 char line[256];snprintf(line,sizeof(line),"ColorDiag depth=%u matrix=%d internal=%lu DMA=%lu PSRAM=%lu; stored settings read only",options.depth,matrixStatus,static_cast<unsigned long>(afterInternal),static_cast<unsigned long>(afterDma),static_cast<unsigned long>(ESP.getPsramSize()));logLine(line);
 WiFi.persistent(false);WiFi.mode(WIFI_STA);WiFi.setHostname("flightwall-colortest-188");WiFi.setAutoReconnect(true);WiFi.begin(ssid.c_str(),password.c_str());
 const char*headers[]={"X-FlightWall-Diagnostic"};server.collectHeaders(headers,1);
 server.on("/",HTTP_GET,[]{++httpRequests;server.send_P(200,"text/html; charset=utf-8",Page);});
 server.on("/control",HTTP_GET,[]{if(auth())server.send_P(200,"text/html; charset=utf-8",Page);});
 server.on("/api/status",HTTP_GET,sendStatus);server.on("/api/diagnostic",HTTP_GET,sendStatus);server.on("/status",HTTP_GET,sendStatus);
 server.on("/api/log",HTTP_GET,[]{if(auth())server.send(200,"text/plain; charset=utf-8",logs);});
 server.on("/api/options",HTTP_POST,applyOptions);server.on("/update",HTTP_POST,finishOta,otaUpload);
 server.begin();drawPattern();sampleAt=millis();if(panel&&matrixStatus==PROTOMATTER_OK)panel->getFrameCount();
}
void loop(){
 const uint32_t now=millis(),us=micros();if(previousLoop)maxLoopUs=max(maxLoopUs,uint32_t(us-previousLoop));previousLoop=us;
 server.handleClient();
 if(rebootAt&&int32_t(millis()-rebootAt)>=0){if(panel&&matrixStatus==PROTOMATTER_OK)panel->stop();ESP.restart();}
 if(now-lastFrameAt>=40){lastFrameAt=now;drawPattern();}
 if(!uploading&&now-sampleAt>=1000){
  const uint32_t elapsed=now-sampleAt;refreshHz=panel&&matrixStatus==PROTOMATTER_OK?panel->getFrameCount()*1000.0f/elapsed:0;
  renderFps=(rendered-lastRendered)*1000.0f/elapsed;lastRendered=rendered;sampleAt=now;
  ++sampleCount;minRefresh=min(minRefresh,refreshHz);maxRefresh=max(maxRefresh,refreshHz);meanRefresh+=(refreshHz-meanRefresh)/sampleCount;
  if(sampleCount%5==0){char line[256];snprintf(line,sizeof(line),"depth=%u refresh=%.1fHz render=%.1ffps internal=%lu largest=%lu DMA=%lu RSSI=%d allocfail=%lu",options.depth,refreshHz,renderFps,static_cast<unsigned long>(internalFree()),static_cast<unsigned long>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)),static_cast<unsigned long>(dmaFree()),WiFi.RSSI(),static_cast<unsigned long>(allocationsFailed.load()));logLine(line);}
 }
 const bool connected=WiFi.status()==WL_CONNECTED;
 if(connected){if(!wasConnected){logLine("WiFi connected");wasConnected=true;}offlineAt=0;if(apActive){WiFi.softAPdisconnect(true);WiFi.mode(WIFI_STA);apActive=false;}}
 else{if(wasConnected){++wifiDisconnects;wasConnected=false;logLine("WiFi disconnected");}if(!offlineAt)offlineAt=now;
  if(now-offlineAt>=30000&&!apActive&&otaPassword.length()>=8){WiFi.mode(WIFI_AP_STA);apActive=WiFi.softAP("FlightWall-ColorTest-188",otaPassword.c_str());logLine("Recovery access point started");}}
 delay(1);
}
#endif
