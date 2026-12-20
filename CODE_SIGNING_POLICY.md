# Code signing policy

Sava's Physics Simulator is applying to the [SignPath Foundation](https://signpath.org/)
open-source code signing program. Once the application is approved, the Windows release
artifacts published from this repository will carry:

> Free code signing provided by [SignPath.io](https://signpath.io/), certificate by
> [SignPath Foundation](https://signpath.org/).

Certificates under that program identify SignPath Foundation as the publisher.

## Scope

The artifacts intended for signing are the Windows files attached to a GitHub release of
this repository:

* `SavasPhysicsSimulator-Setup.exe`
* `SavasPhysicsSimulator.exe`

Linux artifacts (`.deb`, `.tar.gz`) and the bundled third-party libraries in `third_party/`
are outside the publisher-signing scope.

## Source and build

Signed Windows artifacts must be built by the repository's own automated build from the
public `Sava-Studios935/savas-physics-simulator` repository, from a tagged commit on the
`main` branch. Locally built binaries are never submitted for signing.

## Roles

| Role | Person | Responsibility |
|---|---|---|
| Project owner | Sava Studios (`@Sava-Studios935`) | Owns the repository and the release process |
| Reviewer | Sava Studios (`@Sava-Studios935`) | Reviews every change merged into `main` |
| Approver | Sava Studios (`@Sava-Studios935`) | Approves every production signing request |

Multi-factor authentication is required on the GitHub and SignPath accounts of everyone
listed above.

## Privacy

Sava's Physics Simulator runs entirely offline. It makes no network connections, and it
collects, stores and transmits no user data, telemetry or analytics of any kind. The only
files it writes are the user's own project files and a local settings file.
