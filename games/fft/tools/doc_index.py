#!/usr/bin/env python3
"""Keep games/fft/CLAUDE.md's index of every FFT document and skill current.

Every .md under games/fft that git tracks or does not ignore (x/ excluded) and every fft-* skill with its
references is listed by its first heading, grouped by folder. The index lives
between two markers in CLAUDE.md; the hand-written part above them is kept.

    doc_index.py           rewrite the index
    doc_index.py --check   exit 1 if the index is stale (ti-commit runs this)
"""
import argparse
import re
import subprocess
import sys
from pathlib import Path

FFT = Path(__file__).resolve().parents[1]
ROOT = FFT.parents[1]
OUT = FFT / 'CLAUDE.md'
BEGIN = '<!-- doc-index:begin (tools/doc_index.py writes this part: do not edit it by hand) -->'
END = '<!-- doc-index:end -->'


def title(path):
    """The first '# ' heading, else a skill's frontmatter description, else the file name."""
    text = path.read_text(encoding='utf-8', errors='replace')
    m = re.search(r'^# +(.+?)\s*$', text, re.M)
    if m:
        return m.group(1).strip()
    m = re.search(r'^description: *(.+)$', text, re.M)
    return m.group(1).strip() if m else path.stem


def tracked(*patterns):
    out = subprocess.run(['git', 'ls-files', '--cached', '--others', '--exclude-standard', '--', *patterns], cwd=ROOT,
                         capture_output=True, text=True, check=True).stdout.split()
    return sorted(ROOT / p for p in out)


def link(path):
    rel = Path('../..') / path.relative_to(ROOT) if not path.is_relative_to(FFT) else path.relative_to(FFT)
    return '[%s](%s) -- %s' % (path.name if path.name != 'SKILL.md' else path.parent.name,
                               rel.as_posix(), title(path))


def index():
    lines = [BEGIN, '', '## Skills', '']
    for skill in tracked('.claude/skills/fft-*/SKILL.md'):
        lines.append('- ' + link(skill))
        for ref in tracked(str(skill.parent.relative_to(ROOT) / '**/*.md')):
            if ref != skill:
                lines.append('  - ' + link(ref))
    docs = [p for p in tracked('games/fft/*.md', 'games/fft/**/*.md')
            if 'x' not in p.relative_to(FFT).parts and p != OUT]
    groups = {}
    for p in docs:
        folder = p.parent.relative_to(FFT).as_posix()
        folder = 'games/fft' if folder == '.' else folder + '/'
        if folder == 'campaign/' and p.name.startswith('CORE_'):
            folder = 'campaign/ CORE_* (the core engine, one rule or measure per file)'
        groups.setdefault(folder, []).append(p)
    order = sorted(groups, key=lambda g: (g != 'games/fft', g))
    for g in order:
        lines += ['', '## ' + g, '']
        lines += ['- ' + link(p) for p in groups[g]]
    return '\n'.join(lines + ['', END]) + '\n'


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--check', action='store_true')
    a = ap.parse_args()
    text = OUT.read_text(encoding='utf-8')
    if BEGIN not in text or END not in text:
        sys.exit('doc_index: %s has no index markers' % OUT)
    head = text[:text.index(BEGIN)]
    new = head + index()
    if a.check:
        if new != text:
            sys.exit('doc_index: games/fft/CLAUDE.md is stale: run games/fft/tools/doc_index.py')
        print('doc_index: games/fft/CLAUDE.md is current')
        return
    OUT.write_text(new, encoding='utf-8')
    print('doc_index: %d lines written' % new.count('\n'))


if __name__ == '__main__':
    main()
