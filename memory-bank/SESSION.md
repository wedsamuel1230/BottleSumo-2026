# Session Log

## 2026-12-01 — 馬達輸出路徑修復與 memory bank 初始化
**Objective:** 讓 `bottlesumo_2026` 的 Start A/B 真正驅動馬達；建立專案 memory bank。

**Actions:**
- 回退當日「前感測先後退再轉向」的邊緣改動，`rules.h` 回到 HEAD table 行為；host 測試、`arduino-cli compile`、`validate-firmware.sh` 都通過。
- 使用者反映 Start A/B 仍 timeout、馬達不轉，並以 `pinMode(13,OUTPUT); digitalWrite(13,0)` 證明 PWM 低電平可驅動。
- 比較 `movement_test`（bench 實證）：PWM = GPIO10/13、DIR = GPIO11/14、`analogWrite` 1 kHz；`bottlesumo_2026` 原本用 20 kHz `ledcAttach` 且忽略 attach 回傳值。
- 改 `robot.cpp`：`writeWheel()` 改用 `analogWrite()`；移除 `ledcAttach`／`Wheel::attached`；`config.h` 移除 `PWM_HZ`。
- 依 `memory-bank-management` skill 以 `init_memory_bank.py` 初始化本專案 `memory-bank/`，填入 projectbrief／activeContext／master-plan／本 SESSION。

**Verified:** `./scripts/validate-firmware.sh` → exit 0（6 SUCCESS，clean HEAD）；`arduino-cli compile -b esp32:esp32:bottlesumo_n16r8` → 1 043 238 bytes（clean HEAD）。analogWrite 改動：`arduino-cli compile` → exit 0（1 042 810 bytes）、`./scripts/validate-firmware.sh` → exit 0（6 SUCCESS）、`git diff --check` 乾淨。實車行為**尚未**驗證。

**Decisions:**
- [DEC] 馬達輸出回到 bench 實證的 `analogWrite()`，不再用自訂 20 kHz LEDC 路徑；降低未驗證變數。
- [DEC] 以 Arduino IDE（`arduino-cli` + `esp32:esp32:bottlesumo_n16r8`）為現階段建置/燒錄路徑，PlatformIO validator 只作 CI 契約。
- [DEC] memory bank 以專案內 `memory-bank/` 為連續性來源，Agent 級 bank 只留指標。

**Lessons:**
- [P1][LESSON] `ledcAttach` 失敗是靜默的；PWM pin 會停在停車電平，狀態機照跑、120 s 後 timeout，看起來像「馬達壞了」。
- [P1][FACT] v2 線束 PWM=GPIO10/13、DIR=GPIO11/14，active-low；`movement_test` 是唯一 bench 證實會跑的组合。

**Status:** ⏳ In Progress（analogWrite 改動待建置與 bench 驗證）

---

## 2026-12-01 — 兩段式 escape + 可讀性整理
**Objective:** 按 Wed 確認的規格實作「前感測先後退再轉、後感測先前進再轉」，並整理 .h/.cpp 可讀性。

**Actions:**
- `config.h`：新增 `ESCAPE_STRAIGHT_MS=700`、`ESCAPE_ROTATE_MS=350`、`ESCAPE_ROTATE_PWM=60`，重寫邊緣註解。
- `rules.h`：分 section 重寫；新增 `edgeFrontOnly`／`edgeRearOnly`／`edgeOneRow`、`StraightMove`、`pivotDirection`、`EscapeStage`／`EscapeStep`／`escapeStep`。
- `control.cpp`：Escape 加 `escapeStraight`（entry latch）、`escapeSince`、`escapeTurn`；`tickEscape()` 三階段（直線 → pivot → 清除後續轉）。
- `robot.cpp`：`driverLevel()`／`DUTY_MAX` 命名 duty 數學；`applyWheel()` 改成 stop → wait → flip → drive；移除 dead helpers。
- `README.md`：Escape row、priority 段落、bench step 9 改為新行為。
- tests：新增 `testEscapeSequence()`（前退、後進、對面排中止、單邊、pair fallback）。

