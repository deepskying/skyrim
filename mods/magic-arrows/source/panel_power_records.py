"""Reusable lesser power records. The original panel defaults to local 840."""
import struct
from plugin_records import sub
P=lambda fmt,*v:struct.pack('<'+fmt,*v)
Z=lambda s:s.encode('utf-8')+b'\0'
SPELL=0x01000840
EFFECT=0x01000841
def build(spell=SPELL, effect_id=EFFECT, prefix='MagicArrowsPanel', name='打开魔法箭工坊',
          description='打开装备、制作与设置面板。可收藏，无魔法消耗，可重复使用。',
          effect_text='打开魔法箭工坊面板。'):
    effect=bytearray(152)
    struct.pack_into('<I',effect,0,0x0C008E10)
    for offset in (12,16,68,88):struct.pack_into('<i',effect,offset,-1)
    struct.pack_into('<I',effect,64,1)
    struct.pack_into('<I',effect,80,1)
    struct.pack_into('<I',effect,140,2)
    m=sub(b'EDID',Z(prefix+'Effect'))+sub(b'FULL',Z(name))+sub(b'DATA',effect)+sub(b'DNAM',Z(effect_text))
    s=sub(b'EDID',Z(prefix+'Power'))+sub(b'OBND',bytes(12))+sub(b'FULL',Z(name))+sub(b'ETYP',P('I',0x25BEE))
    s+=sub(b'DESC',Z(description))
    s+=sub(b'SPIT',P('IIIfIIffI',0,0xB00001,3,0,1,0,0,0,0))+sub(b'EFID',P('I',effect_id))+sub(b'EFIT',P('fII',0,0,0))
    return [(b'MGEF',[dict(sig=b'MGEF',form=effect_id,version=44,data=m)]),(b'SPEL',[dict(sig=b'SPEL',form=spell,version=44,data=s)])]
