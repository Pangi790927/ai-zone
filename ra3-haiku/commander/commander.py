"""Runs one sergeant over all the units of the player of a running match.

It connects to the game (run_game.ps1 starts it with its world views served on a port), and
every few seconds writes the situation as a report, gives it to the sergeant, and sends the
script it answers with into the game. The sergeant is one session of Claude Code that lasts for
the whole run (sergeant.py). The conversation is shown as it goes, both the reports and the
sergeant's answers, and is written whole to a file of the run under logs/. The line each answer
holds for the player is shown in the game, and what the player writes in the game's chat box
reaches the sergeant in a report made at once.

Usage:
  python commander.py [--order TEXT] [--period SECONDS] [--model ID] [--effort LEVEL]
                      [--host HOST] [--port PORT] [--once] [--brief] [--dry-run]
  python commander.py --script FILE [--name NAME] [--watch SECONDS]

  --order    the player's standing order to the sergeant; "play defense" when not given
  --period   the seconds between two reports; 15 when not given
  --once     asks the sergeant once and stops
  --brief    shows each report as one line; the file under logs/ still gets it whole
  --dry-run  prints the report the sergeant would get, and asks no model
  --script   sends the Lua file as it is, asks no model, and prints what the script tells for
             --watch seconds (20 when not given); --name is the script's name in the game
15-11-2026
"""
import argparse
import os
import sys
import time

from game_link import GameLink
from situation import describe

# The name of the one-shot scripts that carry the sergeant's lines for the player. 15-11-2026
VOICE_SCRIPT = 'voice'

DEFAULT_ORDER = ('Play defense. Protect the base and the units; engage enemies that come near '
                 'the base, and do not go out to attack the enemy base.')
LOG_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'logs')
DEFAULT_SCRIPT_FILE = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'default_script.lua')


def wait_for_view(link, seconds):
    """@brief Waits for the game's first view.

    @param link    The link to the game, started.
    @param seconds How long to wait at most.
    @return The view, or None when no match was being served in that time.
    15-11-2026
    """
    deadline = time.time() + seconds
    while time.time() < deadline:
        view = link.latest_view()
        if view is not None:
            return view
        time.sleep(0.2)
    return None


def print_notes(notes):
    """@brief Prints the notes of the unit scripts, one on a line. 15-11-2026"""
    for n in notes:
        print('  [%.0f s] %s %s %s' % (n['frame'] / 30, n['script'], n['kind'], n['text']))


def send_file(link, args):
    """@brief Sends the Lua file of --script and prints what it tells for --watch seconds.

    @return The program's exit code.
    15-11-2026
    """
    with open(args.script, encoding='utf-8') as f:
        source = f.read()
    link.take_notes()
    if not link.send_script(args.name, source):
        print('the script could not be sent')
        return 1
    print('sent %s as "%s"; watching for %g s' % (args.script, args.name, args.watch))
    deadline = time.time() + args.watch
    while time.time() < deadline:
        print_notes(link.take_notes())
        time.sleep(0.5)
    return 0


def show(text, transcript):
    """@brief Prints a piece of the conversation and adds it to the run's transcript.

    @param text       The text to show.
    @param transcript The open file that holds the conversation of this run.
    15-11-2026
    """
    print(text, flush=True)
    transcript.write(text + '\n')
    transcript.flush()


def summary_of(view, notes):
    """@brief Answers one line that stands for a report where reports are not shown whole.

    @param view  The view the report was written from.
    @param notes The notes the report carried.
    15-11-2026
    """
    relation = {p['index']: p['relation'] for p in view['players']}
    own = [o for o in view['objects'] if relation.get(o['owner']) == 'self']
    enemies = [o for o in view['objects'] if relation.get(o['owner']) == 'enemy']
    buildings = [o for o in own if o['kind'] == 'building']
    return '(report: %d buildings, %d units, %d enemies in sight, %d notes from the scripts)' % (
        len(buildings), len(own) - len(buildings), len(enemies), len(notes))


def lua_text(text):
    """@brief Answers the text as a Lua string in double quotes, made of plain characters
    only: any other character becomes a "?".

    @param text The text.
    15-11-2026
    """
    plain = ''.join(c if ' ' <= c <= '~' else ('?' if ord(c) > 126 else ' ') for c in text)
    return '"' + plain.replace('\\', '\\\\').replace('"', '\\"') + '"'


def tell_player(link, told):
    """@brief Shows a line to the player, in the unit scripts' panel on the game's screen.

    It goes as a script of its own, named "voice", that calls tell() once and ends.

    @param link The link to the game.
    @param told The line.
    15-11-2026
    """
    link.send_script(VOICE_SCRIPT, 'tell(%s)\n' % lua_text(told))


def take_sonnet_lines(link, notes):
    """@brief Takes out of the notes the lines the player wrote to a Sonnet, and tells the
    player that no Sonnet commands yet when there was one.

    @param link  The link to the game.
    @param notes The notes received since the last report.
    @return The notes without those lines.
    15-11-2026
    """
    kept = [n for n in notes if not (n['kind'] == 'asked' and n['script'].startswith('sonnet'))]
    if len(kept) != len(notes):
        tell_player(link, '(no Sonnet commands a lieutenant yet; only the Haiku can be written to)')
    return kept


def default_script():
    """@brief Answers the source of the default opening script, default_script.lua beside this
    file: what the sergeant's units do from the first second of a match, until the sergeant
    replaces it. 15-11-2026"""
    with open(DEFAULT_SCRIPT_FILE, encoding='utf-8') as f:
        return f.read()


def script_ended(notes):
    """@brief Answers whether the notes tell that the sergeant's script ended or failed and
    was not loaded anew after that.

    @param notes The notes received since the last report, oldest first.
    15-11-2026
    """
    fates = [n['kind'] for n in notes if n['script'] == 'main' and n['kind'] != 'said']
    return bool(fates) and fates[-1] in ('error', 'done')


