"""Drive a real Linux player inside the display and output directory of one smoke run."""

from contextlib import contextmanager, suppress
import os
import re
import secrets
import select
import shutil
import signal
import subprocess
import time
from pathlib import Path

from PIL import ImageChops
from Xlib import display
from Xlib.error import ConnectionClosedError

from smoke_probe import capture, click, press_key

FATAL = re.compile(
    r"\b(?:[A-Za-z]+Exception:|NullReferenceException|Unhandled exception|Fatal Error|"
    r"Shader error|failed to compile shader|shader .* is not supported)", re.IGNORECASE,
)
LOCK = re.compile(r"\[ui-lock\] .* count=(\d+)$")


class SmokeError(RuntimeError):
    pass


@contextmanager
def xvfb(out, size):
    authority = out / "Xauthority"
    authority.touch(mode=0o600)
    cookie = secrets.token_hex(16)

    def authorize(name):
        subprocess.run(["xauth", "-f", authority, "source", "-"],
                       input=f"add {name} MIT-MAGIC-COOKIE-1 {cookie}\n",
                       text=True, check=True, stdout=subprocess.DEVNULL)

    read_fd, write_fd = os.pipe()
    try:
        authorize(":0")
        with (out / "xvfb.log").open("wb") as log:
            server = subprocess.Popen(
                ["Xvfb", "-displayfd", str(write_fd), "-screen", "0", f"{size[0]}x{size[1]}x24",
                 "-nolisten", "tcp", "-noreset", "-auth", authority],
                pass_fds=(write_fd,), stdout=log, stderr=log, start_new_session=True,
            )
        try:
            os.close(write_fd)
            write_fd = None
            if not select.select([read_fd], [], [], 10)[0]:
                raise SmokeError("Xvfb não informou um display")
            number = os.read(read_fd, 64).decode().strip()
            if not number.isdecimal():
                raise SmokeError("Xvfb não iniciou; consulte xvfb.log")
            name = ":" + number
            authorize(name)
            os.environ.update(DISPLAY=name, XAUTHORITY=str(authority))
            (out / "display.txt").write_text(name + "\n")
            yield
        finally:
            server.terminate()
            try:
                server.wait(timeout=5)
            except subprocess.TimeoutExpired:
                server.kill()
                server.wait()
    finally:
        os.close(read_fd)
        if write_fd is not None:
            os.close(write_fd)
        authority.unlink(missing_ok=True)


