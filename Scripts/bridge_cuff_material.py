"""Refresh the cuff parent on existing instances without reimporting meshes."""
import unreal as u
from pathlib import Path
proj=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
dest='/Game/Art/BridgeHands'
lib=u.EditorAssetLibrary
mel=u.MaterialEditingLibrary
source=(proj/'Scripts/import_bridge_hands.py').read_text()
assert not u.EditorLevelLibrary.get_pie_worlds(False)
exec(source[source.index('def cuff_parent'):source.index('def variant')])
instance=lib.load_asset(dest+'/MI_Seam')
if instance.get_editor_property('parent').get_name()!='M_CuffFabric':
    instance.set_editor_property('parent',seam_parent())
    mel.update_material_instance(instance)
    assert lib.save_loaded_asset(instance,False)
button=cuff_button()
for name in ['SK_ClaspL','SK_ClaspR','SK_ReachL','SK_ReachR']:
    mesh=lib.load_asset(dest+'/'+name)
    slots=list(mesh.materials)
    for slot in slots:
        if str(slot.material_slot_name)=='Iron' and slot.material_interface!=button:
            slot.material_interface=button
            mesh.set_editor_property('materials',slots)
            assert lib.save_loaded_asset(mesh,False)
            break
__result__=str([m.get_editor_property('parent').get_editor_property('used_with_morph_targets') for m in (instance,button)])
