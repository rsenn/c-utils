#!/usr/bin/env python3
"""Run small probe makefiles through GNU, Digital Mars, OrangeC and Pelles make.

Usage: make-probe.py [--lf] [case...]
The Windows makes run under wine in a throwaway prefix without a display, so a
crash in one of them cannot start a debugger registered in the user's prefix.
Results are described in doc/make-compat.md.
"""
import atexit, os, subprocess, sys, shutil, tempfile, time

LF = '--lf' in sys.argv
if LF: sys.argv.remove('--lf')
TMP = tempfile.mkdtemp(prefix='make-probe-')
ENV = {k: v for k, v in os.environ.items() if k not in ('SHELL', 'MAKEFLAGS', 'MFLAGS', 'MAKELEVEL', 'DISPLAY', 'WAYLAND_DISPLAY')}
ENV.update(WINEDEBUG='-all', WINEPREFIX=os.path.join(TMP, 'wine'))

def setup():
    quiet = dict(env=ENV, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=300)
    subprocess.run(['wineboot', '-i'], **quiet)
    subprocess.run(['wine', 'reg', 'add', r'HKCU\Software\Wine\WineDbg', '/v', 'ShowCrashDialog', '/t', 'REG_DWORD', '/d', '0', '/f'], **quiet)
    for node in ('', r'\Wow6432Node'):
        subprocess.run(['wine', 'reg', 'delete', r'HKLM\Software' + node + r'\Microsoft\Windows NT\CurrentVersion\AeDebug', '/f'], **quiet)

def cleanup():
    subprocess.run(['wineserver', '-k'], env=ENV)
    shutil.rmtree(TMP, ignore_errors=True)

atexit.register(cleanup)

MAKES = {
    'gnu': ['make', '--no-print-directory', '-f', 'mk'],
    'dm':  ['wine', '/opt/digitalmars-8.28/bin/MAKE.EXE', '-fmk'],
    'om':  ['wine', '/opt/orangecc-6.0/bin/omake.exe', '-fmk'],
    'po':  ['wine', '/opt/pellesc-9/bin/pomake.exe', '/f', 'mk'],
}

def T(s): return s.replace('>', '\t', 0)

C = []
def case(name, mk, args=(), files=None, env=None):
    C.append((name, mk, args, files or {}, env or {}))

