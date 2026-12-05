// 主机端状态机测试（28 项）：cd tests && c++ -std=c++17 -w -I. eap_norestart_host_test.cpp -o t && ./t
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <string>
#include <map>
// ---- stubs ----
typedef int esp_err_t; enum {ESP_OK=0,ESP_ERR_INVALID_STATE=0x103,ESP_ERR_TIMEOUT=0x107};
typedef int esp_reset_reason_t; enum {ESP_RST_POWERON=1,ESP_RST_SW=3,ESP_RST_BROWNOUT=15};
static esp_reset_reason_t g_rr=ESP_RST_POWERON; esp_reset_reason_t esp_reset_reason(){return g_rr;}
static uint32_t g_ms=1000; uint32_t millis(){return g_ms;}
typedef int portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(x)
#define portEXIT_CRITICAL(x)
#define __ATOMIC_RELAXED 0
struct String: std::string{String(){} String(const char*s):std::string(s){} String(const std::string&s):std::string(s){} String(unsigned long v):std::string(std::to_string(v)){} String(unsigned v):std::string(std::to_string(v)){} String(int v):std::string(std::to_string(v)){} String& operator+=(const char*s){append(s);return *this;} String& operator+=(const String&s){append(s);return *this;}};
static std::map<std::string,std::string> nvs; static std::map<std::string,bool> nvsb;
struct Preferences{bool begin(const char*,bool){return true;} void end(){} bool getBool(const char*k,bool d){return nvsb.count(k)?nvsb[k]:d;} String getString(const char*k,const char*d){return nvs.count(k)?String(nvs[k]):String(d);} bool isKey(const char*k){return nvs.count(k)||nvsb.count(k);} void remove(const char*k){nvs.erase(k);} size_t putString(const char*k,const char*v){nvs[k]=v;return strlen(v);} size_t putBool(const char*k,bool v){nvsb[k]=v;return 1;}};
struct twai_message_t{bool extd=false,rtr=false;uint32_t identifier=0;uint8_t data_length_code=0;uint8_t data[8]={};};
struct CanFrame{uint8_t bus=0;uint32_t can_id=0;uint8_t can_dlc=0;uint8_t data[8]={};};
enum{P4_BODY=0,P4_CHASSIS=1,P4_PARTY=2};
static bool p4CanOnline[3]={true,true,true}; static void* p4CanHandles[3]={(void*)1,(void*)1,(void*)1};
static uint32_t p4CanRxCount[3]={};
static bool twaiReady=true,canTxAdministrativeHold=false; bool canUsbPassive(){return false;}
static int dummyMutex; static void* canTxBarrierMutex=&dummyMutex; int xSemaphoreTake(void*,int){return 1;} void xSemaphoreGive(void*){}
#define pdTRUE 1
uint32_t canTxEpochSnapshot(){return 7;} struct {uint32_t epoch=7;} canTxBarrierState;
bool p4CanAllRunning(){return true;} uint8_t p4CanBusB(){return P4_CHASSIS;} bool twaiNonSummonAdmissionOpen(){return true;}
static int g_sent=0; static uint8_t g_lastDlc=0; esp_err_t p4CanSendFrame(const CanFrame*f){g_sent++;g_lastDlc=f->can_dlc;return ESP_OK;}
static portMUX_TYPE serviceSettingsMux; static bool chinaRestoreEnabled=true;
static bool g_isYl=false; static bool activeProfileIsYl(){return g_isYl;}
static bool chinaRestoreActive(){return chinaRestoreEnabled && !activeProfileIsYl();}
#define pdMS_TO_TICKS(x) (x)
#define esp_system_h_stub
#include "../source/p4can-3353-zh-eapnr4/eap_norestart.h"
// ---- helpers ----
static void resetAll(){ // simulate fresh boot statics
  eapNrEnabled=true;memset(eapNrFrame,0,6);eapNrFrameValid=eapNrPersisted=eapNrPersistPending=false;
  eapNrPowerOnBoot=eapNrAsleep=false;eapNrQuietSinceMs=eapNrLastTickMs=eapNrLastRxCount=0;eapNrWakeCount=0;
  eapNrWindowActive=eapNrWindowDone=eapNrBootEligible=false;eapNrArmReason=eapNrEndReason=0;eapNrArmedMs=0;eapNrBurst=0;
  eapNrStockRx=eapNrStockMs=eapNrReplayOk=eapNrReplayFail=eapNrReplayBusy=eapNrReplaySkip=eapNrLastReplayMs=0;
  eapNrWindows=0;eapNrStockHold=false;eapNrStockYield=0;eapNrStockSeqAtEnd=0;eapNrLastBusMs=0;
  g_sent=0;g_ms=1000;p4CanRxCount[1]=0;
}
static void rxOther(){p4CanRxCount[1]++;}
static void rx331(){p4CanRxCount[1]++;twai_message_t f;f.identifier=0x331;f.data_length_code=6;uint8_t d[6]={0x09,0x22,0x33,0x44,0x55,0x66};memcpy(f.data,d,6);eapNrObserve331(P4_CHASSIS,f);}
static void run(uint32_t ms,bool traffic,bool with331=false,uint32_t period331=100){
  for(uint32_t t=0;t<ms;t+=10){g_ms+=10; if(traffic){rxOther(); if(with331 && (t%period331)==0) rx331();} eapNrTick();}
}
static int fails=0;
#define CHECK(c,msg) do{ if(!(c)){printf("  FAIL: %s\n",msg);fails++;} else printf("  ok: %s\n",msg);}while(0)
int main(){
  // A: power-on with cached frame, bus wakes, car 0x331 appears after 400ms
  puts("A: 冷上电 + 缓存 + 400ms 后车端 0x331");
  resetAll(); nvs.clear(); nvs["frame6"]="1B2233445566"; g_rr=ESP_RST_POWERON; eapNrLoad();
  run(300,false); CHECK(g_sent==0,"总线休眠时不发");
  run(400,true); int s1=g_sent; CHECK(s1>=3&&s1<=5,"唤醒后 10Hz 补发"); CHECK(g_lastDlc==6,"DLC=6");
  // eapnr4：车端出现不再结束窗口，只让位；0x331 静默 6 s 才恢复补发
  run(500,true,true); CHECK(eapNrWindowActive && eapNrStockHold,"车端 0x331 后窗口保持，补发让位");
  int s2=g_sent; run(5000,true,true,3000); CHECK(g_sent==s2,"原车帧间隔 3s：让位，不交替注入");
  run(7000,true,false); CHECK(g_sent>s2 && !eapNrStockHold,"0x331 静默 6s 后恢复补发");

  // B: software reboot while car awake -> no replay
  puts("B: 车醒着时 P4 软件重启（App 重启 / OTA）");
  resetAll(); nvs["frame6"]="1B2233445566"; g_rr=ESP_RST_SW; eapNrLoad();
  run(3000,true,false); CHECK(g_sent==0,"不补发");

  // C: P4 always powered, car sleeps 20s then wakes
  puts("C: P4 常电，车辆休眠 20s 后唤醒");
  run(20000,false); CHECK(eapNrAsleep,"检测到休眠");
  run(300,true); CHECK(eapNrWindowActive && eapNrArmReason==EAP_NR_ARM_WAKE && g_sent>0,"唤醒后开窗补发");
  const int sc=g_sent; run(200,true,true);
  CHECK(g_sent==sc && eapNrStockHold,"车端 0x331 后让位（窗口不结束）");

  // D: power-on, car wakes but never sends 0x331 -> stops at 60s
  puts("D: 唤醒后车端一直不发 0x331");
  resetAll(); nvs["frame6"]="1B2233445566"; g_rr=ESP_RST_POWERON; eapNrLoad();
  run(70000,true); CHECK(eapNrEndReason==EAP_NR_END_TIMEOUT||eapNrEndReason==EAP_NR_END_MAX,"60s/600 帧后停止"); CHECK(g_sent<=600,"不超过 600 帧");

  // E: bus goes quiet mid window -> stop within ~1s
  puts("E: 窗口内总线又安静（车只醒了一下）");
  resetAll(); nvs["frame6"]="1B2233445566"; g_rr=ESP_RST_POWERON; eapNrLoad();
  run(500,true); int s3=g_sent; run(3000,false); CHECK(eapNrEndReason==EAP_NR_END_BUS_QUIET,"总线安静 1s 结束"); CHECK(g_sent-s3<=11,"安静期间最多多发 ~1s");

  // F: restore toggled on while running -> no replay
  puts("F: 运行中才打开恢复");
  resetAll(); chinaRestoreEnabled=false; nvs["frame6"]="1B2233445566"; g_rr=ESP_RST_POWERON; eapNrLoad();
  run(2000,true); chinaRestoreEnabled=true; run(3000,true); CHECK(g_sent==0,"不补发"); 

  // G: legacy 8-byte cache removed, no replay without cache
  puts("G: 旧版 8 字节缓存");
  resetAll(); nvs.clear(); nvs["frame"]="1B22334455667788"; g_rr=ESP_RST_POWERON; eapNrLoad();
  CHECK(!nvs.count("frame") && !eapNrFrameValid,"旧缓存删除、不加载");
  run(2000,true); CHECK(g_sent==0,"无缓存不发");
  run(200,true,true); eapNrService(); CHECK(nvs.count("frame6") && nvs["frame6"].size()==12,"抓到 6 字节新缓存并在 loop 落盘");

  // H: 0x331 on wrong bus ignored
  puts("H: PARTY 总线上的 0x331");
  resetAll(); nvs.clear(); twai_message_t f;f.identifier=0x331;f.data_length_code=8; eapNrObserve331(P4_PARTY,f); CHECK(!eapNrFrameValid,"不缓存");

  // I: power-on and the first batch already contains stock 0x331
  puts("I: 冷上电，唤醒第一批就有车端 0x331");
  resetAll(); nvs["frame6"]="1B2233445566"; g_rr=ESP_RST_POWERON; chinaRestoreEnabled=true; eapNrLoad();
  run(300,false); rx331(); run(500,true,true); CHECK(g_sent==0,"不补发");

  // J: disable switch
  puts("J: 关闭补发开关");
  resetAll(); nvs["frame6"]="1B2233445566"; g_rr=ESP_RST_POWERON; eapNrLoad(); run(300,true); const char*n; eapNrSetEnabled(false,n); int s4=g_sent; run(2000,true); CHECK(g_sent==s4 && eapNrEndReason==EAP_NR_END_DISABLED,"立即停止");
  eapNrSetEnabled(true,n); run(2000,true); CHECK(g_sent==s4,"重新打开不补开窗");

  // K: Model Y L — 0x331 路由未经实车确认，即使恢复已开、有缓存也不补发
  puts("K: Model Y L");
  resetAll(); nvs["frame6"]="1B2233445566"; g_rr=ESP_RST_POWERON; chinaRestoreEnabled=true; g_isYl=true; eapNrLoad();
  run(3000,true); CHECK(g_sent==0 && !eapNrWindowActive,"YL 不开窗、不补发");
  g_isYl=false;

  // L: 窗口超时结束后，车机又重启（0x331 静默 6 s）→ 有界重开一次
  puts("L: 窗口到期后车机重启");
  resetAll(); nvs.clear(); nvs["frame6"]="1B2233445566"; g_rr=ESP_RST_POWERON; eapNrLoad();
  run(300,false);                               // 休眠
  run(400,true);                                // 唤醒，车端还没发 0x331 → 开窗
  CHECK(eapNrWindows==1,"首次开窗");
  int sA=g_sent; run(1000,true,true,200);        // 车机开始发 0x331 → 让位
  CHECK(g_sent==sA && eapNrStockHold,"车端在发，补发让位");
  run(62000,true,true,200);                     // 车端一直发 → 窗口 60 s 到期
  CHECK(eapNrEndReason==EAP_NR_END_TIMEOUT && !eapNrWindowActive,"60 s 到期结束");
  int s5=g_sent; run(7000,true,false);           // 车机重启：总线上还有别的报文，0x331 静默
  CHECK(eapNrWindows==2 && eapNrWindowActive && g_sent>s5,"静默 6s 后重开窗口并补发");

  // M: 重开次数有上限，不会无限往总线上写
  puts("M: 重开次数上限");
  for(int k=0;k<4;k++){ run(63000,true,false); }
  CHECK(eapNrWindows<=EAP_NR_MAX_WINDOWS,"不超过 EAP_NR_MAX_WINDOWS 次");

  // N: 车辆休眠（总线全静默）不得重开
  puts("N: 车辆休眠不重开");
  resetAll(); nvs["frame6"]="1B2233445566"; g_rr=ESP_RST_POWERON; eapNrLoad();
  run(300,true); run(62000,true);                // 窗口无车端 0x331 → 60 s 到期
  CHECK(!eapNrWindowActive,"窗口到期");
  const int w=eapNrWindows; const int s6=g_sent;
  run(30000,false);                             // 总线全静默 = 车辆睡着了
  CHECK(eapNrWindows==w && g_sent==s6,"休眠期间不重开、不发");

  printf("\n%s (%d failures)\n", fails?"FAILED":"ALL PASSED", fails); return fails;
}
