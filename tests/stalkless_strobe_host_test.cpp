// 无拨杆车型远光爆闪：合成 0x249 帧的离线校验（不需要硬件）
//   cd tests && c++ -std=c++17 -w stalkless_strobe_host_test.cpp -o /tmp/s && /tmp/s
//
// 校验点：
//   1) 全 0 基帧 + 高灯 PULL 出来的帧，CRC 能被同一模型重新算出
//   2) 计数器每帧 +1，turn 位保持 0，其余位不被悄悄改
//   3) PULL / IDLE / PUSH 三种电平的帧互不相同，且只有 byte1 高半字节变化
//   4) 有真帧时保持模板的转向位，只覆盖高灯半字节
#include <cstdio>
#include <cstring>
#include "../source/p4can-3353-zh-eapnr4/auto_blinker_pure.h"

static int fails = 0;
static void CHECK(bool ok, const char *msg) {
  if (ok) printf("  ok: %s\n", msg);
  else { printf("  FAIL: %s\n", msg); fails++; }
}

// 与 headlight_strobe.h 相同的构造：高灯半字节覆盖 + 计数器 + CRC
static void build(uint8_t out[4], const uint8_t base[4], uint8_t beam, uint8_t counter) {
  memcpy(out, base, 4);
  out[1] = (uint8_t)((out[1] & 0xCFu) | ((beam & 0x03u) << 4));
  const uint8_t turn = (uint8_t)(out[2] & 0x0Fu);
  stalkFramePreparePure(out, 4, counter, turn, out);
}

int main() {
  uint8_t zero[4] = {0, 0, 0, 0};
  uint8_t f1[4], f2[4];
  build(f1, zero, 1 /*PULL*/, 3);
  printf("合成 PULL ctr=3: %02X %02X %02X %02X\n", f1[0], f1[1], f1[2], f1[3]);

  // 1) CRC 自洽：用同样输入重算
  uint8_t repro[4]; memcpy(repro, f1, 4);
  repro[0] = leftStalkChecksumPure(repro, 3);
  CHECK(repro[0] == f1[0], "CRC 可被同一模型重算");

  // 2) 高灯半字节 = PULL(1)，转向位 = 0（全 0 基帧）
  CHECK(((f1[1] >> 4) & 0x03u) == 1u, "byte1 bit5:4 = PULL");
  CHECK((f1[2] & 0x0Fu) == 0u, "turn nibble 保持 0");
  CHECK((f1[1] & 0x0Fu) == 3u, "byte1 低半字节 = 计数器");

  // 3) 三种电平互不相同，且差异只在 byte1 高半字节 + CRC
  uint8_t idle[4], push[4];
  build(idle, zero, 0, 3);
  build(push, zero, 2, 3);
  CHECK(memcmp(idle, f1, 4) != 0 && memcmp(push, f1, 4) != 0 && memcmp(idle, push, 4) != 0,
        "IDLE / PULL / PUSH 三帧互不相同");
  CHECK(idle[2] == f1[2] && idle[3] == f1[3] && push[2] == f1[2] && push[3] == f1[3],
        "电平变化不动 byte2 / byte3");
  CHECK(((idle[1] >> 4) & 0x03u) == 0u && ((push[1] >> 4) & 0x03u) == 2u, "IDLE=0，PUSH=2");

  // 4) 计数器递增得到不同 CRC，不会重复同一帧
  build(f2, zero, 1, 4);
  // CRC 可能恰好相同（查表相消），只要整帧不同即可
  CHECK(memcmp(f1, f2, 4) != 0 && f2[1] != f1[1], "计数器 +1 帧内容随之变化");

  // 5) 有真帧时保留其转向位与其它位，只覆盖高灯半字节
  uint8_t stock[4] = {0xAA, 0x0B, 0x0C, 0x34};
  uint8_t patched[4];
  build(patched, stock, 1, 5);
  CHECK(patched[2] == 0x0C && patched[3] == 0x34, "真帧的 byte2 / byte3 保持");
  CHECK(((patched[1] >> 4) & 0x03u) == 1u, "真帧上也写入 PULL");
  CHECK((patched[1] & 0x0Fu) == 5u, "计数器覆盖真帧低半字节");

  printf("\n%s (%d failures)\n", fails ? "FAILED" : "ALL PASSED", fails);
  return fails ? 1 : 0;
}
