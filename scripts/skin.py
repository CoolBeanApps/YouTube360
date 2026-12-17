"""Native TV layouts. Coordinates use the console's 1280 x 720 GUI canvas."""
from pathlib import Path
import re
import xml.etree.ElementTree as E
root=Path(__file__).resolve().parents[1]
layout_source=(root/'src/TVPlayerLayout.h').read_text()
def player_metric(name):return int(re.search(r'\b'+name+r'=(\d+)',layout_source).group(1))
timeline_left=player_metric('TimelineLeft');timeline_width=player_metric('TimelineWidth');timeline_top=player_metric('TimelineTop')
def node(p,t,v=None,**a):
 e=E.SubElement(p,t,{k:str(x) for k,x in a.items()})
 if v is not None:e.text=str(v)
 return e
def ctl(p,t,x,y,w,h,id=None,visible=None):
 a={'type':t}
 if id is not None:a['id']=str(id)
 c=E.SubElement(p,'control',a)
 for k,v in [('posx',x),('posy',y),('width',w),('height',h)]:node(c,k,v)
 if visible:node(c,'visible',visible)
 return c
def img(p,x,y,w,h,texture,visible=None,border=None,color=None):
 c=ctl(p,'image',x,y,w,h,visible=visible);a={}
 if border:a['border']=str(border)
 if color:a['colordiffuse']=color
 node(c,'texture',texture,**a);return c
def lab(p,x,y,w,h,text,font='fontDetail',color='fff1f1f1',visible=None):
 c=ctl(p,'label',x,y,w,h,visible=visible)
 for k,v in [('label',text),('font',font),('textcolor',color),('aligny','center')]:node(c,k,v)
 return c
def box(p,x,y,w,h,text,font='fontDetail',color='ffaaaaaa'):
 c=ctl(p,'textbox',x,y,w,h);node(c,'label',text);node(c,'font',font);node(c,'textcolor',color);return c
def btn(p,id,x,y,w,h,text,left=104,right=104,up=104,down=104,visible=None,center=False,circle=False):
 c=ctl(p,'button',x,y,w,h,id,visible)
 for k,v in [('label',text),('font','fontNav'),('textcolor','fff1f1f1'),('focusedcolor','ff0f0f0f'),('textoffsetx',0 if center else 22),('aligny','center'),('onleft',left),('onright',right),('onup',up),('ondown',down)]:node(c,k,v)
 if center:node(c,'align','center')
 node(c,'texturefocus','yt-circle-white.png' if circle else 'yt-pill-white.png',**({} if circle else {'border':20}),colordiffuse='$INFO[Window(Home).Property(jf.selector)]')
 node(c,'texturenofocus','yt-circle-grey.png' if circle else 'yt-pill-grey.png',**({} if circle else {'border':20}))
 return c
def mode(p,name):return ctl(p,'group',0,0,1280,720,visible=f'StringCompare(Window(Home).Property(jf.mode),{name})')
def cards(p,id,x,y,w,h,up,down,vertical=False,search=False):
 c=ctl(p,'panel' if vertical else 'fixedlist',x,y,w,h,id)
 for k,v in [('orientation','vertical' if vertical else 'horizontal'),('onleft',102 if search else 101),('onright',id),('onup',up),('ondown',down),('scrolltime',180),('preloaditems',1)]:node(c,k,v)
 if not vertical:node(c,'focusposition',0)
 cw,ch=(338,250) if search else (354,260)
 for focused in (False,True):
  layout=node(c,'focusedlayout' if focused else 'itemlayout',width=cw,height=ch)
  tw=cw-22;th=round(tw*9/16)
  if focused:img(layout,0,0,tw+10,th+10,'yt-card-focus.png',border=12,color='$INFO[Window(Home).Property(jf.selector)]')
  img(layout,5,5,tw,th,'yt-thumbnail.png')
  a=img(layout,5,5,tw,th,'$INFO[ListItem.Thumb]');node(a,'aspectratio','scale')
  title=lab(layout,5,th+15,tw,30,'$INFO[ListItem.Label]','fontNav')
  if focused:node(title,'scroll',f'Control.HasFocus({id})');node(title,'scrollspeed',32)
  lab(layout,5,th+45,tw,24,'$INFO[ListItem.Property(jf.credits)]','fontSmall','ffaaaaaa')
 return c
