"""Build unpowered Edge3 fit parts in ./edge3-build. Units are mm.
Coordinates use x right, y from antenna toward rear stop, z up.
"""
import numpy as np
import trimesh
from sexpdata import loads,dumps,Symbol as S
def many(o,k):return [i for i in o if isinstance(i,list) and str(i[0])==k]
def g(o,k):return next(iter(many(o,k)),[])
def bodies(t):
 import collections
 g=collections.defaultdict(set)
 for a,b in t.edges_unique:g[a].add(b);g[b].add(a)
 n=0
 while g:
  n+=1;q=[next(iter(g))]
  while q:q.extend(g.pop(q.pop(),()))
 return n

from pathlib import Path
import sys,os,math

from OCP.BRepPrimAPI import BRepPrimAPI_MakeBox,BRepPrimAPI_MakeCylinder
from OCP.BRepAlgoAPI import BRepAlgoAPI_Cut,BRepAlgoAPI_Common
from OCP.BRep import BRep_Builder
from OCP.TopoDS import TopoDS_Compound
from OCP.gp import gp_Pnt,gp_Ax2,gp_Dir
from OCP.STEPControl import STEPControl_Writer,STEPControl_AsIs,STEPControl_Reader
from OCP.BRepCheck import BRepCheck_Analyzer
from OCP.BRepGProp import BRepGProp
from OCP.GProp import GProp_GProps
def box(x,y,z,w,h,d):return BRepPrimAPI_MakeBox(gp_Pnt(x,24-y-h,z),w,h,d).Shape()
def cut(a,b):return BRepAlgoAPI_Cut(a,b).Shape()
def drill(a,x,y,z,r,h):return cut(a,BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(x,24-y,z),gp_Dir(0,0,1)),r,h).Shape())

from OCP.BRepBuilderAPI import BRepBuilderAPI_Transform
from OCP.gp import gp_Trsf,gp_Vec
from OCP.BRepAlgoAPI import BRepAlgoAPI_Fuse
from OCP.BRepMesh import BRepMesh_IncrementalMesh
from OCP.StlAPI import StlAPI_Writer
from OCP.BRepBndLib import BRepBndLib
from OCP.Bnd import Bnd_Box
from OCP.BRepPrimAPI import BRepPrimAPI_MakeSphere
from OCP.TopAbs import TopAbs_SOLID
from OCP.TopExp import TopExp_Explorer
def cylinder(x,y,z,r,h):return BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(x,24-y,z),gp_Dir(0,0,1)),r,h).Shape()
def fuse(a,b):return BRepAlgoAPI_Fuse(a,b).Shape()
def bounds3(a):
 b=Bnd_Box();BRepBndLib.AddOptimal_s(a,b);return tuple(round(k,4) for k in b.Get())
def combo(geom):
 bld=BRep_Builder();comp=TopoDS_Compound();bld.MakeCompound(comp)
 for a in geom:bld.Add(comp,a)
 return comp
def out(name,geom,stl=False):
 p=str(P/name);m=combo(geom);w=STEPControl_Writer();w.Transfer(m,STEPControl_AsIs);w.Write(p+'.step')
 rd=STEPControl_Reader();rd.ReadFile(p+'.step');rd.TransferRoots();assert BRepCheck_Analyzer(rd.OneShape()).IsValid(),name
 print('CHECK',name,bounds3(m),flush=True)
 if stl:
  a=geom[0];it=TopExp_Explorer(a,TopAbs_SOLID);assert it.More();it.Next();assert not it.More()
  BRepMesh_IncrementalMesh(a,.015,False,.15,True);sw=StlAPI_Writer();sw.ASCIIMode=False;assert sw.Write(a,p+'.stl')
def overlap(a,b,tag):
 prop=GProp_GProps();BRepGProp.VolumeProperties_s(BRepAlgoAPI_Common(a,b).Shape(),prop)
 assert abs(prop.Mass())<1e-7,(tag,prop.Mass())
from OCP.ShapeUpgrade import ShapeUpgrade_UnifySameDomain
D=Path('edge3-build');D.mkdir(exist_ok=True)
M={}
def store(name,m,count=1):
 m.apply_translation(-m.bounds[0]);file=D/(name+'.stl');file.parent.mkdir(exist_ok=True,parents=True);m.export(file)
 t=trimesh.load(file,process=True)
 assert t.is_volume and t.is_watertight and t.is_winding_consistent and bodies(t)==count,(name,bodies(t),t.volume,t.is_watertight)
 assert abs(t.bounds[0,2])<.00001
 M[name]=t
 print(name,t.extents.round(3),bodies(t))
