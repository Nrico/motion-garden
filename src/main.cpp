#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <HTTPClient.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLE2902.h>
#include <math.h>
#include <Preferences.h>
#include "display.h"
#include "page.h"
WebServer web(80); DNSServer dns;
uint8_t imu=0; float ax=0,ay=0,az=1,gx=0,gy=0,gz=0;
float pitch=0,bright=.5,texture=0,energy=0,env=0,bx=0,by=0;
float turnAngle=0,gyroBiasZ=0,gyroBiasSum=0;
float restMagnitude=1,restSum=0;unsigned restSamples=0;
int voice=0,quality=0; bool hold=false; uint32_t sampleAt=0,sequence=0;
const char* voices[]={"DRONE","GLASS","WIND","BELL","FLUTE","PLUCK","MARIMBA","REED","CHOIR","WARM REED","HOLLOW REED","AIR REED"};
constexpr int VOICE_COUNT=sizeof(voices)/sizeof(voices[0]);
const char* qualities[]={"BALANCED","SOFT","PULSE"};
// Four explicit patch slots; no writes while merely playing or moving sliders.
struct Patch { uint32_t magic=0x4d470201; int voice=0,quality=0,mode=1,key=0,scale=0,octave=0,locked=0;float lockPosition=0,volume=.25f,attack=.12f,release=1.5f,sensitivity=1.2f; };
Patch patch; Preferences preferences; int activeSlot=-1;uint8_t savedMask=0;
bool physicalGate=false,webGate=false;uint32_t webGateAt=0,gateId=0,configId=1;int midiNote=60;
bool playing(){return physicalGate||(webGate&&millis()-webGateAt<1600);}
bool validPatch(const Patch& p){return p.magic==0x4d470201&&p.voice>=0&&p.voice<VOICE_COUNT&&p.quality>=0&&p.quality<3&&p.mode>=0&&p.mode<=1&&p.key>=0&&p.key<12&&p.scale>=0&&p.scale<5&&p.octave>=-2&&p.octave<=2&&p.locked>=0&&p.locked<=1&&isfinite(p.lockPosition)&&fabsf(p.lockPosition)<=1&&isfinite(p.volume)&&p.volume>=0&&p.volume<=.7f&&isfinite(p.attack)&&p.attack>=.015f&&p.attack<=2&&isfinite(p.release)&&p.release>=.1f&&p.release<=5&&isfinite(p.sensitivity)&&p.sensitivity>=.3f&&p.sensitivity<=3;}
void syncPatch(){voice=patch.voice;quality=patch.quality;hold=false;webGate=physicalGate=false;env=0;configId++;}
bool storePatch(int slot){patch.voice=voice;patch.quality=quality;String key=String("p")+slot;if(preferences.putBytes(key.c_str(),&patch,sizeof(patch))==sizeof(patch)){activeSlot=slot;savedMask|=1<<slot;preferences.putInt("last",slot);configId++;return true;}return false;}
bool loadPatch(int slot){Patch candidate;String key=String("p")+slot;if(preferences.getBytesLength(key.c_str())!=sizeof(candidate))return false;preferences.getBytes(key.c_str(),&candidate,sizeof(candidate));if(!validPatch(candidate))return false;patch=candidate;activeSlot=slot;preferences.putInt("last",slot);syncPatch();return true;}
void initPatches(){preferences.begin("motion-garden",false);for(int i=0;i<4;i++){String key=String("p")+i;Patch p;if(preferences.getBytesLength(key.c_str())==sizeof(p)){preferences.getBytes(key.c_str(),&p,sizeof(p));if(validPatch(p))savedMask|=1<<i;}}int slot=preferences.getInt("last",-1);if(slot>=0&&slot<4)loadPatch(slot);}
int selectedMidi(){static const int degrees[5][12]={{0,2,4,7,9},{0,3,5,7,10},{0,2,4,5,7,9,11},{0,2,3,5,7,8,10},{0,1,2,3,4,5,6,7,8,9,10,11}};const int counts[]={5,5,7,7,12};int n=counts[patch.scale];float position=patch.locked?patch.lockPosition:pitch;int index=constrain(int(roundf((position+1)*n)),0,2*n);return constrain(48+patch.key+patch.octave*12+12*(index/n)+degrees[patch.scale][index%n],0,127);}
void setMode(){patch.mode=1-patch.mode;hold=false;webGate=physicalGate=false;env=0;configId++;}
void setLock(){patch.locked=!patch.locked;patch.lockPosition=pitch;configId++;}
BLECharacteristic* midi=nullptr; volatile bool bleConnected=false,reAdvertise=false;
struct Callbacks:BLEServerCallbacks{
 void onConnect(BLEServer*) override {bleConnected=true;}
 void onDisconnect(BLEServer*) override {bleConnected=false;reAdvertise=true;}
};
bool rd(uint8_t r,uint8_t* b,size_t n){Wire.beginTransmission(imu);Wire.write(r);if(Wire.endTransmission(false))return false;if(Wire.requestFrom(imu,(uint8_t)n)!=n)return false;for(size_t i=0;i<n;i++)b[i]=Wire.read();return true;}
bool wr(uint8_t r,uint8_t v){Wire.beginTransmission(imu);Wire.write(r);Wire.write(v);return Wire.endTransmission()==0;}
void initIMU(){Wire.begin(12,11,400000);Wire.setTimeOut(10);uint8_t id=0;for(uint8_t a:{uint8_t(0x6a),uint8_t(0x6b)}){imu=a;if(rd(0,&id,1)&&id==5)break;imu=0;}if(!imu)return;wr(0x60,255);delay(100);bool ok=wr(2,0x40)&&wr(8,0)&&wr(3,0x34)&&wr(4,0x74)&&wr(6,0x55)&&wr(8,3);if(!ok)imu=0;}
void sample(){float sensorDt=constrain((millis()-sampleAt)*.001f,0.f,.1f);uint8_t b[12];if(!imu||!rd(0x35,b,12))return;float v[6];for(int i=0;i<6;i++)v[i]=(int16_t)(b[2*i]|(uint16_t(b[2*i+1])<<8))/(i<3?2048.f:16.384f);
 // A gyro that isn't reporting reads -32768 on every axis. Count that as still, or it would look like constant shaking.
 if(v[3]<-1999.9f&&v[4]<-1999.9f&&v[5]<-1999.9f)v[3]=v[4]=v[5]=0;
 ax+=.18f*(v[0]-ax);ay+=.18f*(v[1]-ay);az+=.18f*(v[2]-az);gx=v[3];gy=v[4];gz=v[5];sampleAt=millis();
 pitch=constrain(-(atan2f(ax,sqrtf(ay*ay+az*az)) - bx)/1.1f,-1.f,1.f);
 bright=constrain(.5f-(atan2f(ay,sqrtf(ax*ax+az*az))-by)/2.2f,0.f,1.f);
 texture+=.12f*(constrain(fmaxf(0.f,sqrtf(gx*gx+gy*gy+gz*gz)-6.f)/240.f,0.f,1.f)-texture);
 float magnitude=sqrtf(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);float target=constrain(fmaxf(0.f,fabsf(magnitude-restMagnitude)-.025f)*1.8f+texture*.8f,0.f,1.f);
 if(restSamples<60){restSum+=magnitude;gyroBiasSum+=gz;restSamples++;energy=env=0;if(restSamples==60){restMagnitude=restSum/60;gyroBiasZ=gyroBiasSum/60;turnAngle=0;bx=atan2f(ax,sqrtf(ay*ay+az*az));by=atan2f(ay,sqrtf(ax*ax+az*az));}return;}
 float spin=gz-gyroBiasZ;if(fabsf(spin)>1.2f)turnAngle+=spin*sensorDt*PI/180.f;turnAngle=atan2f(sinf(turnAngle),cosf(turnAngle));
 energy+=.2f*(target-energy);float e=patch.mode?(playing()?fmaxf(.55f,energy):0):(hold?fmaxf(.55f,energy):energy);float attack=quality==1?.025f:.19f,release=quality==1?.008f:.025f;env+=(e>env?attack:release)*(e-env);
}
void center(){turnAngle=0;gyroBiasZ=gz;restMagnitude=sqrtf(ax*ax+ay*ay+az*az);bx=atan2f(ax,sqrtf(ay*ay+az*az));by=atan2f(ay,sqrtf(ax*ax+az*az));}
String state(){midiNote=selectedMidi();char s[1400];snprintf(s,sizeof(s),"{\"seq\":%lu,\"pitch\":%.4f,\"bright\":%.4f,\"texture\":%.4f,\"energy\":%.4f,\"env\":%.4f,\"voice\":%d,\"quality\":%d,\"hold\":%s,\"imu\":%s,\"ble\":%s,\"clients\":%d,\"mode\":%d,\"key\":%d,\"scale\":%d,\"octave\":%d,\"locked\":%s,\"note\":%d,\"gate\":%s,\"gateId\":%lu,\"configId\":%lu,\"slot\":%d,\"savedMask\":%d,\"volume\":%.3f,\"attack\":%.3f,\"release\":%.3f,\"sensitivity\":%.3f}",(unsigned long)sequence,pitch,bright,texture,energy,env,voice,quality,hold?"true":"false",imu&&millis()-sampleAt<500?"true":"false",bleConnected?"true":"false",WiFi.softAPgetStationNum(),patch.mode,patch.key,patch.scale,patch.octave,patch.locked?"true":"false",midiNote,playing()?"true":"false",(unsigned long)gateId,(unsigned long)configId,activeSlot,savedMask,patch.volume,patch.attack,patch.release,patch.sensitivity);String result(s);result.remove(result.length()-1);char motion[220];snprintf(motion,sizeof(motion),",\"turn\":%.4f,\"gx\":%.3f,\"gy\":%.3f,\"gz\":%.3f}",turnAngle,-gx,-gy,gz-gyroBiasZ);return result+motion;}
void action(String a){if(a=="voice"){voice=(voice+1)%VOICE_COUNT;patch.voice=voice;configId++;}else if(a=="quality"){quality=(quality+1)%3;patch.quality=quality;configId++;}else if(a=="mode")setMode();else if(a=="lock")setLock();else if(a=="press"){if(!webGate||millis()-webGateAt>=1600)gateId++;webGate=true;webGateAt=millis();}else if(a=="release")webGate=false;else if(a=="hold"&&!patch.mode)hold=!hold;else if(a=="center")center();else if(a=="panic"){hold=false;webGate=physicalGate=false;env=0;energy=0;}sequence++;}
void initBLE(){BLEDevice::init("Motion Garden MIDI");auto server=BLEDevice::createServer();server->setCallbacks(new Callbacks());auto service=server->createService("03b80e5a-ede8-4b33-a751-6ce34ec4c700");midi=service->createCharacteristic("7772e5db-3868-4112-a1a9-f2669d106bf3",BLECharacteristic::PROPERTY_READ|BLECharacteristic::PROPERTY_NOTIFY|BLECharacteristic::PROPERTY_WRITE_NR);midi->addDescriptor(new BLE2902());service->start();auto adv=BLEDevice::getAdvertising();adv->addServiceUUID(service->getUUID());adv->setScanResponse(true);adv->start();}
void sendCC(int cc,float value){uint32_t t=millis()&8191;uint8_t b[]={uint8_t(0x80|(t>>7)),uint8_t(0x80|(t&127)),0xb0,uint8_t(cc),uint8_t(constrain(int(value*127),0,127))};midi->setValue(b,5);midi->notify();}
void pollBLE(){static uint32_t refresh=0;if(reAdvertise){reAdvertise=false;BLEDevice::startAdvertising();}if(!bleConnected)return;static int last[5]={-1,-1,-1,-1,-1};float values[]={(pitch+1)*.5f,bright,texture,env,float(voice)/(VOICE_COUNT-1)};int cc[]={16,74,1,11,20};for(int i=0;i<5;i++){int v=constrain(int(values[i]*127),0,127);if(v!=last[i]||millis()-refresh>2000){sendCC(cc[i],values[i]);last[i]=v;}}if(millis()-refresh>2000)refresh=millis();}
// Compact 3x5 lettering keeps connection instructions readable on the tiny panel.
const char* letters="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.:/- ";
const uint16_t glyphs[]={0x5bea,0x3aeb,0x624e,0x3b6b,0x72cf,0x12cf,0x6b4e,0x5bed,0x7497,0x2b24,0x5aed,0x7249,0x5bfd,0x5ffd,0x2b6a,0x12eb,0x6f6a,0x5aeb,0x388e,0x2497,0x7b6d,0x2b6d,0x5fed,0x5aad,0x24ad,0x72a7,0x7b6f,0x749a,0x72a3,0x38a3,0x49ed,0x38cf,0x2ace,0x24a7,0x2aaa,0x39aa,0x2000,0x410,0x12a4,0x1c0,0x0};
void px(int x,int y,uint16_t c){if(x>=0&&x<128&&y>=0&&y<128)fb[y*128+x]=c;}
void text(int x,int y,const char* s,uint16_t c){for(;*s;s++,x+=4){auto g=strchr(letters,*s);if(!g)continue;uint16_t bits=glyphs[g-letters];for(int r=0;r<5;r++)for(int k=0;k<3;k++)if(bits&(1<<(r*3+k)))px(x+k,y+r,c);}}
// Full-size letters, for what has to be typed exactly.
void textBig(int x,int y,const char* s,uint16_t c){for(;*s;s++,x+=6)for(int i=0;i<5;i++)for(int j=0;j<7;j++)if(FONT5X7[uint8_t(*s)*5+i]>>j&1)px(x+i,y+j,c);}
void render(){memset(fb,0,32768);float time=millis()*.001f;
 float cx=64+pitch*25,cy=55-(bright-.5f)*24;float angle=turnAngle;float ca=cosf(angle),sa=sinf(angle);float impact=energy;float rx=1-.22f*fabsf(pitch),ry=1-.32f*fabsf((bright-.5f)*2);
 // Faint stage grid bends toward the board's lean.
 for(int line=0;line<7;line++){int start=8+line*18;for(int k=0;k<65;k++){float f=k/64.f;int x=start+(cx-64)*f;int y=25+k;px(x,y,0x0842);}}
 for(int ring=0;ring<7;ring++){float prevX=0,prevY=0;for(int j=0;j<=144;j++){float a=j*2*PI/144;float radius=8+ring*2+env*3+energy*2+sin(a*5+time*.25f+ring*.35f)*(1+texture*5);float localX=cosf(a)*radius*rx,localY=sinf(a)*radius*ry;int x=cx+localX*ca-localY*sa,y=cy+localX*sa+localY*ca;int red=voice>=9?18:6;uint16_t c=(red<<11)|((int)(20+ring*5+env*9)<<5)|31;if(j){int steps=fmaxf(fabsf(x-prevX),fabsf(y-prevY))+1;for(int k=0;k<=steps;k++)px(prevX+(x-prevX)*k/steps,prevY+(y-prevY)*k/steps,c);}prevX=x;prevY=y;}}
 // The direction marker makes signed twisting visible, even at rest.
 for(int k=0;k<10;k++){float r=23+k*.5f;px(cx+cosf(angle)*r,cy+sinf(angle)*r,0xffe0);}
 for(int k=0;k<12;k++){float f=k/12.f;px(cx+constrain(-gy/9.f,-35.f,35.f)*f,cy+constrain(gx/9.f,-35.f,35.f)*f,0x7fff);}
 for(int k=0;k<int(env*16+1);k++)px(4+k,83,0x7fe0);
 text(3,3,"MOTION GARDEN",0xffff);text(3,13,voices[voice],0x7fff);text(70,13,patch.mode?"PERFORM":hold?"HOLD":"GESTURE",0x7fff);char info[32];const char* noteNames[]={"C","CS","D","DS","E","F","FS","G","GS","A","AS","B"};int note=selectedMidi();snprintf(info,sizeof(info),"%s%d %s %s",noteNames[note%12],note/12-1,patch.locked?"LOCK":"FREE",playing()?"PLAY":"");text(3,89,info,0xffff);snprintf(info,sizeof(info),"X%d Y%d R%d",int(pitch*63),int((bright-.5f)*126),int(turnAngle*180/PI));text(3,99,info,0x7fff);text(89,99,qualities[quality],0xffff);if(!imu||millis()-sampleAt>500)text(3,89,"IMU ERROR",0xf800);if(!WiFi.softAPgetStationNum()){text(3,109,"PHONE: JOIN WIFI MOTION-GARDEN",0x7fff);textBig(3,118,"password motion123",0xffff);}
 else{text(3,109,"PHONE: OPEN THIS IN A BROWSER",0x7fff);textBig(3,118,"192.168.4.1",0xffff);}present();}

