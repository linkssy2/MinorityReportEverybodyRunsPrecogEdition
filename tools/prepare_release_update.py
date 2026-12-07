"""Create a local verified release ledger or changed-files-only update ZIP. Never publishes."""
from pathlib import Path
import argparse, hashlib, importlib.util, json, zipfile

ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('release_protocol',ROOT/'launcher/linux/update.py')
protocol=importlib.util.module_from_spec(spec);spec.loader.exec_module(protocol)

def write(path,value):
    with path.open('x',encoding='utf-8') as stream:json.dump(value,stream,indent=2);stream.write('\n')

def ledger(root,version,receipt):
    protocol.version(version)
    proof=protocol.read_json(receipt)
    if proof.get('build_passed') is not True or proof.get('windows_startup_passed') is not True:raise ValueError('Build and Windows startup verification required')
    for name in ['build_log','startup_log']:
        record=proof[name];path=Path(record['path'])
        if not path.is_file() or protocol.digest(path)!=record['sha256']:raise ValueError('Missing or changed verification evidence: '+name)
    for name,key in [('MinorityReport.exe','verified_exe_sha256'),('MinorityReport.dll','verified_dll_sha256')]:
        if protocol.digest(root/'GameData'/name)!=proof[key]:raise ValueError('Verification is stale for '+name)
    files=[]
    for path in sorted(root.rglob('*')):
        name=path.relative_to(root).as_posix()
        if not protocol.owned(name) or name==protocol.MANIFEST or not path.is_file():continue
        protocol.safe(root,name)
        files.append(dict(path=name,bytes=path.stat().st_size,sha256=protocol.digest(path)))
    result=dict(format=1,product='MinorityReportPrecogEdition',version=version,game_xbe_sha1='3ebd5be4c69767b9c3e690d0483faca4d5efa36f',build_passed=True,windows_startup_passed=True,verified_exe_sha256=proof['verified_exe_sha256'],verified_dll_sha256=proof['verified_dll_sha256'],verification_scope=proof['scope'],verification_receipt_sha256=protocol.digest(receipt),files=files)
    target=root/protocol.MANIFEST;write(target,result)
    try:protocol.manifest(target)
    except BaseException:target.unlink();raise
    return result

def delta(root,previous,output):
    old=protocol.manifest(previous);new=protocol.manifest(root/protocol.MANIFEST)
    if protocol.version(new['version'])<=protocol.version(old['version']):raise ValueError('Target must be a newer release')
    prior={f['path']:f for f in old['files']}
    # Verify every target file, including unchanged ones, before producing a delta.
    for f in new['files']:
        path=protocol.safe(root,f['path'])
        if path.stat().st_size!=f['bytes'] or protocol.digest(path)!=f['sha256']:raise ValueError('Release contents changed: '+f['path'])
    changed=[f for f in new['files'] if prior.get(f['path'],{}).get('sha256')!=f['sha256']]
    output.mkdir(parents=True,exist_ok=True)
    name='Precog-Update-'+old['version']+'-to-'+new['version']+'.zip';archive=output/name
    with zipfile.ZipFile(archive,'x',zipfile.ZIP_DEFLATED,compresslevel=6) as zip:
        for f in changed:zip.write(root/f['path'],f['path'])
        zip.write(root/protocol.MANIFEST,protocol.MANIFEST)
    with zipfile.ZipFile(archive) as zip:
        if zip.testzip() is not None:raise ValueError('Delta CRC failed')
        for f in changed:
            if hashlib.sha256(zip.read(f['path'])).hexdigest()!=f['sha256']:raise ValueError('Delta byte verification failed')
    offer=dict(from_version=old['version'],version=new['version'],archive=name,sha256=protocol.digest(archive),bytes=archive.stat().st_size,manifest_sha256=protocol.digest(root/protocol.MANIFEST))
    protocol.validate_offer(offer,old['version'])
    write(output/('precog-update-from-'+old['version']+'.json'),offer)
    print('Verified delta:',len(changed),'changed files;',offer['bytes'],'bytes. Nothing uploaded.')
    return offer

def main():
    parser=argparse.ArgumentParser(description=__doc__);sub=parser.add_subparsers(dest='mode',required=True)
    baseline=sub.add_parser('manifest');baseline.add_argument('folder',type=Path);baseline.add_argument('--version',required=True);baseline.add_argument('--receipt',type=Path,required=True)
    change=sub.add_parser('delta');change.add_argument('folder',type=Path);change.add_argument('--previous',type=Path,required=True);change.add_argument('--output',type=Path,required=True)
    args=parser.parse_args()
    if args.mode=='manifest':ledger(args.folder.resolve(),args.version,args.receipt.resolve());print('Verified release manifest written. Nothing uploaded.')
    else:delta(args.folder.resolve(),args.previous.resolve(),args.output.resolve())

if __name__=='__main__':main()
