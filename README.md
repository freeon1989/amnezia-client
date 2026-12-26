<div align="center">

# FreeonVPN — fork of AmneziaVPN by freeon1989

### _Тёмно-неоновый клиент AmneziaVPN с обходом РФ-трафика и галереей на 63 страны_
### _Dark-neon AmneziaVPN client with Russian-traffic bypass and a 63-country gallery_

[![Release](https://img.shields.io/github/v/release/freeon1989/amnezia-client?style=for-the-badge&color=8a2be2)](https://github.com/freeon1989/amnezia-client/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/freeon1989/amnezia-client/total?style=for-the-badge&color=ff8c00)](https://github.com/freeon1989/amnezia-client/releases)
[![License: GPL-3.0](https://img.shields.io/badge/license-GPL--3.0-blue?style=for-the-badge)](LICENSE)

</div>

## ⬇️ Скачать / Download (`v1.0.8`)

**FreeonVPN** ставится рядом с оригинальной **AmneziaVPN** без конфликтов: отдельная папка `C:\Program Files\FreeonVPN`, процессы `FreeonVPN.exe` / `FreeonVPN-service.exe`, на Linux `/opt/FreeonVPN` и `FreeonVPN.service`, на Android отдельный пакет `org.freeon.vpn`.
**FreeonVPN** installs side by side with the original **AmneziaVPN** without conflicts: separate folder `C:\Program Files\FreeonVPN`, processes `FreeonVPN.exe` / `FreeonVPN-service.exe`, on Linux `/opt/FreeonVPN` and `FreeonVPN.service`, on Android a separate package `org.freeon.vpn`.


| Платформа / Platform | Файл / File | SHA-256 |
|---|---|---|
| 🪟 **Windows** (установщик / installer) | [`FreeonVPN_5.1.1.11_windows_x64.exe`](https://github.com/freeon1989/amnezia-client/releases/download/v1.0.8/FreeonVPN_5.1.1.11_windows_x64.exe) | [`.sha256`](https://github.com/freeon1989/amnezia-client/releases/download/v1.0.8/FreeonVPN_5.1.1.11_windows_x64.exe.sha256) |
| 🪟 **Windows** (MSI) | [`FreeonVPN_5.1.1.11_windows_x64.msi`](https://github.com/freeon1989/amnezia-client/releases/download/v1.0.8/FreeonVPN_5.1.1.11_windows_x64.msi) | [`.sha256`](https://github.com/freeon1989/amnezia-client/releases/download/v1.0.8/FreeonVPN_5.1.1.11_windows_x64.msi.sha256) |
| 🤖 **Android** (`arm64-v8a`, APK) | [`FreeonVPN_arm64-v8a.apk`](https://github.com/freeon1989/amnezia-client/releases/download/v1.0.8/FreeonVPN_arm64-v8a.apk) | [`.sha256`](https://github.com/freeon1989/amnezia-client/releases/download/v1.0.8/FreeonVPN_arm64-v8a.apk.sha256) |
| 🐧 **Linux x64** (`.run`) | [`FreeonVPN_5.1.1.11_linux_x64.run`](https://github.com/freeon1989/amnezia-client/releases/download/v1.0.8/FreeonVPN_5.1.1.11_linux_x64.run) | [`.sha256`](https://github.com/freeon1989/amnezia-client/releases/download/v1.0.8/FreeonVPN_5.1.1.11_linux_x64.run.sha256) |

**v1.0.8.** В списке серверов снова видны названия. Исправлено подключение Amnezia Premium: команда ждёт готовности канала службы, на Windows у FreeonVPN свой канал отдельно от AmneziaVPN, порт из сохранённой конфигурации читается и когда он записан строкой. У выбранной страны Premium показывается пинг, если в сохранённой конфигурации есть адрес и порт. У остальных стран списка Premium адреса нет, поэтому пинг там не показывается.

**v1.0.7.** Исправлен чёрный главный экран из v1.0.6, девушки стран на главном экране крупнее. У выбранной страны Premium показывается пинг, если в сохранённой конфигурации есть адрес. У остальных стран списка Premium адреса нет, поэтому пинг там не показывается.

**v1.0.6.** Amnezia Premium показывает выбранную страну и флаг после обновления подписки. Проверка обновлений смотрит релизы FreeonVPN на GitHub. Установленный v1.0.5 эту проверку ещё не умеет, поэтому v1.0.6 нужно поставить вручную.

**v1.0.8.** Server names are visible again in the server list. Amnezia Premium connection is fixed: the command waits until the service channel is ready, on Windows FreeonVPN uses its own channel separate from AmneziaVPN, and the port in a saved configuration is read even when it is stored as text. The selected Premium country shows a ping when its saved configuration has a host and port. Other Premium countries in the list have no address, so they stay without a ping.

**v1.0.7.** The black home screen from v1.0.6 is fixed, and the country heroines on the home screen are larger. The selected Premium country shows a ping when its saved configuration has an address. Other Premium countries in the list have no address, so they stay without a ping.

**v1.0.6.** Amnezia Premium shows the selected country and flag after the subscription refresh. Update checks look at FreeonVPN releases on GitHub. Installed v1.0.5 cannot do that check yet, so v1.0.6 has to be installed manually.

📦 [Все релизы и контрольные суммы `.sha256` / All releases and checksums](https://github.com/freeon1989/amnezia-client/releases/latest)

## 📸 Скриншоты / Screenshots

<p align="center">
  <img src="docs/screenshots/00-overview.png" alt="AmneziaVPN fork v1.0.0 — обзор интерфейса / UI overview">
</p>

<table>
  <tr>
    <td align="center"><img src="docs/screenshots/01-home-germany.png" width="230"><br><sub>Главный экран: тема страны, героиня и бейдж<br>Home: country theme, heroine, badge</sub></td>
    <td align="center"><img src="docs/screenshots/02-gallery.png" width="230"><br><sub>«Галерея девушек» — 63 страны<br>Heroines gallery — 63 countries</sub></td>
    <td align="center"><img src="docs/screenshots/03-gallery-search.png" width="230"><br><sub>Поиск по стране или коду<br>Search by country or code</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="docs/screenshots/04-gallery-preview.png" width="230"><br><sub>Крупный предпросмотр и закрепление темы<br>Large preview and theme pinning</sub></td>
    <td align="center"><img src="docs/screenshots/05-ru-traffic-mode.png" width="230"><br><sub>Режим РФ-трафика: RU Bypass / Strict RU Block / Off<br>Russian-traffic mode</sub></td>
    <td align="center"><img src="docs/screenshots/06-theme-mode.png" width="230"><br><sub>Режим темы: с героинями / только фоны / классика<br>Theme mode</sub></td>
  </tr>
</table>

<sub>Скриншоты сняты в настоящей Linux-сборке `v1.0.0` (Qt, под Xvfb) с демонстрационным конфигом без реальных серверов, адресов и ключей. / Captured from the real Linux `v1.0.0` build with a throwaway demo config — no real servers, addresses or keys.</sub>

## ✨ О форке / About

**🇷🇺 Что особенного в этом форке**

- 🛡️ **Встроенный обход и строгая блокировка РФ-трафика**: `RU Bypass` (по умолчанию), `Strict RU Block` и `Off` — переключатель в *Настройки → Соединение → Russian traffic*.
- 🎨 **Тёмно-неоновый дизайн на 63 страны**: героини, фоны и флаги; страна определяется автоматически по серверу и по выходному IP VPN.
- 🖼️ **«Галерея девушек»** на 63 страны с поиском и закреплением темы, плюс 3 режима отображения в настройках: *с героинями* / *только фоны и флаги* / *классическая тема*.
- 🔀 **Установка рядом с оригинальной AmneziaVPN** без конфликтов: отдельные папки, процессы, службы и настройки, на Android — отдельный пакет `org.freeon.vpn`.
- 📊 **Интеграция с AmneziaMonitor и статистика устройств** (`v1.0.2`): экран «Монитор и устройства» — онлайн/офлайн, последний handshake, трафик RX/TX, протокол/IP, поиск и фильтры; живой пинг и CPU на главном экране, кнопка «Открыть AmneziaMonitor», по умолчанию `http://127.0.0.1:8765`.
- 👁️ **Монитор приложений и детектор проверок VPN** (`v1.0.3`): экран «Монитор приложений» показывает, какие программы идут через туннель, а какие в обходе. Российские приложения (Ozon, банки, маркетплейсы и отмеченные вручную) получают предупреждение, если через VPN обращаются к facebook, instagram, x, youtube, google, STUN/WebRTC или сервисам проверки IP. Кнопка «В полный обход VPN» сразу добавляет приложение в исключения split tunneling. На Windows список читает служба FreeonVPN-service, на Android — VpnService без root; на Linux и macOS экран остаётся и показывает уже обойдённые приложения.
- 📱 **Список приложений в мониторе на Android** (`v1.0.4`): на Android «Монитор приложений» показывает установленные приложения с поиском и иконками, и прямо из списка можно назначить маршрут: «В РФ · напрямую» или «Внешние · через VPN». Новый маршрут применяется при следующем подключении VPN. При обновлении список больше не дёргается и не уезжает наверх.
- 🪟 **Windows рядом с AmneziaVPN и быстрее список исключений** (`v1.0.5`): драйвер раздельного туннелирования больше не стартует вместе со службой, поэтому обход РФ подключается и при установленной оригинальной AmneziaVPN. Список исключений на Windows загружается быстрее.
- 🌍 **Страна Amnezia Premium и обновление через GitHub** (`v1.0.6`): после обновления подписки Premium показывает выбранную страну и флаг. Проверка обновлений берёт релизы FreeonVPN с GitHub.
- 🖥️ **Главный экран и более крупные девушки** (`v1.0.7`): исправлен чёрный главный экран v1.0.6, героини стран на главном экране крупнее.
- 🔌 **Названия серверов и подключение Premium** (`v1.0.8`): в списке серверов снова видны названия, подключение Amnezia Premium больше не зависает из-за неготового канала службы, общего канала с AmneziaVPN на Windows или порта, записанного строкой.
- 🔄 **Бесплатное ежедневное автообновление RU-подсетей** (`v1.0.2`): раз в 24 часа из ветки `ru-subnets-data` (8 703 диапазона RIPE + ipdeny), локальный кэш, откат на встроенный список, кнопка «Обновить сейчас».
- 🤖 **Автоматические сборки** для Windows, Android (`arm64-v8a`) и Linux; Android-APK подписан постоянным ключом.

**🇬🇧 What makes this fork special**

- 🛡️ **Built-in Russian-traffic bypass and strict block**: `RU Bypass` (default), `Strict RU Block` and `Off` — in *Settings → Connection → Russian traffic*.
- 🎨 **Dark-neon design for 63 countries**: heroines, backgrounds and flags; the country is detected automatically from the server and the VPN exit IP.
- 🖼️ **Heroines gallery** for all 63 countries with search and manual theme pinning, plus three display modes in settings: *heroines & country themes* / *backgrounds & flags only* / *classic theme*.
- 🔀 **Side-by-side install with the original AmneziaVPN** without conflicts: separate folders, processes, services and settings, and a separate Android package `org.freeon.vpn`.
- 📊 **AmneziaMonitor integration and device statistics** (`v1.0.2`): "Monitor & devices" screen — online/offline, last handshake, RX/TX traffic, protocol/IP, search and filters; live ping and CPU on the home screen, an "Open AmneziaMonitor" button, defaults to `http://127.0.0.1:8765`.
- 👁️ **App monitor and VPN-probe detector** (`v1.0.3`): the "App monitor" screen shows which apps use the tunnel and which bypass it. Russian apps (Ozon, banks, marketplaces, plus any app you mark) get a warning when they reach facebook, instagram, x, youtube, google, STUN/WebRTC or public IP checkers through the VPN. "Bypass VPN completely" adds the app to split-tunneling exclusions. Windows reads the connection table in FreeonVPN-service, Android does it in VpnService without root; on Linux and macOS the screen stays up and lists apps that are already bypassed.
- 📱 **Android app list in the app monitor** (`v1.0.4`): on Android, "App monitor" lists installed apps with search and icons, and you can assign a route from that list: "В РФ · напрямую" or "Внешние · через VPN". The new route applies on the next VPN connection. The list no longer jumps and scrolls back to the top when it refreshes.
- 🪟 **Windows side by side with AmneziaVPN and a faster exclusions list** (`v1.0.5`): the split-tunnel driver no longer starts with the service, so the Russian bypass can connect while the original AmneziaVPN is installed. The exclusions list on Windows loads faster.
- 🌍 **Amnezia Premium country and GitHub updates** (`v1.0.6`): after the subscription refresh, Premium shows the selected country and flag. Update checks read FreeonVPN releases from GitHub.
- 🖥️ **Home screen and larger heroines** (`v1.0.7`): the black home screen from v1.0.6 is fixed, and the country heroines on the home screen are larger.
- 🔌 **Server names and Premium connection** (`v1.0.8`): server names are visible again, and Amnezia Premium no longer stays on connecting because the service channel was not ready, because Windows shared a channel with AmneziaVPN, or because the port was stored as text.
- 🔄 **Free daily auto-update of RU subnets** (`v1.0.2`): every 24 hours from the `ru-subnets-data` branch (8,703 ranges from RIPE + ipdeny), local cache, fallback to the built-in list, "Update now" button.
- 🤖 **Automated builds** for Windows, Android (`arm64-v8a`) and Linux; the Android APK is signed with a persistent key.

---

> [!NOTE]
> Это форк [AmneziaVPN](https://github.com/amnezia-vpn/amnezia-client) (`amnezia-vpn/amnezia-client`), распространяется на условиях **GPL-3.0** — см. [LICENSE](LICENSE). Все права на оригинальный код принадлежат авторам AmneziaVPN; форк синхронизируется с upstream.
> This is a fork of [AmneziaVPN](https://github.com/amnezia-vpn/amnezia-client), licensed under **GPL-3.0** (see [LICENSE](LICENSE)). All rights to the original code belong to the AmneziaVPN authors.

---

# Upstream: AmneziaVPN


### _The best client for self-hosted VPN_


[![Build Status](https://github.com/amnezia-vpn/amnezia-client/actions/workflows/deploy.yml/badge.svg?branch=dev)](https://github.com/amnezia-vpn/amnezia-client/actions/workflows/deploy.yml?query=branch:dev)
[![Gitpod ready-to-code](https://img.shields.io/badge/Gitpod-ready--to--code-blue?logo=gitpod)](https://gitpod.io/#https://github.com/amnezia-vpn/amnezia-client)

### [English]([https://github.com/amnezia-vpn/amnezia-client/blob/dev/README_RU.md](https://github.com/amnezia-vpn/amnezia-client/tree/dev?tab=readme-ov-file#)) | [Русский](https://github.com/amnezia-vpn/amnezia-client/blob/dev/README_RU.md)


[Amnezia](https://amnezia.org?utm_source=github&utm_campaign=amnezia_website-readme-en) is an open-source VPN client, with a key feature that enables you to deploy your own VPN server on your server.

[![Image](https://github.com/amnezia-vpn/amnezia-client/blob/dev/metadata/img-readme/uipic4.png)](https://amnezia.org)

### [Website](https://amnezia.org?utm_source=github&utm_campaign=amnezia_website-readme-en) | [Alt website link](https://storage.googleapis.com/amnezia/amnezia.org?utm_source=github&utm_campaign=amnezia_website-readme-en-mirror) | [Documentation](https://docs.amnezia.org) | [Troubleshooting](https://docs.amnezia.org/troubleshooting)

> [!TIP]
> If the [Amnezia website](https://amnezia.org?utm_source=github&utm_campaign=amnezia_website-readme-en) is blocked in your region, you can use an [Alternative website link](https://storage.googleapis.com/amnezia/amnezia.org?utm_source=github&utm_campaign=amnezia_website-readme-en-mirror).

<a href="https://amnezia.org/en/downloads?utm_source=github&utm_campaign=amnezia_button-readme-en"><img src="https://github.com/amnezia-vpn/amnezia-client/blob/dev/metadata/img-readme/download-website.svg" width="150" style="max-width: 100%; margin-right: 10px"></a>
<a href="https://storage.googleapis.com/amnezia/amnezia.org?m-path=/en/downloads&utm_source=github&utm_campaign=amnezia_button-readme-en-mirrow"><img src="https://github.com/amnezia-vpn/amnezia-client/blob/dev/metadata/img-readme/download-alt.svg" width="150" style="max-width: 100%;"></a>

[All releases](https://github.com/amnezia-vpn/amnezia-client/releases)

<br/>

<a href="https://www.testiny.io"><img src="https://github.com/amnezia-vpn/amnezia-client/blob/dev/metadata/img-readme/testiny.png" height="28px"></a>

## Features

- Very easy to use - enter your IP address, SSH login, password and Amnezia will automatically install VPN docker containers to your server and connect to the VPN.
- Classic VPN-protocols: OpenVPN, WireGuard and IKEv2 protocols.
- Protocols with traffic Masking (Obfuscation): OpenVPN over [Cloak](https://github.com/cbeuw/Cloak) plugin, Shadowsocks (OpenVPN over Shadowsocks), [AmneziaWG](https://docs.amnezia.org/documentation/amnezia-wg/) and XRay.
- Split tunneling support - add any sites to the client to enable VPN only for them or add Apps (only for Android and Desktop).
- Windows, MacOS, Linux, Android, iOS releases.
- Support for AmneziaWG protocol configuration on [Keenetic beta firmware](https://docs.keenetic.com/ua/air/kn-1611/en/6319-latest-development-release.html#UUID-186c4108-5afd-c10b-f38a-cdff6c17fab3_section-idm33192196168192-improved).

## Links

- [https://amnezia.org](https://amnezia.org/?utm_source=github&utm_campaign=amnezia_website-read) - Project website | [Alternative link (mirror)](https://storage.googleapis.com/amnezia/amnezia.org?utm_source=github&utm_campaign=amnezia_website-read)
- [https://docs.amnezia.org](https://docs.amnezia.org/?utm_source=github&utm_campaign=amnezia_website-read) - Documentation | [Alternative link (mirror)](https://storage.googleapis.com/amnezia/docs?utm_source=github&utm_campaign=amnezia_website-read)
- [https://www.reddit.com/r/AmneziaVPN](https://www.reddit.com/r/AmneziaVPN) - Reddit  
- [https://telegram.me/amnezia_vpn_en](https://telegram.me/amnezia_vpn_en) - Telegram support channel (English) 
- [https://telegram.me/amnezia_vpn_ir](https://telegram.me/amnezia_vpn_ir) - Telegram support channel (Farsi) 
- [https://telegram.me/amnezia_vpn_mm](https://telegram.me/amnezia_vpn_mm) - Telegram support channel (Myanmar)  
- [https://telegram.me/amnezia_vpn](https://telegram.me/amnezia_vpn) - Telegram support channel (Russian)
- [Get Premium for 6 or 12 months](https://storage.googleapis.com/amnezia/pay?utm_source=github&utm_campaign=ampay-read)

## Tech

AmneziaVPN uses several open-source projects to work:

- [OpenSSL](https://www.openssl.org/)
- [OpenVPN](https://openvpn.net/)
- [Qt](https://www.qt.io/)
- [LibSsh](https://libssh.org)
- [WireGuard](https://www.wireguard.com/)
- [Xray-core](https://xtls.github.io/en/)
- [Conan](https://conan.io/)
- and more...

## Help us with translations

Download the most actual translation files.

Go to ["Actions" tab](https://github.com/amnezia-vpn/amnezia-client/actions?query=is%3Asuccess+branch%3Adev), click on the first line.
Then scroll down to the "Artifacts" section and download "AmneziaVPN_translations".

Unzip this file.
Each *.ts file contains strings for one corresponding language.

Translate or correct some strings in one or multiple *.ts files and commit them back to this repository into the ``client/translations`` folder.
You can do it via a web-interface or any other method you're familiar with.

## Checking out the source code

Make sure to pull all submodules after checking out the repo.

```bash
git submodule update --init --recursive
```

## Hacking guide

Want to contribute? Welcome!

### Build requirements

* [`CMake`](https://cmake.org/download/)
* Compiler and underlying build system, depending on the target:
  - [Linux] Any of `make` and `gcc`
  - [Apple] [`Xcode`](https://developer.apple.com/xcode/) or [`Xcode command line tools`](https://developer.apple.com/xcode/)
  - [Windows] [`Visual Studio 2022`](https://aka.ms/vs/17/release/vs_community.exe) or [`VS 2022 Build Tools`](https://aka.ms/vs/17/release/vs_buildtools.exe)
  - [Android] [`Android SDK`](#installing-android-sdk) and [`Ninja`](https://ninja-build.org/)
* [`Qt 6.10+`](https://www.qt.io/download-open-source) with the following modules:
  - Core module for targeting platform (Desktop/Android/iOS)
  - Qt 5 Compatibility module
  - Qt Remote Objects
* [`Conan`](https://conan.io/downloads) package manager
  - On MacOS is enough just to use `homebrew` or install it in `.venv` in project root
  - Other systems must have it in `PATH`
* (Optional) Installer dependencies:
  - [Windows/Linux] [`Qt Installer Framework`](https://www.qt.io/download-open-source)
  - [Windows] [`WIX toolset`](https://github.com/wixtoolset/wix/releases)

### Building the project using scripts

* Run scripts located in `deploy` directory
* Basically, if dependencies are located in default installation paths, the scripts will find them automatically.
* If they differ, specify them using the following variables:
  - `QT_INSTALL_DIR` - Qt root installation folder
  - `QT_ROOT_PATH`   - Qt framework root directory
  - `QIF_ROOT_PATH`  - Qt Installer Framework root path
  - `ANDROID_HOME`   - Path to Android SDK root folder
  - and others. Check scripts for more

Unix-like:
```bash
# Build executables for the host platform
deploy/build.sh

# Or just
deploy/build.sh

# Build executables and installers for the host platform
deploy/build.sh --installer all

# Build Android APK and AAB
deploy/build.sh -t android --aab

# Call for help
deploy/build.sh -h
```

Windows:
```batch
:: Build executables for Windows
deploy/build.bat

:: Build executables with IFW installer for Windows
deploy/build.bat --installer ifw

:: Build executables with IFW and WIX installer for Windows
deploy/build.bat --installer ifw --installer wix

:: Or just
deploy/build.bat --installer all
```

### Developing the project in IDEs

* Basically, you can use any IDE that handles CMake and Qt kits properly to run configure and build steps, and to navigate through the code nicely. For example:
  - `Qt Creator`
  - `Visual Studio Code` with `Qt Extension Pack`
  - and so on

* To use `Xcode`, you have to configure project first by using `cmake`. The easiest way to do it is to use `Qt Creator` for configuration. Then open `AmneziaVPN.xcodeproj` file from the build folder by using `Xcode`. Note that none of the files changed are saved - the files actually getting changed in build directory. Copy them manually if necessary

* `Android studio` could be used in the same way - just configure the project by using `cmake` manually or by using `Qt Creator`. Open `<build-dir>/client/android-build` in `Android studio` then. Do not forget to copy the changes - everything you do is saved under the build directory actually.

### Installing Android SDK

* Android SDK could be installed using the following methods:
  - Using `Qt Creator`. Use `Preferences`->`SDKs`
  - Using `Android studio`. By default it installs necessary `SDKs` automatically during the installation
  - Manually by using `sdk-manager`. Check [this](https://developer.android.com/tools) page for details

## License

This project is licensed under the GNU General Public License v3.0 (see LICENSE) and also includes third-party components distributed under their own terms (see THIRD_PARTY_LICENSES.md).

## Donate

Patreon: [https://www.patreon.com/amneziavpn](https://www.patreon.com/amneziavpn)

Bitcoin: bc1qmhtgcf9637rl3kqyy22r2a8wa8laka4t9rx2mf <br>
USDT BEP20: 0x6abD576765a826f87D1D95183438f9408C901bE4 <br>
USDT TRC20: TELAitazF1MZGmiNjTcnxDjEiH5oe7LC9d <br>
XMR: 48spms39jt1L2L5vyw2RQW6CXD6odUd4jFu19GZcDyKKQV9U88wsJVjSbL4CfRys37jVMdoaWVPSvezCQPhHXUW5UKLqUp3 <br> 
TON: UQDpU1CyKRmg7L8mNScKk9FRc2SlESuI7N-Hby4nX-CcVmns
## Acknowledgments

This project is tested with BrowserStack.
We express our gratitude to [BrowserStack](https://www.browserstack.com) for supporting our project.
