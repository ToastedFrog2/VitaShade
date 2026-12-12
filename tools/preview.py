"""Encode the device renderer's sample session using a single stable palette."""
from PIL import Image, ImageDraw
import sys, math
w,h=960,544
wall=Image.new('RGB',(w,h))
draw=ImageDraw.Draw(wall)
for i in range(h):
    f=i/h
    draw.line((0,i,w,i),(int(54+134*f),int(91+83*f),int(177+40*f)))
draw.ellipse((628,102,808,282),'#ffe1ba')
for k,col in enumerate(['#7476b9','#48599d','#304584','#233364','#1b254c']):
    points=[(x,255+k*56+50*math.sin(x/138+k*1.5)+23*math.cos(x/71+k)) for x in range(0,w+1,3)]
    draw.polygon(points+[(w,h),(0,h)],col)
stream=sys.stdin.buffer
frames=[]
times=[]
palette=None
while True:
    head=stream.readline()
    if not head: break
    rows,duration,tag=map(int,head.split())
    frame=wall.copy()
    if rows: frame.paste(Image.frombytes('RGBA',(w,rows),stream.read(rows*w*4)),(0,0))
    if tag:
        frame.save({1:'preview.png',2:'more.png'}[tag])
    if palette is None:
        # Reserve colors for the background, tile states and antialiased type.
        colors=wall.quantize(colors=80).getpalette()[:240]
        for base,ink in [('121823','f4f6ff'),('293344','f4f6ff'),('293344','b4bed2'),
                         ('82ecd1','102f30'),('a6c8ff','102f30'),('293344','82ecd1'),
                         ('293344','ffb899'),('121823','82ecd1'),('293344','a6c8ff'),
                         ('43536a','f4f6ff'),('121823','b4bed2')]:
            for a in range(16):
                colors.extend(round((c*(15-a)+d*a)/15) for c,d in zip(bytes.fromhex(base),bytes.fromhex(ink)))
        palette=Image.new('P',(1,1))
        palette.putpalette(colors)
    frames.append(frame.quantize(palette=palette,dither=Image.Dither.NONE))
    times.append(duration)
frames[0].save('preview.gif',save_all=True,append_images=frames[1:],loop=0,duration=times,
               palette=bytes(palette.getpalette()),optimize=False,disposal=1)
