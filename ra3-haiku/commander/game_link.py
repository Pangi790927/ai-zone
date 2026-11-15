"""The commander's link to the game.

The game serves its world views as text on a TCP port (WorldView.h in the game's sources says
what a view holds) and takes unit scripts, programs in Lua, on the same connection. GameLink
keeps the newest view and the notes of the unit scripts, read on a thread of its own, and sends
scripts.

A view here is a dict: frame, viewer, extent (x0, y0, x1, y1), map, players and objects, the
last two as lists of dicts whose keys are the names used in parse_player() and parse_object().
Of an object, "holds" is how many objects are inside it (known for the viewer's own and allied
objects) and "garrison" how many soldiers it can take in as a garrison.
15-11-2026
"""
import socket
import threading
import time

OBJECT_KINDS = {'I': 'infantry', 'V': 'vehicle', 'A': 'aircraft', 'S': 'building', 'C': 'crate'}

# Whose an object is to command. The player commands the economy units (construction vehicles,
# supply collectors), the heroes and the lieutenants; a sergeant commands the fighters; a squad
# leader is commanded by both. 15-11-2026
OBJECT_ROLES = {'E': 'economy', 'H': 'hero', 'L': 'lieutenant', 'O': 'squad_leader',
                'F': 'fighter'}
SERGEANT_ROLES = ('fighter', 'squad_leader')


def parse_player(fields):
    """@brief Answers the player a "player" line describes, or None when the line lacks fields.

    @param fields The line's words after "player".
    15-11-2026
    """
    if len(fields) < 6:
        return None
    return {
        'index': int(fields[0]), 'relation': fields[1], 'money': int(fields[2]),
        'power_made': int(fields[3]), 'power_used': int(fields[4]), 'side': fields[5],
        'name': ' '.join(fields[6:]),
    }


def parse_object(fields):
    """@brief Answers the object an "object" line describes, or None when the line lacks fields.

    @param fields The line's words after "object".
    15-11-2026
    """
    if len(fields) < 18:
        return None
    return {
        'id': int(fields[0]), 'owner': int(fields[1]), 'kind': OBJECT_KINDS.get(fields[2], 'crate'),
        'x': float(fields[3]), 'y': float(fields[4]), 'health': float(fields[7]),
        'max_health': float(fields[8]), 'moving': fields[9] == '1', 'attacking': fields[10] == '1',
        'inside': int(fields[11]), 'type': fields[15], 'name': fields[17].replace('_', ' '),
        'holds': int(fields[18]) if len(fields) > 19 else 0,
        'garrison': int(fields[19]) if len(fields) > 19 else 0,
        'role': OBJECT_ROLES.get(fields[20], '') if len(fields) > 20 else '',
    }


def parse_note(line):
    """@brief Answers the note a "note" line holds, or None when the line lacks fields.

    @param line The whole line, "note" included; the note's text is what follows its kind.
    15-11-2026
    """
    fields = line.split(' ', 5)
    if len(fields) < 5:
        return None
    return {
        'sequence': int(fields[1]), 'frame': int(fields[2]), 'script': fields[3],
        'kind': fields[4], 'text': fields[5] if len(fields) > 5 else '',
    }


