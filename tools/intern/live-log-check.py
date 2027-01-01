#!/usr/bin/env python3
# ###########################################################################
# Checks live logging with the applications that run now.
#
# Connects a second log observer to the log collector, changes the priorities of the
# connected applications step by step and checks the logs that arrive. With --lusan-log
# the logs are compared with the file that Lusan records at the same time.
# The priorities of the applications are put back at the end.
#
# usage: python live-log-check.py --bin <folder of areglogger> [--apps 17_]
#               [--lusan-log <file or folder>] [--seconds 5] [--keep <folder>]
#
# Exit code: 0 all checks passed, 1 a check failed, 2 the check could not start.
# Copyright (c) 2023-2027 Aregtech (Artak Avetyan).
# ###########################################################################

import argparse
import collections
import ctypes as C
import json
import os
import shutil
import subprocess
import sys
import tempfile
import threading
import time

NOTSET, SCOPE, ERROR, INFO, DEBUG = 1, 16, 64, 256, 512
ACTIVE, PAUSED, STOPPED = 1, 2, 3
MSG_TEXT = 2
SETTLE = 0.5


class Instance(C.Structure):
    _fields_ = [('source', C.c_uint32), ('bitness', C.c_uint32), ('cookie', C.c_uint32),
                ('timestamp', C.c_uint64), ('name', C.c_char * 128), ('location', C.c_char * 512)]


class Scope(C.Structure):
    _fields_ = [('id', C.c_uint32), ('prio', C.c_uint32), ('name', C.c_char * 256)]


FN = C.CFUNCTYPE
CALLBACKS = [
    ('configured', FN(None, C.c_bool, C.c_char_p, C.c_uint16)),
    ('db_configured', FN(None, C.c_bool, C.c_char_p, C.c_char_p, C.c_char_p)),
    ('connected', FN(None, C.c_bool, C.c_char_p, C.c_uint16)),
    ('started', FN(None, C.c_bool)),
    ('db_created', FN(None, C.c_char_p)),
    ('failed', FN(None)),
    ('inst_connected', FN(None, C.POINTER(Instance), C.c_uint32)),
    ('inst_disconnected', FN(None, C.POINTER(C.c_uint32), C.c_uint32)),
    ('registered', FN(None, C.c_uint32, C.POINTER(Scope), C.c_uint32)),
    ('updated', FN(None, C.c_uint32, C.POINTER(Scope), C.c_uint32)),
    ('message', FN(None, C.c_void_p)),
    ('message_ex', FN(None, C.c_void_p, C.c_uint32)),
    ('state', FN(None, C.c_uint32, C.c_ubyte, C.c_uint32)),
    ('restored', FN(None, C.c_uint32)),
    ('saved', FN(None, C.c_uint32)),
]


class Events(C.Structure):
    _fields_ = CALLBACKS


class Observer:
    """The log observer of the logger library."""

    def __init__(self, folder, config):
        names = ('areglogger.dll', 'libareglogger.so', 'libareglogger.dylib')
        path = next((os.path.join(folder, n) for n in names if os.path.isfile(os.path.join(folder, n))), None)
        if path is None:
            raise RuntimeError('no areglogger library in ' + folder)
        if hasattr(os, 'add_dll_directory'):
            os.add_dll_directory(folder)
        self.lib = C.CDLL(path)
        self.instances, self.scopes, self.events = {}, {}, []
        self.files, self.is_connected = [], False
        self.changed = threading.Condition()
        self._declare()
        handlers = {
            'connected': self._on_connected, 'db_created': self._on_db_created,
            'inst_connected': self._on_inst_connected, 'inst_disconnected': self._on_inst_disconnected,
            'registered': lambda c, p, n: self._on_scopes('registered', c, p, n),
            'updated': lambda c, p, n: self._on_scopes('updated', c, p, n),
            'state': lambda cookie, state, by: self._note('state', cookie),
            'restored': lambda cookie: self._note('restored', cookie),
            'failed': lambda: self._note('failed', 0),
        }
        self.callbacks = Events(**{n: t(handlers.get(n, lambda *a: None)) for n, t in CALLBACKS})
        if not self.lib.log_observer_initialize(C.byref(self.callbacks), config.encode()):
            raise RuntimeError('the log observer is not initialized')
        self.lib.log_observer_connect_logger(None, None, 0)

    def _declare(self):
        calls = {
            'initialize': [C.POINTER(Events), C.c_char_p], 'connect_logger': [C.c_char_p, C.c_char_p, C.c_uint16],
            'request_instances': [], 'request_scopes': [C.c_uint32], 'request_restore_config': [C.c_uint32],
            'request_change_scope_prio': [C.c_uint32, C.POINTER(Scope), C.c_uint32],
            'request_source_state': [C.c_uint32, C.c_ubyte],
            'pause_logging': [C.c_bool], 'stop_logging': [C.c_bool, C.c_char_p],
        }
        for name, args in calls.items():
            call = getattr(self.lib, 'log_observer_' + name)
            call.argtypes, call.restype = args, C.c_bool
        self.lib.log_observer_disconnect_logger.restype = None
        self.lib.log_observer_release.restype = None

    def _note(self, kind, cookie):
        with self.changed:
            self.events.append((kind, cookie))
            self.changed.notify_all()

    def _on_connected(self, connected, address, port):
        self.is_connected = connected
        self._note('connected', 0)

    def _on_db_created(self, path):
        self.files.append(path.decode())
        self._note('db_created', 0)

    def _on_inst_connected(self, items, count):
        for i in range(count):
            self.instances[items[i].cookie] = items[i].name.decode()
        self._note('inst_connected', 0)

    def _on_inst_disconnected(self, items, count):
        for i in range(count):
            self.instances.pop(items[i], None)
        self._note('inst_disconnected', 0)

    def _on_scopes(self, kind, cookie, items, count):
        known = self.scopes.setdefault(cookie, {})
        for i in range(count):
            known[items[i].name.decode()] = items[i].prio
        self._note(kind, cookie)

    def wait(self, condition, seconds=10):
        with self.changed:
            return self.changed.wait_for(condition, seconds)

    def _ask(self, cookies, kinds, request):
        mark = len(self.events)
        sent = all([request(cookie) for cookie in cookies])
        return sent and self.wait(lambda: all((k, c) in self.events[mark:] for k in kinds for c in cookies))

    def priority(self, cookies, name, prio):
        scope = (Scope * 1)()
        scope[0].prio, scope[0].name = prio, name.encode()
        return self._ask(cookies, ['updated'], lambda c: self.lib.log_observer_request_change_scope_prio(c, scope, 1))

    def query(self, cookies):
        return self._ask(cookies, ['registered'], self.lib.log_observer_request_scopes)

    def state(self, cookies, state):
        return self._ask(cookies, ['state'], lambda c: self.lib.log_observer_request_source_state(c, state))

    def restore(self, cookies):
        return self._ask(cookies, ['restored', 'updated'], self.lib.log_observer_request_restore_config)

    def close(self):
        self.lib.log_observer_disconnect_logger()
        self.lib.log_observer_release()


