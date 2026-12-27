#!/bin/bash
# Прогон на ПК без картинки: run.sh [секунд] [подробность] [клавиши.txt]
r=$(cd "$(dirname "$0")/../.." && pwd -W 2>/dev/null || pwd); G=$r/gamedata/asterix-xxl
exec timeout $((${1:-10} + 15)) "$r/build/xxl/pc/game.exe" "$G/disc/GameModule.elb" "$G/game" "$r/build/xxl/save" 60abce "${1:-10}" "${2:-0}" $3
