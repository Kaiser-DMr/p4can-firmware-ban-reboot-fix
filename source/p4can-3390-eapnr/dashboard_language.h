#pragma once
// Web-task-owned preference; no CAN policy or TX state is changed here.
static uint8_t dashboardLanguage = 0u; // English when absent or invalid.
static const char *dashboardLanguageCode(){return dashboardLanguage==2u?"zh-TW":dashboardLanguage==1u?"zh-CN":"en";}
static void dashboardLanguageLoad(){
  Preferences p;
  if(p.begin("features",true)){
    const uint8_t stored=p.getUChar("uiLanguage",0u);p.end();
    dashboardLanguage=stored<=2u?stored:0u;
  }else dashboardLanguage=0u;
}
static bool dashboardLanguageSave(uint8_t language){
  if(language>2u)return false;
  Preferences p;bool saved=false;
  if(p.begin("features",false)){
    saved=p.putUChar("uiLanguage",language)==sizeof(uint8_t)&&p.getUChar("uiLanguage",255u)==language;
    p.end();
  }
  if(saved)dashboardLanguage=language;
  return saved;
}
static void httpDashboardLanguageStats(){
  String json;JsonWriterArduino jw(json);jw.boolean("ok",true);jw.string("language",dashboardLanguageCode());
  jw.finish();server.send(200,"application/json",json);
}
static void httpDashboardLanguageUpdate(){
  if(!server.hasArg("language")){server.send(400,"application/json","{\"error\":\"missing-language\"}");return;}
  const String language=server.arg("language");
  if(language!="en"&&language!="zh-CN"&&language!="zh-TW"){server.send(400,"application/json","{\"error\":\"invalid-language\"}");return;}
  if(!dashboardLanguageSave(language=="zh-TW"?2u:language=="zh-CN"?1u:0u)){server.send(503,"application/json","{\"error\":\"language-save-failed\"}");return;}
  httpDashboardLanguageStats();
}
