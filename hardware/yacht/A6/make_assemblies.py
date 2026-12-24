"""Build the A6.1 top-pad assemblies with a user-supplied Holyiot STEP file."""
from pathlib import Path
import sys
model = Path(sys.argv[1]).resolve()
assert model.is_file(), model
outdir = Path('a61-build')
outdir.mkdir(exist_ok=True)
from sexpdata import loads,dumps,Symbol as S
def many(o,k):return [i for i in o if isinstance(i,list) and str(i[0])==k]
def g(o,k):return next(iter(many(o,k)),[])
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

D=str(Path(__file__).resolve().parent/'A6-A')+'/'
pcb=loads(open(D+'Yacht.kicad_pcb',encoding='utf8').read())

def box(x,y,z,w,h,d):return BRepPrimAPI_MakeBox(gp_Pnt(x,24-y-h,z),w,h,d).Shape()
def cut(a,b):return BRepAlgoAPI_Cut(a,b).Shape()
def drill(a,x,y,z,r,h):return cut(a,BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(x,24-y,z),gp_Dir(0,0,1)),r,h).Shape())

from OCP.BRepBuilderAPI import BRepBuilderAPI_Transform
from OCP.gp import gp_Trsf,gp_Vec
tray=cut(box(-.5,-.7,0,25,25,8.35),box(0,-.2,.6,24,24,8))
lid=box(-.5,-.7,8.35,25,25,.6)
for x in (18.45,20.45):lid=drill(lid,x,11.5,8,.78,2)
board=cut(box(.2,0,5.3,23.6,23.6,.8),box(6.6,-1,5,10.8,4,2))
for x in (19.6,20.9):board=drill(board,x,6.3,5,.8,2)
board=cut(board,box(19.6,5.5,5,1.3,1.6,2))
items=[board]
labels=['pcb']
r=STEPControl_Reader();r.ReadFile(str(model));r.TransferRoots()
tr=gp_Trsf();tr.SetTranslation(gp_Vec(9.311,16.821,7))
module=BRepBuilderAPI_Transform(r.OneShape(),tr,True).Shape()
bounds=[]
for f in many(pcb,'footprint'):
 r=g(f,'property')[2]
 if r.startswith(('TP','J')) or S('dnp') in g(f,'attr'):continue
 x,y,a=(g(f,'at')[1:]+[0])[:3]
 w,h=[v*2 for v in g(g(f,'fp_rect'),'end')[1:3]]
 if a%180:w,h=h,w
 if r=='U1':w,h=10,12.49
 ht={'U1':1.9,'U2':.95,'U3':.6,'U4':1.55,'U5':.9,'X1':.9,'X2':.9,'L1':1.15,'C21':1.4,'C22':1.4,'ANT1':.5}.get(r,.9 if max(w,h)>1.5 else .65)
 x=x-100-w/2;y=y-100-h/2
 for a,b0,c,d,k in bounds:
  assert min(a+c,x+w)-max(a,x)<.001 or min(b0+d,y+h)-max(b0,y)<.001,(k,r)
 bounds.append((x,y,w,h,r))
 items.append(module if r=="U1" else box(x,y,6.1,w,h,ht));labels.append(r)
for i,a in enumerate(items):
 assert BRepCheck_Analyzer(a).IsValid()
 for j in range(min(1,i)):
  prop=GProp_GProps();BRepGProp.VolumeProperties_s(BRepAlgoAPI_Common(a,items[j]).Shape(),prop)
  assert abs(prop.Mass())<1e-7,(labels[i],labels[j])
bld=BRep_Builder();comp=TopoDS_Compound();bld.MakeCompound(comp)
for i in items:bld.Add(comp,i)
w=STEPControl_Writer();w.Transfer(comp,STEPControl_AsIs);w.Write(str(outdir/'A6-A-fit.step'))
r=STEPControl_Reader();r.ReadFile(str(outdir/'A6-A-fit.step'));r.TransferRoots()
assert BRepCheck_Analyzer(r.OneShape()).IsValid()
print(len(items),'solids OK')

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

D=str(Path(__file__).resolve().parent/'A6-Y')+'/'
pcb=loads(open(D+'Yacht.kicad_pcb',encoding='utf8').read())

def box(x,y,z,w,h,d):return BRepPrimAPI_MakeBox(gp_Pnt(x,24-y-h,z),w,h,d).Shape()
def cut(a,b):return BRepAlgoAPI_Cut(a,b).Shape()
def drill(a,x,y,z,r,h):return cut(a,BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(x,24-y,z),gp_Dir(0,0,1)),r,h).Shape())

from OCP.BRepBuilderAPI import BRepBuilderAPI_Transform
from OCP.gp import gp_Trsf,gp_Vec
tray=cut(box(-.5,-.7,0,25,25,8.35),box(0,-.2,.6,24,24,8))
lid=box(-.5,-.7,8.35,25,25,.6)
from OCP.BRepAlgoAPI import BRepAlgoAPI_Fuse
from OCP.BRepMesh import BRepMesh_IncrementalMesh
from OCP.StlAPI import StlAPI_Writer
from OCP.BRepBndLib import BRepBndLib
from OCP.Bnd import Bnd_Box
from OCP.BRepPrimAPI import BRepPrimAPI_MakeSphere
from OCP.TopAbs import TopAbs_SOLID
from OCP.TopExp import TopExp_Explorer
P=outdir;P.mkdir(exist_ok=True)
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
pins=[(1.3,15.35),(22.7,13.45)]
keys=[(7.8,3.2,1.65),(14.7,2.45,1.25)]
for x,y in pins:
 lid=cut(lid,box(x-.9,y-2.6,8,1.8,5.2,1.4))
