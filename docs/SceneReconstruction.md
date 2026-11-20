# Scene reconstruction

The mock decoder describes actor and platform state for frame `N`. It publishes the camera follow position computed by the simulation. The reconstruction module places original procedural meshes with their feet on the authoritative X/Y plane and adds visual scenery. It applies the camera to presentation, while the backend continues to own collision.

Future 2D decoders can expose visual tilemaps, planes, scroll registers, sprites and priorities through game-specific mappings. Draw-order data and collision data need independent provenance. When a profile has collision geometry, visualize that geometry separately and align replacement surfaces to it. Use stable IDs only when the raw data gives sufficient identity, for example a verified object slot with a generation marker. Track ID-less observations within an adapter only when it can represent uncertainty and avoid interpolating across object reuse.

Future 3D extraction should start with one system and a pinned capability contract. Record frame boundaries, rendering commands, associated memory, indices, vertices, transforms and camera evidence where available. A video frame can support visual comparison. It cannot supply semantic meshes or camera data on its own. Distinguish raw capture, decoded state, reconstructed scene and render instances when inspecting a frame.

When visual conversion needs a camera style or projection unsupported by the original game, test readability and movement with the same input sequence. Any gameplay adaptation belongs in an explicit game-specific module with a separate lifecycle and opt-in settings.
