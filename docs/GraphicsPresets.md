# Graphics presets and profile precedence

| Preset | Materials and effects | Shadow tile | Light limit | Particle budget |
| --- | --- | ---: | ---: | ---: |
| Low | Basic forward shading, reduced effects | 256 | 2 | 64 |
| Medium | PBR, bloom and distance fog | 512 | 4 | 256 |
| High | PBR, bloom, fog and screen-space reflections | 1024 | 8 | 512 |
| Ultra | Same implemented effects at higher resource quality | 2048 | 8 | 1024 |

Hardware capability limits are applied last. Scene settings supply the base. An active profile assigns optional graphics settings and light data, and per-object appearances assign material and sprite style overrides. The Graphics panel can select a user override or force legacy presentation. User overrides replace the scene's graphics settings. A separate light override edits the light list. They leave per-object materials and source gameplay intact.

Changes take effect on the next prepared frame. Shadow resolution and range changes recreate resources after the frame fence. No restart is required. Save user settings and Load settings persist a validated, versioned `graphics-settings.json` in the working directory. Game-specific themes remain separate.

```json
"graphics": {
  "enabled": true,
  "quality": 2,
  "exposure": 1.1,
  "bloomIntensity": 0.14,
  "fogDensity": 0.018,
  "ssr": true
}
```

The optional fields extend version 1 visual profiles. Profile loading rejects unsupported keys, malformed material values and incorrect linear data-map declarations. [Profile format](ProfileFormat.md) · [Modern NES theme](../profiles/visuals/signal-yard-modern.json)
