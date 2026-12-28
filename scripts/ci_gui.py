# usage: ci_gui.py CASE : steps with the real mouse and keyboard on Windows
import ctypes,glob,os,shutil,subprocess,sys,time
from ctypes import wintypes as w
from PIL import ImageGrab
u=ctypes.windll.user32; u.SetProcessDPIAware()
class DM(ctypes.Structure): _fields_=[('n',w.WCHAR*32),('a',w.WORD*4),('f',w.DWORD),('b',ctypes.c_byte*16),('c',ctypes.c_short*5),('fn',w.WCHAR*32),('lp',w.WORD),('bpp',w.DWORD),('pw',w.DWORD),('ph',w.DWORD),('r',w.DWORD*10)]
d=DM(); d.a[2]=ctypes.sizeof(DM); d.pw,d.ph,d.f=1600,1000,0x180000
for pw,ph in ((1600,1000),(1680,1050),(1600,1200),(1920,1080)):
    d.pw,d.ph=pw,ph; r=u.ChangeDisplaySettingsW(ctypes.byref(d),0); print('mode',pw,ph,r)
    if r==0: break
os.makedirs('shots',exist_ok=True)
exe=[f for f in glob.glob(os.environ['ProgramFiles']+'\\CherryTree*\\**\\cherrytree-docmodel.exe',recursive=True)][0]
doc=os.path.abspath('doc.ctbx'); shutil.copy('scripts/ci_link.ctbx' if 'doc' in sys.argv[1] else glob.glob('tests/data_*/test_*.ctb')[0],doc)
cd=os.environ['LOCALAPPDATA']+'\\cherrytree-docmodel'; os.makedirs(cd,exist_ok=True)
if 'spell' in sys.argv[1]: open(cd+'\\config.cfg','w',newline='\n').write('[editor]\nenable_spell_check=true\nspaces_instead_tabs=true\nspell_check_lang=en_US\n')
p=subprocess.Popen([exe,doc]); time.sleep(8)
def win():
    res=[]
    @ctypes.WINFUNCTYPE(w.BOOL,w.HWND,w.LPARAM)
    def cb(h,_):
        pid=w.DWORD(); u.GetWindowThreadProcessId(h,ctypes.byref(pid))
        if pid.value==p.pid and u.IsWindowVisible(h):
            t=ctypes.create_unicode_buffer(200); u.GetWindowTextW(h,t,200); res.append((h,t.value))
        return True
    u.EnumWindows(cb,0); return res
print(win()); main=[h for h,t in win() if 'doc.ctbx' in t or 'CherryTree' in t][0]
u.ShowWindow(main,3); u.SetForegroundWindow(main); time.sleep(1.5)
n=[0]
def shot(name): n[0]+=1; ImageGrab.grab().save(f'shots/{n[0]:02d}_{name}.png'); print('shot',n[0],name,[t for h,t in win()],flush=True)
def move(x,y):
    for dx in (-8,-4,0): u.SetCursorPos(x+dx,y); u.mouse_event(1,0,0,0,0); time.sleep(.05)
    time.sleep(.2)
def click(x,y,right=False,k=1):
    move(x,y)
    for i in range(k):
        for e in ((8,16) if right else (2,4)): u.mouse_event(e,0,0,0,0); time.sleep(.05)
    time.sleep(.6)
def key(vk,*mods):
    for m in mods: u.keybd_event(m,0,0,0)
    u.keybd_event(vk,0,0,0); u.keybd_event(vk,0,2,0)
    for m in mods: u.keybd_event(m,0,2,0)
    time.sleep(.05)
def text(s):
    for ch in s:
        v=u.VkKeyScanW(ord(ch)); key(v&255,*([16] if v&256 else []))
    time.sleep(.5)
def hung(name):
    time.sleep(5)
    if p.poll() is not None: print('ENDED',p.poll()); return True
    if not u.IsHungAppWindow(main): print('not hung after',name); return False
    print('HUNG after',name); shot('hung')
    for i in (1,2):
        o=subprocess.run(['C:\\msys64\\ucrt64\\bin\\gdb.exe','-p',str(p.pid),'-batch','-ex','thread 1','-ex','bt 120'],capture_output=True,text=True,errors='replace',timeout=120)
        open(f'shots/bt{i}.txt','w',encoding='utf8').write(o.stdout+o.stderr); print(o.stdout[-9000:])
    return True
exec(open('scripts/ci_gui_steps.py').read())
p.kill()
