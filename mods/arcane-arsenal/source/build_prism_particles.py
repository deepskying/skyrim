"""Build the 0.54.0 particle pass on finished NIFs, after material tuning."""
import argparse
import hashlib
import json
import math
import struct
import sys
from pathlib import Path

from nif_blocks import NifBlocks
from release_assets import ROOT, runtime_paths

DATA = ROOT / 'data'
BASE = ROOT / 'build/before-0.54.0'
MESH = Path('meshes/weapons/arcanearsenal')
TEX = Path('textures/weapons/arcanearsenal')
# Dust, shard, glint tints, then speed, cone angle, lifetime scale and anchor order.
THEMES = {
    'red': ((1,.085,.13), (1,.27,.19), (1,.64,.32), 4.1,.45,.82, 'dcgdcd'),
    'green': ((.07,1,.51), (.33,1,.66), (.72,1,.58), 1.75,1.28,1.24,'dcdgdc'),
    'blue': ((.08,.48,1), (.25,.83,1), (.69,.94,1), 2.8,.58,.96,'cdcdgd'),
    'purple': ((.54,.09,1), (.88,.26,1), (.97,.61,1), 2.1,1.5,1.1,'dcgdcd'),
}
# Radius, emission rate, lifetime, shader multiplier, grow and fade fractions.
LAYERS = {
    'd': ('dust', .52, 6.3, 1.04, 1.12, .16, .46),
    'c': ('crystal', .73, 1.65, 1.18, 1.42, .22, .38),
    'g': ('glint', 1.32, .93, .34, 1.8, .13, .72),
}
TARGETS = {MESH / f'greatsword3{color}.nif': color for color in THEMES}


def texture(layer):
    return TEX / f'aa_prism_{LAYERS[layer][0]}.dds'


def opacity(layer, x, y):
    r2 = x*x + y*y
    halo = math.exp(-6*r2)
    if layer == 'd':
        return .74*math.exp(-29*r2) + .24*halo
    if layer == 'g':
        # Four tapered rays, with a slightly longer vertical axis.
        u, v = abs(x)*1.24, abs(y)
        rays = max(0, 1-u-v-14*u*v)
        return .8*rays + .48*math.exp(-48*r2) + .16*halo
    # Slanted, asymmetric crystal with a bright ridge and translucent facets.
    u = x - .23*y
    edge = abs(u)/.43 + abs(y)/(.84 if y > 0 else .65)
    facet = (.72 if u < 0 else .36) + (.12 if y > .35*u else 0)
    ridge = .36*math.exp(-580*u*u)
    return .13*halo + min(1,max(0,(1-edge)*9))*(facet+ridge)


def atlas(layer):
    # The existing NiPSysData selects a tile from a 4x4 atlas.
    size = 256
    header = struct.pack('<31I',124,0x100f,size,size,size*4,0,1,*([0]*11),
                         32,0x41,0,32,0xff0000,0xff00,0xff,0xff000000,0x1000,0,0,0,0)
    tile = bytearray()
    for j in range(64):
        row = bytearray()
        for i in range(64):
            a = opacity(layer, (i-31.5)/31, (j-31.5)/31)
            row.extend((255,255,255,round(255*min(1,a))))
        tile.extend(row*4)
    return b'DDS '+header+tile*4


