<p align="center">
  <img src="src/icon.svg" width="72" alt="">
</p>
<h1 align="center">Steam Controller Desktop</h1>
<p align="center">
  <b>English</b>　·　<a href="README.ru.md">Русский</a><br><br>
  <b>Use your Steam Controller on Windows with Steam closed.</b><br>
  Point with your right thumb, scroll with your left and press <kbd>X</kbd> to type.<br>
  Mouse and keyboard work without an extra driver.
</p>
<p align="center">
  <a href="https://github.com/Dropflac/SteamControllerDesktop/releases/download/v0.4.0/SteamControllerDesktop-0.4.0-Setup.exe"><kbd>　↓　<b>Download installer</b>　</kbd></a>　
  <a href="https://github.com/Dropflac/SteamControllerDesktop/releases/download/v0.4.0/SteamControllerDesktop-0.4.0-win64.zip"><kbd>　↓　<b>Portable ZIP</b>　</kbd></a>
</p>
<p align="center">
  <b>Windows 11 x64</b> · Steam Controller (2026) · Puck receiver<br>
  <a href="https://github.com/Dropflac/SteamControllerDesktop/releases/tag/v0.4.0">Release 0.4.0</a> · <a href="https://github.com/Dropflac/SteamControllerDesktop/releases/download/v0.4.0/SHA256SUMS.txt">SHA-256</a> · <a href="LICENSE">MIT</a>
</p>

<p align="center">
  <a href="docs/screenshots/keyboard-en.png">See the keyboard</a> · <a href="docs/screenshots/quick-en.png">Explore the quick menu</a> · <a href="https://github.com/Dropflac/SteamControllerDesktop/issues/new?template=trackpads-en.md">Share trackpad feedback</a>
</p>

## Get started

<table>
<tr>
<td width="56%" align="center" valign="middle">
  <a href="docs/screenshots/main-en.png"><img src="docs/screenshots/main-en.png" width="492" alt="Main window with battery level, connection status and Mouse and Xbox 360 modes"></a>
</td>
<td valign="middle">
  <p><b>1　Install</b><br>Run Setup for your Windows account. Start at sign-in is selected by default. For the ZIP, extract the folder and run <code>SteamControllerDesktop.exe</code>.</p>
  <p><b>2　Connect</b><br>Plug in Puck and turn on the paired controller. Click the tray icon by the clock to see the battery level and connection status.</p>
  <p><b>3　Try the mouse</b><br>Choose <b>Steam → Exit</b>. Move the pointer with the right trackpad and click with <kbd>RT</kbd>. Mouse and keyboard need no extra driver.</p>
</td>
</tr>
</table>

> [!IMPORTANT]
> **While Steam is running, Steam Input controls the pointer and scrolling.** The app disconnects its virtual Xbox and can still show battery and connection updates. Exit Steam completely to return to mouse mode and use your trackpad settings.

