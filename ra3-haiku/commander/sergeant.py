"""The sergeant: a Claude model that commands units by writing unit scripts.

A Sergeant is one session of Claude Code: one conversation that lasts as long as the sergeant
does. Each situation report is the next message of that conversation, and the model answers it
with a Lua script or with the word KEEP, with all its earlier reports and scripts behind it.
What the model is told about its task and about the functions a script can call is the text of
sergeant_prompt.md, beside this file.

The session is one `claude -p` process that stays alive and takes its messages as lines of JSON
on its input; it runs on the login Claude Code already has. Claude Code keeps the session on
disk, so it can be looked at afterwards with `claude --resume` from the folder CLI_HOME.
15-11-2026
"""
import json
import os
import queue
import re
import subprocess
import threading

# How long the model may take to answer one report, in seconds. 15-11-2026
ANSWER_TIMEOUT = 120

HERE = os.path.dirname(os.path.abspath(__file__))
PROMPT_FILE = os.path.join(HERE, 'sergeant_prompt.md')

# The session's process runs in this folder, away from any project, so that no project's
# instructions reach the sergeant. 15-11-2026
CLI_HOME = os.path.join(HERE, 'logs', 'cli_home')


# The line of a reply that is for the player. 15-11-2026
TELL_LINE = re.compile(r'^[ \t]*TELL[ \t]*:[ \t]*(.*)$', re.M | re.I)


class SergeantUnavailable(Exception):
    """The model cannot be reached at all: asking again would fail the same way."""


def script_of(reply):
    """@brief Answers the Lua script a reply holds, or None when it holds none.

    @param reply The model's reply as text.
    @return The source inside the reply's first ```lua block (or first ``` block); or the
            whole reply, when it has no such block and starts with a Lua comment: a model
            sometimes gives its script bare.
    15-11-2026
    """
    block = re.search(r'```(?:lua)?[ \t]*\n(.*?)```', reply, re.S)
    if block:
        return block.group(1).strip() + '\n'
    bare = TELL_LINE.sub('', reply, count=1).strip()
    return bare + '\n' if bare.startswith('--') else None


def told_of(reply):
    """@brief Answers what a reply tells the player: the text of its first line that starts
    with "TELL:", or None when it has no such line or the line is empty.

    @param reply The model's reply as text.
    15-11-2026
    """
    line = TELL_LINE.search(reply)
    return (line.group(1).strip() or None) if line else None


class Sergeant:
    """@brief One session of a model that answers situation reports with unit scripts.

    The session starts at the first report. close() ends it.

    @param order  The player's standing order, in plain words.
    @param period The seconds between two reports, which the model is told.
    @param model  The id of the Claude model.
    @param effort How hard the model thinks: low, medium, high, xhigh or max.
    15-11-2026
    """

    def __init__(self, order, period, model='claude-haiku-5-5', effort='low'):
        with open(PROMPT_FILE, encoding='utf-8') as f:
            prompt = f.read()
        self.system = prompt.replace('{order}', order).replace('{period}', '%g' % period)
        self.model = model
        self.effort = effort
        self.process = None
        self.answers = None
        self.session_id = None
        self.dollars = 0.0

    def cost(self):
        """@brief Answers what Claude Code reports the session has cost so far, in dollars.
        A subscription covers it instead of billing it. 15-11-2026"""
        return self.dollars

    def decide(self, report):
        """@brief Gives the session a situation report and answers what the model decided.

        @param report The report, as situation.describe() writes it.
        @return (script, told, reply): the Lua script to run, or None to keep the running one;
                what the model tells the player, or None; and the model's whole reply as text.
                A report that got no usable answer answers (None, None, the reason); the
                session goes on with the next report.
        @throws SergeantUnavailable when the session cannot be started at all.
        15-11-2026
        """
        if self.process is None or self.process.poll() is not None:
            self._start()

        message = {'type': 'user', 'message': {'role': 'user', 'content': report}}
        try:
            self.process.stdin.write(json.dumps(message) + '\n')
            self.process.stdin.flush()
        except OSError as error:
            self._stop()
            return None, None, 'the session took no message: %s' % error

        result = self._await_result()
        if result is None:
            self._stop()
            return None, None, ('the session gave no answer in %d s; it is started again'
                                % ANSWER_TIMEOUT)
        self.session_id = result.get('session_id') or self.session_id
        self.dollars = result.get('total_cost_usd') or self.dollars
        if result.get('is_error'):
            return None, None, 'the session failed: %s' % result.get('result')
        reply = result.get('result') or ''
        return script_of(reply), told_of(reply), reply

    def close(self):
        """@brief Ends the session's process; the session stays on disk. 15-11-2026"""
        self._stop()

    def _start(self):
        """Starts the session's process, on the session held so far when there is one."""
        os.makedirs(CLI_HOME, exist_ok=True)
        command = ['claude', '-p', '--model', self.model, '--effort', self.effort,
                   '--system-prompt', self.system, '--tools', '', '--strict-mcp-config',
                   '--disable-slash-commands', '--input-format', 'stream-json',
                   '--output-format', 'stream-json', '--verbose']
        if self.session_id:
            command += ['--resume', self.session_id]
        try:
            self.process = subprocess.Popen(
                command, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                stderr=subprocess.DEVNULL, text=True, encoding='utf-8', bufsize=1, cwd=CLI_HOME)
        except FileNotFoundError:
            raise SergeantUnavailable('the command "claude" was not found')
        self.answers = queue.Queue()
        threading.Thread(target=self._read_answers, args=(self.process, self.answers),
                         daemon=True).start()

    @staticmethod
    def _read_answers(process, answers):
        """Puts each line of JSON the process writes on the queue, and None at its end."""
        for line in process.stdout:
            try:
                answers.put(json.loads(line))
            except ValueError:
                pass
        answers.put(None)

    def _await_result(self):
        """Answers the message that closes the model's turn, or None when the process ended
        or the time for an answer ran out."""
        while True:
            try:
                answer = self.answers.get(timeout=ANSWER_TIMEOUT)
            except queue.Empty:
                return None
            if answer is None or answer.get('type') == 'result':
                return answer

    def _stop(self):
        if self.process is not None and self.process.poll() is None:
            self.process.kill()
        self.process = None