def tune(n, color):
    dust, crystal, glint, speed, spread, duration, order = THEMES[color]
    systems = [i for i,(kind,_) in enumerate(n.blocks) if kind=='NiParticleSystem']
    assert systems == list(range(21,114,16)) and len(n.blocks)==114
    typical = 0
    for j,(i,layer) in enumerate(zip(systems,order,strict=True)):
        def patch(delta, kind, offset, fmt, *values):
            name, raw = n.blocks[i+delta]
            assert name == kind
            b = bytearray(raw)
            struct.pack_into('<'+fmt,b,offset,*values)
            n.blocks[i+delta] = name,bytes(b)

        _, radius, rate, life, power, grow, fade = LAYERS[layer]
        tint = dict(d=dust,c=crystal,g=glint)[layer]
        if layer != 'g':
            life *= duration
            rate *= (1 + (j-2.5)*.035)/duration
        velocity = speed * dict(d=1,c=.64,g=.18)[layer]
        typical += rate*life
        assert rate*life*1.25 < struct.unpack_from('<H',n.blocks[i-1][1],4)[0]
        patch(3,'NiFloatInterpolator',0,'f',rate)
        kind,shader = n.blocks[i+5]
        assert kind=='BSEffectShaderProperty' and len(shader)==88+struct.unpack_from('<I',shader,36)[0]
        path = str(texture(layer)).replace('/','\\').encode('ascii')
        n.blocks[i+5] = kind,shader[:36]+struct.pack('<I',len(path))+path+shader[-48:]
        patch(5,kind,-28,'3f',*tint)
        patch(5,kind,-12,'f',power)
        # Existing emitter axes all point toward the tip in local space.
        reverse = color=='blue' or (color=='purple' and j%2)
        angle = math.pi if reverse else 0
        patch(8,'NiPSysBoxEmitter',13,'4f',velocity,velocity*.36,angle,spread)
        patch(8,'NiPSysBoxEmitter',53,'4f',radius,radius*.36,life,life*.21)
        patch(8,'NiPSysBoxEmitter',73,'3f',3.6,3.6,4.8 if layer=='g' else 2.4)
        # RGB is multiplied by the shader tint. Fade toward a saturated cool/warm tail.
        tail = (.97,.48,.37) if color=='red' else (.55,.85,1)
        patch(9,'BSPSysSimpleColorModifier',13,'6f',grow,1-fade,.05,grow,1-fade,.96)
        patch(9,'BSPSysSimpleColorModifier',37,'12f',1,1,1,0,1,1,1,1,*tail,0)
        patch(12,'NiPSysGrowFadeModifier',13,'f',life*grow)
        patch(12,'NiPSysGrowFadeModifier',19,'f',life*fade)
    return round(typical,2)


def verify_model(path, old, expected):
    from pyn.pynifly import NifFile
    actual = NifBlocks(path)
    assert actual.blocks == expected.blocks and actual.strings == old.strings
    allowed = {'NiFloatInterpolator','BSEffectShaderProperty','NiPSysBoxEmitter',
               'BSPSysSimpleColorModifier','NiPSysGrowFadeModifier'}
    for (kind,raw),(name,b) in zip(old.blocks,actual.blocks,strict=True):
        assert name==kind and (kind in allowed or raw==b)
        if kind=='BSEffectShaderProperty':
            assert (DATA/b[40:-48].decode().replace('\\','/')).is_file()
        if kind=='NiPSysBoxEmitter':
            assert raw[69:73]==b[69:73]
    native = NifFile(str(path))
    assert not NifFile.message_log() and len(native.shapes)==2, path


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--apply',action='store_true')
    apply = parser.parse_args().apply
    sys.path.insert(0,str(ROOT.parents[1]/'reference/bow-tools/blender-4.5.13-windows-x64/portable/scripts/addons/io_scene_nifly'))
    manifest = json.loads((BASE/'manifest.json').read_text())
    assets = {p.relative_to(DATA) for p in runtime_paths()}
    original = set(map(Path,manifest))
    added = set(map(texture,LAYERS))
    assert len(original)==246 and assets in (original,original|added)
    for rel in original:
        assert hashlib.sha256((BASE/'data'/rel).read_bytes()).hexdigest()==manifest[rel.as_posix()]
        if rel not in TARGETS:
            assert (DATA/rel).read_bytes()==(BASE/'data'/rel).read_bytes(),rel
    for layer in LAYERS:
        dest = DATA/texture(layer)
        if apply:
            dest.write_bytes(atlas(layer))
        assert dest.read_bytes()==atlas(layer)
    counts = {}
    for rel,color in TARGETS.items():
        source = BASE/'data'/rel
        old, expected = NifBlocks(source), NifBlocks(source)
        counts[color] = tune(expected,color)
        if apply:
            assert NifBlocks(DATA/rel).blocks in (old.blocks,expected.blocks)
            expected.save(DATA/rel)
        verify_model(DATA/rel,old,expected)
    assert len(runtime_paths())==249
    print('Verified 4 native NIFs, 3 atlases, 242 unchanged files. Estimated live particles:',counts)


if __name__=='__main__':
    main()
