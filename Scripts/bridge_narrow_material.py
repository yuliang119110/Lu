"""Narrow handrail spacing only. UV1.V measures distance from the cuff in the approved sleeve."""
import unreal as u
assert not u.EditorLevelLibrary.get_pie_worlds(False)
lib=u.EditorAssetLibrary
mel=u.MaterialEditingLibrary
src='/Game/Art/BridgeHands/M_GripTwill'
dst='/Game/Art/BridgeHands/M_InsideElbow'
assert not mel.get_material_property_input_node(lib.load_asset(src),u.MaterialProperty.MP_WORLD_POSITION_OFFSET)
mat=lib.load_asset(dst) if lib.does_asset_exist(dst) else lib.duplicate_asset(src,dst)
assert mat and mat.get_path_name()!=lib.load_asset(src).get_path_name()
def node(name,x,y,**kw):
    ob=mel.create_material_expression(mat,getattr(u,'MaterialExpression'+name),x,y)
    for key,val in kw.items():ob.set_editor_property(key,val)
    return ob
def wire(source,target,slot):assert mel.connect_material_expressions(source,'',target,slot),slot
if not mel.get_material_property_input_node(mat,u.MaterialProperty.MP_WORLD_POSITION_OFFSET):
    uv=node('TextureCoordinate',-1380,1360,coordinate_index=1)
    mask=node('ComponentMask',-1180,1360,r=False,g=True,b=False,a=False)
    wire(uv,mask,'')
    along=node('SmoothStep',-944,1360,const_min=.345,const_max=1.02)
    wire(mask,along,'Value')
    amt=node('ScalarParameter',-940,1540,parameter_name='ElbowShift',use_custom_primitive_data=True,primitive_data_index=0,default_value=0.)
    flex=node('Multiply',-635,1360)
    wire(along,flex,'A');wire(amt,flex,'B')
    side=node('Constant3Vector',-635,1540,constant=u.LinearColor(0.,1.,0.,0.))
    result=node('Multiply',-352,1360)
    wire(side,result,'A');wire(flex,result,'B')
    assert mel.connect_material_property(result,'',u.MaterialProperty.MP_WORLD_POSITION_OFFSET)
root=mel.get_material_property_input_node(mat,u.MaterialProperty.MP_WORLD_POSITION_OFFSET)
flex=next(t for t in mel.get_inputs_for_material_expression(mat,root) if isinstance(t,u.MaterialExpressionMultiply))
smooth=next(t for t in mel.get_inputs_for_material_expression(mat,flex) if isinstance(t,u.MaterialExpressionSmoothStep))
smooth.set_editor_property('const_max',1.02)
mel.recompile_material(mat)
assert lib.save_loaded_asset(mat,False)
__result__=mat.get_path_name()
