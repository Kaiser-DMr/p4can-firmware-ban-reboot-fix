// 远光灯手势判定离线测试（不需要硬件）
//   c++ -std=c++17 -w -I. -I../../P4CAN-Companion/build/firmware-build/P4-CAN-Universal-v3.35.3-zh \
//       strobe_gesture_host_test.cpp -o /tmp/g && /tmp/g
#include <cstdio>
#include "headlight_strobe_gesture_pure.h"

static int fails = 0;
static void CHECK(bool ok, const char *msg) {
  if (ok) printf("  ok: %s\n", msg);
  else { printf("  FAIL: %s\n", msg); fails++; }
}

static const uint8_t REQ = 3;
static const uint32_t WIN = 2500, GUARD = 120;   // 注意别写成 uint8_t：2500 会被截断

// 模拟一次「按下并松开」：状态 0 → 1 → 0
static bool press(HsGestureStatePure &g, uint32_t &t, uint32_t gap = 400) {
  bool fired = false;
  t += 10;
  if (hsHighBeamPressEdgePure(1, 0)) fired |= hsGestureEdgePure(g, t, REQ, WIN, GUARD);
  t += gap;
  return fired;
}

int main() {
  // 1) 三下 → 触发
  {
    HsGestureStatePure g = {0, 0, 0};
    uint32_t t = 1000;
    CHECK(!press(g, t), "第 1 下不触发");
    CHECK(!press(g, t), "第 2 下不触发");
    CHECK(press(g, t), "第 3 下触发");
    CHECK(g.count == 0, "触发后计数清零");
  }

  // 2) 两下之后停太久 → 重新开始计
  {
    HsGestureStatePure g = {0, 0, 0};
    uint32_t t = 1000;
    press(g, t); press(g, t);
    t += 5000;                       // 超过 2500 ms 窗口
    CHECK(!press(g, t), "超窗后的第 1 下不触发");
    CHECK(g.count == 1, "超窗后计数从 1 重新开始");
  }

  // 3) 同一次按压的抖动被去抖（间隔 < 120 ms）
  {
    HsGestureStatePure g = {0, 0, 0};
    uint32_t t = 1000;
    hsGestureEdgePure(g, t, REQ, WIN, GUARD);
    CHECK(!hsGestureEdgePure(g, t + 40, REQ, WIN, GUARD), "40 ms 内的重复边沿被忽略");
    CHECK(g.count == 1, "抖动不计入次数");
  }

  // 4) 状态没变不算边沿；DAS_AUTO(3) 不算是按键
  {
    CHECK(!hsHighBeamPressEdgePure(1, 1), "状态不变不算按键");
    CHECK(!hsHighBeamPressEdgePure(3, 0), "DAS_AUTO 不算司机按键");
    CHECK(hsHighBeamPressEdgePure(1, 0), "INTERMITTENT 算按键");
    CHECK(hsHighBeamPressEdgePure(2, 1), "LATCHED 算按键");
    CHECK(!hsHighBeamPressEdgePure(0, 1), "回到 IDLE 不算按键");
  }

  // 5) 四连按：第 3 下触发之后第 4 下重新起一轮
  {
    HsGestureStatePure g = {0, 0, 0};
    uint32_t t = 1000;
    press(g, t); press(g, t);
    CHECK(press(g, t), "第 3 下触发");
    CHECK(!press(g, t), "第 4 下开始新一轮，不再次触发");
    CHECK(g.count == 1, "第 4 下后计数为 1");
  }

  printf("\n%s (%d failures)\n", fails ? "FAILED" : "ALL PASSED", fails);
  return fails ? 1 : 0;
}
