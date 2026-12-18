"""Import the two full-body wrap segments and the separate fabric with 122 keys."""
import unreal as u
from pathlib import Path
assert not u.EditorLevelLibrary.get_pie_worlds(False)
proj=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
bridge_clips=['Anim_BridgeDress']
exec((proj/'Scripts/import_bridge_support.py').read_text())
exec((proj/'Scripts/import_bridge_hands.py').read_text().split('bc=ingest(')[0])
name='SK_BridgeGauze'
mats={'Gauze':'M_Dressing','Coil':'M_GauzeRoll'}
mesh=ingest(src/(name+'.fbx'),name,True)
slots=list(mesh.materials)
assert set(mats)=={str(s.material_slot_name) for s in slots}
for slot in slots:
    slot.material_interface=lib.load_asset(dest+'/'+mats[str(slot.material_slot_name)])
    assert slot.material_interface
mesh.set_editor_property('materials',slots)
assert lib.save_loaded_asset(mesh,False)
lib.save_loaded_asset(mesh.skeleton)
__result__=str([imported,mesh.get_name(),mats])
