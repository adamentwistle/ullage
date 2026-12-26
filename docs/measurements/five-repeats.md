# Following real jobs: every measured run

Real commands in private terminals, watched only from outside, looked at about three times a second. "Points" are hundredths of a full glass, against the time each job really took. Every figure is the middle value, with the lowest and highest in brackets. The machine was often busy with other work, which is part of the test: when it speeds up or slows down, the true share of time moves away from the share of data read.

"Ending heard": *full* finished, *short* stopped early, *over* ended with no claim, *none* too short to be shown (under eight seconds).

## In short

- Five full repeats, 190 runs, found one kind of job that was **given a wrong level, every time**: an unknown program with two large files open. It is fixed: six runs after the fix gave no level.
- A later pass found a finished `tar` called "stopped early", once. A job that vanishes just short of full is now said to have "ended", and no more. The same jobs were then right 15 times out of 15.
- **One case stays wrong for a moment.** An unknown program that reads a large file to the end and then opens another has shown a nearly full glass for about a second before it is taken back. Nothing outside shows it sooner.
- Files named twice to one command, and scripts of several steps, are called unknown though a level might have been possible. This is the safe side.
- "Stalled then on" is far off by nature: nobody can know how long a stall will last.

## Five repeats, before those two fixes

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

Runs: 190. Levels given to jobs that should have none: 5. Wrong endings: 15.
Average distance from true time: median 5.6 points, nine in ten under 14.7, largest 20.2. Worst moment in a run: median 10.3, largest 32.9.

The 15 "wrong endings": five are the wrong level above. Ten are *over* where *full* was possible, the safe side.

## After the first fix: six jobs five times, then all the others once

| Job | Runs | Seconds | Level given | Ending heard | Average off, points | Worst off, points |
|---|---|---|---|---|---|---|
| two files, program unknown | 6 | 20 (20 to 20) | 0 of 6 | over |  |  |
| two files one after another, program unknown | 5 | 34 (34 to 34) | 5 of 5 | over |  |  |
| gzip two files | 6 | 11 (11 to 12) | 6 of 6 | full | 3 (3 to 4) | 5 (4 to 5) |
| checksum of different files | 5 | 5 (4 to 5) | 0 of 5 | none |  |  |
| checksum of the same file again and again | 5 | 9 (9 to 10) | 0 of 5 | over |  |  |
| same file twice into gzip | 5 | 17 (17 to 17) | 0 of 5 | over |  |  |
| gzip one file | 1 | 8 (8 to 8) | 1 of 1 | full | 2 (2 to 2) | 2 (2 to 2) |
| sleep only | 1 | 12 (12 to 12) | 0 of 1 | none |  |  |
| xz in a pipe | 1 | 29 (29 to 29) | 1 of 1 | full | 1 (1 to 1) | 1 (1 to 1) |
| tar.gz of a folder | 1 | 29 (29 to 29) | 1 of 1 | short | 2 (2 to 2) | 4 (4 to 4) |
| tar piped to zstd | 1 | 4 (4 to 4) | 0 of 1 | none |  |  |
| video render | 1 | 18 (18 to 18) | 1 of 1 | full | 5 (5 to 5) | 6 (6 to 6) |
| part of a video | 1 | 26 (26 to 26) | 0 of 1 | over |  |  |
| sort a large file | 1 | 10 (10 to 10) | 0 of 1 | over |  |  |
| slow disk write | 1 | 6 (6 to 6) | 0 of 1 | none |  |  |
| python once through | 1 | 13 (13 to 13) | 1 of 1 | full | 1 (1 to 1) | 1 (1 to 1) |
| python three times through | 1 | 10 (10 to 10) | 0 of 1 | over |  |  |
| cancelled gzip | 1 | 11 (11 to 11) | 1 of 1 | short |  |  |
| copy many files | 1 | 2 (2 to 2) | 0 of 1 | none |  |  |
| zip a folder | 1 | 32 (32 to 32) | 1 of 1 | full | 1 (1 to 1) | 1 (1 to 1) |
| stalled then on | 1 | 29 (29 to 29) | 1 of 1 | full | 12 (12 to 12) | 28 (28 to 28) |
| busy, no input | 1 | 14 (14 to 14) | 0 of 1 | over |  |  |
| gzip A | 1 | 14 (14 to 14) | 1 of 1 | full | 1 (1 to 1) | 3 (3 to 3) |
| render B | 1 | 14 (14 to 14) | 1 of 1 | full | 4 (4 to 4) | 5 (5 to 5) |
| tar C | 1 | 35 (35 to 35) | 1 of 1 | full | 7 (7 to 7) | 11 (11 to 11) |
| gzip, large | 1 | 26 (26 to 26) | 1 of 1 | full | 0 (0 to 0) | 0 (0 to 0) |
| cancelled early | 1 | 10 (10 to 10) | 1 of 1 | short |  |  |
| cancelled late | 1 | 26 (26 to 26) | 1 of 1 | short |  |  |
| video cancelled | 1 | 15 (15 to 15) | 1 of 1 | short |  |  |
| mp4 video, index at the end | 1 | 21 (21 to 21) | 1 of 1 | full | 6 (6 to 6) | 8 (8 to 8) |
| checksum of three | 1 | 13 (13 to 13) | 0 of 1 | over |  |  |
| jumps about | 1 | 14 (14 to 14) | 0 of 1 | over |  |  |
| stops for good, then cancelled | 1 | 26 (26 to 26) | 1 of 1 | short |  |  |
| slow copy to memory | 1 | 2 (2 to 2) | 0 of 1 | none |  |  |
| script of three steps | 1 | 25 (25 to 25) | 0 of 1 | over |  |  |
| file still growing | 1 | 14 (14 to 14) | 0 of 1 | over |  |  |
| six at once: gzip | 1 | 18 (18 to 18) | 1 of 1 | full | 1 (1 to 1) | 2 (2 to 2) |
| six at once: xz | 1 | 44 (44 to 44) | 1 of 1 | full | 10 (10 to 10) | 17 (17 to 17) |
| six at once: video | 1 | 20 (20 to 20) | 1 of 1 | full | 2 (2 to 2) | 3 (3 to 3) |
| six at once: tar | 1 | 42 (42 to 42) | 1 of 1 | full | 8 (8 to 8) | 13 (13 to 13) |
| six at once: cancelled | 1 | 13 (13 to 13) | 1 of 1 | short |  |  |
| six at once: unknown | 1 | 20 (20 to 20) | 0 of 1 | over |  |  |