def save(window,name):
 E.indent(window,space='  ');E.ElementTree(window).write(root/'native-source/skins/PM3.HD'/name,encoding='utf-8',xml_declaration=True)

window=E.Element('window',{'id':'0'});node(window,'defaultcontrol',101,always='true');node(window,'allowoverlay','no');node(node(window,'coordinates'),'system',1);controls=node(window,'controls')
img(controls,0,0,1280,720,'yt-background.png')
img(controls,1070,24,164,69,'yt-logo.png')

c=mode(controls,'home')
lab(c,140,35,750,48,'$INFO[Window(Home).Property(jf.homeheading)]','fontHomeTitle')
topics=['All','Music','Gaming','News','Live'];widths=[78,108,124,102,92];x=144
for i,title in enumerate(topics):
 id=1700+i;btn(c,id,x,104,widths[i],44,title,101 if not i else id-1,id+1 if i<4 else id,id,602,center=True);img(c,x+10,150,widths[i]-20,3,'yt-red.png','StringCompare(Window(Home).Property(jf.homecategory),'+title.lower()+')');x+=widths[i]+14
g=ctl(c,'grouplist',140,174,1100,524,500,visible='IsEmpty(Window(Home).Property(jf.homeerror))');node(g,'orientation','vertical');node(g,'itemgap',24);node(g,'onleft',101);node(g,'scrolltime',180)
rows=[(602,'Recommended'),(601,'Continue watching'),(603,'Watch history'),(604,'More to watch'),(600,'Your library')]
for i,(id,title) in enumerate(rows):
 r=ctl(g,'group',0,0,1090,300,visible=f'StringCompare(Window(Home).Property(jf.row{id-600}),1)')
 lab(r,5,0,1040,34,'$INFO[Window(Home).Property(jf.rowtitle'+str(id-600)+')]','fontShelfTitle');cards(r,id,0,44,1090,260,1700 if not i else rows[i-1][0],rows[i+1][0] if i<4 else id)
error=ctl(c,'group',0,0,1280,720,visible='!IsEmpty(Window(Home).Property(jf.homeerror))')
lab(error,154,258,1000,58,"Can't connect to YouTube",'fontHomeTitle')
box(error,154,330,970,82,'$INFO[Window(Home).Property(jf.homeerror)]')
btn(error,1101,154,452,160,56,'Try again',101,1102,1700,1101)
btn(error,1102,334,452,232,56,'Test connection',1101,1103,1700,1102)
btn(error,1103,586,452,178,56,'Settings',1102,1101,1700,1103)
spin=img(c,600,310,72,72,'yt-spinner.png','StringCompare(Window(Home).Property(jf.homeloading),1)');node(spin,'animation','Conditional',effect='rotate',start=0,end=360,center='auto',time=1000,loop='true',condition='true')

c=mode(controls,'browse');lab(c,144,37,890,56,'$INFO[Window(Home).Property(jf.heading)]','fontHomeTitle')
for id in (610,611,612):
 panel=cards(c,id,140,126,1100,568,id,id,True)
 visible='!StringCompare(Window(Home).Property(jf.wide),1) + !StringCompare(Window(Home).Property(jf.square),1)' if id==610 else 'StringCompare(Window(Home).Property(jf.wide),1)' if id==611 else 'StringCompare(Window(Home).Property(jf.square),1)'
 node(panel,'visible',visible)
lab(c,150,210,980,50,'No videos to show.','fontNav','ffaaaaaa','StringCompare(Window(Home).Property(jf.empty),1)')

