# Graphics identification and association

Analysis consumes existing owned 2D/3D graphics observations. Generic extractors expose hardware sprites, patterns, layers and scroll; NES/GB inspection uses existing PPU/OAM snapshots. No emulator-internal hook was added in M11.

References carry kind, source identity, coordinate space, position, optional reviewed semantic source ID and shape/appearance signatures. Slots/patterns can change or be reused. Geometry signatures quantize local vertices and canonicalize triangle connectivity while ignoring vertex/index ordering and winding. They are collision-prone descriptors, not unique IDs. Recording stores references rather than texture pixels.

Association compares only the same coordinate space within a tolerance and preserves ties. Up to 64 selected hardware sprites can form an explicitly authored composite with a separation bound. The preview canvas shows blue raw origins and gold mapped/projected positions; anchor offsets are explicit. The original framebuffer and graphics inspector remain accessible.

NES acceptance starts its enemy search from a rendered OAM coordinate, checks the known metadata offset afterward, and verifies later sprite.x + scroll + 4 / sprite.y + 8 alignment. Arbitrary PS1 GP0 polygons remain screen evidence. General retail-world recovery, skeleton extraction and guaranteed texture identity are not claimed.