class GameLink:
    """@brief The connection to the game: the newest view, the notes, and the way to send a
    script.

    start() connects and reads on a thread until stop(); a lost connection is tried again twice
    a second, so the link outlives a restart of the game.
    15-11-2026
    """

    def __init__(self, host='127.0.0.1', port=7771):
        self.address = (host, port)
        self.lock = threading.Lock()
        self.sock = None
        self.view = None
        self.notes = []
        self.last_sequence = 0
        self.epoch = 0
        self.running = False
        self.thread = None

    def start(self):
        """@brief Starts reading the game's views on a thread of its own. 15-11-2026"""
        self.running = True
        self.thread = threading.Thread(target=self._read_forever, daemon=True)
        self.thread.start()

    def stop(self):
        """@brief Stops reading and closes the connection. 15-11-2026"""
        self.running = False
        with self.lock:
            if self.sock is not None:
                self.sock.close()

    def latest_view(self):
        """@brief Answers the newest whole view received, or None before the first one.
        15-11-2026"""
        with self.lock:
            return self.view

    def take_notes(self):
        """@brief Answers the notes received since the last call, oldest first. 15-11-2026"""
        with self.lock:
            notes, self.notes = self.notes, []
            return notes

    def has_player_text(self):
        """@brief Answers whether a line the player wrote in the game waits among the notes
        not taken yet. 15-11-2026"""
        with self.lock:
            return any(n['kind'] == 'asked' for n in self.notes)

    def scripts_epoch(self):
        """@brief Answers a number that changes whenever the scripts sent before are gone from
        the game: the game was connected anew, or a new match started. 15-11-2026"""
        with self.lock:
            return self.epoch

    def send_script(self, name, source):
        """@brief Sends a unit script to the game, where it replaces the script of that name.

        @param name   The script's name: letters, digits, "_" and "-".
        @param source The Lua source; an empty one only stops the script of that name.
        @return True when the script was sent, False while the game is not connected.
        15-11-2026
        """
        body = (name + '\n' + source).encode('utf-8')
        with self.lock:
            if self.sock is None:
                return False
            try:
                self.sock.sendall(b'text %d\n' % len(body) + body)
                return True
            except OSError:
                return False

    def _read_forever(self):
        while self.running:
            try:
                sock = socket.create_connection(self.address, timeout=2)
            except OSError:
                time.sleep(0.5)
                continue
            sock.settimeout(None)
            with self.lock:
                self.sock = sock
                self.epoch += 1
            self._read_views(sock)
            with self.lock:
                self.sock = None
                self.view = None
            sock.close()

    def _read_views(self, sock):
        """Reads lines until the connection ends; each "end" line closes a view."""
        pending = b''
        view = self._empty_view()
        while self.running:
            try:
                chunk = sock.recv(1 << 16)
            except OSError:
                return
            if not chunk:
                return
            pending += chunk
            *lines, pending = pending.split(b'\n')
            for raw in lines:
                line = raw.decode('latin1').rstrip('\r')
                if line == 'end':
                    self._keep(view)
                    view = self._empty_view()
                else:
                    self._add_line(view, line)

    @staticmethod
    def _empty_view():
        return {'frame': 0, 'viewer': -1, 'extent': (0, 0, 0, 0), 'map': '', 'players': [],
                'objects': [], 'notes': []}

    @staticmethod
    def _add_line(view, line):
        """Adds the record of one line to the view; the terrain's lines are passed over."""
        fields = line.split()
        if not fields:
            return
        if fields[0] == 'frame' and len(fields) >= 10:
            view['frame'] = int(fields[1])
            view['viewer'] = int(fields[3])
            view['extent'] = tuple(float(f) for f in fields[5:9])
            view['map'] = ' '.join(fields[10:])
        elif fields[0] == 'player':
            player = parse_player(fields[1:])
            if player:
                view['players'].append(player)
        elif fields[0] == 'object':
            found = parse_object(fields[1:])
            if found:
                view['objects'].append(found)
        elif fields[0] == 'note':
            note = parse_note(line)
            if note:
                view['notes'].append(note)

    def _keep(self, view):
        """Makes the view the newest one and keeps the notes not seen before."""
        with self.lock:
            # a match that starts counts its frames, and its notes, from the start again.
            # 15-11-2026
            if self.view is not None and view['frame'] < self.view['frame']:
                self.last_sequence = 0
                self.epoch += 1
            for note in view['notes']:
                if note['sequence'] > self.last_sequence:
                    self.last_sequence = note['sequence']
                    self.notes.append(note)
            self.view = view
