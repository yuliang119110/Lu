"""通过 PIE 实际输入测试，按住动作时另起 MCP 会话采集，避免等松键才拍。"""
from bridge_live import call,press,capture,py
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from subprocess import run
from time import sleep
import sys
def hold(key,sec):
    run([sys.executable,str(Path(__file__).with_name('bridge_live.py')),f'{key}:{sec}'],check=True)
def during(key,time,name):
    with ThreadPoolExecutor(1) as pool:
        job=pool.submit(hold,key,time)
        sleep(1.25)
        capture(name)
        job.result()
def pos():
    print(py('import unreal as u;w=u.EditorLevelLibrary.get_pie_worlds(False)[0];p=u.GameplayStatics.get_player_pawn(w,0);__result__=str(p.get_actor_location())'))
if __name__=='__main__':
    call('EditorToolset.EditorAppToolset.StartPIE',{'options':{'bSimulate':False,'playMode':'PlayMode_InViewPort'}})
    sleep(2)
    capture('final00')
    press('W',1.7)
    capture('final01')
    during('C',4,'final02')
    press('F')
    sleep(.4)
    capture('final03')
    during('RightMouseButton',4,'final04')
    press('F')
    press('V')
    sleep(.45)
    capture('final_tp')
    press('V')
    press('D')
    sleep(.5)
    capture('final05')
    pos()
    press('Zero')
