# PS1 camera reconstruction

The original fixture supplies world-space vectors to a single GTE view matrix, which makes camera recovery verifiable for this program. `Ps1GraphicsExtractor` unpacks the captured Q12 rotation and integer translation, checks matrix determinant and the expected H/OFX/OFY, and solves `R * eye + translation = 0`. It derives forward/up from the captured matrix and vertical FOV from H=240 for a 320 by 240 viewport.

Independent ROM telemetry records eye and target before GTE projection. Recovery compares eye within 0.07 world unit and forward direction within 0.01, accounting for translation quantization and the original fixed-point basis. Near/far values 0.25/100 are the known fixture presentation contract; the GPU itself supplies no hardware Z or near/far planes. The captured GTE integer screen outputs are also checked against recovered camera projections in tests: the initial checked interior vertices have a maximum error of 1.55887 native pixels, under the 2.2-pixel acceptance bound.

The camera is explicitly metadata-assisted, even though the numerical transform comes from actual GTE observations. An arbitrary GTE matrix might combine model and view transforms, and does not prove a semantic camera. Unknown programs get no fabricated world camera.

Original, profile, free and orbit presentation cameras reuse the existing Console UI. L1/R1 and L2/R2 change the real game's camera through its serial controller; free/orbit overrides affect presentation only. Missing captured faces can be visible under debugging overrides. Test and benchmark results are recorded in [development status](../DEVELOPMENT_STATUS.md).
