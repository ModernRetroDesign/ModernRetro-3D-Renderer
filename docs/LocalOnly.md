# Local-only application policy

ModernRetro3dRenderer is local-only by design. There is no online, offline or
cloud mode, and no internet connection is required for normal operation.

**Game Mode** runs the original game from local media through its supported
emulator backend while ModernRetro3dRenderer handles presentation. Emulation,
gameplay, timing and original output remain owned by the emulator.

**Captured Scene Editor** opens captured presentation data for inspection and
editing without running the original game. The Captured Scene Viewer hosts this
editor. Scene Capture records presentation data; Captured Photo Mode and Captured
Scene Rendering use the captured resources. Captures cannot resume gameplay.

Both workflows use local resources. Remaster projects and packages are created,
installed and opened from local files. Screenshots and video recordings are
written to user-selected local storage. Diagnostic reports are exported locally
only after review and consent; the application never transmits them.

## Runtime boundaries

Do not add accounts, multiplayer networking, cloud services, telemetry or
analytics transmission, automatic update checks, crash-report uploads, remote
asset downloads, network authentication, hidden background requests or mandatory
connectivity. Do not add runtime network packages. Informational license links
are text, not background requests.

The optional pinned FFmpeg decoder is built with `--disable-network` and only the
`file` protocol. Media input retains its explicit `file` protocol whitelist. The
application also rejects a decoder SDK exposing any other protocol before opening
media. The existing source/license/capability gate remains required.

The pinned ares DLL retains upstream Winsock cleanup imports through its dormant
GDB server object. Its imported Winsock functions are `closesocket` and `shutdown`,
not startup/socket/listener/connection functions. The integration does not expose
or start the upstream remote debugger. The source-policy check rejects adding an
integration call that starts it. This dependency finding is recorded explicitly;
the core is not patched or replaced to remove inert upstream code.

The recording panel's folder button opens a local `file:///` location on explicit
request; it is not a web browser or asset-download feature. Store application
inputs and outputs on local storage. Network shares, remotely mounted filesystems
and operating-system cloud hydration are outside the locally tested storage
configuration; this audit does not certify their behavior as connection-free.

Development-time CMake dependency acquisition and developer tools are separate
from production runtime functionality. Developers may prepare pinned archives
locally as documented in [Building](Building.md). Running the installed application
does not run CMake, download dependencies or check for updates.

## Terminology and compatibility

Use **Captured Scene Viewer**, **Captured Scene Editor**, **Scene Capture**,
**Captured Photo Mode**, **Captured Scene Rendering** and **Captured Scene Library**
for presentation features. For game-save maintenance, use **unmounted** to describe
a device that is not attached to a running game.

Internal names such as `OfflineScene`, `offlineScene`, `private/offline/`, existing
CLI options, serialized verification scopes and old report filenames remain
unchanged for compatibility. Historical reports retain the terminology used when
their evidence was recorded. Existing project data is not rewritten by this text
change. Neither workflow is a connectivity mode.

## Verification

`local_only_policy` reviews application source for known network APIs/packages,
checks the decoder restrictions, and checks primary UI terminology. It is a
regression guard, not a proof covering every possible API or external component.
The decoder tests exercise actual local media and its audited configuration.
Existing project/capture/photo/recording/native-launch tests remain authoritative
for their exact configurations.

Runtime connection observations must name the binaries, workflows, process scope
and observation method. A TCP/UDP table sample cannot prove that no brief request,
DNS attempt or failed connection occurred. An internet-disconnected launch needs
an actual disconnected environment; source inspection alone does not qualify it.
Current results and remaining checks are recorded in
[the local-only verification report](LocalOnlyVerification.md).

N64 and retail/disc PS1 production save states stay disabled. Existing PS1 disc
compatibility restrictions, emulator pins, licenses and hardware behavior are
unchanged. The interrupted M27.5 investigation is not resumed.
