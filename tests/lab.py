"""Launch only a separate allowlisted local test instance under .build."""
import pathlib,subprocess,os,time,sys,queue,threading,shutil
ROOT=pathlib.Path(__file__).resolve().parents[1]
lab=ROOT/'.build/lab'
dst=lab/'mods/BedrockLegacy'
assert lab.is_dir() and 'server-ip=127.0.0.1' in (lab/'server.properties').read_text()
if (ROOT/'.out/server/BedrockLegacy.dll').exists():
 dst.mkdir(exist_ok=True)
 for f in [ROOT/'.out/server/BedrockLegacy.dll',ROOT/'server/manifest.json']:shutil.copy2(f,dst/f.name)
 if os.environ.get('LEGACY_LAB')=='1' and not (dst/'config/config.json').exists():
  (dst/'config').mkdir(exist_ok=True)
  (dst/'config/config.json').write_text('{"diagnostics":true}')
out=(ROOT/'.build'/('session-'+sys.argv[1]+'.log')).open('w',encoding='utf8')
p=subprocess.Popen([str(lab/'bedrock_server_mod.exe')],cwd=lab,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,creationflags=subprocess.CREATE_NO_WINDOW | subprocess.BELOW_NORMAL_PRIORITY_CLASS)
ready=threading.Event()
loaded=threading.Event()
def read():
 for raw in p.stdout:
  text=raw.decode('utf8','replace').rstrip()
  print(text,file=out,flush=True)
  if "Successfully found the block at 0,215,10." in text:loaded.set()
  if 'Server started' in text or '服务器已启动' in text:ready.set()
  if any(x in text for x in ['Legacy','ERR','Exception','Server started','FATAL','failed','unresolved','WARN','Unknown command','Syntax error','成功','Found','Test completed']):print(text[:260],flush=True)
 ready.set()
t=threading.Thread(target=read,daemon=True);t.start()
def cmd(s):
 p.stdin.write((s+'\n').encode('utf8'));p.stdin.flush()
try:
 if not ready.wait(100):raise TimeoutError('Isolated BDS did not start in time')
 if p.poll() is None:
  time.sleep(1)
  for x in sys.argv[2:]:
   if x=='@stop':break
   if x=='@wait-area':
    # Earlier rig tests can leave stone rather than air at the marker.
    # Check without clearing any block in the lab.
    for attempt in range(30):
     cmd("testforblock 0 215 10 "+("stone" if attempt%2 else "air"))
     if loaded.wait(.5):break
    else:raise TimeoutError("Lab area is not ready")
    continue
   if x.startswith('@'):time.sleep(float(x[1:]))
   else:cmd(x);time.sleep(.17)
  else:time.sleep(.8)
  cmd('stop')
  p.wait(18)
finally:
 if p.poll() is None:
  try:cmd("stop");p.wait(18)
  except (BrokenPipeError,subprocess.TimeoutExpired):
   if p.poll() is None:p.kill();p.wait()
 t.join(2);out.close()
print('exit',p.returncode)
sys.exit(p.returncode)
