# MAME2118 — agent / developer notes

MAME2118 is a fork of **MAME4droid (0.139u1)** by David Valdeita (Seleuco),
a port of MAME 0.139. It emulates the arcade games supported by MAME 0.139
(8000+ ROMs). It is an emulator only — **no ROMs or copyrighted material in
this repo**. License: GPL / MAME license (see `README.md`); Seleuco and
MAME-team attribution must be retained in any redistribution.

## Remotes and branches

- `origin` = fork: https://github.com/orazal12/MAME4droid-0.139u1-
- `upstream` = https://github.com/seleuco/MAME4droid-0.139u1-
- Work on branches off `master` (e.g. `mame2118`); sync from
  `upstream/master` regularly. Do not rewrite upstream history.

## What this repo is (and is not)

This repo is the **Android frontend only**:

- `app/src/main/java/com/seleuco/mame4droid/` — 35 Java files: launcher
  activity (`MAME4droid.java`), `Emulator.java` (JNI API + video/audio
  callbacks), `helpers/` (Main/Dialog/Prefs/SAF), `input/` (gamepads,
  touch, iCade, tilt), `prefs/` (settings activities), `views/` (GL/SW
  emulator views), `NetPlay.java`, `FileExplorer.java`.
- `app/src/main/jni/` — small JNI shim only (`mame2118-jni.c`,
  `Android.mk`, `com_seleuco_mame4droid_Emulator.h`). At runtime the shim
  `dlopen`s the core library and wires callback function pointers into it.
- `app/src/main/jniLibs/{armeabi-v7a,arm64-v8a}/libMAME2118.so` — **prebuilt
  MAME 0.139u1 core binaries**. The core C source is NOT here; it lives in
  the separate `seleuco/MAME4droid_Native` repo. Rebuilding the core
  requires that repo.
- `app/src/main/res/` — layouts, drawables, themes, help assets.
- `app/src/main/assets/*.htm` — in-app help pages.
- `app/src/main/res/raw/files.zip` — support data extracted on first run
  (Category.ini, hiscore.dat, cheats, ctrlr configs, docs/). Binary zip;
  leave untouched unless regenerating the whole file.

## Architecture

```
Launcher (MAME4droid activity, leanback-capable)
  -> Emulator.java  System.loadLibrary("mame2118-jni")
  -> libmame2118-jni.so (jni shim, this repo)
       dlopen("libMAME2118.so")            (prebuilt core)
       FindClass("com/seleuco/mame4droid/Emulator") + Java_* native methods
       passes video/audio/pad/netplay/SAF callbacks INTO the core
  -> libMAME2118.so (MAME 0.139u1 core, prebuilt)
```

**Load-bearing identifiers:** the prebuilt core `.so` calls back into the
Java class `com.seleuco.mame4droid.Emulator` and the shim registers
`Java_com_seleuco_mame4droid_Emulator_*` methods. Rebranding the Java
package/class therefore requires rebuilding the core in
`MAME4droid_Native` with matching names — see Branding status, phase 2.

## Build

Requirements (from `app/build.gradle` + wrapper):

- Android SDK platform 34 + build-tools; `compileSdk`/`targetSdk` 34
- NDK **21.3.6528147** (`ndkVersion` in `app/build.gradle`) — only needed
  to rebuild the small JNI shim; the core `.so` files are prebuilt
- AGP 8.1.1, Gradle **8.0** wrapper (`gradle/wrapper/`)
- **JDK 17** to run Gradle 8.0 / AGP 8.1.1

Current dev machine state (2026-12-16): JDK 21 (`JAVA_HOME`) and JDK 25
installed (both too new for the Gradle 8.0 wrapper — see BUG-001), no
Android SDK found at the standard locations (`ANDROID_HOME` unset).
Install JDK 17, set `JAVA_HOME` to it, then install SDK components
(build-tools is not pinned in `build.gradle`; `34.0.0` matching
compileSdk 34 is the safe bet):

```
sdkmanager --licenses
sdkmanager "platforms;android-34" "build-tools;34.0.0" "platform-tools" "ndk;21.3.6528147"
```

Then create `local.properties` with `sdk.dir=...` (not committed), then:

```
.\gradlew.bat assembleDebug        # Windows
.\gradlew.bat assembleRelease      # release APK (no minify, see build.gradle)
adb install -r app\build\outputs\apk\debug\*.apk
```

`build.sh` (`../android-ndk-r10c/ndk-build`) and `jni/jni.sh` (`javah …`)
are obsolete upstream leftovers — do not use them.

## Target device: TV box (rk322x_box)

