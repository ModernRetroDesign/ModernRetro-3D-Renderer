# Application interface — Milestone 29 in progress

This interface is under qualification. It is not a release-ready build. See
[the current evidence](Milestone29Verification.md) and
[accessibility limits](Accessibility.md).

Normal application and Captured Scene Viewer launches show Home or first-run setup.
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

First-run setup may be reopened from Home. Next, Skip and Back record only the
stage reached. Other settings and optional paths remain drafts until Finish.
Cancel retains the previous settings and the separately recorded progress.
Optional paths prefill existing library/new-project controls; setup does not scan,
create, move, migrate or load their contents. Graphics/audio/presentation stages
explain the existing workspaces and restrictions; setup is not a new device
selector, audio engine or six-mode renderer.

The native application's menu reuses the existing library, preflight, projects,
controller and presentation workspaces. Unavailable actions remain disabled.
The library entry starts without an implicit game load. Existing exact-media
preflight, project activation, save/card and disc restrictions still govern launch.
In **Game library**, enter the game folder and a separate **Library results
folder**, then choose **Scan library**. Select a game in the resulting list and
choose **Review selected game for launch** to open the existing preflight.
Scanning does not start gameplay. The optional **Advanced compatibility tests**
section contains bounded batch selection, observation analysis, timeouts and
scenario-runner controls; it is collapsed initially. These diagnostic controls
are not prerequisites for reviewing one game.
Opening the library closes the previous demo workspace first. If its project
has unsaved edits, the existing save/discard/cancel choice governs the transition.
Cancel keeps that project open. Ctrl+F1 reopens Home from an authoring workspace.
The rebuilt Release library/preflight/input/handoff selection passes seven
targeted checks. Historical full gates do not qualify the current source; the
latest layout change has not been Debug-built. A complete welcome-to-game
keyboard/gamepad journey remains pending. Automated typing has not established
reliable activation of text editing in the desktop check; it does not establish
an application input defect.
The Captured Scene Viewer is launched as the installed separate executable, without
media arguments or emulator execution; actual installed-launch qualification is
still pending. A menu button alone is not evidence of a completed workflow.

English covers the new primary shell. Spanish is a provisional, unreviewed draft;
many existing workspaces remain English. [Localization](Localization.md) explains
the exact scope. [Local diagnostics](LocalDiagnostics.md) describes preview,
consent, storage limits and private export.
