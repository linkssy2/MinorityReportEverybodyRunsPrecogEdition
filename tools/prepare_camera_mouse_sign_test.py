"""Connect existing pinned native camera and firearm fixtures without duplicate bodies."""
from pathlib import Path
import re
import prepare_camera_test
import prepare_shoulder_aim_test

parts={};constants=[]
for filename,loader in [('camera_native_fixture.inc','LoadCameraConstants'),('shoulder_aim_native_fixture.inc','LoadAimConstants')]:
    source=Path('analysis',filename).read_text()
    for body in re.findall(r'X86_FUNC\(sub_[0-9A-F]+\) \{.*?\n\}',source,re.S):
        name=re.match(r'X86_FUNC\((\w+)\)',body)[1]
        assert name not in parts or parts[name]==body
        parts[name]=body
    constants.append(re.search(r'void LoadNativeConstants\(\) \{.*?\n\}',source,re.S)[0].replace('LoadNativeConstants',loader))
calls=set(re.findall(r'\bsub_[0-9A-F]{8}\b','\n'.join(parts.values())))
out='// PRIVATE original code. Connected WM_INPUT/camera/firearm sign fixture.\n'
out+=''.join(f'X86_FUNC({name});\n' for name in sorted(calls))+'\n'.join(parts.values())+'\n'+'\n'.join(constants)+'\n'
Path('analysis/camera_mouse_sign_native_fixture.inc').write_text(out)
print('PASS connected original camera and firearm bodies:',len(parts))