// Left, middle, right, with the picture upright and the buttons below it.
struct Button{int pin;bool raw=false,down=false,fired=false;uint32_t changed=0,at=0;};Button buttons[]={{0},{47},{48}};
void pollButtons(){uint32_t now=millis();for(int i=0;i<3;i++){auto& b=buttons[i];bool d=digitalRead(b.pin)==LOW;if(d!=b.raw){b.raw=d;b.changed=now;}if(d!=b.down&&now-b.changed>=18){b.down=d;if(d){b.at=now;b.fired=false;if(i==0&&patch.mode){physicalGate=true;gateId++;}}else{if(i==0&&patch.mode)physicalGate=false;else if(!b.fired){if(i==0)action("voice");else if(i==1)action(patch.mode?"voice":"quality");else action("lock");}}}if(b.down&&!b.fired&&now-b.at>700&&!(i==0&&patch.mode)){b.fired=true;if(i==2)action("mode");else action("center");}}}

void selfTest(void*){for(const char* path:{"/","/state"}){HTTPClient h;h.setTimeout(3000);h.begin(String("http://127.0.0.1")+path);int code=h.GET();String body=h.getString();Serial.printf("HTTP TEST %s code=%d bytes=%u valid=%d\n",path,code,body.length(),code==200&&(String(path)=="/"?body.indexOf("Sound, shaped")>=0:body.indexOf("pitch")>=0));h.end();}int savedVoice=voice;for(int i=0;i<VOICE_COUNT;i++){HTTPClient h;h.setTimeout(3000);h.begin("http://127.0.0.1/action");h.addHeader("Content-Type","application/x-www-form-urlencoded");int code=h.POST(String("a=select&voice=")+i);String body=h.getString();Serial.printf("VOICE TEST %d code=%d valid=%d\n",i,code,code==200&&body.indexOf(String("\"voice\":")+i)>=0);h.end();}voice=savedVoice;patch.voice=savedVoice;configId++;vTaskDelete(nullptr);}
volatile bool diagnosticActive=false;
void diagnostic(void*){diagnosticActive=true;while(Serial.available())Serial.read();Serial.println("DIAG_READY");String line;uint32_t until=millis()+180000;while(millis()<until){while(Serial.available()){char c=Serial.read();if(c=='\n'){line.trim();if(line=="exit"){Serial.println("DIAG_DONE");diagnosticActive=false;vTaskDelete(nullptr);}else{HTTPClient h;h.setTimeout(4000);if(line.startsWith("GET ")){h.begin(String("http://127.0.0.1")+line.substring(4));int code=h.GET();Serial.printf("RESULT %d %s\n",code,h.getString().c_str());}else{h.begin("http://127.0.0.1/action");h.addHeader("Content-Type","application/x-www-form-urlencoded");int code=h.POST(line);Serial.printf("RESULT %d %s\n",code,h.getString().c_str());}h.end();}line="";}else if(line.length()<512)line+=c;}delay(2);}Serial.println("DIAG_TIMEOUT");diagnosticActive=false;vTaskDelete(nullptr);}
void setup(){Serial.begin(115200);initPatches();for(auto& b:buttons)pinMode(b.pin,INPUT_PULLUP);fb=(uint16_t*)heap_caps_malloc(32768,MALLOC_CAP_INTERNAL);for(int i=0;i<2;i++)dmaBuf[i]=(uint8_t*)heap_caps_malloc(32768,MALLOC_CAP_DMA);if(!fb||!dmaBuf[0]||!dmaBuf[1]){Serial.println("Framebuffer allocation failed");while(true)delay(1000);}screenBegin();initIMU();WiFi.mode(WIFI_AP);WiFi.softAP("Motion-Garden","motion123",6,false,4);WiFi.setSleep(false);dns.start(53,"*",WiFi.softAPIP());
 web.on("/",HTTP_GET,[]{web.sendHeader("Cache-Control","no-store");web.send_P(200,"text/html",PAGE);});
 web.on("/state",HTTP_GET,[]{web.sendHeader("Cache-Control","no-store");web.send(200,"application/json",state());});
 web.on("/action",HTTP_POST,[]{String a=web.arg("a");if(a=="select"){String n=web.arg("voice");bool digits=n.length()>0&&n.length()<=2;for(unsigned i=0;i<n.length();i++)digits=digits&&n[i]>='0'&&n[i]<='9';if(!digits||n.toInt()>=VOICE_COUNT){web.send(400,"text/plain","Invalid voice");return;}voice=n.toInt();patch.voice=voice;configId++;sequence++;}else if(a=="save"||a=="load"){String n=web.arg("slot");if(n.length()!=1||n[0]<'0'||n[0]>'3'){web.send(400,"text/plain","Invalid patch slot");return;}int slot=n.toInt();if(a=="save"){if(!storePatch(slot)){web.send(500,"text/plain","Patch storage failed");return;}}else if(!loadPatch(slot)){web.send(404,"text/plain","This patch slot is empty");return;}}else if(a=="settings"){Patch next=patch;next.voice=voice;next.quality=quality;for(int i=0;i<8;i++){const char* key[]={"key","scale","octave","mode","volume","attack","release","sensitivity"};if(!web.hasArg(key[i]))continue;String value=web.arg(key[i]);char* end=nullptr;float number=strtof(value.c_str(),&end);if(!value.length()||*end||!isfinite(number)||fabsf(number)>1000||(i<4&&number!=floorf(number))){web.send(400,"text/plain","Invalid setting");return;}switch(i){case 0:next.key=number;break;case 1:next.scale=number;break;case 2:next.octave=number;break;case 3:next.mode=number;break;case 4:next.volume=number;break;case 5:next.attack=number;break;case 6:next.release=number;break;case 7:next.sensitivity=number;break;}}if(!validPatch(next)){web.send(400,"text/plain","Setting out of range");return;}bool modeChanged=next.mode!=patch.mode;patch=next;if(modeChanged){hold=false;webGate=physicalGate=false;env=0;}configId++;}else{if(a!="voice"&&a!="quality"&&a!="hold"&&a!="center"&&a!="panic"&&a!="mode"&&a!="lock"&&a!="press"&&a!="release"){web.send(400,"text/plain","Unknown action");return;}action(a);}web.sendHeader("Cache-Control","no-store");web.send(200,"application/json",state());});
 web.onNotFound([]{web.sendHeader("Location","http://192.168.4.1/",true);web.send(302,"text/plain","");});web.begin();initBLE();Serial.printf("Motion Garden ready; IMU=%02x IP=%s heap=%u\n",imu,WiFi.softAPIP().toString().c_str(),ESP.getFreeHeap());}
void loop(){dns.processNextRequest();web.handleClient();pollButtons();static uint32_t last=0,draw=0,log=0;if(millis()-last>=20){last=millis();sample();sequence++;}if(millis()-draw>=50){draw=millis();render();pollBLE();}if(!diagnosticActive&&Serial.available()){int c=Serial.read();if(c=='j')Serial.println(state());if(c=='t'){diagnosticActive=true;xTaskCreate(diagnostic,"diag",10000,nullptr,1,nullptr);}if(c=='w')xTaskCreate(selfTest,"httpcheck",8192,nullptr,1,nullptr);if(c=='f'){Serial.println("FRAME_START");Serial.write((uint8_t*)fb,32768);Serial.println("FRAME_END");}if(c=='v')action("voice");if(c=='q')action("quality");if(c=='h')action("hold");if(c=='c')action("center");if(c=='m')action("mode");if(c=='l')action("lock");if(c=='p'){physicalGate=true;gateId++;}if(c=='o')physicalGate=false;}if(!diagnosticActive&&millis()-log>10000){log=millis();Serial.println(state());}delay(1);}
