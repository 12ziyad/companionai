import {conversation, brief, memories, profile} from './dialogue.js';
const json=(message,status=200,headers={})=>Response.json(message,{status,headers:{'Cache-Control':'no-store',...headers}});
export default {
 async fetch(request,env,ctx){
  const url=new URL(request.url);
  if(!url.pathname.startsWith('/api/'))return env.ASSETS.fetch(request);
  if(request.headers.get('Origin')&&request.headers.get('Origin')!==url.origin)return json({error:'Open this room directly.'},403);
  try{
   if(url.pathname==='/api/join'&&request.method==='POST'){
    const key=request.headers.get('Authorization')?.slice(7);
    if(!env.ROOM_KEY||key!==env.ROOM_KEY)return json({error:'Open the full invitation link on your phone.'},403);
    return json({ok:true},200,{'Set-Cookie':'__Host-danielle='+key+'; HttpOnly; Secure; SameSite=Strict; Path=/; Max-Age=43200'});
   }
   const hasCookie=env.ROOM_KEY&&request.headers.get('Cookie')?.split(/;\s*/).includes('__Host-danielle='+env.ROOM_KEY);
   const hasInvite=env.ROOM_KEY&&request.headers.get('Authorization')==='Bearer '+env.ROOM_KEY;
   if(!hasCookie&&!hasInvite)return json({error:'Open the full invitation link from the chat to start voice.'},403);
   if(url.pathname==='/api/session'&&request.method==='GET')return json({socket:!!hasCookie});
   const {success}=await env.VOICE_LIMIT.limit({key:request.headers.get('CF-Connecting-IP')||'room'});
   if(!success)return json({error:'Give Danielle a moment, then try again.'},429);
   if(url.pathname==='/api/listen'&&request.headers.get('Upgrade')?.toLowerCase()==='websocket'){
    return await env.AI.run('@cf/deepgram/flux',{encoding:'linear16',sample_rate:'16000',eot_timeout_ms:'650'},{websocket:true});
   }
   if(url.pathname==='/api/transcribe'&&request.method==='POST'){
    const size=Number(request.headers.get('Content-Length'));
    if(size<44||size>1000000)return json({error:'Please try a shorter message.'},413);
    const wav=new Uint8Array(await request.arrayBuffer());
    if(wav.length!==size||new TextDecoder().decode(wav.subarray(0,4))!=='RIFF')return json({error:'Invalid microphone audio.'},400);
    let binary='';
    for(let i=0;i<wav.length;i+=8192)binary+=String.fromCharCode(...wav.subarray(i,i+8192));
    const result=await env.AI.run('@cf/openai/whisper-large-v3-turbo',{audio:btoa(binary),language:'en',vad_filter:true});
    return json({text:result.text?.trim()||''});
   }
   if(url.pathname==='/api/memory-brief'&&request.method==='GET')return brief(env,await profile(request,env)).catch(()=>json({notes:''}));
   if(url.pathname==='/api/memories')return memories(request,env,await profile(request,env),url).catch(e=>e.status===412||e.status===409?json({error:'This memory changed. Review the latest version before saving.'},409):json({error:'Memory is unavailable. Please try again.'},503));
   if(url.pathname==='/api/reply'&&request.method==='POST'){
    if(Number(request.headers.get('Content-Length')||0)>65000)return json({error:'That turn is too long.'},413);
    const raw=await request.text();
    if(raw.length>20000)return json({error:'That turn is too long.'},413);
    let body;
    try{body=JSON.parse(raw)}catch{return json({error:'Invalid dialogue.'},400)}
    const history=body?.history;
    if(!Array.isArray(history)||history.at(-1)?.role!=='user')return json({error:'Missing question.'},400);
    const turns=history.slice(-16).filter(t=>['assistant','user'].includes(t?.role)&&typeof t.content==='string'&&t.content.trim()).map(t=>({role:t.role,content:t.content.slice(0,2600)}));
    if(turns.at(-1)?.role!=='user')return json({error:'Missing question.'},400);
    return conversation(request,env,ctx,await profile(request,env),body,turns);
   }
   return json({error:'Unknown request.'},404);
  }catch(e){console.error('Voice provider:',e?.message?.slice(0,230));return json({error:'The voice service could not finish this turn. Please try again.'},502);}
 }
};

