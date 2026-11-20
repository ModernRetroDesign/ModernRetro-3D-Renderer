# Profile library

## Reconstruction authoring (version 0.12.0)

Visual profiles may include optional reconstruction metadata and a relative environment-rule pack. Accepted instance mappings use existing assets/rules; native-feet anchors and available fallback clips are optional sprite properties. Old profiles remain valid. Six bounded versioned authoring schemas live in schemas; strict runtime parsers additionally enforce source context, paths and semantic limits. Examples are in ../examples/reconstruction. Optional developer schema QA runs with `python tools/validate_reconstruction_examples.py` from the repository root (existing Python jsonschema environment required, no runtime dependency).
