<p align="center">
  <img src="assets/readme/banner.svg" width="100%" alt="Ullage. Start something long, walk away, and hear how full it is.">
</p>

<p align="center">
  <a href="docs/how-it-works.md"><b>How it works, in depth</b></a>
  &nbsp;·&nbsp; <a href="#get-started">Get started</a>
  &nbsp;·&nbsp; <a href="#jobs-worth-trying-first">Jobs to try</a>
  &nbsp;·&nbsp; <a href="#the-honest-limits">Limits</a>
  &nbsp;·&nbsp; <a href="#contributing-and-licence">Contributing</a>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/Linux-Wayland-14306B?style=flat-square" alt="Linux, Wayland">
  <img src="https://img.shields.io/badge/C%2B%2B20-GTK_4-14306B?style=flat-square" alt="C++20 and GTK 4">
  <img src="https://img.shields.io/badge/no-network_code-14306B?style=flat-square" alt="No network code">
  <img src="https://img.shields.io/badge/status-experimental-F4C430?style=flat-square" alt="Experimental">
</p>

<p align="center">
  <img src="assets/readme/fill.gif" width="100%" alt="In a terminal, someone types gzip holiday.mov. Above it, a glass appears in front of the word holiday.mov. Water pours in, a little at a time, and bends the letters behind it. The words under the glass go from About 2 minutes left to Finished, and the last of the water brings it to the top.">
</p>
<p align="center"><b>A picture can't play sound. <a href="https://github.com/adamentwistle/ullage/raw/main/assets/readme/ullage.mp4">Get the 29-second video to hear it</a></b> (2 MB)</p>
<p align="center"><sub>A real 720 MB file and a real <code>gzip</code>, at real speed. The job took a minute and a half, so the waits between pours are cut out. A script did the typing.</sub></p>

## You keep going back to look

You start something that takes ten minutes. You go and do something else. Then you go back to look, and it isn't done. So you
go back again.

Ullage lets you stay away. Each long command you run in a terminal becomes a glass being filled. Now and then you hear a few
seconds of water, and **the higher it sounds, the nearer the job is to done**. When it is finished, the glass is topped up and
rings.

You already know how to listen to this. It is how you know when to turn off the tap.

*Ullage* is the word for the empty space left in a bottle or a cask.

## Jobs worth trying first

Use a file big enough to take half a minute or more. You change nothing about the command.

| Run this in any terminal | What happens |
|---|---|
| `gzip -k holiday.mov` | A glass that fills. `-k` keeps your original |
| `ffmpeg -i holiday.mov smaller.mp4` | The same, for converting a film |
| `tar czf photos.tar.gz Photos` | A whole folder, added up |
| `make`, or a large download | An open tap, because nobody can see the end from outside |
| Any of the first three, then **Ctrl+C** | The water runs away |

Nothing appears for the first eight seconds. Short jobs don't need a glass.

## It says when it doesn't know

<table>
  <tr>
    <td width="33%" align="center"><img src="assets/readme/several.gif" width="250" alt="Two glasses and an open tap stand side by side: holiday.mov, about one minute left; photos.tgz, nearly there; and make ullage, running, end unknown."></td>
    <td width="33%" align="center"><img src="assets/readme/unknown.gif" width="250" alt="In dark colours, water falls past the words make ullage into a drain. Underneath it says: Running, end unknown."></td>
    <td width="33%" align="center"><img src="assets/readme/stopped.gif" width="250" alt="A glass is a quarter full. Ctrl+C is pressed in the terminal, and the words under the glass change to Stopped early."></td>
  </tr>
  <tr>
    <td valign="top"><b>Several at once</b><br>Every job has its own glass, its own pitch range and its own side. You only ever hear one at a time.</td>
    <td valign="top"><b>No glass, no promise</b><br>When the end can't be seen, you hear a tap over a drain. It has no rising note, so it can't mislead you.</td>
    <td valign="top"><b>Stopped is not finished</b><br>A job that ends well short of full drains away. You can tell the two apart from the next room.</td>
  </tr>
</table>
<p align="center"><sub>All three are real jobs at real speed, with the waits cut out.</sub></p>

| What you hear | What it means |
|---|---|
| A short pour, higher each time | How far along it is |
| A top-up and a clear ring | Finished |
| Water running away | Stopped before the end |
| A tap over a drain | Running, and there is no telling how far, or ended with no telling how |
| Slow drips | It was filling, and has stopped moving |

- **Mostly silence.** An hour-long job makes less than a minute and a half of water in all.
- **Nothing to set up.** No wrapper, no plug-in, no change to your scripts.
- **Ask any time.** Press Space to hear a glass now.
- **Hush one, or all.** M quietens a glass. A menu lets you hear only the end, or nothing.
- **It never touches the job.** Taking a glass off the shelf leaves the command running, and Ctrl+Z puts the glass back.
- **At home in the dark.** It follows your desktop, or you can choose light or dark yourself.

## Get started

There is no package yet, so you build it. You need **Linux with Wayland**, a C++20 compiler, CMake 3.25, **GTK 4.20 or newer**,
PipeWire, GoogleTest and pkg-config. On Arch Linux:

```sh
sudo pacman -S --needed base-devel cmake gtk4 libpipewire gtest pkgconf
```

1. Get the code.

   ```sh
   git clone https://github.com/adamentwistle/ullage
   cd ullage
   ```

2. Build it, test it and open it.

   ```sh
   cmake -B build
   cmake --build build -j
   ctest --test-dir build    # about two minutes: it runs real jobs
   ./build/ullage
   ```

3. Press **Hear a practice glass**, so you know the sound. Then press **Start watching**. Nothing is looked at before that.

> [!TIP]
> To have Ullage in your app launcher, run `cmake --install build --prefix ~/.local`.

