# 改動說明

## 本次分支：`feat/leave-room-and-simplify`

### 1. 功能調整
- **移除全螢幕功能**：拿掉頂部「全螢幕 (F11)」按鈕、`onToggleFullScreen()` 與 `keyPressEvent()`（F11 / Esc），介面與邏輯更單純。
- **新增「離開房間」功能**：
  - 頂部連線列新增 `離開房間` 按鈕（連上房間後啟用，未連線時停用）。
  - `NetworkClient::disconnectFromServer()`：主動斷開連線、清空拆包緩衝區並重置 `m_playerId`，且過濾 `RemoteHostClosedError` 避免房主關房時跳紅字錯誤。
  - `GameServer::stop()`：房主離開時停止倒數與 3 秒回合緩衝計時器、清空狀態、安全斷開所有玩家並關閉監聽 Port，之後可立即同 Port 重新建房。
  - `MainWindow::onDisconnected()` / `resetToIdle()`：不論主動離開或房主關房，統一清空玩家清單與畫布、解鎖工具與聊天室，並恢復「建立房間／加入房間」按鈕。

### 2. 程式碼縮減與易讀重構（總非空行數 1,490 → 978 行，約減少 34%）
- **全面補上簡短中文行尾註解**：關鍵行後方附簡要說明，方便閱讀與口試回答教授提問。
- **大幅簡化 `CanvasWidget` 復原（Undo）實作（244 → 123 行）**：
  - 在 `Stroke` 加上 `bool finished` 欄位，徹底移除複雜的 `m_openStrokes` 索引表與挪位維護邏輯。
  - 合併重複繪線程式碼為單一 `paintSegments()` 共用函式。
- **精簡 `MainWindow`（407 → 280 行）**：抽取 `resetToIdle()` 共用重置邏輯、用 `m_isHost` 統一管理房主按鈕狀態、移除冗餘單行包裝函式。
- **精簡 `GameServer`（272 → 207 行）與 `NetworkClient`（154 → 112 行）**：改用獨立 `m_nextRoundTimer` 取代 `QTimer::singleShot` 避免離房後殘留舊回合觸發。

### 3. 文件更新與編譯驗證
- 同步更新 `CODE_GUIDE.md`：補齊復原（Undo）原理、離開房間流程、封包表與「房間最多幾人」等 10 題教授口試速答。
- 已使用本機 **Qt 6.12.1 + MinGW + CMake / Ninja** 實測編譯通過（0 錯誤、0 警告），並完成自動化整合測試（建房、加房、復原、房客離房重連、房主遊戲中關房、同 Port 重開房）。

---

## 過往紀錄（已合併至 `main`）
- `PR #2`：新增復原鍵（Undo / Ctrl+Z）、題目大字顯示、Qt 6.11+ `QIODevice` 編譯修正。
- `PR #1`：修正遊戲流程 9 個 bug（人數不足未送 `GameEnd`、已猜中防洩題、防重複開局、離線結算、回合間隔鎖畫、中途加入同步、計分板排序等）與初版程式清理。
