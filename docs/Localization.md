# Localization

The new primary interface uses stable lower-case keys in project-owned UTF-8
catalogs: `assets/ui/locales/en.json` and `assets/ui/locales/es.json`. CMake embeds
both catalogs, so local runtime startup needs no downloaded language pack or
external font. Catalog/source identities participate in the renderer build hash.
Changing a catalog requires a rebuild; runtime language selection does not.

English is the baseline. Spanish is explicitly `provisional-unreviewed` and is
labelled as a draft in the interface. The current 131-key scope covers the shell, Play/Remaster/Scene Editor navigation,
direct opening/recent-file actions, Settings, setup/help and privacy/export controls. Existing native, project and
specialist authoring panels are not completely translated. No professional or
human-reviewed Spanish qualification is claimed.

Parsing rejects malformed UTF-8, duplicate/unknown catalog fields and duplicate
keys, unsafe key syntax, excessive size/depth/node counts, and malformed or
mismatched named placeholders. A missing translation uses its English baseline
and records the missing key in a bounded set. Unknown baseline keys and invalid
languages fail explicitly. English/Spanish one/other plural selection is covered
by tests. This is not a universal CLDR/RTL/IME implementation.

The single built-in font atlas contains every glyph used by both bundled primary
catalogs without fallback substitution. That verifies this Latin-1 resource set,
not arbitrary Unicode, right-to-left text or every script. Layout tests cover
larger translated labels and scrolling. Actual 16-case Vulkan checks cover
edit/restart behavior, and the corrected production desktop Apply/restart displays
Spanish accents with 1.24x/high-contrast-dark saved. These scoped checks do not
qualify arbitrary Unicode, all translated layouts or human linguistic quality.

The user has deferred human Spanish review indefinitely and removed it from
Milestone29 requirements and release blockers. Spanish remains provisional;
this is a scope decision, not translation approval. Technical catalog, fallback,
Unicode and rendering checks remain required.

Any future voluntary human review should assess meaning, terminology, grammar, accents, keyboard
instructions, truncation and consistency in the actual interface. Record the
reviewed catalog SHA-256, reviewer confirmation/date and any unreviewed scope
before changing its review classification. An offer to arrange review is not
evidence that the final catalog has been reviewed.

For the current primary-shell review, use the paired 131-entry English/Spanish HTML:
`test-results/milestone29/20261225-portable-followup-01/spanish-review-131-encoding-fixed.html`.
Current Spanish catalog SHA-256:
`b835278fc6b4aaab989d87efa8682ead60a3eaa200f12e25ed003d1e86c9850e`.
No completed review, reviewer identifier or review date has been received;
none is required to close Milestone29 under the revised scope. Earlier 118-entry tables and the first 131-entry
table remain historical; they cannot qualify this encoding-corrected identity.
Later string changes require technical validation and a rebuild; human review
remains deferred unless the user reinstates it.

The December25 production inspection exposed 47 doubly encoded resource values.
43 restore exact earlier text and four newer direct-opening labels regain intended
accents. Word choices, keys, placeholders and provisional status are unchanged.
The JSON now spells non-ASCII characters with standard Unicode escapes. It remains
UTF-8 JSON and decodes to the intended Unicode; it is not an ASCII-only UI.
Five exact bundled-string regressions fail before the correction and pass after it.
Two corrupted owned UTF-8 test literals were restored too. Matching keys and font
glyph availability alone had not established correct text: both can pass for
mojibake. Keep semantic Unicode checks and actual rendered inspection alongside
catalog/schema validation. See [the measured evidence](Milestone29Verification.md).