c=mode(controls,'search');lab(c,144,38,890,48,'Search','fontHomeTitle')
img(c,144,108,1090,54,'yt-input.png',border=20)
lab(c,166,112,1044,44,'$INFO[Window(Home).Property(jf.searchquery)]','fontNav')
keyrows=['QWERTYUIOP','ASDFGHJKL','ZXCVBNM','1234567890']
index=0
for row,keys in enumerate(keyrows):
 offset=(10-len(keys))*49/2
 for col,key in enumerate(keys):
  id=1600+index
  btn(c,id,144+offset+col*49,224+row*57,44,44,'$INFO[Window(Home).Property(jf.searchkey'+str(index)+')]',id-1 if col else 102,id+1 if col+1<len(keys) else 1510,1680 if not row else 1600,1642 if row==3 else 1600,center=True,circle=True)
  index+=1
btn(c,1642,144,482,485,50,'Search',102,1510,1630,1642,center=True)
btn(c,1680,664,172,140,40,'Videos',1600,1681,1680,1510,center=True)
btn(c,1681,820,172,160,40,'Channels',1680,1681,1681,1510,center=True)
img(c,674,216,120,3,'yt-red.png','StringCompare(Window(Home).Property(jf.searchkind),videos)')
img(c,830,216,140,3,'yt-red.png','StringCompare(Window(Home).Property(jf.searchkind),channels)')
results=ctl(c,'list',660,232,576,426,1510,visible='!StringCompare(Window(Home).Property(jf.searching),1)')
for k,v in [('orientation','vertical'),('onleft',1600),('onright',1510),('onup',1680),('ondown',1510),('scrolltime',180),('preloaditems',1)]:node(results,k,v)
for focused in (False,True):
 layout=node(results,'focusedlayout' if focused else 'itemlayout',width=576,height=142)
 if focused:img(layout,0,0,572,138,'yt-card-focus.png',visible='Control.HasFocus(1510)',border=12,color='$INFO[Window(Home).Property(jf.selector)]')
 is_channel='StringCompare(ListItem.Property(jf.type),Channel)'
 img(layout,8,16,190,107,'yt-thumbnail.png','!'+is_channel)
 a=img(layout,8,16,190,107,'$INFO[ListItem.Thumb]','!'+is_channel);node(a,'aspectratio','scale')
 img(layout,40,14,112,112,'yt-circle-grey.png',is_channel)
 a=img(layout,40,14,112,112,'$INFO[ListItem.Thumb]',is_channel);node(a,'aspectratio','keep')
 box(layout,214,10,344,54,'$INFO[ListItem.Label]','fontNav','fff1f1f1')
 lab(layout,214,67,344,28,'$INFO[ListItem.Property(jf.credits)]','fontSmall','ffaaaaaa')
 box(layout,214,100,344,30,'$INFO[ListItem.Property(jf.plot)]','fontSmall','ff888888')
spinner=img(c,900,310,64,64,'yt-spinner.png','StringCompare(Window(Home).Property(jf.searching),1)')
node(spinner,'animation','Conditional',effect='rotate',start=0,end=360,center='auto',time=1000,loop='true',condition='true')
a=lab(c,664,402,570,80,'$INFO[Window(Home).Property(jf.searchstatus)]','fontNav','ffaaaaaa','!StringCompare(Window(Home).Property(jf.searching),1)');node(a,'align','center')
lab(c,664,670,570,30,'$INFO[Window(Home).Property(jf.searcherror)]','fontSmall','ffffa0a0')
img(c,144,674,26,26,'yt-pad-x.png');lab(c,178,674,94,26,'Delete','fontSmall','ffaaaaaa')
img(c,284,674,26,26,'yt-pad-y.png');lab(c,318,674,94,26,'Space','fontSmall','ffaaaaaa')
lab(c,432,674,210,26,'Start: Search','fontSmall','ffaaaaaa')

