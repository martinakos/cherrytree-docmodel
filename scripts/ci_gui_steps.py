kind,action=sys.argv[1].split('-')[:2]
TAB,RET,ESC,CTRL,HOME,DOWN,SPACE=9,13,27,17,36,40,32
click(45,192); click(900,900); key(HOME,CTRL); time.sleep(.5)
click(906,67); time.sleep(1)
for i in range({'plain':0,'light':3,'rich':4}[kind]): key(TAB)
if kind!='plain': key(SPACE)
time.sleep(.3); shot('table_dialog'); key(RET); time.sleep(1.5); shot('table')
click(440,100); shot('in_cell')
if action=='type': text('abc')
else:
    click(1046,67); time.sleep(1); text('site'); shot('name'); key(RET); time.sleep(1.2); text('https://a.com'); shot('link_dialog'); key(RET); time.sleep(1.2)
shot('done')
if action=='link':
    click(376,100,True); time.sleep(1); shot('menu_on_link'); key(ESC); time.sleep(.5)
if kind=='light': click(470,100)
click(470,100,True); time.sleep(1); shot('menu_in_cell')
for i in range(6): key(DOWN); time.sleep(.1)
shot('delete_selected'); key(RET)
if not hung('delete'): shot('after_delete'); click(900,900); text('zz'); shot('typed'); hung('typing')
