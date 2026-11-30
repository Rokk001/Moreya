#!/usr/bin/env python3
"""Refuses files that lie in the wrong repository (rule README-REPOS.md of Moreya-Internal).

Runs as a hook in the game repository (Moreya), the content repository (Moreya-Content) and the text repository
(Moreya-Internal). Only files that a commit or push adds are checked; files that already lie in origin/main are left to
the cleanup of the repository placement plan.

Usage:
    check-repo-placement.py pre-commit            files added in the index
    check-repo-placement.py pre-push <remote> <url>   files added by the pushed commits (refs on stdin)
    check-repo-placement.py --self-test

The repository kind is read from git config `moreya.repo` (game, content or internal); without it the hook refuses, so
that a missing setup cannot let misplaced files through.
"""
import os
import subprocess
import sys
import tempfile

## Script and code kinds: they belong in the game repository.
SCRIPT_EXTS = {".py", ".ps1", ".psm1", ".sh", ".bat", ".cmd", ".js"}
CODE_EXTS = SCRIPT_EXTS | {".cpp", ".h", ".hpp", ".c", ".cc", ".cmake"}
## Content kinds of the game: they belong in the content repository.
CONTENT_EXTS = {".mesh", ".skeleton", ".material", ".png", ".jpg", ".jpeg", ".dds", ".tga", ".bmp", ".ogg", ".wav",
                ".mp3", ".flac", ".level", ".particle", ".imageset", ".layout", ".font", ".ttf", ".otf", ".scheme",
                ".looknfeel", ".compositor", ".glb", ".gltf"}
## Binary sources and archives that never belong in Git: they belong on G:.
BINARY_EXTS = {".blend", ".blend1", ".zip", ".7z", ".rar", ".psd", ".kra", ".xcf", ".fbx", ".obj", ".exe", ".dll",
               ".pdb", ".pyc"}
## Text kinds the text repository keeps.
TEXT_EXTS = {".md", ".txt", ".json", ".jsonl", ".cfg", ".csv", ".yml", ".yaml", ".toml", ".ini", ".html", ".css"}
## Folders of the game repository whose content files are public documentation, packaging or test data.
GAME_PUBLIC_DIRS = ("dist/", "screenshots/", "docs/", "licenses/", "source/tests/")

GAME, CONTENT, INTERNAL = "game", "content", "internal"
NAMES = {GAME: "Moreya", CONTENT: "Moreya-Content", INTERNAL: "Moreya-Internal"}


## Runs git in cwd and returns its standard output; raises on failure.
def git(cwd, *args, data=None):
    r = subprocess.run(["git", "-C", cwd] + list(args), input=data, capture_output=True, text=True,
                       encoding="utf-8", errors="replace")
    if r.returncode:
        raise RuntimeError("git %s: %s" % (" ".join(args), r.stderr.strip()))
    return r.stdout


## Returns the repository where path belongs if it may not lie in a repository of the given kind, else None.
def misplaced(kind, path):
    p = path.replace("\\", "/")
    name = p.rsplit("/", 1)[-1].lower()
    ext = os.path.splitext(name)[1]
    parts = p.split("/")
    if "__pycache__" in parts or "out" in parts[:-1] or ext in BINARY_EXTS:
        return "G: (binary) or nowhere (output, cache)" if ext in BINARY_EXTS else "nowhere (output or cache)"
    if kind == GAME:
        if p.startswith("docs/internal/"):
            return NAMES[INTERNAL]
        if ext in CONTENT_EXTS and not p.startswith(GAME_PUBLIC_DIRS):
            return NAMES[CONTENT]
        return None
    if kind == CONTENT:
        if ext in CODE_EXTS:
            return NAMES[GAME]
        return None
    # Text repository: rule texts at the root, plans and state below docs-internal, Mario's private tools below tools/.
    # HaiveQueen files (.haivequeen/) belong in no Moreya repository.
    if p.startswith("tools/") and ext not in CONTENT_EXTS:
        return None
    if ext in CODE_EXTS:
        if p.startswith("docs-internal/projects/"):
            return None
        return NAMES[INTERNAL] + " tools/ (private tool) or " + NAMES[GAME] + " (tool of the game or its public checks)"
    if ext in CONTENT_EXTS:
        return NAMES[CONTENT] + " or G:"
    if len(parts) == 1:
        return None if (ext in TEXT_EXTS or name == ".gitignore") else NAMES[GAME]
    if parts[0] == ".haivequeen":
        return "HaiveQueen-Internal (HaiveQueen files belong in no Moreya repository)"
    if parts[0] == "docs-internal" and (ext in TEXT_EXTS or name == ".gitignore"):
        return None
    return NAMES[INTERNAL] + " tools/ (private tool) or nowhere (work leftovers)"


