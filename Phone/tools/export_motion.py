"""Run with the Unreal Python commandlet. Export intact Quinn motion for the mobile mesh."""
from pathlib import Path
import json, os, csv, unreal as u
d=Path(__file__).resolve().parents[1]
scratch=Path(os.environ['TEMP'])/'danielle-phone-live'; scratch.mkdir(exist_ok=True)
rig=json.loads((d/'public/rig.json').read_text())
mesh=u.load_asset('/Game/CompanionAI/DanielleBodyTest/SK_DanielleCrew')
opts=u.AnimPoseEvaluationOptions(); opts.optional_skeletal_mesh=mesh
body=u.load_asset('/Game/Developers/ziyad/LanternScreening/WardrobeBody')
anchors=['spine_05','neck_01','neck_02','head']
names=list(dict.fromkeys(rig['body']+anchors+['pelvis']))
source=[('listen',body,15.4,4),('weight',body,39.1,2.8),('folded',body,51,3.4),('nod',body,21.6,2.5),('talk',body,11.5,2.5),('hello',body,2.9,2.3),('reply',body,76.95,3.1),('breath',body,56.2,1.75),('sitDown',body,81.25,5.85),('seated',body,96,4.5),('seatedTalk',body,101.92,7.8),('standUp',body,131.55,6)]
source += [(name,body,offset,seconds) for name,offset,seconds in [
 ('shiftLeft',15.6,2.8),('shiftRight',166.2,1.9),('indicate',26.65,2.7),
 ('relief',43.0,2.1),('disappointed',58.55,3.0),('confident',148.05,2.4),
 ('approval',159.3,2.1),('consider',8.0,2.0)]]
walk=u.load_asset('/Game/Developers/ziyad/W08ElbowPreview/W08')
source.append(('walk',walk,0,min(2.4,walk.get_play_length()-.04)))
def data(tr):return [list(tr.translation.to_tuple()),list(tr.rotation.to_tuple()),list(tr.scale3d.to_tuple())]
space=u.AnimPoseSpaces.WORLD
def sample(a,t):return u.AnimPoseExtensions.get_anim_pose_at_time(a,t,opts)
p=sample(body,95)
(scratch/'bind.json').write_text(json.dumps({'names':names,'bind':[data(p.get_ref_bone_pose(n,space)) for n in names]}))
for label,a,offset,seconds in source:
 frames=[]
 for i in range(round(seconds*15)+1):
  p=sample(a,min(a.get_play_length()-.0001,offset+i/15))
  frames.append([data(p.get_bone_pose(n,space)) for n in names])
 (scratch/(label+'.json')).write_text(json.dumps(frames,separators=(',',':')))

