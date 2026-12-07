"""Experimental Proton entry point for the self-contained Windows payload."""
from pathlib import Path
import argparse, os, subprocess, sys

def command(root, env):
    root=root.resolve()
    game = root / 'GameData/MinorityReport.exe'
    if not game.is_file() or not (game.parent/'MinorityReport.dll').is_file():
        raise ValueError('Extract the entire portable package before playing.')
    steam = env.get('PRECOG_STEAM') or env.get('STEAM_COMPAT_CLIENT_INSTALL_PATH')
    if not steam:
        steam = next((str(p) for p in [Path.home()/'.steam/root', Path.home()/'.local/share/Steam', Path.home()/'.var/app/com.valvesoftware.Steam/data/Steam'] if (p/'steamapps').is_dir()), None)
    if not steam or not (Path(steam)/'steamapps').is_dir():
        raise ValueError('Steam not found. Set PRECOG_STEAM to your Steam folder.')
    proton = env.get('PRECOG_PROTON')
    if not proton:
        preferred = Path(steam)/'steamapps/common/Proton - Experimental/proton'
        choices = sorted((Path(steam)/'steamapps/common').glob('Proton*/proton'))
        proton = str(preferred) if preferred.is_file() else str(choices[0]) if len(choices)==1 else None
    if not proton or not Path(proton).is_file() or not os.access(proton, os.X_OK):
        raise ValueError('Set PRECOG_PROTON to an executable installed Proton script, or launch through Steam.')
    prefix = root / '.proton'
    if prefix.is_symlink():
        raise ValueError('The local .proton folder must not be a symbolic link.')
    child = dict(env, STEAM_COMPAT_DATA_PATH=str(prefix), STEAM_COMPAT_CLIENT_INSTALL_PATH=str(Path(steam).resolve()))
    child.setdefault('SteamAppId','0'); child.setdefault('SteamGameId','0')
    return [str(Path(proton).resolve()), 'run', str(game)], child

def game_guard():
    for proc in Path('/proc').glob('[0-9]*/cmdline'):
        try:running=b'MinorityReport.exe' in proc.read_bytes()
        except (OSError,PermissionError):continue
        if running:raise ValueError('Close the game before setup, updates or another launch.')

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--dry-run',action='store_true')
    parser.add_argument('--update',action='store_true',help='Check and install a compatible verified incremental release')
    args=parser.parse_args()
    root=Path(__file__).resolve().parents[2]
    try:
        import fcntl
        import update
        lock=root/'GameData/cache/portable.lock';lock.parent.mkdir(parents=True,exist_ok=True)
        with lock.open('a') as gate:
            fcntl.flock(gate,fcntl.LOCK_EX|fcntl.LOCK_NB)
            game_guard()
            if args.update:return update.run(root)
            update.finish(root)
            if args.dry_run:return play(root,args)
            import setup_ui
            return setup_ui.run(root,command,game_guard)
    except (ValueError,OSError,KeyError) as error:
        print('Precog Edition: '+str(error),file=sys.stderr);return 1

def play(root,args):
    try:
        argv, env=command(root,os.environ)
        if args.dry_run:
            print(repr(argv)); return 0
        (root/'.proton').mkdir(mode=0o700,exist_ok=True)
        return subprocess.call(argv,cwd=root/'GameData',env=env)
    except (ValueError,OSError) as error:
        print('Precog Edition: '+str(error),file=sys.stderr);return 1

if __name__=='__main__':
    raise SystemExit(main())
