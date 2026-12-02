import * as T from './three.module.min.js';
import {finishSurface,furnish} from './interior.js';
const get=async (path,kind)=>{const r=await fetch(path);if(!r.ok)throw Error(path);return r[kind]()};
const [parts,rig,geo,salon,chairBytes,library,motionBytes]=await Promise.all([get('neck-meshes.json','json'),get('rig.json','json'),get('neck-geo.bin','arrayBuffer'),get('DanielleSalon.glb','arrayBuffer'),get('InterviewChair.glb','arrayBuffer'),get('clips.json','json'),get('motion.bin','arrayBuffer')]);
let high=true;const renderer=new T.WebGLRenderer({antialias:true,alpha:false,powerPreference:'high-performance'});renderer.shadowMap.enabled=true;renderer.shadowMap.type=T.PCFSoftShadowMap;renderer.setSize(innerWidth,innerHeight);renderer.setPixelRatio(Math.min(devicePixelRatio,1.8));renderer.toneMapping=T.ACESFilmicToneMapping;renderer.toneMappingExposure=1.13;document.body.prepend(renderer.domElement);
const scene=new T.Scene();scene.background=new T.Color(0xc0b7a7);
const camera=new T.PerspectiveCamera(37,innerWidth/innerHeight,.05,16);camera.position.set(.06,1.53,2.68);camera.lookAt(-.055,1.19,0);
const hemi=new T.HemisphereLight(0xfff6ec,0xa8b0c1,.96);scene.add(hemi);
const key=new T.DirectionalLight(0xfff4e5,1.65);key.position.set(-2.8,3.3,3.9);scene.add(key);key.castShadow=true;key.shadow.mapSize.set(1024,1024);Object.assign(key.shadow.camera,{left:-2,right:2,top:3,bottom:-2,near:.1,far:9});key.shadow.normalBias=.012;key.shadow.bias=-.0003;
const fill=new T.DirectionalLight(0xdef0ff,1.0);fill.position.set(2.2,2,-.5);scene.add(fill);
const photo=new T.Scene();photo.background=new T.Color(.18,.17,.16);
function panel(x,y,z,width,height,color,power){const mesh=new T.Mesh(new T.PlaneGeometry(width,height),new T.MeshBasicMaterial({color:new T.Color(color).multiplyScalar(power),side:T.DoubleSide}));mesh.position.set(x,y,z);mesh.lookAt(0,1.5,0);photo.add(mesh);}
panel(-2,2.8,2.1,2.1,3.4,0xffefe3,3.4);panel(2.8,1.7,1.6,1.7,2.9,0xc9dcff,1.6);panel(.7,3.9,-1.4,2.5,1.6,0xffe3c4,3.3);
const baker=new T.PMREMGenerator(renderer);scene.environment=baker.fromScene(photo,.06,.1,14).texture;baker.dispose();scene.environmentIntensity=.58;
const tex=new T.TextureLoader();const maps={};await Promise.all(['skin-color.jpg','strands.png','arches.png','eyes-detail.png','skin-normal.jpg','skin-rough.jpg'].map(async fn=>{const m=await tex.loadAsync(fn);m.colorSpace=fn.includes('normal')||fn.includes('rough')?T.NoColorSpace:T.SRGBColorSpace;m.anisotropy=Math.min(8,renderer.capabilities.getMaxAnisotropy());maps[fn]=m}));
const mats={};for(const [name,color,map] of [['face',0xffffff,'skin-color.jpg'],['eyeL',0xffffff,'eyes-detail.png'],['eyeR',0xffffff,'eyes-detail.png'],['teeth',0xcfb5a5],['DanielleSkin',0xd9a891],['Denim',0x4c709f],['WardrobeShirt',0x202b50],['Trainers',0x20242a],['brows',0xffffff,'arches.png'],['hair',0xffffff,'strands.png']]){
  mats[name]=new T.MeshStandardMaterial({color,map:maps[map]||null,roughness:.86,side:T.DoubleSide,alphaTest:['brows','hair'].includes(name)?.18:0});
}
mats.face.normalMap=maps['skin-normal.jpg'];mats.face.normalScale.set(.52,-.52);mats.face.roughnessMap=maps['skin-rough.jpg'];mats.face.roughness=.9;
mats.hair.roughness=.60;mats.hair.transparent=true;mats.hair.alphaToCoverage=false;mats.hair.alphaTest=.055;mats.hair.depthWrite=false;mats.brows.transparent=true;mats.brows.alphaToCoverage=false;mats.brows.alphaTest=.075;mats.brows.depthWrite=false;
mats.eyeL.roughness=.22;mats.eyeR.roughness=.22;
mats.cap=new T.MeshStandardMaterial({color:0x221915,roughness:.95,side:T.DoubleSide});const groups={}; const character=new T.Group();scene.add(character);
for(const name of ['body','face']){
  const n=rig[name].length,sk=new T.Skeleton(Array.from({length:n},()=>new T.Bone()));sk.computeBoneTexture();sk.update=()=>{};
  groups[name]={n,sk,};
}
for(const p of parts){
  const b=new T.BufferGeometry(),read=(key,kind)=>new kind(geo,...p[key]);const j=read('j',Uint16Array).slice(),lut=p.bones.map(n=>rig[p.group].indexOf(n));for(let i=0;i<j.length;i++)j[i]=lut[j[i]];
  for(const [att,data,dim] of [['position',read('v',Float32Array),3],['normal',read('n',Float32Array),3],['uv',read('uv',Float32Array),2],['skinWeight',read('w',Float32Array),4],['skinIndex',j,4]])b.setAttribute(att,new T.BufferAttribute(data,dim));
  const verts=b.attributes.position.array;let triangles=read('i',Uint32Array);
  if(p.label==='cap'){
  for(let k=0;k<verts.length;k+=3){verts[k]*=.93;verts[k+1]=1.48+.95*(verts[k+1]-1.48);verts[k+2]*=.93}
  const ids=[];for(let k=0;k<triangles.length;k+=3){if([triangles[k],triangles[k+1],triangles[k+2]].every(v=>verts[3*v+1]>1.518))ids.push(...triangles.subarray(k,k+3))}triangles=new Uint32Array(ids);
  }if(p.label==='face'){
    // Tuck the face mesh's original chest flange inside the shirt. The
    // actual neck surface above the collar retains its captured dimensions.
    for(let k=0;k<verts.length;k+=3){const y=verts[k+1];if(y>=1.343)continue;const f=T.MathUtils.smoothstep(1.343-y,0,.065);const bx=verts[k],bz=verts[k+2]+.012;
      const e=Math.sqrt((bx/.063)**2+(bz/.064)**2);if(e>1){const gain=1-f*(1-1/e);verts[k]=bx*gain;verts[k+2]=bz*gain-.012;}
    }

  }
  if(p.label==='Denim'||p.label==='WardrobeShirt'){
    for(let k=0;k<verts.length;k+=3){let y=verts[k+1];const t=p.label==='Denim'?Math.max(0,Math.min(1,(y-.97)/.065)):Math.max(0,Math.min(1,(1.13-y)/.075));const scale=p.label==='Denim'?1-.145*t:1+.042*t;verts[k]*=scale;verts[k+2]*=scale;}
  }
  b.setIndex(new T.BufferAttribute(triangles,1));const m=new T.SkinnedMesh(b,mats[p.label]);m.bind(groups[p.group].sk,new T.Matrix4());m.bindMode=T.DetachedBindMode;m.name=p.label;if(p.label==='brows'){const delta=new Float32Array(verts.length);for(let i=1;i<delta.length;i+=3)delta[i]=.0045;b.morphAttributes.position=[new T.BufferAttribute(delta,3)];b.morphTargetsRelative=true;m.updateMorphTargets();}m.frustumCulled=false;m.castShadow=p.label!=='hair'&&p.label!=='brows';m.receiveShadow=true;character.add(m);
}
function roomModel(bytes){const group=new T.Group();const dv=new DataView(bytes),len=dv.getUint32(12,true),gltf=JSON.parse(new TextDecoder().decode(new Uint8Array(bytes,20,len))),bo=28+len;
function accessor(ix){const a=gltf.accessors[ix],v=gltf.bufferViews[a.bufferView],typ=({5123:Uint16Array,5125:Uint32Array,5126:Float32Array})[a.componentType],size=a.type==='VEC3'?3:1;return new T.BufferAttribute(new typ(bytes,bo+(v.byteOffset||0)+(a.byteOffset||0),a.count*size),size)}
for(const p of gltf.meshes[0].primitives){const b=new T.BufferGeometry();b.setAttribute('position',accessor(p.attributes.POSITION));b.setAttribute('normal',accessor(p.attributes.NORMAL));b.setIndex(accessor(p.indices));const m=gltf.materials[p.material],color=new T.Color().fromArray(m.pbrMetallicRoughness.baseColorFactor);const tint={Plaster:0xc6b8aa,Rug:0xaba096,Olive:0x84a398,Oak:0xb99b77,OakShade:0xa48a6c};if(tint[m.name])color.setHex(tint[m.name]);const item=new T.Mesh(b,new T.MeshStandardMaterial({color,roughness:.95,side:T.DoubleSide}));item.receiveShadow=true;finishSurface(item,m.name);group.add(item)}return group;}
scene.add(roomModel(salon));const chair=roomModel(chairBytes);scene.add(chair);furnish(scene,renderer,key,hemi,fill);
const c=document.createElement('canvas');c.width=c.height=128;const x=c.getContext('2d');let gr=x.createRadialGradient(64,64,0,64,64,64);gr.addColorStop(0,'rgba(34,25,23,.37)');gr.addColorStop(1,'rgba(34,25,23,0)');x.fillStyle=gr;x.fillRect(0,0,128,128);const shadow=new T.Mesh(new T.PlaneGeometry(.75,.40),new T.MeshBasicMaterial({map:new T.CanvasTexture(c),transparent:true,depthWrite:false}));shadow.rotation.x=-Math.PI/2;shadow.position.y=.018;scene.add(shadow);

