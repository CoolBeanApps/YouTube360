from pathlib import Path
import argparse,zipfile,shutil,json,hashlib,os,contextlib,tempfile,xml.etree.ElementTree as E
parser=argparse.ArgumentParser();parser.add_argument('--base-runtime',type=Path,required=True);args=parser.parse_args()
root=Path(__file__).resolve().parents[1];out=root/'dist';out.mkdir(exist_ok=True)
@contextlib.contextmanager
def archive(path):
 fd,name=tempfile.mkstemp(prefix='archive-',suffix='.zip',dir=out);os.close(fd);temporary=Path(name)
 try:
  with zipfile.ZipFile(temporary,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as z:yield z
  with temporary.open('rb') as f:os.fsync(f.fileno())
  with zipfile.ZipFile(temporary) as z:assert z.testzip() is None
  temporary.replace(path)
 finally:
  if temporary.exists():temporary.unlink()
stage=root/'stage'
if stage.exists():shutil.rmtree(stage)
app=stage/'USB/YouTube360';app.mkdir(parents=True,exist_ok=True)
base=args.base_runtime
skip={'default.xex','README.md','README.txt','INSTALL.txt','JELLYFIN360-CHANGES.txt','SHA256SUMS','build.json','build-evidence.json','NOTICE.txt'}
with zipfile.ZipFile(base) as z:
 prefixes=[n[:-len('default.xex')] for n in z.namelist() if n.endswith('/USB/YouTube360/default.xex')]
 if len(prefixes)!=1:raise ValueError('Use the prior YouTube360 experimental runtime ZIP for base assets')
 prefix=prefixes[0]
 for name in z.namelist():
  if not name.startswith(prefix) or name.endswith('/'):continue
  rel=Path(name[len(prefix):])
  if '..' in rel.parts:raise ValueError('Unsafe archive path')
  if any(part.startswith('.') for part in rel.parts):continue
  if len(rel.parts)==1 and (rel.name in skip or rel.name.lower().startswith('jellyfin360')):continue
  if len(rel.parts)==1 and rel.name.startswith('youtube360-') and rel.suffix in ('.json','.log'):continue
  if rel.parts[0]=='skins' and len(rel.parts)>1 and rel.parts[1]!='PM3.HD':continue
  if rel.parts[0]=='language' and len(rel.parts)>1 and rel.parts[1] not in ('English','English (US)'):continue
  p=app/rel;p.parent.mkdir(parents=True,exist_ok=True);p.write_bytes(z.read(name))
shutil.copytree(root/'native-source/skins/PM3.HD',app/'skins/PM3.HD',dirs_exist_ok=True,ignore=shutil.ignore_patterns('.*'))
shutil.copy2(root/'native-source/media/splash.png',app/'media/splash.png')
shutil.copy2(root/'native-source/system/keymap.xml',app/'system/keymap.xml')
shutil.copytree(root/'native-source/system/youtube360',app/'system/youtube360',dirs_exist_ok=True)
if (root/'native-source/settings.xml').is_file():shutil.copy2(root/'native-source/settings.xml',app/'settings.xml')
shutil.copy2(root/'build/default.xex',app/'default.xex')
shutil.copy2(root/'youtube360-cacert.pem',app/'youtube360-cacert.pem')
shutil.copy2(root/'assets/QR-LICENSE.txt',app/'LICENSE-QRCode.txt')
shutil.copy2(root/'assets/GoogleVideo-LICENSE.txt',app/'LICENSE-GoogleVideo.txt')
shutil.copy2(root/'GOOGLE-SETUP.txt',app/'GOOGLE-SETUP.txt');shutil.copy2(root/'README.txt',app/'README.txt');shutil.copy2(root/'README.txt',stage/'README.txt')
shutil.copy2(root/'build/build.json',app/'build.json')
report=json.loads((app/'build.json').read_text())
assert report['title_id']=='0x59543336'
assert (app/'default.xex').read_bytes()[:4]==b'XEX2'
assert hashlib.sha256((app/'default.xex').read_bytes()).hexdigest()==report['xex_sha256']
for name,sha in report['client_source_sha256'].items():assert hashlib.sha256((root/'native-source'/name).read_bytes()).hexdigest()==sha,name
for name,sha in report['runtime_files_sha256'].items():assert hashlib.sha256((app/name).read_bytes()).hexdigest()==sha,name
for p in (root/'src').glob('*'):
 assert p.read_bytes()==(root/'native-source/xbmc360/youtube360'/p.name).read_bytes(),p.name
fonts={e.findtext('name') for e in E.parse(app/'skins/PM3.HD/Font.xml').getroot().iter('font')}
skin=E.parse(app/'skins/PM3.HD/Home.xml').getroot();assert {e.text for e in skin.iter('font')}<=fonts
for name in ('youtube360-account.json','youtube360-google.json','youtube360-history.json','youtube360-player.json','jellyfin360.xml'):
 assert not (app/name).exists(),name
hashes=[]
for p in sorted(app.rglob('*')):
 if p.is_file():hashes.append(hashlib.sha256(p.read_bytes()).hexdigest()+'  '+str(p.relative_to(app)).replace('\\','/'))
(app/'SHA256SUMS').write_text('\n'.join(hashes)+'\n')
runtime=out/'YouTube360-v0.7.0-Experimental.zip'
with archive(runtime) as z:
 for p in sorted(stage.rglob('*')):
  if p.is_file():z.write(p,'YouTube360-v0.7.0/'+str(p.relative_to(stage)))
source=out/'YouTube360-v0.7.0-Source.zip'
with archive(source) as z:
 for directory in ('native-source','src','vendor','scripts','tests','toolchain','assets'):
  for p in sorted((root/directory).rglob('*')):
   if not p.is_file() or '__pycache__' in p.parts or p.suffix in ('.pyc','.o','.obj') or any(part.startswith('.') for part in p.relative_to(root).parts):continue
   z.write(p,'YouTube360-Source/'+str(p.relative_to(root)))
 for name in ('README.txt','BUILD.txt','live-results.txt','client-test-results.txt','tls-test-results.txt','ui-check-results.txt','paired-test-results.txt','qr-test-results.txt','original-app-notes.txt','final-build.log','feature-test-results.txt','upgrade-test-results.txt','async-test-results.txt','player-script-results.txt','validation-notes.txt','sabr-test-results.txt','sabr-native-results.txt','tfdt-test-results.txt','account-test-results.txt','auth-ui-test-results.txt','GOOGLE-SETUP.txt'):
  z.write(root/name,'YouTube360-Source/'+name)
 z.write(root/'build/build.json','YouTube360-Source/build-evidence.json')
 z.write(root/'youtube360-cacert.pem','YouTube360-Source/youtube360-cacert.pem')
for p in (runtime,source):
 with zipfile.ZipFile(p) as z:assert z.testzip() is None
 print(p.name,p.stat().st_size,hashlib.sha256(p.read_bytes()).hexdigest(),flush=True)
