from pathlib import Path
import re,xml.etree.ElementTree as E
from PIL import Image
root=Path(__file__).resolve().parents[1];skin=root/'native-source/skins/PM3.HD'
fonts={e.findtext('name') for e in E.parse(skin/'Font.xml').getroot().iter('font')}
for name in ['Home.xml','JellyfinLoading.xml','JellyfinControls.xml','YouTubeComments.xml','JellyfinDebug.xml','VideoFullScreen.xml','DialogOK.xml','DialogSelect.xml','DialogKeyboard.xml','JellyfinOptions.xml']:
 w=E.parse(skin/name).getroot();ids=[e.attrib['id'] for e in w.iter('control') if 'id' in e.attrib]
 assert len(ids)==len(set(ids)),name+' duplicate control IDs'
 for tag in ['onleft','onright','onup','ondown']:
  for e in w.iter(tag):
   if e.text and e.text.isdigit():assert e.text in ids,(name,tag,e.text)
 for e in w.iter('font'):assert e.text in fonts,(name,e.text)
 for tag in ['texture','texturefocus','texturenofocus','texturebg','lefttexture','midtexture','righttexture','overlaytexture']:
  for e in w.iter(tag):
   if e.text and e.text.startswith('yt-'):
    path=skin/'media'/e.text;assert path.is_file(),(name,e.text)
    if e.get('border'):
     values=[float(x) for x in e.get('border').split(',')]
     if len(values)==1:values*=4
     left,top,right,bottom=values
     with Image.open(path) as im:assert left+right<=im.width and top+bottom<=im.height,(name,e.text,'border exceeds source image')
 for c in w.iter('control'):
  if c.get('type')!='button':continue
  for tag in ['texturefocus','texturenofocus']:
   e=c.find(tag)
   if e is not None and e.get('border'):
    values=[float(x) for x in e.get('border').split(',')]
    if len(values)==1:values*=4
    left,top,right,bottom=values
    assert left+right<=float(c.findtext('width')) and top+bottom<=float(c.findtext('height')),(name,c.get('id'),'border changes control dimensions')
 print(name+': '+str(len(ids))+' unique controls; all navigation targets, font roles and TV textures resolve.')
w=E.parse(skin/'Home.xml').getroot();controls={int(e.attrib['id']):e for e in w.iter('control') if 'id' in e.attrib}
rows=['QWERTYUIOP','ASDFGHJKL','ZXCVBNM','1234567890'];i=0
for row,keys in enumerate(rows):
 for col,key in enumerate(keys):
  c=controls[1600+i];assert c.findtext('label')=='$INFO[Window(Home).Property(jf.searchkey'+str(i)+')]'
  assert c.findtext('width')==c.findtext('height')=='44'
  assert c.find('texturefocus').get('border') is None and c.findtext('texturefocus')=='yt-circle-white.png'
  for axis,expected in [('posx',144+(10-len(keys))*49/2+col*49),('posy',224+row*57)]:assert float(c.findtext(axis))==expected
  i+=1
assert 1640 not in controls and 1641 not in controls
for id in [1642,1680,1681,620,621,622,623,650,1414,1001,1002,1003,1004,1101,1102,1103,106]:assert id in controls
player=E.parse(skin/'JellyfinControls.xml').getroot();assert {8,9,10}<={int(c.get('id')) for c in player.iter('control') if c.get('id')}
loading=E.parse(skin/'JellyfinLoading.xml').getroot();assert not list(loading.iter('label'))
source=(root/'native-source/xbmc360/ButtonTranslator.cpp').read_text();known=set(re.findall(r'\{\s*"([a-z]+)"\s*,\s*ACTION_',source))
for e in E.parse(root/'native-source/system/keymap.xml').getroot().iter():
 if len(e) or not e.text:continue
 action=e.text.strip().lower()
 assert action in known or action.startswith('xbmc.'),('unknown controller action',e.text)
print('QWERTY keyboard, literal numeric keys, footer-only shortcuts, spinner-only loader and player action controls validate.')
for p in (skin/'media').glob('yt-*.png'):
 with Image.open(p) as image:assert image.mode=='RGBA';image.verify()
with Image.open(root/'native-source/media/splash.png') as image:assert image.size==(500,209)
print('TV textures and logo-only splash PNGs are valid.')