def st(name,s,flip=False):
 u=ShapeUpgrade_UnifySameDomain(s,True,True,False);u.Build();s=u.Shape()
 assert BRepCheck_Analyzer(s).IsValid(),name
 BRepMesh_IncrementalMesh(s,.007,False,.12,True)
 sw=StlAPI_Writer();sw.ASCIIMode=False;sw.Write(s,str(D/'tmp6.stl'))
 m=trimesh.load(str(D/'tmp6.stl'),process=True)
 if flip:m.apply_transform(trimesh.transformations.rotation_matrix(math.pi,[1,0,0]))
 store(name,m)
def plate(name,layout):
 ms=[]
 for id,x,y in layout:
  m=M[id].copy();m.apply_translation([x,y,0])
  for a in ms:assert np.any((m.bounds[0,:2]>=a.bounds[1,:2]+1)|(m.bounds[1,:2]<=a.bounds[0,:2]-1))
  ms.append(m)
 store(name,trimesh.util.concatenate(ms),len(ms))
board=cut(box(.2,0,5.3,23.6,23.6,.8),box(6.6,-1,5,10.8,4,2))
for x in (19.6,20.9):board=drill(board,x,6.3,5,.8,2)
board=cut(board,box(19.6,5.5,5,1.3,1.6,2))
pcb=loads((Path(__file__).resolve().parents[1]/'A6.2/A6-Y/Yacht.kicad_pcb').read_text(encoding='utf8'))
for f in many(pcb,'footprint'):
 k=g(f,'property')[2]
 if not k.startswith('U') or k=='U1':continue
 x,y=g(f,'at')[1:3];w,h=g(g(f,'fp_rect'),'end')[1:3]
 board=fuse(board,box(x-100-w,y-100-h,6.05,2*w,2*h,{'U2':.95,'U3':.6,'U4':1.55,'U5':.9}[k]+.05))
for x in [7,16.5]:board=fuse(board,box(x,3.2,6,.5,9.3,.3))
module=box(7,0,6.3,10,12.5,1.7)
st('Parts/03-PCB',board)
st('Parts/04-Radio',module)
bat=box(1,8.5,.6,22,14.5,3.9)
st('Parts/05-Cell-with-bedding',bat)
tray=cut(box(-.6,-.8,-1,25.2,25.2,9.35),box(0,-.2,.6,24,24,9))
tray=cut(tray,box(5.1,-1,-2,3.8,26,2))
for x in [-1,23.2]:
 tray=cut(tray,box(x,16,4.6,1.8,9,5))
for x in [-.1,23.25]:
 tray=fuse(tray,box(x,4,.5,.85,11,4.8))
lid=box(-.6,-.8,8.35,25.2,25.2,.6)
st('01-Tray',tray);st('02-Lid',lid)
for o in [board,module,bat]:overlap(o,tray,'tray');overlap(o,lid,'lid')
def dock(tips=True):
 a=fuse(box(-8,24.4,-3,40,5,10),box(1,-5,-3,22,30,2))
 a=fuse(a,box(5.3,-4.8,-1,3.4,29,.8))
 for s in [-1,1]:
  def block(l,r,y,h,z,d):return box(12+min(l*s,r*s),y,z,r-l,h,d)
  a=fuse(a,block(10,17,-5,7,-3,2))
  a=fuse(a,block(12.95,17,-5,7,-3,11))
  a=fuse(a,block(13.8,15.4,1,20,-3,9.5))
  a=fuse(a,block(18.2,19.8,18,8,-3,10))
  if tips:a=fuse(a,cylinder(12+s*14.6,20.1,5.2,3,1))
 return a
a=dock();st('06-Dock',a)
plate('Print-kit',[('01-Tray',0,0),('02-Lid',29,0),('Parts/03-PCB',58,0),('Parts/04-Radio',45,31),('Parts/05-Cell-with-bedding',59,31),('06-Dock',0,30)])
P=D;out('Assembly-relaxed',[tray,lid,board,module,bat,a])
rigid=dock(False)
for i in range(31):
 t=gp_Trsf();t.SetTranslation(gp_Vec(0,i,0))
 for sh in [tray,lid,board,module]:
  o=BRepBuilderAPI_Transform(sh,t,True).Shape()
  overlap(rigid if sh is board else a,o,i)
  if sh is board and i>=5:overlap(a,o,i)
(D/'tmp6.stl').unlink()
print('sweep OK')
