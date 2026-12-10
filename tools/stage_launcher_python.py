"""Stage the pinned embedded Python from an extracted Precog runtime package."""
from pathlib import Path
import argparse,hashlib,json,shutil
root=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('python_folder',type=Path);args=parser.parse_args()
records=json.loads((root/'launcher/python-files.json').read_text())
for name,expected in records.items():
    if Path(name).name!=name:raise ValueError('Invalid runtime filename')
    if hashlib.sha256((args.python_folder/name).read_bytes()).hexdigest()!=expected:raise ValueError('Unexpected Python runtime: '+name)
destination=root/'launcher/python';destination.mkdir(exist_ok=True)
for name in records:shutil.copy2(args.python_folder/name,destination/name)
print('Pinned embedded Python staged with its license.')
