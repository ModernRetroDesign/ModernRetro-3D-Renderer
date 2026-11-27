# Launch checks

Use the existing **Compatibility → Game library** screen to select local content,
then choose **Open selected game in F9/F10 authoring**. The application shows a
launch report before starting native execution. **Launch reviewed configuration**
checks the media again, including its exact reviewed hash. Rescan a changed or
missing library entry rather than silently launching another revision.

The report distinguishes missing media, missing firmware, unsupported integration,
invalid settings and unverified gameplay. It records the console, exact content
hash, pinned backend version/commit, firmware requirements, assigned controller
ports, private progress/card configuration and ordered disc members. Firmware
size checks do not authenticate firmware. Ordinary loader checks remain required
for supported boards, native attachment, file locking and writable checkpoints.

Configure mappings and native ports in **Controller settings**. A requested
port must have an assigned, connected and validated host input. GUID-only devices
require explicit confirmation on arrival. Select native card profiles in **Game
Saves and Memory Cards**; successful explicit changes persist privately and are
applied before original execution on the next launch.

Use the existing **Project and Packages** manager to inspect/install packages,
enable the intended exact-target packages and resolve conflicts. Launch inspection
checks the existing installed registry, composition and asset integrity. The M25
activation workflow separately checks renderer/decoder capabilities and prepares
presentation resources. A package for another media/core revision is not silently
substituted. Original output remains available. No remaster can include private
game saves, card selections or controller preferences.

For an ordered disc game, configure the set in the same Game library screen.
The current exact disc and all required members are checked. See [Disc media](DiscMedia.md).

The launch result vocabulary is:

| Status | Meaning |
|---|---|
| `READY_VERIFIED` | Reserved for an actually matched, bounded verification record; configuration checks alone never earn this |
| `READY_WITH_RESTRICTIONS` | Configuration can proceed with explicit limits |
| `CONFIGURED_UNVERIFIED` | Configuration checks passed; execution/gameplay remains unverified |
| `MISSING_REQUIRED_MEDIA` | A selected cartridge, descriptor, track or ordered disc is absent/changed |
| `MISSING_FIRMWARE` | The normal loader's required local firmware is absent or has an unsupported size |
| `MISSING_SAVE_DEVICE` | A selected required private card/device is unavailable |
| `MISSING_CONTROLLER` | A requested port lacks connected mapped host input |
| `UNSUPPORTED_INTEGRATION` | The current frontend/adapter does not connect the requested option |
| `UNSUPPORTED_UPSTREAM` | Requires actual upstream evidence; not inferred from a launch failure |
| `INCOMPATIBLE` | Exact identity, settings, package target, dependencies or integrity disagree |
| `NOT_YET_VERIFIED` | The result is not established by available evidence |

N64 and retail/disc PS1 production save states remain disabled. That is a
separate capability restriction, not a missing game file or a reason to refuse
ordinary native game progress. A successful launch report is never a full-game,
native-save, remaster-quality or machine-state-restoration certificate.

Reports describe the time of inspection. Game changes, device arrivals and
package edits can invalidate earlier findings. Native loader failures retain
files and are shown separately; they do not automatically establish emulator
defects. Unsupported variants and measured qualification limits are listed in
[the capability matrix](GameProgressCapabilities.md).
