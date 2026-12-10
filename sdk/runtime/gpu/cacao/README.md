# FidelityFX CACAO

Source: https://github.com/GPUOpen-Effects/FidelityFX-CACAO
Pinned revision: `0ddca95e6714727a252ead345591ca8f2598f261`.
Upstream files are unmodified. `provenance.json` records the source paths and hashes
of the upstream reference snapshot, including reference implementation files kept
under `analysis/cacao/upstream` during development.

`tools/prepare_cacao_shaders.py` embeds the shaders and renames the HLSL identifier
`pass` to `cacaoPass` because FXC reserves `pass`. No algorithm changes are made.
The runtime adapter in `../cacao.cpp` uses native-resolution High quality,
reconstructed normals, two edge-sensitive blur passes and spatial sampling.
It uses the existing shader compiler/cache and installation-preparation export.
Each submitted execution retains its own descriptors, constants and resources
until its GPU fence completes.

AMD and Intel copyright/license notices are retained in the source files;
see [LICENSE.txt](LICENSE.txt).
