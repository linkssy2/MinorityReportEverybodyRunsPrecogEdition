"""Pinned upstream integrity and reproducible runtime HLSL embedding."""
from pathlib import Path
import hashlib
import importlib.util
import json
import unittest

ROOT = Path(__file__).resolve().parents[1]


class CacaoSourcesTests(unittest.TestCase):
    def test_upstream_files_and_embedding(self):
        vendor = ROOT / 'sdk/runtime/gpu/cacao'
        provenance = json.loads((vendor / 'provenance.json').read_text())
        for name in ('inc/ffx_cacao.h', 'src/ffx_cacao.cpp', 'src/ffx_cacao.hlsl',
                     'src/ffx_cacao_bindings.hlsl', 'src/ffx_cacao_defines.h'):
            self.assertEqual(hashlib.sha256((vendor / Path(name).name).read_bytes()).hexdigest(),
                             provenance['files']['ffx-cacao/' + name])
        self.assertEqual(hashlib.sha256((vendor / 'LICENSE.txt').read_bytes()).hexdigest(),
                         provenance['files']['license.txt'])
        spec = importlib.util.spec_from_file_location('embed_cacao', ROOT / 'tools/prepare_cacao_shaders.py')
        module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(module)
        self.assertEqual((vendor / 'shader.inl').read_text(encoding='utf-8'), module.embedded_source())