| Key | What it does |
|---|---|
| **Space** | Hear this glass now |
| **Left**, **Right** | Another glass |
| **M** | Hush it |
| **Delete** | Take it off the shelf. The job carries on |
| **Ctrl+Z** | Put it back |
| **F11**, **Ctrl+Q** | Full screen, quit |

## How it works

```mermaid
flowchart TD
    A["A command in a terminal"] --> B["Which files has it open,<br>and how far through are they?"]
    B --> C{"Any good grounds<br>for a level?"}
    C -- "yes" --> D["A glass"]
    C -- "no" --> E["An open tap"]
    D -- "less air above the water" --> F["A higher pour"]
    E --> G["Water, with no rising note"]
```

Linux shows you, for each of your own programs, which files it has open and the exact place it has reached in each. Ullage
reads that about three times a second. A program that is 300 MB into a 720 MB file is about two fifths of the way through.

The hard part is knowing when that is *not* true. A program may read a file twice, or jump about in it, or have three more
waiting. Ullage gives a level only when it has good grounds, and drops it for good at the first sign that it was wrong.

The sound is worked out and not recorded. The air above the water in a glass rings at a pitch set by its height, so as the
glass fills, the pitch climbs. Bubbles and a falling stream do the rest.

**[The full write-up](docs/how-it-works.md)** covers all of this, every measured run, the wrong levels I found and what fixed them.

<details>
<summary><b>The measurements</b></summary>
<br>

38 kinds of real job were run in private terminals and followed only from outside. A "point" is a hundredth of a full glass,
against the time the job really took.

| | Every job five times | Final version, every job once |
|---|---|---|
| **Runs** | 190 | 38 |
| **Average distance from the true time** | 5.6 points in the middle run, 20.2 in the worst | 2.6 in the middle run, 12.5 in the worst |
| **Worst single moment** | 10.3 points in the middle run, 32.9 in the worst | 3.3 in the middle run, 27.9 in the worst |
| **Given a level when it should have had none** | 5, all the same kind of job | 0 |

The five wrong levels were found by the first set and fixed before the second. The computer was often busy with other work, which is part of the test. The distances
are for jobs that got a level and ran to the end.

| | |
|---|---|
| **The sound** | Read back from the recording by a program, the level was 4.2 points off on average, with one reading in ten badly wrong |
| **Processor** | One job: 0.09 seconds of work in 30. Seven fast jobs at once: about a quarter of one core |
| **Memory** | 120 to 140 MB |

The full tables are in [docs/measurements](docs/measurements/five-repeats.md).

</details>

<details>
<summary><b>Finding your way around the code</b></summary>
<br>

| File | What it does |
|---|---|
| `src/watch.cpp` | Finds jobs, works out the level, and decides when not to |
| `src/pour.cpp` | The sound of water |
| `src/score.cpp` | Decides what is heard and when |
| `src/glass.cpp` | Traces light through the glass and the water |
| `src/app/say.cpp` | Every word under a glass |
| `src/app/sound.cpp` | Plays it through PipeWire |
| `src/app/main.cpp` | The window, keys and menu |
| `tools/trial.cpp`, `spread.py` | Run real jobs and score what was claimed |
| `tools/uiplay` | Drives the app in a hidden session, with a pretend keyboard |

[docs/design.md](docs/design.md) explains why it looks and sounds the way it does.

</details>

<details>
<summary><b>Something not working?</b></summary>
<br>

- **No glass appears:** it takes eight seconds, and the command must be running in a terminal, as you. Jobs run with `sudo` can't be seen.
- **I get a tap where I expected a glass:** Ullage wasn't sure enough. [The write-up](docs/how-it-works.md#when-it-refuses) lists the reasons.
- **No sound:** press Space on a glass. Then check that PipeWire is running, and that **Play water**, under Sound and keys, isn't set to Never.
- **A server or a file watcher stands there as a tap:** press Delete.
- **CMake can't find GTK 4.20:** your distribution's version is too old. GTK 4.20 came out in September 2025.

</details>

## The honest limits

- **Downloads and builds get no level.** Their full size can't be seen from outside, so they are an open tap.
- **It can't tell success from failure.** A job that read everything and then failed still rings as finished.
- **A script that reads one big file and then another** can look nearly done after the first, until the second one opens.
- **Time left is a guess** from the speed so far. A busy computer throws it off.
- **Only terminals are watched.** A copy made in a file manager is not seen.
- **It has been tested on two things:** a hidden test session, and one real Hyprland desktop. No other desktop, no spoken screen reader, and not across sleep and wake.

## What it sees

Ullage looks only at your own running programs: their names, which files they have open, and how far through them they are. It
asks before it starts, never opens those files, writes none of it down, and has no network code. The only file it keeps holds
your settings, in `~/.config/ullage`.

## Contributing and licence

Bug reports, ideas and pull requests are welcome. [CONTRIBUTING.md](CONTRIBUTING.md) explains how.

The app is free to use, including at work. The code is here to read and improve, but **not to reuse in other projects or
redistribute**. The [licence](LICENSE) has the full terms, and [THIRD_PARTY.md](THIRD_PARTY.md) covers other people's work.

## Thanks

Filling something to show progress by ear is an old and good idea. William Gaver did it for file copies at Apple in the 1980s, in the
[SonicFinder](https://research.gold.ac.uk/id/eprint/15061). Following commands from outside is what
[`progress`](https://github.com/Xfennec/progress) does, and if you would rather have a percentage, use that.
[More about both, and others](docs/how-it-works.md#what-came-before). The type is Noto Sans ([SIL Open Font License](data/fonts/OFL.txt)).

<p align="center"><br><img src="assets/icon.svg" width="56" alt=""><br><sub>Listen for the last inch.</sub></p>
