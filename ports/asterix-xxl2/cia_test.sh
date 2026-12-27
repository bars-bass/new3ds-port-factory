# ciafull.sh ИГРА ПАПКА_ДЕМО ELB СЕКУНД ФЛАГИ – полный CIA (файлы внутри): проба с авто-кнопками, потом чистый, он и остаётся в build/release
cd "$(dirname "$0")/../.."; export PYTHONUTF8=1 GAME=$1; D=gamedata/$2; Z=build/azahar-$1; S=$Z/user/sdmc/3ds/$1; N=build/release/$1-demo.cia
mkdir -p $Z/off; for x in game GameModule.elb; do [ -e $S/$x ] && mv $S/$x $Z/off/; done; rm -rf $S/save
for m in auto clean; do
  F="$5"; T=$4; [ $m = clean ] && F="" && T=22
  CC_EXTRA="$F" python -X utf8 common/win32/n3ds.py build/$1 4 > build/$1/n3.log 2>&1 || { tail -5 build/$1/n3.log; exit 1; }
  python -X utf8 common/win32/cia.py build/$1 $D $D/$3 $N 2>&1 | tail -2
  python -X utf8 - "$Z" "$N" <<'P'
import sys, time; from pathlib import Path; sys.path.insert(0, 'tools'); from quiet import quiet, hidden
z = Path(sys.argv[1]).resolve(); src = Path(sys.argv[2]).resolve(); quiet(z / 'user/config/qt-config.ini'); p = hidden([str(z / 'azahar.exe'), '-i', str(src)], z); t = time.time(); was = -1
sz = lambda: sum(f.stat().st_size for f in (z / 'user/sdmc/Nintendo 3DS').rglob('*.app'))
while p.poll() is None and time.time() - t < 90:
    time.sleep(3); n = sz()
    if n == was and n > src.stat().st_size * .97 and time.time() - t > 9: break
    was = n
print(f'установлено {sz() >> 20} МБ за {time.time() - t:.0f} с'); p.poll() is None and p.kill()
P
  rm -f build/$1/n3ds/snap_*; grep -q XX build/$1/n3.log; CIA=1 NOCOPY=1 AZAHAR=$Z DATA=$D MODULE=$D/$3 timeout $(($T + 30)) python -X utf8 common/win32/emu.py build/$1 $T 50 > build/$1/e.log 2>&1
  f=build/$1/n3ds/run.txt; cp $f build/$1/full-$m.txt; echo "== $1 $m: на SD лежит: $(ls $S | grep -v snap | tr '\n' ' '); текстур не поместилось $(grep -ac 'нет памяти под' $f)"; grep -a 'память приложения\|СБОЙ\|СТОП\|ОШИБ\|скорость\|LVL002.LVL\|LVL001.LVL\|память: нет\|done' $f | tail -9 | cut -c1-150
  tools/_venv/Scripts/python ports/asterix-xxl2/sheet.py build/$1/sheet-$m.png build/$1/n3ds/snap_*.png
done; ls -la $N