case('first-target', 'aa:\n\techo A\nbb:\n\techo B\n')
case('one-letter-target', 'a:\n\t@echo A\n')
case('macro-forms', 'X=1\nLONG=2\nall:\n\t@echo $(X) ${LONG} $X\n')
case('lazy-expand', 'A=$(B)\nB=late\nall:\n\t@echo [$(A)]\n')
case('colon-equals', 'B=early\nA:=$(B)\nB=late\nall:\n\t@echo [$(A)]\n')
case('plus-equals', 'A=x\nA+=y\nall:\n\t@echo [$(A)]\n')
case('query-equals', 'A?=q\nall:\n\t@echo [$(A)]\n')
case('cmdline-wins', 'A=file\nall:\n\t@echo [$(A)]\n', ['A=cmd'])
case('env-vs-file', 'PVAR=file\nall:\n\t@echo [$(PVAR)]\n', env={'PVAR': 'env'})
case('env-import', 'all:\n\t@echo [$(PVAR)]\n', env={'PVAR': 'env'})
case('subst-ref', 'S=a.c b.c\nall:\n\t@echo [$(S:.c=.o)]\n')
case('nested-name', 'A=B\nB=deep\nall:\n\t@echo [$($(A))]\n')
case('functions', 'S=a.c b.c\nall:\n\t@echo [$(subst .c,.o,$(S))] [$(wildcard m*)]\n')
case('dollar-dollar', 'all:\n\t@echo a$$b\n')
case('autos-explicit', 'out: d1 d2\n\t@echo at=$@ lt=$< star=$* q=$? hat=$^ all=$** bang=$!\n', files={'d1': 1, 'd2': 3, 'out': 2})
case('autos-DF', 'sub/out: d1\n\t@echo [$(@D)] [$(@F)]\n', files={'d1': 2, 'sub/x': 1})
case('suffix-rule', '.SUFFIXES: .x .y\n.x.y:\n\t@echo lt=$< at=$@ star=$*\nall: f.y\n', ['all'], files={'f.x': 1})
case('suffix-rule-first', '.SUFFIXES: .x .y\nall: f.y\n.x.y:\n\t@echo lt=$< at=$@ star=$*\n', files={'f.x': 1})
case('suffix-no-SUFFIXES', 'all: f.y\n.x.y:\n\t@echo lt=$<\n', files={'f.x': 1})
case('pattern-rule', 'all: f.y\n%.y: %.x\n\t@echo lt=$< star=$*\n', files={'f.x': 1})
case('rule-path-braces', 'all: f.y\n{src}.x.y:\n\t@echo lt=$<\n', files={'src/f.x': 1})
case('continuation-macro', 'A=one \\\n    two\nall:\n\t@echo [$(A)]\n')
case('continuation-bang', 'A=one !\ntwo\nall:\n\t@echo [$(A)]\n')
case('comment-trailing', 'A=v # c\nall: # c\n\t@echo [$(A)]\n')
case('comment-escaped', 'A=a\\#b\nall:\n\t@echo [$(A)]\n')
case('comment-caret', 'A=a^#b\nall:\n\t@echo [$(A)]\n')
case('semicolon-recipe', 'all: ; @echo semi\n')
case('space-recipe', 'all:\n    @echo spaced\n')
case('blank-in-recipe', 'all:\n\t@echo 1\n\n# c\n\t@echo 2\n')
case('multi-target', 'aa bb: \n\t@echo t=$@\n', ['aa', 'bb'])
case('merge-deps', 'all: aa\nall: bb\n\t@echo cmd\naa:\n\t@echo a\nbb:\n\t@echo b\n')
case('double-colon', 'all::\n\t@echo one\nall::\n\t@echo two\n')
case('echo-default', 'all:\n\techo shown\n')
case('fail-extern', 'all:\n\tcmd /c exit 3\n\t@echo after\n')
case('fail-shellcmd', 'all:\n\t@type nosuchfile\n\t@echo after\n')
case('fail-redirect', 'all:\n\t@cmd /c exit 3 > out.txt\n\t@echo after\n')
case('dash-prefix', 'all:\n\t-cmd /c exit 3\n\t@echo after\n')
case('dash-number', 'all:\n\t-4 cmd /c exit 3\n\t@echo after\n')
case('phony', '.PHONY: all\nall:\n\t@echo ran\n', files={'all': 1})
case('uptodate', 'out: d1\n\t@echo rebuilt\n', files={'d1': 1, 'out': 2})
case('same-time', 'out: d1\n\t@echo rebuilt\n', files={'d1': 2, 'out': 2})
case('no-rule', 'all: nothing\n\t@echo x\n')
case('keep-going', 'all: aa bb\naa:\n\tcmd /c exit 3\nbb:\n\t@echo b-built\n', ['-k'])
case('dry-run', 'all:\n\t@echo x > made\n', ['-n'])
case('question', 'out: d1\n\t@echo x\n', ['-q'], files={'d1': 2})
case('silent-opt', 'all:\n\techo s\n', ['-s'])
case('ignore-target', '.IGNORE:\nall:\n\tcmd /c exit 3\n\t@echo after\n')
case('silent-target', '.SILENT:\nall:\n\techo quiet\n')
case('special-no-colon', '.SILENT\nall:\n\techo quiet\n')
case('default-target', '.DEFAULT:\n\t@echo dflt $@\nall: nothing\n', ['all'])
case('make-macro', 'all:\n\t@echo [$(MAKE)] [$(MAKEFLAGS)] [$(MAKEDIR)] [$(CURDIR)]\n', ['-s'])
case('include', 'include inc\nall:\n\t@echo [$(I)]\n', files={'inc': 'I=inc\n'})
case('include-dash', '-include nothing\nall:\n\t@echo ok\n')
case('include-bang', '!include inc\nall:\n\t@echo [$(I)]\n', files={'inc': 'I=inc\n'})
case('ifeq', 'A=1\nifeq ($(A),1)\nB=yes\nelse\nB=no\nendif\nall:\n\t@echo [$(B)]\n')
case('ifeq-quoted', 'VAR=1\nifeq "$(VAR)" "1"\nRES=yes\nelse\nRES=no\nendif\nall:\n\t@echo [$(RES)]\n', ['all'])
case('ifeq-unequal', 'VAR=1\nifeq ($(VAR),2)\nRES=yes\nelse\nRES=no\nendif\nall:\n\t@echo [$(RES)]\n', ['all'])
case('ifdef', 'VAR=1\nifdef VAR\nRES=yes\nelse\nRES=no\nendif\nall:\n\t@echo [$(RES)]\n', ['all'])
case('bang-if', 'A=1\n!if $(A) == 1\nB=yes\n!else\nB=no\n!endif\nall:\n\t@echo [$(B)]\n')
case('dot-if', 'A=1\n.if $(A) == 1\nB=yes\n.else\nB=no\n.endif\nall:\n\t@echo [$(B)]\n')
case('inline-file', 'all:\n\t@type <<\nhello\n<<\n')
case('wildcard-dep', 'all: *.q\n\t@echo [$**] [$^]\n', files={'a.q': 1, 'b.q': 1})
case('file-as-macro', 'all:\n\t@echo [$(fm)]\n', files={'fm': 'from-file\n'})
case('builtin-cc', 'all: h.obj\n', ['-n'], files={'h.c': 1})

