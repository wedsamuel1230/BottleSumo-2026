# Project Brief

## Goal
BottleSumo 2026 桌面對戰機械人的正式 firmware：ESP32-S3 自主行為（Route → Search → Attack → Hold）、四路 QRE 邊緣偵測、單頭 VL53L0X、OTA 與網頁 bench 控制，能在 2026 賽例的 2 分鐘回合內比賽。

## Constraints
- Platform：`ESP32-S3-DEVKITC-1-N16R8`（16 MB QIO flash、8 MB OPI PSRAM），USB CDC on boot。
- Frameworks：Arduino sketch `firmware/bottlesumo_2026`（Arduino IDE core 3.3.12；PlatformIO pioarduino Arduino-ESP32 3.3.8）、native ESP-IDF 6.0.1（PlatformIO env `robot`、`espnow_receiver`）。
- Dependencies：Python 3.12 + uv 鎖定 PlatformIO Core 6.2.0；`platformio/espressif32@7.0.1`；Pololu `VL53L0X` 只供舊 sketch。
- 分區：`default_16MB`（nvs 0x9000、otadata 0xe000、app0 0x10000、app1 0x650000、spiffs 0xc90000、coredump 0xFF0000）。
- 憑證：`wifi_local.h`、`wireless.local.json` 不入 git；NVS 寫入。
- Git：由 `origin/main` 開 `codex/*` 或 `human/*` review branch；不得直接 push main、不 force-push。

## Stakeholders
- Wed（擁有者／操作員）：bench 調參與賽前驗證。
- 評審與比賽對手：只影響規則邊界，不參與開發。

## Definition of Done
- [ ] `./scripts/validate-firmware.sh` exit 0（所有 `firmware/**/*.ino` + 兩個 IDF env）。
- [ ] 每個 sketch 同時通過 `arduino-cli compile -b esp32:esp32:bottlesumo_n16r8`。
- [ ] `firmware/bottlesumo_2026/README.md` bench checklist 第 3、5、6、9 步有實車證據。
- [ ] `git diff --check` 乾淨；`wifi_local.h`、build 產物、Loop Engine ledger 不在 commit 內。

---
## Lessons Learned
- [P0][FACT] 馬達驅動 PWM 輸入 **active-low**：低電平 = 行，停車要 park HIGH；`PWM_ACTIVE_LOW = {true,true}`。
- [P0][FACT] v2 線束是直的：PWM = GPIO10/13，DIR = GPIO11/14（schematic 同名）。`config.h` 的 `PIN_PWM={13,10}`／`PIN_DIR={14,11}` 是左右對調的 bench mapping，FORWARD_LEVEL 依此設定。
- [P1][LESSON] `ledcAttach()` 回傳值曾被忽略；attach 失敗時 pin 停在 HIGH（停車），指令全部無效且無 log。任何 PWM 路徑都要檢查 attach 結果。
- [P1][LESSON] Start A/B 跑滿 120 s 後出現 `timeout`，代表 state machine 有跑、馬達 command 有下；問題在輸出級（PWM/接線/供電），不是狀態機。
- [P1][FACT] `analogWrite()`（1 kHz、8-bit）是 bench 已驗證的馬達輸出路徑（`movement_test` 與使用者手寫 sketch 都靠它）。
- [P0][LESSON] `PWM_ACTIVE_LOW` 設成 `false` 時，stop 會寫 0 = LOW = 全速；症狀是「馬達唔識停、自己一直轉」。必須保持 `{true,true}`，並同 `movement_test`（`pwmActiveLow=true`）對照。

---
*Created: 2026-12-01 | Last Updated: 2026-12-01*
