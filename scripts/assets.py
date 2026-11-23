from pathlib import Path
import io
import cairosvg
from PIL import Image,ImageDraw,ImageFont
root=Path(__file__).resolve().parents[1];skin=root/'native-source/skins/PM3.HD/media';skin.mkdir(exist_ok=True)
def save(image,name):image.save(skin/name)
for name,color in [('yt-background.png',(15,15,15,255)),('yt-red.png',(255,0,0,255)),('yt-track.png',(100,100,100,255)),('yt-transparent.png',(0,0,0,0)),('yt-thumbnail.png',(35,35,35,255)),('yt-player-panel.png',(0,0,0,0)),('yt-comment-panel.png',(15,15,15,246))]:
 save(Image.new('RGBA',(8,8),color),name)
for name,color,radius in [('yt-pill-white.png','white',20),('yt-pill-grey.png',(42,42,42,255),20),('yt-input.png',(38,38,38,255),20),('yt-timeline-focus.png',(255,255,255,70),6)]:
 image=Image.new('RGBA',(128,64));ImageDraw.Draw(image).rounded_rectangle((0,0,127,63),radius,fill=color);save(image,name)
for name,color in [('yt-circle-white.png','white'),('yt-circle-grey.png',(42,42,42,255)),('yt-circle-shade.png',(0,0,0,160)),('yt-knob.png',(255,0,51,255))]:
 image=Image.new('RGBA',(256,256));ImageDraw.Draw(image).ellipse((0,0,255,255),fill=color);save(image.resize((128,128),Image.Resampling.LANCZOS),name)
image=Image.new('RGBA',(128,80));ImageDraw.Draw(image).rounded_rectangle((1,1,126,78),11,outline='white',width=4);save(image,'yt-card-focus.png')
image=Image.new('RGBA',(128,128));d=ImageDraw.Draw(image);d.arc((12,12,116,116),-80,220,fill='white',width=10);save(image,'yt-spinner.png')
gradient=Image.new('RGBA',(8,320))
for y in range(320):
 alpha=round(232*(y/319)**1.7)
 for x in range(8):gradient.putpixel((x,y),(0,0,0,alpha))
save(gradient,'yt-player-gradient.png')
svg=(root/'assets/classic-youtube-logo.svg').read_text()
import re
for black in ['#100f0d','#282828','#231f20','#231F20','#1a1a1a','#000000']:
 svg=svg.replace(black,'#FFFFFF')
svg=re.sub(r'fill="black"','fill="#FFFFFF"',svg)
# Preserve the classic Tube badge and use a white You wordmark on the dark UI.
svg=svg.replace('<svg ','<svg fill="#FFFFFF" ',1)
png=cairosvg.svg2png(bytestring=svg.encode(),output_width=500,output_height=209)
logo=Image.open(io.BytesIO(png)).convert('RGBA');save(logo,'yt-logo.png')
media=root/'native-source/media';media.mkdir(exist_ok=True);logo.save(media/'splash.png')
for button,color in [('x','#1c78d9'),('y','#e6b81c')]:
 image=Image.new('RGBA',(128,128));d=ImageDraw.Draw(image);d.ellipse((7,7,121,121),fill=color)
 font=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf',75)
 d.text((64,66),button.upper(),font=font,anchor='mm',fill='white',stroke_width=1,stroke_fill='#555555')
 save(image.resize((64,64),Image.Resampling.LANCZOS),'yt-pad-'+button+'.png')
for icon in ['account','search','home','subscriptions','library','settings','play','pause','back10','forward10','next','captions','comments','like','dislike','like-filled','dislike-filled','save']:
 for variant,color in [('white','#ffffff'),('black','#0f0f0f')]:
  image=Image.new('RGBA',(128,128));d=ImageDraw.Draw(image);w=8
  if icon=='account':d.ellipse((10,10,118,118),outline=color,width=6);d.ellipse((45,29,83,67),outline=color,width=6);d.arc((29,68,99,128),180,360,fill=color,width=7)
  elif icon=='search':d.ellipse((20,17,88,85),outline=color,width=w);d.line((79,78,111,110),fill=color,width=10)
  elif icon=='home':d.polygon([(15,57),(64,16),(113,57),(103,57),(103,112),(77,112),(77,78),(51,78),(51,112),(25,112),(25,57)],fill=color)
  elif icon=='subscriptions':
   d.line((35,17,93,17),fill=color,width=6);d.line((25,30,103,30),fill=color,width=6);d.rounded_rectangle((13,43,115,111),8,outline=color,width=7);d.polygon([(53,61),(80,77),(53,94)],fill=color)
  elif icon=='library':
   d.line((15,24,15,111,105,111),fill=color,width=7);d.rounded_rectangle((31,13,114,96),7,outline=color,width=7);d.polygon([(62,34),(89,54),(62,74)],fill=color)
  elif icon=='settings':
   d.regular_polygon((64,64,47),8,rotation=22.5,outline=color,width=11);d.ellipse((44,44,84,84),outline=color,width=8)
  elif icon=='play':d.polygon([(40,21),(106,64),(40,107)],fill=color)
  elif icon=='pause':d.rounded_rectangle((30,23,53,105),2,fill=color);d.rounded_rectangle((76,23,99,105),2,fill=color)
  elif icon=='next':d.polygon([(24,24),(83,64),(24,104)],fill=color);d.rectangle((88,24,102,104),fill=color)
  elif icon in ('back10','forward10'):
   d.arc((17,18,111,112),-85,211,fill=color,width=8);d.polygon([(7,49),(33,56),(26,29)],fill=color)
   if icon=='forward10':image=image.transpose(Image.Transpose.FLIP_LEFT_RIGHT);d=ImageDraw.Draw(image)
   font=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf',36);d.text((64,70),'10',font=font,anchor='mm',fill=color)
  elif icon=='comments':
   d.rounded_rectangle((15,22,113,94),9,outline=color,width=7);d.line((39,94,29,113,60,94),fill=color,width=7);d.line((35,45,93,45),fill=color,width=6);d.line((35,68,82,68),fill=color,width=6)
  elif icon in ('like','dislike','like-filled','dislike-filled'):
   shape=[(44,61),(61,26),(64,12),(78,14),(84,27),(79,50),(106,50),(115,62),(101,110),(44,110)]
   d.polygon(shape,fill=color if 'filled' in icon else None,outline=color,width=7);d.rectangle((15,61,35,110),outline=color,width=7)
   if icon.startswith('dislike'):image=image.rotate(180)
  elif icon=='save':
   d.polygon([(27,15),(101,15),(101,114),(64,89),(27,114)],outline=color,width=7);d.line((49,53,79,53),fill=color,width=7);d.line((64,38,64,68),fill=color,width=7)
  elif icon=='captions':
   d.rounded_rectangle((12,27,116,102),9,outline=color,width=7)
   font=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf',39);d.text((64,66),'CC',font=font,anchor='mm',fill=color)
  save(image.resize((64,64),Image.Resampling.LANCZOS),'yt-'+icon+'-'+variant+'.png')
print('Generated TV textures and rasterized the YouTube wordmark')
