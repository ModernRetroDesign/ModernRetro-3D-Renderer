# License compliance findings and action plan

November 20, 2026. These are recommendations only; none was implemented. Status and severity apply to the stated artifact/use. No evidence of an actual published noncompliant release was established. [Inventory/legal texts](EMULATOR_LICENSE_AUDIT.md) · [third-party details](THIRD_PARTY_COMPLIANCE.md) · [architecture](EMULATOR_INTEGRATION_ARCHITECTURE.md).

## Priority overview

| Finding | Status / severity | Action classification | Trigger / priority |
| --- | --- | --- | --- |
| F01 — incomplete application notice bundle | **ACTION REQUIRED / High** | Required for compliance when distributing affected binaries | Before publishing a runtime/test bundle |
| F02 — private authoring data copied into staging | **POTENTIAL RISK / High** | Recommended risk reduction; required by existing project privacy scope before publication | Before using staging as a release artifact |
| F03 — SDK/tool redistribution boundary | **ACTION REQUIRED if SDK redistributed / High** | Required for compliance on distribution of covered tool binaries | Before sharing SDK/tool bundles, not merely using them privately |
| F04 — actual release contents/history unavailable | **UNVERIFIED / Medium** | Recommended risk reduction | Identify the exact intended release and distribution channel |
| F05 — validation nightly provenance incomplete | **UNVERIFIED / Medium** | Recommended risk reduction; notice duties become required if redistributed | Developer-tool inventory / future tool bundling |
| F06 — future copyleft/platform/content decisions | **POTENTIAL RISK / Medium** | Recommended risk reduction; applicable license duties required if adopted | Before a separately authorized new distribution/integration |
| F07 — source-derived overlays and notices | **COMPLIANT for inspected notices / Low residual risk** | Recommended risk reduction; preserve actual license obligations | Every future approved instrumentation change |
| F08 — original/user asset provenance | **COMPLIANT for inspected source boundary; user rights UNVERIFIED / Medium** | Recommended risk reduction; obtain required rights before content redistribution | Any future community/package/release content addition |

## F01 — Complete notices are missing from application staging

**Observed fact.** `out/build/verified/Release` contains only four top-level notice files, covering ares, ymfm, native N64 and SameBoy. It lacks a general bundle for JSON, application volk, ImGui, its embedded ProggyClean/stb code and selected SDL subcomponents. It also lacks the project's root `LICENSE`. The static dependencies are selected by `cmake/Dependencies.cmake`; the existing `mrr_demo_assets` target in `CMakeLists.txt` does not copy these notices. Root `THIRD_PARTY_LICENSES.md` links upstream material but is neither copied nor a full-text replacement.

**Applicable terms / interpretation.** MIT requires its copyright/permission notice with copies or substantial portions; BSD binary conditions require reproduced notices/disclaimer. Pinned sources and selected object graph establish a specific release-preparation gap. The defect does not depend on SDL's optional Zlib acknowledgment. Inclusion of selected-library complete notices is the practical action even where linker elimination could exclude individual objects. [Detailed license rows](THIRD_PARTY_COMPLIANCE.md).

**Recommended correction.** For a future authorized packaging change, assemble exact versioned upstream texts and distinct embedded component/font notices, include project LICENSE and applicable Apache/NOTICE material, then verify the final artifact rather than only repository links. Include doctest notices if distributing test executables and compiler/tool notices if actually bundling those tools. Do not silently replace upstream notices with the project MIT license.

Confidence: **high** for staging/source facts; **high** for identified MIT/BSD notice requirements. Legal review: not needed to start ordinary notice preservation; recommended if the intended distribution omits notices based on a narrow substantiality/linker interpretation. Severity is high for release readiness, not a declaration that a private build infringed rights.

## F02 — Developer profile directories leak into runtime staging

**Observed fact.** `CMakeLists.txt` copies the entire source `profiles` directory. Source contains 25 generated draft roots; the current Release staging already contains 16 under `profiles/generated`. `profiles/analysis` and quarantine were absent at inspection, but the rule does not exclude them. `.gitignore` excludes those private source paths from Git, not from `copy_directory_if_different`.