c=mode(controls,'channel')
img(c,144,34,76,76,'yt-circle-grey.png');a=img(c,144,34,76,76,'$INFO[Window(Home).Property(jf.channelavatar)]');node(a,'aspectratio','keep')
lab(c,240,38,800,55,'$INFO[Window(Home).Property(jf.heading)]','fontHomeTitle')
box(c,144,122,830,58,'$INFO[Window(Home).Property(jf.channeldescription)]','fontDetail','ffaaaaaa')
btn(c,651,996,122,228,50,'$INFO[Window(Home).Property(jf.subscribelabel)]',102,651,651,650,center=True)
spin=img(c,1200,183,24,24,'yt-spinner.png','StringCompare(Window(Home).Property(jf.subscriptionloading),1)');node(spin,'animation','Conditional',effect='rotate',start=0,end=360,center='auto',time=1000,loop='true',condition='true')
lab(c,144,183,1040,28,'$INFO[Window(Home).Property(jf.subscriptionnotice)]','fontSmall','ffaaaaaa')
cards(c,650,140,226,1100,460,651,650,True)
lab(c,154,242,1000,50,'No public videos are available on this channel.','fontNav','ffaaaaaa','StringCompare(Window(Home).Property(jf.empty),1)')

c=mode(controls,'library');lab(c,144,38,890,48,'Library','fontHomeTitle')
box(c,150,110,842,58,'$INFO[Window(Home).Property(jf.librarynotice)]','fontDetail','ffaaaaaa')
btn(c,1760,1030,108,194,48,'Sign in',105,1760,1760,620,visible='!StringCompare(Window(Home).Property(jf.googleconnected),true)')
g=ctl(c,'grouplist',140,192,1100,510,660);node(g,'orientation','vertical');node(g,'itemgap',24);node(g,'onleft',105);node(g,'scrolltime',180)
for i,title in enumerate(['Watch history','Playlists','Liked videos','Subscriptions']):
 id=620+i;r=ctl(g,'group',0,0,1090,304,visible=f'StringCompare(Window(Home).Property(jf.row{i}),1)')
 lab(r,5,0,850,36,title,'fontShelfTitle');btn(r,1750+i,914,0,156,40,'View all',105,id,1750+i,id,center=True)
 cards(r,id,0,46,1090,258,1750+i,id+1 if i<3 else id)
lab(c,154,278,980,90,'Your watched videos will appear here.','fontNav','ffaaaaaa','StringCompare(Window(Home).Property(jf.libraryempty),1)')

c=mode(controls,'connect');lab(c,154,94,650,62,'Sign in to YouTube','fontHero')
box(c,154,178,650,68,'Connect your subscriptions, playlists, and liked videos.','fontNav')
box(c,154,270,650,100,'$INFO[Window(Home).Property(jf.accountnotice)]','fontNav')
lab(c,154,375,650,38,'$INFO[Window(Home).Property(jf.authurl)]','fontNav')
lab(c,154,410,660,24,'Confirmation code','fontSmall','ffaaaaaa','!IsEmpty(Window(Home).Property(jf.authcode))')
lab(c,154,431,660,62,'$INFO[Window(Home).Property(jf.authcode)]','fontHero')
lab(c,154,495,690,32,'$INFO[Window(Home).Property(jf.authremaining)]','fontSmall','ffaaaaaa')
qr=img(c,862,188,328,328,'$INFO[Window(Home).Property(jf.authqr)]','!IsEmpty(Window(Home).Property(jf.authqr))');node(qr,'aspectratio','keep')
a=lab(c,862,530,328,35,'Scan with your phone','fontSmall','ffaaaaaa','!IsEmpty(Window(Home).Property(jf.authqr))');node(a,'align','center')
btn(c,1002,154,548,270,54,'$INFO[Window(Home).Property(jf.signinlabel)]',106,1003,1002,1001)
btn(c,1005,444,626,240,52,'Cancel sign-in',1001,1001,1003,1005,visible='StringCompare(Window(Home).Property(jf.authpending),1)')
btn(c,1003,444,548,254,54,'Import Google setup',1002,1004,1003,1001)
spin=img(c,1010,320,52,52,'yt-spinner.png','StringCompare(Window(Home).Property(jf.authstarting),1)');node(spin,'animation','Conditional',effect='rotate',start=0,end=360,center='auto',time=1000,loop='true',condition='true')
btn(c,1004,718,548,140,54,'Sign out',1003,1002,1004,1001)
btn(c,1001,154,626,240,52,'Browse as guest',106,1005,1002,1001)

