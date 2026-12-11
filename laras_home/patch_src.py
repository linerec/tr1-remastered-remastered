import os
p = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'build_home.py')
s = open(p, encoding='utf-8').read()
s = s.replace("    A = read_level(os.path.join(GAME, '1', 'DATA', 'GYM.PHD'))", "    A = read_level(gym_src('GYM.PHD'))")
s = s.replace("    TA = read_trg(os.path.join(GAME, '1', 'DATA', 'GYM.TRG'), False)", "    TA = read_trg(gym_src('GYM.TRG'), False)")
s = s.replace("    idsA, layA = read_tex(os.path.join(GAME, '1', 'DATA', 'GYM.TEX'))", "    idsA, layA = read_tex(gym_src('GYM.TEX'))")
s = s.replace("    taken = {int(f.split('.')[0]) for f in os.listdir(os.path.join(GAME, '1', 'TEX'))",
              "    ours = set(json.load(open(os.path.join(HERE, 'backup', 'manifest.json')))['added_tex']) \\\n"
              "        if os.path.exists(os.path.join(HERE, 'backup', 'manifest.json')) else set()\n"
              "    taken = {int(f.split('.')[0]) for f in os.listdir(os.path.join(GAME, '1', 'TEX')) if f not in ours")
s = s.replace("def main():\n",
"def gym_src(name):\n"
"    \"\"\"The original GYM file: the backup made by install_home.py once the game holds our build.\"\"\"\n"
"    b = os.path.join(HERE, 'backup', name)\n"
"    return b if os.path.exists(b) else os.path.join(GAME, '1', 'DATA', name)\n\n\n"
"def main():\n", 1)
s = s.replace("import hashlib\n", "import hashlib\nimport json\n", 1)
open(p, 'w', encoding='utf-8').write(s)
