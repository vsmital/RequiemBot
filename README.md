# RequiemBot

Windows x86 bots for private local deathmatch in Requiem: Avenging Angel. The launcher supports playing DM1 against one to four bots and watching four bots on DM1 through DM7. Bots fight, use powers, collect supplies and learn routes between matches.

## Play

Read the [player instructions](package/README.txt). Supply a separate copy of the [supported D3D build](Documentation/engine/binary.md) in a folder named `dm-test`. Use a matching single-map free-for-all preset. The launcher checks the executable, reads [requiembot.ini](package/requiembot.ini) beside itself, and loads the bot DLL into its game process. No game files or map caches ship in the ZIP.

One private match per launch. No public hosting, remote peers, team mode, map rotation or single-player bots. Navigation is experimental.

## Build and test

Use Windows, Visual Studio 2022 C++ x86 tools, Windows SDK, CMake, Ninja, Python 3 and Windows PowerShell. No game installation is needed for the build.

~~~powershell
python tools/check-docs.py
powershell -NoProfile -ExecutionPolicy Bypass -File tools/package.ps1
~~~

The script builds RelWithDebInfo, runs CTest, extracts the archive and checks its contents, DLL export and launcher settings. The ZIP and SHA-256 file are in `out/release`. For development use `tools\build.cmd` and the [local tests](Documentation/testing.md).

## GitHub Actions

The [workflow](.github/workflows/build.yml) builds main, pull requests, manual runs and version tags. It retains the ZIP with checksum and a separate symbols artifact for 14 days. Tagged builds use the Git tag as the package version. Untagged builds use the CMake version and suffix. To test a release locally, append `-Tag v0.1.2-alpha` to the packaging command above.

Push a new tag such as `v1.2.3` or `v1.2.3-rc.1` to publish the tested ZIP and SHA-256 file after checksum verification. Versions below 1.0 and tags with a suffix are public prereleases. Other versions are stable releases. Branch pushes, tag updates and manual runs do not publish. If the release already exists, the workflow preserves its notes and status, uploads only missing files and stops on conflicting checksums.

See the [project index](Documentation/readme.md), [roadmap](Documentation/roadmap.md), [license](LICENSE) and [notices](NOTICE.md).
