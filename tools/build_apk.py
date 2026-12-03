#!/usr/bin/env python3
"""Cross-compile and package the game-only Android APK without Gradle.

Needs an Android SDK with build-tools, platforms/android-36 and an NDK
(`sdkmanager --install 'ndk;28.2.13676358'`), a JDK, and glslangValidator.
NativeActivity loads libvoxelforge.so, whose android_main() unpacks the shipped
asset pack and runs the game.

Usage: python3 tools/build_apk.py [--abi arm64-v8a|x86_64] [--out APK]
                                  [--version-code N] [--version-name NAME]
                                  [--keep-stage]

Phones are arm64-v8a; x86_64 is for the emulator. Everything is written under
build-android/ (--work). The APK is signed with ~/.android/debug.keystore, good
for installing on your own device; for a release set VF_KEYSTORE,
VF_KEY_ALIAS and VF_KEYSTORE_PASS. Keep the key: an update signed with another
one cannot be installed over the old app without removing it and its saves.
"""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SDK = Path(os.environ.get("ANDROID_SDK_ROOT") or Path.home() / "Android" / "Sdk")
# The NDK's libvulkan has the Vulkan 1.3 calls the renderer makes from API 33.
MIN_API = 33
TARGET_API = 36
MANIFEST = f"""<?xml version="1.0" encoding="utf-8"?>
<manifest xmlns:android="http://schemas.android.com/apk/res/android"
          package="{{package}}"
          android:versionCode="{{code}}" android:versionName="{{name}}">
  <uses-sdk android:minSdkVersion="{MIN_API}" android:targetSdkVersion="{TARGET_API}"/>
  <uses-feature android:name="android.hardware.vulkan.version" android:version="0x403000"
                android:required="true"/>
  <uses-feature android:name="android.hardware.touchscreen" android:required="false"/>
  <application android:label="Castaway" android:hasCode="false" android:appCategory="game"{{debuggable}}>
    <activity android:name="android.app.NativeActivity"
              android:label="Castaway"
              android:screenOrientation="sensorLandscape"
              android:theme="@android:style/Theme.NoTitleBar.Fullscreen"
              android:enableOnBackInvokedCallback="false"
              android:exported="true"
              android:configChanges="orientation|keyboard|keyboardHidden|navigation|screenSize|smallestScreenSize|screenLayout|uiMode|density|fontScale|locale|layoutDirection">
      <meta-data android:name="android.app.lib_name" android:value="voxelforge"/>
      <intent-filter>
        <action android:name="android.intent.action.MAIN"/>
        <category android:name="android.intent.category.LAUNCHER"/>
      </intent-filter>
    </activity>
  </application>
</manifest>
"""


def run(cmd, **kwargs):
    print("+", " ".join(str(x) for x in cmd), flush=True)
    return subprocess.run([str(x) for x in cmd], check=True, **kwargs)


def output(cmd):
    return run(cmd, capture_output=True, text=True).stdout


def find_ndk():
    env = os.environ.get("ANDROID_NDK_HOME")
    installed = [Path(env)] if env else sorted((SDK / "ndk").glob("*"), reverse=True)
    for ndk in installed:
        # a broken download leaves a folder without the toolchain
        if (ndk / "build/cmake/android.toolchain.cmake").is_file():
            return ndk
    raise SystemExit(f"no usable NDK in {env or SDK / 'ndk'}: "
                     "sdkmanager --install 'ndk;28.2.13676358'")


def find_build_tools():
    root = SDK / "build-tools"
    versions = sorted((p for p in root.glob("[0-9]*") if (p / "aapt2").is_file()),
                      key=lambda p: [int(n) for n in p.name.split("-")[0].split(".")])
    if not versions:
        raise SystemExit(f"no build-tools in {root}")
    return versions[-1]


def signing_args():
    """apksigner arguments for the release key if one is named, else the
    standard Android debug key (created when missing)."""
    release = os.environ.get("VF_KEYSTORE")
    if release:
        alias = os.environ.get("VF_KEY_ALIAS")
        if not alias or "VF_KEYSTORE_PASS" not in os.environ:
            raise SystemExit("VF_KEYSTORE needs VF_KEY_ALIAS and VF_KEYSTORE_PASS")
        # env: keeps the password out of the process list and this log
        return ["--ks", release, "--ks-key-alias", alias,
                "--ks-pass", "env:VF_KEYSTORE_PASS"]
    keystore = Path.home() / ".android" / "debug.keystore"
    if not keystore.exists():
        keystore.parent.mkdir(parents=True, exist_ok=True)
        run(["keytool", "-genkeypair", "-keystore", keystore,
             "-alias", "androiddebugkey", "-keyalg", "RSA", "-keysize", "2048",
             "-validity", "10000", "-storepass", "android", "-keypass", "android",
             "-dname", "CN=Android Debug,O=Android,C=US"])
    return ["--ks", keystore, "--ks-key-alias", "androiddebugkey",
            "--ks-pass", "pass:android", "--key-pass", "pass:android"]


