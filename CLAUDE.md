# CLAUDE.md

Instructions for Claude Code sessions in this repository.

## Project

Habitat automation for a pet snake's terrarium (temperature gradient,
humidity, feeding reminders) on an ESP32, core written in C. The control logic
is hardware-independent and runs against a simulator.

**Read `docs/decisions.md` first**: it lists every decision taken (with who
took it) and the decisions still waiting for the user. Never act on a pending
decision as if it were taken. When a new decision is made, add a row there in
the same commit as the change it causes.

Also read `README.md`, `docs/design.md` and `docs/deployment.md` before
changing behaviour.

## Working with the user

- The user is a computer engineering student learning Git and GitHub from
  zero. Claude does the coding, building and Git work; the user watches,
  approves and learns.
- Talk to the user in Turkish. Keep English technical terms as they are
  (commit, push, branch, virtual environment, ...); do not translate them.
- Before each Git or shell command, say in one sentence what it does and why.
  After it, point out the important line of its output.
- Ask before anything that is hard to undo: `push --force`, rewriting pushed
  history, deleting files or branches, changing GitHub settings.
- The GitHub sign-in (browser, password, 2FA, "Authorize") is always done by
  the user.

## Environment (user's machine)

- Windows, Git for Windows 2.56, Git Bash. Python 3.14 is installed.
- `python` may not be on PATH. If `python --version` fails, create the
  virtual environment with `py -m venv .venv`; after
  `source .venv/Scripts/activate`, `python` works.
- Git identity for commits:
  `340569381+dursunmelih@users.noreply.github.com` (GitHub noreply address).
  Check with `git config user.email` before the first commit.

## Commands

```bash
python -m pip install -e ".[dev]"
python -m pytest
python -m petcare simulate --hours 24
python -m petcare simulate --hours 8 --fault heater_stuck_on@2
git grep -n "TODO("        # open work items
```

## Conventions

- Conventional Commits in English: `feat:`, `fix:`, `docs:`, `chore:`,
  `test:`. One logical change per commit. Tests must pass at every commit.
- Placeholders are tagged `TODO(species)`, `TODO(hardware)` or
  `TODO(alerts)`. Keep tagging anything that waits on those decisions.
- Never commit secrets (Wi-Fi passwords, API keys). They belong in `.env` or
  `config/local*.toml`, both ignored by `.gitignore`.

## Safety rules (do not weaken)

- Never invent care values for a species; values come from cited care
  sources, chosen with the user.
- On a sensor fault (missing, stale, implausible reading) the actuator turns
  off and a critical alert is raised. Over `hard_max` the heater is forced off.
- A hardware thermostat or thermal cut-off stays in series with any heater.
  Software alone cannot stop a relay that failed closed.
- Follow the staged plan in `docs/deployment.md`; the animal moves in only
  after stage 3 is stable.
