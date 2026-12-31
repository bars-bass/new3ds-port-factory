"""The texts and the data say the same: links lead somewhere, commands exist, tables match the files they describe."""
import json, re, subprocess, sys, unittest
from pathlib import Path
import base
import factory, strategy

SKILLS = base.ROOT / '.claude/skills'
OURS = [*(SKILLS / 'port-factory').glob('*.md'), *(SKILLS / 'port-3ds').glob('*.md'), base.ROOT / 'README.md', base.ROOT / 'CONTRIBUTING.md', base.ROOT / 'docs/tools.md', base.ROOT / 'docs/links.md']
read = lambda p: Path(p).read_text(encoding='utf-8')
data = lambda n: json.loads(read(base.ROOT / 'factory' / n))


class Docs(unittest.TestCase):
    def test_links_lead_somewhere(self):
        for p in OURS:
            for u in re.findall(r'\]\((?!https?:|#|mailto:)([^)\s]+)\)', read(p)): self.assertTrue((p.parent / u.split('#')[0]).exists(), f'{p.name}: {u}')

    def test_scripts_named_in_the_texts_exist(self):
        for p in OURS:
            for u in re.findall(r'\b(?:tools|common|docs)/[\w/-]+\.py\b', read(p)): self.assertTrue((base.ROOT / u).exists(), f'{p.name}: {u}')

    def test_the_stages_of_the_skill_are_those_of_the_tool(self):
        self.assertEqual(re.findall(r'^\| \d+ \| `(\w+)`', read(SKILLS / 'port-factory/SKILL.md'), re.M), factory.ORDER)
        for s in factory.STAGES.values(): self.assertTrue((SKILLS / 'port-factory' / s['chapter']).exists(), s['id'])

    def test_ends_and_permissions_are_explained(self):
        skill, auto = read(SKILLS / 'port-factory/SKILL.md'), read(SKILLS / 'port-factory/autonomy.md')
        for e in factory.ENDS: self.assertIn(f'| `{e}` |', skill)
        for k in data('permissions.default.json'):
            if k != 'version': self.assertIn(f'| `{k}` |', auto)

    def test_the_defaults_are_safe(self):
        d = data('permissions.default.json'); self.assertEqual([k for k, v in d.items() if v is True], ['commit']); self.assertEqual(d['copies'], {})

    def test_the_actions_of_routes_are_explained(self):
        for a in set(strategy.EXPERIMENTS['steps']) - {'port', 'graphics', 'assets'}: self.assertIn(f'| `{a}` |', read(SKILLS / 'port-factory/routes.md'))

    def test_open_games_name_their_licences(self):
        for g in data('open-games.json')['games']:
            for f in ('repo', 'data', 'licence', 'data_licence', 'platforms', 'year', 'sources'): self.assertTrue(g.get(f), f'{g["game"]}: {f}')

    def test_every_tool_explains_itself(self):
        for t in ('factory', 'strategy', 'radar', 'chance', 'target'): r = subprocess.run([sys.executable, str(base.ROOT / f'tools/{t}.py'), '--help'], capture_output=True, text=True, encoding='utf-8'); self.assertEqual((r.returncode, 'python tools/' in r.stdout), (0, True), t + r.stderr)


if __name__ == '__main__': unittest.main()
