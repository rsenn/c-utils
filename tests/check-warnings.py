#!/usr/bin/env python3
"""Compiles the lib/ sources again with -Wall -Wextra -Werror, all but those
listed in tests/warnings-allow.txt.

  check-warnings.py BUILDDIR            BUILDDIR has compile_commands.json
  check-warnings.py --update BUILDDIR   rewrite the list from what fails now
"""
import concurrent.futures, json, os, shlex, subprocess, sys

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
allow = os.path.join(root, 'tests', 'warnings-allow.txt')


def check(entry):
    args = shlex.split(entry['command'])
    args[args.index('-o') + 1] = os.devnull
    args[1:1] = ['-Wall', '-Wextra', '-Werror']
    r = subprocess.run(args, cwd=entry['directory'], capture_output=True, text=True, errors='replace')
    return os.path.relpath(entry['file'], root), r.returncode, r.stderr


def main():
    update = '--update' in sys.argv
    build = [a for a in sys.argv[1:] if a != '--update'][0]
    entries = {}
    for e in json.load(open(os.path.join(build, 'compile_commands.json'))):
        if os.path.relpath(e['file'], root).startswith('lib' + os.sep):
            entries[e['file']] = e
    listed = set()
    if os.path.exists(allow) and not update:
        listed = {l.strip() for l in open(allow) if l.strip() and l[0] != '#'}
    todo = [e for f, e in entries.items() if os.path.relpath(f, root) not in listed]
    with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as pool:
        bad = sorted(x for x in pool.map(check, todo) if x[1])
    if update:
        with open(allow, 'w') as f:
            f.write('# files which do not yet build with -Wall -Wextra -Werror; only remove lines\n')
            f.writelines(name + '\n' for name, _, _ in bad)
        print('%d of %d files listed' % (len(bad), len(entries)))
        return 0
    for name, _, err in bad:
        print(err, end='')
    print('%d files checked, %d with warnings' % (len(todo), len(bad)))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
