"""Native Colors rows. Preserve the v0.3 Eye Makeup ID and every stock entry."""
import copy,json,subprocess
from pathlib import Path

# UID suffix, material vector, mesh group, template entry, new part, UI template
ROWS=[
    ('EyeMakeup','1_MakeupColorR',1,5,6,'MakeupColor'),
    # Keep part 7 and its UID for the left side of existing saves.
    ('EyeWhites','4_ColorMaskA',1,5,7,'MakeupColor'),
    ('RightWhites','4_ColorMaskA',1,5,8,'MakeupColor'),
    ('LeftIris','3_ColorMaskB',1,5,9,'MakeupColor'),
    ('RightIris','3_ColorMaskB',1,5,10,'MakeupColor'),
    ('Lashes','4_ColorMaskA',1,5,11,'MakeupColor'),
    ('Nails','3_ColorMaskB',2,0,6,'MakeupColor'),
]

def prop(row,name):
    return next(v for v in row['Value'] if v['Name']==name)

# AVID_Common variants exposed by Advanced Customization but absent from
# MeshVisualCustomizeData. Hair is slot 0; faces use skin/L/R/brows 0-3.
NPC_MESHES = (
    (
        'SKM_AF_HAIR_002_010',
        'SKM_AF_HAIR_002_090',
        'SKM_AF_HAIR_002_110',
        'SKM_AF_HAIR_003_010',
        'SKM_AF_HAIR_004_010',
        'SKM_AF_HAIR_005_010',
        'SKM_AF_HAIR_006_010',
        'SKM_AF_HAIR_007_010',
        'SKM_AF_HAIR_008_010',
        'SKM_AF_HAIR_009_010',
        'SKM_AF_HAIR_022_010',
        'SKM_AF_HAIR_023_010',
        'SKM_AF_HAIR_032_010',
        'SKM_AF_HAIR_033_010',
        'SKM_AF_HAIR_034_010',
        'SKM_AF_HAIR_036_010',
        'SKM_AF_HAIR_037_010',
        'SKM_AF_HAIR_038_010',
        'SKM_AF_HAIR_039_010',
        'SKM_AF_HAIR_040_010',
        'SKM_AF_HAIR_042_010',
        'SKM_AF_HAIR_052_010',
        'SKM_AF_HAIR_053_010',
        'SKM_AF_HAIR_054_010',
        'SKM_AF_HAIR_056_010',
        'SKM_AF_HAIR_056_020',
        'SKM_AF_HAIR_056_030',
        'SKM_AF_HAIR_057_010',
        'SKM_AF_HAIR_058_010',
        'SKM_AF_HAIR_059_010',
        'SKM_AF_HAIR_061_010',
        'SKM_AM_HAIR_001_010',
        'SKM_AM_HAIR_001_210',
        'SKM_AM_HAIR_001_290',
        'SKM_AM_HAIR_010_010',
        'SKM_AM_HAIR_024_010',
        'SKM_AM_HAIR_031_010',
        'SKM_AM_HAIR_035_010',
        'SKM_AM_HAIR_041_010',
        'SKM_AM_HAIR_043_010',
        'SKM_AM_HAIR_050_010',
        'SKM_AM_HAIR_051_010',
        'SKM_AM_HAIR_055_010',
        'SKM_AM_HAIR_060_010',
        'SKM_AM_HAIR_101_010',
    ),
    (
        'SKM_AF_FACE_002_090',
        'SKM_AF_FACE_053_010',
        'SKM_AF_FACE_054_010',
        'SKM_AF_FACE_056_010',
        'SKM_AF_FACE_056_020',
        'SKM_AF_FACE_056_030',
        'SKM_AF_FACE_058_010',
        'SKM_AM_FACE_001_090',
        'SKM_AM_FACE_050_010',
        'SKM_AM_FACE_051_010',
    ),
)

def add_npc_meshes(fields, names):
    for group, variants in enumerate(NPC_MESHES):
        meshes=prop(fields['mesh_type_entries'][group],'meshes')['Value']
        by_name={prop(m,'mesh_name')['Value']:m for m in meshes}
        template=by_name[('SKM_AF_HAIR_003_000','SKM_AM_FACE_001_000')[group]]
        assert not set(variants).intersection(by_name)
        for name in variants:
            mesh=copy.deepcopy(template)
            prop(mesh,'mesh_name')['Value']=name
            if name not in names:
                names.append(name)
            meshes.append(mesh)

