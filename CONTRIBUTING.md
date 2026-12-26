# Contributing to Ullage

Bug reports, ideas and pull requests are all welcome.

**Reporting a wrong level** is the most useful thing you can do. Say which command it was, roughly how large its input was, what
Ullage said, and what was really happening. Change any file names you would rather keep private.

**Reporting any other bug:** say what you did, what happened instead, and your distribution, desktop and GTK version.

**Sending a change:**

1. For anything large, open an issue first so we can agree on the approach.
2. Fork the repository, make your change, and keep the pull request to one thing.
3. Build without warnings and run `ctest --test-dir build`. For anything that touches memory, build with `-DULLAGE_SANITIZE=ON` too.
4. Say what you tested, and on which desktop. `tools/uiplay/headless.sh` runs the app in a hidden session, if you have sway.

**Teaching it a new program?** Say why its reading can or can't be trusted, and include a run or two from `tools/trial.cpp`. When
in doubt, no level is better than a wrong one.

In tests, watch only programs that the test started itself. Set `ULLAGE_ROOT` to a process number, and Ullage looks at nothing
but that process's descendants.

The code is available to read and improve here, but not to reuse elsewhere. By contributing, you agree to section 4 of the
[licence](LICENSE): you keep the copyright in your work and let Ullage use it.
