#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      run.py
#       Purpose :   Sets the sound chip in several ways, records what is played, and measures it.
#       Date :      30th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 run.py              (the emulator built, the ROM in build/roms/interact)
#
#       The frequencies are those that were measured on a Hector, whose sound is the same. All of the way through is
#       tested : the machine's addresses, the chip, the queue, and SDL, which writes what it plays to a file.
#
import array,os,subprocess,sys,tempfile,time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0,os.path.join(HERE,"../../scripts"))
import control

EMULATOR = os.path.join(HERE,"../../../build/interact")
PORT = 6588
RATE = 48000
SECONDS = 1.2

#       Name, what $2000-$2003 and $2800-$2803 and $3000 are given, and the frequency (0 silent, None noise)
VCO,SLF,NOISE,OFF = 0,4,1,7                                                     # The mixer, as $3000's bits 0-2 are wired
TESTS = [
    ("VCO 5100Hz",      [ 0,0,0x00,0,0,0,0,0x80 ],VCO,5100),
    ("VCO 1200Hz",      [ 0,0,0x40,0,0,0,0,0x80 ],VCO,1200),
    ("VCO 570Hz",       [ 0,0,0x80,0,0,0,0,0x80 ],VCO,570),
    ("VCO 120Hz",       [ 0,0,0xC0,0,0,0,0,0x80 ],VCO,120),
    ("SLF 255Hz",       [ 0,0x00,0,0,0,0,0,0x80 ],SLF,255),
    ("SLF 65Hz",        [ 0,0x40,0,0,0,0,0,0x80 ],SLF,65),
    ("VCO at 1.41V",    [ 0,0,0x00,0,0,0,0,0xC0 ],VCO,5100 * 0.02 / 1.43),
    ("Noise",           [ 0,0,0,0,0,0,0,0x80 ],NOISE,None),
    ("Mixer off",       [ 0,0,0,0,0,0,0,0x80 ],OFF,0),
    ("Inhibited",       [ 0,0,0,0,0,0,0x40,0x80 ],VCO,0),
    ("One shot over",   [ 0,0,0,0,0,0x40,0x80,0 ],VCO,0)
]

def Main():
    with tempfile.TemporaryDirectory() as d:
        raw = d + "/sound.raw"
        env = dict(os.environ,SDL_VIDEO_DRIVER = "dummy",SDL_AUDIO_DRIVER = "disk",SDL_AUDIO_DISK_OUTPUT_FILE = raw)
        p = subprocess.Popen([ EMULATOR,"-storage",d,"-control",str(PORT) ],env = env,stdout = subprocess.DEVNULL,stderr = subprocess.STDOUT)
        marks = []
        try:
            time.sleep(2)
            link = control.Link("tcp:localhost:{0}".format(PORT))
            link.Command("POKE","6000","F3C30160")                              # DI, and stay there : the ROM's interrupt
            link.Command("SETREG","PC","6000");time.sleep(0.1)                  # writes to $3000
            for name,latches,mixer,hz in TESTS:
                for i,v in enumerate(latches): link.Command("POKE","{0:X}".format((0x2000 if i < 4 else 0x2800) + (i & 3)),"{0:02X}".format(v))
                link.Command("POKE","3000","{0:02X}".format(mixer))
                time.sleep(SECONDS * 0.5);start = os.path.getsize(raw)
                time.sleep(SECONDS);marks.append((start,os.path.getsize(raw)))
            link.Close()
        finally:
            p.terminate();p.wait()
        data = open(raw,"rb").read()
    failed = 0
    for (name,latches,mixer,hz),(start,end) in zip(TESTS,marks):
        s = array.array("h",data[start & ~3:end & ~3])[0::2]
        top,bottom = max(s),min(s);middle = (top + bottom) / 2;gap = (top - bottom) / 8
        crossings,high = 0,False
        for v in s:
            if not high and v > middle + gap: high = True;crossings += 1
            elif high and v < middle - gap: high = False
        found = crossings * RATE / len(s)
        if hz == 0: ok = top - bottom < 300
        elif hz is None: ok = top - bottom > 4000 and found > 200
        else: ok = top - bottom > 4000 and abs(found - hz) <= max(2,hz * 0.03)
        failed += not ok
        print("{0:<16} {1:7.1f}Hz, wanted {2:<7} from {3:6d} to {4:6d}  {5}".format(name,found,"noise" if hz is None else round(hz),bottom,top,"ok" if ok else "FAILED"))
    print("All correct" if failed == 0 else "{0} failed".format(failed))
    sys.exit(failed != 0)

if __name__ == "__main__": Main()
