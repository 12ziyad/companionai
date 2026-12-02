class Microphone extends AudioWorkletProcessor {
 constructor(){super();this.samples=new Int16Array(1280);this.used=0;this.phase=0;this.sum=0;this.count=0;}
 process(inputs){
  const input=inputs[0]?.[0];if(!input)return true;
  for(const v of input){
   this.sum+=v;this.count++;this.phase+=16000;
   if(this.phase>=sampleRate){this.phase-=sampleRate;this.samples[this.used++]=Math.round(Math.max(-1,Math.min(1,this.sum/this.count))*32767);this.sum=0;this.count=0;}
   if(this.used===this.samples.length){this.port.postMessage(this.samples.buffer,[this.samples.buffer]);this.samples=new Int16Array(1280);this.used=0;}
  }
  return true;
 }
}
registerProcessor('danielle-microphone',Microphone);