def write_config(source, target, logs):
    """Copies the configuration and switches the database on."""
    values = {'log::*::enable::db': 'true', 'log::*::db::engine': 'sqlite3',
              'log::*::db::name': 'observer_%time%.sqlog', 'log::*::db::location': logs.replace('\\', '/')}
    with open(source, encoding='utf-8') as file:
        lines = [line for line in file if line.split('=')[0].strip() not in values]
    with open(target, 'w', encoding='utf-8', newline='\n') as file:
        file.writelines(lines)
        file.writelines('\n%s = %s\n' % item for item in values.items())


def record(options, folder):
    """Runs the steps. Returns the description of what each step must have recorded."""
    config = os.path.join(folder, 'observer.init')
    write_config(os.path.join(options.bin, 'config', 'areg.init'), config, os.path.join(folder, 'logs'))
    observer = Observer(options.bin, config)
    apps, steps, before = [], [], {}
    try:
        if not observer.wait(lambda: observer.is_connected):
            raise RuntimeError('the log collector does not answer')
        observer.lib.log_observer_request_instances()
        observer.wait(lambda: any(n.startswith(options.apps) for n in observer.instances.values()))
        time.sleep(SETTLE)
        apps = sorted(c for c, n in observer.instances.items() if n.startswith(options.apps))
        if not apps:
            raise RuntimeError('no connected application has a name that starts with "%s"' % options.apps)
        observer.query(apps)
        before = {c: dict(observer.scopes.get(c, {})) for c in apps}
        print('applications: ' + ', '.join('%s (%d)' % (observer.instances[c], c) for c in apps))

        def step(name, done, expect, own=True):
            time.sleep(SETTLE)
            start = time.time()
            time.sleep(options.seconds)
            steps.append(dict(name=name, done=bool(done), expect=expect, own=own,
                              start=int(start * 1e6), end=int(time.time() * 1e6)))

        every = lambda prio: observer.priority(apps, '*', prio)
        step('all scopes off', every(NOTSET), 'nothing')
        step('only enter and exit', every(SCOPE), 'scopes')
        step('only messages', every(DEBUG), 'texts')
        step('only errors', every(ERROR), 'errors')
        step('one application', every(NOTSET) and observer.priority(apps[:1], '*', DEBUG | SCOPE), 'first')
        step('everything', every(DEBUG | SCOPE), 'logs')
        step('applications paused', observer.state(apps, PAUSED), 'nothing')
        step('applications resumed', observer.state(apps, ACTIVE), 'logs')
        step('applications stopped', observer.state(apps, STOPPED), 'nothing')
        step('applications started', observer.state(apps, ACTIVE), 'logs')
        lib = observer.lib
        step('recording paused', lib.log_observer_pause_logging(True), 'nothing', False)
        step('recording resumed', lib.log_observer_pause_logging(False), 'logs')
        step('recording stopped', lib.log_observer_stop_logging(True, None), 'nothing', False)
        count = len(observer.files)
        restarted = lib.log_observer_stop_logging(False, None) and observer.wait(lambda: len(observer.files) > count)
        step('recording in a new file', restarted, 'logs')
    finally:
        restored = bool(apps) and observer.restore(apps)
        same = restored and all(before.get(c) == observer.scopes.get(c) for c in apps)
        failed = sum(1 for kind, _ in observer.events if kind == 'failed')
        observer.close()
    return dict(apps=apps, steps=steps, files=observer.files, restored=bool(same), failed=failed)


