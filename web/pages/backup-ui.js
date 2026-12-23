// Buttons and messages for backup.js. Texts are [English, Polish].
import { BackupError, Board, describe } from './backup.js';

const $ = id => document.getElementById(id);
const say = (en, pl) => (document.documentElement.lang === 'pl' ? pl : en);
const buttons = ['backup-save', 'backup-restore', 'backup-undo'].map($);
let message = null;

const REASONS = {
  silent: ['The board does not answer. Wake it, finish any trade and close other programs using the port.',
    'Płytka nie odpowiada. Wybudź ją, dokończ wymianę i zamknij inne programy, które używają portu.'],
  busy: ['The game is busy (battle, trade or evolution). Go back to the home screen and try again.',
    'Gra jest zajęta (walka, wymiana albo ewolucja). Wróć na ekran główny i spróbuj ponownie.'],
  disconnected: ['The cable was disconnected. The game on the board has not changed.',
    'Kabel został odłączony. Gra na płytce się nie zmieniła.'],
  transfer: ['The data did not arrive correctly. Nothing was changed. Try again.',
    'Dane nie dotarły poprawnie. Nic się nie zmieniło. Spróbuj ponownie.'],
  newer: ['This backup is from a newer game. Update the game first.', 'Ta kopia pochodzi z nowszej gry. Najpierw zaktualizuj grę.'],
  'not-backup': ['This is not a TamaPoke backup.', 'To nie jest kopia zapisu TamaPoke.'],
  damaged: ['This backup file is damaged. Nothing was changed.', 'Ten plik kopii jest uszkodzony. Nic się nie zmieniło.'],
  'update-first': ['This is a full backup. Update the game to 1.38 or newer first, then restore it.',
    'To jest pełna kopia. Najpierw zaktualizuj grę do 1.38 lub nowszej, potem ją przywróć.'],
  'old-undo': ['Undo needs game 1.38 or newer.', 'Cofanie działa od gry 1.38.'],
  'no-undo': ['There is no restore to undo.', 'Nie ma przywrócenia, które można cofnąć.'],
  'box-full': ['This backup has no Pokébox, and yours has no room for your current creatures. Free some space first.',
    'Ta kopia nie zawiera Pokéboxa, a w twoim brakuje miejsca na obecne stworki. Najpierw zwolnij miejsce.'],
  'box-locked': ['The Pokébox on this board cannot be replaced by this game version.',
    'Tej wersji gry nie wolno zastąpić Pokéboxa na tej płytce.'],
  'rolled-back': ['Restoring failed. Your previous game is back.', 'Przywracanie się nie udało. Wróciła poprzednia gra.'],
  'restore-failed': ['Restoring failed and the board stopped to protect the data. Turn it off and on to try again.',
    'Przywracanie się nie udało, a płytka zatrzymała się, żeby chronić dane. Wyłącz ją i włącz, żeby spróbować ponownie.'],
  'no-return': ['The board restarted, but does not answer yet. Reconnect it and check the game.',
    'Płytka się zrestartowała, ale jeszcze nie odpowiada. Podłącz ją ponownie i sprawdź grę.'],
  unsure: ['The connection dropped at the last step. Check the game to see whether it changed. Undo works if it did.',
    'Połączenie zerwało się w ostatnim kroku. Sprawdź w grze, czy zapis się zmienił. Jeśli tak, możesz go cofnąć.'],
  refused: ['The board refused this backup. Nothing was changed.', 'Płytka odrzuciła tę kopię. Nic się nie zmieniło.'],
  port: ['The port is in use. Close the installer window and other serial programs.',
    'Port jest zajęty. Zamknij okno instalatora i inne programy, które go używają.'],
};

function show(en, pl) {
  message = [en, pl];
  $('backup-status').textContent = say(en, pl);
}
export function relabel() {
  if (message) $('backup-status').textContent = say(...message);
}

const percent = (en, pl) => part => show(`${en} ${Math.round(part * 100)}%`, `${pl} ${Math.round(part * 100)}%`);

function store(data, extension) {
  const now = new Date(), two = n => String(n).padStart(2, '0');
  const name = `tamapoke-${now.getFullYear()}-${two(now.getMonth() + 1)}-${two(now.getDate())}` +
    `-${two(now.getHours())}${two(now.getMinutes())}${two(now.getSeconds())}.${extension}`;
  const link = Object.assign(document.createElement('a'), { href: URL.createObjectURL(new Blob([data])), download: name });
  link.click();
  setTimeout(() => URL.revokeObjectURL(link.href), 60000);
}

