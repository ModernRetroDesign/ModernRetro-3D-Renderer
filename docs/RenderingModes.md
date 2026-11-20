# Rendering modes

Each mode changes presentation. The emulator owns input, collision, decoded camera behavior, timing and game progression. A visual profile selects its world, camera, characters, effects and materials where compatible. [Profile authoring](ProfileFormat.md)

| Mode | Profile value | Implementation |
| --- | --- | --- |
| A | `enhanced2d` | Screen-space mock platformer or Sky Dock's orthographic canvas with replacement sprites and decoded tile placement |
| B | `spritesIn3d` | Animated actor sprites and 3D world depth on the mock platformer or Sky Dock gameplay plane |
| C | `meshesIn3d` | Lit 3D meshes for the mock platformer or replacement actor models on Sky Dock's decoded terrain |
| D | `roamingSprites` | Directional sprites in the playable arena or the earlier scripted courtyard, according to the game profile |
| E | `retro3d` | Arena with a configurable virtual resolution, sprite filtering and orthographic camera |
| F | `enhanced3d` | Arena with original or replacement meshes, mixed representations, sampled albedo and directional lighting |

For mode D, the camera and actor positions retain all three axes. A fixed or orthographic presentation can make gameplay cues harder to read in mode E. The profile must account for the game's movement and camera requirements, including when a scene switches between side-view and free-roaming sections. [Sprite behavior in 3D](SpriteIn3D.md)
