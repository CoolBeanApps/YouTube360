"""Static XML layout inspection. This is not a console screenshot or runtime test."""
from pathlib import Path
import re,textwrap,xml.etree.ElementTree as E
from PIL import Image,ImageDraw,ImageFont
root=Path(__file__).resolve().parents[1];skin=root/'native-source/skins/PM3.HD'
font_specs={f.findtext('name'):(int(f.findtext('size','22')),f.findtext('style','')) for f in E.parse(skin/'Font.xml').getroot().iter('font')}
def render(name,props,focus,out,samples=None,backdrop=False):
 canvas=Image.new('RGBA',(1280,720),'black');item={}
 if backdrop:
  draw=ImageDraw.Draw(canvas)
  for y in range(720):draw.line((0,y,1280,y),fill=(35+int(y/18),100+int(y/10),150+int(y/14)))
  draw.polygon([(0,550),(320,160),(680,620),(1000,240),(1280,570),(1280,720),(0,720)],fill=(38,95,76))
 def value(s):
  text=re.sub(r'\$INFO\[Window\(Home\).Property\(([^)]+)\)\]',lambda m:str(props.get(m[1],'')),s or '')
  return re.sub(r'\$INFO\[ListItem\.([^\]]+)\]',lambda m:str(item.get(m[1],'')),text)
 def visible(s):
  if not s:return True
  for term in s.split(' + '):
   term=term.strip();neg=term.startswith('!');term=term.lstrip('!');ok=True
   mi=re.fullmatch(r'StringCompare\(ListItem.Property\(([^)]+)\),([^)]+)\)',term)
   if mi:
    if (str(item.get('Property('+mi[1]+')',''))==mi[2])==neg:return False
    continue
   m=re.fullmatch(r'StringCompare\(Window\(Home\).Property\(([^)]+)\),([^)]+)\)',term)
   if m:ok=str(props.get(m[1],''))==m[2]
   else:
    m=re.fullmatch(r'IsEmpty\(Window\(Home\).Property\(([^)]+)\)\)',term)
    if m:ok=not props.get(m[1],'')
    else:
     m=re.fullmatch(r'Control.HasFocus\((\d+)\)',term)
     if m:ok=int(m[1])==focus
   if neg:ok=not ok
   if not ok:return False
  return True
 def texture(element,x,y,w,h):
  if element is None:return
  filename=value(element.text);path=skin/'media'/filename
  if not path.is_file():path=Path(filename)
  if not path.is_file():return
  img=Image.open(path).convert('RGBA');border=int(element.get('border','0').split(',')[0])
  if border:
   target=Image.new('RGBA',(w,h));sx=[0,border,img.width-border,img.width];sy=[0,border,img.height-border,img.height];dx=[0,border,w-border,w];dy=[0,border,h-border,h]
   for row in range(3):
    for col in range(3):
     a,b=dx[col+1]-dx[col],dy[row+1]-dy[row]
     if a>0 and b>0:target.alpha_composite(img.crop((sx[col],sy[row],sx[col+1],sy[row+1])).resize((a,b)),(dx[col],dy[row]))
   img=target
  else:img=img.resize((w,h),Image.Resampling.LANCZOS)
  canvas.alpha_composite(img,(x,y))
 def walk(e,ox=0,oy=0):
  nonlocal item
  if e.tag=='control':
   if not visible(e.findtext('visible')):return
   x=ox+int(float(e.findtext('posx','0')));y=oy+int(float(e.findtext('posy','0')));w=int(float(e.findtext('width','0')));h=int(float(e.findtext('height','0')));kind=e.get('type')
   if kind=='image':texture(e.find('texture'),x,y,w,h)
   if kind=='progress':ImageDraw.Draw(canvas).rectangle((x,y,x+w,y+h),fill='#646464');ImageDraw.Draw(canvas).rectangle((x,y,x+int(w*.39),y+h),fill='#ff0033')
   if kind=='button':texture(e.find('texturefocus' if e.get('id')==str(focus) else 'texturenofocus'),x,y,w,h)
   if kind in ('button','label','textbox'):
    text=value(e.findtext('label'));spec=font_specs.get(e.findtext('font'),(22,''));fontpath=skin/'fonts'/('LiberationSans-Bold.ttf' if spec[1]=='bold' else 'LiberationSans-Regular.ttf')
    if not fontpath.is_file():fontpath=skin/'fonts/LiberationSans-Regular.ttf'
    font=ImageFont.truetype(str(fontpath),spec[0]);color=value(e.findtext('focusedcolor') if kind=='button' and e.get('id')==str(focus) else e.findtext('textcolor','fff1f1f1'))
    color='#'+color[-6:] if len(color)==8 else '#f1f1f1';draw=ImageDraw.Draw(canvas)
    lines=textwrap.wrap(text,max(1,int(w/(spec[0]*.49)))) if kind=='textbox' else [text]
    yy=y+(h-spec[0])//2 if kind!='textbox' else y
    for line in lines[:max(1,h//int(spec[0]*1.2))]:
     xx=x+(w-draw.textlength(line,font=font))/2 if e.findtext('align')=='center' else x+w-draw.textlength(line,font=font) if e.findtext('align')=='right' else x+int(e.findtext('textoffsetx','0'))
     draw.text((xx,yy),line,font=font,fill=color);yy+=int(spec[0]*1.2)
   if kind in ('list','panel','fixedlist','wraplist'):
    rows=(samples or {}).get(int(e.get('id','0')),[]);old=item;offset=0;vertical=e.findtext('orientation','vertical')=='vertical'
    for index,row in enumerate(rows):
     layout=e.find('focusedlayout' if index==0 and int(e.get('id','0'))==focus else 'itemlayout')
     if layout is None:continue
     item=row
     if offset>=(h if vertical else w):break
     walk(layout,x if vertical else x+offset,y+offset if vertical else y)
     offset+=int(layout.get('height' if vertical else 'width','0'))
    item=old
   if kind in ('group','grouplist'):
    offset=0
    for child in e.findall('control'):
     if not visible(child.findtext('visible')):continue
     walk(child,x,y+offset)
     if kind=='grouplist':offset+=int(child.findtext('height','0'))+int(e.findtext('itemgap','0'))
  else:
   for child in e:walk(child,ox,oy)
 walk(E.parse(skin/name).getroot());canvas.convert('RGB').save(out)
props={'jf.mode':'search','jf.searchkind':'videos','jf.searchquery':'two words','jf.searching':'1','jf.searchstatus':'Searching YouTube...','jf.selector':'ffffffff','jf.rail':'0'}
props.update({'jf.searchkey'+str(i):key for i,key in enumerate('QWERTYUIOPASDFGHJKLZXCVBNM1234567890')})
render('Home.xml',props,1600,root/'build/ui-preview-search.png')
props.update({'jf.mode':'connect','jf.accountnotice':'Scan with your phone, enter this code, then approve Google sign-in.','jf.authurl':'https://www.google.com/device','jf.authcode':'ABCD-EFGH','jf.authqr':str(root/'build/login-qr-0.bmp'),'jf.authremaining':'Waiting for approval. Code expires in 29:48','jf.authpending':'1','jf.signinlabel':'Waiting for approval'})
render('Home.xml',props,1002,root/'build/ui-preview-account.png')
props.update({'jf.playtitle':'A walk through the mountains','jf.playchannel':'Example channel','jf.playquality':'1080p','jf.position':'2:10 / 8:42','jf.playelapsed':'2:10','jf.playduration':'8:42','jf.paused':'1','jf.hasnext':'0','jf.sponsorstatus':'SponsorBlock: On, 2 segments loaded','jf.likecount':'12.4K','jf.dislikecount':'314','jf.ownrating':'like','jf.actionloading':'0'})
render('JellyfinControls.xml',props,2,root/'build/ui-preview-player.png',backdrop=True)
sample=[{'Label':'A walk through the mountains','Thumb':'yt-thumbnail.png','Property(jf.credits)':'Example channel','Property(jf.plot)':'Static layout sample with a readable title.','Property(jf.type)':'Movie'} for _ in range(4)]
props.update({'jf.mode':'search','jf.searching':'0','jf.searchstatus':''})
render('Home.xml',props,1510,root/'build/ui-preview-results.png',{1510:sample})
props.update({'jf.commentreading':'0','jf.commentsmorelabel':'Load more','jf.commentsnotice':''})
comments=[{'Label':'Example viewer','Property(jf.commentbody)':'A sample comment with enough text to inspect wrapping and spacing in this drawer.','Property(jf.commentmeta)':'1 day ago   7 likes'} for _ in range(4)]
render('YouTubeComments.xml',props,70,root/'build/ui-preview-comments.png',{70:comments},True)
props.update({'jf.mode':'library','jf.librarynotice':'','jf.googleconnected':'true','jf.libraryempty':'0','jf.row0':'1','jf.row1':'1','jf.row2':'1','jf.row3':'1'})
render('Home.xml',props,620,root/'build/ui-preview-library.png',{i:sample for i in range(620,624)})
print('Static XML previews rendered for search, results, QR sign-in, player, comments and library. These use sample data and are not console screenshots.')

props.update({'jf.mode':'home','jf.homeheading':'Music','jf.homecategory':'music','jf.homeerror':'','jf.homeloading':'0','jf.rowtitle2':'Popular music','jf.rowtitle1':'Music videos','jf.rowtitle3':'Live performances','jf.rowtitle4':'New releases'})
render('Home.xml',props,602,root/'build/ui-preview-category.png',{i:sample for i in range(600,605)})

props.update({'jf.mode':'channel','jf.heading':'Example channel','jf.channeldescription':'Channel videos and a subscription button tied to your Google account.','jf.subscribelabel':'Subscribe','jf.subscriptionnotice':'','jf.subscriptionloading':'0','jf.empty':'0'})
render('Home.xml',props,651,root/'build/ui-preview-channel.png',{650:sample})
