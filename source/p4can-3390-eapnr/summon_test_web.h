#pragma once
static void httpSummonTestStats(){server.send(200,"application/json",summonTestStats());}
static void httpSummonTestUpdate(){
  bool enabled;if(!httpBoolArg("enabled",enabled)){server.send(400,"application/json","{\"error\":\"invalid-enabled\"}");return;}
  if(!summonTestSave(enabled)){server.send(503,"application/json","{\"error\":\"summon-test-save-failed\"}");return;}
  httpSummonTestStats();
}
