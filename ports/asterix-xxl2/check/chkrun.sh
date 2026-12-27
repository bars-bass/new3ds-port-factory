# chkrun.sh ИМЯ СЕКУНД – проверочная сборка без картинки: стрелки вверх и A до 30 с, потом только A
cd "$(dirname "$0")/../../.."; F=${FD:-gamedata/asterix-xxl2-${D:-full}}; R=build/ps2/out_$1; mkdir -p $R/save
python - $R $2 <<'P'
import sys; o=[]; t=7.0
while t<float(sys.argv[2]):
    if t<30: o+=[(t,1020,1),(t+.25,1020,0)]
    o+=[(t+.6,1000,1),(t+.75,1000,0),(t+.9,1000,1),(t+1.05,1000,0)]; t+=1.6
open(sys.argv[1]+'/keys.txt','w').write('\n'.join('%.2f %i %d'%x for x in sorted(o)))
P
XXL_PAD=1 timeout $(($2+10)) build/xxl2chk/pc/game.exe $F/Gamemodule.elb $F $R/save 5ddc15 $2 0 $R/keys.txt > $R/log.txt 2>&1
grep -a "файл .*LVL\|СОШЛ\|СБОЙ\|СТОП\|нет такой" $R/log.txt | cut -c1-170 | head -60; echo "несовпадений: $(grep -ac СОШЛ $R/log.txt)"; tail -3 $R/log.txt | cut -c1-260
