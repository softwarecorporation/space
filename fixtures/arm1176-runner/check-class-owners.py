"""Offline: join original Sudoku external class relocations to 1A543a dylib extdefs."""
import argparse
import hashlib
from pathlib import Path
import struct


def tables(path, digest, filetype):
    raw=path.read_bytes()
    assert hashlib.sha256(raw).hexdigest()==digest, path
    magic,cpu,sub,kind,count=struct.unpack_from('<5I',raw)
    assert (magic,cpu,sub,kind)==(0xfeedface,12,6,filetype)
    def fields(fmt,pos): return struct.unpack_from('<'+fmt,raw,pos)
    pos=28; loads=[]; ids=[]
    for _ in range(count):
        cmd,size=fields('2I',pos)
        if cmd in (12,13):
            name,stamp,current,compat=fields('4I',pos+8)
            (ids if cmd==13 else loads).append((raw[pos+name:pos+size].split(b'\0')[0].decode(),stamp,current,compat))
        elif cmd==2:
            sym,nsyms,strings,strsize=fields('4I',pos+8)
        elif cmd==11:
            first,number,undef,nundef=fields('4I',pos+16)
            rel,nrel=fields('2I',pos+64)
        pos+=size
    def nlist(i):
        assert i<nsyms
        off,flags,sect,desc,value=fields('IBBHI',sym+12*i)
        name=raw[strings+off:raw.index(b'\0',strings+off,strings+strsize)].decode('ascii')
        return name,(flags,sect,desc,value)
    ext={}
    for i in range(first,first+number):
        name,entry=nlist(i)
        if name.startswith('.objc_class_name_'):
            assert name not in ext
            ext[name]=(i,entry)
    refs=[]
    if filetype==2:
        for i in range(nrel):
            va,word=fields('2I',rel+8*i)
            idx=word&0xffffff
            assert word>>24==12 and undef<=idx<undef+nundef
            name,(flags,sect,desc,val)=nlist(idx)
            if name.startswith('.objc_class_name_'):
                assert (flags,sect,val)==(1,0,0) and 1<=desc>>8<=len(loads)
                refs.append((va,idx,name,loads[(desc>>8)-1]))
    return ids,ext,refs


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('sudoku',type=Path)
    p.add_argument('owner_directory',type=Path,help='UIKit, Foundation, CoreFoundation and libobjc.A.dylib')
    a=p.parse_args()
    _,_,refs=tables(a.sudoku,'1e6599a692bf3882d40c321515d730ebca98e37cba80489ad44ffaffddf3624c',2)
    owners={}
    for lib,digest in (
            ('UIKit','83ef92748156d37ba344373b86c80b735d4473d4dc90cff38bf0b8beebb214a3'),
            ('Foundation','572af84d8c66991aa87083eb4d20cfa2fe94d755113a2baf2f01434f0681ac98'),
            ('CoreFoundation','4d8b048ae4a27763169213484ae3186fa293436d9f92deba1f177f256b0ae73c'),
            ('libobjc.A.dylib','a02e83d24ac4ecea35ff0d94df60647c3b33b8c8c48ade9df3c2581cd28db98d')):
        [identity],ext,_=tables(a.owner_directory/lib,digest,6)
        assert Path(identity[0]).name==lib
        owners[identity]=ext
    assert len(refs)==18 and len({name for _,_,name,_ in refs})==17  # includes the previously bound pool
    print('slot\tundef\tclass\towner\textdef\ttype/sect/desc/value')
    for va,idx,name,identity in refs:
        i,entry=owners[identity][name]  # exact install name, timestamp, current and compatibility
        assert entry==(3,0,0,0), (name,entry)  # N_EXT | N_ABS, no section, zero value
        print(f'{va:04x}\t{idx}\t{name[17:]}\t{Path(identity[0]).name}\t{i}\t3/0/0/0')


if __name__=='__main__': main()
