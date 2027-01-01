# Cove for Windows

Cove is a native, topmost music player and temporary file Shelf. The default 0.5× spring, single-line lyrics and player use an opaque black surface. It runs as one process with a tray icon.

## Start

Run **Cove.exe**. It is the program and its own installer. The first time, the island writes its name and a setup page opens below it:

- **Start with Windows** opens Cove when you sign in. It is off unless you turn it on.
- **Position** puts the island at the top or the bottom of the screen. It moves there right away so you can see it.
- **Online lyrics** looks up timed lyrics. See [Lyrics](#lyrics) for what is sent.

**Install Cove** copies it to **%LOCALAPPDATA%\Programs\Cove**, adds it to the Start menu and to Windows' list of installed apps, and continues from there. While it works, the options fold away and the word fills with ink. This takes about three and a half seconds, or longer if Windows needs it. You can then delete the downloaded file. **Use without installing** keeps your choices and runs Cove from where it is. Neither needs administrator access. Press Esc to answer later: the page comes back the next time Cove starts.

To update, open a newer Cove.exe. It closes the one that is running and offers **Update Cove**.

Every time you open Cove, the island writes its name. If Cove is already running, opening it again plays the greeting and then shows the player. Click to skip it. Keep Cove at the same privilege level as File Explorer so drag-and-drop works.

Cove centers itself in the taskbar, at the top or the bottom, or sits near the edge of the screen if there is no taskbar on that side. At the bottom, panels open upward and the switcher is above them.

## Settings

Open Cove and choose **Settings** in the switcher, or right-click the island or the tray icon. Changes apply at once.

| Section | What is there |
| --- | --- |
| General | Start with Windows, position, keep off the taskbar, remember Shelf files, display |
| Behavior | Speed, reduced motion, open on hover, hide in fullscreen |
| Music | Online lyrics, Lyrics Mode, lyrics timing, prefer Spotify, show song changes |
| Alerts | Alerts, replacing the Windows pop-ups, Zoom and Google Meet calls |
| About | Version, set up or install, uninstall |

The right-click menu has the same options, plus a few more, such as choosing a lyric file or trying out an alert.

## Music

- Hover to peek. Click the island, or a blank part of the hovering player, to hold it open. Click a blank part again to collapse it. The player leaves keyboard focus in the foreground app.
- Start Spotify or another Windows media player. Cove displays the session metadata and artwork it receives. **Playback → Prefer Spotify** is on by default: Spotify wins while it plays, and another player takes over when only that one is playing. Turn it off to always follow the current Windows media session.
- When the song changes, the island opens sideways for five seconds with the cover, the title in white and the artist in the color of the cover. Click it to open the player, or turn it off in **Playback → Show song changes**.
- The central controls go back, play or pause, and skip. Use the timeline to seek if the player allows it. The speaker controls the **Windows output volume**.
- Click the speaker for the volume and the device the sound plays on: **This computer**, or the name of your headphones, speaker or display. Click the name for a list of connected devices and paired Bluetooth speakers, headphones and headsets. Choosing a paired one connects it first, which takes a few seconds. If those are exactly two connected devices, a click switches between them at once. This changes the default output in Windows, for calls too. An app you gave its own output in Windows settings keeps it.
- The moving bars are a playback indicator. They show the blurred colors of the cover. Cove never records or stores sound from your speakers or microphone.
- **Settings → Behavior** has three motion speeds, reduced motion, fullscreen behavior and opening on hover. Cove also respects Windows' animation preference.

## Lyrics

Click the quotation bubble to put the lyrics first: the current line is large, the next ones wait below it, and the player shrinks around them. Click a line to seek to it. Click the bubble again for the normal player. Click the pin beside the bubble, or choose **Lyrics Mode** in Settings, to show the current line in the small island, between the cover and the moving bars. There, click the cover to pause and click the words to expand. Lyrics turned off in one place are off in the other: the pin also brings back the normal player, and the bubble also clears the line from the island. The title fills in before the first line or when timing is unavailable.

For local lyrics, drop a single **.lrc** file on Cove, or choose **Lyrics → Choose .lrc for this song**. Use UTF-8 or UTF-16 LE with a byte-order mark. A simple timestamp looks like `[00:12.25]Sample line`. Repeated timestamps and a file-wide offset are supported. Cove remembers which file belongs to which song. **Lyrics → Forget the .lrc for this song** undoes that. A file dropped before playback attaches to the next track.

**Lyrics → Look up synced lyrics on LRCLIB** is optional and off by default. When enabled, Cove sends only the title and artist to lrclib.net over HTTPS. If that search has no usable timing, Cove tries the title alone and still checks the artist locally. Album and duration stay on your computer. Cove reuses recent search results in memory for up to ten minutes and checks them again when the player reports a new duration.

Cove recognizes common video titles such as **Artist – Song (Official Music Video)** and artist channels ending in **- Topic** or **VEVO**. It preserves accents and keeps live, remix, acoustic, sped-up, karaoke and instrumental versions separate. If it uses a solo timing for a duet, the reverse, or a recording more than three seconds different in length, it shows **Timed for another version**. You can advance or delay lines in 250 ms steps in the Lyrics menu. If no synced lyrics match, you can choose a local file.

## Calls

While you are in a Zoom or Google Meet call, the island shows a phone, the time since Cove noticed the call, and moving bars. Each bar holds both voices: white where they overlap, green at the ends when others are louder, orange when you are. Click the island for the call page:

- **Microphone** turns your microphone off in Windows, for every app. The meeting app may not show it, so turn it back on in the same place. If you leave the call while muted here, Cove turns the microphone back on.
- **Speaker** silences or restores the speakers.
- **Red** leaves the call. In Google Meet, Cove presses the page's own Leave call button, so the Meet tab must be the open one. If Cove cannot find the button, it shows the meeting window instead. Zoom asks for confirmation.
- Click the name to go to the meeting. Song pop-ups wait until the call is over. **Music** and **Shelf** stay available in the switcher.

Cove recognizes a call by the title of the meeting window and by the sound streams the app keeps open. For the bars it reads only how loud they are. In Google Meet that means an open microphone, muted or not, so joining without any microphone is not recognized. Calls in other apps are not recognized. Turn this off in **System events → Show Zoom and Google Meet calls**.

## Shelf

- Drag files or folders onto the island, middle-click it, or click the tray icon on the right. The waveform becomes a tray on hover. While Cove is open, use the **Music** and **Shelf** switcher below it. You can also select **Shelf** in the tray menu.
- Add up to 64 items. Use the wheel or arrows to page through them. Drag an item into another app to copy it. Click to reveal it in Explorer, or right-click it for copy and removal options.
- Removing an item or clearing the Shelf only forgets the reference. Originals stay in place. An item can become unavailable if its source moves.
- After collapsing a populated Shelf, click its short-lived badge to reopen it. The Shelf normally clears when Cove exits. You can opt in to saving paths in **Shelf options**.

## Alerts and fullscreen

Alerts keep the middle of the island free, as if a small camera sat there: the label is on the left, the value on the right. Only Lyrics Mode runs text through the center.

Cove listens for Caps Lock, Num Lock, keyboard language, output volume and mute, microphone mute, playback device changes, display brightness, internet and metered-network status, Wi-Fi, Ethernet, Windows VPN connections, Bluetooth, battery and charger changes, energy saver, storage volumes, displays, resume, unlock and supported Windows Focus sessions. Use **System events** to pause alerts or preview them without modifying those settings.

**System events → Replace Windows volume and brightness pop-ups** is on by default. Cove claims the three volume keys and hides the matching Windows flyout, so only its own bar appears. Windows takes over again whenever Cove is hidden, paused, locked or closed. Notifications from other apps are not affected.

Fullscreen detection checks the foreground client area on the chosen monitor. During fullscreen, only alerts appear. The normal island returns when fullscreen ends. Windows can place secure desktops, some exclusive fullscreen games and protected surfaces above ordinary topmost windows. Other overlays and Windows' own flyouts can still appear.

Hardware and app support varies. Bluetooth battery levels come from the Windows device cache. The VPN indicator covers Windows RAS connections. Brightness relies on Windows power notifications. Media timing is only as accurate as the position and playback state provided by the player.

## Typeface

Cove uses Apple's SF Pro if you already have it installed, either as the single variable font or as SF Pro Text and SF Pro Display. Restart Cove after installing it. SF Pro is not included, because Apple licenses it only for designing software for Apple platforms. Without it, Cove uses [Inter](https://github.com/rsms/inter), which is built in and needs no installation.

## Local data and removal

Preferences are stored in **%LOCALAPPDATA%\Cove\Cove.ini**. The optional file list is **%LOCALAPPDATA%\Cove\shelf.txt**. The songs you chose a .lrc for, with the path of each file, are in **%LOCALAPPDATA%\Cove\lyrics.txt**. Artwork and downloaded lyrics stay in process memory. Cove has no account, telemetry, service or listening port. **Start with Windows** adds one entry named Cove to your own startup list, which you can also see in Task Manager. 

To remove an installed Cove, choose **Settings → About → Uninstall**, or uninstall it from Windows Settings like any other app. This removes the program, its Start menu shortcut, its startup entry and its place in the list of apps. **Delete my settings too** also removes the three files above. Your music, lyric files and everything on the Shelf stay where they are. If you never installed Cove, turn off **Start with Windows**, exit from the tray and delete Cove.exe.

## Build and test

Use Windows x64 with MinGW-w64 UCRT64, G++ with C++20 support, GNU windres and PowerShell. The build uses the installed Windows libraries and a statically linked C++ runtime. There is no browser engine, background server or .NET runtime dependency in the app.

```powershell
.\build.ps1 -Clean -Check -Probe
```

Run **.\tests\lyrics-match.ps1** for the offline lyrics comparison and request checks. It uses invented timed lines and simulated replies, with no calls to LRCLIB.

Exit a running copy before replacing its executable. The build writes intermediate objects and diagnostic captures to **build** and the release executable to **bin**. The silent fixture in **tests** creates a temporary Windows session. Its control requests are restricted to the fixture's track identity.

Run **.\video\film.ps1** to render the product film. A virtual camera films the real interface frame by frame, with invented songs, files and devices. The desktop is never recorded. The pictures use Direct3D, the files use the encoders that come with Windows, and the soundtrack is generated by **score.py**, which needs Python with NumPy. Add **-Vertical** for a 9:16 version framed for phones, **-Tall 720** or **-Tall 2160** for 720p or 4K, **-Stills 0.5** for a picture every half second in **video\build\shots**, or **-Demo** for the longer walkthrough.

| Option | Purpose |
| --- | --- |
| --check | Run a hidden render and system integration check. Write PNGs and cove-check.txt to the working directory. |
| --integration | Also test stacking and fullscreen behavior with a temporary transparent test window. |
| --status | Write live visibility, topmost state and window bounds to cove-status.txt. |
| --demo | Start a separate test mode with synthetic metadata, simulated timeline and no sound. Exit the regular app first. |
| --startup | Used by **Start with Windows**. Starts normally, with a short pause before the greeting. |
| --quit | Close the running instance cleanly. |
| --install | Install or update without showing the setup page, then start Cove. Leaves the startup entry as it is. |
| --uninstall | Ask before removing the installed copy. Add **--quiet** to remove it without asking and keep the settings. |

## Licenses

Inter is copyright The Inter Project Authors and used under the SIL Open Font License 1.1. The license text is in **assets/fonts/OFL.txt**, is embedded in the executable, and is copied next to it as **Inter-license.txt**.

## Implementation

- **media.cpp** uses Windows Media Control and WIC on an MTA worker. Commands are checked against the current track.
- **lyrics.cpp** handles timed text, optional network matching and cancellation. Requests run off the UI thread.
- **events.cpp** receives Windows notifications. Keyboard state checks read just toggle flags and the foreground layout. The volume keys are registered as hotkeys.
- **output.cpp** lists the sound outputs, asks paired Bluetooth devices to connect through their driver, and switches between outputs. Windows has no documented call for switching, so Cove uses the interface behind Windows' own sound settings. If a future version drops it, the row still shows the device and Cove says that nothing changed.
- **graphics.cpp**, **scenes.cpp** and **motion.cpp** draw into a reusable premultiplied bitmap using Direct2D and DirectWrite. Content that arrives or leaves is blurred and scaled with the shape. **glass.cpp** puts real Windows blur behind the switcher and falls back to a solid fill when transparency effects are off. **clock.cpp** requests one frame per display refresh and stops when the geometry settles.
- **pages.cpp** draws the Settings, setup and uninstall pages. **settings.cpp** holds what each switch does and is shared with the menu. **install.cpp** copies Cove, registers it with Windows and removes it again.
- **overlay.cpp**, **tray.cpp**, **input.cpp** and **shelf.cpp** implement monitor placement, settings, controls and copy-only shell transfers.
