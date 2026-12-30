<p align="center">
  <img src="assets/logo.png" alt="Clockwork Recompiled" width="520">
</p>

# Clockwork Recompiled

An unofficial, noncommercial Windows x64 fan project for Clock Tower (1995), the original Super Famicom survival horror game developed by Human Entertainment.

Clockwork Recompiled preserves the original game atmosphere, story, puzzles and endings, with PC controls, display options and optional fan translations. It combines SNESRecomp AOT functions with interpreter fallback and simulated console hardware. No external emulator is required.

## Easy installation (recommended)

**Extract > Run launcher > Select ROM > Play.**

1. Download **Clockwork-Recompiled-1.0-RC2-Windows-x64.zip** from [Releases](https://github.com/NicolasNeedler/Clockwork-Recompiled/releases).
2. Extract the entire ZIP into a short, writable folder. Keep Tools.zip next to the launcher.
3. Double-click **Clockwork Launcher.exe**, click **SELECT ROM FILES**, and choose your own legally obtained, supported .sfc or .smc image. Ctrl-click to select more than one language.
4. Wait for automatic preparation. The game opens automatically. Next time, open Clockwork Launcher.exe to play immediately.

No terminal, compiler installation, manual PATH configuration, additional downloads or administrator rights are needed. The portable ZIP is approximately 66.8 MiB; allow about 1 GB of free disk space. Requires Windows 10/11 x64 and .NET Framework 4.7.2 or newer.

**Add a language:** Close the game, open **Add Language.exe**, then choose the extra compatible image. Installed languages, settings and saves are carried forward; the previous installation remains in Player as a backup. Hold Shift while opening the launcher for the same menu.

**Keep the Player folder private.** It contains the locally prepared game, your ROMs, audio, saves, settings and build logs. Do not upload it. The clean release contains the launcher and generic build dependencies, not ROMs, translation patches, original audio, generated game code or a prebuilt game executable. It is an unsigned community build; verify the archive SHA-256 and do not disable your security software.

<p align="center"><img src="assets/02-Cat.gif" alt="Cat gameplay" width="720"></p>

## What's new compared to the SNES original

- **Language selection.** Choose from installed Japanese, English and Russian images at launch in a single application. The previous selection is remembered. Each supported version requires a matching, legally obtained cartridge image.
- **PC controls.** Mouse-driven point-and-click gameplay, keyboard controls and Xbox-style gamepad support. The mouse can also be used in the menus.
- **Control guides.** Three illustrated help screens for keyboard, mouse and gamepad appear after language selection.
- **Display options.** Switch between a clean image, CRT filter and CRT monitor presentation with a screen border. Windowed and fullscreen modes are available.
- **Quick saves.** Save and load the current game state with F5 and F6. Each language has its own save files.
- **Expanded pause menu.** Press Esc or controller Start in gameplay to access RESUME, SETTINGS, MAIN MENU and QUIT GAME. The game state is frozen while the menu is open.
- **Settings.** A master volume slider (0–100%), display mode and CRT options are accessible from the pause menu and saved between sessions.
- **Consistent presentation.** The new interfaces use a matching bitmap presentation, white and yellow selection colors, and menu sound effects prepared locally from the selected game data. The Japanese-only build uses an independent Latin font for host screens. Mouse, keyboard and gamepad navigation share the same selection behavior.

The original game’s structure and endings are retained. The additions are PC-specific conveniences and interface changes, not new story content.

<p align="center"><img src="assets/02-West-Wing-Key-EN.gif" alt="West wing key" width="720"></p>

## Supported ROMs

| Language | Bytes | SHA-256 |
| --- | ---: | --- |
| Japanese | 3145728 | 5136488c9e87fcff6cec6fce3660c9e07a0909866a1e40336a4f9a93486b3b98 |
| English, specific translated image | 3276800 | 20864126dde39a5da4bb679626770404cf5c9239b38b2d6ec05e1b8104e14420 |
| Russian | 3276800 | f4bce4f1ea2e10439a8f09db9f403403ebece952ebe762e4c90fd4ef36f5b018 |

Check with `Get-FileHash -Algorithm SHA256 -LiteralPath 'C:\MyDumps\en.sfc'`. The tested English image has a modified internal title and region. Other Aeon Genesis v1.01 images may have different hashes and are rejected. No patch importer is included. If you have permission to use a translation, prepare your image separately according to its author's instructions and check the result against the table. No IPS/BPS patch workflow has been verified.

<p align="center"><img src="assets/03-Perfume-EN.gif" alt="Perfume interaction" width="720"></p>

## Playing

Choose from installed languages when the game starts; the previous selection is remembered. Confirm with Enter, controller A or a click. Continue through the three control guides with Enter or CONTINUE. The Japanese-only build uses an independent Latin font for host screens. In-game text is loaded from the chosen image.

- F2 switches mouse and keyboard gameplay; F3 cycles clean, CRT and CRT monitor. F11 toggles fullscreen.
- F5 saves a quick slot and F6 loads it. Esc or controller Start opens pause during gameplay; settings include master volume.
- In the portable edition, use Add Language.exe for additional languages instead of copying ROMs into the game folder.
- If an image is missing or damaged, use Add Language.exe with the verified original. Back up Player before moving or upgrading.

## Controls

Mouse: left-click to move, inspect, confirm or use an item; double-click to run; right-click to stop; repeated clicks to panic; scroll to cycle items or navigate menus; middle-click for the original in-game pause.

| Action | Keyboard | Xbox-style controller |
| --- | --- | --- |
| Move cursor | Arrow keys | D-pad |
| Inspect | A | X |
| Panic | Z | A |
| Select item | X | B |
| Stop | S | Y |
| Run left / right | Q / W | LB / RB |
| Start / pause | Enter | Start |
| Select | Right Shift | Back |

In the added menus, Enter or controller A confirms the highlighted option.

System keys: F2 switches mouse/keyboard mode; F3 cycles screen filters; F5 quick-saves; F6 quick-loads; F11 toggles fullscreen; Esc opens or closes the expanded pause menu.

<p align="center"><img src="assets/05-Chase-EN.gif" alt="Chase gameplay" width="720"></p>

## Manual build (advanced / developers)

### What you need

Skip this section if you use the portable launcher. The source-only RC1 workflow requires Windows x64 and PowerShell 7. Extract the source and tools into short, writable ASCII paths outside OneDrive. Use a fresh output directory outside this source tree. No administrator access or network connection is needed during setup once dependencies are installed.

1. Get the [SNESRecomp v0.3.0-alpha Windows x86_64 CLI](https://github.com/RetroPortingToolKit/snesrecomp/releases/tag/v0.3.0-alpha). Keep its adjacent _internal directory.
2. Get the [matching framework source](https://github.com/RetroPortingToolKit/snesrecomp/tree/d81c43ea28d3e49db8caa01449f7474effde25ee). The root contains runner/src and tools/new_project/templates. The CLI alone is insufficient.
3. Extract the [SDL2 2.32.10 MinGW development archive](https://github.com/libsdl-org/SDL/releases/tag/release-2.32.10). Use the folder containing x86_64-w64-mingw32 and LICENSE.txt.
4. Put the bin directory from [LLVM-MinGW](https://github.com/mstorsjo/llvm-mingw/releases), [CMake](https://cmake.org/download/) and [Ninja](https://github.com/ninja-build/ninja/releases) on PATH. Tested with LLVM-MinGW UCRT x64 Clang 23.1.8 targeting x86_64-w64-windows-gnu, CMake 4.5.2 and Ninja 1.13.2. Check with clang --version, cmake --version and ninja --version.

### Local build

Open PowerShell in this extracted folder. Adjust paths in this example. Use a legally obtained, uncompressed image with no copier header.

```powershell
$env:SNESRECOMP_ROOT = 'C:\CTTools\snesrecomp-0.3.0-alpha'
$env:SDL2_ROOT = 'C:\CTTools\SDL2-2.32.10'
$cli = 'C:\CTTools\cli\snesrecomp.exe'
.\Setup.ps1 -Cli $cli -Rom 'C:\MyDumps\jp.sfc' -Output 'C:\MyGames\Clockwork'
& 'C:\MyGames\Clockwork\Play\Clockwork.exe'
```

For two or three languages, use one command in the same shell with a fresh destination. Omit any image you do not own. Each game image is verified, copied and recompiled locally. The program shares matching compiled functions and keeps separate dispatch tables and ROM identities. Local setup also runs the original title in isolation to capture two short interface effects.

```powershell
$images = @('C:\MyDumps\en.sfc','C:\MyDumps\ru.smc','C:\MyDumps\jp.sfc')
.\Setup.ps1 -Cli $cli -Rom $images -Output 'C:\MyGames\ClockworkMulti'
& 'C:\MyGames\ClockworkMulti\Play\Clockwork.exe'
```

**Keep the entire output private.** Play contains local images, audio, generated game code in the EXE, runtime notices and saves. The private-build folder contains generated source and build metadata. Never commit or distribute either folder. Setup does not write into the original images. A failed install may leave partial output. Use a new path when retrying.

For manual installations, add a language by rerunning Setup.ps1 with all desired images in a fresh output folder. Close the games and back up your previous Play folder; copy only matching language-specific .srm and .quick files for the exact same image and release. Optionally copy settings.cfg and language.cfg. Never rename saves across languages.

## Testing and known limitations

RC2 Portable was tested from a fresh ZIP extraction with PATH limited to Windows and System32. The graphical launcher validated ROMs, prepared and opened the English game, and launched again without rebuilding. Adding Russian preserved existing English saves and settings, and the original English quick-save loaded successfully. A wrong ROM was rejected. All 961 archive manifest entries were verified. The manual RC1 source kit was also tested with JP only, EN + JP and all three supported languages.

A clean Windows VM, Japanese-only RC2 startup, a full new playthrough, physical audio/controller tests for RC2, and IPS/BPS importing are not verified. Audio and a physical gamepad were manually tested on the earlier development build. A minor timing difference from the original was observed in the stained-glass sequence.

## Launcher source and notices

The portable launcher source is available in [launcher/Launcher.cs](launcher/Launcher.cs), along with [host sources](launcher/host/), [dependency notices](launcher/notices/Components.txt), and the [archive manifest](launcher/Manifest-SHA256.txt). The manual method above remains available for developers. The original source kit is also available as the earlier 1.0 RC1 release.

## Credits

Original game: Human Entertainment. English fan translation: Aeon Genesis. Russian fan translation: [IfritZ / Shedevr (translation page)](https://shedevr.org.ru/cgi-bin/gamez.cgi?n=96). Tools and libraries: SNESRecomp, SDL2 and Mesen (used for reference testing).

For dependency licenses, attribution and scope see [NOTICES.md](NOTICES.md). This is an unofficial fan project and is not affiliated with the original rights holders. All original game assets and trademarks belong to their respective owners. Gameplay GIFs are silent previews, not playable game assets.
