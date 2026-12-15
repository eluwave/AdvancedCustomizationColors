"""Build the 1.9.0 / ACC 2.1 palette and UMG overlay without reserializing blueprints."""
from pathlib import Path
import struct, subprocess, sys, shutil

b = Path('build').resolve()
pak, original, vanilla = map(lambda s: Path(s).resolve(), sys.argv[1:4])
product = Path('SAOFB/Content/Product')
source = b/'input'
stage = b/'stage'
# Accept either the original 2.1 pak or its extracted SAOFB tree.
if original.is_dir():
    source=original
else:
    subprocess.run([pak, original, '-Extract', source],check=True,stdout=subprocess.DEVNULL)

def live_preview(h,x):
    # UE4.17 ACC 2.1: append a native owner notification to the selection
    # callback, after its normal ExecuteUbergraph(634) sets ItemValue. Calling
    # the handler directly avoids ChangeEditMode's focus and panel teardown.
    count,table=struct.unpack_from('<ii',h,57)
    assert (count,table,len(h),len(x))==(263,17036,50532,190085)
    def script(index,expected):
        n,pos=struct.unpack_from('<qq',h,table+(index-1)*104+28)
        start=pos-len(h)
        vm,length=struct.unpack_from('<ii',x,start+24)
        assert (vm,length)==expected and n==length+44
        return bytearray(x[start+32:start+32+length])

    selected=script(61,(58,38))
    assert selected[-18:]==struct.pack('<BqBiBBBB',0x1b,207,0x1d,634,0x16,4,11,0x53)
    # EX_Context(GetOwnerView(), ItemEditModeChangedHandler(false, Decide, self)).
    # Serialized name/object refs expand to 12/8 bytes in the VM.
    call=struct.pack('<BqBBBBB',0x1b,491,0x28,0x24,0,0x17,0x16)
    code=struct.pack('<BBiBii',0x19,0x1c,-74,0x16,18,0)+call
    assert len(code)==29
    selected[-3:-3]=code

    # CreateSubItems runs on opening, before the grid forces its initial
    # selection. Snapshot ItemValue in the same persistent per-widget int
    # that OnDecided_Event already writes on every Enter (property 37).
    create=script(76,(207,127))
    decided=script(65,(76,48))
    assert decided[:10]==struct.pack('<BiBi',0x64,37,0,64)
    item_value=struct.pack('<Bq',0x21,253)
    get_value=struct.pack('<Bi',0x1c,-78)+item_value+bytes([0x16])
    assert get_value in script(70,(453,309))
    create[:0]=decided[:5]+get_value

    # Back's existing entry at VM offset 1576 jumps to the vanilla close.
    # Restore the confirmed value and refresh the character before that
    # jump. Never call SelectIndex here: it would trigger another preview.
    graph=script(45,(1584,1044))
    assert graph[-8:]==bytes.fromhex('06 0f 00 00 00 04 0b 53')
    setter=struct.pack('<Bi',0x1c,-85)+item_value
    assert setter+struct.pack('<BiB',0,34,0x16) in graph
    restore=setter+struct.pack('<BiB',0,37,0x16)
    graph[-8:-8]=restore+code
    # SetIntParameter = 32 VM bytes; owner notification = 41.
    end=1581+32+41
    assert graph[:5]==struct.pack('<Bi',0x4c,1581)
    # The grid caches CheckedState independently of the preview. Run the
    # old-mark clear on the persistent frame BEFORE overwriting property 37,
    # then check the delegate's actual index. Do not select or rebuild items.
    def mark(index,state):
        invoke=struct.pack('<BqBiBiBBB',0x1b,492,0,index,0x1d,0,0x24,state,0x16)
        return struct.pack('<BBiii',0x19,1,3,30,0)+invoke
    clear=mark(37,0)
    assert len(clear)==36
    graph[-3:-3]=clear
    struct.pack_into('<i',graph,1,end+52)
    assert decided[-8:]==struct.pack('<iBBBB',620,0x16,4,11,0x53)
    dispatch=struct.pack('<BqBiB',0x1b,207,0x1d,620,0x16)
    assert decided[-18:-3]==dispatch
    decided=dispatch[:10]+struct.pack('<iB',end,0x16)+decided[:-18]+mark(64,1)+decided[-3:]
    edits={45:(1584+73+52,graph),61:(58+41,selected),65:(76+52,decided),76:(207+32,create)}
    changes=[]
    for index,(vm,body) in edits.items():
        n,pos=struct.unpack_from('<qq',h,table+(index-1)*104+28)
        changes.append((pos,index,n,struct.pack('<ii',vm,len(body))+body))
    for pos,index,n,body in sorted(changes,reverse=True):
        start=pos-len(h)
        x[start+24:start+n-12]=body
    growth={i:len(body)+36-n for pos,i,n,body in changes}
    assert growth=={45:85,61:29,65:36,76:20}
    # Add the FName and UE4 name hashes, then relocate affected exports.
    name=b'ItemEditModeChangedHandler\0'
    record=struct.pack('<i',len(name))+name+bytes.fromhex('2e 11 ca 11')
    record+=struct.pack('<i',20)+b'SetItemCheckedState\0'+bytes.fromhex('97 ec 43 26')
    assert struct.unpack_from('<i',h,41)[0]==491 and name not in h
    for i in range(count):
        pos=table+i*104+28
        n,o=struct.unpack_from('<qq',h,pos)
        shift=sum(growth[j] for orig,j,_,_ in changes if orig<o)
        struct.pack_into('<qq',h,pos,n+growth.get(i+1,0),o+len(record)+shift)
    for pos in (24,41,61,69,73,117,165,169,189):
        fmt='<q' if pos==169 else '<i'
        delta=2 if pos in (41,117) else len(record)
        if pos==169: delta+=sum(growth.values())
        struct.pack_into(fmt,h,pos,struct.unpack_from(fmt,h,pos)[0]+delta)
    h[12668:12668]=record

