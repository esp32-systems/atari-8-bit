#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      getroms.py
#       Purpose :   Finds the Atari's ROMs in a zip file or a directory, whatever they are called.
#       Date :      25th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 getroms.py <zip file or directory> [directory]
#
#       The second is build/roms/atari-8-bit if not given, where the PC's emulator looks as well as in
#       /systems/roms/atari-8-bit on its storage. "control.py roms" sends them from there to the SD card. They are
#       known by their SHA-256. Any that aren't there are listed. See documents/roms.md.
#
import hashlib,os,sys,zipfile

TARGET = os.path.join(os.path.dirname(os.path.abspath(__file__)),"../../build/roms/atari-8-bit")
MOST = 65536                                                                    # Bigger files aren't looked at
ROMS = {                                                                        # Their SHA-256s
    "a77050b2d81db2d11eaa3dbafd8ec2531b478abcc3bcc4b0d846b634e885edb1":"co61598b.rom",
    "4988cb41121921f997ab17a59dd1909fece9273699eba0c6fbaafae104aa27b0":"co24947a.rom",
    "43de6502b77d3e7058fce6f4ed261cafbec37926b797bb1ae24470d39c998ea9":"co60302a.rom",
    "0ace07d4ed099d700d63b3220a7f6bcfc5e2627975b2b0bb3157796bb12852da":"basica.rom",
    "b1f7774bad07e02e03ef53ece3c29a5b7546fe967a42a73d0a4f65ce6248bde7":"co12399b.rom",
    "7bb438a6f6f1d113acf314a9726aec4115869a87a22c0b03a472d4f71f1e5892":"co12499b.rom",
    "dbc3e97f9e9bbfd7632895f29584f0137aea4dc95f2430f04c8060fff5a6ca3b":"co14599b.rom",
    "80b099ebb99b3d2c1603dfc891d2362fa716e6b3bd095a278dfba3e506584608":"co12499a.rom",
    "3926493cb27f3e9489d77d380a9c2fd63c14564b3b3daa89268555bdda2ad61e":"co14599a.rom",
    "8cdf0168b075d56d8c60cae949b23a58c7f5986f193fd4707606ed4fe9606fb5":"co15199.rom",
    "9531b77a051bc3abcfab49728c6efd03b8d645008a1457e58d6179467b1a9648":"co15299.rom",
    "d1eb0dcda7445e18709b7f63cb716cb2562323a4906a32af9e1158fb25375452":"co60616b.rom",
    "922c76fe56faf81c872d18ff2d8939e47f9335f37aa95fb37ba8f47e7986d5bc":"co60617b.rom",
    "1861b6265e14a2293a8f80b2fe05e536b61bf96b315266364e0818148932e811":"c101687.rom",
}
NEEDED = "co61598b.rom"                                                         # The others are for some models only

def Files(source):
    if os.path.isdir(source):
        for directory,_,names in os.walk(source):
            for name in names:
                path = os.path.join(directory,name)
                if os.path.isfile(path) and os.path.getsize(path) <= MOST: yield open(path,"rb").read()
    else:
        with zipfile.ZipFile(source) as z:
            for i in z.infolist():
                if i.file_size <= MOST: yield z.read(i)

if len(sys.argv) < 2: sys.exit("getroms.py <zip file or directory> [directory]")
target = sys.argv[2] if len(sys.argv) > 2 else TARGET
os.makedirs(target,exist_ok = True)
found = set()
for data in Files(sys.argv[1]):
    name = ROMS.get(hashlib.sha256(data).hexdigest())
    if name is None: continue
    with open(os.path.join(target,name),"wb") as f: f.write(data)
    found.add(name)
for name in sorted(set(ROMS.values()) - found): print(name,"isn't there")
print("{0} of {1} ROMs, in {2}".format(len(found),len(ROMS),target))
sys.exit(NEEDED not in found)
