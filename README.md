<div align="center">

# GTA Donation HUD for OBS Studio

**Native OBS Studio plugin (Windows x64) that displays incoming donations in GTA V / GTA Online money-pickup style.**

[![Download Release](https://img.shields.io/badge/Download-v1.0.0%20(Windows%20x64)-22C55E?style=for-the-badge&logo=github)](https://github.com/4tropic/obs-gta-donation-hud/releases/latest)
[![Platform](https://img.shields.io/badge/Platform-Windows%20x64-0078D6?style=for-the-badge&logo=windows)](https://github.com/4tropic/obs-gta-donation-hud/releases)
[![OBS Studio](https://img.shields.io/badge/OBS%20Studio-28%2B%20%2F%2033-302E31?style=for-the-badge&logo=obsstudio)](https://obsproject.com/)
[![Language](https://img.shields.io/badge/C%2B%2B-17-00599C?style=for-the-badge&logo=cplusplus)](https://isocpp.org/)
[![License: MIT](https://img.shields.io/badge/License-MIT-F59E0B?style=for-the-badge)](LICENSE)

[Русский](#-русский) • [English](#-english)

</div>

### Preview / Как это выглядит

| Без общего баланса / Without stream balance | С общим балансом / With stream balance |
| :---: | :---: |
| ![Without balance](docs/preview-without-balance.png) | ![With balance](docs/preview-with-balance.png) |

---

## 🇷🇺 Русский

Нативный C++ плагин (`.dll`) для **OBS Studio**, который добавляет отдельный источник **`GTA Donation HUD`** прямо в меню **«Источники → +»**.  
При получении доната в **DonationAlerts** или **DonateX** на экране появляется плашка в стиле подбора денег из GTA (`+100 RUB` + круглая иконка кошелька с таймер-кольцом), опциональный накопительный баланс за стрим и звук начисления.

Работает **из коробки** — без Python, локальных серверов, браузерных виджетов и лишних зависимостей.

### Возможности
* **Нативный источник OBS (`460 × 130`, 2x HiDPI рендер):** легко перетаскивается мышкой в любой угол сцены.
* **DonationAlerts + DonateX:** встроенные клиенты на системном `WinHTTP` (Socket.IO и SignalR).
* **Оформление в стиле GTA:** чёткий белый текст с чёрной обводкой (`Pricedown` / `Impact`), зелёная иконка кошелька, анимированное кольцо таймера и плавный выезд.
* **Настройки прямо в OBS:** длительность показа, масштаб HUD, звук начисления, переключатель общего баланса за стрим, кнопка тестового доната и сброса баланса.

### Установка (готовая сборка)
1. Скачайте архив `gta-donation-hud-windows-x64.zip` из раздела **Releases** (или соберите локально).
2. Закройте **OBS Studio** и распакуйте архив.
3. Запустите **`install_plugin.bat`** (или вручную скопируйте папку `gta-donation-hud` в `C:\ProgramData\obs-studio\plugins\`, чтобы получился путь `C:\ProgramData\obs-studio\plugins\gta-donation-hud\bin\64bit\gta-donation-hud.dll`).
4. Откройте OBS Studio → **Источники → `+`** → выберите **`GTA Donation HUD`**.

### Настройка токенов
Откройте **Свойства** источника `GTA Donation HUD`:
* **DonationAlerts:** вставьте секретный токен из *Основные настройки* или целиком ссылку на виджет оповещений (токен извлечётся автоматически).
* **DonateX:** вставьте внешний API-токен из личного кабинета DonateX (**Настройки → API**).
* Нажмите **«Тестовый донат (+100 RUB)»**, чтобы сразу проверить отображение и звук.

### Сборка из исходников
#### Вариант 1: через `build.ps1` и Zig (без Visual Studio)
Установите [Zig 0.13.0](https://ziglang.org/download/) (в `PATH` или в `_deps\zig\zig.exe`) и выполните:
```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
```
Собранный плагин появится в `dist\gta-donation-hud.dll`.

#### Вариант 2: через CMake
```powershell
cmake -B build -DOBS_IMPORT_LIB=path\to\obs.lib
cmake --build build --config Release
```

---

## 🇬🇧 English

A native C++ plugin (`.dll`) for **OBS Studio** (Windows x64) that adds a dedicated **`GTA Donation HUD`** source right inside **Sources → `+`**.  
Whenever a donation arrives from **DonationAlerts** or **DonateX**, it renders a GTA-style cash pickup HUD (`+100 RUB` + circular green wallet badge with countdown ring), an optional stream balance counter, and a synthesized cash chime.

Works **out of the box** — no Python runtime, no local web server, and no external DLL dependencies.

### Features
* **Native OBS Source (`460 × 130`, 2x HiDPI supersampling):** compact bounding box you can drag anywhere on your canvas.
* **DonationAlerts & DonateX:** built-in `WinHTTP` real-time clients (Socket.IO + SignalR).
* **GTA-Style Visuals:** crisp outlined typography (`Pricedown` / `Impact`), circular dark badge with green wallet icon, animated countdown ring, and smooth slide-in/fade-out.
* **Native OBS Properties UI:** configure tokens, duration, HUD scale, cash sound, stream balance toggle, test donation button, and balance reset right inside OBS.

### Installation (Pre-built Release)
1. Download `gta-donation-hud-windows-x64.zip` from **Releases**.
2. Close **OBS Studio** and extract the archive.
3. Run **`install_plugin.bat`** (or manually copy the `gta-donation-hud` folder into `C:\ProgramData\obs-studio\plugins\` so the DLL is at `C:\ProgramData\obs-studio\plugins\gta-donation-hud\bin\64bit\gta-donation-hud.dll`).
4. Launch OBS Studio → **Sources → `+`** → select **`GTA Donation HUD`**.

### Configuration
Open the **Properties** dialog of your `GTA Donation HUD` source:
* **DonationAlerts:** paste your secret token from *General Settings* or the full alert widget URL (the token is extracted automatically).
* **DonateX:** paste your external API token from your DonateX dashboard (**Settings → API**).
* Click **Test Donation (+100 RUB)** to preview the animation and sound immediately.

### Building from Source
#### Option 1: `build.ps1` with Zig (no Visual Studio required)
Install [Zig 0.13.0](https://ziglang.org/download/) (in `PATH` or `_deps\zig\zig.exe`) and run:
```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
```
Output binary: `dist\gta-donation-hud.dll`.

#### Option 2: CMake
```powershell
cmake -B build -DOBS_IMPORT_LIB=path\to\obs.lib
cmake --build build --config Release
```

### Project Structure
```text
├── src/
│   ├── plugin.cpp         # OBS source registration, properties UI, tick & render
│   ├── hud_renderer.cpp   # 2x HiDPI GDI+ renderer & PCM cash chime synthesizer
│   ├── net_clients.cpp    # WinHTTP DonationAlerts (Socket.IO) & DonateX (SignalR) clients
│   ├── obs_api.h          # Minimal libobs ABI declarations
│   └── obs.def            # obs.dll import definitions
├── .github/workflows/     # GitHub Actions Windows x64 build & release workflow
├── build.ps1              # One-command Zig build script
├── CMakeLists.txt         # Standard CMake build file
├── install_plugin.bat     # 1-click installer for Windows OBS Studio
└── LICENSE                # MIT License
```

## License
[MIT](LICENSE)
