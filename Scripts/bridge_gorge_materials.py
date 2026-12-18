"""Materials for the gorge. Preserve the earlier master and every close-up hand material."""
import unreal as u
from pathlib import Path
assert not u.EditorLevelLibrary.get_pie_worlds(False)
base='/Game/Art/Gorge/'
lib=u.EditorAssetLibrary
mel=u.MaterialEditingLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
created=[]
def load(path):
    m=lib.load_asset(path if path.startswith('/') else base+path)
    assert m,path
    return m
def new(name,transparent=False):
    global mat,nodes
    mat=load(name) if lib.does_asset_exist(base+name) else tools.create_asset(name,base[:-1],u.Material,u.MaterialFactoryNew())
    # Reuse our nodes on subsequent imports. Removing all expressions while
    # the Python toolset holds references can hit UE's rooted-object assertion.
    nodes={}
    def collect(expr):
        if not expr:return
        key=(expr.get_class().get_name(),*mel.get_material_expression_node_position(expr))
        if key in nodes:return
        nodes[key]=expr
        for child in mel.get_inputs_for_material_expression(mat,expr):collect(child)
    for channel in ['BASE_COLOR','NORMAL','ROUGHNESS','SPECULAR','EMISSIVE_COLOR','OPACITY']:
        collect(mel.get_material_property_input_node(mat,getattr(u.MaterialProperty,'MP_'+channel)))
    mat.set_editor_property('two_sided',transparent)
    mat.set_editor_property('used_with_instanced_static_meshes',True)
    if transparent:
        mat.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
        mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
def n(kind,x,y,**props):
    key=('MaterialExpression'+kind,x,y)
    v=nodes.get(key)
    if not v:v=mel.create_material_expression(mat,getattr(u,key[0]),x,y)
    elif kind=='Custom' and 'inputs' in props:
        ports=lambda items:[str(z.get_editor_property('input_name')) for z in items]
        if ports(v.get_editor_property('inputs'))==ports(props['inputs']):props.pop('inputs')
    for k,a in props.items():v.set_editor_property(k,a)
    return v
def edge(a,b,label):
    a,out=a if isinstance(a,tuple) else (a,'')
    assert mel.connect_material_expressions(a,out,b,label),(a,out,b,label)
def result(**channels):
    for label,v in channels.items():
        expr,out=v if isinstance(v,tuple) else (v,'')
        assert mel.connect_material_property(expr,out,getattr(u.MaterialProperty,'MP_'+label)),label
    mel.recompile_material(mat)
    lib.save_loaded_asset(mat,False)
    created.append(mat.get_name())
def custom(x,y,code,d=3,**args):
    inputs=[]
    for k in args:
        a=u.CustomInput()
        a.set_editor_property('input_name',k)
        inputs.append(a)
    r=n('Custom',x,y,output_type=getattr(u.CustomMaterialOutputType,'CMOT_FLOAT'+str(d)),inputs=inputs,code=code)
    for k,a in args.items():edge(a,r,k)
    return r
def tex(path,x,y,coord=None):
    t=load(path)
    s=t.get_editor_property('compression_settings')
    typ='NORMAL' if s==u.TextureCompressionSettings.TC_NORMALMAP else 'MASKS' if s==u.TextureCompressionSettings.TC_MASKS else 'COLOR' if t.get_editor_property('srgb') else 'LINEAR_COLOR'
    v=n('TextureSample',x,y,texture=t,sampler_type=getattr(u.MaterialSamplerType,'SAMPLERTYPE_'+typ))
    if coord:edge(coord,v,'UVs')
    return v
def mul(a,b,x=-220,y=0):
    v=n('Multiply',x,y)
    edge(a,v,'A')
    if isinstance(b,(int,float)):v.set_editor_property('const_b',b)
    else:edge(b,v,'B')
    return v
def pin(x,y,uScale,vScale):
    return n('TextureCoordinate',x,y,u_tiling=uScale,v_tiling=vScale)
def pan(y,s,t,uSpeed,vSpeed):
    coords=pin(-1750,y,s,t)
    p=n('Panner',-1530,y,speed_x=uSpeed,speed_y=vSpeed)
    edge(coords,p,'Coordinate')
    return p
# A stationary wash term wraps rocks, two advected texture fields add ripples.
new('M_Spate')
p0=pan(-140,8.4,10.3,.029,-.228)
p1=pan(410,13.3,18.1,-.03,-.331)
flow=tex('/Game/Art/VFX/T_DaduRiverRapids_BC',-1150,-320,p0)
normal=tex('/Game/Art/VFX/T_DaduRiverRapids_N',-1160,620,p0)
foam=tex('/Game/Art/VFX/T_DaduRiverRapids_Foam',-1150,385,p1)
wash=tex('T_Wash',-1150,40)
color=custom(-730,0,"""
float3 mw = sqrt(saturate(Shallows));
float patch = saturate(mw.r * (0.70 + 1.65 * Froth) + 0.51 * Froth * Froth + max(0.0, mw.g - .58) * .45);
float3 river = float3(.010,.020,.031) * (.44 + .48*mw.g + .36*mw.b) + WaterTint * float3(.055,.075,.083);
return lerp(river,float3(.133,.177,.193),patch*patch);
""",Shallows=wash,WaterTint=flow,Froth=(foam,'R'))
norm=custom(-410,610,'return normalize(float3(RoughWater.xy*.44, max(.4,RoughWater.z)));',RoughWater=normal)
result(BASE_COLOR=color,EMISSIVE_COLOR=mul(color,.175,-265,120),NORMAL=norm,ROUGHNESS=n('Constant',-200,450,r=.61),SPECULAR=n('Constant',-310,552,r=.14))
def stone(name,path,tiling,tint,shine,scatter):
    new(name)
    uv=pin(-1760,40,tiling,tiling*.84)
    broad=pin(-1760,-332,tiling*.24,tiling*.18)
    rock=tex(path+'_BC',-1230,-15,uv)
    coarse=tex(path+'_BC',-1230,-355,broad)
    surface=tex(path+'_ORM',-1230,245,uv)
    normal=tex(path+'_N',-1230,540,uv)
    col=custom(-715,-142,'return (Fine*.69 + Broad*.31) * float3('+tint+') * (.62 + 2.15*sqrt(Broad)) + float3(.002,.004,.006);',Fine=rock,Broad=coarse)
    rough=custom(-416,340,'return clamp(Rgh * '+str(shine)+' + .105*sqrt(Low),.21,.87);',1,Rgh=(surface,'G'),Low=(coarse,'R'))
    result(BASE_COLOR=col,NORMAL=normal,ROUGHNESS=rough,EMISSIVE_COLOR=mul(col,scatter,-223,95))
