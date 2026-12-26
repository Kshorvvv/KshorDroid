"""Local launcher. It only attaches to an emulator that it has started itself."""
import os, pathlib, subprocess as sp, time, sys, signal, fcntl
from pathlib import Path
os.umask(0o077)
home=Path.home()
sdk=home/'Library/Android/sdk'
adb=str(sdk/'platform-tools/adb')
avd='medium_tablet_storage_test'
app='com.jiongji.andriod.card'
assets=Path(__file__).resolve().parent
root=home/'Library/Application Support/Android Study'
root.mkdir(mode=0o700,parents=True,exist_ok=True)
lock=(root/'running.lock').open('a+')
try: fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
except BlockingIOError: sys.exit(0)
log=(root/'launch.log').open('w',buffering=1)
def note(*s):print(time.strftime('%H:%M:%S'),*s,file=log)
def ctl(*cmd,timeout=6):
 try:
  return sp.check_output([adb,*cmd],text=True,stderr=sp.DEVNULL,timeout=timeout).strip()
 except (sp.SubprocessError,OSError):return ''
def run():
 import threading,queue
 os.environ.update(ADB=adb,ANDROID_HOME=str(sdk),ANDROID_AVD_HOME=str(home/'.android/avd'),
     QEMU_AUDIO_DAC_FIXED_FREQ='48000',QEMU_COREAUDIO_BUFFER_COUNT='8',
     SCRCPY_SERVER_PATH=str(assets/'scrcpy-server'))
 os.environ.pop('ANDROID_SERIAL',None)
 def devices():
  return [line.split()[0] for line in ctl('devices').splitlines() if line.startswith('emulator-')]
 old=set(devices())
 if any(ctl('-s',s,'emu','avd','name').splitlines()[:1]==[avd] for s in old):return
 if any(('qemu-system-aarch64' in line and '@'+avd in line.split()) for line in sp.getoutput('/bin/ps -ax -o command=').splitlines()):return
 cmd=[str(sdk/'emulator/emulator'),'@'+avd,'-no-window','-no-snapshot','-no-boot-anim','-memory','3072','-cores','3','-camera-back','none','-camera-front','none','-gpu','host','-feature','-YUV420888toNV21']
 emu=sp.Popen(cmd,stdin=sp.DEVNULL,stdout=sp.PIPE,stderr=sp.STDOUT,text=True,errors='replace')
 note('Emulator process',emu.pid)
 def emulog():
  errors=0
  for line in emu.stdout:
   if 'invalid color buffer' in line:
    errors+=1
    if errors<=2 or errors%200==0:note('Host invalid color buffer count',errors)
   elif 'Boot completed in' in line or line.startswith('FATAL'):note(line.strip()[:160])
  note('Total host invalid color buffer count',errors)
 threading.Thread(target=emulog,daemon=True).start()
 display=None
 s=None
 paused=False
 quitting=False
 def onquit(*args):
  nonlocal quitting
  quitting=True
 signal.signal(signal.SIGTERM,onquit)
 signal.signal(signal.SIGINT,onquit)
 def match(serial):
  return emu.poll() is None and serial and ctl('-s',serial,'emu','avd','name',timeout=4).splitlines()[:1]==[avd]
 def power(pause):
  nonlocal paused
  if match(s):
   r=ctl('-s',s,'emu','avd',('pause' if pause else 'resume'))
   if 'OK' in r:paused=pause
   note('Pause' if pause else 'Resume',r[:45])
 def set_direction(d,reason):
  if d not in ('0','1') or not match(s):return
  started=time.monotonic()
  response=ctl('-s',s,'shell','wm user-rotation lock '+d+' && wm user-rotation',timeout=3)
  note('Direction',reason,d,response[:24],round((time.monotonic()-started)*1000),'ms')
  return response=='lock '+d
 def read_client(p,q):
  for line in p.stdout:
   line=line.strip()
   if line.startswith('INFO: Study ') or line.startswith(('INFO: Texture:', 'INFO: Renderer:', 'ERROR:', 'WARN:')):note(line[:180])
   if line in ('INFO: Study window minimized','INFO: Study window restored','INFO: Study display ready','INFO: Study request lock 0','INFO: Study request lock 1'):q.put(line)
 def stop_client():
  if display and display.poll() is None:
   display.terminate()
   try: display.wait(timeout=5)
   except sp.TimeoutExpired:display.kill();display.wait()
 try:
  end=time.monotonic()+160
  while not quitting and time.monotonic()<end and emu.poll() is None:
   time.sleep(.8)
   if not s:
    s=next((t for t in devices() if t not in old and match(t)),None)
   if s and ctl('-s',s,'shell','getprop','sys.boot_completed')=='1' and match(s):break
  else:
   note('No matching booted device');return
  note('Matched',s,avd)
  # Persist across a cold boot. Emulator sensors may enable auto-rotation
  # after sys.boot_completed. A turn always specifies a target, never a toggle.
  pref=root/'direction'
  desired='1'
  if pref.is_file():
   try:
    saved=pref.read_text().strip()
    if saved in ('0','1'):desired=saved
   except OSError:pass
  # In this tablet image, boot_complete precedes a second sensor
  # reset by ~2s. Let it settle before creating a visible window.
  time.sleep(3.2)
  if quitting or not match(s):return
  set_direction(desired,'boot')
  time.sleep(.45)
  if ctl('-s',s,'shell','wm','user-rotation',timeout=3)!='lock '+desired:
   set_direction(desired,'pre-window')
   time.sleep(.35)
  check_at=time.monotonic()+7
  confirm_at=None
  opts=['--serial='+s,'--video-codec=h264','--hwdec=disabled','--render-driver=metal','--max-size=1792','--max-fps=24','--video-bit-rate=12M','--window-width=1024','--window-title=安卓平板 · 百词斩','--no-clipboard-autosync','--no-mouse-hover','--audio-source=output','--require-audio','--audio-codec=raw','--audio-buffer=110','--audio-output-buffer=20']
  launched=False
  for attempt in range(3):
   if quitting or not match(s):break
   q=queue.Queue()
   display=sp.Popen([str(assets/'study-display'),*opts],stdin=sp.DEVNULL,stdout=sp.PIPE,stderr=sp.STDOUT,text=True,errors='replace')
   note('Study window process',display.pid)
   thread=threading.Thread(target=read_client,args=(display,q),daemon=True)
   thread.start()
   ready=False
   deadline=time.monotonic()+32
   while not quitting and display.poll() is None and emu.poll() is None:
    if not ready and time.monotonic()>deadline:
     note('No display, retrying');stop_client();break
    try:line=q.get(timeout=.6)
    except queue.Empty:line=''
    if line.startswith('INFO: Study request lock ') and not paused:
     desired=line[-1]
     set_direction(desired,'button')
     confirm_at=time.monotonic()+1.1
    if line.endswith('minimized'):power(True)
    if line.endswith('restored') and paused:power(False)
    if line.endswith('ready'):
     ready=True
     if not launched and match(s):
      time.sleep(.9)
      focused=ctl('-s',s,'shell','dumpsys activity activities | grep topResumedActivity')
      if ('nexuslauncher' in focused or 'com.android.launcher' in focused) and ctl('-s',s,'shell','pm','path',app).startswith('package:'):
       ctl('-s',s,'shell','am','start','-a','android.intent.action.MAIN','-c','android.intent.category.LAUNCHER','-n',app+'/com.baicizhan.main.activity.LoadingPageActivity')
       note('Requested Baicizhan.')
      launched=True
      check_at=time.monotonic()+2.8
    if ready and not paused and ((check_at and time.monotonic()>=check_at) or (confirm_at and time.monotonic()>=confirm_at)):
     if check_at and time.monotonic()>=check_at:check_at=None
     button_check=confirm_at and time.monotonic()>=confirm_at
     if button_check:confirm_at=None
     mode=ctl('-s',s,'shell','wm','user-rotation',timeout=3)
     if mode!='lock '+desired:
      set_direction(desired,'confirm')
      time.sleep(.18)
      mode=ctl('-s',s,'shell','wm','user-rotation',timeout=3)
     if mode=='lock '+desired:
      note('Direction confirmed',mode)
      if button_check:
       try:pref.write_text(desired)
       except OSError:note('Could not save preferred orientation')
     else:note('Unconfirmed direction',desired,mode[:12])
   if paused:power(False)
   stop_client();thread.join(timeout=2)
   note('Display ended',display.returncode)
   if quitting or display.returncode==0 or emu.poll() is not None:break
   time.sleep(1.5)
 finally:
  if paused:power(False)
  stop_client()
  if match(s):
   ctl('-s',s,'shell','input keyevent KEYCODE_HOME; sleep 0.7; sync',timeout=8)
   if match(s):ctl('-s',s,'emu','kill')
  try: emu.wait(timeout=35 if s else 5)
  except sp.TimeoutExpired:
   emu.terminate()
   try:emu.wait(timeout=25)
   except sp.TimeoutExpired:note('Emulator has not exited')
  note('Closed',emu.poll())
if __name__=='__main__':run()
