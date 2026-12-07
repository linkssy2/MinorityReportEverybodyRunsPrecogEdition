"""Combine existing original-code fixtures without duplicating shared native helpers."""
from pathlib import Path
import re
import prepare_camera_test
import prepare_shoulder_movement_test

bodies = {}
declarations = set()
constants = []
for filename in ('camera_native_fixture.inc', 'shoulder_movement_native_fixture.inc'):
    source = Path('analysis', filename).read_text()
    declarations.update(re.findall(r'X86_FUNC\(sub_[0-9A-F]{8}\);', source))
    for match in re.finditer(r'X86_FUNC\((sub_[0-9A-F]{8})\) \{.*?\n\}', source, re.S):
        name, body = match[1], match[0]
        assert name not in bodies or bodies[name] == body, name
        bodies[name] = body
    constants += re.findall(r'void Load(?:Native|Movement)Constants\(\) \{.*?\n\}', source, re.S)
assert len(constants) == 2
Path('analysis/shoulder_integration_native_fixture.inc').write_text(
    '// PRIVATE original game code; do not distribute.\n' + '\n'.join(sorted(declarations)) + '\n' +
    '\n'.join(bodies.values()) + '\n' + '\n'.join(constants))
print(f'PASS: combined {len(bodies)} original camera/movement functions; identical shared bodies')
