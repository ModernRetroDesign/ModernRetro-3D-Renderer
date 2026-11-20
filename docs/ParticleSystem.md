# Particle system

The reusable CPU particle system stores bounded emitter bursts and analytically samples position, velocity, acceleration, lifetime, color, size, rotation and alpha. It draws depth-tested billboard sprites using a shared original radial texture. Eight presets cover sparks, smoke, fire, dust, explosions, energy, impact and pickups.

Each burst has a monotonically increasing event ID. Repeated snapshots and repeated rendering reuse the sampled effect. A reset or rewound snapshot clears burst history. Expired bursts are pruned on observed simulation ticks. The limits are 128 bursts and 256 particles per emitter, with a user quality budget applied to rendering. Sampling at an unchanged presentation time freezes the effect. The material showroom has a separate presentation clock and a pause checkbox.

Advanced game profiles translate decoded events to pickup, explosion or impact bursts. They share a cached radial texture across live theme reloads. Particle state has no gameplay callbacks or collision authority. Continuous smoke and fire can be made by issuing new emitter bursts on the presentation clock. GPU simulation and soft depth-faded particles remain future work. [Tests](../tests/Graphics.cpp)