**Concern / interpretation.** Draft presence does not prove copyrighted game bytes or BIOS are embedded. It proves that Git exclusion is not a release safeguard and could expose private mappings, provenance, paths, recordings or future restricted assets. Existing AGENTS.md explicitly keeps private/commercial data outside automatic publication. Copyright, privacy or contractual issues depend on actual payload/rights; no publication was observed.

**Recommended correction.** Separately authorize an explicit release allowlist for known public profiles/assets, exclude private/generated/analysis/quarantine/test captures, and inspect final archive contents. Never ship the entire developer build tree by default. Preserve existing local evidence; do not delete it as a compliance shortcut.

Action class: recommended risk reduction and project-policy release requirement, not a claim of a presently proven third-party license breach. Confidence: **high** for copy behavior/counts; **medium** for potential legal impact. Legal review: only if publishing extracted/user content or relying on jurisdiction-specific rights.

## F03 — SDK tools have obligations distinct from the runtime

**Observed fact.** `tools/build_ares.ps1` places WLA-DX executables alongside the native SDK and copies ares/ymfm/N64 notices. The current SDK's top-level notice set lacks WLA-DX/GPL correspondence material. `cmake/Ares.cmake` copies only the native DLL/notices/homebrew into app output, so the SDK tool bundle is not the app runtime. cc65, RGBDS, GNU Make/Bash and cppp are also build tools, with their own terms and distribution paths.

**Applicable terms.** WLA-DX source explicitly grants GPL-2.0-or-later; distributing its binaries invokes GPL notice and complete corresponding-source delivery/offer requirements under the applicable version. cppp is GPLv2+; Make/Bash/Git also have GPL/component duties if their binaries are redistributed. Running a GPL assembler/preprocessor does not by itself place unrelated original homebrew or the renderer under GPL. Copied generated material/runtimes are a separate question.

**Recommended correction.** Either retain tool bundles as private prerequisites or prepare a separately compliant SDK distribution: applicable licenses, exact source, local patches/build scripts and a valid source-delivery mechanism. Do not assume an upstream homepage or unmodified-binary label automatically satisfies the chosen GPL distribution method. Preserve cc65/RGBDS/LLVM/Zig component notices as applicable. No SDK upload or repair was performed here.

Confidence: **high** for current scripts, binaries and WLA-DX grant; **medium** for whether any third-party SDK recipient exists (unverified). Legal review: recommended for a proposed multi-tool binary SDK/source-offer design. Action is conditional on redistribution, not private compilation.

## F04 — No final public release artifact was established

**Observed fact.** The repository and local build outputs were inspectable; published releases, installers, recipient materials, source offers and historical recipients were not verified. Local source archives exclude dependencies/private output, while runtime staging contains DLLs/tests/drafts. These are different boundaries.

**Recommended correction.** Identify a specific source/runtime/SDK release, exact hashes, included files and recipients/channels. Assess notices and any source obligations at that boundary. If a previously shipped artifact is later found incomplete, prepare appropriate corrected recipient materials with qualified advice rather than assuming this audit proves either infringement or full compliance.

Status **UNVERIFIED**; confidence **high** that the present audit does not establish complete release history. Severity medium. Action class recommended risk reduction. Legal review recommended for historical remediation or disputed distribution facts.

## F05 — Validation layer binary cannot be mapped to the cached source archive

**Observed fact.** Installed validation manifest reports API **1.4.368**, implementation **1**, and its DLL SHA-256 is `4d0703ede6e12aadf26483c69f7110ff699725ac94c4e491cd5ec727ae6eb51f`. Existing documentation calls it a November 17 nightly. The separately cached `Validation.tar.gz` has root `Vulkan-ValidationLayers-vulkan-sdk-1.4.321.0`; it must not be assumed to be that nightly's corresponding source. No exact nightly source commit/build manifest was established. The layer is a local optional test prerequisite, not copied to runtime staging.

**Recommended correction.** Record official binary release identifier, archive digest and applicable license/component notices before redistributing a developer tool bundle. Exact source/build correspondence is recommended for reproducibility; Apache licensing does not generally require publishing source merely to distribute an unmodified binary. This is not a GPL-source violation finding. Do not change/download a layer or claim a new validation run as part of this audit.

