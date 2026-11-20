# Animation synchronization

The existing sprite sampler now exposes read-only playback seconds, selected sample, effective loop state, clip duration/terminal sample and directional hysteresis. Compatibility observes these fields without creating a second player or changing native simulation.

Explicit references validate clip, sample, elapsed playback and direction. Diagnostics detect completed nonlooping clips returning to a nonterminal sample, unchanged source poses unexpectedly restarting playback, and changed clips/pose revisions failing to reset. Independently observed source clocks retain their authority.

Direction checks use native facing, camera, prior bin and authored hysteresis. An arbitrarily stale bin is not accepted merely because it was used previously. Intentional clip aliases need reviewed expectations.

Reports count observed clocks, completed one-shots and pose-reset checks. A short movement scenario does not test every animation, pause or level transition; unvisited states must remain unverified. Core negative tests cover wrong clocks, one-shot wrapping and unexpected resets.

Imported skeletal/glTF animation remains unsupported by the static importer; M12 mesh-pose baking remains available.

M14 commercial input experiments observe native graphics/memory changes and propose visual groups. They do not independently identify gameplay animation states, facing or clocks. Inactive incomplete drafts cannot drive verified replacements; commercial animation synchronization remains unverified. Existing source-referenced homebrew regression coverage remains intact. [Commercial evidence](Milestone14Verification.md).