def check_library(llvm, so):
    """The two things whose absence only shows as a crash at launch."""
    symbols = output([llvm / "llvm-nm", "-D", "--defined-only", so])
    for entry in ("ANativeActivity_onCreate", "android_main"):
        if not any(line.split()[-1] == entry for line in symbols.splitlines()):
            raise SystemExit(f"{so.name} does not export {entry}")
    headers = output([llvm / "llvm-readelf", "-lW", so])
    loads = [line.split() for line in headers.splitlines() if line.split()[:1] == ["LOAD"]]
    if not loads or any(int(f[-1], 16) < 0x4000 for f in loads):
        raise SystemExit(f"{so.name} is not 16 KB page aligned")


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--abi", default="arm64-v8a", choices=["arm64-v8a", "x86_64"])
    ap.add_argument("--work", default=str(ROOT / "build-android"))
    ap.add_argument("--out", help="default: <work>/castaway-<abi>.apk")
    ap.add_argument("--version-code", type=int, default=1,
                    help="raise it for every update you hand out")
    ap.add_argument("--version-name", default="1.0")
    ap.add_argument("--package", default="com.voxelforge.castaway",
                    help="Android package id; a different one installs next to the "
                         "normal app instead of replacing it (its own files and saves)")
    ap.add_argument("--debuggable", action="store_true",
                    help="let `adb shell run-as` reach the app's files (never for a release)")
    ap.add_argument("--keep-stage", action="store_true",
                    help="keep this build's staging folder (about 450 MB) for inspection")
    args = ap.parse_args()

    ndk = find_ndk()
    bt = find_build_tools()
    platform = SDK / "platforms" / f"android-{TARGET_API}" / "android.jar"
    if not platform.is_file():
        raise SystemExit(f"missing {platform}")
    llvm = next((ndk / "toolchains/llvm/prebuilt").glob("*")) / "bin"
    signing = signing_args()
    print(f"NDK: {ndk}\nbuild-tools: {bt}\nplatform: {platform}", flush=True)

    work = Path(args.work).resolve()
    build = work / f"cmake-{args.abi}"
    run(["cmake", "-S", ROOT, "-B", build, "-G", "Ninja",
         "-DCMAKE_BUILD_TYPE=Release",
         "-DCMAKE_TOOLCHAIN_FILE=" + str(ndk / "build/cmake/android.toolchain.cmake"),
         f"-DANDROID_ABI={args.abi}", f"-DANDROID_PLATFORM=android-{MIN_API}",
         "-DVF_MOBILE=ON", "-DVF_SPATIAL_AUDIO=OFF",
         "-DFETCHCONTENT_BASE_DIR=" + str(work / f"deps-{args.abi}")])
    run(["ninja", "-C", build, "voxelforge"])

    # a new folder every time, so nothing old can slip into the package
    stage = Path(tempfile.mkdtemp(prefix="stage-", dir=work))
    lib = stage / "libvoxelforge.so"
    run([llvm / "llvm-strip", "--strip-unneeded", "-o", lib,
         build / "libvoxelforge.so"])
    check_library(llvm, lib)

    # The pack goes to assets/pack inside the APK, with the shaders this very
    # build compiled.
    assets = stage / "assets"
    run([sys.executable, ROOT / "tools/package_android.py", "--out", assets,
         "--shaders", build / "shaders"])
    manifest = stage / "AndroidManifest.xml"
    manifest.write_text(MANIFEST.format(
        code=args.version_code, name=args.version_name, package=args.package,
        debuggable=' android:debuggable="true"' if args.debuggable else ""))

    unsigned = stage / "unsigned.apk"
    run([bt / "aapt2", "link", "-o", unsigned, "-I", platform,
         "--manifest", manifest, "-A", assets])
    # NativeActivity loads libvoxelforge.so from lib/<abi>/.
    with zipfile.ZipFile(unsigned, "a", zipfile.ZIP_DEFLATED) as z:
        z.write(lib, f"lib/{args.abi}/libvoxelforge.so")

    aligned = stage / "aligned.apk"
    run([bt / "zipalign", "-f", "-P", "16", "4", unsigned, aligned])

    out = Path(args.out).resolve() if args.out else work / f"castaway-{args.abi}.apk"
    out.parent.mkdir(parents=True, exist_ok=True)
    run([bt / "apksigner", "sign", *signing, "--out", out, aligned])
    run([bt / "apksigner", "verify", "--print-certs", out])
    run([bt / "zipalign", "-c", "-P", "16", "4", out])
    print(f"APK: {out} ({out.stat().st_size / (1024 * 1024):.1f} MiB)")
    # Only this run's own folder, and only after a good build: a failed one
    # keeps it so there is something to look at.
    if args.keep_stage:
        print(f"staging folder kept: {stage}")
    else:
        shutil.rmtree(stage)


if __name__ == "__main__":
    main()
