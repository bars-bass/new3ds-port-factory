"""Routes, experiments, target packs and what counts as evidence."""
import copy, json, struct, tempfile, unittest
from pathlib import Path
import base
import evidence, strategy, target
from radar import Radar

FACTS = {'title': 'Old Shooter', 'year': 2003, 'platforms': ['ps2', 'pc'], 'genres': ['shooter'], 'fame': 20, 'needs': None, 'sources': ['https://example.org/a'], 'silent': []}
TOOLS = [base.tool(1, 'ps2recomp', 'recompiler', ['ps2'], ['code']), base.tool(2, 'old-shooter-decomp', 'game', ['ps2'], ['code'], games=['Old Shooter'], maturity='mature'), base.tool(3, 'libkit', 'sdk', ['code'], ['3ds'])]
PORTS = [base.port(1, 'Old Shooter', ['vita']), base.port(2, 'Old Racer', ['3ds'], originalPlatform='PlayStation 2')]
EMPTY = {'game': None, 'ways': {}, 'tools': [], 'silent': ['everything']}


def planned(site=None, facts=FACTS, to='new3ds', **more):
    data = strategy.collect(Radar(get=site), facts['title'], facts['platforms'], to) if site else EMPTY
    return strategy.plan(facts['title'], facts, to, data, **more)


class Strategy(unittest.TestCase):
    def test_several_routes_and_the_rebuilt_place_is_always_there(self):
        got = planned(base.Site(PORTS, TOOLS)); self.assertGreaterEqual(len(got), 4); self.assertTrue(any(not r['steps'] for r in got)); titles = ' '.join(r['title'] for r in got)
        for word in ('open port "Old Shooter"', 'old-shooter-decomp', 'ps2recomp'): self.assertIn(word, titles)
        worth = [round(strategy.WORTH(r['chance'])) for r in got]; self.assertEqual(worth, sorted(worth, reverse=True)); self.assertEqual([r['id'] for r in got], [f'R{i + 1}' for i in range(len(got))])

    def test_without_the_catalogue_there_are_still_routes(self): got = planned(); self.assertTrue(got); self.assertIsNotNone(strategy.scope_of(got[0]['chance']))
    def test_the_games_own_code_comes_first(self): got = planned(base.Site([], TOOLS[2:]), repo='https://github.com/a/b'); self.assertIn('own open code', got[0]['title']); self.assertGreater(got[0]['chance']['whole'], 60)

    def test_cheap_experiments_first_and_those_without_a_copy_before_the_others(self):
        for r in planned(base.Site(PORTS, TOOLS)):
            rows = [strategy.EXPERIMENTS['experiments'][e] for e in r['experiments']]; self.assertEqual(rows, sorted(rows, key=lambda x: (x['copy'], x['hours']))); self.assertEqual(r['experiments'][0], 'licence')

    def test_a_passed_experiment_raises_and_a_failed_attempt_lowers(self):
        r = next(r for r in planned(base.Site(PORTS, TOOLS)) if any(s['action'] == 'recompile' for s in r['steps'])); before = r['chance']['whole']
        for e in r['experiments']: r['results'][e] = {'result': 'pass'}
        job = {'stage': 'experiments', 'active': r['id'], 'attempts': [], 'measured': {}}; up = strategy.score(r, FACTS, 'new3ds', job)['chance']['whole']; self.assertGreater(up, before)
        self.assertLess(strategy.score(r, FACTS, 'new3ds', {**job, 'attempts': [{'route': r['id']}] * 2})['chance']['whole'], up)
        self.assertLess(strategy.score(r, FACTS, 'new3ds', {**job, 'measured': {'whole': {'power': 16, 'ram': 16}}})['chance']['whole'], up)

    def test_every_experiment_is_whole(self):
        d = strategy.EXPERIMENTS; used = set(d['always']) | {e for v in d['steps'].values() for e in v}; self.assertEqual(used, set(d['experiments']))
        for k, e in d['experiments'].items(): self.assertEqual(set(e), {'hours', 'copy', 'machine', 'settles', 'ask', 'how', 'kills'}, k)

    def test_scope(self): self.assertEqual([strategy.scope_of({'whole': w, 'demo': d}) for w, d in ((60, 80), (5, 50), (5, 10), (0, None))], ['whole', 'demo', None, None])


