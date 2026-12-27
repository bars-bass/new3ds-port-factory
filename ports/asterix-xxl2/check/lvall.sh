# lvall.sh СЕКУНД уровни… – каждый уровень запускается первым пунктом меню (своя GAME.KWN, остальное – жёсткие ссылки), по 4 сразу, без окна и звука
cd "$(dirname "$0")/../../.."; export PYTHONUTF8=1; T=$1; shift
declare -A G=([1]=52eedbf6 [2]=508ccd45 [3]=03286289 [4]=4276eac0 [6]=880aceb6 [7]=7d512661 [8]=3b29504c [9]=21de6c23 [10]=b35185aa [11]=1d4fd562)
one() { l=$1; W=build/ps2/lv_$l; rm -rf $W; cp -rl gamedata/asterix-xxl2-full $W; rm $W/GAME.KWN
  START="${G[$l]} 508ccd45 03286289" python - $W <<'P' || return
import sys; sys.path.insert(0,'ports/asterix-xxl2'); from pathlib import Path; import ps2; ps2.do_game(Path('gamedata/asterix-xxl2-demo'), Path('gamedata/asterix-xxl2-ps2'), Path(sys.argv[1]))
P
  FD=$W bash ports/asterix-xxl2/check/chkrun.sh lv$l $T > build/ps2/out_lv$l.txt; L=build/ps2/out_lv$l/log.txt
  { echo "=== уровень $l"; grep -a "файл .*LVL0*$l[\\]\|СОШЛ\|СБОЙ\|СТОП\|нет такой" $L | grep -v LLOC | cut -c1-150 | head -12; grep -a "входы" $L | rev | cut -c1-90 | rev; grep -a "читаю" $L | tail -1; grep -a "кадр" $L | tail -1; } > build/ps2/res_$l.txt; rm -rf $W; }
export -f one 2>/dev/null; i=0; for l in "$@"; do one $l & i=$((i+1)); [ $((i % 4)) = 0 ] && wait; done; wait; for l in "$@"; do cat build/ps2/res_$l.txt; done
