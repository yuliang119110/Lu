"""UE5.9 的 OpenXR 在会话创建阶段读取默认 Enhanced Input 上下文。"""
import unreal as u
lib=u.EditorAssetLibrary
dest='/Game/Input/Bridge'
tools=u.AssetToolsHelpers.get_asset_tools()
def get(name,cls,factory):
    if lib.does_asset_exist(dest+'/'+name):return lib.load_asset(dest+'/'+name)
    return tools.create_asset(name,dest,cls,factory())
context=get('IMC_Bridge',u.InputMappingContext,u.InputMappingContext_Factory)
# Keep the existing Oculus Touch mappings for desktop XR test rigs and add
# the engine-bundled PICO OpenXR profile used by PICO Space Pro.
bindings={
    'Forward':('Left_Thumbstick_Y','PICO_Left_Thumbstick_Y'),
    'Side':('Left_Thumbstick_X','PICO_Left_Thumbstick_X'),
    'PullLeft':('Left_Grip_Click','PICO_Left_Grip_Click'),
    'PullRight':('Right_Thumbstick_Click','PICO_Right_Thumbstick_Click'),
    'Hang':('Left_Y_Click','PICO_Left_Y_Click'),
    'Wrap':('Left_X_Click','PICO_Left_X_Click'),
    'Retry':('Right_B_Click','PICO_Right_B_Click'),
    'Lunge':('Left_Thumbstick_Click','PICO_Left_Thumbstick_Click'),
    'Stance':('Right_Grip_Click','PICO_Right_Grip_Click'),
    'Primary':('Right_Trigger_Click','PICO_Right_Trigger_Click'),
    'Secondary':('Right_A_Click','PICO_Right_A_Click'),
    'Map':(None,'PICO_Left_Menu_Click'),
}
context.unmap_all()
for name,keys in bindings.items():
    action=get('IA_'+name,u.InputAction,u.InputAction_Factory)
    action.set_editor_property('value_type',u.InputActionValueType.AXIS1D if name in ('Forward','Side') else u.InputActionValueType.BOOLEAN)
    action.set_editor_property('trigger_when_paused',name in ('Retry','Wrap','Map'))
    lib.save_loaded_asset(action,False)
    for k in keys:
        if not k: continue
        key=u.Key()
        key.set_editor_property('key_name',k if k.startswith('PICO_') else 'OculusTouch_'+k)
        context.map_key(action,key)
lib.save_loaded_asset(context,False)
__result__=str(len(bindings))
