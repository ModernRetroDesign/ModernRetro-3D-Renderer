# Localization

The new primary interface uses stable lower-case keys in project-owned UTF-8
catalogs: `assets/ui/locales/en.json` and `assets/ui/locales/es.json`. CMake embeds
both catalogs, so local runtime startup needs no downloaded language pack or
external font. Catalog/source identities participate in the renderer build hash.
Changing a catalog requires a rebuild; runtime language selection does not.

English is the baseline. Spanish is explicitly `provisional-unreviewed` and is
labelled as a draft in the interface. The current 118-key scope covers the shell,
Settings, setup/help and privacy/export controls. Existing native, project and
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
larger translated labels and scrolling; actual Vulkan/desktop language selection
and persistence still require broader manual qualification.

Human review should assess meaning, terminology, grammar, accents, keyboard
instructions, truncation and consistency in the actual interface. Record the
reviewed catalog SHA-256, reviewer confirmation/date and any unreviewed scope
before changing its review classification. An offer to arrange review is not
evidence that the final catalog has been reviewed.

For the current primary-shell review, the paired 118-entry English/Spanish HTML
is available privately at
`test-results/milestone29/20261224-resume-01/spanish-review-current.html`, alongside
its identity record. The current Spanish catalog SHA-256 is
`2ddf94ea743642cdd69c6da18e543bed697057cbdeb1ede8c7527e7b85a18a36`.
The user reconfirmed on resumption that review has not been completed. The older
phase-2 table and its `c412355d...` identity remain historical and cannot qualify
the changed catalog. Completion, reviewer identifier/date, actual-screen scope
and any corrections must be recorded before promoting the catalog's metadata.
Later string changes need renewed review and a rebuild.
