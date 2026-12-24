# Desktop Weather Widget（Win32 桌面即時天氣小工具）

使用 C 語言與 Windows Win32 API（GDI）開發的輕量級桌面即時天氣小工具。支援無邊框半透明圓角卡片、任意拖曳定位、定時自動更新、Open-Meteo 即時與 3 日預報查詢、最愛城市氣溫排序、智慧穿搭建議與斷網離線快取顯示。

---

## 主要功能

- **桌面小工具介面（Win32 GDI + Double Buffering）**
  - 無邊框、不佔工作列（`WS_POPUP` + `WS_EX_LAYERED | WS_EX_TOOLWINDOW`）、半透明圓角視窗。
  - 全視窗可左鍵拖曳移動（`WM_NCHITTEST` 回傳 `HTCAPTION`），並於拖曳與關閉時自動保存座標。
  - `WM_ERASEBKGND` 直接回傳 `1` 搭配 `ui_widget` 內部 GDI Double Buffering，畫面重繪完全無閃爍。
  - 依氣溫自動切換配色主題（寒流藍、涼爽青、晴朗天藍、暖陽橘），並顯示 WMO 天氣描述與穿搭建議。
- **右鍵選單操作（`WM_NCRBUTTONUP`）**
  - **切換城市**：從 `data/favorites.txt` 載入最愛城市（預設 `Taipei`、`Tokyo`、`New York`、`London`，支援含空白城市名 URL 編碼）。
  - **最愛城市依氣溫排序**：可切換「單城市預報模式」、「依氣溫由低到高排序」與「依氣溫由高到低排序」。
  - **切換 °C / °F**：即時換算主氣溫、體感溫度、3 日最高／最低溫與排行清單。
  - **置頂／貼齊桌面**：即時切換 `HWND_TOPMOST` 或貼齊桌面層級。
  - **立即更新**：手動觸發 Open-Meteo API 查詢（同時每 10 分鐘由 `SetTimer` 自動更新）。
  - **退出**：儲存目前座標與設定至 `data/config.txt` 後結束程式。
- **斷網容錯與離線快取**
  - 啟動與更新時依序查詢最愛城市；若第一個請求失敗（斷網），立即中止後續請求避免視窗卡頓，自動改讀 `data/cache.txt` 並於卡片右上角顯示 `Offline Cache` 標示。
  - 離線狀態下將最愛城市排行筆數設為 `0`，排行畫面自動顯示「無資料」。

---

## 專案架構與分工

| 模組 / 檔案 | 說明 |
|---|---|
| `src/weather_types.h` | 共用資料結構定義（`ForecastDay`、`WeatherData`、`WidgetConfig`） |
| `src/main.c` | Win32 視窗生命週期、半透明圓角、拖曳、定時更新、右鍵選單與模組整合 |
| `src/api_client.h/.c` | `libcurl` HTTP GET、Open-Meteo Geocoding（含 `curl_easy_escape` URL 編碼）與天氣 API 查詢 |
| `src/json_parser.h/.c` | 以 `cJSON` 解析座標、即時天氣與 3 日預報陣列 |
| `third_party/cJSON.h/.c` | 輕量級 C JSON 解析函式庫 |
| `src/weather_stats.h/.c` | 攝氏／華氏換算、WMO 天氣代碼文字對照、溫差計算、穿搭建議與指標氣泡排序 |
| `src/storage_io.h/.c` | `data/favorites.txt`、`data/config.txt` 與 `data/cache.txt` 檔案讀寫 |
| `src/ui_widget.h/.c` | Win32 GDI Double Buffering 單城市天氣卡與最愛城市氣溫排行繪製 |
| `data/favorites.txt` | 最愛城市清單（每行一城市；執行期產生的 `data/config.txt` 與 `data/cache.txt` 已由 `.gitignore` 排除） |

---

## 環境需求與編譯步驟（Visual Studio + vcpkg）

### 1. 前置需求
- Windows 10 / 11
- Visual Studio 2022 或以上版本（含「使用 C++ 的桌面開發」工作負載與 Windows 10/11 SDK）
- [vcpkg](https://github.com/microsoft/vcpkg)（用於自動連結 `libcurl`，`.vcxproj` 不寫死 `libcurl.lib`）

### 2. 安裝並整合 vcpkg 與 `libcurl`
在 PowerShell 執行以下指令（若尚未安裝 `vcpkg`）：

```powershell
git clone https://github.com/microsoft/vcpkg.git C:\vcpkg
C:\vcpkg\bootstrap-vcpkg.bat
C:\vcpkg\vcpkg.exe install curl:x64-windows
C:\vcpkg\vcpkg.exe integrate install
```

> 若需要編譯 `Win32 (x86)` 組態，可額外執行 `C:\vcpkg\vcpkg.exe install curl:x86-windows`。

### 3. 使用 Visual Studio 編譯與執行
1. 開啟 [DesktopWeatherWidget.sln](DesktopWeatherWidget.sln)。
2. 選擇組態 `Debug` 或 `Release`，平台選擇 `x64`。
   - 專案已預先設定 `/SUBSYSTEM:WINDOWS`、Unicode 字元集、`/utf-8` 與 `_CRT_SECURE_NO_WARNINGS`。
3. 按下 **建置 → 建置方案（`Ctrl + Shift + B`）**，接著按 **`F5`** 或 **`Ctrl + F5`** 啟動桌面小工具。

### 4. 命令列編譯（MSBuild）
```powershell
msbuild DesktopWeatherWidget.sln /p:Configuration=Release /p:Platform=x64 /m
```
編譯完成後可從專案根目錄執行：
```powershell
.\x64\Release\DesktopWeatherWidget.exe
```

---

## 測試檢查清單

- [x] 啟動後顯示無邊框半透明圓角視窗，不佔工作列，且拖曳順暢無閃爍
- [x] 查詢含空白城市名（如 `New York`）透過 `curl_easy_escape` 正確編碼取得天氣
- [x] 右鍵選單可切換最愛城市、切換 °C / °F、置頂／貼齊桌面、立即更新與退出
- [x] 切換「最愛城市依氣溫排序」時正確依升冪／降冪排列並顯示排行卡片
- [x] 斷網狀態下於第一次請求失敗後立即停止，單城市畫面顯示離線快取與 `Offline Cache` 標示，排行畫面顯示「無資料」
- [x] 關閉後重啟可還原上次視窗位置與偏好設定（`data/config.txt`）

---

## 功能截圖區

> 請將實際執行截圖放置於 `docs/screenshots/` 目錄後更新對應檔名。

### 1. 單城市即時天氣與 3 日預報（°C / °F）
![單城市即時天氣預報](docs/screenshots/single-city-forecast.png)

### 2. 最愛城市依氣溫排序模式
![最愛城市氣溫排行](docs/screenshots/city-temperature-ranking.png)

### 3. 右鍵選單操作
![右鍵選單](docs/screenshots/context-menu.png)

### 4. 斷網離線快取與離線排行「無資料」畫面
![斷網離線快取畫面](docs/screenshots/offline-cache.png)
