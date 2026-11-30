"""Plays Doruk levels with the bot on the emulator and prints (frame cleared, lives, hp, score) or (None, x, lives, state).
   usage: doruk_scan.py 1-2 2-3 ...   (about a minute a level; needs make -C sw build/game_doruk.bin)"""
import sys, os
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
sys.path.insert(0, os.path.join(ROOT, "tools"))
from emu6502 import Konsol
from mkcart import ek_block
from doruk_bot import Bot
B=os.path.join(ROOT, "sw/build") + "/"
def play(world,stage,limit=4500):
    k=Konsol(open(B+"boot.bin","rb").read())
    g=bytearray(open(B+"game_doruk.bin","rb").read())
    sym={}
    for l in open(B+"game_doruk.lbl"):
        _,a,n=l.split(); sym[n.lstrip(".")]=int(a,16)
    g[sym["_world"]-0x400]=world; g[sym["_stage"]-0x400]=stage; g[sym["_dev_skip"]-0x400]=1
    k.ram[0x400:0x400+len(g)]=g
    k.cart=bytearray(ek_block(open(B+"game_doruk.bin.ek","rb").read())+open(B+"game_doruk.bin.dat","rb").read()); k.cart_addr=0
    k.pc=0x400
    rd=lambda n,s=1,off=0: sum(k.rd(sym["_"+n]+off+i)<<(8*i) for i in range(s))
    bot=Bot(os.path.join(ROOT, f"sw/games/doruk/levels/{world}-{stage}.txt"))
    for f in range(20): k.frame()
    for f in range(limit):
        en=[(rd("e_type",1,i),rd("e_x16",2,2*i)>>4,rd("e_y16",2,2*i)>>4,rd("e_state",1,i)) for i in range(14)]
        s={"hx":rd("hx16",2)>>4,"hy":rd("hy16",2)>>4,"vy":(lambda v: v-256 if v>127 else v)(rd("hvy")),"on_ground":rd("on_ground"),"enemies":[e for e in en if e[0]]}
        k.pads[0]=bot.decide(s)
        k.frame()
        if rd("state")==2: return f, rd("lives"), rd("hp"), rd("score",2)
    return None, s["hx"], rd("lives"), rd("state")
if __name__=="__main__":
    for lv in sys.argv[1:]:
        w,st=map(int,lv.split("-"))
        print(lv, play(w,st), flush=True)