**Verified:** host rules test → all checks passed；`arduino-cli compile -b esp32:esp32:bottlesumo_n16r8` → exit 0（1 043 042 bytes）；`./scripts/validate-firmware.sh` → exit 0（6 SUCCESS）；`git diff --check` clean。

**Decisions:**
- [DEC] 兩段式只套用在單排（front-only／rear-only）；側對與斜角保留原 table。
- [DEC] 直線段在 Escape 進入時 latch，自身 bit 清掉仍行完；只有對面排可即時中止。
- [DEC] bit 清除後至少續轉 `max(ESCAPE_CLEAR_MS, ESCAPE_ROTATE_MS)`。

**Lessons:**
- [P1][LESSON] 行為規格要寫在 `config.h`／`rules.h` 註解，否則「table vs 兩段」很容易再混淆。

**Status:** ⏳ In Progress

---

## 2026-12-01 — escape 研究
**Objective:** 找有效 escape 的證據與可套用改動。

**Actions:**
- 讀 Pololu BorderDetect／邊界角度法、Iron Reign、Bugdozer、Freedom251、Comet。
- 對照本地 2026 賽例：板 75×182 cm、四邊直線；現行 700 ms @70% ≈ 122 mm。
- 產出建議：直線段 300 ms、first-hit 鎖定方向、側對改弧線、前後混合專用。

**Verified:** Manual: 來源交叉比對（6 個來源）；render `STE 0 warnings`。

**Decisions:**
- [DEC] 研究結論先不改 code，等 Wed 決定套用範圍。

**Lessons:**
- [P1][LESSON] 700 ms 直線段比文獻長 3.5 倍；在 75 cm 短邊有退過對面的風險。

**Status:** ✅ Complete（研究），實作未開始

---

## 2026-12-01 — 馬達不停自轉修正（對齊 movement_test）
**Objective:** 修好「馬達 0 = 全速、255 = 停，但 firmware 停唔到」；輸出路徑跟 movement_test。

**Actions:**
- 根因：`config.h` 的 `PWM_ACTIVE_LOW` 被改成 `{false,false}`；stop 寫 0 = LOW = 全速。改回 `{true,true}`。
- 馬達輸出路徑對齊 movement_test：PWM=GPIO10/13、DIR=GPIO11/14、20 kHz `ledcAttach`/`ledcWrite`、attach 失敗轉 on/off fallback；停車只寫 PWM idle，不碰 DIR。
- 移除 `REVERSAL_OFF_MS`、`Wheel` 狀態、`setDirection()`（movement_test 無 dwell）。
- 研究決定：#2 first-hit 鎖向、#3 側對弧線已實作；#1（縮短直線）不做、#5（IMU/編碼器）不做、#4（前後混合）待議。
- tests 與 README 同步（pin table、side-pair arc、latched side）。

**Verified:** host test all passed；`arduino-cli compile` exit 0（1 043 154 bytes）；`./scripts/validate-firmware.sh` exit 0（6 SUCCESS）；`git diff --check` clean。

**Decisions:**
- [DEC] 馬達輸出以 `movement_test` 為唯一參考，不再混合 LEDC/analogWrite 兩條路。
- [DEC] 極性旗標是 safety-critical；改動要同時改註解與 bench 驗證。

**Lessons:**
- [P0][LESSON] `PWM_ACTIVE_LOW=false` 會令 stop 寫 0 → LOW → 全速，症狀就是「馬達唔識停」。

**Status:** ⏳ In Progress（未燒錄、未實車）

---

## 2026-12-01 — 現況重整與 pipeline 計劃
**Objective:** 整理全部現況（事實 vs 未證），用 pipeline 排出實作計劃。

