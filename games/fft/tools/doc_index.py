#!/usr/bin/env python3
"""Keep games/fft/CLAUDE.md's index of every FFT document and skill current.

Every .md under games/fft that git tracks or does not ignore (x/ excluded) and every fft-* skill with its
references is listed by its first heading, grouped by folder; current/ (one current-state doc
per domain) comes first. history/ (dated reports, superseded plans) is not listed file by
file: each current/ doc points to its own. The index lives between two markers in CLAUDE.md;
the hand-written part above them is kept.

    doc_index.py           rewrite the index
    doc_index.py --check   exit 1 if the index is stale (ti-commit runs this); warn on a
                           live doc over DOC_MAX lines and a skill over SKILL_MAX lines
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
DOC_MAX = 400     # a live FFT doc longer than this costs an agent's context: split or move to history/
SKILL_MAX = 300   # a SKILL.md longer than this: move detail into its references/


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
    docs = live_docs()
    history = [p for p in tracked('games/fft/history/**/*.md')]
    groups = {}
    for p in docs:
        folder = p.parent.relative_to(FFT).as_posix()
        folder = 'games/fft' if folder == '.' else folder + '/'
        if folder == 'campaign/' and p.name.startswith('CORE_'):
            folder = 'campaign/ CORE_* (the core engine, one rule or measure per file)'
        groups.setdefault(folder, []).append(p)
    order = sorted(groups, key=lambda g: (g != 'current/', g != 'games/fft', g))
    for g in order:
        lines += ['', '## ' + g, '']
        lines += ['- ' + link(p) for p in groups[g]]
    if history:
        lines += ['', '## history/', '',
                  '- %d dated reports, journals and superseded plans, not listed here: '
                  'the current/ doc of their domain points to each.' % len(history)]
    return '\n'.join(lines + ['', END]) + '\n'


def live_docs():
    return [p for p in tracked('games/fft/*.md', 'games/fft/**/*.md')
            if not {'x', 'history'} & set(p.relative_to(FFT).parts) and p != OUT]


def oversized():
    """Warnings for live docs and skills an agent should not have to read whole."""
    out = []
    for p, cap in [(p, DOC_MAX) for p in live_docs()] + \
                  [(p, SKILL_MAX) for p in tracked('.claude/skills/*/SKILL.md')]:
        n = p.read_text(encoding='utf-8', errors='replace').count('\n')
        if n > cap:
            out.append((n, cap, p.relative_to(ROOT).as_posix()))
    return sorted(out, reverse=True)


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
        for n, cap, path in oversized():
            print('doc_index: warning: %s has %d lines (over %d)' % (path, n, cap), file=sys.stderr)
        if new != text:
            sys.exit('doc_index: games/fft/CLAUDE.md is stale: run games/fft/tools/doc_index.py')
        print('doc_index: games/fft/CLAUDE.md is current')
        return
    OUT.write_text(new, encoding='utf-8')
    print('doc_index: %d lines written' % new.count('\n'))


if __name__ == '__main__':
    main()