function contents(info) {
  const name = info.nick || (info.species < 0 ? say('egg', 'jajko') : `#${info.species}`);
  return [
    `${name}, team ${info.team}, ${info.hasBox ? `Pokébox ${info.box}` : 'without the Pokébox'}`,
    `${name}, drużyna ${info.team}, ${info.hasBox ? `Pokébox ${info.box}` : 'bez Pokéboxa'}`,
  ];
}

// Resolves to true only for the Restore button
function confirm(title, rows, notes, action) {
  const dialog = $('backup-dialog');
  $('backup-title').textContent = title;
  const cell = (tag, text) => Object.assign(document.createElement(tag), { textContent: text });
  $('backup-rows').replaceChildren(...rows.map((row, i) => {
    const line = document.createElement('tr');
    line.append(...row.map((text, k) => {
      const c = cell(i === 0 || k === 0 ? 'th' : 'td', text);
      if (i === 0 || k === 0) c.scope = i === 0 ? 'col' : 'row';
      return c;
    }));
    return line;
  }));
  $('backup-notes').replaceChildren(...notes.map(text => cell('p', text)));
  $('backup-yes').textContent = action;
  $('backup-no').textContent = say('Cancel', 'Anuluj');
  dialog.returnValue = '';
  dialog.showModal();
  $('backup-no').focus();
  return new Promise(done => dialog.addEventListener('close', () => done(dialog.returnValue === 'yes'), { once: true }));
}

const creature = n => (Number(n) < 0 ? say('egg', 'jajko') : `#${n}`);
const comparison = s => [
  ['', say('Now', 'Teraz'), say('After', 'Po zmianie')],
  [say('Active', 'Aktywny'), creature(s.now_active), creature(s.active)],
  [say('Team', 'Drużyna'), s.now_team, s.team],
  ['Pokébox', s.now_box, s.box],
];

function pickFile() {
  return new Promise(done => {
    const input = Object.assign(document.createElement('input'), { type: 'file', accept: '.tbk,.bin,.tamapoke,.tamapoke-save' });
    input.onchange = () => done(input.files[0] ?? null);
    input.oncancel = () => done(null);
    input.click();
  });
}

const same = (a, b) => a.getInfo().usbVendorId === b.getInfo().usbVendorId && a.getInfo().usbProductId === b.getInfo().usbProductId;

async function withBoard(work) {
  buttons.forEach(b => { b.disabled = true; });
  let board;
  try {
    const port = await navigator.serial.requestPort();
    board = new Board(port, {
      reopen: async old => {
        const ports = await navigator.serial.getPorts();
        return ports.includes(old) ? old : ports.find(p => same(p, old));
      },
    });
    show('Connecting…', 'Łączę…');
    try {
      await board.open();
    } catch {
      throw new BackupError('port');
    }
    await work(board, await board.info());
  } catch (error) {
    if (error.name === 'NotFoundError') show('No board selected.', 'Nie wybrano płytki.');
    else if (REASONS[error.code]) show(...REASONS[error.code]);
    else show(`Something went wrong (${error.message}).`, `Coś poszło nie tak (${error.message}).`);
  } finally {
    await board?.close();
    buttons.forEach(b => { b.disabled = false; });
  }
}

const save = () => withBoard(async (board, info) => {
  if (!info) {
    store(await board.downloadOld(), 'tamapoke-save');
    show('Saved, but this game version backs up only the active creature and progress. Not included: team, Pokébox and trainer name. After updating to 1.38, save again for a full backup.',
      'Zapisano, ale ta wersja gry kopiuje tylko aktywnego stworka i postęp. Bez drużyny, Pokéboxa i imienia trenera. Po aktualizacji do 1.38 zrób kopię ponownie, wtedy będzie pełna.');
    return;
  }
  const data = await board.download(percent('Saving…', 'Zapisuję…'));
  const inside = describe(data);
  store(data, 'tbk');
  const [en, pl] = contents(inside);
  const lost = inside.damagedTeam ? [` Damaged team slots left out: ${inside.damagedTeam}.`, ` Pominięte uszkodzone miejsca w drużynie: ${inside.damagedTeam}.`] : ['', ''];
  show(`Backup saved and checked: ${en}.${lost[0]}`, `Kopia zapisana i sprawdzona: ${pl}.${lost[1]}`);
});

