"""在 PIE 播放期间检查 Enhanced Input、动画时间、右手布卷和左臂布带。"""
from bridge_live import call, press, capture, py
from bridge_crossing import state
from bridge_playtest import during
import json,time,sys
scene="""import unreal as u,json
w=u.EditorLevelLibrary.get_pie_worlds(False)[0]
p=u.GameplayStatics.get_player_pawn(w,0)
meshes={m.get_name():m for m in p.get_components_by_class(u.SkeletalMeshComponent)}
"""
def morph():
    values=json.loads(py(scene+"""
l,r=meshes['LeftGrip'],meshes['RightGrip']
if l.get_editor_property('skeletal_mesh_asset').get_name()=='SK_BandageL':
    frame=sum(n*l.get_morph_target('Wind%02d'%n) for n in range(61))
    strip=[round(max(0,min(1,frame/6-n)),3) for n in range(10)]
else:strip=[round(l.get_morph_target('Wrap%02d'%n),3) for n in range(10)]
__result__=json.dumps(strip+[round(r.get_morph_target('ShowGauze'),3)])
"""))
    print('布带和布卷',values,flush=True)
    return values
def speed(scale):
    py(scene+f'u.GameplayStatics.set_global_time_dilation(w,{scale})')
def xr():
    press('Zero')
    time.sleep(.45)
    before=state()
    press('OculusTouch_Left_Thumbstick_Y',.86)
    time.sleep(.25)
    after=state()
    print('手柄前进',before,after,flush=True)
    assert after[0]>before[0]+50,after
    press('OculusTouch_Left_Thumbstick_X',.65)
    time.sleep(.45)
    shift=state()
    print('手柄换索',shift,flush=True)
    assert 25<shift[1]<45
    press('OculusTouch_Left_Thumbstick_Click')
    time.sleep(.7)
    jump=state()
    print('手柄前扑',jump,flush=True)
    assert abs(jump[0]-shift[0]-145)<2
    during('OculusTouch_Left_Y_Click',3,'xr_hang')
    time.sleep(.5)
    capture('xr_release')
def wrap():
    for n in range(6):
        press('Enter')
        press('W',3.)
        press('T')
        speed(.22)
        try:
            press('OculusTouch_Left_X_Click')
            time.sleep(1.55)
            partial=morph()
            if partial[-1]<.2:continue
            capture('wrap_first')
            time.sleep(.72)
            mid=morph()
            capture('wrap_mid')
            time.sleep(.95)
            capture('wrap_last')
        finally:speed(1.)
        time.sleep(.9)
        end=morph()
        if sum(end[:10])>9.9 and end[-1]<.01:
            capture('wrapped')
            press('Zero')
            time.sleep(.5)
            assert sum(morph())<.01
            print('完整包扎及复位通过')
            return
    raise RuntimeError('本轮未取得完整包扎采样')
if __name__=='__main__':
    if 'xr' in sys.argv:xr()
    if 'wrap' in sys.argv:wrap()