def verify(plan, lusan_log):
    """Compares the recorded files with the plan. Runs in its own process, without the logger library."""
    import sqlite3
    columns = ('cookie_id, scope_id, session_id, msg_type, msg_prio, msg_module_id, msg_thread_id,'
               ' msg_log, msg_thread, msg_module, time_created, time_duration')
    marks = ','.join(str(c) for c in plan['apps'])
    sql = 'select %s from logs where cookie_id in (%s) and time_created between ? and ? order by id' % (columns, marks)

    def rows(files, step):
        found = []
        for path in files:
            base = sqlite3.connect('file:%s?mode=ro' % path.replace('\\', '/'), uri=True)
            found += base.execute(sql, (step['start'], step['end'])).fetchall()
            base.close()
        return found

    rules = {
        'nothing': lambda r: not r,
        'scopes': lambda r: all(x[3] != MSG_TEXT for x in r),
        'texts': lambda r: r and all(x[3] == MSG_TEXT for x in r),
        'errors': lambda r: all(x[3] == MSG_TEXT and x[4] <= ERROR for x in r),
        'first': lambda r: r and all(x[0] == plan['apps'][0] for x in r),
        'logs': lambda r: bool(r),
    }
    failures = 0

    def report(passed, text):
        nonlocal failures
        failures += 0 if passed else 1
        print('%s  %s' % ('PASS' if passed else 'FAIL', text))

    for step in plan['steps']:
        own = rows(plan['files'], step)
        report(step['done'] and rules[step['expect']](own), '%-24s %6d logs' % (step['name'], len(own)))
        if lusan_log and step['own']:
            other = rows([lusan_log], step)
            missing = sum((collections.Counter(own) - collections.Counter(other)).values())
            extra = sum((collections.Counter(other) - collections.Counter(own)).values())
            report(own == other, '%-24s %6d logs in Lusan, %d missing, %d extra' % ('', len(other), missing, extra))
    report(plan['restored'], 'the priorities are put back')
    report(plan['failed'] == 0, 'no message failed to be sent')
    print('%d failures' % failures)
    return 1 if failures else 0


def newest_log(path):
    if path and os.path.isdir(path):
        files = [os.path.join(path, n) for n in os.listdir(path) if n.endswith('.sqlog')]
        return max(files, key=os.path.getmtime) if files else None
    return path


def main():
    parser = argparse.ArgumentParser(description='Checks live logging with the applications that run now.')
    parser.add_argument('--bin', default=os.environ.get('AREG_BIN'), help='folder of the areglogger library, or AREG_BIN')
    parser.add_argument('--apps', default='', help='the applications to use, by the start of their name')
    parser.add_argument('--lusan-log', help='the log file Lusan records now, or its folder')
    parser.add_argument('--seconds', type=float, default=5, help='the length of one step')
    parser.add_argument('--keep', help='folder to keep the recorded files in')
    parser.add_argument('--verify', help=argparse.SUPPRESS)
    options = parser.parse_args()
    if options.verify:
        with open(options.verify, encoding='utf-8') as file:
            return verify(json.load(file), options.lusan_log)
    if not options.bin:
        parser.error('--bin or AREG_BIN is needed')

    # The logger library changes the current folder, so every path is absolute.
    options.bin = os.path.abspath(options.bin)
    lusan_log = newest_log(options.lusan_log and os.path.abspath(options.lusan_log))
    if options.lusan_log and not (lusan_log and os.path.isfile(lusan_log)):
        parser.error('no log file in ' + options.lusan_log)
    script = os.path.abspath(__file__)
    folder = os.path.abspath(options.keep) if options.keep else tempfile.mkdtemp(prefix='live-log-check-')
    os.makedirs(os.path.join(folder, 'logs'), exist_ok=True)
    home = os.getcwd()
    try:
        plan = record(options, folder)
        path = os.path.join(folder, 'plan.json')
        with open(path, 'w', encoding='utf-8') as file:
            json.dump(plan, file)
        command = [sys.executable, script, '--verify', path] + (['--lusan-log', lusan_log] if lusan_log else [])
        sys.stdout.flush()
        return subprocess.run(command).returncode
    except (OSError, RuntimeError) as error:
        print('error: %s' % error, file=sys.stderr)
        return 2
    finally:
        os.chdir(home)
        if not options.keep:
            shutil.rmtree(folder, ignore_errors=True)


if __name__ == '__main__':
    sys.exit(main())
