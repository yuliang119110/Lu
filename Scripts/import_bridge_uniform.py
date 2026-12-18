"""Independent materials for the existing full-body UVs. Preview before assigning on the player mesh."""
import json,unreal as u
from pathlib import Path
proj=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
src=proj/'ImportAssets/Characters/Textures'
dest='/Game/Art/Uniform/'
lib=u.EditorAssetLibrary
mel=u.MaterialEditingLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
mode=globals().get('uniform_mode','stage')
assert not u.EditorLevelLibrary.get_pie_worlds(False)
assert mode in ('stage','assign','textures','inspect','braid')
assert not u.EditorLoadingAndSavingUtils.get_dirty_map_packages()
if not lib.does_directory_exist(dest):lib.make_directory(dest)
def texture(name,source,res,normal=False):
    k='T_March'+name
    if mode in ('textures','braid') or not lib.does_asset_exist(dest+k):
        task=u.AssetImportTask()
        task.filename=str(src/(source+'.png'))
        task.destination_path=dest[:-1]
        task.destination_name=k
        task.automated=task.save=task.replace_existing=True
        assert Path(task.filename).exists()
        tools.import_asset_tasks([task])
        t=lib.load_asset(dest+k)
        assert t,k
        t.set_editor_property('max_texture_size',res)
        t.set_editor_property('srgb',not normal)
        t.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_NORMALMAP if normal else u.TextureCompressionSettings.TC_DEFAULT)
        if normal:t.set_editor_property('flip_green_channel',False)
        assert lib.save_loaded_asset(t,False)
    return lib.load_asset(dest+k)
def material(name,source,color,rough,spec,fill):
    k='M_March'+name
    if lib.does_asset_exist(dest+k):return lib.load_asset(dest+k)
    obj=tools.create_asset(k,dest[:-1],u.Material,u.MaterialFactoryNew())
    obj.set_editor_property('used_with_skeletal_mesh',True)
    if name=='Hair':
        obj.set_editor_property('two_sided',True)
        obj.set_editor_property('blend_mode',u.BlendMode.BLEND_MASKED)
        obj.set_editor_property('opacity_mask_clip_value',.28)
    def n(cls,x,y,**kw):
        node=mel.create_material_expression(obj,getattr(u,'MaterialExpression'+cls),x,y)
        for a,b in kw.items():node.set_editor_property(a,b)
        return node
    def wire(a,port,b,inp):
        assert mel.connect_material_expressions(a,port,b,inp)
    def out(a,k,p=''):
        assert mel.connect_material_property(a,p,getattr(u.MaterialProperty,'MP_'+k))
    tone=n('Constant3Vector',-1000,-400,constant=u.LinearColor(*color,1.))
    if source:
        sample=n('TextureSample',-1000,-160,texture=source)
        albedo=n('Multiply',-658,-218)
        wire(sample,'RGB',albedo,'A')
        wire(tone,'',albedo,'B')
    else:albedo=tone
    out(albedo,'BASE_COLOR')
    ambient=n('Multiply',-376,-342,const_b=fill)
    wire(albedo,'',ambient,'A')
    out(ambient,'EMISSIVE_COLOR')
    out(n('Constant',-365,-76,r=spec),'SPECULAR')
    if name=='Hair':out(sample,'OPACITY_MASK','A')
    if name=='Coat':
        normal=n('TextureSample',-848,275,texture=textures['Normal'],sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        out(normal,'NORMAL','RGB')
    if name in ('Coat','Braid'):
        out(sample,'ROUGHNESS','A')
    else:out(n('Constant',-374,115,r=rough),'ROUGHNESS')
    mel.recompile_material(obj)
    assert lib.save_loaded_asset(obj,False)
    return obj
slots={'cap_cloth':'Cap','Human_male_casualsuit05':'Coat','Human_low-poly':'Eye','Human_short02':'Hair','Human_body':'Face'}
if mode in ('stage','textures','braid'):
    braid=texture('Braid','T_MarchBraid',512)
    material('Braid',braid,(.89,.86,.82),.73,.15,.185)
if mode in ('stage','textures'):
    textures={k:texture(k,s,r,k=='Normal') for k,s,r in [
        ('Coat','T_MarchCoat',2048),('Normal','T_MarchCoat_N',2048),
        ('Eye','T_MarchEye',512),('Hair','T_Char_short02_diffuse',512),('Face','T_MarchFace',2048)]}
    material('Coat',textures['Coat'],(1.04,.94,.91),.74,.165,.164)
    material('Cap',None,(.081,.115,.141),.754,.17,.157)
    material('Face',textures['Face'],(.74,.725,.662),.605,.273,.133)
    material('Eye',textures['Eye'],(.61,.58,.535),.32,.29,.085)
    material('Hair',textures['Hair'],(.235,.211,.18),.69,.205,.098)
rig=u.load_asset('/Game/Art/Characters/SK_RedArmySoldier')
def materials():return {str(s.material_slot_name):s.material_interface.get_name() for s in rig.get_editor_property('materials')}
before=materials()
if mode=='assign':
    assert not u.EditorLoadingAndSavingUtils.get_dirty_content_packages()
    orig=list(rig.get_editor_property('materials'))
    for item in orig:
        k=str(item.material_slot_name)
        if k in slots:
            m=lib.load_asset(dest+'M_March'+slots[k])
            assert m,k
            item.material_interface=m
    rig.set_editor_property('materials',orig)
    assert all(materials()[k]=='M_March'+v for k,v in slots.items())
    assert all(materials()[k]==v for k,v in before.items() if k not in slots)
    assert lib.save_loaded_asset(rig,False)
__result__=json.dumps(dict(mode=mode,before=before,after=materials()))
