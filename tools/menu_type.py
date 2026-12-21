"""Rebuild the 2x menu lettering atlas with Python 3 and Pillow. No runtime dependency."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont, ImageFilter

assets = Path(__file__).resolve().parents[1] / "assets"
fonts = assets / "fonts_candidates"
S = 2
black, paper, red = "#060608", "#fffdf5", "#ee1038"
faces = [ImageFont.truetype(str(path), 320) for path in (
    assets / "fonts/NotoSansSC-Black.ttf",
    fonts / "chinese/zcool_qingke_huangyou_regular.ttf",
    fonts / "chinese/lxgw_marker_gothic_regular.ttf",
    fonts / "english/anton_regular.ttf",
    fonts / "english/bangers_regular.ttf",
)]

# Each letter has its own face, ink width/height, vertical offset and rotation.
# Negative face indices denote black ink on a cut paper tile (index = -1-face).
words = [
    ("爱因斯坦棋", [(0,113,108,7,8),(-2,76,79,-4,-6),(0,96,103,0,3),(2,77,81,8,10),(-1,101,110,-4,-5)]),
    ("开始新局", [(0,59,51,0,5),(2,37,38,5,-6),(-1,43,43,-3,4),(1,47,50,2,-6)]),
    ("继续游戏", [(1,41,49,0,-4),(0,51,47,4,6),(2,38,37,-5,1),(-1,47,45,1,-6)]),
    ("保存游戏", [(-1,47,46,0,7),(1,38,38,5,-5),(0,51,52,-2,-3),(2,44,44,4,7)]),
    ("读取存档", [(0,53,50,1,4),(2,40,39,-4,-8),(-2,37,40,5,6),(0,50,51,-1,-4)]),
    ("局面编辑", [(0,52,49,0,6),(2,41,41,4,-5),(-1,45,45,-3,5),(1,43,48,1,-6)]),
    ("棋谱复盘", [(1,46,50,2,-4),(-1,44,44,-3,5),(2,39,40,5,-6),(0,51,49,0,4)]),
    ("操作说明", [(2,46,45,3,7),(-1,46,46,-1,-6),(1,38,41,5,6),(0,52,49,-2,2)]),
    ("退出程序", [(0,56,52,-1,-4),(1,35,38,6,5),(2,45,43,-3,8),(-1,46,45,2,-4)]),
    ("悖论模式", [(0,52,50,0,6),(-1,46,44,-2,-3),(2,39,40,4,6),(0,46,49,-2,-5)]),
]
english = ["NEW GAME", "CONTINUE", "SAVE", "LOAD", "EDIT", "REPLAY", "HOW TO", "EXIT", "ROGUE"]


def stamp(layer, text, face, x, y, w, h, angle, edge):
    mask = Image.new("L", (350 * len(text), 480))
    ImageDraw.Draw(mask).text((16, 12), text, font=faces[face if face >= 0 else -face-1], fill=255)
    # Horizontal strokes need their natural ink height inside the full tile.
    ink_h = 8 if text == "一" else h
    mask = mask.crop(mask.getbbox()).resize((w*S, ink_h*S), Image.Resampling.LANCZOS)
    pad = edge*S
    tile = Image.new("RGBA", (mask.width+2*pad, h*S+2*pad))
    if face < 0:
        a, b = tile.size
        ImageDraw.Draw(tile).polygon([(0,pad//2),(a-pad//2,0),(a,b-pad//2),(pad//2,b)],paper)
    tile.paste(black if face < 0 else paper, (pad,pad+(h-ink_h)*S//2), mask)
    tile = tile.rotate(angle, resample=Image.Resampling.BICUBIC, expand=True)
    origin = (round(x*S-tile.width/2), round(y*S-tile.height/2))
    rim = 6 if edge == 10 else 3
    silhouette = Image.new("L", (tile.width+2*rim, tile.height+2*rim))
    silhouette.paste(tile.getchannel("A"), (rim,rim))
    layer.paste(black, (origin[0]-rim,origin[1]-rim), silhouette.filter(ImageFilter.MaxFilter(2*rim+1)))
    layer.alpha_composite(tile, origin)


def wordmark(index, text, spec):
    title = index == 0
    size = (560,176) if title else (320,88)
    layer = Image.new("RGBA", tuple(n*S for n in size))
    gap = 8 if title else 5
    span = sum(s[1] for s in spec) + gap*(len(spec)-1)
    x = (size[0]-span)/2 if title else 16
    for ch, (face,w,h,dy,angle) in zip(text,spec):
        stamp(layer,ch,face,x+w/2,size[1]/2+dy,w,h,angle,10 if title else 5)
        x += w+gap
    if not title:
        label = english[index-1]
        cursor = x+8
        pitch = min(15, (310-cursor)/len(label))
        for j,ch in enumerate(label):
            if ch != " ":
                k = (index+j)%4
                face = (4,3,4,3)[k]
                if j == len(label)//2 and ch != "I":
                    face = -face-1
                width = 5 if ch=="I" else round(pitch-1)
                stamp(layer,ch,face,cursor+pitch/2,46+(1,-1,1,-2)[k],
                      width,(22,18,16,21)[k],(6,-4,5,2)[k],2)
            cursor += pitch
    result = Image.new("RGBA",layer.size)
    border = layer.getchannel("A").filter(ImageFilter.MaxFilter(15 if title else 7))
    if title:
        result.paste(red,(9*S,9*S),border)
    result.paste(black,(0,0),border)
    result.alpha_composite(layer)
    a,b,c,d = result.getbbox()
    assert a>0 and b>0 and c<result.width and d<result.height, (text,a,b,c,d)
    return result


atlas = Image.new("RGBA",(560*S,(176+88*len(english))*S))
y = 0
for i,(text,spec) in enumerate(words):
    image = wordmark(i,text,spec)
    atlas.alpha_composite(image,(0,y))
    y += image.height
atlas.save(assets / "art/typography/menu_type.png")