## Returns the paths added in the index of the repository at cwd.
def staged_added(cwd):
    return [l for l in git(cwd, "diff", "--cached", "--name-only", "--diff-filter=AR", "-z").split("\0") if l]


## Returns the paths that the commits of local_sha add compared with the remote state (or origin/main for a new ref).
def pushed_added(cwd, local_sha, remote_sha):
    if set(remote_sha) == {"0"}:
        try:
            base = git(cwd, "merge-base", local_sha, "origin/main").strip()
        except RuntimeError:
            return []
    else:
        base = remote_sha
    added = [l for l in git(cwd, "diff", "--name-only", "--diff-filter=AR", "-z", base, local_sha).split("\0") if l]
    try:
        in_main = set(l for l in git(cwd, "ls-tree", "-r", "--name-only", "-z", "origin/main").split("\0") if l)
    except RuntimeError:
        in_main = set()
    return [a for a in added if a not in in_main]


## Prints every refused path with the repository it belongs in and returns the number of refused paths.
def report(kind, paths):
    bad = [(p, misplaced(kind, p)) for p in paths]
    bad = [(p, t) for p, t in bad if t]
    if bad:
        print("check-repo-placement: %d file(s) do not belong in %s (README-REPOS.md of Moreya-Internal):"
              % (len(bad), NAMES[kind]), file=sys.stderr)
        for p, t in bad:
            print("  %s  ->  belongs in %s" % (p, t), file=sys.stderr)
    return len(bad)


## Reads the repository kind from git config moreya.repo.
def repo_kind(cwd):
    try:
        kind = git(cwd, "config", "--get", "moreya.repo").strip()
    except RuntimeError:
        kind = ""
    return kind if kind in NAMES else None


## Runs the hook named in argv and returns its exit code.
def main(argv):
    if argv[1:2] == ["--self-test"]:
        return self_test()
    cwd = os.getcwd()
    kind = repo_kind(cwd)
    if not kind:
        print("check-repo-placement: git config moreya.repo (game, content or internal) is not set; refusing.",
              file=sys.stderr)
        return 1
    if argv[1:2] == ["pre-commit"]:
        return 1 if report(kind, staged_added(cwd)) else 0
    if argv[1:2] == ["pre-push"]:
        paths = []
        for line in sys.stdin.read().splitlines():
            f = line.split()
            if len(f) == 4 and set(f[1]) != {"0"}:
                paths += pushed_added(cwd, f[1], f[3])
        return 1 if report(kind, sorted(set(paths))) else 0
    print(__doc__, file=sys.stderr)
    return 2


## Checks the rules on fixed paths and a staged commit in a temporary repository; returns 0 when all cases pass.
def self_test():
    cases = [
        (INTERNAL, "tools/x/build.py", False), (INTERNAL, "tools/x/sheet.png", True), (INTERNAL, "anim-work/run.py", True),
        (INTERNAL, "anim-work/scan.json", True), (INTERNAL, "docs-internal/projects/g-share/g_store_check.py", False),
        (INTERNAL, "docs-internal/projects/x/PLAN.md", False), (INTERNAL, "README-REPOS.md", False),
        (INTERNAL, "docs-internal/x.png", True), (INTERNAL, ".haivequeen/inbox/a.toml", True),
        (GAME, "models/New.mesh", True), (GAME, "materials/textures/New.png", True),
        (GAME, "source/Game.cpp", False), (GAME, "tools/x/build.py", False), (GAME, "dist/hicolor/a.png", False),
        (GAME, "docs/internal/PLAN.md", True), (GAME, "assets/a.blend", True),
        (CONTENT, "packages/x/models/A.mesh", False), (CONTENT, "packages/x/build.py", True),
        (CONTENT, "docs/X.md", False), (CONTENT, "tools/a/out/x.json", True),
    ]
    failed = 0
    for kind, path, refused in cases:
        ok = bool(misplaced(kind, path)) == refused
        failed += not ok
        print("%s %s %s" % ("PASS" if ok else "FAIL", kind, path))
    with tempfile.TemporaryDirectory() as d:
        git(d, "init", "-q")
        os.makedirs(os.path.join(d, "work"))
        for f in ("work/a.py", "PLAN.md"):
            open(os.path.join(d, f), "w").close()
        git(d, "add", ".")
        got = sorted(staged_added(d))
        ok = got == ["PLAN.md", "work/a.py"] and report(INTERNAL, got) == 1
        failed += not ok
        print("%s staged commit in a temporary repository" % ("PASS" if ok else "FAIL"))
    print("self-test: %d failed" % failed)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
