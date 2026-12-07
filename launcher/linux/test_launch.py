from pathlib import Path
import importlib.util, tempfile, os
spec=importlib.util.spec_from_file_location('precog_linux',Path(__file__).with_name('launch.py'))
module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
with tempfile.TemporaryDirectory(prefix='Precog Linux paths ') as name:
    root=Path(name);(root/'GameData').mkdir()
    for file in ['MinorityReport.exe','MinorityReport.dll']:(root/'GameData'/file).write_bytes(b'fixture')
    steam=root/'Steam library';proton=steam/'steamapps/common/Proton Test/proton'
    proton.parent.mkdir(parents=True);proton.write_text('#!/bin/sh\n');proton.chmod(0o755)
    argv,env=module.command(root,{'PRECOG_STEAM':str(steam),'PRECOG_PROTON':str(proton)})
    assert argv==[str(proton.resolve()),'run',str(root/'GameData/MinorityReport.exe')]
    assert env['STEAM_COMPAT_DATA_PATH']==str(root/'.proton')
    assert not (root/'.proton').exists()
    (root/'GameData/MinorityReport.dll').unlink()
    try:module.command(root,{'PRECOG_STEAM':str(steam),'PRECOG_PROTON':str(proton)})
    except ValueError:pass
    else:raise AssertionError('Missing runtime was accepted')
print('PASS Linux wrapper: relative payload, spaces in paths, prefix placement, missing runtime; no Proton execution.')
