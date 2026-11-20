# Animation discovery and mappings

A timeline contains frame, typed state, graphics reference and action label. Pattern analysis records transitions, suggests repeated state/graphics sequences with matching intervals, and recognizes possible one-shot returns. Results remain inferred; a short trace does not establish a full animation graph.

The Animation form authors ordered composite conditions. Comparisons are equal/not-equal/less/less-equal/greater/greater-equal over mapped fields; bit masks can isolate flags first. Conditions are ANDed; the first matching rule wins, otherwise the fallback clip plays. Rules select an existing clip, actor action, rate, 1/4/8/16 directions, loop and one-shot clamping.

The decoder owns per-object clip clocks, resets them on interruption/reset and removes vanished clocks. Observed time, directions and loop override reach SpriteAnimator. Native states preserve their previous defaults. One-shot clamps the last frame while its condition holds; another observed state/rule must return it to idle. The renderer invents no gameplay transition or input lock.

NES acceptance records real patrol tile/state changes, authors walking from reviewed action value 1 and assigns packaged directional robots. Tests cover repeated timing, one-shot hypotheses, loop override clamping and native defaults. Directional assets are presentation choices, not recovered original 3D geometry.

