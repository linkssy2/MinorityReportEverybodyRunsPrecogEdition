"""Execute the actual generated hero builder with the production eligibility hooks.

The native string/row allocation leaves are controlled. Original branch emission,
hook placement, stack movement, row identities, refresh and highlight are real.
"""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class OriginalHeroesTests(unittest.TestCase):
    def test_actual_generated_builder_and_negative_control(self):
        compiler = shutil.which('clang++')
        self.assertIsNotNone(compiler)
        generated = (ROOT / 'generated/game/x86_recomp.44.cpp').read_text()
        start = generated.index('X86_FUNC(__imp__sub_001B6F90) {')
        builder = generated[start:generated.index('\n}\n', start) + 3]
        self.assertEqual(builder.count('MinorityHeroesEligible(ctx, base);'), 10)
        self.assertIn('MinorityHeroesBegin(ctx, base);', builder)
        fixture = (ROOT / 'tests/cheats_test.cpp').read_text()
        fixture = fixture.replace('#include "../src/game/cheats.cpp"', '#include "game/cheats.cpp"')
        first = fixture.index('// Native contract model:')
        last = fixture.index('\nX86Context Context()', first)
        fixture = fixture[:first] + BOUNDARIES + fixture[last:]
        fixture += '\n' + builder.replace('MinorityHeroesEligible(ctx, base);', 'FixtureEligible(ctx, base);')
        with tempfile.TemporaryDirectory(prefix='original-heroes-', dir=ROOT / 'analysis') as temp:
            folder = Path(temp)
            cpp, exe = folder / 'original.cpp', folder / 'original.exe'
            for negative in (False, True):
                body = fixture
                if negative:
                    body = body.replace('MinorityHeroesEligible(ctx, base);\n    if (flip_during_build', '/* deliberately omitted eligibility hook */\n    if (flip_during_build')
                    self.assertNotEqual(body, fixture)
                cpp.write_text(body)
                result = subprocess.run([compiler, '-std=c++20', '-O2', '-DNDEBUG', '-fuse-ld=lld',
                    '-I', str(ROOT / 'sdk/runtime'), '-I', str(ROOT / 'src'), str(cpp), '-o', str(exe)],
                    capture_output=True, text=True, timeout=90)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                result = subprocess.run([str(exe)], capture_output=True, text=True, timeout=20)
                if negative:
                    self.assertEqual(result.returncode, 90, result.stdout + result.stderr)
                    self.assertIn('R(heroes + 0x30) == rows + 44', result.stderr)
                    print('PASS: omitted-hook negative control rejected by actual generated roster.')
                else:
                    self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                    print('PASS: actual generated hero builder and production hooks; all existing guard/toggle/highlight cases.')


BOUNDARIES = r'''
X86_FUNC(__imp__sub_001B6F90);
unsigned eligibility_index = 0, append_count = 0;
void FixtureEligible(X86Context& ctx, uint8_t* base) {
    MinorityHeroesEligible(ctx, base);
    if (flip_during_build && eligibility_index++ == 0) enabled = !enabled;
}
X86_FUNC(sub_001C1050) {
    CHECK(ctx.ecx == root && R(ctx.esp + 4) == 0x1f);
    ctx.eax = heroes; ctx.esp += 8;
}
X86_FUNC(sub_001C11D0) {
    CHECK(ctx.ecx == heroes); append_count = 0; W(heroes + 0x30, rows);
    ctx.esp += 4;
}
X86_FUNC(sub_000B0BE0) {
    // Native one-argument string constructor: keep its value and stdcall stack.
    CHECK(ctx.ecx >= stack - 0x100 && ctx.ecx < stack);
    W(ctx.ecx, R(ctx.esp + 4)); ctx.eax = ctx.ecx;
    ctx.esp += 8;
}
X86_FUNC(sub_001C13C0) {
    CHECK(ctx.ecx == heroes && append_count < 11);
    const auto row = 0xa000 + append_count * 0x40;
    W(rows + append_count * 4, row);
    W(row + 0x14, R(ctx.esp + 16));
    W(row + 0x18, uint8_t(R(ctx.esp + 24)));
    ++append_count; W(heroes + 0x30, rows + append_count * 4);
    ctx.eax = row; ctx.esp += 28;
}
void x86_icall(X86Context& ctx, uint8_t* base, uint32_t target) {
    CHECK(target == 0x1b6f90 && ctx.ecx == ui && ctx.esp == stack - 4);
    CHECK(R(stack - 4) == 0xfffffff0u); ++calls; eligibility_index = 0;
    __imp__sub_001B6F90(ctx, base);
    CHECK(ctx.esp == stack);
    // Amplify callee clobbers: the production refresh still must isolate caller CPU.
    std::memset(&ctx, 0x97, sizeof(ctx)); ctx.esp = stack;
}
'''


if __name__ == '__main__':
    unittest.main()
