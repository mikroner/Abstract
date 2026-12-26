# Contributing to Abstract

Bug reports, compatibility results, documentation improvements and narrowly
scoped changes are welcome.

## Report an issue

Search for an existing report first. Include the Abstract release, Linux
distribution, Plasma, Qt and KDE Frameworks versions, Wayland or X11, the
affected application/page, the selected appearance profile, and the steps to
reproduce. For build failures include the actual compiler or test error and
the command used, not only the final RPM failure summary.

Use screenshots from a clean test desktop. Remove IP addresses, hostnames,
usernames, personal documents, recent-file lists, notifications and credentials.
Check any logs before posting them publicly.

## Development

1. Fork the repository and create a branch for one change.
2. Follow the [build instructions](README.md#build-from-source).
3. Reuse shared style/profile code where possible, and keep Qt/KDE compatibility.
   Do not patch installed application QML or require global environment overrides.
4. Keep Dark/Light profiles independent, preserve saved preferences, and paint
   backgrounds without fading foreground controls or content.
5. Update [the changelog](CHANGELOG.md), add or update regression tests, and
   include a short description of the affected areas in your pull request.

Run the offline checks:

```bash
python3 tests/validate-assets.py
python3 tests/test-transparency.py
python3 tests/test-rpm-policy.py
python3 tests/test-source-distribution.py
python3 tests/test-source-archive.py
```

For C++ changes, also build and run CTest; test actual KDE applications in a
live Plasma session. Generated assets must be reproducible with
`python3 scripts/generate-assets.py`. Do not commit generated RPMs, distribution
archives, build directories, personal configuration or temporary logs.
See [TESTING.md](docs/TESTING.md) for visual cases and regression coverage.

Contributed source and original assets are expected to use Abstract's
GPL-3.0-or-later license. Identify borrowed code/assets and their origin and
license before submitting; only submit material that you have permission to
contribute. Do not copy upstream KDE/Breeze components unnecessarily.
