if 'doc' in sys.argv[1]:
    TAB,RET,ESC,CTRL,HOME,END,SPACE,APPS=9,13,27,17,36,35,32,0x5D
    def menu(x,y,name): click(x,y,True); time.sleep(.6); shot(name); key(ESC); time.sleep(.8)
    if 'doc' in sys.argv[1]:
        shot('open')
        for y in (100,112,124,136,148,160,172):
            for x in (435,700): menu(x,y,f'menu_{x}_{y}')
    p.kill(); sys.exit()
kind,action=sys.argv[1].split('-')[:2]
TAB,RET,ESC,CTRL,HOME,END,DOWN,SPACE,APPS=9,13,27,17,36,35,40,32,0x5D
def table(k):    # Rich Table is ticked when the window opens
    click(906,67); time.sleep(1); shot('table_dialog')
    if k!='rich': click(666,578)
    if k=='light': click(666,552)
    time.sleep(.3); shot('table_choice'); click(998,692); time.sleep(1.5); shot('table')
def link(): click(1046,67); time.sleep(1); text('site'); key(RET); time.sleep(1.2); text('https://a.com'); key(RET); time.sleep(1.2)
def delete(x=470,y=100):
    click(x,y,True); time.sleep(1); shot('menu'); click(x+57,y+143); r=hung('delete'); shot('after_delete')
    if r: p.kill(); sys.exit()
# a new page
click(45,192); key(ord('N'),CTRL); time.sleep(1.5); text('new'); key(RET); time.sleep(1.5); shot('new_page'); click(900,500)
if action=='alone':      # the table is the only thing in the page
    table(kind); click(440,100); link(); shot('link'); click(900,500); shot('page_clicked')
    if kind=='light': click(470,100)
    delete()
elif action=='after':    # text before the table and a rich table with a link, then the new table
    text('hello'); key(RET); table('rich'); click(440,130); link(); shot('rich_link'); click(900,500); key(END,CTRL); key(RET); text('more')
    key(RET); table(kind); shot('second_table')
    y=218
    click(440,y); link(); shot('link'); click(900,600)
    click(470,y); delete(470,y)
elif action=='twice':    # delete, undo, redo, delete
    table(kind); click(440,100); text('abc'); click(900,500); click(470,100); delete(); key(ord('Z'),CTRL); time.sleep(1); shot('undo'); hung('undo')
    click(470,100); delete(); key(ord('Z'),CTRL); time.sleep(1); key(ord('Y'),CTRL); hung('redo'); shot('redo')
text('zz'); hung('typing'); shot('end')
