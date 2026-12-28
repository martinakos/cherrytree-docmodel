TAB,RET,ESC,CTRL,HOME,END,SPACE,APPS=9,13,27,17,36,35,32,0x5D
def menu(x,y,name): click(x,y,True); time.sleep(.6); shot(name); key(ESC); time.sleep(.8)
def table():
    click(906,67); time.sleep(1); shot('table_dialog')
    for i in range(4): key(TAB)
    key(SPACE); time.sleep(.3); shot('rich_ticked'); key(RET); time.sleep(1.5)
def link(): click(1046,67); time.sleep(1); text('address'); key(RET); time.sleep(1.2); text('https://a.com'); key(RET); time.sleep(1.2)
if 'doc' in sys.argv[1]:
    shot('open')
    for y in (100,112,124,136,148,160,172):
        for x in (435,700): menu(x,y,f'menu_{x}_{y}')
else:
    click(45,192); key(ord('N'),CTRL); time.sleep(1.5); text('new'); key(RET); time.sleep(1.5); click(900,500)
    table(); click(440,100)
    if 'button' in sys.argv[1]: link()
    else: text('https://a.com '); time.sleep(1)
    shot('link')
    menu(432,100,'direct'); menu(432,100,'again'); click(900,500); menu(432,100,'from_page')
    click(440,125); menu(432,100,'from_other_cell'); key(END); key(APPS); time.sleep(.6); shot('menu_key'); key(ESC); time.sleep(.5)
    key(ord('A'),CTRL); menu(432,100,'selected'); click(560,100); menu(560,100,'beside_the_link')
