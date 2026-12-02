import {articulation,estimateShape} from './lips.js';

// Sources are scheduled against the same AudioContext clock used for face motion.
export class LivePCM {
 constructor(player){this.player=player;this.parts=[];this.tail=0;this.nodes=new Set();}
 begin(text,rate){this.writing={text,rate,blocks:[],events:[],samples:0,open:true};this.parts.push(this.writing);}
 append(encoded){
  const p=this.writing;if(!p)return;
  const raw=atob(encoded),samples=new Float32Array(raw.length>>1);
  for(let i=0;i<samples.length;i++){const n=raw.charCodeAt(i*2)|(raw.charCodeAt(i*2+1)<<8);samples[i]=(n>=32768?n-65536:n)/32768;}
  if(!samples.length)return;
  const player=this.player,ctx=player.audio;
  if(player.active?.cue){player.active.source.onended=null;player.active.source.stop();player.active.source.disconnect();player.active=null;}
  const b=ctx.createBuffer(1,samples.length,p.rate);b.copyToChannel(samples,0);
  const source=ctx.createBufferSource();source.buffer=b;source.connect(ctx.destination);
  const at=Math.max(ctx.currentTime+.025,this.tail);this.tail=at+b.duration;
  const offset=p.samples/p.rate;p.samples+=samples.length;p.blocks.push(samples);
  p.events.push({at,end:this.tail,offset,frames:estimateShape(b,p.text,offset)});
  this.nodes.add(source);source.onended=()=>{source.disconnect();this.nodes.delete(source);};source.start(at);
 }
 end(){
  const p=this.writing;if(!p)return;
  p.open=false;this.writing=null;
  if(!p.samples)return;
  const b=this.player.audio.createBuffer(1,p.samples,p.rate);let offset=0;
  for(const block of p.blocks){b.copyToChannel(block,0,offset);offset+=block.length;}
  p.frames=articulation(b,p.text);p.blocks=[];
 }
 draw(){
  const ctx=this.player.audio,t=ctx.currentTime;
  while(this.parts.length){
   const p=this.parts[0];
   if(!p.events.length||t>=p.events.at(-1).end){
    if(p.open){if(p.started)this.player.actor.voice();return !!p.started;}
    this.parts.shift();if(p.started)this.player.heard(p.text);
    if(!this.parts.length){this.player.actor.voice();this.player.actor.phrase(false);this.player.caption('');this.player.status('Listening');return false;}
    continue;
   }
   const e=p.events.find(e=>t<e.end);
   if(t<e.at){if(p.started)this.player.actor.voice();return !!p.started;}
   const elapsed=e.offset+t-e.at;
   const duration=p.open?Math.max(elapsed+.12,p.text.split(/\s+/).length*.34):p.samples/p.rate;
   if(!p.started){p.started=true;this.player.actor.phrase(true,duration,p.text);this.player.status('Danielle is speaking');}
   const frames=p.frames||e.frames,where=p.frames?elapsed:t-e.at;
   this.player.actor.voice(...frames[Math.min(frames.length-1,Math.floor(where*60))]);
   const words=p.text.split(/\s+/),first=Math.floor(Math.min(.999,elapsed/duration)*words.length/7)*7;
   this.player.caption(words.slice(first,first+7).join(' '));return true;
  }
  return false;
 }
 clear(){
  const p=this.parts[0],t=this.player.audio.currentTime;
  if(p?.started&&p.samples){const played=p.events.reduce((sum,e)=>sum+Math.max(0,Math.min(t,e.end)-e.at),0),words=p.text.split(/\s+/);
   const n=Math.floor(words.length*Math.min(1,played/(p.open?Math.max(words.length*.34,p.samples/p.rate):p.samples/p.rate)));if(n)this.player.heard(words.slice(0,n).join(' '));}
  for(const source of this.nodes){source.onended=null;try{source.stop();}catch{}source.disconnect();}
  this.nodes.clear();this.parts=[];this.writing=null;this.tail=0;
 }
}
