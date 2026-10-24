"""Sculpted solid ghost flame matched to the approved October-24 illustration.

Sweep actual biconvex volumes along curled spines, rather than extruding a card.
"""
import math
import struct
from geometry import Mesh, cross, sub, norm
from geometric_round03 import axial, collar, ridge
from five_arrow_redesign import normalize, audit_exported as audit_solids
from paths import BUILD

VERSION = '0.11.0'
KEYS = REMAINING = ('dark',)
LABELS = {'dark':'幽影箭 · 幽焰尖刺'}
STAGE = 'shadow-ghostflame011/data'
ART = 'shadow-ghostflame011'


class Solid(Mesh):
    """Shared surface normals and a continuous baked-light ramp for flowing solids."""
    def append(self,verts,faces):
        first_vertex,first_tri=len(self.verts),len(self.tris)
        super().append(verts,faces)
        sums=[(0,0,0) for _ in verts]
        for triangle in self.tris[first_tri:]:
            a,b,c=(self.verts[i] for i in triangle)
            normal=cross(sub(b,a),sub(c,a))
            for i in triangle:
                k=i-first_vertex
                sums[k]=tuple(x+y for x,y in zip(sums[k],normal))
        for k,normal in enumerate(sums):
            n=norm(normal)
            light=max(0,min(1,n[0]*.44-n[1]*.18+n[2]*.88))
            # A continuous one-dimensional UV ramp avoids atlas tile interpolation.
            self.uv[first_vertex+k]=(.12+.86*light,.5)


def texture_path(key, part):
    return 'textures\\magicarrows\\ghostflame011\\facets.dds'


def write_textures():
    dest = BUILD/STAGE/'textures/magicarrows/ghostflame011/facets.dds'
    dest.parent.mkdir(parents=True,exist_ok=True)
    width,height=256,4
    rgba=bytearray()
    for y in range(height):
        for x in range(width):
            linear=.035+.965*x/(width-1)
            value=round(255*(1.055*linear**(1/2.4)-.055))
            rgba.extend((value,value,value,255))
    pack=lambda *values:struct.pack('<'+'I'*len(values),*values)
    header=pack(124,0x100f,height,width,width*4,0,1)+pack(*([0]*11))
    header+=pack(32,0x41,0,32,255,65280,16711680,4278190080)+pack(4096,0,0,0,0)
    dest.write_bytes(b'DDS '+header+rgba)


def shader_values(key, part):
    assert key=='dark'
    colors = dict(head=(.16,.13,.65),accent=(.065,.045,.25),
                  tail=(.16,.12,.66),shaft=(.020,.018,.065),
                  trim=(.035,.030,.080),edge=(.45,.50,1))
    return colors[part], 2.35 if part=='edge' else 1.55 if part in ('head','tail') else 1.35


def sections(controls, steps=5):
    """Catmull-Rom positions and linear positive radii avoid pinched overshoots."""
    result = []
    for i in range(len(controls)-1):
        a,b,c,d = (controls[max(i-1,0)],controls[i],controls[i+1],controls[min(i+2,len(controls)-1)])
        for j in range(steps):
            t = j/steps
            pos = [.5*(2*b[k]+(-a[k]+c[k])*t+(2*a[k]-5*b[k]+4*c[k]-d[k])*t*t+
                       (-a[k]+3*b[k]-3*c[k]+d[k])*t*t*t) for k in range(3)]
            result.append((*pos,*(b[k]+(c[k]-b[k])*t for k in range(3,6))))
    return result+[controls[-1]]


def flame(body, edges, controls, phase=0, sides=10, seam=.025):
    """Closed curled blade, with raised longitudinal light ridges in actual 3D."""
    samples = sections(controls)
    vertices,faces = [],[]
    front,back,crest = [],[],[]
    co,si = math.cos(phase),math.sin(phase)
    def rotate(v):
        x,y,z=v
        return (x*co-z*si,y,x*si+z*co)
    for i,s in enumerate(samples):
        centre = s[:3]
        tangent = norm(sub(samples[min(i+1,len(samples)-1)][:3],samples[max(i-1,0)][:3]))
        if i==0 and abs(centre[1]-.07)<1e-8:
            tangent = (0,1,0)  # The calibrated main tip cap lies exactly at Y=.07.
        a = norm(cross(tangent,(0,0,1)))
        b = cross(tangent,a)
        width,depth,twist = s[3:]
        for j in range(sides):
            angle = j*math.tau/sides+twist
            # Slight lobing forms sculpted flame facets while retaining solid volume.
            flute = 1+.07*math.sin(angle*3+i*.13)
            v = tuple(centre[k]+a[k]*math.cos(angle)*width*flute+
                      b[k]*math.sin(angle)*depth*flute for k in range(3))
            vertices.append(rotate(v))
        # Trace only two narrow longitudinal highlights, not the entire silhouette.
        for line,angle in ((front,math.pi*.34),(back,math.pi*1.34),(crest,math.pi*.66)):
            angle += twist
            flute = 1+.07*math.sin(angle*3+i*.13)
            line.append(rotate(tuple(centre[k]+a[k]*math.cos(angle)*width*flute+
                                     b[k]*math.sin(angle)*depth*flute for k in range(3))))
        if i:
            for j in range(sides):
                p=(i-1)*sides+j;q=(i-1)*sides+(j+1)%sides
                faces.append((p,q,q+sides,p+sides))
    faces.extend((tuple(range(sides-1,-1,-1)),tuple((len(samples)-1)*sides+j for j in range(sides))))
    body.append(vertices,faces)
    if seam:
        for points in (front,back,crest):
            # Taper highlights with each flame point, avoiding bulbous seam ends.
            radii=[min(seam,max(.006,min(s[3],s[4])*.18)) for s in samples]
            edges.tube(points,radii,5)


