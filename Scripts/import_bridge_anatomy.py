"""Incremental UE 5.9 importer for the anatomical first-person hands. No level edits."""
import unreal as u
from pathlib import Path
import json
proj=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
assert not u.EditorLevelLibrary.get_pie_worlds(False)
base=(proj/'Scripts'/'import_bridge_hands.py').read_text()
exec(base[:base.index('bc=ingest(')])
mode=globals().get('anatomy_mode','all')
def tex(name,what):
    key='T_Grip'+name
    if mode not in ('all','textures'):
        obj=lib.load_asset(dest+'/'+key)
        assert obj,key
        return obj
    obj=ingest(src/(key+'.png'),key)
    if what!='color':
        obj.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_NORMALMAP if what=='normal' else u.TextureCompressionSettings.TC_MASKS)
        obj.set_editor_property('srgb',False)
        if what=='normal':obj.set_editor_property('flip_green_channel',True)
    else:obj.set_editor_property('srgb',True)
    assert lib.save_loaded_asset(obj,False),key
    return obj
textures={k:tex(k,'normal' if k.endswith('_N') else 'masks' if k.endswith('ORM') else 'color') for k in ('Skin','Skin_N','Tint','Twill','Twill_N','Twill_ORM','Sleeve','Cuff')}
def material(name,source,overlay,tint,normal_strength,fill,roughness,spec):
    key='M_Grip'+name
    mat=asset(key,u.Material,u.MaterialFactoryNew)
    if mode in ('mesh','alternate'):return mat
    mat.set_editor_property('used_with_skeletal_mesh',True)
    mat.set_editor_property('used_with_morph_targets',True)
    mel.delete_all_material_expressions(mat)
    def node(cls,x,y):return mel.create_material_expression(mat,cls,x,y)
    def join(a,port,b,dest):assert mel.connect_material_expressions(a,port,b,dest),(port,dest)
    def plug(a,port,prop):assert mel.connect_material_property(a,port,prop),prop
    def value(f,x,y):
        a=node(u.MaterialExpressionConstant,x,y)
        a.set_editor_property('r',f)
        return a
    def color(rgb,x,y):
        a=node(u.MaterialExpressionConstant3Vector,x,y)
        a.set_editor_property('constant',u.LinearColor(*rgb,1.))
        return a
    def mul(a,port,b,portb,x,y):
        v=node(u.MaterialExpressionMultiply,x,y)
        join(a,port,v,'A')
        if isinstance(b,float):v.set_editor_property('const_b',b)
        else:join(b,portb,v,'B')
        return v
    def sample(k,x,y,uv=0):
        a=node(u.MaterialExpressionTextureSample,x,y)
        a.set_editor_property('texture',textures[k])
        if k.endswith('_N'):a.set_editor_property('sampler_type',u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        if k.endswith('ORM'):a.set_editor_property('sampler_type',u.MaterialSamplerType.SAMPLERTYPE_MASKS)
        if uv:
            coord=node(u.MaterialExpressionTextureCoordinate,x-225,y)
            coord.set_editor_property('coordinate_index',uv)
            join(coord,'',a,'UVs')
        return a
    main=sample(source,-1200,-370)
    layer=sample(overlay,-1200,-16,1)
    mod=mul(main,'RGB',layer,'RGB',-866,-183)
    tone=color(tint,-860,-452)
    rgb=mul(mod,'',tone,'',-525,-249)
    plug(rgb,'',u.MaterialProperty.MP_BASE_COLOR)
    plug(mul(rgb,'',fill,'',-215,-190),'',u.MaterialProperty.MP_EMISSIVE_COLOR)
    plug(value(spec,-226,46),'',u.MaterialProperty.MP_SPECULAR)
    norm=sample(source+'_N',-1160,414)
    flat=color((0.,0.,1.),-827,413)
    lerp=node(u.MaterialExpressionLinearInterpolate,-430,520)
    lerp.set_editor_property('const_alpha',normal_strength)
    join(flat,'',lerp,'A');join(norm,'RGB',lerp,'B')
    plug(lerp,'',u.MaterialProperty.MP_NORMAL)
    if source=='Twill':
        orm=sample('Twill_ORM',-820,120)
        plug(orm,'R',u.MaterialProperty.MP_AMBIENT_OCCLUSION)
        plug(mul(orm,'G',roughness,'',-355,267),'',u.MaterialProperty.MP_ROUGHNESS)
    else:plug(value(roughness,-310,251),'',u.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(mat)
    assert lib.save_loaded_asset(mat,False)
    return mat
materials={
    'Skin':material('Skin','Skin','Tint',(.58,.60,.61),.46,.152,.625,.315),
    'Cloth':material('Twill','Twill','Sleeve',(.88,.675,.485),.64,.14,1.06,.154),
    'Seam':material('Cuff','Twill','Cuff',(.98,.748,.557),.60,.145,1.045,.16),
    'Iron':lib.load_asset(dest+'/MI_CuffButton'),
    'Gauze':lib.load_asset(dest+'/M_DressingDone')}
report={}
for side in (() if mode=='alternate' else ('L','R')):
    name='SK_Clasp'+side
    mesh=ingest(src/(name+'.fbx'),name,True) if mode in ('all','mesh') else lib.load_asset(dest+'/'+name)
    slots=list(mesh.get_editor_property('materials'))
    for item in slots:item.material_interface=materials[str(item.material_slot_name)]
    assert all(m.material_interface for m in slots)
    mesh.set_editor_property('materials',slots)
    assert lib.save_loaded_asset(mesh,False)
    if mode in ('all','mesh'):lib.save_loaded_asset(mesh.skeleton)
    report[name]=[[(str(m.material_slot_name),m.material_interface.get_name()) for m in slots],str(mesh.get_bounds())]
if mode in ('all','alternate','materials','textures'):
    # Keep the original visual layers outside the hand and uniform intact.
    name='SK_BridgeHeld'
    prior=lib.load_asset(dest+'/'+name)
    existing={str(slot.material_slot_name):slot.material_interface for slot in prior.materials}
    mesh=ingest(src/(name+'.fbx'),name,True) if mode in ('all','alternate') else prior
    slots=list(mesh.get_editor_property('materials'))
    for item in slots:
        label=str(item.material_slot_name)
        item.material_interface=materials[label] if label in ('Skin','Cloth','Seam') else existing[label]
    assert all(s.material_interface for s in slots)
    mesh.set_editor_property('materials',slots)
    assert lib.save_loaded_asset(mesh,False)
    if mode in ('all','alternate'):lib.save_loaded_asset(mesh.skeleton)
    report[name]=[str(x.material_interface.get_name()) for x in slots if str(x.material_slot_name) in ('Skin','Cloth','Seam')]
__result__=json.dumps(report)
