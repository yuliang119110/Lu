"""Import the open-palm timber support poses. Never reassign the grip materials."""
from pathlib import Path
import unreal as u
import json
assert not u.EditorLevelLibrary.get_pie_worlds(False)
proj=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
exec((proj/'Scripts'/'import_bridge_hands.py').read_text().split('bc=ingest(')[0])
results={}
for side in 'LR':
    name='SK_BridgePlant'+side
    mats={'Skin':'M_GripSkin','Cloth':'M_GripTwill','Seam':'M_GripCuff','Iron':'MI_CuffButton',
          **({'Gauze':'M_DressingDone'} if side=='L' else {})}
    loaded={key:lib.load_asset(dest+'/'+item) for key,item in mats.items()}
    assert all(loaded.values()),mats
    mesh=ingest(src/(name+'.fbx'),name,True)
    slots=list(mesh.materials)
    for slot in slots:
        if str(slot.material_slot_name) in ('Gauze_001','GauzeRoll'):slot.material_slot_name='Gauze'
        slot.material_interface=loaded[str(slot.material_slot_name)]
    assert {str(slot.material_slot_name) for slot in slots}==set(mats)
    mesh.set_editor_property('materials',slots)
    assert lib.save_loaded_asset(mesh,False)
    lib.save_loaded_asset(mesh.skeleton)
    results[name]={str(s.material_slot_name):s.material_interface.get_name() for s in mesh.materials}
__result__=json.dumps(results)