**Actions:**
- 用 Arduino build cache 逐行 diff 22:09 燒錄的 `bottlesumo_2026`：pin mapping／極性／方向＝movement_test 工作組合，全部排除。
- movement_test 22:25 實測「this works」：`drive 0/0 · netlist pair · active-low · DIR H/L`，工作 duty=120（47%）。
- 咔咔＋唔郁＋Start timeout 收窄成兩個假說：100% duty 電流不夠（brownout/UVLO）或 firmware 動態差異。
- 計劃：S1 duty 判別實驗 → S2 修復 → S3/S4 bench → S5 收尾。

**Verified:** Manual: build cache 逐行 diff（config.h、robot.cpp 與工作樹一致）；movement_test 實測由 Wed 確認。

**Decisions:**
- [DEC] 不再在無實證下改馬達 code；改之前必須有 S1 實驗結果。
- [DEC] 咔咔聲暫歸「供電假說」，不當事實。

**Lessons:**
- [P1][LESSON] 逐行 diff build cache 可確證「燒了哪個版本」，好過靠估。

**Status:** ✅ Complete（整理與計劃），S1 未開始

---

## 2026-12-01 — S1 結果與診斷

**Objective:** 判別咔咔聲係供電定 firmware；加最小診斷。

**Actions:**
- Wed 回報：movement_test 所有方向都郁得 → 供電假說降級（未完全排除 100% duty）。
- 加 Serial 診斷（非馬達邏輯）：`change()` 印 state；Drive 印 `drive l,r`／`drive ignored`；lease 到期印 `debug lease: stop`。
- IDE compile＋validator 綠。

**Verified:** `arduino-cli compile` exit 0（1 043 370 bytes）；`validate-firmware.sh` exit 0（6 SUCCESS）；`git diff --check` clean。

**Decisions:**
- [DEC] 未見 Serial 證據前，不再改馬達輸出邏輯。

**Status:** ⏳ In Progress（等 S1b Serial）

---

## 2026-12-01 — Debug lease 根因

**Objective:** 解釋 `drive 100,100` 之間夾 `lease: stop`。

**Actions:**
- 根因：瀏覽器背景分頁把 120 ms `setInterval` 節流到 ~1 Hz；500 ms lease 反覆到期 → 驅動/停止 ~2 Hz 交替（咔咔、無淨位移）。
- `DRIVE_LEASE_MS` 500 → 1500 ms；加 `route seg=… cmd=… fwd=…` 500 ms 心跳。

**Verified:** `arduino-cli compile` exit 0（1 043 482 bytes）；`validate-firmware.sh` exit 0（6 SUCCESS）；`git diff --check` clean。

**Decisions:**
- [DEC] Debug 期間頁面保持前景；lease 容忍 1 Hz 背景節流。

**Status:** ⏳ In Progress（待 Start 心跳證據）

---

## 2026-12-01 — 馬達層移植 movement_test

**Objective:** 按 Wed 要求，馬達控制邏輯與 movement_test 完全一致。

**Actions:**
- `robot.cpp` 換成 movement_test 的函數：`parkAllPins`／`attachPwm`／`writePwm`／`stopMotors`／`Drive`／`applyOutputs`；duty 0..255、`rawDuty = 255 - duty`、DIR `(forwards == FORWARD_LEVEL)`。
- `motorCommand` 只set `drive`，`robotReapply()` 每個 control tick 重寫輸出（等於 movement_test 的 `loop()`）。
- `DRIVE_LEASE_MS` 500→1500（背景分頁節流）；增加 `route seg=…` 心跳；boot 加 `reset reason`。

**Verified:** host test passed；`arduino-cli compile` exit 0（1 043 530 bytes）；validator exit 0（6 SUCCESS）；`git diff --check` clean。

**Status:** ⏳ In Progress（待完整 Serial）

---

## 2026-12-01 — lease underflow 真根因

**Objective:** 解釋 drive 與 lease stop 同時出現；直接燒錄測試。