const motion=new Float32Array(motionBytes);
const boneCount=rig.body.length;
const stride=(boneCount+4)*16;
const current=new Float32Array(stride),previous=new Float32Array(stride);
let clip='listen', began=performance.now()/1000, blendAt=-100, posture='standing',requested='standing';
let talk=false, started=false,walkPending=false,walkAt=0, spokenUntil=0;
let dial={jaw:0,round:0,wide:0,seal:0,teeth:0};
let playRate=1,startOffset=0,manual=false,turns=0,nextBlink=0,blinkAt=-5,brow=0,accentAt=0,utterance='';
let standingIndex=0, speakingIndex=0;
const idle=['shiftRight','folded','listen','folded','nod','shiftLeft','folded','consider','listen','weight','nod','folded','breath'];
const speech=['talk','folded','reply','talk','folded'];
const lowerBody=rig.body.map(name=>/^(pelvis|thigh|calf|foot|ankle|ball)/.test(name));
const time=()=>performance.now()/1000;
const duration=name=>(library.clips[name][1]-1)/library.fps;
function select(name,now,seconds=0){
 previous.set(current);clip=name;began=now;blendAt=now;startOffset=0;playRate=1;
 if(talk&&seconds>0&&!['walk','sitDown','standUp'].includes(name)){
  startOffset=Math.min(duration(name)*.32,Math.max(0,duration(name)-seconds)*.65);
  playRate=Math.max(.9,Math.min(1.22,(duration(name)-startOffset)/seconds));
 }
}
function gesture(text){
 if(/\b(sorry|disappoint|letdown|rough day)\b/i.test(text))return 'disappointed';
 if(/\b(relief|glad it|what a relief)\b/i.test(text))return 'relief';
 if(/\b(over there|look at|right here|this one)\b/i.test(text))return 'indicate';
 if(/\b(well done|nice work|proud of|great job)\b/i.test(text))return 'approval';
 if(/\b(absolutely|confident|my take|my opinion)\b/i.test(text))return 'confident';
 if(/^(yes|yeah|right|exactly|agreed)\b/i.test(text))return 'nod';
 return null;
}
function phrase(on,seconds=0,text=''){
 if(on){utterance=text;accentAt=time();}
 if(talk===on){
  const cue=on&&gesture(text);
  if(cue&&posture==='standing'&&time()-began>1.3&&cue!==clip)select(cue,time(),seconds);
  return;
 }
 talk=on;
 if(['standing','sitting'].includes(posture)){
  const speaking=gesture(text)||speech[speakingIndex%speech.length];
  if(on)speakingIndex++;
  select(posture==='sitting'?(on?'seatedTalk':'seated'):(on?speaking:idle[standingIndex++%idle.length]),time(),seconds);
 }
}
function action(text){
 const phrase=text.toLowerCase();
 turns++;
 const direct=!/\b(don't|do not|no need to|used to|i was|i went|i usually|i always|i will|yesterday i)\b/.test(phrase);

 if(direct&&/\b(?:sit(?: down| with me)?|take a seat|have a seat)\b/.test(phrase)){requested='sitting';walkPending=false;manual=true;}
 else if(direct&&/\b(?:stand(?: up| again)?|get up)\b/.test(phrase)){requested='standing';walkPending=false;manual=true;}
 else if(direct&&/\b(?:walk|take a few steps|go for a stroll)\b/.test(phrase)){requested='standing';walkPending=true;manual=true;}
 else if(!manual&&turns%12===4&&posture==='standing'){walkPending=true;}
 else if(!manual&&turns%12===7){requested='sitting';}
 else if(!manual&&turns%12===0){requested='standing';}
}
function advance(now){
 const age=now-began,done=startOffset+age*playRate>=duration(clip);
 if(posture==='walking'){
  const phase=Math.min(1,(now-walkAt)/6.4);
  // Walk a short circuit and return in front of the chair.

  if(phase<1)return;
  posture='standing';select(talk?'talk':'listen',now);
 }
 if(posture==='sittingDown'||posture==='gettingUp'){
  if(!done)return;
  posture=posture==='sittingDown'?'sitting':'standing';select(posture==='sitting'?(talk?'seatedTalk':'seated'):(talk?'talk':'listen'),now);return;
 }
 if(posture==='standing'&&requested==='sitting'){posture='sittingDown';select('sitDown',now);return;}
 if(posture==='sitting'&&requested==='standing'){posture='gettingUp';select('standUp',now);return;}
 if(walkPending&&posture==='standing'){walkPending=false;posture='walking';walkAt=now;select('walk',now);return;}
 if(done){
  if(posture==='sitting')select(talk?'seatedTalk':'seated',now);
  else select(talk?speech[speakingIndex++%speech.length]:idle[standingIndex++%idle.length],now);
 }
}
const faceBones=rig.face.map((n,j)=>{
 const f=library.faceWeights[j],a=Math.min(2,Math.floor(f));
 return {a:(boneCount+a)*16,w:f-a,lower:/LipLower|TeethLower|LowerLip/.test(n),chin:/Chin|Jaw|Tongue/.test(n),upper:n.includes('LipUpper'),corner:n.includes('LipCorner'),brow:n.includes('Forehead'),lid:n.includes('EyelidUpper'),lowLid:n.includes('EyelidLower'),lip:n.includes('Lip'),sign:n.includes('_L_')?1:n.includes('_R_')?-1:0};
});
function frame(now){
 advance(now);
 const [start,count]=library.clips[clip];
 const sec=clip==='walk'?(now-began)%duration('walk'):startOffset+(now-began)*playRate;
 const pos=Math.min(count-1,Math.max(0,sec*library.fps)),idx=Math.floor(pos),w=pos-idx;
 const aa=(start+idx)*stride,bb=(start+Math.min(count-1,idx+1))*stride;
 const upperBlend=T.MathUtils.smoothstep(now-blendAt,0,talk?.30:.48);
 const stanceBlend=T.MathUtils.smoothstep(now-blendAt,0,.68);
 const angle=clip==='walk'?2*Math.PI*Math.min(1,(now-walkAt)/6.4):0;
 const cs=Math.cos(angle),sn=Math.sin(angle);
 const tx=.18+.43*(1-cs)-.43*sn,tz=.43+.43*sn-.43*cs;
 for(let j=0;j<stride;j+=4){
  const mix=lowerBody[j>>4]?stanceBlend:upperBlend;
  let x=motion[aa+j]+(motion[bb+j]-motion[aa+j])*w;
  const y=motion[aa+j+1]+(motion[bb+j+1]-motion[aa+j+1])*w;
  let z=motion[aa+j+2]+(motion[bb+j+2]-motion[aa+j+2])*w;
  if(clip==='walk'){
   const origin=j%16===12,r=x*cs+z*sn+(origin?tx:0);
   z=z*cs-x*sn+(origin?tz:0);x=r;
  }
  current[j]=previous[j]+(x-previous[j])*mix;
  current[j+1]=previous[j+1]+(y-previous[j+1])*mix;
  current[j+2]=previous[j+2]+(z-previous[j+2])*mix;
  current[j+3]=j%16===12?1:0;
 }
 groups.body.sk.boneMatrices.set(current.subarray(0,boneCount*16));
 const dest=groups.face.sk.boneMatrices;
 if(now>=nextBlink){blinkAt=now;nextBlink=now+2.3+Math.random()*2.7;}
 const blink=Math.max(0,1-Math.abs((now-blinkAt-.085)/.085));
 const {jaw,round,wide,seal,teeth}=dial;
 const emphasis=talk?Math.exp(-Math.max(0,now-accentAt-.16)*2)*(utterance.includes('?')?1:.66):.13*(1+Math.sin(now*1.08));
 brow+=((emphasis-brow)*.22);
 const brows=character.getObjectByName('brows');if(brows)brows.morphTargetInfluences[0]=brow;
 faceBones.forEach((b,j)=>{
  const k=j*16;
  for(let i=0;i<16;i++)dest[k+i]=current[b.a+i]+(current[b.a+16+i]-current[b.a+i])*b.w;
  let dy=0,dx=0,dz=b.lip?round*.008:0;
  if(b.corner){dx=b.sign*(wide*.006-round*.005);dy=.0015*wide-.002*jaw;}
  else if(b.lower){dy=-.015*jaw+.004*seal+.003*teeth;dz-=teeth*.003;}
  else if(b.upper){dy=.003*jaw-.002*seal+.002*teeth;}
  else if(b.chin)dy=-.009*jaw;
  else if(b.lid)dy=-.009*blink;
  else if(b.lowLid)dy=.002*blink;
  else if(b.brow)dy=.003*brow;
  for(let i=0;i<3;i++)dest[k+12+i]+=dest[k+i]*dx+dest[k+4+i]*dy+dest[k+8+i]*dz;
 });
 groups.body.sk.boneTexture.needsUpdate=true;groups.face.sk.boneTexture.needsUpdate=true;
 renderer.render(scene,camera);
}
function size(){
 const w=innerWidth,h=innerHeight;renderer.setSize(w,h,false);
 camera.aspect=w/h;camera.fov=37;
 const distance=Math.max(3.5,1.88/camera.aspect);
 camera.position.set(.055,1.30,distance+.45);camera.lookAt(.055,.89,.12);camera.updateProjectionMatrix();
}
size();window.addEventListener('resize',size);
export const actor={phrase,action,voice(jaw=0,round=0,wide=0,seal=0,teeth=0){dial={jaw,round,wide,seal,teeth};},greet(){if(!started){started=true;select('hello',time());}},get state(){return {clip,posture,...dial,brow}}};
renderer.setAnimationLoop(()=>frame(time()));

