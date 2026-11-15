"""Writes a world view as the situation report a model reads.

The report is plain text: the match's time and the player's money and power, the map's size,
the player's buildings and units, the enemies in sight, the neutral buildings that can be
garrisoned, what the player's scripts said since the
last report, whether the model's last script is still running, and last, what the player wrote
to the model in the game. Every object stands on a
line of its own with its id, so that the model can name it in a script.
15-11-2026
"""

from game_link import SERGEANT_ROLES

FRAMES_PER_SECOND = 30


def relation_of(view):
    """@brief Answers how each player stands to the viewer, by the player's index.

    @param view A view of GameLink.
    @return A dict from player index to "self", "ally", "enemy" or "neutral".
    15-11-2026
    """
    return {p['index']: p['relation'] for p in view['players']}


def object_line(o):
    """@brief Answers the report's line for one object.

    @param o An object of a view.
    15-11-2026
    """
    state = 'attacking' if o['attacking'] else ('moving' if o['moving'] else 'idle')
    line = 'id %d  %s (%s, %s)  at %.0f,%.0f  health %.0f/%.0f' % (
        o['id'], o['name'] or o['type'], o['type'], o['kind'], o['x'], o['y'], o['health'],
        o['max_health'])
    if o['kind'] != 'building':
        line += '  ' + state
    if o['inside']:
        line += '  inside %d' % o['inside']
    if o['garrison']:
        line += '  garrison for %d' % o['garrison']
    if o['holds']:
        line += '  holds %d' % o['holds']
    return line


def section(title, objects):
    """@brief Answers a section of the report: its title with the count, then a line for each
    object, or "none".

    @param title   The section's title.
    @param objects The objects of the section.
    15-11-2026
    """
    lines = ['%s (%d):' % (title, len(objects))]
    lines += ['  ' + object_line(o) for o in objects] or ['  none']
    return '\n'.join(lines)


def notes_section(notes):
    """@brief Answers the report's section for the notes of the scripts.

    @param notes The notes received since the last report.
    15-11-2026
    """
    lines = ['what your scripts told since the last report:']
    for n in notes:
        if n['kind'] != 'asked':
            lines.append('  at %.0f s, %s: %s %s' % (n['frame'] / FRAMES_PER_SECOND, n['script'],
                                                    n['kind'], n['text']))
    if len(lines) == 1:
        lines.append('  nothing')
    return '\n'.join(lines)


def player_section(notes):
    """@brief Answers the report's section for what the player wrote in the game, or None when
    the player wrote nothing.

    @param notes The notes received since the last report.
    15-11-2026
    """
    asked = [n for n in notes if n['kind'] == 'asked']
    if not asked:
        return None
    lines = ['THE PLAYER WRITES TO YOU:']
    lines += ['  at %.0f s: %s' % (n['frame'] / FRAMES_PER_SECOND, n['text']) for n in asked]
    return '\n'.join(lines)


def describe(view, notes, running):
    """@brief Answers the situation report for a view.

    @param view    A view of GameLink.
    @param notes   The notes received since the last report.
    @param running Whether a script of the model is running in the game.
    15-11-2026
    """
    relation = relation_of(view)
    me = next((p for p in view['players'] if p['relation'] == 'self'), None)
    own = [o for o in view['objects'] if relation.get(o['owner']) == 'self']
    enemies = [o for o in view['objects'] if relation.get(o['owner']) == 'enemy']
    allies = [o for o in view['objects'] if relation.get(o['owner']) == 'ally']
    x0, y0, x1, y1 = view['extent']

    parts = ['time %.0f s' % (view['frame'] / FRAMES_PER_SECOND)]
    if me:
        parts[0] += '   money %d   power %d made, %d used' % (me['money'], me['power_made'],
                                                              me['power_used'])
    parts.append('map: x from %.0f to %.0f (east), y from %.0f to %.0f (north)' % (x0, x1, y0, y1))
    parts.append(section('your buildings', [o for o in own if o['kind'] == 'building']))
    movers = [o for o in own if o['kind'] != 'building']
    parts.append(section('your units', [o for o in movers if o['role'] in SERGEANT_ROLES]))
    parts.append(section("the player's own units, which your orders pass over",
                         [o for o in movers if o['role'] not in SERGEANT_ROLES]))
    if allies:
        parts.append(section("your allies' objects in sight", allies))
    parts.append(section('enemies in sight', enemies))
    empty = [o for o in view['objects'] if relation.get(o['owner'], 'neutral') == 'neutral'
             and o['kind'] == 'building' and o['garrison']]
    parts.append(section('neutral buildings your infantry can garrison', empty))
    parts.append(notes_section(notes))
    parts.append('your last script is still running.' if running else 'no script is running.')
    asked = player_section(notes)
    if asked:
        parts.append(asked)
    return '\n\n'.join(parts)
