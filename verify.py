import json,subprocess,sys
from pathlib import Path
out=Path('build').resolve()
import struct
# Normalize only the old mod's stale DependsOffset for UAssetGUI.
src=next((out/'input').rglob('MeshVisualCustomizeData.uasset'))
ref=out/src.name
header=bytearray(src.read_bytes())
count,offset=struct.unpack_from('<ii',header,57)
struct.pack_into('<i',header,73,offset+104*count)
ref.write_bytes(header)
ref.with_suffix('.uexp').write_bytes(src.with_suffix('.uexp').read_bytes())
original=out/'mMeshVisualCustomizeData.json'
original.unlink(missing_ok=True)
subprocess.run([sys.argv[1],'tojson',ref,original,'VER_UE4_17'],check=True)
for f in (out/'stage').rglob('*.uasset'):
 target=out/('check'+f.stem+'.json')
 target.unlink(missing_ok=True)
 subprocess.run([sys.argv[1],'tojson',f,target,'VER_UE4_17'],check=True)
 exports=json.loads(target.read_bytes())['Exports']
 assert all('RawExport' not in e['$type'] for e in exports)
 if f.stem=='MeshVisualCustomizeData':
  def values(e):return {p['Name']:p['Value'] for p in e['Data']}
  a=values(exports[0])
  old=values(json.loads((out/'mMeshVisualCustomizeData.json').read_bytes())['Exports'][0])
  from eye import prop
  import copy
  from eye import ROWS
  assert [r[0] for r in ROWS]==["EyeMakeup","EyeWhites"]
  assert len(a['color_patterns'])==323 and len(a['color_palettes'])==18+len(ROWS)
  for key,param,group,source,part,template in reversed(ROWS):
   palette=a['color_palettes'].pop()
   expect=copy.deepcopy(a['color_palettes'][0])
   prop(expect,'tag')['Value']=key+'00'
   prop(expect,'parameter_names')['Value'][0]['Value']=param
   assert palette==expect
   meshes=prop(a['mesh_type_entries'][group],'meshes')['Value']
   for mesh in meshes:
    entries=prop(mesh,'customize_entries')['Value']
    added=entries.pop()
    expect=copy.deepcopy(entries[source])
    prop(expect,'part')['Value']=part
    prop(expect,'color_palette_tag')['Value']=key+'00'
    if key=='EyeWhites':
     slots=prop(added,'material_indices')['Value']
     assert [slot['Value'] for slot in slots]==[1,2]
     prop(expect,'material_indices')['Value']=slots
    assert added==expect
   print(key,param,len(meshes))
  from eye import NPC_MESHES
  for group,(base,count) in enumerate(((70,45),(59,10))):
   meshes=prop(a['mesh_type_entries'][group],'meshes')['Value']
   assert len(meshes)==base+count
   names=[prop(m,'mesh_name')['Value'] for m in meshes]
   assert len(set(names))==len(names) and tuple(names[base:])==NPC_MESHES[group]
   for mesh in meshes[base:]:
    entries=prop(mesh,'customize_entries')['Value']
    assert [prop(e,'color_palette_tag')['Value'] for e in entries]==(
     ['skin_color','Eyebrow00','Eye00','Eye00','Lip00','Cheek00'] if group else ['HairBase00','HairMesh00'])
    assert [[v['Value'] for v in prop(e,'material_indices')['Value']] for e in entries]==(
     [[0],[3],[1],[2],[0],[0]] if group else [[0],[0]])
   del meshes[base:]
  assert a==old
 if f.stem=='DA_AvatarCustomize':
  from eye import prop,ROWS
  pages=exports[0]['Data'][0]['Value']
  items=prop(next(p for p in pages if prop(p,'UID')['Value']=='Color'),'Items')['Value']
  for key,param,group,source,part,template in reversed(ROWS):
   row=items.pop()
   assert prop(row,'UID')['Value']=='ACC_'+key+'Color'
   assert prop(row,'hidden')['Value'] is True
   assert prop(row,'RoleParams')['Value'][0]['Value']==('Makeup' if group else 'HairBase')
   assert prop(row,'MaxValue')['Value']==322
   assert f'"ACC_{key}Color","{key}00"' in Path('eye.hpp').read_text()
  assert pages==json.loads((out/'original-DA_AvatarCustomize.json').read_bytes())['Exports'][0]['Data'][0]['Value']
 def offsets(index):
  layout=next(z for z in exports[index-1]['Data'] if z['Name']=='LayoutData')
  return {z['Name']:z['Value'] for z in layout['Value'][0]['Value']}
 if f.stem=='WBP_CoordinateWidget':
  assert next(z['Value'] for z in exports[37]['Data'] if z['Name']=='bAutoSize') is False
  assert offsets(36)['Bottom']-offsets(38)['Top']-offsets(38)['Bottom']>=6*56+321
 if f.stem=='WBP_CustomizeCollectionItem':
  def entry(name):
   code=next(e['ScriptBytecode'] for e in exports if e['ObjectName']==name)
   call=next(t for t in code if 'VirtualFunctionName' in t)
   assert call['VirtualFunctionName']=='ExecuteUbergraph_WBP_CustomizeCollectionItem'
   return call['Parameters'][0]['Value']
  graph=exports[44]['ScriptBytecode']
  assert entry('OnDecided_Event')==graph[0]['PushingAddress']==1654
  assert 'EX_Return' in graph[-2]['$type']
  assert entry('OnCanceled_Event')==1576 and entry('OnSelectedIndexChanged_Event')==634
  event=exports[60]
  assert event['ScriptBytecodeSize']==99
  ctx=event['ScriptBytecode'][-3]
  assert ctx['ObjectExpression']==graph[65]['AssignmentExpression'] and ctx['Offset']==18
  call=ctx['ContextExpression']
  assert call['VirtualFunctionName']=='ItemEditModeChangedHandler'
  assert call['Parameters']==graph[26]['Parameters']+graph[66]['ContextExpression']['Parameters']
  assert graph[2]['Parameters'][1]['Value']==1
  assert graph[26]['StackNode']==-73 and graph[26]['Parameters'][1]['Value']==0
  assert graph[28]['Parameters'][0]['Value']=='ItemValue'
  # Enter and Open must target the same persistent variable. Back must
  # restore from it, not from the most recently highlighted swatch.
  opening=exports[75]['ScriptBytecode'][0]
  enter=exports[64]['ScriptBytecode'][0]
  browse=exports[60]['ScriptBytecode'][0]
  assert opening['AssignmentExpression']==exports[69]['ScriptBytecode'][5]['Expression']
  assert opening['DestinationProperty']==enter['DestinationProperty']
  assert enter['DestinationProperty']!=browse['DestinationProperty']
  restore,refresh,jump=graph[-5:-2]
  assert restore['StackNode']==graph[28]['StackNode']
  assert restore['Parameters'][0]==graph[28]['Parameters'][0]
  assert restore['Parameters'][1]['Variable']==enter['DestinationProperty']
  assert graph[28]['Parameters'][1]['Variable']==browse['DestinationProperty']
  assert refresh==ctx and jump['CodeOffset']==15
  # Independently reserialize Kismet and compare bytecode sizes/offsets.
  rebuilt=out/'confirm-roundtrip.uasset'
  rebuilt.unlink(missing_ok=True)
  subprocess.run([sys.argv[1],'fromjson',target,rebuilt,'VER_UE4_17'],check=True)
  assert rebuilt.read_bytes()==f.read_bytes()
  assert rebuilt.with_suffix('.uexp').read_bytes()==f.with_suffix('.uexp').read_bytes()
  for frame,grid in ((105,104),(117,116)):
   area=offsets(frame)
   pad=offsets(grid)
   cols=(area['Right']-pad['Left']-pad['Right'])//24
   assert cols==27 and area['Bottom']==12*24+2*pad['Top']
   assert abs(area['Right']-cols*24-2*pad['Left'])<=2
 if f.stem=='WBP_GenderSelectWidget':
  assert all(offsets(i)['Top']==-4096 for i in (41,47))
 if f.stem=='WBP_CustomizeSubItem':
  assert all(offsets(i)['Right']==offsets(i)['Bottom']==24 for i in (78,87))
  assert all(offsets(i)['Right']==offsets(i)['Bottom']==22 for i in (80,89))
 if f.stem=='WBP_CustomizeWidget':
  assert offsets(51)=={'Right':328,'Bottom':88}
  assert next(z['Value'] for z in exports[50]['Data'] if z['Name']=='Content')==32
  assert exports[31]['ObjectName']=='Height'
  assert all(offsets(i)['Bottom']==616 for i in (43,49))
  assert all(offsets(i)['Bottom']==800 for i in (40,46))
  assert not any(z['Name']=='RenderTransform' for z in exports[21]['Data'])
 if f.stem=='WBP_CoordinateWidget':
  cdo=next(e for e in exports if e['ObjectName']=='Default__'+f.stem+'_C')
  tr=next(z['Value'] for z in cdo['Data'] if z['Name']=='RenderTransform')
  scale=next(z['Value'][0]['Value'] for z in tr if z['Name']=='Scale')
  assert scale['X']==scale['Y']==1
 print(f.stem,'OK')