Status **UNVERIFIED** for exact provenance, not identified absence of an upstream license. Confidence high. Severity medium. Legal review normally unnecessary for inventory; review if repackaging vendor/developer tooling under uncertain terms.

## F06 — Future copyleft and platform/content questions require an exact distribution design

**Observed fact.** Current active cores are permissive, with no identified GPL/MPL runtime core selected. mGBA/PS1 candidates and independent MesenCE/Studio appear in research/docs, not current targets. Some candidate COPYING files supply GPL text without settling every source file's version choice or third-party content. Windows/VC runtime and installed drivers are vendor prerequisites, not audited bundled redistributables.

**Interpretation.** A GPL core is not disqualified because renderer-owned source is MIT or releases are free. A conveyed combined work may require GPL-compatible licensing and complete corresponding source. Exact GPL version matters, including possible GPLv2-only versus Apache-2.0 combinations and license alternatives. MPL applies covered-file duties rather than a blanket whole-project requirement. DLL/plugin/process boundaries do not automatically decide derivative-work status. Firmware/game/asset rights and anticircumvention questions depend on content, distribution, purpose and jurisdiction.

**Recommended correction.** If a new integration or redistribution is separately authorized, pin the complete source graph; establish per-file grants/exceptions and compatible combined terms; plan source/notices/install information where required; assess actual communications and vendor/content rights. Consider qualified counsel for borderline combined-work, GPL version compatibility, firmware and jurisdiction questions. Do not auto-relicense, reject all GPL options, or assume current DuckStation's NC/ND terms authorize a modified FOSS core.

Confidence high for current target absence and general need for exact terms; medium for prospective legal outcomes. Severity medium; action class risk reduction until a triggering distribution exists, then applicable obligations are required. No architecture or milestone decision changed.

## F07 — Preserve source provenance of existing observation builds

**Observed fact.** ares native compilation includes generated overlays, resource fragments and selected source. Extracted upstream files can be pristine while the DLL is modified. Staged ares/ymfm/SameBoy notice texts match their pinned originals; `LICENSE.N64` was reproduced in memory from ten source notice blocks plus Apache full terms. Existing source/overlay policy records the integration.

**Recommended correction.** Continue naming the modified build accurately, preserve original notices on redistributed source and source-derived overlays, keep exact build/patch provenance, and mark actual modifications to Apache files if such files are changed. ISC does not itself require a public-source release or the Apache-style changed-file notice. Do not invent an unmet license duty merely because an observer exists. Changes remain subject to independent project authority/on-off verification.

Status **COMPLIANT for inspected notice obligations**, residual provenance/packaging review recommended. Severity low; confidence high for the verified comparisons. Legal review normally unnecessary for preserving established permissive notices, unless attribution/title is disputed.

## F08 — Asset/firmware rights are separate from emulator source rights

**Observed fact.** Nonignored source contains project-authored fixtures/procedural assets, original reset/bootstrap source, SameBoy open boot replacement provenance and metadata-only commercial references. Original fixtures are built from source; user firmware/game captures are private. Community package declarations are author assertions rather than a copyright adjudication.

**Recommended correction.** Continue excluding commercial ROM/BIOS/audio/models/textures/captures and private paths from automatic releases. Retain actual original/open-content provenance and per-asset conditions. Independently review rights for new contributed content and extracted observations before distribution. Do not infer rights from emulator openness, owning a game, or a package checkbox alone.

Status **COMPLIANT for inspected source boundary**, user-content redistribution rights **UNVERIFIED**. Severity medium potential impact; confidence high for source/build separation, limited for user titles/rights. Action class recommended risk reduction plus required permission/license compliance when redistributing content. Legal review recommended for ambiguous extracted or commercial material.

## Optional technical improvements, not compliance mandates

Future separately authorized work could expose bounded SameBoy LCD callbacks, richer ares source/scanline/command provenance, versioned observation schemas and a reproducible release notice manifest. Prefer existing public APIs and immutable snapshots. These are optional technical improvements, not permission to repair emulator hardware, change the roadmap or develop replacement cores. [Feasibility](GRAPHICS_INSTRUMENTATION_FEASIBILITY.md) explains expected value and limits.

No recommended fix was implemented, no release was blocked/rolled back in an external service, and no commit was created by this audit. The team can choose a concrete remediation scope in a subsequent instruction.
