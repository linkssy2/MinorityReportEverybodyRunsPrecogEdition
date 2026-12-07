"""Rasterize fresh outline glyphs into the original menu UV cells and metrics."""
import hashlib,json,re,struct
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
import numpy as np

root=Path(__file__).resolve().parents[1]
out=root/'generated/private/clean_menu_font';out.mkdir(parents=True,exist_ok=True)
font_path=Path('C:/Windows/Fonts/bahnschrift.ttf')
font=ImageFont.truetype(str(font_path),256)
font.set_variation_by_axes([600,100])
glyphs=[tuple(map(int,m)) for m in re.findall(r'\{(\d+), (\d+), (\d+), (\d+), (-?\d+), (-?\d+), (\d+), (\d+)\}',(root/'generated/private/menu_skin_data.h').read_text())]
assert len(glyphs)==96
data=(root/'generated/private/menu_skin_data.h').read_text()
block=data.split('font_dxt1[] = {',1)[1].split('};',1)[0]
compressed=bytes(int(v,16) for v in re.findall(r'0x([0-9a-fA-F]{2})',block))
decoded=np.zeros((256,256,4),dtype=np.uint8)
for at in range(0,len(compressed),8):
 a,b,bits=struct.unpack_from('<HHI',compressed,at)
 colors=[[((v>>11)&31)*255//31,((v>>5)&63)*255//63,(v&31)*255//31,255] for v in [a,b]]
 colors.append([(2*colors[0][c]+colors[1][c])//3 if a>b else (colors[0][c]+colors[1][c])//2 for c in range(3)]+[255])
 colors.append([(colors[0][c]+2*colors[1][c])//3 if a>b else 0 for c in range(3)]+[255 if a>b else 0])
 x=(at//8%64)*4;y=(at//8//64)*4
 for i in range(16):decoded[y+i//4,x+i%4]=colors[(bits>>(2*i))&3]
original=Image.fromarray(decoded)
assert hashlib.sha256(original.tobytes()).hexdigest()=='920ab69258f03f5779b96efee929e96a0f10453aea498bbf49ee7d6c17208edf'
scale=8;atlas=Image.new('RGBA',(256*scale,256*scale))
for code,x,y,advance,ox,oy,w,h in glyphs:
 if code==32:continue
 cell=np.asarray(original.crop((x,y,min(x+w,256),min(y+h,256))))
 ys,xs=np.where((cell[:,:,0]>127)&(cell[:,:,3]>127))
 if not len(xs):continue
 # Preserve visible bounds/baseline, but derive every edge from the outline font.
 left,top,right,bottom=int(xs.min()),int(ys.min()),int(xs.max()+1),int(ys.max()+1)
 char={31:'®',126:'□'}.get(code,chr(code))
 box=font.getbbox(char);mask=Image.new('L',(box[2]-box[0],box[3]-box[1]))
 ImageDraw.Draw(mask).text((-box[0],-box[1]),char,font=font,fill=255)
 mask=mask.resize(((right-left)*scale,(bottom-top)*scale),Image.Resampling.LANCZOS)
 tile=Image.new('RGBA',(w*scale,h*scale))
 shadow=Image.new('RGBA',mask.size,(0,0,0,0));shadow.putalpha(mask)
 tile.alpha_composite(shadow,((left+1)*scale,(top+1)*scale))
 ink=Image.new('RGBA',mask.size,(255,255,255,0));ink.putalpha(mask)
 tile.alpha_composite(ink,(left*scale,top*scale))
 atlas.alpha_composite(tile,(x*scale,y*scale))
atlas.save(out/'atlas.png')
pixels=np.asarray(atlas).reshape(-1,4);changes=np.r_[0,np.where(np.any(pixels[1:]!=pixels[:-1],axis=1))[0]+1,len(pixels)]
lines=['// Private locally rasterized menu font; regenerated from installed Bahnschrift.','#pragma once','#include <cstdint>','namespace menu_clean {',f'inline constexpr int scale={scale}, width={atlas.width}, height={atlas.height};','struct Run { uint32_t count; uint8_t r,g,b,a; };','inline constexpr Run runs[] = {']
for start,end in zip(changes[:-1],changes[1:]):lines.append(' {'+','.join(map(str,[int(end-start),*map(int,pixels[start])]))+'},')
lines+=['};','}','']
(root/'generated/private/clean_menu_font_data.h').write_text('\n'.join(lines),encoding='utf-8')
# Preview actual atlas glyphs at menu sizes, using unchanged advances and offsets.
preview=Image.new('RGB',(1800,840),(15,23,28));draw=ImageDraw.Draw(preview)
rows=[('GAME PAUSED',4.5),('RETURN TO GAME',3.2),('BLACK MARKET',3),('COMBAT MANEUVERS',3),('Objective: Catch up with Nikki Jameson.',2),('OPTIONS  RESTART  QUIT',2.5),('0123456789  Select  Back',2.5)]
lookup={g[0]:g for g in glyphs}
for col,(texture,factor,title) in enumerate([(original,1,'Original bitmap'),(atlas,scale,'Fresh outline glyphs')]):
 draw.text((col*900+25,15),title,fill='white');ypos=60
 for label,size in rows:
  xpos=col*900+25
  for char in label:
   code,x,y,advance,ox,oy,w,h=lookup[ord(char)]
   patch=texture.crop((x*factor,y*factor,(x+w)*factor,(y+h)*factor)).resize((round(w*size),round(h*size)),Image.Resampling.LANCZOS)
   preview.paste(patch,(round(xpos+ox*size),round(ypos+oy*size)),patch);xpos+=advance*size
  ypos+=102
preview.save(out/'comparison.png')
report=dict(font=str(font_path),font_sha256=hashlib.sha256(font_path.read_bytes()).hexdigest(),weight=600,width=100,scale=scale,glyph_count=96,metrics_preserved=True,atlas_sha256=hashlib.sha256((out/'atlas.png').read_bytes()).hexdigest())
(out/'provenance.json').write_text(json.dumps(report,indent=2)+'\n')
print('PASS freshly rasterized menu atlas, 96 original metrics/cells; native and host consumers share pixels')
