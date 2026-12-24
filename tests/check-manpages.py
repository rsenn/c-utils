#!/usr/bin/env python3
"""Compare the synopsis of every man page in lib/ with the declarations of the
headers. usage: tests/check-manpages.py [-v]

  gone    the synopsis shows a function which neither exists in a header nor in
          a source
  glued   the synopsis loses blanks when formatted (.BI and .IB join their
          words)
  args    the number of parameters differs
  type    a parameter or the return type differs (const and names aside)

A page whose synopsis does not show the function is not compared (-v lists
those). The exit status is 1 if anything was found."""
import glob, os, re, sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
TYPE_WORDS = set('void char short int long unsigned signed float double size_t ssize_t const volatile struct '
                 'union enum _Bool bool'.split())


def read(path):
    return open(path, errors='ignore').read()


def strip_c(s):
    s = re.sub(r'/\*.*?\*/', ' ', s, flags=re.S)
    s = re.sub(r'//[^\n]*', ' ', s)
    return re.sub(r'(?m)^[ \t]*#(?:.*\\\n)*.*$', ' ', s)


def split_args(a):
    out, depth, cur = [], 0, ''
    for c in a:
        if c == ',' and not depth:
            out.append(cur)
            cur = ''
        else:
            depth += (c == '(') - (c == ')')
            cur += c
    out.append(cur)
    out = [x.strip() for x in out if x.strip()]
    return [] if out == ['void'] else out


SYNONYMS = [('signed long long', 'int64'), ('unsigned long long', 'uint64'), ('long long', 'int64'),
            ('unsigned int', 'unsigned'), ('uint32_t', 'uint32'), ('uint64_t', 'uint64'), ('uint16_t', 'uint16'),
            ('uint8_t', 'uint8'), ('int64_t', 'int64'), ('int32_t', 'int32')]


def norm(t, param=True):
    t = re.sub(r'\b(const|restrict|__restrict__|extern|static|inline|__inline__|struct)\b', ' ', t)
    if '(' in t:                    # a function pointer: only that it is one
        return 'fn'
    array = '[' in t
    t = re.sub(r'\[[^\]]*\]', ' ', t)
    toks = re.findall(r'\w+|\*|\.\.\.', t)
    # the name of the parameter is the last word behind a type
    if param and len(toks) > 1 and re.match(r'\w+$', toks[-1]) and toks[-1] not in TYPE_WORDS \
       and any(re.match(r'\w+$', x) for x in toks[:-1]):
        toks.pop()
    if array:
        toks.append('*')
    r = ' '.join(toks)
    for a, b in SYNONYMS:
        r = re.sub(r'\b%s\b' % a, b, r)
    return r


def declarations():
    """name -> (return type, [parameter types]), and every other known name"""
    decls, names = {}, set()
    for h in glob.glob(os.path.join(ROOT, 'lib/*.h')):
        raw = read(h)
        names.update(re.findall(r'(?m)^[ \t]*#[ \t]*define[ \t]+(\w+)', raw))
        s = strip_c(raw)
        for m in re.finditer(r'(?m)^[ \t]*((?:[A-Za-z_]\w*[ \t\n\*]+)+\**)\s*(\w+)\s*\(((?:[^;(){}]|\([^;(){}]*\)'
                             r'(?:\s*\([^;(){}]*\))?)*)\)\s*(?:__\w+\(\([^;{]*\)\))?\s*[;{]', s):
            ret, name, args = m.groups()
            if 'typedef' in ret or 'return' in ret:
                continue
            decls.setdefault(name, (norm(ret, False), [norm(a) for a in split_args(args)], os.path.basename(h),
                                    ret.strip(), [a.strip() for a in split_args(args)]))
    for c in glob.glob(os.path.join(ROOT, 'lib/*/*.c')) + glob.glob(os.path.join(ROOT, 'lib/*.h')):
        names.update(re.findall(r'\b(\w+)\s*\(', strip_c(read(c))))
    return decls, names


