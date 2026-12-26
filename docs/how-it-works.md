# How Ullage works

Ullage follows the long commands you run in a terminal, without being told about them, and lets you hear each one as a glass
filling with water. This is how that is done, what was measured, and what went wrong on the way.

[Finding a job](#finding-a-job) · [Measuring the level](#measuring-the-level) · [When it refuses](#when-it-refuses) ·
[How a job ends](#how-a-job-ends) · [The sound of a glass filling](#the-sound-of-a-glass-filling) ·
[Who is heard, and when](#who-is-heard-and-when) · [The picture](#the-picture) · [How accurate is it?](#how-accurate-is-it) ·
[Wrong levels, and what fixed them](#wrong-levels-and-what-fixed-them) · [What is watched, and what isn't](#what-is-watched-and-what-isnt) ·
[Limits](#limits) · [How it was tested](#how-it-was-tested) · [What isn't known](#what-isnt-known) · [What came before](#what-came-before)

## Finding a job

Linux describes every running program in a folder called `/proc`. You may read about your own programs there without special
rights, and that is all Ullage uses. [`src/watch.cpp`](../src/watch.cpp) looks about three times a second.

A **job** is what you typed on one line. When a shell in a terminal starts a command, it puts everything on that line into one
process group, apart from its own. So `cat film.mkv | xz > film.xz` is one job and not two, and the helpers that a compiler
starts belong to the job that started them. Commands that only launch another, such as `nice` or `timeout`, are looked through
to find the real one.

A job must be eight seconds old before it gets a place on the table. These never do:

- Programs you use and don't wait for: editors, pagers, players, `top`, `ssh`, `tmux`. Some are known by name. When a job has no level, a program that has taken over the keyboard is left out too.
- Programs waiting for others to connect, such as a development server. They have no end to wait for.
- Programs without a terminal.

## Measuring the level

For each open file, `/proc` gives the file's size and the exact place the program has reached in it. For a program that reads
its input once, from start to end, the level is simply

```
level = place reached / size of the file
```

Two kinds of job qualify.

**Programs known to read all they are given, once.** `gzip`, `xz`, `zstd`, `tar`, `zip`, `cp`, `cat`, the checksum tools and
their relatives. Ullage adds up the sizes of everything named on the command line, whole folders included. It then uses the
place reached in the current file plus the files already done, or, where the order can't be known, the total that the program
has read so far.

**Any other program with one large file open for reading**, if it moves steadily forwards. That covers `ffmpeg`, most scripts,
and programs Ullage has never heard of. Large means over 4 MB. The place reached must move forwards at eight separate looks before a level
is believed. For the known programs, four are enough.

In a pipeline, several programs may have a level. The slowest one counts, because the job isn't done until it is.

## When it refuses

A wrong level is worse than none. If you hear "nearly full" and walk back to find a job half done, you will not trust the
sound again. So the rules are strict, and **a level that turns out to be doubtful is dropped for good**, not adjusted.

| What Ullage sees | Why there is no level |
|---|---|
| The place reached jumps back by more than 3% of the file | The program reads it more than once, or out of order |
| Two large files are being read at once, by a program it doesn't know | Nothing says in what order they come |
| Several large files are named to a program it doesn't know | The same |
| The file grows by more than 2% | Something else is still writing it |
| More has been read than there was to read | The sum was wrong |
| A folder holds more than 60,000 entries | Adding it up would take too long |
| `sort`, `rsync`, `git` and others like them | What they read says little about how far along they are |
| Options such as `-t 30` for `ffmpeg`, `count=` for `dd` or `--exclude` for `tar` | They will stop early, or skip things |

For the first second and a half, jumps are forgiven. Many programs look at the end of a file before they start on it.

A job without a level is shown as an open tap over a drain. It is not a glass, and its sound has no rising note, so that nobody
can mistake it for one.

The idea of learning from the last time you ran the same command was dropped. It would have meant keeping a record of what you run.

## How a job ends

One program is not told how another one ended. All that can be seen is that it has gone, and how full it was. Ullage allows for
the last fraction of a second, using the pace it was keeping, and then:

| Level when it went | What is said | What is heard |
|---|---|---|
| Over 97% | Finished | The glass is topped up and rings |
| 88% to 97% | Ended | A tap, briefly |
| Under 88% | Stopped early | The water runs away |
| No level | Ended | A tap, briefly |

The middle row is there because I got one wrong. See [below](#wrong-levels-and-what-fixed-them).

This also means that **a job which reads everything and then fails still rings as finished**. Ullage can't tell success from failure.

## The sound of a glass filling

There are no recordings in the app. [`src/pour.cpp`](../src/pour.cpp) works out the sound as it plays, from three parts.

**The air above the water.** This is what your ear uses. The empty part of a glass is a tube, closed by water at one end and
open at the other, and it rings when the air in it is a quarter of a wavelength long:

```
pitch = 343 / (4 × (depth × (1 − level) + 0.62 × radius))
```

343 is the speed of sound in metres per second, and the last part allows for the open end, which makes the tube seem slightly
longer than it is. For the first glass on the table, 15 cm deep, that gives about 500 Hz when empty, 890 Hz when half full and
4,000 Hz at the brim. To the ear, the last tenth climbs nearly as far as the whole first half, which is why you know when to turn off the tap. Three
higher overtones ring with it.

**Bubbles.** A falling stream drags air under. Each bubble rings briefly at a pitch set by its size, roughly 3.26 divided by its
radius in metres. A pour makes up to a few hundred a second, of random sizes.

**The stream.** Soft filtered noise that opens gently, wavers a little and closes.

When a job's size is unknown, the same water runs over a drain. The column of air is replaced by three broad, fixed tones, so nothing rises.

**Can the level really be heard in it?** I gave the finished sound to a program that knows the shape of the glass and asked it
for the level. In ten short windows it was 4.2 points off on average. Nine were within two points, and one was 65 out, because it took an
overtone for the note. That shows the level is in the sound. It doesn't show how well people hear it.

## Who is heard, and when

Two pitches at once tell you neither, so **only one glass is ever heard at a time**. [`src/score.cpp`](../src/score.cpp) decides which:

1. **Endings first.** They are what you are waiting for.
2. **A glass about to be full.** When it is over 80% and about 14 seconds from done, the rest is poured in one go.
3. **Then in turn.** A glass has something to say when it has gained a tenth since you last heard it, and never more often than every 12 seconds. There are at least five seconds of quiet between turns.

An hour-long job makes less than a minute and a half of water. A job that had a level and stops moving drips three times, and
again every ten minutes at most.

Each place on the table has a glass of a different depth, so a different range of pitch, and its own side, left or right. At most five
stand there, and finished ones make room first.

## The picture

[`src/glass.cpp`](../src/glass.cpp) follows rays of light through a glass of water standing in front of the name of the file.
Nothing about the distortion is drawn by hand. Water bends light, so the letters behind it stretch and flip, and you can see
the level without a scale. It runs on the processor, with no graphics card needed, and traces again only the rays that the water has touched.

## How accurate is it?

[`tools/trial.cpp`](../tools/trial.cpp) ran 38 kinds of real job in private terminals, and followed them only from outside. Some should have a level and some should not.
There are jobs that stall, jobs that are cancelled, jobs that jump about in their file, and six jobs at once. When a job ended, every level
claimed was compared with the share of time that had really passed.

A "point" is a hundredth of a full glass. The computer was often busy with other work. That is part of the test, because when it speeds up or
slows down, the true share of time moves away from the share of data read.

| | Runs | Wrong level given | Average off: middle, nine in ten under, largest | Worst moment: middle, largest |
|---|---|---|---|---|
| Every job five times | 190 | 5 | 5.6, 14.7, 20.2 | 10.3, 32.9 |
| After the first fix | 68 | 5 | 3.2, 8.3, 12.5 | 4.2, 27.9 |
| Archive jobs, after the second fix | 15 | 0 | 1.4, 11.7, 11.7 | 2.5, 21.8 |
| Final version, every job once | 38 | 0 | 2.6, 9.4, 12.5 | 3.3, 27.9 |

The distances are for jobs that got a level and ran to the end. Later rows look better partly because the computer was quieter.
The largest figures in the final version belong to a job that was made to stop for 14 seconds half way. Nobody can know how long a stall will last.

In the final version, one of 38 endings was not the one hoped for: a job that named the same file several times was called unknown, though a
level was possible. That is the safe side to be wrong on.

<details>
<summary><b>All 190 runs, with their spread</b></summary>
<br>

Each figure is the middle of five runs, with the lowest and highest in brackets. "Ending heard": *full* finished, *short* stopped early,
*over* ended with no claim, *none* too short to appear. This was before the two fixes described next.

| Job | Runs | Seconds | Level given | Ending heard | Average off, points | Worst off, points |
|---|---|---|---|---|---|---|
| gzip one file | 5 | 11 (9 to 12) | 5 of 5 | full | 1 (1 to 6) | 2 (1 to 11) |
| sleep only | 5 | 12 (12 to 12) | 0 of 5 | none |  |  |
| xz in a pipe | 5 | 74 (32 to 94) | 5 of 5 | full | 5 (2 to 9) | 12 (3 to 17) |
| tar.gz of a folder | 5 | 40 (34 to 55) | 5 of 5 | full | 4 (2 to 12) | 6 (2 to 18) |
| tar piped to zstd | 5 | 8 (4 to 20) | 2 of 5 | full, none | 2 (1 to 2) | 2 (2 to 3) |
| video render | 5 | 28 (25 to 33) | 5 of 5 | full | 5 (2 to 20) | 8 (4 to 29) |
| part of a video | 5 | 45 (32 to 75) | 0 of 5 | over |  |  |
| sort a large file | 5 | 14 (11 to 30) | 0 of 5 | over |  |  |
| slow disk write | 5 | 8 (8 to 10) | 2 of 5 | full, none | 3 (2 to 4) | 5 (2 to 8) |
| python once through | 5 | 13 (13 to 14) | 5 of 5 | full | 1 (1 to 2) | 2 (1 to 3) |
| python three times through | 5 | 13 (11 to 15) | 0 of 5 | over |  |  |
| cancelled gzip | 5 | 11 (11 to 11) | 5 of 5 | short |  |  |
| copy many files | 5 | 2 (1 to 3) | 0 of 5 | none |  |  |
| zip a folder | 5 | 53 (41 to 57) | 5 of 5 | full | 6 (1 to 11) | 13 (2 to 19) |
| stalled then on | 5 | 29 (29 to 29) | 5 of 5 | full | 12 (12 to 12) | 28 (27 to 28) |
| busy, no input | 5 | 14 (14 to 14) | 0 of 5 | over |  |  |
| gzip A | 5 | 24 (20 to 37) | 5 of 5 | full | 4 (3 to 14) | 9 (8 to 22) |
| render B | 5 | 30 (23 to 43) | 5 of 5 | full | 14 (10 to 18) | 28 (17 to 32) |
| tar C | 5 | 64 (51 to 76) | 5 of 5 | full | 8 (3 to 19) | 15 (7 to 31) |
| gzip, large | 5 | 43 (30 to 51) | 5 of 5 | full | 2 (0 to 4) | 3 (0 to 8) |
| cancelled early | 5 | 10 (10 to 10) | 5 of 5 | short |  |  |
| cancelled late | 5 | 26 (26 to 26) | 5 of 5 | short |  |  |
| video cancelled | 5 | 18 (16 to 23) | 5 of 5 | short |  |  |
| mp4 video, index at the end | 5 | 57 (26 to 95) | 5 of 5 | full | 12 (6 to 18) | 18 (9 to 33) |
| two files, program unknown | 5 | 21 (20 to 21) | 5 of 5 | full |  |  |
| gzip two files | 5 | 25 (14 to 29) | 0 of 5 | over |  |  |
| checksum of three | 5 | 18 (13 to 24) | 0 of 5 | over |  |  |
| jumps about | 5 | 15 (14 to 16) | 0 of 5 | over |  |  |
| stops for good, then cancelled | 5 | 26 (26 to 26) | 5 of 5 | short |  |  |
| slow copy to memory | 5 | 4 (2 to 4) | 0 of 5 | none |  |  |
| script of three steps | 5 | 64 (26 to 87) | 0 of 5 | over |  |  |
| file still growing | 5 | 14 (14 to 18) | 0 of 5 | over |  |  |
| six at once: gzip | 5 | 21 (19 to 53) | 5 of 5 | full | 2 (2 to 7) | 5 (3 to 10) |
| six at once: xz | 5 | 51 (44 to 106) | 5 of 5 | full | 11 (10 to 16) | 20 (17 to 25) |
| six at once: video | 5 | 25 (20 to 69) | 5 of 5 | full | 5 (2 to 6) | 6 (4 to 15) |
| six at once: tar | 5 | 48 (43 to 92) | 5 of 5 | full | 9 (8 to 16) | 16 (13 to 24) |
| six at once: cancelled | 5 | 13 (13 to 13) | 5 of 5 | short |  |  |
| six at once: unknown | 5 | 20 (20 to 20) | 0 of 5 | over |  |  |

</details>

The other sets are in [docs/measurements/five-repeats.md](measurements/five-repeats.md), and the commands themselves are in the `jobs` files beside it.
To repeat them, `tools/make-jobs.sh` makes the files (about 5 GB), `trial` runs a list, and `tools/spread.py` makes the table.

## Wrong levels, and what fixed them

**Two files at once.** An unknown program with two large files open was given the level of the bigger one. It happened in five runs
of five, and those are the five wrong levels in the first row. Now two large files under way at the same time mean "unknown". Six runs
after the fix gave no level.

**Two files in turn.** The five in the second row are a harder case, added after the first fix. A program reads one large file to the end, and only then opens another.
Until it does, nothing outside gives it away, so the glass is nearly full for about a second, and is then taken back. **This is still so.** I found no
way to see it sooner. When the program is a known one, such as `gzip`, the files are named on the command line and are simply added up.

**A finished job called "stopped early".** One `tar` in 68 runs did its last few percent between two looks. The band from 88% to 97%, where
Ullage says "ended" and claims nothing, comes from that. The same jobs were then right 15 times out of 15.

**Smaller ones.** A server left running became a tap that would have dripped for ever. A job of unknown size that went quiet was called
stalled. Several files read in turn by a known program were called unknown. All three are fixed.

## What is watched, and what isn't

**Only your own programs**, and nothing before you press Start watching. For each one Ullage reads its name and command line, its folder, the names, sizes and places
reached of its open files, how much it has read, and whether it is waiting for connections.

**It never opens your files.** Sizes come from the file system, and the rest from `/proc`. The one thing it opens is the terminal a job without a level
runs in, only to ask whether the program has taken over the keyboard. It reads nothing from it.

**It writes nothing down about your jobs**, and has no network code. The only file it keeps is `~/.config/ullage/settings.ini`. If you take a glass off the
shelf, that is remembered only until you close the app.

**What it can't see:** jobs run as another user, `sudo` included, and anything not started in a terminal.

## Limits

- **Downloads and builds have no level.** Their full size can't be seen from outside.
- **Success and failure look the same.** So do a finished job and one cancelled in its last moments.
- **A script that reads several big files in turn** can look nearly done too early.
- **A job that reads quickly and thinks later** can look nearly full while it still works. The programs known to do this, like `sort`, get no level.
- **The level is the share read, not the share of time.** They agree when a job runs at an even speed.
- **Programs that watch files for ever** can stand there as a tap until you take them off.
- **Linux only.** It depends on `/proc`.

## How it was tested

- **Real jobs, run and scored**, as above.
- **34 automatic tests**, which start their own small programs in private terminals and check what is claimed about them. They also check the sound's pitch, that it never clips, and that an hour is mostly silence.
- **The real app, driven by a script.** [`tools/uiplay`](../tools/uiplay) starts it in a hidden desktop session and presses keys. Every screen was looked at, light and dark, down to 360 by 640.
- **Rough handling.** Forty jobs in a row, the sound service taken away, broken names, settings that can't be saved.
- **Memory checks**, on a build that watches for memory errors and undefined behaviour.
- **One real desktop**, Hyprland, tried by a person on a real job.

One job costs 0.09 seconds of processor time in 30 seconds. Seven fast ones at once cost about a quarter of one core. Memory stayed between 120 and 140 MB.

## What isn't known

- **How well people hear the level.** Others have shown that people can fill a vessel to the brim by ear. Nobody has tested them on this one.
- **Whether the sound stays pleasant** through a day of long jobs.
- **How it behaves on other desktops**, with a spoken screen reader, or when a computer sleeps and wakes.
- **What your own programs do.** The list of known ones is short, and yours may be missing.

## What came before

Both halves of this are old. I found nothing that does both, which is not proof that nothing does.

**The sound.** At Apple in the 1980s, William Gaver made the [SonicFinder](https://research.gold.ac.uk/id/eprint/15061), a version of the Macintosh Finder that you could hear. When you copied a
file, "the sound of pouring water accompanies the event", and its pitch rose as the copy went on, like a container being filled. That is this
idea, in 1989, for the Finder's own copies. Murray Crease and Stephen Brewster later built and tested an audio progress bar, in
["Making Progress With Sounds"](https://www.icad.org/websiteV2.0/Conferences/ICAD98/papers.html) (1998). And Patrick Cabe and John Pittenger showed that people can
[fill a vessel to the brim by ear](https://pubmed.ncbi.nlm.nih.gov/10696620/) (2000), which is why any of this can work.

**The following.** [`progress`](https://github.com/Xfennec/progress) finds running commands in `/proc`, just as Ullage does, and shows
how far they are through their files, with speed and time left. It is a fine tool. Its page mentions no sound.

**The closest others I found:**

- [tqdm-sound](https://pypi.org/project/tqdm-sound/) gives Python's progress bars a sound. You change your script to use it, and it always knows the true count.
- [NVDA](https://www.nvaccess.org/files/nvda/documentation/userGuide.html), a screen reader for Windows, beeps higher as a progress bar on the screen fills. It needs there to be one.
- [onhold](https://pypi.org/project/onhold/) plays music while a pipeline runs. The music doesn't say how far along it is.

What Ullage adds is the two together, with nothing to set up, and a different sound for when it doesn't know.