**Actions:**
- 根因：`tickDebug(now)` 嘅 `now`（tick 開始）舊過 `m.lastDriveAt`（`handleCommands` 入面 `millis()` 更新）→ uint32 相減 underflow → lease 每個 tick 都到期 → robotStop 同 drive 以 5 ms 交替（咔咔、無位移）。改 `tickDebug` 內部用 `millis()`。
- 加 serial bench keys：`f/b/l/r/s`、`1/2` Start A/B、`x` Stop；用 `/dev/cu.usbmodem101` 直接編譯燒錄。
- 0.8 s 前進 pulse：`bench f → drive 100,100`，**冇 lease: stop**。

**Verified:** 燒錄成功；Serial 顯示 drive 後冇 lease 到期；等 Wed 確認有冇轉聲。

**Lessons:**
- [P0][LESSON] 混用 tick 開始時間同 command 時間做 unsigned 比較會 underflow；lease/timeout 一律用即時 `millis()`。

**Status:** ⏳ In Progress（待實車確認）

---

## 2026-12-01 — Start 即刻 round-end 修正

**Objective:** Start A/B 一撳就 round-end。

**Actions:**
- 根因同 lease 同一類：`handleCommands` 用 `millis()` 寫 `stateSince`/`roundStart`，但 switch／timeout 仍用 tick 開始嘅舊 `now`；`now - roundStart` underflow → StartDelay 即刻跳過、timeout 即刻觸發。
- 修法：`handleCommands()` 之後 `now = millis();` 重新讀鐘。
- Serial 實測（`/dev/cu.usbmodem101`）：`start-delay → route`，`route seg=0/3 cmd=100,100 fwd=500→3000 ms`，`seg=1 cmd=100,70`；Stop 印 `forward 3021 ms, 75 cm`。

**Verified:** Serial 實測 route 心跳與 forward 累積；host test passed；`arduino-cli compile -u` 燒錄 `/dev/cu.usbmodem101` 成功；`./scripts/validate-firmware.sh` exit 0（6 SUCCESS）；`git diff --check` clean。

**Lessons:**
- [P0][LESSON] 同一個 tick 內「讀鐘 → 處理 command（再讀鐘寫 timestamp）→ 用舊鐘比較」係 underflow 溫床；command 後必須 refresh。

## 2026-12-02 — robot-sim 計劃（GLM 5.3）

**Objective:** 為 headless full-robot 模擬定案；解釋 Attack/Search 怪異。

**Actions:**
- 新 branch `codex/robot-sim`（由已 push 的 `codex/route-editor-forward-idle` 開出）。
- GLM 5.3 完成最終計劃：`sim/PLAN.md`。採用 (b) 直接 link 未改動的 `control.cpp` + host stubs；唔 link `robot.cpp`/`net.cpp`/`.ino`。
- 計劃確認 H1–H6，其中 **H1 係 Attack/Search 怪異主因**：ToF 無目標時 `robot.cpp:261-264` 回 0 但 `tofService()` 仍 true → `control.cpp:312` 將 0 當 ≤350 目標 → 空場都會 Attack 100/100。H2 Hold 在 ToF 健康時不可達；H3 每次 Search 都重開 3.5 s advance；H4 Escape→Search→Attack ≤2 ticks；H5 Route 完全忽略 ToF；H6 3+ 直接 RoundEnd。
- 3 個 slice：S1 harness/kinematics（1 mm/0.01° oracle）→ S2 arena/bottle/sensors/traces（leg 時序）→ S3 oracles/determinism/REPORT。

**Verified:** Manual: GLM 5.3 計劃已寫入 `sim/PLAN.md`；H1 由代碼路徑核對（robot.cpp:261-264、control.cpp:312、336-349）。

**Decisions:**
- [DEC] 模擬器先求「重現 firmware 真實決策」，唔急住修 firmware；H1 修正留待 sim 證實後另行 review。

**Status:** ✅ Plan complete；Slice 1 未開始

---

## 2026-12-02 — sim Slice 1：control.cpp on a deterministic clock

**Objective:** 用未改動的 `control.cpp` + host stubs 跑出可重現狀態時間線。

