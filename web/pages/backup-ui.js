// Buttons and messages for backup.js. Texts are [English, Polish].
import { BackupError, Board, describe } from './backup.js';
import { flash, loadImages, newer } from './update.js';

const $ = id => document.getElementById(id);
const say = (en, pl) => (document.documentElement.lang === 'pl' ? pl : en);
const buttons = ['backup-save', 'backup-restore', 'backup-undo', 'update'].map($);
const messages = {};       // the last text of each place
let place = 'backup';      // where show() writes: next to the buttons that were clicked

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
  'box-locked': ['This game version cannot replace the Pokébox on this board. Update the game.',
    'Ta wersja gry nie może zastąpić Pokéboxa na tej płytce. Zaktualizuj grę.'],
  'raw-in-use': ['The board still holds a damaged Pokébox from before the last restore. Undo that restore first.',
    'Płytka trzyma jeszcze uszkodzony Pokébox sprzed ostatniego przywrócenia. Najpierw cofnij tamto przywrócenie.'],
  'nvs-full': ['The board has no room for this backup. Nothing was changed.', 'Na płytce brakuje miejsca na tę kopię. Nic się nie zmieniło.'],
  'bad-value': ['This backup contains values the game does not accept. Nothing was changed.', 'Ta kopia zawiera wartości, których gra nie przyjmuje. Nic się nie zmieniło.'],
  duplicate: ['The same creature is in this backup twice. Nothing was changed.', 'W tej kopii jest dwa razy ten sam stworek. Nic się nie zmieniło.'],
  'write-failed': ['The board could not write the backup to its memory. Your game has not changed.', 'Płytka nie mogła zapisać kopii w pamięci. Gra się nie zmieniła.'],
  board: ['The board could not do this. Nothing was changed. Restart it and try again.', 'Płytka nie mogła tego zrobić. Nic się nie zmieniło. Zrestartuj ją i spróbuj ponownie.'],
  journal: ['A team change or trade is unfinished. Open the team screen in the game, finish it and try again.', 'Zmiana drużyny albo wymiana nie jest dokończona. Otwórz drużynę w grze, dokończ ją i spróbuj ponownie.'],
  pending: ['The board is still finishing a restore. Restart it, wait a moment and try again.', 'Płytka kończy jeszcze przywracanie. Zrestartuj ją, poczekaj chwilę i spróbuj ponownie.'],
  'unsure-old': ['The connection dropped at the last step, so the active creature may already be replaced. Check the game. The file saved a moment ago holds the previous one.',
    'Połączenie zerwało się w ostatnim kroku, więc aktywny stworek mógł już zostać zastąpiony. Sprawdź w grze. Poprzedni jest w pliku zapisanym przed chwilą.'],
  unreadable: ['The browser could not read this file.', 'Przeglądarka nie mogła odczytać tego pliku.'],
  'rolled-back': ['Restoring failed. Your previous game is back.', 'Przywracanie się nie udało. Wróciła poprzednia gra.'],
  'restore-failed': ['Restoring failed and the board stopped to protect the data. Click Save backup to recover it.',
    'Przywracanie się nie udało, a płytka zatrzymała się, żeby chronić dane. Kliknij „Zapisz kopię”, a pomogę ją odzyskać.'],
  'no-return': ['The board restarted, but does not answer yet. Reconnect it, then check the game. If something is wrong, use Undo last restore.',
    'Płytka się zrestartowała, ale jeszcze nie odpowiada. Podłącz ją ponownie i sprawdź grę. Gdyby coś było nie tak, użyj „Cofnij przywrócenie”.'],
  unsure: ['The connection dropped at the last step. Check the game to see whether it changed. Undo works if it did.',
    'Połączenie zerwało się w ostatnim kroku. Sprawdź w grze, czy zapis się zmienił. Jeśli tak, możesz go cofnąć.'],
  refused: ['The board refused this backup. Nothing was changed.', 'Płytka odrzuciła tę kopię. Nic się nie zmieniło.'],
  download: ['The new game could not be downloaded. Nothing was changed. Check your internet connection and try again.',
    'Nie udało się pobrać nowej gry. Nic się nie zmieniło. Sprawdź internet i spróbuj ponownie.'],
  'bad-image': ['The game files on this page are not right, so nothing was changed.', 'Pliki gry na tej stronie są nieprawidłowe, więc nic nie zmieniłem.'],
  bootloader: ['The board did not switch to update mode. Nothing was changed. Hold BOOT while you plug in the cable, then try again.',
    'Płytka nie przeszła w tryb aktualizacji. Nic się nie zmieniło. Przytrzymaj BOOT podczas podłączania kabla i spróbuj ponownie.'],
  'wrong-chip': ['This is a different board. Nothing was changed.', 'To jest inna płytka. Nic się nie zmieniło.'],
  layout: ['This board has no TamaPoke with a matching memory layout, so an update could damage its data. Nothing was changed.',
    'Na tej płytce nie ma TamaPoke ze zgodnym układem pamięci, więc aktualizacja mogłaby uszkodzić dane. Nic się nie zmieniło.'],
  write: ['The update was interrupted. Your save was not erased, but the game may not start until you finish. Reconnect the board and click Update again.',
    'Aktualizacja została przerwana. Zapis nie został skasowany, ale gra może nie działać, dopóki nie dokończysz. Podłącz płytkę ponownie i jeszcze raz kliknij „Aktualizuj”.'],
  port: ['The port is in use. Close the installer window and other serial programs.',
    'Port jest zajęty. Zamknij okno instalatora i inne programy, które go używają.'],
};

