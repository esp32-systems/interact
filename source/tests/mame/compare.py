#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      compare.py
#       Purpose :   Loads tapes in MAME and in this emulator, and compares the pictures, dot by dot.
#       Date :      30th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 compare.py <tape or directory> ... [--jobs <n>] [--out <directory>]
#
#       MAME (which must be installed) has its cassette's play and then L pressed, and is left until the tape has long been loaded. Its picture is
#       114 dots by 76, so the first 112 x 76 of ours are compared, by which of the 16 colours each is. What moves or is
#       random differs, so this says how many dots are the same, and leaves both pictures to be looked at :
#       <name>.png in the directory given, ours on the left.
#
#       It needs PIL, and the ROM in build/roms/interact.
#
import argparse,os,shutil,subprocess,sys,tempfile
from concurrent.futures import ThreadPoolExecutor
from PIL import Image

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)),"../../..")
EMULATOR = os.path.join(ROOT,"build/interact")
ROM = os.path.join(ROOT,"build/roms/interact/interact.rom")
QUIET = dict(os.environ,SDL_VIDEODRIVER = "dummy",SDL_AUDIODRIVER = "dummy")
SECONDS = 300                                                                   # Of MAME's time : a tape of 32K takes 270
FRAMES = 9000                                                                   # Ours, most of which is after it has loaded
WIDTH,HEIGHT = 112,76
LUA = """local n=0
emu.register_frame_done(function() n=n+1
  if n<120 or n>140 then return end
  manager.machine.ioport.ports[":KEY.5"].fields["l  L"]:set_value(n<130 and 1 or 0)
  if n==120 then manager.machine.cassettes[":cassette"]:play() end
  if n==125 then print("L IS DOWN",manager.machine.devices[":maincpu"].spaces["program"]:read_u8(0x3805)) end
end)
"""

def Colours(picture):                                                           # As bits, so that shades don't matter
    return [ tuple(0 if v < 64 else 1 if v < 200 else 2 for v in p) for p in zip(*[ iter(picture.tobytes()) ] * 3) ]

def Compare(tape,out):
    name = os.path.basename(tape)
    with tempfile.TemporaryDirectory() as d:
        os.makedirs(d + "/roms/interact");shutil.copy(ROM,d + "/roms/interact")
        local = "tape" + os.path.splitext(name)[1].lower()
        shutil.copy(tape,os.path.join(d,local))
        with open(d + "/keys.lua","w") as f: f.write(LUA)
        m = subprocess.run([ "mame","interact","-rompath",d + "/roms","-cass",os.path.join(d,local),"-video","none","-sound","none","-nothrottle",
                         "-seconds_to_run",str(SECONDS),"-autoboot_script",d + "/keys.lua","-snapshot_directory",d,"-snapname","theirs",
                         "-cfg_directory",d,"-nvram_directory",d,"-skip_gameinfo" ],env = QUIET,cwd = d,capture_output = True,text = True,timeout = 120)
        o = subprocess.run([ EMULATOR,"-storage",d,"-headless","-speed","0","-frames",str(FRAMES),"-load","/" + local,"-screenshot",d + "/ours.ppm" ],
                       env = QUIET,cwd = d,capture_output = True,text = True,timeout = 120)
        if "L IS DOWN\t191" not in m.stdout: return name,None,"MAME : L wasn't pressed"
        if not os.path.exists(d + "/theirs.png"): return name,None,"MAME : " + m.stderr.strip()[-100:]
        if not os.path.exists(d + "/ours.ppm"): return name,None,"ours : " + (o.stdout + o.stderr).strip()[-100:]
        theirs = Image.open(d + "/theirs.png").convert("RGB").crop((0,0,WIDTH,HEIGHT))
        ours = Image.open(d + "/ours.ppm")
        left,top = (ours.width - WIDTH * 8) // 2,(ours.height - 77 * 9) // 2
        ours = ours.crop((left,top,left + WIDTH * 8,top + HEIGHT * 9)).resize((WIDTH,HEIGHT),Image.NEAREST)
    a,b = Colours(ours),Colours(theirs)
    both = Image.new("RGB",(WIDTH * 2 + 4,HEIGHT),(255,128,0))
    both.paste(ours,(0,0));both.paste(theirs,(WIDTH + 4,0))
    both.resize((both.width * 2,both.height * 2),Image.NEAREST).save(os.path.join(out,name + ".png"))
    note = " (no tape in ours)" if "No tape" in o.stdout + o.stderr else ""
    return name,sum(x == y for x,y in zip(a,b)) * 100 / len(a),note

def Main():
    p = argparse.ArgumentParser()
    p.add_argument("tapes",nargs = "+");p.add_argument("--jobs",type = int,default = 6);p.add_argument("--out",default = "compared")
    args = p.parse_args()
    tapes = []
    for t in args.tapes: tapes += [ os.path.join(t,n) for n in sorted(os.listdir(t)) if n.lower().endswith((".cin",".k7")) ] if os.path.isdir(t) else [ t ]
    os.makedirs(args.out,exist_ok = True)
    same = 0
    with ThreadPoolExecutor(args.jobs) as pool:
        for name,percent,note in pool.map(lambda t: Compare(os.path.abspath(t),args.out),tapes):
            same += percent == 100
            print("{0:<42} {1}{2}".format(name,"FAILED " if percent is None else "{0:5.1f}%".format(percent),note))
    print("{0} of {1} are the same".format(same,len(tapes)))

if __name__ == "__main__": Main()
