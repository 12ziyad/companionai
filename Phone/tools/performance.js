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

