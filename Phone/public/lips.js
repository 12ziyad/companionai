// Follow the recording's energy and sibilance while aligning the spoken text to it.
let lexicon={};
fetch('/pronunciation.json').then(r=>r.json()).then(words=>{lexicon=words;}).catch(()=>{});
const phones={
 closed:[0,0,0,1,0], teeth:[.12,0,.28,0,1], hiss:[.12,.04,.78,0,.3],
 open:[.92,.06,.30,0,0],mid:[.52,.10,.35,0,0],wide:[.32,0,.95,0,0],
 round:[.44,.95,0,0,0], tip:[.23,.05,.32,0,.25],rest:[0,0,0,0,0]
};
function shape(p){
 if(/^(M|B|P)$/.test(p))return 'closed';
 if(/^(F|V)$/.test(p))return 'teeth';
 if(/^(S|Z|SH|ZH|CH|JH)$/.test(p))return 'hiss';
 if(/^(W|UW|UH|OW|OY|AO|R|ER)$/.test(p))return 'round';
 if(/^(IY|IH|EY|Y)$/.test(p))return 'wide';
 if(/^(AA|AE|AW|AY)$/.test(p))return 'open';
 if(/^(AH|EH)$/.test(p))return 'mid';
 return 'tip';
}
const rough={a:'AE',e:'EH',i:'IH',o:'OW',u:'UW',c:'K',x:'S',q:'K',j:'JH'};
export function articulation(buffer,text){
 const samples=buffer.getChannelData(0),count=Math.max(1,Math.ceil(buffer.duration*60));
 const energies=[],progress=[],edges=[];let sum=0,peak=.02;
 for(let f=0;f<count;f++){
  const lo=Math.floor(f*buffer.sampleRate/60),hi=Math.min(samples.length,Math.floor((f+1)*buffer.sampleRate/60));
  let power=0,flux=0;
  for(let i=lo;i<hi;i++){power+=samples[i]*samples[i];if(i>lo)flux+=Math.abs(samples[i]-samples[i-1]);}
  const rms=Math.sqrt(power/Math.max(1,hi-lo));peak=Math.max(peak,rms);energies.push(rms);edges.push(flux/Math.max(.0001,(hi-lo)*rms));
  sum+=Math.min(1,Math.sqrt(rms)*4);progress.push(sum);
 }
 const units=[];let length=0;
 for(const word of text.toLowerCase().match(/[a-z']+|\d+/g)||[]){
  const sequence=lexicon[word]?.split(' ')||[...word].map(c=>rough[c]||c.toUpperCase());
  for(const p of sequence){const name=shape(p);length+=['round','wide','mid','open'].includes(name)?1.65:.88;units.push({name,end:length});}
 }
 let pos=0;
 return energies.map((v,i)=>{
  if(!units.length||v<.0025)return phones.rest;
  const at=progress[i]/Math.max(.001,sum)*length;
  while(pos+1<units.length&&at>units[pos].end)pos++;
  let name=units[pos].name;
  if(edges[i]>.52&&name!=='closed')name='hiss';
  const gain=Math.min(1,Math.sqrt(v/peak)*1.65),start=pos?units[pos-1].end:0,prev=phones[units[Math.max(0,pos-1)].name];
  const mix=Math.min(1,(at-start)/.36),arr=phones[name];
  return arr.map((x,k)=>(prev[k]+(x-prev[k])*mix)*(k===3?1:gain));
 });
}

// During the first packets the total utterance duration is still unknown.
export function estimateShape(buffer,text,offset){
 const duration=buffer.duration,words=text.split(/\s+/);
 const start=Math.floor(offset/.34),end=Math.max(start+1,Math.ceil((offset+duration)/.34));
 return articulation(buffer,words.slice(Math.min(start,words.length-1),end).join(' '));
}
