"""Find deathmatch ladder candidates in the final binary-mode DCL block."""
import struct,pathlib,collections
def table(runs):
 lens=[r%16 for r in runs for _ in range(1+r//16)]
 code=0;tab={}
 for n in range(1,max(lens)+1):
  code*=2
  for i,l in enumerate(lens):
   if l==n:tab[n,code]=i;code+=1
 return tab
lt=table([2,35,36,53,38,23]);dt=table([2,20,53,230,247,151,248])
def unpack(b):
 assert b[0]==0 and 4<=b[1]<=6
 out=bytearray(); pos=2; val=bits=0
 def read(n):
  nonlocal val,pos,bits
  while bits<n:val|=b[pos]<<bits;bits+=8;pos+=1
  v=val&((1<<n)-1);val>>=n;bits-=n;return v
 def dec(t):
  c=0
  for n in range(1,9):
   c=c*2+1-read(1)
   if (n,c) in t:return t[n,c]
  raise ValueError()
 while len(out)<8000000:
  if not read(1):out.append(read(8));continue
  i=dec(lt);l=[3,2,4,5,6,7,8,9,10,12,16,24,40,72,136,264][i]+read(max(0,i-7))
  if l==519:return bytes(out),pos
  n=2 if l==2 else b[1];d=(dec(dt)<<n)+read(n)+1
  for _ in range(l):out.append(out[-d])

def geometry(path):
 b=path.read_bytes()
 start=struct.unpack_from('<I',b,4)[0]
 size=struct.unpack_from('<I',b,start+12)[0]
 a,n=unpack(b[start+16:])
 if len(a)!=size or start+16+n!=len(b):raise ValueError("unexpected JAM block size")
 return a

def scan(path):
 import re
 a=geometry(path)
 points=collections.defaultdict(set)
 for match in re.finditer(rb'(?=(...[DE]...[DE]...[DE]))',a,re.S):
  x,y,z=struct.unpack_from('<fff',a,match.start())
  if 1200<x<3000 and 800<y<1250 and 1000<z<2800:
   points[round(x,1),round(z,1)].add(round(y,1))
 runs=collections.defaultdict(list)
 for (x,z),ys in points.items():
  for y in ys:
   if round(y+1,1) not in ys:continue
   for d in (3,4,8):
    if round(y-d,1) in ys and round(y-d+1,1) in ys: continue
    h=y
    while round(h+d,1) in ys and round(h+d+1,1) in ys:h=round(h+d,1)
    if h-y>=3*d:runs[y,h,d].append((x,z))

 return sorted((key,sorted(rails)) for key,rails in runs.items() if len(rails)>=4)

def ladders(path):
 a=geometry(path)
 # Locate groups of six regularly spaced crossbars in DM1's XYZ data.
 import re
 points=collections.defaultdict(set)
 for m in re.finditer(rb'(?=(...[DE]...D...D))',a,re.S):
  x,y,z=struct.unpack_from('<fff',a,m.start())
  if 1900<x<2600 and 975<y<1030 and 1300<z<1800:
   points[round(x,1),round(z,1)].add(round(y,1))
 levels={980+4*i+j for i in range(6) for j in (3,4)}
 rails={p for p,v in points.items() if levels<=v}
 return sorted((x+.5,980,z+2) for x,z in rails if {(x+1,z),(x,z+4),(x+1,z+4)}<=rails)

if __name__=="__main__":
 import argparse
 parser=argparse.ArgumentParser(description=__doc__)
 parser.add_argument('--scan',action='store_true',help='report candidate rung runs as (first Y, last Y, spacing), XZ points')
 parser.add_argument('map',type=pathlib.Path)
 args=parser.parse_args()
 print((scan if args.scan else ladders)(args.map))
