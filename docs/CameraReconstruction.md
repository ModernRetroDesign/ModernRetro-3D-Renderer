# Camera reconstruction

Camera fields carry provenance. The N64 demo's recognized submitted task contains Q8 eye/target, Q10 right/up/forward basis, focal length 240 pixels for a 320×240 viewport, near 0.25 and far 100 world units. The decoder constructs column-major view/projection/combined matrices for column vectors, using the existing Y-down Vulkan clip convention. World coordinates remain Y up and right handed. It derives vertical FOV as `2 * atan(120 / 240)`.

The independently committed semantic window publishes eye, target, focal length, near/far and yaw from ROM variables. The game decoder requires agreement with graphics observations. Model/world vertex checks and captured native screen-triangle comparisons provide an additional projection check. Quantized basis normalization in the common `CameraState` can introduce small differences; it is not an exact reconstruction of a retail camera algorithm.

The source camera orbits the player and adjusts distance through emulated C buttons. The Console panel offers Original camera, Profile camera, Free debugging camera and Orbit camera. Original camera uses the decoded pose; Profile camera uses existing profile settings; Free exposes eye/target editing; Orbit exposes yaw, pitch and radius around the source target. These choices do not write to the emulator. The panel explains that another viewpoint can expose missing captured surfaces or unsupported effects. The demo submits complete local geometry for its ten controlled objects, including a prop with no actor semantics.

Fixed/alternative cameras remain ordinary profile fields. Directional sprite selection always receives the presentation camera, so orbiting changes the selected sprite direction without changing game yaw. Native camera control remains a controller operation and therefore changes the emulated game.

Unknown microcode or a combined screen-space transform does not establish separate model/view/projection matrices. The fallback is native video; no general inverse-perspective solution is supplied. [3D extraction](N64GraphicsExtraction.md) · [Sprite direction](SpriteReplacement3D.md)

M14 commercial PS1 execution captures screen/GTE observations but has no independently verified retail world/camera contract. Dropped/unsupported commands and changing startup viewports remain partial evidence. Commercial camera-only, original/alternative viewpoint and projection accuracy are unavailable; the existing controlled fixtures remain their verification scope. [Measured commercial results](Milestone14Verification.md).