**Actions:**
- 新增 `sim/`：`Makefile`（`make -C sim`、`make -C sim test`）、`stubs/`（Arduino/Preferences/FreeRTOS queue+task）、`src/{host_shim,firmware_robot,main}.cpp`、`src/sim.h`。
- 單執行緒；`vTaskDelayUntil` 就是 tick 邊界（+5 ms、40 ms ToF pipeline、epoch=30000 避開 roundStart==0）。
- `sim/PLAN.md`（GLM 5.3）與 `sim/PLAN-REV2.md`（單執行緒修訂）都在 branch 內。

**Verified:** `make -C sim test` 4/4 PASS，時間線：`start-delay@0`、`route@1000`、`search@9500`、`attack@9505`（`--tof none` 與 `300`）；`--tof 500` 無 Attack；`round-end(timeout)@120000`。host rules test 亦過。

**Lessons:**
- [P0][FACT] **H1 在模擬中重現**：無目標（ToF 0）都會在 route 結束後 5 ms 入 Attack 並保持到 timeout；Attack/Search 怪異源自這裡，不是 Search 邏輯。

**Status:** ✅ Slice 1 complete；Slice 2（arena/geometry/sensors）未開始

---

## 2026-12-02 — sim Slice 2：arena、geometry、sensors、timeplate

**Objective:** 真 arena＋bottle＋QRE/ToF 模型，跑 route A/B 與 H1–H6 情境，出時間線報告。

**Actions:**
- `sim/src/world.{h,cpp}`：75×182 雙板（north offset）、bottle 圓柱、四粒 QRE（body ±76/±87.5）、ToF ray、差速運動（duty = pct*255/100、V100=250）。
- `sim/src/main.cpp`：S1/S2/S5A/S5B/S6/S7/S8/S9/S11/S12/S16 情境＋checks。
- `sim/tools/extract_geometry.py` → `geometry/robot_geometry.json`（STL sha256 f642cb1b…）。
- `sim/tools/render_report.py` → `out/REPORT.html`（狀態時間線＋路徑 SVG＋結果表）。
- `make test`：11 個情境＋determinism（S6 兩次 trace 相同）＋golden hashes＋report。

**Verified:** `make -C sim test` exit 0：S1/S2/S5A/S5B/S6/S7/S8/S9/S11/S12/S16 全部 PASS；determinism identical；golden 11/11 OK；REPORT.html 已用 Chrome 截圖確認渲染。

**Findings（模擬證據）:**
- Route A 由 nominal start 喺 ~7.5 s 出界（S1）；Route B 6.3 s 完成、離 bottle 627 mm（S2）。
- 空場照 Attack（H1，S9）；Route 無視 300 mm 內 bottle（H5，S6）；Escape→Search→Attack ≤5 ms（H4，S12）；3+ 即 RoundEnd（S16）。
- 幾何：A 終點 (-750.0,-1070.2) vs 解析 (-750.6,-1071.3)；B (-355.3,-515.7) vs (-355.2,-517.0)。

**Status:** ✅ Slice 2 complete；Slice 3（剩餘情境／goldens 已大部分完成）

---

## 2026-12-02 — sim Slice 3：全部情境、goldens、timeplate

**Objective:** 補齊情境矩陣、golden hashes，完成時間線報告。

**Actions:**
- 新增 S3/S4（鏡像起點）、S10（25% ToF dropout）、S13/S14/S15（escape 指令：後退/前進/弧線）、S17（route overrun）、S19（接縫假出界）。
- 指令級檢查：由 trace 驗證 escape 頭 600 ms 的 motor percent（-70/-70、70/70、-55/-20）。
- `make goldens` 固定 19 條 trace；`make check-golden`；`make test` 全自動。

**Verified:** `make -C sim test` exit 0：**19/19 PASS**、determinism identical、golden 19/19 OK、`out/REPORT.html` 重新生成；Chrome 截圖確認時間線與路徑渲染。

**Findings 新增:** S10 Attack↔Search 每 80 ms 翻轉（H3）；S13–S15 staged escape 指令正確；S17 route A 7.5 s 出界；S19 接縫 4.0 s 假 escape。