**Try it on this page.** Flick the left pad to scroll, then touch it to stop. Move the pointer over a link with the right pad and press <kbd>RT</kbd>. [How did that feel?](https://github.com/Dropflac/SteamControllerDesktop/issues/new?template=trackpads-en.md)

**New in 0.4.0** · Hold <kbd>L5</kbd> to open the quick menu. See battery level at a glance in the system tray. The app checks GitHub for updates daily. You can turn this off in Settings.

The app opens in Russian if your Windows display language is Russian. Otherwise, it opens in English. Offline guides are available in [English](README_EN.txt) and [Russian](README_RU.txt).

<details>
<summary><b>Choose a different language for one session</b></summary>

Right-click the tray icon and choose **Exit**. In the app folder, run one of these commands in PowerShell. The next normal launch follows Windows again.

~~~powershell
.\SteamControllerDesktop.exe --lang=en
.\SteamControllerDesktop.exe --lang=ru
~~~

</details>

## Mouse and trackpads

<table>
<tr>
<td width="56%" align="center" valign="middle">
  <a href="docs/screenshots/settings-en.png"><img src="docs/screenshots/settings-en.png" width="492" alt="Settings with button mappings, speed controls, reverse scrolling, alerts and startup"></a>
</td>
<td valign="middle">
  <p><b>Point and click</b><br>Move with the right pad or right stick. Tap <kbd>RT</kbd>, <kbd>A</kbd> or press the right pad to left-click. Hold <kbd>RT</kbd> to drag. Use <kbd>LT</kbd> or <kbd>B</kbd> for a right-click.</p>
  <p><b>Browse</b><br>Flick the left pad to scroll and touch it again to stop. Press it to middle-click. Use <kbd>LB</kbd> and <kbd>RB</kbd> to go back and forward.</p>
  <p><b>Try a slower pointer</b><br>In <b>Settings</b>, set these values for precise aiming and phone-style scrolling.</p>
  <ul>
    <li>Pointer speed · <b>40%</b></li>
    <li>Scroll speed · <b>100%</b></li>
    <li>Reverse scrolling · <b>On</b></li>
  </ul>
  <p>Swipe up to see the next part of the page. For a steady click, lift your thumb and tap <kbd>RT</kbd>.</p>
</td>
</tr>
</table>

A new profile starts with both speeds at 100% and inertia on both pads. For an immediate stop when you lift your thumb, turn on **Settings → Trackpads → SteamlessController-style right trackpad**. This mode has its own click feedback. Turn it off to adjust right-pad inertia and click strength separately. With Puck, you can toggle haptics for each pad independently.

## Quick menu · 0.4.0

In mouse mode, hold the lower left rear button **L5** by itself for about a second, then release it. Navigate with the left stick or D-pad. Press **A** to select or **B** to close.

<a href="docs/screenshots/quick-en.png"><img src="docs/screenshots/quick-en.png" width="620" alt="Quick menu with the keyboard selected, volume buttons, media playback and desktop controls"></a>

Hold **A** on either volume button to keep adjusting the sound. Screen snip closes the menu before opening the Windows capture tool. To put the computer to sleep, press **Y**, release all buttons, then hold **A** for 1.5 seconds. Press **B** to cancel.

## Type with the D-pad

Click a text field, release the buttons and press <kbd>X</kbd>. The keyboard always opens in English with **G** selected, regardless of the app language. Switching windows closes the panel.

[![On-screen keyboard with one selection and a guide to the controller buttons](docs/screenshots/keyboard-en.png)](docs/screenshots/keyboard-en.png)

| Control | Action | Control | Action |
|:--|:--|:--|:--|
| D-pad | Select a key | <kbd>A</kbd> | Type |
| <kbd>X</kbd> | Backspace | <kbd>Y</kbd> | Space |
| <kbd>RT</kbd> | Enter | <kbd>B</kbd> | Close |
| <kbd>LT</kbd> | Shift for one character | <kbd>LB</kbd> | Toggle Caps Lock |
| <kbd>RB</kbd> | Switch English / Russian | **Paste** | Insert clipboard text |

**Try it in Notepad.** In a blank window, press **X → RB → A → RT → A → B** once each. You should see the Cyrillic letter **п** on two separate lines. Enter may send a message in a chat.

## Optional Xbox 360 mode

Xbox mode needs the separate [ViGEmBus driver](https://github.com/nefarius/ViGEmBus/releases/tag/v1.22.0). The [driver project has ended](https://docs.nefarius.at/projects/ViGEm/End-of-Life/). Steam Controller Desktop never installs or updates it.

1. With Steam closed, choose **Xbox 360** or hold only the two upper rear buttons <kbd>L4</kbd> + <kbd>R4</kbd> for **1.2 seconds**. Release both.
2. Press <kbd>Win</kbd> + <kbd>R</kbd>, run `joy.cpl` and check the Xbox controller in **Properties**. Start your XInput game.
3. Hold <kbd>R5</kbd> for temporary mouse access. Release R5 and all buttons and triggers to resume play. To disconnect the virtual pad, choose **Mouse** or repeat the L4 + R4 shortcut.

**Compatibility** · One active controller. Windows mouse events, English and Russian text, Enter and Windows XInput have been tested through Puck. A game outside Steam, USB-C, Bluetooth and Nereid remain unverified. Game rumble and gyro input are unavailable.

## Help and development

<details>
<summary><b>The receiver is visible but the pointer does not move</b></summary>

- **Puck detected** means the receiver is present. Check controller power and pairing. Right-click the tray icon and choose **Diagnostics → Scan for controller**.
- **Steam is in control** means Steam is still running. Exit from the Steam tray menu. Close other remappers if clicks repeat.
- Choose **Resume** after a pause. Secure dialogs and elevated windows can block simulated input.

</details>

<details>
<summary><b>Battery, startup, updates and removal</b></summary>

In 0.4.0 the tray icon shows the battery level and a lightning bolt while charging. Hover for the exact percentage. A dash means the app is waiting for a fresh reading. **Settings** controls startup and alerts for connection changes, Steam handoffs and low battery at 20%, 10% and 5%.

Use **Settings → Updates** to check manually or disable daily checks. The app requests only the headers of the latest GitHub release page. After a network failure it retries in an hour. You choose the download and install it yourself.

Closing the window hides it. Choose **Exit** before updating or uninstalling. Use Windows Settings → Apps to remove the installed version. For ZIP installs, disable startup, exit and delete the extracted folder. Preferences remain under `HKCU\Software\PuckMouse`. ViGEmBus is managed separately.

</details>

<details>
<summary><b>Verify a download</b></summary>

The Windows binaries are unsigned. Download them from [Releases](https://github.com/Dropflac/SteamControllerDesktop/releases/tag/v0.4.0). Open PowerShell in your download folder and compare the full result with [SHA256SUMS.txt](https://github.com/Dropflac/SteamControllerDesktop/releases/download/v0.4.0/SHA256SUMS.txt). For the ZIP, substitute its filename.

~~~powershell
(Get-FileHash .\SteamControllerDesktop-0.4.0-Setup.exe -Algorithm SHA256).Hash
~~~

</details>

<details>
<summary><b>Build from source and run the offline tests</b></summary>

On Windows, put Zig 0.14.1 on PATH, then run the following in PowerShell.

~~~powershell
.\build.cmd
.\tests\run-windows.ps1
~~~

The main binary is `build\SteamControllerDesktop.exe`. To build Setup, compile `setup.iss` in Inno Setup 6.7.4 after the build. [Build notes](src/BUILD.txt) · [Hardware checklist](docs/DESKTOP_TESTS.md)

</details>

## Code signing policy

The public 0.4.0 download is unsigned. Work on 0.4.1 includes a [Windows build](https://github.com/Dropflac/SteamControllerDesktop/actions/workflows/windows.yml) and an optional signing step. Signing is disabled. SignPath Foundation has not approved the project.

[Code signing policy](docs/CODE_SIGNING.md) · [Privacy policy](docs/PRIVACY.md)

## License and credits

An independent [MIT](LICENSE) project for the 2026 Steam Controller, unaffiliated with Valve. The direct right-pad profile is based on [SteamlessController v1.25](https://github.com/ddeverill/SteamlessController/tree/v1.25) by Dylan Deverill ([license](src/SteamlessController-LICENSE.txt)). Includes [ViGEmClient SDK headers](src/vendor/ViGEm/LICENSE.txt).
