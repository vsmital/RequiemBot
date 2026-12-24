RequiemBot @VERSION@ for Windows x86
Private local deathmatch only. One match per launch. No server browser or online play.

1. Extract the entire ZIP into a writable folder outside your game installation.
2. Copy your complete working Requiem: Avenging Angel installation to a new
   folder named dm-test next to requiembot-launch.exe. Keep the original intact.
   Alternatively set GameDir in requiembot.ini to the full path of that copy.
   The folder name must be dm-test. Use a short path. Keep the DLL beside the launcher.
3. From the extracted folder run requiembot-launch.exe --check-game.
   The supported D3D.exe SHA-256 is
   18db8cae2e2c3975175fb0e36f253b67d9354bae21b08634deeb1276bccbc0e6
   Other builds, including different GOG revisions, will be rejected.
   Requires Windows DirectPlay and Microsoft Visual C++ x86 runtime.
4. Run requiembot-launch.exe and leave the console open. Select Multiplayer,
   Start Game, TCP/IP, LAN (4), then the matching DM preset. Choose OK.
   On DM1 press Fire to play. For spectator mode leave the Fire prompt untouched.
   Use only private local hosting. Quit the game before changing settings.

Settings in requiembot.ini
  Map=DM1, Bots=1 through 4, Spectator=0 for playing.
  Map=DM1 through DM7, Bots=4, Spectator=1 for watching.
  A matching single-map free-for-all preset with enough slots is required.
  For rotation or team presets (typically DM2, DM4, DM6 and DM7), in the COPY
  only, back up Gamers\DMn.mpc and replace it with a copy of Gamers\DM1.mpc.
  Change line 3 from DM1 to the chosen map, e.g. DM2. Keep the first two
  lines 0 and 1. Select the same preset in the menu.

The launcher loads the bot DLL into the supported game process. No game files
are supplied. Do not disable antivirus. If blocked, stop and check the files.
Logs and learned routes are saved under %LOCALAPPDATA%\requiembot.
Routes develop as bots play. Some circling and temporary stalls remain.
To uninstall, remove the extracted files and your separate test copy.
Keep any saves you want first.