Runs: 68. Levels given to jobs that should have none: 5. Wrong endings: 12.
Average distance from true time: median 3.2 points, nine in ten under 8.3, largest 12.5. Worst moment in a run: median 4.2, largest 27.9.

The five levels are the two-files-in-turn case above. Of the 12 "wrong endings", one is the `tar` above and 11 are the safe side.

## After the second fix: the archive jobs five times

| Job | Runs | Seconds | Level given | Ending heard | Average off, points | Worst off, points |
|---|---|---|---|---|---|---|
| tar.gz of a folder | 5 | 29 (29 to 29) | 5 of 5 | full | 2 (1 to 2) | 3 (2 to 3) |
| zip a folder | 5 | 31 (31 to 46) | 5 of 5 | full | 0 (0 to 12) | 0 (0 to 22) |
| cancelled late | 5 | 26 (26 to 26) | 5 of 5 | short |  |  |

Runs: 15. Levels given to jobs that should have none: 0. Wrong endings: 0.
Average distance from true time: median 1.4 points, nine in ten under 11.7, largest 11.7. Worst moment in a run: median 2.5, largest 21.8.

## Last pass on the final version: every job once

| Job | Runs | Seconds | Level given | Ending heard | Average off, points | Worst off, points |
|---|---|---|---|---|---|---|
| gzip one file | 1 | 9 (9 to 9) | 1 of 1 | full | 2 (2 to 2) | 2 (2 to 2) |
| sleep only | 1 | 12 (12 to 12) | 0 of 1 | none |  |  |
| xz in a pipe | 1 | 33 (33 to 33) | 1 of 1 | full | 1 (1 to 1) | 2 (2 to 2) |
| tar.gz of a folder | 1 | 31 (31 to 31) | 1 of 1 | full | 3 (3 to 3) | 3 (3 to 3) |
| tar piped to zstd | 1 | 4 (4 to 4) | 0 of 1 | none |  |  |
| video render | 1 | 20 (20 to 20) | 1 of 1 | full | 3 (3 to 3) | 6 (6 to 6) |
| part of a video | 1 | 29 (29 to 29) | 0 of 1 | over |  |  |
| sort a large file | 1 | 11 (11 to 11) | 0 of 1 | over |  |  |
| slow disk write | 1 | 7 (7 to 7) | 0 of 1 | none |  |  |
| python once through | 1 | 13 (13 to 13) | 1 of 1 | full | 2 (2 to 2) | 2 (2 to 2) |
| python three times through | 1 | 10 (10 to 10) | 0 of 1 | over |  |  |
| cancelled gzip | 1 | 11 (11 to 11) | 1 of 1 | short |  |  |
| copy many files | 1 | 1 (1 to 1) | 0 of 1 | none |  |  |
| zip a folder | 1 | 32 (32 to 32) | 1 of 1 | full | 0 (0 to 0) | 1 (1 to 1) |
| stalled then on | 1 | 29 (29 to 29) | 1 of 1 | full | 12 (12 to 12) | 28 (28 to 28) |
| busy, no input | 1 | 14 (14 to 14) | 0 of 1 | over |  |  |
| gzip A | 1 | 15 (15 to 15) | 1 of 1 | full | 1 (1 to 1) | 2 (2 to 2) |
| render B | 1 | 14 (14 to 14) | 1 of 1 | full | 4 (4 to 4) | 4 (4 to 4) |
| tar C | 1 | 36 (36 to 36) | 1 of 1 | full | 7 (7 to 7) | 11 (11 to 11) |
| gzip, large | 1 | 27 (27 to 27) | 1 of 1 | full | 0 (0 to 0) | 1 (1 to 1) |
| cancelled early | 1 | 10 (10 to 10) | 1 of 1 | short |  |  |
| cancelled late | 1 | 26 (26 to 26) | 1 of 1 | short |  |  |
| video cancelled | 1 | 15 (15 to 15) | 1 of 1 | short |  |  |
| mp4 video, index at the end | 1 | 19 (19 to 19) | 1 of 1 | full | 4 (4 to 4) | 6 (6 to 6) |
| two files, program unknown | 1 | 20 (20 to 20) | 0 of 1 | over |  |  |
| gzip two files | 1 | 11 (11 to 11) | 1 of 1 | full | 4 (4 to 4) | 5 (5 to 5) |
| checksum of three | 1 | 12 (12 to 12) | 0 of 1 | over |  |  |
| jumps about | 1 | 14 (14 to 14) | 0 of 1 | over |  |  |
| stops for good, then cancelled | 1 | 26 (26 to 26) | 1 of 1 | short |  |  |
| slow copy to memory | 1 | 2 (2 to 2) | 0 of 1 | none |  |  |
| script of three steps | 1 | 24 (24 to 24) | 0 of 1 | over |  |  |
| file still growing | 1 | 14 (14 to 14) | 0 of 1 | over |  |  |
| six at once: gzip | 1 | 17 (17 to 17) | 1 of 1 | full | 2 (2 to 2) | 3 (3 to 3) |
| six at once: xz | 1 | 41 (41 to 41) | 1 of 1 | full | 9 (9 to 9) | 17 (17 to 17) |
| six at once: video | 1 | 18 (18 to 18) | 1 of 1 | full | 2 (2 to 2) | 3 (3 to 3) |
| six at once: tar | 1 | 40 (40 to 40) | 1 of 1 | full | 8 (8 to 8) | 12 (12 to 12) |
| six at once: cancelled | 1 | 13 (13 to 13) | 1 of 1 | short |  |  |
| six at once: unknown | 1 | 20 (20 to 20) | 0 of 1 | over |  |  |

Runs: 38. Levels given to jobs that should have none: 0. Wrong endings: 1.
Average distance from true time: median 2.6 points, nine in ten under 9.4, largest 12.5. Worst moment in a run: median 3.3, largest 27.9.

The one "wrong ending" is a job called unknown though a level was possible, because it names the same file more than once.
