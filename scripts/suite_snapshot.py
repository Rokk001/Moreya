"""Check suite results of run-checks.py: one log per result and a final snapshot-integrity check."""
import hashlib
import os
from pathlib import Path
import subprocess


## Runs one Git command in the repository and returns its trimmed output; fails on a non-zero exit.
def git(repo, *args):
    return subprocess.check_output(['git','-C',str(repo),*args],text=True,encoding='utf-8',timeout=30).strip()


## Returns the SHA-256 of a file, read in blocks so a large executable is never held in memory.
def digest(path):
    value=hashlib.sha256()
    with Path(path).open('rb') as source:
        for block in iter(lambda: source.read(1024*1024), b''):
            value.update(block)
    return value.hexdigest()


## Returns the hashes of the build outputs the checks read (executables, libraries, configs, symbols).
def build_artifacts(repo):
    directory=Path(repo)/'build/windows'
    return {p.relative_to(repo).as_posix():digest(p) for p in sorted(directory.glob('*'))
            if p.is_file() and p.suffix.lower() in ('.exe','.dll','.cfg','.pdb')}


## Owns the complete required check list of one run and its final results.
class Session:
    ## Captures commit, build outputs and the complete required list before any result.
    def __init__(self, repo, output, checks, artifacts):
        self.repo=Path(repo).resolve(); self.output=Path(output).resolve()
        self.logs=self.output.with_suffix('.checks'); self.logs.mkdir(parents=True,exist_ok=True)
        self.head=git(self.repo,'rev-parse','HEAD'); self.artifacts=dict(artifacts)
        self.checks=list(checks)+['snapshot-integrity']; self.results={}; self.attempt=0
        if len(set(self.checks))!=len(self.checks):
            raise RuntimeError('Duplicate required check ID')
        self.initial_error=self.verify()

    ## Detects a changed commit, changed tracked files or changed build outputs without repairing or hiding them.
    def verify(self):
        if git(self.repo,'rev-parse','HEAD')!=self.head:
            return 'Checked commit changed during checks'
        if git(self.repo,'status','--porcelain','--untracked-files=no'):
            return 'Tracked files differ from the checked commit'
        for name, expected in self.artifacts.items():
            path=(self.repo/name).resolve()
            if not path.is_relative_to(self.repo) or not path.is_file() or digest(path)!=expected:
                return 'Declared build artifact changed or disappeared: '+name
        return ''

    ## Writes the entire output of one attempt to its own log and keeps the real exit code of a final attempt.
    def result(self, check, code, output, final=True, **details):
        if check not in self.checks or check in self.results or type(code) is not int:
            raise RuntimeError('Invalid or replaced final check result: '+check)
        self.attempt+=1
        log=self.logs/('%04d.log'%self.attempt)
        with log.open('w',encoding='utf-8',newline='') as stream:
            stream.write(output); stream.flush(); os.fsync(stream.fileno())
        if final:
            self.results[check]=code

    ## Marks every missing check as failed, adds the snapshot-integrity result and returns 1 if any check failed.
    def finish(self):
        for check in self.checks:
            if check not in self.results and check!='snapshot-integrity':
                self.result(check,125,'Required check did not complete; prerequisite or runner failure',kind='missing-result')
        problem=self.initial_error or self.verify()
        self.result('snapshot-integrity',1 if problem else 0,problem or 'Commit, tracked files and declared artifacts unchanged')
        return int(any(self.results.values()))
