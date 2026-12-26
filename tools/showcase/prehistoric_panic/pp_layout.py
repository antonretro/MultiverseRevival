"""Prehistoric Panic, read from the map. Tiles; x 0 = map px 28, y 0 = map px 0."""
W,H=80,25
def rect(x0,y0,x1,y1):return {(x,y) for x in range(x0,x1+1) for y in range(y0,y1+1)}
g=rect(30,10,35,10)|rect(24,11,35,24)|rect(6,19,11,24)|rect(0,20,11,24)|rect(18,19,35,24)|rect(0,23,38,24)|rect(30,0,39,1)|rect(30,0,35,3)|rect(45,4,50,15)|rect(54,20,65,24)|rect(60,19,65,24)|rect(69,12,74,24)|rect(78,8,85,15)
g={c for c in g if c[0]<W}
semi=[(18,3,7),(18,6,11),(12,6,15),(36,6,10),(39,6,14),(36,6,18),(45,6,22),(51,3,12),(51,3,4),(63,6,12),(66,3,16),(75,5,22)]      # x, width, row: grass top
donut=[(15,11),(16,11),(17,11),(42,4),(43,4),(44,4),(42,22),(43,22),(44,22),(51,22),(52,22),(53,22),(66,20),(67,20),(68,20)]
flip=[(12,19),(13,19),(75,12),(76,12),(77,12)]
quest=[(14,19),(23,15)]
coins=[(8,17),(9,17),(20,17),(21,17),(26,9),(27,9),(37,16),(38,16),(42,12),(43,12),(65,10),(66,10),(77,20),(78,20)]
clock=[(37,21)]
pipes=[(39,22,'up'),(28,1,'down')]
piranha=[(33,12),(48,24),(63,21)]           # centre x, row line of the red flower
# brown walls: F full, a b c d = half cells (a lower right, b lower left, c upper right, d upper left)
_w='''
                    FFFF.......##########FFFFF
                 FFFFFFF.......##########FFFFFFF
                 FFd.cFF......a######FFFFFFFFFFF
                 FF...FF......F######FFFFFFFFFFd
                 FFb.aFF......FFd...cFFFFFFFFF######FFF
                 cFFFFFd......FF.....cFFd..cFF######FFF
                  cFFFd.......FF......FF....FF######FFF
                  FFF.......aFFb.....FF....FF######FFFFFFFFFFFFFFFFb...........F
                  FFF.......FFFF.....FF....cF######FFFFFFFFFFFFFFFF...........##
                  FFF.......FFFF....aFF.....F######FFFFFFFFFF.cFFFd...........##
                  FFF......aFF######FFFFFF..F######FFFFFFFFFF..FFF..........a##
                  FFFFFF############FFFFFd..c######FFFFFd.cFF..FFF.........aFF##
                  FFFFFF############FFFFF....######FFFFF...FF..FFFFFF######FFF##
                  FFFFFF############FFFFd....######FFFcFb.aFF..FFFFFF######FFF##
                  cFFFFF############FFFFFFFFF######FFF.FFFFFF..FFFFFF######FFF##
            FFFFFF.cFFFF############cFFFFFFFF######FFF.FFFFFFb.cFFFFd######FFF##
            FFFFFF....cF############.cFFFFFFFFFFFFFFFF.cFFFFFF..FFFFF######FFFFF
            FFFFFF.....c############..FFFFFFFFFFFFFFFF....cFFF..FFFFF######FFFFF
           aFd.cFFb.....############FFFFFFFFd......FFF.....FFF..FFFFF######FFFFF
      ######F...FF##################FFFFFFFF.......cFd.....F######FFF######FFFFF
############Fb.aFF##################FFFFFFFF..........############FFF######FFFFF
############FFFFFF##################..cFFFFd..........############FFF######FFFFF
############FFFFFF##################.....FF..FFFFFF...############FFF######FFFFF
#######################################..cFb.FFFFFF...############cFd######FFFFF
#######################################...FF.FFFFFF...############...######FFFFF'''.split('\n')[1:]
_w=[r[1:] if y<7 else r for y,r in enumerate(_w)]
wall={(x,y):c for y,r in enumerate(_w) for x,c in enumerate(r) if c in 'Fabcd'}
wall.update({(x,0):'F' for x in(45,46)})          # row 0 is under the score there; the row below goes on
wall.pop((76,10),None);wall[77,10]='a'                    # one column too far left in the table
_h={(x,y) for y,r in enumerate(_w) for x,c in enumerate(r) if c=='#'}
bad=sorted((_h^g)&{(x,y) for y,r in enumerate(_w) for x in range(len(r))})
covered={(x+i,y+d) for x,w,y in semi for i in range(w) for d in (0,1)}|set(donut+flip+quest+coins+clock)
