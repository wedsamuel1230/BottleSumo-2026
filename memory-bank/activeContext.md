# Active Context

## Agent Context
- Repo：`/Users/wed/Documents/project/GitHub/BottleSumo-2026`，branch `codex/tuning-panel`，HEAD `ad3d8d1`。
- 主要程式：`firmware/bottlesumo_2026/`；bench 參考：`firmware/movement_test/`（hardware 實證）。
- 建置：Arduino IDE = `arduino-cli compile -b esp32:esp32:bottlesumo_n16r8`；CI = `./scripts/validate-firmware.sh`。兩者都要過。
- 安全：馬達指令前輪子離地；`wifi_local.h`／`wireless.local.json` 不入 git。
- 未 commit（工作樹）：`wifi_defaults.h`、sim WIP（`src/main.cpp`、goldens、README/PLAN/report）。

## 已確認事實（實證）
- 馬達 wiring（movement_test 22:25 實測「this works」）：PWM = GPIO10（左）/GPIO13（右），DIR = GPIO11/14，**active-low**（0=全速、255=停），`FORWARD_LEVEL={true,false}`，20 kHz 8-bit `ledcWrite`。
- movement_test 工作時 `runDuty=120`（≈47% duty），未在 100% 驗證過。
- bottlesumo_2026（22:09 燒錄＝現工作樹）：Debug 撳「前」100% 只咔咔唔郁；Start 跑滿 120 s timeout（state machine 有跑、command 有下）。
- 22:09 build 的 config／馬達 code 已逐行 diff 證實＝movement_test 同 mapping／極性／方向 → pin mapping、極性、方向**已排除**。
- 已排除：供電／mapping／極性（movement_test 全 duty 可動、cache diff 一致）。真因係兩個 uint32 underflow：Debug lease 與 Start roundStart。

## Current Task
Runtime tuning、單向 escape、路段編輯與 config 匯出／載入已完成（`codex/tuning-panel`，`7b755b6`、`ad3d8d1`）。下一步：實機驗證 tuning 寫入 NVS 後重開仍生效、路段 1–8 段儲存與載入，以及單向 escape 在 75×182 板的清除時間。

## Pending
- [x] Sim plan（GLM 5.3 + 單執行緒修訂）。
- [x] Slice 1：kernel + deterministic clock，`make -C sim test` 4/4。
- [x] Slice 2/3：arena/bottle/sensors、19 情境、goldens、`out/REPORT.md`。
- [ ] S12（單向 pivot 原地掃虛空）與 S8（1100 mm 瓶因新路徑被接近）review：調整情境或 escape 參數。
- [ ] 實機：`/api/tuning` 儲存→重開沿用；路段 1–8 段；export/import。wheel-off 先行。
- [ ] 用 `route A/B` 與 Attack/Search 發現決定 firmware 修正（另行 review，唔喺 sim branch 改 firmware）。

## Recovery Instructions
1. 先讀 `projectbrief.md` 的 Lessons（active-low、wiring、咔咔假說）。
2. `git status` 確認工作樹＝未 commit 的 staged escape＋馬達路徑改動。
3. 開工前跑 host rules test 快速確認（`c++ -std=c++17 -Wall -Wextra -Werror -Ifirmware/bottlesumo_2026 tests/bottlesumo-2026-rules-test.cpp`）。
4. 改馬達 code 前必須先做 S1 duty 判別實驗（movement_test `+` 加 duty 到 255 再 `f`）；無實證不改。
5. 任何馬達測試：輪子離地。

---
*Last Updated: 2026-12-04*
