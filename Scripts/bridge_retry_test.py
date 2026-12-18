"""在过桥成功后的同一 PIE 会话验证复位、前扑距离、交替抓索和横向移动。"""
from bridge_crossing import state
from bridge_live import press,capture
from time import sleep
assert state()[2], '请接续已经通关的 PIE 会话'
press('Enter')
sleep(.6)
x,y,won=state()
assert not won and x==264 and abs(y)<5,(x,y,won)
print('复位',x,y,won)
press('SpaceBar')
sleep(.65)
land=state()
assert abs(land[0]-x-145)<=1,land
print('前扑',land)
for hand in ('Q','E','Q','E'):
    press(hand)
    sleep(.21)
after=state()
assert after[0]>land[0]+24,after
print('交替拉索',after)
press('D')
sleep(.6)
shift=state()
assert 27<=shift[1]<=43,shift
print('换索',shift)
capture('restart_verified')
