#!/bin/bash
# Сборка: tools/build.sh platform-test [цель make]
root=$(cd "$(dirname "$0")/.." && pwd); name=$1; shift
dir="$root/ports/$name"; [ -f "$dir/Makefile" ] || dir="$root/common/$name"
kit="$root/../../devkitPro/msys2/usr/bin"
[ -x "$kit/make.exe" ] && export PATH="$PATH:$kit"
[ -f "$dir/tools/make_testlevel.py" ] && PYTHONUTF8=1 python "$dir/tools/make_testlevel.py" "$dir/romfs/levels/polygon.xlv"
[ -f "$dir/romfs/levels/polygon.xlv" ] && cp "$dir/romfs/levels/polygon.xlv" "$dir/tests/sdcard/mods/example/levels/bonus.xlv"
[ -f "$root/tools/audit_3ds.py" ] && [ -z "$SKIP_AUDIT" ] && { PYTHONUTF8=1 python "$root/tools/audit_3ds.py" "$dir" || exit 1; }
exec make -C "$dir" "${@:--j8}"
