# Building ZEQ2 Ascendant v1.0.0

For the playable Windows and Android downloads, see the [release page](https://github.com/BlazeD-ggs/ZEQ2Ascendant/releases/tag/v1.0.0). This tree includes the source for **both platforms**. The original release's two separate source archives are historical snapshots.

## Start here

1. Use the current `main` branch or the **Combined-Source** archive. Extract the tree to a short path without spaces such as `C:\Ascendant`. The root contains `Makefile`, `Game` and `Android`.
2. Download [w64devkit-i686-1.18.0.zip](https://github.com/skeeto/w64devkit/releases/download/v1.18.0/w64devkit-i686-1.18.0.zip) from the [toolchain release](https://github.com/skeeto/w64devkit/releases/tag/v1.18.0). Extract it so `C:\w64devkit\bin\gcc.exe` exists. Select **i686** even on 64-bit Windows. Ascendant links against 32-bit libraries.
3. Open PowerShell in the source root and run the Windows build below. This generates the three portable game modules that Android also needs.
4. To run the result or bundle Android data, extract [the matching Windows game](https://github.com/BlazeD-ggs/ZEQ2Ascendant/releases/download/v1.0.0/ZEQ2-Ascendant-v1.0.0-Windows.7z) with 7-Zip into a separate directory. In the examples, `C:\GameData\ZEQ2` contains `default.cfg` and `vm`. Keep this copy clean. Use another folder for playing so personal profiles, credentials and logs stay out of your APK.

## Source layout

| Directory | Purpose |
| --- | --- |
| `Engine/` | Desktop client, dedicated server, renderer and the QVM compiler and assembler |
| `Game/Game/` | Server-side game logic and bots |
| `Game/CGame/` | Client-side game logic, camera, HUD and effects |
| `Game/UI/` | Menus and settings |
| `Shared/` | Code and definitions shared by the engine and game modules |
| `Android/` | Android launcher, native engine, touch controls, packaging scripts and mobile assets |
| `Tools/` | Build helpers, Server Creator, local split-screen and optional dialogue tools |
| `ThirdParty/` | Desktop dependencies |

## Windows

The following command uses the i686 compiler, GNU make and shell utilities from the extracted toolchain. Adjust the path if you extracted it elsewhere.

```powershell
.\Tools\Build-Windows.ps1 -ToolchainBin 'C:\w64devkit\bin'
```

The helper builds the QVM compiler and assembler from `Engine/tools/`, reads the module file lists from the existing batch files, then compiles the client and dedicated server. The legacy batch entry points expect an older compiler installation. For a modules-only rebuild, put the toolchain's `bin` directory on PATH and run `.\Tools\Build-VMs.ps1`.

| Output | Destination in your Windows test installation |
| --- | --- |
| `Build/Release-mingw32-x86/ZEQ2-Ascendant.exe` | `ZEQ2-Ascendant.exe` |
| `Build/Release-mingw32-x86/ZEQ2Dedicated.exe` | `ZEQ2AscendantDedicated.exe` |
| `Build/ZEQ2/vm/game.qvm`, `cgame.qvm`, `ui.qvm` | `ZEQ2/vm/` |

Keep the supplied DLLs next to the game executables. The build script leaves your installation untouched.

## Android

Use **JDK 17**, **Python 3.11** and the [Android SDK command-line tools](https://developer.android.com/tools/sdkmanager). The Gradle 7.5 wrapper is included. Set `JAVA_HOME` and `ANDROID_SDK_ROOT` to your actual directories. Install the listed packages with SDK Manager or the command below. The project targets SDK 30 and uses the newer Build Tools 36 for APK alignment and signing.

```powershell
$env:JAVA_HOME = 'C:\jdk-17'
$env:ANDROID_SDK_ROOT = "$env:LOCALAPPDATA\Android\Sdk"
$env:PATH = "$env:JAVA_HOME\bin;$env:PATH"
& "$env:ANDROID_SDK_ROOT\cmdline-tools\latest\bin\sdkmanager.bat" "platforms;android-30" "build-tools;30.0.3" "build-tools;36.0.0" "ndk;23.2.8568313" "cmake;3.22.1"
```

Run this in the repository root after generating the QVMs. The first build needs internet access to resolve dependencies and can take several minutes.

```powershell
py -3.11 Android\tools\build_android.py 'C:\GameData\ZEQ2'
```

The helper runs Gradle, builds ARMv7 and ARM64 libraries, packs the game with your new modules and checks the alignment of `Build\Android\ZEQ2-Ascendant-unsigned.apk`. The smaller APK beneath the Gradle project is only the launcher. See [Android/BUILD.txt](Android/BUILD.txt) for manual steps.

### Sign a personal build

Use a private key of your own. If you already have one, skip the first command and change the key path and alias. The tools prompt for passwords. Keep the key and its backup outside the repository.

```powershell
keytool -genkeypair -keystore "$HOME\ascendant-local.p12" -storetype PKCS12 -alias local -keyalg RSA -keysize 2048 -validity 10000
$tools = "$env:ANDROID_SDK_ROOT\build-tools\36.0.0"
& "$tools\apksigner.bat" sign --ks "$HOME\ascendant-local.p12" --ks-key-alias local --out Build\Android\Ascendant-local.apk Build\Android\ZEQ2-Ascendant-unsigned.apk
& "$tools\apksigner.bat" verify --verbose Build\Android\Ascendant-local.apk
& "$tools\zipalign.exe" -c -P 16 4 Build\Android\Ascendant-local.apk
```

Use a separate test device or emulator. The default application ID matches the official release, and a different signing key cannot update that installation. See Android's [signing guide](https://developer.android.com/studio/publish/app-signing) and [APK verification commands](https://developer.android.com/tools/apksigner).

## Release provenance

The starting point was the pair of source archives published with [v1.0.0](https://github.com/BlazeD-ggs/ZEQ2Ascendant/releases/tag/v1.0.0). Their [checksums](https://github.com/BlazeD-ggs/ZEQ2Ascendant/releases/download/v1.0.0/SHA256SUMS.txt) refer to those original downloads. The original tag predates this source import.

This import restores the Windows icon and missing compilation helpers, preserves the x86 assembly reference to `callMask` under GCC 12, and adds build scripts and license notices. Android uses a verified Gradle 7.5 wrapper with Google Maven and Maven Central. The checkout omits upstream game packs, the disabled Icarus target, unrelated Xcode projects, optional Windows DLLs, unused FFmpeg and Vulkan binaries and upstream submodule metadata.

## Local checks

Run these from the repository root with Python 3.11 and the same MinGW tools on PATH. The dialogue tests use local mock responses.

```powershell
python -B -m unittest discover -s Tools/AscendantLLMBridge -p test_bridge_languages.py
New-Item -ItemType Directory -Force -Path Build | Out-Null
gcc.exe -std=gnu99 -O2 -ffunction-sections -fdata-sections Tools/Tests/br_storm_test.c Game/Game/bg_misc.c Shared/q_math.c Shared/q_shared.c '-Wl,--gc-sections' -lm -o Build/storm-test.exe
.\Build\storm-test.exe
```

## Credits

ZEQ2 Ascendant builds on ZEQ2-Lite and the id Tech 3 engine. See [COPYING.txt](COPYING.txt), the [Android license](Android/q3e-base/LICENSE), [additional notices](licenses/) and the notices in individual source directories. The Windows package includes `CREDITS_AND_LICENSES.txt` for the distribution.
