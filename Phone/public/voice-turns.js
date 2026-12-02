// The worklet emits 80 ms blocks of 16 kHz mono PCM. Retain a little audio before speech.
export function turnDetector(onStart,onEnd){
 let lead=[],frames=[],speaking=false,speech=0,quiet=0;
 return buffer=>{
  const pcm=new Int16Array(buffer);
  let power=0;for(const sample of pcm)power+=sample*sample;
  const voiced=Math.sqrt(power/pcm.length)>235;
  if(!speaking){
   lead.push(pcm);if(lead.length>5)lead.shift();
   speech=voiced?speech+1:0;
   if(speech<2)return;
   speaking=true;frames=lead;lead=[];quiet=0;onStart();return;
  }
  frames.push(pcm);quiet=voiced?0:quiet+1;
  if(quiet<9&&frames.length<360)return;
  const samples=frames.reduce((n,f)=>n+f.length,0);
  const wav=new ArrayBuffer(44+samples*2),v=new DataView(wav);
  function tag(offset,str){for(let i=0;i<str.length;i++)v.setUint8(offset+i,str.charCodeAt(i));}
  tag(0,'RIFF');v.setUint32(4,wav.byteLength-8,true);tag(8,'WAVE');tag(12,'fmt ');
  v.setUint32(16,16,true);v.setUint16(20,1,true);v.setUint16(22,1,true);
  v.setUint32(24,16000,true);v.setUint32(28,32000,true);v.setUint16(32,2,true);v.setUint16(34,16,true);
  tag(36,'data');v.setUint32(40,samples*2,true);
  const out=new Int16Array(wav,44);let offset=0;
  for(const f of frames){out.set(f,offset);offset+=f.length;}
  frames=[];speaking=false;speech=0;quiet=0;onEnd(wav);
 };
}
