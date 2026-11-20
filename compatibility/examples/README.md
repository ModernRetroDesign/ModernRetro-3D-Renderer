# Original-fixture result examples

The eight system reports are actual Debug Vulkan runs with validation enabled. They retain measured outcomes, identities, scoped stage evidence, accuracy/performance data and limitations. Pixels/recordings are kept in local run directories; these published examples include metadata and reproduction recipes only. Sixty commercial catalog entries remain untested.

The acceptance wrong/fixed reports demonstrate diagnostics on real NES and N64 runs. Their profiles under test-profiles are isolated **test fixtures**, not production profiles. They are outside the normal profiles discovery tree. Do not copy a deliberately wrong fixture into the project's normal profile catalog.

To inspect a controlled failure, make a new private copy of the existing profiles, then add only that test profile to its visuals directory. Use the windowed application with the corresponding acceptance manifest, --profiles pointing at the private copy, and --rom pointing at the matching generated original fixture. Reports pin the actual SDK binary and profile revisions used here; a different local binary/revision blocks exact reproduction until deliberately reviewed. Ordinary public scenarios under ../scenarios do not pin this machine's DLL digest.

The corrected profiles are similarly isolated. The A–D harness generates its own private copies automatically with --compatibility-acceptance in BUILD_TESTING builds. It records fifteen real subruns, including five expected failures. See [acceptance](acceptance.md).

Authority comparisons cover complete recorded input/frame timelines, selected RAM windows, native pixels and decoded gameplay metadata. They are not portable full-emulator save-state comparisons. The native host uses read-only decoding/presentation, while original emulation owns gameplay/collision.

Image exports outside this metadata-only directory include capture.json to label the exact captured checkpoint. Metadata history does not load earlier pixels. All included fixture source/assets are repository-authored MIT material; no commercial game content is included.

The library and fix-candidate format examples are explicitly synthetic metadata examples, not execution evidence. They contain only an original fixture identity and never commercial data or local source paths.