c=mode(controls,'detail')
img(c,770,124,442,249,'yt-thumbnail.png');img(c,770,124,442,249,'$INFO[Window(Home).Property(jf.backdrop)]')
box(c,150,119,578,114,'$INFO[Window(Home).Property(jf.title)]','fontDetailTitle','fff1f1f1')
lab(c,150,246,580,36,'$INFO[Window(Home).Property(jf.credits)]','fontNav')
lab(c,150,292,570,36,'$INFO[Window(Home).Property(jf.meta)]','fontDetail','ffaaaaaa')
box(c,150,354,568,104,'$INFO[Window(Home).Property(jf.plot)]')
btn(c,1301,150,500,192,56,'$INFO[Window(Home).Property(jf.playlabel)]',101,1302,1301,1322)
btn(c,1302,360,500,196,56,'Start over',1301,1323,1302,1322)
btn(c,1323,574,500,244,56,'More to watch',1302,1324,1323,1322)
btn(c,1324,836,500,240,56,'View channel',1323,1301,1324,1322,visible='!IsEmpty(Window(Home).Property(jf.channelid))')
credits=ctl(c,'textbox',150,584,862,54,1321);node(credits,'label','$INFO[Window(Home).Property(jf.credits)]');node(credits,'font','fontDetail');node(credits,'textcolor','ffaaaaaa')
btn(c,1322,150,646,266,44,'Channel information',101,1301,1301,1322)

c=mode(controls,'settings');lab(c,144,36,900,54,'Settings','fontHomeTitle')
options=[(1401,'Accent color'),(1416,'Selector color'),(1402,'Preferred quality'),(1417,'SponsorBlock'),(1405,'Google app configuration'),(1406,'Account'),(1414,'$INFO[Window(Home).Property(jf.debugSetting)]'),(1404,'Save debug log'),(1418,'Sign out'),(1407,'Custom theme images'),(1419,'Test connection'),(1421,'App updates'),(1420,'Exit app')]
for i,(id,title) in enumerate(options):
 row,col=divmod(i,2);btn(c,id,144+col*536,130+row*76,506,54,title,104 if not col else options[i-1][0],options[i+1][0] if not col and i+1<len(options) else 104,options[i-2][0] if i>=2 else 104,options[i+2][0] if i+2<len(options) else id)
lab(c,150,658,980,28,'$INFO[Window(Home).Property(jf.updateStatus)]','fontSmall','ff888888')

# The navigation rail overlays content as it expands, matching the TV app pattern.
img(controls,0,0,104,720,'yt-background.png')
img(controls,0,0,260,720,'yt-background.png','StringCompare(Window(Home).Property(jf.rail),1)')
rail=[(106,'Account','account',82),(102,'Search','search',170),(101,'Home','home',236),(103,'Subscriptions','subscriptions',302),(105,'Library','library',368),(104,'Settings','settings',618)]
for i,(id,title,icon,y) in enumerate(rail):
 b=btn(controls,id,24,y,52,52,'',id,602 if id!=102 else 1600,rail[i-1][0],rail[(i+1)%len(rail)][0])
 b.find('texturenofocus').text='yt-transparent.png';b.find('texturenofocus').attrib.clear()
 img(controls,35,y+11,30,30,'yt-'+icon+'-white.png',f'!Control.HasFocus({id})')
 img(controls,35,y+11,30,30,'yt-'+icon+'-black.png',f'Control.HasFocus({id})')
 lab(controls,93,y+3,146,46,title,'fontNav','fff1f1f1',f'StringCompare(Window(Home).Property(jf.rail),1) + !Control.HasFocus({id})')
 lab(controls,93,y+3,146,46,title,'fontNav','ff0f0f0f',f'StringCompare(Window(Home).Property(jf.rail),1) + Control.HasFocus({id})')
save(window,'Home.xml')

