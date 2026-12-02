const prefix = 'danielle.chat.';
const activeKey = 'danielleActiveChat';
const newId = () => crypto.randomUUID();
let activeId;

function retrieve(key) {
  try { return JSON.parse(localStorage.getItem(key)); } catch { return null; }
}

function choose(id) {
  activeId = id;
  try { sessionStorage.setItem(activeKey, id); } catch {}
}

function validTurns(value) {
  return Array.isArray(value) ? value.filter(turn => turn && ['user', 'assistant'].includes(turn.role) && typeof turn.content === 'string') : [];
}

export function restoreChat(remember) {
  let id;
  try { id = sessionStorage.getItem(activeKey); } catch {}
  choose(id || newId());
  if (!remember) return [];
  const saved = retrieve(prefix + activeId);
  if (saved) return validTurns(saved.turns);
  try { return validTurns(JSON.parse(sessionStorage.getItem('danielleTurns'))); } catch { return []; }
}

export function currentChat() { return activeId; }
export function newChat() { choose(newId()); }

export function storeChat(turns, remember) {
  try {
    if (remember && turns.length) {
      localStorage.setItem(prefix + activeId, JSON.stringify({ updated: Date.now(), turns }));
    }
    sessionStorage.removeItem('danielleTurns');
    return true;
  } catch { return false; }
}

export function savedChats() {
  const chats = [];
  try {
    for (let i = 0; i < localStorage.length; i++) {
      const key = localStorage.key(i);
      if (!key?.startsWith(prefix)) continue;
      const item = retrieve(key);
      const turns = validTurns(item?.turns);
      if (turns.length) chats.push({ id: key.slice(prefix.length), updated: item.updated, turns });
    }
  } catch {}
  return chats.sort((a, b) => b.updated - a.updated);
}

export function deleteChatCopies() {
  for (const chat of savedChats()) localStorage.removeItem(prefix + chat.id);
  sessionStorage.removeItem('danielleTurns');
  newChat();
}

