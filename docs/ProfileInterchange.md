# Local profile interchange

| Document | Version/identity | Contents |
| --- | --- | --- |
| Discoveries | mrr-discoveries / 1 | Context, region/bank/namespace, typed candidates, review, evidence and history |
| Recording | mrr-observation / 1 | Source identity, anchor, selections, inputs, metadata/digests, optional RAM |
| Draft / profile bundle | Program 1 / existing game+visual 1 | Bounded rules, exact hash, normal assets/replacements |

Public APIs are GameAnalysis.hpp, AnalysisStorage.hpp and DeclarativeDecoder.hpp. Values use a type discriminator and text, preserving exact signed/unsigned 64-bit numbers. Unknown format versions/fields fail rather than silently migrating.

The Interchange tab supports local discoveries and actual Studio documents. External conversion requires explicit domain, external base, region offset/extent and bank-string/native-bank mapping. Namespaces are not equated automatically. ROM/system mismatch preserves source but creates no binding. Imported verification becomes inferred; synthetic fixtures cannot verify real mappings.

Studio 1.0/1.1/1.2 scalar integers/fixed-point, byte order, mask/scale and evidence origins are supported. Structured arrays/pointers/conditions/coordinate transforms remain losslessly in the retained original with unsupported-conversion issues; they are not flattened incorrectly. Round-trip exports that source rather than inventing a Studio document from arbitrary renderer rules. See [actual verification](ModernRetroToolInteroperability.md).

