#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      run.py
#       Purpose :   Tests the machine through its control link : devices, interrupt, tape, typing and reset.
#       Date :      30th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 run.py [<BASIC's tape>]     (the emulator built, the ROM in build/roms/interact)
#
#       With Level II BASIC's tape (which isn't in the repository) it also types a program in, saves it, loads
#       what was saved, and lists it again.
#
import os,shutil,subprocess,sys,tempfile,time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0,os.path.join(HERE,"../../scripts"))
import control

EMULATOR = os.path.join(HERE,"../../../build/interact")
PORT = 6589
failed = 0

def Check(name,found,wanted):
    global failed
    ok = wanted(found) if callable(wanted) else found == wanted
    failed += not ok
    print("{0:<44} {1}".format(name,"ok" if ok else "FAILED : {0!r}".format(found)))

def Block(address,flag,data = b"",length = None):                                # Of a tape
    n = len(data) if length is None else length
    out = bytes([ 5,address & 255,address >> 8,n & 255,n >> 8,flag ])
    if flag == 0xFE: return out + bytes([ 1 ]) + data
    for i in range(0,len(data),256): out += bytes([ len(data[i:i + 256]) & 255 ]) + data[i:i + 256]
    return out

class Machine:
    def __init__(self,directory):
        self.process = subprocess.Popen([ EMULATOR,"-storage",directory,"-headless","-speed","0","-control",str(PORT) ],stdout = subprocess.DEVNULL,stderr = subprocess.STDOUT)
        time.sleep(0.7)
        self.link = control.Link("tcp:localhost:{0}".format(PORT))
    def Do(self,*words): return self.link.Command(*words)
    def Peek(self,address,count = 1): return bytes.fromhex(self.Do("PEEK","{0:X}".format(address),"{0:X}".format(count)).split()[-1])
    def Poke(self,address,data): self.Do("POKE","{0:X}".format(address),bytes(data).hex())
    def Run(self,frames):
        self.Do("RUN","{0:X}".format(frames))
        end = time.time() + 10
        while self.Do("STATUS").split()[1] != "0":
            if time.time() > end: raise SystemExit("FAILED : it didn't run {0} frames".format(frames))
            time.sleep(0.01)
    def Type(self,text):
        control.TypeText(self.link,text)

def Name(name): return name.encode().hex()

def Machinery(m):
    m.Do("RESET");m.Run(60)
    Check("the ROM is there",m.Peek(0,3)[0] != 0xFF,True)
    Check("nothing at $0800",m.Peek(0x800,4),b"\xFF" * 4)
    m.Poke(0,[ 0x55 ]);Check("the ROM can't be written",m.Peek(0) != b"\x55",True)
    for k,there in ("16",False),("48",True):
        m.Do("MEMORY",k);m.Poke(0x7FFF,[ 0x12 ]);m.Poke(0x8000,[ 0x34 ]);m.Poke(0xFFFF,[ 0x56 ])
        Check(k + "K",(m.Peek(0x7FFF),m.Peek(0x8000),m.Peek(0xFFFF)),(b"\x12",b"\x34",b"\x56") if there else (b"\x12",b"\xFF",b"\xFF"))
#       inc hl and jp, with interrupts off : 15 cycles.
    m.Do("RESET")
    m.Poke(0x7000,bytes.fromhex("F3210000" "23" "C30470"));m.Do("SETREG","PC","7000");m.Run(10)
    hl = int(m.Do("REGS").split()[3],16)
    Check("cycles in 10 frames",hl * 15,lambda n: abs(n - 10 * 262 * 127) < 60)
    m.Poke(0x3000,[ 0x38 ])
    before = m.Peek(0x3000)[0] & 0x7F;m.Run(1);after = m.Peek(0x3000)[0] & 0x7F
    Check("the counter goes up 262 a frame",(after - before) & 0x7F,262 & 0x7F)
    m.Do("RESET")
    m.Run(60)
    Check("the ROM waits for a key",m.Do("STATUS").split()[3:],["0","1"])

