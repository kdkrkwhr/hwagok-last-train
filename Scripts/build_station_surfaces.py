"""Create the station's original ceramic, terrazzo, wayfinding and track textures."""
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFont

art = Path(__file__).resolve().parents[1] / "Art" / "Station"
art.mkdir(parents=True, exist_ok=True)
rng = np.random.default_rng(407)
n = 768
y, x = np.indices((n, n))
grain = rng.normal(0, 3.2, (n, n))
def rgb(name, pixels):
    Image.fromarray(np.uint8(np.clip(pixels, 0, 255))).save(art / (name + ".png"))

# Rectified ceramic tiles on the platform walls, dark grout and worn bevels.
tx = (x + (y // 96 % 2) * 96) % 192
ty = y % 96
edge = np.minimum.reduce([tx, 191-tx, ty, 95-ty])
cell = (x // 192 + (y // 96) * 5) % 7
tile = np.array([130, 154, 149])[None,None,:] + (grain + cell*1.3)[:,:,None]
tile[edge < 3] = [55,66,62]
tile[edge == 3] *= .76
tile[(edge == 4) & (ty < 6)] += 15
rgb("T_StationGlaze", tile)
# Repeating non-directional aggregate with only shallow seams, usable in the play area.
floor = np.zeros((n,n,3)) + np.array([91,97,99]) + grain[:,:,None]
for _ in range(14500):
    a, b = rng.integers(n, size=2)
    s = int(rng.integers(1,5))
    floor[a:a+s,b:b+s] += int(rng.integers(-32,36))
floor[(x % 384 < 3) | (y % 384 < 3)] *= .57
rgb("T_StationTerrazzo", floor)
stone = rng.integers(26,55,(96,96),dtype=np.uint8)
stone = np.array(Image.fromarray(stone).resize((n,n),Image.Resampling.BICUBIC))
rgb("T_StationBallast", np.repeat((stone + grain)[:,:,None],3,axis=2))

fonts = Path("C:/Windows/Fonts")
def font(name, size):
    return ImageFont.truetype(str(fonts / name), size)
ko = lambda n: font("malgunbd.ttf", n)
en = lambda n: font("bahnschrift.ttf", n)
ivory, teal, lime = "#e5e8dc", "#225650", "#b6cd98"
def panel(name, background, width=1280, height=320):
    im = Image.new("RGB",(width,height),background)
    return im, ImageDraw.Draw(im)
def route(d, x, y, r, text):
    d.ellipse((x-r,y-r,x+r,y+r),fill=lime,outline=ivory,width=4)
    d.text((x,y),text,font=en(int(r*.94)),fill="#183b38",anchor="mm",stroke_width=0)
im,d = panel("Station", "#203e3c")
d.rectangle((0,250,1280,270),fill=lime)
route(d,148,137,82,"07")
d.text((283,15),"화곡역",font=ko(119),fill=ivory)
d.text((291,173),"HWAGOK  STATION",font=en(46),fill=ivory)
d.text((978,76),"서림 방면",font=ko(42),fill=lime)
d.text((980,151),"TO SEORIM   →",font=en(30),fill=ivory)
im.save(art/"T_SignStation.png")
im,d=panel("Exit","#21312f")
d.rectangle((20,20,1260,300),outline=ivory,width=7)
d.rounded_rectangle((57,54,252,251),radius=18,fill="#e3bb69")
d.text((152,153),"2",font=en(155),fill="#152527",anchor="mm")
d.text((303,49),"나가는 곳",font=ko(98),fill=ivory)
d.text((316,194),"EXIT    /    BOOK CAFE",font=en(44),fill="#e3bb69")
d.polygon([(1120,88),(1190,158),(1120,229),(1120,184),(1020,184),(1020,133),(1120,133)],fill=ivory)
im.save(art/"T_SignExit.png")
im,d=panel("Terminus","#302c34")
d.rectangle((0,0,32,320),fill="#e7a574")
d.text((84,32),"운행 종료",font=ko(106),fill="#f4c99e")
d.text((92,185),"SERVICE SUSPENDED",font=en(48),fill=ivory)
d.text((962,54),"23:47",font=en(68),fill="#f4c99e")
d.text((963,163),"PLATFORM  02",font=en(30),fill=ivory)
im.save(art/"T_SignTerminus.png")
