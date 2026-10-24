"""Patch only four existing FULL subrecords; retain every identity and other byte."""
import hashlib
import json
import struct
from paths import DATA, BUILD
from plugin_records import records, subrecords, sub

NAMES = {0xA30:'毒棘箭',0xA31:'毒棘箭',0xA70:'幽影箭',0xA71:'幽影箭'}
OLD = {0xA30:'蛇牙箭',0xA31:'蛇牙箭',0xA70:'影镰箭',0xA71:'影镰箭'}


def patch(source):
    changed = []
    def walk(data):
        out = bytearray()
        pos = 0
        while pos < len(data):
            sig,size = struct.unpack_from('<4sI',data,pos)
            if sig == b'GRUP':
                assert size>=24 and pos+size<=len(data)
                header = bytearray(data[pos:pos+24])
                body = walk(data[pos+24:pos+size])
                struct.pack_into('<I',header,4,len(body)+24)
                out.extend(header+body)
                pos += size
                continue
            header = bytearray(data[pos:pos+24])
            assert len(header)==24 and pos+24+size<=len(data)
            body = data[pos+24:pos+24+size]
            flags,fid = struct.unpack_from('<II',header,8)
            local = fid & 0xffffff
            if local in NAMES:
                assert sig in (b'AMMO',b'PROJ') and not flags&0x40000
                parts = list(subrecords(body))
                name = next(v.rstrip(b'\0').decode('utf-8') for k,v in parts if k==b'FULL')
                assert name.startswith((OLD[local],NAMES[local]))
                new_name = NAMES[local]+name[len(OLD[local]):] if name.startswith(OLD[local]) else name
                body = b''.join(sub(k,new_name.encode('utf-8')+b'\0' if k==b'FULL' else v) for k,v in parts)
                changed.append(local)
                struct.pack_into('<I',header,4,len(body))
            out.extend(header+body)
            pos += 24+size
        assert pos==len(data)
        return bytes(out)
    result = walk(source)
    assert set(changed)==set(NAMES) and len(changed)==4
    return result


def main():
    path = DATA/'MagicArrows.esp'
    before = list(records(path))
    original = path.read_bytes()
    result = patch(original)
    candidate = BUILD/'MagicArrows-name-check.esp'
    candidate.write_bytes(result)
    after = list(records(candidate))
    assert len(before)==len(after)==587
    for a,b in zip(before,after):
        assert {k:v for k,v in a.items() if k!='data'}=={k:v for k,v in b.items() if k!='data'}
        if a['form']&0xffffff in NAMES:
            assert [(k,v) for k,v in subrecords(a['data']) if k!=b'FULL']==[(k,v) for k,v in subrecords(b['data']) if k!=b'FULL']
        else:
            assert a==b
    path.write_bytes(result)
    history = BUILD/'nature-shadow-name-patch.json'
    old = json.loads(history.read_text(encoding='utf-8')) if history.exists() else {}
    report = dict(version='0.10.0',records_preserved=len(after),renamed_local_ids=[hex(x) for x in NAMES],
                  original_sha256=old.get('original_sha256',hashlib.sha256(original).hexdigest()),
                  sha256=hashlib.sha256(result).hexdigest(),only_full_subrecords_changed=True)
    history.write_text(json.dumps(report,indent=2),encoding='utf-8')
    print(json.dumps(report,indent=2))


if __name__=='__main__':
    main()
