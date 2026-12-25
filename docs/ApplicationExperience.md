# Application interface — Milestone 29 in progress

This interface is under qualification. It is not a release-ready build. See
[the current evidence](Milestone29Verification.md) and
[accessibility limits](Accessibility.md).

Normal application and Captured Scene Viewer launches show Home. Setup is optional;
no library configuration or folder scan is needed to open a game.
Existing smoke/qualification commands keep their original UI path. No accounts,
network service or commercial game media are required for setup. Game Mode and
the Captured Scene Editor are both entirely local; there is no connectivity-mode
selector. See [the local-only policy](LocalDiagnostics.md#local-only-application-policy).

Use **Tab / Shift+Tab** to move focus, **Enter** to activate buttons, and arrows
to navigate choices. Tabbing into a scale slider enters its text editor. To use
arrow adjustment, press **Escape**, then **Space**, adjust, then **Space** again.
Escape backs out of a menu after active text entry or a popup has been closed;
from presentation it opens Home. It never quits normal interactive sessions.
Close the window or use Alt+F4 to request exit; existing unsaved-work protection
still applies. Affected phase5 Release/Debug checks pass; the complete current
keyboard/gamepad workflow and milestone gates remain under qualification.
**Ctrl+F1** opens/closes the application menu. **F12** retains Performance.

Gamepad navigation uses the existing SDL/ImGui backend: D-pad/stick navigation,
South confirmation and East back. Guide opens the application menu only after
explicitly enabling that option in Settings. Start remains a game control.
The menu captures navigation input; held controls must be released before game
input resumes. Mapping capture takes priority over menu navigation. The owned
virtual-gamepad test is separate from physical-controller qualification.

Settings provide persistent scale, default/high-contrast dark/high-contrast light
themes, larger controls, reduced cursor blinking, language and local diagnostics.
Application scale multiplies the observed display scale, bounded to 0.75–12.0.
Release qualification covers all four common settings on the observed 300%
desktop, including effective 6.0 for 200%. Larger pages scroll; confirmation
labels wrap without reducing the selected text size. Other desktop scales and
every legacy workspace are not universally qualified.
Changes preview in Settings. **Apply** saves; **Cancel** restores saved settings;
**Reload** reads the current valid file. Another window's changes are rejected
until reloaded. Invalid or unsupported existing settings are preserved.

The private interface directory is under SDL's application preference directory.
The explicit `--ui-preferences DIR` option selects a separate interface/cache
location for controlled local testing; its parent must already be a safe directory.
Neither choice changes save/card/project ownership. Interface JSON is private and
is excluded from runtime packages even if renamed as a public asset.

## Open a game, project or captured scene

Home presents **Open Game**, **Open Remaster Project** and **Scene Editor**.
The three main menu sections are **Play**, **Remaster** and **Scene Editor**;
advanced diagnostics and authoring workspaces remain available under **Tools**.
Use **File → Open Game**, **Ctrl+O**, the Home button or a dropped supported local
file. Select the CUE for related disc tracks; existing media/firmware/preflight
rules still apply. Normal startup neither loads an implicit game nor scans folders.
The selected file can be on any supported local directory/drive. It does not need
to belong to a configured library. Remote references remain rejected.

Ready files use the ordinary identity, backend, firmware, controller/save and
remaster checks without an extra confirmation. Original presentation is available
without a remaster project. Compatible installed replacements retain their normal
identity/validation gates; missing firmware or invalid media leaves findings and
local selection controls. **F7** retains the original/remastered comparison.
Wrong-target projects are never forced to match a game.

Recent Games and Projects store bounded private local references and metadata.
Selecting one revalidates its path and content; a missing/moved file reports the
problem without searching other directories. Startup does not probe recent media.
When changing an active dirty project, the existing save/discard/cancel guard
applies; Cancel keeps the current project and game. Exiting still uses the window
close control or Alt+F4. Escape never quits normal interactive sessions.

The Captured Scene Editor opens captured presentation data without running an
emulator. In the native application it is an installed sibling executable launched
without media arguments. The parent retains Home when the child closes; in-process
viewer focus transfer remains supported. This local editor is not a connectivity
mode. Normal desktop opening before a game and parent return are observed; this
does not qualify every editor action or native accessibility integration.

Actual normal recent activation, original/compatible remaster display, Scene Editor
handoff and owned preflight/native input tests pass in their documented scopes.
Ctrl+O displays the real native Windows picker and cancellation works. Supported
desktop automation still cannot complete filename entry: typing did not populate
it, and an editable-field request returned **Cannot set a value for an element that
is not settable**. Successful native selection/firmware correction and physical
drag/controller/full keyboard journeys remain unverified. This is not evidence of
a loader, SDL or Windows-permission defect. See [direct-opening qualification](DirectGameOpening.md).

## Optional setup and game library

Reopen setup or game-library indexing through **Tools**. Next, Skip and Back record
only the setup stage reached. Other settings and optional paths remain drafts until
Finish. Cancel retains previous settings and separately recorded progress. Setup
does not scan/load media, create projects, move saves or change system HDR settings.
Graphics/audio/presentation stages guide to existing workspaces; they do not create
a new device selector, audio engine or rendering mode. No account or internet access
is required and commercial media is not needed to complete setup.

In **Game library**, select a game folder and a separate **Library results folder**,
then explicitly choose **Scan library**. Review a selected game through the existing
preflight; scanning itself does not start gameplay. **Advanced compatibility tests**
contains optional bounded batches/scenarios and is initially collapsed. These tools
are not prerequisites for direct opening. Starting the library from the renderer
demonstration releases the previous workspace first, through the existing dirty-
project guard. No game loads just because the library opens.

The actual final-source full Release/Debug milestone gates remain incomplete.
Historical CI/full passes do not qualify newer integration changes. Current
Release **4/4** UI/navigation/Vulkan/direct-opening checks and **5/5** production portable
checks are scoped evidence, not whole-project qualification.

English covers the new primary shell. Spanish is a provisional, unreviewed draft;
many existing workspaces remain English. [Localization](Localization.md) explains
the exact scope. [Local diagnostics](LocalDiagnostics.md) describes preview,
consent, storage limits and private export.