class SmokeSession:
    def __init__(self, player: Path, out: Path, size: tuple[int, int]):
        self.player = player
        self.out = out
        self.size = size
        self.profile = out / "profile"
        self.config = self.profile / ".config"
        self.data = self.profile / ".local/share"
        self.display = display.Display()
        self.process = None
        self.started = time.monotonic()
        self.timings = self.out / "timings.tsv"

    def __enter__(self):
        sink = self.out / "bin"
        sink.mkdir()
        opener = sink / "xdg-open"
        opener.write_text('#!/bin/sh\nprintf "%s\\n" "$*" >> "$FCM26_SMOKE_URLS"\n')
        opener.chmod(0o755)
        for program in ("gio", "sensible-browser"):
            (sink / program).symlink_to(opener)
        self.open_url = opener
        return self

    def __exit__(self, kind, error, traceback):
        try:
            if error is not None:
                try:
                    self.shot("failure.png", require_image=False)
                except Exception:
                    pass
            self.stop()
        finally:
            with suppress(ConnectionClosedError):
                self.display.close()

    def start(self, phase="player", **overrides):
        self.stop()
        self.lines = []
        self.lock_count = 0
        self.offset = 0
        self.partial = ""
        self.log = self.out / f"{phase}.log"
        # Per-phase wall-clock budget; long flows (m62 full
        # season) extend it via SMOKE_PHASE_DEADLINE instead
        # of dying at the default 2700s mid-season.
        budget = int(os.environ.get("SMOKE_PHASE_DEADLINE", "2700"))
        self.deadline = time.monotonic() + budget
        env = {
            **os.environ,
            "HOME": str(self.profile),
            "XDG_CONFIG_HOME": str(self.config),
            "XDG_DATA_HOME": str(self.data),
            "XDG_CACHE_HOME": str(self.profile / ".cache"),
            "PATH": f"{self.open_url.parent}:{os.environ['PATH']}",
            "BROWSER": str(self.open_url),
            "FCM26_SMOKE": "1",
            "FCM26_SMOKE_URLS": str(self.out / "urls.log"),
            "FCM26_SMOKE_FIXTURE": "",
            "FCM26_SMOKE_FAST": "",
            **overrides,
        }
        args = [self.player, "-logFile", self.log]
        if self.size == (1280, 720):
            args += ["-screen-width", str(self.size[0]), "-screen-height", str(self.size[1]),
                     "-screen-fullscreen", "0"]
        with (self.out / f"{phase}.out").open("wb") as stdout:
            self.process = subprocess.Popen(
                args,
                env=env, stdout=stdout, stderr=subprocess.STDOUT, start_new_session=True,
            )

    def stop(self):
        if self.process is None:
            return
        try:
            os.killpg(self.process.pid, signal.SIGTERM)
        except ProcessLookupError:
            pass
        try:
            self.process.wait(timeout=5)
        except subprocess.TimeoutExpired:
            os.killpg(self.process.pid, signal.SIGKILL)
            self.process.wait()
        self.process = None

    def refresh(self):
        if self.log.is_file():
            with self.log.open("rb") as log:
                log.seek(self.offset)
                new = log.read()
                self.offset = log.tell()
            lines = (self.partial + new.decode(errors="replace")).split("\n")
            self.partial = lines.pop()
            events = [line for line in lines if line.startswith("[smoke] ")]
            if events:
                timestamp = time.monotonic() - self.started
                with (self.out / "events.tsv").open("a", encoding="utf-8") as trace:
                    trace.writelines(f"{timestamp:.3f}\t{self.log.stem}\t{line}\n" for line in events)
            for line in lines:
                if FATAL.search(line):
                    raise SmokeError(f"{self.log.name}: {line}")
                if line.startswith("[smoke] scene "):
                    self.lock_count = 0
                match = LOCK.search(line)
                if match:
                    self.lock_count = int(match[1])
            self.lines.extend(lines)
        code = self.process.poll()
        if code is not None:
            raise SmokeError(f"player encerrou com código {code}; consulte {self.log.name}")

    def mark(self):
        self.refresh()
        return len(self.lines)

    def wait(self, label, predicate, timeout=30):
        deadline = min(self.deadline, time.monotonic() + timeout)
        while True:
            self.refresh()
            value = predicate()
            if value:
                with self.timings.open("a", encoding="utf-8") as timings:
                    timings.write(f"{time.monotonic() - self.started:.3f}\t{label}\n")
                return value
            if time.monotonic() >= deadline:
                raise SmokeError(f"tempo esgotado esperando {label}; consulte {self.log.name}")
            time.sleep(0.08)

    def event(self, pattern, since=0, timeout=30, unlocked=False):
        regex = re.compile(pattern)
        return self.wait(pattern, lambda: next(
            (match for line in self.lines[since:] if (match := regex.fullmatch(line))), None
        ) if not unlocked or self.lock_count == 0 else None, timeout)

    def click(self, x, y):
        mark = self.mark()
        click(self.display, x, y)
        return mark

    def key(self, name):
        mark = self.mark()
        press_key(self.display, name)
        return mark

    def frame(self):
        root = self.display.screen()
        return capture(self.display, root.width_in_pixels, root.height_in_pixels)

    def stable(self, label, crop=None):
        previous = None
        stable_since = time.monotonic()

        def settled():
            nonlocal previous, stable_since
            frame = self.frame()
            if crop is not None:
                frame = frame.crop(crop)
            now = time.monotonic()
            if previous is None:
                previous = frame
            else:
                same = ImageChops.difference(previous, frame).convert("L").histogram()[0]
                if same < frame.width * frame.height * 0.995:
                    previous = frame
                    stable_since = now
            return now - stable_since >= 0.45

        return self.wait(label, settled, timeout=12)

    def loadsave_ready(self, career=False):
        self.event(r"\[smoke\] panel open LoadSaveGamePanel", timeout=45, unlocked=True)
        if self.size != (540, 1170):
            self.stable("frame da tela inicial")
            return

        def visible():
            frame = self.frame()
            red, green, blue = frame.getpixel((450, 1110))
            if not (red > 120 and green > 60 and red > 2 * blue):
                return False
            if career:
                red, green, blue = frame.getpixel((450, 430))
                return red > 210 and green > 90 and blue < 60
            return True

        self.wait("botão do LoadSave renderizado", visible, timeout=15)

    def shot(self, name, require_image=True):
        image = self.frame()
        image.save(self.out / name)
        if require_image and image.getcolors(999) is not None:
            raise SmokeError(f"frame vazio ou praticamente uniforme: {name}")
        return image

    def seed(self, source, fixtures=False):
        required = ["ClubsBinary.csd", "PlayerBinary.csd", "StaffBinary.csd", "UserBinary.csd", "prefs"]
        if fixtures:
            required.append("FixturesBinary.csd")
        for name in required:
            path = source / name
            if not path.is_file() or path.stat().st_size == 0:
                raise SmokeError(f"entrada do perfil ausente ou vazia: {path}")
        for location in (self.config, self.data):
            base = location / "unity3d/Go Play Games/FCM26"
            target = base / "LastSave1"
            target.mkdir(parents=True)
            for name in required:
                shutil.copyfile(source / name, (base if name == "prefs" else target) / name)