def take_turn(link, sergeant, state, turn, out):
    """@brief Reports the situation to the sergeant once and sends the script it answers with,
    showing both sides of the exchange.

    @param link     The link to the game.
    @param sergeant The sergeant.
    @param state    A dict with the key "running": whether a script of the sergeant runs in
                    the game. It is updated when a script is sent, is told to have ended, or
                    is gone with the game it ran in; the key "epoch" is the turn's own.
    @param turn     The turn's number.
    @param out      A dict with "transcript", the open file of this run's conversation, and
                    "brief", whether a report is shown as one line instead of whole.
    15-11-2026
    """
    view = link.latest_view()
    if view is None:
        print('no match is being served; waiting')
        return

    # the sergeant is told what its own script said and what the player wrote; what other
    # scripts said, the player's own among them, is not its business. 15-11-2026
    notes = [n for n in link.take_notes() if n['script'] == 'main' or n['kind'] == 'asked']
    notes = take_sonnet_lines(link, notes)
    opening = None
    if state.get('epoch') != link.scripts_epoch():
        # the scripts sent before are gone with the game or the match they ran in, so the
        # default opening goes in at once: the units are not left idle while the model thinks.
        # 15-11-2026
        state['epoch'] = link.scripts_epoch()
        opening = default_script()
        state['running'] = link.send_script('main', opening)
    elif script_ended(notes):
        state['running'] = False
    report = describe(view, notes, state['running'])
    if opening and state['running']:
        report += ('\n\nThe script that is running is the default opening, put there for you so '
                   'that your units are not idle. Keep it or replace it:\n```lua\n%s```' % opening)

    transcript = out['transcript']
    show('\n' + '=' * 30 + ' turn %d, %.0f s into the match ' % (turn, view['frame'] / 30) +
         '=' * 30, transcript)
    if out['brief']:
        print(summary_of(view, notes), flush=True)
        print_notes(notes)
        transcript.write(report + '\n')
    else:
        show(report, transcript)

    started = time.time()
    script, told, reply = sergeant.decide(report)
    show('\n' + '-' * 30 + ' the sergeant, after %.1f s ' % (time.time() - started) + '-' * 30,
         transcript)
    show(reply.strip() or '(an empty reply)', transcript)
    if told:
        tell_player(link, told)

    if script is None:
        fate = 'the running script is kept' if state['running'] else 'no script was given'
    elif link.send_script('main', script):
        state['running'] = True
        fate = 'the script was sent into the game'
    else:
        fate = 'the script could not be sent: the game is not connected'
    show('>> %s    ($%.4f so far)' % (fate, sergeant.cost()), transcript)


def run_turns(link, sergeant, args, transcript):
    """@brief Takes turns until interrupted, or one turn with --once.

    @param link       The link to the game.
    @param sergeant   The sergeant.
    @param args       The program's arguments.
    @param transcript The open file of this run's conversation.
    15-11-2026
    """
    state = {'running': False}
    out = {'transcript': transcript, 'brief': args.brief}
    turn = 0
    while True:
        turn += 1
        started = time.time()
        take_turn(link, sergeant, state, turn, out)
        if turn == 1 and sergeant.session_id:
            print('the session is %s' % sergeant.session_id, flush=True)
        if args.once:
            return
        # the next report is due after the period, or as soon as the player writes. 15-11-2026
        while (time.time() - started < args.period and not link.has_player_text()
               and link.scripts_epoch() == state.get('epoch')):
            time.sleep(0.25)


def command(link, args):
    """@brief Runs the sergeant until interrupted, or once with --once. 15-11-2026

    @return The program's exit code.
    """
    if args.dry_run:
        print(describe(link.latest_view(), link.take_notes(), False))
        return 0

    from sergeant import Sergeant, SergeantUnavailable
    sergeant = Sergeant(args.order, args.period, args.model, args.effort)
    os.makedirs(LOG_DIR, exist_ok=True)
    path = os.path.join(LOG_DIR, time.strftime('conversation-%Y%m%d-%H%M%S.txt'))
    print('the conversation is also written to %s' % path, flush=True)
    # what the scripts told before this run belongs to no report of it. 15-11-2026
    link.take_notes()
    try:
        with open(path, 'w', encoding='utf-8') as transcript:
            run_turns(link, sergeant, args, transcript)
    except KeyboardInterrupt:
        print('stopped; the last script keeps running in the game')
    except SergeantUnavailable as reason:
        print('the sergeant cannot be reached: %s' % reason)
        return 2
    finally:
        sergeant.close()
    return 0


def main():
    parser = argparse.ArgumentParser(description='One sergeant over all the units of a match.')
    parser.add_argument('--order', default=DEFAULT_ORDER)
    parser.add_argument('--period', type=float, default=15.0)
    parser.add_argument('--model', default='claude-haiku-5-5')
    parser.add_argument('--effort', default='low')
    parser.add_argument('--host', default='127.0.0.1')
    parser.add_argument('--port', type=int, default=7771)
    parser.add_argument('--once', action='store_true')
    parser.add_argument('--brief', action='store_true')
    parser.add_argument('--dry-run', action='store_true')
    parser.add_argument('--script')
    parser.add_argument('--name', default='main')
    parser.add_argument('--watch', type=float, default=20.0)
    args = parser.parse_args()

    link = GameLink(args.host, args.port)
    link.start()
    if wait_for_view(link, 10) is None:
        print('no match is being served on %s:%d' % (args.host, args.port))
        return 1
    code = send_file(link, args) if args.script else command(link, args)
    link.stop()
    return code


if __name__ == '__main__':
    sys.exit(main())
