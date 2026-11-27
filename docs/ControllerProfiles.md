# Controllers and private input profiles

The console's **Controllers and saved profiles** panel assigns each enabled
player to an independent native port. A keyboard has one owner; one gamepad
cannot belong to two players. Choose the gamepad explicitly, then **Save player
assignments**. Assignments apply to the current console, or to the exact game
when that checkbox is selected. Pause and use **Apply native controller
connections** to change the connected native ports. Saving a mapping itself
does not change emulator execution or restore a machine state.

Keyboard and gamepad profiles are selected separately for each player. Create
or edit a profile, select an action, capture an input and save the profile.
Capture waits for neutral controls and suppresses gameplay until release.
Reserved console shortcuts and conflicting bindings are refused. Profiles can
be scoped by console, exact game, player and device; equally specific automatic
matches require explicit selection. Import opens a profile for review; explicit
export creates a new file and omits the host device identity.

Gamepad profiles include axis selection, center calibration, deadzone,
sensitivity, response exponent, inversion and digital/trigger thresholds.
PS1 currently exposes digital controllers; analog sticks can drive the D-pad.
N64 retains analog input. This does not add DualShock, multitaps, rumble,
controller paks or new emulated peripherals.

Private preferences live under the application's user-data `controllers`
directory, separately from game saves and remaster projects. An explicit
`--controller-root PRIVATE_DIR` selects another private location. Smoke tests
use transient profiles unless a private test root is supplied. Files are
versioned and atomically replaced, with a lease and stale-writer check.
Damaged/unknown files are preserved, and saving is refused until a valid reload.

SDL instance numbers are not stored. Devices with serial numbers or paths use
hashed identities. If only a GUID is available, **Save player assignments**
confirms the connected device for this session; reconnect/restart requires
confirmation. Indistinguishable identities disable routing instead of guessing
ownership. Disconnect neutralizes that player, preserving other players.
**Confirm saved device assignment** restores a reconnected device's explicit
assignment without clearing another player's held controls. Short keyboard
chords retain the modifiers from their press event, including when press/release
both happen between native frames.

Verified so far: profile validation/private restart, two SDL virtual gamepads,
independent native PS1 digital ports, targeted host reconnection, genuine card progress after fresh-process
boot with reversed arrival order, and all eight previous native console/Vulkan
smokes. Physical controllers and the new profile-editor widget sequence remain
unverified at this checkpoint. Multiplayer analysis-tape recording/replay is
an integration limitation; the existing tape format carries player one only.

The later full application campaign also passes four desktop processes with
two explicit SDL virtual devices, independent native PS1 inputs, saved remapping
and calibration, reversed arrival on restart, targeted reconnect, capture
suppression and Vulkan readback. A separate original N64 program verifies four
SDL profiles/native ports, calibrated analog direction, shoulder/trigger input
and release with observation on/off. These bounded virtual-device tests do not
certify physical controllers or every peripheral. N64 production states remain disabled.