def synopsis(page, glue):
    """the synopsis as C text, the words of .BI joined the way groff does"""
    m = re.search(r'(?ms)^\.S[Hh] +"?(?:SYNOPSIS|SYNTAX)"?[ \t]*\n(.*?)(?=^\.S[Hh] |\Z)', page)
    if not m:
        return ''
    out = []
    for line in m.group(1).split('\n'):
        w = line.split(None, 1)
        mac, rest = (w[0], w[1] if len(w) > 1 else '') if w and w[0].startswith('.') else ('', line)
        if mac == '.Ft':
            out.append(rest.strip('"') + ' ')
        elif mac == '.Fn':
            p = re.findall(r'"([^"]*)"|(\S+)', rest)
            p = [a or b for a, b in p]
            if p:
                out.append('%s(%s);' % (p[0], ', '.join(p[1:])))
        elif mac == '.Fo':
            out.append(rest + '(\x01')
        elif mac == '.Fa':
            out.append(rest.strip('"') + ',')
        elif mac == '.Fc':
            out.append(');')
        elif mac in ('.BI', '.BR', '.IR', '.RB', '.RI', '.IB'):
            # the pieces are glued, quoted ones keep their blanks
            out.append(('' if glue else ' ').join(a or b for a, b in re.findall(r'"([^"]*)"|(\S+)', rest)))
        elif mac in ('.B', '.I'):
            out.append(rest.replace('"', ''))
        elif mac:
            continue
        else:
            out.append(rest)
    s = '\n'.join(out)
    s = re.sub(r'\\f[BIRP]', '', s).replace('\\-', '-').replace('\\&', '')
    s = s.replace(',)', ')').replace(',\n);', ');').replace('\x01', '')
    return re.sub(r'(?m)^[ \t]*#.*$', '', s)


PROTO = re.compile(r'((?:[A-Za-z_]\w*[ \t\n\*]+)+\**)\s*\b([a-z_]\w*)\s*\(((?:[^()]|\((?:[^()]|\([^()]*\))*\))*)\)[ \t]*(?:;|$)', re.M)


def main():
    verbose = '-v' in sys.argv[1:]
    decls, names = declarations()
    found, skipped = [], []
    for path in sorted(glob.glob(os.path.join(ROOT, 'lib/**/*.3'), recursive=True)):
        page = read(path)
        rel = os.path.relpath(path, ROOT)
        if page.startswith('.so '):
            continue
        protos = PROTO.findall(synopsis(page, False))
        if not protos:
            skipped.append(rel)
            continue
        words = lambda g: re.findall(r'\w+', synopsis(page, g))
        if words(True) != words(False):
            found.append(('glued', rel, ''))
        for ret, name, args in protos:
            ret = ret.split(';')[-1]
            if 'typedef' in ret:
                continue
            if name not in decls:
                if name not in names:
                    found.append(('gone', rel, name))
                continue
            args = [norm(a) for a in split_args(args)]
            ret = norm(ret, False)
            dret, dargs = decls[name][:2]
            if len(args) != len(dargs):
                found.append(('args', rel, '%s: %d, header %d: %s' % (name, len(args), len(dargs), ', '.join(dargs))))
            elif args != dargs or ret != dret:
                diff = ['%s != %s' % (a, b) for a, b in zip([ret] + args, [dret] + dargs) if a != b]
                found.append(('type', rel, name + ': ' + '; '.join(diff)))

    for kind, rel, text in found:
        print('%-5s %s %s' % (kind, rel, text))
    if verbose:
        for rel in skipped:
            print('skip  %s' % rel)
    kinds = [k for k, _, _ in found]
    print(', '.join('%d %s' % (kinds.count(k), k) for k in ('gone', 'glued', 'args', 'type')) +
          ', %d pages without a prototype' % len(skipped), file=sys.stderr)
    return 1 if found else 0


if __name__ == '__main__':
    sys.exit(main())
