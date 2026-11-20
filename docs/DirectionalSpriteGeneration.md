# Directional sprites in roaming 3D

Direction zero views from camera +Z; increasing bins turn toward +X, matching runtime selectDirection. Four/eight/sixteen directions share framing, pivot and clip timing. Camera-to-character angle and native facing drive selection with existing hysteresis. Movement is not constrained to a side-view plane.

Reviewed replacements use upright world billboards and ordinary depth testing. Optional anchor native-feet follows current actor bounds instead of a fixed offset from a rotating model center. Authored offsets remain available. Available fallbackClip, aliases and animationRate preserve explicit state/timing decisions; preparation rejects missing clips or excessive directions.

N64 and PS1 acceptance preserves native environment geometry, moves the original player on X/Z and through a real jump, rotates its camera, checks direction bins/grounding and compares Vulkan pixels with/without the actor. A foreground object verifies depth occlusion. Main RAM and frame count remain identical around profile export/reload. Qualified world/camera data are required; screen primitives do not provide depth. [Verification](Milestone12Verification.md).
