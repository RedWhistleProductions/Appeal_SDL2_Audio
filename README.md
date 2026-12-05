# Appeal_SDL2_Audio

SDL2/SDL2_mixer audio plugin for Appeal.

## Windows setup from a clone

Clone into `Plugins/Audio/Appeal_SDL2_Audio`.
From the plugin folder, run:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File Packaging/Windows/Install.ps1 -Build
```

The installer downloads official SDL2 2.32.8 and SDL2_mixer 2.8.1 MinGW packages,
checks their SHA256 hashes, and installs x64 headers and import libraries into
`.deps/windows-x64`, as expected by the Makefile. Downloads are cached in
`.deps/downloads`. It copies `SDL2.dll` and `SDL2_mixer.dll` beside the plugin and
`Appeal.exe` for Windows runtime loading. Existing different DLLs beside Appeal
are backed up before replacement. No administrator access or PATH changes are needed.

Requires PowerShell 5.1 or later, `tar.exe`, and internet access for the first run.
`-Build` also requires x64 MinGW-w64 `g++` and GNU `make` on PATH, using the same
compiler as Appeal. Omit `-Build` to install dependencies only, then run `make`.

If Appeal.exe is elsewhere, pass `-AppealDirectory 'C:\path\to\Appeal'`.
This selects where runtime DLLs are installed; it does not move the plugin.

Select the plugin in `Resources/Appeal/Setup/Config.Appeal` with:

```text
Add_Dynamic_Module Audio Appeal_SDL2_Audio
```

Music and sound files belong in `Resources/Examples/Getting_Started/Audio/Music` and `Resources/Examples/Getting_Started/Audio/SFX`.
The generic Test plugin script uses placeholder filenames; use real files to
test playback with this plugin.

Generated binaries and intermediate objects are intentionally excluded from version control.

