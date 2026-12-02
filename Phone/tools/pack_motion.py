"""Pack skinning matrices and measured face anchors; no prerecorded facial animation is shipped."""
import json,os
from pathlib import Path
import numpy as np
from scipy.spatial.transform import Rotation
app=Path(__file__).resolve().parents[1];out=app/'public'
scratch=Path(os.environ['TEMP'])/'danielle-phone-live'
phone=Path(os.environ['LOCALAPPDATA'])/'Temp/companion-staging/VirtualPhoneDanielle'
rig=json.loads((out/'rig.json').read_text());ref=json.loads((scratch/'bind.json').read_text())
face=json.loads((phone/'facialmotion.json').read_text());anchor=['spine_05','neck_01','neck_02','head']
names=ref['names'];ai=[names.index(n) for n in anchor];bi=[names.index(n) for n in rig['body']]
def mat(row):
 r=np.repeat(np.eye(4)[None],len(row),axis=0);r[:,:3,3]=[v[0] for v in row]
 r[:,:3,:3]=Rotation.from_quat([v[1] for v in row]).as_matrix()*np.array([v[2] for v in row])[:,None,:];return r
rest=mat(ref['bind']);inv=np.linalg.inv(rest)
fr=mat(face['bind']);inds=[face['names'].index(n) for n in anchor];faceRef=fr[inds,:3,3]
weights=[]
for n in rig['face']:
 z=fr[face['names'].index(n) if n in face['names'] else inds[-1],2,3];f=float(np.interp(z,faceRef[:,2],range(4)))
 if n in anchor:f=anchor.index(n)
 elif n.startswith('FACIAL_') and not any(k in n for k in ['Neck','Clavicle','Shoulder','Chest','Trapezius','Sternum','Pec']):f=3
 elif n.startswith(('clavicle','spine_')):f=0
 weights.append(f)
C=np.array([[.01,0,0,0],[0,0,.01,0],[0,.01,0,0],[0,0,0,1]]);ci=np.linalg.inv(C)
clips={};pack=[]
seatOrigin=np.array([237.14,31.45,0.])
# Translate each standing capture once so the stance starts on the same floor mark.
feet=[names.index('foot_l'),names.index('foot_r')]
neutral=mat(json.loads((scratch/'sitDown.json').read_text())[0])
standing_mark=neutral[feet,:2,3].mean(axis=0)-seatOrigin[:2]
extra=['shiftLeft','shiftRight','indicate','relief','disappointed','confident','approval','consider']
stationary=set(extra)|{'listen','weight','folded','nod','talk','reply','hello','breath'}
for name in ['listen','weight','folded','nod','talk','reply','hello','breath','sitDown','seated','seatedTalk','standUp','walk']+extra:
 rows=json.loads((scratch/(name+'.json')).read_text());chunk=[]
 origin=seatOrigin.copy()
 if name in stationary:
  origin[:2]=mat(rows[0])[feet,:2,3].mean(axis=0)-standing_mark
 for row in rows:
  m=mat(row);delta=m@inv;rot=Rotation.from_matrix(delta[ai,:3,:3]).as_rotvec()
  rr=Rotation.from_rotvec(rot*np.array([1,.73,.53,.45])[:,None]).as_matrix();target=m[ai,:3,3].copy()
  for j in [2,3]:target[j]=target[j-1]+rr[j-1]@(faceRef[j]-faceRef[j-1])
  anchors=np.tile(np.eye(4),(4,1,1));anchors[:,:3,:3]=rr;anchors[:,:3,3]=target-np.einsum('bij,bj->bi',rr,faceRef)
  skin=np.concatenate((delta[bi],anchors))
  if name=='walk':
   origin[:2]=m[names.index('pelvis'),:2,3];origin[1]-=43
  skin[:,:3,3]-=origin
  chunk.append((C@skin@ci).swapaxes(-1,-2).astype('<f4'))
 clips[name]=[len(pack),len(chunk)];pack+=chunk
np.stack(pack).tofile(out/'motion.bin')
(out/'clips.json').write_text(json.dumps(dict(fps=15,clips=clips,faceWeights=weights)))

