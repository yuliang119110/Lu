"""Reproduce far-side checkpoint on a real input crossing after PIE staging."""
from bridge_traverse_test import start
from bridge_live import press,capture,out
from bridge_wrap_test import command,report
from bridge_route_test import inspect
from time import sleep,monotonic
import sys,json
if __name__=='__main__':
    if 'current' not in sys.argv:start()
    press('Zero')
    command('TravelAt 6988 5')
    sleep(.4)
    init=inspect()
    assert abs(init['x']-6988)<.1
    press('W',.96)
    sleep(.51)
    after=inspect()
    print('passed',after,flush=True)
    assert 7080<after['x']<7300
    capture('checkpoint')
    end=monotonic()+60
    while monotonic()<end:
        if report()[1]<=0:break
        sleep(.82)
    else:raise AssertionError('no retry occurred')
    capture('prompt')
    press('Enter')
    sleep(.66)
    final=inspect()
    stock,hp,*_=report()
    print('retry',final,flush=True)
    assert abs(final['x']-7080)<.05 and abs(final['y']-35)<12.6 and hp==100
    capture('retry')
    (out/'checkpoint.json').write_text(json.dumps([init,after,final],indent=2))
    press('Zero')
