# ModernRetro3dRenderer user guide

Milestone 29 is a development snapshot under qualification, **NOT_RELEASE_READY**.
Project version remains 0.14.0. The application is free and open source and was
developed by an AI agent under human supervision and direction. Keep the license
and third-party notices with any local distribution. See
[current verification](Milestone29Verification.md) for tested scope and limitations.

## Two local workflows

**Game Mode** runs the original game from local media through its supported
emulator backend while ModernRetro3dRenderer handles presentation.

**Captured Scene Editor** opens captured presentation data for inspection and
editing without running the original game. Open it through **Captured Scene
Viewer**. Captured Photo Mode and Captured Scene Rendering operate on this data;
they cannot resume gameplay or invent uncaptured geometry.

Both workflows are entirely local. The application has no connectivity modes,
accounts, network services, automatic updates, remote asset downloads or report
uploads. Diagnostics are exported to local files only. Use local resources for
games, firmware, remaster projects and assets. See [the local-only policy](LocalDiagnostics.md#local-only-application-policy).

## Installation and first launch

Use a new directory for each local portable candidate. Verify its file manifest
and hashes, retain the notices and keep your previous installation and private
backups. A hash proves payload integrity only when its expected value comes from
a trusted source. No download or public release is provided by this guide.

The current portable candidate is Windows x64. It still needs an installed Vulkan
driver/loader and compatible Microsoft Visual C++ x64 runtime. Its verified
imports include `MSVCP140.dll`, `MSVCP140_ATOMIC_WAIT.dll`, `VCRUNTIME140.dll`
and `VCRUNTIME140_1.dll`; these system/runtime prerequisites are not bundled.
Missing runtime DLLs can prevent Windows from starting the app before it can show
an application error. The candidate was tested with the checkout absent from its
child executable search path, on one Windows installation and RTX5080. That does
not establish support for every Windows version or GPU. The renderer checks
available Vulkan features; HDR is optional and SDR remains the default.

Run `ModernRetro3dRenderer.exe` and choose **Open Game**, **Open Remaster Project**
or **Scene Editor**. First-run setup and library indexing are optional, under
**Tools**. Open **Home → Settings** for interface scale, contrast, reduced cursor
blinking and language. Minimal local session markers are enabled by default
and may be disabled in Settings; report export still requires explicit review
and consent and never uploads automatically.
Next/Back/Skip retain progress; Finish applies the draft settings. Cancel leaves
the previously saved settings intact. Setup does not scan or load games, create a
project in a starting folder, move saves or change Windows HDR settings.

The built-in presentation demonstration (`ModernRetro3dRenderer.exe --renderer-demo`)
needs no game media. Native-console demo
files may be omitted from a portable package. Missing optional media must be
reported; it is not a reason to download an unknown game or BIOS.

## Readability and navigation

**Ctrl+F1** opens Home. Use Tab/Shift+Tab, Enter and the arrow keys to navigate.
Escape closes active text entry or a popup before backing out of a page. F12
retains the performance controls. Gamepad navigation uses directional controls,
South to confirm and East to go back. Guide is an opt-in menu shortcut; Start
remains a game control. Release held menu controls before returning to gameplay.

In the corrected normal interface, Escape never quits: from presentation it opens
Home, and from Home it returns to presentation. Use the window close control or
Alt+F4 to request exit; unsaved project work still uses the existing close guard.
See current verification before treating a development archive as corrected.

Settings offer persistent scale, two high-contrast themes, larger controls and
reduced text-cursor blinking. Apply saves, Cancel returns to saved settings, and
Reload reads current valid settings. Another window's changes must be reloaded
before saving. Higher scale can require scrolling; it does not lower game detail
or change console timing. Current Release checks cover the four common scales on
one 300% desktop. Other displays and all older authoring panels are not universally
qualified. See [accessibility](Accessibility.md).

English covers the new primary shell. Spanish remains provisional pending
completed human review, and many specialist panels remain English. Keyboard
navigation and semantic observations do not establish native screen-reader
support. See [localization](Localization.md) for the exact scope.

## Load a game and review compatibility

Use your own lawfully obtained media and required firmware. The application does
not provide commercial game data or grant redistribution rights. Existing
integrations cover the Game Boy/Color, NES, Master System, Mega Drive/Genesis,
SNES, Game Boy Advance, Nintendo 64 and PlayStation families with per-system,
board, media, peripheral and game limitations.

Choose **Open Game**, **File → Open Game**, **Ctrl+O**, or drop a supported local
game file onto the application. Choose the CUE for a multi-file disc; the existing
loader validates its related tracks. A configured library and folder scan are
not required. Ready files use the existing preflight and normal loader without
an additional confirmation. Missing BIOS/media or incompatible configuration
shows findings and local selection controls. Unknown identity, missing firmware,
unsupported media layout, missing assets and unverified behavior must remain
visible. A recognized title is not proof of complete compatibility. Keep exact
regional/revision identity when selecting profiles and saves.

Opening the library from the presentation demonstration closes its previous
authoring workspace first. Unsaved projects use the existing save/discard/cancel
choice. Cancel keeps the project open. No game loads merely because the library
window opens. See [launch preflight](LaunchPreflight.md).
The library is an optional, user-initiated tool. Recent Games and Projects retain
local references only; choosing a missing file reports the issue without searching
other directories. The redesigned workflow remains under qualification; see
[direct-opening evidence and limits](DirectGameOpening.md).

The pinned PlayStation backend remains experimental. Production N64 and
retail/disc PlayStation machine save states remain disabled. PlayStation disc
changing retains its existing visual/gameplay qualification restrictions; do not
assume universal multi-disc continuation from successful eject/insertion alone.

## Choose presentation and a remaster project

Keep the original view available while selecting a supported remastered or
comparison view. Replacement profiles are tied to source identities and observed
resources. A reconstructed scene cannot reveal verified geometry, cameras or
game semantics that the integration has not exposed.

Use **Projects and Packages** to create/open a remaster project, save authoring,
review recovery candidates, or inspect an installed package. Review asset rights,
dependencies, target identity and conflicts before installation or activation.
Conflicting replacements need an explicit reviewed resolution/order. Preserve the
previous valid project and package history. See [remaster projects](RemasterProjects.md).

Saving a remaster project stores presentation work. Use the original game's save
mechanism for gameplay progress. A project or captured-scene camera bookmark cannot
restore native execution.

## Replacement and authoring controls

The available panels depend on the loaded source and verified profile capabilities.
Home actions stay disabled when no usable context exists. Review changes in the
original/remastered comparison before relying on them.

- **Textures and sprites:** identify an observed resource or group, select an
  authorized replacement and review its identity, bounds and affected uses.
  Shared resources can affect several visible objects.
- **Characters:** use a compatible authored model/sprite association. A static
  mesh import does not infer an unknown skeleton or replace game animation logic.
- **Audio:** use the presentation audio controls with authorized local assets.
  Selective suppression requires verified source separation; source PCM and
  hardware timing remain emulator-owned.
- **Cinematics:** use bounded authored presentation replacements where verified
  boundaries/clocks exist. Dialogue, scripts and original controls remain game-owned.
- **Environment:** preview authored lighting, sky, fog, weather and related
  presentation settings. These do not change collision, physics or game AI.

Generated suggestions/drafts are not completed remasters or verified semantic
mappings. Validate referenced files and preserve the original output when a
replacement is missing, incompatible or unverified.

## Captured scenes, photos and screenshots

Capture the current assembled presentation into a private scene file, then open
it in the separate Captured Scene Viewer. It requires the capture's dependency
closure and ordinary renderer runtime, without the original ROM, BIOS, save or
native state. A captured scene cannot resume gameplay. See
[scene capture](SceneCaptures.md).

Inspect meshes, materials, resource uses, source confidence, coverage and review
history. Existing comparison modes use recorded identities and camera scope;
a captured-scene comparison is not gameplay verification. Missing/modified dependencies
must be resolved before activation rather than deleted from the record to make
validation pass.

Captured Photo Mode offers supported camera movement, project-bound named viewpoints and
high-resolution geometry screenshots. It cannot invent detail absent from a
capture. Depth of field is unavailable. Retain private PNGs and their project
metadata; a screenshot reference alone does not prove its file is present.

## CRT, output and recording

The renderer provides CRT presets and adjustable presentation effects. Review the
game/HUD/entire-presentation policy; editor pixels already baked into an entire
presentation cannot be separated afterward.

SDR is the default. Opt-in scRGB requires an already enabled/compatible HDR
desktop and actual surface support; unsupported requests retain SDR with a reason.
The application does not calibrate physical panel luminance or implement HDR10/PQ
output. PNG and AVI exports are 8-bit SDR, including when captured from scRGB;
bright highlights are normalized/clipped under the documented capture policy.
See [renderer presentation](RendererPresentation.md).

Choose **Home → Local recording** to open **Local video recording** (also available
from the captured-scene viewer). Select a new private
destination, 30 or 60 FPS, permitted dimensions, audio choice and bounded duration
and size. Current limits are 120 seconds and 2047 MiB, with raw video up to
1920x1080. Raw AVI grows quickly and can hit the size cap before the duration cap.
No unlimited-duration or compressed-video support is claimed.

Pause removes recording time while the game continues normally. A render-size
change finalizes the previous-size clip; start a new recording for the new size.
Review completion, held/dropped frame, silence and queue counters. Incomplete
private files remain evidence after failures. Static captured scenes have no
native audio. Keep recordings private unless you have the necessary rights.

## Controllers, normal saves and memory cards

Configure explicit player/port assignments and profiles in the controller
workspace. Mapping capture owns its input until controls are released. Device
identity, weak/ambiguous matches, disconnect/reconnect and supported port counts
must be reviewed. Virtual-fixture tests do not establish physical-device support.
Do not infer untested rumble, DualShock, controller-pak or multitap capabilities.
See [controller profiles](ControllerProfiles.md).

Save through the original game first. **Save Game Progress Now** persists the
completed native save-memory checkpoint; it does not make a game reach a save
point. Keep exact device/game identity and use the existing backup/import controls.
Raw-card size alone cannot prove game compatibility. Safely detach a card or
unload a cartridge before captured-scene replacement; damaged files are not silently
reformatted or replaced with a backup. See [game saves](GameSaves.md).

## Troubleshooting and private diagnostics

Keep the previous valid settings, project and assets if loading or validation
fails. Record the exact readable error and source identity; distinguish a loader
restriction, presentation defect, missing data and an unconfirmed upstream issue.
The renderer does not repair emulator hardware behavior or patch games.

Local diagnostics can keep bounded start/clean-exit markers and preview a small
typed report. No previous history is distinct from a clean exit. An unclean marker
does not prove a crash cause. The current report is not an arbitrary log bundle
or native crash dump. Review its exact contents and explicitly consent before
exporting to a new local file. It is never uploaded automatically.

Journal capacity is bounded; full/unavailable storage is reported rather than
silently removing history. No automatic cleanup is enabled. Keep private reports,
captures, saves and machine caches out of public packages. See
[local diagnostics](LocalDiagnostics.md) and the [upgrade guide](Upgrading.md)
before trying a newer build or recovering private data.
