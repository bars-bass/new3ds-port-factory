# быстрый круг проверки: сборка, упаковка, запуск. ./run.sh СЕКУНД [флаги]; картинки – build/play.png
cd "$(dirname "$0")"; S=${1:-25}; shift; DBG=1 JOBS=10 timeout 100 python build.py > build/b.txt 2>&1 || { tail -12 build/b.txt | cut -c1-400; exit 1; }
timeout 50 python cia.py 3ds ${MEM---178} > build/c.txt 2>&1 || { tail -4 build/c.txt; exit 1; }
AUTO=${AUTO-race} FLAGS="video_falso.on $*" timeout $((S + 50)) python play.py $S 3ds | cut -c1-300
grep -a "КАДРЫ\|GL: х\|СНИМОК\|DESTINO\|картинка\|незнаком" build/run.txt | cut -c1-230 | awk '!/КАДРЫ/ || ++n % 5 == 0' | tail -${T:-40}
