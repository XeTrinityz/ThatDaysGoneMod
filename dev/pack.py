"""Builds the release zip from build/release.

Run dev/build.ps1 -Preset release first. The zip unpacks into BendGame/Binaries/Win64.
Ultimate ASI Loader ships in it as winmm.dll.
"""

import hashlib
import io
import re
import sys
import urllib.request
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / "build" / "release"
SHARE = BUILD / "vcpkg_installed" / "x64-windows-static" / "share"
LICENSES = "plugins/ThatDaysGoneMod/licenses"
CACHE = ROOT / "build" / "ual"

# The loader build the mod was tested with. Its dinput8.dll ships as winmm.dll.
LOADER_ZIP = "https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases/download/v10.1.4/Ultimate-ASI-Loader_x64.zip"
LOADER_ZIP_SHA = "67f8e8e775b8144301e69c38139ac231bf496a4dcc766c12e48d864eda8608d3"
LOADER_DLL_SHA = "c4248c3cf49f2647d15a32d546cd30bfb5f572e5c95c80e62b0389baf8920d68"
LOADER_LICENSE = "https://raw.githubusercontent.com/ThirteenAG/Ultimate-ASI-Loader/v10.1.4/license"
LOADER_LICENSE_SHA = "ceca73c504e39084b0b80d2a437aea9988313d1915418d3c629c3e4a8313f5a1"

# Statically linked, so their notices ship with the binary. The last four come in with FreeType.
DEPENDENCIES = ("imgui", "minhook", "tomlplusplus", "nlohmann-json", "freetype", "libpng", "zlib", "bzip2", "brotli")

INSTALL = """That Days Gone Mod {version} for Days Gone (Steam)

1. Copy everything in this zip into Days Gone\\BendGame\\Binaries\\Win64
   You end up with winmm.dll next to DaysGone.exe, and plugins\\ThatDaysGoneMod.asi.
   If another mod already gave you an ASI loader, keep yours and copy only the plugins folder.
2. If you had Ironhorse, delete plugins\\Ironhorse.asi. The two can't run together.
3. Start the game. Press F1 to open the menu, or press both sticks in on a controller.

Settings and logs are kept in plugins\\ThatDaysGoneMod.
To remove the mod, delete plugins\\ThatDaysGoneMod.asi and the plugins\\ThatDaysGoneMod folder.
Delete winmm.dll too, unless another mod uses it.
"""


def version():
    text = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    match = re.search(r"project\(ThatDaysGoneMod VERSION (\d+\.\d+\.\d+)", text)
    if not match:
        sys.exit("No project version found in CMakeLists.txt")
    return match.group(1)


def kit():
    """The xtkit checkout the release build used, from its CMake cache."""
    cache = BUILD / "CMakeCache.txt"
    if not cache.is_file():
        sys.exit(f"{cache} is missing. Run dev/build.ps1 -Preset release first.")
    match = re.search(r"^XTKIT_DIR:PATH=(.+)$", cache.read_text(encoding="utf-8"), re.MULTILINE)
    if not match or not (Path(match.group(1)) / "LICENSE").is_file():
        sys.exit("The release build's xtkit folder wasn't found.")
    return Path(match.group(1))


def no_loader(asi):
    """A release never ships the hot load code, so a build that has it is refused."""
    cache = (BUILD / "CMakeCache.txt").read_text(encoding="utf-8")
    if re.search(r"^MOD_HOTLOAD:BOOL=(ON|TRUE|1)$", cache, re.MULTILINE | re.IGNORECASE):
        sys.exit("build/release was configured with MOD_HOTLOAD on. Nothing was packed.")
    if (asi.parent / "ThatDaysGoneModDev.asi").exists():
        sys.exit("build/release has ThatDaysGoneModDev.asi in it. Nothing was packed.")


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def fetch(url, expected):
    """Downloads once into build/ual and refuses anything that isn't the pinned file."""
    CACHE.mkdir(parents=True, exist_ok=True)
    path = CACHE / url.rsplit("/", 1)[1]
    if not path.exists():
        print(f"Downloading {url}")
        with urllib.request.urlopen(url, timeout=60) as response:
            path.write_bytes(response.read())
    data = path.read_bytes()
    if sha256(data) != expected:
        path.unlink()
        sys.exit(f"{path.name} isn't the pinned file. It was deleted, so nothing was packed.")
    return data


def loader():
    with zipfile.ZipFile(io.BytesIO(fetch(LOADER_ZIP, LOADER_ZIP_SHA))) as pack:
        dll = pack.read("dinput8.dll")
    if sha256(dll) != LOADER_DLL_SHA:
        sys.exit("dinput8.dll in the loader zip isn't the tested build.")
    return dll


def main():
    asi = BUILD / "ThatDaysGoneMod.asi"
    if not asi.is_file():
        sys.exit(f"{asi} is missing. Run dev/build.ps1 -Preset release first.")
    no_loader(asi)

    number = version()
    xtkit = kit()
    out = ROOT / "dist" / f"ThatDaysGoneMod-{number}.zip"
    out.parent.mkdir(exist_ok=True)

    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as archive:
        archive.writestr("winmm.dll", loader())
        archive.write(asi, "plugins/ThatDaysGoneMod.asi")
        archive.writestr("That Days Gone Mod - Install.txt", INSTALL.format(version=number).replace("\n", "\r\n"))
        archive.write(ROOT / "LICENSE", f"{LICENSES}/ThatDaysGoneMod.txt")
        archive.write(xtkit / "LICENSE", f"{LICENSES}/xtkit.txt")
        archive.writestr(f"{LICENSES}/UltimateASILoader.txt", fetch(LOADER_LICENSE, LOADER_LICENSE_SHA))
        for font_licence in sorted((xtkit / "assets" / "fonts").glob("OFL-*.txt")):
            archive.write(font_licence, f"{LICENSES}/{font_licence.name}")
        for dependency in DEPENDENCIES:
            notice = SHARE / dependency / "copyright"
            if not notice.is_file():
                sys.exit(f"{notice} is missing. Run dev/build.ps1 -Preset release first.")
            archive.write(notice, f"{LICENSES}/{dependency}.txt")

    print(f"{out} ({out.stat().st_size} bytes)")
    with zipfile.ZipFile(out) as archive:
        for name in archive.namelist():
            print(f"  {name}")


if __name__ == "__main__":
    main()