async function restore() {
  const file = await pickFile();
  if (!file) return;
  if (file.size > 64 * 1024) return show(...REASONS['not-backup']);
  const data = new Uint8Array(await file.arrayBuffer());
  const inside = describe(data);
  if (!inside) return show(...REASONS['not-backup']);
  if (inside.kind === 'damaged') return show(...REASONS.damaged);
  // a port may only be requested right after a click, and choosing a file used it up
  if (!await confirm(say('Connect the board', 'Podłącz płytkę'), [], [
    say('Next, choose the USB port. Nothing changes until you confirm again.', 'Teraz wybierz port USB. Nic się nie zmieni, dopóki nie potwierdzisz jeszcze raz.'),
  ], say('Choose port', 'Wybierz port'))) return;
  await withBoard(async (board, info) => {
    if (inside.kind === 'old') return restoreOld(board, info, data);
    if (!info) throw new BackupError('update-first');
    const check = await board.upload(data, percent('Checking…', 'Sprawdzam…'));
    const notes = [say(`Backup: ${contents(inside)[0]}, made ${new Date(inside.created * 1000).toLocaleDateString('en-GB', { timeZone: 'UTC' })}.`,
      `Kopia: ${contents(inside)[1]}, z dnia ${new Date(inside.created * 1000).toLocaleDateString('pl-PL', { timeZone: 'UTC' })}.`)];
    if (check.boxkept === '1') notes.push(say(`This backup has no Pokébox. Yours stays, and ${check.displaced} of your current creatures move into it.`,
      `Ta kopia nie ma Pokéboxa. Twój zostaje, a obecne stworki (${check.displaced}) przeniosą się do niego.`));
    if (inside.damagedTeam) notes.push(say(`${inside.damagedTeam} team slot(s) were already unreadable when this backup was made.`,
      `Nieczytelne miejsca w drużynie już przy robieniu kopii: ${inside.damagedTeam}.`));
    notes.push(say('Your current game is saved to a file first. Creatures traded away after this backup come back, and the day streak may restart.',
      'Najpierw zapiszę obecną grę do pliku. Stworki oddane po zrobieniu tej kopii wrócą, a seria dni może zacząć się od nowa.'));
    if (!await confirm(say('Replace the game?', 'Zastąpić grę?'), comparison(check), notes, say('Restore', 'Przywróć'))) return show('Cancelled. Nothing changed.', 'Anulowano. Nic się nie zmieniło.');
    store(await board.download(percent('Saving the current game…', 'Zapisuję obecną grę…')), 'tbk');
    await board.upload(data, percent('Sending…', 'Wysyłam…'));
    show('Restoring. Keep the board connected.', 'Przywracam. Nie odłączaj płytki.');
    const after = await board.restore(data);
    show(`Done. Team ${after.team}, Pokébox ${after.box}. Changed your mind? Use Undo.`, `Gotowe. Drużyna ${after.team}, Pokébox ${after.box}. Zmiana zdania? Użyj „Cofnij”.`);
  });
}

async function restoreOld(board, info, data) {
  const agreed = await confirm(say('Old backup', 'Stara kopia'), [], [
    say('This backup contains only the active creature and progress. Your team and Pokébox stay as they are.', 'Ta kopia zawiera tylko aktywnego stworka i postęp. Drużyna i Pokébox zostaną bez zmian.'),
    say('It replaces your current active creature. If the creature from the backup is already in your team, you will have it twice.', 'Zastąpi obecnego aktywnego stworka. Jeśli stworek z kopii jest już w drużynie, będzie podwójnie.'),
    say('Do not disconnect the board: this old format cannot be undone or resumed.', 'Nie odłączaj płytki: tego starego formatu nie da się cofnąć ani wznowić.'),
  ], say('Restore', 'Przywróć'));
  if (!agreed) return show('Cancelled. Nothing changed.', 'Anulowano. Nic się nie zmieniło.');
  if (info) store(await board.download(percent('Saving the current game…', 'Zapisuję obecną grę…')), 'tbk');
  else store(await board.downloadOld(), 'tamapoke-save');
  await board.restoreOld(data);
  show('Done. The board is restarting.', 'Gotowe. Płytka się restartuje.');
}

const undo = () => withBoard(async (board, info) => {
  if (!info) throw new BackupError('old-undo');
  const summary = await board.undoSummary();
  if (!await confirm(say('Undo the last restore?', 'Cofnąć ostatnie przywrócenie?'), comparison(summary), [
    say('The game goes back to the state from before the restore. You can undo this too.', 'Gra wróci do stanu sprzed przywrócenia. To też można cofnąć.'),
  ], say('Undo', 'Cofnij'))) return show('Cancelled. Nothing changed.', 'Anulowano. Nic się nie zmieniło.');
  show('Restoring. Keep the board connected.', 'Przywracam. Nie odłączaj płytki.');
  const after = await board.undo(summary);
  show(`Done. Team ${after.team}, Pokébox ${after.box}.`, `Gotowe. Drużyna ${after.team}, Pokébox ${after.box}.`);
});

export function start() {
  $('backup').hidden = false;
  $('backup-save').onclick = save;
  $('backup-restore').onclick = restore;
  $('backup-undo').onclick = undo;
}