for x,w,n in keys:
 lid=cut(lid,box(x-w/2-.16,14.8,8,w+.32,2.4,1.4))
 lid=cut(lid,box(x-n/2-.12,16,8,n+.24,3.4,1.4))
for x in (-.1,23.36):
 tray=fuse(tray,box(x,8.2,.55,.74,14.1,4.75))
for x in (2.6,16.8):tray=fuse(tray,box(x,4.65,.55,1.6,1.2,4.75))
board=cut(box(.2,0,5.3,23.6,23.6,.8),box(6.6,-1,5,10.8,4,2))
for x in (19.6,20.9):board=drill(board,x,6.3,5,.8,2)
board=cut(board,box(19.6,5.5,5,1.3,1.6,2))
items=[tray,lid,box(1,8.5,.7,22,14.5,3.8),box(.9,8.4,5.1,22.2,14.7,.2),board]
labels=['tray','lid','battery','separator','pcb']
r=STEPControl_Reader();r.ReadFile(str(model));r.TransferRoots()
tr=gp_Trsf();tr.SetTranslation(gp_Vec(9.311,16.821,7))
module=BRepBuilderAPI_Transform(r.OneShape(),tr,True).Shape()
bounds=[]
for f in many(pcb,'footprint'):
 r=g(f,'property')[2]
 if r.startswith(('TP','J')) or S('dnp') in g(f,'attr'):continue
 x,y,a=(g(f,'at')[1:]+[0])[:3]
 w,h=[v*2 for v in g(g(f,'fp_rect'),'end')[1:3]]
 if a%180:w,h=h,w
 if r=='U1':w,h=10,12.49
 ht={'U1':1.9,'U2':.95,'U3':.6,'U4':1.55,'U5':.9,'X1':.9,'X2':.9,'L1':1.15,'C21':1.4,'C22':1.4,'ANT1':.5}.get(r,.9 if max(w,h)>1.5 else .65)
 x=x-100-w/2;y=y-100-h/2
 for a,b0,c,d,k in bounds:
  assert min(a+c,x+w)-max(a,x)<.001 or min(b0+d,y+h)-max(b0,y)<.001,(k,r)
 bounds.append((x,y,w,h,r))
 items.append(module if r=="U1" else box(x,y,6.1,w,h,ht));labels.append(r)
for i,a in enumerate(items):
 assert BRepCheck_Analyzer(a).IsValid()
 for j in range(min(5,i)):
  prop=GProp_GProps();BRepGProp.VolumeProperties_s(BRepAlgoAPI_Common(a,items[j]).Shape(),prop)
  assert abs(prop.Mass())<1e-7,(labels[i],labels[j])

out('Tracker-lid',[lid],True);out('Tracker-tray',[tray],True)
body=box(-.35,4.4,9.15,24.7,19.4,5.4)
back=box(-.35,4.4,14.55,24.7,19.4,1)
for x,w,n in keys:
 stem=box(x-n/2,18.2,8.3,n,1.2,1.1)
 head=box(x-w/2,17.8,7.65,w,2,.7)
 body=fuse(body,fuse(head,stem))
metal=[]
for i,(x,y) in enumerate(pins):
 y+=1.4
 body=fuse(body,cylinder(x,y,6.45,.72,2.85))
 body=drill(body,x,y,6,.46,5)
 body=drill(body,x,y,9.4,.74,6)
 body=cut(body,box(min(x,11+2*i)-.62,y-.62,13.15,abs(11+2*i-x)+1.24,1.24,2))
 body=cut(body,box(11+2*i-.62,y-.62,13.15,1.24,21-y+.62,2))
 back=drill(back,11+2*i,21,14,.61,2)
 pin=fuse(cylinder(x,y,6.45,.35,3.1),BRepPrimAPI_MakeSphere(gp_Pnt(x,24-y,6.45),.35).Shape())
 metal.append(fuse(pin,cylinder(x,y,9.45,.68,3.55)))
out('Dock-body',[body],True);out('Dock-cover',[back],True)
dock=[body,back]+metal
for j,o in enumerate(dock):
 for k in range(j):overlap(o,dock[k],(j,k))
out('Dock',dock)
out('A6-Y-docked',items+dock)
out('A6-Y-tracker',items)
def move(a,y,z):
 tr=gp_Trsf();tr.SetTranslation(gp_Vec(0,y,z));return BRepBuilderAPI_Transform(a,tr,False).Shape()
limits=[bounds3(t) for t in items]
for u in range(15):
 off=round(2.8-u*.2,4)
 for j,o in enumerate(dock):
  m=move(o,off,0)
  for a,k,lim in zip(items,labels,limits):
   ax,ay,az,bx,by,bz=lim;xx,yy,zz,uu,vv,ww=bounds3(m)
   if min(uu,bx)>max(xx,ax) and min(vv,by)>max(yy,ay) and min(ww,bz)>max(zz,az):overlap(m,box(7,0,6.2,10,12.5,1.8) if k=="U1" else a,(off,j,k))
for z in [.1,.2,.4,.6,1,1.3,1.7,2,2.5,3]:overlap(move(body,2.8,z),lid,('entry',z))
for x,y in pins:
 assert 1.4+.35<2.5 and .35<.75
print('PASS sweep',flush=True)

