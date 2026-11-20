# Actual ModernRetro tool interoperability

The local E:/Codex/ModernRetro-RAM-Discovery-Studio source, docs, schema and actual exports were inspected. Its 1.0/1.1/1.2 schema uses domain-qualified hex addresses, typed/fixed storage, bank strings, structures, review and session/capture evidence. This renderer implements an independent bounded reader and lossless round trip; no Studio source is linked or copied.

Its existing DiscoveryExchangeRoundTrip test accepted out/m11-interop/studio-roundtrip.json, produced by this renderer from actual samples/profiles/merged.json. The companion's own .NET 10 schema/model comparison passed one test. The fixture is explicitly Synthetic Trace: this proves file/model preservation, not real-game discovery. Original renderer tests separately cover scalar conversion, mismatch rejection, evidence origins and downgraded verification.

Global dotnet is 8.0.416; the companion's existing .local/dotnet runtime supplied .NET 10. The test ran --no-build --no-restore with results inside this workspace. No external source was edited. This local checkout has no HEAD commit, so none was invented; file digests are recorded in out/m11-interop/source-hashes.json.

To repeat, set MRR_STUDIO_SAMPLE to the actual merged file and run mrr_analysis_tests. Set DISCOVERY_PROFILE_ROUNDTRIP to its output, then invoke the companion's filtered existing test. Missing companion source does not trigger a download.

No local ModernRetro-Profile-Studio/FutureROMProfileCreator project/export was available. No endpoint/API was invented. Structured conversion remains unsupported. Studio's GPLv3 license is distinct from this MIT implementation.

