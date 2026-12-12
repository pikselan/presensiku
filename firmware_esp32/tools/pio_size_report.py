# =====================================================================
#  tools/pio_size_report.py - human readable flash/RAM summary
# =====================================================================
#  Registered from platformio.ini via `extra_scripts`.
#  Runs after every build and prints firmware size against the board
#  limits so a growing binary never surprises anyone at upload time.
# =====================================================================
Import("env")  # noqa: F821 - provided by PlatformIO


def _human(n):
    for unit in ("B", "KB", "MB"):
        if n < 1024:
            return "%.1f %s" % (n, unit)
        n /= 1024.0
    return "%.1f GB" % n


def size_report(source, target, env):  # noqa: ARG001
    import os

    firmware = os.path.join(env.subst("$BUILD_DIR"), "firmware.bin")
    if not os.path.exists(firmware):
        print("[size] firmware.bin not found yet")
        return

    used = os.path.getsize(firmware)
    max_size = 0
    try:
        max_size = int(env.BoardConfig().get("upload.maximum_size", 0))
    except Exception:
        max_size = 0

    if max_size:
        pct = 100.0 * used / max_size
        print("")
        print("================ FIRMWARE SIZE ================")
        print("  flash : %-10s / %-10s (%.1f%%)" % (_human(used), _human(max_size), pct))
        print("===============================================")
        if pct > 90:
            print("  WARNING: firmware is >90% of the flash partition")
    else:
        print("[size] firmware.bin = %s" % _human(used))


env.AddPostAction("$BUILD_DIR/firmware.bin", size_report)  # noqa: F821
