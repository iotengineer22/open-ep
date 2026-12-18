[English](README.md) | **日本語**

# Open-EP PIXPAPER-213-C（4色カラー電子ペーパー）× nRF9151-DK スマート交通時刻表デバイス

**[Open-EP PIXPAPER-213-C](https://github.com/open-ep/pixpaper-213-c)**（2.13インチ 4色電子ペーパー：黒・白・黄・赤 / 250×122 px）と **Nordic Semiconductor nRF9151-DK**（LTE-M / ハードウェアGNSS / Cortex-M33 / Zephyr RTOS）を組み合わせた、ポータブル型スマート公共交通時刻表＆路線図デバイスです。

現在地から名古屋市内の最寄り駅・停留所（地下鉄・名鉄・JR・名古屋SRT・市バス）を自動判定し、LTE-M NITZ / GNSS による日本標準時（JST）同期と連動して、直近発車カード・6時間フォーカス時刻表・4色ベクター路線図を表示します。

- **採用ディスプレイ**: [Open-EP PIXPAPER-213-C (GitHub)](https://github.com/open-ep/pixpaper-213-c) · [Open-EP 公式サイト](https://www.open-ep.org)

---

## 🎥 実機動作デモ

### クイックプレビュー（3倍速 GIF）

![Open-EP PIXPAPER-213-C 4色電子ペーパー 3倍速デモ](assets/demo_3x.gif)

### 等倍デモ動画（YouTube）

[![Open-EP PIXPAPER-213-C 4-Color E-Paper × nRF9151-DK Demo](https://img.youtube.com/vi/ppJJe_SWGp8/maxresdefault.jpg)](https://youtu.be/ppJJe_SWGp8)

▶ **YouTube で等倍動画を視聴**: https://youtu.be/ppJJe_SWGp8

- **`0:00`** — **SW1（直近発車カード）**: 5分以内の先発便を**赤強調**、次発バッジを**黄強調**で表示
- **`0:03`** — nRF9151-DK の **Button 2 (SW2)** を押下（更新中は `LED2`＋`LED4` 点灯）
- **`0:06`** — Open-EP PIXPAPER-213-C の 4色フルリフレッシュ動作（実時間 約 16 秒）
- **`0:22`** — **SW2（6時間フォーカス時刻表）**: 現在時刻の行を**黄ハイライト**、次の発車分を**赤字＋赤下線**で強調表示

---

## ✨ 主な特徴

- **Open-EP PIXPAPER-213-C 向け 2bpp 4色 Zephyr ドライバ（`src/epaper_213c.c`）**:
  - 4色パレット：`00`=黒 / `01`=白 / `10`=黄 / `11`=赤（`250 × 32 B = 8,000 B` フレームバッファ、列優先・水平ミラー）
  - ハードウェア仕様完全準拠：BUSY 極性反転（`HIGH`=Idle / `LOW`=Busy、35秒タイムアウト）、公式 17コマンド `INIT_SEQ`、更新後パーク（`RST=LOW, DC=LOW`）
  - 4色図形描画 ＋ オープンソース **DotGothic16（SIL OFL 1.1）** から生成した 550文字 16×16 日本語ビットマップフォント
- **完全非競合ピン設計（`boards/nrf9151dk_nrf9151_ns.overlay`）**:
  - `DC#` を `D2 (P0.02)` に配置し、**基板上の LED1〜4・Button1〜4 すべてと完全非競合**
- **セルラー IoT ＆ 測位機能**:
  - LTE-M NITZ（`%XTIME`）＋ GNSS 原子時計による JST 時刻同期（通信量 0 byte）
  - バックグラウンド GNSS 測位（屋内タイムアウト時は名古屋駅へ安全フォールバック）
  - ODPT 公開 GTFS-RT（`VehiclePositions`）を HTTPS/TLS で取得し、実バス位置を 4色路線図上にプロット
- **軽量フットプリント（`nrf9151dk/nrf9151/ns`）**:
  - 4色ベクター路線図により大容量ビットマップを撤廃：**FLASH 約 181 KB（17.8%）** / **RAM 約 99 KB（46.9%）**

---

## 🛠️ ハードウェア配線

> [!CAUTION]
> **PIXPAPER-213-C は 3.3V 専用です（5V 接続厳禁）。**  
> 配線前に nRF Connect for Desktop の **Board Configurator** で nRF9151-DK の `VDD_GPIO` を **3.3V** に設定してください。

| PIXPAPER-213-C 側 | 信号名 | nRF9151-DK 側 | 備考 |
|---|---|---|---|
| **3.3V** | 電源 | **VDD (3.3V)** | P5 コネクタ（**3.3V 専用・5V 厳禁**） |
| **GND** | グランド | **GND** | P5 コネクタ |
| **MOSI** | SPI DIN | **`D11` (`P0.11`)** | Bit-bang SPI Mode 0 |
| **SCK** | SPI CLK | **`D13` (`P0.13`)** | Bit-bang SPI Mode 0 |
| **CS#** | Chip Select | **`D10` (`P0.10`)** | Active Low |
| **DC#** | Data / Cmd | **`D2` (`P0.02`)** | `LED4` (`P0.05`) と完全非競合 |
| **RST#** | Reset | **`D6` (`P0.06`)** | Active Low |
| **BUSY** | Busy 出力 | **`D7` (`P0.07`)** | **Idle = HIGH / Busy = LOW** |

ピン定義は `boards/nrf9151dk_nrf9151_ns.overlay`（`zephyr,user` ノード）で管理し、`&spi3` を無効化しています。

---

## 📌 ボタン（SW）・LED の動作仕様

| 操作 | ピン | 表示画面 | 4色カラー表現 |
|---|---|---|---|
| **Button 1 (SW1)** | `P0.08` | **最寄り鉄道・地下鉄 直近発車カード** | 黒ヘッダー / **赤「先発」**（5分以内は時刻も赤）/ **黄「次発」**・`GPS:OK` バッジ |
| **Button 2 (SW2)** | `P0.09` | **最寄り駅 6時間フォーカス時刻表** | **現在時刻の行を黄ハイライト** / 次の発車分を**赤字＋赤下線**。押すたび4ページ切替（`NOW` → `05-10` → `11-16` → `18-23`） |
| **Button 3 (SW3)** | `P0.18` | **最寄り SRT 停留所 直近発車カード** | **赤ヘッダー**で鉄道モードと即識別 |
| **Button 4 (SW4)** | `P0.19` | **4色ベクター SRT 路線図** | 黄＋黒路線、最寄り停留所を**赤●＋赤文字**、ODPT GTFS-RT 実バスを**赤 `[BUS]` ピン**表示 |
| **SW3 + SW4 同時押し** | `P0.18`+`P0.19` | **SRT 運行情報・遅延モニタ** | 定時運行＝**黄バナー**、遅延発生時＝**赤バナー** |
| **SW1 + SW2 長押し (1.2秒)** | `P0.08`+`P0.09` | **名古屋駅 疑似測位モード** | 室内テスト用に名古屋駅（`35.1709, 136.8815`）で GPS Fix をシミュレート |

- **LED**: 画面更新中（約 15〜25 秒）は選択モードの LED ＋ **`LED4`** が点灯。待機中は GNSS Fix 済みで **`LED1`〜`LED4`** 全点灯。

---

## 💻 ビルド・実機書き込み

### 前提環境
- **Nordic nRF Connect SDK**（動作確認：`v3.2.4` / Zephyr `4.2.99`）
- **nRF Command Line Tools**（`nrfjprog`）または `west flash`

### 標準 `west` コマンド
```bash
west build -p always -b nrf9151dk/nrf9151/ns .
west flash
```

### ビルド補助スクリプト（Windows / 日本語パス環境向け）
```powershell
python scripts/build.py
nrfjprog --program build/merged.hex --sectorerase --reset --verify
```
※ `C:\ncs` 以外に SDK を配置している場合は環境変数 `NCS_ROOT` / `NCS_TOOLCHAIN_ROOT` を設定してください。

### 日本語フォントテーブル再生成（任意）
```bash
python scripts/generate_font.py --font path/to/DotGothic16-Regular.ttf
```

---

## 📁 リポジトリ構成

```text
.
├── LICENSE                         # Apache License 2.0
├── THIRD_PARTY_LICENSES.md         # Open-EP / DotGothic16 (SIL OFL 1.1) / ODPT / Zephyr ライセンス表記
├── README.md / README_jp.md        # 英語・日本語ドキュメント
├── CMakeLists.txt / Kconfig / prj.conf
├── assets/
│   └── demo_3x.gif                 # 3倍速 実機動作 GIF
├── boards/
│   ├── nrf9151dk_nrf9151_ns.conf
│   └── nrf9151dk_nrf9151_ns.overlay
├── cert/
│   └── odpt_root_ca.pem            # api-public.odpt.org 用 公開ルートCA証明書
├── scripts/
│   ├── build.py                    # ポータブル・ビルドスクリプト
│   └── generate_font.py            # オープンソース 16x16 日本語フォント生成スクリプト
└── src/
    ├── main.c
    ├── epaper_213c.c / .h          # Open-EP PIXPAPER-213-C 4色ドライバ
    ├── station_timetable.c / .h    # 250x122 4色UI＆ベクターSRT路線図
    ├── station_finder.c / .h       # 名古屋市 交通網データベース
    ├── odpt_service.c / .h         # ODPT GTFS-RT 実バス位置取得
    ├── gnss_service.c / .h         # ハードウェアGNSS測位スレッド
    ├── time_service.c / .h         # LTE-M NITZ / GNSS JST時刻サービス
    └── font_japanese.c / .h        # 16x16 日本語ビットマップ（DotGothic16, SIL OFL 1.1）
```

---

## 📄 ライセンス・クレジット

- ファームウェア本体：**Apache License 2.0**（[LICENSE](LICENSE)）
- ディスプレイドライバ参照元：**[Open-EP](https://github.com/open-ep/pixpaper-213-c)**（`open-ep/zephyr-user-space-examples`, Apache-2.0）
- 日本語ビットマップフォント：**DotGothic16**（SIL Open Font License 1.1）
- 公共交通オープンデータ：本アプリケーションが利用する公共交通データは、**公共交通オープンデータセンター（ODPT）** において提供されるものです。公共交通事業者により提供されたデータをもとにしていますが、必ずしも正確・完全なものとは限りません。本アプリケーションの表示内容について、公共交通事業者への直接の問合せは行わないでください。詳細は [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md) をご参照ください。
