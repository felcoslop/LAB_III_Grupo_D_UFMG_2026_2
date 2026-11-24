import sys
from PIL import Image, ImageDraw, ImageFont, ImageChops
F = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 30)
def corta(im):
    bg = Image.new('RGB', im.size, 'white'); d = ImageChops.difference(im.convert('RGB'), bg)
    b = d.getbbox(); return im.crop((max(b[0]-20,0), max(b[1]-20,0), min(b[2]+20,im.width), min(b[3]+20,im.height)))
for nome in sys.argv[1:]:
    v = {k: corta(Image.open(f'folhas/{nome}_{k}.png')) for k in ['frontal','lateral','superior','iso']}
    cw, ch = 900, 640
    out = Image.new('RGB', (cw*2, ch*2 + 60), 'white'); dr = ImageDraw.Draw(out)
    pos = {'frontal': (0,0), 'lateral': (cw,0), 'superior': (0,ch), 'iso': (cw,ch)}
    rot = {'frontal':'Vista frontal','lateral':'Vista lateral esquerda','superior':'Vista superior','iso':'Perspectiva isométrica'}
    for k,(x,y) in pos.items():
        im = v[k]; s = min((cw-40)/im.width, (ch-90)/im.height, 1.0)
        im = im.resize((int(im.width*s), int(im.height*s)), Image.LANCZOS)
        out.paste(im, (x + (cw-im.width)//2, y + (ch-60-im.height)//2))
        tw = dr.textlength(rot[k], font=F); dr.text((x+(cw-tw)/2, y+ch-60), rot[k], fill='#111827', font=F)
    dr.text((20, ch*2+15), 'Cotas em centímetros. Projeção no 1º diedro.', fill='#4b5563', font=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 24))
    out.save(f'folhas/folha_{nome}.png', optimize=True); print(nome, out.size)
