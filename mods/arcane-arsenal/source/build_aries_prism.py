"""Aries-only draw particles. Use the finished 0.54.0 meshes as the baseline."""
import argparse
import math
import struct
import sys
from pathlib import Path

from build_prism_particles import DATA, MESH, THEMES, texture
from nif_blocks import NifBlocks
from release_assets import ROOT, runtime_paths

BASE = ROOT/'build/before-0.55.0/data'
BOWS = {MESH/f'aries{color}.nif':color for color in THEMES}
SCRIPT = Path('scripts/AARedDrawFX.pex')
# Relative to Bow_MidBone, then lower and upper limb joints.
CHAINS = ((5,), (5,9), (5,9,10), (5,12), (5,12), (5,12,13))


def local_axis(n, chain, vector):
    for index in chain:
        b = n.blocks[index][1]
        matrix = struct.unpack_from('<9f',b,28)
        vector = tuple(sum(matrix[3*r+c]*vector[r] for r in range(3)) for c in range(3))
    return tuple(x/math.hypot(*vector) for x in vector)


def tune(n, color):
    dust, shard, flash = THEMES[color][:3]
    duration, spread = dict(red=(.67,.075), green=(1.02,.15),
                            blue=(.83,.055), purple=(.92,.19))[color]
    assert len(n.blocks)==129
    for j,chain in enumerate(CHAINS):
        i = 33+16*j
        def patch(delta,kind,offset,fmt,*args):
            name,raw = n.blocks[i+delta]
            assert name==kind
            b = bytearray(raw)
            struct.pack_into('<'+fmt,b,offset,*args)
            n.blocks[i+delta] = name,bytes(b)

        assert n.strings[struct.unpack_from('<I',n.blocks[i][1])[0]]==f'AAAriesDust{j}'.encode()
        side = 1 if j>=3 else -1
        if j==0:
            # Release-only spray on the central bone, just above the grip.
            patch(0,'NiNode',16,'3f',.4,5,-2.48)
            layer,tint,rate,life,radius,power = 'd',flash,68,.21,.93,1.95
            axis,velocity,cone = (0,1,0),32,math.pi
        elif j==3:
            layer,tint,rate,life,radius,power = 'g',flash,3.4,.36,1.68,2.1
            axis,velocity,cone = (0,-1,0),5,.78
        elif j in (1,4):
            layer,tint,rate,life,radius,power = 'c',shard,5.4,.81,.94,1.65
            axis,velocity,cone = (-.15,-side,0),9,.44
        else:
            # Aim along the limb toward the arrow rest, stopping short of the sightline.
            layer,tint,rate,life,radius,power = 'd',dust,19/duration,duration,.83,1.6
            axis,velocity,cone = (-.08,-side,0),30/duration,spread
        x,y,z = local_axis(n,chain,axis)
        h = math.hypot(x,y)
        patch(0,'NiNode',28,'9f',-y/h,-x*z/h,x,x/h,-y*z/h,y,0,h,z)
        patch(3,'NiParticleSystem',84,'f',52)
        patch(6,'NiFloatInterpolator',0,'f',rate)
        kind,b = n.blocks[i+8]
        assert kind=='BSEffectShaderProperty' and len(b)==88+struct.unpack_from('<I',b,36)[0]
        path = texture(layer).as_posix().replace('/','\\').encode('ascii')
        n.blocks[i+8] = kind,b[:36]+struct.pack('<I',len(path))+path+b[-48:]
        patch(8,kind,-28,'3f',*tint)
        patch(8,kind,-12,'f',power)
        patch(11,'NiPSysBoxEmitter',13,'4f',velocity,velocity*.1,0,cone)
        patch(11,'NiPSysBoxEmitter',53,'4f',radius,radius*.3,life,life*.1)
        patch(11,'NiPSysBoxEmitter',73,'3f',3,3,3)
        patch(12,'BSPSysSimpleColorModifier',13,'6f',.12,.62,.04,.15,.64,.96)
        patch(12,'BSPSysSimpleColorModifier',37,'12f',1,1,1,0,1,1,1,1,.86,.74,1,0)
        patch(15,'NiPSysGrowFadeModifier',13,'f',life*.12)
        patch(15,'NiPSysGrowFadeModifier',19,'f',life*.38)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--apply',action='store_true')
    apply = parser.parse_args().apply
    sys.path.insert(0,str(ROOT.parents[1]/'reference/bow-tools/blender-4.5.13-windows-x64/portable/scripts/addons/io_scene_nifly'))
    from pyn.pynifly import NifFile
    assets = runtime_paths()
    assert len(assets)==249
    for path in assets:
        rel = path.relative_to(DATA)
        if rel not in BOWS and rel!=SCRIPT:
            assert path.read_bytes()==(BASE/rel).read_bytes(),rel
    for rel,color in BOWS.items():
        old,n = NifBlocks(BASE/rel),NifBlocks(BASE/rel)
        tune(n,color)
        path = DATA/rel
        if apply:
            assert NifBlocks(path).blocks in (old.blocks,n.blocks)
            n.save(path)
        actual = NifBlocks(path)
        assert actual.blocks==n.blocks and actual.strings==old.strings
        assert actual.blocks[:33]==old.blocks[:33]
        for i in range(33,129,16):
            assert actual.blocks[i][1][64:]==old.blocks[i][1][64:]
            assert (DATA/actual.blocks[i+8][1][40:-48].decode().replace('\\','/')).is_file()
            rate = struct.unpack_from('<f',actual.blocks[i+6][1])[0]
            life = struct.unpack_from('<f',actual.blocks[i+11][1],61)[0]
            assert rate*life*1.1 < struct.unpack_from('<H',actual.blocks[i+2][1],4)[0]
        native = NifFile(str(path))
        assert native.shapes and not NifFile.message_log()
    pex = (DATA/SCRIPT).read_bytes()
    assert all(s in pex for s in (b'SyncAries',b'arrowRelease',b'bowDrawn',b'bowReset'))
    print('Verified four Aries models, 24 systems, draw script and 244 unchanged assets.')


if __name__=='__main__':
    main()
