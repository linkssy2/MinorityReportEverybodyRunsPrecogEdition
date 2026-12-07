"""Verify selectable heroes' retail reload resources and native action rows."""
import ast,gzip,hashlib,json,struct
from pathlib import Path
root=Path(__file__).resolve().parents[1]
namespace=dict(gzip=gzip,hashlib=hashlib,struct=struct)
tree=ast.parse((root/'tools/prepare_unarmed_locomotion.py').read_text())
exec(compile(ast.Module(body=[n for n in tree.body if isinstance(n,ast.FunctionDef) and n.name in ('u','package')],type_ignores=[]),'pack reader','exec'),namespace)
parser=(root/'tools/prepare_shoulder_animation_test.py').read_text()
parser=parser[parser.index('def locomotion'):parser.index("output=['// PRIVATE")]
exec(parser.replace('if gid==0:', 'if gid==11:'),namespace)
roster=('precrime','nara','nikki','moseley','clown','super','gijohn','convict','robot','zombie','lizard')
reference=namespace['package']((root/'assets/hero/precrime.gz').read_bytes())
clips=('JB_ARMED_CHARGED_FIRE_DIRECT_CHARGE_PCRIFLE','JB_ARMED_QUICK_STRAFE_B_RELOAD',
       'JB_ARMED_CRH_CHARGED_FIRE_DIRECT_CHARGE_PCRIFLE','JB_ARMED_CRH_STRAFE_CHARGED_FIRE_DIRECT_CHARGE_PCRIFLE',
       'JB_armed_reload_shotgun')
report=[]
for hero in roster:
    path=root/'assets/hero'/f'{hero}.gz'
    assets=namespace['package'](path.read_bytes())
    names,columns,rows,data,pas_sha=namespace['locomotion'](path)
    selected=[]
    for primary,secondary,values,flags in rows:
        properties={columns[col][0]:data[col][2][index] for col,index in values}
        if properties.get(0x40)==5:selected.append(names[primary].upper())
    matching=[name for name in clips if name+'.anml' in assets and assets[name+'.anml']==reference[name+'.anml']]
    supported=len(matching)==5 and all(name.upper() in selected for name in clips)
    assert supported==(hero!='nara'),(hero,matching,selected)
    report.append(dict(hero=hero,archive_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),pas_sha256=pas_sha,
                       matching_reload_clips=matching,native_reload_rows=selected,supported=supported))
(root/'analysis/reload-character-coverage.json').write_text(json.dumps(report,indent=2)+'\n')
print('PASS10 selectable heroes have all5 exact retail clips and native reload action rows; Nara lacks these resources/rows.')
