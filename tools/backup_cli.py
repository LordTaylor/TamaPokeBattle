#!/usr/bin/env python3
"""Full save backup over USB (firmware 1.38+): info, save, restore, undo.

    python3 tools/backup_cli.py save my-backup.tbk
    python3 tools/backup_cli.py restore my-backup.tbk

The file stays on this computer. `restore` first saves the current game next to
the given file and shows what will change before it asks for confirmation.
"""
import argparse
import base64
import datetime
import glob
import pathlib
import sys
import termios
import time
import zlib

import serial

CHUNK = 1024
RETRIES = 4


class BackupError(Exception):
    pass


def file_id(data):
    """CRC without the file's own trailing CRC; including it would give the same number for every valid file."""
    return zlib.crc32(data[:-4])


class Board:
    def __init__(self, port):
        self.port = port
        self.link = None
        self.buffer = b""
        self.nonce = int(time.time()) % 100000

    def open(self, seconds=5.0):
        """Waits for the port and an answer carrying our own number, so old log lines cannot fool us."""
        end = time.time() + seconds
        while time.time() < end:
            try:
                if self.link is None:
                    # DTR and RTS stay on: turning them off here would reset the board
                    self.link = serial.Serial(self.port, 115200, timeout=0.1, write_timeout=3)
                    self.buffer = b""
                self.nonce += 1
                answer = self.ask(f"BKINFO {self.nonce}", 1.0)
                if answer.startswith(f"INFO n={self.nonce} "):
                    return fields(answer)
            except (OSError, termios.error):  # serial.SerialException is an OSError
                self.close()
                time.sleep(0.2)
            except BackupError:
                self.close()  # a link opened between two restarts stays silent forever
        raise BackupError("no answer: finish a trade on the board, or update the game to 1.38 or newer")

    def close(self):
        if self.link is not None:
            try:
                self.link.close()
            except OSError:
                pass
        self.link = None

    def ask(self, line, seconds=4.0):
        """Sends one command and returns its BK answer without the prefix; game logs in between are skipped."""
        self.link.reset_input_buffer()
        self.buffer = b""
        self.link.write(line.encode() + b"\n")
        end = time.time() + seconds
        while time.time() < end:
            self.buffer += self.link.read(4096)
            while b"\n" in self.buffer:
                raw, self.buffer = self.buffer.split(b"\n", 1)
                text = raw.decode("ascii", "replace").strip()
                if text.startswith("BK "):
                    return text[3:]
        raise BackupError(f"no answer to {line.split()[0]}")

    def command(self, line, seconds=4.0):
        answer = self.ask(line, seconds)
        if answer.startswith("ERR "):
            raise BackupError(f"the board refused {line.split()[0]}: {answer[4:]}")
        return answer

    def retried(self, line, prefix):
        error = None
        for _ in range(RETRIES):
            try:
                answer = self.ask(line)
                if answer.startswith(prefix):
                    return answer
                error = answer
            except BackupError as problem:
                error = problem
        raise BackupError(f"transfer failed: {error}")

    def download(self, which=""):
        head = fields(self.command(f"BKGET {which}".strip(), 10))
        size, data = int(head["bytes"]), b""
        while len(data) < size:
            count = min(CHUNK, size - len(data))
            for _ in range(RETRIES):
                parts = self.retried(f"BKREAD {len(data)} {count}", f"DATA {len(data)} {count} ").split()
                try:
                    chunk = base64.b64decode(parts[4], validate=True)
                except (IndexError, ValueError):
                    continue
                if len(chunk) == count and zlib.crc32(chunk) == int(parts[3], 16):
                    data += chunk
                    break
            else:
                raise BackupError("transfer failed: damaged data")
        if file_id(data) != int(head["crc"], 16):
            raise BackupError("transfer failed: wrong checksum")
        return data, head

    def upload(self, data):
        crc = f"{file_id(data):08x}"
        self.command(f"BKPUT {len(data)} {crc}")
        for at in range(0, len(data), CHUNK):
            chunk = data[at:at + CHUNK]
            text = base64.b64encode(chunk).decode()
            self.retried(f"BKWRITE {at} {zlib.crc32(chunk):08x} {text}", "WRITE ")
        return crc

    def decide(self, line, last_before):
        """Sends the final command and returns BKINFO from after the restart."""
        answered = True
        try:
            answer = self.ask(line, 20)
        except (OSError, termios.error, BackupError):
            answered = False  # the answer got lost, but the board may have decided already
        if answered and answer.startswith("ERR "):
            raise BackupError(f"the board refused: {answer[4:]}")
        info = self.restart_and_wait()
        if not answered and last_before == "applied" and info.get("last") == "applied":
            raise BackupError("the answer was lost; check the game to see whether it changed")
        return info

    def restart_and_wait(self):
        """After the decision the board restarts twice; the result is in BKINFO."""
        self.close()
        time.sleep(2)
        info = {}
        end = time.time() + 40
        while time.time() < end:
            try:
                info = self.open(5)
            except BackupError:
                continue
            if info.get("state") != "pending":
                return info
        raise BackupError("the board did not come back; its restore continues at the next power-on")


