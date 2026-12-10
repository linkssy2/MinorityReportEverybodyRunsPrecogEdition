"""Native Tk setup window; no Windows launcher or WPF dependency."""
from pathlib import Path
import json, os, queue, subprocess, threading
import installation

def run(root,command,game_guard):
    try:
        import tkinter as tk
        from tkinter import filedialog,messagebox,ttk
    except ImportError as error:
        raise ValueError('Install the Python 3 Tk package supplied by your Linux distribution, then retry.') from error
    window=tk.Tk();window.title('Minority Report Everybody Runs: Precog Edition')
    window.geometry('820x520');window.minsize(680,440);window.configure(bg='#071e2e')
    style=ttk.Style(window);style.theme_use('clam')
    style.configure('TFrame',background='#071e2e');style.configure('TLabel',background='#071e2e',foreground='#d8efff')
    style.configure('TButton',font=('Sans',14),padding=12,background='#123d63',foreground='#ffff66')
    style.map('TButton',background=[('active','#205d85')],foreground=[('disabled','#718494')])
    frame=ttk.Frame(window,padding=32);frame.pack(fill='both',expand=True)
    ttk.Label(frame,text='MINORITY REPORT',font=('Serif',28)).pack(pady=(8,0))
    ttk.Label(frame,text='EVERYBODY RUNS  ·  PRECOG EDITION',font=('Sans',14)).pack(pady=(0,24))
    ttk.Label(frame,text='Native Linux setup  •  Game and shader compiler run through Proton').pack()
    message=tk.StringVar(value='Choose Install Game to prepare your copy.');events=queue.Queue();cancel=threading.Event()
    busy=False;closing=False;playing=False
    diagnostics=tk.BooleanVar(value=False)
    config=root/'GameData/cache/linux-runtime.json'
    def environment():
        env=dict(os.environ)
        if config.is_file():
            saved=json.loads(config.read_text())
            for key in ('PRECOG_STEAM','PRECOG_PROTON'):
                if key in saved:env[key]=saved[key]
        return env
    def refresh():
        try:argv,_=command(root,environment());installed=installation.ready(root,argv)
        except (OSError,ValueError,KeyError):installed=False
        action.configure(text='PLAY GAME' if installed else 'INSTALL GAME')
    def configure():
        steam=filedialog.askdirectory(parent=window,title='Select your Steam folder (contains steamapps)')
        if not steam:return
        proton=filedialog.askopenfilename(parent=window,title='Select the installed Proton script named proton',initialdir=str(Path(steam)/'steamapps/common'))
        if not proton:return
        try:
            values={'PRECOG_STEAM':steam,'PRECOG_PROTON':proton};command(root,dict(os.environ,**values))
            installation.atomic_json(config,values);refresh();message.set('Runtime selected. Ready to install or play.')
        except (OSError,ValueError) as error:messagebox.showerror('Runtime setup',str(error),parent=window)
    def start():
        nonlocal busy,playing
        try:
            game_guard();argv,env=command(root,environment());selected=None
            playing=installation.ready(root,argv)
            if not playing and installation.source(root) is None:
                path=filedialog.askopenfilename(parent=window,title='Select your Minority Report Xbox ISO',filetypes=[('Xbox disc image','*.iso *.ISO')])
                if not path:return
                selected=Path(path)
        except (OSError,ValueError,KeyError) as error:
            messagebox.showerror('Precog Edition',str(error)+'\nUse Steam / Proton Location if needed.',parent=window);return
        busy=True;cancel.clear();action.configure(state='disabled');runtime.configure(state='disabled')
        record=diagnostics.get();diagnostic_toggle.configure(state='disabled')
        stop.configure(state='disabled' if playing else 'normal');bar.start();message.set('Checking installation…' if playing else 'Starting installation…')
        def work():
            try:
                game_guard()
                if playing:
                    if installation.helper(root,argv,env,'--check-install',events.put,cancel)!=0:
                        (root/'GameData/cache/linux-install-v1.json').unlink(missing_ok=True)
                        raise ValueError('Shader compiler changed or preparation is incomplete. Select Install Game to refresh it.')
                    events.put('Game running. Close the game to return here.')
                    if record:
                        import support
                        code=support.run(root,argv,env)
                    else:code=subprocess.call(argv,cwd=root/'GameData',env=env)
                    if code!=0:raise ValueError('Game exited with an error. See GameData/logs.')
                else:installation.install(root,argv,env,selected,events.put,cancel)
                events.put(('done',None))
            except Exception as error:events.put(('done',str(error)))
        threading.Thread(target=work,daemon=True).start()
    def tick():
        nonlocal busy
        try:
            while True:
                item=events.get_nowait()
                if isinstance(item,tuple):
                    busy=False;bar.stop();action.configure(state='normal');runtime.configure(state='normal');diagnostic_toggle.configure(state='normal');stop.configure(state='disabled');refresh()
                    if item[1]:message.set(item[1])
                    elif playing:message.set('Ready to play.')
                    if closing:window.destroy();return
                else:message.set(item)
        except queue.Empty:pass
        window.after(100,tick)
    def close():
        nonlocal closing
        if busy:
            if playing:messagebox.showinfo('Game running','Close the game before closing the launcher.',parent=window);return
            closing=True;cancel.set();message.set('Canceling installation safely…')
        else:window.destroy()
    action=ttk.Button(frame,text='INSTALL GAME',command=start);action.pack(fill='x',pady=(22,8))
    runtime=ttk.Button(frame,text='STEAM / PROTON LOCATION',command=configure);runtime.pack(fill='x')
    diagnostic_toggle=ttk.Checkbutton(frame,text='Record local launch diagnostics (optional, no upload)',variable=diagnostics);diagnostic_toggle.pack(pady=(12,0))
    bar=ttk.Progressbar(frame,mode='indeterminate');bar.pack(fill='x',pady=14)
    ttk.Label(frame,textvariable=message,wraplength=720).pack(fill='x')
    stop=ttk.Button(frame,text='CANCEL',state='disabled',command=cancel.set);stop.pack(pady=12)
    window.protocol('WM_DELETE_WINDOW',close);refresh();tick();window.mainloop();return 0