class Packs(unittest.TestCase):
    real = json.loads((base.ROOT / 'factory/targets/new3ds.json').read_text(encoding='utf-8'))
    def test_the_pack_of_this_repository_is_complete(self): self.assertEqual(target.problems(self.real), [])

    def test_what_is_missing_is_named(self):
        for path, word in ((('limits', 'ram_mb'), 'ram_mb'), (('smoke',), 'smoke'), (('decisions',), 'decisions'), (('emulator', 'does_not_prove'), 'does_not_prove'), (('families', 'ids'), 'families')):
            p = copy.deepcopy(self.real); d = p
            for k in path[:-1]: d = d[k]
            del d[path[-1]]; self.assertIn(word, ' '.join(target.problems(p)), path)
        p = copy.deepcopy(self.real); p['limits']['ram_mb']['source'] = 'I remember it'; self.assertTrue(any('source' in x for x in target.problems(p)))

    def test_a_draft_is_not_usable(self): p = {**self.real, 'status': 'draft'}; self.assertTrue(any('draft' in x for x in target.problems(p)))

    def test_a_rule_proves_itself(self):
        r = {'id': 'big-stack', 'family': 'F1', 'files': r'\.c$', 'pattern': r'char \w+\[\d{6,}\]', 'why': 'w', 'fix': 'f', 'bad': 'char b[1000000];', 'good': 'char b[100];'}
        self.assertEqual(target.rule_problems(r, ['F1']), []); self.assertTrue(target.rule_problems({**r, 'good': r['bad']}, ['F1'])); self.assertTrue(target.rule_problems({**r, 'bad': 'x'}, ['F1'])); self.assertTrue(target.rule_problems(r, ['F2']))

    def test_braces_of_a_command_stay(self): self.assertEqual(target.words(['python', '{x}', '{port}/a'], port='p')[1:], ['{x}', 'p/a'])


class Evidence(unittest.TestCase):
    def setUp(self): t = tempfile.TemporaryDirectory(); self.addCleanup(t.cleanup); self.d = Path(t.name)
    def test_a_flat_picture_shows_nothing(self): self.assertLess(evidence.shot(base.png(self.d / 'a.png', flat=True))[2], 16); self.assertGreater(evidence.shot(base.png(self.d / 'b.png'))[2], 100)

    def test_broken_pictures_are_refused(self):
        whole = Path(base.png(self.d / 'a.png')).read_bytes()
        for b in (b'', b'hello', whole[:60], whole[:-200], b'BM' + b'\0' * 60, b'\x89PNG\r\n\x1a\n' + struct.pack('>I4s', 13, b'IHDR')):
            p = self.d / 'x.png'; p.write_bytes(b)
            with self.assertRaises(ValueError): evidence.shot(p)

    def test_a_number_must_stand_in_the_log(self):
        p = self.d / 'l.txt'; p.write_text('worst 31.2 ms, 131.25, levels left: 0.', encoding='utf-8')
        self.assertEqual([evidence.number_in(p, n) for n in ('31.2', '1.25', '0', '31', '131.2')], [True, False, True, False, False])

    def test_what_must_not_be_published(self):
        (self.d / 'game.iso').write_bytes(b'x'); (self.d / 'a.txt').write_text('open C:\\Users\\' + 'someone\\game and write to someone' + '@example.com', encoding='utf-8'); (self.d / 'ok.c').write_text('int main(void) { return 0; }', encoding='utf-8')
        bad = ' '.join(evidence.unclean(self.d)); [self.assertIn(w, bad) for w in ('game.iso', 'home folder', 'mail')]; self.assertNotIn('ok.c', bad)
        self.assertNotIn('someone', evidence.redact('C:\\Users\\' + 'someone\\x'))


if __name__ == '__main__': unittest.main()
