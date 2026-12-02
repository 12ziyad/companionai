from pathlib import Path
import os
root=Path(__file__).resolve().parents[1]
src=(Path(os.environ['LOCALAPPDATA'])/'Temp/companion-staging/VirtualPhoneDanielle/web/revised.js').read_text()
s=src[src.index('let high=true;'):src.index('const cameraModes=')]
s=s.replace('renderer.setPixelRatio(1)','renderer.setPixelRatio(Math.min(devicePixelRatio,1.8))').replace('const groups={};','const groups={}; const character=new T.Group();scene.add(character);')
s=s.replace("for(const [name,bytes] of [['body',body],['face',face]]){","for(const name of ['body','face']){").replace('frames:new Float32Array(bytes)','').replace('scene.add(m);','character.add(m);')
s=s.replace('mats.hair.alphaToCoverage=true;mats.hair.alphaTest=.16', 'mats.hair.transparent=true;mats.hair.alphaToCoverage=false;mats.hair.alphaTest=.055;mats.hair.depthWrite=false').replace('mats.brows.alphaToCoverage=true;mats.brows.alphaTest=.10', 'mats.brows.transparent=true;mats.brows.alphaToCoverage=false;mats.brows.alphaTest=.075;mats.brows.depthWrite=false')
s=s.replace('const dv=new DataView(salon)','function roomModel(bytes){const group=new T.Group();const dv=new DataView(bytes)').replace('new Uint8Array(salon,20,len)','new Uint8Array(bytes,20,len)').replace('new typ(salon,bo+','new typ(bytes,bo+').replace('scene.add(item)}','group.add(item)}return group;}\nscene.add(roomModel(salon));const chair=roomModel(chairBytes);scene.add(chair);')
s=s.replace("m.frustumCulled=false;", "m.name=p.label;if(p.label==='brows'){const delta=new Float32Array(verts.length);for(let i=1;i<delta.length;i+=3)delta[i]=.0045;b.morphAttributes.position=[new T.BufferAttribute(delta,3)];b.morphTargetsRelative=true;m.updateMorphTargets();}m.frustumCulled=false;")
s=s.replace('item.receiveShadow=true;group.add(item)','item.receiveShadow=true;finishSurface(item,m.name);group.add(item)').replace('scene.add(chair);','scene.add(chair);furnish(scene,renderer,key,hemi,fill);')
(root/'public/scene.js').write_text("""import * as T from './three.module.min.js';
import {finishSurface,furnish} from './interior.js';
const get=async (path,kind)=>{const r=await fetch(path);if(!r.ok)throw Error(path);return r[kind]()};
const [parts,rig,geo,salon,chairBytes,library,motionBytes]=await Promise.all([get('neck-meshes.json','json'),get('rig.json','json'),get('neck-geo.bin','arrayBuffer'),get('DanielleSalon.glb','arrayBuffer'),get('InterviewChair.glb','arrayBuffer'),get('clips.json','json'),get('motion.bin','arrayBuffer')]);
"""+s+"\n"+(root/'tools/performance.js').read_text())

