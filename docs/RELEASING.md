# Release checklist

Abstract uses an upstream version plus an RPM packaging release, such as
0.5.0-19. Use the same source revision for the source archive, binary RPMs and
KDE Store asset packages. Do not claim compatibility that has not been tested.

## Prepare the repository

- Check `git status --short` and `git diff` and review any untracked files.
  Commit source code, build scripts, docs, original assets and tests. Do not
  upload temporary files, private settings, credentials or RPMs to Git.
- Confirm the LICENSE and changelog are current. Add real screenshots only
  once reviewed for privacy and redistribution rights.
- On a new GitHub repository, initialize Git if needed, commit the reviewed
  source files, add the repository URL as remote and push the chosen default
  branch. Do not publish a generated build directory as the source repository.
- Wait for CI checks and review failures. The container RPM CI builds are
  additional development checks, not a substitute for the release Mock policy.

## Verify the release on Fedora

Run the static tests in [CONTRIBUTING.md](../CONTRIBUTING.md) and complete the
native regression checks in [TESTING.md](TESTING.md), including upgrade and
uninstall. In particular test the latest release on Fedora 44 and 45, both
appearance profiles, normal app launches without diagnostic environment
variables, and the known native/Quick control limitations. Do not mark the
release stable based only on a successful compile.

From the committed source tree, on a Fedora build host with working Mock:

```bash
./build-rpm.sh 44 45
./build-source.sh
./build-store.sh         # Optional data-only edition
```

The RPM script verifies the dependency transaction in clean release-only Mock
roots. Downloaded dependencies are cached by default, but populated buildroots
are never reused. Use `./build-rpm.sh 44 45 --clean` to bypass the download cache
for a final uncached verification build if needed. The script publishes only
verified non-debug binaries, with previous builds in
`Dists/archive/`. The source script archives **only the committed Git tree**;
it refuses dirty/untracked changes and includes a SHA-256 digest. If applied
patches have not been committed, review and commit them first.

Check the resulting filenames and actual package headers (`rpm -qp`). Install
each corresponding RPM on its own supported desktop, not across Fedora
releases. Verify expected appearance, settings, diagnostics and reversion to
Breeze. Record the tested environment and any remaining issues in release notes.

## Publish on GitHub

For the initial 0.5.0-19 preview, create an annotated tag on the final verified
commit. Skip creating it if the tag already exists; choose an appropriate new
release identifier instead of moving a published tag.

```bash
git tag -a v0.5.0-19 -m "Abstract 0.5.0-19 development preview"
git push origin v0.5.0-19
```

Generate matching digests after inspecting the exact files:

```bash
(cd Dists && sha256sum \
  Abstract-0.5.0-19-source.tar.gz \
  abstract-0.5.0-19.fc44.x86_64.rpm \
  abstract-0.5.0-19.fc45.x86_64.rpm > SHA256SUMS)
```

In the repository's Releases tab, create a release for the tag. Mark it as a
**pre-release** while compatibility and visual testing remain incomplete.
Attach the source archive, available verified target RPMs and SHA256SUMS. Omit
any unbuilt/untested binary rather than uploading an older file under the new
release; adjust the digest list to match the actual downloads. GitHub's automatic
source download for the tag is also available.

Release notes should state the tested Fedora/Plasma versions, latest opacity
defaults, installation/upgrade command and current known limitations.
GitHub Actions uploads development RPM artifacts for manual inspection only;
it does not push tags or publish release assets automatically.

For the data-only KDE Store edition, use the separate category archives in
`Dists/KDE-Store/`. Read the [distribution guide](DISTRIBUTION.md#kde-store) for
specific upload files and limitations.
