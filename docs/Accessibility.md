# Accessibility scope and limits

Milestone 29 adds keyboard/gamepad navigation to the shared primary shell,
persistent scale, larger controls, two high-contrast palettes and reduced
application text-cursor blinking. It does not change original gameplay, emulated
timing, intentional game animation, cinematic playback or game audio.

Owned ImGui/SDL tests cover keyboard tab order, scale edits and preference reload,
confirmation/back, mapping-capture isolation, return-to-game release, virtual
gamepad navigation, setup cancellation/progress and reviewed diagnostic export.
Twelve layout models cover the three themes at 100/125/150/200 percent, with
Spanish text and larger targets. They check visible confirmation rectangles and
reuse of one font atlas. Numeric palette tests check text/disabled contrast of
at least 4.5:1 and focus contrast of at least 3:1 against the specified surfaces.
Separate Release Vulkan probes measure actual opaque palette pixels at the same
unchanged contrast limits and exercise keyboard edits/restarts in eight
theme/scale/language configurations. Actual 300% display scaling covers effective
3/3.75/4.5/6.0 and text sizes39/48.75/58.5/78px; one1024x1024 font atlas is reused.
An intermediate translated-button overflow was corrected while retaining the
original confirmation-bounds assertions. These checks do not establish physical
display contrast, all legacy editors, minimum touch-target dimensions or complete
accessibility. Historical phase4 complete Release/Debug gates passed168/168
each, including the actual16-case interface probe with validation enabled.
These results apply to that checkpoint; current-source complete gates and the
complete keyboard/gamepad journeys remain pending.

Actual UI fixtures require real foreground focus. They use an ordinary SDL
window-raise request and verify focused frames; refused/lost focus fails rather
than being synthesized or accepted as background gameplay input. One reproduced
Tab failure included a real focus-loss event between press and release. The
original Debug NES failure remains unconfirmed despite an unchanged isolated
pass. These observations do not qualify physical keyboards, controllers or
assistive technology.

The bounded `ControlObservation` layer reports actual submitted primary ImGui
item labels, roles, values, rectangles, focus, visibility and enabled/active state.
It is read-only, main-thread state valid until the next draw. Choice values and
checkbox values represent their current selection. It is useful for controlled
navigation verification; it is **not a Windows UI Automation provider**, an
assistive-technology action bridge or status-announcement service.

Source inspection found no native provider for these primary ImGui controls.
The desktop API's native-accessibility query returned null for the owned Vulkan
viewer in the recorded manual check. That result alone is not proof that every
assistive technology has no access. No real screen reader was qualified.
The later normal-application recording check exposed a native accessibility tree
containing the window/title/system controls only; it did not expose the primary
ImGui fields or recording actions as native semantic controls.

A supported UI Automation provider would need stable control identities, native
roles/patterns, selection, focus/status events, correct lifetime/defunct behavior,
and owner-thread queued actions. Provider threads must not call the emulator or
mutate a live renderer/ImGui context. The current observation snapshot supplies
part of that model; the provider/actions/events and real Narrator/NVDA testing
remain unimplemented or unverified. No upstream emulator patch is needed or
authorized to supply them.

Desktop checks verified setup cancellation and Settings access with visible
keyboard focus. Earlier scale-change attempts through the desktop tool did not
establish a persisted changed value. Later physical keyboard input in the
extracted production application saved1.20x/high-contrast dark; the user confirmed
both after an ordinary-desktop restart, and the actual preference file agrees.
The user also entered the empty test library path and completed setup. Ctrl+V
works in the ordinary-desktop Game library field. Its earlier failure in the
setup field has a different field/workspace/launch context, so the cause remains
unconfirmed; no clipboard or SDL workaround has been introduced.
The December24 automated retry reaches Home and Game library and operates the
new Advanced header by keyboard. Text-edit activation remains inconclusive;
the user reports needing Space before typing. Neither a running window nor a
highlighted item proves that its text field is actively editing. No input-code
change or application-defect conclusion follows from that automation result.
The captured desktop image was cropped with an intermittent left strip; its cause
and physical display appearance are unconfirmed. Physical controller use, mixed
DPI, screen magnification and full primary game-launch navigation remain separate
qualification items.

Do not describe this milestone as WCAG certified, universally screen-reader
accessible, physically contrast-verified or fully localized. Current accessibility
qualification is partial and release readiness remains `NOT_RELEASE_READY`.
