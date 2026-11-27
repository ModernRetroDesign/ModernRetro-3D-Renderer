# Milestone 23.5 native state integration

Preserve the 937-file M23 source checkpoint, native SDKs, private saves and failed
evidence before changes. Run the existing complete Release baseline. This is
integration of existing native serialization, explicitly authorized by M23.5;
no CPU/device, timing, serializer algorithm, game, firmware or dependency revision
change is permitted. New adapter/bridge calls are class B; presentation recovery
is class A. No new upstream source instrumentation is planned.

Implement a dedicated optional capability, exact-bound versioned private container,
atomic slots/quick slots, owner-thread queued operations and conservative recovery.
Separate opaque native bytes from adapter publication caches. Validate containers
before any native mutation; do not promise upstream loads are atomic or that a
recovery load cannot fail. Quarantine a failed unrecovered timeline until reset.
Default state storage must be outside the source tree and separate from battery
saves. No state payload is public test data or release content.

Vertical slices: audit existing APIs; implement/test SameBoy buffers first;
implement/test ares Node::System calls individually; container/storage/errors;
console UI/input queue and timeline generation; tracking/camera/HUD/animation,
audio/cinematic/environment reconciliation; bounded measured rewind foundation;
native/retail/GPU/regression/privacy/license/source qualification and final audit.
Only actually executed genuine save/load tests can qualify a system.
