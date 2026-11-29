# Notes for AI coding assistants

These instructions apply to every change made to this repository with an AI assistant.

## Coding style

- Write variable types out explicitly. Do not use `auto`, not even for iterators or
  return values (see issue #42):

  ```cpp
  std::map<Tile*, TileData*>::iterator it = mTileData.find(tile);
  Command::Result result = interface.tryExecuteClientCommand(cmd, mode, modeManager);
  ```

  When a closure is needed, give it a `std::function<...>` type; otherwise prefer a
  named function over a lambda.
- The project is built as C++11 (see `CMakeLists.txt`); do not rely on newer language
  features.
- Match the surrounding code: four-space indentation, braces on their own line,
  `if(condition)` without a space before the parenthesis, member variables prefixed
  with `m`, `OD_LOG_*` for logging and `OD_ASSERT_TRUE_MSG` for invariants.
- Keep changes focused on what was asked; do not reformat or restyle code that the
  change does not need to touch.

## Branches

- Every new feature or fix branch starts from the tip of main (origin/main), never from shaders-improvement. Nothing is committed directly on main. No upstream pull requests are created any more. A pull request is only created when the owner explicitly instructs it. The pull request coverage check is informational only and never blocks an integration.

## Protected content

- Never copy or derive levels, maps, graphics, models, sounds, texts or data tables from
  commercial games. Only general ideas and generic terms may be used; everything else is
  created independently.
- Never use distinctive names from other games. Use the alias table in
  `docs/development/NAME-ALIASES.md` as the reference for our own names.
- Never cite another game, its publisher or any outside source for rules, values or names
  in code, comments, docs, commits, branch names or PR texts.
- Data from commercial games used for local testing stays outside the repository and is
  never committed.
- Every new asset needs a `CREDITS` entry with source and licence in the same commit;
  AI-generated assets are marked as such.
- `scripts/check-protected-content.py` checks pushes against these rules. Install it once
  per clone as the `pre-push` hook (a small wrapper in the shared hooks directory that
  calls the script); it needs a local term list and blocks the push if that list is missing.

## Which file belongs where

- Before adding a file or making a worktree, read `README-REPOS.md` in the root of Moreya-Internal and follow it: game code
  and the tools the build, the game or a public check uses go in this repository; Mario's private tools go in `tools/` of
  Moreya-Internal and never here, because this repository is public; content goes in Moreya-Content; plans, state and
  notes go in Moreya-Internal; binaries go on G:; and a worktree is made in the repository of the work. Hooks refuse
  misplaced files.

## Binary and large archive files

- Before writing anything to the G: share, read `README-BINARIES.md` and follow it: only binary files of a plan go there, into that plan's folder; never backups or worktree copies, outputs, logs, caches, scratch or review images, and never text. Run its store check before reporting a file as stored.
- Binary and large archive files (Blender sources, renders, zips, backups, exports and any non-text file that is not a tracked game asset) are never stored in the Git repository.
- Asset sources live outside the repository in the folder named by the environment variable ODP_ASSETS_SRC; scripts and checks read them from there, else from <repo>/assets-src. Never create assets-src inside a worktree; save new asset sources directly under ODP_ASSETS_SRC.

## Test performance

- New and changed tests use events or observable conditions for synchronization, stop waiting immediately on success,
  and have bounded timeouts. Fixed sleeps are not synchronization. Preserve intentional input durations and observation windows.
- Prefer a controllable test clock for time-dependent logic. Real elapsed time is reserved for behavior that actually
  requires it. Preserve all assertions, failure cases and test isolation when optimizing.
- Create only the necessary fixtures, conversions, processes and compiled probes. Reuse preparation within a test run
  where isolation permits; never reuse stale outputs to claim a passing check.
- After the first permitted run, the responsible agent reviews the measured runtime before reporting the work complete.
  If the first permitted run is the regular integration run, review its timing artifacts then; do not start an extra
  full build to collect measurements. Investigate and remove avoidable waiting and duplicate work.
- The ODP profiled check wrapper writes `checks-<run>.timings.json` and `checks-<run>.timings.txt` next to the check result.
  Review the slowest tests and every `REVIEW` entry. Over 30 seconds requires investigation and a reason; over 120 seconds
  requires separate measurements of setup and test phases. A regression exceeds the comparable base by more than 25 percent
  and at least 5 seconds. These are investigation thresholds, not automatic test failures or permission to loosen a test.
- Comparisons require a successful baseline for the exact base commit on the same host, interpreter, runner and settings.
  Foreign build/game load, unknown load, retries or missing baselines cannot establish a runtime regression. Investigate
  absolute long runtimes anyway and confirm suspected regressions under comparable conditions; do not infer a speedup
  or slowdown from an overloaded run. History is local to the shared Git directory and never committed.
- Tests may emit phase measurements as `ODP_TEST_PHASE {"name":"setup","seconds":1.25}`. Measure with a monotonic clock;
  do not print invented timings. The wrapper records all attempts, including time spent before a retry.
- Every new/changed test's result report includes its command, measured runtime, timing-report location, findings,
  optimization/recheck evidence, and a concrete reason for each remaining long test. Any unreviewed finding remains an
  open technical item for the responsible agent, not a gameplay question for the owner. Removing assertions, skipping
  cases, increasing timeouts or falsifying measurements is not a performance fix.

## Load tests
- Every integration runs exactly one load test: start the game, load one level and let it
  run briefly. If level files were changed in the integration, only those levels are loaded
  in addition. There are no sample levels and no run over all maps.
- The full load test of all levels runs only when the owner explicitly asks for it.

- Check scripts, load tests and the pre-push hook are never removed, weakened or bypassed.
  If a check measures wrongly, correct the check openly and report it to the owner first.

## Tool-Pfade

- Dependency root: `%USERPROFILE%\build-deps` (default in `scripts/win32/windows-paths.ps1`, overridable with `BUILD_DEPS_ROOT`); Python 3.14 at `%LOCALAPPDATA%\Programs\Python\Python314`
- `BUILD_MP_JOBS` (environment variable, default off) enables MSVC `/MP<N>` for the `opendungeons-plus` target; set it per machine and plan for about 0.8 GB RAM per job.
- OgreXMLConverter.exe: `%USERPROFILE%\build-deps\install\bin\OgreXMLConverter.exe`
- blender.exe: `%LOCALAPPDATA%\Microsoft\WindowsApps\blender-launcher.exe` if present, else `C:\Program Files\Blender Foundation\Blender <version>\blender.exe` (winget install); with the Store app `blender.exe` itself is not directly executable; call `--background <blend> --python <script>`
- cl.exe (VS 2026 Build Tools): `C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Tools\MSVC\14.51.36231\bin\Hostx64\x64\cl.exe`
- vcvars64.bat: `C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat`
- cmake.exe (4.4.1; CMake generator `Visual Studio 18 2026`): `%USERPROFILE%\build-deps\tools\cmake-4.4.1-windows-x86_64\bin\cmake.exe`

Diese Pfade direkt verwenden, nie danach suchen.

## Builds

- Work on a feature or fix branch never runs a full build.
- Before a branch is merged into main, the current origin/main is merged into it and all conflicts are
  resolved so that the content of both sides is kept completely; the release build must succeed and the load test must
  be green.
- The full check run (all check scripts, including those in source/tests that compile small C++ probes with cl) runs
  only for a main release: a release build in which major, minor or patch changes (for example 0.7.4.N to 0.7.5.1).
  A release build that only increases the build number (0.7.4.N to 0.7.4.N+1) runs no full check run. Feature and fix
  branches still run the checks of the files they change before they are pushed.
- Every release build that is merged into main and deployed gets the next build number (version 0.7.3.N); branch and test builds use build number 0. Major, minor and patch version change only on the owner's explicit instruction: never automatically; an agent may at most propose such a version change (for example 0.7.4.N to 0.7.5.1), and the owner decides. When major, minor or patch changes (for example 0.7.3 to 0.7.4), the build number starts again at 1 (0.7.4.1); otherwise every release build only increases the last digit. `scripts/next-build-number.py` computes N by comparing OD_MAJOR_VERSION, OD_MINOR_VERSION and OD_PATCH_LEVEL in CMakeLists.txt with the last deployed state.

## Working rules

- Pull requests are opened only on the owner's explicit order. A pull request contains nothing personal: no personal paths, no work rules, no agent files (`.claude/`, `AGENTS.md`), no internal planning documents. `CLAUDE.md` in a pull request branch equals the base version plus only the section "Protected content"; check the diff before opening.
- Never use `git commit --amend`, `git reset`, `git update-ref` or any other ref rewrite, also not for unpushed commits. A wrong commit message stays; corrections are new commits. If a guard or hook blocks a git command, stop and report instead of working around it. No force push.
- Never remove an existing comment; update it when its code changes. Every new or changed function, method and class gets a short Doxygen-style comment, and every new or changed Boost test case gets a short comment saying what it checks.
- Commit messages are English and plain, say what changed and why, and carry no AI attribution.
- Check scripts use fixed expected values that match the state of the branch, counted once and named in the commit; they never derive the expected value at run time from the code under test. A check that is red on the branch and green on `origin/main` is a regression of the branch and is fixed on the branch, never in the check.
- Review fixes go into a fix branch from the tip of `main`; they are never pushed to a pull request head unless the owner orders it separately.
- Technical test adjustments (stubs, sample texts, calls, formal adaption of a check to a new layout) are done without asking; gameplay behaviour, values and level layout are the owner's decisions.
- Before removing a worktree, follow the Git workflow (`GIT-WORKFLOW.md`, rule 9) and `README-BINARIES.md`: a worktree whose HEAD is in `origin/main` and that has no uncommitted work is removed with `git worktree remove` without `--force`; work that is not in `origin/main` is first kept as a tag `archive/<name>`; untracked outputs, logs and caches are dropped, any other untracked file is reported to the owner before removal. Nothing is copied to G: or any other drive as a backup. Branches stay.
- Internal planning documents, design reference images and notes are never stored in this repository and never referenced from tracked files.
- No absolute personal paths in tracked files: use the file name, a neutral word or an environment variable.
