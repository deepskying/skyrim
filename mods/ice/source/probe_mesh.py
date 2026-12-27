"""Divining crystal. All pieces share the same local pivot, +Z is the spindle."""
import math
from pathlib import Path
import sys
from math import sin, cos, tau

sys.path.append(str(Path(__file__).resolve().parents[1] / "home"))
from geometry import Mesh, pack, cross, unit, minus

COLORS = {
    "Deep": (17, 78, 155, .38), "Ice": (59, 183, 249, .74),
    "Shell": (98, 201, 253, .46), "Glint": (187, 250, 255, 2.25),
    "Latent": (48, 92, 137, .25), "Azure": (28, 156, 255, 2.1),
    "Cyan": (64, 226, 255, 2.1), "Silver": (194, 246, 255, 2.45),
    "Flat_n": (128, 128, 255, 0),
}


def texture(r, g, b, _):
    # Uncompressed 8x8 constant material, BGRA8.
    return b"DDS " + pack("31I", 124, 0x100f, 8, 8, 32, 0, 0, *([0]*11),
        32, 65, 0, 32, 0xff0000, 0xff00, 0xff, 0xff000000, 0x1000, 0, 0, 0, 0
    ) + bytes((b, g, r, 255)) * 64


def point(angle, radius, height=0):
    return radius*cos(angle), radius*sin(angle), height


def line(m, mat, a, b, width):
    # Diamond cross section, visible from both sides of a rune.
    v = unit(minus(b, a))
    x = unit(cross(v, (0,0,1) if abs(v[2]) < .95 else (1,0,0)))
    y = cross(v, x)
    def edge(p, i):
        t = i*tau/4
        return tuple(c + width*(cos(t)*u + sin(t)*w) for c,u,w in zip(p,x,y))
    for j in range(4):
        m.quad(mat, edge(a,j), edge(a,j+1), edge(b,j+1), edge(b,j))


def crystal(m, radius, height, shell=False):
    def ring(i, sign):
        return point(tau*i/6 + sign*.095, radius, sign*height*(.31 + .08*(i%2)))
    for i in range(6):
        a,b,c,d = ring(i,-1),ring(i+1,-1),ring(i+1,1),ring(i,1)
        light = "Shell" if shell else "Ice"
        dark = "Shell" if shell else "Deep"
        m.parts[light].extend([(a,b,d), (d,c,(0,0,height))])
        m.parts[dark].extend([(b,c,d), (b,a,(0,0,-height))])
        if not shell:
            line(m, "Glint", a, d, .105)
            for v,tip in [(a,-height),(d,height)]:
                line(m, "Ice", v, (0,0,tip), .082)


# Rune paths on a 3x5 grid. Broken orbital arcs, four diamond stops per orbit.
RUNES = ("bhn/df", "amgco", "bn/gbfi", "akcm", "bgjnb", "aeikc", "bhn/ahc",
         "dmfn", "agocm", "bfhdb/hn", "aeim/ke", "agc/hno")
def orbit(m, level, mat):
    count = 16 + 4*level
    for i in range(count):
        a = i*tau/count
        def at(x,y):
            return point(a + x*.068, 10 + y*.51)
        glyph = "bfndb" if i%(count//4)==0 else RUNES[(i+level*3)%len(RUNES)]
        for stroke in glyph.split("/"):
            pts = [at(j%3-1,2-j//3) for j in (ord(c)-97 for c in stroke)]
            for p,q in zip(pts,pts[1:]):
                line(m,mat,p,q,.124)
        start = a + .103
        stop = a + tau/count - .103
        line(m,mat,point(start,10),point(stop,10),.073)
        if i%(count//4)==0:
            line(m,mat,at(0,2),at(0,3.35),.126)
        elif i%2:
            line(m,mat,at(-.42,-2.47),at(.42,-2.47),.074)


def models():
    for name, r, h in (("Heart",2.7,9.6),("Shell",4.1,11.8),("Mote",.42,.95)):
        m = Mesh()
        crystal(m,r,h,name=="Shell")
        yield name,m
    for i,color in enumerate(("Azure","Cyan","Silver")):
        for j,material in enumerate(("Latent",color)):
            m = Mesh()
            orbit(m,i,material)
            yield f"Band{i}{j}",m


def assets():
    for name, m in models():
        data = m.nif(label=b"IceProbe", materials={k:v[3] for k,v in COLORS.items()},
                     normal_map=b"Flat_n", transparent=name=="Shell")
        yield f"meshes/BingShuang/Magic/Probe{name}.nif",data
    for name, values in COLORS.items():
        yield f"textures/IceProbe/{name}.dds",texture(*values)


if __name__ == "__main__":
    for path, data in assets():
        print(path,len(data))
