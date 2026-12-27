"""Walk the actual game menus on a private server using independent SDL pad-script clients.

Arguments: executable, test config.json, new output directory, client count, data directories.
"""
from pathlib import Path
import os
import queue
import json
import shutil
import subprocess
import sys
import threading
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "server"))
from mvr_server.app import Settings, make_server
from mvr_server.rooms import Rooms


def run(exe, config, root, count, dirs):
    lan = os.environ.get('MVR_TEST_LAN') == '1'
    assert 2 <= count <= 4
    root.mkdir()
    codes = queue.Queue()
    original = Rooms.code

    def observe(self):
        code = original(self)
        codes.put(code)
        return code

    if not lan:
        Rooms.code = observe
        server, store = make_server(port=0, settings=Settings(friend_rooms=True))
        threading.Thread(target=server.serve_forever, daemon=True).start()
    clients = []

    def launch(index, code=None):
        wd = root / f"player{index}"
        wd.mkdir()
        game = wd / Path(exe).name
        shutil.copyfile(exe, game)
        settings=json.loads(Path(config).read_text(encoding="utf-8-sig"))
        settings.setdefault("Profile",{})["Name"]=("Sky","Ash","River","Jo","Viewer")[index]
        (wd / "config.json").write_text(json.dumps(settings),encoding="utf-8")
        # An optional first data folder with a stage only the host can see.
        host_dir = os.environ.get("MVR_TEST_LAN_HOST_DIR") if lan and index == 0 else None
        roots = [host_dir, *dirs] if host_dir else dirs
        (wd / "data_folders.txt").write_text("\n".join(roots)+"\n", encoding="utf-8")
        commands = ["until Title 900", "press A", "wait 60", "press Left", "wait 25", "press A", "wait 20"]
        if index==0:
            commands += ["press Right", "press A", "wait 20", "press A", "wait 12"]
            if lan:
                commands += ["press Left", "press A", "wait 15", "shot network"]
            commands += ["press Right"]*(count-2) + ["press A", "wait 45", "shot lobby"]
        elif lan:
            commands += ["press Left", "press A", "wait 12", "press Left" if index==count else "press Right",
                         "wait 6", "shot invite", "press A", "until LanFound 1200", "wait 8", "shot found", "press A"]
        else:
            commands += ["press Left", "press A", "wait 12", "press A", "until Keyboard 90",
                         "text "+code, "wait 4", "key Return", "wait 20", "shot joining"]
        if lan and index==count:
            commands += ["until LanWatching 1200", "wait 8", "shot watching"]
        else:
            commands += ["until CharacterSelect 2400", "wait 35", "shot roster"]
        if index==0:
            commands += ["press Right", "wait 20", "shot picked"]
            if count==4:
                commands += ["press Left", "wait 35", "shot ready"]
        elif index==1:
            commands += ["press Left", "wait 10", "shot picked"]
            if count==4:
                commands += ["press Right"]
        if not lan or index!=count:
            commands += ["press A"]
        commands += ["until FriendPlaying 2400", "wait 6", "shot playing", "hold Right 30", "wait 8",
                     "expect FriendPlaying", "shot moving", "wait 90"]
        script = wd / "pad.txt"
        script.write_text("\n".join(commands)+"\n", encoding="ascii")
        env = dict(os.environ, MVR_ONLINE_SERVER="" if lan else f"http://127.0.0.1:{server.server_port}",
                   SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy", SDL_RENDER_DRIVER="software",
                   TEMP=str(wd), TMP=str(wd), LOCALAPPDATA=str(wd), APPDATA=str(wd))
        with (wd / "engine.log").open("wb") as log:
            p = subprocess.Popen([str(game), "--pad-script", str(script)], cwd=wd, env=env,
                                 stdout=log, stderr=subprocess.STDOUT)
        clients.append((p,wd))

    try:
        launch(0)
        if lan:
            code = None
            launch(count)
            observer, directory = clients[-1]
            deadline=time.monotonic()+60
            while not list(directory.glob("*watching*.bmp")):
                if observer.poll() is not None or time.monotonic()>deadline:
                    raise RuntimeError("Spectator could not discover and join the LAN room")
                time.sleep(.1)
        else:
            code = codes.get(timeout=100)
        for i in range(1,count):
            launch(i,code)
        failures = 0
        for p,wd in clients:
            status=p.wait(timeout=200)
            log = (wd / "pad.txt.log").read_text(errors="replace")
            passed = status==0 and "0 failed" in log and "reached FriendPlaying" in log
            failures += int(not passed)
            print(wd.name, "PASS" if passed else "FAIL", log.splitlines()[-1],flush=True)
        if failures:
            raise RuntimeError("One or more clients failed to enter gameplay")
    finally:
        for p,_ in clients:
            if p.poll() is None:
                p.kill()
            p.wait()
        if not lan:
            server.shutdown()
            server.server_close()
            store.db.close()
            Rooms.code = original


if __name__ == "__main__":
    run(sys.argv[1],sys.argv[2],Path(sys.argv[3]).resolve(),int(sys.argv[4]),sys.argv[5:])
