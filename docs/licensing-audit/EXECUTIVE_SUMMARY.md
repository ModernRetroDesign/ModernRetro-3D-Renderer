# Emulator licensing and compliance audit — executive summary

November 20, 2026. **Both active emulator integrations have verified permissive licenses. The inspected application staging is not ready to be treated as a complete public distribution.** The concrete issues are missing general runtime notices and a broad profile-copy rule that already includes private drafts. This audit did not establish a published infringement or certify all historical releases.

## Answers to the requested questions

1. **Are there identifiable issues?** Yes. The current runtime folder has the emulator notice files, but lacks full notices for several statically included libraries/font components and the project LICENSE. It also contains 16 private generated draft roots. A separately shared developer SDK would need its own tool licenses/source-delivery arrangements, especially WLA-DX GPL binaries. These are documented findings, not implemented corrections.
2. **Which integrations have verified licenses?** ares v148 (`0aafd857...`) and SameBoy 1.0.5 (`ea667ad7...`). ares's ISC core has bundled BSD/MIT/Apache components; SameBoy's selected Core/BootROMs use Expat/MIT with CC0 hardware definitions. Exact pins, copyright holders, source paths, archive identities and component boundaries appear in the [emulator audit](EMULATOR_LICENSE_AUDIT.md). The licenses of actual selected components were inspected, not inferred from a README label.
3. **Which cores can legally be modified?** Both selected cores permit source modification and graphics/memory observation hooks under their applicable terms. That permission does not authorize this project to repair hardware emulation, alter games or disregard AGENTS.md. Existing SameBoy LCD/OAM access can be investigated through exported public APIs; ares already has narrowly versioned observation integration. [Feasibility](GRAPHICS_INSTRUMENTATION_FEASIBILITY.md).
4. **What applies when distributing modifications?** Preserve all relevant upstream copyrights, permission notices and disclaimers; observe BSD non-endorsement and Apache license/NOTICE/modified-file/patent terms where applicable. The currently selected permissive core grants do not generally require publishing modified source. Source-derived overlays keep original rights. A future GPL/MPL component would add its actual source/distribution duties. Do not assume a DLL, plugin or external process removes those duties.
5. **What remains unresolved?** Published-release contents/history, exact validation-nightly provenance, future vendor runtime/tool-bundle redistribution and user-supplied firmware/content rights. Unintegrated candidate cores have no selected complete build/license graph. Borderline combined-work/GPL-version or jurisdiction-specific firmware questions warrant qualified legal review. Root GPL text alone does not settle every file's “only/or-later” grant. These matters are explicitly marked **UNVERIFIED** or **POTENTIAL RISK**.
6. **Can the project stay permanently free and open source?** Yes, the identified current grants allow that model. GPL/MPL compliance would also be possible if adopted deliberately with compatible terms and source obligations. No automatic relicensing is necessary or performed. The official no-charge commitment must not be turned into an extra restriction on upstream-granted recipient redistribution/commercial rights. [Third-party assessment](THIRD_PARTY_COMPLIANCE.md).
7. **Would independent cores offer meaningful advantages?** Full observation/control could be an architectural advantage, but existing licenses already allow instrumentation. No present licensing need or measured benefit justifies the large compatibility/testing/maintenance cost of new GB/NES/SMS/Genesis/SNES/GBA/N64/PS1 cores. Avoiding GPL alone is not a justification. Developing independent cores remains a hypothetical separately authorized project, not a current recommendation or roadmap change.
8. **What should be investigated or changed next?** First approve a bounded packaging remediation: full exact notices, explicit public release allowlist, exact artifact inspection and a separate SDK/tool distribution policy. Then record missing provenance and consider optional public-API observation improvements. No core replacement, emulator fix, version update or new functionality is needed to address the identified immediate staging problems. [Prioritized action plan](LICENSE_COMPLIANCE_ACTION_PLAN.md).

## Recommended architecture and status

Retain the existing pinned adapters and emulator authority. Prefer public read-only APIs, copied immutable observations and narrow separately reviewed observation overlays when necessary. The native runner's child processes load the same cores; they are not evidence of a copyleft exemption. GPL alternatives are not rejected for being GPL, but no new candidate has been selected or qualified. [Communication diagram and exact source paths](EMULATOR_INTEGRATION_ARCHITECTURE.md).

| Boundary | Status supported by this audit |
| --- | --- |
| Selected ares/SameBoy license identification and emulator notice copies | **COMPLIANT** for the specifically inspected notice obligations |
| Complete application runtime/test distribution prepared from current staging | **ACTION REQUIRED** — complete notices before distribution |
| Automatic publication of whole profiles/build tree | **POTENTIAL RISK** — private draft inclusion demonstrated; use a reviewed allowlist |
| Sharing SDK containing GPL build tools | **ACTION REQUIRED if distributed** — current app-only path excludes those tools |
| Actual released artifact/history, nightly/source match, vendor/user rights | **UNVERIFIED** |
| Unused candidate cores and independent companion dependencies | **NOT APPLICABLE** to current renderer runtime; future exact selection requires review |

The staged ares/ymfm/SameBoy notices match actual pinned source texts byte-for-byte. Native N64's notice collector was reproduced in memory and matched its staged result. Application PE imports and generated source/link graphs establish the actual integration boundary. CMake/archive hash checks identify dependencies without changing them. Online primary licenses were compared where accessible; cache/access failures and local-only verification are disclosed in the main audit.

## Files and scope validation

Created exactly these six documents:

- [EMULATOR_LICENSE_AUDIT.md](EMULATOR_LICENSE_AUDIT.md)
- [THIRD_PARTY_COMPLIANCE.md](THIRD_PARTY_COMPLIANCE.md)
- [EMULATOR_INTEGRATION_ARCHITECTURE.md](EMULATOR_INTEGRATION_ARCHITECTURE.md)
- [GRAPHICS_INSTRUMENTATION_FEASIBILITY.md](GRAPHICS_INSTRUMENTATION_FEASIBILITY.md)
- [LICENSE_COMPLIANCE_ACTION_PLAN.md](LICENSE_COMPLIANCE_ACTION_PLAN.md)
- [EXECUTIVE_SUMMARY.md](EXECUTIVE_SUMMARY.md)

Validation compares the pre-audit 626-file SHA-256 inventory and Git status with the final tree: all preexisting files remain byte-identical, and only this six-document directory is added. Existing uncommitted milestone work is preserved. Application/emulator source, build scripts, dependency versions, license files and roadmap are unchanged. No implementation commit, core download, build, emulator run, license-file edit, relicensing, upload or publishing occurred. Recommendations remain unimplemented; this audit stops here.