case('colon-eq-long', 'VAR:=hi\nall:\n\t@echo [$(VAR)]\n', ['all'])
case('colon-eq-long-ref', 'BEE=early\nVAR:=$(BEE)\nBEE=late\nall:\n\t@echo [$(VAR)]\n', ['all'])
case('plus-long', 'VAR=x\nVAR+=y\nall:\n\t@echo [$(VAR)]\n', ['all'])
case('cond-long', 'VAR?=q\nall:\n\t@echo [$(VAR)]\n', ['all'])
case('cmdline-long', 'all:\n\t@echo [$(VAR)]\n', ['all', 'VAR=cmd'])
case('D-var', 'all:\n\t@echo [$(A)]\n', ['-DA=dee'])
case('phony-exists', '.PHONY: zz\nzz:\n\t@echo ran\n', files={'zz': 1})
case('phony-exists-all', '.PHONY: all\nall:\n\t@echo ran\n', files={'all': 1})
case('no-final-newline', 'all:\n\t@echo one\n\t@echo two')
case('trailing-bang', 'all:\n\t@echo hi!\n\t@echo next\n')
case('same-time-exact', 'out: d1\n\t@echo rebuilt\n', files={'d1': 2, 'out': 2})
case('newer-2of2', 'out: d1 d2\n\t@echo rebuilt $? / $**\n', files={'d1': 1, 'd2': 3, 'out': 2})
case('missing-target', 'out: d1 d2\n\t@echo at=$@ lt=$< star=$* q=$? all=$**\n', files={'d1': 1, 'd2': 3})
case('shell-semantics', 'all:\n\t@cd sub\n\t@cd\n', files={'sub/x': 1})
case('recursive-loop', 'VAR=$(VAR) x\nall:\n\t@echo $(VAR)\n')
case('bang-each', 'all: d1 d2\n\t@!echo item $**\n', files={'d1': 1, 'd2': 1})
case('if-expr', '!if defined(VAR) || 2*3==6\nRES=yes\n!else\nRES=no\n!endif\nall:\n\t@echo [$(RES)]\n')
case('opt-e', 'PVAR=file\nall:\n\t@echo [$(PVAR)]\n', ['-e'], env={'PVAR': 'env'})
case('opt-i', 'all:\n\tcmd /c exit 3\n\t@echo after\n', ['-i'])
case('opt-t', 'out: d1\n\t@echo built\n', ['-t'], files={'d1': 2})
case('opt-r', 'all:\n\t@echo r\n', ['-r'])
case('opt-p', 'all:\n\t@echo p\n', ['-p'])
case('opt-S', 'all:\n\t@echo S\n', ['-S'])
case('opt-k', 'all: aa bb\naa:\n\tcmd /c exit 3\nbb:\n\t@echo b-built\n', ['-k'])
case('two-f', 'all:\n\t@echo [$(TWO)]\n', ['-f', 'two', '-f', 'mk', 'all'], files={'two': 'TWO=2\n'})
case('n-at-line', 'all:\n\t@echo hidden\n', ['-n'])
case('single-suffix', '.SUFFIXES: .x\n.x:\n\t@echo lt=$< at=$@\nall: prog\n', ['all'], files={'prog.x': 1})
case('bang-equals', 'VAR != echo sh\nall:\n\t@echo [$(VAR)]\n', ['all'])
case('triple-colon-eq', 'VAR ::= hi\nall:\n\t@echo [$(VAR)]\n', ['all'])
case('auto-qF', 'out: sub/d1\n\t@echo [$(?F)] [$(*F)] [$(<D)]\n', files={'sub/d1': 1})
case('precious-etc', '.POSIX:\n.PRECIOUS: all\n.NOTPARALLEL:\nall:\n\t@echo ok\n')
case('set-env', 'all:\n\t@set FOO=bar\n\t@set FOO\n')
case('env-export', 'PVAR=file\nall:\n\t@set PVAR\n', env={'PVAR': 'env'})
case('phony-po', '.PHONY: zz\nall: zz\nzz:\n\t@echo ran\n', files={'zz': 1})
def run(mk, args, files, env, cmd):
    d = tempfile.mkdtemp(dir=TMP)
    now = time.time() - 1000
    for n, v in files.items():
        p = os.path.join(d, n); os.makedirs(os.path.dirname(p), exist_ok=True)
        open(p, 'w').write(v if isinstance(v, str) else '')
        t = now + 10 * (v if isinstance(v, int) else 0); os.utime(p, (t, t))
    open(os.path.join(d, 'mk'), 'w', newline='' if LF or cmd[0] == 'make' else '\r\n').write(mk)
    args = list(args)
    if cmd[-2:] == ['/f', 'mk']:
        args = ['/' + a[1:] if a.startswith('-') else a for a in args]
    try:
        r = subprocess.run(cmd + args, cwd=d, env={**ENV, **env}, capture_output=True, timeout=40)
        out = (r.stdout + r.stderr).decode('latin-1').replace('\r', '')
        lines = [l.rstrip() for l in out.split('\n') if l.strip() and not l.startswith(('Digital Mars', 'Copyright', 'Written by'))]
        res = f"rc={r.returncode} " + ' | '.join(lines)[:260]
        if os.path.exists(os.path.join(d, 'made')): res += ' [made]'
    except subprocess.TimeoutExpired:
        res = 'TIMEOUT'
    shutil.rmtree(d)
    return res.replace(d, '.')

setup()
for name, mk, args, files, env in C:
    if len(sys.argv) > 1 and name not in sys.argv[1:]: continue
    print('##', name, ' '.join(args))
    for k, cmd in MAKES.items():
        res = run(mk, args, files, env, cmd)
        if 'Unhandled' in res: res = res.split(' | ')[0][:120]
        print(f'  {k:3} {res}')
    sys.stdout.flush()
