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

- **Network: GitHub only.** Once a day, unless you turn it off in Settings > About > Look for new versions,
  KaiJisho asks GitHub's API for its latest release (`api.github.com/repos/mizuiroame/kaijisho/releases/latest`),
  with nothing of yours in the request: no searches, no words, no settings, no statistics. The same answer says whether
  there are newer dictionary files. The same question is asked when you choose Settings > Data > Look for new data, or
  Download (or A on the screen without a dictionary). If you choose to install a new version or download the
  dictionary, it downloads `KaiJisho.nro`, or the release's `kd2-*.db.zst` files, from this repository's release
  (GitHub's download hosts). Nothing you look up ever leaves the console, and the network isn't started until a check
  is due or asked for.
- **Updates** install only when you ask, from this repository's releases, over `KaiJisho.nro` in `sdmc:/switch/`
  (never another file), after checking the size and the SHA-256 GitHub gives. A version that needs dictionary files
  of another format isn't installed from the app: it says which data zip to get. From `sdmc:/brewstore/apps/` the app
  only says a new version is out; Brewstore updates it. The releases aren't signed.
- **Dictionary downloads** take only this release's `kd<format>-core|examples|names-<date>.db.zst` files of the
  format this version reads (the names only once they were asked for), with GitHub's SHA-256, at most 400 MB each.
  Each is unpacked as it comes into `data/<name>.db.part`; the database's size must be in the zstd frame (512 MB at most) and fit on the card. Only a file that matches the
  SHA-256, is whole and opens as this version's database becomes `.db`; anything else is deleted. Then, with the
  databases closed, the older files of the same package (`kd*-core-*.db` with an older date) are deleted, and nothing
  else in the folder.
- **What it reads**: the databases in its `data` folder (`kd2-*.db`), only to read, and the files below. It writes there
  only the dictionary downloads you ask for.
- **What it writes**, in its `config` folder: the settings (`settings.txt`), the favorites and the history
  (`favorites.txt`, `history.txt`: the words you keep and open), `kaijisho.log` with what failed (file names and error
  numbers), and `error.txt` if it can't start. When you ask, the favorites for Anki, `favorites-anki.txt`, next to
  `config`. Nothing there is encrypted: whoever has the card can read it. The history
  can be turned off in Settings > Search and cleared in the + menu.

## Untrusted input

- **The databases** are SQLite files. They're opened only to read, with SQLite 3.54.1 built without extension loading,
  in its defensive mode, with a schema that can't run functions and cell sizes checked; only KaiJisho's own queries run.
  A database of another program, another package or a newer format is refused.
- **Their records** are unpacked by zstd with a limit of 1 MB each, and read with every size checked against what's left.
- **What you type** is bound to the queries, never part of them; words for the full text index are cut to letters and
  digits.
- **GitHub's answer** is read by Jansson, up to 512 KB; only a release file of this repository with an x.y.z tag and a
  SHA-256 is taken. The downloaded `.zst` files are unpacked by zstd's streaming decoder; both readers are fuzzed. **libcurl** is devkitPro's (7.69.1, from 2020): vulnerabilities have been fixed in curl since.
  Its addresses are https, a redirect can't lead to plain http, and the certificate is checked.
- **Hardening.** The `.nro` is built with `-fstack-protector-strong` and `-fwrapv`. The host tests run under
  AddressSanitizer, UndefinedBehaviorSanitizer and ThreadSanitizer, with databases damaged at random.
- **Libraries** are listed with their licenses in [docs/legal.md](docs/legal.md).

Releases aren't signed: check the SHA-256 in the release notes. Only use databases from this project's releases or that
you built yourself.