// Progress goes to <progress>, so a screen reader is not told every percent
function show(en, pl, part = null) {
  const bar = $(`${place}-progress`);
  bar.hidden = part === null;
  if (part !== null) bar.value = part;
  if (messages[place]?.[0] === en) return;
  messages[place] = [en, pl];
  $(`${place}-status`).textContent = say(en, pl);
}
export function relabel() {
  for (const [where, text] of Object.entries(messages)) $(`${where}-status`).textContent = say(...text);
}

const percent = (en, pl) => part => show(en, pl, part);

function store(data, extension) {
  const now = new Date(), two = n => String(n).padStart(2, '0');
  const name = `tamapoke-${now.getFullYear()}-${two(now.getMonth() + 1)}-${two(now.getDate())}` +
    `-${two(now.getHours())}${two(now.getMinutes())}${two(now.getSeconds())}.${extension}`;
  const link = Object.assign(document.createElement('a'), { href: URL.createObjectURL(new Blob([data])), download: name });
  link.click();
  setTimeout(() => URL.revokeObjectURL(link.href), 60000);
}

function contents(info) {
  const name = egg => info.nick || (info.species < 0 ? egg : `#${info.species}`);
  return [
    `${name('egg')}, team ${info.team}, ${info.hasBox ? `Pokébox ${info.box}` : 'without the Pokébox'}`,
    `${name('jajko')}, drużyna ${info.team}, ${info.hasBox ? `Pokébox ${info.box}` : 'bez Pokéboxa'}`,
  ];
}

