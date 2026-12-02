import {drawTranscript} from './room-ui.js';
import {savedChats,currentChat} from './chat-library.js';

export function chatPanel(getTurns, isPrivate) {
  const el = id => document.getElementById(id);
  const panel = el('transcript');
  let view = 'current', saved = null;
  const viewport = window.visualViewport;
  const handle = el('chatResize');
  let percent = 56;
  try {
    const last = Number(localStorage.getItem('danielleChatHeight'));
    if (last >= 34 && last <= 100) percent = last;
  } catch {}
  let drag = null;
  let suppressClick = false;
  function fitChat() {
    if (!panel.open) return;
    const height = viewport?.height || innerHeight;
    const compact = height < 510;
    const mobile = matchMedia('(max-width:650px)').matches;
    const available = mobile ? height : height - 36;
    const minimum = Math.min(available, Math.max(250, available * .34));
    const effective = compact ? 100 : percent;
    const size = Math.max(minimum, Math.round(available * effective / 100));
    panel.style.setProperty('--sheet-size', size + 'px');
    panel.style.setProperty('--sheet-top', ((viewport?.offsetTop || 0) + height - size) + 'px');
    panel.dataset.expanded = String(effective >= 85);
    handle.setAttribute('aria-valuenow', String(Math.round(effective)));
    handle.setAttribute('aria-valuetext', Math.round(effective) + ' percent of screen');
    handle.disabled = compact;
  }
  function setHeight(value, persist) {
    percent = Math.max(34, Math.min(100, value));
    fitChat();
    if (persist) try { localStorage.setItem('danielleChatHeight', String(percent)); } catch {}
  }
  handle.addEventListener('pointerdown', event => {
    if (!event.isPrimary || event.button !== 0) return;
    drag = {id:event.pointerId, y:event.clientY, height:panel.getBoundingClientRect().height};
    suppressClick = false;
    handle.setPointerCapture(event.pointerId);
  });
  handle.addEventListener('pointermove', event => {
    if (event.pointerId !== drag?.id) return;
    const distance = drag.y - event.clientY;
    if (Math.abs(distance) < 4 && !suppressClick) return;
    suppressClick = true;
    const available = (viewport?.height || innerHeight) - (matchMedia('(max-width:650px)').matches ? 0 : 36);
    setHeight(100 * (drag.height + distance) / available, false);
  });
  function endDrag(event) {
    if (event.pointerId !== drag?.id) return;
    drag = null;
    if (suppressClick) setHeight(percent,true);
  }
  handle.addEventListener('pointerup',endDrag);
  handle.addEventListener('pointercancel',endDrag);
  handle.addEventListener('click', () => {
    if (!suppressClick) setHeight(percent >= 80 ? 50 : 100, true);
    suppressClick = false;
  });
  handle.addEventListener('keydown', event => {
    const heights = {ArrowUp:percent+5,ArrowDown:percent-5,Home:34,End:100};
    if (!(event.key in heights)) return;
    event.preventDefault();setHeight(heights[event.key],true);
  });
  window.addEventListener('resize', fitChat);
  viewport?.addEventListener('resize', fitChat);
  viewport?.addEventListener('scroll', fitChat);
  function show(next, jump = true) {
    view = next;
    panel.dataset.view = next;
    const past = next !== 'current', listing = next === 'list';
    el('currentThread').setAttribute('aria-pressed', String(!past));
    el('pastThreads').setAttribute('aria-pressed', String(past));
    el('threadList').hidden = !listing;
    el('turns').hidden = listing;
    el('liveWords').hidden = past;
    el('compose').hidden = past;
    el('chatStatus').textContent = past ? (listing ? 'Conversation history' : 'Past conversation') : el('state').textContent;
    if (!listing) {
      drawTranscript(past ? saved.turns : getTurns(), jump, past);
      return;
    }
    const list = el('threadList');
    list.replaceChildren();
    const chats = isPrivate() ? [] : savedChats();
    if (!chats.length) {
      const info = document.createElement('p');
      info.textContent = isPrivate() ? 'Chat history is off in Memory settings.' : 'Your saved conversations will appear here after your first message.';
      list.append(info);
    }
    for (const chat of chats) {
      const button = document.createElement('button'), title = document.createElement('strong'), detail = document.createElement('small');
      button.className = 'thread-row';
      title.textContent = chat.turns.find(t => t.role === 'user')?.content || 'Conversation';
      detail.textContent = (chat.id === currentChat() ? 'Current · ' : '') + new Date(chat.updated).toLocaleDateString(undefined, {month:'short',day:'numeric',year:'numeric'}) + ' · ' + chat.turns.length + (chat.turns.length === 1 ? ' message' : ' messages');
      button.append(title,detail);
      button.onclick = () => {saved = chat;show(chat.id === currentChat() ? 'current' : 'archive');};
      list.append(button);
    }
    el('chatScroll').scrollTop = 0;
  }
  el('currentThread').onclick = () => show('current');
  el('pastThreads').onclick = () => show('list');
  panel.addEventListener('close', () => el('type').setAttribute('aria-expanded','false'));
  return {
    open(next, focus = false) {
      if (!panel.open) panel.showModal();
      fitChat();
      el('type').setAttribute('aria-expanded','true');
      show(next);
      if (focus && (!matchMedia('(pointer:coarse)').matches || el('message').value)) el('message').focus();
    },
    changed() {if (panel.open && view === 'current') show(view,false);},
    status(value) {if (view === 'current') el('chatStatus').textContent = value;},
    caption(text) {
      const live = el('liveWords'), area = el('chatScroll');
      if (live.textContent === text) return;
      const follow = area.scrollHeight - area.scrollTop - area.clientHeight < 50;
      live.textContent = text;
      if (panel.open && view === 'current' && follow) area.scrollTop = area.scrollHeight;
    }
  };
}