# Use the same compact TV loading surface for all native request dialogs.
w=E.Element('window',{'type':'dialog','id':'3701'});node(w,'allowoverlay','no');node(node(w,'coordinates'),'system',1);p=node(w,'controls')
img(p,0,0,1280,720,'yt-background.png','!StringCompare(Window(Home).Property(jf.videorequest),1)');img(p,0,360,1280,360,'yt-player-gradient.png','StringCompare(Window(Home).Property(jf.videorequest),1)');spin=img(p,604,315,72,72,'yt-spinner.png');node(spin,'animation','Conditional',effect='rotate',start=0,end=360,center='auto',time=1000,loop='true',condition='true')

save(w,'JellyfinLoading.xml')

w=E.Element('window',{'type':'dialog','id':'3700'});node(w,'defaultcontrol',2,always='true');node(w,'allowoverlay','no');node(node(w,'coordinates'),'system',1);p=node(w,'controls')
img(p,0,402,1280,318,'yt-player-gradient.png')
lab(p,84,438,1112,45,'$INFO[Window(Home).Property(jf.playtitle)]','fontHomeTitle')
lab(p,84,494,612,32,'$INFO[Window(Home).Property(jf.playchannel)]','fontNav','ffdddddd')
track=btn(p,20,timeline_left,timeline_top-11,timeline_width,26,'',1,3,8,2);track.find('texturefocus').text='yt-timeline-focus.png';track.find('texturefocus').set('border','6');track.find('texturenofocus').text='yt-transparent.png';track.find('texturenofocus').attrib.clear()
progress=ctl(p,'progress',timeline_left,timeline_top,timeline_width,5,21);node(progress,'texturebg','yt-track.png');node(progress,'lefttexture','yt-transparent.png');node(progress,'midtexture','yt-red.png');node(progress,'righttexture','yt-transparent.png');node(progress,'overlaytexture','yt-transparent.png');node(progress,'info','Window(Home).Property(jf.playpercent)')
knob=img(p,timeline_left-7,timeline_top-5,14,14,'yt-knob.png');knob.set('id','24')
label=lab(p,48,timeline_top-18,112,42,'$INFO[Window(Home).Property(jf.playelapsed)]','fontNav','ffdddddd');node(label,'align','right')
lab(p,timeline_left+timeline_width+16,timeline_top-18,112,42,'$INFO[Window(Home).Property(jf.playduration)]','fontNav','ffdddddd')
for id,x,icon in [(1,84,'back10'),(2,164,'pause'),(3,244,'forward10'),(4,324,'next'),(5,930,'settings'),(6,1020,'captions'),(7,1110,'comments')]:
 visible='StringCompare(Window(Home).Property(jf.hasnext),1)' if id==4 else None
 button=btn(p,id,x,609,64,64,'',7 if id==1 else id-1,1 if id==7 else id+1,20,id,center=True,circle=True,visible=visible)
 button.find('texturenofocus').text='yt-transparent.png';button.find('texturenofocus').attrib.clear()
 for active in (False,True):
  condition=('' if active else '!')+f'Control.HasFocus({id})'
  if visible:condition+=' + '+visible
  if id==2:
   for playing_icon,paused in [('play',True),('pause',False)]:
    state=('' if paused else '!')+'StringCompare(Window(Home).Property(jf.paused),1)'
    img(p,x+12,621,40,40,'yt-'+playing_icon+('-black.png' if active else '-white.png'),condition+' + '+state)
  else:img(p,x+12,621,40,40,'yt-'+icon+('-black.png' if active else '-white.png'),condition)
for id,x,kind,prop in [(8,730,'like','jf.likecount'),(9,878,'dislike','jf.dislikecount')]:
 b=btn(p,id,x,494,134,48,'$INFO[Window(Home).Property('+prop+')]',7 if id==8 else 8,9 if id==8 else 10,20,20)
 b.find('textoffsetx').text='14';b.find('texturenofocus').text='yt-pill-grey.png'
 for focus in (False,True):
  for chosen in (False,True):
   visible=('' if focus else '!')+f'Control.HasFocus({id})'+' + '+('' if chosen else '!')+'StringCompare(Window(Home).Property(jf.ownrating),'+kind+')'
   img(p,x+96,504,28,28,'yt-'+kind+('-filled' if chosen else '')+('-black.png' if focus else '-white.png'),visible)
