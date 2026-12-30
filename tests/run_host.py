"""Compile and run the firmware's portable units with a host C++ compiler."""
import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / ".build" / "host"
SOURCES = ("IPixelProtocol", "GraphicsEngine", "FontManager", "TextStyle", "NativeText", "ConfigBackup", "ClockScreen",
           "TextScreen", "TimeScreen", "CompositeScreen", "NotificationData", "WeatherData", "WeatherScreen", "WeatherFallback", "ScreenManager", "PlaylistManager", "ConfigValidation")


def validate_timezone():
    import datetime
    config = (ROOT / "firmware/ConfigManager.h").read_text(encoding="utf-8")
    tz = re.search(r'char tz\[\d+\] = "([^"]+)"', config).group(1)
    import time
    if hasattr(time, "tzset"):
        previous = os.environ.get("TZ")
        os.environ["TZ"] = tz
        time.tzset()

        def convert(date):
            return time.strftime("%H:%M:%S", time.localtime(date.timestamp()))
    else:
        from dateutil.tz import tzstr
        zone = tzstr(tz, posix_offset=True)

        def convert(date):
            return date.astimezone(zone).strftime("%H:%M:%S")
    try:
        cases = {
            "2026-03-29T00:59:59": "01:59:59",
            "2026-03-29T01:00:00": "03:00:00",
            "2026-10-25T00:59:59": "02:59:59",
            "2026-10-25T01:00:00": "02:00:00",
        }
        for utc, expected in cases.items():
            date = datetime.datetime.fromisoformat(utc).replace(tzinfo=datetime.timezone.utc)
            assert convert(date) == expected, (utc, convert(date), expected)
    finally:
        if hasattr(time, "tzset"):
            if previous is None:
                os.environ.pop("TZ")
            else:
                os.environ["TZ"] = previous
            time.tzset()
    print("POSIX TZ, začátek a konec letního času v Praze: OK")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxx", default=os.environ.get("CXX", "c++"))
    parser.add_argument("--arduino-json", type=Path, default=ROOT / ".pio/libdeps/esp32/ArduinoJson/src")
    args = parser.parse_args()
    OUT.mkdir(parents=True, exist_ok=True)
    exe = OUT / ("gateway-tests.exe" if os.name == "nt" else "gateway-tests")
    subprocess.run([args.cxx, "-std=c++17", "-Wall", "-Wextra", "-Werror",
                    "-I", str(ROOT / "firmware"), "-isystem", str(args.arduino_json),
                    str(ROOT / "tests/host.cpp"),
                    *(str(ROOT / "firmware" / (name + ".cpp")) for name in SOURCES),
                    "-o", str(exe)], check=True)
    test_env = os.environ.copy()
    compiler = shutil.which(args.cxx)
    if os.name == "nt" and compiler:
        test_env["PATH"] = str(Path(compiler).parent) + os.pathsep + test_env.get("PATH", "")
    subprocess.run([str(exe)], check=True, env=test_env)
    validate_timezone()
    for filename, tag, extension in (("WebPage", "WEB", "html"), ("WebStyle", "CSS", "css"), ("WebScript", "JS", "js")):
        content = (ROOT / "firmware" / (filename + ".h")).read_text(encoding="utf-8")
        (OUT / ("app." + extension)).write_text(content.split('R"' + tag + '(', 1)[1].rsplit(')' + tag + '"', 1)[0], encoding="utf-8")
    print("Webové zdroje testu:", OUT)


if __name__ == "__main__":
    main()
