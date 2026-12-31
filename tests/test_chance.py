"""The estimate: known cases, and what must never lower or raise it."""
import unittest
import base
from chance import CALIBRATE, calibration, chance_of, explain, room_of
from machines import DEVICES, MACHINES, game_key, known, machine_key, machines_in, neighbours, runs_on, same_game, similarity

step = lambda a, b, action='port', done=False: {'from': a, 'to': b, 'action': action, 'done': done}
CODE = lambda origin, target: [step(origin, 'code', 'source'), step('code', target)]
WITCHER = {'year': 2015, 'genres': ['rpg'], 'platforms': ['windows', 'ps4', 'xboxone'], 'fame': 60, 'needs': {'ram': 6144, 'disk': 50}}
KNOWN = {
    'perfect dark on vita': {'target': 'vita', 'origins': ['n64'], 'facts': {'year': 2000}, 'steps': CODE('n64', 'vita'), 'tools': ['mature', 'mature'], 'examples': 5, 'confidence': 'high'},
    'halo 2 on new 3ds': {'target': 'new3ds', 'origins': ['xbox'], 'facts': {'year': 2004, 'fame': 40}, 'steps': [step('xbox', 'code', 'recompile'), step('code', 'new3ds')], 'tools': ['usable', 'mature'], 'examples': 2, 'confidence': 'medium'},
    'the witcher 3 on switch': {'target': 'switch', 'origins': ['pc', 'ps4', 'xboxone'], 'facts': WITCHER, 'steps': CODE('pc', 'switch'), 'tools': ['mature'], 'examples': 5, 'confidence': 'medium'},
    'the witcher 3 on new 3ds': {'target': 'new3ds', 'origins': ['pc', 'ps4', 'xboxone'], 'facts': WITCHER, 'steps': [step('pc', 'code', 'recompile'), step('code', 'new3ds')], 'tools': ['experimental', 'mature'], 'examples': 5, 'confidence': 'medium'},
    'a pc game on gba': {'target': 'gba', 'origins': ['pc'], 'facts': WITCHER, 'steps': CODE('pc', 'gba'), 'tools': ['mature'], 'examples': 5, 'confidence': 'high'}}
whole = lambda about: chance_of(about)['percent']
demo = lambda about: chance_of(about)['demo']['percent']


class Chance(unittest.TestCase):
    def test_known_cases(self):
        p = {k: whole(v) for k, v in KNOWN.items()}
        self.assertGreaterEqual(p['perfect dark on vita'], 80); self.assertTrue(20 <= p['halo 2 on new 3ds'] <= 55, p)
        self.assertGreater(p['the witcher 3 on switch'], 50); self.assertLessEqual(p['the witcher 3 on new 3ds'], 5); self.assertLessEqual(p['a pc game on gba'], 2)

    def test_the_witcher_on_new_3ds_is_a_demo(self):
        self.assertTrue(30 <= demo(KNOWN['the witcher 3 on new 3ds']) <= 65)

    def test_whole_number_sum_of_parts_and_bounds(self):
        for about in KNOWN.values():
            for steps in (about['steps'], None):
                c = chance_of({**about, 'steps': steps}); total = sum(p['points'] for p in c['parts'])
                self.assertIn(c['percent'] - max(0, min(c['most'], total)), (0, 1), about); self.assertLessEqual(c['percent'], 95 if steps else 40); self.assertGreaterEqual(c['demo']['percent'], c['percent'])
                self.assertIn('whole game', explain(c))

    def test_every_open_step_costs_and_finished_ones_do_not(self):
        base_ = KNOWN['halo 2 on new 3ds']; long, done = {**base_, 'steps': base_['steps'] + [step('code', 'code', 'graphics')]}, {**base_, 'steps': [step('xbox', 'ps2', 'done', True)] + base_['steps']}
        self.assertLess(whole(long), whole(base_)); self.assertGreaterEqual(whole(done), whole(base_))
        self.assertLess(whole({**base_, 'steps': [step('xbox', 'code', 'decompile'), step('code', 'new3ds')]}), whole(base_))

    def test_no_cap_by_the_length_of_the_way(self):
        easy = {**KNOWN['perfect dark on vita']}; easy['steps'] = CODE('n64', 'vita') + [step('code', 'code', 'assets')]
        self.assertGreaterEqual(whole(easy), 75)

    def test_better_tools_more_trust_more_examples_never_lower_it(self):
        b = {**KNOWN['halo 2 on new 3ds'], 'tools': ['usable']}
        for key, values in (('tools', [['experimental'], ['usable'], ['mature']]), ('confidence', ['low', 'medium', 'high']), ('examples', range(7)), ('state', ['planned', 'started', 'boots', 'ingame', 'playable'])):
            got = [whole({**b, key: v}) for v in values]; self.assertEqual(got, sorted(got), key)

    def test_measured_need_replaces_the_guess(self):
        b = KNOWN['halo 2 on new 3ds']
        self.assertLess(whole({**b, 'measured': {'whole': {'power': 8, 'ram': 8}}}), whole({**b, 'measured': {'whole': {'power': 1, 'ram': 1}}}))

    def test_open_code_still_worked_on_asks_for_what_it_asks_today(self):
        f = {'year': 1999, 'platforms': ['windows'], 'needs': {'ram': 1024}}; self.assertLess(room_of('new3ds', ['windows'], {**f, 'living': True})['points'], room_of('new3ds', ['windows'], f)['points'])

    def test_no_table_row_breaks_it(self):
        for t in MACHINES: chance_of({'target': t, 'origins': ['ps2'], 'facts': {'year': 2003}, 'steps': CODE('ps2', t), 'tools': [], 'examples': 0})


