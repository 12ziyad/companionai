import {chatPanel} from './chat-panel.js';
import {restoreChat,storeChat,newChat,deleteChatCopies} from './chat-library.js';
import {turnDetector} from './voice-turns.js';
import {VoicePlayback} from './turn-playback.js';
const el=id=>document.getElementById(id),button=el('call'),end=el('end'),bubble=el('words'),remember=el('remember');
const sayStatus=text=>{
 if(session?.muted && (text==='Listening'||text==='Listening to you'))text='Microphone muted';
 if(text==='Listening'&&!session?.mic)text='Ready to chat';
 chat.status(text);el('state').textContent=text;document.body.classList.toggle('speaking',text==='Danielle is speaking');
 if(session?.mic)el('callLabel').textContent=text==='Danielle is speaking'||session.pending?'Interrupt':session.muted?'Unmute':'Listening';
};
let actor,session=null,device='',roomKey=location.hash.slice(1),history=[],cueBuffer=null,lastCue=-Infinity,editing=false;
try{
 if(roomKey)sessionStorage.setItem('roomInvite',roomKey);else roomKey=sessionStorage.getItem('roomInvite')||'';
 device=localStorage.getItem('danielleDevice')||crypto.randomUUID();localStorage.setItem('danielleDevice',device);
 remember.checked=localStorage.getItem('danielleMemory')!=='off';
 history=restoreChat(remember.checked);
}catch{device=crypto.randomUUID();}
const chat=chatPanel(()=>history,()=>!remember.checked);
let follow=null;
try{follow=JSON.parse(localStorage.getItem('danielleFollow')||'null');}catch{}
function showFollow(){el('followTopic').value=follow?.topic||'';el('followDate').value=follow?.date||'';el('followState').textContent=follow?'Planned for '+follow.date:'';}
function storeFollow(){try{if(follow)localStorage.setItem('danielleFollow',JSON.stringify(follow));else localStorage.removeItem('danielleFollow');}catch{}showFollow();}
el('saveFollow').onclick=()=>{const topic=el('followTopic').value.trim(),date=el('followDate').value;if(!topic||!date){el('followState').textContent='Choose a topic and a date.';return;}follow={topic,date};storeFollow();};
el('cancelFollow').onclick=()=>{follow=null;storeFollow();};
showFollow();
const inviteHeaders=()=>({...roomKey?{Authorization:'Bearer '+roomKey}:{},'X-Danielle-Device':device});
function saveHistory(){
 if(!storeChat(history,remember.checked))el('chatNotice').textContent='This browser could not save your latest messages.';
 chat.changed();
}
function caption(text){bubble.textContent=text;bubble.classList.toggle('on',!!text);chat.caption(text);}
function interrupt(s){
 s.generation++;s.pending?.abort();s.pending=null;clearTimeout(s.cueTimer);s.player.clear();
}
async function finish(message='Ready to talk'){
 const s=session;session=null;el('chatCallBar').hidden=true;
 if(s){interrupt(s);clearTimeout(s.connectTimer);s.socket?.close();s.mic?.getTracks().forEach(t=>t.stop());s.input?.disconnect();s.capture?.disconnect();await s.audio.close().catch(()=>{});}
 el('callLabel').textContent='Start conversation';button.disabled=!actor;end.hidden=true;el('mute').hidden=true;sayStatus(message);
}
async function room(s){
 if(roomKey){const join=await fetch('/api/join',{method:'POST',headers:inviteHeaders()});if(!join.ok)throw Error('Open the full invitation link from the chat.');}
 const check=await fetch('/api/session',{headers:inviteHeaders(),cache:'no-store'});
 if(!check.ok)throw Error(check.status===403?'Open the full invitation link from the chat.':'Could not reach the room. Tap to reconnect.');
 const result=await check.json();
 if(remember.checked)refreshNotes(s);
 if(!cueBuffer&&remember.checked)fetch('/recall-hmm.mp3').then(r=>r.ok?r.arrayBuffer():null).then(b=>b&&s.audio.decodeAudioData(b)).then(b=>{if(b)cueBuffer=b;}).catch(()=>{});
 return result;
}
async function refreshNotes(s){
 const n=s.notesRequest=(s.notesRequest||0)+1;
 try{const r=await fetch('/api/memory-brief',{headers:inviteHeaders()});if(r.ok&&s===session&&remember.checked&&n===s.notesRequest)s.recentNotes=(await r.json()).notes||'';}catch{}
}
function createSession(){
 const s={audio:new (window.AudioContext||window.webkitAudioContext)(),generation:0};
 session=s;end.hidden=false;
 s.player=new VoicePlayback(s.audio,actor,caption,sayStatus,text=>{
  if(history.at(-1)?.role==='assistant')history.at(-1).content+=' '+text;else history.push({role:'assistant',content:text,at:Date.now()});
  saveHistory();
 });
 s.ready=room(s);return s;
}
async function respond(s,transcript,retry=false){
 if(!transcript.trim()||s!==session)return;
 interrupt(s);const gen=s.generation,epoch=s.player.epoch;
 if(!retry){actor.action(transcript);history.push({role:'user',content:transcript,at:Date.now()});}
 saveHistory();
 s.pending=new AbortController();sayStatus('Connected');el('callLabel').textContent=s.mic?'Interrupt':'Start voice';
 try{
  const turns=history.slice(-16).map(({role,content})=>({role,content}));while(turns.length>1&&JSON.stringify(turns).length>12500)turns.shift();
  const now=new Date(),day=now.getFullYear()+'-'+String(now.getMonth()+1).padStart(2,'0')+'-'+String(now.getDate()).padStart(2,'0');
  const checkIn=remember.checked&&follow&&follow.date<=day&&/^(hi|hello|hey|let.s catch up|how are you)\b/i.test(transcript)?follow.topic:'';
  const r=await fetch('/api/reply',{method:'POST',headers:{...inviteHeaders(),'Content-Type':'application/json'},body:JSON.stringify({checkIn,transport:'pcm-v1',timeZone:Intl.DateTimeFormat().resolvedOptions().timeZone,history:turns,recentNotes:remember.checked?s.recentNotes||'':'',memory:remember.checked,turnId:crypto.randomUUID(),retry}),signal:s.pending.signal});
  if(!r.ok)throw Error((await r.json()).error||'Voice unavailable');
  const reader=r.body.getReader(),decoder=new TextDecoder();let rest='',received=false;
  for(;;){
   const {done,value}=await reader.read();rest+=done?decoder.decode():decoder.decode(value,{stream:true});
   const records=rest.split('\n');rest=records.pop();
   for(const line of records){
    if(!line.trim()||session!==s||s.generation!==gen)return;
    const m=JSON.parse(line);
    if(m.type==='recall'&&performance.now()-lastCue>45000)s.cueTimer=setTimeout(()=>{
     if(!received&&cueBuffer&&session===s&&s.generation===gen){lastCue=performance.now();s.player.hum(cueBuffer);}
    },650);
    if(m.type==='recallMiss'){clearTimeout(s.cueTimer);el('memoryStatus').textContent='Recall was unavailable for the last turn.';}
    if(m.type==='done'&&remember.checked){refreshNotes(s);if(checkIn&&follow?.topic===checkIn){follow=null;storeFollow();}}
    if(m.type==='error')throw Error(m.message);
    if(m.type==='phrase')s.player.pcm.begin(m.text,m.rate);
    if(m.type==='pcm'){received=true;clearTimeout(s.cueTimer);s.player.pcm.append(m.audio);}
    if(m.type==='audioEnd')s.player.pcm.end();
    if(m.type==='audio'){received=true;clearTimeout(s.cueTimer);await s.player.add(m,epoch);}
   }
   if(done)break;
  }
 }catch(e){if(session===s&&s.generation===gen&&e.name!=='AbortError'){s.player.pcm.end();sayStatus(e.message);}}
 finally{if(s.generation===gen){clearTimeout(s.cueTimer);s.pending=null;}}
}
function animate(){session?.player.draw();requestAnimationFrame(animate);}
async function start(){
 if(session?.mic){if(session.muted&&!session.pending)el('mute').click();interrupt(session);sayStatus('Listening');return;}
 const s=session||createSession();
 button.disabled=true;end.hidden=false;sayStatus('Connecting microphone…');
 try{
  await s.audio.resume();
  const {socket:useSocket}=await s.ready;

  if(session!==s)return;
  if(!navigator.mediaDevices?.getUserMedia)throw Error('Open this link in Safari or Chrome to use the microphone.');
  const stream=await navigator.mediaDevices.getUserMedia({audio:{channelCount:1,echoCancellation:true,noiseSuppression:true,autoGainControl:true}});
  if(session!==s){stream.getTracks().forEach(t=>t.stop());return;}s.mic=stream;el('mute').hidden=false;el('chatCallBar').hidden=false;syncMute(false);
  await s.audio.audioWorklet.addModule('/mic.js');if(session!==s)return;
  s.input=s.audio.createMediaStreamSource(stream);s.capture=new AudioWorkletNode(s.audio,'danielle-microphone',{numberOfOutputs:0});
  s.input.connect(s.capture);
  const ready=()=>{actor.greet();sayStatus('Listening');button.disabled=false;};
  function useHttps(){
   if(session!==s||s.https)return;
   s.https=true;clearTimeout(s.connectTimer);s.socket?.close();ready();
   let consume;
   const resetDetector=()=>consume=turnDetector(()=>{interrupt(s);sayStatus('Listening to you');},async wav=>{
    const gen=s.generation;s.pending=new AbortController();sayStatus('Connected');
    try{
     const res=await fetch('/api/transcribe',{method:'POST',headers:{...inviteHeaders(),'Content-Type':'audio/wav'},body:wav,signal:s.pending.signal});
     const data=await res.json();if(session!==s||s.generation!==gen)return;
     if(!res.ok)throw Error(data.error||'Could not hear that turn. Try speaking again.');
     if(data.text)await respond(s,data.text);else ready();
    }catch(e){if(session===s&&s.generation===gen&&e.name!=='AbortError')sayStatus(e.message);}
   });
   resetDetector();s.resetDetector=resetDetector;
   s.capture.port.onmessage=e=>{if(session===s&&!s.muted)consume(e.data);};
  }
  if(!useSocket){useHttps();return;}
  try{s.socket=new WebSocket('wss://'+location.host+'/api/listen');}catch{useHttps();return;}
  s.connectTimer=setTimeout(useHttps,4500);
  s.socket.onopen=()=>{
   if(session!==s||s.https)return;
   clearTimeout(s.connectTimer);ready();
   s.capture.port.onmessage=e=>{if(s.socket.readyState===WebSocket.OPEN&&s.socket.bufferedAmount<128000)s.socket.send(e.data);};
  };
  s.socket.onmessage=e=>{if(session!==s||s.https||typeof e.data!=='string')return;let m;try{m=JSON.parse(e.data);}catch{return;}
   if(m.type==='Error'){useHttps();return;}
   if(s.muted)return;
   if(m.event==='StartOfTurn'){interrupt(s);sayStatus('Listening to you');el('callLabel').textContent='Listening';}
   if(m.event==='EndOfTurn'&&m.transcript)respond(s,m.transcript);
  };
  s.socket.onerror=useHttps;
  s.socket.onclose=useHttps;
 }catch(e){if(session===s)await finish(e.name==='NotAllowedError'?'Allow microphone access, then tap again.':e.message);}
}
function syncMute(muted){
 el('chatMute').textContent=muted?'Unmute':'Mute';el('chatMute').setAttribute('aria-pressed',String(muted));
 const btn=el('mute');btn.setAttribute('aria-pressed',String(muted));btn.setAttribute('aria-label',muted?'Unmute microphone':'Mute microphone');
 btn.querySelector('span').textContent=muted?'Unmute':'Mute';btn.querySelector('use').setAttribute('href',muted?'#i-mute':'#i-mic');
}
el('mute').onclick=()=>{
 const s=session;if(!s?.mic)return;s.muted=!s.muted;s.mic.getAudioTracks().forEach(t=>t.enabled=!s.muted);
 s.resetDetector?.();syncMute(s.muted);if(['Listening','Listening to you','Microphone muted'].includes(el('state').textContent))sayStatus('Listening');
};
function compose(text){if(text!==undefined)el('message').value=text;chat.open('current',true);}
el('type').onclick=()=>compose();
el('transcriptButton').onclick=()=>chat.open('list');
el('chatMute').onclick=()=>el('mute').click();
el('chatEnd').onclick=()=>finish();
el('startThread').onclick=async()=>{
 if(session)await finish();
 saveHistory();newChat();history=[];editing=false;el('message').value='';el('chatNotice').textContent='';compose();
};
el('clearChats').onclick=async()=>{
 if(!confirm('Delete all chat transcripts saved in this browser?'))return;
 if(session)await finish();
 deleteChatCopies();history=[];editing=false;el('message').value='';el('memoryStatus').textContent='Chat history cleared on this device.';
};
el('compose').onsubmit=async e=>{
 e.preventDefault();const input=el('message'),text=input.value.trim();if(!text)return;
 const s=session||createSession();
 try{await s.audio.resume();await s.ready;if(session!==s)return;
  if(editing){interrupt(s);const i=history.findLastIndex(t=>t.role==='user');if(i>=0)history.splice(i);editing=false;}
  input.value='';await respond(s,text);
 }catch(err){if(session===s)await finish(err.message);}
};
el('options').onclick=()=>{el('edit').disabled=el('retry').disabled=lastInput()<0;el('sheet').showModal();};el('close').onclick=()=>el('sheet').close();
remember.onchange=()=>{if(session){interrupt(session);session.recentNotes='';}history=[];newChat();editing=false;try{localStorage.setItem('danielleMemory',remember.checked?'on':'off');}catch{}saveHistory();el('memoryStatus').textContent=remember.checked?'Memory enabled for new turns.':'Private mode for new turns.';};
function lastInput(){return history.findLastIndex(t=>t.role==='user');}
el('edit').onclick=()=>{const i=lastInput();if(i<0)return;el('sheet').close();editing=true;compose(history[i].content);};
el('retry').onclick=async()=>{
 el('sheet').close();const s=session||createSession();try{await s.audio.resume();await s.ready;interrupt(s);const i=lastInput();if(i<0)return;history.splice(i+1);await respond(s,history[i].content,true);}catch(e){await finish(e.message);}
};
let cursor='';
async function memoryList(append=false){
 const list=el('memoryList');if(!append){list.replaceChildren();cursor='';}
 try{
  if(roomKey)await fetch('/api/join',{method:'POST',headers:inviteHeaders()});
  const r=await fetch('/api/memories?cursor='+encodeURIComponent(cursor),{headers:inviteHeaders()});
  if(!r.ok)throw Error('Memories could not load. Try again.');
  const data=await r.json();cursor=data.next_cursor||'';el('more').hidden=!cursor;
  for(const item of data.items||[]){
   const row=document.createElement('article'),name=document.createElement('strong'),note=document.createElement('textarea'),save=document.createElement('button'),del=document.createElement('button');
   name.textContent=item.label||'Memory';note.value=item.summary||item.label||'';note.setAttribute('aria-label','Memory details');save.textContent='Save edit';del.textContent='Forget';
   async function update(method){
    if(method==='DELETE'&&!confirm('Forget this memory?'))return;
    save.disabled=del.disabled=true;
    try{const res=await fetch('/api/memories?id='+encodeURIComponent(item.id),{method,headers:{...inviteHeaders(),'Content-Type':'application/json'},body:method==='PATCH'?JSON.stringify({summary:note.value,expectedRevision:item.revision||1}):undefined});
     if(res.status===409){await memoryList();el('memoryStatus').textContent='This memory changed while you were editing. Review it and try again.';return;}
     if(!res.ok)throw Error('Change could not be saved. Reload memories and try again.');
     if(session){session.recentNotes='';await refreshNotes(session);}
     await memoryList();
    }catch(e){el('memoryStatus').textContent=e.message;}finally{save.disabled=del.disabled=false;}
   }
   save.onclick=()=>update('PATCH');del.onclick=()=>update('DELETE');row.append(name,note,save,del);list.append(row);
  }
  el('memoryStatus').textContent=list.childElementCount?'':'No saved memories yet.';
 }catch(e){el('memoryStatus').textContent=e.message;}
}
el('viewMemory').onclick=()=>memoryList();el('more').onclick=()=>memoryList(true);
end.addEventListener('click',()=>finish());button.addEventListener('click',start);
window.addEventListener('pagehide',()=>{if(session)finish();});
try{({actor}=await import('./scene.js'));button.disabled=false;el('type').disabled=false;el('compose').querySelector('button').disabled=false;sayStatus('Ready to talk');animate();}
catch(e){sayStatus('The room could not load. Enable WebGL or reload.');console.error(e);}

