const el=id=>document.getElementById(id);
const captionToggle=el('captions');
function read(key,fallback){try{return localStorage.getItem(key)??fallback;}catch{return fallback;}}
function save(key,value){try{localStorage.setItem(key,value);}catch{}}
function setCaptions(on){
 captionToggle.checked=on;document.body.classList.toggle('hide-captions',!on);
 document.getElementById('words').setAttribute('aria-live',on?'polite':'off');
}
setCaptions(read('danielleCaptions','on')==='on');
captionToggle.onchange=()=>{setCaptions(captionToggle.checked);save('danielleCaptions',captionToggle.checked?'on':'off');};
const lights=[...document.querySelectorAll('[data-light]')];
function light(name){
 for(const b of lights)b.setAttribute('aria-pressed',String(b.dataset.light===name));
 window.dispatchEvent(new CustomEvent('roomlighting',{detail:name}));
}
const stored=read('danielleLighting','day');light(lights.some(b=>b.dataset.light===stored)?stored:'day');
for(const b of lights)b.onclick=()=>{save('danielleLighting',b.dataset.light);light(b.dataset.light);};
const tabs=[...document.querySelectorAll('[role=tab]')];
function select(tab){
 for(const t of tabs){
  const active=t===tab;t.tabIndex=active?0:-1;t.setAttribute('aria-selected',String(active));el(t.getAttribute('aria-controls')).hidden=!active;
 }
}
tabs.forEach((tab,i)=>{
 tab.onclick=()=>select(tab);
 tab.onkeydown=e=>{
  const choices={ArrowLeft:(i+tabs.length-1)%tabs.length,ArrowRight:(i+1)%tabs.length,Home:0,End:tabs.length-1};
  if(!(e.key in choices))return;e.preventDefault();const target=tabs[choices[e.key]];select(target);target.focus();
 };
});
for(const panel of [el('sheet'),el('transcript')]){
 panel.addEventListener('click',e=>{if(e.target!==panel)return;const r=panel.getBoundingClientRect();if(e.clientX<r.left||e.clientX>r.right||e.clientY<r.top||e.clientY>r.bottom)panel.close();});
}
export function drawTranscript(history, jump = false, archived = false) {
  const panel = el('transcript');
  if (!panel.open) return;
  const list = el('turns'), scroller = el('chatScroll');
  const top = scroller.scrollTop, atEnd = scroller.scrollHeight - top - scroller.clientHeight < 50;
  list.replaceChildren();
  if (!history.length) {
    const empty = document.createElement('div');
    empty.className = 'chat-empty';
    const title = document.createElement('h3'), hint = document.createElement('p');
    title.textContent = 'Say hello to Danielle';
    hint.textContent = 'Write a message below, or speak to her in the room.';
    empty.append(title, hint);list.append(empty);
  }
  let previousDate;
  for (const turn of history) {
    if (turn.at) {
      const stamp = new Date(turn.at), date = stamp.toLocaleDateString(undefined,{month:'short', day:'numeric', year:'numeric'});
      if (date !== previousDate) {
        const label = document.createElement('div'); label.className = 'chat-date';label.textContent = date;list.append(label);previousDate = date;
      }
    }
    const row = document.createElement('article'), speaker = document.createElement('small'), words = document.createElement('p');
    if (turn.role === 'user') row.className = 'own';
    speaker.textContent = turn.role === 'user' ? 'You' : 'Danielle';
    if (turn.at) speaker.textContent += ' · ' + new Date(turn.at).toLocaleTimeString([], {hour:'numeric',minute:'2-digit'});
    words.textContent = turn.content;row.append(speaker,words);list.append(row);
  }
  scroller.scrollTop = archived && jump ? 0 : jump || atEnd ? scroller.scrollHeight : top;
}
el('closeTranscript').onclick = () => el('transcript').close();
