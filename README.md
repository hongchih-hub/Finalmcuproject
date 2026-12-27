# Finalmcuproject-LumiScout
機車警示系統 LumiScout
# 🏍️ 機車無線連動 安全帽外掛煞車／方向燈系統（實車雙節點精簡定案版）
功能介紹網站（建議點入觀看）：https://sites.google.com/view/finalmcuptojectmotorcyclewire

本專案為針對機車騎乘安全設計的**無線連動安全帽警示系統**，透過 **ESP-NOW 低延遲無線通訊**整合「車頭煞車與方向燈控制端」與「安全帽高視認度外掛 COB 燈具」。

系統採用**無線雙節點架構**，免除車身與安全帽間實體拉線；同時導入**非接觸式磁簧煞車感應**、**煞車與方向燈三路獨立雙控邏輯**與**心跳斷線 500ms Safe-Off 安全熄滅保護機制**，確保實車騎乘的穩定性與高辨識度。

> **【盲點偵測模組狀態說明】** 原規劃之車尾 24GHz 毫米波雷達盲區偵測（Node 2 `HLK-LD2417`）、車頭雙 RGB 盲區燈與盲區衝突蜂鳴器已**暫時封存（Archived）**，舊有完整程式與接線文件保留於 [`Firmware/Node2_Rear_BlindSpot_Archived`](Firmware/Node2_Rear_BlindSpot_Archived) 與 [`Hardware/pin/Rear_BlindSpot_Archived`](Hardware/pin/Rear_BlindSpot_Archived)（及 Git 歷史紀錄），供未來重啟擴充。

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
│  • 驅動：3 顆 IRLIZ44N 邏輯電位 N-MOSFET 驅動 3 條 5V COB 燈條           │
└─────────────────────────────────────────────────────────────────────────┘

[暫時封存 / Archived] 節點 2：車尾 24GHz 毫米波雷達盲區偵測（保留未來擴充）
  → Firmware/Node2_Rear_BlindSpot_Archived / Hardware/pin/Rear_BlindSpot_Archived
```

---

## 二、 現行硬體與電源架構（實作定案版）

| 節點 | 主控硬體 | 供電與穩壓方案 | 關鍵元件與防掉壓規範 |
| :--- | :--- | :--- | :--- |
| **Node 1 車頭端** | ESP32-C3 SuperMini | **USB 5V 供電**（行動電源或車充） | 煞車磁簧 `GPIO 0`（磁鐵靠近 `LOW` 觸發全亮）、左轉 `GPIO 1`、右轉 `GPIO 3`；電源端並聯 **`470µF` + `0.1µF (104)`** 電容。 |
| **Node 3 安全帽端** | ESP32-C3 SuperMini + STM32 NUCLEO-G474RE | **2S 18650 兩顆串聯電池（7.4V，範圍 6.0V～8.4V）→ LM2596 帶數顯降壓模組（調準 `5.0V` 並點膠固定）** | 採用 **3 顆 `IRLIZ44N`**（TO-220FP 邏輯電位 N-MOSFET，3.3V 高電位觸發）驅動 3 條 5V COB 燈條；ESP32 `GPIO 21` → STM32 `PA10`；ESP32 電源端並聯 **`470µF` + `0.1µF (104)`** 電容；全系統共地。 |
| **Node 2 車尾端（暫時封存）** | ESP32-C3 SuperMini + HLK-LD2417 | **暫時封存（Archived）** | 舊有程式與規格保留於 `Firmware/Node2_Rear_BlindSpot_Archived` 與 `Hardware/pin/Rear_BlindSpot_Archived`，供未來擴充。 |

---

## 三、 安全帽端洞洞板（STM32 ↔ `IRLIZ44N`）快速腳位對照

| 燈條功能 | STM32 腳位（Arduino 排針） | Timer 通道 | `IRLIZ44N` 接法（正面朝己：左 `G` / 中 `D` / 右 `S`） |
| :--- | :--- | :--- | :--- |
| **中間紅光煞車燈** | **`PA6`**（`D12`） | `TIM3_CH1` | 串 `100Ω`（或 `220Ω`）→ `G`、`10kΩ` 下拉至 `GND`；`D` 接燈條負極（正極常接 5V）；`S` 接 `GND` |
| **左側黃光方向燈** | **`PA7`**（`D11`） | `TIM3_CH2` | 串 `100Ω`（或 `220Ω`）→ `G`、`10kΩ` 下拉至 `GND`；`D` 接燈條負極（正極常接 5V）；`S` 接 `GND` |
| **右側黃光方向燈** | **`PB0`**（`A3`） | `TIM3_CH3` | 串 `100Ω`（或 `220Ω`）→ `G`、`10kΩ` 下拉至 `GND`；`D` 接燈條負極（正極常接 5V）；`S` 接 `GND` |
| **UART 接收** | **`PA10`**（`D2`） | `USART1_RX` | 接安全帽 ESP32-C3 #3 的 **`GPIO 21`（UART TX）**，鮑率 `115200` |

> 詳細各節點腳位與 Fail-Safe 說明請參閱 `Hardware/pin/` 目錄下各檔案（`Front_Controller`、`Helmet_Receiver`、及暫時封存之 `Rear_BlindSpot_Archived`）。
