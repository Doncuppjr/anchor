"""A6.1 slide dock and shell. Run from this folder with cadquery-ocp installed. Writes CAD to build/ in mm."""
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
P=Path('A6-dock-build');P.mkdir(exist_ok=True)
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
