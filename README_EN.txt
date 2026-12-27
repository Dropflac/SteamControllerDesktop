STEAM CONTROLLER DESKTOP                                      0.4.1
Windows 11 x64  /  Steam Controller (2026)  /  Puck receiver
=====================================================================

Use your controller as a mouse, type in English or Russian, and check
the battery from the Windows system tray.

01   GET STARTED
---------------------------------------------------------------------

1. Run the installer for your Windows account. Start at sign-in is
   selected by default. Leave the launch option checked on the last page.
   Using the portable ZIP? Extract it to a permanent folder and run
   SteamControllerDesktop.exe. To enable startup, open Settings and
   select “Start at sign-in”.
2. Plug in Puck and turn on the paired controller. For desktop control,
   choose Steam > Exit. Closing the Steam window may leave it running.
3. Find the icon by the clock, under the ^ arrow if necessary. Hover for
   battery status, click to open the app or right-click for the menu.
   A dash means the app is waiting for a fresh battery reading.

Mouse and keyboard need no extra driver. When Steam starts, it takes
over input. The app can still show connection and battery status when
reports are available. Fully exit Steam to return to mouse mode.

BATTERY AND UPDATES

The 0.4.1 installer lets you disable scheduled checks before launch.
For portable use, see docs/PRIVACY.md for the setting to change before
starting the app. Both packages include the English and Russian policies.

The battery icon shows the charge level. A lightning bolt means the
controller is charging. The app icon returns while data is unavailable.
Settings lets you turn off connection and Steam handoff alerts together
with low battery warnings at 20%, 10% and 5%.

Open Settings → Updates to check now or disable daily checks. By default
the app requests only the headers of the latest GitHub release page.
After a network failure it retries in an hour. Select an available
release to open GitHub. You choose the download and install it yourself.

APP LANGUAGE

The app checks your Windows display language each time it starts.
It uses Russian if Windows is in Russian and English for all other
display languages.

To switch for one session, right-click the tray icon and choose Exit.
Open PowerShell in the folder containing the EXE. Run the first command
for English or the second for Russian.

  .\SteamControllerDesktop.exe --lang=en
  .\SteamControllerDesktop.exe --lang=ru

The next normal launch follows Windows again. The on-screen keyboard
has its own language switch. Press RB while the keyboard is open.

02   MOUSE CONTROLS
---------------------------------------------------------------------

  Right trackpad or right stick     Move the pointer
  RT, A or press right trackpad     Left-click
  LT or B                           Right-click
  Swipe up/down on left trackpad    Scroll
  Press left trackpad               Middle-click
  LB / RB                           Back / Forward
  X                                 Open the on-screen keyboard
  Hold L5                           Quick menu

In mouse mode, hold the lower left rear button L5 by itself for
0.6 seconds and release it. Navigate with the left stick or D-pad.
Press A to select or B to exit. The keyboard is in the center.
Adjust volume, play or pause, skip tracks, switch windows, show the
desktop or snip part of the screen. Hold A to keep adjusting volume.
For sleep, press Y, release all buttons, then hold A for 1.5 seconds.
Press B to cancel. The menu is unavailable while Steam is running.

For a precise click, lift your finger, then tap RT. To drag, hold RT
and move the pointer. Flick the left pad to coast, then touch it to stop.

03   RECOMMENDED TRACKPAD SETTINGS
---------------------------------------------------------------------

A fresh profile starts at 100% for both speeds, with inertia on both
pads. For a slower pointer that stops on lift and phone-style scrolling,
open Settings and try these options.

  Pointer speed          40%
  Scroll speed          100%
  Reverse scrolling     On

Under Trackpads, enable “SteamlessController-style right trackpad”.
This profile has its own click feedback. Turn it off to adjust right-pad
inertia and click strength again. With Puck, you can toggle feedback
independently for each pad.

04   TYPE WITH THE D-PAD
---------------------------------------------------------------------

Click a text field, release the buttons, then tap X. In either app
language, the keyboard opens in English with G selected. Switching
windows closes the keyboard.

  D-pad     Move the selection. Hold to repeat.
  A         Type the selected key
  X         Backspace. Hold to keep deleting.
  Y         Space
  RT        Enter. In a chat, this may send the message.
  RB        Switch between English and Russian
  LT / LB   Shift for the next character / toggle Caps Lock
  B         Close the keyboard

Try it in a blank Notepad window. Press X, RB, A, RT, A, B in order.
You should see the Russian letter “п” on two separate lines. The bottom
row has cursor arrows, Paste and a key to move the panel.

05   OPTIONAL XBOX 360 MODE
---------------------------------------------------------------------

For XInput games outside Steam, Xbox mode requires the separate ViGEmBus
driver. The driver project is retired. If you need the driver, review
the official release before installing it with administrator approval.
https://github.com/nefarius/ViGEmBus/releases/tag/v1.22.0

With Steam closed, choose Xbox 360 or hold only the two upper rear
buttons L4 + R4 for 1.2 seconds, then release both. Press Win + R, type
joy.cpl and check the virtual controller in Properties before starting
the game. XInput has been tested in Windows. Testing in a game outside
Steam is still pending.

Hold R5 for temporary mouse control while the virtual gamepad stays
connected. Release R5, the buttons and the triggers to resume play.
Choose Mouse or repeat L4 + R4 to disconnect the virtual pad.
Game rumble and gyro input are unavailable in this mode.

06   TROUBLESHOOTING AND REMOVAL
---------------------------------------------------------------------

“Puck detected” means the receiver is present. Check power and pairing,
then right-click the tray icon and choose Diagnostics > Scan for controller.
The app supports one controller at a time. Input may be blocked in
elevated or secure windows.

If you see “Steam is in control”, exit Steam from its tray menu.
If clicks repeat, close other controller mapping apps. Choose Pause
to suspend input and Resume to turn it back on.

Closing the window hides it. Choose Exit from the tray menu before
updating or uninstalling. Remove an installed copy in Windows Settings
under Apps. For a portable copy, first turn off “Start at sign-in”,
exit the app and delete its folder.
Preferences remain in HKCU\Software\PuckMouse. ViGEmBus is separate.

07   LICENSES
---------------------------------------------------------------------

Steam Controller Desktop is distributed under the MIT License.
See LICENSE.txt for the terms and README_RU.txt for the Russian guide.
Third-party notices are in licenses\SteamlessController-LICENSE.txt
and licenses\ViGEm.txt.
