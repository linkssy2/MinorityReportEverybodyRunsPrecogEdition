"""Embed pinned upstream CACAO HLSL for runtime and installation shader preparation."""
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]


def embedded_source():
    vendor = ROOT / 'sdk/runtime/gpu/cacao'
    source = (vendor / 'ffx_cacao.hlsl').read_text(encoding='utf-8')
    for name in ('ffx_cacao_defines.h', 'ffx_cacao_bindings.hlsl'):
        source = source.replace('#include "' + name + '"',
                                (vendor / name).read_text(encoding='cp1252'))
    # FXC reserves the effect-language word `pass`. Rename identifiers only;
    # keep upstream files byte-identical for provenance and future comparisons.
    source = re.sub(r'\bpass\b', 'cacaoPass', source)
    return 'R"CACAO(\n' + source + '\n)CACAO"\n'


if __name__ == '__main__':
    (ROOT / 'sdk/runtime/gpu/cacao/shader.inl').write_text(embedded_source(), encoding='utf-8')