b=btn(p,10,1030,489,58,58,'',9,7,20,20,center=True,circle=True);b.find('texturenofocus').text='yt-transparent.png';b.find('texturenofocus').attrib.clear()
for focus in (False,True):img(p,1042,501,34,34,'yt-save-'+('black' if focus else 'white')+'.png',('' if focus else '!')+'Control.HasFocus(10)')
spin=img(p,1110,501,34,34,'yt-spinner.png','StringCompare(Window(Home).Property(jf.actionloading),1)');node(spin,'animation','Conditional',effect='rotate',start=0,end=360,center='auto',time=1000,loop='true',condition='true')
lab(p,794,620,114,40,'$INFO[Window(Home).Property(jf.playquality)]','fontSmall','ffaaaaaa')
for id,x,title in [(1,58,'Back 10s'),(2,138,'Play / Pause'),(3,218,'Forward 10s'),(4,298,'Next'),(5,904,'Quality'),(6,994,'Captions'),(7,1084,'Comments')]:
 a=lab(p,x,680,116,28,title,'fontSmall','fff1f1f1',f'Control.HasFocus({id})');node(a,'align','center')
lab(p,424,677,620,30,'$INFO[Window(Home).Property(jf.sponsorstatus)]','fontSmall','ffbbbbbb','!Control.HasFocus(8) + !Control.HasFocus(9) + IsEmpty(Window(Home).Property(jf.actionnotice))')
lab(p,424,677,780,30,'$INFO[Window(Home).Property(jf.votesfooter)]','fontSmall','ffbbbbbb','Control.HasFocus(8) + IsEmpty(Window(Home).Property(jf.actionnotice))')
lab(p,424,677,780,30,'$INFO[Window(Home).Property(jf.votesfooter)]','fontSmall','ffbbbbbb','Control.HasFocus(9) + IsEmpty(Window(Home).Property(jf.actionnotice))')
lab(p,424,677,780,30,'$INFO[Window(Home).Property(jf.actionnotice)]','fontSmall','fff1f1f1','!IsEmpty(Window(Home).Property(jf.actionnotice))')
save(w,'JellyfinControls.xml')

# Match the fullscreen seek acknowledgement to the controls, with square circles.
tree=E.parse(root/'native-source/skins/PM3.HD/VideoFullScreen.xml');w=tree.getroot()
for e in w.iter('texture'):
 if e.text=='jf-seek-dial.png':e.text='yt-circle-shade.png'
 elif e.text=='jf-skip-back10.png':e.text='yt-back10-white.png'
 elif e.text=='jf-skip-forward10.png':e.text='yt-forward10-white.png'
 elif e.text=='jf-spinner.png':e.text='yt-spinner.png'
save(w,'VideoFullScreen.xml')
w=E.Element('window',{'type':'dialog','id':'3708'});node(w,'defaultcontrol',70,always='true');node(w,'allowoverlay','no');node(node(w,'coordinates'),'system',1);p=node(w,'controls')
img(p,800,0,480,720,'yt-comment-panel.png');lab(p,830,35,400,48,'Comments','fontHomeTitle')
listing=ctl(p,'list',820,104,440,480,70,visible='!StringCompare(Window(Home).Property(jf.commentreading),1)')
for k,v in [('orientation','vertical'),('onleft',70),('onright',70),('onup',70),('ondown',71),('scrolltime',180),('preloaditems',1)]:node(listing,k,v)
for focused in (False,True):
 layout=node(listing,'focusedlayout' if focused else 'itemlayout',width=440,height=164)
 if focused:img(layout,0,0,436,158,'yt-card-focus.png',border=12)
 lab(layout,14,10,408,30,'$INFO[ListItem.Label]','fontNav')
 lab(layout,14,42,408,25,'$INFO[ListItem.Property(jf.commentmeta)]','fontSmall','ffaaaaaa')
 box(layout,14,76,408,74,'$INFO[ListItem.Property(jf.commentbody)]','fontDetail','fff1f1f1')
