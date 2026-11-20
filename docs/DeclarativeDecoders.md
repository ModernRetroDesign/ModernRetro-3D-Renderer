# Bounded declarative decoders

The mrr-declarative decoder version one interprets optional decoder.rules in ordinary game-profile v1. Exact ROM/system identity is required. Native compiled decoders remain available. The [schema](../profiles/schemas/declarative-decoder.schema.json) and semantic parser jointly validate structure, completeness and budgets.

Object rules define name/class/actor, static or mapped ID, count/stride, fields, conditions, animations and optional verified source draw. Mappings support typed bank-qualified locations, scale/bias, masks, bounded pointers or presentation constants. Position/rotation/scale, velocity, health, activity, action, sprite and collectibles are interpreted. State/flags/timer/lives/type/animation/appearance/frame can supply conditions without adding gameplay logic.

Evaluation copies minimal direct-field windows and full target regions only when pointers require them. It rechecks actual banks/ranges, caps reads at 4,096 and total objects at 256, rejects duplicate IDs/nonfinite values/invalid camera, and caches completed frames. Incomplete drafts cannot drive replacement; complete fields/object definitions need review and evidence. Imported claims are not authenticated.

For 3D, the owner injects verified current geometry/camera. A source-draw association checks ID and spatial alignment. Missing/partial evidence retains native video. There is no code generation, unrestricted expression evaluator, backward branch, file access from rules, memory write or gameplay simulation.

The examples/analysis files are post-discovery original-homebrew artifacts and never inputs to the blind scans. Arbitrary decompression, skeletons and combined camera matrices remain beyond this bounded rule set.

