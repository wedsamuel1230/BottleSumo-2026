# Master Plan

## Milestones
1. [ ] **Phase 1: 馬達判別與修復** — 用 movement_test duty 掃描分辨供電 vs 程式，修到 Debug 四向正常（S1–S3）。
2. [ ] **Phase 2: 實車行為驗證** — 校準、Start A route、escape step 9，README checklist 逐行收（S4）。
3. [ ] **Phase 3: 收尾** — #4 決定、docs、commit + PR 人工 review（S5）。

## Upcoming Work
- [ ] S1 duty 判別實驗（movement_test `+` 到 255 再 `f`；輪離地）＋ bottlesumo_2026 Serial 擷取。
- [ ] S2 依證據修復（不盲改）。
- [ ] S3/S4 bench 驗證；每步證據寫 `logs/`。

## Completed
- [x] 馬達 wiring／極性／方向以 movement_test 實證並同步到 `bottlesumo_2026`（2026-12-01）。
- [x] 兩段式 escape（700 ms 直線→pivot、first-hit 鎖向、側對弧線）＋ host/IDE/validator 綠（2026-12-01）。
- [x] memory bank 初始化（projectbrief／activeContext／SESSION／master-plan）。

---
*Last Updated: 2026-12-01*