def asset(rel, edits=None, stock=False):
    f=(vanilla if stock else source)/product/(rel+'.uasset')
    h=bytearray(f.read_bytes())
    x=bytearray(f.with_suffix('.uexp').read_bytes())
    def read(buf,pos):return struct.unpack_from('<i',buf,pos)[0]
    count,offset=struct.unpack_from('<ii',h,57)
    # Legacy mod serialization left an incorrect DependsOffset.
    if not stock: struct.pack_into('<i',h,73,offset+104*count)
    if rel.endswith('MeshVisualCustomizeData'):
        assert len(x)==1068370 and read(x,970008)==323
    for indices, changes in edits or []:
        for index in indices:
            assert 1<=index<=count
            size,pos=struct.unpack_from('<qq',h,offset+104*(index-1)+28)
            pos-=len(h)
            assert 0<=pos<=len(x)-size
            data=x[pos:pos+size]
            if rel.endswith('WBP_CoordinateWidget') and index==38:
                # Restore constrained TabList sizing. The ACC override allowed
                # its scrollbox to grow outside the equipment frame.
                flag=struct.pack('<qqiiBB',42,53,0,0,1,0)
                assert data.count(flag)==1
                data[data.index(flag)+24]=0
            for old,new,num in changes:
                key=struct.pack('<f',old)
                assert data.count(key)==num,(rel,index,old,data.count(key))
                data=data.replace(key,struct.pack('<f',new))
            x[pos:pos+size]=data
    if rel.endswith('WBP_CustomizeCollectionItem'):
        live_preview(h,x)
    out=stage/product/(rel+'.uasset')
    out.parent.mkdir(parents=True,exist_ok=True)
    out.write_bytes(h)
    out.with_suffix('.uexp').write_bytes(x)

for path in ('Asset/MeshVisualCustomize/MeshVisualCustomizeData','GameEvent/Character/Mob/MOB045/AVC_MOB045','UI/Actor/Customize/DA_AvatarCustomize'):
    asset(path)
asset('Character/Enemy/HM/EventAvatarEnemy/EAE_UCR034/AVC_EAE_UCR034',stock=True)
custom='UI/Widget/Customize/'
# Stock layout already has the desired scale and list sizes. ACC 2.1
# moved the height panel offscreen and gave it a negative width.
asset(custom+'WBP_CustomizeWidget',stock=True)
asset('UI/Widget/Coordinate/WBP_CoordinateWidget',[([11],[(-250,0,1),(-150,0,1),(.7,1,2)]),([36],[(1200,796,1)]),([38],[(80,32,1)]),([59,60,96,97],[(.7,1,2)])])
# 690 wide, 27 x 24 cells, ~21 units each side; 12 rows and 16 above/below.
asset(custom+'Parts/WBP_CustomizeCollectionItem',[
    ([104,116],[(19,20,2),(18,16,1)]),
    ([105],[(180,320,1)]),([117],[(700,320,1)]),
    ([220,221,222,223,245,246,250,251],[(701,321,1)])])
asset(custom+'Parts/WBP_CustomizeSubItem',[
    ([75,77,84,86],[(32,24,2),(4,0,1)]),
    ([78,87],[(36,24,2)]),([80,89],[(5,1,2)])],True)
# Both widget tree and cooked archetype. Keep the animation bindings intact.
asset(custom+'WBP_GenderSelectWidget',[([41,47],[(8,-4096,1)])],True)
from eye import extend
import os
extend(stage,os.environ.get('UASSETGUI','D:/Unreal Engine Debug/UAssetGUI.exe'))
out=Path('dist/SAOFB/Content/Paks/~mods').resolve()
out.mkdir(parents=True,exist_ok=True)
manifest=b/'files.txt'
files=sorted(stage.rglob('*.*'))
assert len(files)==18
manifest.write_text(''.join(f'"{p}" "../../../{p.relative_to(stage).as_posix()}"\n' for p in files))
target=out/'zzAdvancedCustomizationColors_99_P.pak'
subprocess.run([pak,target,'-create='+str(manifest)],check=True)
subprocess.run([pak,target,'-test'],check=True)
sig=Path(sys.argv[4]) if original.is_dir() else original.with_suffix('.sig')
shutil.copyfile(sig,target.with_suffix('.sig'))
