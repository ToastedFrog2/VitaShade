"""Capture the device renderer over a synthetic wallpaper, with sample settings."""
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
while True:
    head=stream.readline()
    if not head: break
    rows=int(head)
    frame=wall.copy()
    if rows: frame.paste(Image.frombytes('RGBA',(w,rows),stream.read(rows*w*4)),(0,0))
    i=len(frames)
    if i==22: frame.save('preview.png')
    if i==49: frame.save('more.png')
    frames.append(frame.convert('P',palette=Image.Palette.ADAPTIVE,colors=128))
    times.append({0:430,22:1400,23:300,24:300,25:650,49:1600,72:440,86:650}.get(i,30))
frames[0].save('preview.gif',save_all=True,append_images=frames[1:],loop=0,duration=times,optimize=True)