Reference hardware (owner's box, photo 2026-12-15): Rockchip rk322x
(quad Cortex-A7, Mali-450), 2 GB RAM, Android TV (`rk322x_box`), leanback
launcher + gamepad features declared in the manifest, Bluetooth/USB pads.

Hard constraints for changes:

- **Keep `armeabi-v7a`** in `abiFilters` — RK322x is 32-bit only;
  `arm64-v8a` builds will not load there.
- **Keep `android:installLocation="preferExternal"`** and
  `minSdkVersion 9`; keep the `LEANBACK_LAUNCHER` category + banner.
- ROMs live on external storage / pendrive; the ROM folder is
  user-configurable (Settings → Change ROMs path, SAF on Android 10+).
  **Storage paths are intentionally unchanged from upstream**
  (`/sdcard/MAME4droid/` legacy default in `MainHelper`) — owner decision;
  do not rebrand storage paths without a migration plan.
- Expect slowdowns on 90s/heavy titles (OutRun, MK series, large NeoGeo)
  on this CPU — upstream README warnings apply, stronger here.
  Lightweight 80s/early-90s titles are the sweet spot.

## ROMs

Only the **MAME 0.139u1 ROM set** works. Internal ROM filenames inside
each zip must match the 0.139u1 definitions exactly (name + CRC) —
dumps under newer names from newer MAME sets will not load. Zips are flat
(lowercase `<shortname>.zip`) in the configured ROMs folder. CHD games
are not supported by this core. NeoGeo games need `neogeo.zip` (BIOS) in
the same folder; PlayChoice games need `playch10.zip`.

## Conventions

- Minimal diffs; this is a vendored upstream fork — avoid drive-by
  reformatting of Java/C files.
- Keep GPL/MAME license headers and Seleuco/MAME-team credits.
- No AndroidX / support-library imports in the Java sources today
  (framework API only) — keep it that way unless upgrading deliberately.
- There are **no automated tests** in this repo. Verify on a real device
  (see Testing). `gradlew lint` is available.
- Commit subjects: conventional style used upstream (`fix:`, `rebrand:` …)
  is fine; keep branding and bugfix changes in separate commits.

## Branding status (MAME4droid → MAME2118)

Phase 1 — user-visible branding (**done** on branch `mame2118`):
`app_name`, launcher/settings/help labels, `Theme.MAME2118*` styles,
APK base name (`MAME2118-<version>.apk`), in-app help pages, README and
privacy policy product name, dialog/toast strings, JNI shim module
`mame2118-jni` (`Android.mk` + `moduleName` + `loadLibrary` + log tags),
core library file `libMAME2118.so` (jniLibs + shim `dlopen` string).

Intentionally **not** rebranded yet (phase 2 — needs native core rebuild
in `MAME4droid_Native` + coordinated changes everywhere):

- Java package / `namespace` / `applicationId` `com.seleuco.mame4droid`
- Launcher class `MAME4droid`, JNI `FindClass` string and
  `Java_com_seleuco_*` function names, header filename
- `Android/data/com.seleuco.mame4droid/...` data paths (derive from
  applicationId)
- Version bump from upstream `1.16.9` (code 61) to MAME2118 versioning

## Known issues / bug list

- **BUG-001 (build blocker):** Gradle 8.0 wrapper cannot run on JDK 21/25
  present on the dev machine (`JAVA_HOME` = JDK 21). Fix: install JDK 17,
  or upgrade wrapper to Gradle 8.5+ compatible with newer JDKs (test the
  full build after).
- Release signing is wired to `MAME2118_KEYSTORE_FILE` /
  `MAME2118_KEYSTORE_PASSWORD` / `MAME2118_KEY_ALIAS` /
  `MAME2118_KEY_PASSWORD` env vars; without them release builds remain
  **unsigned** (use one permanent keystore — switching keys forces a
  reinstall on the box). `archivesBaseName` is deprecated in AGP 8 —
  verify actual APK output filenames on the first successful build.
- **BUG-002 (fixed on `mame2118`):** on Android 10+ the app showed
  `DIALOG_NEW_MAME` — an upsell dialog sending users to Seleuco's separate
  MAME 0.261 app on Google Play (`market://details?id=com.seleuco.mame4d2024`)
  instead of starting. Trigger and dead dialog code removed for this
  standalone fork (no Play Store on TV boxes).
- Storage permissions: legacy `READ` (maxSdk 32) / `WRITE` (maxSdk 28)
  declarations + SAF fallback on newer Android; the runtime permission is
  only requested on API 23–28, and a picker-less API 30+ TV falls back to
  the media folder instead of exiting. Revisit when raising targetSdk
  behaviour.
- Deferred (need build/device verification): Gradle/AGP upgrade for JDK 21
  (JDK 17 path documented under Build), GL crop-update caching, alt-GL
  texture allocation, SAF `Hashtable` → `HashMap`, background-thread
  `files.zip` extraction, armeabi-only TV product flavor.
- Help pages contain historical MAME4droid-era notes; `res/raw/files.zip`
  internals are upstream data files (branding inside is upstream's).
- `PRIVACY_POLICY.md` contact/signature is still the original author's —
  update when the fork has its own contact.

## Testing checklist (TV box, rk322x)

1. Install APK; launcher (leanback) shows **MAME2118** name + banner.
2. First run creates the installation folder structure without errors,
   with no Play Store upsell dialog.
3. Set ROMs path to the pendrive/SD folder (or SAF-grant it); game list
   populates; D-pad navigates the list with the TV remote.
4. Launch light titles (e.g. Pac-Man, 1942) and a NeoGeo title
   (needs `neogeo.zip`); check video, sound, gamepad input, exit to menu.
5. Launch a heavy title (e.g. OutRun / MK) only to confirm it starts —
   slowdown on RK322x is expected, crashes/hangs are bugs.
6. Rotate/resize (portrait/landscape settings), netplay off by default.
