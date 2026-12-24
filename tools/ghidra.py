"""Read-only Ghidra wrapper. Usage: ghidra.py decompile D3D.exe RVA ... [-o file]
    ghidra.py script D3D.exe Name.py [args]
"""
import glob
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
SCRIPTS = os.path.join(HERE, 'ghidra')


def install():
    d = os.environ.get('GHIDRA_INSTALL_DIR')
    if d:
        return d
    found = sorted(glob.glob('D:/Programs/ghidra_*'))
    if not found:
        sys.exit('set GHIDRA_INSTALL_DIR')
    return found[-1]


def build_dir():
    b = open(os.path.join(ROOT, 'vendor', 'current')).read().strip()
    return os.path.join(ROOT, 'vendor', b)


def headless(args):
    g = install()
    mem = os.environ.get('GHIDRA_MAXMEM', '4G')
    launch = os.path.join(g, 'support', 'launch.bat')
    cmd = [launch, 'fg', 'jdk', 'Ghidra-Headless', mem, '',
           'ghidra.app.util.headless.AnalyzeHeadless'] + args
    return subprocess.call(cmd)


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    op, rest = sys.argv[1], sys.argv[2:]
    b = build_dir()
    proj = os.path.join(b, 'ghidra')
    if op not in ('decompile', 'script') or len(rest) < 2:
        sys.exit(__doc__)
    if not os.path.isfile(os.path.join(proj, 'requiem.gpr')):
        sys.exit('Missing read-only project: ' + proj + '/requiem.gpr')
    common = [proj, 'requiem']
    mod, rest = rest[0], rest[1:]
    if op == 'decompile':
        out = None
        if '-o' in rest:
            i = rest.index('-o')
            out = rest[i + 1]
            rest = rest[:i] + rest[i + 2:]
        sys.exit(headless(common + ['-process', mod, '-noanalysis', '-readOnly',
                                    '-scriptPath', SCRIPTS, '-postScript', 'Decompile.py', out or '-'] + rest))
    if op == 'script':
        sys.exit(headless(common + ['-process', mod, '-noanalysis', '-readOnly',
                                    '-scriptPath', SCRIPTS, '-postScript'] + rest))
    sys.exit(__doc__)


if __name__ == '__main__':
    main()
