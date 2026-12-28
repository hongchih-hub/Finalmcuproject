# Finalmcuproject-LumiScout
機車警示系統 LumiScout
# 🏍️ 機車無線連動 安全帽外掛煞車／方向燈系統（實車雙節點精簡定案版）
* 功能介紹模擬網站（建議點入觀看）：https://sites.google.com/view/finalmcuptojectmotorcyclewire
* YouTube 實車夜測成果影片（公開）：https://youtu.be/3Exh0qn5Up4
* 專題最終簡報（PDF）：[`LumiScout_Presentation_Final.pdf`](LumiScout_Presentation_Final.pdf)

本專案為針對機車騎乘安全設計的**無線連動安全帽警示系統**（組員：`B11413125 林泓志`、`B11413138 邱宇辰`），透過 **ESP-NOW 低延遲無線通訊**整合「車頭煞車與方向燈控制端」與「安全帽高視認度外掛 COB 燈具」。

系統採用**無線雙節點架構**，免除車身與安全帽間實體拉線；同時導入**非接觸式磁簧煞車感應**、**煞車與方向燈三路獨立雙控邏輯**與**心跳斷線 500ms Safe-Off 安全熄滅保護機制**，確保實車騎乘的穩定性與高辨識度。

> **【盲點偵測模組狀態說明】** 原規劃之車尾 24GHz 毫米波雷達盲區偵測（Node 2 `HLK-LD2417`）、車頭雙 RGB 盲區燈與盲區衝突蜂鳴器已**暫時封存（Archived）**（已實作三層濾波並上車實測，因路上環境雜訊干擾嚴重決定封存），舊有完整程式與接線文件保留於 [`Firmware/Node2_Rear_BlindSpot_Archived`](Firmware/Node2_Rear_BlindSpot_Archived) 與 [`Hardware/pin/Rear_BlindSpot_Archived`](Hardware/pin/Rear_BlindSpot_Archived)（及 Git 歷史紀錄），供未來重啟擴充。

---

## 一、 系統架構總覽（現行雙節點無線架構）

```text
┌─────────────────────────────────────────────────────────────────────────┐
│                    [節點 1：車頭控制發射端]                               │
│                   ESP32-C3 SuperMini #1 (主控發射)                       │
│  • 輸入：煞車磁簧開關 (GPIO 0)、三段式方向燈撥桿 (GPIO 1 / GPIO 3)         │
│  • 消抖：內建 INPUT_PULLUP + 30ms 軟體消抖，避開 GPIO 2/8/9 開機腳       │
└───────────────────────────────┬─────────────────────────────────────────┘
                                │ ESP-NOW (Ch.1 / 5 dBm / 每 50ms 或變化即發)
                                │ 傳送位元狀態旗標（0x40 ~ 0x47）
                                ▼
┌─────────────────────────────────────────────────────────────────────────┐
│                    [節點 3：安全帽接收顯示端]                             │
│                 ESP32-C3 SuperMini #3 + NUCLEO-G474RE                   │
│  • ESP32-C3 #3：接收 ESP-NOW 並透過 GPIO 21 UART (115200) 轉發給 STM32   │
│  • STM32：三路獨立雙控狀態機（紅燈煞車與左右黃燈並行）+ 500ms Safe-Off    │
│  • 驅動：3 組藍色雙 MOS 驅動模組驅動 3 條 5V COB 燈條                     │
└─────────────────────────────────────────────────────────────────────────┘

[暫時封存 / Archived] 節點 2：車尾 24GHz 毫米波雷達盲區偵測（保留未來擴充）
  → Firmware/Node2_Rear_BlindSpot_Archived / Hardware/pin/Rear_BlindSpot_Archived
```

---

## 二、 現行硬體與電源架構（實作定案版）

| 節點 | 主控硬體 | 供電與穩壓方案 | 關鍵元件與防掉壓規範 |
| :--- | :--- | :--- | :--- |
| **Node 1 車頭端** | ESP32-C3 SuperMini | **USB 5V 供電**（行動電源或車充） | 煞車磁簧 `GPIO 0`（磁鐵靠近 `LOW` 觸發全亮）、左轉 `GPIO 1`、右轉 `GPIO 3`；電源端並聯 **`470µF` + `0.1µF (104)`** 電容。 |
| **Node 3 安全帽端** | ESP32-C3 SuperMini + STM32 NUCLEO-G474RE | **2S 18650 兩顆串聯電池（7.4V，範圍 6.0V～8.4V）→ LM2596 帶數顯降壓模組（調準 `5.0V` 並點膠固定）** | 採用 **3 組大電流藍色雙 MOS 驅動模組**（3.3V PWM 高電位觸發）驅動 3 條 5V COB 燈條；ESP32 `GPIO 21` → STM32 `PA10`；ESP32 電源端並聯 **`470µF` + `0.1µF (104)`** 電容；全系統共地。 |
| **Node 2 車尾端（暫時封存）** | ESP32-C3 SuperMini + HLK-LD2417 | **暫時封存（Archived）** | 舊有程式與規格保留於 `Firmware/Node2_Rear_BlindSpot_Archived` 與 `Hardware/pin/Rear_BlindSpot_Archived`，供未來擴充。 |

---

## 三、 安全帽端洞洞板（STM32 ↔ MOSFET 驅動模組）快速腳位對照

| 燈條功能 | STM32 腳位（Arduino 排針） | Morpho 排母位置 | Timer / 介面 | 接線說明 |
| :--- | :--- | :--- | :--- | :--- |
| **5V 主電源輸入** | **`E5V`** | `CN7-6` | 電源輸入 | 接 LM2596 `5.0V` 輸出，`JP5` 跳線切至 `E5V`（5-6） |
| **系統共地** | **`GND`** | `CN7-8` / `CN10-9` | 共地 | 連接電池負極、ESP32 `GND` 與 3 組 MOS 驅動模組 `GND` |
| **中間紅光煞車燈** | **`PA6`**（`D12`） | `CN10-13` | `TIM3_CH1` | 1kHz PWM → 中紅煞車燈 MOS 驅動模組 `PWM` 控制腳 |
| **左側黃光方向燈** | **`PA7`**（`D11`） | `CN10-15` | `TIM3_CH2` | 1kHz PWM → 左黃方向燈 MOS 驅動模組 `PWM` 控制腳 |
| **右側黃光方向燈** | **`PB0`**（`A3`） | `CN7-34` | `TIM3_CH3` | 1kHz PWM → 右黃方向燈 MOS 驅動模組 `PWM` 控制腳 |
| **UART 接收** | **`PA10`**（`D2`） | `CN10-33` | `USART1_RX` | 接安全帽 ESP32-C3 #3 的 **`GPIO 21`（UART TX）**，鮑率 `115200` |

> 詳細各節點腳位與 Fail-Safe 說明請參閱 `Hardware/pin/` 目錄下各檔案（`Front_Controller`、`Helmet_Receiver`、及暫時封存之 `Rear_BlindSpot_Archived`）。
