# Security policy

## Supported versions

Only the [latest release](https://github.com/mizuiroame/kaijisho/releases/latest) gets security fixes. Please check that
a problem still happens with it before reporting.

## Reporting a vulnerability

Please don't open a public issue for a security problem. Report it privately instead: on this repository's **Security**
tab, choose **Report a vulnerability**. Say which version you used, what you did and what happened, and, if you can,
attach the file that shows it.

KaiJisho is a hobby project kept by one person. Reports are read and answered as time allows; once a fix is released, the
report can be made public, and you're credited in the release notes unless you'd rather not be.

## Scope

In scope: KaiJisho's own code and how it uses its libraries. For instance, a database that can crash KaiJisho or make it
run code, or read or write files outside its own folders.

Out of scope: kaiHEN, the console's system software, and bugs that belong to a bundled library alone (please report those
upstream too).

## How KaiJisho handles your data

Under kaiHEN, homebrew runs with broad system access, so a bug in an app that reads untrusted files could affect the whole
console. KaiJisho keeps what it touches small:

- **No network.** KaiJisho never connects to anything: no updates, no statistics.
- **What it reads**: the databases in its `data` folder (`kd-*.db`), only to read, and the files below.
- **What it writes**, in its `config` folder: the settings (`settings.txt`), the favorites and the history
  (`favorites.txt`, `history.txt`: the words you keep and open), `kaijisho.log` with what failed (file names and error
  numbers), and `error.txt` if it can't start. Nothing there is encrypted: whoever has the card can read it. The history
  can be turned off in Settings > Search and cleared in the + menu.

## Untrusted input

- **The databases** are SQLite files. They're opened only to read, with SQLite 3.54.1 built without extension loading,
  in its defensive mode, with a schema that can't run functions and cell sizes checked; only KaiJisho's own queries run.
  A database of another program, another package or a newer format is refused.
- **Their records** are unpacked by zstd with a limit of 1 MB each, and read with every size checked against what's left.
- **What you type** is bound to the queries, never part of them; words for the full text index are cut to letters and
  digits.
- **Hardening.** The `.nro` is built with `-fstack-protector-strong` and `-fwrapv`. The host tests run under
  AddressSanitizer, UndefinedBehaviorSanitizer and ThreadSanitizer, with databases damaged at random.
- **Libraries** are listed with their licenses in [docs/legal.md](docs/legal.md).

Releases aren't signed: check the SHA-256 in the release notes. Only use databases from this project's releases or that
you built yourself.
