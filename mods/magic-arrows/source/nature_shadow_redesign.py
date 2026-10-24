"""Approved poison A flower bud and dark B solid night-wing, resource 0.10.0.

Closed authored solids in the existing Y=.07..57.94 attachment frame.
"""
import math
import shutil
from geometric_selected import write_textures as atlas
from geometry import Mesh, cross, sub, norm
from geometric_round03 import axial, collar, ridge
from redesign_geometry import loft, smooth_samples
from five_arrow_redesign import prism, profile_edge, normalize, audit_exported as audit_solids
from paths import BUILD

VERSION = '0.10.0'
KEYS = REMAINING = ('poison', 'dark')
LABELS = {'poison': '毒棘箭 · A 棘蕊', 'dark': '幽影箭 · B 夜翼'}
STAGE = 'nature-shadow-010/data'
ART = 'nature-shadow-010'


class Solid(Mesh):
    """Split normals and directional facet tones keep emissive solids dimensional."""
    def append(self, verts, faces):
        for face in faces:
            points = [verts[i] for i in face]
            n = norm(cross(sub(points[1],points[0]),sub(points[2],points[0])))
            shade = .38+.62*max(0,n[0]*.44-n[1]*.18+n[2]*.88)
            tile = min(15,max(0,round((shade-.30)/.70*15)))
            start = len(self.verts)
            self.verts.extend(points)
            self.uv.extend([((tile%4+.5)/4,(tile//4+.5)/4)]*len(points))
            self.tris.extend((start,start+j,start+j+1) for j in range(1,len(points)-1))


def faceted_prism(mesh, outline, depth, phase=0, bevel=.04, relief=.12, taper_tip=False):
    """Raise cap triangle centres before baking their actual new facet normals."""
    from five_arrow_redesign import tip_scale
    raw = Mesh()
    prism(raw,outline,depth,bevel=bevel,taper_tip=taper_tip)
    faces = []
    for tri in raw.tris:
        points = [raw.verts[i] for i in tri]
        sign = 1 if points[0][2]>0 else -1
        if all(abs(z-sign*depth*(tip_scale(y) if taper_tip else 1))<1e-7 for x,y,z in points):
            x,y,z = (sum(v[k] for v in points)/3 for k in range(3))
            index = len(raw.verts)
            raw.verts.append((x,y,z+sign*relief*(tip_scale(y) if taper_tip else 1)))
            a,b,c = tri
            faces.extend(((a,b,index),(b,c,index),(c,a,index)))
        else:
            faces.append(tri)
    co,si = math.cos(phase),math.sin(phase)
    mesh.append([(x*co-z*si,y,x*si+z*co) for x,y,z in raw.verts],faces)


def texture_path(key, part):
    return 'textures\\magicarrows\\nature-shadow010\\facets.dds'


def write_textures():
    atlas()
    dst = BUILD / STAGE / 'textures/magicarrows/nature-shadow010/facets.dds'
    dst.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(BUILD / 'geometric-selected-05/data/textures/magicarrows/geometric05/facets.dds', dst)


def shader_values(key, part):
    colors = {
        'poison': dict(head=(.035,.34,.28), accent=(.020,.23,.19),
                       edge=(.28,1,.84), shaft=(.012,.045,.046),
                       tail=(.020,.25,.21), trim=(.025,.060,.055)),
        'dark': dict(head=(.060,.038,.15), accent=(.11,.07,.24),
                     edge=(.40,.27,1), shaft=(.018,.014,.040),
                     tail=(.065,.040,.17), trim=(.040,.030,.065)),
    }
    return colors[key][part], 2.20 if part == 'edge' else 1.35


def bud(p):
    # Central thorn plus three separate cupped, ridged petals: real gaps and depth.
    axial(p['head'], [(.07,.022,0),(3.8,.47,0),(6.6,.65,0),(10.7,.35,0)], 4)
    for j in range(3):
        phase = j*math.tau/3
        co, si = math.cos(phase), math.sin(phase)
        samples = [(1.8+j*.30,.63,.025,.025),(3.2,1.22,.14,.36),
                   (5.5,1.72,.22,.75),(7.2,1.52,.24,.80),
                   (8.9,.84,.17,.45),(10.6,.36,.09,.14)]
        sections = smooth_samples([(y,r,t,w,0) for y,r,t,w in samples],3)
        loft(p['accent'], [(y,t,w,r*co,r*si,phase) for y,r,t,w,_ in sections], 4)
        for side in (-1,1):
            ridge(p['edge'], [(r*co-side*w*si,y,r*si+side*w*co)
                              for y,r,t,w,_ in sections], .025)
        ridge(p['head'], [((r+t)*co,y,(r+t)*si) for y,r,t,w,_ in sections], .045)
        # Small backward thorn at each calyx root.
        prism(p['accent'], [(.35,8.5),(.94,10.6),(.40,10.0)], .16, phase, .025)
    ridge(p['edge'], [(0,.15,.025),(.47,3.8,0),(.65,6.6,0),(.35,10.6,0)], .023)


def night_wing(p):
    # One contiguous closed profile: axial spear and swept wings joined at root.
    outline = [(0,.07),(.77,4.2),(.61,5.65),(2.35,2.6),(1.73,7.8),
               (.50,10.65),(-.50,10.65),(-1.70,8.0),(-2.35,3.25),
               (-.61,5.9),(-.77,4.2)]
    faceted_prism(p['head'],outline,.40,bevel=.065,relief=.13,taper_tip=True)
    profile_edge(p['edge'], outline[:6], .405, radius=.026, taper_tip=True)
    profile_edge(p['edge'], outline[6:]+[outline[0]], .405, radius=.026, taper_tip=True)
    # Raised central keel gives the blade volume in a ninety-degree side view.
    loft(p['accent'], [(.07,.018,.018,0,0,0),(4.2,.50,.66,0,0,0),
                       (7.9,.40,.56,0,0,0),(10.65,.28,.32,0,0,0)], 4)
    for sign in (-1,1):
        ridge(p['edge'], [(0,.16,sign*.03),(0,4.2,sign*.67),
                          (0,7.9,sign*.57),(0,10.5,sign*.33)], .025)


def tails(key, p):
    leaf = [(.30,47.8),(1.30,49.0),(2.48,49.7),(2.05,52.5),
            (1.05,54.6),(.30,55.7)]
    wing = [(.30,48.1),(2.42,49.0),(1.82,51.3),(1.45,51.65),
            (1.18,54.2),(.30,55.7)]
    for j in range(3):
        phase = j*math.tau/3
        outline = leaf if key == 'poison' else wing
        faceted_prism(p['tail'],outline,.15 if key=='poison' else .19,phase,relief=.12)
        profile_edge(p['edge'], outline[:5], .155 if key == 'poison' else .195,
                     phase, radius=.023)
        co, si = math.cos(phase), math.sin(phase)
        ridge(p['accent'], [(r*co-.18*si,y,r*si+.18*co)
                            for r,y in ((.32,55.5),(1.1,52.7),(2.42,49.75))], .045)


def generate(key):
    if key not in KEYS:
        raise ValueError(key)
    p = {name: Solid() for name in ('head','accent','edge','shaft','tail','trim')}
    (bud if key == 'poison' else night_wing)(p)
    tails(key,p)
    normalize(p, ('head','accent','edge'), 0,10.9,2.496)
    normalize(p, ('tail','accent','edge'), 46.5,57,2.685)
    axial(p['shaft'], [(10.5,.40,0),(46.2,.40,0),(57.25,.40,0)], 8 if key == 'poison' else 6)
    for y in (10.85,11.55,46.9,55.65,57.12):
        collar(p['trim'],y,.50,.38)
    if key == 'poison':
        vine = [(.43*math.cos(t),12+33*t/(math.tau*2),.43*math.sin(t))
                for t in [i*math.tau*2/96 for i in range(97)]]
        ridge(p['accent'],vine,.075)
        ridge(p['edge'],[(x*1.05,y,z*1.05) for x,y,z in vine],.018)
        for y,phase in ((23.0,.15),(39.0,math.pi)):
            prism(p['accent'],[(.36,y+1.0),(1.05,y-.2),(.77,y-.8),(.37,y)],.10,phase,.018)
    else:
        for phase in (0,math.pi):
            ridge(p['edge'],[(.39*math.cos(phase),y,.39*math.sin(phase))
                              for y in (12.1,46.2,55.8)],.025)
    for x in (-.24,.24):
        p['trim'].tube([(x,57.15,0),(x,57.94,0)],[.18,.12],8)
    return p


def audit_exported(key, nif):
    report = audit_solids(key,nif,poison_gap=False)
    head = next(s for s in nif.shapes if s.name.endswith('_head'))
    if key == 'poison':
        petals = next(s for s in nif.shapes if s.name.endswith('_accent'))
        assert max(math.hypot(x,z) for x,y,z in petals.verts if y<10.9)>2
        report['design'] = 'central thorn, three cupped petals, spiral vine and three leaf vanes'
    else:
        assert max(x for x,y,z in head.verts if 2<y<4)>2
        assert min(x for x,y,z in head.verts if 2<y<4)<-2
        report['design'] = 'contiguous asymmetric wing blade, raised keel and three angular vanes'
    return report


if __name__ == '__main__':
    write_textures()
    for key in KEYS:
        print(key,sum(len(p.tris) for p in generate(key).values()),'triangles')