// Resolves to true only for the Restore button
function confirm(title, rows, notes, action) {
  const dialog = $('backup-dialog'), before = document.activeElement;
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
  return new Promise(done => dialog.addEventListener('close', () => {
    before?.focus?.();
    done(dialog.returnValue === 'yes');
  }, { once: true }));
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

// The browser can report a download only as started, so the player confirms that the file is really there
const fileIsSafe = () => confirm(say('Is the backup file saved?', 'Czy plik kopii jest zapisany?'), [], [
  say('Your current game was just sent to the Downloads folder. Check that the file is there before you replace anything.',
    'Obecna gra właśnie trafiła do folderu Pobrane. Sprawdź, czy plik tam jest, zanim cokolwiek zastąpisz.'),
], say('The file is there', 'Plik jest'));

// The board refuses to start the game after a failed restore, but both images are still in its memory
async function rescue(board) {
  let found = null;
  for (const which of ['PREV', 'NEXT']) {
    try {
      store(await board.download(percent('Saving what is left on the board…', 'Zapisuję to, co zostało na płytce…'), which), 'tbk');
      found = which;
      break;
    } catch (error) {
      if (error.code !== 'no-image') throw error;
    }
  }
  const saved = {
    PREV: ['The game from before the restore has just been saved to a file.', 'Gra sprzed przywrócenia właśnie trafiła do pliku.'],
    NEXT: ['The previous game cannot be read from the board. The backup you were restoring has just been saved to a file.',
      'Poprzedniej gry nie da się odczytać z płytki. Kopia, którą przywracasz, właśnie trafiła do pliku.'],
  }[found] ?? ['Neither game can be read from the board now. Keep the file that was saved before the restore.',
    'Żadnej z gier nie da się teraz odczytać z płytki. Zachowaj plik zapisany przed przywracaniem.'];
  if (!await confirm(say('Restoring was interrupted', 'Przywracanie zostało przerwane'), [], [
    say('The board stopped to protect your data.', 'Płytka zatrzymała się, żeby chronić dane.'),
    say(...saved),
    say('It can now try to finish the restore again.', 'Teraz może jeszcze raz spróbować dokończyć przywracanie.'),
  ], say('Try again', 'Spróbuj ponownie'))) return show(...REASONS['restore-failed']);
  show('Restoring. Keep the board connected.', 'Przywracam. Nie odłączaj płytki.');
  const after = await board.retry();
  show(`Done. Team ${after.team}, Pokébox ${after.box}.`, `Gotowe. Drużyna ${after.team}, Pokébox ${after.box}.`);
}

function explain(error) {
  if (error.name === 'NotFoundError') return ['No board selected.', 'Nie wybrano płytki.'];
  if (error.code === 'busy') return REASONS[error.detail] ?? REASONS.busy;
  if (REASONS[error.code]) return REASONS[error.code];
  if (error instanceof BackupError) return REASONS.board.map(text => `${text} (${error.message})`);
  return [`Something went wrong (${error.message}).`, `Coś poszło nie tak (${error.message}).`];
}

async function withBoard(work, where = 'backup') {
  place = where;
  buttons.forEach(b => { b.disabled = true; });
  lockInstaller(true);
  let board;
  try {
    const port = await navigator.serial.requestPort();
    let known = null;
    board = new Board(port, {
      reopen: async old => {
        // with two boards connected, only the same port or one that appeared after the restart may be used
        const ports = await navigator.serial.getPorts();
        if (ports.includes(old)) return old;
        const fresh = ports.filter(p => !known.includes(p) && same(p, old));
        if (fresh.length !== 1) throw new BackupError('silent');
        return fresh[0];
      },
    });
    show('Connecting…', 'Łączę…');
    try {
      await board.open();
    } catch {
      throw new BackupError('port');
    }
    known = await navigator.serial.getPorts();
    const { info, old } = await board.identify().catch(error => {
      // a game cut off by an interrupted update cannot answer, and only another update can fix it
      if (where === 'update' && error.code === 'silent') return {};
      throw error;
    });
    if (info?.state === 'restore-failed') await rescue(board);
    else await work(board, info, old);
  } catch (error) {
    console.warn(error);  // the texts below leave out the technical reason
    const text = explain(error);
    // a game cut off by an interrupted update keeps restarting, and BOOT keeps it still
    const stuck = where === 'update' && ['disconnected', 'port'].includes(error.code);
    show(...(stuck ? [`${text[0]} If the game does not start, hold BOOT while you plug in the cable, then click Update again.`,
      `${text[1]} Jeśli gra się nie uruchamia, przytrzymaj BOOT podczas podłączania kabla i jeszcze raz kliknij „Aktualizuj”.`] : text));
  } finally {
    await board?.close();
    $(`${place}-progress`).hidden = true;
    lockInstaller(false);
    buttons.forEach(b => { b.disabled = false; });
  }
}

const save = () => withBoard(async (board, info, old) => {
  if (!info) {
    store(old, 'tamapoke-save');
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
  place = 'backup';
  const file = await pickFile();
  if (!file) return;
  if (file.size > 64 * 1024) return show(...REASONS['not-backup']);
  let data, inside;
  try {
    data = new Uint8Array(await file.arrayBuffer());
  } catch {
    return show(...REASONS.unreadable);
  }
  try {
    inside = describe(data);
  } catch {
    inside = { kind: 'damaged' };
  }
  if (!inside) return show(...REASONS['not-backup']);
  if (inside.kind === 'damaged') return show(...REASONS.damaged);
  // a port may only be requested right after a click, and choosing a file used it up
  if (!await confirm(say('Connect the board', 'Podłącz płytkę'), [], [
    say('Next, choose the USB port. Nothing changes until you confirm again.', 'Teraz wybierz port USB. Nic się nie zmieni, dopóki nie potwierdzisz jeszcze raz.'),
  ], say('Choose port', 'Wybierz port'))) return;
  await withBoard(async (board, info, old) => {
    if (inside.kind === 'old') return restoreOld(board, info, old, data);
    if (!info) throw new BackupError('update-first');
    const check = await board.upload(data, percent('Checking…', 'Sprawdzam…'));
    // the clock on the board is often wrong, so the file name says more than the date inside
    const notes = [say(`File ${file.name}: ${contents(inside)[0]}.`, `Plik ${file.name}: ${contents(inside)[1]}.`)];
    if (check.boxkept === '1') notes.push(say(`This backup has no Pokébox. Yours stays, and ${check.displaced} of your current creatures move into it.`,
      `Ta kopia nie ma Pokéboxa. Twój zostaje, a obecne stworki (${check.displaced}) przeniosą się do niego.`));
    if (inside.damagedTeam) notes.push(say(`${inside.damagedTeam} team slot(s) were already unreadable when this backup was made.`,
      `Nieczytelne miejsca w drużynie już przy robieniu kopii: ${inside.damagedTeam}.`));
    notes.push(say('Your current game is saved to a file first. Creatures traded away after this backup come back, and the day streak may restart.',
      'Najpierw zapiszę obecną grę do pliku. Stworki oddane po zrobieniu tej kopii wrócą, a seria dni może zacząć się od nowa.'));
    if (!await confirm(say('Replace the game?', 'Zastąpić grę?'), comparison(check), notes, say('Restore', 'Przywróć'))) return show('Cancelled. Nothing changed.', 'Anulowano. Nic się nie zmieniło.');
    store(await board.download(percent('Saving the current game…', 'Zapisuję obecną grę…')), 'tbk');
    if (!await fileIsSafe()) return show('Cancelled. Nothing changed.', 'Anulowano. Nic się nie zmieniło.');
    await board.upload(data, percent('Sending…', 'Wysyłam…'));
    show('Restoring. Keep the board connected.', 'Przywracam. Nie odłączaj płytki.');
    const after = await board.restore(data);
    show(`Done. Team ${after.team}, Pokébox ${after.box}. Changed your mind? Use Undo last restore.`, `Gotowe. Drużyna ${after.team}, Pokébox ${after.box}. Zmiana zdania? Użyj „Cofnij przywrócenie”.`);
  });
}

async function restoreOld(board, info, old, data) {
  const agreed = await confirm(say('Old backup', 'Stara kopia'), [], [
    say('This backup contains only the active creature and progress. Your team and Pokébox stay as they are.', 'Ta kopia zawiera tylko aktywnego stworka i postęp. Drużyna i Pokébox zostaną bez zmian.'),
    say('It replaces your current active creature. If the creature from the backup is already in your team, you will have it twice.', 'Zastąpi obecnego aktywnego stworka. Jeśli stworek z kopii jest już w drużynie, będzie podwójnie.'),
    say('Do not disconnect the board: this old format cannot be undone or resumed.', 'Nie odłączaj płytki: tego starego formatu nie da się cofnąć ani wznowić.'),
  ], say('Restore', 'Przywróć'));
  if (!agreed) return show('Cancelled. Nothing changed.', 'Anulowano. Nic się nie zmieniło.');
  if (info) store(await board.download(percent('Saving the current game…', 'Zapisuję obecną grę…')), 'tbk');
  else store(old, 'tamapoke-save');
  if (!await fileIsSafe()) return show('Cancelled. Nothing changed.', 'Anulowano. Nic się nie zmieniło.');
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

// Backup first, then the new game over the old one. The save stays where it is.
const update = () => withBoard(async (board, info, old) => {
  if (info?.state === 'pending') throw new BackupError('busy', 'pending');
  show('Downloading the new game…', 'Pobieram nową grę…');
  const [{ version, images }, lib] = await Promise.all([
    loadImages(manifest), loadTool().catch(() => { throw new BackupError('download'); }),
  ]);
  if (info?.fw && newer(info.fw, version)) return show(`The board already has a newer game (${info.fw}). Nothing was changed.`, `Na płytce jest już nowsza gra (${info.fw}). Nic się nie zmieniło.`);
  const notes = [];
  if (info) {
    const data = await board.download(percent('Saving a backup…', 'Zapisuję kopię…'));
    store(data, 'tbk');
    const [en, pl] = contents(describe(data));
    notes.push(say(`A backup was just sent to the Downloads folder (${en}). Check that the file is there.`, `Kopia właśnie trafiła do folderu Pobrane (${pl}). Sprawdź, czy plik tam jest.`));
  } else if (old) {
    store(old, 'tamapoke-save');
    notes.push(say('A backup was just sent to the Downloads folder, but this old game copies only the active creature and progress. Check that the file is there.',
      'Kopia właśnie trafiła do folderu Pobrane, ale ta stara gra kopiuje tylko aktywnego stworka i postęp. Sprawdź, czy plik tam jest.'));
  } else {
    notes.push(say('The game does not answer, so there is no backup. If it works, cancel, wake the board and try again. Continue only if an update was interrupted.',
      'Gra nie odpowiada, więc nie ma kopii. Jeśli gra działa, anuluj, wybudź płytkę i spróbuj ponownie. Kontynuuj tylko wtedy, gdy aktualizacja została przerwana.'));
  }
  notes.push(say('The update does not erase your save, team or Pokébox. Keep the board connected until it is done.',
    'Aktualizacja nie kasuje zapisu, drużyny ani Pokéboxa. Nie odłączaj płytki do końca.'));
  if (!await confirm(say('Update the game?', 'Zaktualizować grę?'), [
    ['', say('Now', 'Teraz'), say('After', 'Po zmianie')], [say('Game', 'Gra'), info?.fw ?? '?', version],
  ], notes, say('Update', 'Aktualizuj'))) return show('Cancelled. Nothing changed.', 'Anulowano. Nic się nie zmieniło.');
  await board.close();
  show('Updating. Keep the board connected.', 'Aktualizuję. Nie odłączaj płytki.');
  await flash(board.port, images, lib, percent('Updating. Keep the board connected.', 'Aktualizuję. Nie odłączaj płytki.'));
  show('Starting the new game…', 'Uruchamiam nową grę…');
  const after = await board.greet();
  if (!after) return show(`Version ${version} is installed. The board does not answer yet. Reconnect it and check the game.`,
    `Wersja ${version} jest wgrana. Płytka jeszcze nie odpowiada. Podłącz ją ponownie i sprawdź grę.`);
  if (after.state === 'restore-failed') throw new BackupError('restore-failed');
  if (after.fw !== version) return show(`The board still reports version ${after.fw}. Try the update again.`, `Płytka nadal zgłasza wersję ${after.fw}. Spróbuj zaktualizować ponownie.`);
  if (info && (after.team !== info.team || after.box !== info.box)) return show(
    `Version ${version} is installed, but the board now reports team ${after.team} and Pokébox ${after.box} (before: ${info.team} and ${info.box}). Check the game and keep the backup file.`,
    `Wersja ${version} jest wgrana, ale płytka zgłasza teraz drużynę ${after.team} i Pokébox ${after.box} (wcześniej ${info.team} i ${info.box}). Sprawdź grę i zachowaj plik kopii.`);
  show(`Done. Version ${after.fw}. Team ${after.team}, Pokébox ${after.box}.`, `Gotowe. Wersja ${after.fw}. Drużyna ${after.team}, Pokébox ${after.box}.`);
}, 'update');

let manifest;
const loadTool = () => import('https://unpkg.com/esptool-js@0.7.0/bundle.js');
let lockInstaller = () => {};
// lock: called with true while this section uses the port
export function start({ lock, manifest: path } = {}) {
  manifest = new URL(path, location.href);
  if (lock) lockInstaller = lock;
  $('backup').hidden = false;
  $('backup-save').onclick = save;
  $('backup-restore').onclick = restore;
  $('backup-undo').onclick = undo;
  $('update').onclick = update;
  $('update-box').hidden = false;
}