def head(p):
    # Long central spear: broad at the root, tight spine and asymmetric subtle S bend.
    flame(p['head'],p['edge'],[
        (0,.07,0,.018,.018,0),(0,.8,0,.12,.10,0),
        (.06,2.8,.03,.38,.26,.06),(.22,4.8,.08,.70,.42,.13),
        (.02,6.6,.03,.84,.49,.04),(-.10,8.3,-.02,.72,.43,-.10),
        (0,10.55,0,.38,.32,0)],seam=.042)
    # Two opposite, unequal curls: wide root -> arched outer body -> backward tip.
    for sign,dy,phase in ((1,0,.02),(-1,.45,-.12)):
        flame(p['head'],p['edge'],[
            (sign*.24,10.45,0,.30,.25,0),
            (sign*.67,9.0,.02,.48,.30,.06),
            (sign*1.35,7.35,.10,.48,.29,.14),
            (sign*1.98,6.85+dy,.12,.36,.22,.23),
            (sign*2.18,7.35+dy,.10,.17,.13,.30),
            (sign*2.02,8.25+dy,.04,.018,.018,.36)],phase,seam=.032)
    # Short third lick curls from the back of the calyx, as in the approved sheet.
    flame(p['accent'],p['edge'],[
        (.18,10.55,-.13,.22,.18,0),(.65,10.0,-.18,.34,.21,.1),
        (.92,9.15,-.20,.24,.16,.2),(1.1,9.6,-.2,.018,.018,.3)],.7,seam=.018)


def tail(p):
    # Three swept S-curve flames; free points face the nock, not the arrowhead.
    for j in range(3):
        phase = j*math.tau/3
        flame(p['tail'],p['edge'],[
            (.33,47.4,0,.13,.13,0),(.74,49.0,.03,.33,.20,.04),
            (1.68,50.6,.14,.54,.27,.15),(1.80,52.1,.04,.47,.24,.34),
            (1.52,53.7,-.17,.27,.18,.48),(2.35,55.4,-.24,.10,.08,.58),
            (2.60,56.25,-.21,.018,.018,.63)],phase,seam=.022)


def generate(key):
    assert key=='dark'
    p = {name:Solid() for name in ('head','accent','edge','shaft','tail','trim')}
    head(p)
    tail(p)
    normalize(p,('head','accent','edge'),0,11.2,2.496)
    normalize(p,('tail','edge'),46.5,57,2.685)
    axial(p['shaft'],[(10.5,.40,0),(46.2,.40,0),(57.25,.40,0)],10)
    # A single low, luminous coil winds continuously over the straight shaft.
    points=[(.405*math.cos(a),11.7+34.7*t,.405*math.sin(a))
            for t in [i/160 for i in range(161)] for a in [t*math.tau*2.5]]
    ridge(p['accent'],points,.055)
    ridge(p['edge'],[(x*1.08,y,z*1.08) for x,y,z in points],.018)
    for y,r,length in ((10.75,.55,.45),(11.4,.49,.20),(46.8,.51,.38),(56.5,.48,.25),(57.1,.49,.34)):
        collar(p['trim'],y,r,length,10)
    for x in (-.24,.24):
        p['trim'].tube([(x,57.15,0),(x,57.94,0)],[.18,.12],8)
    return p


def audit_exported(key,nif):
    report = audit_solids(key,nif,poison_gap=False)
    body = next(s for s in nif.shapes if s.name.endswith('_head'))
    # Real depth is required throughout the curls and main spear, not only at root.
    assert max(z for x,y,z in body.verts if 3<y<9)-min(z for x,y,z in body.verts if 3<y<9)>.7
    assert max(abs(x) for x,y,z in body.verts if 6<y<9)>2
    report['design']='long solid spear, two unequal returning curls, short calyx lick, three twisted flame tails'
    return report


if __name__=='__main__':
    write_textures()
    print('dark',sum(len(s.tris) for s in generate('dark').values()),'triangles')
