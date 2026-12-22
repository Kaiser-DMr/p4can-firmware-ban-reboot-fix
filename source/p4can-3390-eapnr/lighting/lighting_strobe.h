#pragma once
// Small adapter for the user-supplied triple-tap / hold gestures.
// 手势与车型无关：有杆车读 0x249 左拨杆，无杆车读 0x3C2 MUX1 d5 bit7 远光按钮，
// 两条输入源都归一成 edge / release 一对沿后走同一套状态机。
// Called only while lightingSettingsMux is held; TX uses the existing barrier.
struct LightingStrobeRuntime {
  LightingHs2Pure high={};
  LightingHsTriplePullPure gesture={};
  LightingTemplate fog;
  bool seenStalk=false, release=false, highSent=false, highLevel=false;
  // 见过真实「拨动」：0x249 的 d1[5:4] 出现过 1(PULL) 或 2(PUSH)。
  // 只有它为 true 才算有杆车。焕新版照样发 0x249，但方向位恒 0
  //（实车抓包 238/238 帧全是 0），所以「见过帧」绝对不能当成「有拨杆」。
  bool stalkActive=false;
  uint8_t prevDir=0, fogEdges=0;
  bool fogHeld=true, fogKnown=false, fogOn=false, fogRelease=false;
  bool highAttempted=false, fogAttempted=false, highAttemptLevel=false;
  uint32_t highAttemptMs=0, fogAttemptMs=0, fogStallMs=0;
  // 按住拨杆模式：真实 PULL 的上升沿起闪，回到 IDLE/PUSH 立即停止。
  // 自发帧回显被 lightingStrobeEcho249 过滤，不会误判成松手。
  bool highHeld=false;
  // 手动停止档（highSec=0）：无限闪，不做到点自动停。
  // 注意：取消手势（爆闪中再按一下）与这个档位无关 —— 自动档也能中途取消，
  // highSec 只是「最长闪多久」的上限，不是「必须闪满」。用户实测反馈：
  // 焕新版三连起闪后想立刻停，却只能干等到时长走完，所以两条档位都放开 DISARM。
  // 由 lightingSettingsLoad / lightingSecsSave 同步。
  bool manualStop=false;
  // 取消停止的时刻（只有手势 DISARM 取消才写）：停止后 LIGHTING_HS_RESUME_GUARD_MS
  // 内忽略手势沿，免得同一次按键的回弹 / 松手被当成新一串三连的第一下而立刻重开。
  uint32_t stopMs=0;
  // 0x3C2 回显「一次发送只抵一次」：每发一帧只把紧随其后的那一个自收回环判成回显。
  // 爆闪期间每 20 ms 都在发 ON/OFF，车机 MUX1 才 ~100 ms 一轮，仅按内容+12 ms 窗口
  // 判定会把车机真实按键帧（按钮按下时内容与我们的 ON 帧完全一样）一起吞掉，
  // 结果就是「按了取消没反应」。同一时刻总线上只有一帧，自收回环必然先到，
  // 所以第一个同内容帧算回显，之后的同内容帧按车机真实帧处理。
  bool vcleftEchoUsed=false;
  // 左滚轮按压位：0x3C2 MUX1 的 d0 bit5-6 = VCLEFT_swcLeftPressed，
  // idle=1、按下=2。这颗键在车机上就是「播放/暂停」，只承载后雾灯双击。
  // 旧手势依赖 d2（音量刻度）会把音乐调小，双击只读按压位，不碰 d2。
  uint8_t fogPressCount=0;
  bool fogLeftPrev=false;
  uint32_t fogPressFirstMs=0, fogPressLastMs=0;
  // 这一串双击「开始时」后雾灯是不是正在闪：正在闪说明用户想关（toggle 停止），
  // 而不是想再开一次。用第一下的快照判定，避免两次按键之间刚好闪完导致误重开。
  bool fogPressWasActive=false;
  // 无杆车（Highland / Juniper）的远光按钮：0x3C2 MUX1 d5 bit7。
  // 按下 = 1、松开 = 0，与有杆车 0x249 的 PULL / IDLE 等价，
  // 归一成同一对 edge / release 沿喂给下面的手势状态机。
  bool btnPrev=false, btnHeld=false;
  uint32_t btnRiseMs=0;
  // 0x3C2 MUX1 远光模板：自己发帧前最后一帧真实内容。
  // 发帧时只翻 d5 bit7，byte0 强制 MUX1，其余（含 byte7）原样照抄。
  LightingTemplate vcleft;
  // 二合一档：拨杆短拨计入三连拨，持续按住超过判定阈值才转入按住模式。
  bool holdPending=false;
  uint32_t holdPendingMs=0;
  uint8_t echo[8][4]={}, echoCount=0, echoNext=0;
  uint32_t echoMs[8]={};
};
// 后雾灯：左滚轮快速双击（两次间隔至少 90 ms，防连击抖动被算成两下）。
static constexpr uint8_t LIGHTING_FOG_PRESS_REQUIRED=2u;
static constexpr uint32_t LIGHTING_FOG_PRESS_WINDOW_MS=1000u;
static constexpr uint32_t LIGHTING_FOG_PRESS_GUARD_MS=90u;
// 二合一档：按键/拨杆持续按住多久才认成「按住模式」（短按留给三连）。
static constexpr uint32_t LIGHTING_HOLD_ARM_MS=220u;
// 取消停闪后的手势静默窗：同一次按键的回弹、松手都落在这段时间内，
// 不屏蔽的话一串回弹就能凑够三下把爆闪立刻重开（用户视角=「取消不掉」）。
static constexpr uint32_t LIGHTING_HS_RESUME_GUARD_MS=350u;
// 无杆车远光按钮：按下多久之内算「点动」（等价于 0x249 一次 PULL）。
// 车机自己的语义是「长按约 3 s = 远光常亮」，且与爆闪共用 d5 bit7，
// 所以点动判定窗口必须明显短于它，才不会被一起吞掉。
static constexpr uint32_t LIGHTING_BTN_TAP_MAX_MS=300u;
// 按住档让位上限：按住超过这个时长就主动收手，把 d5 bit7 交还车机切常亮大灯。
// 必须小于车机的 3000 ms，否则两边抢同一位会互拉，灯会抖。
static constexpr uint32_t LIGHTING_BTN_HOLD_YIELD_MS=2500u;
// 爆闪注入的「同电平补发」网格。原来 20 ms，与车机自己的帧周期是整数比：
// 0x249 车机约 25 ms（20:25 = 4:5，每 100 ms 必然对齐一次）、0x3C2 车机约 100 ms
// （1:5，也是 100 ms 对齐）。对齐那一刻两边在同一个起始位同时发同一个 ID，
// CAN 仲裁对相同 ID 分不出胜负，进数据段后数据不同 → 位错误 + 错误帧，
// 表现为诊断页「总线错误」随爆闪上涨（实车 50 万帧里 61 次）。
// 21 ms 与 25 / 100 都互质（对齐周期 525 ms / 2100 ms），把冲突打散。
// 只影响补发节拍：频率由 lightingHighHalfMs 按毫秒相位算，翻转走 edge 立即发送，
// 所以观感、设置项、NVS 全都不变。
static constexpr uint32_t LIGHTING_HS_REFRESH_MS=21u;
static bool lightingHighStrobePermission=false,lightingRearFogPermission=false;
// 远光触发方式（三选一）。手势与车型无关，有杆 / 无杆只决定「按的是什么」：
//   有杆车 = 左拨杆（0x249 的 PULL 沿）
//   无杆车 = 方向盘远光按钮（0x3C2 MUX1 d5 bit7 的按下沿）
// 两条输入源都归一成 edge / release 一对沿，喂同一套三连 / 按住 / 二合一手势。
// 0 = 三连（默认，按时长自动停）
// 1 = 按住持续爆闪，松手停
// 2 = 三连 / 按住 二合一
static uint8_t lightingHighTrigger=0u;
static constexpr uint8_t LIGHTING_HIGH_TRIG_TRIPLE=0u;
static constexpr uint8_t LIGHTING_HIGH_TRIG_HOLD=1u;
static constexpr uint8_t LIGHTING_HIGH_TRIG_BOTH=2u;
static constexpr uint8_t LIGHTING_HIGH_TRIG_MAX=2u;
// 后雾灯触发方式（二选一）：0=旧手势(右滚轮按住+左滚轮下滚，会动 d2 音量)、1=左滚轮双击(默认，不碰音量)。
static uint8_t lightingFogTrigger=1u;
// 0x3C2 MUX1（含左滚轮按压位）是否已经收到过，面板判灰与状态行用。
static volatile bool lightingSeenVcleftPress=false;
// 输入源判定：靠「真实的拨杆动作」而不是「有没有收到 0x249」。
// 旧判定用 seenStalk（只要收到过真实 0x249 就算有杆车），结果焕新版被打成
// 有杆车：它每 ~25 ms 都在发 0x249，但 d1 方向位恒 0（实车抓包 3 段 × 238 帧
// 全为 0），于是手势永远没有 edge、爆闪不触发，即使手动 arm 也只会往 0x249
// 注入，而车根本不看那条路径 —— 表现就是「焕新版爆闪完全没反应」。
// 现在的判据：0x249 的 dir 出现过 1/2 才算有杆车（stalkActive，只置不清）。
// 无杆车永远是 0，直接走方向盘远光按钮（0x3C2 MUX1 d5 bit7）。
// 两条输入源互斥且不会误判：无杆车按按钮不会动 0x249 的方向位；
// 有杆车拨杆也不会动 0x3C2 的 d5 bit7（那颗键在方向盘上，老款没有）。
static bool lightingHighUsesStalk(const LightingStrobeRuntime &s){return s.stalkActive;}
static bool lightingHighUsesButton(const LightingStrobeRuntime &s){return !s.stalkActive;}
// 生效触发方式：三档对手势一致，不再按车型改写档位。
static uint8_t lightingHighTriggerEff(){return lightingHighTrigger;}
// 手势此刻是否处于「按下未松开」：有杆车看拨杆当前方向，无杆车看按钮电平。
static bool lightingHighPressedNow(const LightingStrobeRuntime &s){
  return lightingHighUsesButton(s)?s.btnHeld:(s.prevDir==1u);
}
// 0x3C2 MUX1 远光按钮帧是否已经收到过（无杆车发帧前必须有模板）。
static bool lightingHighButtonReady(const LightingStrobeRuntime &s){return s.vcleft.valid;}
// 远光爆闪是否可用：功能本身不再依赖「必须有拨杆」。
// 有杆车用 0x249 拨杆帧；无杆车（Highland / Juniper）用左滚轮四连击，
// 是否真的发得出去由运行时状态行说明（等 0x249 模板 / 等 0x3C2 按键帧），
// 面板开关不该因为「还没收到某一帧」就永久置灰——用户没法先按开关再看状态。
static bool lightingHighStrobeSupported(){
  return true;
}
// 远光爆闪频率：用「半周期毫秒」表示，数值越小闪得越快。
// 作者参考实现固定 70 ms（140 ms 一个明暗周期，约 7.1 Hz），这里改成运行时可调，
// 范围 40-250 ms（约 12.5-2 Hz），默认保持 70 ms，与原行为一致。
// 由 lightingSettingsLoad / lightingHighHalfSave 同步，单独存 NVS features/highHalf。
static uint32_t lightingHighHalfMs=70u;
static uint8_t lightingHighShare=50u;
static constexpr uint32_t LIGHTING_HIGH_HALF_DEFAULT_MS=70u;
static constexpr uint32_t LIGHTING_HIGH_HALF_MIN_MS=40u;
static constexpr uint32_t LIGHTING_HIGH_HALF_MAX_MS=250u;
// 与作者的 lightingHs2LevelPure 同源，但修掉两处会造成「闪到中间不连贯」的问题：
//   1) 原实现每次翻转都把 lastEdgeMs 直接置为 now，一旦某几个 tick 被抢走（灯光任务
//      优先级只有 1，5 ms 周期常被 CAN 任务拖到 6-10 ms），周期就会一路累积变长；
//   2) elapsed 跨过两个以上半周期时只翻一次，等于整拍被吞掉（漏闪）。
// 现在按 elapsed/half 的奇偶补偿漏掉的翻转，并把 lastEdgeMs 对齐到真实相位
// （now - elapsed%half），tick 抖动不再累积，漏拍也能补回来。
// 同时记录本次爆闪的最大翻转间隔与跳拍数，供 /api/lighting/stats 诊断。
static volatile uint32_t lightingHzGapMaxMs=0;  // 本次爆闪内实测最大翻转间隔
static volatile uint32_t lightingHzSkips=0;     // 本次爆闪内被吞掉的半周期数
static volatile uint32_t lightingHzGate=0;      // 爆闪期间被门控挡住、没能推进电平的 tick 数
static volatile uint32_t lightingHzFlips=0;     // 本次爆闪内翻转次数
// 无杆车专用：0x3C2 远光注入帧的累计成功发送数。页面直接读它，
// 用来区分「手势没触发（计数不动）」和「发了但灯不亮（计数在涨、灯没反应）」。
static volatile uint32_t lighting3c2Tx=0;
// 每次起闪重置诊断。注意 arm 时 lastEdgeMs 已被置为 now，靠 lastEdgeMs==0 判断不可靠，
// 所以由 arm 的两个入口显式调用。
static void lightingHzStatsReset(){
  lightingHzGapMaxMs=0;lightingHzSkips=0;lightingHzFlips=0;lightingHzGate=0;
}
static bool lightingStrobeHighLevel(LightingHs2Pure &s,uint32_t nowMs){
  if(!s.armed)return false;
  if(s.lastEdgeMs==0u){
    s.lastEdgeMs=(nowMs!=0u)?nowMs:1u;s.pull=true;
    lightingHzStatsReset();
    return true;
  }
  const uint32_t half=lightingHighHalfMs?lightingHighHalfMs:LIGHTING_HIGH_HALF_DEFAULT_MS;
  const uint32_t elapsed=uint32_t(nowMs-s.lastEdgeMs);
  const uint32_t period=2u*half;
  const uint32_t requested=(period*lightingHighShare+50u)/100u;
  const uint32_t minimum=LIGHTING_HIGH_HALF_MIN_MS;
  const uint32_t on=requested<minimum?minimum:(requested>period-minimum?period-minimum:requested);
  const uint32_t phaseLength=s.pull?on:period-on;
  if(elapsed>=phaseLength){
    uint32_t steps=2u*(elapsed/period);
    const uint32_t remainder=elapsed%period;
    const bool crossed=remainder>=phaseLength;
    if(crossed){s.pull=!s.pull;steps++;}
    s.lastEdgeMs=nowMs-(crossed?remainder-phaseLength:remainder);
    if(elapsed>lightingHzGapMaxMs)lightingHzGapMaxMs=elapsed;
    if(steps>1u)lightingHzSkips+=steps-1u;
    lightingHzFlips++;
  }
  return s.pull;
}
static bool lightingStrobeOwns249(const LightingStrobeRuntime &s){return s.high.armed||s.release;}
static bool lightingStrobeEcho249(const LightingStrobeRuntime &s,const uint8_t *data,uint32_t now){
  for(uint8_t i=0;i<s.echoCount;i++)if(uint32_t(now-s.echoMs[i])<=200u&&memcmp(data,s.echo[i],4)==0)return true;
  return false;
}
static void lightingStrobeStopHigh(LightingStrobeRuntime &s,uint32_t now=0u){
  if(now!=0u)s.stopMs=now;
  if(s.highSent&&s.highLevel)s.release=true;
  lightingHs2DisarmPure(s.high);lightingHsTriplePullResetPure(s.gesture);s.highHeld=false;
  s.holdPending=false;
}
static void lightingStrobeArmHigh(LightingStrobeRuntime &s,uint32_t ms,bool hold){
  lightingHs2ArmAtPure(s.high,ms);lightingHzStatsReset();
  s.release=false;s.highSent=false;s.highAttempted=false;s.highLevel=false;
  s.highHeld=hold;s.holdPending=false;
  if(hold)lightingHsTriplePullResetPure(s.gesture);
}
static void lightingStrobeConfigure(LightingStrobeRuntime &s,bool high,bool fog){
  if(!high)lightingStrobeStopHigh(s);
  if(!fog){s.fogEdges=0;s.fogRelease=s.fogOn;s.fogKnown=false;s.fogHeld=true;}
  lightingHsTriplePullResetPure(s.gesture);s.highHeld=false;
  s.fogPressCount=0;s.fogLeftPrev=false;s.fogPressFirstMs=0;s.fogPressLastMs=0;
  s.fogPressWasActive=false;
  s.holdPending=false;s.holdPendingMs=0;
  // 不重置 btnPrev：它必须跟着物理按键状态走。若按键正按着时清零，
  // 下一帧会把「一直按着」当成新的一次按下沿，凭空起闪。
}
// 后雾灯真正开闪（双击成立）。次数由 lightingDurationGuard 按秒数改写。
static void lightingStrobeFireFog(LightingStrobeRuntime &s){
  if(!lightingRearFogPermission||s.fogEdges!=0u||s.fogRelease)return;
  s.fogEdges=LIGHTING_REAR_FOG_FLASHES*2u;s.fogOn=false;s.fogAttempted=false;s.fogStallMs=0;
}
// 后雾灯立即停止（正在闪时再双击一次）。剩余边沿直接清零，不再往下闪；
// 若灯此刻是我们点亮的，加一帧灭灯收尾（fogRelease），否则灯会停在亮的位置。
// 只动闪动状态机：0x273 模板、回显过滤、permission 一概不碰。
static void lightingStrobeStopFog(LightingStrobeRuntime &s){
  if(s.fogEdges==0u&&!s.fogRelease&&!s.fogOn)return;
  s.fogEdges=0;
  s.fogRelease=s.fogOn;      // 只有还亮着才需要补发灭帧
  s.fogAttempted=false;      // 让下一个半周期立刻发，不等 100 ms 网格
  s.fogStallMs=0;
}
// 左滚轮按压（车机上的「播放/暂停」键）：d0 bit5-6 的 1→2 上升沿计数。
// 只服务后雾灯双击（fogTrig=1），满 2 下触发。只读按压位，不读 d2 音量刻度。
// 同一手势做 toggle：正在闪时再双击一次 = 立即停止，不必等时长走完
//（后雾灯最长 15 s，中途想关只能干等，所以才加这条停止路径）。
// 远光不再走这颗键：无杆车改成方向盘远光按钮（0x3C2 MUX1 d5 bit7）。
static void lightingStrobeObservePress(LightingStrobeRuntime &s,const uint8_t *data,uint32_t ms){
  const uint8_t btn=(uint8_t)((data[0]>>5)&3u);
  const bool pressed=btn==2u;                 // SWITCH_ON
  const bool rise=pressed&&!s.fogLeftPrev;    // idle(1)→press(2) 上升沿
  s.fogLeftPrev=pressed;
  if(!rise)return;
  if(!(lightingRearFogPermission&&lightingFogTrigger==1u)){s.fogPressCount=0;return;}
  if(s.fogPressCount>0u&&uint32_t(ms-s.fogPressLastMs)<LIGHTING_FOG_PRESS_GUARD_MS)return;
  if(s.fogPressCount==0u||uint32_t(ms-s.fogPressFirstMs)>LIGHTING_FOG_PRESS_WINDOW_MS){
    s.fogPressCount=1u;s.fogPressFirstMs=ms;
    // 双击串起点的快照：起点就在闪 → 这一串的意图是「停」。
    s.fogPressWasActive=(s.fogEdges!=0u||s.fogRelease);
  }else ++s.fogPressCount;
  s.fogPressLastMs=ms;
  if(s.fogPressCount<LIGHTING_FOG_PRESS_REQUIRED)return;
  s.fogPressCount=0;
  const bool activeNow=(s.fogEdges!=0u||s.fogRelease);
  // 满两下时还在闪 → 停（不管这一串是从什么时候起算的，慢速双击也能停）。
  if(activeNow)lightingStrobeStopFog(s);
  // 这两下之间已经自己闪完了：起点在闪说明意图是关，就别顺手又开一次。
  else if(!s.fogPressWasActive)lightingStrobeFireFog(s);
  s.fogPressWasActive=false;
}
// 手势状态机唯一入口：edge = 按下沿，release = 松开沿。
// 两条输入源（有杆车 0x249 拨杆 / 无杆车 0x3C2 远光按钮）都先归一成这两个沿
// 再进来，所以三连 / 按住 / 二合一对车型完全透明，只有输入源不同。
static void lightingStrobeGestureFeed(LightingStrobeRuntime &s,uint32_t ms,bool edge,bool release){
  // 刚取消：同一次按键的回弹 / 松手静默掉，别让它凑成新的三连又立刻重开。
  if(s.stopMs!=0u&&uint32_t(ms-s.stopMs)<LIGHTING_HS_RESUME_GUARD_MS){s.holdPending=false;return;}
  const uint8_t trig=lightingHighTriggerEff();
  // 纯按住档：按下沿起闪，松手立即停；时长档不生效。
  if(trig==LIGHTING_HIGH_TRIG_HOLD){
    if(edge)lightingStrobeArmHigh(s,ms,true);
    else if(release&&s.high.armed)lightingStrobeStopHigh(s);
    return;
  }
  // 二合一档：短按计入三连（到点按所选时长停），按住超过 LIGHTING_HOLD_ARM_MS
  // 才转按住模式（松手停）。两种手势同时可用。
  if(trig==LIGHTING_HIGH_TRIG_BOTH){
    if(edge){s.holdPending=true;s.holdPendingMs=ms;}
    if(release){
      s.holdPending=false;
      if(s.highHeld&&s.high.armed){lightingStrobeStopHigh(s);return;}
    }
    if(s.highHeld&&s.high.armed)return;   // 按住模式已接管，别让手势把拍子重置
  }
  const int8_t action=lightingHsGestureFeedPure(s.gesture,ms,edge,s.high.armed,s.high.armedAtMs);
  if(action==LIGHTING_HS_ACTION_ARM)lightingStrobeArmHigh(s,ms,false);
  // 起闪后（与起闪那下相隔 ≥600 ms）再按一下 = 立即停止，自动档 / 手动档都一样。
  // 600 ms 的防误触由 lightingHsGestureFeedPure 的 CANCEL_GUARD 负责：三连自己的
  // 第 3 下之后紧接着的抖动不会被当成取消；之后任何一下真实按键/拨杆都算取消。
  // 自发帧回显在 lightingObserve 里已由 lightingStrobeEcho249 / Echo3c2 过滤。
  else if(action==LIGHTING_HS_ACTION_DISARM)lightingStrobeStopHigh(s,ms);
}
// 有杆车：0x249 SCCM_leftStalk。只负责把拨杆方向换算成 edge / release。
static void lightingStrobeObserve249(LightingStrobeRuntime &s,const uint8_t *data,uint32_t ms,bool authorized){
  const uint8_t dir=(data[1]>>4)&3u;
  const bool edge=s.seenStalk&&dir==1u&&s.prevDir!=1u;
  const bool release=s.seenStalk&&dir!=1u&&s.prevDir==1u;
  s.seenStalk=true;s.prevDir=dir;
  // 真的拨动过（不是恒 0 的空转帧）→ 锁成有杆车，输入源与发送路径都走 0x249。
  if(dir!=0u)s.stalkActive=true;
  if(!authorized){lightingStrobeStopHigh(s);return;}
  // 往外 PUSH(dir==2) 立即让位（安全路径，作者原行为）。
  if(dir==2u){lightingStrobeStopHigh(s);s.release=false;return;}
  lightingStrobeGestureFeed(s,ms,edge,release);
}
// 无杆车：0x3C2 MUX1 d5 bit7（VCLEFT 远光按钮）。
// 车机语义：点动 = 闪一下远光（flash-to-pass）；长按约 3 s = 远光常亮。
// 我们把 0→1 的边沿当成一次「按下」，把 1→0 的边沿当成一次「回中」，与拨杆等价：
//   * 点动（按住 <= LIGHTING_BTN_TAP_MAX_MS）→ 计入三连 / 二合一；
//   * 按住超过 LIGHTING_BTN_HOLD_YIELD_MS → 由 Prepare 主动收手，把位交还车机切常亮。
static void lightingStrobeObserveButton(LightingStrobeRuntime &s,const uint8_t *data,uint32_t ms){
  const bool pressed=(data[5]&0x80u)!=0u;
  if(pressed==s.btnPrev)return;
  s.btnPrev=pressed;
  if(pressed){
    s.btnRiseMs=ms;s.btnHeld=true;
    lightingStrobeGestureFeed(s,ms,true,false);
    return;
  }
  s.btnHeld=false;
  lightingStrobeGestureFeed(s,ms,false,true);
}
// 二合一档的按住模式提升：按键/拨杆持续按住超过阈值才转按住，
// 这样三连的短按（每下都 <220 ms 就松开）不会被误判成按住。
// 输入源透明：有杆车看拨杆方向，无杆车看按钮电平，由 lightingHighPressedNow 统一。
static void lightingStrobeHoldPromote(LightingStrobeRuntime &s,uint32_t now){
  if(!s.holdPending)return;
  if(lightingHighTriggerEff()!=LIGHTING_HIGH_TRIG_BOTH){s.holdPending=false;return;}
  if(!lightingHighPressedNow(s)){s.holdPending=false;return;}
  if(uint32_t(now-s.holdPendingMs)<LIGHTING_HOLD_ARM_MS)return;
  s.holdPending=false;
  if(!s.high.armed&&lightingHighStrobePermission&&lightingHighStrobeSupported())lightingStrobeArmHigh(s,now,true);
}
// 0x3C2 MUX1 回显判定：8 字节全等 + 12 ms 窗口。
// 窗口必须远小于车机自己的 MUX1 周期（实车抓包 60 帧/6 s ≈ 100 ms），
// 否则会误伤：这一帧几乎全静态（d0=0x29、d6=0x11、d7=0x80 恒定，只有 d5 bit7 变），
// 我们发的 OFF 帧和车机常态帧完全一样，用 200 ms 窗口会把车机真实帧也判成回显，
// 于是按钮状态读不到「松手」、模板 ms 也不刷新 —— 按住档松手不停、2 s 后模板过期。
// 12 ms 仍能盖住真正的自发回环（总线回环延迟通常 1-3 ms）。
static bool lightingStrobeEcho3c2(LightingStrobeRuntime &s,const uint8_t *data,uint32_t now){
  if(!s.vcleft.sent||uint32_t(now-s.vcleft.sentMs)>12u||memcmp(data,s.vcleft.last,8)!=0)return false;
  // 一次发送只抵一次回显：先到的那帧是自收回环，后到而同内容的帧就是车机的真实
  // 按键帧（物理按下远光按钮时，它发出的帧与我们的 ON 帧逐字节相同）。
  // 不这样分，爆闪期间按取消会被直接吞掉。
  if(s.vcleftEchoUsed)return false;
  s.vcleftEchoUsed=true;
  return true;
}
// 0x3C2 MUX1（VCLEFT 左开关模块）的全部分发：远光按钮 + 后雾灯键 + 模板缓存。
// 注意：这一帧全系都有，有杆/无杆车都会发，所以这里不能按车型短路。
static void lightingStrobeObserveFog(LightingStrobeRuntime &s,uint32_t id,uint8_t dlc,const uint8_t *data,uint32_t ms){
  if(id==0x273u&&dlc==8u){
    if(!s.fog.sent||uint32_t(ms-s.fog.sentMs)>200u||memcmp(data,s.fog.last,8)!=0){s.fog.valid=true;s.fog.ms=ms;memcpy(s.fog.data,data,8);}
  }
  if(id!=0x3c2u||dlc!=8u||(data[0]&3u)!=1u)return;
  lightingSeenVcleftPress=true;
  const bool echo=lightingStrobeEcho3c2(s,data,ms);
  if(!echo){
    // 无杆车远光按钮：d5 bit7。必须先排掉自己的回显，否则自己发的 OFF 帧
    // 会被当成「松手」、ON 帧被当成「按下」，自己触发自己。
    if(lightingHighUsesButton(s))lightingStrobeObserveButton(s,data,ms);
    // 模板缓存：只翻 d5 bit7，其余原样照抄（车机的 d6/d7 带隐藏状态，不能改）。
    s.vcleft.valid=true;s.vcleft.ms=ms;memcpy(s.vcleft.data,data,8);
    // 车机每 100 ms 才发一次 MUX1，而车身控制器按「后到为准」解释这一槽。
    // 车机帧一到就让我们下一 tick 立刻跟一帧，把电平抢写回去：否则车机帧会
    // 落在 20 ms 注入网格的空隙里，成为该周期内最后一帧，把灯写回灭。
    s.highAttempted=false;
  }
  // 后雾灯：1=左滚轮双击（不碰 d2 音量刻度）；0=旧手势（会动 d2）。
  if(lightingFogTrigger==1u){
    lightingStrobeObservePress(s,data,ms);
  }else{
    const bool held=lightingRearFogGesturePure(data,true);
    // First observe a released gesture: enabling a saved permission never fires.
    if(lightingRearFogPermission&&s.fogKnown&&!s.fogHeld&&held&&s.fogEdges==0u&&!s.fogRelease){
      s.fogEdges=LIGHTING_REAR_FOG_FLASHES*2u;s.fogOn=false;s.fogAttempted=false;s.fogStallMs=0;
    }
    s.fogKnown=true;s.fogHeld=held;
  }
}
// kind: 1 = 0x249 high-beam strobe, 2 = 0x273 rear-fog burst.
static uint8_t lightingStrobePrepare(LightingStrobeRuntime &s,LightingTemplate &stalk,uint32_t now,bool blinkerBusy,CanFrame &out){
  // 三档手势对有杆 / 无杆车一致，只在这里判「往哪条总线发帧」。
  if(!lightingHighStrobePermission||!lightingHighStrobeSupported())lightingStrobeStopHigh(s);
  lightingStrobeHoldPromote(s,now);
  // 无杆车按住让位：车机的「长按约 3 s = 远光常亮」与本功能共用 d5 bit7。
  // 我们按住超过让位上限就主动收手，把这一位还给车机，别在最后半秒互拉。
  if(s.btnHeld&&s.highHeld&&s.high.armed&&uint32_t(now-s.btnRiseMs)>=LIGHTING_BTN_HOLD_YIELD_MS){
    lightingStrobeStopHigh(s);
  }
  // 档位与手动档都不再因 stalk 帧 200 ms 过期提前停：拨杆回中后车不再发 0x249，
  // 自发帧又被 echo 过滤，若仍按 200 ms 新鲜度判定就会 2 秒停。
  // 停止统一交给：三连自动档=durationGuard 到点；三连手动档=真实拨杆手势；按住档=松手。
  const bool owns=lightingStrobeOwns249(s);
  const bool usesStalk=lightingHighUsesStalk(s);
  const bool usesButton=lightingHighUsesButton(s);
  const bool stalkFresh=stalk.valid;
  // 电平相位每 tick 都推进（只要 armed），不依赖这一拍能不能发送：
  // 转向灯忙 / 模板帧缺失 / 锁被抢时，节拍照常走，恢复后不会出现补拍式跳变。
  const bool levelNow=s.high.armed?lightingStrobeHighLevel(s.high,now):false;
  if(owns&&!blinkerBusy&&usesStalk&&stalkFresh&&(stalk.data[2]&15u)==0u&&((stalk.data[1]>>4)&3u)!=2u){
    const bool level=levelNow;
    const bool due=!s.highAttempted||uint32_t(now-s.highAttemptMs)>=LIGHTING_HS_REFRESH_MS;
    const bool edge=!s.highSent||level!=s.highLevel;
    // Retry refused edges on the refresh grid, never every task tick.
    if(due||(edge&&s.highAttempted&&level!=s.highAttemptLevel)){
      out.can_id=0x249u;out.can_dlc=4;memcpy(out.data,stalk.data,4);
      const uint8_t counter=(stalk.counter+1u)&15u;
      out.data[1]=(out.data[1]&0xc0u)|(level?0x10u:0u)|counter;
      out.data[0]=leftStalkChecksumPure(out.data,counter);
      s.highAttempted=true;s.highAttemptLevel=level;s.highAttemptMs=now;return 1u;
    }
  }
  // 无杆车：这车根本没有 SCCM_leftStalk，改发 0x3C2 MUX1 的 d5 bit7。
  // 车身控制器读这一位来点远光（flash-to-pass / 常亮），所以注入它等价于
  // 按下方向盘远光按钮。只翻 d5 bit7：byte0 强制 MUX1 槽（保留 bit3 后雾灯位），
  // byte7 原样照抄，其余字节保持车机最近一帧的状态，避免动到开关模块的其它语义位。
  // 模板 2 s 内有效才发：车机不发了（休眠/断总线）就停手，别拿过期数据乱发。
  else if(owns&&!blinkerBusy&&usesButton&&s.vcleft.valid&&uint32_t(now-s.vcleft.ms)<=2000u){
    const bool level=levelNow;
    const bool due=!s.highAttempted||uint32_t(now-s.highAttemptMs)>=LIGHTING_HS_REFRESH_MS;
    const bool edge=!s.highSent||level!=s.highLevel;
    if(due||(edge&&s.highAttempted&&level!=s.highAttemptLevel)){
      out.can_id=0x3c2u;out.can_dlc=8;memcpy(out.data,s.vcleft.data,8);
      out.data[0]=(uint8_t)((out.data[0]&0xfcu)|1u);   // 强制 MUX1 槽
      if(level)out.data[5]|=0x80u;else out.data[5]&=0x7fu;
      s.highAttempted=true;s.highAttemptLevel=level;s.highAttemptMs=now;return 1u;
    }
  }
  // 远光在闪但这一拍没进上面的门控（转向忙 / 模板帧缺失 / 拨杆动作位非零）：
  // 这一拍的帧发不出去，但上面的 levelNow 已经把相位推进过了，所以节拍不断，
  // 恢复后不会出现补拍或整拍跳变。这里只做计数，供诊断看门控占比。
  else if(owns&&s.high.armed)lightingHzGate++;
  if((s.fogEdges||s.fogRelease)&&(!s.fogAttempted||uint32_t(now-s.fogAttemptMs)>=LIGHTING_REAR_FOG_HALF_PERIOD_MS)){
    s.fogAttempted=true;s.fogAttemptMs=now;
    if(s.fog.valid&&uint32_t(now-s.fog.ms)<=1500u){
      out.can_id=0x273u;out.can_dlc=8;memcpy(out.data,s.fog.data,8);
      if(!s.fogRelease&&!s.fogOn)out.data[2]|=0x80u;else out.data[2]&=0x7fu;
      return 2u;
    }
    if(s.fogStallMs==0u)s.fogStallMs=now;
    else if(uint32_t(now-s.fogStallMs)>LIGHTING_REAR_FOG_STALL_MS){s.fogEdges=0;s.fogRelease=false;}
  }
  return 0u;
}
static void lightingStrobeSent(LightingStrobeRuntime &s,LightingTemplate &stalk,uint8_t kind,const CanFrame &out,uint32_t now){
  if(kind==1u){
    if(out.can_id==0x249u){
      stalk.counter=out.data[1]&15u;stalk.sent=true;stalk.sentMs=now;memcpy(stalk.last,out.data,4);
      const uint8_t i=s.echoNext;memcpy(s.echo[i],out.data,4);s.echoMs[i]=now;s.echoNext=(i+1u)%8u;if(s.echoCount<8u)s.echoCount++;
    }else{
      // 无杆车 0x3C2：记下自己发的那一帧，供 200 ms 回显过滤与相位回读。
      s.vcleft.sent=true;s.vcleft.sentMs=now;memcpy(s.vcleft.last,out.data,8);
      s.vcleftEchoUsed=false;   // 新发一帧，重新给它留一个「自收回环」名额
      lighting3c2Tx++;
    }
    s.highSent=true;
    // 相位回读要按帧类型取：0x249 在 d1 bits5..4，0x3C2 在 d5 bit7。
    s.highLevel=(out.can_id==0x249u)?((out.data[1]&0x30u)==0x10u):((out.data[5]&0x80u)!=0u);
    if(!s.high.armed)s.release=false;
  }else if(kind==2u){
    s.fog.sent=true;s.fog.sentMs=now;memcpy(s.fog.last,out.data,8);s.fogStallMs=0;
    s.fogOn=(out.data[2]&0x80u)!=0u;
    if(s.fogRelease)s.fogRelease=false;else if(s.fogEdges)s.fogEdges--;
  }
}

static void lightingStrobeFailed(LightingStrobeRuntime &s,uint8_t kind,uint32_t now){
  // 远光：TWAI 队列满（非阻塞发送）被拒时，原来要等 20 ms 的重发网格才会再试，
  // 这一拍的实际亮/灭时长就比别人长（或短）20 ms，肉眼就是「中间卡一下」。
  // 清掉 attempted 让下一个 5 ms tick 立刻重试，把翻转延迟压到一个 tick 内。
  if(kind==1u){s.highAttempted=false;return;}
  if(kind==2u){
    if(s.fogStallMs==0u)s.fogStallMs=now;
    else if(uint32_t(now-s.fogStallMs)>LIGHTING_REAR_FOG_STALL_MS){s.fogEdges=0;s.fogRelease=false;}
  }
}
