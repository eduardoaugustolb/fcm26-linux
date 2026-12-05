#!/usr/bin/env python3
"""Spawn do FCM26 com hook do VmDecryptor.decrypt; mantém a sessão viva
por --seconds e depois desanexa. Os blobs decifrados ficam em
/data/local/tmp/fcm26-dump/ no emulador."""

import argparse
import pathlib
import sys
import time

import frida

ROOT = pathlib.Path(__file__).resolve().parent.parent
PACKAGE = "com.GoPlayGames.FCM26"


def on_message(message, data):
    if message.get("type") == "send":
        print("[hook]", message.get("payload"))
    elif message.get("type") == "error":
        print("[erro]", message.get("description"), file=sys.stderr)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--device", default="emulator-5556")
    ap.add_argument("--seconds", type=int, default=300)
    args = ap.parse_args()

    device = frida.get_device(args.device)
    script_src = (ROOT / "tools" / "dump_pairip.js").read_text()
    # troca console.log por send para o driver receber as mensagens
    script_src = script_src.replace("console.log(", "send(")

    pid = device.spawn([PACKAGE])
    session = device.attach(pid)
    script = session.create_script(script_src)
    script.on("message", on_message)
    script.load()
    device.resume(pid)
    print(f"[*] {PACKAGE} rodando (pid {pid}); coletando por {args.seconds}s…")
    deadline = time.time() + args.seconds
    try:
        while time.time() < deadline:
            time.sleep(5)
    except KeyboardInterrupt:
        pass
    print("[*] desanexando")
    session.detach()


if __name__ == "__main__":
    main()