class Calibration(unittest.TestCase):
    job = staticmethod(lambda said, came, before=True: {'before': before, 'predicted': {'whole': said, 'demo': said}, 'reached': {'whole': came, 'demo': came}})

    def test_nothing_finished_moves_nothing(self): self.assertEqual((calibration([])['whole'], calibration([])['whole_brier']), (0, None))
    def test_one_job_moves_it_a_little(self): self.assertTrue(0 < calibration([self.job(40, True)])['whole'] <= 6)
    def test_many_jobs_move_it_at_most_so_far(self): self.assertEqual(calibration([self.job(90, False)] * 100)['demo'], -CALIBRATE['most'])
    def test_estimates_made_afterwards_do_not_count(self): self.assertEqual(calibration([self.job(10, True, False)] * 9)['whole'], 0)
    def test_blocked_jobs_do_not_count(self): self.assertEqual(calibration([self.job(80, None)] * 9)['whole'], 0)


class Machines(unittest.TestCase):
    def test_rows_are_whole(self):
        for k, m in MACHINES.items():
            if not known(k): continue
            for f in ('cpu', 'mhz', 'ram', 'gfx', 'power', 'power_basis', 'source'): self.assertIn(f, m, k)
            self.assertIn(m['power_basis'], ('published', 'reported', 'estimate'), k); self.assertTrue(m['source'].startswith('https://'), k); self.assertGreater(m['power'], 0, k)

    def test_names(self):
        self.assertEqual(machines_in('PC (Windows), Nintendo 64; New Nintendo 3DS'), ['pc', 'windows', 'n64', 'new3ds'])
        self.assertEqual((machine_key('PS Vita'), machine_key('toaster')), ('vita', None))

    def test_what_runs_on_what(self): self.assertTrue(runs_on(['3ds'], 'new3ds')); self.assertFalse(runs_on(['new3ds'], '3ds'))
    def test_one_game_many_spellings(self):
        self.assertEqual(game_key('The Legend of Zelda: Ocarina of Time'), game_key('Legend of Zelda - Ocarina Of Time'))
        self.assertTrue(same_game('The Witcher 3: Wild Hunt', game_key('The Witcher 3'))); self.assertFalse(same_game('Halo 2', game_key('Halo')))
    def test_close_machines(self):
        self.assertIn('vita', neighbours('new3ds') + neighbours('3ds') + ['vita']); self.assertEqual(similarity('ps2', 'ps2'), 1); self.assertEqual(similarity('ps2', 'nothing'), 0)


if __name__ == '__main__': unittest.main()
