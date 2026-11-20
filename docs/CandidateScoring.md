# Candidate scoring and review

Ranking uses direction, stillness, reversal, repetition, smoothness and graphics-motion weights. Both axis orientations are considered. Health uses damage/heal labels; state uses event changes; camera uses camera-only changes. UI weights are editable. Scores measure relative support, not calibrated probabilities.

Evidence includes sample count, change magnitude, directional/opposite agreement, repeated actions and graphics delta correlation. Contradictions include changes during stillness, camera-only changes in world-coordinate proposals, similar graphics correlations, truncation and insufficient observations. At most 64 graphics trajectories are considered; hardware slot/draw references are not persistent gameplay IDs.

States are Observed, Candidate, Inferred, User verified, Automatically validated, Rejected and Unsupported. Manual review requires notes and cannot assign automatic validation. Held-out numerical alignment has its own validator. The UI downgrades imported verification to inferred until locally reviewed; synthetic fixtures cannot verify real-game mappings.

Byte movement experiments leave one or two survivors, PS1 25 and N64 3,252. The oracle ranks second for NES and 74th for N64. False positives include copies, derived coordinates, counters and submission buffers. These results describe specific original games/actions, not success rates on unfamiliar games. Health/state algorithms have unit coverage; no blind health/lives benchmark across every console is claimed.

