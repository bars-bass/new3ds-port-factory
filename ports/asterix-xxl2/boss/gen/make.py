"""python ports/asterix-xxl2/boss/gen/make.py [КУДА] – код боссов XXL 2 (уровни 8–11) из программы PS2 поверх программы ПК -> boss.c и boss_table.txt.
Нужны: программа PS2 (gamedata/asterix-xxl2-ps2/SLES_530.60), программа ПК (gamedata/asterix-xxl2-demo) и готовый перевод build/xxl2/table.c. Python – tools/_venv (capstone)."""
import os, pickle, subprocess, sys
from pathlib import Path
here = Path(__file__).resolve().parent; root = here.parents[3]; os.chdir(root); sys.path.insert(0, str(here)); Path('build/boss').mkdir(parents=True, exist_ok=True)
from ps2 import hilo
pickle.dump(hilo(), open('build/boss/ps2_h.pkl', 'wb'))              # ссылки lui + addiu
from ps2pair import solve, votes
r = solve(verbose=0)[0]; pickle.dump((r, dict(votes)), open('build/boss/ps2_pairs.pkl', 'wb')); print('пар функций PS2 – ПК:', len(r))
sys.exit(subprocess.run([sys.executable, str(here / 'genboss.py'), *sys.argv[1:]]).returncode)