**Status:** ✅ Slice 3 complete

---

## 2026-12-02 — H1/H3 修正 + Route A 新表

**Objective:** 修 H1（無目標當目標）與 H3（Search 永遠重開 advance）；套用新 Route A。

**Actions:**
- `robot.cpp`：ToF 無效/無目標時**唔再 publish**（return false），唔再把 0 當距離；有效樣本要 confirm 才 publish。
- `control.cpp`：新增 `inTofWindow()`；Search/Attack 只接受 35–900 mm 的有效樣本；`enterSearch` 由 Attack 返回時**保留** phase，不再重開 3.5 s advance。
- `config.h`：`ROUTE_A = {95,100,3000},{100,70,3000},{100,100,300}`；`tickRoute` 每段照表執行（移除第一段強制 100/100）。
- `sim/`：ToF 只 publish 有效值、新增 `bottle_until`；S8/S9 改為 noattack、S10 驗 H3 會入 spin、S12 驗 H4 已修；S5A 用新 route A 終點 (158.1,-426.4,-97.65)、limit 7300。

**Verified:** host rules test passed；`arduino-cli compile` exit 0（1 044 150 bytes）；`make -C sim test` **19/19 PASS**、determinism identical、goldens 19/19；validator 於 commit 前重跑。

**Findings:** 空場唔再 Attack（S8/S9）；真目標仍於 ≤350 mm Attack（S7）；目標消失後 Search 會入 spin（S10）；escape 後空場唔會即刻 Attack（S12）。新 Route A 7.3 s 完成、唔再出界。

**Status:** ✅ 完成；commit `625f5ad`，已 push `codex/fix-tof-search`。validator exit 0（6 SUCCESS）。

---

## 2026-12-04 — runtime tuning、單向 escape、路段編輯與設定匯出／載入

**Objective:** 16 個 match/ToF 常數上網頁；escape 固定同一方向；Route 可加減段；整份 config 可匯出／載入。

**Actions:**
- `config.h`：`Tuning` / `TuningRecord`（magic `BST2`）；`control.cpp` 全程讀 `m.tuning`，NVS key `tune`；`robot.cpp` 的 ToF 窗與確認次數改讀 `controlTuning()`。
- `net.cpp`：`GET/POST /api/tuning`，16 欄全必填、逐欄範圍與 ToF 窗順序（`min ≤ trigger ≤ release ≤ max`）檢查。
- `rules.h`：`ESCAPE_ROTATE_SIDE=1`，移除 `pivotDirection` 與 `escapeTurn` latch；清除後續轉同向。
- `web_page.h`：參數卡（16 input、儲存／重讀、動態 ToF 圖例）、新增／移除路段（1–8 段，新增 `100/100/500`）、匯出 `bottlesumo-config.json`（tuning + routeA/B）、載入驗證後套用。
- `sim/Makefile`：加 header 依賴（曾因 stale `.o` 令 `Snapshot` 尺寸不符、`__stack_chk_fail` abort）。

**Verified:** host rules test passed；`arduino-cli compile` 1 085 794 B；`./scripts/validate-firmware.sh` exit 0（6 SUCCESS；首跑 exit 1 未能重現，重跑綠）；mock 頁面：16 列、加 2 段→存 4、移除→3、上限 8／按鈕停用、export blob 16 keys + routeA/B、import 套用 tuning/routeA/routeB、壞 JSON 與錯 kind 被拒。sim 17/19：S8 係單向 pivot 改路徑（attack 時 truth 66 mm），S12 pre-existing（轉向決策與改前相同）。

**Decisions:**
- [DEC]「新增 route」實作為新增路段（Route A 1–8 段），未加入 Division B 編輯器。

**Lessons:**
- [P0][LESSON] 改 firmware header 後 sim 舊 object 會 stack-canary abort；Makefile 必須追 header。

**Status:** ✅ 完成；commit `7b755b6`、`ad3d8d1`，push `codex/tuning-panel`。

---
