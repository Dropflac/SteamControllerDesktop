# Steam Controller Desktop privacy policy

**English** · [Русский](PRIVACY.ru.md)

Applies to Windows versions 0.4.0 and 0.4.1.

Controller input is processed on your PC. The app has no user accounts, advertising, analytics or automatic diagnostic uploads. **It checks GitHub for updates by default.** You can turn this off and still use the controller.

## Update checks and your choices

- In the app, open **Settings → Updates** and clear **Check GitHub daily**. The **Check for updates** command still works on request.
- In the 0.4.1 installer, you can also turn off daily checks before the first launch.
- To prevent the first check with the portable ZIP or version 0.4.0, set the Windows registry value `DailyUpdateCheck` (DWORD) to `0` under `HKEY_CURRENT_USER\Software\PuckMouse` before starting the app. This preference applies to installed and portable copies under the same Windows account.

When a check is due, the app can contact GitHub about 15 seconds after startup, even while hidden in the tray. After a successful check, the next automatic check is normally due in 24 hours. If a check fails, the running app can retry an hour later. Closing the main window leaves the app running. Choose **Exit** in the tray menu to stop it.

The app sends an HTTPS `HEAD` request to [the latest release on GitHub](https://github.com/Dropflac/SteamControllerDesktop/releases/latest). GitHub can see the public IP address used for the connection, the request time, the project URL and the `SteamControllerDesktop` user agent. The request has no body, cookies or account credentials. It does not include your installed version, device details, input or diagnostic reports.

The app reads the release tag from the response headers and compares versions locally. It does not follow the redirect or download an installer. If you choose to open a release or the optional ViGEmBus driver page, your browser visits GitHub using its own settings. See the [GitHub General Privacy Statement](https://docs.github.com/en/site-policy/privacy-policies/github-general-privacy-statement).

## Controller, keyboard and screen

The app uses local device information, button and trigger states, stick and trackpad movement, battery level and connection status. It checks whether Steam is running to avoid conflicting input. It checks which window has focus and whether modifier keys are held to avoid sending unintended commands.

The on-screen keyboard sends the characters you choose to the active application. Steam Controller Desktop does not save a typing history. **Paste** sends Ctrl+V without reading the clipboard. **Screen snip** opens the Windows capture tool with Win+Shift+S. Windows handles the image.

## Local settings and diagnostics

Windows stores preferences and the time of the last successful update check under `HKEY_CURRENT_USER\Software\PuckMouse`. These can remain after uninstalling. To reset them, exit all copies and remove only that registry key if you no longer need the preferences. **Start at sign-in** controls a separate entry named `Steam Controller Desktop` under `HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Run`. Turn it off before removing a portable copy.

**Copy diagnostics** replaces the Windows clipboard contents with a report containing app version, settings, device and connection details, battery status, counters and error codes. The optional PuckProbe and MouseCheck tools can report controller inputs or mouse event counts. `tools\LocalCheck.cmd` saves a PuckProbe report under `runs\` in the extracted folder. You can delete these reports locally. Review any report before sharing it, particularly in a public GitHub issue.
