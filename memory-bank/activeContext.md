# Active Context

## Agent Context
- Repo：`/Users/wed/Documents/project/GitHub/BottleSumo-2026`，branch `codex/route-editor-forward-idle`，HEAD `6c27e1c`。
- 主要程式：`firmware/bottlesumo_2026/`；bench 參考：`firmware/movement_test/`（hardware 實證）。
- 建置：Arduino IDE = `arduino-cli compile -b esp32:esp32:bottlesumo_n16r8`；CI = `./scripts/validate-firmware.sh`。兩者都要過。
- 安全：馬達指令前輪子離地；`wifi_local.h`／`wireless.local.json` 不入 git。
- 未 commit（工作樹）：兩段式 escape、馬達路徑對齊 movement_test、README/tests 同步、`memory-bank/`。

## 已確認事實（實證）
- 馬達 wiring（movement_test 22:25 實測「this works」）：PWM = GPIO10（左）/GPIO13（右），DIR = GPIO11/14，**active-low**（0=全速、255=停），`FORWARD_LEVEL={true,false}`，20 kHz 8-bit `ledcWrite`。
- movement_test 工作時 `runDuty=120`（≈47% duty），未在 100% 驗證過。
- bottlesumo_2026（22:09 燒錄＝現工作樹）：Debug 撳「前」100% 只咔咔唔郁；Start 跑滿 120 s timeout（state machine 有跑、command 有下）。
- 22:09 build 的 config／馬達 code 已逐行 diff 證實＝movement_test 同 mapping／極性／方向 → pin mapping、極性、方向**已排除**。
- 已排除：供電／mapping／極性（movement_test 全 duty 可動、cache diff 一致）。真因係兩個 uint32 underflow：Debug lease 與 Start roundStart。

## Current Task
馬達同 Start 都已修好並用 Serial 實測：
1) Debug lease 每 tick 到期：`tickDebug(now)` 用舊 `now` 減新 `lastDriveAt` → uint32 underflow。改用即時 `millis()`。
2) Start 即刻 round-end：同一類 underflow —— command 喺 `handleCommands` 用 `millis()` 寫 `stateSince`/`roundStart`，之後 switch/timeout 仍用 tick 開始嘅舊 `now`，相減 wrap → StartDelay 即刻跳過、timeout 即刻觸發。修法：`handleCommands()` 之後 `now = millis();` 重新讀鐘。
Serial 實測：`start-delay → route`，`route seg=0/3 cmd=100,100 fwd=500→3000 ms`，之後 `seg=1 cmd=100,70`；Stop 時 `forward 3021 ms, 75 cm`。

## Pending
- [x] 馬達層移植 movement_test；Debug 前進測試成功。
- [x] lease underflow 修正（tickDebug 用 millis）。
- [x] Start underflow 修正（handleCommands 後 refresh now）；route 心跳證實。
- [ ] 實車四向（f/b/l/r）＋ Start B＋escape step 9。
- [ ] 決定保留／移除 serial bench keys 同診斷 log。
- [ ] S5 commit + PR。

## Recovery Instructions
1. 先讀 `projectbrief.md` 的 Lessons（active-low、wiring、咔咔假說）。
2. `git status` 確認工作樹＝未 commit 的 staged escape＋馬達路徑改動。
3. 開工前跑 host rules test 快速確認（`c++ -std=c++17 -Wall -Wextra -Werror -Ifirmware/bottlesumo_2026 tests/bottlesumo-2026-rules-test.cpp`）。
4. 改馬達 code 前必須先做 S1 duty 判別實驗（movement_test `+` 加 duty 到 255 再 `f`）；無實證不改。
5. 任何馬達測試：輪子離地。

---
*Last Updated: 2026-12-01*
