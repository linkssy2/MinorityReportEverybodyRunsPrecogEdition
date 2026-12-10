"""Opt-in bounded local launch report; never uploads or enables engine tracing."""
import datetime, hashlib, platform, subprocess, threading, uuid

def run(root,argv,env):
    folder=root/'GameData/logs';folder.mkdir(parents=True,exist_ok=True)
    path=folder/('support-'+uuid.uuid4().hex+'.txt')
    with path.open('x',encoding='utf-8') as log:
        log.write('Precog launch report UTC '+datetime.datetime.now(datetime.timezone.utc).isoformat()+'\n')
        log.write(platform.platform()+'\n')
        for name in ('MinorityReport.exe','MinorityReport.dll'):
            log.write(name+' SHA256 '+hashlib.sha256((root/'GameData'/name).read_bytes()).hexdigest()+'\n')
        log.write('Startup output and exit status; not frame timing or VRAM. No automatic upload.\n');log.flush()
        with subprocess.Popen(argv,cwd=root/'GameData',env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT) as child:
            errors=[]
            def drain():
                remaining=1024*1024
                while True:
                    data=child.stdout.read(4096)
                    if not data:break
                    if remaining and not errors:
                        try:
                            log.write(data[:remaining].decode('utf-8',errors='replace'));log.flush();remaining=max(0,remaining-len(data))
                        except OSError as error:errors.append(error)  # Keep draining so a full disk cannot stall the game.
            thread=threading.Thread(target=drain);thread.start()
            code=child.wait();thread.join();child.stdout.close()
            if errors:raise OSError('Game exited; diagnostic report could not be completed: '+str(errors[0]))
            log.write('\nExit '+str(code)+'\n');return code
