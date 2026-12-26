STEAM CONTROLLER DESKTOP                                      0.3.0
Windows 11 x64  /  Steam Controller (2026)  /  Puck receiver
=====================================================================

Use your controller as a mouse, type in English or Russian, and check
the battery from the Windows system tray. The app menus are in Russian.
This guide pairs the labels you will see with their English meanings.

01   GET STARTED
---------------------------------------------------------------------

1. Run the installer for your Windows account. Start at sign-in is
   selected by default. Leave the launch option checked on the last page.
   Using the portable ZIP? Extract it to a permanent folder and run
   SteamControllerDesktop.exe. You can enable startup in Settings.
2. Plug in Puck and turn on the paired controller. For desktop control,
   choose Steam > Exit. Closing the Steam window may leave it running.
3. Find the icon by the clock, under the ^ arrow if necessary. Hover for
   battery status, click to open the app or right-click for the menu.
   A dash means the app is waiting for a fresh battery reading.

Mouse and keyboard need no extra driver. When Steam starts, it takes
over input. The app can still show connection and battery status when
reports are available. Fully exit Steam to return to mouse mode.

02   MOUSE CONTROLS
---------------------------------------------------------------------

  Right trackpad or right stick     Move the pointer
  RT, A or press right trackpad     Left-click
  LT or B                           Right-click
  Swipe up/down on left trackpad    Scroll
  Press left trackpad               Middle-click
  LB / RB                           Back / Forward
  X                                 Open the on-screen keyboard

For a precise click, lift your finger, then tap RT. To drag, hold RT
and move the pointer. Flick the left pad to coast, then touch it to stop.

03   RECOMMENDED TRACKPAD SETTINGS
---------------------------------------------------------------------

A fresh profile starts at 100% for both speeds, with inertia on both
pads. For a slower pointer that stops on lift and phone-style scrolling,
open «Настройки» (Settings) and try these options.

  «Скорость курсора» (Pointer speed)           40%
  «Скорость прокрутки» (Scroll speed)         100%
  «Обратная прокрутка» (Reverse scrolling)    On

Under «Трекпады» (Trackpads), enable «Правый трекпад как в
SteamlessController» (SteamlessController-style right pad). This profile
has its own click feedback. Turn it off to adjust right-pad inertia and
click strength again. You can toggle feedback on each pad through Puck.

04   TYPE WITH THE D-PAD
---------------------------------------------------------------------

Click a text field, release the buttons, then tap X. The keyboard opens
in English with G selected. Keep the target window active while typing.

  D-pad     Move the selection. Hold to repeat.
  A         Type the selected key
  X         Backspace. Hold to keep deleting.
  Y         Space
  RT        Enter. In a chat, this may send the message.
  RB        Switch between English and Russian
  LT / LB   Shift for the next character / toggle Caps Lock
  B         Close the keyboard

Try it in Notepad. To type “gin”, select g, i and n and tap A for each.
Press B, then X to start again at G. Press RB, A, RT, A. You should see
the Russian letter “п” twice, separated by a line break. The bottom row
has cursor arrows, «Вставить» (Paste) and a key to move the panel.

05   OPTIONAL XBOX 360 MODE
---------------------------------------------------------------------

For XInput games outside Steam, Xbox mode requires the separate ViGEmBus
driver. The driver project is retired. If you need the driver, review
the official release before installing it with administrator approval.
https://github.com/nefarius/ViGEmBus/releases/tag/v1.22.0

With Steam closed, choose «Xbox 360» or hold only the two upper rear
buttons L4 + R4 for 1.2 seconds, then release both. Press Win + R, type
joy.cpl and check the virtual controller in Properties before starting
the game. XInput was verified in Windows. Game compatibility may vary.

Hold R5 for temporary mouse control while the virtual gamepad stays
connected. Release R5, the buttons and the triggers to resume play.
Choose «Мышь» (Mouse) or repeat L4 + R4 to disconnect the virtual pad.
Game rumble and gyro input are unavailable in this mode.

06   TROUBLESHOOTING AND REMOVAL
---------------------------------------------------------------------

«Puck найден» (Puck found) means the receiver is present. Check power
and pairing, then right-click the tray icon and choose «Диагностика»
(Diagnostics) > «Найти контроллер заново» (Rescan). One controller at
a time is supported. Input may be blocked in elevated or secure windows.

«Управление у Steam» (Steam has control) means Steam is still running.
If clicks repeat, close other controller mapping apps. To pause input,
choose «Пауза» (Pause). Choose «Включить» (Enable) to resume.

Closing the window hides it. Choose «Выход» (Exit) from the tray before
updating or uninstalling. Remove an installed copy in Windows Settings
under Apps. For a portable copy, first turn off «Запускать при входе
в Windows» (Start at sign-in), exit the app and delete its folder.
Preferences remain in HKCU\Software\PuckMouse. ViGEmBus is separate.

07   LICENSES
---------------------------------------------------------------------

Steam Controller Desktop is distributed under the MIT License.
See LICENSE.txt for the terms and README_RU.txt for the Russian guide.
Third-party notices are in licenses\SteamlessController-LICENSE.txt
and licenses\ViGEm.txt.
