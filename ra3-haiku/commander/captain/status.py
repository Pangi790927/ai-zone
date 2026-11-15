"""Prints the match as the captain needs it at a glance: time, money and power, the player's
buildings and units counted by type, the enemies in sight, and the last lines between the player
and the sergeant.

Usage: python captain/status.py [--until SECONDS]
  --until  waits until the match's clock has reached that many seconds before printing
15-11-2026
"""
import collections
import os
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from game_link import GameLink  # noqa: E402


def counted(objects):
    """@brief Answers the objects' names with how many there are of each, as one line.

    @param objects Objects of a view.
    15-11-2026
    """
    count = collections.Counter(o['name'] or o['type'] for o in objects)
    return ', '.join('%d %s' % (n, name) for name, n in count.most_common()) or 'none'


def main():
    until = float(sys.argv[2]) if len(sys.argv) > 2 and sys.argv[1] == '--until' else 0
    link = GameLink()
    link.start()
    deadline = time.time() + 600
    while time.time() < deadline:
        view = link.latest_view()
        if view is not None and view['frame'] / 30 >= until:
            break
        time.sleep(0.5)
    if view is None:
        print('no match is being served')
        return 1

    relation = {p['index']: p['relation'] for p in view['players']}
    me = next(p for p in view['players'] if p['relation'] == 'self')
    own = [o for o in view['objects'] if relation.get(o['owner']) == 'self']
    enemies = [o for o in view['objects'] if relation.get(o['owner']) == 'enemy']
    print('time %.0f s, money %d, power %d/%d' % (view['frame'] / 30, me['money'],
                                                 me['power_made'], me['power_used']))
    print('buildings:', counted([o for o in own if o['kind'] == 'building']))
    print('units:', counted([o for o in own if o['kind'] != 'building']))
    print('enemy units in sight:', counted([o for o in enemies if o['kind'] != 'building']))
    print('enemy buildings in sight:', counted([o for o in enemies if o['kind'] == 'building']))
    for n in link.take_notes():
        if n['kind'] in ('told', 'asked', 'error') or n['script'].startswith('captain'):
            print('  [%.0f s] %s %s: %s' % (n['frame'] / 30, n['script'], n['kind'],
                                            n['text'][:170]))
    link.stop()
    return 0


sys.exit(main())