def Joysticks(m):
    m.Do("RESET");m.Run(60);m.Poke(0x7000,bytes.fromhex("F3C30170"));m.Do("SETREG","PC","7000");m.Run(1)
    def Channel(n): m.Poke(0x3000,[ n << 3 ]);return m.Peek(0x3000)[0]
    Check("nothing pressed",(m.Peek(0x3800,8),Channel(1),Channel(4)),(b"\xFF" * 8,0x80,0x80))
    for player in 0,1:
        for bits,mask in (1,4),(2,8),(4,1),(8,2):
            m.Do("JOYSTICK",player,"{0:X}".format(bits));m.Run(1)
            Check("joystick {0}, {1}".format(player + 1,{ 1:"up",2:"down",4:"left",8:"right" }[bits]),m.Peek(0x3807)[0],0xFF ^ (mask << (4 * player)))
        m.Do("JOYSTICK",player,"10");m.Run(1);Check("its fire button",(Channel(1),Channel(4)),(0,0x80) if player == 0 else (0x80,0))
        m.Do("JOYSTICK",player,"0");m.Do("KNOB",player,"33");Check("its knob",Channel(2 + 3 * player),0x33)

def Tapes(m,directory):
    program = bytes.fromhex("31 00 60 F3 3E 07 32 00 10 C3 09 4C")           # At $4C00 : ld sp,$6000, di, motor off, stay there
    data = bytes(i * 7 & 255 for i in range(700))
    tape = Block(0x4000,0xFE,b"\xE4",0x900) + Block(0x5000,0xFF,data) + Block(0x4C00,0xFF,program) + Block(0,0xFD)
    for name,front in ("plain.k7",b""),("leader.k7",b"\x00" * 50 + b"\xFF" * 20):
        with open(os.path.join(directory,name),"wb") as f: f.write(front + tape)
        m.Do("START",Name("/" + name));m.Run(4000)
        Check(name + " : fill, data, and it starts",(m.Peek(0x4000,0x900) == b"\xE4" * 0x900,m.Peek(0x5000,700) == data,m.Do("REGS").split()[5].upper()),(True,True,"4C09"))
    with open(os.path.join(directory,"empty.k7"),"wb"): pass
    try: m.Do("START",Name("/empty.k7"));Check("an empty file isn't a tape",True,False)
    except control.ControlError: Check("an empty file isn't a tape",True,True)

def Basic(m,directory):
    def Text(): return m.Peek(0x4000,77 * 32)
    m.Do("RESUME")
    def Wait(limit = 20):
        end = time.time() + limit
        while m.Do("TYPE").split()[0] != "0" and time.time() < end: time.sleep(0.05)
        time.sleep(0.5)
    m.Do("START",Name("/basic.cin"));time.sleep(2)
    m.Type('new\n10 print "abc"\n20 print 6*7;1-2/4\n');Wait()
    m.Type("csave\n");Wait()
    saved = os.path.join(directory,"saves.k7")
    Check("BASIC's program was saved",os.path.exists(saved) and b'"ABC"' in open(saved,"rb").read(),True)
    m.Type("list\n");Wait();listed = Text()
    m.Do("TAPE",Name("/saves.k7"))
    m.Type("new\nlist\n");Wait();empty = Text()
    m.Type("cload\n");Wait();m.Type("list\n");Wait();again = Text()
    rows = lambda s,n: s[(77 - n) * 32:]                                        # (The end of it : the listing, and what is after)
    Check("NEW took it away",rows(empty,42) != rows(listed,42),True)
    Check("and it was loaded again",rows(again,42),rows(listed,42))

def Main():
    with tempfile.TemporaryDirectory() as d:
        if len(sys.argv) > 1: shutil.copy(sys.argv[1],d + "/basic.cin")
        m = Machine(d)
        try:
            Machinery(m);Joysticks(m);Tapes(m,d)
            if len(sys.argv) > 1: Basic(m,d)
        finally:
            m.link.Close();m.process.terminate();m.process.wait()
    print("All correct" if failed == 0 else "{0} failed".format(failed))
    sys.exit(failed != 0)

if __name__ == "__main__": Main()
