"""Shared by tools/trust/check-ratchet and check-hostile: git, and the base a change is compared
with (DECISIONS §6.11 in ycxx, §6.10 in libycxx; yrashk/ycxx#2011). ycxx and libycxx carry the
same file; change both."""
import subprocess


def git(root, *args, check=True):
    p = subprocess.run(['git', '-C', str(root), *args], capture_output=True, text=True)
    if check and p.returncode:
        raise RuntimeError(f'git {" ".join(args)}: {p.stderr.strip()}')
    return p.stdout if p.returncode == 0 else None


def resolve_base(root, base=None):
    """(commit, how): --base, else the merge-base with origin/main, else HEAD^1 when HEAD is a
    merge (CI's pull-request checkout); (None, None) when there is none."""
    if base:
        return git(root, 'rev-parse', '--verify', base).strip(), base
    mb = git(root, 'merge-base', 'HEAD', 'origin/main', check=False)
    if mb:
        return mb.strip(), 'merge-base with origin/main'
    if git(root, 'rev-parse', '--verify', '--quiet', 'HEAD^2', check=False):
        return git(root, 'rev-parse', 'HEAD^1').strip(), 'HEAD^1 (a merge)'
    return None, None


def show(root, rev, path):
    """The file at rev, or None when it does not exist there."""
    return git(root, 'show', f'{rev}:{path}', check=False)
