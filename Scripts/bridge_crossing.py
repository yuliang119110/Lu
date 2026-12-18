"""通过 PIE 输入跑全程，记录实际距离、死亡重试、关卡进度。"""
from bridge_live import press, capture
from time import sleep
from bridge_live import call
import json
prefix='editor_toolset.toolsets.python_scripting.PythonScriptingTools.'
call(prefix+'read_me')
def state():
    code="""import unreal as u, json
w=u.EditorLevelLibrary.get_pie_worlds(False)[0]
p=u.GameplayStatics.get_player_pawn(w,0)
v=p.get_actor_location()
flags=[a for a in u.GameplayStatics.get_all_actors_of_class(w,u.StaticMeshActor) if a.actor_has_tag('VictoryRedFlag')]
__result__=json.dumps([round(v.x),round(v.y),any(not a.get_editor_property('hidden') for a in flags)])"""
    return json.loads(call(prefix+'execute_python',{'script':dict(content=code,language='Python')})['structuredContent']['returnValue'])
if __name__=='__main__':
    for i in range(24):
        x,y,won=state()
        print(i,x,y,won,flush=True)
        if won:
            capture('cross_complete')
            break
        if x<6000 and -20<=y<20:press('D')
        if x>8550 and abs(y)>75:press('A' if y>0 else 'D',.23)
        press('Enter')
        if i%2==0:press('T')
        press('W',min(6,max(1,(10300-x)/(340 if x>8600 else 160))))
        sleep(.2)
        new=state()
        print('after',new,flush=True)
        capture(f'cross{i:02}')
        if new[2]:
            capture('cross_complete')
            break
        if abs(new[0]-x)<250:
            press('Enter')
            if 6500<new[0]<6600:press('D')
        elif i%2==1:press('H')
    else:
        raise RuntimeError('未在本次输入序列内观察到胜利旗')
    assert state()[2], '胜利旗状态未保持'