def extend(stage,tool):
    for stem in ('MeshVisualCustomizeData','DA_AvatarCustomize','AVC_EAE_UCR034'):
        file=next(stage.rglob(stem+'.uasset'))
        dump=stage.parent/('original-'+stem+'.json')
        dump.unlink(missing_ok=True)
        subprocess.run([tool,'tojson',file,dump,'VER_UE4_17'],check=True)
        d=json.loads(dump.read_bytes())
        fields={v['Name']:v['Value'] for v in d['Exports'][0]['Data']}
        if stem=='AVC_EAE_UCR034':
            # Only the enemy double has explicit brown overrides. Leave
            # eyebrows, skin, equipment and player hair customization alone.
            hair=fields['m_items'][0]
            assert [v['Value'] for v in prop(hair,'item_id')['Value']]==[
                'EVGAvatarItemGender::Female','EVGAvatarItemCategory::Hair',22,10]
            entries=prop(hair,'material_override')['Value'][0]['Value']
            assert [(prop(e,'category')['Value'].split('::')[-1],prop(e,'color_pattern_tag')['Value'])
                    for e in entries]==[('HairMesh','Hair_Color_010'),('HairBase','Hair_Color_010'),('Skin','None')]
            del entries[:2]
        for key,param,group,source,part,template in (() if stem=='AVC_EAE_UCR034' else ROWS):
            tag=key+'00'
            if stem=='MeshVisualCustomizeData':
                for name in (tag,param):
                    if name not in d['NameMap']:d['NameMap'].append(name)
                palettes=fields['color_palettes']
                palette=copy.deepcopy(next(p for p in palettes if prop(p,'tag')['Value']=='Cheek00'))
                prop(palette,'tag')['Value']=tag
                prop(palette,'parameter_names')['Value'][0]['Value']=param
                palettes.append(palette)
                meshes=prop(fields['mesh_type_entries'][group],'meshes')['Value']
                assert len(meshes)=={1:59,2:173}[group]
                for mesh in meshes:
                    # Male skin uses different UVs; its blue mask isn't fingernails.
                    if group==2 and not prop(mesh,'mesh_name')['Value'].startswith('SKM_AF_BODY_'):
                        continue
                    entries=prop(mesh,'customize_entries')['Value']
                    assert len(entries)==part
                    new=copy.deepcopy(entries[source])
                    prop(new,'part')['Value']=part
                    prop(new,'color_palette_tag')['Value']=tag
                    if group==2:
                        prop(new,'category')['Value']='EVGMeshVisualCustomizeCategory::Makeup'
                    # Inherit the actual single-eye slot, not the skin slot.
                    eye={'EyeWhites':2,'RightWhites':3,'LeftIris':2,'RightIris':3}.get(key)
                    if eye:
                        prop(new,'material_indices')['Value']=copy.deepcopy(prop(entries[eye],'material_indices')['Value'])
                    entries.append(new)
            else:
                uid='ACC_'+key+'Color'
                d['NameMap'].append(uid)
                page=next(p for p in fields['Pages'] if prop(p,'UID')['Value']=='Color')
                items=prop(page,'Items')['Value']
                row=copy.deepcopy(next(p for p in items if prop(p,'UID')['Value']==template))
                prop(row,'UID')['Value']=uid
                prop(row,'hidden')['Value']=True
                items.append(row)
        if stem=='MeshVisualCustomizeData':
            # Appearance owns this setting, not a particular outfit.
            for face in prop(fields['mesh_type_entries'][1],'meshes')['Value']:
                entries=prop(face,'customize_entries')['Value']
                assert len(entries)==12
                memory=copy.deepcopy(entries[6])
                prop(memory,'part')['Value']=12
                prop(memory,'material_indices')['Value'].clear()
                prop(memory,'color_palette_tag')['Value']='Nails00'
                entries.append(memory)
            add_npc_meshes(fields,d['NameMap'])
        edited=dump.with_name('edited-'+stem+'.json')
        edited.write_text(json.dumps(d),encoding='utf8')
        out=stage.parent/('edited-'+stem+'.uasset')
        for ext in ('.uasset','.uexp'):out.with_suffix(ext).unlink(missing_ok=True)
        subprocess.run([tool,'fromjson',edited,out,'VER_UE4_17'],check=True)
        for ext in ('.uasset','.uexp'):
            file.with_suffix(ext).write_bytes(out.with_suffix(ext).read_bytes())
