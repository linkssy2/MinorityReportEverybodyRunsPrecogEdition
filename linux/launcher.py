"""Standalone Precog Edition launcher. RecompLauncher calls prepare and play directly."""
import json, os, queue, signal, subprocess, sys, threading, urllib.request
from pathlib import Path

def launch(kit,data,default,select_location):
    os.environ['TCL_LIBRARY']=str(kit/'tcltk/tcl8.6')
    os.environ['TK_LIBRARY']=str(kit/'tcltk/tk8.6')
    import tkinter as tk
    from tkinter import filedialog, messagebox
    ui=tk.Tk()
    ui.title('Minority Report Everybody Runs: Precog Edition')
    scale=min(1.,(ui.winfo_screenheight()-90)/690,(ui.winfo_screenwidth()-20)/1000)
    def px(n): return round(n*scale)
    def font(n,face='DejaVu Sans',weight='bold'): return (face,-px(n),weight)
    ui.resizable(False,False)
    blue='#0a2b52'; cyan='#8cdafa'; gold='#fcf985'
    canvas=tk.Canvas(ui,width=px(1000),height=px(690),highlightthickness=0,bg='#081b2a')
    canvas.pack()
    def label(x,y,text,size,color='white',face='DejaVu Sans',anchor='center'):
        canvas.create_text(px(x),px(y),text=text,font=font(size,face),fill=color,anchor=anchor)
    def box(x,y,w,h,fill,stroke):
        canvas.create_rectangle(px(x),px(y),px(x+w),px(y+h),fill=fill,outline=stroke,width=2)
    rings=[]
    for r in (284,317,330,405):
        for angle in range(0,360,45):
            arc=canvas.create_arc(px(760-r),px(320-r),px(760+r),px(320+r),start=angle,extent=34,
                                  style='arc',outline='#19425a',width=px(6 if r==317 else 2))
            rings.append((arc,angle,1 if r<325 else -1))
    def animate(t=0):
        for arc,start,direction in rings: canvas.itemconfigure(arc,start=start+direction*t)
        ui.after(66,animate,(t+.24)%360)
    animate()
    label(24,20,'•   D E P A R T M E N T   O F   P R E C R I M E',10,cyan,anchor='w')
    box(23,42,404,604,'#071827','#6797af')
    cover=tk.PhotoImage(file=str(kit/'cover.png')).zoom(3).subsample(round(8/scale))
    canvas.create_image(px(225),px(344),image=cover)
    icon=tk.PhotoImage(file=str(kit.parent/'precog.png'))
    ui.iconphoto(True,icon.subsample(max(1,icon.width()//64)))
    label(709,80,'MINORITY REPORT',35,'#e5f1ff','DejaVu Serif')
    label(709,116,'E V E R Y B O D Y   R U N S',14,'#c7deef','DejaVu Serif')
    label(709,148,'P R E C O G   E D I T I O N',16,cyan)
    box(451,181,520,465,'#04152a','#6d99af')
    box(459,189,504,449,blue,cyan)
    label(476,212,'[  PRECOG INTERFACE  ]',11,cyan,anchor='w')
    label(942,212,'●  LINUX',11,cyan,anchor='e')
    label(24,668,'PRECRIME DIVISION  /  WASHINGTON, D.C.',10,cyan,anchor='w')
    label(966,668,'PRECOG EDITION',10,cyan,anchor='e')
    panel=tk.Frame(ui,bg=blue)
    canvas.create_window(px(479),px(231),window=panel,width=px(464),height=px(329),anchor='nw')
    status=canvas.create_text(px(478),px(602),text='',fill='white',width=px(462),anchor='w',font=font(13,weight='normal'))
    box(478,570,462,2,'#315c80','#315c80')
    bar=canvas.create_rectangle(px(478),px(569),px(478),px(573),fill=cyan,outline='')
    def say(text,fraction=0):
        canvas.itemconfigure(status,text=text[:160])
        canvas.coords(bar,px(478),px(569),px(478+462*fraction),px(573))
    diagnostics=tk.BooleanVar()
    events=queue.Queue()
    child=None
    stopping=False
    closing=False
    checking=False
    def ready():
        receipt=data/'native-version'
        return (data/'assets/game.iso').is_file() and os.access(data/'MinorityReport',os.X_OK) and receipt.is_file() and receipt.read_bytes()==(kit/'version').read_bytes()
    def page(title):
        for c in panel.winfo_children(): c.destroy()
        tk.Label(panel,text=title,fg='white',bg=blue,font=font(24),anchor='w',padx=px(12)).pack(fill='x',pady=px(8))
    def button(text,command):
        b=tk.Button(panel,text=text,command=command,anchor='w',padx=px(15),fg='white',bg='#0c325b',
                    font=font(18),activebackground='#205278',activeforeground=gold,bd=0,highlightthickness=1,
                    highlightbackground='#214666',highlightcolor=cyan,cursor='hand2',takefocus=True)
        b.pack(fill='x',ipady=px(9))
        b.bind('<Enter>',lambda e:b.focus_set())
        b.bind('<FocusIn>',lambda e:b.configure(fg=gold,bg='#154973'))
        b.bind('<FocusOut>',lambda e:b.configure(fg='white',bg='#0c325b'))
        b.bind('<Return>',lambda e:b.invoke())
        return b
    def folder(path):
        if unavailable(): return location()
        try:
            path.mkdir(exist_ok=True,parents=True)
            env=os.environ.copy()
            env.pop('LD_LIBRARY_PATH',None)
            subprocess.Popen(['xdg-open',str(path)],env=env)
        except OSError as e: say(str(e))
    def check():
        nonlocal checking
        if checking: return
        checking=True
        say('Checking for a native Linux release…')
        def worker():
            try:
                repo=json.loads((kit.parent/'recomplauncher.json').read_text())['repo']
                with urllib.request.urlopen('https://api.github.com/repos/'+repo+'/releases/latest',timeout=10) as response:
                    release=json.load(response)
                found=any(a['name']=='Precog-Edition-Linux-x86_64.AppImage' for a in release['assets'])
                events.put(('release',release['tag_name'] if found else ''))
            except Exception as e: events.put(('error',str(e)))
        threading.Thread(target=worker,daemon=True).start()
    def unavailable():
        return data!=default/'GameData' and not data.is_dir()
    def location():
        page('INSTALL LOCATION')
        tk.Label(panel,text=str(data),wraplength=px(425),fg=cyan,bg=blue,
                 font=font(14,weight='normal'),anchor='w',justify='left').pack(fill='x',padx=px(12),pady=px(5))
        if not unavailable():
            button('PLAY GAME' if ready() else 'INSTALL HERE',lambda:start('play' if ready() else 'prepare')).focus_set()
        button('CHOOSE FOLDER',browse)
        button('USE DEFAULT FOLDER',lambda:choose(default))
        button('BACK',menu)
        say('Storage unavailable. Mount the drive or choose a folder.' if unavailable() else
            'Choose a folder for GameData. Existing files stay where they are.')
    def browse():
        path=filedialog.askdirectory(title='Choose a folder for GameData',mustexist=True)
        if path:
            root=Path(path)
            choose(root.parent if root.name=='GameData' else root)
    def choose(root):
        nonlocal data
        try: data=select_location(default,root)
        except (ValueError,OSError,RuntimeError) as e:
            say(str(e))
            return
        location()
    def menu(message=''):
        page('MAIN MENU')
        installed=ready()
        button('PLAY GAME' if installed else 'INSTALL GAME',lambda:start('play') if installed else location()).focus_set()
        button('OPTIONS',options)
        button('CHECK FOR UPDATES',check)
        button('SAVE FILES',lambda:folder(data/'hdd'))
        button('GAME FOLDER',lambda:folder(data))
        say(message or ('Storage unavailable. Mount the drive or choose an install location.' if unavailable() else
            'Ready to play. Your saves and settings are preserved.' if installed else 'Install the game from your original Xbox ISO.'))
    def options():
        page('OPTIONS')
        button('INSTALL LOCATION',location)
        button('INSTALL HD TEXTURES',lambda:start('install-hd')).focus_set()
        tk.Checkbutton(panel,text='Record diagnostics for next play',variable=diagnostics,bg=blue,fg=gold,
                       activebackground=blue,activeforeground=gold,selectcolor=blue,font=font(16)).pack(anchor='w',pady=px(20))
        button('BACK',menu)
        say('Select the HD ZIP or part .001. Keep all three parts together.')
    def cancel():
        nonlocal stopping
        if child and not stopping and child.poll() is None:
            stopping=True
            say('Cancelling installation…')
            try: os.killpg(child.pid,signal.SIGINT)
            except ProcessLookupError: pass
    def start(mode):
        nonlocal child,stopping
        if child: return
        if unavailable(): return location()
        args=[sys.executable,'-I','-B',kit/'prepare.py',mode]
        env=os.environ.copy()
        if mode=='prepare' and not (data/'assets/game.iso').is_file():
            iso=filedialog.askopenfilename(title='Choose your Xbox ISO',filetypes=[('Xbox ISO','*.iso *.ISO')])
            if not iso:return
            args.append(iso)
        if mode=='install-hd':
            path=filedialog.askopenfilename(title='Choose HD textures',filetypes=[('HD pack','*.zip *.001')])
            if not path:return
            args.append(path)
        if mode=='play' and diagnostics.get(): env['PRECOG_DIAGNOSTICS']='1'
        try:
            child=subprocess.Popen(args,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,
                                   start_new_session=True,text=True,errors='replace')
        except OSError as e:
            say(str(e));return
        stopping=False
        page('STARTING GAME' if mode=='play' else 'INSTALLATION')
        say('Starting…')
        if mode=='play':
            diagnostics.set(False)
            ui.withdraw()
        else: button('CANCEL INSTALLATION',cancel)
        def monitor(proc):
            last=''
            for line in proc.stdout:
                if line.strip(): last=line.strip()
                if mode!='play' and last.startswith(('progress ','Verifying ','Installing HD','Copying disc')):
                    events.put(('progress',last))
            events.put(('done',(mode,proc.wait(),last)))
        threading.Thread(target=monitor,args=(child,),daemon=True).start()
    def drain():
        nonlocal child,checking
        while not events.empty():
            event,arg=events.get()
            if event=='progress' and not stopping:
                if arg.startswith('progress '):
                    _,v,t=arg.split(' ',2);say(t,float(v))
                else: say(arg)
            elif event=='done':
                child=None
                if closing: ui.destroy();return
                mode,code,last=arg
                if mode=='play' and not code: ui.destroy();return
                ui.deiconify()
                menu('Installation cancelled.' if stopping else last if code else 'HD pack installed. Enable it in Graphics.' if mode=='install-hd' else 'Installation complete. Ready to play.')
            elif event in ('release','error'):
                checking=False
                if child:continue
                if event=='error': say('Update check failed. '+arg)
                elif not arg: say('The latest release has no native Linux AppImage.')
                elif messagebox.askyesno('Linux release',f'Latest native release is {arg}. Open the download page?'):
                    repo=json.loads((kit.parent/'recomplauncher.json').read_text())['repo']
                    subprocess.Popen(['xdg-open','https://github.com/'+repo+'/releases/latest'],env={k:v for k,v in os.environ.items() if k!='LD_LIBRARY_PATH'})
                say('Latest native release '+arg if event=='release' and arg else canvas.itemcget(status,'text'))
        ui.after(80,drain)
    def close():
        nonlocal closing
        if child:
            closing=True;cancel()
        else: ui.destroy()
    ui.protocol('WM_DELETE_WINDOW',close)
    menu()
    drain()
    ui.mainloop()