def fields(answer):
    return dict(part.split("=", 1) for part in answer.split() if "=" in part)


def confirm(args, question):
    if not args.yes and input(f"{question} [y/N] ").strip().lower() != "y":
        raise BackupError("cancelled, nothing changed")


def save(board, path):
    data, head = board.download()
    path.write_bytes(data)
    print(f"saved {path} ({len(data)} bytes)")
    if head["hasbox"] == "0":
        print("WARNING: the Pokebox is unavailable, so this backup does not contain it")
    if head["damaged"] != "0":
        print(f"WARNING: {head['damaged']} damaged team slot(s) could not be saved")


def report(info, wanted):
    if info.get("state") == "restore-failed":
        raise BackupError("restore failed and the board stopped; power it off and on to try again")
    if info.get("last") != wanted:
        raise BackupError(f"restore did not succeed (last={info.get('last')}), the previous game is back")
    print(f"done: active={info['active']} team={info['team']} box={info['box']}")


def restore(board, args, info):
    data = args.file.read_bytes()
    crc = board.upload(data)
    check = fields(board.command("BKCHECK", 10))
    made = datetime.datetime.fromtimestamp(int(check["created"]), datetime.timezone.utc)
    print(f"backup from {made:%Y-%m-%d %H:%M} (game {check['fw']})")
    print(f"  now:   active={check['now_active']} team={check['now_team']} box={check['now_box']}")
    print(f"  after: active={check['active']} team={check['team']} box={check['box']}")
    if check["boxkept"] == "1":
        print(f"  this backup has no Pokebox: yours stays, {check['displaced']} current creature(s) move into it")
    if check["damaged"] != "0":
        print(f"  note: {check['damaged']} team slot(s) were already unreadable when this backup was made")
    confirm(args, "Replace the current game?")
    if not args.no_safety_copy:
        stamp = datetime.datetime.now().strftime("%Y%m%d-%H%M%S")
        save(board, args.file.with_name(f"before-restore-{stamp}.tbk"))
        board.upload(data)
    report(board.decide(f"BKCOMMIT {crc}", info.get("last")), "applied")


def undo(board, args, info):
    before = fields(board.command("BKUNDO", 10))
    print(f"  now:   active={before['now_active']} team={before['now_team']} box={before['now_box']}")
    print(f"  after: active={before['active']} team={before['team']} box={before['box']}")
    confirm(args, "Undo the last restore?")
    report(board.decide(f"BKUNDO {before['crc']}", info.get("last")), "applied")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--port", help="serial port; found automatically when only one board is connected")
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("info", help="show the board state")
    commands.add_parser("save", help="save the whole game to a file").add_argument("file", type=pathlib.Path)
    for name, text in (("restore", "replace the game with a backup"), ("undo", "undo the last restore")):
        sub = commands.add_parser(name, help=text)
        sub.add_argument("--yes", action="store_true", help="do not ask")
        if name == "restore":
            sub.add_argument("file", type=pathlib.Path)
            sub.add_argument("--no-safety-copy", action="store_true", help="do not save the current game first")
    args = parser.parse_args()

    ports = [args.port] if args.port else sorted(glob.glob("/dev/cu.usbmodem*") + glob.glob("/dev/ttyACM*"))
    if len(ports) != 1:
        sys.exit(f"found {len(ports)} boards, choose one with --port: {' '.join(ports)}")
    board = Board(ports[0])
    try:
        info = board.open()
        if args.command == "info":
            print("\n".join(f"{key}: {value}" for key, value in info.items() if key != "n"))
        elif args.command == "save":
            save(board, args.file)
        elif args.command == "restore":
            restore(board, args, info)
        else:
            undo(board, args, info)
    except (BackupError, OSError, termios.error) as problem:
        sys.exit(f"error: {problem}")
    finally:
        board.close()


if __name__ == "__main__":
    main()
