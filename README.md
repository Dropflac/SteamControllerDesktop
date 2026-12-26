<p align="center">
  <img src="src/icon.svg" width="82" height="82" alt="">
</p>
<h1 align="center">Steam Controller Desktop</h1>
<p align="center"><b>English</b>　·　<a href="README.ru.md"><b>Русский</b></a></p>
<p align="center">Control Windows from the couch with your 2026 Steam Controller.<br>
Point with one thumb, scroll with the other, and press <kbd>X</kbd> to type.</p>
<p align="center"><b><a href="https://github.com/Dropflac/SteamControllerDesktop/releases/download/v0.3.0/SteamControllerDesktop-0.3.0-Setup.exe">↓ Download installer</a></b>　·　<a href="https://github.com/Dropflac/SteamControllerDesktop/releases/download/v0.3.0/SteamControllerDesktop-0.3.0-win64.zip">Portable ZIP</a>　·　<a href="https://github.com/Dropflac/SteamControllerDesktop/releases/tag/v0.3.0">Release notes &amp; SHA-256</a></p>

**Windows 11 x64** · **Steam Controller (2026)** · **Puck receiver** · **MIT**

## Your first minute

1. **Install.** Run [Setup](https://github.com/Dropflac/SteamControllerDesktop/releases/download/v0.3.0/SteamControllerDesktop-0.3.0-Setup.exe) for your Windows account. Leave both startup and launch enabled to keep the app in the system tray. Prefer the [ZIP](https://github.com/Dropflac/SteamControllerDesktop/releases/download/v0.3.0/SteamControllerDesktop-0.3.0-win64.zip)? Extract it to a permanent folder and run `SteamControllerDesktop.exe`.
2. **Connect.** Plug in Puck and turn on the paired controller. Click the arrow icon near the clock to see the connection and battery level. A dash means the app is waiting for a fresh reading.
3. **Take control.** Choose **Steam → Exit**. Move your thumb on the right trackpad and press <kbd>RT</kbd> to click. Desktop controls need no extra driver.

> [!TIP]
> Starting Steam hands control back to Steam Input and disconnects the virtual Xbox. Connection and battery updates can still appear. Fully exiting Steam brings back mouse mode.

The installer offers English and Russian. The app itself uses Russian labels, translated below. Both downloads include an [English guide](README_EN.txt) and a [Russian guide](README_RU.txt). The Windows binaries are unsigned. Download them from [Releases](https://github.com/Dropflac/SteamControllerDesktop/releases) and compare the SHA-256 checksums before running them.

## Mouse and trackpads

| Control | On the desktop |
|:--|:--|
| Right trackpad or right stick | Move the pointer |
| <kbd>RT</kbd> · <kbd>A</kbd> · press right pad | Left-click |
| <kbd>LT</kbd> · <kbd>B</kbd> | Right-click |
| Hold <kbd>RT</kbd> and move | Drag |
| Slide up or down on the left pad | Scroll. Flick to coast, touch again to stop |
| Press left pad | Middle-click |
| <kbd>LB</kbd> · <kbd>RB</kbd> | Back · Forward |
| <kbd>X</kbd> | Open the on-screen keyboard |

**For a precise click**, aim, lift your thumb and tap <kbd>RT</kbd>. This keeps the pointer steady as you click.

### Try a slower pointer and phone-style scrolling

A new profile starts with both speeds at 100% and inertia on both pads. Click the tray icon and open **Настройки** (Settings) to try this profile.

| Setting | Suggested value |
|:--|:--|
| Скорость курсора · Pointer speed | **40%** |
| Скорость прокрутки · Scroll speed | **100%** |
| Обратная прокрутка · Reverse scrolling | **On** — swipe up to see the next part of the page |
| Трекпады → Правый трекпад как в SteamlessController | **On** — the pointer stops as soon as you lift your thumb |

The last option includes its own click feedback. Turn it off to adjust right-pad inertia and click strength separately. Each pad has its own haptics switch when using Puck. You only need this app.

## Type with the D-pad

Click a text field, release the buttons and press <kbd>X</kbd>. The keyboard opens in English with **G** selected. Switching windows closes it.

| Control | With the keyboard open |
|:--|:--|
| D-pad · <kbd>A</kbd> | Move the highlight · type the selected key |
| <kbd>X</kbd> · <kbd>Y</kbd> | Backspace · Space |
| <kbd>RT</kbd> · <kbd>B</kbd> | Enter · close the panel |
| <kbd>RB</kbd> | Switch English / Russian |
| <kbd>LT</kbd> · <kbd>LB</kbd> | Shift for one character · toggle Caps Lock |

Try this in an empty Notepad window. Press **X → RB → A → RT → A → B** once each. You should get the Cyrillic letter **п** on two separate lines. Enter may send a message in a chat.

## Optional Xbox 360 mode

Mouse and keyboard work without ViGEmBus. Xbox mode needs the separate [ViGEmBus driver](https://github.com/nefarius/ViGEmBus/releases/tag/v1.22.0). The [driver project has ended](https://docs.nefarius.at/projects/ViGEm/End-of-Life/). This app never installs or updates it.

1. With Steam closed, choose **Xbox 360** or hold only the two upper rear buttons <kbd>L4</kbd> + <kbd>R4</kbd> for **1.2 seconds**, then release both.
2. Press <kbd>Win</kbd> + <kbd>R</kbd>, run `joy.cpl` and check the Xbox controller in **Properties**. Start your XInput game.
3. Hold <kbd>R5</kbd> for temporary mouse access. Release R5 and all buttons and triggers to resume play. To disconnect the virtual pad, choose **Мышь** (Mouse) or repeat the L4 + R4 shortcut.

**Tested** with one controller through Puck on Windows 11 x64, including Windows mouse events, English and Russian text, Enter and Windows XInput. A game outside Steam, USB-C, Bluetooth and Nereid remain unverified. Game rumble and gyro input are unavailable. This project targets the 2026 model. It is independent of Valve.

## Help

<details>
<summary><b>The receiver is visible but the pointer does not move</b></summary>

- **Puck найден** means the receiver is present. Check controller power and pairing. Right-click the tray icon and choose **Диагностика → Найти контроллер заново** (Diagnostics → Rescan).
- **Управление у Steam** means Steam still controls the device. Exit from the Steam tray menu. Close other remappers if clicks repeat.
- **Включить** resumes a paused session. Secure dialogs and elevated windows can block simulated input.

</details>

<details>
<summary><b>Battery, startup, updates and removal</b></summary>

Hover over the tray icon to check battery charge. In **Настройки** (Settings), use **Уведомления о подключении и отключении** for connection alerts and **Запускать при входе в Windows** for startup. The installer selects startup by default. The portable ZIP leaves it up to you.

Closing the window hides it. Choose **Выход** (Exit) before updating or uninstalling. Use Windows Settings → Apps to remove the installed version. For ZIP installs, disable startup, exit and delete the extracted folder. Preferences remain under `HKCU\Software\PuckMouse`. ViGEmBus is managed separately.

</details>

<details>
<summary><b>Check a download</b></summary>

In PowerShell, from the download folder, run the following for the installer. Compare the full result with [SHA256SUMS.txt](https://github.com/Dropflac/SteamControllerDesktop/releases/download/v0.3.0/SHA256SUMS.txt). For the ZIP, substitute its filename.

~~~powershell
(Get-FileHash .\SteamControllerDesktop-0.3.0-Setup.exe -Algorithm SHA256).Hash
~~~

</details>

## Build from source

On Windows, put Zig 0.14.1 on PATH. The following commands build the app and run the offline tests.

~~~powershell
.\build.cmd
.\tests\run-windows.ps1
~~~

The main binary is `build\SteamControllerDesktop.exe`. To build Setup, compile `setup.iss` in Inno Setup 6.7.4 after the build. [Build notes](src/BUILD.txt) · [Hardware checklist](docs/DESKTOP_TESTS.md)

## License and credits

[MIT](LICENSE) · The direct right-pad profile is based on [SteamlessController v1.25](https://github.com/ddeverill/SteamlessController/tree/v1.25) by Dylan Deverill ([license](src/SteamlessController-LICENSE.txt)). Includes [ViGEmClient SDK headers](src/vendor/ViGEm/LICENSE.txt).