lab(p,834,564,400,54,'$INFO[Window(Home).Property(jf.commentsnotice)]','fontSmall','ffaaaaaa')
btn(p,71,834,626,178,48,'$INFO[Window(Home).Property(jf.commentsmorelabel)]',70,72,70,71,visible='!StringCompare(Window(Home).Property(jf.commentreading),1)')
btn(p,72,1032,626,178,48,'Close',71,72,70,72,visible='!StringCompare(Window(Home).Property(jf.commentreading),1)')
g=ctl(p,'group',0,0,1280,720,visible='StringCompare(Window(Home).Property(jf.commentreading),1)')
lab(g,834,104,400,40,'$INFO[Window(Home).Property(jf.commentauthor)]','fontNav')
body=ctl(g,'textbox',834,164,400,418,91);node(body,'label','$INFO[Window(Home).Property(jf.commenttext)]');node(body,'font','fontDetail');node(body,'textcolor','fff1f1f1');node(body,'autoscroll','false')
b=btn(g,90,824,154,420,446,'',90,90,90,90);b.find('texturefocus').text='yt-card-focus.png';b.find('texturefocus').set('border','12');b.find('texturenofocus').text='yt-transparent.png';b.find('texturenofocus').attrib.clear()
lab(g,834,626,400,42,'Up / Down: Scroll   B: Back','fontSmall','ffaaaaaa')
lab(p,834,681,410,28,'A: Read full comment   B: Back','fontSmall','ff888888','!StringCompare(Window(Home).Property(jf.commentreading),1)')
spin=img(p,984,296,64,64,'yt-spinner.png','StringCompare(Window(Home).Property(jf.commentsloading),1)');node(spin,'animation','Conditional',effect='rotate',start=0,end=360,center='auto',time=1000,loop='true',condition='true')
save(w,'YouTubeComments.xml')

w=E.Element('window',{'type':'dialog','id':'3707'});node(w,'allowoverlay','yes');node(node(w,'coordinates'),'system',1);p=node(w,'controls')
img(p,690,16,574,430,'yt-comment-panel.png');lab(p,710,24,532,32,'YouTube360 debug','fontNav')
box(p,710,64,532,368,'$INFO[Window(Home).Property(jf.debugtext)]','fontSmall','fff1f1f1');save(w,'JellyfinDebug.xml')

print('Generated native TV Home, search, account, loading and player layouts')

# Keep the native dialog IDs and editing behavior while applying the TV theme.
for name in ['DialogOK.xml','DialogSelect.xml','DialogKeyboard.xml','JellyfinOptions.xml']:
 tree=E.parse(root/'native-source/skins/PM3.HD'/name);w=tree.getroot()
 palette={'ff1b1b25':'ff212121','ff242430':'ff272727','dd090910':'dd000000','d9090910':'d9000000','ffb7b3c6':'ffaaaaaa'}
 for e in w.iter():
  if e.text in palette:e.text=palette[e.text]
  if e.attrib.get('colordiffuse') in palette:e.attrib['colordiffuse']=palette[e.attrib['colordiffuse']]
  if e.tag=='texture' and e.text=='jellyfin360-bg.png':e.text='yt-background.png'
  if e.tag=='texturefocus':e.text='yt-pill-white.png';e.attrib={'border':'20'}
  if e.tag=='texturenofocus':e.text='yt-pill-grey.png';e.attrib={'border':'20'}
  if e.tag=='focusedcolor':e.text='ff0f0f0f'
 for focused in w.iter('focusedlayout'):
  for e in focused.iter():
   if e.tag=='texture':e.text='yt-pill-white.png';e.attrib={'border':'20'}
   if e.tag in ('textcolor','selectedcolor','focusedcolor'):e.text='ff0f0f0f'
 save(w,name)
