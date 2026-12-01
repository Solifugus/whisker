#!/usr/bin/env python3
"""A form in cells (design.md §5aq), in the browser host, over HTTP: the
hints drawn while their fields are empty, a password sent as stars and
never as itself, Enter in a field pressing the default button, a whole
form submitted, and its menu bar's submenu (§5ar) filling it in -- form.c,
as a page would drive it.

    python3 form.py <whisker-form-web binary>
"""
import os, re, socket, subprocess, sys, time

BIN = sys.argv[1]
PORT = 18097
fails = 0


def ok(c, what):
    global fails
    print(('ok    ' if c else 'FAIL  ') + what)
    if not c:
        fails += 1


app = subprocess.Popen([BIN], env={**os.environ, 'WHISKER_PORT': str(PORT)},
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
for _ in range(100):                    # listening -- under Wine, ~0.75 s (§5au)
    try:
        socket.create_connection(('127.0.0.1', PORT), 0.2).close()
        break
    except OSError:
        time.sleep(0.1)
try:
    s = socket.create_connection(('127.0.0.1', PORT))
    s.sendall(b'GET /events HTTP/1.1\r\n\r\n')
    s.settimeout(0.3)
    raw = b''

    def drain():
        """every document the program sent since the last call, joined"""
        global raw
        t = time.time()
        while time.time() - t < 0.4:
            try:
                d = s.recv(65536)
            except socket.timeout:
                break
            if not d:
                break
            raw += d
        got, raw = raw, b''
        return got.decode('utf-8', 'replace')

    def post(*lines):
        c = socket.create_connection(('127.0.0.1', PORT))
        b = ('\n'.join(lines) + '\n').encode()
        c.sendall(b'POST /ev HTTP/1.1\r\nContent-Length: %d\r\n\r\n' % len(b) + b)
        try:
            c.recv(100)
        except Exception:
            pass
        c.close()
        return drain()

    first = drain()
    ok('your name' in first and 'e.g. editor' in first and 'anything we should know' in first,
       'the first frame: three hints, in their empty fields')
    ok('Tab between the parts' in first and 'Recent' in first, 'and the rest of the form with them')

    d = post('K 8', 'K 8', 'T Ada')                   # past the menu bar's Form first
    last = d.split('\n\n')[-2] if d.count('\n\n') >= 1 else d     # the last frame sent
    ok('Ada' in last and 'your name' not in last and 'your name' in d,
       'Tab to the name, "Ada": the hint while the focused field was empty, then the name and no hint')

    d = post('K 8', 'K 8', 'T p', 'T w', 'T 1')
    ok('***' in d and 'pw1' not in d and not re.search(r'>[^<]*pw[^<]*<', d),
       'Tab twice to the password, "pw1": three stars sent, and the characters never')

    d = post('K 7')
    ok('tick I agree first' in d, 'Enter in the password: the default button pressed -- "tick I agree first"')

    d = post('D 60 419 0 1 0', 'U 60 419 0')
    ok('agreed' in d, 'I agree clicked: "agreed"')

    d = post('D 230 53 0 1 0', 'U 230 53 0', 'K 7')
    ok('thank you, Ada -- a password of 3 characters' in d,
       'back in the name, Enter: "thank you, Ada -- a password of 3 characters"')

    # the menu bar (§5ar): Form opens its menu, Fill in its submenu beside
    d = post('D 45 15 0 1 0', 'U 45 15 0')
    ok('Clear' in d and 'Fill in' in d and 'Grace Hopper' not in d,
       'Form clicked: its menu -- Clear, Fill in -- and not yet the people')
    d = post('D 40 79 0 1 0', 'U 40 79 0')
    ok('Grace Hopper' in d and 'Ken Thompson' in d, 'Fill in clicked: the people, in a submenu')
    d = post('D 130 109 0 1 0', 'U 130 109 0')
    ok('filled in Grace Hopper' in d and 'compiler' in d and 'Fill in' not in d.split('\n\n')[-2],
       'Grace Hopper chosen: the form filled in, and both menus gone from the frame')
    s.close()
finally:
    app.kill()
    app.wait()
print('\n%d form check(s) failed' % fails if fails else '\nall form checks passed')
sys.exit(1 if fails else 0)