stone('M_Shale','/Game/Art/DistantVista/T_WetCanyonRock',.44,'1.19,1.39,1.52',.87,.136)
stone('M_Boulders','/Game/Art/DistantVista/T_WetCanyonRock',.68,'.84,1.01,1.10',.67,.17)
stone('M_Piers','/Game/Art/Fortress/T_WetBluestone',.67,'1.02,1.19,1.33',.81,.107)
new('M_Coals')
grain=tex('/Game/Art/Fortress/T_CharredTimber_BC',-950,-400)
norm=tex('/Game/Art/Fortress/T_CharredTimber_N',-950,-50)
coal=tex('T_Coal',-950,310)
tm=n('Time',-950,595)
heat=custom(-440,348,'float s=1.12+.27*sin(Seconds*4.61+Base.g*23.0)+.16*sin(Seconds*8.11);return float3(2.0,.39,.025)*s*saturate(1.15*Cracks.r);',Seconds=tm,Base=grain,Cracks=coal)
result(BASE_COLOR=mul(grain,.39,-240,-260),NORMAL=norm,ROUGHNESS=n('Constant',-200,190,r=.64),EMISSIVE_COLOR=heat)
# Distinct shapes and densities for river spray and smoke. Centre guards
# keep the texture from sampling an adjacent frame at oblique angles.
def atlas(name,texName,speed,opacity,emission):
    new(name,True)
    seed=n('PerInstanceRandom',-1860,410)
    tm=n('Time',-1860,220)
    uv=pin(-1860,0,1,1)
    coord=custom(-1380,43,'float f=floor(frac(Seconds * '+str(speed)+' + Seed) * 32.0); return (float2(fmod(f,8.0),floor(f/8.0)) + clamp(AtlasUV,.023,.977))*float2(.125,.25);',2,Seconds=tm,Seed=seed,AtlasUV=uv)
    img=tex(texName,-925,12,coord)
    fade=custom(-564,350,'float f=saturate(9.*min(Crd.x,1.-Crd.x))*saturate(12.*min(Crd.y,1.-Crd.y));return Density*f*'+str(opacity)+';',1,Crd=uv,Density=(img,'A'))
    if name=='M_Spindrift':
        value=custom(-482,-47,'return float3(.047,.08,.093) + Cloud*.76;',Cloud=img)
    elif name=='M_Plume':
        # A little warm scatter close to the source. Cool grey suspended ash
        # stays visible against the dark gate without an opaque billboard rim.
        value=custom(-488,-55,'float warm=saturate(.48-Crd.y); return float3(.009,.013,.018)+Cloud*float3(.32,.34,.40)+warm*float3(.125,.036,.005);',Cloud=img,Crd=uv)
    else:value=mul(img,emission,-423,-79)
    result(EMISSIVE_COLOR=value,OPACITY=fade)
atlas('M_Blaze','T_Blaze',.91,.92,1.40)
atlas('M_Plume','T_Vapour',.33,.87,.26)
atlas('M_Spindrift','T_Vapour',.21,.45,.77)
for name,color,opacity in [('M_Drops',(.235,.307,.42),.43),('M_Sparks',(5.8,1.42,.19),.92)]:
    new(name,True)
    result(EMISSIVE_COLOR=n('Constant3Vector',-310,90,constant=u.LinearColor(*color,1)),OPACITY=n('Constant',-310,317,r=opacity))
# Override just the bridge components. Keep the same iron on all other props.
for name,source,tint,rough,metal,norm in [('MI_ChainWet','MI_WroughtIronChain',(1.57,1.74,1.92),.68,.74,1.04),('MI_BoardWet','MI_CharredTimber',(.58,.49,.41),.68,0.,.92)]:
    mi=load(name) if lib.does_asset_exist(base+name) else lib.duplicate_asset('/Game/Materials/'+source,base+name)
    assert mi
    mel.set_material_instance_vector_parameter_value(mi,'BaseColorTint',u.LinearColor(*tint,1))
    for key,value in [('RoughnessScale',rough),('MetallicScale',metal),('NormalIntensity',norm)]:
        mel.set_material_instance_scalar_parameter_value(mi,key,value)
    mel.update_material_instance(mi)
    lib.save_loaded_asset(mi,False)
    created.append(name)
__result__=str(created)
