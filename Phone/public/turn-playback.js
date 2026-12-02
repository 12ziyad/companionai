import {LivePCM} from './live-pcm.js';
import {articulation} from './lips.js';
export class VoicePlayback {
 constructor(audio,actor,caption,status,heard){
  Object.assign(this,{audio,actor,caption,status,heard});this.queue=[];this.epoch=0;this.pcm=new LivePCM(this);
 }
 clear(){
  this.pcm.clear();this.epoch++;this.queue=[];clearTimeout(this.release);
  if(this.active){
   const {source,cue,text,started,duration}=this.active;
   if(!cue){const words=text.split(/\s+/),n=Math.floor(words.length*Math.min(1,(this.audio.currentTime-started)/duration));if(n>0)this.heard(words.slice(0,n).join(' '));}
   source.onended=null;try{source.stop();}catch{}source.disconnect();this.active=null;
  }
  this.actor.phrase(false);this.actor.voice();this.caption('');
 }
 async add(message,gen){
  const binary=Uint8Array.from(atob(message.audio),c=>c.charCodeAt(0));
  const buffer=await this.audio.decodeAudioData(binary.buffer);
  if(this.epoch!==gen)return;
  if(this.active?.cue){this.active.source.onended=null;this.active.source.stop();this.active.source.disconnect();this.active=null;}
  this.queue.push({buffer,text:message.text});this.next();
 }
 hum(buffer){if(buffer&&!this.active&&!this.queue.length)this.play({buffer,text:'Hmm',cue:true});}
 next(){
  if(this.active||!this.queue.length)return;
  this.play(this.queue.shift());
 }
 play({buffer,text,cue=false}){
  clearTimeout(this.release);
  const source=this.audio.createBufferSource();source.buffer=buffer;source.connect(this.audio.destination);
  const data={source,text,cue,duration:buffer.duration,frames:articulation(buffer,text),started:this.audio.currentTime};this.active=data;
  source.onended=()=>{if(this.active!==data)return;source.disconnect();this.active=null;
   if(!cue)this.heard(text);
   if(this.queue.length)this.next();else{this.actor.voice();this.caption('');this.release=setTimeout(()=>{if(!this.active){this.actor.phrase(false);this.status('Listening');}},90);}
  };
  this.actor.phrase(!cue,buffer.duration,text);if(!cue)this.status('Danielle is speaking');
  source.start();this.draw();
 }
 draw(){
  if(this.pcm.draw())return;
  const a=this.active;if(!a)return;
  const elapsed=Math.max(0,this.audio.currentTime-a.started);
  this.actor.voice(...a.frames[Math.min(a.frames.length-1,Math.floor(elapsed*60))]);
  if(!a.cue){const words=a.text.split(/\s+/),i=Math.floor(Math.min(.999,elapsed/a.duration)*words.length/7)*7;this.caption(words.slice(i,i+7).join(' '));}
 }
}
